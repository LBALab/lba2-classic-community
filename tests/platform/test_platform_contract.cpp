/* An SDL-free link test for the real engine facades and input policy.
   The table below is a test fixture, not an additional selectable backend. */
#include "../test_harness.h"

#include <PLATFORM/LETTERBOX.H>
#include <PLATFORM/PLATFORM.H>
#include <SVGA/DIRTYBOX.H>
#include <SVGA/SCREEN.H>
#include <SVGA/SDL.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/EVENTS.H>
#include <SYSTEM/INPUT.H>
#include <SYSTEM/KEYBOARD.H>
#include <SYSTEM/KEYBOARD_KEYS.H>
#include <SYSTEM/MOUSE.H>
#include <SYSTEM/TIMER.H>
#include <SYSTEM/WINDOW.H>

#include "JOYSTICK.H"
#include "TOUCH_INPUT.H"
#include "INPUT_BINDINGS.H"

#include <cstdlib>
#include <cstring>
#include <vector>

extern "C" int Platform_HeaderProbe(void);
extern "C" S32 LastInputWasKeyboard;

struct PlatformGamepad {
    U32 id;
};

extern "C" {
void *Log = NULL;
void *Screen = NULL;
U32 ModeDesiredX = 8;
U32 ModeDesiredY = 6;
U32 TabOffLine[ADELINE_MAX_Y_RES];
S32 BoxCleanClip = 0;
U8 BinGphMouse[4096];
U8 Font8x8[256 * 8];
U32 SizeChar = 8;
S32 CubeMode = 0;
S32 GamepadCameraAnalog = 0;
S32 FollowCamera = 0;
}
S32 FollowCamIsoTakesStick(void) { return 0; }

namespace {
U64 s_ticks = 1000;
U32 s_lastDelay = 0;
U8 s_keyboard[PLATFORM_SCANCODE_COUNT];
U32 s_harnessKey = 0;
U32 s_recordKey = 0;
std::vector<PlatformEvent> s_events;
size_t s_eventIndex = 0;
int s_pumps = 0;
int s_dirtyBoxes = 0;
int s_pauseCalls = 0;
int s_resumeCalls = 0;
bool s_windowInitialized = false;
bool s_fullscreen = false;
PlatformSurfaceKind s_surface = PLATFORM_SURFACE_SOFTWARE;
int s_glCalls = 0;
int s_glInterval = -1;
bool s_vsync = true;
int s_presentFilter = PLATFORM_FILTER_NEAREST;
bool s_relativeMouse = false;
bool s_mouseGrab = false;
bool s_keepWindowSize = false;
U32 s_width = 0;
U32 s_height = 0;
int s_presentCalls = 0;
std::vector<U32> s_presented;
U8 s_presentedPalette[256 * 3];
char s_presentOrder[32];
int s_orderLength = 0;
PlatformGamepad s_pad = {42};
bool s_padPresent = true;
bool s_buttons[PLATFORM_GAMEPAD_BUTTON_COUNT];
S16 s_axes[PLATFORM_GAMEPAD_AXIS_COUNT];
/* A second pad, away unless a test brings it. */
PlatformGamepad s_pad2 = {43};
bool s_pad2Present = false;
bool s_buttons2[PLATFORM_GAMEPAD_BUTTON_COUNT];
S16 s_axes2[PLATFORM_GAMEPAD_AXIS_COUNT];
int s_padsOpen = 0;
U32 s_rng = 0xDEADBEEF;

U32 NextRandom() {
    s_rng = s_rng * 1103515245u + 12345u;
    return (s_rng >> 16) & 0x7FFF;
}
void Noop() {}
bool Success() { return true; }
U64 Ticks() { return s_ticks; }
void Delay(U32 ms) {
    s_lastDelay = ms;
    s_ticks += ms;
}
const char *Error() { return "fixture failure"; }
void LogOutput(PlatformLogFn, void *) {}
void Pump() { s_pumps++; }
bool Poll(PlatformEvent *event) {
    if (s_eventIndex == s_events.size())
        return false;
    *event = s_events[s_eventIndex++];
    return true;
}
void Queue(PlatformEventType type) {
    PlatformEvent event = {};
    event.type = type;
    s_events.push_back(event);
}
void ResetEvents() {
    s_events.clear();
    s_eventIndex = 0;
}
const U8 *Keyboard() { return s_keyboard; }
U32 Keycode(S32 scancode, U16) {
    if (scancode == K_A)
        return 'q'; /* The backend, not the engine, owns the layout. */
    if (scancode >= K_A && scancode <= K_Z)
        return 'a' + scancode - K_A;
    if (scancode == K_UP)
        return A_UP;
    return 0;
}
const char *KeyName(S32) { return "Fixture key"; }
bool FixtureWindowInit(const char *title) {
    ASSERT_TRUE(strcmp(title, "Contract fixture") == 0);
    s_windowInitialized = true;
    return true;
}
bool WindowInitialized() { return s_windowInitialized; }
void FixtureWindowEnd() { s_windowInitialized = false; }
bool CreateWindow(U32 w, U32 h, bool fullscreen) {
    s_width = w;
    s_height = h;
    s_fullscreen = fullscreen;
    return true;
}
void DestroyWindow() {
    s_width = s_height = 0;
}
bool ResizeWindow(U32 w, U32 h, bool keep) {
    s_width = w;
    s_height = h;
    s_keepWindowSize = keep;
    return true;
}
bool WindowSize(S32 *w, S32 *h) {
    *w = (S32)s_width * 2;
    *h = (S32)s_height * 2;
    return true;
}
bool DisplaySize(U32 *w, U32 *h) {
    *w = 1280;
    *h = 720;
    return true;
}
void SurfaceCoords(S32 x, S32 y, S32 *sx, S32 *sy) {
    *sx = x / 2;
    *sy = y / 2;
}
void Fullscreen(bool enabled) { s_fullscreen = enabled; }
bool GetFullscreen() { return s_fullscreen; }
void VSync(bool enabled) { s_vsync = enabled; }
bool PresentFilter(PlatformPresentFilter mode) {
    if (mode == PLATFORM_FILTER_PIXELART)
        return false;
    s_presentFilter = mode;
    return true;
}
bool SetSurface(PlatformSurfaceKind kind) {
    if (kind == PLATFORM_SURFACE_GPU_DEVICE)
        return false;
    s_surface = kind;
    return true;
}
PlatformSurfaceKind CurrentSurface() { return s_surface; }
bool DrawableSize(uint32_t *width, uint32_t *height) {
    *width = 2 * s_width;
    *height = 2 * s_height;
    return true;
}
const struct GpuRendererBackend *NoGpuRenderer() { return NULL; }
bool GLCall() { return ++s_glCalls > 0; }
void GLAction() { ++s_glCalls; }
void *GLProc(const char *name) { return strcmp(name, "glClear") == 0 ? (void *)&s_glCalls : NULL; }
bool GLInterval(int32_t interval) {
    s_glInterval = interval;
    return true;
}
void RelativeMouse(bool enabled) { s_relativeMouse = enabled; }
void MouseGrab(bool enabled) { s_mouseGrab = enabled; }
void NotePresent(char stage) {
    s_presentOrder[s_orderLength++] = stage;
    s_presentOrder[s_orderLength] = '\0';
}
bool Present(const PlatformFrame *frame) {
    s_presentCalls++;
    ASSERT_EQ_UINT(s_width, frame->width);
    ASSERT_EQ_UINT(s_height, frame->height);
    s_presented.resize((size_t)frame->width * frame->height);
    memcpy(s_presentedPalette, frame->palette_rgb, sizeof(s_presentedPalette));
    bool converted = Platform_ConvertIndexedFrame(frame, &s_presented[0], frame->width * 4);
    if (converted && frame->overlay)
        frame->overlay(&s_presented[0], frame->width * 4, frame->width, frame->height, frame->palette_rgb);
    NotePresent('P');
    return converted;
}
U32 *Gamepads(S32 *count) {
    U32 *ids = (U32 *)malloc(3 * sizeof(U32));
    S32 n = 0;
    if (s_padPresent)
        ids[n++] = s_pad.id;
    if (s_pad2Present)
        ids[n++] = s_pad2.id;
    ids[n] = 0;
    *count = n;
    return ids;
}
PlatformGamepad *OpenPad(U32 id) {
    PlatformGamepad *pad = s_padPresent && id == s_pad.id ? &s_pad : s_pad2Present && id == s_pad2.id ? &s_pad2
                                                                                                      : NULL;
    s_padsOpen += pad != NULL;
    return pad;
}
void ClosePad(PlatformGamepad *) { s_padsOpen--; }
const char *PadName(PlatformGamepad *pad) { return pad == &s_pad2 ? "Second pad" : "Fixture pad"; }
PlatformGamepadKind PadKind(PlatformGamepad *pad) {
    return pad == &s_pad2 ? PLATFORM_GAMEPAD_KIND_NINTENDO : PLATFORM_GAMEPAD_KIND_XBOX;
}
bool Button(PlatformGamepad *pad, PlatformGamepadButton button) {
    return pad == &s_pad2 ? s_buttons2[button] : s_buttons[button];
}
S16 Axis(PlatformGamepad *pad, PlatformGamepadAxis axis) { return pad == &s_pad2 ? s_axes2[axis] : s_axes[axis]; }
void PauseAudio() { s_pauseCalls++; }
void ResumeAudio() { s_resumeCalls++; }
void BeginPresent() { NotePresent('B'); }
void EndPresent() { NotePresent('E'); }
void MainOverlay(U32 *pixels, U32, U32, U32, const U8 *) {
    NotePresent('M');
    pixels[0] = 0xFF123456;
}
void TopOverlay(U32 *pixels, U32, U32, U32, const U8 *) {
    ASSERT_EQ_UINT(0xFF123456, pixels[0]);
    NotePresent('O');
    pixels[0] = 0xFFABCDEF;
}
void PaletteChangingOverlay(U32 *, U32, U32, U32, const U8 *palette) {
    U8 original[768];
    memcpy(original, palette, sizeof(original));
    SetVideoPaletteCol(7, 91, 92, 93);
    ASSERT_MEM_EQ(original, palette, sizeof(original));
}
void SetExpectedKey(U8 *keys, U32 key) {
    if (key < 256)
        keys[key] |= 0x80;
    else
        keys[256 - 32 + (key >> 3)] |= (U8)(1u << (key & 7));
}
PlatformInterface Fixture() {
    PlatformInterface api = {};
    api.name = "contract-fixture";
    api.capabilities.windowed = true;
    api.capabilities.touch_overlay = true;
    api.capabilities.touch_recenter = true;
    api.system.init = Success;
    api.system.shutdown = Noop;
    api.system.get_error = Error;
    api.system.ticks_ms = Ticks;
    api.system.delay_ms = Delay;
    api.system.set_log_output = LogOutput;
    api.events.init = Success;
    api.events.shutdown = Noop;
    api.events.pump = Pump;
    api.events.poll = Poll;
    api.window.init = FixtureWindowInit;
    api.window.shutdown = FixtureWindowEnd;
    api.window.initialized = WindowInitialized;
    api.window.create = CreateWindow;
    api.window.destroy = DestroyWindow;
    api.window.resize = ResizeWindow;
    api.window.size = WindowSize;
    api.window.display_size = DisplaySize;
    api.window.primary_display_size = DisplaySize;
    api.window.surface_coords = SurfaceCoords;
    api.window.set_fullscreen = Fullscreen;
    api.window.get_fullscreen = GetFullscreen;
    api.window.is_fullscreen = GetFullscreen;
    api.window.set_vsync = VSync;
    api.window.set_present_filter = PresentFilter;
    api.window.set_relative_mouse = RelativeMouse;
    api.window.set_mouse_grab = MouseGrab;
    api.window.present = Present;
    api.window.set_surface = SetSurface;
    api.window.surface = CurrentSurface;
    api.window.drawable_size = DrawableSize;
    api.window.gpu_renderer = NoGpuRenderer;
    api.gl.create_context = GLCall;
    api.gl.destroy_context = GLAction;
    api.gl.make_current = GLCall;
    api.gl.proc_address = GLProc;
    api.gl.swap = GLAction;
    api.gl.set_swap_interval = GLInterval;
    api.input.keyboard_state = Keyboard;
    api.input.keycode = Keycode;
    api.input.scancode_name = KeyName;
    api.input.init_gamepads = Success;
    api.input.shutdown_gamepads = Noop;
    api.input.gamepads = Gamepads;
    api.input.open_gamepad = OpenPad;
    api.input.close_gamepad = ClosePad;
    api.input.gamepad_name = PadName;
    api.input.gamepad_kind = PadKind;
    api.input.gamepad_button = Button;
    api.input.gamepad_axis = Axis;
    api.host.free_memory = free;
    return api;
}
} // namespace

