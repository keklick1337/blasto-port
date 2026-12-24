# Noto Sans, for the languages the game's own letters do not cover

- Source: Noto Sans Arabic Bold 2.013 (https://github.com/notofonts/arabic) and Noto Sans CJK Bold 2.001 in its
  Japanese, Korean, Simplified and Traditional Chinese faces (https://github.com/notofonts/noto-cjk)
- Files: `ar.ttf`, `ja.otf`, `ko.otf`, `zh.otf`, `zh-Hant.otf`. They are cut down: only the characters that
  `gamedata/text/<language>.json` uses, without layout tables and hints. `tools/scripts/make_text_fonts.py` makes them.
- License: SIL Open Font License 1.1, see `OFL.txt`
- Use: compiled into the program (src/render/text). Other characters come from the fonts of the player's system.
