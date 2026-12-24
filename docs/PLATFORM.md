# Platform assumptions

This is a high-level map of the host assumptions the engine makes — pointer widths, endianness, floating-point precision, OS boundaries, and similar. It exists so contributors stepping into platform work can orient quickly and find the deep-dive doc for whatever they're touching.

This doc does not duplicate the existing deep dives. For pointer-ABI patterns and the fat-type catalogue, see [ABI.md](ABI.md). For the savegame load path specifically, see [SAVEGAME.md](SAVEGAME.md). For calling conventions, see [COMPILER_NOTES.md](COMPILER_NOTES.md). What lives here is the cross-cutting map and the assumptions that don't yet have their own doc.

It is a baseline. It covers the hot zones with representative file:line citations and grows as platform work surfaces more cases.

Status legend:

- **✓ contained** — assumption is documented and behind a clear boundary (SDL, wire32, build-time backend select, etc.).
- **⚠ partial** — boundary exists but leaks; or a workaround is in place while the root cause is unfixed.
- **✗ exposed** — no boundary; engine code knows the assumption directly.

Truth hierarchy: code > this document > external sources. If a citation drifts, fix the doc.

---

## 1. Pointer width and ABI &nbsp;&nbsp;&nbsp;&nbsp; ⚠ partial

Several writeable structs contain native pointer fields and are serialized as raw bytes. On 32-bit retail those pointers are 4 bytes; on 64-bit hosts they are 8 + alignment padding. Today this is handled by per-struct mirror types and (for legacy saves where the writer's ABI is unknown) auto-retry stride at load time.

Canonical sites:

- `T_PTR_NUM` union — `LIB386/H/OBJECT/AFF_OBJ.H:21-25`
- `T_OBJ_3D` (3× `T_PTR_NUM`, 2× `void *`, 2× `PTR_U32`) — `LIB386/H/OBJECT/AFF_OBJ.H:28-86`
- `T_EXTRA::PtrBody` — `SOURCES/COMMON.H:704`
- `S_PART_FLOW::PtrListDot` — `SOURCES/FLOW.H:65`
- `S_CRED_OBJ_2` (credits HQR records) — `SOURCES/CREDITS.H` (paired `*_DISK` type lives there)
- Wire32 mirror structs for legacy save format — `SOURCES/SAVEGAME.CPP:201-342`

**Deep dive:** [ABI.md](ABI.md) documents the three patterns (paired on-disk type, field-by-field serialization, tolerant read with stride retry), the full fat-type catalogue, the compile-time guards, and the review checklist for new file-load sites.

**Next:** A canonical `NUM_VERSION 37+` save format that does not memcpy pointer-bearing structs would remove this category for new saves entirely; legacy loaders stay in place. Tracked at [issue #64](https://github.com/LBALab/lba2-classic-community/issues/64).

### Renderer-side wraparound

A second, independent face of the 32→64-bit pointer transition, distinct from the disk-layout side above: pointer arithmetic with a `U32` offset that may legitimately be negative. On 32-bit, `pointer + (U32)-24` wraps in the address space and resolves to `pointer - 24`. On 64-bit it zero-extends to a +4 GiB byte offset, so the pointer lands in unmapped memory — or, worse, a mapped page belonging to something else, which is silent corruption.

Coupled defect that hides the first one: clip tests written in `U32` (`if (xMin < ClipXMin)`) silently fail for negative `xMin`, so the existing margin/clip branch never fires and the corrupted offset reaches the inner loop unnoticed.

Worked example — `LIB386/SVGA/COPYMASK.CPP`, called from `DrawOverBrick3` (interior brick recover pass) with `x = -24` for column 0. The school scene with the grand wizard and foreground candles triggers it on every entry. Fixed in [PR #84](https://github.com/LBALab/lba2-classic-community/pull/84) by switching the geometry locals to `S32`. Pinned by `tests/copymask_negx/`. Investigation runbook in [CRASH_INVESTIGATION.md](CRASH_INVESTIGATION.md).

The smell: a renderer-adjacent function takes signed coordinates but stores them in `U32` locals before doing pointer math against `Log` / `Screen`. Crashes are intermittent because whether `pointer + 4 GiB` lands in a mapped page is allocator/ASLR luck — easy to mistake for "flaky" rather than a real bug.

**Audit log:** per-file sweep results live in [PLATFORM_AUDITS.md § "U32 wrap"](PLATFORM_AUDITS.md#u32-wrap--renderer-side-address-space-wraparound). SVGA and pol_work groups swept (#84, #86, #87); 3D + 3DEXT and GRILLE + INTEXT remain.

---

## 2. Endianness and alignment of game data &nbsp;&nbsp;&nbsp;&nbsp; ✓ contained

Game files and saves are little-endian and packed: a 16- or 32-bit field can sit at any byte offset. The engine used to read them through cast pointers (`*(S16 *)ptr`), which assumed both a little-endian CPU and one that tolerates misaligned loads. 32-bit ARM does not: clang merges two adjacent loads into one `LDRD`, which faults on an odd address, so the armeabi-v7a build died with SIGBUS on every save load (#684).

Every multi-byte read of game data now takes one of two routes:

- **Read at the site** through `ReadLE_*` / `WriteLE_*` in [`LIB386/H/SYSTEM/LE.H`](../LIB386/H/SYSTEM/LE.H), which build the value from single bytes: defined at any offset, the same value on either byte order, and one plain load on x86 and arm64. Used for the scene file, life and track bytecode, animation commands, saves, bricks, impacts, sprite and font banks, HQR headers and text.
- **Converted once at load** for data the renderer and animation code read through typed pointers in their inner loops: bodies and animations (`ObjectBodyFromLE` in `LIB386/OBJECT/BODY_LE.CPP`, `AnimFromLE` in `LIB386/ANIM/ANIM_LE.CPP`), hooked into the HQR cache with `HQR_Set_Fixup` (`LIB386/SYSTEM/HQRRESS.CPP`), plus island tables, holomap data and the credits blob. On a little-endian CPU these compile to nothing (`LBA_BIG_ENDIAN` in LE.H).

Saves copy a few structs whole. On a big-endian CPU each is swapped field by field on the way out and back in, following a layout string per struct (`SaveSwapLayout` and `SAVE_LAYOUT_*` in `SOURCES/SAVEGAME.CPP`), so a save file is the same bytes on any CPU.

Big-endian has been checked under emulation only: s390x in qemu, where the save corpus and the demo scenes match a little-endian build. No real big-endian hardware has run it.

Still byte-order dependent, on purpose:

- The legacy native 64-bit save records (see [SAVEGAME.md](SAVEGAME.md)) hold host pointers and are read as they are.
- Recordings and the control digest (`fnv` in `SOURCES/CONTROL.CPP`) hash native bytes, so a recording does not replay across byte orders.
- Editor-only code (`EDITLBA2`, the impact compiler) is untouched.

**Rule for new code:** read and write game data and save bytes through LE.H, never through a cast pointer. A new resource the renderer reads through typed pointers gets a conversion at load.

---

## 3. Floating-point precision and FPU semantics &nbsp;&nbsp;&nbsp;&nbsp; ⚠ partial

Projection and rotation paths compute in `X87_REAL` and round with `X87Round` (`LIB386/H/3D/X87REAL.H`) to match the original x87 FPU's round-to-nearest `fistp` behavior. Where `long double` is the x87's 80-bit format they are `long double` and `lrintl`; everywhere else they are `double` and an inline round to nearest even, and the whole build uses `-ffp-contract=off` so GCC cannot fuse a multiply into that rounding, including where LTO inlines a routine into another file.

The split is between architectures, not between operating systems. Both x86-64 hosts carry a 64-bit mantissa (`LDBL_MANT_DIG`), Linux and Windows MSYS2 alike, because MinGW-w64 GCC keeps x87 extended precision; MSVC is the compiler that would not, and this tree does not build with it. ARM and PowerPC have no x87, and their `long double` is no closer to it: a plain double on macOS arm64 and 32-bit Android, IEEE binary128 in software on 64-bit Android and aarch64 Linux, double-double on PowerPC. Measured over recorded game inputs, `double` gives the x87's rotation and lighting results exactly and misses only exact half-pixel ties in the projection (about one value in 100,000, by one pixel), as binary128 and double-double also do, and it costs about a hundredth of the software types on a phone (`scripts/dev/bench-3d-path.sh --android`). So every non-x87 platform now computes in `double` and gets the same results as every other. With the terrain-seams retail fix on (the default), the exterior terrain, sea and sky take the integer routines (`IMATSTDI`, `LROT3DI`, `LIROT3DI`, `LPROJ3DI`) instead, from a camera placed by the same routines, and give the same values on every platform; decors and characters still take the float ones. Measured on each toolchain rather than inferred: `lrintl`, `sqrtl` and the projection factor-and-round shape are bit-identical across the two x86-64 hosts, including at ties and near-ties.

- `LongProjectPoint3D` — `LIB386/3D/LPROJ3DF.CPP:25-28`
- `LongRotatePointF` — `LIB386/3D/LROT3DF.CPP:13-15`
- Polygon slopes, edges and perspective (`POLY_REAL`, `PolyFistp`) — `LIB386/pol_work/POLY.CPP`, `POLYTEXZ.CPP`, `POLYTZF.CPP`, `POLYCLIP.CPP`
- FPU control word reference (test) — `tests/fpu_precision/fpu_ops.asm:15-16`
- `volatile` barrier rationale (forces FPU stack → memory round-trip) — `tests/fpu_precision/test_fpu_precision.cpp:109,125`

`tests/numeric_contract` is what pins the values, and it runs on every platform: 161 results across
`Distance2D`/`Distance3D`, the two rotations, `LongProjectPoint3D` and `LongRotate`, asserted where
the mantissa is 64 bits and reported where it is not, so the macOS job log says how far ARM sits
from the x86-64 numbers. Read that file's own header before drawing a conclusion from the figure:
most of its cases cannot discriminate, and it says which ones can. `tests/fpu_precision` answers a
different question, ASM against C, and needs the 32-bit toolchain, so it runs only in the Docker
leg; `tests/precision_paths` drives these paths under the sanitizers without asserting values.

Why it matters beyond the picture: a recorded session declares the mantissa width it was made under
(`numeric.long_double_bits`, see [RECORDING.md](RECORDING.md)), because a replay cannot reproduce a
simulation whose arithmetic rounds differently. `Distance` is the one entry point here that the
simulation reads rather than the renderer.

The polygon fillers in `LIB386/pol_work` (triangle setup, edge slopes, the perspective fillers and the sky's Z clipper) compute in `POLY_REAL` and round with `PolyFistp` (`LIB386/H/POLYGON/POLYREAL.H`), which follows the current rounding mode as `fistp` does: the 1997 code draws each triangle under truncation (`fldcw [Status_Int]`), and the inline round to nearest would floor negative values there. On 64-bit x86 `POLY_REAL` is `double` on SSE2 and the truncation is set in `MXCSR` alone; on every other target it is `X87_REAL`, `X87Fistp` and `fesetround`, so the ASM equivalence tests, which are 32-bit x86, run the fillers on the x87. `X87Fistp` does not see that truncation: its `lrintl` rounds by the x87's own control word, which stays at round to nearest. Measured by replaying 120 recorded game frames (the 16 polyrec fixtures and 104 frames from 52 saves at 640x480 and 1280x720, 6.5 million rounded values) and 48,584 recorded Z-clipper calls: x87, `double` (macOS, aarch64 and armv7 Linux, ppc64le), binary128 and double-double all give the same values, framebuffers and Z-buffers. `tests/polyreal` replays the 16 fixtures and 60,000 random triangles on both branches and compares the pictures and Z-buffers. Truncation has no half-way case, and half-way cases are where `double` and the x87 differ in the projection.

---

## 4. x86 ASM fastpath &nbsp;&nbsp;&nbsp;&nbsp; ✓ contained

x86 assembly is opt-in via the `ENABLE_ASM` CMake option (default OFF). Every ASM function has a CPP equivalent, and ASM↔CPP equivalence is tested per function. Watcom-style register-passing in the legacy ASM is bridged by naked-function shims in the test harness. Non-ASM builds run on any architecture supported by the rest of the toolchain; ASM builds require x86 plus UASM.

- `ENABLE_ASM` option — `CMakeLists.txt:6-20`
- ASM sources — `LIB386/3D/*.ASM` (9 files), `LIB386/pol_work/*.ASM` (12+ files)
- Watcom calling convention example — `LIB386/3D/LROT3DF.ASM:5,40-42`
- ASM↔CPP equivalence tests — `tests/3D/`, `tests/pol_work/`, `tests/fpu_precision/`
- Naked-function shims (Watcom→cdecl bridge) — `tests/ANIM/test_intanim.cpp:29-49`

**Deep dive:** [COMPILER_NOTES.md](COMPILER_NOTES.md) for calling-convention background; [ASM_TO_CPP_REFERENCE.md](ASM_TO_CPP_REFERENCE.md) for which modules have CPP equivalents.

**Next:** None required. Could be retired if profiling ever shows the CPP path is good enough on all targets, but no urgency.

---

## 5. OS boundary (filesystem, conditionals, SDL) &nbsp;&nbsp;&nbsp;&nbsp; ✓ contained

Live engine/game code reaches window, events, input, presentation, timing, and host services through the SDK-free PAL. SDL3 and desktop SDL2 provide interactive presentation; the null backend provides SDK-free offscreen presentation. Audio has the separate AIL boundary, with private SDL2/SDL3 output transport. Path manipulation is gated by `_WIN32` for the separator character. Asset and save discovery uses the platform's borrowed base path plus `LBA2_GAME_DIR` and a candidate walk. Case-insensitivity on macOS APFS bit us once (`<version>` vs the build's `VERSION` text file) and is now sidestepped by writing `VERSION.txt` instead.

- `_WIN32` path separator — `LIB386/H/SYSTEM/ADELINE.H:31-37`
- Directory creation goes through `g_platform.host.create_directory`; SDL3 creates parents and understands a drive spec — [DIRECTORIES.CPP](../SOURCES/DIRECTORIES.CPP), `AddDirIfNot`, covered by `tests/user_dirs`
- `ADELINE_PATH_SEP` usage — `SOURCES/RES_DISCOVERY.CPP`
- macOS case-insensitivity hazard (with explanation) — `cmake/git_version.cmake:15-20`
- Window/resource ownership and coordinate mapping — [SDL3/WINDOW.CPP](../LIB386/PLATFORM/SDL3/WINDOW.CPP), `SDL3_CreateWindow`, `SDL3_SurfaceCoords`
- Event translation — [SDL3/EVENTS.CPP](../LIB386/PLATFORM/SDL3/EVENTS.CPP), `SDL3_TranslateEvent`; the engine retains dispatch policy in [SYSTEM/EVENTS.CPP](../LIB386/SYSTEM/EVENTS.CPP), `ManageEvents`
- Wall-clock source — [SDL3/SYSTEM.CPP](../LIB386/PLATFORM/SDL3/SYSTEM.CPP), `SDL3_Ticks`; fixed-dt remains engine-owned in [TIMER.CPP](../LIB386/SYSTEM/TIMER.CPP), `Timer_ClockSource`
- SDL3 present path — desktop locks the renderer texture for a zero-copy write; Android stages into a persistent buffer + texture upload because texture-internal pointers can carry stale MTE tags on Android 16+. Both paths live in [SDL3/WINDOW.CPP](../LIB386/PLATFORM/SDL3/WINDOW.CPP), `SDL3_Present`
- Asset discovery — [RES_DISCOVERY.CPP](../SOURCES/RES_DISCOVERY.CPP), `ResolveGameDataDir`

**Deep dive:** [PLATFORM_ABSTRACTION.md](PLATFORM_ABSTRACTION.md) for the contract and ownership; [GAME_DATA.md](GAME_DATA.md) for discovery rules and override knobs.

**Next:** Audit `#ifdef _WIN32` / `__linux__` / `__APPLE__` for vestigial branches. Add the case-insensitivity hazard to a per-PR checklist for files that get added to the build dir on a header search path.

---

## 6. Backend abstractions (platform, audio, video) &nbsp;&nbsp;&nbsp;&nbsp; ✓ contained

Platform, audio, and motion-video implementations are selected at build time. Engine code sees their contracts rather than SDK resources. The platform table has SDL3, desktop SDL2, and null implementations; SDL1, native console, and libretro backends are not shipped. SDL2 has no native folder picker; Android remains SDL3-only. [PLATFORM_ABSTRACTION.md](PLATFORM_ABSTRACTION.md) is the authoritative reference for PAL ownership, selection, callback semantics and adding backends; this document maps the remaining host assumptions.

- `PLATFORM_BACKEND` (`sdl3`, `sdl2`, `null`) — [platform CMake selection](../LIB386/PLATFORM/CMakeLists.txt)
- `SOUND_BACKEND` (`null` / `miles` / `sdl`) and `MVIDEO_BACKEND` (`null` / `smacker`) — [CMakeLists.txt](../CMakeLists.txt)
- AIL backend implementations — `LIB386/AIL/{NULL,MILES,SDL}/`
- Backend selection in CMake — `LIB386/AIL/CMakeLists.txt:3-9`
- Common interface — `LIB386/H/AIL/VIDEO_AUDIO.H:17-29`

**Deep dive:** [AUDIO.md](AUDIO.md).

**Next:** None structural.

---

## 7. Build matrix &nbsp;&nbsp;&nbsp;&nbsp; ✓ contained

CMake presets cover the supported targets and toolchains. Cross-compile to Windows from Linux is supported via mingw-w64.

- Presets (`linux`, `linux_clang`, `linux_test`, `macos_arm64`, `macos_x86_64`, `windows_ucrt64`, `windows_mingw64`, `cross_linux2win`) — `CMakePresets.json`
- Cross-toolchain — `cmake/mingw-w64-i686.cmake`
- `LBA2_NATIVE_ARCH` (per-arch tuning flags) — `CMakeLists.txt`
- Android arm64 native libs are 16 KB-page aligned (NDK r28 + `max-page-size`; stored uncompressed + `zipalign -P 16`; `extractNativeLibs="false"`), verified in CI by `scripts/dev/check-16k-align.sh` — see [ANDROID.md](ANDROID.md). 16 KB pages are 64-bit-only, so armeabi-v7a stays 4 KB.

**Deep dive:** [WINDOWS.md](WINDOWS.md) for the MSYS2 path; root [README](../README.md) for the broader build instructions.

**Next:** None immediate. Add a one-line comment to each preset explaining its role if not obvious from the name.

---

## 8. Android platform layer &nbsp;&nbsp;&nbsp;&nbsp; ✓ contained

Android-specific behavior — JNI, TV (leanback) detection, storage-permission prompting, and the app-specific external-files dir — is concentrated in the SDL3 backend. Engine code calls each platform function unconditionally; off-Android each is a no-op stub. `<jni.h>` is included in exactly one file, and native environment/activity objects stay private to that backend. Touch policy is capability-driven and contains no platform conditional.

- Android implementation (`extern "C"`, stub-on-desktop) — [PLATFORM/SDL3/ANDROID.CPP](../LIB386/PLATFORM/SDL3/ANDROID.CPP); legacy declarations remain in [SYSTEM/ANDROID.H](../LIB386/H/SYSTEM/ANDROID.H)
- TV/leanback detection — [ANDROID.CPP](../LIB386/PLATFORM/SDL3/ANDROID.CPP), `IsAndroidTVDevice`
- Storage-permission prompt — [ANDROID.CPP](../LIB386/PLATFORM/SDL3/ANDROID.CPP), `Android_EnsureExternalStoragePermission`
- App-specific external-files dir — [ANDROID.CPP](../LIB386/PLATFORM/SDL3/ANDROID.CPP), `Android_GetExternalFilesDir`
- Touch overlay (mobile-only input) — `SOURCES/TOUCH_INPUT.CPP`
- 16 KB-page packaging — see §7 and [ANDROID.md](ANDROID.md)

**Deep dive:** [ANDROID.md](ANDROID.md) for build, data placement, and the touch layout.

**Next:** The MTE-safe present mechanism has a desktop staging conformance test; Android JNI/window lifecycle and on-device MTE still require Android validation. The present fork is private to `LIB386/PLATFORM/SDL3/WINDOW.CPP`.

---

## Open questions / deeper-dive candidates

These are not assumptions the doc has fully audited — they are areas worth checking when the work surfaces.

- **Char signedness.** Default `char` signedness differs across compilers and platforms. No known site has bitten us, but the codebase is C++98 with heavy x86 heritage, so it is worth a sweep when someone has time.
- **Threading model.** Single-threaded today. `SDL_GetTicks` polled per frame; no `pthread`, `std::thread`, or async primitives in tree. If multithreaded work ever lands, the contract for shared state needs to be written down before the first race lands.
- **HQR file format.** The on-disk format is implicit in `LIB386/SYSTEM/HQRMEM.CPP` and `LIB386/SYSTEM/HQR.CPP`. A written spec would help future format-touching work the same way [SAVEGAME.md](SAVEGAME.md) helps savegame work.
- **Save format canonicalization.** A `NUM_VERSION 37+` format that does not memcpy pointer-bearing structs would remove the entire pointer-ABI workaround chain for new saves. Tracked at [issue #64](https://github.com/LBALab/lba2-classic-community/issues/64).

---

## Future directions

Architectural changes that would shift the readiness picture above. Listed here to keep the surface visible; each becomes its own design doc or issue when it matures. Entries are holding-pen items, not commitments.

- **GPU-backed rendering.** The polygon path today is software (`LIB386/pol_work/`, CPU-side rasterization, 8-bit indexed framebuffer). A GPU renderer — `SDL_GPU` or a thin Vulkan/Metal/D3D backend with cross-compiled shaders — would change the FP-precision picture (matches GPU float semantics, not x87), open the door to higher resolutions and HDR, and deprecate the ASM fillers. Big enough that the software path likely stays as a parallel implementation, with the polyrec replay harness as the equivalence test.
- **Additional platform backends and frontend stepping.** The SDK-free [PAL](PLATFORM_ABSTRACTION.md) has SDL3, desktop SDL2, and null implementations. Future SDL1 and native-console implementations attach at that contract. libretro additionally needs frontend-owned stepping and resumable modal loops; the current game loop remains blocking. The earlier audit is preserved in [PLATFORM_PAL_PLAN.md](plan/PLATFORM_PAL_PLAN.md).
- **Directory restructure.** `LIB386/` ("32-bit Intel") encodes a platform assumption in its name. A renaming sweep (`engine/`, `lib/`, or similar) plus splitting platform-specific files into a `sys/` subtree would surface the boundaries the way Doom 3's `sys/win32/` / `sys/linux/` does. No code change; pure rename + `#include` updates. Worth doing once the team agrees on preferred layout.
- **Canonical save format (`NUM_VERSION 37+`).** Tracked at [issue #64](https://github.com/LBALab/lba2-classic-community/issues/64). Removes the wire32 / auto-retry chain for new saves; legacy loaders stay.
- **ASM retirement.** Once profiling confirms the CPP path is fast enough on all targets, the `ENABLE_ASM` option could be removed and the `*.ASM` files retired. The CPP equivalents are already canonical; equivalence is already tested.

---

## Iterating on this doc

When you touch a file referenced here, check that the line numbers still match. When you find a new platform assumption that is not listed, add a row in the relevant section with a citation. When a status changes (a workaround lands or a root-cause fix removes one), update the badge.
