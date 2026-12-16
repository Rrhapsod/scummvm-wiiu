#!/usr/bin/env bash
# Run with the 0.9.0 media SDK selected. Install solely in a new destination.
set -euo pipefail
: "${DEVKITPRO:?Activate the 0.9.0 media SDK first}"
: "${WIIU_SDK_HOME:?Activate sdk/env.sh}"
: "${PARITY_DEST:?Absolute path for the new SDK profile}"
: "${PARITY_WORK:?Absolute path for a new source/build directory}"
: "${PARITY_CACHE:?Absolute archive cache path}"
: "${PARITY_SDL_SOURCE:?SDL2 Wii U 2.32.7 source with the nine 0.9.0 patches}"
: "${PARITY_CA_BUNDLE:?Path to the pinned Mozilla CA bundle from curl}"
export PARITY_RECIPE
PARITY_RECIPE=$(cd "$(dirname "$0")" && pwd)
base=$(realpath "$DEVKITPRO")
[[ "$PARITY_DEST" = /* && "$PARITY_WORK" = /* && "$PARITY_CACHE" = /* ]]
[[ ! -e "$PARITY_DEST" && ! -e "$PARITY_WORK" ]]
[[ -f "$base/portlibs/ppc/lib/libfluidsynth.a" && -f "$PARITY_SDL_SOURCE/CMakeLists.txt" ]]
ca_hash=e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12
[[ "$(sha256sum < "$PARITY_CA_BUNDLE")" = "$ca_hash  -" ]]
python3 "$PARITY_RECIPE/prepare-sources.py" "$PARITY_CACHE" "$PARITY_WORK"
cp -a --reflink=auto "$base" "$PARITY_DEST"
export WIIU_SDK_ROOT="$PARITY_DEST"
source "$WIIU_SDK_HOME/env.sh"
source "$PARITY_RECIPE/cross-env.sh"
python3 - "$base" "$DEVKITPRO" <<'PY'
from pathlib import Path
import sys
base, dest = map(Path, sys.argv[1:])
for suffix in ("*.pc", "*.la"):
    for file in dest.rglob(suffix):
        text = file.read_text()
        if str(base) in text:
            file.write_text(text.replace(str(base), str(dest)))
PY
patch -d "$DEVKITPRO" -p1 < "$PARITY_RECIPE/../wut-large-text.patch"
cp -a "$PARITY_SDL_SOURCE" sdl-osmesa
patch -d sdl-osmesa -p1 < "$PARITY_RECIPE/sdl2-osmesa.patch"
patch -d mesa -p1 < "$PARITY_RECIPE/mesa-wiiu.patch"
patch -d espeak -p1 < "$PARITY_RECIPE/espeak-wiiu.patch"
for lib in giflib a52dec faad2 fribidi libmikmod libvpx; do
    bash "$PARITY_RECIPE/build-decoders.sh" "$lib"
done
for lib in sdlnet tls curl; do
    bash "$PARITY_RECIPE/build-network.sh" "$lib"
done
bash "$PARITY_RECIPE/build-osmesa.sh"
port="$DEVKITPRO/portlibs/wiiu"
ppc="$DEVKITPRO/portlibs/ppc"
cmake -S sdl-osmesa -B sdl-osmesa-build -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/WiiU.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$port" -DSDL_SHARED=OFF -DSDL_STATIC=ON \
    -DSDL_TEST=OFF -DCMAKE_C_FLAGS="-mcpu=750 -meabi -mhard-float -ffunction-sections -fdata-sections -DESPRESSO -D__WIIU__ -D__WUT__ -I$prefix/include"
cmake --build sdl-osmesa-build --target SDL2-static -j3
bash "$PARITY_RECIPE/install-extra.sh"
mkdir -p mpc-target "$ppc/include/mpc" "$ppc/licenses/libmpcdec"
for file in musepack/libmpcdec/*.c musepack/common/crc32.c; do
    $CC $CFLAGS -std=gnu99 -Imusepack/include -c "$file" -o "mpc-target/$(basename "${file%.c}").o"
done
$AR rcs "$ppc/lib/libmpcdec.a" mpc-target/*.o
cp musepack/include/mpc/*.h "$ppc/include/mpc/"
cp musepack/libmpcdec/{COPYING,AUTHORS} "$ppc/licenses/libmpcdec/"
cmake -S espeak -B espeak-target -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_C_COMPILER="$CC" \
    -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCMAKE_INSTALL_PREFIX=/vol/external01/scummvm/data -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DESPEAK_BUILD_MANPAGES=OFF \
    -DUSE_ASYNC=OFF -DUSE_LIBSONIC=OFF -DUSE_MBROLA=OFF -DUSE_LIBPCAUDIO=OFF -DUSE_SPEECHPLAYER=OFF
cmake --build espeak-target --target espeak-ng -j3
cp espeak-target/src/libespeak-ng/libespeak-ng.a espeak-target/src/ucd-tools/libucd.a "$port/lib/"
cp -R espeak/src/include/espeak-ng "$port/include/"
dpkg-deb -x "$PARITY_CACHE/espeak-ng-data_s390x.deb" espeak-big
mkdir -p "$port/share" "$port/licenses/espeak-ng" "$port/licenses/cacert"
cp -R espeak-big/usr/lib/*/espeak-ng-data "$port/share/"
cp espeak/COPYING* espeak-big/usr/share/doc/espeak-ng-data/copyright "$port/licenses/espeak-ng/"
install -m644 "$PARITY_CA_BUNDLE" "$port/cacert.pem"
sed -n '/^##/p' "$PARITY_CA_BUNDLE" > "$port/licenses/cacert/ORIGIN"
cp "$PARITY_RECIPE/../../../../../LICENSES/COPYING.MPL" "$port/licenses/cacert/MPL-2.0"
python3 "$PARITY_RECIPE/record-profile.py" "$base" "$DEVKITPRO" "$PARITY_CACHE"
