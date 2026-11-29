# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# Writes MaulJoining.ttf, a font of Arabic and Syriac letters whose joining
# forms differ: each letter's initial, medial and final glyphs are of their
# own widths, so tests see a letter's form change when an edit changes what
# it joins, across any run of marks between. The marks have no advance.
# Every glyph is a box; 1000 units per em. Needs fontTools (pip install
# fonttools); its timestamps are fixed, so it writes the same bytes each time.
#
#     python3 make_joining_font.py

import io
import pathlib

from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

# name: (code point, joins on both sides)
LETTERS = {
    "alef": (0x627, False),
    "beh": (0x628, True),
    "seen": (0x633, True),
    "ain": (0x639, True),
    "lam": (0x644, True),
    "meem": (0x645, True),
    "alefMaksura": (0x649, True),
    "alaph": (0x710, False),
    "beth": (0x712, True),
    "gamal": (0x713, True),
    "dalath": (0x715, False),
}

MARKS = {
    "fatha": 0x64E,
    "kasra": 0x650,
    "shadda": 0x651,
    "pthahaAbove": 0x730,
    "pthahaBelow": 0x731,
    "zqaphaAbove": 0x733,
}

# 2026-01-01 in seconds from 1904, the epoch of the head table.
TIMESTAMP = 3850070400


def glyphs():
    # name: (code point, advance)
    table = {".notdef": (None, 500)}
    for index, (name, (point, dual)) in enumerate(LETTERS.items()):
        table[name] = (point, 600 + 10 * index)
        table[name + ".fina"] = (None, 520 + 10 * index)
        if dual:
            table[name + ".init"] = (None, 440 + 10 * index)
            table[name + ".medi"] = (None, 360 + 10 * index)
    for name, point in MARKS.items():
        table[name] = (point, 0)
    return table


def features():
    lines = [
        "languagesystem DFLT dflt;",
        "languagesystem arab dflt;",
        "languagesystem syrc dflt;",
        "table GDEF {",
        "    GlyphClassDef [%s], , [%s], ;" % (
            " ".join(n for n in glyphs() if n != ".notdef" and n not in MARKS),
            " ".join(MARKS)),
        "} GDEF;",
    ]
    for form in ("init", "medi", "fina"):
        subs = ["    sub %s by %s.%s;" % (name, name, form)
                for name, (_, dual) in LETTERS.items() if dual or form == "fina"]
        lines += ["feature %s {" % form] + subs + ["} %s;" % form]
    # Syriac alaph takes its final forms from fin2 and fin3.
    for form in ("fin2", "fin3"):
        lines += ["feature %s { sub alaph by alaph.fina; } %s;" % (form, form)]
    return "\n".join(lines) + "\n"


def box(advance):
    pen = TTGlyphPen(None)
    if advance > 0:
        pen.moveTo((50, 0))
        pen.lineTo((50, 700))
        pen.lineTo((advance - 50, 700))
        pen.lineTo((advance - 50, 0))
        pen.closePath()
    return pen.glyph()


def main():
    table = glyphs()
    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder(list(table))
    builder.setupCharacterMap({cp: name for name, (cp, _) in table.items() if cp is not None})
    builder.setupGlyf({name: box(advance) for name, (_, advance) in table.items()})
    builder.setupHorizontalMetrics({name: (advance, 50 if advance > 0 else 0)
                                    for name, (_, advance) in table.items()})
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupNameTable({
        "familyName": "Maul Joining",
        "styleName": "Regular",
        "copyright": "Copyright (c) 2026 Sirac Ozmen. MIT License.",
    })
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-200, sTypoLineGap=0,
                     usWinAscent=800, usWinDescent=200)
    builder.setupPost()
    builder.setupHead(unitsPerEm=1000, created=TIMESTAMP, modified=TIMESTAMP)
    addOpenTypeFeaturesFromString(builder.font, features())
    builder.font.recalcTimestamp = False
    out = io.BytesIO()
    builder.font.save(out)
    path = pathlib.Path(__file__).with_name("MaulJoining.ttf")
    path.write_bytes(out.getvalue())


if __name__ == "__main__":
    main()
