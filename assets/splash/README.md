# The community splash

`community.pcx` is the picture of the port's own start-up screen, which is off until
`community_splash` is set ([docs/MENU.md](../../docs/MENU.md#logo-screens)): the project's icon and
the project's name.

- **Source:** this project's own. `make_splash.py` draws it from the icon
  (`packaging/lba2cc.png`) and the name in Zilla Slab Bold ([assets/fonts](../fonts/README.md)).
  Nothing in it comes from the game's data, and the LBA 2 logo is not in it: that one is 2.21's,
  for the menu's title only ([assets/logo](../logo/README.md)).
- **How it is made:** `uvx --with pillow python make_splash.py`, which writes `community.pcx`.
- **Who uses it:** `SOURCES/COMMUNITY_SPLASH.CPP`. `cmake/gen_splash.cmake` turns the file into a
  table when CMake configures, so the program holds it, as long as the file is.

## Another picture

Any other in its place is shown after the next build. It has to be:

- a PCX of 640x480 in 256 colours, the format the 1997 screens were made in (most paint programs
  write it from an indexed picture);
- with black in entry 0 of its palette, the entry the GPU renderers see through;
- with the colour of the line of text in entry 255;
- plain from 384 to 430 pixels down, where the game writes that line, centred, in the player's
  language (`MENU_LABEL_COMMUNITY_PORT` in `SOURCES/MENU_LABELS.TSV`).

A larger screen shows it and its line as large as the other logos (`PictureSize`), in the middle,
with the colour of its first pixel, the top left one, all round it. The build refuses a file of
another size or kind, and `test_community_splash` one that breaks the rest.

## Licence

The GPL, as the rest of the repository.
