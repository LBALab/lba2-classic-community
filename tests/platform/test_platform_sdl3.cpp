#include "../sdl_main_ready.h"
#include "../test_harness.h"
#include "../../LIB386/PLATFORM/SDL3/PRIVATE.H"

#include <SVGA/SCREEN.H>
#include <SVGA/VIDEO.H>
#include <SYSTEM/WINDOW.H>
#include <AIL/COMMON.H>

#include <vector>

extern "C" {
void *Log = NULL;
void *Screen = NULL;
U32 ModeDesiredX = 32;
U32 ModeDesiredY = 24;
U32 TabOffLine[ADELINE_MAX_Y_RES];
S32 BoxCleanClip = 0;
U8 BinGphMouse[4096];
U8 Font8x8[256 * 8];
U32 SizeChar = 8;
S32 CubeMode = 0;
S32 GamepadCameraAnalog = 0;
S32 FollowCamera = 0;
void BoxStaticAdd(S32, S32, S32, S32) {}
S32 IsAndroidTVDevice() { return 0; }
}
S32 FollowCamIsoTakesStick(void) { return 0; }

static U32 rng = 0xDEADBEEF;
static U32 next_random() {
    rng = rng * 1103515245u + 12345u;
    return (rng >> 16) & 0x7FFF;
}

static std::vector<U32> rendered;
static int presentation_count = 0;
static void read_presentation(SDL_Renderer *renderer) {
    ++presentation_count;
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
    ASSERT_TRUE(surface != NULL);
    if (!surface)
        return;
    SDL_Surface *argb = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888);
    ASSERT_TRUE(argb != NULL);
    if (argb) {
        ASSERT_EQ_INT(ModeDesiredX, argb->w);
        ASSERT_EQ_INT(ModeDesiredY, argb->h);
        rendered.resize((size_t)argb->w * argb->h);
        for (int y = 0; y < argb->h; ++y)
            memcpy(&rendered[(size_t)y * argb->w],
                   (const U8 *)argb->pixels + (size_t)y * argb->pitch,
                   (size_t)argb->w * sizeof(U32));
        SDL_DestroySurface(argb);
    }
    SDL_DestroySurface(surface);
}

static void test_complete_backend_and_key_identity() {
    ASSERT_TRUE(strcmp(g_platform.name, "sdl3") == 0);
    ASSERT_EQ_INT(SDL_SCANCODE_A, PLATFORM_SCANCODE_A);
    ASSERT_EQ_INT(SDL_SCANCODE_Z, PLATFORM_SCANCODE_Z);
    ASSERT_EQ_INT(SDL_SCANCODE_KP_PERIOD, PLATFORM_SCANCODE_KP_PERIOD);
    ASSERT_EQ_INT(SDL_SCANCODE_KP_DECIMAL, PLATFORM_SCANCODE_KP_DECIMAL);
    ASSERT_EQ_INT(SDL_SCANCODE_RGUI, PLATFORM_SCANCODE_RGUI);
    ASSERT_EQ_UINT(SDLK_KP_ENTER, PLATFORM_KEYCODE_KP_ENTER);
    ASSERT_EQ_UINT(SDLK_DELETE, PLATFORM_KEYCODE_DELETE);
    ASSERT_EQ_UINT(SDL_KMOD_CTRL, PLATFORM_KMOD_CTRL);
    ASSERT_EQ_UINT(SDL_KMOD_SHIFT, PLATFORM_KMOD_SHIFT);
    ASSERT_EQ_UINT(SDL_KMOD_ALT, PLATFORM_KMOD_ALT);
    for (int code = 0; code < PLATFORM_SCANCODE_COUNT; ++code) {
        ASSERT_EQ_UINT(SDL_GetKeyFromScancode((SDL_Scancode)code, SDL_KMOD_NONE, true),
                       g_platform.input.keycode(code, PLATFORM_KMOD_NONE));
        ASSERT_TRUE(strcmp(SDL_GetScancodeName((SDL_Scancode)code),
                           g_platform.input.scancode_name(code)) == 0);
    }
    int count = 0;
    const bool *native = SDL_GetKeyboardState(&count);
    const U8 *state = g_platform.input.keyboard_state();
    for (int i = 0; i < PLATFORM_SCANCODE_COUNT; ++i)
        ASSERT_EQ_UINT(i < count && native[i] ? 1 : 0, state[i]);
}

static void test_app_metadata_given_before_init() {
    const char *name = SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING);
    const char *version = SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING);
    const char *identifier = SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_IDENTIFIER_STRING);
    ASSERT_TRUE(name != NULL && strcmp(name, "PAL fixture") == 0);
    ASSERT_TRUE(version != NULL && strcmp(version, "1.2-fixture") == 0);
    ASSERT_TRUE(identifier != NULL && strcmp(identifier, "pal-fixture") == 0);
}

static void test_window_and_audio_initialization_ownership() {
    ASSERT_TRUE(g_platform.window.initialized());
    ASSERT_TRUE(InitWindow("SDL3 PAL fixture"));
    ASSERT_TRUE(SDL_WasInit(SDL_INIT_VIDEO) != 0);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "ownership-sentinel", SDL_HINT_OVERRIDE);
    ASSERT_TRUE(g_platform.system.set_headless());
    ASSERT_TRUE(strcmp(SDL_GetHint(SDL_HINT_AUDIO_DRIVER), "ownership-sentinel") == 0);
    ASSERT_TRUE(!AIL_SetHeadless());
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    ASSERT_TRUE(AIL_SetHeadless());
    InitAIL();
    ASSERT_TRUE(SDL_WasInit(SDL_INIT_AUDIO) != 0);
    ASSERT_TRUE(strcmp(SDL_GetCurrentAudioDriver(), "dummy") == 0);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

