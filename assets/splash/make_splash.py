#!/usr/bin/env python3
"""Draws community.pcx, the picture of the community splash screen: the project's icon coming
out of the dark, and the project's name under it in Zilla Slab Bold. Plain drawing and the
repository's own files; nothing of the game's.

    uvx --with pillow python assets/splash/make_splash.py [out.pcx]

What the game asks of the picture, and any other put in its place, is in README.md.
"""

import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ICON = os.path.join(HERE, "..", "..", "packaging", "lba2cc.png")
FONT = os.path.join(HERE, "..", "fonts", "ZillaSlab-Bold-CP850.ttf")

SIZE = (640, 480)
ICON_TOP = 44
NAME, NAME_PX, NAME_MIDDLE = "LBA2 Classic Community", 50, 338
NAME_TOP_COLOUR, NAME_BOTTOM_COLOUR = (255, 240, 150), (240, 176, 70)
LINE_COLOUR = (200, 200, 210)  # palette entry 255, the line the game writes
OVER = 4  # the name is drawn this much larger and brought down


def icon():
    """The icon, its corners and its grey backdrop fading out to black."""
    art = Image.open(ICON).convert("RGBA")
    w, h = art.size
    fade = Image.new("L", art.size, 0)
    ImageDraw.Draw(fade).rounded_rectangle((16, 16, w - 17, h - 17), 64, 255)
    fade = ImageChops.multiply(fade.filter(ImageFilter.GaussianBlur(10)), art.getchannel("A"))
    return art.convert("RGB"), fade


def name():
    """The name's letters as a mask, and their colour from top to bottom."""
    font = ImageFont.truetype(FONT, NAME_PX * OVER)
    x0, y0, x1, y1 = font.getbbox(NAME)
    big = Image.new("L", (x1 - x0, y1 - y0))
    ImageDraw.Draw(big).text((-x0, -y0), NAME, 255, font)
    mask = big.resize((big.width // OVER, big.height // OVER), Image.LANCZOS)
    ramp = Image.new("RGB", mask.size)
    for y in range(ramp.height):
        t = y / (ramp.height - 1)
        row = tuple(round(a + (b - a) * t) for a, b in zip(NAME_TOP_COLOUR, NAME_BOTTOM_COLOUR))
        ramp.paste(row, (0, y, ramp.width, y + 1))
    return ramp, mask


def indexed(picture):
    """256 colours: 0 black, 255 the line's, the rest the picture's, the most used first (the
    file's runs cost a byte more for an entry from 192 on)."""
    small = picture.quantize(254, Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE)
    palette = small.getpalette()
    colours = [tuple(palette[i * 3 : i * 3 + 3]) for i in range(len(palette) // 3)]
    used = [i for _, i in sorted(small.getcolors(), reverse=True)]
    order = [i for i in used if colours[i] != (0, 0, 0)]
    assert len(order) <= 254
    table = [0] * 256
    for to, i in enumerate(order):
        table[i] = to + 1
    out = small.point(table)
    entries = [(0, 0, 0)] + [colours[i] for i in order]
    entries += [(0, 0, 0)] * (255 - len(entries)) + [LINE_COLOUR]
    out.putpalette([v for c in entries for v in c])
    return out


def main():
    picture = Image.new("RGB", SIZE)
    art, fade = icon()
    picture.paste(art, ((SIZE[0] - art.width) // 2, ICON_TOP), fade)
    ramp, mask = name()
    picture.paste(ramp, ((SIZE[0] - mask.width) // 2, NAME_MIDDLE - mask.height // 2), mask)
    indexed(picture).save(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "community.pcx"))


if __name__ == "__main__":
    main()
