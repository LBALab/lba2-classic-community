# LBA2 Classic Community — iOS and iPadOS

How to install LBA2 Classic Community on an iPad or iPhone, signed with your
own Apple ID. The port is experimental. The project has no Apple Developer
account, so the app it publishes is unsigned: either sign that with a
sideloading tool, or build and sign your own on a Mac.

Minimum version: **iOS / iPadOS 15.0**. Tested on an iPad Pro 12.9-inch (2nd
generation) running iPadOS 17.7, with an Xbox One controller, installed from a
Mac.

Play with a controller, or with the on-screen touch controls Android has,
which show while no controller is connected.

## Install the published build

The [rolling pre-release](https://github.com/LBALab/lba2-classic-community/releases/tag/latest)
has `lba2cc-<version>-ios.ipa`, built from `main` and unsigned. Sign and install
it with a tool that uses your Apple ID, and follow that tool's instructions.
Signing an app with your own Apple ID also needs **Developer Mode** on the
device (step 4 below).

- **AltStore** (the classic one): AltServer on a Mac or PC signs the app and
  refreshes it while the device is on the same Wi-Fi. The IPA has been
  installed this way, with AltServer's **Sideload .ipa…** (hold Option, or
  Shift on Windows, when clicking its menu bar icon).
- **SideStore** refreshes on the device itself, through the LocalDevVPN app.
  LocalDevVPN is not in the App Store in every country; where it is missing,
  use AltStore.
- **Sideloadly** installs from a Mac or PC each time.

The tool gives the app its own bundle ID, so it starts with an empty folder of
its own: add the game data to it as below, and copy `user/` across to bring
saves from another copy.

## Build and install from a Mac

You need:

1.  A Mac with **Xcode** (with the iOS SDK), **CMake** 3.23 or later, and
    `brew install ninja glslang spirv-cross`.
2.  An **Apple ID**. A free one is enough. See [Limits](#limits) for what that costs.
3.  The iPad or iPhone, and a USB cable.
4.  Retail **game data**, which you provide.

### 1. Set up signing and the device

Do this once.

1.  In Xcode, go to **Settings → Accounts**, press **+**, and sign in with your
    Apple ID. This creates a *Personal Team*.
2.  With your Apple ID selected, choose **Manage Certificates… → + → Apple
    Development**. Your team ID is the `OU` field of that certificate:

    ```bash
    security find-certificate -c "Apple Development" -p | openssl x509 -noout -subject
    ```

3.  Connect the device and unlock it. If it asks, tap **Trust**. If it never
    asks, pair it from the Mac:

    ```bash
    xcrun devicectl list devices                    # note the device's identifier
    xcrun devicectl manage pair --device <device-id>
    ```

4.  On the device, turn on **Settings → Privacy & Security → Developer Mode**,
    let it restart, and confirm with **Turn On** after unlocking. If the Mac
    still says Developer Mode is off, or the device shows `no DDI` in
    `devicectl list devices`, unplug it and plug it back in.

### 2. Build and install

```bash
bash scripts/dev/build-ios.sh --team <team ID> --device <device-id> --install
```

The script builds SDL3 at the version in `.github/sdl3-version.txt` the first
time, then the app, which Xcode signs with a provisioning profile for your
device. It checks the bundle before installing. The app is
`out/ios/build-iphoneos/SOURCES/Release-iphoneos/lba2cc.app`.

Without `--team` it builds an unsigned app and packs it as `out/ios/lba2cc.ipa`,
the file the rolling release publishes. `--simulator` builds for the iOS
simulator.

If Xcode says the bundle ID is not available, another team has registered
`org.lbalab.lba2cc`: configure once more with
`cmake out/ios/build-iphoneos -DLBA2_IOS_BUNDLE_IDENTIFIER=<your own reverse-DNS ID>`,
then run the script again.

The first time, the device refuses to open the app until you trust your own
profile: **Settings → General → VPN & Device Management**, tap your Apple ID
under *Developer App*, then **Trust**.

## Game data

The game looks for its data in the app's **Documents** folder, which the Files
app shows as **On My iPad → LBA2 CC** (On My iPhone on a phone). If the folder
shows for a moment and disappears, a Mac may be syncing with the device:
eject the device in the Finder sidebar, then close and reopen Files. Put either
of these there:

- a disc image: a `.cue` with its `.bin`, or an `.iso`
- the extracted game files, loose or in a `Common` folder

You can copy files in with the Files app, with Finder (select the device, then
**Files**), or from the command line:

```bash
xcrun devicectl device copy to --device <device-id> \
    --domain-type appDataContainer --domain-identifier org.lbalab.lba2cc \
    --source TWINSEN.bin --destination Documents/TWINSEN.bin
```

See [GAME_DATA.md](GAME_DATA.md) for which releases and layouts are recognised.

## Where the game saves

Saves, `lba2.cfg`, recordings and `adeline.log` go in **user/LBA2/** inside the
app's folder in Files, kept apart from the game data. Copy the `user` folder off
the device to back up your progress.

It is kept in Documents on purpose. A re-signing tool, or a different Apple ID,
installs the app under another bundle ID, and the device treats that as a new
app with an empty folder. Saves you can reach in the Files app can be carried
across; saves hidden in the app's private folder could not.

## Limits

- **Re-signing every 7 days.** An app signed with a free Apple ID stops opening
  after 7 days. Sign or build and install it again; the Documents folder, with
  your saves, stays.
- **Three apps.** A free Apple ID can have three sideloaded apps on a device at
  once.
- **Touch controls** are Android's overlay as it is, and rough. See
  [ANDROID.md](ANDROID.md#key-mapping-touch-overlay) for the layout.
- **Untested:** the GL and SDL3 GPU renderers on a device, and pacing on a
  120 Hz screen.