static void test_event_translation_exact_fields() {
    const SDL_EventType types[] = {
        SDL_EVENT_QUIT, SDL_EVENT_WINDOW_FOCUS_GAINED,
        SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WINDOW_MOUSE_ENTER,
        SDL_EVENT_WINDOW_RESIZED, SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_UP,
        SDL_EVENT_TEXT_INPUT, SDL_EVENT_MOUSE_MOTION,
        SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP,
        SDL_EVENT_MOUSE_WHEEL, SDL_EVENT_GAMEPAD_ADDED,
        SDL_EVENT_GAMEPAD_REMOVED, SDL_EVENT_GAMEPAD_BUTTON_DOWN,
        SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_FINGER_DOWN,
        SDL_EVENT_FINGER_UP, SDL_EVENT_FINGER_MOTION};
    const PlatformEventType neutral[] = {
        PLATFORM_EVENT_QUIT, PLATFORM_EVENT_WINDOW_FOCUS_GAINED,
        PLATFORM_EVENT_WINDOW_FOCUS_LOST, PLATFORM_EVENT_WINDOW_MOUSE_ENTER,
        PLATFORM_EVENT_WINDOW_RESIZED, PLATFORM_EVENT_KEY_DOWN, PLATFORM_EVENT_KEY_UP,
        PLATFORM_EVENT_TEXT_INPUT, PLATFORM_EVENT_MOUSE_MOTION,
        PLATFORM_EVENT_MOUSE_BUTTON_DOWN, PLATFORM_EVENT_MOUSE_BUTTON_UP,
        PLATFORM_EVENT_MOUSE_WHEEL, PLATFORM_EVENT_GAMEPAD_ADDED,
        PLATFORM_EVENT_GAMEPAD_REMOVED, PLATFORM_EVENT_GAMEPAD_BUTTON_DOWN,
        PLATFORM_EVENT_GAMEPAD_AXIS_MOTION, PLATFORM_EVENT_FINGER_DOWN,
        PLATFORM_EVENT_FINGER_UP, PLATFORM_EVENT_FINGER_MOTION};
    for (int round = 0; round < 40; ++round) {
        for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
            SDL_Event source;
            PlatformEvent expected, actual;
            memset(&source, 0, sizeof(source));
            memset(&expected, 0, sizeof(expected));
            memset(&actual, 0xCD, sizeof(actual));
            source.type = types[i];
            expected.type = neutral[i];
            if (types[i] == SDL_EVENT_KEY_DOWN || types[i] == SDL_EVENT_KEY_UP) {
                source.key.scancode = SDL_SCANCODE_RSHIFT;
                source.key.mod = SDL_KMOD_SHIFT;
                source.key.repeat = (round & 1) != 0;
                expected.key.scancode = PLATFORM_SCANCODE_RSHIFT;
                expected.key.mod = PLATFORM_KMOD_SHIFT;
                expected.key.repeat = source.key.repeat;
            } else if (types[i] == SDL_EVENT_TEXT_INPUT) {
                source.text.text = "AbC";
                expected.text.text = source.text.text;
            } else if (types[i] == SDL_EVENT_MOUSE_MOTION) {
                source.motion.x = (float)next_random() / 4;
                source.motion.y = (float)next_random() / 4;
                source.motion.xrel = (float)(S32)next_random() - 16000;
                source.motion.yrel = (float)(S32)next_random() - 16000;
                expected.motion.x = source.motion.x;
                expected.motion.y = source.motion.y;
                expected.motion.xrel = source.motion.xrel;
                expected.motion.yrel = source.motion.yrel;
                // Alternate a finger-made event with a real mouse one.
                source.motion.which = (round & 1) ? SDL_TOUCH_MOUSEID : 1;
                expected.motion.touch = (round & 1) != 0;
            } else if (types[i] == SDL_EVENT_MOUSE_BUTTON_DOWN || types[i] == SDL_EVENT_MOUSE_BUTTON_UP) {
                source.button.button = SDL_BUTTON_RIGHT;
                source.button.x = (float)next_random();
                source.button.y = (float)next_random();
                expected.button.button = PLATFORM_BUTTON_RIGHT;
                expected.button.x = source.button.x;
                expected.button.y = source.button.y;
                source.button.which = (round & 1) ? SDL_TOUCH_MOUSEID : 1;
                expected.button.touch = (round & 1) != 0;
            } else if (types[i] == SDL_EVENT_MOUSE_WHEEL) {
                source.wheel.y = (float)(S32)next_random() / 4 - 4000;
                expected.wheel.y = source.wheel.y;
            } else if (types[i] == SDL_EVENT_GAMEPAD_ADDED || types[i] == SDL_EVENT_GAMEPAD_REMOVED) {
                source.gdevice.which = next_random();
                expected.gdevice.which = source.gdevice.which;
            } else if (types[i] == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                source.gbutton.which = next_random();
                expected.gdevice.which = source.gbutton.which;
            } else if (types[i] == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
                source.gaxis.which = next_random();
                source.gaxis.axis = SDL_GAMEPAD_AXIS_RIGHTY;
                source.gaxis.value = (S16)((S32)next_random() - 16000);
                expected.gaxis.which = source.gaxis.which;
                expected.gaxis.axis = PLATFORM_GAMEPAD_AXIS_RIGHTY;
                expected.gaxis.value = source.gaxis.value;
            } else if (types[i] == SDL_EVENT_FINGER_DOWN || types[i] == SDL_EVENT_FINGER_UP ||
                       types[i] == SDL_EVENT_FINGER_MOTION) {
                source.tfinger.fingerID = UINT64_C(0x1234567800000000) + next_random();
                source.tfinger.x = (float)next_random() / 32768;
                source.tfinger.y = (float)next_random() / 32768;
                expected.tfinger.fingerID = source.tfinger.fingerID;
                expected.tfinger.x = source.tfinger.x;
                expected.tfinger.y = source.tfinger.y;
            }
            ASSERT_TRUE(SDL3_TranslateEvent(&source, &actual));
            ASSERT_MEM_EQ(&expected, &actual, sizeof(actual));
        }
    }
    SDL_Event unsupported = {};
    unsupported.type = SDL_EVENT_USER;
    PlatformEvent event;
    ASSERT_TRUE(SDL3_TranslateEvent(&unsupported, &event));
    ASSERT_EQ_INT(PLATFORM_EVENT_OTHER, event.type);
}

static void test_window_mapping_and_capabilities() {
    ASSERT_TRUE(CreateWindowSurface(1280, 720, false));
    ASSERT_TRUE(ResizeWindowSurface(640, 480, true));
    S32 w = 0, h = 0;
    ASSERT_TRUE(g_platform.window.size(&w, &h));
    ASSERT_EQ_INT(1280, w);
    ASSERT_EQ_INT(720, h);
    S32 x = 0, y = 0;
    WindowToSurfaceCoords(640, 360, &x, &y);
    ASSERT_EQ_INT(320, x);
    ASSERT_EQ_INT(240, y);
    WindowToSurfaceCoords(0, 0, &x, &y);
    ASSERT_EQ_INT(0, x);
    ASSERT_EQ_INT(0, y);
    WindowToSurfaceCoords(1279, 719, &x, &y);
    ASSERT_EQ_INT(639, x);
    ASSERT_EQ_INT(479, y);
    WindowToSurfaceCoords(-50, -50, &x, &y);
    ASSERT_EQ_INT(0, x);
    ASSERT_EQ_INT(0, y);
    U32 primaryWidth = 123, primaryHeight = 456;
    ASSERT_TRUE(!Window_GetPrimaryDisplayDimensions(&primaryWidth, &primaryHeight));
    ASSERT_EQ_UINT(123, primaryWidth);
    ASSERT_EQ_UINT(456, primaryHeight);
    ASSERT_TRUE(ResizeWindowSurface(32, 24, false));
    g_platform.events.pump();
    ASSERT_TRUE(g_platform.window.size(&w, &h));
    ASSERT_EQ_INT(32, w);
    ASSERT_EQ_INT(24, h);
}

