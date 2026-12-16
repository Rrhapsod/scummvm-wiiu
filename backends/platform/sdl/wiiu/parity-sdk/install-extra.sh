#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/cross-env.sh"
port="$DEVKITPRO/portlibs/wiiu"
for lib in SDL2_net curl mbedtls mbedx509 mbedcrypto everest p256m OSMesa; do
    install -m644 "$prefix/lib/lib$lib.a" "$port/lib/"
done
install -m644 sdl-osmesa-build/libSDL2.a "$port/lib/"
cp -a "$prefix/include/." "$port/include/"
install -m755 "$prefix/bin/curl-config" "$port/bin/"
sed -i "s|$prefix|$port|g" "$port/bin/curl-config"
for file in "$prefix"/lib/pkgconfig/*.pc; do
    sed "s|$prefix|$port|g" "$file" > "$port/lib/pkgconfig/$(basename "$file")"
done
# ScummVM may query either helper when linking static SDL.
for file in "$port/bin/sdl2-config" "$port/lib/pkgconfig/sdl2.pc"; do
    sed -i -E 's/(-lSDL2)( +-lm)/\1 -lOSMesa -lstdc++\2/g; s/(libSDL2\.a)( +-lm)/\1 -lOSMesa -lstdc++\2/g' "$file"
done
cat > "$port/lib/pkgconfig/SDL2_net.pc" <<PC
prefix=$port
Name: SDL2_net
Description: SDL2 network extension for Wii U
Version: 2.2.0
Requires: sdl2
Libs: -L\${prefix}/lib -lSDL2_net
Cflags: -I\${prefix}/include/SDL2
PC
mkdir -p "$port/licenses/mesa"
cp -a "$prefix/licenses/." "$port/licenses/"
cp mesa/docs/license.html "$port/licenses/mesa/"
