#!/usr/bin/env bash
set -eu
source "$(dirname "$0")/cross-env.sh"
base=$PARITY_RECIPE
mkdir -p "$prefix"/{lib,include/SDL2,licenses}
case "$1" in
sdlnet)
 cd SDL2_net-2.2.0
 if ! grep -q 'ACConnectAsync' SDLnet.c; then patch -p1 < "$base/SDL2_net-2.2.0.patch"; fi
 for file in SDLnet SDLnetTCP SDLnetUDP SDLnetselect; do
    $CC $CFLAGS -D__WIIU__ -I"$DEVKITPRO/portlibs/wiiu/include/SDL2" -c "$file.c" -o "$file.wiiu.o"
 done
 $AR rcs "$prefix/lib/libSDL2_net.a" *.wiiu.o
 install -m644 SDL_net.h "$prefix/include/SDL2/"
 install -Dm644 LICENSE.txt "$prefix/licenses/SDL2_net/LICENSE.txt"
 ;;
tls)
 cd tls
 python3 scripts/config.py set MBEDTLS_ENTROPY_HARDWARE_ALT
 python3 scripts/config.py set MBEDTLS_NO_PLATFORM_ENTROPY
 python3 scripts/config.py set MBEDTLS_PLATFORM_MS_TIME_ALT
 for flag in MBEDTLS_TIMING_C MBEDTLS_NET_C MBEDTLS_SSL_DTLS_HELLO_VERIFY MBEDTLS_SSL_DTLS_COOKIES MBEDTLS_SSL_PROTO_DTLS MBEDTLS_SSL_DTLS_ANTI_REPLAY MBEDTLS_SSL_DTLS_BADMAC_LIMIT MBEDTLS_SSL_DTLS_CONNECTION_ID MBEDTLS_SSL_DTLS_CLIENT_PORT_REUSE MBEDTLS_SSL_DTLS_CONNECTION_ID_COMPAT; do
  python3 scripts/config.py unset "$flag"
 done
 cmake -S . -B build-wiiu -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_C_COMPILER="$CC" -DCMAKE_CXX_COMPILER="$CXX" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DENABLE_TESTING=OFF -DENABLE_PROGRAMS=OFF -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_INSTALL_PREFIX="$prefix"
 cmake --build build-wiiu -j3
 cmake --install build-wiiu
 $CC $CFLAGS -Iinclude -c "$base/wiiu-entropy.c" -o build-wiiu/wiiu-entropy.o
 $AR rcs "$prefix/lib/libmbedcrypto.a" build-wiiu/wiiu-entropy.o
 install -Dm644 LICENSE "$prefix/licenses/mbedtls/LICENSE"
 ;;
curl)
 cd curl
 export ac_cv_func_accept4=no ac_cv_func_memset_explicit=no curl_disallow_sigaction=yes curl_disallow_basename=yes
 export CPPFLAGS="-I$prefix/include -I$DEVKITPRO/portlibs/ppc/include -I$WUT_ROOT/include"
 export LDFLAGS="$LDFLAGS -L$prefix/lib -L$DEVKITPRO/portlibs/ppc/lib"
 ./configure --prefix="$prefix" --host=powerpc-eabi --enable-static --disable-shared --disable-ipv6 --disable-unix-sockets --disable-threaded-resolver --disable-manual --disable-socketpair --disable-ldap --disable-ldaps --disable-rtsp --disable-telnet --disable-ftp --disable-tftp --disable-pop3 --disable-imap --disable-smtp --disable-gopher --disable-smb --disable-mqtt --disable-dict --without-libpsl --disable-cookies --disable-netrc --without-brotli --without-zstd --without-libidn2 --without-libssh2 --with-mbedtls="$prefix" --with-ca-bundle=/vol/external01/scummvm/data/cacert.pem --without-ca-path
 make -C lib -j3
 make -C lib install
 make -C include install
 make install-binSCRIPTS install-pkgconfigDATA
 install -Dm644 COPYING "$prefix/licenses/curl/COPYING"
 ;;
esac