static SDL_Window *test_window();

/* The dummy driver has no OpenGL: the OpenGL surface is refused, with SDL's
   reason, and the window is a software one again, presenting as before and
   keeping the text input started on the old one. A GPU-device surface is a bare
   window, mapped through the GPU renderers' letterbox. A recreated window keeps
   the text input the engine started on the old one. */
static void test_surfaces() {
    ASSERT_TRUE(CreateWindowSurface(1280, 720, false));
    ASSERT_TRUE(ResizeWindowSurface(640, 480, true));
    ASSERT_EQ_INT(PLATFORM_SURFACE_SOFTWARE, g_platform.window.surface());
    ASSERT_TRUE(g_platform.window.set_surface(PLATFORM_SURFACE_SOFTWARE));
    g_platform.system.clear_error();
    ASSERT_TRUE(!g_platform.gl.create_context());
    ASSERT_TRUE(g_platform.gl.proc_address("glClear") == NULL);
    ASSERT_TRUE(!g_platform.gl.make_current());
    ASSERT_TRUE(!g_platform.gl.set_swap_interval(0));
    g_platform.gl.swap();
    g_platform.gl.destroy_context();

    g_platform.system.clear_error();
    SDL_StartTextInput(test_window());
    ASSERT_TRUE(!g_platform.window.set_surface(PLATFORM_SURFACE_OPENGL));
    const char *refusal = g_platform.system.get_error();
    const char *prefix = "Unable to make a window for surface kind 1: ";
    ASSERT_TRUE(strncmp(refusal, prefix, strlen(prefix)) == 0);
    ASSERT_TRUE(refusal[strlen(prefix)] != '\0');
    ASSERT_EQ_INT(PLATFORM_SURFACE_SOFTWARE, g_platform.window.surface());
    ASSERT_TRUE(test_window() != NULL);
    ASSERT_TRUE(SDL_TextInputActive(test_window()));
    SDL_StopTextInput(test_window());
    uint8_t pixels[640 * 480] = {0};
    uint8_t palette[768] = {0};
    PlatformFrame frame = {pixels, 640, 480, 640, palette, NULL};
    ASSERT_TRUE(g_platform.window.present(&frame));

    SDL_StartTextInput(test_window());
    ASSERT_TRUE(g_platform.window.set_surface(PLATFORM_SURFACE_GPU_DEVICE));
    ASSERT_EQ_INT(PLATFORM_SURFACE_GPU_DEVICE, g_platform.window.surface());
    ASSERT_TRUE(test_window() != NULL);
    ASSERT_TRUE(SDL_TextInputActive(test_window()));
    SDL_StopTextInput(test_window());
    int32_t w = 0, h = 0;
    ASSERT_TRUE(g_platform.window.size(&w, &h));
    ASSERT_EQ_INT(1280, w);
    ASSERT_EQ_INT(720, h);
    uint32_t dw = 0, dh = 0;
    ASSERT_TRUE(g_platform.window.drawable_size(&dw, &dh));
    ASSERT_EQ_UINT(1280, dw);
    ASSERT_EQ_UINT(720, dh);
    g_platform.system.clear_error();
    ASSERT_TRUE(!g_platform.window.present(&frame));
    /* 640x480 in 1280x720: a 960-wide picture from x 160. */
    int32_t x = -1, y = -1;
    g_platform.window.surface_coords(160, 0, &x, &y);
    ASSERT_EQ_INT(0, x);
    ASSERT_EQ_INT(0, y);
    g_platform.window.surface_coords(640, 360, &x, &y);
    ASSERT_EQ_INT(320, x);
    ASSERT_EQ_INT(240, y);
    g_platform.window.surface_coords(0, 719, &x, &y);
    ASSERT_EQ_INT(0, x);
    ASSERT_EQ_INT(479, y);
    ASSERT_TRUE(g_platform.window.gpu_renderer() == g_platform.window.gpu_renderer());

    ASSERT_TRUE(g_platform.window.set_surface(PLATFORM_SURFACE_SOFTWARE));
    ASSERT_EQ_INT(PLATFORM_SURFACE_SOFTWARE, g_platform.window.surface());
    ASSERT_TRUE(g_platform.window.present(&frame));
    g_platform.window.destroy();

    /* Before create: the window is made with the surface asked for. */
    ASSERT_TRUE(g_platform.window.set_surface(PLATFORM_SURFACE_GPU_DEVICE));
    ASSERT_TRUE(CreateWindowSurface(320, 200, false));
    ASSERT_EQ_INT(PLATFORM_SURFACE_GPU_DEVICE, g_platform.window.surface());
    ASSERT_TRUE(test_window() != NULL);
    g_platform.window.destroy();
    /* One that cannot be made there gives a software window, not none. */
    ASSERT_TRUE(g_platform.window.set_surface(PLATFORM_SURFACE_OPENGL));
    ASSERT_TRUE(CreateWindowSurface(320, 200, false));
    ASSERT_EQ_INT(PLATFORM_SURFACE_SOFTWARE, g_platform.window.surface());
    uint8_t small[320 * 200] = {0};
    PlatformFrame smallFrame = {small, 320, 200, 320, palette, NULL};
    ASSERT_TRUE(g_platform.window.present(&smallFrame));
    g_platform.window.destroy();
    ASSERT_TRUE(g_platform.window.set_surface(PLATFORM_SURFACE_SOFTWARE));
    ASSERT_TRUE(!g_platform.window.set_surface((PlatformSurfaceKind)7));
    g_platform.system.clear_error();
}

static void test_fullscreen_request_without_surface() {
    g_platform.window.set_fullscreen(true);
    ASSERT_TRUE(g_platform.window.get_fullscreen());
    ASSERT_TRUE(!g_platform.window.is_fullscreen());
    g_platform.window.set_fullscreen(false);
    ASSERT_TRUE(!g_platform.window.get_fullscreen());
    int32_t width = 123, height = 456;
    ASSERT_TRUE(!g_platform.window.size(&width, &height));
    ASSERT_EQ_INT(123, width);
    ASSERT_EQ_INT(456, height);
}

