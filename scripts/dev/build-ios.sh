#!/usr/bin/env bash
# Build lba2cc for iOS and iPadOS on a Mac: the pinned SDL3, then the app, then checks on the bundle.
# Usage: bash scripts/dev/build-ios.sh [--simulator] [--team <team ID> --device <device id> [--install]]
# Output: out/ios/lba2cc.ipa (unsigned device build), or the .app it names. See docs/IOS.md.
set -euo pipefail

usage() {
    sed -n '2,4s/^# //p' "$0"
}

SDK=iphoneos
TEAM=""
DEVICE=""
INSTALL=0
while [ "$#" -gt 0 ]; do
    case "$1" in
    --simulator) SDK=iphonesimulator ;;
    --team)
        TEAM="${2:?--team needs a team ID}"
        shift
        ;;
    --device)
        DEVICE="${2:?--device needs a device id (xcrun devicectl list devices)}"
        shift
        ;;
    --install) INSTALL=1 ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 2
        ;;
    esac
    shift
done

if [ -n "$TEAM" ] && [ "$SDK" = iphonesimulator ]; then
    echo "--team signs for a device; a simulator build needs no team." >&2
    exit 2
fi
if [ -n "$TEAM" ] && [ -z "$DEVICE" ]; then
    echo "--team needs --device: Xcode registers that device in the team's provisioning profile." >&2
    exit 2
fi
if [ "$INSTALL" = 1 ] && [ -z "$TEAM" ]; then
    echo "--install needs --team and --device: a device runs only a signed app." >&2
    exit 2
fi

# The configure needs both on Apple, for the SDL3 GPU renderer's Metal shaders
# (LIB386/PLATFORM/SDL3/GPU/CMakeLists.txt).
for tool in cmake ninja xcodebuild glslangValidator spirv-cross; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "$tool not found. Xcode provides xcodebuild; brew install cmake ninja glslang spirv-cross." >&2
        exit 1
    fi
done

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$REPO_DIR/out/ios"
# SDL3's source, build and install; LBA2_IOS_DEPS_DIR moves them (CI keeps
# them where its cache restores them). LBA2_IOS_BUILD_NUMBER, a whole number,
# becomes the app's CFBundleVersion (CI passes the run number).
DEPS="${LBA2_IOS_DEPS_DIR:-$OUT}"
SDL_TAG="$(tr -d '[:space:]' <"$REPO_DIR/.github/sdl3-version.txt")"
# The device and simulator builds of SDL3 are different libraries.
SDL_SRC="$DEPS/SDL-$SDL_TAG"
SDL_PREFIX="$DEPS/sdl3-$SDK-$SDL_TAG"
BUILD="$OUT/build-$SDK"
MIN_IOS=15.0

if [ ! -f "$SDL_PREFIX/lib/cmake/SDL3/SDL3Config.cmake" ]; then
    if [ ! -d "$SDL_SRC" ]; then
        mkdir -p "$DEPS"
        git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$SDL_TAG" https://github.com/libsdl-org/SDL.git "$SDL_SRC"
    fi
    echo "Building SDL3 $SDL_TAG for $SDK"
    cmake -S "$SDL_SRC" -B "$DEPS/sdl3-build-$SDK" -G Ninja \
        -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$SDK" -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_IOS" -DCMAKE_BUILD_TYPE=Release \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
        >/dev/null
    cmake --build "$DEPS/sdl3-build-$SDK" >/dev/null
    cmake --install "$DEPS/sdl3-build-$SDK" --prefix "$SDL_PREFIX" >/dev/null
fi

echo "Configuring lba2cc for $SDK"
cmake -S "$REPO_DIR" -B "$BUILD" -G Xcode \
    -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$SDK" -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="$MIN_IOS" \
    -DSDL3_DIR="$SDL_PREFIX/lib/cmake/SDL3" -DCMAKE_FIND_ROOT_PATH="$SDL_PREFIX" \
    -DLBA2_LINK_STATIC=ON -DCMAKE_XCODE_GENERATE_SCHEME=ON \
    -DLBA2_IOS_TEAM="$TEAM" -DLBA2_IOS_BUILD_NUMBER="${LBA2_IOS_BUILD_NUMBER:-}" >/dev/null

echo "Building lba2cc"
LOG="$OUT/xcodebuild-$SDK.log"
if [ -n "$TEAM" ]; then
    # -destination lets Xcode add the device to the free team's profile.
    xcodebuild -project "$BUILD/LBA2.xcodeproj" -scheme lba2cc -configuration Release \
        -destination "id=$DEVICE" -allowProvisioningUpdates -allowProvisioningDeviceRegistration \
        >"$LOG" 2>&1 || {
        grep -E 'error:' "$LOG" | sort -u >&2
        echo "Build failed; the whole log is $LOG" >&2
        exit 1
    }
else
    xcodebuild -project "$BUILD/LBA2.xcodeproj" -target lba2cc -configuration Release \
        -sdk "$SDK" -arch arm64 CODE_SIGNING_ALLOWED=NO >"$LOG" 2>&1 || {
        grep -E 'error:' "$LOG" | sort -u >&2
        echo "Build failed; the whole log is $LOG" >&2
        exit 1
    }
fi
APP="$BUILD/SOURCES/Release-$SDK/lba2cc.app"

# What installing would refuse, or what the player would miss, checked here
# rather than on a device.
fail() {
    echo "bundle check: $*" >&2
    exit 1
}
plist="$APP/Info.plist"
[ -f "$plist" ] || fail "no Info.plist in $APP"
read_key() { /usr/libexec/PlistBuddy -c "Print :$1" "$plist" 2>/dev/null || true; }
[ "$(lipo -archs "$APP/lba2cc")" = arm64 ] || fail "lba2cc is not an arm64 binary"
# iOS refuses a CFBundleVersion that is not numbers and dots.
version="$(read_key CFBundleVersion)"
[[ "$version" =~ ^[0-9]+(\.[0-9]+){0,2}$ ]] || fail "CFBundleVersion '$version' is not numeric"
# Without these the game data and saves are out of the player's reach.
[ "$(read_key UIFileSharingEnabled)" = true ] || fail "UIFileSharingEnabled is not set"
[ "$(read_key LSSupportsOpeningDocumentsInPlace)" = true ] || fail "LSSupportsOpeningDocumentsInPlace is not set"
[ "$(read_key MinimumOSVersion)" = "$MIN_IOS" ] || fail "MinimumOSVersion is not $MIN_IOS"
[ -f "$APP/AppIcon.png" ] || fail "no AppIcon.png"
[ -f "$APP/ZillaSlab-OFL.txt" ] || fail "no ZillaSlab-OFL.txt"
echo "Bundle checks passed: $APP"

if [ "$SDK" = iphoneos ] && [ -z "$TEAM" ]; then
    # An .ipa is the .app in a Payload folder, zipped; a sideloading tool signs it.
    stage="$OUT/ipa-stage"
    rm -rf "$stage" "$OUT/lba2cc.ipa"
    mkdir -p "$stage/Payload"
    cp -R "$APP" "$stage/Payload/"
    (cd "$stage" && zip -qry "$OUT/lba2cc.ipa" Payload)
    rm -rf "$stage"
    echo "Unsigned IPA: $OUT/lba2cc.ipa"
fi

if [ "$INSTALL" = 1 ]; then
    xcrun devicectl device install app --device "$DEVICE" "$APP"
fi
