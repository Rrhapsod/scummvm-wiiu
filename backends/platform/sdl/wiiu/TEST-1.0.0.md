# ScummVM Wii U 1.0.0 candidate

Extract the contents of the Aroma ZIP to the root of the SD card. The launcher
is at `wiiu/apps/ScummVM.wuhb`. Keep the accompanying `scummvm/data` and
`scummvm/doc` directories. Game files, saves and configuration belong to the
player. Keep a copy of the 0.9.0 package for restoring that version.

## December 15 startup update

WUHB `7a89a796` replaces the `c7a54cc2` test build that produced error
160-2200 on my Wii U. If you already installed the earlier 1.0.0 data,
replace just `wiiu/apps/ScummVM.wuhb`. Keep your configuration and saves.

I moved three relocation tables into loader data. The new WUHB is larger
on SD (91.73 MiB) and uses 49.11 MiB more data space. The estimated code
heap requirement for text and temporary tables fell from 78.47 to 60.21
MiB. All 113 engines, USB changes and controller fixes remain included.

I opened the launcher, saved a controller binding and launched the
Uninvited demo in Cemu 2.6. On December 16 I confirmed startup on
my Wii U with this WUHB. My log shows a FAT mount on /dev/usb01,
The Neverhood (Windows, English) and log closure. On December 17 I
clarified that direct Quit froze before I reached the Wii U Menu.
The release executable has a different version string and hash.

## December 15 controller remapping update

If you already installed the December 10 or December 15 USB candidate, replace
only `wiiu/apps/ScummVM.wuhb`. The USB changes are included.

1. Select **Eye of the Beholder (DOS) → Game Options → Keymaps**. Tap the
   binding next to **Move forward**. The button should show **...** and the
   native keyboard should stay closed. Press and release a free button such
   as R3 within three seconds.
2. Choose **OK**, quit and relaunch. Verify the binding and try it in the
   dungeon. Test another game separately. Open launcher search to check
   that the native keyboard still accepts text.
3. For diagnostic logs, set `debuglevel=0` under `[scummvm]` in
   `SD:/scummvm/scummvm.ini` before starting ScummVM. Quit normally and copy
   `SD:/scummvm/scummvm.log` before restarting. Restore the old setting.
   See **Debug logging on Wii U** in `scummvm/doc/README.md` for startup
   arguments and the interactive debugger.

I tested WUHB `c7a54cc2` in Cemu 2.6. The launcher saved and reloaded R3
and ZL in a DOS Eye of the Beholder profile without game files. In the
Uninvited demo, ZL assigned to left click opened the File menu. A global
binding opened the debugger, `help` listed commands and Y resumed play.
I still need a physical Wii U test and an in-game Eye of the Beholder test.

## December 15 USB update

Connect the FAT32 drive before starting ScummVM. The app tries the two
logical Wii U devices in order. If opening, reading or mounting the first
one fails, it tries the second. Both use the same `usb:/` path. The first
successful FAT mount wins when two FAT drives are present. Keep the drives
connected until exit. The default save directory stays on SD.

I tested the launcher and the Uninvited demo from emulated SD in Cemu with
WUHB `e24eaaec56c7ec2df6f7f8e4eadbdee9ce464430d3b841a9450f755204626710`.
Host tests covered both device orders, an unreadable first device and save
replacement on FAT32 disk images. To check physical WFS and FAT32 drives,
launch an existing USB game, quit, then check the `Wii U USB:` line in
`SD:/scummvm/scummvm.log`. It identifies the device mounted at `usb:/`.
Repeat after a shutdown with the drive connections reversed.

## Testing the new engines

MacVenture is included. Use **Add Game** on the folder containing the original
Shadowgate game data. Preserve the Macintosh resource forks when moving files
to FAT32. The Macintosh and Apple IIgs releases have different detection
entries. Please record the edition, the startup result, a save/load cycle and
return to the launcher.

## December 10 reference tests in Cemu 2.6