extern "C" const PlatformInterface g_platform = Fixture();

extern "C" void BoxStaticAdd(S32, S32, S32, S32) { s_dirtyBoxes++; }
extern "C" S32 IsAndroidTVDevice() { return 0; }
extern "C" void ApplyHarnessKeys() {
    if (s_harnessKey) {
        SetExpectedKey(TabKeys, s_harnessKey);
        if (!Key)
            Key = s_harnessKey;
    }
}
extern "C" void Record_PollHook() {
    if (s_recordKey) {
        memset(TabKeys, 0, sizeof(TabKeys));
        SetExpectedKey(TabKeys, s_recordKey);
        Key = s_recordKey;
    }
}

static void test_c_header_and_window_dispatch() {
    ASSERT_TRUE(Platform_HeaderProbe());
    ASSERT_TRUE(Window_SupportsWindowedMode());
    ASSERT_TRUE(!Window_CanLoseNativeWindow());
    U32 width = 0, height = 0;
    ASSERT_TRUE(Window_GetDisplayDimensions(&width, &height));
    ASSERT_EQ_UINT(1280, width);
    ASSERT_EQ_UINT(720, height);
    ASSERT_TRUE(Window_GetPrimaryDisplayDimensions(&width, &height));
    SetWindowFullscreen(true);
    ASSERT_TRUE(GetWindowFullscreen());
    ASSERT_TRUE(Window_IsFullscreen());
    SetWindowFullscreen(false);
    Window_SetVSync(0);
    ASSERT_TRUE(!s_vsync);
    ASSERT_TRUE(Window_SetPresentFilter(PLATFORM_FILTER_LINEAR));
    ASSERT_EQ_INT(PLATFORM_FILTER_LINEAR, s_presentFilter);
    ASSERT_TRUE(!Window_SetPresentFilter(PLATFORM_FILTER_PIXELART));
    ASSERT_EQ_INT(PLATFORM_FILTER_LINEAR, s_presentFilter);
    SetWindowRelativeMouse(true);
    ASSERT_TRUE(s_relativeMouse);
    SetWindowMouseGrab(true);
    ASSERT_TRUE(s_mouseGrab);
    SetWindowMouseGrab(false);
    ASSERT_TRUE(!s_mouseGrab);
    ASSERT_TRUE(ResizeWindowSurface(8, 6, true));
    ASSERT_TRUE(s_keepWindowSize);
    S32 x = 0, y = 0;
    WindowToSurfaceCoords(12, 8, &x, &y);
    ASSERT_EQ_INT(6, x);
    ASSERT_EQ_INT(4, y);

    ASSERT_EQ_INT(PLATFORM_SURFACE_SOFTWARE, Window_Surface());
    ASSERT_TRUE(Window_SetSurface(PLATFORM_SURFACE_OPENGL));
    ASSERT_EQ_INT(PLATFORM_SURFACE_OPENGL, Window_Surface());
    ASSERT_TRUE(!Window_SetSurface(PLATFORM_SURFACE_GPU_DEVICE));
    ASSERT_EQ_INT(PLATFORM_SURFACE_OPENGL, Window_Surface());
    ASSERT_TRUE(Window_DrawableSize(&width, &height));
    ASSERT_EQ_UINT(16, width);
    ASSERT_EQ_UINT(12, height);
    s_glCalls = 0;
    ASSERT_TRUE(Window_CreateGLContext());
    ASSERT_TRUE(Window_GLMakeCurrent());
    Window_GL_SwapWindow();
    Window_DestroyGLContext();
    ASSERT_EQ_INT(4, s_glCalls);
    ASSERT_TRUE(Window_GLProcAddress("glClear") == (void *)&s_glCalls);
    ASSERT_TRUE(Window_GLProcAddress("glNothing") == NULL);
    ASSERT_TRUE(Window_GLSetSwapInterval(0));
    ASSERT_EQ_INT(0, s_glInterval);
    ASSERT_TRUE(Window_SetSurface(PLATFORM_SURFACE_SOFTWARE));
}

/* A GPU renderer's vsync setter gets the choice made before it registered, and
   every one after; the platform's own setting follows as before. */
static S32 s_gpuVSyncSeen = -1;
static void GpuVSync(S32 enabled) { s_gpuVSyncSeen = enabled; }
static void test_gpu_vsync_hook() {
    Window_SetVSync(0);
    ASSERT_TRUE(!s_vsync);
    Window_SetGpuVSyncHook(GpuVSync);
    ASSERT_EQ_INT(0, s_gpuVSyncSeen);
    Window_SetVSync(1);
    ASSERT_EQ_INT(1, s_gpuVSyncSeen);
    ASSERT_TRUE(s_vsync);
    Window_SetGpuVSyncHook(NULL);
    Window_SetVSync(0);
    ASSERT_EQ_INT(1, s_gpuVSyncSeen);
    Window_SetVSync(1);
}

