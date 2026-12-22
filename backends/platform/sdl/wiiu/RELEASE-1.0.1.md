# ScummVM Wii U 1.0.1

I focused this release on music playback, game fixes and the Classic
themes. It keeps all 113 runtime engine families, 126 detectors and 24
enabled subengines from the 1.0.0 port of ScummVM 2026.4.0.

## What changed

- **Roland MT-32 music** — I restored the 0.9.0 optimization level for
  the MT-32 driver and Munt synthesizer. I tested the release WUHB on
  my Wii U with MT-32 enabled in *Indiana Jones and the Fate of Atlantis*
  (English DOS CD edition). The music played smoothly in my test.
- **The Secret of Monkey Island, Ultimate Talkie Edition** — I reduced
  repeated file access when adding the standalone game and playing Ogg
  speech and music. The port reuses the speech file and buffers compressed
  speech clips up to 512 KiB and Ogg tracks up to 4 MiB. Larger files still
  stream from storage. I have yet to confirm playback with the full set of
  original music tracks on a Wii U.
- **The Neverhood** — I fixed a freeze that could leave the Wii U Menu
  loading indefinitely after **+ → Quit**. The game now releases its
  archives before USB and system shutdown.
- **Blade Runner** — I fixed McCoy walking in place after a click. I
  reproduced it with restored content in a new game and two existing
  saves. I kept the save format unchanged.
- **Classic themes** — I restored missing controls in Global Options and
  the download dialogs in both Classic and Classic (built-in). I checked
  both layout sizes. The fix works without voice data.

## Install or update

1. Back up your settings and saves. Download **ScummVM-wiiu-1.0.1-aroma.zip**
   for Aroma. Extract the entire ZIP to the root of the SD card.
2. Merge folders and overwrite the bundled files. Update both
   `wiiu/apps/ScummVM.wuhb` and `scummvm/data/scummclassic.zip`. Keep
   `scummvm/scummvm.ini`, your saves and games.
3. Launch **ScummVM** from the Wii U Menu. Connect any FAT USB game drive
   before launch and leave it connected until the Wii U Menu returns.

Choose one package. **ScummVM-wiiu-1.0.1-rpx-experimental.zip** is intended
for testers with an existing RPX loader. I have yet to verify this version
outside Aroma. Supply your own games and any MT-32 ROMs.

## Test coverage and limitations

I also tested MT-32 in *Fate of Atlantis* and *Monkey Island Ultimate
Talkie* in Cemu without external music tracks. I would welcome Wii U
reports for *Monkey Island 2*, *Ringworld* and *Return to Ringworld*.
Please include your music device and the scene where you hear any gaps.

On my Wii U, I confirmed that the system menu responded after I quit
the full English Windows edition of *The Neverhood* from FAT USB with
the December 20 candidate. I retested the demo and both *Blade Runner*
saves with the release WUHB in Cemu. I used English *Blade Runner*
files with restored content. The Spanish edition still needs a Wii U test.

Software 3D rendering can be slow. Online services still need hardware
testing. See `scummvm/doc/README.md` for controls and setup.

Please [report issues](https://github.com/Rrhapsod/scummvm-wiiu/issues)
with your game edition, storage device and steps. To capture diagnostics,
set `debuglevel=0` under `[scummvm]` in `SD:/scummvm/scummvm.ini`. Copy
`SD:/scummvm/scummvm.log` before reopening the app, remove private details
and restore your previous setting.