I ran these earlier tests with WUHB SHA-256
`f18c25d5624fe94dcff300e4a9255a492f593fc13b27338c6984a11506a150a2`.

| Scenario | Result |
| --- | --- |
| Stark | The English Windows demo of The Longest Journey reached its title on the default TinyGL renderer with `enable_assets_mod=true`. TinyGL uses the original assets. The saved option still applies if the player selects a renderer that supports replacements. |
| Grim | The English Windows demo of Grim Fandango drew a room with multiple characters. |
| AGS | The Windows demo of Gemini Rue reached its main menu, including New Game and Load Game. |
| Aroma launcher | The ScummVM game list and the Download Games button appeared. |
| MacVenture | The English Macintosh demo of Uninvited reached the title and drew its game windows. The detector now recognizes the public demo, and the file reader accepts its unpadded MacBinary data forks. Two host regression tests also passed. I have no game-session result for Shadowgate on this WUHB. |
| Wintermute 3D | The unmodified technology demo reached its main menu. In a separate run I used the engine's debug startup scene setting to load Front.scene. The Warehouse background and inventory appeared at 800×600 with the OpenGL 3D renderer. Character rendering, controls, save/load, Alpha Polaris and physical console performance still need testing. |

## Engine coverage and test evidence

The package verifier checks the 113 desktop engine family IDs from the
2026.4.0 inventory against the static plugins in the Wii U ELF, with a
separate check for 126 detection plugins. HPL1, TWP, MacVenture and the
Wintermute 3D subengine are enabled. The profile includes all 23 subengines
enabled by default at the tag, plus Escape from Monkey Island. Four other
opt-in subengines remain off: Mohawk CSTime, SCUMM Rebel Assault II for
PlayStation, Akalabeth and Ultima I. The packager checks all 51 named resource
entries in the Ubuntu inventory. The ZIP companion BUILD-INFO.txt records
the hashes of the executable and package that passed these checks.

The SDL OpenGL path uses Mesa on the CPU for 3D and GX2 to present the
finished image. TinyGL remains the default when supported by the game.
In a Cemu component test, OpenGL 2.1/GLSL 1.20 linked a shader program and
drew a green triangle. A separate Wii U executable synthesized 11,032 samples
in Portuguese and 9,330 in English. SDL_net sent and received the same UDP
payload over loopback. A second PowerPC test linked the ENet objects from
the candidate, established a client/server connection and received the exact
reliable payload. The TLS entropy test returned -60 in Cemu. HTTPS
requires successful entropy initialization and certificate validation.

On a physical console, record the package hash, game edition, startup scene,
save/load, HOME and return to launcher. For Wintermute 3D also record frame
pacing, characters and backgrounds. Test HTTPS with the supplied CA file and
check speech playback through the mixer. The published 0.9.0 hardware reports
cover that earlier binary. The Windows taskbar and RetroWave hardware output
remain outside the feature set of this candidate.

HTTP and HTTPS links use the Wii U browser overlay. On hardware, open a help
link and return to the same launcher screen. Browser overlay behavior depends
on the console system software. [WUT browser API](https://github.com/devkitPro/wut/blob/v1.9.1/include/sysapp/switch.h)

## Remaining desktop differences

| Area | Wii U candidate |
| --- | --- |
| MIDI output | FluidSynth with the bundled SC-55 SoundFont and user .sf2 files, plus MT-32 emulation. ALSA, OSS sequencer, sndio, TiMidity and the physical RetroWave board are absent. |
| Desktop integration | Aroma fullscreen and the built-in SD/USB file browser. Desktop taskbar integration, native desktop dialogs, system printing, shared system clipboard, Discord presence and automatic app updates are absent. |
| Tools | The build includes ImGui and the virtual keyboard. The optional event recorder is disabled, as in the recorded feature strings of both desktop reference packages. |
| Internet services | libcurl, cloud storage and the game downloader are compiled. The HTTPS connection and account authorization still need an end-to-end hardware test. |
