# Zilla Slab Bold

`ZillaSlab-Bold-CP850.ttf` is the new menu's other font, the Font row's Zilla Slab Bold, cut down to
the letters and signs of CP850, the encoding of the game's text.

- **Source:** Zilla Slab 1.1 (2017), by Typotheque for Mozilla, copyright 2017 The Mozilla Foundation.
  The whole Bold face it was cut from has the SHA-256
  `4ec3a04a4eef37074b42ef542e4d874e13646668cfe65256e0bf100441cf8719`.
- **How it was cut:** `uvx --with fonttools python make_subset.py <ZillaSlab-Bold.ttf>`. The outlines,
  widths and kerning are the original's; the hinting, which the menu does not read, is gone. The line
  and block signs of CP850 are not in the face.
- **Who uses it:** `SOURCES/OPTIONS/OPTIONS_FONT.CPP`, through `LIB386/SVGA/stb_truetype.h`.
  `cmake/gen_font.cmake` turns it into a table when CMake configures, so the program holds it.

## Licence

SIL Open Font License 1.1, in `OFL.txt`, not the GPL that covers the rest of this repository. The
release packages carry that file as `ZillaSlab-OFL.txt`.
