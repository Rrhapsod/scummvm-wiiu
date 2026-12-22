#!/usr/bin/env bash
# Linux x86-64, GCC, system libvorbisfile.so.3 and matching Xiph headers.
# Run from the checkout root. Supply the codec sources and one or more Ogg files.
set -euo pipefail
sources=$(realpath "${1:?Pass the codec source directory and Ogg files}")
shift
test "$#" -gt 0
test_dir=$(dirname "$(realpath "$0")")
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
printf '#define %s\n' SCUMM_LITTLE_ENDIAN USE_VORBIS WIIU WIIU_101 FORBIDDEN_SYMBOL_ALLOW_ALL > "$tmp/config.h"
{
	echo '#include "audio/audiostream.h"'
	echo 'namespace Audio {'
	sed -n '/^Timestamp convertTimeToStreamPos(/,/^}/p' audio/audiostream.cpp
	echo '}'
} > "$tmp/time.cpp"
g++ -O1 -std=c++17 -fno-omit-frame-pointer -ffunction-sections -fdata-sections \
	-Wl,--gc-sections -fsanitize=address,undefined -fno-sanitize=vptr \
	-DHAVE_CONFIG_H -I"$tmp" -I. -I"$sources/libvorbis-1.3.7/include" \
	-I"$sources/libogg-1.3.6/include" -I"$sources/libogg-1.3.6/build-wiiu/include" \
	"$test_dir/talkie.cpp" "$tmp/time.cpp" audio/decoders/vorbis.cpp audio/timestamp.cpp \
	common/stream.cpp common/str.cpp common/str-base.cpp common/memorypool.cpp common/mutex.cpp \
	-Wl,--wrap=ov_read -l:libvorbisfile.so.3 -o "$tmp/pcm"
"$tmp/pcm" "$@"
