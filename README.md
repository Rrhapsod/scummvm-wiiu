# ScummVM for Wii U / Aroma — v1.0.1

![ScummVM icon](dists/psp2/icon0.png)

A community-developed, native ScummVM port for **Nintendo Wii U running Aroma**.
Launch **ScummVM** directly from the Wii U Menu and play using the GamePad
touchscreen, analog stick and buttons, or Wii Remote IR Pointer. **No RetroArch required.**

I maintain this unofficial community port for **Wii U / Aroma**.
Version **1.0.1** uses ScummVM 2026.4.0 and retains the 113 runtime engine
families from 1.0.0. You supply the games and any MT-32 ROMs.

I fixed McCoy walking in place in Blade Runner, a freeze when quitting
The Neverhood and missing controls in both Classic themes. I also changed
how Monkey Island 1 Ultimate Talkie loads Ogg speech and music. I restored
the 0.9.0 compiler settings for MT-32 synthesis to address reports of
audio stutter. In my Wii U test, the music played smoothly in Indiana
Jones and the Fate of Atlantis with MT-32 enabled.

**Upgrading from 1.0.0?** Back up your SD card and merge the entire
Aroma ZIP into its root. Replace both the WUHB and bundled data, including
`scummvm/data/scummclassic.zip`. Keep your games, settings and saves.

See the [1.0.1 release notes](backends/platform/sdl/wiiu/RELEASE-1.0.1.md)
for downloads, changes and validation. The complete control tables and USB
setup guide are below. **Remote 2 = Escape/back; Nunchuk C = slow analog
pointer.** GamePad and Remote can remain connected together.

