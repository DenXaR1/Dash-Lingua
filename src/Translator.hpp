#pragma once
#include <Geode/Geode.hpp>

namespace lingua {
    bool enabled();

    // Returns the translation of an English game string, or nullptr.
    std::string const* find(std::string const& english);

    // Remembers English text that has no translation (for testing).
    void reportMissing(std::string const& english);

    // Translates every known label under `root`, now and after it changes.
    // Only use this on screens that show no player content.
    void watch(cocos2d::CCNode* root);

    std::string fontFor(std::string const& gameFont);
}
