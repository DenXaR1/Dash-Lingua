#include "Translator.hpp"
#include <Geode/modify/AppDelegate.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/FLAlertLayer.hpp>

using namespace geode::prelude;

// Every screen is checked once a frame, so new menus and popups are covered
// and text that the game rewrites is translated again.
class $modify(CCScheduler) {
    void update(float dt) {
        CCScheduler::update(dt);
        lingua::tick();
    }
};

// A new screen is translated before its first frame, so no English shows.
class $modify(AppDelegate) {
    void willSwitchToScene(CCScene* scene) {
        AppDelegate::willSwitchToScene(scene);
        lingua::translateScene(scene);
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
        lingua::tick();
        // Level descriptions and comments are popups too. Only bodies that are
        // exactly a game message get replaced.
        if (!lingua::enabled() || m_fields->m_body.size() < 12) return;
        if (auto body = lingua::find(m_fields->m_body)) {
            this->replaceBody(*body);
        }
        else {
            lingua::reportMissing(m_fields->m_body);
        }
    }

    // The game's multi-line text cannot draw Cyrillic, so hide it and put
    // our own text in the same place.
    void replaceBody(std::string const& text) {
        if (!m_mainLayer) return;
        CCNode* original = m_mainLayer->getChildByType<TextArea>(0);
        if (!original) original = reinterpret_cast<CCNode*>(m_scrollingLayer);
        if (!original) return;

        float maxWidth = (m_width > 0.f ? m_width : 300.f) - 40.f;
        float maxHeight = std::max(m_height - 100.f, 40.f);

        // Make the text smaller until it fits the popup.
        float scale = 1.f;
        auto node = lingua::makeText(text, maxWidth);
        while (node->getContentSize().height * scale > maxHeight && scale > .4f) {
            scale -= .1f;
            node = lingua::makeText(text, maxWidth / scale);
        }

        auto size = CCDirector::get()->getWinSize();
        node->setScale(scale);
        node->setPosition(original == static_cast<CCNode*>(m_mainLayer->getChildByType<TextArea>(0))
            ? original->getPosition()
            : CCPoint{ size.width / 2, size.height / 2 });
        node->setID("body"_spr);
        original->setVisible(false);
        m_mainLayer->addChild(node, original->getZOrder());
    }
};
