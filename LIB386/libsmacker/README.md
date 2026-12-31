# libsmacker

C library for decoding .smk Smacker Video files (as used in LBA2).

- **License:** GNU LGPL 2.1. See [COPYING.txt](COPYING.txt).
- **Origin:** [libsmacker](https://libsmacker.sourceforge.net/) by Greg Kennedy (and others).
- **Changed in this repository:** films can be streamed through callbacks (`smk_open_stream` in [smacker.c](smacker.c)), and `_smk_huff16_lookup` in [smk_hufftree.c](smk_hufftree.c) walks its tree in a loop and reads the bits itself, for speed. A damaged film ends in an error instead of a crash: the sizes a film gives for its picture, trees, frames, palette and sound are checked against the film and against their buffers, and the depth of a tree is bounded. `git log -- LIB386/libsmacker` has the details.

This replaces the proprietary RAD Game Tools Smacker SDK for video playback in the community build.
