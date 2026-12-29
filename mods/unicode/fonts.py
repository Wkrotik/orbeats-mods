#!/usr/bin/env python3
"""Makes emoji.ttf and more.ttf out of the free Noto fonts: `python3 fonts.py <NotoEmoji[wght].ttf> <folder with NotoSans-Medium.ttf and the others>`. Needs fontTools.

Only characters that the fonts of the PS4 don't have, or that are in no block of theirs. The results are in the repository, so this is only for changing them.
"""
import sys, tempfile
from pathlib import Path
from fontTools import merge, subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

HERE = Path(__file__).resolve().parent
PARTS = {  # The first font that has a character gives it.
    "NotoSans-Medium.ttf": [(0x100, 0x3FF), (0x400, 0x52F), (0x1C80, 0x1DBF), (0x1E00, 0x1FFF), (0x2010, 0x209F), (0x20A0, 0x20CF), (0x2100, 0x218F), (0x2C60, 0x2C7F), (0xA720, 0xA7FF)],
    "NotoSansThai-Medium.ttf": [(0xE00, 0xE7F), (0x20, 0x20)],
    "NotoSansHebrew-Medium.ttf": [(0x590, 0x5FF), (0xFB1D, 0xFB4F)],
    "NotoSansMath-Regular.ttf": [(0x2190, 0x22FF), (0x1D400, 0x1D7FF)],
    "NotoSansSymbols-Regular.ttf": [(0x2300, 0x23FF), (0x2460, 0x24FF), (0x2600, 0x27BF), (0x1F100, 0x1F1E5)],
    "NotoSansSymbols2-Regular.ttf": [(0x2300, 0x23FF), (0x2580, 0x25FF), (0x2600, 0x27BF), (0x2800, 0x28FF), (0x2B00, 0x2BFF)],
}
LEFT_OUT = [(0xE0000, 0xE007F), (0xF0000, 0xFFFFF), (0x1F3FB, 0x1F3FF), (0xFE00, 0xFE0F), (0x200D, 0x200D)]  # What the mod hides, and private numbers.


def within(code, ranges):
    return any(a <= code <= b for a, b in ranges)


def cut(font, codes, out):
    options = subset.Options(hinting=False, layout_features=[], notdef_outline=True, glyph_names=False, name_IDs=[0, 1, 2, 5, 13, 14], drop_tables=["GSUB", "GPOS", "GDEF", "STAT", "DSIG", "MATH", "vhea", "vmtx", "meta"])
    cutter = subset.Subsetter(options)
    cutter.populate(unicodes=codes)
    cutter.subset(font)
    font.save(out)


def main(emoji, folder):
    font = instancer.instantiateVariableFont(TTFont(emoji), {"wght": 500})
    has = {code for code in font.getBestCmap() if code > 0x7F and not within(code, LEFT_OUT)}
    cut(font, has, HERE / "emoji.ttf")
    with tempfile.TemporaryDirectory() as work:
        files = []
        for name, ranges in PARTS.items():
            font = TTFont(Path(folder) / name)
            codes = {code for code in font.getBestCmap() if within(code, ranges)} - has
            has |= codes
            files.append(str(Path(work) / name))
            cut(font, codes, files[-1])
        merge.Merger().merge(files).save(HERE / "more.ttf")
    for name in ("emoji.ttf", "more.ttf"):
        print(name, (HERE / name).stat().st_size, len(TTFont(HERE / name).getBestCmap()))


main(*sys.argv[1:])
