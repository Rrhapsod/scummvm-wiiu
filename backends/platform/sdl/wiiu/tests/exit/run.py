#!/usr/bin/env python3
"""Exercise the patched SDL menu request against a deterministic ProcUI mock."""
import os
from pathlib import Path
import subprocess
import tempfile

video = Path(os.environ['PARITY_SDL_ROOT'])/'sdl-osmesa/src/video/wiiu/SDL_wiiuvideo.c'
patch = Path(__file__).resolve().parents[2]/'sdl2-exit.patch'
with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp)
    subprocess.run(['patch', '--fuzz=0', '-o', out/'video.c', video, patch], check=True)
    text = (out/'video.c').read_text()
    start = text.index('static void WIIU_RequestMenu(')
    end = text.index('static void WIIU_VideoQuit(', start)
    (out/'request.h').write_text(text[start:end])
    subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I', out,
                    Path(__file__).with_name('test.c'), '-o', out/'test'], check=True)
    subprocess.run([out/'test'], check=True, timeout=5)
    # Reproduce the WUT CRT's weak reference in a separate translation unit.
    main = (patch.parent/'wiiu-main.cpp').read_text()
    start = main.index('extern "C" void __real___fini_wut_socket')
    end = main.index('static void traceExitHandlers()', start)
    (out/'socket.h').write_text(main[start:end])
    (out/'runtime.cpp').write_text('''
extern int calls;
extern "C" void __attribute__((weak)) __fini_wut_socket() { ++calls; }
''')
    subprocess.run(['g++', '-std=c++11', '-Wall', '-Wextra', '-Werror', '-I', out,
                    Path(__file__).with_name('socket.cpp'), out/'runtime.cpp',
                    '-Wl,--wrap=__fini_wut_socket', '-o', out/'socket'], check=True)
    for mode in ('foreground', 'background', 'inactive', 'shutdown'):
        subprocess.run([out/'socket', mode], check=True, timeout=5)
print('PASS: socket shutdown once, early close only on foreground Quit, CRT fallback on other exits')
print('PASS: foreground timeout across tick wrap, normal Quit, pending release, HOME, external/stopped ProcUI')