/* Both renderers draw into this rectangle and the window maps the pointer back
   through it: the frame's aspect, centred, the bars either side equal. */
static void test_letterbox() {
    PlatformRect r = Platform_Letterbox(1280, 720, 640, 480);
    ASSERT_EQ_INT(160, r.x);
    ASSERT_EQ_INT(0, r.y);
    ASSERT_EQ_INT(960, r.w);
    ASSERT_EQ_INT(720, r.h);
    r = Platform_Letterbox(1000, 1000, 640, 480);
    ASSERT_EQ_INT(0, r.x);
    ASSERT_EQ_INT(125, r.y);
    ASSERT_EQ_INT(1000, r.w);
    ASSERT_EQ_INT(750, r.h);
    /* 848x480 in 1023x579: the computed width, 1023, already has the
       window's parity and fills it. */
    r = Platform_Letterbox(1023, 579, 848, 480);
    ASSERT_EQ_INT(0, r.x);
    ASSERT_EQ_INT(0, r.y);
    ASSERT_EQ_INT(1023, r.w);
    ASSERT_EQ_INT(579, r.h);
    /* An odd window: 960 rounds to 961, so both bars are 159. */
    r = Platform_Letterbox(1279, 720, 640, 480);
    ASSERT_EQ_INT(159, r.x);
    ASSERT_EQ_INT(961, r.w);
    ASSERT_EQ_INT(1279 - r.x - r.w, r.x);
    r = Platform_Letterbox(1280, 1001, 640, 480);
    ASSERT_EQ_INT(1280, r.w);
    ASSERT_EQ_INT(20, r.y);
    ASSERT_EQ_INT(1001 - r.y - r.h, r.y);
    r = Platform_Letterbox(0, 600, 640, 480);
    ASSERT_EQ_INT(0, r.w);
    ASSERT_EQ_INT(600, r.h);
}

/* A GPU backend gets the presented frame's palette indices as they are, or,
   when an overlay has to draw, the frame in ARGB with entry 0 see-through. */
static const void *s_gpuPixels = NULL;
static U32 s_gpuPitch = 0;
static S32 s_gpuIndexed = -1;
static std::vector<U32> s_gpuArgb;
static S32 s_gpuNeedsArgb = FALSE;
static void GpuPresent(const void *pixels, U32 pitch, U32 width, U32 height, S32, S32 indexed) {
    s_gpuPixels = pixels;
    s_gpuPitch = pitch;
    s_gpuIndexed = indexed;
    if (!indexed) {
        s_gpuArgb.resize((size_t)width * height);
        for (U32 y = 0; y < height; ++y)
            memcpy(&s_gpuArgb[(size_t)y * width], (const U8 *)pixels + (size_t)y * pitch, width * 4);
    }
}
static S32 GpuActive(void) { return TRUE; }
static S32 GpuNeedsArgb(void) { return s_gpuNeedsArgb; }
static void test_gpu_present() {
    std::vector<U8> indexed(8 * 6);
    for (size_t i = 0; i < indexed.size(); ++i)
        indexed[i] = (U8)(i % 4);
    Log = &indexed[0];
    ASSERT_TRUE(InitVideo());
    ASSERT_TRUE(CreateVideoSurface(8, 6));
    U8 palette[768];
    for (size_t i = 0; i < sizeof(palette); ++i)
        palette[i] = (U8)(i + 1);
    SetVideoPaletteSync(palette);
    const U32 *lut = GL_GetPaletteLUT();
    ASSERT_EQ_UINT(0xFF010203, lut[0]);
    ASSERT_EQ_UINT(0xFF040506, lut[1]);
    SetGpuPresentHooks(GpuPresent, GpuActive);
    SetPrePresentNeedsArgb(GpuNeedsArgb);
    T_BOX area = {0, 0, 8, 6};
    const int softwarePresents = s_presentCalls;
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(softwarePresents, s_presentCalls);
    ASSERT_TRUE(s_gpuPixels == Phys);
    ASSERT_EQ_INT(TRUE, s_gpuIndexed);
    ASSERT_EQ_UINT(8, s_gpuPitch);

    s_gpuNeedsArgb = TRUE;
    SetPrePresentCallback(MainOverlay);
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(FALSE, s_gpuIndexed);
    ASSERT_EQ_UINT(32, s_gpuPitch);
    ASSERT_EQ_UINT(0xFF123456, s_gpuArgb[0]);
    ASSERT_EQ_UINT(0xFF040506, s_gpuArgb[1]);
    ASSERT_EQ_UINT(0x00010203, s_gpuArgb[4]);
    SetPrePresentCallback(NULL);
    SetPrePresentNeedsArgb(NULL);
    SetGpuPresentHooks(NULL, NULL);
    s_gpuNeedsArgb = FALSE;
    DestroyVideoSurface();
    Log = NULL;
}

/* The present service runs first on every path, so a renderer switch it makes
   decides where that frame goes. A resize presents a GPU frame again, but not
   in the middle of drawing one. */
static int s_serviceCalls = 0;
static S32 s_serviceDropsGpu = FALSE;
static int s_gpuPresents = 0;
static void CountingGpuPresent(const void *pixels, U32 pitch, U32 width, U32 height, S32 filterLinear,
                               S32 indexed) {
    s_gpuPresents++;
    GpuPresent(pixels, pitch, width, height, filterLinear, indexed);
}
static bool s_serviceRemakesSurface = false;
static void PresentService(void) {
    s_serviceCalls++;
    if (s_serviceDropsGpu)
        SetGpuPresentHooks(NULL, NULL);
    if (s_serviceRemakesSurface)
        ResizeVideoSurface(8, 6);
}
static void test_gpu_present_service() {
    std::vector<U8> indexed(8 * 6, 1);
    Log = &indexed[0];
    ASSERT_TRUE(InitVideo());
    ASSERT_TRUE(CreateVideoSurface(8, 6));
    U8 palette[768] = {0};
    SetVideoPaletteSync(palette);
    SetPresentServiceCallback(PresentService);
    SetGpuPresentHooks(CountingGpuPresent, GpuActive);
    T_BOX area = {0, 0, 8, 6};
    s_serviceCalls = 0;
    s_gpuPresents = 0;
    const int softwarePresents = s_presentCalls;
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(1, s_serviceCalls);
    ASSERT_EQ_INT(1, s_gpuPresents);
    ASSERT_EQ_INT(TRUE, s_gpuIndexed);
    ASSERT_EQ_INT(softwarePresents, s_presentCalls);

    PlatformEvent resized;
    memset(&resized, 0, sizeof(resized));
    resized.type = PLATFORM_EVENT_WINDOW_RESIZED;
    HandleEventsVideo(&resized);
    ASSERT_EQ_INT(2, s_gpuPresents);
    ASSERT_EQ_INT(1, s_serviceCalls);
    LockVideoSurface();
    HandleEventsVideo(&resized);
    ASSERT_EQ_INT(2, s_gpuPresents);
    UnlockVideoSurface();

    s_serviceDropsGpu = TRUE;
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(2, s_serviceCalls);
    ASSERT_EQ_INT(2, s_gpuPresents);
    ASSERT_EQ_INT(softwarePresents + 1, s_presentCalls);
    HandleEventsVideo(&resized);
    ASSERT_EQ_INT(2, s_gpuPresents);

    /* A surface the service remakes is blank: that frame is not presented, on
       either path, and the next one is. */
    s_serviceDropsGpu = FALSE;
    s_serviceRemakesSurface = true;
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(3, s_serviceCalls);
    ASSERT_EQ_INT(softwarePresents + 1, s_presentCalls);
    SetGpuPresentHooks(CountingGpuPresent, GpuActive);
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(4, s_serviceCalls);
    ASSERT_EQ_INT(2, s_gpuPresents);
    s_serviceRemakesSurface = false;
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(3, s_gpuPresents);

    SetPresentServiceCallback(NULL);
    SetGpuPresentHooks(NULL, NULL);
    DestroyVideoSurface();
    Log = NULL;
    s_presentCalls = softwarePresents; /* later tests count from here */
}

static int ConsumeKey(const PlatformEvent *event) {
    return event->type == PLATFORM_EVENT_KEY_DOWN;
}

