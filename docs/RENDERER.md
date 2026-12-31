# GPU renderer

The hardware-accelerated render path for the 3D scene and the final composite.
It is an option under construction; the engine still draws with the software
renderer by default, and the GPU path is switched in with the `Renderer`
lba2.cfg key, the `renderer` console command, or More options' Graphics row
(the `gfx_renderer` cvar; see Status below).

## Where the behavior lives

`../LIB386/GPU/GPURENDERER.CPP` is the renderer's engine: it owns
every decision that is not drawing. It resolves each polygon type into a
`GpuDrawParams`, batches the packed vertices, decides when to flush
(z-buffer fill surfaces, CLUT/fog steps, offscreen-copy and high-Z passes,
frame end), reimplements the software fill fallbacks for the batches that
cannot take the GL path, uploads the textures on the same schedule the
reference GL driver did, and runs the present sequence and the readback
post-process (depth → `aZ` inverse, Y-flip, SSAA downsample, ARGB →
palette-index). The GL backend below appended exactly this work to its draw
loop; here it is explicit and testable.

A backend is a thin wire: `GpuRendererBackendGL` and
`GpuRendererBackendSDL3GPU` (20 operations each) implement the vtable in
`../LIB386/H/GPU/GPURENDERER_BACKEND.H`. A backend binds its target, uploads
the batch, sets the uniforms from the already-resolved `GpuDrawParams`, draws,
and composites the two framebuffers onto the window. It decides nothing.

## Backends

Where a backend lives depends on what it needs from the host. One that runs
on any host able to give it a surface sits beside the core in
`../LIB386/GPU/<NAME>/`, and the core names it in `Common_TableLookup`: the
GL backend, which loads every entry point through the platform's `gl` group.
One that exists on a single host is that platform backend's own, under
`../LIB386/PLATFORM/<host>/GPU/`, and the core asks the host for it through
`window.gpu_renderer`, which returns NULL where there is none: the SDL3 GPU
backend, which needs SDL's GPU device and window. That keeps SDL inside the
platform backends, as CODESTYLE.md's Layers section requires.

The shaders live at the backend that needs them. The SDL3 GPU backend
compiles and cross-compiles its GLSL 450 sources in
`../LIB386/PLATFORM/SDL3/GPU/SHADERS/*.glsl`.

- **OpenGL / GLES 2.0** (`../LIB386/GPU/GL/RENDER_GL.CPP`) is functional. It
  carries its shaders inline and picks the dialect at build time: `USE_GLES2`
  (defined by CMake for Android) selects the `#version 100` GLES header set,
  desktop keeps the `#version 110` GL 2.1 one. The source itself names no
  platform, so desktop and Android share the draw code. It includes no system
  GL header and links no GL library: `../LIB386/GPU/GL/GL_API.H` declares the
  GL 2.1 / GLES 2.0 subset it uses, and every entry point, GL 1.1's included,
  is loaded from the context through the platform's `gl` group (see Platform
  layer below), which also serves Windows, whose system GL library exports
  only GL 1.1. Under the GLES dialect the platform's OpenGL surface asks for
  an ES 2.0 context (`../LIB386/PLATFORM/SDL3/WINDOW.CPP`) — a desktop
  compatibility profile has no EGL config behind it on Android, so the
  request itself is what makes the backend creatable there — and the
  fragment shaders take `highp` where the driver offers it, because mediump is fp16 on real mobile GPUs and fp16
  atlas coordinates quantise to whole texels. Two GLES 2.0 gaps are probed
  per context and each has a CPU-side substitute rather than a failed frame:
  a driver with no BGRA texel source (`GL_EXT_texture_format_BGRA8888`)
  swizzles the palette and present rows to RGBA, and one with no unpack row
  stride (`GL_EXT_unpack_subimage`) repacks them tight. Two more have none —
  GLES `glReadPixels` and `glCopyTexSubImage2D` read colour only — so the
  backend offers no depth readback (the engine keeps the software Z-buffer)
  and allocates no terrain depth snapshot (restore never sampled it). The
  same dialect builds on a desktop host with `-DLBA2_GLES2=ON`, where an EGL
  context runs the exact code Android does. Each batch's vertices reach the
  draw as a client array, which the driver copies at the draw. A frame has
  thousands of small batches, and rewriting one vertex buffer for each made
  the driver wait for the previous draw every time: on macOS that was most of
  the frame, and a new buffer per batch instead cost the NVIDIA and Adreno
  drivers more than it saved.
- **SDL3 GPU** (`../LIB386/PLATFORM/SDL3/GPU/`) is the SDL3 platform's own
  GPU renderer, so it is built only with `PLATFORM_BACKEND=sdl3` and the
  engine reaches it through `g_platform.window.gpu_renderer()`, never by
  name. It filters the shared sources and
  cross-compiles them to SPIR-V and (with shadercross/spirv-cross + dxc)
  MSL/DXIL at build time; a device selects its format at runtime and builds
  the CLUT and present pipelines from it. It runs the same draw path as GL
  with two API differences: SDL3 GPU has no 16-bit integer vertex formats, so
  the packed `GpuVertex` is repacked to the float layout the shared
  shaders declare, and it has no separate swap call, so one command buffer per
  host frame carries the target draws, the texture uploads and the swapchain
  composite, submitting when the overlay quad is drawn. The frame's vertices
  accumulate in one arena and are replayed in a single render pass per texture
  change, so a frame does not reallocate its vertex buffer per batch. It is
  harmless without the translators, and fails at configure time on Apple, where
  Metal is the only driver.

## Build

`gpur` (the common layer) and `gly` (OpenGL) are always built and linked
into the engine. With `-DGPURENDERER=ON` (default) they compile with
`USE_GPURENDERER`, the real renderer, and a third archive, `gs3` (SDL3 GPU),
goes into the SDL3 `lba2_platform`, which hands it out through
`window.gpu_renderer`. With `OFF` they compile the `GpuRenderer_*` stubs
instead, so a caller links either way, and there is no `gs3`. The engine
compiles its own GPU parts (the boot path, the renderer switch, the terrain
call sites) under `USE_GPURENDERER` too. No target links a GL library: the
GL backend loads its entry points from the context, and on Windows CMake
gives it the `__stdcall` convention those entry points use
(`LBA2_GL_APIENTRY`).