static SDL_Window *test_window() {
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    ASSERT_EQ_INT(1, count);
    SDL_Window *window = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    return window;
}

static void test_window_and_input_modes() {
    SDL_Window *window = test_window();
    ASSERT_TRUE(window != NULL);
    if (!window)
        return;
    SDL_Renderer *renderer = SDL_GetRenderer(window);
    ASSERT_TRUE(renderer != NULL);
    /* A scaled display otherwise gets a drawable in points, upscaled by the system. */
    ASSERT_TRUE((SDL_GetWindowFlags(window) & SDL_WINDOW_HIGH_PIXEL_DENSITY) != 0);
    ASSERT_TRUE(g_platform.capabilities.windowed);
    ASSERT_TRUE(g_platform.capabilities.keyboard);
    ASSERT_TRUE(!g_platform.capabilities.transient_window_loss);
    ASSERT_TRUE(!g_platform.capabilities.touch_overlay);
    SDL3_SetTextInputFocusProbe(test_window);
    for (int i = 0; i < 2; ++i) {
        const bool enabled = i == 0;
        g_platform.window.set_fullscreen(enabled);
        ASSERT_EQ_INT(enabled, g_platform.window.get_fullscreen());
        ASSERT_EQ_INT((SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0,
                      g_platform.window.is_fullscreen());
        g_platform.window.set_vsync(enabled);
        int vsync = -1;
        ASSERT_TRUE(SDL_GetRenderVSync(renderer, &vsync));
        ASSERT_EQ_INT(enabled ? 1 : 0, vsync);
        SDL_ClearError();
        bool supported = SDL_SetWindowRelativeMouseMode(window, enabled);
        const bool expectedRelative = SDL_GetWindowRelativeMouseMode(window);
        if (supported)
            ASSERT_TRUE(SDL_SetWindowRelativeMouseMode(window, !enabled));
        g_platform.window.set_relative_mouse(enabled);
        ASSERT_EQ_INT(expectedRelative, SDL_GetWindowRelativeMouseMode(window));
        SDL_SetWindowMouseGrab(window, enabled);
        const bool expectedGrab = SDL_GetWindowMouseGrab(window);
        SDL_SetWindowMouseGrab(window, !enabled);
        g_platform.window.set_mouse_grab(enabled);
        ASSERT_EQ_INT(expectedGrab, SDL_GetWindowMouseGrab(window));
        g_platform.input.cursor_visible(enabled);
        ASSERT_EQ_INT(enabled, SDL_CursorVisible());
        g_platform.input.text_input(enabled);
        ASSERT_EQ_INT(enabled, SDL_TextInputActive(window));
        ASSERT_EQ_INT(enabled, SDL_CursorVisible());
    }
    SDL3_SetTextInputFocusProbe(NULL);
    const SDL_Keymod original = SDL_GetModState();
    SDL_SetModState(SDL_KMOD_RSHIFT | SDL_KMOD_LCTRL);
    ASSERT_EQ_UINT(PLATFORM_KMOD_RSHIFT | PLATFORM_KMOD_LCTRL, g_platform.input.modifiers());
    ASSERT_EQ_UINT(SDL_GetKeyFromScancode(SDL_SCANCODE_A, SDL_KMOD_SHIFT, true),
                   g_platform.input.keycode(PLATFORM_SCANCODE_A, PLATFORM_KMOD_SHIFT));
    SDL_SetModState(original);
    uint32_t width = 123, height = 456;
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    ASSERT_TRUE(mode != NULL);
    if (mode) {
        ASSERT_TRUE(g_platform.window.display_size(&width, &height));
        ASSERT_EQ_UINT(mode->w, width);
        ASSERT_EQ_UINT(mode->h, height);
    }
}

static bool fail_fullscreen(SDL_Window *window, bool) {
    ASSERT_TRUE(window != NULL);
    SDL_SetError("fullscreen failure fixture");
    return false;
}

static void test_fullscreen_failed_request_rollback() {
    for (int previous = 0; previous < 2; ++previous) {
        g_platform.window.set_fullscreen(previous != 0);
        ASSERT_EQ_INT(previous, g_platform.window.get_fullscreen());
        const bool actual = g_platform.window.is_fullscreen();
        SDL3_SetFullscreenProbe(fail_fullscreen);
        for (int requested = 0; requested < 2; ++requested) {
            g_platform.system.clear_error();
            g_platform.window.set_fullscreen(requested != 0);
            ASSERT_EQ_INT(previous, g_platform.window.get_fullscreen());
            ASSERT_EQ_INT(actual, g_platform.window.is_fullscreen());
            ASSERT_TRUE(strcmp(g_platform.system.get_error(), "fullscreen failure fixture") == 0);
        }
        SDL3_SetFullscreenProbe(NULL);
    }
    g_platform.window.set_fullscreen(false);
}

static void update_reference_palette(SDL_Palette *palette, const U8 *source, S32 start, S32 count) {
    static SDL_Color temporary[256];
    if (start < 0)
        start = 0;
    for (S32 i = start; i < count; ++i) {
        temporary[i].r = *source++;
        temporary[i].g = *source++;
        temporary[i].b = *source++;
        temporary[i].a = 255;
    }
    SDL_SetPaletteColors(palette, temporary, start, count);
}

static void test_native_window_housekeeping_during_poll() {
    PlatformEvent event;
    while (g_platform.events.poll(&event)) {
    }
    std::vector<U8> indexed(32 * 24, 7);
    U8 palette[768] = {};
    palette[7 * 3] = 12;
    palette[7 * 3 + 1] = 34;
    palette[7 * 3 + 2] = 56;
    PlatformFrame frame = {&indexed[0], 32, 24, 32, palette, NULL};
    SDL3_SetPresentationProbe(read_presentation);
    ASSERT_TRUE(g_platform.window.present(&frame));
    const std::vector<U32> before = rendered;
    const int count = presentation_count;
    SDL_Event resize = {};
    resize.type = SDL_EVENT_WINDOW_RESIZED;
    ASSERT_TRUE(SDL_PushEvent(&resize));
    bool resized = false;
    while (g_platform.events.poll(&event))
        resized = resized || event.type == PLATFORM_EVENT_WINDOW_RESIZED;
    ASSERT_TRUE(resized);
    ASSERT_EQ_INT(count + 1, presentation_count);
    ASSERT_MEM_EQ(&before[0], &rendered[0], before.size() * sizeof(U32));
    for (int i = 0; i < 2; ++i) {
        ASSERT_TRUE(SDL_ShowCursor());
        SDL_Event focus = {};
        focus.type = i == 0 ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_MOUSE_ENTER;
        ASSERT_TRUE(SDL_PushEvent(&focus));
        AppActive = false;
        while (g_platform.events.poll(&event)) {
        }
        ASSERT_TRUE(!SDL_CursorVisible());
        ASSERT_TRUE(!AppActive);
    }
    SDL3_SetPresentationProbe(NULL);
}

/* The console's blend: every other pixel darkened from what is under it, the rest left. */
static void darken_overlay(uint32_t *pixels, uint32_t pitch, uint32_t width, uint32_t height, const uint8_t *) {
    for (uint32_t y = 0; y < height; ++y) {
        uint32_t *row = (uint32_t *)((uint8_t *)pixels + y * pitch);
        for (uint32_t x = y & 1; x < width; x += 2)
            row[x] = 0xFF000000 | ((row[x] >> 1) & 0x7F7F7F);
    }
}

/* A frame with an overlay and one without reach the texture by different roads. What is shown
   is the frame's own pixels either way, with nothing of the frame before. */
static void test_frames_with_and_without_an_overlay() {
    std::vector<U8> indexed(32 * 24);
    U8 palette[768];
    for (int i = 0; i < 768; ++i)
        palette[i] = (U8)(i * 7);
    SDL3_SetPresentationProbe(read_presentation);
    for (int round = 0; round < 6; ++round) {
        for (size_t i = 0; i < indexed.size(); ++i)
            indexed[i] = (U8)(i * 5 + round * 31);
        const bool overlaid = round % 3 != 0;
        PlatformFrame frame = {&indexed[0], 32, 24, 32, palette, overlaid ? darken_overlay : NULL};
        ASSERT_TRUE(g_platform.window.present(&frame));
        std::vector<U32> expected(32 * 24);
        for (size_t i = 0; i < expected.size(); ++i) {
            const U8 *c = palette + indexed[i] * 3;
            expected[i] = 0xFF000000 | ((U32)c[0] << 16) | ((U32)c[1] << 8) | c[2];
        }
        if (overlaid)
            darken_overlay(&expected[0], 32 * 4, 32, 24, palette);
        ASSERT_EQ_UINT(expected.size(), rendered.size());
        ASSERT_MEM_EQ(&expected[0], &rendered[0], expected.size() * sizeof(U32));
    }
    SDL3_SetPresentationProbe(NULL);
}

/* Pixels that are neither of the two colours a checkerboard was drawn in: the
   ones a filter made by mixing them. */
static int blended_pixels = 0;
static void count_blended(SDL_Renderer *renderer) {
    blended_pixels = -1;
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
    ASSERT_TRUE(surface != NULL);
    if (!surface)
        return;
    SDL_Surface *argb = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888);
    ASSERT_TRUE(argb != NULL);
    if (argb) {
        ASSERT_EQ_INT(120, argb->w);
        ASSERT_EQ_INT(90, argb->h);
        blended_pixels = 0;
        for (int y = 0; y < argb->h; ++y) {
            const U32 *row = (const U32 *)((const U8 *)argb->pixels + (size_t)y * argb->pitch);
            for (int x = 0; x < argb->w; ++x) {
                const U32 rgb = row[x] & 0x00FFFFFF;
                if (rgb != 0 && rgb != 0x00FFFFFF)
                    ++blended_pixels;
            }
        }
        SDL_DestroySurface(argb);
    }
    SDL_DestroySurface(surface);
}