static void test_keyboard_layout_filters_and_replay_order() {
    memset(s_keyboard, 0, sizeof(s_keyboard));
    memset(TabKeys, 0, sizeof(TabKeys));
    s_keyboard[K_A] = 1;
    s_keyboard[K_Z] = 1;
    ManageKeyboard();
    ASSERT_EQ_INT(K_A, Key);
    ASSERT_EQ_INT('q', GetAscii());
    ASSERT_EQ_INT(0, GetAscii());
    ASSERT_TRUE(CheckKey(K_Z));
    memset(s_keyboard, 0, sizeof(s_keyboard));
    ManageKeyboard();
    ASSERT_EQ_INT(0, GetAscii());

    s_harnessKey = K_A;
    ManageKeyboard();
    ASSERT_EQ_INT('q', GetAscii());
    s_recordKey = K_B;
    ManageKeyboard();
    ASSERT_EQ_INT(K_B, Key);
    ASSERT_TRUE(!CheckKey(K_A));
    ASSERT_TRUE(CheckKey(K_B));
    s_recordKey = s_harnessKey = 0;

    ResetEvents();
    LastInputWasKeyboard = 0;
    Queue(PLATFORM_EVENT_KEY_DOWN);
    SetEventFilter(ConsumeKey);
    ManageEvents();
    ASSERT_EQ_INT(0, LastInputWasKeyboard);
    SetEventFilter(NULL);
    Queue(PLATFORM_EVENT_KEY_DOWN);
    ManageEvents();
    ASSERT_EQ_INT(1, LastInputWasKeyboard);
    ResetEvents();

    for (int round = 0; round < 40; ++round) {
        U8 expected[TABKEYS_NUM_KEYS] = {};
        memset(TabKeys, 0, sizeof(TabKeys));
        memset(s_keyboard, 0, sizeof(s_keyboard));
        for (int i = 0; i < 8; ++i) {
            U32 key = K_A + NextRandom() % 26;
            s_keyboard[key] = 1;
            SetExpectedKey(expected, key);
        }
        ManageKeyboard();
        ASSERT_MEM_EQ(expected, TabKeys, sizeof(expected));
    }
    memset(s_keyboard, 0, sizeof(s_keyboard));
    memset(TabKeys, 0, sizeof(TabKeys));
}

static void test_mouse_and_focus_event_order() {
    InitMouse();
    ResetEvents();
    PlatformEvent motion = {};
    motion.type = PLATFORM_EVENT_MOUSE_MOTION;
    motion.motion.x = 12;
    motion.motion.y = 8;
    motion.motion.xrel = 4;
    motion.motion.yrel = 4;
    motion.motion.touch = true; // made by a finger: moves, but keeps touch
    s_events.push_back(motion);
    LastInputWasTouch = 1;
    ManageEvents();
    ManageMouse();
    ASSERT_EQ_INT(2, MouseXDep);
    ASSERT_EQ_INT(2, MouseYDep);
    ASSERT_EQ_UINT(6, MouseX);
    ASSERT_EQ_UINT(4, MouseY);
    ASSERT_EQ_INT(0, LastInputWasKeyboard);
    ASSERT_EQ_INT(1, LastInputWasTouch);
    ResetEvents();
    motion.motion.touch = false; // a real mouse hands the device back
    s_events.push_back(motion);
    ManageEvents();
    ManageMouse();
    ASSERT_EQ_INT(0, LastInputWasTouch);
    ResetEvents();
    PlatformEvent button = {};
    button.type = PLATFORM_EVENT_MOUSE_BUTTON_DOWN;
    button.button.button = PLATFORM_BUTTON_RIGHT;
    s_events.push_back(button);
    PlatformEvent wheel = {};
    wheel.type = PLATFORM_EVENT_MOUSE_WHEEL;
    wheel.wheel.y = 30;
    s_events.push_back(wheel);
    ManageEvents();
    ASSERT_EQ_INT(2, Click);
    ASSERT_EQ_INT(8, ConsumeMouseWheelY());
    ResetEvents();
    button.type = PLATFORM_EVENT_MOUSE_BUTTON_UP;
    s_events.push_back(button);
    ManageEvents();
    ASSERT_EQ_INT(0, Click);

    ResetEvents();
    s_ticks = 1000;
    InitTimer();
    SetTimerHR(0);
    AppActive = true;
    SetAppFocusAudioHooks(PauseAudio, ResumeAudio);
    Queue(PLATFORM_EVENT_WINDOW_FOCUS_LOST);
    Queue(PLATFORM_EVENT_WINDOW_FOCUS_LOST);
    ManageEvents();
    s_ticks += 50;
    ManageTime();
    ASSERT_EQ_UINT(0, TimerRefHR);
    ASSERT_EQ_INT(1, s_pauseCalls);
    ASSERT_TRUE(!AppActive);
    s_dirtyBoxes = 0;
    Queue(PLATFORM_EVENT_WINDOW_FOCUS_GAINED);
    Queue(PLATFORM_EVENT_WINDOW_FOCUS_GAINED);
    ManageEvents();
    ManageTime();
    ASSERT_EQ_UINT(0, TimerRefHR); // the 50 ms away are dropped, not caught up on
    s_ticks += 16;
    ManageTime();
    ASSERT_EQ_UINT(16, TimerRefHR); // and the clock runs again
    ASSERT_EQ_INT(1, s_resumeCalls);
    ASSERT_EQ_INT(1, s_dirtyBoxes);
    ASSERT_TRUE(AppActive);
    ResetEvents();
}

static void test_wall_clock_wrap_and_fixed_dt() {
    s_ticks = UINT32_C(0xFFFFFFF0);
    ASSERT_EQ_INT(32, Timer_SleepUntil(0x10));
    ASSERT_EQ_UINT(32, s_lastDelay);
    ASSERT_EQ_INT(-1, Timer_SleepUntil(0x0F));
    s_ticks = 1000;
    InitTimer();
    Timer_EnableFixedDt(16);
    Timer_FixedDtAdvance();
    ManageTime();
    ASSERT_EQ_UINT(16, TimerRefHR);
    s_ticks += 5000;
    ManageTime();
    ASSERT_EQ_UINT(16, TimerRefHR);
    Timer_FixedDtAdvance();
    ManageTime();
    ASSERT_EQ_UINT(32, TimerRefHR);
    Timer_DisableFixedDt();
}

/* A paced clock (a recording's) with one tick `over` ms late, then a fade's thirteen steps:
   how long those take of the host's clock. Every step is 16 ms of game time either way. */
static U64 paced_fade_after(U64 over) {
    s_ticks = 1000;
    InitTimer();
    Timer_EnableFixedDt(16);
    Timer_SetFixedDtPaced(1);
    Timer_FixedDtAdvance();
    s_ticks += 16 + over;
    Timer_FixedDtAdvance();
    ManageTime();
    const U32 clock = TimerRefHR;
    const U64 start = s_ticks;
    for (int i = 0; i < 13; i++)
        Timer_FixedDtPump();
    ManageTime();
    ASSERT_EQ_UINT(13 * 16, TimerRefHR - clock);
    Timer_DisableFixedDt();
    return s_ticks - start;
}

static void test_a_paced_clock_repays_a_slow_tick_and_not_a_load() {
    ASSERT_EQ_UINT(208, paced_fade_after(0));
    /* A frame a little late is made up for, which is what keeps the game at real time. */
    ASSERT_EQ_UINT(208 - 20, paced_fade_after(20));
    /* A scene load is not: repaid, it takes the fade that follows it with it. */
    ASSERT_EQ_UINT(208, paced_fade_after(150));
    ASSERT_EQ_UINT(208, paced_fade_after(400));
    ASSERT_EQ_UINT(208, paced_fade_after(5000));

    /* Frames longer than a step for as long as something slow is up, then quick ones: the game
       is slow meanwhile and must not run fast after to win it back. */
    s_ticks = 1000;
    InitTimer();
    Timer_EnableFixedDt(16);
    Timer_SetFixedDtPaced(1);
    for (int i = 0; i < 100; i++) {
        Timer_FixedDtAdvance();
        s_ticks += 25;
    }
    const U64 start = s_ticks;
    for (int i = 0; i < 16; i++)
        Timer_FixedDtAdvance();
    ASSERT_TRUE(s_ticks - start >= 16 * 16 - 48);
    Timer_DisableFixedDt();
}

