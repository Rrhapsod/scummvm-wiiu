# GX2 renderers for the Grim engine (Grim Fandango, Escape from Monkey Island) and the Tetraedge engine (Syberia, Syberia II)

A hardware renderer for the GrimE engine on the Wii U. It is written by
retro-modern.net (11./12.12.2026) and is based on this port (0.9.0). With
TinyGL, both games render on the CPU and EMI is not playable. The GX2 renderer
draws the same scenes on the GPU.

| Scene | TinyGL | GX2 |
|---|---|---|
| EMI (German), ship deck, first playable scene | 3 fps (flip 295 ms) | 60 fps, vsync-bound (draw 6.5 ms) |
| EMI Bink cutscenes | ~36 fps | ~60 fps |
| Grim Fandango (German CD), Manny's office | - | 60 fps, vsync-bound (draw 1.2 ms) |
| Grim Fandango SMUSH cutscenes | - | 60 fps, no stalls (see "SD card") |

Measured on a retail Wii U (Aroma). The picture was compared against TinyGL on
a capture card.

The Tetraedge engine has a GX2 renderer too (12.12.2026):

| Scene | TinyGL | GX2 |
|---|---|---|
| Syberia (Mac, German), main menu with its 1024x576 Theora background | 0.1-1 fps | 18 fps |
| Syberia intro cutscene (800x432, 30 fps Theora) | - | 27 fps, movie in real time |
| Syberia, inn lobby (first scene) | - | 33 fps |
| Syberia II main menu | - | ~50 fps |
| Syberia II intro cutscene (800x432, 25 fps) | - | 25 fps, movie in real time |
| Syberia II, train carriage (first scene) | - | 39 fps |

The engine itself waits 10 ms per frame (`TetraedgeEngine::run`), so its
frame rates stay below 60 fps even when nothing else is busy.

## Scope

* Grim Fandango and EMI use GX2: meshes, z-buffer bitmaps (cached, uploaded
  only when they change), iris, dimming, TTF text.
* Grim Fandango Remastered runs, but ScummVM's support for it is incomplete
  upstream (hotspots, overlays, `GetTextObjectDimensions` and the button hints
  are stubs; the hints overlap with the OpenGL renderer on a PC as well). The
  original CD version is the one to play. Its 1080p Theora movies are too
  slow for the Wii U CPU; 640x360 re-encodes play at ~55 fps.
* `renderer=software` in the game's config selects TinyGL as before.
* Options in the ini, for comparisons only:
  * `gx2_direkt=false` presents through SDL instead of directly.
  * `gx2_kacheln=false` keeps textures linear instead of tiling them.
  * `gx2_film32=true` decodes Bink frames as RGBA32 instead of RGB565.

## How it works (Tetraedge: Syberia, Syberia II)

* `engines/tetraedge/te/*_gx2.{h,cpp}` and `game/characters_shadow_gx2.*`
  mirror the OpenGL classes (`TeRendererOpenGL`, `TeMeshOpenGL`,
  `Te3DTextureOpenGL`, `TeLightOpenGL`, `CharactersShadowOpenGL`). The
  factories pick them on the Wii U unless `renderer=software` is set.
* The engine uses fixed-function OpenGL 1.x. The renderer keeps that state on
  the CPU (matrices, eight lights, material, texture environment, alpha test,
  texgen) and hands it to one shader pair (`te/gx2/shader/te.vert`, `te.frag`)
  that does the GL lighting per vertex. It reuses the GX2 layer from the Grim
  renderer, so it needs `ENABLE_GRIM` (`te/te_gx2.h`).
* The character shadow is drawn into a separate 720x720 target (the frame
  buffer is only 800x600) and projected with texgen, as with GL.
* Textures copied from the frame buffer have row 0 at the top; the shader
  flips them.
* Theora movies: the decoder hands over the Y, U and V planes
  (`TheoraDecoder::setRohYuv`), TeTheora uploads them to three R8 textures
  (two sets in turn), and the shader does the BT.601 conversion. On the CPU,
  the RGBA conversion alone cost 21 ms per 1024x576 frame. TeTiledSurface no
  longer allocates and clears a 2.3 MB image per movie frame for these
  movies (37 ms).
* On the Wii U, Theora's post-processing (deblocking) is off for all engines:
  it doubled the decode time (46 instead of 21 ms per 1024x576 frame).
* Not ported: `copyCurrentRender` with an offset and partial texture updates
  (`Te3DTexture::update` with an offset). Both print a warning once.

## How it works (Grim)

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
* While the Wii U software keyboard is open (GamePad minus, "Display
  keyboard"), frames go through SDL: SDL draws the keyboard only in its own
  RenderPresent. With the direct present it stayed invisible but took all
  input, and the game seemed frozen.
* Bink frames are RGB565 (the screen format), uploaded as `UNORM_R5_G6_B5`. The
  GPU expects the 16-bit values byte-swapped, and red then sits in the low
  bits, so the compMap is B,G,R,A.

## SD card (all engines)

Measured in the Grim Fandango intro on a retail Wii U:

* Reads from the SD card stall for 150-450 ms every few hundred KB, even when
  reading sequentially. `backends/fs/posix/wiiu-vorlauf.cpp` wraps streams of
  files over 8 MB: once 128 KB have been read sequentially, a thread reads up
  to 4 MB ahead. Small reads (models, textures) stay direct. Read streams on
  the drives node also get a 64 KB stdio buffer instead of newlib's 1 KB.
* Grim Fandango's scripts log every dialog line to `grimdialog.htm` in the
  save folder; `appendto` reads and rewrites the whole file each time. On the
  SD card each open took ~450 ms and froze the picture during speech. On the
  Wii U the log lives in memory (`engines/grim/lua/liolib.cpp`): it is read
  from the card once when the game starts, written back when a game is saved
  and on exit, and `readfrom` serves it from memory, so "Dialog log" in the
  in-game menu works.

## Controls (Grim Fandango and EMI)

* The left stick walks, like the D-pad.
* The in-game menu (F1) is on the GamePad's **L** in Grim Fandango.
  `JOY_GUIDE` would be HOME, which belongs to the system.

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
  lines; for the Tetraedge engine `TEGX2` lines (fps, draw and present time).

## Building

The build is the same as for this port; the renderers are compiled whenever
`WIIU` is set (`engines/grim/module.mk`, `engines/tetraedge/module.mk`). The
Tetraedge shaders are compiled with `engines/tetraedge/te/gx2/shader_bauen.sh`
(CafeGLSL) and embedded in `gx2_te_shader.h`. The side-by-side release
(`ScummVM-GX2.wuhb`) uses its own `scummvm-gx2.ini` and `scummvm-gx2.log`, so
it can be installed next to the regular ScummVM. Save games are shared.

Identifiers and comments in the new files are German, following the author's
house style. This can be changed if upstream wants it.
