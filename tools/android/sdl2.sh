#!/bin/sh
# Fetches SDL2 for the Android build, into `build/android` (generated, not source).
#
# The window of the emulator is SDL2 (docs/85) and on Android it is SDL2's own Android port: the
# C sources are built by the NDK into `libSDL2.so` and the Java classes (`SDLActivity` and its
# companions) are packed into the APK. The directory of `android/` does not carry a copy of SDL2:
# this script downloads the release once and the build reads it from here.
set -e

here=$(cd "$(dirname "$0")/../.." && pwd)
version=2.32.10
out="$here/build/android"
sdl="$out/SDL2"
java="$out/sdl2-java"

if [ ! -d "$sdl/include/SDL2" ] || [ ! -d "$java/org/libsdl/app" ]; then
  mkdir -p "$out"
  tmp="$out/SDL2-${version}.tar.gz"
  echo "sdl2: downloading SDL2 ${version}"
  curl -sSLo "$tmp" "https://www.libsdl.org/release/SDL2-${version}.tar.gz"
  tar xzf "$tmp" -C "$out"
  rm -f "$tmp"
  rm -rf "$sdl"
  mv "$out/SDL2-${version}" "$sdl"
  rm -rf "$java"
  mkdir -p "$java"
  cp -r "$sdl/android-project/app/src/main/java/org" "$java/"
fi

echo "sdl2: ${sdl}"