static void test_gamepad_deadzone_defaults_and_boundaries() {
    ASSERT_EQ_INT(LBA2_GAMEPAD_DEADZONE_DEFAULT, JoystickDeadzone);
    const S32 savedAnalog = GamepadCameraAnalog;
    GamepadCameraAnalog = 0;
    memset(s_buttons, 0, sizeof(s_buttons));
    InitJoystick();
    const PlatformGamepadAxis leftAxes[] = {PLATFORM_GAMEPAD_AXIS_LEFTX, PLATFORM_GAMEPAD_AXIS_LEFTY};
    const PlatformGamepadAxis rightAxes[] = {PLATFORM_GAMEPAD_AXIS_RIGHTX, PLATFORM_GAMEPAD_AXIS_RIGHTY};
    const U32 leftKeys[][2] = {
        {K_GAMEPAD_LSTICK_LEFT, K_GAMEPAD_LSTICK_RIGHT},
        {K_GAMEPAD_LSTICK_UP, K_GAMEPAD_LSTICK_DOWN}};
    const U32 rightKeys[][2] = {
        {K_GAMEPAD_RSTICK_LEFT, K_GAMEPAD_RSTICK_RIGHT},
        {K_GAMEPAD_RSTICK_UP, K_GAMEPAD_RSTICK_DOWN}};
    for (int axis = 0; axis < 2; ++axis) {
        for (int direction = 0; direction < 2; ++direction) {
            for (int offset = -1; offset <= 1; ++offset) {
                memset(s_axes, 0, sizeof(s_axes));
                const S16 value = (S16)((direction ? 1 : -1) * (LBA2_GAMEPAD_DEADZONE_DEFAULT + offset));
                s_axes[leftAxes[axis]] = s_axes[rightAxes[axis]] = value;
                UpdateJoystick();
                U8 expected[TABKEYS_NUM_KEYS] = {};
                if (offset >= 0) {
                    SetExpectedKey(expected, leftKeys[axis][direction]);
                    SetExpectedKey(expected, rightKeys[axis][direction]);
                }
                ASSERT_MEM_EQ(expected, TabKeys, sizeof(expected));
            }
        }
    }
    memset(s_axes, 0, sizeof(s_axes));
    UpdateJoystick();
    EndJoystick();
    GamepadCameraAnalog = savedAnalog;
}

static void test_gamepad_state_edges_and_hotplug() {
    memset(TabKeys, 0, sizeof(TabKeys));
    InitJoystick();
    ASSERT_TRUE(JoystickIsPresent());
    ASSERT_TRUE(strcmp(JoystickGetName(), "Fixture pad") == 0);
    UpdateJoystick();
    ASSERT_EQ_UINT(0, JoystickFirstPressedScancode());
    s_buttons[PLATFORM_GAMEPAD_BUTTON_SOUTH] = true;
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFTX] = 24000;
    s_axes[PLATFORM_GAMEPAD_AXIS_RIGHTY] = -24000;
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFT_TRIGGER] = 24000;
    UpdateJoystick();
    ASSERT_TRUE(CheckKey(K_GAMEPAD_A));
    ASSERT_TRUE(CheckKey(K_GAMEPAD_LSTICK_RIGHT));
    ASSERT_TRUE(CheckKey(K_GAMEPAD_RSTICK_UP));
    ASSERT_TRUE(CheckKey(K_GAMEPAD_LTRIGGER));
    ASSERT_EQ_UINT(K_GAMEPAD_A, JoystickFirstPressedScancode());
    UpdateJoystick();
    ASSERT_EQ_UINT(0, JoystickFirstPressedScancode());
    S16 x = 0, y = 0;
    JoystickGetRightStick(&x, &y);
    ASSERT_EQ_INT(0, x);
    ASSERT_EQ_INT(-24000, y);

    memset(s_buttons, 0, sizeof(s_buttons));
    memset(s_axes, 0, sizeof(s_axes));
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFTX] = 7999;
    UpdateJoystick();
    ASSERT_TRUE(!CheckKey(K_GAMEPAD_LSTICK_RIGHT));
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFTX] = 0;

    const U32 keys[] = {
        K_GAMEPAD_A, K_GAMEPAD_B, K_GAMEPAD_X, K_GAMEPAD_Y,
        K_GAMEPAD_BACK, K_GAMEPAD_GUIDE, K_GAMEPAD_START,
        K_GAMEPAD_LSTICK_BTN, K_GAMEPAD_RSTICK_BTN,
        K_GAMEPAD_LSHOULDER, K_GAMEPAD_RSHOULDER,
        K_GAMEPAD_DPAD_UP, K_GAMEPAD_DPAD_DOWN,
        K_GAMEPAD_DPAD_LEFT, K_GAMEPAD_DPAD_RIGHT};
    for (int round = 0; round < 40; ++round) {
        U8 expected[TABKEYS_NUM_KEYS] = {};
        memset(TabKeys, 0, sizeof(TabKeys));
        for (int i = 0; i < PLATFORM_GAMEPAD_BUTTON_COUNT; ++i) {
            s_buttons[i] = (NextRandom() & 1) != 0;
            if (s_buttons[i])
                SetExpectedKey(expected, keys[i]);
        }
        UpdateJoystick();
        ASSERT_MEM_EQ(expected, TabKeys, sizeof(expected));
    }

    ResetEvents();
    PlatformEvent removed = {};
    removed.type = PLATFORM_EVENT_GAMEPAD_REMOVED;
    removed.gdevice.which = s_pad.id;
    s_padPresent = false;
    s_events.push_back(removed);
    ManageEvents();
    ASSERT_TRUE(!JoystickIsPresent());
    U8 empty[TABKEYS_NUM_KEYS] = {};
    ASSERT_MEM_EQ(empty, TabKeys, sizeof(empty));
    Joystick_SetVirtualPad(1);
    ASSERT_TRUE(JoystickIsPresent());
    Joystick_SetVirtualPad(0);
    EndJoystick();
    ResetEvents();
}

static void PadEvent(PlatformEventType type, U32 id, S16 value = 0) {
    PlatformEvent event = {};
    event.type = type;
    if (type == PLATFORM_EVENT_GAMEPAD_AXIS_MOTION) {
        event.gaxis.which = id;
        event.gaxis.axis = PLATFORM_GAMEPAD_AXIS_LEFTX;
        event.gaxis.value = value;
    } else {
        event.gdevice.which = id;
    }
    ResetEvents();
    s_events.push_back(event);
    ManageEvents();
    ResetEvents();
}

static void ClearPads() {
    memset(s_buttons, 0, sizeof(s_buttons));
    memset(s_buttons2, 0, sizeof(s_buttons2));
    memset(s_axes, 0, sizeof(s_axes));
    memset(s_axes2, 0, sizeof(s_axes2));
    memset(TabKeys, 0, sizeof(TabKeys));
}

static void SetSticks(S16 lx, S16 ly, S16 rx, S16 ry, S16 lt, S16 rt) {
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFTX] = lx;
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFTY] = ly;
    s_axes[PLATFORM_GAMEPAD_AXIS_RIGHTX] = rx;
    s_axes[PLATFORM_GAMEPAD_AXIS_RIGHTY] = ry;
    s_axes[PLATFORM_GAMEPAD_AXIS_LEFT_TRIGGER] = lt;
    s_axes[PLATFORM_GAMEPAD_AXIS_RIGHT_TRIGGER] = rt;
}

/* A pad that rests off its centre, with the player's deadzone at 0. Play gets what the player
   asked for; a menu, a film and "any key" get nothing until a stick is pushed. */