static void test_present_filter_smooths_the_stretch() {
    /* 16x12 shown in 120x90 is 7.5: not an integer, so the modes differ. */
    ASSERT_TRUE(ResizeWindowSurface(120, 90, false));
    g_platform.events.pump();
    ASSERT_TRUE(ResizeWindowSurface(16, 12, true));
    std::vector<U8> indexed(16 * 12);
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 16; ++x)
            indexed[(size_t)y * 16 + x] = (U8)((x + y) & 1);
    U8 palette[768] = {};
    palette[3] = palette[4] = palette[5] = 255;
    PlatformFrame frame = {&indexed[0], 16, 12, 16, palette, NULL};
    SDL3_SetPresentationProbe(count_blended);

    ASSERT_TRUE(g_platform.window.present(&frame));
    ASSERT_EQ_INT(0, blended_pixels);

    ASSERT_TRUE(g_platform.window.set_present_filter(PLATFORM_FILTER_LINEAR));
    ASSERT_TRUE(blended_pixels > 0); /* the change is shown without a new frame */
    ASSERT_TRUE(g_platform.window.present(&frame));
    const int linear = blended_pixels;
    ASSERT_TRUE(linear > 0);

    /* The mode belongs to the backend, not to the texture a resize replaces. */
    ASSERT_TRUE(ResizeWindowSurface(16, 12, true));
    ASSERT_TRUE(g_platform.window.present(&frame));
    ASSERT_EQ_INT(linear, blended_pixels);

    const bool pixelart = SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 0) && SDL_VERSION_ATLEAST(3, 4, 0);
    SDL_ClearError();
    ASSERT_EQ_INT(pixelart, g_platform.window.set_present_filter(PLATFORM_FILTER_PIXELART));
    ASSERT_TRUE(g_platform.window.present(&frame));
    if (pixelart) {
        /* No lower bound: the software renderer this runs on samples pixelart
           as nearest, and only the GPU renderers blend the seams. */
        ASSERT_TRUE(blended_pixels < linear);
    } else {
        /* Refused, with a reason, and still on the mode it had. */
        ASSERT_TRUE(SDL_GetError()[0] != '\0');
        ASSERT_EQ_INT(linear, blended_pixels);
    }
    ASSERT_TRUE(!g_platform.window.set_present_filter((PlatformPresentFilter)99));

    ASSERT_TRUE(g_platform.window.set_present_filter(PLATFORM_FILTER_NEAREST));
    ASSERT_TRUE(g_platform.window.present(&frame));
    ASSERT_EQ_INT(0, blended_pixels);
    SDL3_SetPresentationProbe(NULL);
    ASSERT_TRUE(ResizeWindowSurface(32, 24, false));
    g_platform.events.pump();
}

