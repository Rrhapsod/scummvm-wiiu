#!/usr/bin/env bash
# Build the Wii U release using the upstream stable engine selection.
set -euo pipefail
: "${DEVKITPRO:?Activate the Wii U parity SDK profile first}"
export PARITY_SDL_ROOT=${PARITY_SDL_ROOT:-${SDK_SOURCES:?Set SDK_SOURCES or PARITY_SDL_ROOT}/scummvm-parity-1.0.0}
platform=$(cd -- "$(dirname -- "$0")" && pwd)
src=$(cd "$platform/../../../.." && pwd)
build=${WIIU_BUILD_DIR:-$src/../build-scummvm-wiiu-1.0.1}
prefix=$DEVKITPRO/portlibs/ppc
mkdir -p "$build"
build=$(cd "$build" && pwd)
cd "$build"
export WIIU_PARITY_SDK=yes
test -f "$PARITY_SDL_ROOT/sdl-osmesa-build/CMakeFiles/SDL2-static.dir/flags.make" || {
    echo "Set PARITY_SDL_ROOT to the matching SDL source and CMake build directory" >&2
    exit 1
}
export CXXFLAGS="${CXXFLAGS:-} -Os -DWIIU_101"
if [[ ${1:-} == --package-configured ]]; then
    shift
    [[ $# == 0 && -f config.mk ]] || { echo 'Expected a configured Wii U build' >&2; exit 1; }
else
    "$src/configure" --host=wiiu --disable-debug --disable-optimizations \
        --enable-engine=monkey4 --enable-tinygl --opengl-mode=gl --enable-tts \
        --with-libcurl-prefix="$DEVKITPRO/portlibs/wiiu" --with-mpcdec-prefix="$prefix" \
        --enable-scummvmdlc --enable-vkeybd --enable-mt32emu \
        --with-mad-prefix="$prefix" --with-jpeg-prefix="$prefix" --enable-ogg \
        --enable-vorbis --disable-tremor --with-ogg-prefix="$prefix" --with-vorbis-prefix="$prefix" \
        --with-mikmod-prefix="$prefix" --with-a52-prefix="$prefix" \
        --with-fribidi-prefix="$prefix" --with-faad-prefix="$prefix" \
        --with-vpx-prefix="$prefix" --with-gif-prefix="$prefix" "$@"
fi
grep -q '^CXXFLAGS .* -DWIIU_101' config.mk || { echo 'Reconfigure for 1.0.1 first' >&2; exit 1; }
python3 "$platform/prepare-mm-data.py" "$build/engine-data/mm.dat"
make -j"${JOBS:-4}" wiiu_parity_stage WIIU_RELEASE_NOTES="$platform/RELEASE-1.0.1.md" VER_REV=-wiiu-1.0.1
python3 "$platform/tests/loader/run.py" scummvm.rpx.raw scummvm.rpx
stage="$build/wiiu_release/scummvm"
wiiu_portlibs="$DEVKITPRO/portlibs/wiiu"
cp -R "$wiiu_portlibs/share/espeak-ng-data" "$stage/data/"
cp -R "$wiiu_portlibs/licenses/." "$stage/doc/LICENSES/media/"
cp "$wiiu_portlibs/cacert.pem" "$src/dists/pred.dic" "$stage/data/"
cp engine-data/mm.dat "$stage/data/"
cp "$src/dists/soundfonts/COPYRIGHT.Roland_SC-55" "$stage/doc/LICENSES/"
cp -R "$platform/parity-sdk" "$stage/doc/backends/platform/sdl/wiiu/"
cp "$platform"/{build-1.0.1.sh,package-parity.py,wiiu-1.0.1.mk,build-exit-video.py,sdl2-exit.patch,wut-large-text.patch,TEST-1.0.1.md,RELEASE-1.0.1.md,meta-rpx-1.0.1.xml} "$stage/doc/backends/platform/sdl/wiiu/"
python3 "$platform/package-parity.py" --version 1.0.1 "$build" "${WIIU_PACKAGE_DIR:-$src/../releases/1.0.1}"
