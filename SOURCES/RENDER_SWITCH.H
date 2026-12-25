#ifndef RENDER_SWITCH_H
#define RENDER_SWITCH_H

/* Runtime renderer switching: the Display submenu's backend choice, its lba2.cfg
   key, and the boot-time and runtime paths that act on it. The sibling of
   RES_SWITCH.CPP: that module owns the screen size, this one owns which present
   path draws it. */

#include <GPU/GPURENDERER.H> /* GpuRendererBackendId */

/* The renderer that runs, as a GpuRendererBackendId value (0 = software). Owned
   by this module, written by Renderer_ApplyChoice, whether the switch succeeds or
   falls back, and at boot by ReadConfigFile, with what the boot settled on. The
   cfg "Renderer" key's row binds to it and keeps the player's choice apart
   (CONFIG_FILE.CPP). */
extern S32 DisplayRenderer;

/* The renderer to boot with: the LBA2_GPU_RENDERER env override when present,
   else the cfg "Renderer" value read with the same transient, heap-free
   DefFileBuffer pass InitGraphics needs the answer before. Must run before
   InitGraphics, because an OpenGL window has to be created with the flag set. */
GpuRendererBackendId Renderer_LoadBootChoice(void);
S32 Renderer_LoadBootQuality(void);

/* Before InitGraphics: have the window made with the surface `id` draws through
   (Window_SetSurface). A host without it keeps the software surface, and
   Renderer_InitBootBackend then falls back to software. */
void Renderer_PrepareBootSurface(GpuRendererBackendId id);

/* Switch the live present path to `id` now. Tears down the active backend, gives
   the window the target's surface (Window_SetSurface), and re-inits. On any
   failure it falls back to the software path, the way a boot-time init failure
   does, so a backend that cannot start never strands the player. Returns TRUE
   when the target is live. */
S32 Renderer_ApplyChoice(GpuRendererBackendId id);

/* TRUE once after a switch through Renderer_ApplyChoice: the scene drawn so far
   left with the backend that drew it, so the next frame is drawn whole. The
   switch can run inside a present, in the middle of AffScene, whose caller
   then resets FirstTime; the game loop asks just before it draws instead. */
S32 Renderer_TakeRedraw(void);

/* Owes the game loop a whole frame, as a switch does: for a change that rebuilt
   or re-purposed the GPU target while the renderer runs (the quality and
   gpuscene settings). */
void Renderer_OweRedraw(void);

/* The GPU renderer stopped on its own, with no target at a new size or quality,
   and gave the window back to software (Common_MakeTarget): the choice now says
   software, as after a switch that fails, and the next frame is drawn whole,
   since Log holds no scene where the target held it. */
void Renderer_NoteFellBack(void);

/* Boot companion to Renderer_ApplyChoice, run once after InitGraphics with the
   backend Renderer_LoadBootChoice picked, on the window Renderer_PrepareBootSurface
   had made for it. Returns TRUE when the backend is live, FALSE on fallback to the
   software path (which keeps a usable window). */
S32 Renderer_InitBootBackend(GpuRendererBackendId id, U32 resX, U32 resY);

#endif // RENDER_SWITCH_H