static void test_palette_and_actual_renderer_bytes() {
    SDL_Palette *reference = SDL_CreatePalette(256);
    ASSERT_TRUE(reference != NULL);
    if (!reference)
        return;
    ASSERT_TRUE(CreateVideoSurface(ModeDesiredX, ModeDesiredY));
    std::vector<U8> indexed((size_t)ModeDesiredX * ModeDesiredY);
    std::vector<U32> expected(indexed.size());
    Log = &indexed[0];
    SDL3_SetPresentationProbe(read_presentation);
    for (int round = 0; round < 40; ++round) {
        U8 palette[768];
        for (size_t i = 0; i < sizeof(palette); ++i)
            palette[i] = (U8)next_random();
        if (round > 0) {
            S32 start = round == 1 ? 0 : (S32)(next_random() % 64);
            S32 count = round == 1 ? 256 : (S32)(next_random() % (256 - start));
            SetVideoPalette(palette, start, count);
            update_reference_palette(reference, palette, start, count);
        }
        if (round == 3) {
            SetVideoPaletteCol(7, 3, 5, 9);
            SDL_Color color = {3, 5, 9, 255};
            ASSERT_TRUE(SDL_SetPaletteColors(reference, &color, 7, 1));
        }
        for (size_t i = 0; i < indexed.size(); ++i) {
            indexed[i] = (U8)next_random();
            SDL_Color color = reference->colors[indexed[i]];
            expected[i] = 0xFF000000 | ((U32)color.r << 16) | ((U32)color.g << 8) | color.b;
        }
        T_BOX area = {0, 0, (S16)ModeDesiredX, (S16)ModeDesiredY};
        LockVideoSurface();
        CopyVideoArea(Phys, Log, TabOffPhysLine, &area);
        UnlockVideoSurface();
        ASSERT_EQ_UINT(expected.size(), rendered.size());
        if (expected.size() == rendered.size())
            ASSERT_MEM_EQ(&expected[0], &rendered[0], expected.size() * sizeof(U32));
    }
    SDL3_SetPresentationProbe(NULL);
    ASSERT_TRUE(ResizeWindowSurface(64, 16, false));
    ASSERT_TRUE(ResizeVideoSurface(64, 16));
    ModeDesiredX = 64;
    ModeDesiredY = 16;
    indexed.assign(64 * 16, 7);
    Log = &indexed[0];
    PlatformFrame frame = {&indexed[0], 64, 16, 64, NULL, NULL};
    U8 palette[768] = {};
    frame.palette_rgb = palette;
    ASSERT_TRUE(g_platform.window.present(&frame));
    DestroyVideoSurface();
    SDL_DestroyPalette(reference);
    Log = NULL;
}

static void test_host_ownership_and_time() {
    const char *base = g_platform.host.base_path();
    ASSERT_TRUE(base != NULL);
    ASSERT_TRUE(strcmp(base, SDL_GetBasePath()) == 0);
    char *cwd = g_platform.host.current_directory();
    char *nativeCwd = SDL_GetCurrentDirectory();
    ASSERT_TRUE(cwd != NULL && nativeCwd != NULL);
    if (cwd && nativeCwd)
        ASSERT_TRUE(strcmp(cwd, nativeCwd) == 0);
    g_platform.host.free_memory(cwd);
    SDL_free(nativeCwd);
    ASSERT_TRUE(g_platform.host.set_clipboard("PAL fixture"));
    char *clipboard = g_platform.host.get_clipboard();
    ASSERT_TRUE(clipboard != NULL);
    if (clipboard)
        ASSERT_TRUE(strcmp(clipboard, "PAL fixture") == 0);
    g_platform.host.free_memory(clipboard);
    ASSERT_EQ_INT(SDL_GetNumLogicalCPUCores(), g_platform.system.cpu_count());
    ASSERT_EQ_INT(SDL_GetSystemRAM(), g_platform.system.ram_mb());
    ASSERT_EQ_UINT(SDL_GetCurrentThreadID(), g_platform.system.thread_id());
    ASSERT_EQ_UINT(SDL_GetPerformanceFrequency(), g_platform.system.performance_frequency());
    U64 start = g_platform.system.ticks_ms();
    g_platform.system.delay_ms(2);
    ASSERT_TRUE(g_platform.system.ticks_ms() >= start + 2);
    ASSERT_TRUE(g_platform.system.performance_counter() > 0);
    SDL_SetError("PAL error fixture");
    ASSERT_TRUE(strcmp(g_platform.system.get_error(), "PAL error fixture") == 0);
    g_platform.system.clear_error();
    ASSERT_TRUE(g_platform.system.get_error()[0] == '\0');
    ASSERT_TRUE(strcmp(g_platform.system.platform_name(), SDL_GetPlatform()) == 0);
    ASSERT_TRUE(strcmp(g_platform.host.home_path(), SDL_GetUserFolder(SDL_FOLDER_HOME)) == 0);
}

static SDL_MessageBoxFlags message_flags = 0;
static bool message_success = true;
static bool message_probe(SDL_MessageBoxFlags flags, const char *title, const char *text) {
    message_flags = flags;
    ASSERT_TRUE(strcmp(title, "PAL title") == 0);
    ASSERT_TRUE(strcmp(text, "PAL message") == 0);
    if (!message_success)
        SDL_SetError("message dispatch fixture");
    return message_success;
}
static void folder_probe(SDL_DialogFileCallback callback, void *userdata, const char *initial) {
    ASSERT_TRUE(strcmp(initial, "PAL initial folder") == 0);
    const char *files[] = {"PAL chosen folder", NULL};
    callback(userdata, files, 0);
}
static void test_host_dialog_dispatch() {
    SDL3_SetDialogProbes(message_probe, folder_probe);
    const PlatformMessageKind kinds[] = {
        PLATFORM_MESSAGE_INFORMATION, PLATFORM_MESSAGE_WARNING, PLATFORM_MESSAGE_ERROR};
    const SDL_MessageBoxFlags flags[] = {
        SDL_MESSAGEBOX_INFORMATION, SDL_MESSAGEBOX_WARNING, SDL_MESSAGEBOX_ERROR};
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(g_platform.host.message_box(kinds[i], "PAL title", "PAL message"));
        ASSERT_EQ_UINT(flags[i], message_flags);
    }
    message_success = false;
    ASSERT_TRUE(!g_platform.host.message_box(PLATFORM_MESSAGE_ERROR, "PAL title", "PAL message"));
    ASSERT_TRUE(strcmp(g_platform.system.get_error(), "message dispatch fixture") == 0);
    message_success = true;
    PlatformFolderDialog *dialog = g_platform.host.begin_folder_dialog("PAL initial folder");
    ASSERT_TRUE(dialog != NULL);
    if (dialog) {
        const char *path = NULL;
        ASSERT_EQ_INT(PLATFORM_DIALOG_SELECTED, g_platform.host.poll_folder_dialog(dialog, &path));
        ASSERT_TRUE(path && strcmp(path, "PAL chosen folder") == 0);
        g_platform.host.end_folder_dialog(dialog);
    }
    SDL3_SetDialogProbes(NULL, NULL);
}

