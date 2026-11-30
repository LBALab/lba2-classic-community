# GPU renderer

The hardware-accelerated render path for the 3D scene and the final composite.
It is an option under construction: the renderer and its OpenGL backend are
built and linked, but nothing in the game starts them, so the engine draws
with the software renderer (see Status below).

## Where the behavior lives

`../LIB386/COMMON/GPURENDERER_COMMON.CPP` is the renderer's engine: it owns
every decision that is not drawing. It resolves each polygon type into a
`GpuDrawParams`, batches the packed 14-byte vertices, decides when to flush
(z-buffer fill surfaces, CLUT/fog steps, offscreen-copy and high-Z passes,
frame end), reimplements the software fill fallbacks for the batches that
cannot take the GL path, uploads the textures on the same schedule the
reference GL driver did, and runs the present sequence and the readback
post-process (depth → `aZ` inverse, Y-flip, SSAA downsample, ARGB →
palette-index). The GL backend below appended exactly this work to its draw
loop; here it is explicit and testable.

A backend is a thin wire: `GpuRendererBackendGL` (20 operations) implements
the vtable in `../LIB386/H/GPU/GPURENDERER_BACKEND.H`, and a platform can hand
out its own through `window.gpu_renderer`. A backend binds its target, uploads
the batch, sets the uniforms from the already-resolved `GpuDrawParams`, draws,
and composites the two framebuffers onto the window. It decides nothing.

## Backends

- **OpenGL / GLES 2.0** (`../LIB386/GL/RENDER_GL.CPP`) is functional. It
  carries its shaders inline and picks the dialect at build time: `USE_GLES2`
  (defined by CMake for Android) selects the `#version 100` GLES header set,
  desktop keeps the `#version 110` GL 2.1 one. The source itself names no
  platform, so desktop and Android share the draw code. It includes no system
  GL header and links no GL library: `../LIB386/GL/GL_API.H` declares the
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
  context runs the exact code Android does.
## Build

`gpur` (the common layer) and `gly` (OpenGL) are always built and linked
into the engine. With `-DGPURENDERER=ON` (default) they compile with
`USE_GPURENDERER`, the real renderer; with `OFF` they compile the
`GpuRenderer_*` stubs instead, so a caller links either way. No target links a GL library: the GL backend loads
its entry points from the context, and on Windows CMake gives it the
`__stdcall` convention those entry points use (`LBA2_GL_APIENTRY`).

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
  `Window_Surface` (`../LIB386/SYSTEM/WINDOW.CPP`).
- **GL context.** The `gl` group (`create_context`, `make_current`,
  `proc_address`, `swap`, `set_swap_interval`, `destroy_context`) runs the
  context on an OpenGL surface, behind the `Window_CreateGLContext` /
  `Window_GLProcAddress` / `Window_GL_SwapWindow` facades. Its dialect,
  GLES 2.0 or GL 2.1, is the build's `USE_GLES2`, which CMake gives both the
  GL backend and the SDL3 platform.
- **Drawable size and letterbox.** A GPU backend's viewport is in drawable
  pixels (`window.drawable_size`, larger than the window's size on a
  high-density display). The backend places the frame in it with
  `Platform_Letterbox` (`../LIB386/H/PLATFORM/LETTERBOX.H`), the rectangle
  the SDL3 platform also maps mouse and finger positions through on a GPU
  surface, in the same drawable pixels.
- **Vsync.** `Window_SetVSync` keeps the wanted state and hands it to the
  renderer's setter (`Window_SetGpuVSyncHook`), at once and whenever a
  renderer registers, so the config's choice at boot and a renderer switch
  both keep it.

## How the engine plugs in

Two seams keep the software path untouched and the ASM equivalence tests free
of GPU dependencies:

- **Polygon intercept** — `Fill_Poly` (`../LIB386/pol_work/POLY.CPP`) calls an
  optional hook (`Fill_Poly_SetHook`, default NULL) with the raw polygon
  arguments. `GpuRenderer_Init` registers `GpuRenderer_RenderTriangleList`, so
  every polygon the software rasterizer would draw is offered to the GPU path.
  A non-zero return means the hook consumed the polygon and the software fill
  does not run for it; zero leaves the polygon to the software path.
  `Fill_Poly_GpuOnly` asks the hook alone, for drawing that is not a
  `Fill_Poly` call in software but has to take its place among the polygons
  the GPU draws. `Fill_Flag_3DPass` (`Fill_Poly_Set3DPass`) marks the engine's
  3D pass and `Fill_GroundTiles` the terrain's ground passes; both stay 0
  wherever the hook is NULL.
