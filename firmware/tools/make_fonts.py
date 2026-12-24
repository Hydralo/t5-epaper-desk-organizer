"""Turns the Inter font into src/fonts.cpp: 16-level glyphs for the screen.

    pip install Pillow && python tools/make_fonts.py

Run it again only to add a size or characters.
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SIZES = [("Medium", 24), ("Medium", 26), ("Medium", 32),
         ("Bold", 24), ("Bold", 26), ("Bold", 28), ("Bold", 30), ("Bold", 32), ("Bold", 44), ("Bold", 120)]
CHARS = sorted(set(map(chr, range(0x20, 0x7F))) | set(map(chr, range(0xA0, 0x180))) | set(map(chr, range(0x410, 0x450)))
               | set("ЁёІіЇїЄєҐґЎў–—‘’“”„•…€№−"))
BIG_CHARS = "0123456789%"            # the 120 px size


def glyph(font, char):
    """(advance in 1/16 px, left, top above baseline, width, height, pixels)."""
    advance = round(font.getlength(char) * 16)
    x0, y0, x1, y1 = font.getbbox(char, anchor="ls")
    w, h = x1 - x0, y1 - y0
    if w <= 0 or h <= 0 or not char.strip():
        return advance, 0, 0, 0, 0, b""
    img = Image.new("L", (w, h))
    ImageDraw.Draw(img).text((-x0, -y0), char, font=font, fill=255, anchor="ls")
    px = [round(v / 17) for v in img.tobytes()]
    px += [0] * (len(px) % 2)
    return advance, x0, -y0, w, h, bytes(px[i] | px[i + 1] << 4 for i in range(0, len(px), 2))


def main():
    out = ['// Made by tools/make_fonts.py from Inter (SIL Open Font License). Do not edit.', '#include "fonts.h"', ""]
    for weight, size in SIZES:
        font = ImageFont.truetype(str(ROOT / "fonts" / f"Inter-{weight}.otf"), size)
        name = f"{weight.lower()}{size}"
        data, rows = b"", []
        for char in sorted(BIG_CHARS) if size == 120 else CHARS:
            advance, left, top, w, h, pixels = glyph(font, char)
            rows.append(f"    {{{ord(char)}, {len(data)}, {advance}, {left}, {top}, {w}, {h}}},")
            data += pixels
        out.append(f"static const uint8_t {name}Pixels[] = {{")
        out += ["    " + ",".join(map(str, data[i:i + 32])) + "," for i in range(0, len(data), 32)]
        out += ["};", f"static const Glyph {name}Glyphs[] = {{", *rows, "};",
                f"const Font {name} = {{{name}Glyphs, {len(rows)}, {name}Pixels}};", ""]
    (ROOT / "src" / "fonts.cpp").write_text("\n".join(out), "utf-8")


if __name__ == "__main__":
    main()
