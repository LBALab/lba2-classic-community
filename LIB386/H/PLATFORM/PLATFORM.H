#pragma once

#include <PLATFORM/INPUT.H>

#include <stddef.h>
#include <stdint.h>
#ifndef __cplusplus
#include <stdbool.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum PlatformEventType {
    PLATFORM_EVENT_OTHER,
    PLATFORM_EVENT_QUIT,
    PLATFORM_EVENT_WINDOW_FOCUS_GAINED,
    PLATFORM_EVENT_WINDOW_FOCUS_LOST,
    PLATFORM_EVENT_WINDOW_MOUSE_ENTER,
    PLATFORM_EVENT_WINDOW_RESIZED,
    PLATFORM_EVENT_KEY_DOWN,
    PLATFORM_EVENT_KEY_UP,
    PLATFORM_EVENT_TEXT_INPUT,
    PLATFORM_EVENT_MOUSE_MOTION,
    PLATFORM_EVENT_MOUSE_BUTTON_DOWN,
    PLATFORM_EVENT_MOUSE_BUTTON_UP,
    PLATFORM_EVENT_MOUSE_WHEEL,
    PLATFORM_EVENT_GAMEPAD_ADDED,
    PLATFORM_EVENT_GAMEPAD_REMOVED,
    PLATFORM_EVENT_GAMEPAD_BUTTON_DOWN,
    PLATFORM_EVENT_GAMEPAD_AXIS_MOTION,
    PLATFORM_EVENT_FINGER_DOWN,
    PLATFORM_EVENT_FINGER_UP,
    PLATFORM_EVENT_FINGER_MOTION
} PlatformEventType;

/* Text is borrowed until the next event poll. Coordinates are window pixels;
   finger coordinates are normalised to the whole display, including bars.
   A finger also arrives as mouse motion and buttons, so a tap still points and
   clicks; `touch` marks those, so the pointer can act without being drawn. */
typedef struct PlatformEvent {
    PlatformEventType type;
    union {
        struct {
            int32_t scancode;
            uint16_t mod;
            bool repeat;
        } key;
        struct {
            const char *text;
        } text;
        struct {
            float x, y, xrel, yrel;
            bool touch;
        } motion;
        struct {
            float x, y;
            uint8_t button;
            bool touch;
        } button;
        struct {
            float y;
        } wheel;
        struct {
            uint32_t which;
        } gdevice;
        struct {
            uint32_t which;
            PlatformGamepadAxis axis;
            int16_t value;
        } gaxis;
        struct {
            uint64_t fingerID;
            float x, y;
            bool indirect; /* trackpad/rear panel, not the display */
        } tfinger;
    };
} PlatformEvent;

typedef void (*PlatformOverlayFn)(uint32_t *pixels, uint32_t pitch,
                                  uint32_t width, uint32_t height,
                                  const uint8_t *palette_rgb);

/* Indexed pixels and the 256 RGB triples are borrowed for this call only.
   The optional overlay operates on 0xAARRGGBB pixels, with a byte pitch.
   Backends without an overlay may present indexed/RGB565 pixels directly. */
typedef struct PlatformFrame {
    const uint8_t *pixels;
    uint32_t width, height, pitch;
    const uint8_t *palette_rgb;
    PlatformOverlayFn overlay;
} PlatformFrame;

typedef struct PlatformGamepad PlatformGamepad;
typedef struct PlatformFolderDialog PlatformFolderDialog;

typedef enum PlatformDialogResult {
    PLATFORM_DIALOG_PENDING,
    PLATFORM_DIALOG_SELECTED,
    PLATFORM_DIALOG_CANCELLED,
    PLATFORM_DIALOG_ERROR
} PlatformDialogResult;

typedef enum PlatformMessageKind {
    PLATFORM_MESSAGE_INFORMATION,
    PLATFORM_MESSAGE_WARNING,
    PLATFORM_MESSAGE_ERROR
} PlatformMessageKind;

typedef enum PlatformLogLevel {
    PLATFORM_LOG_DEBUG,
    PLATFORM_LOG_INFO,
    PLATFORM_LOG_WARN,
    PLATFORM_LOG_ERROR
} PlatformLogLevel;

typedef void (*PlatformLogFn)(void *userdata, PlatformLogLevel level, const char *message);

/* How a frame is filtered when it is stretched to the window. The numbers are
   what a config file stores, so they do not move. */
typedef enum PlatformPresentFilter {
    PLATFORM_FILTER_NEAREST = 0,
    PLATFORM_FILTER_LINEAR = 1,
    PLATFORM_FILTER_PIXELART = 2 /* crisp texel interiors, interpolated seams */
} PlatformPresentFilter;

