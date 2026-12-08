#!/usr/bin/env bash
# Builds the libretro PS2 core for Android from this repository only.
# Usage: bash zaman/build-android.sh [abi]   (default arm64-v8a)
set -euo pipefail
ABI="${1:-arm64-v8a}"
: "${ANDROID_NDK:?set ANDROID_NDK to the pinned NDK (see zaman/BUILD-ANDROID.md)}"
: "${ANDROID_TOOLCHAIN_FILE:=$ANDROID_NDK/build/cmake/android.toolchain.cmake}"
: "${NINJA_EXE:=$(command -v ninja || true)}"
[ -n "${NINJA_EXE:-}" ] || { echo "ninja not found; set NINJA_EXE"; exit 1; }
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/zaman/out"; mkdir -p "$OUT"
BUILD="$OUT/build-$ABI"; rm -rf "$BUILD"; mkdir -p "$BUILD"
cd "$BUILD"
cmake "$ROOT" -DBUILD_LIBRETRO_CORE=yes -DBUILD_PLAY=off -GNinja \
  -DANDROID_ABI="$ABI" -DANDROID_NDK="$ANDROID_NDK" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$ANDROID_TOOLCHAIN_FILE" \
  -DANDROID_NATIVE_API_LEVEL=19 -DANDROID_STL=c++_static -DANDROID_TOOLCHAIN=clang \
  -DCMAKE_MAKE_PROGRAM="$NINJA_EXE"
cmake --build . --target play_libretro
STRIP=$(ls "$ANDROID_NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip | head -1)
"$STRIP" --strip-all -o "$OUT/libplay_libretro_android.so" Source/ui_libretro/play_libretro_android.so
echo "built $OUT/libplay_libretro_android.so"
sha256sum "$OUT/libplay_libretro_android.so"
