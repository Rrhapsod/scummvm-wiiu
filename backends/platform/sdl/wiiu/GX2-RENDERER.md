# GX2 renderers for the Grim engine (Grim Fandango, Escape from Monkey Island) and the Tetraedge engine (Syberia, Syberia II)

Hardware renderers for the Wii U, based on version 1.0.1 of this port. With
TinyGL, these games render on the CPU and are mostly not playable. The GX2
renderers draw the same scenes on the GPU.

**The Tetraedge renderer needs Grim in the same build.** It uses the GX2 layer
in `engines/grim/gx2`, so it is only compiled if `ENABLE_GRIM` is set. A build
with Tetraedge but without Grim still works, but Syberia and Syberia II then
use TinyGL.

| Scene | TinyGL | GX2 |
|---|---|---|
| EMI (German), ship deck, first playable scene | 3 fps (flip 295 ms) | 60 fps, vsync-bound (draw 6.5 ms) |
| EMI Bink cutscenes | ~36 fps | ~60 fps |
| Grim Fandango (German CD), Manny's office | - | 60 fps, vsync-bound (draw 1.2 ms) |
| Grim Fandango SMUSH cutscenes | - | 60 fps |

Measured on a retail Wii U (Aroma). The picture was compared against TinyGL on
a capture card.

Tetraedge:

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
* In a build with software OpenGL (the 1.0.1 profile), these games still use
  GX2 unless `renderer=software` is set. `renderer=opengl` selects GX2 too,
  so Mesa's CPU rasterizer is never used for them.
* Options in the ini, for comparisons only:
  * `gx2_direct=false` presents through SDL instead of directly.
  * `gx2_tiling=false` keeps textures linear instead of tiling them.
  * `gx2_movie32=true` decodes Bink frames as RGBA32 instead of RGB565.
  * `gx2_zflip=true` reverses the row order of the depth test in Grim Fandango.

## How it works (Tetraedge: Syberia, Syberia II)

* `engines/tetraedge/te/*_gx2.{h,cpp}` and `game/characters_shadow_gx2.*`
  mirror the OpenGL classes (`TeRendererOpenGL`, `TeMeshOpenGL`,
  `Te3DTextureOpenGL`, `TeLightOpenGL`, `CharactersShadowOpenGL`). The
  factories pick them on the Wii U unless `renderer=software` is set.
* The engine uses fixed-function OpenGL 1.x. The renderer keeps that state on
  the CPU (matrices, eight lights, material, texture environment, alpha test,
  texgen) and hands it to one shader pair (`te/gx2/shader/te.vert`, `te.frag`)
  that does the GL lighting per vertex. It reuses the GX2 layer from the Grim
  renderer (`te/te_gx2.h`).
* The character shadow is drawn into a separate 720x720 target (the frame
  buffer is only 800x600) and projected with texgen, as with GL.
* Textures copied from the frame buffer have row 0 at the top; the shader
  flips them.
* Theora movies: the decoder hands over the Y, U and V planes
  (`TheoraDecoder::setRawYuv`), TeTheora uploads them to three R8 textures
  (two sets in turn), and the shader does the BT.601 conversion. On the CPU,
  the RGBA conversion alone cost 21 ms per 1024x576 frame. TeTiledSurface no
  longer allocates and clears a 2.3 MB image per movie frame for these
  movies (37 ms).
* `setRawYuv` also turns off Theora's post-processing (deblocking), which
  doubled the decode time (46 instead of 21 ms per 1024x576 frame). Movies that
  are converted to RGB on the CPU keep it, so other engines are not affected.
* Not ported: `copyCurrentRender` with an offset and partial texture updates
  (`Te3DTexture::update` with an offset). Both print a warning once.

## How it works (Grim)

* `engines/grim/gfx_gx2.{h,cpp}` is a line-by-line port of `GfxOpenGLS`, using
  the same shaders.
* `engines/grim/gx2/gx2_layer.{h,cpp}` is a thin GL-like layer over GX2:
  per-program uniforms, a blend/depth/stencil state machine, a per-frame
  vertex ring and deferred frees.
* The shaders are compiled with CafeGLSL (`gx2/build_shaders.sh`) and embedded in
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

## Dialog log (Grim Fandango)

Grim Fandango's scripts log every dialog line to `grimdialog.htm` in the save
folder. `appendto` reads and rewrites the whole file each time, and each open
took about 450 ms on the SD card, which froze the picture during speech. On the
Wii U the log is kept in memory (`engines/grim/lua/liolib.cpp`). It is read once
when the game starts and written back when a game is saved and on exit.
`readfrom` serves it from memory, so "Dialog log" in the in-game menu works.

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

## Building

The build is the same as for this port. `engines/grim/module.mk` adds the Grim
renderer whenever `WIIU` is set. The sources of the Tetraedge
renderer are empty unless `ENABLE_GRIM` is set as well (`te/te_gx2.h`).

The compiled shaders are part of the source. After changing a shader, run
`engines/grim/gx2/build_shaders.sh` or `engines/tetraedge/te/gx2/build_shaders.sh`
with [CafeGLSL](https://github.com/Exzap/CafeGLSL).