/* What the window carries. A software surface presents indexed frames through
   window.present. An OpenGL surface carries a context the GL renderer draws
   through (the gl group); a GPU-device surface is a bare window the host's own
   GPU renderer claims (window.gpu_renderer). Changing the kind recreates the
   native window; its size, fullscreen state and title are kept. */
typedef enum PlatformSurfaceKind {
    PLATFORM_SURFACE_SOFTWARE = 0,
    PLATFORM_SURFACE_OPENGL = 1,
    PLATFORM_SURFACE_GPU_DEVICE = 2
} PlatformSurfaceKind;

/* The host's own GPU renderer: an implementation of the engine's renderer
   contract (GPU/GPURENDERER_BACKEND.H), opaque to this one. */
struct GpuRendererBackend;

typedef struct PlatformCapabilities {
    bool windowed;
    bool keyboard; /* a desktop, which has one; elsewhere one may still be plugged in */
    bool transient_window_loss;
    bool touch_overlay;
    bool touch_recenter; /* front-screen presses recenter during gameplay */
} PlatformCapabilities;

typedef struct PlatformSystem {
    /* Before init: the program's display name, version and identifier, for a desktop
       that shows its windows and audio streams by them. The identifier is the name of
       the .desktop file without the extension, which is how a Linux desktop finds the
       icon for a window. A host that takes them from the app's package ignores these. */
    void (*set_app_metadata)(const char *name, const char *version, const char *identifier);
    bool (*init)(void);
    void (*shutdown)(void);
    bool (*set_headless)(void); /* before init; retain a present-capable offscreen target */
    /* Before init: keep the real video driver but create every window hidden, so a GPU
       renderer still gets a device and context. Fails, with the reason, on a platform
       that has no GPU renderer. */
    bool (*set_hidden_window)(void);
    const char *(*get_error)(void);
    void (*clear_error)(void);
    uint64_t (*ticks_ms)(void); /* wall clock; the engine owns its fixed-dt overlay */
    void (*delay_ms)(uint32_t ms);
    uint64_t (*performance_counter)(void);
    uint64_t (*performance_frequency)(void);
    uint64_t (*thread_id)(void);
    int32_t (*cpu_count)(void);
    int32_t (*ram_mb)(void);
    const char *(*platform_name)(void);
    void (*set_log_output)(PlatformLogFn callback, void *userdata);
} PlatformSystem;

typedef struct PlatformEvents {
    bool (*init)(void);
    void (*shutdown)(void);
    void (*pump)(void);
    bool (*poll)(PlatformEvent *event);
} PlatformEvents;

typedef struct PlatformWindow {
    bool (*init)(const char *title);
    void (*shutdown)(void);
    bool (*initialized)(void);
    bool (*create)(uint32_t width, uint32_t height, bool fullscreen);
    void (*destroy)(void);
    bool (*resize)(uint32_t width, uint32_t height, bool keep_window_size);
    bool (*size)(int32_t *width, int32_t *height);
    bool (*display_size)(uint32_t *width, uint32_t *height);
    bool (*primary_display_size)(uint32_t *width, uint32_t *height);
    void (*surface_coords)(int32_t x, int32_t y, int32_t *sx, int32_t *sy);
    void (*set_fullscreen)(bool enabled);
    bool (*get_fullscreen)(void); /* requested state, including failed-change rollback */
    bool (*is_fullscreen)(void);  /* actual host state */
    void (*set_vsync)(bool enabled);
    /* Kept across surface recreation. A mode the backend cannot do is refused
       with an error and leaves the current one in place. */
    bool (*set_present_filter)(PlatformPresentFilter mode);
    void (*set_relative_mouse)(bool enabled);
    /* Keep the cursor inside the window. The host lifts it while the window
       is unfocused and puts it back on focus, as it does relative mode. */
    void (*set_mouse_grab)(bool enabled);
    bool (*present)(const PlatformFrame *frame); /* a software surface only */
    /* False, with an error, when the host cannot make that kind of surface;
       the window then carries a software surface. */
    bool (*set_surface)(PlatformSurfaceKind kind);
    PlatformSurfaceKind (*surface)(void);
    /* The surface in pixels, which a high-density display makes larger than
       size() reports. A GPU renderer's viewport is in these. */
    bool (*drawable_size)(uint32_t *width, uint32_t *height);
    /* NULL when the host has no GPU renderer of its own. */
    const struct GpuRendererBackend *(*gpu_renderer)(void);
} PlatformWindow;