- **Present seam** — `PresentFrame` (`../LIB386/SVGA/SDL.CPP`) hands its
  frame to the renderer (`SetGpuPresentHooks`, default NULL) instead of the
  platform's `window.present` while a backend is active. The hand-off is
  `Phys` as R8 palette indices (`GpuRenderer_Present(indexed=TRUE)`): the
  present shader resolves colour through the LUT, so the CPU does not convert
  the frame to ARGB. Only when an overlay has to draw on the frame does
  `PresentFrameGpu` convert it into an ARGB buffer of its own, palette index 0
  see-through, run the overlays on it and hand that over instead.
  `GL_GetPaletteLUT` exports the same 256-entry ARGB table, from the palette
  the frame is shown with, so GPU-drawn content and the overlay always agree.
  Work that needs no pixels (`SetPresentServiceCallback`: the `--listen` poll,
  the mouse capture) runs before either hand-off, so a renderer switch it
  makes takes that frame. A window resize presents the last frame again,
  since a paused screen may not present for a while.

## Matching the software fillers

The GPU path draws each polygon the way the software filler for its type
does, so a frame shows the same palette indices on either renderer.
`Common_BuildDrawParams` (`../LIB386/COMMON/GPURENDERER_COMMON.CPP`) resolves
these per batch into `GpuDrawParams`, and the CLUT fragment shader (inline in
`../LIB386/GL/RENDER_GL.CPP`) applies them:

- **Winding.** The textured fillers (types 8-24) draw nothing for a polygon
  wound backwards on the screen: their edge walk finds the left edge right of
  the right one. `GpuRenderer_RenderTriangleList` takes such a polygon and
  draws nothing either. The flat and Gouraud types draw it, as software does.
- **Screen-affine depth.** The software Z-buffer and the type-24 fog step
  depth linearly across the screen (`Fill_CurZBuf`), not perspective-correct,
  so the shader takes the fog's depth from the affine `vZ`.
- **Flat-lit rows.** `Filler_TextureFlat` (types 9 and 13) reads one CLUT row,
  the batch's base row plus the polygon's colour under the Z-buffer and NZW
  fillers (the ground's flat-lit cells, dirt and mud), and
  `Filler_TextureZFlat` (17 and 21) the same; neither reads the vertex light.
  `flatRow` pins that row.
- **The fog fillers' row.** Under `Fill_Flag_Fog` (exterior bodies and
  decors) the solid, flat and trame types take their colour through
  `Fill_Logical_Palette`, and the Gouraud types 4 and 5 and the textures whose
  texel is the palette index (8, 12 and their perspective twins 16 and 20)
  look each pixel up in the fog's CLUT row; `fogRow` carries that row.
- **Dither.** Types 5 and 7 everywhere, and 11 and 15 outside the Z-buffered
  and NZW fillers, add the software's ordered dither to the light row, kept
  inside the 16 colours of the row it rounds to (a dithered highlight would
  otherwise step into the next ramp's darkest colour).
- **Texture page window.** A body's texture is a window inside its page
  (`PtrMap` points into `ObjPtrMap`): the page is uploaded and the window's
  offset travels with the batch (`texOffset`), so a sample wraps inside the
  window as the software's does and never reads past the page.
- **Ground tiles.** The ground's texture is tiles of 16 texels, one per
  triangle (`Fill_GroundTiles`, set around the terrain's ground passes);
  bilinear smoothing keeps to a texel's own tile
  (`groundTile`), so a cell never bleeds its neighbour's tile.
- **Glass and trame.** `Filler_Transparent` (type 2) keeps the palette index
  under each pixel, its low nibble (its brightness) in the polygon's colour
  band. The target's alpha holds the palette index of every pixel, so GL
  copies the target under the batch and the shader reads the index from it
  (`blend` 2). Trame's kept pixels are opaque, as software's are.
## Status

The common layer and the OpenGL backend build into the engine (`gpur`,
`gly`), and the host tests cover the pure helpers they share
(`tests/gpu_blend_walk`, `tests/gpu_present_dirty`, `tests/sprite_decode`,
`tests/iso_world_zo`). Nothing in the game calls `GpuRenderer_Init`, so no
hook is ever registered and every frame is the software renderer's.

Remaining work:

1. **Resolution changes** — a runtime resolution switch while a backend is
   active is not handled yet; a switch should `GpuRenderer_Shutdown`/re-init
   cleanly.
2. **GpuScene sprites** — the opaque-sprite cache is keyed on the bank's
   address, which the HQR cache can hand to another sprite after it compacts;
   an RLE sprite longer than 2 KB never decodes and stays on the software
   path; and each new slot re-uploads the whole 2048x2048 sprite page.
