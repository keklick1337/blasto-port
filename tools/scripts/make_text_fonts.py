#!/usr/bin/env python3
"""Makes third_party/fonts/noto-sans: Noto Sans for Arabic, Chinese, Japanese and Korean with only the characters the
texts in gamedata/text use, so that the program carries them everywhere. Run it after such a text got a new character
(the test `view_hud` names it). Other characters come from the fonts of the player's system.

    pip install fonttools
    python3 tools/scripts/make_text_fonts.py --cjk NotoSansCJK-Bold.ttc --arabic NotoSansArabic-Bold.ttf
"""
import argparse
import json
import pathlib

from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
TEXTS = ROOT / "gamedata" / "text"
OUT = ROOT / "third_party" / "fonts" / "noto-sans"
# The face of the collection NotoSansCJK for each language.
CJK = {"ja": "Noto Sans CJK JP", "ko": "Noto Sans CJK KR", "zh": "Noto Sans CJK SC", "zh-Hant": "Noto Sans CJK TC"}
SIGNS = "　、。〈〉《》「」『』【】〔〕・ー～！（）＋，－．／：；？％…—“”‘’"


def characters(language):
    texts = json.loads((TEXTS / f"{language}.json").read_text(encoding="utf-8"))
    used = {ord(c) for text in texts.values() for c in text if ord(c) > 0x7F and c not in "◄►"}
    if language in ("ja", "zh", "zh-Hant", "ko"):
        used |= {ord(c) for c in SIGNS}
    if language == "ja":
        used |= set(range(0x3041, 0x3097)) | set(range(0x30A1, 0x30FD))
    if language == "ar":  # the letters and the forms they take inside a word
        used |= set(range(0x0621, 0x0653)) | set(range(0x0660, 0x066B)) | set(range(0xFE80, 0xFEFD)) | {0x060C, 0x061B, 0x061F}
    return used


def write(font, language, kind="otf"):
    wanted = characters(language)
    options = subset.Options(layout_features=[], hinting=False, name_IDs=["*"], notdef_outline=True, desubroutinize=False)
    options.drop_tables += ["GSUB", "GPOS", "GDEF", "BASE", "VORG", "vhea", "vmtx", "DSIG"]
    tool = subset.Subsetter(options)
    tool.populate(unicodes=wanted)
    tool.subset(font)
    lacking = sorted(wanted - set(font.getBestCmap()))
    file = OUT / f"{language}.{kind}"
    font.recalcTimestamp = False
    font.save(file)
    print(f"{file.relative_to(ROOT)}: {len(wanted) - len(lacking)} characters, {file.stat().st_size} bytes",
          "lacking " + " ".join(f"U+{c:04X}" for c in lacking) if lacking else "")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cjk", required=True, help="NotoSansCJK-Bold.ttc")
    parser.add_argument("--arabic", required=True, help="NotoSansArabic-Bold.ttf")
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    for language, family in CJK.items():
        for number in range(64):
            font = TTFont(args.cjk, fontNumber=number)
            if font["name"].getDebugName(1).startswith(family) or font["name"].getDebugName(16) == family:
                break
        write(font, language)
    write(TTFont(args.arabic), "ar", "ttf")


if __name__ == "__main__":
    main()
