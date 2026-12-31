# Graphical quality options

Variables and locations that can be changed or exposed as options to improve graphical quality, increase details and effects, etc.

## Shipped options

All but the exterior and interior views, the picture size and the UI scale are off by default, so they render exactly as before until switched on; those four are on, and `gfx_fov 0`, `gfx_iso_view 0`, `gfx_picture_size 0` and `gfx_ui_scale 0` give the earlier picture. Three of them have a row in the Options → Display submenu (see [MENU.md](MENU.md)); perspective textures, the exterior and interior views, the picture size and the UI scale are listed in More options (Graphics); interior render scaling is read once at startup and stays environment-only. All of them can also be set from the console or the config file.

| Option | Menu row | Console | lba2.cfg | Environment | Values |
|--------|----------|---------|----------|-------------|--------|
| Texture filtering | Texture filter | `gfx_texfilter` | `TextureFilter` | `LBA2_TEXFILTER` | 0 off, 1 horizontal 2-tap, 2 bilinear 4-tap |
| Dithered shading | Dithered shading | `gfx_dither` | `DitherShading` | (none) | 0 off, 1 on |
| Perspective textures | (More options) | `gfx_perspective` | `PerspectiveTextures` | (none) | 0 as in 1997, 1 corrected for perspective |
| Present filter | Scaling | `gfx_presentfilter` | `PresentFilter` | `LBA2_PRESENT_FILTER` | 0 nearest, 1 linear, 2 pixelart |
| Exterior view | (More options) | `gfx_fov` | `ExteriorFov` | (none) | 0 the fixed focal, 1 keep the 1997 vertical view |
| Interior view | (More options) | `gfx_iso_view` | `InteriorView` | (none) | 0 the 1997 pixel scale, 1 keep the 1997 view, 2 the same in whole steps |
| Picture size | (More options) | `gfx_picture_size` | `PictureSize` | (none) | 0 original size, 1 fit to screen |
| UI scale | (More options) | `gfx_ui_scale` | `UiScale` | (none) | 0 original size, 1 grows with the screen |

The GPU renderers ([RENDERER.md](RENDERER.md)) have two options of their own, at the GL backend's original defaults (bilinear on; native 1×, the no-op tier). The GPU has no horizontal-only filter, so its texture filtering is a key of its own.

| Option | Console | lba2.cfg | Environment | Values |
|--------|---------|----------|-------------|--------|
| GPU texture filtering | `gpu_texfilter` | `GpuTexFilter` | (none) | 0 nearest, 1 bilinear |
| GPU render quality | `quality` | `RenderQuality` | (none) | 1 native, 2 2×, 4 4× |

**Texture filtering** smooths magnified texels on terrain, sea, and sky. The rasterizer works in palette indices, where averaging two entries is meaningless, so the blend is a precomputed table of the nearest palette index to each 25/50/75% RGB mix. Costs roughly 7% of frame time on terrain and 4% on a sea-heavy view at 1728x1080 with the 4-tap setting.

**Dithered shading** softens the 16-step banding of the original palette ramps on textured Gouraud surfaces outdoors: the ground, buildings and rocks. Where the light lies between two shade rows, a 4x4 ordered dither gives each row its share of the pixels, so the mean is the light's. Where it lies on a row, as on all evenly lit ground (its corners' light is a whole number of rows), the picture is the same as with the setting off. The pattern is there on slopes of light only. Blending two rows with the texture filter's table is no substitute: the palette has a colour between two neighbouring rows for about a third of them, so most of the bands stay. The setting is the software renderer's (`GTEX_ShadeRow` in [LIB386/pol_work/POLYGTEX.CPP](../LIB386/pol_work/POLYGTEX.CPP)). The 1997 game's own dithered polygon types, which the GPU renderers draw too, do not depend on it. Covered by `tests/texfilter`.

