#!/usr/bin/env python3
"""Cuts Zilla Slab Bold down to what the menu can print: python3 make_subset.py <ZillaSlab-Bold.ttf>

Needs fonttools (uvx --with fonttools python make_subset.py ...). Keeps every CP850 letter and sign,
the text encoding of the game, with the kerning and the font's own copyright and licence texts; drops
the other letters and the hinting, which the menu's rasteriser does not read.
"""
import os
import sys

from fontTools import subset

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "ZillaSlab-Bold-CP850.ttf")

options = subset.Options()
options.hinting = False
options.layout_features = ["kern"]
options.name_IDs = ["*"]
options.recalc_timestamp = False
font = subset.load_font(sys.argv[1], options)
cut = subset.Subsetter(options)
cut.populate(unicodes=[ord(c) for c in bytes(range(32, 256)).decode("cp850")])
cut.subset(font)
subset.save_font(font, OUT, options)
print(OUT, os.path.getsize(OUT), "bytes")