Which shader formats that build embeds depends on what the configure finds:
[../LIB386/PLATFORM/SDL3/GPU/CMakeLists.txt](../LIB386/PLATFORM/SDL3/GPU/CMakeLists.txt) writes
`sdl3gpu_shader_formats.h`, and the device-create mask plus the shader table
are built from it. SPIR-V wherever a GLSL compiler exists, MSL wherever a
SPIR-V cross-compiler exists as well, DXIL on Windows only when `dxc` or
SDL_shadercross is available. The configure warns rather than fails when they
are missing — the exception is Apple, where no MSL means no backend can run at
all — so every CI leg asserts the generated header instead of trusting the
build to have noticed. The per-platform installs and the `dxc` pin live in
[TOOLING.md](TOOLING.md#sdl3-gpu-shaders).

On Windows the backend asks SDL for D3D12 by name first, since SDL left to
choose probes Metal, Vulkan, D3D12 in that order and a build offering SPIR-V
would run on Vulkan wherever a driver exists. A Windows build embeds SPIR-V
as well as DXIL, so a machine whose D3D12 refuses the device still gets
Vulkan, and a build with no `dxc` runs on Vulkan alone.

## Platform layer

The renderers reach the window only through the platform contract
([PLATFORM.H](../LIB386/H/PLATFORM/PLATFORM.H), see
[PLATFORM_ABSTRACTION.md](PLATFORM_ABSTRACTION.md)), so no SDL header or call
appears outside `../LIB386/PLATFORM/`:

- **Surfaces.** A window carries one `PlatformSurfaceKind`: software (the
  platform's own `window.present`), OpenGL (a context the GL backend draws
  through) or GPU device (a bare window the platform's own GPU renderer
  claims). The three cannot share a window — the software present needs the
  host's renderer, a GL context a window made for OpenGL, and an SDL3 GPU
  device refuses a window that carries either — so `window.set_surface`
  remakes the native window, keeping its windowed place and size, fullscreen
  state, title, and the relative mouse, grab and text input set on it.
  Called before the window exists it picks the surface the window is created
  with. A host that cannot make the surface returns false with an error and
  leaves a software one, and a window created for a surface the host cannot
  make comes up software; the null, SDL2 and UWP platforms make only software
  surfaces. The engine reaches it through `Window_SetSurface` and
  `Window_Surface` (`../LIB386/SYSTEM/WINDOW.CPP`); `Renderer_SurfaceFor`
  (`../SOURCES/RENDER_SWITCH.CPP`) names each backend's surface.
- **GL context.** The `gl` group (`create_context`, `make_current`,
  `proc_address`, `swap`, `set_swap_interval`, `destroy_context`) runs the
  context on an OpenGL surface, behind the `Window_CreateGLContext` /
  `Window_GLProcAddress` / `Window_GL_SwapWindow` facades. Its dialect,
  GLES 2.0 or GL 2.1, is the build's `USE_GLES2`, which CMake gives both the
  GL backend and the SDL3 platform.
- **Drawable size and letterbox.** A GPU backend's viewport is in drawable
  pixels (`window.drawable_size`, larger than the window's size on a
  high-density display). Both backends place the frame in it with
  `Platform_Letterbox` (`../LIB386/H/PLATFORM/LETTERBOX.H`), the rectangle
  the SDL3 platform also maps mouse and finger positions through on a GPU
  surface, in the same drawable pixels.
- **Vsync.** `Window_SetVSync` keeps the wanted state and hands it to the
  renderer's setter (`Window_SetGpuVSyncHook`), at once and whenever a
  renderer registers, so the config's choice at boot and a renderer switch
  both keep it.

## How the engine plugs in

The game never calls the renderer directly; three seams keep the software
path untouched and the ASM equivalence tests free of GPU dependencies:

- **Polygon intercept** — `Fill_Poly` (`../LIB386/pol_work/POLY.CPP`) calls an
  optional hook (`Fill_Poly_SetHook`, default NULL) with the raw polygon
  arguments. `GpuRenderer_Init` registers `GpuRenderer_RenderTriangleList`, so
  every polygon the software rasterizer would draw is offered to the GPU path.
  A non-zero return means the hook consumed the polygon and the software fill
  does not run for it; zero leaves the polygon to the software path. The
  covered types are consumed; outside the engine's 3D pass (menus, holomap,
  NZW before the first terrain pass) body polys still fall back, so the
  software Log supplies what the GPU declines.
- **3D pass** — while `AffScene` (`../SOURCES/OBJECT.CPP`) displays an
  exterior body — or, with `GpuScene` on, an interior body — it opens
  `GpuRenderer_Begin3DPass` / `_End3DPass` around `ObjectDisplay` (and the
  dart body draw). While open,   `GpuRenderer_RenderTriangleList` accepts
  non-Z-buffered body polys instead of declining them: they batch into the
  offscreen target with the rules types 0-15 already resolve to — `GEQUAL`
  depth-test against the terrain (exterior) or, interior under `GpuScene`,
  no depth at all (`GpuRenderer_SetSceneInterior` forces depth-test/write
  off because `TYPE_ISO` leaves `Pt_ZO` alone and would otherwise
  GEQUAL-test garbage against brick-written depth; front-wall re-blits still
  land in the Log), no depth-write, painter order from the software sort — so
  bodies render at the target's render-scaled resolution. The intake gate
  keys on FBO content: `s_fboHasTerrain` (exterior terrain depth, armed by
  `GpuRenderer_ClearFBO`) or its interior sibling `s_fboHasRoom` (set when
  `GpuRenderer_DrawBrick` enqueues a room quad). `GetZO3`/`GetZO4`
  (`../LIB386/OBJECT/AFF_OBJ.CPP`) fill the body clip-Z while the pass is
  open (`Fill_Flag_3DPass`, set only by the renderer, so equivalence tests
  and every other `ObjectDisplay` caller — menus' spinning models, holomap,
  credits — keep the software Log path).
- **Present seam** — `PresentFrame` (`../LIB386/SVGA/SDL.CPP`) hands its
  frame to the renderer (`SetGpuPresentHooks`, default NULL) instead of the
  platform's `window.present` while a backend is active. The hand-off is
  `Phys` as R8 palette indices (`GpuRenderer_Present(indexed=TRUE)`): the
  present shader resolves colour through the LUT, so the CPU does not convert
  the frame to ARGB. Only when an overlay — the console, a screenshot, the
  touch controls — has to draw on the frame does `PresentFrameGpu` convert it
  into an ARGB buffer of its own, palette index 0 see-through, run the
  overlays on it and hand that over instead. `GL_GetPaletteLUT` exports the
  same 256-entry ARGB table, from the palette the frame is shown with, so
  GPU-drawn content and the overlay always agree. The software present asks
  the same question: a frame with an overlay is put together in the present's
  own memory and uploaded, since an overlay reads the pixels under it and a
  locked texture is slow to read on Direct3D 11, 12 and Vulkan.
  Work that needs no pixels (`SetPresentServiceCallback`: the `--listen` poll,
  the mouse capture) runs before either hand-off, so a renderer switch it
  makes takes that frame. A window resize presents the last frame again,
  since a paused screen may not present for a while.
- **Atlas signal** — `AtlasTextureDirty` is raised by `DoTextureAnimation`
  (`../SOURCES/ANIMTEX.CPP`) whenever animated texture pages are baked in
  place, so the renderer re-uploads the atlas page it mirrored.
