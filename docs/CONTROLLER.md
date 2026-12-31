# Controller and camera

How the manual camera works and which input sources drive it.

## Menu navigation

UI navigation uses fixed controls, independent of gameplay movement: the left stick and D-pad navigate menus, save lists, inventory, memo pages, the behaviour selector and holomap. RT/LT remain gameplay forward/backward and do not navigate these screens. In the menus A confirms, B goes back and Start opens the game menu, whatever they are bound to ([MENU.md](MENU.md#the-pads-buttons)); in the inventory and the other screens the bindings hold.

Keyboard navigation uses arrows and keypad 8/2/4/6. These UI controls are not configurable and have no binding editor or config entries; Options → Controls, and Keys and buttons in the new menu, edit gameplay bindings only. See [MENU.md](MENU.md#navigation).

## Items on the D-pad

In play, with the left stick doing the walking, the D-pad's four directions are the shortcuts to the
protective spell (up), the Protopack (down), the lightning spell (left) and the Nitro-Meca-Penguin
(right). With `dpad_items` on (Options → Advanced options → More options, off by default) they use
items of your choice: in the inventory, hold the right shoulder button and press a direction to put
the item under the cursor on it. See [CONFIG.md](CONFIG.md#items-on-the-d-pad).

## Which gamepad

Every connected gamepad is open, up to eight, and the game follows the one last touched. A button
on another pad takes over at once. A stick or a trigger does only from a pad with nothing held, and
past half its travel, so a worn stick on a pad lying on the table does not. Unplugging the pad in
use hands over to one that is still connected.

A pad has a kind: `xbox`, `playstation`, `nintendo` or `other`. SDL knows it by the USB vendor and
product, not by the name. `other` is every pad SDL has no mark for, many with an Xbox layout among
them, and an adapter that poses as an Xbox pad reads as `xbox`. The log gives the kind beside the
name (`Gamepad connected: ... (nintendo)`).

There is always a mouse on a desktop. On a phone or a console there is one once it has moved,
clicked or scrolled; a finger does not count.

### Trying another pad than yours

The console's `devices` lists what is connected. `devices pad playstation` makes the game answer as
if that pad were there, and a real pad then plays as it; `devices pad none` hides a pad that is
plugged in, `devices mouse none` the mouse, and `devices real` ends it. To test SDL's side with an
Xbox pad in hand, name its vendor and product in `SDL_GAMECONTROLLERTYPE`, for example
`SDL_GAMECONTROLLERTYPE=0x045e/0x0b13=PS5`. Neither shows how another pad's own buttons and
wireless behave; only the pad does.

## Manual camera (Auto camera mode)

In exterior scenes with Auto camera (`FollowCamera`) on, the player can orbit,
tilt, and zoom the follow camera. Every manual source feeds one shared routine,
`ApplyManualCameraNudge` in [SOURCES/EXTFUNC.CPP](../SOURCES/EXTFUNC.CPP), which
applies and clamps three axes and re-engages the auto-follow grace period:

| Axis | Variable | Bound |
|------|----------|-------|
| Horizontal orbit | `AddBetaCam` | wraps mod 4096 |
| Elevation | `AlphaCam` | `FOLLOW_CAM_ALPHA_MIN..MAX` |
| Zoom (dolly) | `FollowCamBaseDist` | `FOLLOW_CAM_DIST_MIN..MAX` |

Only horizontal orbit raises `ManualCameraOrbitActive`, which switches
[PERSO.CPP](../SOURCES/PERSO.CPP) to a tight rotation lerp for a responsive feel
while the player is actively turning. On release the camera drifts back behind
the hero after `FOLLOW_CAM_REENGAGE_FRAMES` (tunables in
[FOLLOWCAM_CFG.H](../SOURCES/FOLLOWCAM_CFG.H)).

Manual camera is exterior plus Auto camera only. Interior scenes and the classic
fixed cameras have no orbit to drive; indoors the right stick has another job, below.

## Input sources

### Keyboard

`[` / `]` orbit, numpad `+` / `-` (or Page Up / Page Down) tilt elevation, numpad
`*` / `/` zoom. All are handled in `GereExtKeys`, but by two different routes:

- **Elevation** arrives as the Camera-level input action, so it honours whatever
  the player set in Options → Keyboard. Numpad `+` / `-` and Page Up / Page Down
  are just its two default bindings.
- **Orbit and zoom** read their scancodes directly through `CheckKey`, so they
  are fixed. On a keyboard without a numpad there is no way to zoom from the
  keys at all, which is what the mouse wheel is for.

### Mouse

Right-drag (or free move) orbits and tilts, the wheel zooms, and middle-click
recenters behind the hero. Tunables in `lba2.cfg`:

| Key | Default | Description |
|-----|---------|-------------|
| `MouseCamera` | 1 | enable (0 = off) |
| `MouseCameraDrag` | 1 | 1 = right-drag to orbit, 0 = free orbit on move |
| `MouseSensitivityX` | 4 | horizontal orbit speed (1-10) |
| `MouseSensitivityY` | 4 | elevation speed (1-10) |
| `MouseInvertX` | 0 | invert horizontal orbit |
| `MouseInvertY` | 0 | invert elevation axis |
| `MouseCameraDivisor` | 4 | pixel-to-angle scaling (lower = faster, 1-16) |
| `MouseCameraSmoothing` | 2 | orbit lerp (1 = snap, higher = laggier, 1-16) |
| `MouseConfine` | 1 | keep the cursor inside the window: 0 never, 1 in fullscreen, 2 always |

The pointer is invisible in play, so between drags a click could land on
another monitor and take the focus away, which pauses the game. With
`MouseConfine` the cursor stays inside the window; switching apps (Alt-Tab,
Cmd-Tab) still works, and the window lets go while it is not focused. During
an orbit, or all the time with free orbit, the mouse is in relative mode
instead, which ends on the second frame the camera stops asking for it: a
menu, an interior or a cutscene ends it without doing anything. A gameplay
frame that runs no game step, which is most of them above 60 frames a second,
keeps the request of the step before it.
`mouse_capture` in the console shows which of the three the window is in.

### Gamepad right stick

In exterior Auto camera scenes the right stick orbits and tilts the camera
through the same `ApplyManualCameraNudge` routine as the mouse. While it owns the
stick, `UpdateJoystick` ([SOURCES/JOYSTICK.CPP](../SOURCES/JOYSTICK.CPP)) stops
emitting the digital `RSTICK_*` scancodes so the analog path and the bindings
never double-drive. Outside Auto camera (the classic fixed cameras) the stick
falls back to the digital bindings: left/right cycle the camera (`I_CAMERA`),
up/down change the camera preset (`I_CAMERA_LEVEL`). The orbit is gated on a pad
being present, which the console `stick` command and a session replay both report
on their own behalf, so neither needs a device plugged in
([CONTROL.md](CONTROL.md), [RECORDING.md](RECORDING.md)). Tunables in `lba2.cfg`:

| Key | Default | Description |
|-----|---------|-------------|
| `GamepadCameraAnalog` | 1 | analog right-stick camera in Auto cam (0 = digital bindings only) |
| `GamepadCameraSensX` | 5 | orbit sensitivity (1-10) |
| `GamepadCameraSensY` | 5 | elevation sensitivity (1-10) |
| `GamepadCameraInvertX` | 0 | invert orbit axis |
| `GamepadCameraInvertY` | 0 | invert elevation axis |

The deadzone is shared with the rest of the gamepad (`GamepadDeadzone`). There is
no stick zoom: the triggers are movement and the remaining buttons are bound, so
zoom stays on the keyboard and mouse. With `cam_pitch_zoom 1` (experimental,
[CAMERA.md](CAMERA.md#settings)) the elevation brings the camera in as it goes
down to the ground, which gives the stick a close view.

In an interior with the interior follow on ([CAMERA.md](CAMERA.md#interiors)) the
stick picks which corner of the screen the view looks toward (`FollowCamIsoStick`,
`cam_interior_look`): a push past two thirds of its travel toward a corner is
that corner, the centre key (`I_RETURN`: Enter, B) is the middle, and within 14 degrees of an axis it is nothing. A push is one
pick until the stick is back under a third of its travel, or is rolled on to
another corner. The digital scancodes stop there as they do for the orbit, by the
scene and not by who has the view, so a camera shot does not bring the bindings
back for its length. With `GamepadCameraAnalog` 0 the stick keeps its bindings
and picks nothing. The mouse has no part in it.

## Live tuning (console cvars)

Open the console (default `F12`) to tune the camera live. `name` shows a value
(bools toggle), `name value` sets it. A value is clamped to the same range the
cfg allows, and changes persist to `lba2.cfg` on exit. `varlist` lists them; tab
completes names.

| cvar | setting |
|------|---------|
| `cam_stick_x` / `cam_stick_y` | right-stick orbit / elevation sensitivity (1-10) |
| `cam_stick_invert_x` / `cam_stick_invert` | invert right-stick orbit / elevation |
| `cam_stick_analog` | analog right-stick camera in Auto cam (off = digital bindings) |
| `cam_stick_max_x` / `cam_stick_max_y` | right-stick orbit / elevation speed ceiling (at sens 10) |
| `pad_deadzone` | gamepad stick deadzone (SDL units), as low as 0 in play; a menu never uses less than about 10% |
| `cam_mouse` / `cam_mouse_drag` | mouse camera enable / right-drag vs free orbit |
| `mouse_confine` | keep the cursor in the window: 0 never, 1 fullscreen, 2 always |
| `cam_mouse_x` / `cam_mouse_y` | mouse orbit / elevation sensitivity (1-10) |
| `cam_mouse_invert_x` / `cam_mouse_invert` | invert mouse orbit / elevation |
| `cam_mouse_div` | pixel-to-angle divisor |
| `cam_smooth` | manual orbit lerp (1 = snap, higher = laggier) |
| `cam_glide` | right stick only: % of the orbit speed kept per frame after letting go (0 = stop dead); a mouse orbit ends where the pointer put it |
| `cam_recenter_delay` | frames before Auto cam re-centers after a manual pan |
| `cam_recenter_drift` | re-center drift divisor (higher = gentler) |

The `cam_stick_max_*` ceilings, `cam_recenter_delay`, and `cam_recenter_drift`
were the constants that previously needed a recompile to tune; they are now live.
