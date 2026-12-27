#include "Translator.hpp"
#include <Geode/modify/AccountLayer.hpp>
#include <Geode/modify/FLAlertLayer.hpp>
#include <Geode/modify/OptionsLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/StatsLayer.hpp>

using namespace geode::prelude;

class $modify(LinguaOptionsLayer, OptionsLayer) {
    void customSetup() {
        OptionsLayer::customSetup();
        lingua::watch(this);
    }
};

class $modify(LinguaAccountLayer, AccountLayer) {
    void customSetup() {
        AccountLayer::customSetup();
        lingua::watch(this);
    }
};

class $modify(LinguaStatsLayer, StatsLayer) {
    void customSetup() {
        StatsLayer::customSetup();
        lingua::watch(this);
    }
};

class $modify(LinguaPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        lingua::watch(this);
    }
};

class $modify(LinguaAlert, FLAlertLayer) {
    struct Fields {
        std::string m_title;
        std::string m_body;
    };

    bool init(FLAlertLayerProtocol* delegate, char const* title, std::string desc,
              char const* btn1, char const* btn2, float width, bool scroll,
              float height, float textScale) {
        std::string body = desc;
        if (!FLAlertLayer::init(delegate, title, desc, btn1, btn2, width, scroll, height, textScale)) {
            return false;
        }
        m_fields->m_title = title ? title : "";
        m_fields->m_body = body;
        return true;
    }

    void show() {
        FLAlertLayer::show();
        if (!lingua::enabled()) return;

        // The two settings windows that are built on top of popups.
        if (typeinfo_cast<MoreOptionsLayer*>(this) || typeinfo_cast<VideoOptionsLayer*>(this)) {
            lingua::watch(this);
            return;
        }

        // Other popups: only on the main menu and in settings. Level
        // descriptions and comments are popups too, so be strict.
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || m_fields->m_title.empty()) return;

        bool inSettings = scene->getChildByType<OptionsLayer>(0)
            || scene->getChildByType<MoreOptionsLayer>(0);
        if (!inSettings && !scene->getChildByType<MenuLayer>(0)) return;

        auto title = lingua::find(m_fields->m_title);
        auto body = lingua::find(m_fields->m_body);
        if (inSettings) {
            if (!title) lingua::reportMissing(m_fields->m_title);
            if (!body) lingua::reportMissing(m_fields->m_body);
        }
        if (!title || (!inSettings && !body)) return;

        if (body) this->replaceBody(*body);
        lingua::watch(this);
    }

    // The game's multi-line text cannot draw Cyrillic, so hide it and put
    // a normal label in the same place.
    void replaceBody(std::string const& text) {
        if (!m_mainLayer) return;
        auto area = m_mainLayer->getChildByType<TextArea>(0);
        if (!area) return;

        float maxWidth = (m_width > 0.f ? m_width : 300.f) - 40.f;
        float maxHeight = std::max(m_height - 100.f, 40.f);
        auto font = lingua::fontFor("chatFont.fnt");

        // Make the text smaller until it fits the popup.
        float scale = 1.f;
        auto label = CCLabelBMFont::create(text.c_str(), font.c_str(), maxWidth / scale, kCCTextAlignmentCenter);
        while (label && label->getContentSize().height * scale > maxHeight && scale > .5f) {
            scale -= .1f;
            label = CCLabelBMFont::create(text.c_str(), font.c_str(), maxWidth / scale, kCCTextAlignmentCenter);
        }
        if (!label) return;

        label->setScale(scale);
        label->setPosition(area->getPosition());
        label->setID("body"_spr);
        area->setVisible(false);
        m_mainLayer->addChild(label, area->getZOrder());
    }
};
