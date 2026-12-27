#include "Translator.hpp"
#include <Geode/utils/general.hpp>
#include <set>
#include <unordered_map>

using namespace geode::prelude;

namespace lingua {
    namespace {
        std::unordered_map<std::string, std::string> s_words;
        std::string s_loaded;
        std::set<std::string> s_missing;

        // Drops color tags like <cy> and </c>, and joins runs of spaces.
        std::string clean(std::string const& text) {
            std::string out;
            bool space = false;
            for (size_t i = 0; i < text.size(); ++i) {
                if (text[i] == '<') {
                    auto end = text.find('>', i);
                    if (end != std::string::npos && end - i <= 4) {
                        i = end;
                        continue;
                    }
                }
                if (text[i] == ' ' || text[i] == '\n') {
                    space = !out.empty();
                    continue;
                }
                if (space) out += ' ';
                space = false;
                out += text[i];
            }
            return out;
        }

        void load() {
            auto language = Mod::get()->getSettingValue<std::string>("language");
            if (language == s_loaded) return;
            s_loaded = language;
            s_words.clear();
            if (language != "Russian") return;

            auto json = file::readJson(Mod::get()->getResourcesDir() / "ru.json");
            if (!json) {
                log::error("Could not read ru.json: {}", json.unwrapErr());
                return;
            }
            for (auto const& value : json.unwrap()) {
                auto key = value.getKey();
                auto text = value.asString();
                if (key && text) s_words[clean(*key)] = text.unwrap();
            }
        }

        void translateLabel(CCLabelBMFont* label) {
            std::string current = label->getString();
            auto translation = find(current);
            if (!translation) {
                reportMissing(current);
                return;
            }

            // Remember the size of the English text, so the new text fits there.
            auto scale = static_cast<CCFloat*>(label->getUserObject("scale"_spr));
            auto width = static_cast<CCFloat*>(label->getUserObject("width"_spr));
            if (!scale) {
                scale = CCFloat::create(label->getScale());
                bool onButton = typeinfo_cast<ButtonSprite*>(label->getParent()) != nullptr;
                width = CCFloat::create(
                    label->getContentSize().width * label->getScale() * (onButton ? 1.f : 1.25f)
                );
                label->setUserObject("scale"_spr, scale);
                label->setUserObject("width"_spr, width);
            }

            auto font = fontFor(label->getFntFile());
            label->setString("");
            label->setFntFile(font.c_str());
            label->setString(translation->c_str());

            auto newScale = scale->getValue();
            auto newWidth = label->getContentSize().width;
            if (newWidth * newScale > width->getValue() && newWidth > 0.f) {
                newScale = width->getValue() / newWidth;
            }
            label->setScale(newScale);
        }

        void translateTree(CCNode* node) {
            // Text boxes hold what the player typed.
            if (typeinfo_cast<CCTextInputNode*>(node) || typeinfo_cast<TextArea*>(node)) return;
            if (auto label = typeinfo_cast<CCLabelBMFont*>(node)) {
                translateLabel(label);
                return;
            }
            auto children = node->getChildren();
            for (unsigned int i = 0; i < node->getChildrenCount(); ++i) {
                translateTree(static_cast<CCNode*>(children->objectAtIndex(i)));
            }
        }

        // Some screens rewrite their text (page titles, quality names),
        // so check again every frame.
        class Watcher : public CCNode {
        public:
            static Watcher* create() {
                auto ret = new Watcher();
                if (ret->init()) {
                    ret->autorelease();
                    return ret;
                }
                delete ret;
                return nullptr;
            }

            void update(float) override {
                if (auto parent = this->getParent()) translateTree(parent);
            }
        };
    }

    bool enabled() {
        load();
        return !s_words.empty();
    }

    std::string const* find(std::string const& english) {
        auto it = s_words.find(clean(english));
        return it == s_words.end() ? nullptr : &it->second;
    }

    void reportMissing(std::string const& english) {
        if (!Mod::get()->getSettingValue<bool>("copy-missing")) return;
        bool letters = false;
        for (unsigned char c : english) {
            if (c >= 128) return; // already translated
            if (std::isalpha(c)) letters = true;
        }
        if (!letters || !s_missing.insert(english).second) return;

        std::string all;
        for (auto const& text : s_missing) all += text + "\n---\n";
        utils::clipboard::write(all);
    }

    void watch(CCNode* root) {
        if (!enabled() || root->getChildByID("watcher"_spr)) return;
        auto watcher = Watcher::create();
        watcher->setID("watcher"_spr);
        root->addChild(watcher);
        watcher->scheduleUpdate();
        translateTree(root);
    }

    std::string fontFor(std::string const& gameFont) {
        if (gameFont.find("goldFont") != std::string::npos || gameFont.find("dlGold") != std::string::npos) {
            return "dlGold.fnt"_spr;
        }
        if (gameFont.find("chatFont") != std::string::npos || gameFont.find("dlChat") != std::string::npos) {
            return "dlChat.fnt"_spr;
        }
        return "dlBig.fnt"_spr;
    }
}
