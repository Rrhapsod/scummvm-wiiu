# Wii U 1.0.1 regression tests

## MT-32 playback, December 21, 2026

I build the release with `build-1.0.1.sh`. I restored `-O2` for the
MT-32 driver and all 28 Munt objects. The December 20 test recipe
below reproduces the earlier build without this change.

1. Use your own matching MT32_CONTROL.ROM and MT32_PCM.ROM. In Game
   Options, override the audio settings and select the MT-32 emulator.
2. Compare the same part of the Fate of Atlantis intro on both builds.
   Check for gaps or crackle. Repeat with Monkey Island Ultimate Talkie
   using a copy with speech and no external music tracks. Check both
   the game folder and Extra Path. Keep the same storage and settings.
3. Repeat with AdLib as a control. For Talkie, test the recorded music
   separately. Report the build, device, game edition and scene.

I tested the two Wii U Munt archives on Linux/PowerPC under QEMU with
the following command from the checkout. PPC_LINUX provides the cc and
run wrappers. PPC_CXX_LIB is the directory holding the matching Linux
PowerPC libstdc++.so.6. This test uses only the Munt C interface and
compares 65,536 stereo frames. It does not measure Wii U frame times.

```sh
bash backends/platform/sdl/wiiu/tests/mt32/compare.sh \
  "$PPC_LINUX" "$PPC_CXX_LIB" \
  "$BEFORE/audio/softsynth/mt32/libmt32.a" \
  "$AFTER/audio/softsynth/mt32/libmt32.a" \
  "$CONTROL_ROM" "$PCM_ROM"
```

## Earlier Talkie and Neverhood candidate, December 20, 2026

I built this test for a complete 1.0.0 Aroma installation with the Classic
theme update from December 17. Back up the previous WUHB and saves.
Replace only `wiiu/apps/ScummVM.wuhb`. To roll back, restore the previous
WUHB. I kept the December 18 launcher exit path and changed how The
Neverhood releases its files before USB teardown.

## What to check

1. Open Global Options with Classic and Classic (built-in). Check the
   Paths tab, apply the theme and reopen options. I reproduced a missing
   DLCPathClearButton in both original layouts. I added the path row and
   the two download dialogs at both resolutions. The tests ran with
   text-to-speech disabled and no voice data.
2. Launch the full English Windows edition of The Neverhood from the
   same FAT USB drive. Press **+ → Quit** and check that the Wii U Menu
   responds to input. Save the log before reopening ScummVM. Look for
   `Wii U Neverhood: released 7 BLB and 0 NHC archives` before
   `engineDone` and USB teardown. The counts vary with the edition and
   optional data. Separately check Return to Launcher, then Quit, and
   a fresh launcher Quit without starting a game.
3. In Monkey Island 1 Ultimate Talkie, compare the same dialogue and
   room transitions with and without the separate Ogg tracks. I reuse
   the speech file when a clip fits in memory. I buffer compressed clips
   up to 512 KiB and a compressed Ogg track up to 4 MiB. Larger files
   retain streaming playback. Check the `Wii U music` and `Wii U Talkie`
   lines after Quit. The latter records buffered clips and file reuse.
   To check Add Game, use a separate directory containing monkey.000,
   monkey.001, monkey.sog and track1.ogg through track29.ogg. The log
   should show `standalone Monkey Island Talkie`. Extra games, unrelated
   files or subdirectories keep normal detection enabled. Existing
   targets can play without being added again.
4. For Blade Runner, try a new game and a copy of the affected save.
   Record the edition, scene, language, restored content setting and
   whether McCoy can walk or run. I have not changed the save format.

Set `debuglevel=0` in the existing `[scummvm]` section while testing.
Copy `SD:/scummvm/scummvm.log` before the next launch and restore your
previous setting. Look for Wii U detection, Vorbis, McCoy and shutdown
messages. The test logs detections taking at least 50 ms and Vorbis
initialization taking at least 20 ms. A closed log alone cannot establish
a successful return to the console menu.

## Rebuild the December 20 candidate

Use a 1.0.0 parity SDK configuration with its matching data. From a
configured out-of-tree build, point SRC at the checkout and run

```sh
export PARITY_SDL_ROOT="$SDK_SOURCES/scummvm-parity-1.0.0"
python3 "$SRC/backends/platform/sdl/wiiu/tests/exit/run.py"
make -f Makefile -f "$SRC/backends/platform/sdl/wiiu/regression-test.mk" \
  VER_REV=-wiiu-1.0.1-talkie-20261220 ScummVM.wuhb
python3 "$SRC/backends/platform/sdl/wiiu/tests/loader/run.py" scummvm.rpx.raw scummvm.rpx
python3 "$SRC/backends/platform/sdl/wiiu/tests/themes/run.py"
```

Set SDK_SOURCES to the SDK sources directory first. I reuse the matching
`sdl-osmesa` sources and `sdl-osmesa-build` CMake flags from the parity
SDK. The test makefile links one patched SDL video object from a temporary
source copy. The makefile also wraps the parity CRT's socket finalizer to
prevent a second close. The normal WUT SD and heap finalizer runs on
exit. The installed SDK and original source remain unchanged.

Use a dedicated test tree or restore its objects before building other
versions. The extra makefile switches selected audio, SCUMM, Blade Runner
and math objects to the 0.9.0 optimization level (-O2) for comparison.
All 113 runtime engines remain linked. I have not established the cause
of the reported audio stutter.

## Blade Runner follow-up, December 21

I reproduced walking in place on the 1.0.0 release in Cemu 2.6 using
English Windows files with restored content. I tested a new game and
copies of the two reported saves. The December 20 test WUHB moved in
all three cases. In a separate comparison I changed only
`engines/bladerunner/obstacles.o` from `-Os` to `-O2` in the 1.0.0
archives. This restored movement outside Runciter’s without debug code.
I retained that optimization setting in the 1.0.1 release build.

To check on hardware, wait for McCoy to finish walking away from the
spinner in RC01. Click the open pavement to his left. Check that he
changes position and stops near the cursor. In CT01, click a distant
point on the street twice and check that he runs to it. In the test
build with debuglevel=0, compare successive `Wii U McCoy: pos` lines.
For a long path I expect position changes, a walk step of 3 and a run
step near 9.3821. I still need the Spanish edition on a physical Wii U.

## Archive lifetime regression check

I use the English Windows demo in Cemu on Linux with a separate emulated
SD. I inspect the running emulator's file descriptors with the global
menu open, then again after selecting Quit while the log shows
`SYSLaunchMenu returned` and before the foreground timeout. With PID set
to Cemu's process ID I use

```sh
ls -l "/proc/$PID/fd" | grep -Ei '\.(blb|nhc)$'
```

Both A.BLB and NEVDEMO.BLB should be open during play. Neither should
remain open during the wait or after a separate Return to Launcher test.
I check the process is still alive for each sample. Cemu's foreground
timeout differs from the ProcUI EXITING response recorded on the console.
Only a hardware test can confirm that the Wii U Menu responds again.

## Reproducing the audio comparison

I run the Linux x86-64 test below from the checkout with the matching
Xiph headers, the generated libogg config_types.h and the system
libvorbisfile.so.3. Substitute paths to valid Vorbis inputs. I compare
every decoded sample, end-of-stream and seek behavior, including the
141-second music cue on tracks long enough to contain it. The number
of decoder calls per 256 samples measures work distribution. It does
not measure frame timing on a console.

```sh
bash backends/platform/sdl/wiiu/tests/vorbis/talkie.sh \
  "$SDK_SOURCES/audio-codec-sources" /path/to/music.ogg /path/to/voice.ogg
```
