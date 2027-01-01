#!/usr/bin/env python3
"""Makes app/src/main/assets/fonts/tape.ttf, the camcorder lettering, from Terminus Font's 16-line bold bitmaps.
   pip install fonttools; make-font.py ter-u16b.bdf tape.ttf     (the .bdf is in terminus-font-4.49.1.tar.gz)
"Terminus Font" is a reserved name, so a changed version needs another: "Tape OSD"."""
import sys
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

PX, UP, DOWN = 100, 12, 4                      # units in a pixel; lines above and below the baseline
glyphs, code, rows = {}, None, None
for line in open(sys.argv[1], encoding='latin-1'):
    word = line.split()
    if not word: continue
    if word[0] == 'ENCODING': code = int(word[1])
    elif word[0] == 'BITMAP': rows = []
    elif word[0] == 'ENDCHAR':
        if code >= 32: glyphs[code] = rows
        rows = None
    elif rows is not None: rows.append(int(word[0], 16))

def draw(rows):
    pen = TTGlyphPen(None); todo = {}          # (left, right) -> first line of a block still growing downwards
    for y, bits in enumerate(rows + [0]):
        runs, x = set(), 0
        while x < 8:
            if bits & 0x80 >> x:
                a = x
                while x < 8 and bits & 0x80 >> x: x += 1
                runs.add((a, x))
            x += 1
        for run in [r for r in todo if r not in runs]:
            a, b = run; top, low = (UP - todo.pop(run)) * PX, (UP - y) * PX
            pen.moveTo((a * PX, low)); pen.lineTo((a * PX, top)); pen.lineTo((b * PX, top)); pen.lineTo((b * PX, low)); pen.closePath()
        for run in runs: todo.setdefault(run, y)
    return pen.glyph()

names = {c: 'u%04X' % c for c in sorted(glyphs)}
fb = FontBuilder((UP + DOWN) * PX, isTTF=True)
fb.setupGlyphOrder(['.notdef'] + list(names.values()))
fb.setupCharacterMap(names)
fb.setupGlyf({'.notdef': draw([0] * 16), **{names[c]: draw(r) for c, r in glyphs.items()}})
fb.setupHorizontalMetrics({n: (8 * PX, 0) for n in ['.notdef'] + list(names.values())})
fb.setupHorizontalHeader(ascent=UP * PX, descent=-DOWN * PX)
fb.setupNameTable({'familyName': 'Tape OSD', 'styleName': 'Regular', 'copyright': 'Copyright (C) 2020 Dimitar Toshkov Zhekov. Changed into outlines for Tubeglow.',
                   'licenseDescription': 'SIL Open Font License 1.1', 'licenseInfoURL': 'https://openfontlicense.org'})
fb.setupOS2(sTypoAscender=UP * PX, sTypoDescender=-DOWN * PX, usWinAscent=UP * PX, usWinDescent=DOWN * PX)
fb.setupPost(isFixedPitch=1)
fb.save(sys.argv[2])
print(len(glyphs), 'characters')
