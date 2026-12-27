#pragma once
// Text with the game's color tags. No game code here, so it can be tested alone.
#include <string>
#include <vector>

namespace lingua {
    struct Color { unsigned char r = 255, g = 255, b = 255; };
    struct Letter { std::string utf8; Color color; };
    using Line = std::vector<Letter>;

    // Close to the colors the game uses for <cr>, <cg> and so on.
    inline Color colorFor(char name) {
        switch (name) {
            case 'b': return { 74, 82, 225 };
            case 'g': return { 64, 227, 72 };
            case 'l': return { 96, 171, 239 };
            case 'j': return { 50, 200, 255 };
            case 'y': return { 255, 255, 0 };
            case 'o': return { 255, 165, 75 };
            case 'r': return { 255, 90, 90 };
            case 'p': return { 255, 0, 255 };
            case 'a': return { 150, 50, 255 };
            case 'd': return { 255, 150, 255 };
            case 'c': return { 255, 255, 150 };
            case 'f': case 't': return { 150, 255, 255 };
            case 's': return { 255, 220, 65 };
            default: return {};
        }
    }

    // Splits text into letters, each with the color of the tag around it.
    inline std::vector<Letter> parse(std::string const& text) {
        std::vector<Letter> out;
        Color color;
        for (size_t i = 0; i < text.size();) {
            if (text[i] == '<') {
                if (text.compare(i, 4, "</c>") == 0) { color = {}; i += 4; continue; }
                if (i + 3 < text.size() && text[i + 1] == 'c' && text[i + 3] == '>') {
                    color = colorFor(text[i + 2]);
                    i += 4;
                    continue;
                }
            }
            auto first = static_cast<unsigned char>(text[i]);
            size_t length = first < 0x80 ? 1 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
            out.push_back({ text.substr(i, length), color });
            i += length;
        }
        return out;
    }

    inline std::string join(Line const& line) {
        std::string out;
        for (auto const& letter : line) out += letter.utf8;
        return out;
    }

    inline std::string plain(std::string const& text) {
        return join(parse(text));
    }

    // Drops color tags, and joins runs of spaces and new lines into one space.
    inline std::string clean(std::string const& text) {
        std::string out;
        bool space = false;
        for (auto const& letter : parse(text)) {
            if (letter.utf8 == " " || letter.utf8 == "\n") {
                space = !out.empty();
                continue;
            }
            if (space) out += ' ';
            space = false;
            out += letter.utf8;
        }
        return out;
    }

    // Breaks letters into lines no wider than `width`.
    template <class Measure>
    std::vector<Line> wrap(std::vector<Letter> const& letters, float width, Measure measure) {
        std::vector<Line> lines;
        Line line, word;
        Letter space{ " ", {} };

        auto placeWord = [&] {
            if (word.empty()) return;
            Line candidate = line;
            if (!candidate.empty()) candidate.push_back(space);
            candidate.insert(candidate.end(), word.begin(), word.end());
            if (!line.empty() && measure(join(candidate)) > width) {
                lines.push_back(line);
                line = word;
            }
            else {
                line = candidate;
            }
            word.clear();
        };

        for (auto const& letter : letters) {
            if (letter.utf8 == " ") placeWord();
            else if (letter.utf8 == "\n") {
                placeWord();
                lines.push_back(line);
                line.clear();
            }
            else word.push_back(letter);
        }
        placeWord();
        if (!line.empty()) lines.push_back(line);
        return lines;
    }
}
