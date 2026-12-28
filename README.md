# Dash Lingua

A Geode mod that puts Geometry Dash 2.2091 into Russian (Ukrainian later).

## Edit the translation

Open `resources/lang/ru.json`. The left side is the English text from the game,
the right side is the translation. Leave the left side as it is.

If you find English text that is missing:

1. Turn on "Copy Missing Text" in the mod's settings.
2. Open the screens you want to check.
3. Paste your clipboard somewhere. Those are the lines to add.

## Fonts

The game's own fonts have no full Cyrillic, so translated text uses:

- [M PLUS Rounded 1c](https://github.com/google/fonts/tree/main/ofl/mplusrounded1c) Black, for buttons and titles
- [Arimo](https://github.com/google/fonts/tree/main/ofl/arimo), for longer text

Both use the SIL Open Font License (see `resources/fonts`).
To rebuild the game fonts: `python3 tools/make_fonts.py` (needs Pillow).

## Build

GitHub Actions builds Windows, macOS, iOS and Android on every push.
Download "Build Output" from the finished run.
