#include "Translator.hpp"
#include "Markup.hpp"
#include <Geode/utils/general.hpp>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace lingua {
    namespace {
        // A game string with blanks, like "Best: %i%%".
        struct Pattern {
            std::vector<std::string> parts; // the fixed text around the blanks
            std::vector<char> kinds;        // 'i' for a number, 's' for anything
            std::string translation;
        };

        std::unordered_map<std::string, std::string> s_words;
        std::vector<Pattern> s_patterns;
        std::unordered_map<std::string, std::optional<std::string>> s_cache;
        std::unordered_set<std::string> s_playerText;
        std::string s_loaded;
        std::set<std::string> s_missing;

        Pattern makePattern(std::string const& key, std::string const& translation) {
            Pattern pattern;
            pattern.translation = translation;
            std::string part;
            for (size_t i = 0; i < key.size(); ++i) {
                if (key[i] == '%' && i + 1 < key.size()) {
                    char next = key[i + 1];
                    if (next == 'i' || next == 'd' || next == 's') {
                        pattern.parts.push_back(part);
                        pattern.kinds.push_back(next == 's' ? 's' : 'i');
                        part.clear();
                        ++i;
                        continue;
                    }
                    if (next == '%') ++i;
                }
                part += key[i];
            }
            pattern.parts.push_back(part);
            return pattern;
        }

        std::optional<std::string> match(Pattern const& pattern, std::string const& text) {
            auto const& first = pattern.parts.front();
            if (text.compare(0, first.size(), first) != 0) return std::nullopt;

            std::vector<std::string> values;
            size_t at = first.size();
            for (size_t i = 0; i < pattern.kinds.size(); ++i) {
                auto const& after = pattern.parts[i + 1];
                bool last = i + 1 == pattern.kinds.size();
                size_t end;
                if (last) {
                    if (text.size() < at + after.size()) return std::nullopt;
                    end = text.size() - after.size();
                    if (text.compare(end, after.size(), after) != 0) return std::nullopt;
                }
                else {
                    end = after.empty() ? std::string::npos : text.find(after, at);
                    if (end == std::string::npos) return std::nullopt;
                }
                auto value = text.substr(at, end - at);
                if (value.empty()) return std::nullopt;
                if (pattern.kinds[i] == 'i' && value.find_first_not_of("0123456789-") != std::string::npos) {
                    return std::nullopt;
                }
                values.push_back(value);
                at = end + after.size();
            }

            std::string out;
            size_t next = 0;
            auto const& t = pattern.translation;
            for (size_t i = 0; i < t.size(); ++i) {
                if (t[i] == '%' && i + 1 < t.size()) {
                    if ((t[i + 1] == 'i' || t[i + 1] == 'd' || t[i + 1] == 's') && next < values.size()) {
                        out += values[next++];
                        ++i;
                        continue;
                    }
                    if (t[i + 1] == '%') ++i;
                }
                out += t[i];
            }
            return out;
        }

        void load() {
            auto language = Mod::get()->getSettingValue<std::string>("language");
            if (language == s_loaded) return;
            s_loaded = language;
            s_words.clear();
            s_patterns.clear();
            s_cache.clear();
            if (language != "Russian") return;

            auto json = file::readJson(Mod::get()->getResourcesDir() / "ru.json");
            if (!json) {
                log::error("Could not read ru.json: {}", json.unwrapErr());
                return;
            }
            for (auto const& value : json.unwrap()) {
                auto key = value.getKey();
                auto text = value.asString();
                if (!key || !text) continue;
                auto english = clean(*key);
                if (english.find("%i") != std::string::npos || english.find("%s") != std::string::npos) {
                    s_patterns.push_back(makePattern(english, text.unwrap()));
                }
                else {
                    s_words[english] = text.unwrap();
                }
            }
        }

        // Makes `font` match the game font the label was using. Returns
        // nullptr for other fonts (level text, other mods), which we leave be.
        char const* fontFor(std::string const& gameFont) {
            auto has = [&](char const* name) { return gameFont.find(name) != std::string::npos; };
            if (has("goldFont") || has("dlGold")) return "dlGold.fnt"_spr;
            if (has("chatFont") || has("dlChat")) return "dlChat.fnt"_spr;
            if (has("bigFont") || has("dlBig")) return "dlBig.fnt"_spr;
            return nullptr;
        }

        // The label goes back to the game font when the game puts text we
        // don't translate into it.
        void restoreFont(CCLabelBMFont* label) {
            auto font = static_cast<CCString*>(label->getUserObject("font"_spr));
            auto scale = static_cast<CCFloat*>(label->getUserObject("scale"_spr));
            if (!font || !scale) return;
            std::string text = label->getString();
            for (unsigned char c : text) {
                if (c >= 128) return; // still our translation
            }
            if (std::string(label->getFntFile()) == font->getCString()) return;
            label->setString("");
            label->setFntFile(font->getCString());
            label->setString(text.c_str());
            label->setScale(scale->getValue());
        }

        void translateLabel(CCLabelBMFont* label) {
            std::string current = label->getString();
            if (current.empty() || s_playerText.count(current)) return;
            auto font = fontFor(label->getFntFile());
            if (!font) return;
            auto translation = find(current);
            if (!translation) {
                restoreFont(label);
                reportMissing(current);
                return;
            }
            auto text = plain(*translation);
            // Keep two-line labels such as "Easy\nDemon" on two lines.
            if (current.find('\n') != std::string::npos && text.find('\n') == std::string::npos) {
                if (auto space = text.find(' '); space != std::string::npos) text[space] = '\n';
            }
            if (text == current) return;

            // Remember how the game drew it, so the new text takes the same room.
            auto scale = static_cast<CCFloat*>(label->getUserObject("scale"_spr));
            auto original = static_cast<CCString*>(label->getUserObject("font"_spr));
            if (!scale || !original) {
                scale = CCFloat::create(label->getScale());
                original = CCString::create(label->getFntFile());
                label->setUserObject("scale"_spr, scale);
                label->setUserObject("font"_spr, original);
            }
            label->setString("");
            label->setFntFile(original->getCString());
            label->setString(current.c_str());
            float english = label->getContentSize().width * scale->getValue();

            // A button may use its whole face. Other text may grow only a
            // little, or it runs into icons and neighbouring text.
            auto button = typeinfo_cast<ButtonSprite*>(label->getParent());
            float room = button
                ? std::max(button->getContentSize().width - 14.f, english)
                : english * (english < 60.f ? 1.2f : 1.08f);

            label->setString("");
            label->setFntFile(font);
            label->setString(text.c_str());

            auto newScale = scale->getValue();
            auto newWidth = label->getContentSize().width;
            if (newWidth * newScale > room && newWidth > 0.f) {
                newScale = room / newWidth;
            }
            label->setScale(newScale);
        }

        // The grey hint in an empty text box. What the player types is left alone.
        void translateHint(CCTextInputNode* input) {
            auto label = input->m_textLabel;
            if (!label || input->m_caption.empty()) return;
            std::string hint = input->m_caption;
            auto translation = find(hint);
            if (!translation) {
                reportMissing(hint);
                return;
            }
            auto original = static_cast<CCString*>(label->getUserObject("font"_spr));
            bool empty = !input->m_textField || std::string(input->m_textField->getString()).empty();
            if (!empty) {
                // The player is typing: give the box its own font again.
                if (original && std::string(label->getFntFile()) != original->getCString()) {
                    std::string typed = label->getString();
                    label->setString("");
                    label->setFntFile(original->getCString());
                    label->setString(typed.c_str());
                    input->refreshLabel();
                }
                return;
            }
            if (std::string(label->getString()) != hint) return;
            auto font = fontFor(label->getFntFile());
            if (!font) return;
            if (!original) {
                label->setUserObject("font"_spr, CCString::create(label->getFntFile()));
            }
            float room = label->getContentSize().width * label->getScale() * 1.08f;
            auto text = plain(*translation);
            label->setString("");
            label->setFntFile(font);
            label->setString(text.c_str());
            float width = label->getContentSize().width;
            if (width * label->getScale() > room && width > 0.f) {
                label->setScale(room / width);
            }
        }

        // These rows show names, titles and messages written by players.
        // Only their buttons are translated.
        bool holdsPlayerText(CCNode* node) {
            return typeinfo_cast<CommentCell*>(node) || typeinfo_cast<LevelCell*>(node)
                || typeinfo_cast<GJScoreCell*>(node)
                || typeinfo_cast<GJMessageCell*>(node) || typeinfo_cast<GJRequestCell*>(node)
                || typeinfo_cast<SongCell*>(node) || typeinfo_cast<CustomSongCell*>(node)
                || typeinfo_cast<CustomSongWidget*>(node) || typeinfo_cast<LevelListCell*>(node);
        }

        void remember(std::string const& name) {
            if (!name.empty()) s_playerText.insert(name);
        }

        // Screens that show a level or player name among the game's own text.
        void rememberNames(CCNode* node) {
            if (auto info = typeinfo_cast<LevelInfoLayer*>(node); info && info->m_level) {
                remember(info->m_level->m_levelName);
                remember(info->m_level->m_creatorName);
            }
            if (auto profile = typeinfo_cast<ProfilePage*>(node); profile && profile->m_score) {
                remember(profile->m_score->m_userName);
            }
            if (auto list = typeinfo_cast<LevelListLayer*>(node); list && list->m_levelList) {
                remember(list->m_levelList->m_listName);
                remember(list->m_levelList->m_creatorName);
            }
        }

        void translateTree(CCNode* node, bool buttonsOnly) {
            if (!node->isVisible()) return;
            if (auto input = typeinfo_cast<CCTextInputNode*>(node)) {
                translateHint(input);
                return;
            }
            if (typeinfo_cast<TextArea*>(node)) return;
            // Nodes added by mods have a "/" in their ID.
            if (node->getID().find('/') != std::string::npos) return;

            if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
                if (!buttonsOnly || typeinfo_cast<ButtonSprite*>(label->getParent())) {
                    translateLabel(label);
                }
                return;
            }

            rememberNames(node);
            buttonsOnly = buttonsOnly || holdsPlayerText(node);

            // Don't walk the thousands of objects in a level: only its popups.
            bool inLevel = typeinfo_cast<GJBaseGameLayer*>(node) != nullptr;

            auto children = node->getChildren();
            for (unsigned int i = 0; i < node->getChildrenCount(); ++i) {
                auto child = static_cast<CCNode*>(children->objectAtIndex(i));
                if (inLevel && !typeinfo_cast<FLAlertLayer*>(child) && !typeinfo_cast<GJDropDownLayer*>(child)) {
                    continue;
                }
                translateTree(child, buttonsOnly);
            }
        }
    }

    bool enabled() {
        load();
        return !s_words.empty();
    }

    std::string const* find(std::string const& english) {
        auto cached = s_cache.find(english);
        if (cached == s_cache.end()) {
            if (s_cache.size() > 4000) s_cache.clear();
            auto key = clean(english);
            std::optional<std::string> result;
            if (auto word = s_words.find(key); word != s_words.end()) {
                result = word->second;
            }
            else {
                for (auto const& pattern : s_patterns) {
                    if ((result = match(pattern, key))) break;
                }
            }
            cached = s_cache.emplace(english, std::move(result)).first;
        }
        return cached->second ? &*cached->second : nullptr;
    }

    void reportMissing(std::string const& english) {
        if (!Mod::get()->getSettingValue<bool>("copy-missing")) return;
        int letters = 0;
        for (unsigned char c : english) {
            if (c >= 128) return; // already translated
            if (std::isalpha(c)) ++letters;
        }
        if (letters < 2 || !s_missing.insert(english).second) return;

        std::string all;
        for (auto const& text : s_missing) all += text + "\n---\n";
        utils::clipboard::write(all);
    }

    void translateScene(CCScene* scene) {
        if (!scene || !enabled()) return;

        s_playerText.clear();
        remember(GameManager::get()->m_playerName);
        if (auto play = PlayLayer::get(); play && play->m_level) {
            remember(play->m_level->m_levelName);
            remember(play->m_level->m_creatorName);
        }
        // A fade between screens draws both of them without them being its
        // children, and may keep the new one hidden for a moment.
        CCScene* scenes[] = { scene, nullptr, nullptr };
        if (auto transition = typeinfo_cast<CCTransitionScene*>(scene)) {
            scenes[1] = transition->m_pOutScene;
            scenes[2] = transition->m_pInScene;
        }
        for (auto each : scenes) {
            if (!each) continue;
            auto children = each->getChildren();
            for (unsigned int i = 0; i < each->getChildrenCount(); ++i) {
                translateTree(static_cast<CCNode*>(children->objectAtIndex(i)), false);
            }
        }
    }

    void tick() {
        translateScene(CCDirector::get()->getRunningScene());
    }

    CCNode* makeText(std::string const& text, float width) {
        auto font = "dlChat.fnt"_spr;
        auto probe = CCLabelBMFont::create("", font);
        auto lines = wrap(parse(text), width, [probe](std::string const& line) {
            probe->setString(line.c_str());
            return probe->getContentSize().width;
        });

        float lineHeight = CCLabelBMFont::create("A", font)->getContentSize().height;
        float height = lineHeight * lines.size();
        auto node = CCNode::create();
        node->setContentSize({ width, height });
        node->setAnchorPoint({ .5f, .5f });

        for (size_t i = 0; i < lines.size(); ++i) {
            auto label = CCLabelBMFont::create(join(lines[i]).c_str(), font);
            label->setPosition({ width / 2, height - lineHeight * (i + .5f) });
            // Each letter is a child sprite, numbered by its place in the line.
            for (size_t letter = 0; letter < lines[i].size(); ++letter) {
                if (auto sprite = static_cast<CCSprite*>(label->getChildByTag(static_cast<int>(letter)))) {
                    auto const& color = lines[i][letter].color;
                    sprite->setColor(ccc3(color.r, color.g, color.b));
                }
            }
            node->addChild(label);
        }
        return node;
    }
}
