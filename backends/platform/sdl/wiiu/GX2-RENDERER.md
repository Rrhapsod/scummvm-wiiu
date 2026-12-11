# GX2 renderer for the Grim engine (Escape from Monkey Island)

A hardware renderer for the GrimE engine on the Wii U. It is written by
retro-modern.net (11.12.2026) and is based on this port (0.9.0). With TinyGL,
EMI renders on the CPU and is not playable. The GX2 renderer draws the same
scenes on the GPU.

| Scene (EMI, German) | TinyGL | GX2 |
|---|---|---|
| Ship deck, first playable scene | 3 fps (flip 295 ms) | 60 fps, vsync-bound (draw 6.5 ms) |
| Bink cutscenes | ~36 fps | ~60 fps |

Measured on a retail Wii U (Aroma). The picture was compared against TinyGL on
a capture card.

## Scope

* Only `GType_MONKEY4` uses GX2. Grim Fandango stays on TinyGL, because the
  Grim-only paths (meshes, z-buffer bitmaps, iris) are empty stubs.
* `renderer=software` in the game's config selects TinyGL as before.
* Options in the ini, for comparisons only:
  * `gx2_direkt=false` presents through SDL instead of directly.
  * `gx2_kacheln=false` keeps textures linear instead of tiling them.
  * `gx2_film32=true` decodes Bink frames as RGBA32 instead of RGB565.

## How it works

* `engines/grim/gfx_gx2.{h,cpp}` is a line-by-line port of `GfxOpenGLS`, using
  the same shaders.
* `engines/grim/gx2/gx2_schicht.{h,cpp}` is a thin GL-like layer over GX2:
  per-program uniforms, a blend/depth/stencil state machine, a per-frame
  vertex ring and deferred frees.
* The shaders are compiled with CafeGLSL (`gx2/shader_bauen.sh`) and embedded in
  `gx2/gx2_shader.h`. A normal ScummVM build does not need CafeGLSL.
* The renderer has its own `GX2ContextState` and buffers in MEM2. SDL restores
  its own context before it draws.
* The frame never leaves the GPU. `GX2CopyColorBufferToScanBuffer` (TV and
  DRC) is followed by `GX2SwapScanBuffers`, the same as SDL's RenderPresent.
  Going through `lockScreen` and SDL cost 34 ms per frame: an RGBA->565
  conversion and three 600 KB CPU copies.
* Before the ScummVM menu opens (`pauseEngineIntern`), the current frame goes
  once through SDL, so the overlay has a valid background.
* Bink frames are RGB565 (the screen format), uploaded as `UNORM_R5_G6_B5`. The
  GPU expects the 16-bit values byte-swapped, and red then sits in the low
  bits, so the compMap is B,G,R,A.

## Background safety (all engines)

`ModularGraphicsBackend::updateScreen` does nothing between SDL's
`SDL_APP_WILLENTERBACKGROUND` and `SDL_APP_DIDENTERFOREGROUND`. Before this
change, a title switch while ScummVM was drawing crashed the console. This
happened with a wiiload or a `cos launch` from the HOME menu: SDL reached
`SDL_UpdateTexture -> GX2Invalidate` without the foreground, and the result was
"COS encountered unrecoverable error". The GX2 renderer also issues no GX2
commands while in the background.

## Measurement helpers (inactive by default)

* `sd:/scummvm/gx2-start.txt` holds start arguments (for example
  `monkey4-win-de`). It is used once and then deleted.
* `sd:/scummvm/gx2-fern` enables a UDP remote on port 4322: `maus fx fy`,
  `klick`, `rechts`, `taste NAME`, `ping`, `ende`. Every command is
  acknowledged with `ok ...`.
* The system log shows `GX2MESS` lines (fps, draw/flip/lua time) and `GX2BILD`
  lines.

## Building

The build is the same as for this port; the renderer is compiled whenever
`WIIU` is set (`engines/grim/module.mk`). The side-by-side release
(`ScummVM-GX2.wuhb`) uses its own `scummvm-gx2.ini` and `scummvm-gx2.log`, so
it can be installed next to the regular ScummVM. Save games are shared.

Identifiers and comments in the new files are German, following the author's
house style. This can be changed if upstream wants it.
