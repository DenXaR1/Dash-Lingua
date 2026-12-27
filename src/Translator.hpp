#pragma once
#include <Geode/Geode.hpp>
#include <string>

namespace lingua {
    bool enabled();

    // Returns the translation of an English game string, or nullptr.
    // The result may hold color tags like <cy>...</c>.
    std::string const* find(std::string const& english);

    // Remembers English text that has no translation (for testing).
    void reportMissing(std::string const& english);

    // Translates every known label on the current screen.
    void tick();

    // Draws wrapped, centered text and keeps the color tags.
    cocos2d::CCNode* makeText(std::string const& text, float width);
}