- **Depth readback** — `AffScene` (`../SOURCES/OBJECT.CPP`, `AFF_ALL`) calls
  `GpuRenderer_ReadbackDepthBuffer` after the exterior terrain pass to refill
  `PtrZBuffer` from the offscreen target. Content that stays in `Log` —
  sprites, 2D effects — still re-applies terrain occlusion with
  `ZBufBoxOverWrite2`
  (`../SOURCES/3DEXT/BOXZBUF.CPP`), which reads that depth; without the readback
  it holds nothing from the GPU-drawn terrain. Where terrain is in front,
  `ZBufBoxOverWrite2` writes colour 0, which the present composite blends
  transparent over the same target's terrain, so no colour readback is needed. (With `GpuScene`, world sprites and exterior flow particles are in the offscreen target and test its depth directly, so they drop out of this consumer list; `LineRain` still reads the readback depth directly.)
  Bodies in the 3D pass skip that step: the GPU `GEQUAL` test against the
  target's own depth does their terrain occlusion directly.
  The call is gated on `CubeMode == CUBE_EXTERIEUR`: interior cubes reuse
  `PtrZBuffer`'s backing store for `BufCube`/`BufferBrick` and draw through
  `DrawOverBrick`. OpenGL reads depth directly; SDL3 GPU downloads its
  `D16_UNORM` depth texture, reverses its top-down rows to the bottom-up order
  the common layer expects, and hands the samples over as they are: both
  backends store depth as 1 - aZ/65535 over their whole range, so the common
  inverse is aZ = 65535 - depth for either.
- **Exterior Log clear** — software `ClsTerrainZBuf`
  (`../SOURCES/3DEXT/TERRAIN.CPP`) fills `Log` with `FogCoul` so sky gaps show
  the fog colour. With a GPU backend active the terrain lives in the offscreen
  target, and only palette index 0 is transparent in the present composite:
  a `FogCoul` fill of `Log` would paint an opaque overlay over that target and
  hide the 3D scene. The same routine therefore clears `Log` to index 0 while a
  backend is live (unless `GpuRenderer_GetSoftwarePolys()` is set — a
  one-shot Screen-plate pass, which takes the `FogCoul` fill so the plate starts
  from the fog colour, not zeros), so the composite shows the GPU frame (HUD
  and sprites drawn into `Log` afterward still paint over it). The offscreen
  target itself is cleared to the scene `FogCoul` RGB
  (`GpuRenderer_SetSceneClearIndex` from `RefreshGrille`,
  `../SOURCES/INTEXT.CPP`) so pixels the GPU never covers — outside the drawn
  horizon, above the sky strip — match the software fill rather than black.
  Interior passes palette index 0, the software default.
- **Software-plate pass** — `GpuRenderer_SetSoftwarePolys(enabled)`
  (`../LIB386/H/GPU/GPURENDERER.H`) forces `Fill_Poly`'s hook to yield so a
  one-shot pass rasterizes into Log palette indices while the backend stays
  active (resets on Init/Shutdown). Used by the exterior inventory plate
  (`AffGrilleExt_BuildScreenPlate`, `../SOURCES/EXTFUNC.CPP`): after exterior
  `AFF_ALL` ends with `CopyScreen(Log, Screen)` while Log was cleared for the
  FBO composite, Screen holds zeros and `OpenInventory`'s
  `CopyScreen(Screen, Log)` would feed `ShadeBoxBlk` empty indices — the wheel
  would darken to a flat shade instead of the scene. The plate rebuilds Screen
  once (gated on backend active, exterior cube, not the cleanroom
  `--black-bg` golden), clears Log for the present composite, then the modal
  shades the real plate. The interior room plate
  (`AffGrille_BuildScreenPlate`, `../SOURCES/GRILLE.CPP`) needs no yield
  of its own — `s_swPlateBricks` forces AffGraph, which never enters
  `Fill_Poly` — and `AFF_ALL` builds it in place of mirroring `Log` (see
  the `GpuScene` Log/Screen rules below), so beyond that frame only the
  inventory wheel and the behaviour (CTRL) modal (`MenuComportement`,
  `../SOURCES/COMPORTE.CPP`) rebuild into `Screen`, each on open
  (exterior terrain plate, interior room plate under
  `GpuRenderer_IsSceneInterior()`, both skipped for the cleanroom
  `--black-bg` golden) then `CopyScreen(Screen, Log)`, so
  `BackupScreen(TRUE)` cannot paste zeros over the plate before the shade
  runs.
- **Clip-window scissor** — software `Fill_Poly` rasterizes only inside
  `ClipXMin..ClipYMax` (cinema bars, dialogue windows, `AFF_ALL_FLIP`
  unsetting the clip window). The GPU intake runs before that screen-space
  clip, so each batch carries the live window in `GpuDrawParams` and the
  backends scissor to the same rect (GL bottom-left Y-flip; SDL3 top-left),
  scaled through `screenScale` into target pixels.
- **Terrain/room snapshot/restore** — a camera cut (`AFF_OBJETS` in
  `AffScene`, `../SOURCES/OBJECT.CPP`) redraws only the flagged bodies and
  never the terrain (or, with `GpuScene`, the room); the offscreen target
  keeps the previous frame's colour and depth so the scene does not wipe to
  black, but that also keeps the previous frame's shadow spans, NZW animated
  polys and body paint, which re-stamp the same pixels into trails —
  `BoxClean` restores only the `Log` buffer. At the end of the exterior
  terrain pass — or, with `GpuScene`, the interior room pass —
  `GpuRenderer_SnapshotTerrain` copies the whole target into a persistent
  terrain target; at the head of each `AFF_OBJETS` frame under the same gate
  `GpuRenderer_RestoreTerrain` repaints it, before `DrawAnimatedPolys`
  (exterior: so that frame's animated polys land over the scrubbed terrain,
  mirroring software `BoxClean` + `DrawAnimatedPolys`; interior: no
  `DrawAnimatedPolys` — that path is exterior NZW), erasing the trails
  before the flagged-body pass draws. Depth is never written between the two
  calls — the NZW, shadow and body paths have depth-write off — so the
  restore repaints colour only and the `GEQUAL` depth tests keep working.
  Both are gated on the backend being active, and on
  `CubeMode == CUBE_EXTERIEUR` or (`GpuScene` and `CubeMode ==
  CUBE_INTERIEUR`). No `ReadbackDepthBuffer` runs for the interior: its
  depth stays on the CPU in `PtrZBuffer`. GL stores the copy with
  `glCopyTexSubImage2D` (colour + depth textures); SDL3 GPU replays it with
  texture-to-texture copies in one copy pass (`SDL_CopyGPUTextureToTexture`).