static void test_gamepad_that_rests_off_its_centre() {
    const S32 savedDeadzone = JoystickDeadzone, savedAnalog = GamepadCameraAnalog;
    const U8 none[TABKEYS_NUM_KEYS] = {};
    GamepadCameraAnalog = 0;
    memset(s_buttons, 0, sizeof(s_buttons));
    SetSticks(0, 0, 0, 0, 0, 0);
    memset(TabKeys, 0, sizeof(TabKeys));
    InitJoystick();
    UpdateJoystick();
    JoystickDeadzone = 0;

    /* The centre is no direction, in play or out of it. */
    for (S32 gameplay = 0; gameplay < 2; ++gameplay) {
        Joystick_SetGameplay(gameplay);
        UpdateJoystick();
        ASSERT_MEM_EQ(none, TabKeys, sizeof(none));
    }

    /* Drift and slack, every way, as it goes from one side to the other. */
    static const S16 ways[][2] = {{3000, 0}, {2100, 2100}, {0, 3000}, {-2100, 2100}, {-3000, 0}, {-2100, -2100}, {0, -3000}, {2100, -2100}, {300, -40}};
    Joystick_SetGameplay(0);
    for (size_t i = 0; i < sizeof(ways) / sizeof(ways[0]); ++i) {
        SetSticks(ways[i][0], ways[i][1], ways[i][1], ways[i][0], 3000, 200);
        UpdateJoystick();
        ASSERT_MEM_EQ(none, TabKeys, sizeof(none));
        ASSERT_EQ_UINT(0, JoystickFirstPressedScancode());
    }

    /* In play the same drift is a direction, but nobody has pressed a key. */
    Joystick_SetGameplay(1);
    for (size_t i = 0; i < sizeof(ways) / sizeof(ways[0]); ++i) {
        SetSticks(ways[i][0], ways[i][1], ways[i][1], ways[i][0], 3000, 200);
        UpdateJoystick();
        ASSERT_TRUE(memcmp(none, TabKeys, sizeof(none)) != 0);
        ASSERT_EQ_UINT(0, JoystickFirstPressedScancode());
    }
    ASSERT_TRUE(CheckKey(K_GAMEPAD_LSTICK_RIGHT)); /* 300, -40 */
    ASSERT_TRUE(CheckKey(K_GAMEPAD_LTRIGGER));
    ASSERT_TRUE(CheckKey(K_GAMEPAD_RTRIGGER));

    /* Pushed on from there it is one, though its scancode was down already. Once. */
    SetSticks(20000, 0, 0, 0, 0, 0);
    UpdateJoystick();
    ASSERT_EQ_UINT(K_GAMEPAD_LSTICK_RIGHT, JoystickFirstPressedScancode());
    UpdateJoystick();
    ASSERT_EQ_UINT(0, JoystickFirstPressedScancode());
    SetSticks(0, 0, 0, 0, 3000, 0);
    UpdateJoystick();
    SetSticks(0, 0, 0, 0, 20000, 0);
    UpdateJoystick();
    ASSERT_EQ_UINT(K_GAMEPAD_LTRIGGER, JoystickFirstPressedScancode());

    /* A tenth of the way is a push in a menu as well, on either side of the line. */
    Joystick_SetGameplay(0);
    SetSticks(0, 0, 0, 0, 0, 0);
    UpdateJoystick();
    SetSticks(0, 3276, 0, 0, 0, 0);
    UpdateJoystick();
    ASSERT_MEM_EQ(none, TabKeys, sizeof(none));
    SetSticks(0, 3277, 0, 0, 0, 0);
    UpdateJoystick();
    ASSERT_TRUE(CheckKey(K_GAMEPAD_LSTICK_DOWN));
    ASSERT_EQ_UINT(K_GAMEPAD_LSTICK_DOWN, JoystickFirstPressedScancode());

    /* The player's own is what counts everywhere once it is the larger. */
    JoystickDeadzone = 12000;
    for (S32 gameplay = 0; gameplay < 2; ++gameplay) {
        Joystick_SetGameplay(gameplay);
        SetSticks(11999, 0, 0, -11999, 12000, 0);
        UpdateJoystick();
        ASSERT_MEM_EQ(none, TabKeys, sizeof(none));
        SetSticks(12000, 0, 0, -12000, 12001, 0);
        UpdateJoystick();
        ASSERT_TRUE(CheckKey(K_GAMEPAD_LSTICK_RIGHT));
        ASSERT_TRUE(CheckKey(K_GAMEPAD_RSTICK_UP));
        ASSERT_TRUE(CheckKey(K_GAMEPAD_LTRIGGER));
    }

    /* A stick at rest does not say that the pad is in use, which a save's name asks. */
    JoystickDeadzone = 0;
    LastInputWasKeyboard = 1;
    PadEvent(PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, s_pad.id, 1200);
    ASSERT_EQ_INT(1, LastInputWasKeyboard);
    PadEvent(PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, s_pad.id, 5000);
    ASSERT_EQ_INT(0, LastInputWasKeyboard);

    SetSticks(0, 0, 0, 0, 0, 0);
    Joystick_SetGameplay(0);
    UpdateJoystick();
    EndJoystick();
    JoystickDeadzone = savedDeadzone;
    GamepadCameraAnalog = savedAnalog;
}

static void test_gamepad_follows_the_one_touched() {
    ClearPads();
    s_padPresent = s_pad2Present = true;
    InitJoystick();
    ASSERT_EQ_INT(2, s_padsOpen);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_XBOX, JoystickGetKind());
    /* The host announces the pads it already listed: nothing opens twice. */
    PadEvent(PLATFORM_EVENT_GAMEPAD_ADDED, s_pad.id);
    PadEvent(PLATFORM_EVENT_GAMEPAD_ADDED, s_pad2.id);
    ASSERT_EQ_INT(2, s_padsOpen);
    ASSERT_EQ_INT(2, JoystickGetCount());

    /* A button on the other pad takes over, and that press reaches the game. */
    s_buttons2[PLATFORM_GAMEPAD_BUTTON_SOUTH] = true;
    PadEvent(PLATFORM_EVENT_GAMEPAD_BUTTON_DOWN, s_pad2.id);
    UpdateJoystick();
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_NINTENDO, JoystickGetKind());
    ASSERT_TRUE(strcmp(JoystickGetName(), "Second pad") == 0);
    ASSERT_TRUE(CheckKey(K_GAMEPAD_A));
    ASSERT_EQ_UINT(K_GAMEPAD_A, JoystickFirstPressedScancode());

    /* A stick does not while the pad in use holds something, nor does a small move, and
       neither counts as an input. */
    LastInputWasKeyboard = LastInputWasTouch = 1;
    PadEvent(PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, s_pad.id, 30000);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_NINTENDO, JoystickGetKind());
    s_buttons2[PLATFORM_GAMEPAD_BUTTON_SOUTH] = false;
    PadEvent(PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, s_pad.id, 12000);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_NINTENDO, JoystickGetKind());
    ASSERT_EQ_INT(1, LastInputWasKeyboard);
    ASSERT_EQ_INT(1, LastInputWasTouch);
    /* A worn stick on the pad in use does not hold the other one off. */
    s_axes2[PLATFORM_GAMEPAD_AXIS_LEFTX] = 9000;
    PadEvent(PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, s_pad.id, -30000);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_XBOX, JoystickGetKind());
    ASSERT_EQ_INT(0, LastInputWasKeyboard);
    ASSERT_EQ_INT(0, LastInputWasTouch);

    /* The other one going changes nothing; the one in use going leaves the one that stays. */
    s_pad2Present = false;
    PadEvent(PLATFORM_EVENT_GAMEPAD_REMOVED, s_pad2.id);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_XBOX, JoystickGetKind());
    ASSERT_EQ_INT(1, s_padsOpen);
    s_pad2Present = true;
    PadEvent(PLATFORM_EVENT_GAMEPAD_ADDED, s_pad2.id);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_XBOX, JoystickGetKind());
    s_buttons[PLATFORM_GAMEPAD_BUTTON_EAST] = true;
    UpdateJoystick();
    ASSERT_TRUE(CheckKey(K_GAMEPAD_B));
    s_padPresent = false;
    PadEvent(PLATFORM_EVENT_GAMEPAD_REMOVED, s_pad.id);
    ASSERT_TRUE(!CheckKey(K_GAMEPAD_B));
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_NINTENDO, JoystickGetKind());
    ASSERT_EQ_INT(1, JoystickGetCount());

    /* A pad that would not open when it came is tried again when the one in use goes. */
    s_padPresent = true;
    s_pad2Present = false;
    PadEvent(PLATFORM_EVENT_GAMEPAD_REMOVED, s_pad2.id);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_XBOX, JoystickGetKind());

    EndJoystick();
    ASSERT_EQ_INT(0, s_padsOpen);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_NONE, JoystickGetKind());
    s_pad2Present = false;
    ClearPads();
}

static void test_gamepad_pretend() {
    ClearPads();
    InitJoystick();
    s_buttons[PLATFORM_GAMEPAD_BUTTON_SOUTH] = true;
    /* A real pad plays as the kind asked for. */
    Joystick_Pretend(PLATFORM_GAMEPAD_KIND_PLAYSTATION);
    UpdateJoystick();
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_PLAYSTATION, JoystickGetKind());
    ASSERT_TRUE(CheckKey(K_GAMEPAD_A));
    /* None: as if it were unplugged, though the session can still stand in for one. */
    Joystick_Pretend(PLATFORM_GAMEPAD_KIND_NONE);
    UpdateJoystick();
    ASSERT_TRUE(!JoystickIsPresent());
    ASSERT_TRUE(!CheckKey(K_GAMEPAD_A));
    LastInputWasKeyboard = 1;
    PadEvent(PLATFORM_EVENT_GAMEPAD_BUTTON_DOWN, s_pad.id);
    PadEvent(PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, s_pad.id, 30000);
    ASSERT_EQ_INT(1, LastInputWasKeyboard);
    Joystick_SetVirtualPad(1);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_OTHER, JoystickGetKind());
    Joystick_SetVirtualPad(0);
    Joystick_PretendOff();
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_XBOX, JoystickGetKind());
    EndJoystick();
    /* And one that is not there at all. */
    Joystick_Pretend(PLATFORM_GAMEPAD_KIND_NINTENDO);
    ASSERT_TRUE(JoystickIsPresent());
    Joystick_PretendOff();
    ASSERT_TRUE(!JoystickIsPresent());
    ClearPads();
}

