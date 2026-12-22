#!/usr/bin/env bash
# Compare two Wii U Munt archives with the same user-provided ROMs under
# Linux/PowerPC. This checks PCM output, not real-time console performance.
set -euo pipefail
if [[ $# != 6 ]]; then
    echo "Usage: $0 PPC_LINUX PPC_LIBSTDCXX_DIR BEFORE.a AFTER.a CONTROL.ROM PCM.ROM" >&2
    exit 1
fi
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/../../../../../.." && pwd)
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
"$1/cc" -I"$src" -O2 -Wall -Wextra -Werror -c "$here/render.c" -o "$work/test.o"
i=0
for archive in "$3" "$4"; do
    # Only this Linux test mixes EABI objects and Linux libraries. Munt's
    # tested C calls use no long doubles or small struct returns (ABIs differ).
    "$1/cc" -Wl,--gc-sections,--no-warn-mismatch,-z,noexecstack "$work/test.o" \
        "$archive" "$2/libstdc++.so.6" -lm -o "$work/test"
    "$1/run" -E LD_LIBRARY_PATH="$2" "$work/test" "$5" "$6" "$work/$i.pcm"
    i=$((i + 1))
done
cmp "$work/0.pcm" "$work/1.pcm"
echo "PASS: identical stereo PCM across 256 blocks of 256 frames"
