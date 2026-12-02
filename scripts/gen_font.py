#!/usr/bin/env python3
"""Génère src/trainer/font8x16.hpp (police bitmap 8x16 du trainer) depuis Terminus (TTF).

Usage : scripts/gen_font.py /chemin/vers/Terminus-Bold.ttf > src/trainer/font8x16.hpp
Terminus Font est sous licence SIL Open Font License 1.1.
"""
import sys
from PIL import Image, ImageDraw, ImageFont

font = ImageFont.truetype(sys.argv[1], 16)
cps = list(range(32, 127)) + list(range(161, 256)) + [
    0x0152, 0x0153, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026,
    0x2190, 0x2191, 0x2192, 0x2193, 0x2500, 0x2588, 0x25A0, 0x25B6, 0x2605, 0x266A, 0x266B]
print("// Fichier généré par scripts/gen_font.py - ne pas modifier à la main.")
print("// Glyphes 8x16 dérivés de Terminus Font (SIL Open Font License 1.1).")
print("#pragma once\n#include <cstdint>\n")
print("namespace font8x16 {")
print("struct Glyph {\n    uint16_t cp;\n    uint8_t rows[16];\n};")
print("inline constexpr Glyph kGlyphs[] = {")
def render(cp):
    img = Image.new("L", (8, 32), 0)
    ImageDraw.Draw(img).text((0, 0), chr(cp), font=font, fill=255)
    return [sum((0x80 >> x) for x in range(8) if img.getpixel((x, y)) >= 128) for y in range(32)]

glyphs = {cp: render(cp) for cp in cps}
tofu = render(0xFFFF)  # glyphe de remplacement : sert à écarter les caractères absents
glyphs = {cp: g for cp, g in glyphs.items() if g != tofu or cp == 0x25A0}
# Fenêtre verticale de 16 lignes contenant toute l'encre.
used = [y for g in glyphs.values() for y in range(32) if g[y]]
top = min(used)
assert max(used) - top < 16, (top, max(used))
n = 0
for cp, g in glyphs.items():
    rows = g[top:top + 16]
    if cp != 32 and not any(rows):
        continue
    print("    {0x%04X, {%s}}," % (cp, ", ".join("0x%02X" % r for r in rows)))
    n += 1
print("};")
print("inline constexpr int kGlyphCount = %d;" % n)
print("} // namespace font8x16")
