# Building the Zaman Games PS2 core (reproducible)

Everything needed to build `libplay_libretro_android.so` is in this repository: the source on the
`zaman*` branches, `build_retro/android_build.sh`, and `.github/workflows/zaman-libretro.yaml`.

## Branches

| Branch | Contents |
| --- | --- |
| `master` | upstream Play! only |
| `zaman` | the counters the app reads (`phase_v1`, `phase_v1b`, `tx_n`, `dp_n`, `fb_att`, EE/VU split) |
| `zaman-fbsw-counter` | adds `fb_sw`: render-target switch traffic per window |
| `zaman-framedump` | adds frame fingerprints + PPM frame dumper |

## Proven toolchain

The core shipped inside Zaman Games 1.0.9 is byte-identical to the stripped `arm64-v8a` artifact of
workflow run 47729024929 (commit 1a2d005 on `zaman-framedump`):

| Piece | Version |
| --- | --- |
| Android NDK | 25.2.9519653 |
| CMake | 3.31.1 (from the Android SDK) |
| Ninja | the one shipped with that CMake package |
| ABI | arm64-v8a (the app ships only this one) |
| Build type | Release, `ANDROID_NATIVE_API_LEVEL=19`, `ANDROID_STL=c++_static` |
| Runner | ubuntu-latest, GitHub Actions (`Zaman libretro Android`) |
| sha256 (stripped, 5,560,376 B) | 0cffdd6423580c9c4f162d9ecb7a823d355a63c50e12309f363cedd7b0a2586d |

## Steps

Locally:

    export ANDROID_NDK=/path/to/android-ndk-r25b
    export ANDROID_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake
    export NINJA_EXE=/path/to/ninja
    bash zaman/build-android.sh arm64-v8a

Or dispatch `Zaman libretro Android` (`.github/workflows/zaman-libretro.yaml`) on the branch you want;
it uploads all four ABIs as one artifact. Strip the `arm64-v8a` one with the NDK's `llvm-strip
--strip-all` to get the file the app expects at
`app/src/main/jniLibs/arm64-v8a/libplay_libretro_android.so`.

## Rules

- No core reaches users unless it was built from a commit in this repository with these versions.
- The app reads the counters by name; add counters, never rename them.
- No rendering change, no game-logic change in a counter build.
