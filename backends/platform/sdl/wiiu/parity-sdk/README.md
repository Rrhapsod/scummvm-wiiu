# SDK for Wii U 1.0.0 and 1.0.1

The isolated SDK starts with the 0.9.0 media profile. I kept its compiler,
WUT libraries, nine SDL input/lifecycle patches, FAT32 support and media
codecs. The linker script keeps split CRT startup and shutdown routines close
to their helpers once PowerPC text grows beyond a direct branch. SDL creates
an OSMesa compatibility context in memory and hands the image to the existing
Wii U renderer. The manifest in each profile records installed file hashes.

## Build the application with the installed profile

From the shared workspace in Bash, run

```bash
export WIIU_SDK_ROOT="$PWD/sdk/versions/r51-wut1.9.1-sdl2.32.7-parity-1.0.0"
source sdk/env.sh
bash sdk/doctor.sh
export PARITY_SDL_ROOT="$PWD/sdk/sources/scummvm-parity-1.0.0"
bash scummvm/work/scummvm/backends/platform/sdl/wiiu/build-1.0.1.sh
```

For 1.0.1 I reuse the 1.0.0 SDK profile. Keep the matching sdl-osmesa
source tree and sdl-osmesa-build CMake directory under PARITY_SDL_ROOT.
I apply sdl2-exit.patch to a temporary driver copy and link it into the
application. The installed SDK stays unchanged. The build applies -O2
to selected audio and game files, including Blade Runner obstacles.cpp.
Use a separate build directory for each profile and release.

JOBS selects make parallelism. WIIU_BUILD_DIR and WIIU_PACKAGE_DIR override
the build tree and release directory. To repeat verification and packaging
of an already configured tree, pass `--package-configured`.

## Reconstruct a profile

I kept the local component build logs in `work/logs/parity-1.0.0/`. The source
archives and the original individual build directories live in the shared
SDK's `sources/scummvm-parity-1.0.0/`. The portable recipe verifies the source
checksums, applies the patches and installs into a new profile. It needs the
0.9.0 media SDK, its nine-patch SDL source tree, a native build environment
(C/C++, CMake, autotools, patch, dpkg-deb, Python 3.12 with Mako), and the
pinned CA certificate bundle. The Debian s390x package supplies big-endian
voice data. The PowerPC synthesizer is compiled from the eSpeak source.

From the shared workspace, set the following paths and run the recipe

```bash
export WIIU_SDK_ROOT="$PWD/sdk/versions/r51-wut1.9.1-sdl2.32.7-media-20261122"
source sdk/env.sh
export PARITY_DEST="$PWD/sdk/versions/r51-wut1.9.1-sdl2.32.7-parity-rebuild"
export PARITY_WORK="$PWD/sdk/sources/parity-rebuild"
export PARITY_CACHE="$PWD/sdk/sources/scummvm-parity-1.0.0"
export PARITY_SDL_SOURCE="$PWD/sdk/sources/remote-stability-20261105/SDL"
export PARITY_CA_BUNDLE="$PWD/sdk/versions/r51-wut1.9.1-sdl2.32.7-parity-1.0.0/portlibs/wiiu/cacert.pem"
bash scummvm/work/scummvm/backends/platform/sdl/wiiu/parity-sdk/rebuild.sh
WIIU_SDK_ROOT="$PARITY_DEST" bash sdk/doctor.sh
```

The TLS backend requests entropy through IOS and propagates initialization
failure. The bundle comes from curl's Mozilla certificate extraction dated
December 3, 2026. Its SHA-256 is
`e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12`.
