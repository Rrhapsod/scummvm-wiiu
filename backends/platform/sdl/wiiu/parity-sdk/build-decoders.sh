#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/cross-env.sh"
prefix="$DEVKITPRO/portlibs/ppc"
export CC=powerpc-eabi-gcc AR=powerpc-eabi-ar RANLIB=powerpc-eabi-ranlib CXX=powerpc-eabi-g++
export CFLAGS="-Os -mcpu=750 -meabi -mhard-float -ffunction-sections -fdata-sections -I$WUT_ROOT/include"
export CXXFLAGS="$CFLAGS" LDFLAGS="-mcpu=750 -specs=$WUT_ROOT/share/wut.specs -L$WUT_ROOT/lib"
lib=$1
cd "$lib"
case "$lib" in
giflib)
 make -j3 CC="$CC" AR="$AR" CFLAGS="$CFLAGS -std=gnu99" libgif.a
 install -m644 libgif.a "$prefix/lib/"; install -m644 gif_lib.h "$prefix/include/"
 ;;
faad2)
 cmake -S . -B build-wiiu -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_C_COMPILER="$CC" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_BUILD_TYPE=MinSizeRel -DFAAD_BUILD_CLI=OFF -DBUILD_SHARED_LIBS=OFF
 cmake --build build-wiiu --target faad -j3
 install -m644 build-wiiu/libfaad.a "$prefix/lib/"
 install -m644 include/neaacdec.h "$prefix/include/"
 ;;
a52dec)
 ./configure --host=powerpc-eabi --prefix="$prefix" --disable-shared --disable-oss
 make -C liba52 -j2
 make -C liba52 install
 make -C include install
 ;;
fribidi)
 ./configure --host=powerpc-eabi --prefix="$prefix" --disable-shared
 make -C lib -j3
 make -C lib install
 make install-pkgconfigDATA
 ;;
libmikmod)
 ./configure --host=powerpc-eabi --prefix="$prefix" --disable-shared --disable-threads --disable-simd --disable-alsa --disable-oss --disable-pulseaudio --disable-esd --disable-openal
 make -j3 libmikmod.la
 make install-libLTLIBRARIES install-binSCRIPTS install-pkgconfigDATA
 make -C include install
 ;;
libvpx)
 CROSS=powerpc-eabi- LD="$CC" ./configure --target=generic-gnu --disable-pic --prefix="$prefix" --disable-multithread --disable-examples --disable-tools --disable-unit-tests --disable-docs --disable-vp8-encoder --disable-vp9-encoder --disable-webm-io --disable-libyuv
 make -j3
 make install
 ;;
esac
mkdir -p "$prefix/licenses/$lib"
for license in COPYING COPYING.LESSER COPYING.LIB LICENSE PATENTS; do
 if test -f "$license"; then cp "$license" "$prefix/licenses/$lib/"; fi
done
