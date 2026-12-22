# ScummVM Wii U 1.0.0

I expanded the Wii U port from 19 to **113 runtime engine families** in
one executable, matching the runtime engine list I found in ScummVM
2026.4.0 for Windows and Ubuntu. I verified 126 detectors and 24 enabled
subengines, including Escape from Monkey Island. Game compatibility and
performance still depend on the edition and the Wii U hardware.

## What's new since 0.9.0

- Play more adventures with engines including Neverhood and MacVenture.
  For Macintosh games such as Shadowgate, preserve resource forks on FAT32.
  I have yet to test Shadowgate on my console.
- The port tries both logical USB devices and keeps the first FAT drive at
  `usb:/`. Connect the drive before launch. Keep it connected until exit.
  I have yet to test a mixed Wii U formatted and FAT32 pair in both orders.
- **Game Options → Keymaps** now captures controller buttons without
  opening the native keyboard. Press **−** for ScummVM's virtual keyboard.
  Supported text fields still open the native Wii U keyboard.
- For debug logging, set `debuglevel=0` under `[scummvm]` in
  `SD:/scummvm/scummvm.ini`. Restore the previous setting after testing.
  You can also assign **Open Debugger** under **Global Options → Keymaps**.
- I added speech synthesis, AAC, A/52, VPX, GIF, MikMod, Musepack and
  software OpenGL with shaders. Wintermute 3D is enabled. TinyGL remains
  the default where available. CPU rendering can be slow.
- I changed the RPX layout after startup error 160-2200 on an earlier test
  build. The final image fits the estimated Aroma loader code budget.

## Install or update

Back up your settings and saves. Extract **ScummVM-wiiu-1.0.0-aroma.zip**
to the root of your SD card. Merge folders and replace the previous WUHB
and bundled data. Keep your games, `scummvm.ini` and saves. Open ScummVM
from the Wii U Menu and choose **Add Game**. Supply your own games and
any MT-32 ROMs. See `scummvm/doc/README.md` for controls and setup.

Choose only one package. **ScummVM-wiiu-1.0.0-rpx-experimental.zip** is
for testers with an existing RPX loader. I have yet to verify it outside Aroma.

## What I tested

On December 16 the corrected Aroma candidate started on my Wii U. The log
shows a FAT mount, The Neverhood (Windows, English) and log closure.
On December 17 I clarified that direct Quit froze before the Wii U Menu
appeared. The application closes the log before SDL finishes shutdown.
The final executable has a different version string and hash. I verified
the engine list, resources, loader layout and embedded RPX locally.
The network and cloud features are compiled in. HTTPS failed an entropy
test in Cemu, and online services still need end-to-end testing on hardware.

Please report issues at https://github.com/Rrhapsod/scummvm-wiiu/issues
with the package, game edition and steps. Copy `SD:/scummvm/scummvm.log`
before restarting and remove personal information before sharing it.