static void test_host_directory_and_preference_ownership() {
    char *cwd = g_platform.host.current_directory();
    ASSERT_TRUE(cwd != NULL);
    if (!cwd)
        return;
    g_platform.system.clear_error();
    ASSERT_TRUE(g_platform.host.pref_path("PAL fixture", NULL) == NULL);
    ASSERT_TRUE(g_platform.system.get_error()[0] != '\0');
    char folder[128];
    snprintf(folder, sizeof(folder), "pal-sdl3-%llu",
             (unsigned long long)g_platform.system.performance_counter());
    ASSERT_TRUE(g_platform.host.create_directory(folder));
    ASSERT_TRUE(g_platform.host.create_directory(folder));
    SDL_PathInfo info = {};
    ASSERT_TRUE(SDL_GetPathInfo(folder, &info));
    ASSERT_EQ_INT(SDL_PATHTYPE_DIRECTORY, info.type);
    char child[160];
    snprintf(child, sizeof(child), "%s/child", folder);
    ASSERT_TRUE(g_platform.host.create_directory(child));
    g_platform.system.clear_error();
    ASSERT_TRUE(!g_platform.host.remove_path(folder));
    ASSERT_TRUE(g_platform.system.get_error()[0] != '\0');
    ASSERT_TRUE(g_platform.host.remove_path(child));
    ASSERT_TRUE(g_platform.host.remove_path(folder));
    ASSERT_TRUE(g_platform.host.remove_path(folder));
    g_platform.host.free_memory(cwd);
}

struct CapturedLog {
    int count;
    PlatformLogLevel level;
    char message[256];
};
static void capture_log(void *userdata, PlatformLogLevel level, const char *message) {
    CapturedLog *capture = (CapturedLog *)userdata;
    ++capture->count;
    capture->level = level;
    snprintf(capture->message, sizeof(capture->message), "%s", message);
}
static void test_diagnostic_callback_behavior() {
    CapturedLog capture = {};
    Platform_SetLogOutput(capture_log, &capture);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_VERBOSE);
    const SDL_LogPriority native[] = {
        SDL_LOG_PRIORITY_DEBUG, SDL_LOG_PRIORITY_INFO, SDL_LOG_PRIORITY_WARN, SDL_LOG_PRIORITY_ERROR};
    for (int i = 0; i < 4; ++i) {
        SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, native[i], "native-%d", i);
        ASSERT_EQ_INT(i + 1, capture.count);
        ASSERT_EQ_INT(i, capture.level);
        char expected[32];
        snprintf(expected, sizeof(expected), "native-%d", i);
        ASSERT_TRUE(strcmp(expected, capture.message) == 0);
    }
    Platform_Log(PLATFORM_LOG_WARN, "portable-%d", 7);
    ASSERT_EQ_INT(5, capture.count);
    ASSERT_EQ_INT(PLATFORM_LOG_WARN, capture.level);
    ASSERT_TRUE(strcmp("portable-7", capture.message) == 0);
    Platform_SetLogOutput(NULL, NULL);
}

static void test_gamepad_button_axis_and_handle_mapping() {
    SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1", SDL_HINT_OVERRIDE);
    ASSERT_TRUE(g_platform.input.init_gamepads());
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = PLATFORM_GAMEPAD_BUTTON_COUNT;
    description.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
    description.button_mask = (1u << PLATFORM_GAMEPAD_BUTTON_COUNT) - 1;
    description.name = "PAL virtual gamepad";
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&description);
    ASSERT_TRUE(id != 0);
    if (!id)
        return;
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    PlatformGamepad *pad = g_platform.input.open_gamepad(id);
    SDL_Gamepad *reference = SDL_OpenGamepad(id);
    ASSERT_TRUE(joystick != NULL && pad != NULL && reference != NULL);
    if (joystick && pad && reference) {
        S32 count = 0;
        U32 *ids = g_platform.input.gamepads(&count);
        bool listed = false;
        for (S32 i = 0; ids && i < count; ++i)
            listed = listed || ids[i] == id;
        ASSERT_TRUE(listed);
        g_platform.host.free_memory(ids);
        ASSERT_TRUE(strcmp(SDL_GetGamepadName(reference), g_platform.input.gamepad_name(pad)) == 0);
        for (int round = 0; round < 40; ++round) {
            for (int button = 0; button < PLATFORM_GAMEPAD_BUTTON_COUNT; ++button)
                ASSERT_TRUE(SDL_SetJoystickVirtualButton(joystick, button, (next_random() & 1) != 0));
            for (int axis = 0; axis < PLATFORM_GAMEPAD_AXIS_COUNT; ++axis)
                ASSERT_TRUE(SDL_SetJoystickVirtualAxis(joystick, axis, (S16)((S32)next_random() * 2 - 32768)));
            SDL_UpdateJoysticks();
            for (int button = 0; button < PLATFORM_GAMEPAD_BUTTON_COUNT; ++button)
                ASSERT_EQ_INT(SDL_GetGamepadButton(reference, (SDL_GamepadButton)button),
                              g_platform.input.gamepad_button(pad, (PlatformGamepadButton)button));
            for (int axis = 0; axis < PLATFORM_GAMEPAD_AXIS_COUNT; ++axis)
                ASSERT_EQ_INT(SDL_GetGamepadAxis(reference, (SDL_GamepadAxis)axis),
                              g_platform.input.gamepad_axis(pad, (PlatformGamepadAxis)axis));
        }
    }
    if (pad)
        g_platform.input.close_gamepad(pad);
    if (reference)
        SDL_CloseGamepad(reference);
    if (joystick)
        SDL_CloseJoystick(joystick);
    ASSERT_TRUE(SDL_DetachVirtualJoystick(id));
    g_platform.input.shutdown_gamepads();
}

/* SDL's stand-in pads carry a vendor and a product, so the kinds are checked with no
   hardware. A Switch pad is known whatever its name says. */
static PlatformGamepadKind VirtualPadKind(const char *name, U16 vendor, U16 product) {
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = PLATFORM_GAMEPAD_BUTTON_COUNT;
    description.vendor_id = vendor;
    description.product_id = product;
    description.name = name;
    const SDL_JoystickID id = SDL_AttachVirtualJoystick(&description);
    PlatformGamepad *pad = id ? g_platform.input.open_gamepad(id) : NULL;
    ASSERT_TRUE(pad != NULL);
    const PlatformGamepadKind kind = g_platform.input.gamepad_kind(pad);
    if (pad)
        g_platform.input.close_gamepad(pad);
    if (id)
        SDL_DetachVirtualJoystick(id);
    return kind;
}