[Downloads](https://github.com/Rrhapsod/scummvm-wiiu/releases) ·
[Report a Wii U issue](https://github.com/Rrhapsod/scummvm-wiiu/issues) ·
[Upstream ScummVM README](README.scummvm.md)

## Integrated engines

I linked 113 engines and 126 detectors. Detection alone does not guarantee
that a game can run. See the [desktop comparison](backends/platform/sdl/wiiu/PC-PARITY-2026.4.0.md)
for the 19 original and 94 additional families and the release's BUILD-INFO.txt
for the full list of engine IDs. Here are some examples.

| Engine | Included scope and game examples |
| --- | --- |
| **MacVenture** | Shadowgate, Uninvited. Preserve Macintosh resource forks when copying game files to FAT32. |
| **Neverhood** | The Neverhood |
| **SCUMM** | v0–v8: classic LucasArts adventures, The Curse of Monkey Island, Star Wars: Rebel Assault I and II (original PC versions) |
| **MM / Xeen** | Clouds of Xeen, Darkside of Xeen, World of Xeen, Swords of Xeen |
| **SCI / SCI32** | Sierra SCI adventures, including Quest for Glory IV (DOS/Windows) |
| **Mohawk** | Myst, Myst Masterpiece Edition, Riven (original editions) |
| **Blade Runner** | Blade Runner (original release) |
| **Groovie / Groovie2** | The 7th Guest, The 11th Hour |
| **Tinsel** | Discworld, Discworld II: Missing Presumed...!? |
| **Sword1** | Broken Sword: The Shadow of the Templars |
| **Sword2** | Broken Sword II: The Smoking Mirror |
| **AGOS** | Elvira: Mistress of the Dark, Elvira II: The Jaws of Cerberus, Simon the Sorcerer 1 and 2 |
| **Gob** | Gobliiins, Gobliins 2: The Prince Buffoon, Goblins Quest 3, The Bizarre Adventures of Woodruff and the Schnibble |
| **Kyra / EOB** | The Legend of Kyrandia Books 1–3, Eye of the Beholder I and II |
| **Darkseed** | Dark Seed |
| **Sherlock** | The Lost Files of Sherlock Holmes: The Case of the Serrated Scalpel and The Case of the Rose Tattoo |
| **SAGA / IHNM** | I Have No Mouth, and I Must Scream |
| **GrimE / Monkey4** | Original Grim Fandango and Escape from Monkey Island |
| **Stark** | The Longest Journey with original assets |
| **Wintermute** | 2D and 3D support is compiled in. Alpha Polaris still needs a game test. |
| **AGS** | Supported editions of Heroine's Quest, the Blackwell series, Kathy Rain (original) and Gemini Rue |

Rebel Assault uses SCUMM; Scalpel and Rose Tattoo use Sherlock. They are not
separate engine plugins. **Eye of the Beholder III is not implemented by this
ScummVM base.** HE, MM1, AGOS2 and Lands of Lore are now enabled.
The four disabled subengine options are CSTime, Rebel Assault II for
PlayStation, Akalabeth and Ultima I. Use the
bundled engine data, especially `mm.dat`, `kyra.dat` and `darkseed.dat`.
Video decoders include Bink, MPEG-2 and Theora for engines that use them.

## Features

- Native Wii U application packaged as `ScummVM.wuhb` for Aroma.
- ScummVM name and icon on the Wii U Menu.
- Standard ScummVM launcher, with video output on the TV and GamePad.
- **Touchscreen pointer control**, including tap-to-click.
- **Analog-stick pointer control** with physical left/right mouse buttons.
- **Full Wii Remote IR Pointer support**: fine movement, adaptive stabilization
  at rest, immediate A/B clicks, held-button dragging and optional Nunchuk input.
- Simultaneous GamePad/Remote input and controller hotplug.
- **Native Wii U on-screen keyboard** for text entry and save descriptions.
- Audio playback through the existing SDL mixer backend.
- MP3 decoding (libmad) and integrated MT-32 emulation, both tested on my Wii U.
- Ogg Vorbis decoding for compatible game audio resources.
- Existing-text editing in supported launcher/ScummVM and original SCUMM fields.
- Faster Curse of Monkey Island transitions and Quest for Glory IV resource loading.
- Faster Groovie pixel conversion; my latest 11th Hour movie/audio test improved.
- **FAT32 USB game loading**, with a drive list for SD and USB.
- Configuration, engine data, logs and default saves remain on SD; an optional
  USB save folder can be selected explicitly.
- Faster Kyrandia 3 scene loading and corrected IHNM opening-skip controls.
- SDL2-based backend; no Libretro frontend or RetroArch dependency.
- Corrected renderer texture cleanup for repeated game/launcher transitions;
  I confirmed that this fix resolved the repeated-exit freeze on my Wii U.

## Requirements

- For the WUHB package: a Wii U with Aroma already configured.
- For RPX testing: an existing Wii U Homebrew Launcher/loader with RPX support
  (see the experimental package instructions below).
- A Wii U GamePad, or a paired Wii Remote with a powered Sensor Bar for IR
  pointing; a Nunchuk is optional for analog movement and extra buttons.
- An SD card accessible to the selected environment.
- Your own game data files for a game supported by an included engine.

I reported successful Wii Remote pointing, button-remapping and upstream-update
tests on Aroma. Pro-only native keyboard/HOME and other controller combinations
still need targeted tests.
Keep backups of your saves when testing an experimental build.

## Choose a download

| Package | Intended use | Validation |
| --- | --- | --- |
| Aroma ZIP (`ScummVM.wuhb`) | Launch from the Wii U Menu with Aroma | I tested MT-32 music in Fate of Atlantis on my Wii U with the 1.0.1 release WUHB |
| RPX experimental ZIP (`ScummVM.rpx`) | Community testing with a non-Aroma Wii U Homebrew Launcher/loader that supports RPX | **Not yet tested outside Aroma** |

Both packages include the same executable and required data in different
launcher layouts. Choose one; you do not need both on the SD card. The RPX is
not a WUP installer, a Wii/vWii app, or a guarantee of compatibility with every
homebrew environment. For RPX installation and reporting instructions, read the
[RPX testing guide](backends/platform/sdl/wiiu/README.RPX.md).

## Installation (Aroma)

1. Open the [Releases page](https://github.com/Rrhapsod/scummvm-wiiu/releases)
   and download the Wii U installation ZIP attached to a release. GitHub's
   automatically generated **Source code** archives are not installation packages.
2. Extract the **contents** of the installation ZIP to the root of your SD card.
3. Merge existing directories when prompted. Do not delete your existing
   `scummvm` directory, configuration or saves.
4. Insert the SD card and launch **ScummVM** from the Wii U Menu.
5. Choose **Add Game**, browse to a folder containing your game data, and add it.
6. Select the game and choose **Start**.

The installed layout is:

```text
SD:/
├── wiiu/apps/ScummVM.wuhb
└── scummvm/
    ├── data/                 Themes, translations and engine data
    └── doc/                  Documentation and license files
```

On first launch, the application creates `scummvm/scummvm.ini`,
`scummvm/scummvm.log` and `scummvm/saves/` as needed. Game folders can be stored
elsewhere on the SD card. The file browser uses `/vol/external01/` for the SD
root; this is also the path format used in configuration files.

To update, back up your saves and merge the new package onto the SD card.
Replace the existing `wiiu/apps/ScummVM.wuhb` rather than keeping multiple
copies with different filenames.

## Run games from USB

Use **one PC-readable FAT32 drive**, preferably a conventional **MBR partition
layout with 512-byte logical sectors**, connected **before launching ScummVM**.
A FAT volume without a partition table is also supported by the driver. The
SD card is still required for the application, engine data, configuration and
log. Keep the USB drive connected until ScummVM has fully exited.

1. On a computer, copy your game folders to the drive, for example
   `USB:/scummvm/games/yourgame/`. Back up any existing files before changing
   the drive's format or partition layout.
2. Connect the drive and launch ScummVM from Aroma. If the Wii U Menu offers
   to format the drive, **cancel**: its encrypted Wii U format is different
   from the PC-readable FAT32 format used here. ScummVM never formats storage.
3. Choose **Add Game**, then **Go up / Up** until the path is **`/`**.
   This is the drive list: **external01/** is the SD card and **usb:/** is the
   mounted USB drive. Select **usb:/** and browse to the game's folder.
   The editable path field also accepts **`usb:/`** directly.
4. Add the game and choose **Start**. The game data can stay on USB; no copy
   to SD is needed.

The SD root appears as `/vol/external01/` and the USB root as `usb:/`.
At launch I try the logical devices `/dev/usb01` and `/dev/usb02` in order.
If opening, reading or mounting the first fails, the port tries the second.
The first FAT mount gets `usb:/`. The app never mounts two drives at once.
I still need a physical test with both a Wii U formatted drive and a FAT32
drive connected in both orders.

Version 0.8.0 fixed the browser getting stuck at a physical root showing `vol`.
I reported that the corrected USB navigation/loading scenario worked perfectly.
My supplied log confirms the FAT mount and Blade Runner startup/clean exit;
it does not record the game's data path or establish USB save durability.

Saves remain in `SD:/scummvm/saves/` by default. To try USB saves, create a
folder such as `USB:/scummvm/saves/` on your computer and select it in
**Global Options → Paths → Save Path**, or the game's path settings. Existing
saves are not moved automatically. USB save/load/overwrite and persistence
after relaunch still need a targeted hardware report; keep a backup.

If **usb:/** is absent, check `SD:/scummvm/scummvm.log` for **`Wii U USB:`**.
Connect before launch, check FAT32/MBR and ensure the drive has sufficient power.
No particular USB port, hub or drive model has been validated by the supplied
report. NTFS, exFAT, GPT, encrypted Wii U storage, multiple drives and hot
removal are outside the supported configuration. SD-only use still works.

## Controls

These are the defaults for the launcher and the usual SCUMM adventure keymap.
Other engines and saved custom mappings can change the in-game actions.
Buttons are listed by their **physical Nintendo labels**. The native Wii U
keyboard follows its own on-screen prompts while it is open.

### Wii U GamePad

| Input | Default action |
| --- | --- |
| Touchscreen | Position/move the pointer directly |
| Short tap | Left mouse click |
| Left analog stick | Move the pointer |
| **A** | Left mouse click; hold while moving to drag |
| **B** | Right mouse click |
| **X** | Skip the current dialogue line (period key) where supported |
| **Y** | Escape: skip/cancel/back where supported; close launcher dialogs |
| **D-pad ↑ ↓ ← →** | Navigate launcher widgets; game-specific directional controls |
| **L** | Game menu / F5 where supported |
| Hold **R** | Slow the analog pointer for precise movement |
| **ZL / ZR** | No general adventure default; available as left/right triggers for remapping or engine-specific bindings |
| Right analog stick | No general adventure default; available for remapping or engine-specific bindings |
| Left/right stick clicks (**L3 / R3**) | No general adventure default; available for remapping |
| **+** | ScummVM global main menu |
| **−** | Open ScummVM's virtual keyboard |
| **HOME** | Wii U system HOME interface / application lifecycle |
| **TV / POWER** | Wii U system controls; no ScummVM action assigned |

For a right-click while using touch, press **B**. In launcher dialogs, **A**
clicks and **Y** closes/cancels. **B is not a universal Back button.** To exit
ScummVM normally, choose the launcher's **Quit** button.

### Wii Remote + Nunchuk

Pair the Remote with the Wii U before launching. For IR pointing, use a powered
Sensor Bar and keep the Remote aimed at it with a clear line of sight. A Remote
without a Nunchuk can still point, click, open menus and use its own buttons.
Attach a Nunchuk for analog movement, dialogue skip and precision mode.

The Pointer reports fine motion and applies adaptive stabilization to reduce
stationary IR jitter while remaining responsive during movement. It supports
launcher/game pointing, A/B clicks and dragging, and handover to GamePad touch
or either analog stick. I reported the stabilized pointer excellent on my
Wii U; no extra pointer option needs to be enabled.

| Input | Default action | GamePad equivalent |
| --- | --- | --- |
| Aim Wii Remote at Sensor Bar | Position/move the IR pointer directly | Touchscreen positioning |
| **A** | Left mouse click; hold while pointing/moving to drag | A |
| **B** (rear trigger) | Right mouse click | B |
| **D-pad ↑ ↓ ← →** | Navigate launcher widgets; game-specific directional controls | D-pad |
| **1** | Game menu / F5 where supported | L |
| **2** | Escape: skip/cancel/back where supported; close launcher dialogs | Y |
| **+** | ScummVM global main menu | + |
| **−** | Open ScummVM's virtual keyboard | − |
| Nunchuk analog stick | Move the pointer | Left analog stick |
| Nunchuk **Z** | Skip the current dialogue line where supported | X |
| Hold Nunchuk **C** | Slow the Nunchuk analog pointer for precise movement | Hold R |
| **HOME** | Wii U system HOME interface / application lifecycle | HOME |
| **POWER** | Wii U system control; no ScummVM action assigned | POWER |

**C slows analog movement, not absolute IR pointing.** If you prefer the stick,
point the Remote away from the Sensor Bar; touch/stick input can take over the
pointer. Reacquiring IR resumes pointing. GamePad and Remote can remain
connected together, and the Nunchuk is optional for IR mouse control.

### Game-specific controls and remapping

In **World of Xeen**, the D-pad moves/turns, **GamePad X / Nunchuk Z** sends
Enter, and **GamePad Y / Remote 2** sends Escape. Escape at the title screen
can quit; use X/Z or click **Start Game** with A/touch/IR instead.

Use the **Keymaps** settings in Global Options or a game's options to inspect
and change supported bindings. Remote **1**, **2**, and Nunchuk **Z/C** share
the logical GamePad **L**, **Y**, **X/R** inputs respectively, so remapping one
also affects its equivalent. Remote **A/B** are delivered as mouse clicks;
changing joystick A/B bindings does not change those physical mouse buttons.
Some engines reserve or override inputs. The GamePad-only inputs marked with
no general default above can already have an action in a particular engine.

In 1.0.1, select a game, open **Game
Options → Keymaps**, tap the binding next to an action, then press and release
the desired button while **...** is visible. Choose **OK** to save. Adding a
button keeps the previous bindings. Check for conflicts if one button triggers
two actions. In 0.9.0 the native keyboard can intercept presses during capture.

## Native on-screen keyboard

The native Wii U keyboard opens when a supported field requests text input.
If a game's own input field does not open it automatically, select that field
and press **−** on the GamePad or Wii Remote. In 0.9.0 this opens the native
keyboard. Version 1.0.1 uses ScummVM's keyboard for **−**, including
special keys such as Enter. GamePad touch input is supported. This version also improves
native input routing for Pro/Classic/Remote controllers and a GamePad connected
later; I still need hardware confirmation of the reported Pro-only/HOME case.

- **OK** submits the text and dismisses the keyboard. It does **not** press
  Enter or activate the game's Save button.
- Wait for all characters to appear, then choose **Save** in the game dialog.
  Text is delivered gradually to accommodate older SCUMM input routines.
- **Cancel** dismisses only the keyboard, without inserting text or sending
  Escape to the underlying dialog.
- Supported ScummVM fields and original SCUMM save dialogs pass their existing
  text to the keyboard. Confirming edits replaces the changed text rather than
  simply appending; Cancel or an unchanged submission leaves it alone. I tested
  editing successfully in Sam & Max. Arbitrary fields in other engines may
  still lack this context and use insertion-only behavior.
- Original game dialogs may restrict name length and supported characters.
  Plain letters and numbers are recommended for the first save test.

## MP3 audio playback

MP3 support remains included in 1.0.1. Earlier SCUMM-only packages did not
include the MP3 decoder.

MP3 decoding is automatic when a supported game engine reads audio in a
supported MP3-based format. **There is no MP3 switch to enable**, and the
**Music device** setting does not select the MP3 decoder.

1. Keep the game's audio files in the locations and with the filenames required
   by that game's ScummVM data-file instructions. Some engines use compressed
   audio containers rather than ordinary `.mp3` files.
2. Add the game normally and start it. If it already has compatible MP3 audio,
   no conversion or additional setup is needed.
3. If you want to compress original audio, back up the game files and use the
   appropriate tool from [ScummVM Tools](https://github.com/scummvm/scummvm-tools),
   selecting MP3 output where supported. Follow that tool's encoder requirements
   and game-specific instructions. Conversion is optional and is done on a
   computer, not by the Wii U port.

**Renaming an audio file's extension does not convert it to MP3.** Do not replace
game files with arbitrary MP3s: supported formats, names and layouts depend on
the engine. Uncompressed audio does not need to be converted just to play.

To verify decoding, use a separate test copy with the intended MP3 assets and
keep equivalent uncompressed originals outside that copy, following the game's
file requirements. Otherwise an engine may prefer the original audio. Check
the relevant speech, music or effects; hearing a different audio source does
not confirm MP3 playback. Keep the originals as a backup.

## Ogg Vorbis audio playback

Version 1.0.1 includes **Ogg Vorbis** decoding. It is automatic when an
included engine reads a supported Vorbis resource; there is no Ogg toggle.

1. Keep the game's required filenames and directory layout. Some engines use
   ordinary `.ogg` tracks; others use compressed speech containers such as
   `.sog`. An `.ogg` extension alone does not identify a supported codec.
2. Add and launch the game normally. Existing compatible Vorbis resources do
   not need conversion to MP3.
3. To compress original audio, keep a backup and use the appropriate ScummVM
   Tools utility with Vorbis output where supported. Do not rename `.sou`,
   `.so3`, `.mp3` or other files to `.ogg`/`.sog`: renaming is not conversion.
4. For a decoding test, use a separate game copy with the intended compressed
   resources and keep alternative originals outside it, following that game's
   data requirements. Otherwise the engine may prefer the original audio.

Host decoding checks passed; I have not yet recorded a confirmed Wii U test
using specifically identified Vorbis assets.

## FLAC audio and General MIDI

Engines that support FLAC can read lossless CD tracks and FLAC-compressed
speech containers such as SCUMM `.sof` files. For General MIDI music, choose
FluidSynth as the music device and select your own `.sf2` SoundFont in the
audio settings. A small SoundFont uses less console memory.

## MT-32 music emulation

MT-32 emulation reproduces a Roland music module for games with compatible
music. It is optional, does not improve every game's audio, and does not replace
recorded speech or CD/MP3 soundtracks. Use a build with MT-32 support included.

The tested MT-32 setup requires **both** files, named exactly:

```text
MT32_CONTROL.ROM
MT32_PCM.ROM
```

These are the MT-32's ROM data, not game files or a SoundFont. They are **not
included** with this port or ScummVM; you must supply your own matching pair.

1. Copy both ROM files to `SD:/scummvm/data/`, the port's default **Extra path**.
2. If you previously changed that setting, open **Global Options → Paths** and
   set **Extra path** to `/vol/external01/scummvm/data`, or use the directory
   where you placed the ROMs. Check that the game's own path settings do not
   override it with a different directory.
3. Select a compatible game in the launcher and open **Game Options → Audio**.
4. Enable **Override global audio settings**, then select **MT-32 emulator**
   as the **Music device**. Configure it per game first, rather than changing
   the global default for every game.
5. Save the settings and start the game. Restart the game after changing its
   music device.

You do **not** need to enable **True Roland MT-32** manually when using the
emulator. Selecting that checkbox alone is not a substitute for selecting
**MT-32 emulator** as the music device.

If the log says `Falling back to MT32`, ScummVM is trying the MT-32
pair after looking for CM-32L ROMs. This is expected with an MT-32 pair.
If ScummVM then reports missing or invalid ROMs, check both filenames,
the matching ROM pair and the Extra path. If the music stutters, compare
the same scene with another music device supported by the game.

See the [official audio guide](https://docs.scummvm.org/en/latest/advanced_topics/understand_audio.html)
for further background. The instructions above describe the MT-32 ROM pair
I used successfully in my tests.

## Hardware testing

On December 21 I confirmed that **+ → Quit** in the full English Windows
edition of The Neverhood on FAT USB returned to a responsive Wii U Menu.
I used the December 20 test build. The 1.0.1 release has a different hash.
I tested Blade Runner with restored content in Cemu using English game
files. I still need a console check with the Spanish edition.

I tested Grim Fandango and The Longest Journey on the 0.9.0 candidates.
I also tested the following games across earlier builds on my Wii U.

| Game | My test results |
| --- | --- |
| Sam & Max Hit the Road | Gameplay, saving, audio and controls |
| Indiana Jones and the Last Crusade | Gameplay, saving, audio and controls |
| Indiana Jones and the Fate of Atlantis | Repeated launch/return with the renderer fix |
| Riven: The Sequel to Myst | Ran without problems in my tests |
| Blade Runner | Ran without problems in my tests |
| The 11th Hour | Ran without problems in my tests |
| The Curse of Monkey Island | Gameplay and all audio; scene/menu delays resolved in my tests |
| Might and Magic: World of Xeen | Playable; game-specific keyboard mappings apply |
| Quest for Glory IV | DOS and Windows editions opened and were playable; startup greatly improved |
| Simon the Sorcerer 1 | CD/Windows/English worked perfectly in my reported test |
| Broken Sword: The Shadow of the Templars | GOG/Windows/English worked perfectly in my reported test |
| Goblins Quest 3 | CD v1.02/DOS/English worked perfectly in my reported test |
| The Legend of Kyrandia: Malcolm's Revenge | Worked perfectly after the AUD-loading optimization |
| I Have No Mouth, and I Must Scream | Worked perfectly after the opening-skip input fix |

I also tested the native keyboard successfully on September 26, 2026.
My earlier SDK tests covered TV/GamePad video, touch,
buttons, audio, SD access and HOME background/return behavior.

On October 1, 2026, I successfully tested both MP3 decoding and MT-32 emulation
on my Wii U using the expanded build. For MT-32, I used
`MT32_CONTROL.ROM` and `MT32_PCM.ROM`. This confirms those tested audio
scenarios, not every game or edition.

On October 3, I confirmed that the renderer memory fix resolved the
repeated-exit freeze. My log shows two Fate of Atlantis and two Sam & Max
launch/return cycles, keyboard use and shutdown cleanup ending with successful
log closure. I also tested Riven, Blade Runner and The 11th Hour without
problems. That renderer fix remains included.

Since 0.6.0 I also tested Curse, World of Xeen and QFG4. The timer fix restored
Curse audio, and the IO changes removed the noticeable Curse/QFG4 delays in my
tests. Existing-text editing worked in Sam & Max. On October 18, my 11th Hour
movie/audio test looked and sounded good with the RGBA conversion optimization.
The diagnostic log shows roughly 29–31 ms drawing per frame instead of about
48 ms, two game launches and normal shutdown. It still records late frames
and some empty audio-queue observations, so I do not claim constant 30 fps or
perfect playback across all Groovie games.

The results above span earlier builds and specific game editions. During the
0.8.0 candidates, I confirmed Kyrandia 3 and IHNM after their fixes, then called
the stabilized Remote Pointer excellent. On November 18, 2026, I reported the
USB browser fix worked perfectly. My November 17 session identifies `6e1b8130`,
records `FAT USB mounted at usb:/`, starts Blade Runner (Windows/English) and
ends cleanly. The final 0.8.0 package retains that implementation, with release
metadata/build/docs updates and candidate diagnostics disabled. It has not had
a separate console run. Exact source/profile/hashes accompany the downloads.

These are tests of specific scenarios, **not full-game completion reports or
a guarantee that every game/version works**. Additional community testing is
welcome. I also confirmed that the ScummVM menu icon worked on September 28,
2026. **I have not tested the separate RPX package outside Aroma.** Please do
not describe it as confirmed Tiramisu or legacy support yet.

## Current limitations

- The expanded build targets **Myst (original / Masterpiece), Riven (original),
  Blade Runner (original), The 7th Guest and The 11th Hour**. Their engines
  are included. I tested Riven, Blade Runner and The 11th Hour successfully;
  I have not yet tested Myst/Myst Masterpiece or The 7th Guest on my Wii U.
  Modern remakes and enhanced/remastered editions are not promised.
- The desktop compatibility
  list is not a Wii U guarantee; many integrated games still need console tests.
- USB saves have no targeted hardware durability report; game loading and
  pointer success do not validate every drive, port or storage configuration.
- MP3 decoding and MT-32 have passed my console tests, but
  compatibility/performance across all games is not guaranteed.
  Vorbis is included but still needs a specifically identified console test.
  FLAC, MPEG-2 and Theora are included. Console playback still needs tests with identified assets. Opus is disabled.
- Clandestiny, Tender Loving Care and Uncle Henry's Playhouse community reports
  remain unresolved/unverified; the 11th Hour result does not validate them.
- Version 0.8.0 retains the renderer memory fix validated for the reported
  repeated-exit freeze. This does not guarantee that every game/edition or
  possible freeze is resolved. Back up saves and report new failures.
- TinyGL remains the default where available. Mesa OpenGL and shaders
  run on the CPU. Demanding scenes may be slow.
- The build includes cloud, network and downloader code. HTTPS failed an
  entropy test in Cemu. I have yet to verify online services on hardware.
- Other controllers and untested games or game editions may behave differently.
  Pro Controller keyboard/HOME changes are included but not hardware-confirmed.
- Native keyboard input follows the receiving game's character and length
  restrictions; existing-text context is not implemented for every engine.

## Release and historical test builds

Read the [1.0.1 release notes](backends/platform/sdl/wiiu/RELEASE-1.0.1.md)
before replacing your existing executable. Keep the earlier ZIP for rollback.
The [experimental build guide](backends/platform/sdl/wiiu/EXPERIMENTAL.md)
documents the historical September 30 profile and dependency preparation.

## Debug logging on Wii U

For the equivalent of `scummvm.exe -d` on Aroma, quit ScummVM and add
`debuglevel=0` under the existing `[scummvm]` section in
`SD:/scummvm/scummvm.ini`. If the key exists, change its value. Use
`debuglevel=1` for more detail. Restore the previous setting after testing.

Alternatively, put `-d` on its own line in
`SD:/scummvm/data/scummvm-autorun` (no filename extension). ScummVM reads
one argument per line. If the file already contains arguments, preserve them
and use `--debuglevel=0` before the game ID. A bare `-d` can consume the next
line as its value. Restore the original file afterwards or delete it if you created it.
An empty file starts game autodetection. Both methods work on 0.9.0.

Reproduce the problem, quit normally and copy `SD:/scummvm/scummvm.log`
before launching again.

### Interactive debugger in 1.0.1

To use the console in a supported game, assign a free button such as R3 to
**Global Options → Keymaps → Open Debugger** and save with **OK**. Press
that button during play. Type `help` on the native keyboard and confirm.
Once the full command appears, press **−**, tap **Enter** on ScummVM's
keyboard and tap the green check mark to run it. With the default GUI
bindings, **Y** closes the console and resumes play.

## Reporting issues

Please report port-specific problems to
[this fork's issue tracker](https://github.com/Rrhapsod/scummvm-wiiu/issues)
first. Include:

- Release name and the ScummVM version shown in the launcher.
- Package type (WUHB or RPX), homebrew environment and launcher version.
- Game title, language, platform and edition, such as floppy or CD/talkie.
- Steps to reproduce the problem and whether you used touch or buttons.
- Relevant screenshots and `SD:/scummvm/scummvm.log`.

**Copy the log before launching again:** it is overwritten on the next run.
Review logs and screenshots for personal information before sharing them.
Do not upload game data files.

## Building

The port uses the existing ScummVM build system with devkitPPC, WUT,
devkitPro's Wii U SDL2 branch, target zlib and `wut-tools`. SDL is responsible
for native video, audio, input and Wii U application lifecycle handling.

For 1.0.1, activate the [1.0.0 SDK profile](backends/platform/sdl/wiiu/parity-sdk/README.md)
and use the release helper below. It builds the WUHB and verifies both ZIPs.
The older build-release.sh targets 0.9.0.

```sh
export PARITY_SDL_ROOT=/path/to/scummvm-parity-1.0.0
bash backends/platform/sdl/wiiu/build-1.0.1.sh
```

The following is the historical **minimal SCUMM-only profile**, with MT-32
explicitly disabled; it is not the expanded release profile. With a compatible
Wii U SDK prepared and its environment activated, build outside the source tree:

```sh
mkdir build-wiiu
cd build-wiiu
../configure --host=wiiu --disable-all-engines \
  --enable-engine=scumm --disable-detection-full --disable-mt32emu
make -j2 wiiu_release
```

To generate both SD staging trees, use `make -j2 wiiu_release_all` instead.
The Aroma layout is in `wiiu_release/`; the experimental HBL layout is in
`wiiu_rpx_release/`, with `wiiu/apps/scummvm/ScummVM.rpx` and `meta.xml`.
These targets stage files; ZIP archives must be created separately. Neither
layout contains user configuration, saves or games.

The SD installation tree is generated in `wiiu_release/`. The filename is
`ScummVM.wuhb`, and both Wii U display names are `ScummVM`. The icon reuses the
existing 128×128 ScummVM asset at `dists/psp2/icon0.png`.

See [Wii U backend notes](backends/platform/sdl/wiiu/README.WIIU) for SDK
requirements and patch order, including keyboard lifecycle/controller routing,
renderer cleanup, timer zero-timeout handling, RGBA conversion and Wii Remote
IR pointer input. Rebuild/install
SDL after applying them, then relink ScummVM. An arbitrary
unpatched SDL/WUT installation is not equivalent to the locally tested SDK.

## Credits and license

Based on [ScummVM](https://www.scummvm.org/), with the work of the ScummVM
contributors, [SDL](https://www.libsdl.org/), [devkitPro](https://devkitpro.org/),
[WUT](https://github.com/devkitPro/wut) and the
[Aroma community](https://github.com/wiiu-env).

I'm [Rrhapsod](https://github.com/Rrhapsod), and I maintain this fork.
The ScummVM name and icon are credited to the upstream project; their use here
does not imply endorsement or official support.

ScummVM is free software under the GNU General Public License, version 3 or
later. See [COPYING](COPYING), [COPYRIGHT](COPYRIGHT) and [AUTHORS](AUTHORS).
Dependencies and bundled assets retain their respective licenses and credits.
The original project documentation is preserved in
[README.scummvm.md](README.scummvm.md).