- **Scene shadows** — the software path darkens `Log` through `ShadeBoxBlk`
  (`../SOURCES/FLOW_A.ASM`), but the exterior terrain is in the offscreen
  target, not `Log`, so there is nothing under the shadow to darken: index-0
  pixels would map to an opaque colour and the shadow would paint over the
  model. `DrawShadow` (`../SOURCES/BEZIER.CPP`) therefore hands its
  per-scanline spans to `GpuRenderer_ShadowBegin` / `_ShadowSpan` / `_ShadowEnd`
  when a backend is active and `CubeMode == CUBE_EXTERIEUR`; the common layer
  replays them as flat-black quads alpha-blended over the target, drawn at
  shadow time before the model, so painter's order keeps the shadow over the
  terrain and under the model. The alpha is the average luminance loss of the
  same CLUT row `ShadeBoxBlk` would use (`(15 - level)*256` of the current
  gouraud block, matched through the palette LUT) rather than a fixed
  `level/15`, so the two paths agree per palette and per fog level. Each span
  quad carries the shadow's ground-plane clip-Z, taken by `ProjectShadowExt`
  as the nearest of the four footprint corners — the minimum in `GET_ZO`
  space, where smaller is nearer, in the same space the terrain tiles
  carry — and depth-tests `GEQUAL/GREATER_OR_EQUAL` against the
  `D16` target the terrain pass left behind: terrain nearer than the nearest
  corner — a risen ridge or wall between camera and object — culls the shadow,
  mirroring the software `DrawRecover` occlusion, while the footprint's own
  ground never fails the test, so the shadow paints whole; depth-write stays
  off so later blends survive. Interior cubes and menus keep `ShadeBoxBlk`,
  since their terrain is drawn into `Log`. With `GpuScene` on, interiors
  split the darken: the room lives in the offscreen target, so
  `DrawShadow` (`../SOURCES/BEZIER.CPP`) opens `GpuRenderer_ShadowBeginFlat`
  (same CLUT-derived alpha, depth-test off — the interior FBO has no
  terrain depth to test) for the FBO spans, while `ShadeBoxBlkOverlay`
  (`../SOURCES/FLOW_A.CPP`) keeps darkening non-zero actor/HUD pixels
  still sitting in the Log overlay; index 0 is the overlay's transparent
  hole and is left alone so the FBO shows through (plain `ShadeBoxBlk`
  would map 0 through `clut[0]`, an opaque shade colour, painting the
  shadow span as solid holes over the room and body). Each buffer
  receives the darken its own pixels received when they shared one
  buffer.

- **`GpuScene` and the interior brick grid.** cfg key `GpuScene`, cvar
  `gpuscene`, default 0. With the flag on and a backend active, the base
  brick blits in `AffBrickBlock` / `AffBrickBlockOnly` go through
  `GpuRenderer_DrawBrick`: COMMON shelf-packs the cube's `BufferBrick`
  bank into one RG8 page (R = palette index, G = valid; AffGraph RLE skips
  leave G = 0 so the shader discards and the FBO keeps what was there),
  batches quads as polyMode 7 (nearest, no light), and each
  backend samples that page through `uAtlas` when polyMode is 7
  (`TexUpdateBricks` on the vtable; GL uses LUMINANCE_ALPHA, SDL3 GPU
  uses R8G8_UNORM). Each quad carries `GpuRenderer_IsoWorldZO(x,y,z)` —
  the fixed iso camera's `x+z` depth axis inverted into aZ — on all six
  vertices; while `GpuRenderer_SetSceneInterior` marks the cube interior
  (set from `CubeMode` in `RefreshGrille` beside the scene clear index),
  those quads depth-test `GEQUAL` and depth-write, so the nearer brick
  wins regardless of grid draw order and later sprites can test against
  the nearest room surface. Interior body/NZW batches under the same
  mark force depth-test and depth-write off (`TYPE_ISO` leaves `Pt_ZO`
  untouched; the front-wall re-blit pasted into the `Log` above them
  remains the body occlusion).
  Exterior keeps the terrain-only depth scheme and never draws brick
  quads. `InitGrille` calls `GpuRenderer_SetBrickBank` after
  `LoadUsedBrick`; `FreeGrille` passes NULL. Successful enqueues arm
  `s_fboHasRoom` (cleared by `GpuRenderer_ClearFBO` and the lifecycle
  resets), the interior half of the body/NZW intake gate. With the flag
  off, or on the software path, every hook falls through to `AffGraph`
  unchanged. With the flag on, interior bodies and the 3D pass join the
  FBO (see 3D pass above), while the front-wall re-blit, Z-masks and HUD
  stay in the Log.

  Two Log/Screen rules keep that split correct. The re-blit is a
  `CopyMask` paste: `DrawOverBrick`, `DrawOverBrick3` and
  `DrawOverBrickCage` all funnel through `ReBlitOverActorBrick`
  (`../SOURCES/GRILLE.CPP`), which copies wall pixels **from `Screen`**
  into `Log` over the body — and over any sprite the same frames drew
  there, so the wall sits in front of both, exactly as in software. `BufferMaskBrick` gates which texels the paste writes and
  `Screen` supplies the composited room, so where two bricks overlap on
  screen the plate holds the depth-winning neighbour rather than the
  re-blit brick's own spans. `Screen` therefore has to hold that plate:
  with the flag on `Cls` leaves `Log` empty while `RefreshGrille` paints
  only the FBO, so `AFF_ALL` calls
  [`AffGrille_BuildScreenPlate`](../SOURCES/GRILLE.CPP) — one forced
  `AffGraph` pass under `GpuRenderer_IsSceneInterior()` — instead of the
  `CopyScreen(Log, Screen)` mirror the exterior path runs, and the two 2D
  modals that shade through `Screen` rebuild a plate on demand when they
  cannot take a copy of the scene (`AffGrille_BuildScreenPlate` from the
  inventory wheel and the behaviour modal, each gated on the same interior
  rule; see the composite rules under Status). And `BoxClean` /
  `DefaultBoxOneClean` restores `Screen`→`Log` by default, which would
  paint that plate over FBO bodies in the dirty regions — `AffScene` sets
  `BoxOneClean` to `DefaultBoxOneClear` (clear to 0) under the same
  interior rule (to the copy of the scene while a 2D modal holds one),
  back to the default otherwise, so mid-dialog `BoxClean` callers inherit
  it. The clear costs `OBJ_BACKGROUND` objects their
  baked copy — `AFF_OBJETS` skips them in software because `BoxClean`
  restores what `AFF_ALL` baked — so under the same interior rule
  `AffScene` draws them like any other object. All of it is dead with the
  flag off.