static void test_indexed_conversion_exact_bytes() {
    U8 palette[768];
    for (int round = 0; round < 40; ++round) {
        U32 width = 1 + NextRandom() % 37;
        U32 height = 1 + NextRandom() % 19;
        U32 sourcePitch = width + 3;
        U32 targetPitch = width + 5;
        std::vector<U8> source((size_t)sourcePitch * height);
        for (size_t i = 0; i < source.size(); ++i)
            source[i] = (U8)NextRandom();
        for (size_t i = 0; i < sizeof(palette); ++i)
            palette[i] = (U8)NextRandom();
        std::vector<U8> original = source;
        std::vector<U32> expected((size_t)targetPitch * height + 2, 0x89ABCDEF);
        std::vector<U32> actual = expected;
        for (U32 y = 0; y < height; ++y) {
            for (U32 x = 0; x < width; ++x) {
                U32 index = source[y * sourcePitch + x];
                expected[1 + y * targetPitch + x] = 0xFF000000 |
                                                    ((U32)palette[index * 3] << 16) |
                                                    ((U32)palette[index * 3 + 1] << 8) | palette[index * 3 + 2];
            }
        }
        PlatformFrame frame = {&source[0], width, height, sourcePitch, palette, NULL};
        ASSERT_TRUE(Platform_ConvertIndexedFrame(&frame, &actual[1], targetPitch * 4));
        ASSERT_MEM_EQ(&expected[0], &actual[0], actual.size() * sizeof(U32));
        ASSERT_MEM_EQ(&original[0], &source[0], source.size());
    }
    U8 source[8] = {};
    U32 target[8];
    memset(target, 0xCD, sizeof(target));
    U32 original[8];
    memcpy(original, target, sizeof(target));
    PlatformFrame invalid = {source, 4, 2, 4, palette, NULL};
    ASSERT_TRUE(!Platform_ConvertIndexedFrame(&invalid, target, 15));
    ASSERT_MEM_EQ(original, target, sizeof(target));
    invalid.pitch = 3;
    ASSERT_TRUE(!Platform_ConvertIndexedFrame(&invalid, target, 16));
    ASSERT_MEM_EQ(original, target, sizeof(target));
}

static void test_present_lock_palette_and_overlay_order() {
    std::vector<U8> indexed(8 * 6);
    for (size_t i = 0; i < indexed.size(); ++i)
        indexed[i] = (U8)i;
    Log = &indexed[0];
    ASSERT_TRUE(InitVideo());
    ASSERT_TRUE(CreateVideoSurface(8, 6));
    T_BOX area = {0, 0, 8, 6};
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(1, s_presentCalls);
    for (size_t i = 0; i < s_presented.size(); ++i)
        ASSERT_EQ_UINT(0xFFFFFFFF, s_presented[i]);

    U8 palette[768];
    for (size_t i = 0; i < sizeof(palette); ++i)
        palette[i] = (U8)i;
    SetVideoPaletteSync(palette);
    SetVideoPaletteCol(7, 1, 2, 3);
    palette[21] = 1;
    palette[22] = 2;
    palette[23] = 3;
    SetPrePresentCallback(MainOverlay);
    SetOverlayPrePresentCallback(TopOverlay);
    SetPresentTimingCallbacks(BeginPresent, EndPresent);
    s_orderLength = 0;
    s_presentOrder[0] = '\0';
    LockVideoSurface();
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    ASSERT_EQ_INT(1, s_presentCalls);
    UnlockVideoSurface();
    ASSERT_EQ_INT(2, s_presentCalls);
    ASSERT_TRUE(strcmp(s_presentOrder, "BMOPE") == 0);
    ASSERT_MEM_EQ(palette, s_presentedPalette, sizeof(palette));
    ASSERT_EQ_UINT(0xFFABCDEF, s_presented[0]);
    for (size_t i = 1; i < indexed.size(); ++i) {
        U32 index = indexed[i] * 3;
        U32 color = 0xFF000000 | ((U32)palette[index] << 16) |
                    ((U32)palette[index + 1] << 8) | palette[index + 2];
        ASSERT_EQ_UINT(color, s_presented[i]);
    }
    UnlockVideoSurface();
    ASSERT_EQ_INT(2, s_presentCalls);

    /* With both queries registered, a frame neither draws on carries no overlay, and one
       of them drawing brings both callbacks. */
    SetPrePresentNeedsArgb(GpuNeedsArgb);
    SetOverlayPrePresentNeedsArgb(GpuNeedsArgb);
    for (int draws = 0; draws < 2; ++draws) {
        s_gpuNeedsArgb = draws ? TRUE : FALSE;
        s_orderLength = 0;
        s_presentOrder[0] = '\0';
        LockVideoSurface();
        CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
        UnlockVideoSurface();
        ASSERT_TRUE(strcmp(s_presentOrder, draws ? "BMOPE" : "BPE") == 0);
    }
    s_gpuNeedsArgb = FALSE;
    SetPrePresentNeedsArgb(NULL);
    SetOverlayPrePresentNeedsArgb(NULL);
    SetPrePresentCallback(NULL);
    SetOverlayPrePresentCallback(NULL);
    SetPresentTimingCallbacks(NULL, NULL);
    SetPrePresentCallback(PaletteChangingOverlay);
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    SetPrePresentCallback(NULL);
    DestroyVideoSurface();
    Log = NULL;
}

static void test_zoom_presents_only_updated_rectangles() {
    const U32 width = 8, height = 6;
    U8 indexed[width * height];
    U8 expected[sizeof(indexed)];
    U32 expectedArgb[width * height];
    U8 palette[768];
    for (size_t i = 0; i < sizeof(palette); ++i)
        palette[i] = (U8)i;
    Log = indexed;
    ASSERT_TRUE(CreateVideoSurface(width, height));
    SetVideoPaletteSync(palette);

    /* The holomap builds the full destination in Log without presenting it.
       Only the expanding zoom rectangle may replace the visible globe. The
       save-menu zoom uses the same partial-present contract. */
    for (U32 background = 1; background <= 2; ++background) {
        memset(indexed, background, sizeof(indexed));
        memset(expected, background, sizeof(expected));
        T_BOX full = {0, 0, width, height};
        s_orderLength = 0;
        LockVideoSurface();
        CopyVideoArea(Phys, Log, TabOffPhysLine, &full);
        UnlockVideoSurface();

        for (S16 step = 0; step < 3; ++step) {
            memset(indexed, 70 + step, sizeof(indexed));
            T_BOX zoom = {(S16)(3 - step), (S16)(2 - step),
                          (S16)(5 + step), (S16)(4 + step)};
            for (S16 y = zoom.y0; y < zoom.y1; ++y)
                for (S16 x = zoom.x0; x < zoom.x1; ++x)
                    expected[y * width + x] = indexed[y * width + x];

            int before = s_presentCalls;
            s_orderLength = 0;
            LockVideoSurface();
            CopyVideoArea(Phys, Log, TabOffPhysLine, &zoom);
            UnlockVideoSurface();
            ASSERT_EQ_INT(before + 1, s_presentCalls);
            for (size_t i = 0; i < sizeof(expected); ++i) {
                U32 index = expected[i] * 3;
                expectedArgb[i] = 0xFF000000 | ((U32)palette[index] << 16) |
                                  ((U32)palette[index + 1] << 8) | palette[index + 2];
            }
            ASSERT_MEM_EQ(expectedArgb, &s_presented[0], sizeof(expectedArgb));
        }
    }
    DestroyVideoSurface();
    Log = NULL;
}

static void test_partial_present_after_resize() {
    U8 indexed[8 * 6];
    U8 expected[16 * 8] = {};
    U32 expectedArgb[16 * 8];
    U8 palette[768];
    for (size_t i = 0; i < sizeof(palette); ++i)
        palette[i] = (U8)i;
    for (size_t i = 0; i < sizeof(indexed); ++i)
        indexed[i] = (U8)(i + 1);
    Log = indexed;
    ASSERT_TRUE(CreateVideoSurface(8, 6));
    ASSERT_TRUE(ResizeVideoSurface(16, 8));
    ASSERT_TRUE(ResizeWindowSurface(16, 8, false));
    SetVideoPaletteSync(palette);
    T_BOX area = {2, 1, 7, 5};
    for (S16 y = area.y0; y < area.y1; ++y)
        for (S16 x = area.x0; x < area.x1; ++x)
            expected[y * 16 + x] = indexed[y * 8 + x];
    s_orderLength = 0;
    LockVideoSurface();
    CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
    UnlockVideoSurface();
    for (size_t i = 0; i < sizeof(expected); ++i) {
        U32 index = expected[i] * 3;
        expectedArgb[i] = 0xFF000000 | ((U32)palette[index] << 16) |
                          ((U32)palette[index + 1] << 8) | palette[index + 2];
    }
    ASSERT_MEM_EQ(expectedArgb, &s_presented[0], sizeof(expectedArgb));
    DestroyVideoSurface();
    Log = NULL;
}