**Perspective textures** stops the textures of outdoor models from bending and sliding as the camera moves ([#735](https://github.com/LBALab/lba2-classic-community/issues/735)). Most textured polygons of the game's models are affine, types 8 to 15: the texture runs evenly over the screen inside each triangle, which is wrong as soon as one end is farther away than the other, so rows of bricks kink at the triangles' edges. The original's camera, high, far and mostly still, hides it; the Auto camera, lower, closer and moving every frame, does not, the Dome of the Slate's wall most of all. With the setting on, each of these polygons is drawn with its perspective twin, the type 8 higher, which the original has and uses for some 4,000 polygons of its islands. The swap is made at draw time in `EntityCreation` ([LIB386/OBJECT/AFF_OBJ.CPP](../LIB386/OBJECT/AFF_OBJ.CPP)), before the polygon reaches a filler or a GPU, so every renderer draws it. The setting only changes the picture, and a recording does not carry it.

- It covers every model drawn with the 3D projection: outdoors the buildings, objects and characters, and anywhere the models of the inventory, a found object and the credits. Rooms are isometric and have no perspective to correct. Environment-mapped polygons stay as they are, as their texture coordinates come from the normals.
- The ground is not covered: the terrain code draws its own polygons, affine too. It would be a second step.
- The perspective fillers have no dither, so types 11 and 15 become plain Gouraud, and the software renderer's texture filtering does not reach them.
- The cost in software is one division for every 16 pixels of a textured span. At 1280x720 that was 4 to 10% of the frame: 8.3 ms to 8.8 at the Dome, 15.7 to 16.4 on Citadel Island (cube 42), 15.3 to 16.9 at the School of Magic, on one desktop PC. A GPU renderer does it in its shader.

```
gfx_perspective 1
```

**Picture size** scales the 640x480 pictures shown with dialogue (the museum's cross-section of Twinsun, for one) and the slideshow's, and the logos at startup, to the largest size that fits the frame, without distortion or cropping. At original size they stay a centred 640x480 box. It is apart from Movie size, which is the 1997 game's own setting and only covers movies.

**UI scale** draws the dialogue and its choices, the inventory, the behaviour menu, the holomap and what play shows over the scene as large as the new menu is: twice its size at 1920x1080, 1.33 times at 1280x720. The letters keep the game's font, each of its pixels an exact square. A line holds fewer letters than it does unscaled, so a long text can take more pages. The objects in the inventory and Twinsen in the behaviour menu are 3D and drawn at the larger size, not enlarged from the small one. So are the holomap's globe, its arrows and Twinsen on it; its island maps are 640x480 pictures, enlarged, and so is the magic slate. Over the scene, that is the counters, the words and the speech bubble over a head, the item found or used, the behaviour's name, "Pause", and the radio portrait when the text is off. The end credits grow too: the text on the same canvas, the people with the height of the frame. The 1997 menu's own pages keep their size.

**Present filter** chooses the filter that stretches the finished frame to the window. Nearest is the original output, and it is uneven whenever the window is not a whole multiple of the resolution: 1728x1080 on a 3840x2400 display is 20/9, so a source pixel is two output pixels wide in one place and three in the next. Linear removes that by blurring everything, the HUD and text included. Pixelart keeps the inside of each pixel sharp and blends only the seam between two of them.

Interior render scaling relies on this same stretch to bring a divided interior back to the window, so the filter also decides how those rooms look.

Pixelart needs SDL 3.4 or newer; a build or a runtime older than that logs a warning and presents with nearest, and the setting is kept for a build that can do it. SDL's software renderer draws pixelart exactly as nearest, so it only shows on a GPU renderer. The console changes the mode on the frame being shown, which makes it the quickest way to compare:

```
gfx_presentfilter 2
```

`LBA2_PRESENT_FILTER` takes the names as well as the numbers, applies to one run and is not written to `lba2.cfg`. A value it does not know is reported in the log and ignored.

```
LBA2_PRESENT_FILTER=pixelart ./lba2cc
```

**Exterior view**, on by default, keeps the original's vertical field of view at any resolution. The exterior projection has one focal, `ChampX` / `ChampZ` = 600 ([SOURCES/3DEXT/VAR_EXT.CPP](../SOURCES/3DEXT/VAR_EXT.CPP)), at every resolution, so a pixel covers the same piece of the world at 1080 lines as at 480 and a taller frame shows more world rather than more detail: at 1920x1080 the view is about 116 by 84 degrees against the original's 56 by 44, with the extra height spent on sky and distant cube edges, and the hero a smaller part of the frame. With the setting on, the focal follows the height, `600 x h / 480` (`ExtFov_Focal` in [SOURCES/EXTFOV.H](../SOURCES/EXTFOV.H), set by `Init3DExtView` in [SOURCES/EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)): the frame shows the 1997 height of world, only the width grows with the aspect ratio (about 71 degrees at 16:9), and detail grows with the resolution, 2.25 times at 1080 lines. At 480 lines it changes nothing. Two things that compensated the taller view stand down with it: the near clip, which moves in with the height so the ground a taller frustum reaches is not culled, is back at its original value (`ExtFov_NearClip`); and the classic camera's off-screen margins, in pixels, follow the focal so the snap fires at the original distance from the edge (`ExtFov_Margin`). Covered by `tests/extfov`.

The setting is recorded: the original reads what is on screen (the lightning spell strikes the enemies drawn, a life script can test a drawn actor, the classic camera snaps on the hero's projected position), so the view decides game state at any height but 480. Sprites follow the focal like the geometry around them (`CalculeScaleFactorSprite` in [SOURCES/EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP)); so do the rain, its splashes, the particle dots and the stars of a hit, whose strokes keep their share of the frame (`ExtFov_StrokeNow` in [SOURCES/EXTFOV.H](../SOURCES/EXTFOV.H)): a streak of rain is 1 pixel wide at 480 lines and 2 at 1080, a particle 2 and 5. Whether a drop splashes is still decided by the one-pixel line, so the strokes change only the picture. Text and the HUD have a scale of their own, `gfx_ui_scale`. Covered by `tests/automation/test_effect_strokes.sh`. A change from the console or the menu sets the projection again in an exterior and redraws the frame. The four framing levers [WIDESCREEN.md](WIDESCREEN.md) weighs are unchanged by it, this is the fifth.

```
gfx_fov 1
```

**Interior view**, at 1 by default, does for interiors what the exterior view does outdoors. An interior is drawn at one pixel scale at every resolution (a brick is 48 pixels wide at 480 lines and at 1080), so a taller frame shows more of the room and more black around it. With the setting at 1 the iso view is scaled by `h / 480` (`IsoView_Scale` in [SOURCES/ISOVIEW.H](../SOURCES/ISOVIEW.H), set by `Init3DView` in [SOURCES/GAMEMENU.CPP](../SOURCES/GAMEMENU.CPP)), so the frame shows the 1997 height of room, 2.25 times larger at 1080 lines. 3D models are projected at that size and gain the detail; bricks, doors and the room's sprites are the 1997 pixel art enlarged, each screen pixel taking the one 1997 pixel it falls on, so neighbouring bricks meet exactly as they do at 480 lines. At 2 the scale is the whole number of 480-line steps, 2 at 1080, which keeps every 1997 pixel a square of whole pixels and shows a little more room than 1997. At 480 lines and below every value is the original, and off is byte-identical to the engine without the setting.

The scale is one global (`IsoScale`, [LIB386/H/3D/CAMERA.H](../LIB386/H/3D/CAMERA.H)) multiplied into the two iso projectors, the sphere radius and the brick lattice (`Map2Screen`); at 1.0 each is the original arithmetic, which the ASM equivalence tests pin. The pieces an interior frame is drawn from each take it at their own call site: bricks and the wall pasted back over an actor ([SOURCES/GRILLE.CPP](../SOURCES/GRILLE.CPP)), doors and goodies, fans and other animated sprites, extras such as the magic ball, particle dots, and the classic camera's off-screen margins. The behaviour menu's thumbnails keep the 1997 scale. The software room only, on either renderer: under `GpuScene` the room is the GPU's, which does not take the scale, and the view stays at the 1997 one. Recorded, for the exterior view's reason; a recording without the row replays at 0. A frame that redraws the whole room took about 10 ms at 1080 lines on an Apple Silicon Mac, the frames between about 2.5 ms. Covered by `tests/isoview`; [ISO_SPACE_AUDIT.md](ISO_SPACE_AUDIT.md) lists the constants it scales.

```
gfx_iso_view 0
```

## Ideas not yet wired up

- DetailLevel and Shadow are stored in lba2.cfg and exposed via the Options menu; see [CONFIG.md](CONFIG.md) for the full key list.
- `RAIN_RANGE` in `SOURCES/3DEXT/LINERAIN.ASM` controls how far the rain effect is drawn in the original ASM implementation.
- In the community build, the rain line routine is compiled from `SOURCES/3DEXT/LINERAIN.CPP` by default; the ASM file is kept for historical reference. If you want a user-facing option for rain draw distance in modern builds, consider wiring it through the C++ implementation rather than only tweaking the ASM constant.