- **`GpuScene` and opaque world sprites.** With the flag on, the three
  world-sprite sites in `AffOneObject` (`../SOURCES/OBJECT.CPP` —
  `TYPE_OBJ_SPRITE`, `TYPE_OBJ_ANIM_3DS`, and the opaque branch of
  `TYPE_EXTRA`) try `GpuRenderer_DrawSprite` first: COMMON shelf-packs
  that HQR entry into a separate RG8 page (same layout as the brick atlas;
  raw sprites encode color 0 as G = 0) and submits a polyMode-7 quad with
  `spriteAtlas = 1`, so the backend binds the sprite texture through
  `TexUpdateSprites`. Interior quads take no depth-test/write — software
  `AffGraph` never Z-tests, iso floor tiles under a standing sprite would
  fail `GEQUAL` against brick depth, and front-wall occlusion is already
  `DrawRecover3`'s re-blit into Log. Exterior quads depth-test `GEQUAL`
  with no depth-write against terrain depth (re-rotate the world point and
  stamp `GET_ZO(CameraZr - Z0)`). On success the clipped
  opaque footprint in Log is punched to palette index 0 so the present
  composite shows the FBO quad; interior still runs `DrawRecover3` for the
  front-wall re-blit. Scaled raw draws — `ScaleFactorSprite != 65536`, which
  is what `CalculeScaleFactorSprite` (`../SOURCES/EXTFUNC.CPP`) hands every
  exterior raw world sprite and most opaque `TYPE_EXTRA` sprites — take
  `GpuRenderer_DrawScaleSprite` instead of declining: `GpuBlend_Walk`
  reproduces `ScaleSprite`'s 16.16 sampling and `Screen*` publication into a
  scratch buffer (the walk is the software walk's line-for-line mirror,
  host-tested byte for byte against `ScaleSpriteTransp` in
  `tests/gpu_blend_walk`, which is ASM-anchored; `ScaleSprite` itself is
  ASM-anchored by `tests/SVGA/test_scalespi`), the walked rect is
  shelf-packed into the sprite page (R = walked source index, G = index != 0),
  and the quad batches exactly like `DrawSprite`'s — same interior/exterior
  depth rules — so terrain occlusion is the FBO `GEQUAL` test rather than a
  `ZBufBoxOverWrite2` pass over the Log footprint, which is punched only
  where the walk wrote a non-zero texel. HUD sites stay software; the
  `EXTRA_TRANSPARENT` branch takes the GPU path below.

- **`GpuScene` and blend sprites.** The `EXTRA_TRANSPARENT` branch of
  `AffOneObject` (`../SOURCES/OBJECT.CPP`) tries `GpuRenderer_DrawBlendSprite`
  first and falls back to software with `Log` untouched when it declines
  (no backend, no walk, or a failed scene copy). `GpuBlend_Walk` — host-tested
  byte-for-byte against the software walk (`tests/gpu_blend_walk`) —
  reproduces the source indices `ScaleSpriteTransp` would read, and the pack
  captures each rect texel's live `Log` index beside it. The backend uploads
  a rect-sized source/Log page (GL: `GL_LUMINANCE_ALPHA`, with unpack
  alignment forced to 1 so odd rect widths keep their rows; SDL3 GPU:
  tightly packed `R8G8`), the 256×256 `PtrTransPal` table, and a rect copy of
  the scene colour whose alpha byte is the destination palette index; only
  after that copy succeeds is the rect's `Log` footprint punched to index 0
  where the sprite writes, so the present shows the FBO result through the
  same overlay hole `Common_PunchSpriteLog` opens for opaque sprites. The
  mode-8 fragment (`clut.frag.glsl`) discards source index 0, lets the `Log`
  byte win over the scene alpha where the software path reads `Log`, looks
  the table up as row = source / column = destination, and writes the result
  index into the colour's alpha so the next blend sprite composes on top of
  it. Draws replace colour and alpha outright (`blend = 0`) with no
  depth-test or depth-write: software composes into `Log` unconditionally,
  and `DrawRecover3` never follows a blend sprite (the sentinel bounds leave
  the clip window empty after the caller's `SetClip`). The GL clip scissor
  floors its low edge and ceils its high edge when it maps an engine clip
  window through `screenScale`: a truncated edge dropped the top device row
  of any window whose mapped height landed off-integer, which is every blend
  rect — the topmost row of every blend sprite went undrawn until the
  rounding was fixed.

- **`GpuScene` and flow particles.** With the flag on and a backend live,
  `AffParticleFlow` (`../SOURCES/FLOW.CPP`) defers its exterior dots: each
  projected dot collects its screen position and colour, and after the loop
  the batch draws them one `GpuRenderer_DrawFlowDot` at a time. The depth
  each dot faces is `ZBufBoxOverWrite2`'s row-constant test over the flow's
  bounding box — `GetRecoverDepth` (the z0/z1 prelude `DrawRecover` already
  had, now its own function in `../SOURCES/INTEXT.CPP`) expanded with the
  software sweep's `Fill_ZBuffer_Factor`, `IncZ` across the published
  `ScreenYMin..ScreenYMax` bounds and `>>16` — so every dot row carries its
  own `zoTop`/`zoBot` and the dot is submitted as two row quads: a single
  quad would interpolate depth diagonally where the software test is
  constant per scanline row, and the two disagree at the box edge. Each dot
  shelf-packs a 2×2 texel pair into the sprite page (R = palette index,
  G = index != 0, so colour 0 still punches as a hole), batches as an
  opaque sprite (exterior `GEQUAL` against terrain depth, no depth-write)
  and punches the same 2×2 `Log` footprint `BoxFlow` would, so the present
  shows the FBO dot through the overlay hole. The object's `DrawRecover`
  box still runs — its `BoxMovingAdd` dirty-box contract does not depend on
  the dots. A dot `BoxFlow`'s clip would have rejected is consumed at that
  same test; an atlas shelf with no room falls back to software `BoxFlow`.
  Interior cubes under the flag draw immediately (`GpuRenderer_DrawFlowDot`
  with `zo` 0, which passes every `GEQUAL` test, same fallback), and with
  the flag off the hook declines so the dot takes `BoxFlow` exactly as
  before.

- **`GpuScene` and HUD text.** With the flag on and a backend live, the
  `AffScene` incrust loop's text sites (`INCRUST_NUM`, `INCRUST_TEXT`'s
  shadow + colour, `INCRUST_SYS_TEXT`, `INCRUST_CMPT` in
  `../SOURCES/OBJECT.CPP`) and `DrawBulle` (`../SOURCES/INCRUST.CPP`) try
  `TryGpuIncrustText` first and fall back to `Font` when it returns 0;
  `GpuRenderer_DrawHudText` (`../LIB386/GPU/GPURENDERER.CPP`)
  mirrors `Font` / `AffMask` / `ClippingMask` — a cursor walk for ink
  bounds and the `Screen*` publication a visible glyph leaves behind (a
  fully outside glyph leaves the previous publication, spaces advance by
  `InterSpace`), then each glyph's RLE decoded into one shelf-reserved
  sprite page (R = `ColMask`, G = 1 on written texels; the slot is zeroed
  first so a stale texel can never punch) and batched as an opaque sprite
  at `ZO` 0: exterior `GEQUAL` passes at the nearest depth with no
  depth-write, interior takes no test, so terrain and room never
  Z-occlude a HUD glyph. Only G = 1 texels inside clip ∩ bounds punch the
  `Log`, so the present shows the FBO glyph through the same hole
  software left. It returns 1 when consumed — spaces-only and fully
  clipped strings count, where `Font` would have drawn nothing — and 0
  otherwise (an atlas shelf with no room is one such 0), which is the
  fallback signal. The `INCRUST_SPRITE` `PtrAffGraph` site and `DrawBulle`
  take `TryGpuIncrustSprite` the same way: `sprite >= 100` reads the
  goodies bank (`HQRPtrSprite`, AffGraph RLE) and anything else the raw
  bank, exactly as `PtrAffGraph` splits them, with
  `ScaleFactorSprite != DEF_SCALE_FACTOR` routing through
  `GpuRenderer_DrawScaleSprite`. Both helpers decline with the flag off,
  with no backend live, or while a modal overlay rect is pinned
  (`GpuRenderer_IsOverlayOpaque` mirrors the present shader's
  `uOpaqueRect` test — the index-0-as-opaque-black rule inside the pinned
  rect would surface the punch as black instead of the glyph). Text that
  never passes through the incrust loop — the game menu's rows, the
  dialogue, the pause menu, the inventory and behaviour plates — stays in
  the Log.