static void test_gamepad_kinds() {
    static const struct {
        const char *name;
        U16 vendor, product;
        PlatformGamepadKind kind;
    } pads[] = {
        {"Xbox Wireless Controller", 0x045e, 0x0b13, PLATFORM_GAMEPAD_KIND_XBOX},
        {"Xbox 360 Controller", 0x045e, 0x028e, PLATFORM_GAMEPAD_KIND_XBOX},
        {"PS4 Controller", 0x054c, 0x09cc, PLATFORM_GAMEPAD_KIND_PLAYSTATION},
        {"DualSense Wireless Controller", 0x054c, 0x0ce6, PLATFORM_GAMEPAD_KIND_PLAYSTATION},
        {"Wireless Gamepad", 0x057e, 0x2009, PLATFORM_GAMEPAD_KIND_NINTENDO},
        {"8BitDo SN30 Pro", 0x2dc8, 0x6001, PLATFORM_GAMEPAD_KIND_OTHER},
        {"USB pad", 0x0079, 0x0006, PLATFORM_GAMEPAD_KIND_OTHER},
    };
    ASSERT_TRUE(g_platform.input.init_gamepads());
    for (size_t i = 0; i < sizeof(pads) / sizeof(pads[0]); ++i)
        ASSERT_EQ_INT(pads[i].kind, VirtualPadKind(pads[i].name, pads[i].vendor, pads[i].product));
    /* The way to play as another pad with an Xbox one in hand (docs/CONTROLLER.md). */
    SDL_SetHint(SDL_HINT_GAMECONTROLLERTYPE, "0x045e/0x0b13=PS5");
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_PLAYSTATION, VirtualPadKind(pads[0].name, pads[0].vendor, pads[0].product));
    SDL_ResetHint(SDL_HINT_GAMECONTROLLERTYPE);
    ASSERT_EQ_INT(PLATFORM_GAMEPAD_KIND_NONE, g_platform.input.gamepad_kind(NULL));
    g_platform.input.shutdown_gamepads();
}

struct DialogCompletion {
    PlatformFolderDialog *dialog;
    int result;
};
static int SDLCALL complete_dialog(void *userdata) {
    DialogCompletion *completion = (DialogCompletion *)userdata;
    if (completion->result == 0) {
        const char *files[] = {"fixture/path \n", NULL};
        SDL3_FolderChosen(completion->dialog, files, 0);
    } else if (completion->result == 1) {
        const char *files[] = {NULL};
        SDL3_FolderChosen(completion->dialog, files, 0);
    } else {
        SDL_SetError("worker-side dialog error");
        SDL3_FolderChosen(completion->dialog, NULL, 0);
    }
    return 0;
}
static void test_dialog_worker_result_and_error_ownership() {
    for (int kind = 0; kind < 3; ++kind) {
        PlatformFolderDialog *dialog = SDL3_AllocateFolderDialog();
        ASSERT_TRUE(dialog != NULL);
        if (!dialog)
            continue;
        ASSERT_EQ_INT(PLATFORM_DIALOG_PENDING, g_platform.host.poll_folder_dialog(dialog, NULL));
        DialogCompletion completion = {dialog, kind};
        SDL_Thread *worker = SDL_CreateThread(complete_dialog, "pal-dialog-fixture", &completion);
        ASSERT_TRUE(worker != NULL);
        if (!worker) {
            complete_dialog(&completion);
        } else {
            SDL_WaitThread(worker, NULL);
        }
        const char *path = NULL;
        PlatformDialogResult result = g_platform.host.poll_folder_dialog(dialog, &path);
        if (kind == 0) {
            ASSERT_EQ_INT(PLATFORM_DIALOG_SELECTED, result);
            ASSERT_TRUE(strcmp(path, "fixture/path \n") == 0);
        } else if (kind == 1) {
            ASSERT_EQ_INT(PLATFORM_DIALOG_CANCELLED, result);
            ASSERT_TRUE(path == NULL);
        } else {
            ASSERT_EQ_INT(PLATFORM_DIALOG_ERROR, result);
            ASSERT_TRUE(strcmp(g_platform.system.get_error(), "worker-side dialog error") == 0);
        }
        g_platform.host.end_folder_dialog(dialog);
    }
}

int main() {
    TEST_SDL_MAIN_READY();
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    g_platform.system.set_app_metadata("PAL fixture", "1.2-fixture", "pal-fixture");
    if (!g_platform.system.set_headless() || !g_platform.system.init() ||
        !g_platform.events.init() || !InitWindow("SDL3 PAL fixture")) {
        fprintf(stderr, "Platform init failed: %s\n", g_platform.system.get_error());
        return 1;
    }
    RUN_TEST(test_app_metadata_given_before_init);
    RUN_TEST(test_complete_backend_and_key_identity);
    RUN_TEST(test_window_and_audio_initialization_ownership);
    RUN_TEST(test_event_translation_exact_fields);
    RUN_TEST(test_fullscreen_request_without_surface);
    RUN_TEST(test_window_mapping_and_capabilities);
    RUN_TEST(test_window_and_input_modes);
    RUN_TEST(test_fullscreen_failed_request_rollback);
    RUN_TEST(test_native_window_housekeeping_during_poll);
    RUN_TEST(test_frames_with_and_without_an_overlay);
    RUN_TEST(test_present_filter_smooths_the_stretch);
    RUN_TEST(test_palette_and_actual_renderer_bytes);
    RUN_TEST(test_host_ownership_and_time);
    RUN_TEST(test_host_dialog_dispatch);
    RUN_TEST(test_host_directory_and_preference_ownership);
    RUN_TEST(test_diagnostic_callback_behavior);
    RUN_TEST(test_gamepad_button_axis_and_handle_mapping);
    RUN_TEST(test_gamepad_kinds);
    RUN_TEST(test_dialog_worker_result_and_error_ownership);
    g_platform.window.destroy();
    RUN_TEST(test_surfaces);
    RUN_TEST(test_fullscreen_request_without_surface);
    int count = -1;
    SDL_Window **windows = SDL_GetWindows(&count);
    ASSERT_EQ_INT(0, count);
    SDL_free(windows);
    EndWindow();
    ASSERT_TRUE(!g_platform.window.initialized());
    ASSERT_TRUE(SDL_WasInit(SDL_INIT_VIDEO) == 0);
    g_platform.events.shutdown();
    ASSERT_TRUE(SDL_WasInit(SDL_INIT_EVENTS) == 0);
    g_platform.system.shutdown();
    ASSERT_TRUE(SDL_WasInit(0) == 0);
    TEST_SUMMARY();
    return test_failures != 0;
}