static void test_touch_wake_hold_release_and_reapply() {
    ModeDesiredX = ModeResX = 640;
    ModeDesiredY = ModeResY = 480;
    ASSERT_TRUE(ResizeWindowSurface(640, 480, false));
    memset(TabKeys, 0, sizeof(TabKeys));
    TouchOverlay_Init();
    ASSERT_TRUE(TouchOverlay_IsSupported());
    LastInputWasTouch = 0;
    PlatformEvent touch = {};
    touch.type = PLATFORM_EVENT_FINGER_DOWN;
    touch.tfinger.fingerID = 42;
    touch.tfinger.x = 0.1f;
    touch.tfinger.y = 0.65f;
    TouchOverlay_HandleEvent(&touch);
    ASSERT_EQ_INT(1, LastInputWasTouch);
    ASSERT_TRUE(!CheckKey(K_UP));
    touch.type = PLATFORM_EVENT_FINGER_UP;
    TouchOverlay_HandleEvent(&touch);
    touch.type = PLATFORM_EVENT_FINGER_DOWN;
    ASSERT_EQ_INT(1, TouchOverlay_HandleEvent(&touch));
    ASSERT_TRUE(CheckKey(K_UP));
    ManageKeyboard();
    ASSERT_TRUE(CheckKey(K_UP));
    ASSERT_EQ_INT(0, Key);
    touch.type = PLATFORM_EVENT_FINGER_MOTION;
    touch.tfinger.y = 0.85f;
    TouchOverlay_HandleEvent(&touch);
    ASSERT_TRUE(!CheckKey(K_UP));
    ASSERT_TRUE(CheckKey(K_DOWN));
    touch.type = PLATFORM_EVENT_FINGER_UP;
    TouchOverlay_HandleEvent(&touch);
    ASSERT_TRUE(!CheckKey(K_DOWN));
    TouchOverlay_Shutdown();
    ASSERT_TRUE(!TouchOverlay_IsSupported());
    ASSERT_EQ_INT(0, TouchOverlay_HandleEvent(&touch));
}

static void test_touch_recenter_scope_pulse_and_bindings() {
    RestoreInput();
    InitInput();
    ClearNoRepeatInput();
    memset(TabKeys, 0, sizeof(TabKeys));
    TouchOverlay_Init();
    LastInputWasTouch = 0;
    PlatformEvent touch = {};
    touch.type = PLATFORM_EVENT_FINGER_DOWN;
    touch.tfinger.fingerID = 77;
    touch.tfinger.x = touch.tfinger.y = 0.5f;
    TouchOverlay_HandleEvent(&touch);
    ManageKeyboard();
    ASSERT_TRUE(!CheckKey(K_ENTER));

    TouchInput_SetGameplay(1);
    LastInputWasTouch = 0;
    LastInputWasKeyboard = 1;
    ASSERT_EQ_INT(1, TouchOverlay_HandleEvent(&touch));
    /* A complete tap between polls still reaches the input funnel. */
    touch.type = PLATFORM_EVENT_FINGER_UP;
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    ASSERT_EQ_UINT(1u << 9, Input);
    ASSERT_TRUE(CheckKey(K_ENTER));
    ASSERT_EQ_INT(0, LastInputWasKeyboard);
    ASSERT_EQ_INT(0, LastInputWasTouch);
    ASSERT_EQ_INT(0, Key);
    TouchInput_SetGameplay(0);
    ASSERT_TRUE(!CheckKey(K_ENTER));
    TouchInput_SetGameplay(1);
    touch.type = PLATFORM_EVENT_FINGER_MOTION;
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    TouchInput_SetGameplay(0);

    TouchInput_SetGameplay(1);
    touch.type = PLATFORM_EVENT_FINGER_DOWN;
    touch.tfinger.indirect = true;
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    touch.tfinger.indirect = false;
    TouchOverlay_HandleEvent(&touch);
    PlatformEvent focus = {};
    focus.type = PLATFORM_EVENT_WINDOW_FOCUS_LOST;
    TouchOverlay_HandleEvent(&focus);
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    focus.type = PLATFORM_EVENT_WINDOW_FOCUS_GAINED;
    TouchOverlay_HandleEvent(&focus);

    DefKeys[9].Key1 = K_F12;
    DefKeys[9].Key2 = GamepadKeys[9].Key1 = GamepadKeys[9].Key2 = 0;
    InitInput();
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    ASSERT_EQ_UINT(1u << 9, Input);
    ASSERT_TRUE(CheckKey(K_F12));
    TouchInput_SetGameplay(0);
    ASSERT_TRUE(!CheckKey(K_F12));

    DefKeys[9].Key1 = 0;
    GamepadKeys[9].Key1 = K_GAMEPAD_GUIDE;
    InitInput();
    TouchInput_SetGameplay(1);
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    ASSERT_EQ_UINT(1u << 9, Input);
    ASSERT_TRUE(CheckKey(K_GAMEPAD_GUIDE));
    TouchInput_SetGameplay(0);
    ASSERT_TRUE(!CheckKey(K_GAMEPAD_GUIDE));
    RestoreInput();
    InitInput();
    s_keyboard[K_ENTER] = 1;
    TouchInput_SetGameplay(1);
    TouchOverlay_HandleEvent(&touch);
    GetInput(0);
    TouchInput_SetGameplay(0);
    ASSERT_TRUE(CheckKey(K_ENTER));
    s_keyboard[K_ENTER] = 0;
    ManageKeyboard();
    ASSERT_TRUE(!CheckKey(K_ENTER));

    TouchInput_SetGameplay(1);
    TouchOverlay_HandleEvent(&touch);
    s_recordKey = K_A;
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    ASSERT_EQ_INT(K_A, Key);
    s_recordKey = 0;
    TouchInput_SetGameplay(0);
    TouchOverlay_Shutdown();
    RestoreInput();
    InitInput();
}

static void test_touch_recenter_between_gameplay_polls() {
    RestoreInput();
    InitInput();
    ClearNoRepeatInput();
    memset(TabKeys, 0, sizeof(TabKeys));
    TouchOverlay_Init();
    LastInputWasTouch = 0;
    PlatformEvent touch = {};
    touch.type = PLATFORM_EVENT_FINGER_DOWN;
    touch.tfinger.fingerID = 78;
    touch.tfinger.x = touch.tfinger.y = 0.5f;

    TouchInput_SetGameplay(1);
    GetInput(0);
    TouchInput_EndGameplayPoll();

    /* BoxBlit also pumps events after the gameplay poll has ended. */
    ResetEvents();
    s_events.push_back(touch);
    touch.type = PLATFORM_EVENT_FINGER_UP;
    s_events.push_back(touch);
    ManageEvents();
    ASSERT_TRUE(!CheckKey(K_ENTER));
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    TouchInput_SetGameplay(1);
    GetInput(0);
    ASSERT_EQ_UINT(1u << 9, Input);
    TouchInput_EndGameplayPoll();
    ASSERT_TRUE(!CheckKey(K_ENTER));
    TouchInput_SetGameplay(1);
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    TouchInput_EndGameplayPoll();

    touch.type = PLATFORM_EVENT_FINGER_DOWN;
    TouchOverlay_HandleEvent(&touch);
    TouchInput_SetGameplay(0);
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    TouchOverlay_HandleEvent(&touch);
    TouchInput_SetGameplay(1);
    GetInput(0);
    ASSERT_EQ_UINT(0, Input);
    TouchInput_EndGameplayPoll();
    TouchOverlay_Shutdown();
    ResetEvents();
}

int main() {
    if (!InitEvents() || !InitWindow("Contract fixture") ||
        !CreateWindowSurface(8, 6, false))
        return 1;
    RUN_TEST(test_c_header_and_window_dispatch);
    RUN_TEST(test_letterbox);
    RUN_TEST(test_gpu_vsync_hook);
    RUN_TEST(test_gpu_present);
    RUN_TEST(test_gpu_present_service);
    RUN_TEST(test_keyboard_layout_filters_and_replay_order);
    RUN_TEST(test_mouse_and_focus_event_order);
    RUN_TEST(test_wall_clock_wrap_and_fixed_dt);
    RUN_TEST(test_a_paced_clock_repays_a_slow_tick_and_not_a_load);
    RUN_TEST(test_gamepad_deadzone_defaults_and_boundaries);
    RUN_TEST(test_gamepad_that_rests_off_its_centre);
    RUN_TEST(test_gamepad_state_edges_and_hotplug);
    RUN_TEST(test_gamepad_follows_the_one_touched);
    RUN_TEST(test_gamepad_pretend);
    RUN_TEST(test_indexed_conversion_exact_bytes);
    RUN_TEST(test_present_lock_palette_and_overlay_order);
    RUN_TEST(test_zoom_presents_only_updated_rectangles);
    RUN_TEST(test_partial_present_after_resize);
    RUN_TEST(test_touch_wake_hold_release_and_reapply);
    RUN_TEST(test_touch_recenter_scope_pulse_and_bindings);
    RUN_TEST(test_touch_recenter_between_gameplay_polls);
    EndWindow();
    EndEvents();
    TEST_SUMMARY();
    return test_failures != 0;
}