Init (`GpuRenderer_Init` after `InitGraphics` in `../SOURCES/INITADEL.C`,
through `Renderer_InitBootBackend` in `../SOURCES/RENDER_SWITCH.CPP`) and
shutdown (`atexit`) are wired; init failure falls back to software with a
warning. A GL context attaches only to a window made for OpenGL, and an SDL3
GPU device refuses the window the software present built, so the boot choice
is made before `InitGraphics`: `Renderer_PrepareBootSurface` sets the
surface (`Window_SetSurface`) and the window is created with it (see Platform
layer above). A runtime switch — the `renderer` console command, or a write of
the `gfx_renderer` cvar, which is what More options' Graphics row does — goes through
`Renderer_ApplyChoice`
(`../SOURCES/RENDER_SWITCH.CPP`): it tears down the backend, sets the
target's surface, which remakes the window, and re-inits, falling back to
software on any failure — the same fallback path a boot-time failure uses.
`DisplayRenderer`, which the cvar and the menu show, is the renderer that runs in
either case. What differs is `lba2.cfg`: a boot's fallback leaves the player's
choice there for the next start, a runtime switch saves what it ended on.
Either way the game loop draws the next frame whole (`Renderer_TakeRedraw`,
asked just before `AffScene`): the scene drawn so far went with the backend
that drew it. The switch can run inside a present, in the middle of
`AffScene`, whose caller then resets `FirstTime`, so it is not set there.

## Matching the software fillers

The GPU path draws each polygon the way the software filler for its type
does, so a frame shows the same palette indices on either renderer.
`Common_BuildDrawParams` (`../LIB386/GPU/GPURENDERER.CPP`) resolves
these per batch into `GpuDrawParams`, and the CLUT fragment shader (inline in
`../LIB386/GPU/GL/RENDER_GL.CPP`, `../LIB386/PLATFORM/SDL3/GPU/SHADERS/clut.frag.glsl` for SDL3 GPU)
applies them:

- **Winding.** The textured fillers (types 8-24) draw nothing for a polygon
  wound backwards on the screen: their edge walk finds the left edge right of
  the right one. `GpuRenderer_RenderTriangleList` takes such a polygon and
  draws nothing either. The flat and Gouraud types draw it, as software does.
- **Rows.** The fillers take a row's span where the polygon's edges cross the
  row's own number, from its top corner's row to its bottom corner's, both
  drawn; a GPU takes each row at its middle. So a polygon's vertices go half a
  row down (`rowShift`, `GPU_POLY_ROW_SHIFT`), and its texture, light and
  depth with them. A 256th over the half settles a level edge, which would
  otherwise lie exactly through the pixels' middles and go one way in GL and
  the other in SDL3 GPU: that row goes to the polygon above. Across there is
  nothing to do, as the fillers round to a pixel's middle. The quads laid
  round the pixels they cover (bricks, sprites, shadow spans, and a body's
  spheres and lines) stay where they are.
- **Screen-affine depth.** The software Z-buffer and the type-24 fog step
  depth linearly across the screen (`Fill_CurZBuf`), not perspective-correct,
  so the shader takes the fog's depth from the affine `vZ`.
