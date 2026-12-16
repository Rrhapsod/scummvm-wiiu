#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/cross-env.sh"
export CPPFLAGS="-D_GNU_SOURCE -D__WIIU__"
cd mesa
export PATH="$WIIU_SDK_HOME/tools/cafeglsl/venv/bin:$PATH"
./configure --host=powerpc-eabi --prefix="$prefix" --disable-shared --enable-static --enable-osmesa --disable-glx --disable-egl --disable-gbm --disable-dri --disable-dri3 --disable-xvmc --disable-vdpau --disable-gles1 --disable-gles2 --disable-asm --disable-shared-glapi --disable-glx-tls --disable-gallium-llvm --with-gallium-drivers= --with-dri-drivers=
options=(noinst_PROGRAMS= "CPPFLAGS=$CPPFLAGS -UHAVE_DLOPEN" "CFLAGS=$CFLAGS -std=gnu99 -fno-strict-aliasing -Wno-error=incompatible-pointer-types")
make -j3 "${options[@]}"
make "${options[@]}" install
