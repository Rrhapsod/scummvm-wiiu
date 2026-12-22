#!/usr/bin/env python3
"""Build one private Wii U SDL2 driver from the matching parity sources."""
from pathlib import Path
import hashlib
import os
import shlex
import subprocess
import sys
import tempfile

recipe = Path(__file__).resolve().parent
root = Path(os.environ['PARITY_SDL_ROOT']).resolve()
source = root / 'sdl-osmesa/src/video/wiiu/SDL_wiiuvideo.c'
flags = root / 'sdl-osmesa-build/CMakeFiles/SDL2-static.dir/flags.make'
if hashlib.sha256(source.read_bytes()).hexdigest() != '8724332ef48f01e39b72d01915ed824ee9d26d8822ccf7209b760b5e30ba254b':
    sys.exit('Expected the 1.0.0 parity SDL2 2.32.7 Wii U video driver')
options = {}
for line in flags.read_text().splitlines():
    key, _, value = line.partition(' = ')
    if key in ('C_DEFINES', 'C_INCLUDES', 'C_FLAGS'):
        options[key] = shlex.split(value)
output = Path(sys.argv[1])
output.parent.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory() as tmp:
    driver = Path(tmp) / source.name
    subprocess.run(['patch', '--fuzz=0', '-o', driver, source, recipe/'sdl2-exit.patch'], check=True)
    subprocess.run(['powerpc-eabi-gcc', *options['C_DEFINES'], *options['C_INCLUDES'],
                    *options['C_FLAGS'], '-iquote', source.parent, '-DSCUMMVM_WIIU_EXIT_TRACE',
                    '-c', driver, '-o', output], check=True)