- **Perspective textures.** `perspCorrect` follows the polygon's type (16 to 24).
  `gfx_perspective` ([GFX_OPTIONS.md](GFX_OPTIONS.md#shipped-options)) raises a
  model's type 8 to 15 by 8 in `EntityCreation`, before the fill hook, so the
  backends draw it corrected without knowing the setting.
- **Flat-lit rows.** `Filler_TextureFlat` (types 9 and 13) and
  `Filler_TextureZFlat` (17 and 21) read one CLUT row, the batch's base row plus
  the polygon's colour, which is its light; neither reads the vertex light.
  `flatRow` pins that row.
- **The fog fillers' row.** Under `Fill_Flag_Fog` (exterior bodies and
  decors) the solid, flat and trame types take their colour through
  `Fill_Logical_Palette`, and the Gouraud types 4 and 5 and the textures whose
  texel is the palette index (8, 12 and their perspective twins 16 and 20)
  look each pixel up in the fog's CLUT row; `fogRow` carries that row.
- **Dither.** Types 5 and 7 everywhere, and 11 and 15 outside the Z-buffered
  and NZW fillers, add the software's ordered dither to the light row, kept
  inside the 16 colours of the row it rounds to (a dithered highlight would
  otherwise step into the next ramp's darkest colour). Its 4x4 pattern, and
  trame's every other pixel, count the target's rows up from its foot on both
  backends: `gl_FragCoord.y` does in GL and runs down from the top under SDL3 GPU,
  so the SDL3 GPU shader turns it over (`fragFromFoot`, with the target's
  height in `uTargetH`).
- **The dithered types' light.** Types 5, 7, 11 and 15 keep each corner's
  light between row 1 and just under row 14, in every filler bank
  (`Calc_DitherXSlopeFPU`, `Calc_TextureDitherXSlopeFPU`), which leaves the
  dither room at both ends of the ramp. `GpuRenderer_RenderTriangleList` does
  the same to the vertices it hands on.
- **Texture page window.** A body's texture is a window inside its page
  (`PtrMap` points into `ObjPtrMap`): the page is uploaded and the window's
  offset travels with the batch (`texOffset`), so a sample wraps inside the
  window as the software's does and never reads past the page.
- **Ground triangles.** Each of the ground's triangles has a piece of the
  texture to itself, half of a square 7 to 32 texels wide, and what lies past
  it is another cell's picture or a row left dark. Around the ground passes
  (`Fill_GroundTiles`, set by `../SOURCES/3DEXT/TERRAIN.CPP`) a vertex carries
  the triangle's box in the texture and the half of it the triangle fills
  (`Common_GroundPiece`), and bilinear smoothing takes no texel from outside
  that (`inPiece`, in both CLUT shaders): past the edge the nearest texel's
  colour goes on.
- **Glass and trame.** `Filler_Transparent` (type 2) keeps the palette index
  under each pixel, its low nibble (its brightness) in the polygon's colour
  band. The target's alpha holds the palette index of every pixel, so GL
  copies the target under the batch and the shader reads the index from it
  (`blend` 2). Trame's kept pixels are opaque, as software's are. The SDL3 GPU
  backend still blends glass half over the target.
- **Spheres and lines.** A body's spheres and lines are not `Fill_Poly` calls
  in software, but drawn between its polygons in the same sorted list.
  `../LIB386/OBJECT/AFF_OBJ.CPP` offers them to the fill hook alone as flat
  polygons (`Fill_Poly_GpuOnly`), which takes them wherever it takes the
  body's polygons, so they keep their place among those instead of landing
  in the Log over the whole body (a hand or a necklace seen through it).
  Their depth is the nearest the body reaches (`BodyNearZ`), because software
  hides a body behind a decor by its box, never part by part.
- **Snapshot palette.** The terrain snapshot holds colours, so one taken on
  another palette (the first frame of a scene draws during its fade in) would
  be restored dark while the camera stands still. `GpuRenderer_SnapshotStale`
  compares the palette's checksum with the snapshot's, and the game loop
  draws the next frame whole instead of the objects alone when they differ
  (a modal's own `AffScene` call keeps its box).

## Testing a GPU renderer

`--headless-gpu` runs the game like `--headless`, with no audio device and no
visible window, but on the real video driver with the window hidden, so both
backends start (`--headless`'s dummy driver has no GL or GPU device, and a GPU
renderer falls back to software there). Under it, `--screenshot` and the
console `screenshot` save the frame the window showed: the backend's
`ReadPresented` draws the last present's two quads again, with the same
shaders, filter and opaque rect, into a texture of the present's size and
reads it back (`GpuRenderer_ReadbackWindow`). The capture refuses, and the
screenshot falls back to composing `Log` over the target with a warning, if
anything drew on the target after the present. On macOS the OpenGL capture
equals the window's own backbuffer read before the swap, byte for byte. The
`ui video` capture is taken the same way, after the movie frame's present.

On Linux with no display server, `--headless-gpu` ends its driver list
(`wayland,x11,offscreen`, in place of SDL's own order, so `kmsdrm` is not
tried) on SDL's offscreen driver, which has EGL and Vulkan:
with Mesa's llvmpipe and lavapipe both backends start on a machine with no GPU
(checked in a container with SDL 3.4.18). A driver already chosen, by
`SDL_VIDEO_DRIVER` in the environment or by `--headless`, still decides.

`tests/automation/test_headless_gpu.sh` holds both backends to the software
game: the same `--dump-state` after the same inputs, the same picture on a
second run, and a movie frame equal to software's byte for byte, since it has
no 3D in it. A renderer that does not start on the machine is skipped by name;
`LBA2_REQUIRE_GPU=1` fails it instead.

`tests/automation/test_gpu_polygon_rows.sh` compares one outdoor frame with
software's pixel by pixel, on both backends: enough of it is the same only
with the polygons on the software's rows, the last row of the screen included.

`tests/automation/test_gpu_backends_match.sh` holds the two backends to each
other: one outdoor frame, mostly dithered ground, drawn by OpenGL and by SDL3
GPU, the same pixel by pixel but for a few drivers may round apart. The CLUT
shader is written once per backend, so a rule that reaches only one of them
shows there.

## Status

Engine wiring is in place and both GPU backends render. The GPU draws the
covered 3D polygons into its offscreen target and composites it under the
software Log overlay, which supplies the 2D HUD, the sprites and the polygons
the GPU path declines. The present path is chosen with the lba2.cfg
`Renderer` key (0 software, 1 OpenGL, 2 SDL3 GPU), honoured at boot, and
switched live with the `renderer` console command or More options' Graphics
row (`gfx_renderer`); the
`LBA2_GPU_RENDERER=opengl|sdl3gpu` env is kept as a one-run dev override, which the row shows and
lba2.cfg does not take. Absent or unknown values keep the
software rasterizer, which is still the shipped default.

Two options belong to the GPU renderers. `GpuTexFilter` (cvar
`gpu_texfilter`) toggles both the CLUT/overlay sampling in the 3D pass and the
present filter for the Log layer — bodies, sprites and HUD — wherever the
present scales it. `RenderQuality` (cvar `quality`) sets the render scale 1x,
2x or 4x:
`GpuRenderer_SetRenderQuality` (`../LIB386/GPU/GPURENDERER.CPP`)
rebuilds the offscreen target at the new size. The tier scales only what the
GPU draws: body polygons decline the intake (`GpuRenderer_RenderTriangleList`
returns 0 while `Fill_Flag_ZBuffer` is clear) and rasterize into the software
`Log`, so actors keep native resolution regardless of the tier — the Log layer
follows the Bilinear present filter instead. The boot path
read (`Renderer_LoadBootQuality`, `../SOURCES/RENDER_SWITCH.CPP`) folds a
stored 3 into 4, and a runtime backend switch replays the stored quality,
because `GpuRenderer_Init` starts a fresh backend at native scale.

The frame boundary is owned by the renderer: `GpuRenderer_BeginFrame` runs at
the top of `AffScene` (`../SOURCES/OBJECT.CPP`) and `GpuRenderer_ClearFBO` at
the top of `RefreshGrille` (`../SOURCES/INTEXT.CPP`). A frame that redraws
terrain clears the offscreen target; a frame that only redraws objects
(`AFF_OBJETS`) keeps the previous 3D colour and depth, matching the software
Z-buffer, so an idle scene is not wiped to black. That paused colour would
otherwise keep each static-camera frame's shadow and animated-poly paint as an
accumulating smear, so the object pass restores the terrain snapshot from the
end of the terrain pass (see the seam above). After the terrain pass the
software `Screen`/`PtrZBuffer` buffers are refilled from the target (see the
readback seam above) so object occlusion works under a GPU backend.

Two composite rules keep the GPU output matching the software present, whose
only overlay mapping is `palette index 0 = opaque black`:

- **NZW depth test.** Batches under a `Fill_Flag_NZW` filler depth-test
  `GEQUAL` with no depth write, the mirror of the software fillers' per-pixel
  `PtrZBuffer[offset] >= zInt` test. An exterior body flagged
  `OBJ_ZBUFFER`/`OBJ_IN_WATER` (e.g. a crab or dragonfly, drawn to the target)
  is therefore culled where terrain is nearer than it instead of overpainted
  over walls; heavier occlusion still writes depth, and coplanar NZW polys
  cannot fight one another because the batch never writes depth.
- **2D modals over a copy of the scene.** Index 0 in `Log` is both "show the
  target" and the black the UI draws (text shadows, empty slots, plasma bar
  gaps), and a shaded box needs scene indices under it to shade. So the
  dialogue (`Dial`, `../SOURCES/MESSAGE.CPP`), the options menu, both the
  original and the new one (`OptionsMenu`, `../SOURCES/GAMEMENU.CPP`, again
  after a resolution switch from it), the main menu Esc opens in play
  (`MainGameMenu`, ended before a resume, a load or the attract reel), the
  inventory and the
  behaviour modal call `GpuRenderer_FlattenScene` on opening and
  `GpuRenderer_FlattenEnd` on closing. It reads the target back (the readback keeps the palette index
  each pixel was drawn with in the alpha channel; where the colour has moved
  from that index's own, by blending or filtering, the nearest non-zero
  palette colour) and writes that copy into `Log` and `Screen` where they hold
  0. While the copy is the target's view (no clear since; bodies drawn again
  over the same terrain, as the speaker under a dialogue, keep it) and the
  palette is the one it was taken under, the present (`PresentFrameGpu`,
  `../LIB386/SVGA/SDL.CPP`) goes ARGB: a pixel still equal to the copy shows
  the target live (the speaker under a dialogue moves), any other `Log` pixel
  its own colour, index 0 opaque black.
  After a palette change (a fade) every pixel is `Log`'s. Indoors under
  `GpuScene`, the dirty boxes clean from `Screen`, which holds the copy,
  rather than to 0 (`AffScene`, and the copy itself for a modal that does not
  draw the scene), so the speaker shows through it. `FlattenEnd` puts 0 back
  where the copy is untouched. The calls nest: a modal opened inside another
  (an item's description, a `Dial` inside the inventory) shares the copy, and
  only the outermost `FlattenEnd` ends it. The cutscene bars' rows stay out of
  the copy, so a dialogue in a cutscene keeps them black.
  `tests/automation/test_gpu_ui_parity.sh` compares these surfaces with
  software.
- **Leaving a menu for another game.** The scene the menu was over is still in
  the target, so a black drawn with index 0 would show it again. A new game and
  the attract reel clear the target black before their fade (`InitGame`,
  `../SOURCES/PERSO.CPP`). A load ends the copy without putting index 0 back
  (`GpuRenderer_FlattenEnd` with no buffers), and the zoom of the loaded scene
  (`ZoomSavedGame`, `../SOURCES/GAMEMENU.CPP`) copies the new scene into
  `Screen` to scale it, with the overlay opaque until it ends: scaled, index 0
  would be a hole onto the scene at full size. The quick save and quick load
  lists (`MainLoop`) hold a copy as the menus do.
  `tests/automation/test_gpu_menu_leave.sh` compares every frame shown with
  software's, through the console's `framedump`.
- **Menu plate after the attract reel.** Esc from the reel puts the menu's
  PCX plate into `Log`, but the target still holds the reel's last scene,
  which the plate's black (the plasma bar's dark spots) would show. The reel's
  exit in `DoGameMenu` clears the target black first, as the credits and the
  slideshow do.
- **Cutscene bars.** The letterbox is index 0 rows outside the clip window
  (`FixeCinemaMode`, `../SOURCES/OBJECT.CPP`), and the target there still
  holds the scene (the terrain snapshot an objects-only frame restores is
  whole). `FixeCinemaMode` hands the rows to
  `GpuRenderer_SetPresentLetterbox`, and the present shader takes index 0
  opaque in them by the same rule as the opaque overlay region below, on the
  indexed upload as on ARGB. The console's `cinema 1` brings the bars in over
  any scene for the fixture.
- **Opaque overlay regions.** Where the copy cannot be taken (a target the
  window size does not divide, or the inventory's cleanroom `--black-bg`
  golden), the inventory and the behaviour modal fall back to pinning their
  rectangle with `GpuRenderer_SetOverlayOpaqueRect` (each clears at exit);
  inside it the present shader maps index 0 to opaque black (`indexedTexel`
  in `present.frag.glsl`; on the ARGB present, any texel short of opaque,
  the console's shade included, goes over black), outside it the frozen 3D
  scene still shows through the overlay's holes, and the plate above keeps
  the shaded content non-zero so the shade maps real scene indices through
  the CLUT.

Remaining work, in order:

1. **Resolution changes** — a runtime resolution switch while a backend is
   active is not handled yet; a switch should `GpuRenderer_Shutdown`/re-init
   cleanly.
2. **GpuScene sprites** — the opaque-sprite cache is keyed on the bank's
   address, which the HQR cache can hand to another sprite after it compacts;
   an RLE sprite longer than 2 KB never decodes and stays on the software
   path; each new slot re-uploads the whole 2048x2048 sprite page; and a
   world, animation or extra sprite depth-tests a flat quad at its origin,
   without the recover margin (half its box) software's DrawRecover3 gives
   it, so the ground in front of its lower part can hide more of it.
3. **SDL3 GPU glass** — the GL backend draws type 2 from the palette index
   under each pixel (see Matching the software fillers); SDL3 GPU still blends
   it half over the target until it copies the target under the batch the
   same way.
4. **Shaders written twice** — the GL backend's inline GLSL 100/110 strings
   (`s_fragSrc`, `s_clutFragSrc` and their vertex pairs in RENDER_GL.CPP) and
   the SDL3 GPU backend's GLSL 450 sources implement the same CLUT, dither,
   stipple and alpha-mode logic by hand, so every fix has to land in both
   alike. Generating the GL dialects from the 450 sources (spirv-cross writes
   GLSL 100 ES and 110) would leave one copy; it changes what GL compiles, so
   it needs both backends compared against software.
5. **The platform knows the renderer's contract** — the SDL3 platform
   implements `GpuRendererBackend` from `GPU/GPURENDERER_BACKEND.H` to hand
   it out through `window.gpu_renderer`. It is the one engine header the
   platform library includes beyond the stated exceptions, and
   `make arch-check` passes it only because `GPU` is not in its list of
   engine header folders. Either the header becomes part of the platform
   contract, beside `PLATFORM/PLATFORM.H`, or the platform hands out the
   device and the backend moves beside the core.
