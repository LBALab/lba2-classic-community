# LBA2 Classic Community — iOS and iPadOS

How to build LBA2 Classic Community for an iPad or iPhone from source, sign it
with your own Apple ID, and install it from a Mac. The port is experimental. No
build is published: you build and sign your own.

Minimum version: **iOS / iPadOS 15.0**. Tested on an iPad Pro 12.9-inch (2nd
generation) running iPadOS 17.7, with an Xbox One controller.

Play with a controller, or with the on-screen touch controls Android has,
which show while no controller is connected.

## What you need

1.  A Mac with **Xcode** (with the iOS SDK) and **CMake** 3.23 or later.
2.  An **Apple ID**. A free one is enough. See [Limits](#limits) for what that costs.
3.  The **SDL3** source, at the version in `.github/sdl3-version.txt`.
4.  The iPad or iPhone, and a USB cable.
5.  Retail **game data**, which you provide.

## 1. Set up signing and the device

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

## 2. Build SDL3 for iOS

```bash
cmake -S <SDL3 source> -B out/ios/sdl3-build -G Ninja \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_BUILD_TYPE=Release \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
cmake --build out/ios/sdl3-build
cmake --install out/ios/sdl3-build --prefix out/ios/sdl3-install
```

## 3. Build and sign LBA2

The iOS build uses the Xcode generator, which signs the app and fetches a
provisioning profile for your device.

```bash
cmake -S . -B out/ios/build -G Xcode \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DSDL3_DIR=$PWD/out/ios/sdl3-install/lib/cmake/SDL3 \
    -DCMAKE_FIND_ROOT_PATH=$PWD/out/ios/sdl3-install \
    -DLBA2_LINK_STATIC=ON -DCMAKE_XCODE_GENERATE_SCHEME=ON \
    -DLBA2_IOS_TEAM=<team ID>
xcodebuild -project out/ios/build/LBA2.xcodeproj -scheme lba2cc \
    -configuration Release -destination 'id=<device-id>' \
    -allowProvisioningUpdates -allowProvisioningDeviceRegistration
```

The app is `out/ios/build/SOURCES/Release-iphoneos/lba2cc.app`.

If Xcode says the bundle ID is not available, another team has registered
`org.lbalab.lba2cc`: add `-DLBA2_IOS_BUNDLE_IDENTIFIER=<your own reverse-DNS
ID>` and configure again.

Leave out `LBA2_IOS_TEAM` to build an unsigned app instead, for a sideloading
tool to sign.

## 4. Install

```bash
xcrun devicectl device install app --device <device-id> \
    out/ios/build/SOURCES/Release-iphoneos/lba2cc.app
```

The first time, the device refuses to open the app until you trust your own
profile: **Settings → General → VPN & Device Management**, tap your Apple ID
under *Developer App*, then **Trust**.

## Game data

The game looks for its data in the app's **Documents** folder, which the Files
app shows as **On My iPad → LBA2 CC** (On My iPhone on a phone). Put either of
these there:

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
  after 7 days. Build and install again; the Documents folder, with your saves,
  stays.
- **Three apps.** A free Apple ID can have three sideloaded apps on a device at
  once.
- **Touch controls** are Android's overlay as it is, and rough. See
  [ANDROID.md](ANDROID.md#key-mapping-touch-overlay) for the layout.
- **Untested:** the GL and SDL3 GPU renderers on a device, and pacing on a
  120 Hz screen.