/* An OpenGL context on an OpenGL surface. The dialect, GLES 2.0 or desktop
   GL 2.1, is a build decision the backend shares with the GL renderer. Every
   entry point comes from proc_address, GL 1.1's included, so the engine links
   no GL library. */
typedef struct PlatformGL {
    bool (*create_context)(void);  /* false, with an error, off an OpenGL surface */
    void (*destroy_context)(void); /* nothing to do without one */
    bool (*make_current)(void);
    void *(*proc_address)(const char *name); /* NULL when unknown or without a context */
    void (*swap)(void);
    bool (*set_swap_interval)(int32_t interval);
} PlatformGL;

typedef struct PlatformInput {
    /* The sampled state has PLATFORM_SCANCODE_COUNT entries, 0 or 1 per key. */
    const uint8_t *(*keyboard_state)(void);
    uint32_t (*keycode)(int32_t scancode, uint16_t modifiers);
    const char *(*scancode_name)(int32_t scancode);
    uint16_t (*modifiers)(void);
    void (*text_input)(bool enabled); /* for console commands: no auto-capitals or autocorrect, where the host can ask */
    void (*cursor_visible)(bool visible);
    bool (*init_gamepads)(void);
    void (*shutdown_gamepads)(void);
    uint32_t *(*gamepads)(int32_t *count); /* owned; free_memory */
    PlatformGamepad *(*open_gamepad)(uint32_t id);
    void (*close_gamepad)(PlatformGamepad *pad);
    const char *(*gamepad_name)(PlatformGamepad *pad); /* borrowed while pad is open */
    PlatformGamepadKind (*gamepad_kind)(PlatformGamepad *pad);
    /* A Nintendo pad's A comes as SOUTH, by its label, where others give the place it is in. */
    bool gamepad_buttons_by_label;
    bool (*gamepad_button)(PlatformGamepad *pad, PlatformGamepadButton button);
    int16_t (*gamepad_axis)(PlatformGamepad *pad, PlatformGamepadAxis axis);
} PlatformInput;

typedef struct PlatformHost {
    const char *(*base_path)(void);                       /* borrowed for backend lifetime */
    char *(*current_directory)(void);                     /* owned; free_memory */
    char *(*pref_path)(const char *org, const char *app); /* owned; free_memory */
    const char *(*home_path)(void);                       /* borrowed */
    bool (*create_directory)(const char *path);
    bool (*remove_path)(const char *path); /* absent path is already removed; directories must be empty */
    bool (*message_box)(PlatformMessageKind kind, const char *title, const char *message);
    /* Results are delivered on the polling thread. Path is borrowed until end_dialog;
       an error must be available through system.get_error on that same thread. */
    PlatformFolderDialog *(*begin_folder_dialog)(const char *initial_path);
    PlatformDialogResult (*poll_folder_dialog)(PlatformFolderDialog *dialog, const char **path);
    void (*end_folder_dialog)(PlatformFolderDialog *dialog); /* completed requests only */
    bool (*set_clipboard)(const char *text);
    char *(*get_clipboard)(void); /* owned; free_memory */
    void (*free_memory)(void *ptr);
} PlatformHost;

/* Exactly one implementation is selected at link time. Every callback is
   supplied: unsupported host services report an error, never a success stub. */
typedef struct PlatformInterface {
    const char *name;
    PlatformCapabilities capabilities;
    PlatformSystem system;
    PlatformEvents events;
    PlatformWindow window;
    PlatformGL gl;
    PlatformInput input;
    PlatformHost host;
} PlatformInterface;

extern const PlatformInterface g_platform;

/* Backend diagnostics have no dependency on the game's logger. */
void Platform_SetLogOutput(PlatformLogFn callback, void *userdata);
void Platform_Log(PlatformLogLevel level, const char *fmt, ...);

/* The app is about to be suspended, after which the system may end it without
   another word (UWP on the Xbox). The game registers what must be kept; a
   backend that suspends calls Platform_NotifySuspend from its suspend handler,
   on the game's thread, before letting the app be frozen. */
typedef void (*PlatformSuspendFn)(void);
void Platform_SetSuspendHandler(PlatformSuspendFn handler);
void Platform_NotifySuspend(void);

/* Shared software-present conversion; pitches are bytes. Padding is untouched. */
bool Platform_ConvertIndexedFrame(const PlatformFrame *frame, uint32_t *pixels, uint32_t pitch);

#ifdef __cplusplus
}
#endif
