# Building the Zaman Games PS2 core (reproducible)

Everything needed to build `libplay_libretro_android.so` from this repository is in the repository: the source, the build script (`build_retro/android_build.sh`), and the pinned versions below. A core that ships to users must be built from a commit of this repository with these versions.

## Pinned versions

| Piece | Version |
| --- | --- |
| Android NDK | 26.1.10909125 (r26b) |
| CMake | 3.22.1 (bundled with NDK r26b) |
| Ninja | 1.11.1 |
| Compiler | clang from the NDK toolchain |
| C++ stdlib | c++_static |
| ANDROID_NATIVE_API_LEVEL | 19 |
| Build type | Release |

## Steps

    export ANDROID_NDK=/path/to/android-ndk-r26b
    export ANDROID_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake
    export NINJA_EXE=/path/to/ninja
    bash zaman/build-android.sh arm64-v8a

The app expects the result as `app/src/main/jniLibs/arm64-v8a/libplay_libretro_android.so`.

## Rules

- No core reaches users unless it was built from a commit in this repository with these versions.
- The app reads the counters by name; add counters, never rename them.
