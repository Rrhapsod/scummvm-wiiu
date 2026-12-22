# Wii U port — start here in a new chat

Last verified locally: **2026-12-21**. This is a compact handoff, not the full
conversation or proof that every earlier test still applies. Recheck Git/files
before acting; the current user request takes precedence over old next steps.

## 1.0.1 prepared with MT-32 update, 2026-12-21

I staged 47 files over 34ef7aa4. Renan handles the commit, pushes, tag
and publication. See `work/releases/1.0.1/PUBLISH.md` for the guide and
five assets. Use `build-1.0.1.sh` with the parity SDK. The release rules
keep -O2 for Blade Runner obstacles, the MT-32 driver and all Munt objects.

I installed and verified only the WUHB (b9dc99fe) on SD. The earlier
04abb0f2 is in the Aroma ZIP in `work/candidates/1.0.1-before-mt32-20261221/`.
My PowerPC comparison gave identical PCM with fewer instructions in the
sampled render calls. In Cemu I checked MT-32 ROM reads and Quit with
Fate of Atlantis and Ultimate Talkie without external music. I also
checked both Blade Runner saves. See plan §§75–76 and
`work/logs/mt32-20261221/`.

I heard smooth MT-32 music on my Wii U with the 1.0.1 release WUHB.
The SD configuration identifies Fate of Atlantis as the last selection
with MT-32 enabled. The log shows the MT-32 fallback and a normal exit.
I refreshed the release notes, guide and checksums with the same tested
executables. See plan §77 and `work/logs/1.0.1-console-20261221/`.
The Spanish Blade Runner edition, the full external Talkie soundtrack
and other reported MT-32 titles still need hardware checks.

## Neverhood confirmed on hardware and Blade Runner investigation, 2026-12-21

I confirmed direct **+ → Quit** from the full English USB Neverhood to a
responsive Wii U Menu on ce4cf249. The matching SD log shows seven BLBs
released before USB shutdown, ProcUI exiting and the exit handler.

I reproduced Blade Runner walking in place on the published 1.0.0 in
Cemu 2.6 with English data, restored content, both Spanish saves and a
fresh game. The installed ce4cf249 moves in all three cases, including
a verified run in CT01. I isolated the workaround to compiling
`engines/bladerunner/obstacles.o` at `-O2`. I checked the change without
logging against the original archive. Keep that override in the next
standard build when dropping `regression-test.mk`. The Spanish edition
on physical hardware remains unverified. See plan §§73–74 and
`work/logs/blade-20261221/{notes.md,RETEST.md,check.sh}`. I left the
physical SD, engine sources and release files unchanged.

## Talkie and Neverhood candidate installed, 2026-12-21

I installed only the WUHB from `work/candidates/1.0.1-talkie-20261220/`
(ce4cf249) and verified the full SD readback. The previous 4d1757de is in
`work/candidates/1.0.1-quit-20261218/`. See the outer AGENTS.md for my
standing permission to install future checked ScummVM test builds.

I verified Add Game, speech with and without synthetic Ogg tracks, and
direct Neverhood demo Quit in Cemu. My host decoder comparison matched
every tested sample. I still need the reported real soundtrack on Wii U.
See plan §72, TEST-1.0.1.md and `work/logs/talkie-20261220/`.

## Neverhood archive cleanup, 2026-12-20

On my Wii U, launcher Quit works on 4d1757de but **+ → Quit** in the
full USB game leaves the Wii U Menu loading. I found that ResourceMan
leaked its archives. I now stop the mixer and free the owned files and
buffers before USB teardown. I retained the normal WUT finalizer and
superseded the uninstalled e3da8d9d experiment below.

I built `work/candidates/1.0.1-neverhood-20261220/ScummVM.wuhb` (cd76ac5f).
On emulated SD in Cemu I measured two demo BLB files still open at the
menu request on 4d1757de and zero on cd76ac5f. Return to Launcher and
launcher Quit also passed on cd76ac5f. My SD still has 4d1757de. I need
a console check of direct Quit with the full USB game and a responsive
Wii U Menu. See TEST-1.0.1.md, plan §71 and `work/logs/neverhood-20261220/`.

## Wii U Menu loading and streamed music, 2026-12-20

I confirmed that the SD still has 4d1757de. After I quit The Neverhood
on USB, the Wii U Menu loading icon kept spinning indefinitely. The
log reached the exit handler after
SDL_Quit and backend destruction. I confirmed that quitting from the
launcher without starting a game returned normally on my Wii U. The SD
log covers only The Neverhood. I still need to distinguish direct Quit
from returning to the launcher after playing and then quitting.

I built `work/candidates/1.0.1-handoff-20261220/ScummVM.wuhb` (e3da8d9d).
I left the SD unchanged. This experiment defers final SD mount and heap
reclamation to process termination on clean foreground exit. It also
buffers Monkey Island Ogg CD tracks up to 4 MiB. In Cemu I verified
launcher Quit, direct Quit from the Neverhood demo and playback requests
for synthetic tracks 22 and 17 with Talkie v1.02. I still need console
tests and real streamed music. See plan §70, TEST-1.0.1.md and
`work/logs/quit-20261220/`.

## Direct Quit follow-up, 2026-12-18

I verified f056c6f7 on SD. Monkey Island Talkie v1.02 ran smoothly for
me. The Neverhood still froze on Wii U after direct Quit. The hardware
log reached ProcUI EXITING and video quit returned. The five-second
timeout seen in Cemu did not fire on hardware. The previous build had
no markers for the remaining shutdown steps.

I built `work/candidates/1.0.1-quit-20261218/ScummVM.wuhb` (4d1757de)
for the existing December 17 test installation. Keep the Classic ZIP.
This candidate restores normal SDL controller shutdown before video and
closes WUT sockets once before asking for the menu in the foreground.
It logs the rest of SDL_Quit, backend destruction and an exit handler.
I verified direct Quit from the English demo in Cemu via the timeout.
Hardware confirmation with the full USB game is pending. Preserve the
entire log before relaunch. See TEST-1.0.1.md, plan §69 and
`work/logs/quit-20261218/`. After approval I replaced only the SD WUHB
with 4d1757de and verified the full readback. The prior f056c6f7 is in
`work/candidates/1.0.1-exit-20261217/`. See the December 20 test above.

## 1.0.1 direct Quit test, 2026-12-17

On Wii U I applied both themes and could not reproduce the Blade Runner
report with 79cd0d18. The Neverhood still froze on **+ → Quit**. The SD
log confirms that USB cleanup returned before the ordinary log closed.

I built `work/candidates/1.0.1-exit-20261217/` (WUHB f056c6f7). Only the
WUHB changes from 79cd0d18. Use TEST-1.0.1.md and regression-test.mk for
the local SDL driver patch. A standard parity SDK build omits that patch.
I kept the shared SDK and published assets unchanged. In Cemu 2.6 the
previous WUHB stayed open after direct Quit from the Neverhood demo.
This test reached coreinit.exit(0) via the five-second foreground timeout.
The December 18 hardware result above supersedes that emulated result.
See plan §68 and `work/logs/exit-20261217/`.

## Earlier 1.0.1 regression test, 2026-12-17

I clarified the 1.0.0 candidate result. In The Neverhood, **+ → Quit**
froze the Wii U before it returned to the system menu, even though the
log closed. No new SD session was available. The 1.0.0 release is at
34ef7aa4. I kept its archives unchanged. For the test on top of that
installation use `work/candidates/1.0.1-test-20261217/` (WUHB 79cd0d18).
Only the WUHB and scummclassic.zip change. See TEST-1.0.1.md and plan §67.

I reproduced the missing DLCPathClearButton in both Classic variants
on the release WUHB. Both now open Global Options in Cemu without voice
data. The new test unmounts USB before SDL asks for the system menu.
Uninvited reached log closure after direct Quit in Cemu without Mocha.
I need physical testing of the menu handoff and the original reports for
Monkey Island 1 Talkie Ogg and Blade Runner, including the affected save.
The small speech cache, -O2 comparison and diagnostic logs use the test
makefile. Evidence is in `work/logs/regression-20261217/`.

## 1.0.0 prepared for my commit, 2026-12-16

I confirmed physical startup on Aroma with the corrected candidate
`7a89a796`. My December 16 SD log shows FAT on /dev/usb01, The Neverhood
(Windows, English) and log closure. The final WUHB `fd6f0ed3`
has the release version string. I checked the launcher, Uninvited demo,
in-game menu and clean exit in Cemu 2.6. The exact release still needs
physical testing. RPX outside Aroma and online services remain unverified.

Release files, checksums, source tree ID and my publishing guide are in
`work/releases/1.0.0/`. See RELEASE-1.0.0.md, plan §66 and
`work/logs/release-1.0.0/`. Use build-1.0.0.sh with the parity SDK.
The earlier build-release.sh is for 0.9.0. At preparation, wiiu-aroma-port
was at 9be6c099 with the release changes staged. I handle the commit,
push, v1.0.0 tag and publication. Check Git before inferring release status.

## 1.0.0 startup update, 2026-12-15

I reported 160-2200 on immediate physical launch of WUHB `c7a54cc2`.
The SD hash matched and the last log was from November 25. The RPX needed
78.47 MiB for text and temporary tables against the 64 MiB MochaPayload
code budget. This is a likely cause. The new package moves three RELA
tables to loader data, reducing that estimate to 60.21 MiB. It retains
the same ELF, 113 engine families, controller and USB fixes, and debug support.

The corrected candidate is `work/candidates/1.0.0-loader-20261215/`
(WUHB `7a89a796`, ZIP `85f38c5e`). Only the WUHB was replaced on SD with
my approval. Readback matched. Loader tests, Cemu launcher, remapping
and Uninvited passed. See plan §65 and
`work/logs/loader-20261215/`. I previously played on the November 25
Stark build in `work/candidates/0.9.0-stark-20261125/` (WUHB `b24d976a`).

## 1.0.0 remapping update, 2026-12-15

The preceding test package is `work/candidates/1.0.0-keymaps-20261215/`
(WUHB `c7a54cc2`, ZIP `f20b2cf8`). All 719 data files match the USB
candidate. Wii U keymap capture no longer opens the native keyboard.
I verified capture, timeout, persistence and ordinary text input in Cemu
2.6 using an Eye of the Beholder DOS profile without the game. In the
Uninvited demo, a per-game ZL click and a global debugger binding worked.
I also verified `debuglevel=0` and `-d` on 0.9.0. See README.md, plan §64
and `work/logs/keymaps-20261215/`. Hardware and actual EOB play are pending.

## 1.0.0 USB detection update, 2026-12-15

The previous test package is in `work/candidates/1.0.0-usb-20261215/`.
ZIP SHA-256 starts with `d6bb1a87`, WUHB with `e24eaaec`. Owners of the
December 10 candidate can replace just `wiiu/apps/ScummVM.wuhb`. Every
game resource in the ZIP matches that candidate. The port tries a full
FAT mount on usb01 and then usb02, using one stable `usb:/` alias and
enabling writes only after mount success. Host tests passed both orders
and save replacement on temporary disk images. Cemu opened the launcher
and Uninvited from SD. A real WFS plus FAT32 pair still needs testing
in both orders. See plan §63 and `work/logs/usb-20261215/`.

## 1.0.0 desktop engine candidate, 2026-12-10

I built the 113 runtime families in the 2026.4.0 PC comparison, validated
their linked symbols and 126 detection plugins, 24 subengine switches and all
51 desktop resource entries. The local candidate ZIP lives under
`work/candidates/1.0.0/`. Its BUILD-INFO records Git, SDK, ELF, RPX, WUHB and
ZIP hashes. The December 10 ZIP starts with `8fe3b6b8`. Its WUHB starts
with `f18c25d5`. All 720 runtime files match the private test SD byte-for-byte.
The preceding `e023ada9` WUHB showed the Stark modal with mods enabled and
TinyGL selected. The corrected WUHB reached the TLJ title in the same scenario.
It also drew the Gemini Rue menu, a Grim Fandango scene and the Uninvited
Macintosh demo title and game windows. The Wintermute 3D demo reached its
menu and a separate debug scene run drew the Warehouse. The RUNTIME-TESTS.txt
next to the ZIP identifies the screenshots and limitations. The MacBinary
parser regression suite passed on the host. Shadowgate still needs game data
from a supported edition for a direct test.

The isolated SDK is `r51-wut1.9.1-sdl2.32.7-parity-1.0.0`. Audio speech
samples, a rendered OpenGL triangle and a reliable ENet loopback were tested
with separate PowerPC probes in Cemu. See [the test notes](TEST-1.0.0.md) and
`work/logs/parity-1.0.0/` for evidence and limits. Physical-console startup,
3D speed, TLS and the browser overlay remain pending. Keep 0.9.0 as the
hardware-tested release. The two full build trees are 0.9.0 and 1.0.0. The
0.8.0 compatibility link resolves to archived packaging inputs.

## Workspace and reading map

The local workspace is now `/home/renan/Documentos/wiiu-dev/scummvm`, with the Git
checkout at `work/scummvm`. The former path below `VisualStudio` no longer
exists. Paths in historical build logs and publication guides may still refer
to that location; do not blindly execute them or rewrite preserved evidence.

Paths below are relative to the **outer workspace** unless marked checkout:

| Need | Read |
| --- | --- |
| Durable architecture/work rules | `AGENTS.md` and checkout `AGENTS.md` |
| Current user features/controls/audio | checkout `README.md` |
| Historical 0.9.0 engine/media candidate | checkout `backends/platform/sdl/wiiu/ENGINES-TEST-0.9.0.md` and `MEDIA-SDK.md` |
| Desktop parity inventory and porting priorities | [PC-PARITY-2026.4.0.md](PC-PARITY-2026.4.0.md), plan §54 and local `work/logs/pc-parity-2026.4.0-20261122/`. Official PC packages have 113 runtime families. Candidate 96242f5f links 19. |
| Current development / joint engine tests | checkout `backends/platform/sdl/wiiu/ENGINES-TEST-0.8.0.md` |
| Current prepared 0.9.0 release | checkout `backends/platform/sdl/wiiu/RELEASE-0.9.0.md` |
| Release SDK and nine SDL patches for 0.9.0 | checkout `backends/platform/sdl/wiiu/README.WIIU` |
| Full GamePad / Remote + Nunchuk controls | checkout `README.md`, Controls |
| Previous prepared release | checkout `backends/platform/sdl/wiiu/RELEASE-0.8.0.md` |
| Binary provenance/packages/checksums | `work/releases/0.9.0/BUILD-INFO.txt`, `SHA256SUMS.txt`, `PUBLISH.md` |
| Detailed history/evidence | `docs/WIIU_PORT_PLAN.md`, relevant complete sections |
| Older build packages after cleanup | `work/archives/builds-pruned-20261026/` |
| Native input and regression tests | checkout `backends/platform/sdl/wiiu/tests/` |
| SDK source/install and archived logs | shared `../sdk/sources/`, `../sdk/current/`, `../sdk/backups/`; project `work/logs/`; old SDK/source paths are compatibility links |
| VS Code in the shared `wiiu-dev` folder | `../.vscode/settings.json` selects `work/build-scummvm-wiiu-1.0.0/compile_commands.json` with 9,405 compilation entries. PowerPC syntax checks passed for both Wii U backend files, both shader files, HPL1, TwinE and TWP. An automatic configure run preserved the selected SDK profile and generated the same configuration as the application build. |

Plan sections: 26–27 renderer freeze; 28 Xeen/data/compatibility; 29–32 Curse
audio and QFG4 loading; 33 text editing/Vorbis; 34 controller keyboard;
35–36 Groovie FMV and 0.7.0; 38 original Wii Remote IR candidate; 42 button 2/C
swap and hardware feedback; 43 upstream 2026.4.0; 44 release 0.7.1;
45 storage cleanup and archival; 46 original combined 0.8.0 engine candidate;
47 SAGA, Kyra3 IO and FAT32 USB candidate; 48 IHNM opening skip fix;
49 IHNM success and pixel-precision IR candidate; 50 adaptive IR stabilization;
51 successful pointer/FAT mount report and USB browser navigation fix;
52 browser hardware success and final 0.8.0 release preparation;
53 the 0.9.0 TinyGL/AGS/media candidate and Wintermute 3D limitation.
Read the whole plan for an architectural audit or
when explicitly requested, not by default for every small follow-up.
`WIIU_IMPLEMENTATION_STATUS.md` describes the historical first integration,
not the current release. Missing outer files in a standalone clone mean local
evidence is unavailable; they do not imply the source port is absent.

## Prepared release 0.9.0 — 2026-11-26

I confirmed The Longest Journey (GOG, Windows, English) worked on my Wii U
with candidate a817fa1d. The November 25 log records detection, teardown
and successful closure. The earlier e21b8136 run covered Grim Fandango
(Windows, Brazilian Portuguese). See outer plan §60 and
`work/logs/release-0.9.0-20261126/`.

The final release uses the 19-engine media SDK profile, the same game code as
a817fa1d, the upstream 2026.4.0 base and the final `-wiiu-0.9.0` version.
The normal release helper stages Aroma and the experimental RPX. Local packages,
hashes, source-tree ID and GitHub release text are in `work/releases/0.9.0/`.
The final package awaits a separate Wii U test. I will commit, tag and push
the prepared files myself. Match the tagged source to BUILD-INFO.txt.

## Historical 0.9.0 Stark update — 2026-11-25

On my Wii U the modded-assets warning remained visible after pressing OK.
Runtime **a817fa1d** starts Stark with original assets on TinyGL-only builds,
including targets imported with mods enabled. Install the executable from
`work/candidates/0.9.0-stark-20261125/ScummVM.wuhb` over the November 24 app.
The matching game data are already in the November 24 installation. The update
reached the English demo title screen in Cemu 2.6; my GOG full edition on Wii U
still needs a retest. See outer plan §59 and `work/logs/stark-startup-20261125/`.

## Previous 0.9.0 startup candidate — 2026-11-24

I keep at most two full build trees under `work/`. On November 25 I kept
`build-scummvm-wiiu-0.9.0-test-20261124` (current build and VS Code database)
and `build-scummvm-wiiu-0.8.0` (release baseline for the current packager).
The hardware-tested recovery package is now
`work/archives/packages-20261125/ScummVM-wiiu-0.8.0-candidate-20261117-aroma.zip`
with the original `wiiu/apps/ScummVM.wuhb` inside. See plan §57 for older packages.

I fixed RPX section order for forward-only loader reads. Runtime **e21b8136**,
19 engines, original O2/media profile. The Nov 22 original fails the 4 MiB
read-window check at section 23. The Nov 17 baseline and corrected Nov 24
RPX pass. All compressed section payloads and CRCs survive the layout change.
The new WUHB reached the visible launcher in Cemu 2.6. The original RPX also
opens in Cemu. My Wii U log from November 24 identifies **e21b8136** and shows
Grim Fandango (Windows, Brazilian Portuguese) starting and exiting. I reported
normal play in that session. The next launch identified The Longest Journey
(GOG, Windows, English). My photo shows Stark's TinyGL modded-assets warning.
In the launcher, select The Longest Journey, open Game Options → Game, clear
**Load modded assets** and confirm. Reaching the game menu is still unverified.
The original log and photo are in `work/logs/grim-stark-20261124/` (plan §58).
Use `work/build-scummvm-wiiu-0.9.0-test-20261124/ScummVM.wuhb` (SHA-256
`fdcb2f8576a2df5642106414a8b36c70c0b15ca272253e7678aba518141049a2`).
Evidence in `work/logs/startup-20261124/` and outer plan §56.

## Launch failure reported on 2026-11-24

I reported Wii U system error **160-2203** immediately on launch during the
0.9.0 test. The photo shows the system error screen. My desktop ZIP and
extracted WUHB match the Nov 22 candidate hashes. The on-card bytes and a
matching startup log have not been verified. Pause tests of this candidate.
For recovery use the Nov 17 **6e1b8130** WUHB (earlier hardware success),
SHA-256 `3a3064bd15a5c3bd65374fd5d5c666a56db77e6d1b1b28cb70aa202b3e1f0d61`.
Keep the existing SD data and copy the log before opening the recovery build.
See outer plan §55 for the RPX comparison and pending A/B result.

## Current development: 0.9.0 engine/media candidate — 2026-11-22

- I requested GrimE/Monkey4, Stark, Wintermute (including Alpha Polaris), AGS,
  FLAC, PNG, FluidSynth/SF2 and video codecs for the next 0.9.0. Runtime source
  **96242f5f89e7954e2cfd472e96fb8693a3b26e08**, base 2026.4.0; identifier
  `0.9.0 candidate 20261122 (TinyGL / AGS / media)`, revision `-wiiu-96242f5f`.
- All 15 previous families plus **Grim/Monkey4, Stark, Wintermute 2D and AGS**
  are statically linked in one candidate. TinyGL software 3D uses the existing
  SDL surface for Grim/Stark. No OpenGL/hardware 3D or competing GX2/ProcUI loop.
  Previous backend/input/USB/runtime implementations remain unchanged.
- **Wintermute 3D / Alpha Polaris is not integrated yet.** This upstream
  snapshot explicitly disables its TinyGL 3D renderer constructor. `wme3d`
  stays off instead of exposing games without a working renderer; FoxTail/
  HeroCraft also off. The game needs a separate renderer milestone. Grim,
  Monkey4, TLJ and all AGS game editions still need console testing.
- New target libraries: FLAC 1.5.0, PNG 1.6.59, FreeType 2.14.1 (Stark),
  Theora 1.2.0, MPEG-2 0.5.1 and FluidSynth 2.5.6/SF2. Existing codecs/MT-32
  retained. FluidSynth has a real SDL2 mutex/TLS/time/thread OS abstraction;
  ScummVM owns audio/MIDI scheduling. No GLib/FFmpeg/platform audio drivers,
  SF3/libsndfile, network or parallel voice synthesis. No SoundFont bundled.
- Explicit SDK `../sdk/versions/r51-wut1.9.1-sdl2.32.7-media-20261122`;
  new libraries in a cloned stabilized-Pointer/USB profile. Compiler/WUT/SDL/
  USB unchanged. Doctor passes 2790 files/9 links. Recipe reproduced from
  checked archives in independent `media-repro-20261122` profile (2789/9).
  Sources/evidence: shared `sdk/sources/scummvm-media{,-repro}-20261122/` and
  `sdk/validation/20261122-scummvm-media/`. Base/current doctors and prepared
  0.8.0 checksums pass. SDK default and earlier artifacts remain unchanged.
- Fresh build **`work/build-scummvm-wiiu-0.9.0-test-20261122/`** includes
  Aroma ZIP SHA256 `cf0ae299308f69d39b67c1a8387c0e163f9dddc14a4e8e1f841c858730d1a6b0`;
  experimental RPX ZIP SHA256 `682ccae723cac96b33451908d254b26d29d5f3abe81d2d569934adc70e9af76b`.
  ELF/RPX/WUHB, BUILD-INFO, SHA256SUMS and both stages are present. Verifier:
  `work/package-0.9.0-test-20261122.py FULL_RUNTIME_COMMIT`. New game resources:
  grim-patch.lab, monkey4-patch.m4b, wintermute.zip and fonts.dat; all old data
  retained byte-for-byte, including generated Xeen mm.dat 1.3.
- Full cross-build, 19 static plugins, all old/new feature flags/decoder
  symbols, PPC ELF/imports/no strong undefineds, embedded RPX equality,
  unchanged icon/name, data/licenses/ZIP checks pass. Actual FluidSynth SDL
  OSAL + SF2 host ASan/UBSan tests pass synchronization/TLS/threads and five
  load/render/concurrent-MIDI/unload cycles. Linux/PPC QEMU runs actual SDK
  FLAC archives through six 16/24-bit PCM roundtrips; MPEG2 init/Theora invalid
  header are smoke tests only. No successful video playback test is claimed.
- **No console/Cemu test, FPS result or new-game compatibility confirmation**
  for this exact candidate. Next: install matching Aroma ZIP/resources, test
  original Grim/Monkey4, TLJ, representative AGS and Wintermute 2D games, SF2,
  identified FLAC/MPEG2/Theora assets, game exit/reentry and prior-game regression;
  copy the log before relaunch. Wintermute 3D remains a separate pending task.
  Normal build-release.sh still targets 0.8.0. No push/tag/upload/publication.
  Pre-existing SDK doc edits and unrelated Android caches preserved. Plan §53.

## Prepared release 0.8.0 — 2026-11-18

- I reported **“Agora sim, funcionou perfeitamente”** after the USB browser
  candidate **6e1b8130**, then requested preparing 0.8.0 for GitHub with full
  Pointer, USB game loading and every integrated engine in README.
- New log archived byte-for-byte in
  `work/logs/release-0.8.0-20261118-baseline/scummvm.log`, 3392 bytes/48 lines,
  SHA256 `5d155c6dfc30e9f2b913826dc544517b5c1060db13d1bdd60ff4a30eba29ef94`.
  November 17 17:46:01–17:47:20: exact 6e1b8130, successful FAT USB mount,
  Blade Runner Windows/English startup and clean Quit. The report confirms the
  browser/loading scenario; the log does not print the game path or establish
  USB save/load/overwrite/relaunch durability. No drive model/port was supplied.
- Exact runtime/release source **4f0ddec1300f969d875124e65e9a2712480349db**, port **0.8.0**,
  base **2026.4.0**, revision `-wiiu-4f0ddec1`. Future tag **v0.8.0** must
  point to this commit, not the later handoff HEAD. Implementations/SDL patches
  equal confirmed 6e1b8130; changes are version/build/staging/docs and disabling
  candidate diagnostics. The final binary has no separate console/Cemu run.
- Root README now lists **all 15 static engine families**, complete physical
  GamePad/Remote+Nunchuk controls, stabilized IR, FAT32 USB and optional Save
  Path instructions. EOB III unsupported; Rebel I/II use SCUMM and Scalpel/Rose
  Tattoo use Sherlock. Broad game support is integration, not full playthroughs.
- `build-release.sh` now builds the complete combined profile with diagnostics
  OFF, requires USB dependencies and stabilized SDL; normal staging includes
  all nine SDL patches, USB patches, reproduction recipes and licenses.
- Fresh build `work/build-scummvm-wiiu-0.8.0/`, explicitly pinned SDK
  `../sdk/versions/r51-wut1.9.1-sdl2.32.7-stable-pointer-20261105`.
  Doctor passes 2611 files/6 links; default/current and SDK bytes unchanged.
  Engine/codec feature parity with Nov17; all 15 static plugins/subengines,
  no strong undefineds, expected imports, embedded RPX, unchanged ScummVM icon/
  name, data and ZIP/layout/XML/licenses pass. mm.dat 1.3, kyra.dat INDEX123
  and darkseed.dat verified. USB owner/browser ASan/UBSan mocks and negative
  release SDK/diagnostic guards pass; unchanged earlier input/Kyra/SAGA tests
  remain applicable. Host/cross-build validation is not new hardware evidence.
- Upload assets in **`work/releases/0.8.0/`**:
  Aroma ZIP SHA256 `2fa73dcbbb2f2fc7ba45efd722aa047b041413c2ca516db739bfd44abd611abf`;
  RPX experimental ZIP SHA256 `d94db7ccb46b07eec112fff158eae49a4383135adb2cabd4621dbb682c8322e6`;
  RELEASE-NOTES.md, BUILD-INFO.txt and SHA256SUMS.txt. Local **PUBLISH.md**
  gives the Portuguese publication steps; RELEASE-BODY.md is ready English
  GitHub text. Verifier `work/package-0.8.0.py FULL_RUNTIME_COMMIT`.
- Read-only GitHub refs on Nov18: branch/default and v0.7.1 at 7e5edef3;
  v0.8.0 absent. **No push, tag creation, upload or publication performed.**
  Non-Aroma RPX and targeted USB-save durability remain unverified. Older
  candidates/releases, original log, unrelated SDK doc diff and Android caches
  preserved. Detailed evidence: plan section 52 and `work/logs/release-0.8.0-*`.
- Next: publish manually following PUBLISH.md, or optionally run the exact
  final Aroma ZIP before publication. Further game/save testing is separate;
  do not rebuild these prepared assets just to refresh the handoff.

## Predecessor: SD/USB browser navigation — 2026-11-17

- Runtime **6e1b8130f207cd65325f94badcacc8c37daac817**, upstream 2026.4.0,
  `0.8.0 candidate 20261117 (USB browser navigation)`. Same complete engine/
  codec profile and nine-patch SDL as the pointer candidate. At packaging it had no console result; my November 18 success report is
  recorded in the current release section above.
- I reported the Remote pointer **excellent** with **6666255d**; my new log
  identifies that exact build in the November 16 22:55:59–22:59:46 session.
  It also proves **FAT USB mounted at usb:/** and clean shutdown. USB game
  reads/saves are still unverified. Evidence archived byte-for-byte:
  `work/logs/remote-success-usb-20261117/scummvm.log`, 3208 bytes/37 lines,
  SHA256 `9dc0ed778e3e42e267d94612519dfc9f62c1f6f345645a55c679eead4860a47f`.
- I then reported Up stopped at a root showing `vol`, with no drive list.
  The exact path field/drive model/port were not supplied; path editing was
  not tried. My Wii U Menu incompatible/format prompt is separate from the
  successful ScummVM FAT mount. No reformat is needed for this reported mount.
- WUT registers the default libc device `fs` and sets cwd to
  `fs:/vol/external01`, but drives were registered without that prefix.
  Old navigation could miss the SD boundary and reach a physical root with no
  drive-list parent. An explicit `/` also selected that physical root, while
  the virtual root used an empty path that did not persist as a root node.
- Wii U-only changes in `backends/fs/posix-drives/posix-drives-fs.cpp` normalize
  `fs:/...` aliases and give the virtual drive list the stable path `/`.
  Up from `/vol` or SD/USB now reaches that list; reopening or typing `/`
  recreates it. `usb:` keeps its driver prefix. Actual current-directory and
  relative-file semantics are preserved; other platforms retain their behavior.
- `tests/usb/browser.py` compiles actual drive nodes/factory and the actual
  normalizer with mock libc/string/stream transport. Baseline fails the FSA
  alias traversal; new ASan/UBSan tests pass aliases, physical-root recovery,
  Up from SD/USB, root persistence, typed paths, child directory types and
  SD-only enumeration, in both d_type/stat modes. Native POSIX regression and
  actual USB owner lifecycle tests pass. These do not execute the real GUI or
  physical game/save IO. The exact user path was not reproduced from a trace.
- Same pinned SDK `../sdk/versions/r51-wut1.9.1-sdl2.32.7-stable-pointer-20261105`;
  doctor passes. SDL SHA256 remains
  `c7dd4529c74845db23d833b2166d6cece6bcf83f796323ba00ffd9f85e1fe552`.
  Mount/USB owner, input, SAGA/Kyra and resources remain byte-equal to the
  previous implementation. Full cross-build/final revision relink, imports/
  no strong undefineds, embedded RPX, name/icon/data/ZIP/licenses checks pass.
- Artifacts: `work/build-scummvm-wiiu-0.8.0-test-20261117/`. Aroma ZIP
  `ScummVM-wiiu-0.8.0-candidate-20261117-aroma.zip`, SHA256
  `c1cd3d1b6173a133e4fec077c85606a8ba00fcc72c0ce3b55b201426209c0d5e`.
  Also RPX ZIP, ELF/RPX/WUHB, BUILD-INFO/SHA256SUMS and updated test guide.
  Verifier: `work/package-0.8.0-test-20261117.py FULL_RUNTIME_COMMIT`.
  Evidence: plan section 51 and `work/logs/usb-browser-*20261117*`.
- Next: Add Game → Go up → `/` listing external01/ and usb:/, enter a USB
  game folder and test startup; close/reopen browser, return from both devices,
  SD-only startup and optional spare USB save/load/overwrite/relaunch. Copy
  the log. Broader engines/final 0.8.0 remain pending. Older packages, SDK
  default, original log and unrelated doc/Android changes preserved. No
  push/tag/publication or formatting/configuration/save migration performed.

## Predecessor: adaptive IR stabilization — 2026-11-05

- Runtime **6666255db53d008d678903244955afe4771b86f2**, upstream 2026.4.0,
  `0.8.0 candidate 20261105 (Remote pointer stabilization)`. All combined
  engines/codecs, confirmed SAGA/Kyra fixes and pending FAT USB retained.
  My November 17 report calls the pointer excellent; the November 16 log
  confirms this runtime, successful FAT USB mount and clean shutdown (above).
- I reported smoother motion but excessive stationary jitter compared with
  the Wii U Menu after the last delivered October 30 candidate (**51ae1b0d**
  by conversation context; no new log/build ID supplied). This is a hardware
  scenario report, not full regression coverage. No new raw IR trace, display
  mode or Remote model was supplied. Evidence/baseline:
  `work/logs/remote-stability-20261105-baseline/`.
- Patch 9 `sdl2-wiimote-stability.patch` retains 1–8 and adds a speed-adaptive
  low-pass filter before integer conversion. It independently implements the
  1 Euro principle (Casiez/Roussel/Vogel, CHI 2012), not Nintendo's menu code.
  0.8 Hz minimum / beta 0.03 / derivative 1 Hz, in 1280x720 reference units.
  No spatial dead zone; stronger stabilization near rest, more response during
  motion. Smoothing introduces some tracking delay; buttons remain immediate
  at the filtered cursor. Per-channel elapsed-time state resets on invalid IR,
  ownership loss, resize, suspend/disconnect or gaps >250 ms. Same-tick polls
  do not advance. Touch/stick arbitration and existing releases remain.
- Actual helper/adapter ASan/UBSan: raw predecessor fails stationary-noise
  regression (RMS ratio 1.018, x span 8 pixels). New synthetic noise at
  8/16/33 ms and 854/1280/1920 widths gives RMS .245–.318 and x span 1–2 pixels.
  24 timed slow ramps preserve one-pixel steps, <=3.13-pixel lag at 15.625 px/s,
  and final convergence. Synthetic 300 px/s fast ramp delay stays <32 ms after
  startup; reversal/clicks/cycle-of-life/native keyboard pass. These are mocks,
  not physical tracking/noise, end-to-end latency or console FPS measurements.
- Pin `../sdk/versions/r51-wut1.9.1-sdl2.32.7-stable-pointer-20261105` before
  sourcing env.sh. Based on preserved October 30 profile; only SDL rebuilt.
  New libSDL2.a SHA256
  `c7dd4529c74845db23d833b2166d6cece6bcf83f796323ba00ffd9f85e1fe552`.
  Compiler/WUT/codecs/USB unchanged; `current` unchanged. Nine patches plus
  KPADError reproduce every modified SDL file. Doctor passes 2611 files/6 links;
  old profile/default manifests and October 30 package checksums still pass.
  Reproduction: POINTER-SDK.md/build-pointer-sdk.sh; shared evidence:
  `../sdk/validation/20261105-pointer-stability/REPORT.md`.
- Fresh full cross-build/package checks pass: engine/codec feature equality,
  SAGA/Kyra/USB/adapter source equality, imports/no strong undefineds, RPX/WUHB
  equality, unchanged name/icon/data, nine patches/licenses and ZIP integrity.
  Artifacts: `work/build-scummvm-wiiu-0.8.0-test-20261105/`. Aroma ZIP
  `ScummVM-wiiu-0.8.0-candidate-20261105-aroma.zip`, SHA256
  `28195d38ffe50954ae4e1f60b4f38d30fc8bd24df4b022f1e5a6f11eeb582469`.
  RPX ZIP/ELF/RPX/WUHB, BUILD-INFO/SHA256SUMS and test guides also present.
  Verifier: `work/package-0.8.0-test-20261105.py FULL_RUNTIME_COMMIT`.
- Next hardware comparison: stationary jitter/small launcher targets, slow
  diagonals/A drag, quick motion/reversal and delay feel in launcher + a game,
  GamePad/Nunchuk handover, keyboard, HOME/disconnect/Quit, then copied log.
  Physical USB/broader engines still pending. No push/tag/publication. Older
  binaries, unrelated dirty docs and Android caches are preserved. Detailed
  evidence: plan section 50, `work/logs/remote-stability-*20261105*`.

## Predecessor: Wii Remote pointer precision — 2026-10-30

- Runtime **51ae1b0d6f5d8c833b7edad48aed0b90c62511da**, upstream 2026.4.0,
  `0.8.0 candidate 20261030 (Remote pointer precision)`. Complete combined
  engine/codec profile, Kyra IO, SAGA input fix and pending FAT USB retained.
  My November 5 follow-up reports smoother motion but excessive stationary
  jitter, referring to the last delivered candidate; no fresh log was supplied.
- I reported **IHNM worked perfectly** with **8d242742**. New evidence is the
  October 29 20:02–20:04 session, archived unchanged in
  `work/logs/remote-precision-20261030-baseline/scummvm.log`, 6408 bytes/97 lines,
  SHA256 `31cf7794273a5cd09fc26e0cf60e92b0df14c54198603f313cddbd42ba8e5925`.
  It records an accepted opening skip, interactive character/chapter clicks
  and clean Quit. No raw IR sample trace or physical USB test is present.
- My next report describes grid-like slow Remote motion. The actual SDL helper
  had a width/320 deadband for its active owner: 4 display pixels at 720p,
  6 at 1080p, including drags. Eighth incremental patch
  `sdl2-wiimote-precision.patch` reports every changed pixel for the owner.
  Touch/stick acquisition hysteresis and the 350 ms yield remain. Identical
  positions are silent; no extra averaging delay, reads or engine timing change.
- A final slow-ramp host regression fails against the old helper with 16 moves
  in 4-pixel steps over 64 pixels at 720p. Updated actual-code ASan/UBSan mocks
  pass 24 horizontal/vertical/diagonal ramp cases, both directions, 320/854/
  1280/1920 widths, hover/held drag, same-pixel noise, ownership, clicks, invalid
  tracking, multiple Remotes, disconnect/suspend and tick wrap. Native keyboard
  tests pass. This does not measure physical IR noise or console smoothness.
- Pin **`../sdk/versions/r51-wut1.9.1-sdl2.32.7-pointer-20261030`** before
  sourcing shared env.sh. Based on the preserved USB profile; only SDL rebuilt,
  with eight patches + the existing KPADError fix. Toolchain/WUT/codecs/USB
  libraries are byte-equal to the base. New SDL SHA256
  `379f97bb867c2d1da9903a98735ea9433d6f4ba7dbaf916b53d498efbf43555d`.
  `current` is unchanged. Reproduction: POINTER-SDK.md / build-pointer-sdk.sh;
  shared SDK evidence `../sdk/validation/20261030-pointer/REPORT.md`.
- Fresh full cross-build, linked engines/codecs, no strong undefineds, imports,
  embedded RPX, unchanged icon/name/data, eight patches/licenses and ZIP checks
  pass. SAGA source equals confirmed 8d242742; Kyra/USB/adapter unchanged.
  SDK doctor passes; prior default/USB manifests and October 29 package hashes
  still pass. Unrelated documentation diff and Android caches are preserved.
- Artifacts: `work/build-scummvm-wiiu-0.8.0-test-20261030/`. Aroma ZIP
  `ScummVM-wiiu-0.8.0-candidate-20261030-aroma.zip`, SHA256
  `8ddfb9bd05e49983c0d4bfdc9f36e5ee0a8d664fe0b66cddde53f965987cf2ee`.
  RPX ZIP, ELF/RPX/WUHB, BUILD-INFO/SHA256SUMS and test guides also present.
  Verifier: `work/package-0.8.0-test-20261030.py FULL_RUNTIME_COMMIT`.
  Evidence: plan section 49 and `work/logs/remote-precision-*20261030*`.
- Next: compare slow IR motion/small targets and A drag in launcher + a game,
  stationary jitter, GamePad touch/sticks and Nunchuk handover, keyboard,
  HOME/disconnect/Quit; copy log. Physical USB and broader 0.8.0 game tests
  remain pending. No push/tag/publication or old package replacement.

## Predecessor: IHNM opening skip fix — 2026-10-29

- Runtime **8d242742c53e964ba4378c1dc2bf09a243053861**, upstream 2026.4.0,
  `0.8.0 candidate 20261029 (SAGA intro input)`, revision `-wiiu-8d242742`.
  All engines/codecs/data, the confirmed Kyra IO change and pending FAT USB
  implementation retained. I subsequently reported IHNM working perfectly;
  the October 29 log is archived in the current development section above.
- I reported **Kyrandia 3 worked perfectly** with predecessor **7cd5beaa**.
  IHNM DOS/English started, but I initially described no controls/cursor;
  I clarified this was **during the opening, with Y unable to skip**. This is
  not evidence of missing mouse controls in character selection/gameplay.
  **USB explicitly not tested.** New log is the October 28 21:11–21:17 session,
  archived unchanged at `work/logs/saga-input-20261029-baseline/`, SHA256
  `a3cae78031eda5419722134aed6069d834f222c27626a338c11215132652ba01`.
  It shows ongoing IHNM cutaways, keyboard cancellation, launcher return,
  Kyra3 and clean Quit. Large AUD initializations: 487/499 ms; total scene
  entries include movement/animations and are not frozen-IO measurements.
- SAGA's game shortcut map had no JOY_Y Escape and was disabled for video/
  cutaway/null panels. The separate IHNM intro poll ignored keymapped actions.
  Fixed panel/text map selection before polling, including first-press input;
  initialized panel state and removed conflicting unconditional map re-enables.
  Original map/action IDs and keyboard bindings retained. Y/Remote 2 skips;
  X/Nunchuk Z skips speech; L/Remote 1 opens original options where allowed.
  Logo/title also accepts Wii U A/B/touch/IR clicks. Cursor remains intentionally
  hidden during videos; existing show/restore behavior is preserved.
- Actual SAGA factory/panel routing/intro and normal input consumers pass host
  ASan/UBSan with mocked keymapper/event transport in portable, Wii U and
  diagnostic builds: first skip, custom actions, mouse press/release, options,
  exclusive panel maps, save/status text and global map state. This is not
  hardware or game progression validation. Bounded WIIU_SAGA_INPUT_DIAGNOSTICS
  records panel/cursor requests and accepted skip/click/action events; existing
  Kyra diagnostic limits retained, other detailed traces off.
- Fresh full build: `work/build-scummvm-wiiu-0.8.0-test-20261029/`. Aroma ZIP
  `ScummVM-wiiu-0.8.0-candidate-20261029-aroma.zip`, SHA256
  `a6e53a3f7b4048098326bbba563dd5747328beca69203f1ef5341ed850c0e0a4`.
  RPX ZIP/ELF/WUHB, BUILD-INFO/SHA256SUMS and updated guides also present.
  Verifier: `work/package-0.8.0-test-20261029.py FULL_RUNTIME_COMMIT`.
  All required engines/symbols, codec equality, no strong undefineds, unchanged
  imports/icon/name, embedded RPX, data/ZIP/licenses and pinned SDK doctor pass.
- Pin the same **USB SDK profile dated 20261028** as below; no SDK/profile/
  default changes. Kyra, USB and input backend source are byte-equal to
  7cd5beaa; old packages and unrelated doc diff/Android caches are preserved.
  No push/tag/publication. Evidence: plan section 48 and `work/logs/*20261029*`.
  My subsequent report confirms IHNM in the tested scenario. USB remains
  pending separately; 0.8.0 final still depends on the broader game tests.

## Predecessor: SAGA / Kyra IO / FAT USB candidate — 2026-10-28

- Runtime/source **7cd5beaac29de66257719985dd1fbdb7f2718053**, based on upstream
  2026.4.0. Identity: `0.8.0 candidate 20261028 (SAGA / Kyra IO / FAT USB)`,
  revision `-wiiu-7cd5beaa`. Final 0.8.0 is still pending hardware results.
- My supplied Oct 27 log identifies predecessor **67e2ae12**. I reported Simon
  1 (CD/Windows/English), Sword1 (GOG/Windows/English) and Gob3 (CD v1.02/DOS/
  English) working perfectly. Kyra3 DOS/English is playable but I reported
  approximately 4-second scene stalls. The log has no per-scene timings and
  does not establish a cause. Archived unchanged at
  `work/logs/io-saga-usb-20261028-baseline/scummvm-67e2ae12-20261027.log`, SHA256
  `6fa0b7bdf40fcf8bd590e69fad7f251e1b2e27055aa8a5e80edb15a5b7407600`.
- Added static **SAGA + IHNM** for I Have No Mouth, and I Must Scream. All
  previous engines, codecs and data retained; no additional engine-data archive.
  The guide now lists 23 game IDs. No new game's Wii U compatibility is implied.
- Wii U AUD input now has a bounded 64 KiB Common buffer per sound, targeting
  thousands of per-chunk seeks in the duration scan on music changes. Actual
  decoder/buffer host tests preserve samples, duration, seek/rewind and ownership.
  2,000 synthetic 2,048-byte chunks: 4,004 reads/2,001 seeks -> 63 reads/63 seeks.
  This is not console timing or proof of fixing Kyra3. `WIIU_KYRA_IO_DIAGNOSTICS`
  records up to 24 AUD initializations and 24 Kyra3 transitions; other tracing off.
- **FAT32 USB hardware candidate:** libfat + Mocha raw USB, one PC-readable
  drive connected before launch, 512-byte logical sectors and MBR (or FAT
  volume without table). `usb:/` is listed only after mounting. Games and an
  explicitly selected save path use existing ScummVM FS/save abstractions;
  SD config/log/data/default saves stay unchanged. No migration or formatting.
  NTFS/exFAT/GPT/Wii U encrypted WFS/multiple drives/hot removal are excluded.
  Mount owned by a static main object, flushed after backend destruction,
  including SDL quit/fatalError `exit()` paths. No SD remount or new ProcUI loop.
- Pin SDK **`../sdk/versions/r51-wut1.9.1-sdl2.32.7-usb-20261028`** explicitly
  before sourcing env.sh. **Shared current remains the earlier r51 profile**;
  it lacks these USB dependencies. Compiler/WUT/SDL/codecs unchanged; new local
  libfat/libmocha patches fix Mocha/newlib types, partition locking, aligned/
  partial cache allocation and mirrored FAT writes. Sources/patches/licenses
  preserved; README.WIIU + USB-SDK.md + build-usb-sdk.sh explain reproduction.
- Full cross-build, final revision relink, linked SAGA/IHNM + previous engines,
  required flags, no strong undefineds, unchanged import modules, embedded RPX,
  unchanged name/icon, ZIP contents/licenses/data and SDK doctors pass. Host
  ASan/UBSan owner tests include init/mount failure, collision, repeated mount
  and exit() order. Actual libfat MBR/VBR image tests pass concurrent game reads
  plus save overwrite/fsync/close, external mtools bytes and clean fsck.fat.
  At packaging this binary had no hardware test. My subsequent 7cd5beaa
  Kyra3 success/IHNM opening failure and untested USB are recorded above.
- Artifacts: `work/build-scummvm-wiiu-0.8.0-test-20261028/`:
  `ScummVM-wiiu-0.8.0-candidate-20261028-aroma.zip`, SHA256
  `b9de11fd397ba00f431c8736d1d4f16c8290e357b58922635235dd852fc1231e`;
  separate experimental RPX ZIP, BUILD-INFO/SHA256SUMS, guides and ELF/RPX/WUHB.
  Verifier: `work/package-0.8.0-test-20261028.py FULL_RUNTIME_COMMIT`.
  Main guide: checkout `backends/platform/sdl/wiiu/ENGINES-TEST-0.8.0.md`.
- Next hardware checks: same Kyra scenes on SD + copied timing log; IHNM;
  FAT32 USB Add Game, save/load/overwrite, Quit/relaunch/reload, HOME/return,
  SD-only startup and a previously working SD game. Keep the drive connected
  until exit; cancel the Wii U Menu's format prompt for a FAT32 test drive.
  Record model/power/layout and SD vs USB game/save paths. Older three build/
  release groups and pre-existing doc diff/Android caches preserved. No push,
  tag or publication. Detail: plan section 47; `work/logs/*20261028*`; shared
  SDK report `../sdk/validation/20261028-usb/REPORT.md`.

## Predecessor: combined 0.8.0 engine candidate — 2026-10-26

- I requested all engines in one build for joint hardware tests. Source/binary
  **67e2ae127bdf0101d25290e50908e3af97c398fd**, upstream 2026.4.0. Identity:
  `0.8.0 candidate 20261026 (expanded engines)`, revision `-wiiu-67e2ae12`.
- Added static Tinsel, Sword1, Sword2, AGOS, Gob, Kyra/EOB, Darkseed and
  Sherlock. All previous engines/codecs/features remain. Rebel Assault I/II
  already use SCUMM v7/v8; Sherlock covers Scalpel and Rose Tattoo.
  EOB I/II enabled; **EOB III is not implemented by this base** and excluded.
  AGOS2/LoL/Rebel2 PSX/HE/MM1/TinyGL remain off; original PC editions targeted.
- Fresh candidate build with unchanged pinned r51 SDK/seven SDL patches. SDK
  doctor, full cross-build, all linked engine/subengine symbols, required flags,
  no strong undefineds, RPX imports, embedded RPX equality, name/icon and ZIP
  data/licenses pass. No prior codec/component was disabled. Backend input,
  keyboard, rendering and audio code are unchanged from 0.7.1.
- Added bundled kyra.dat (INDEX 123/MD5 checked) and darkseed.dat (ZIP checked).
  All other engine/theme/translation bytes equal 0.7.1; generated Xeen 1.3
  remains in both stages. Sword SMK/DXA works at decoder/build level; old MP2
  cutscenes need the still-disabled MPEG-2 codec. Runtime testing is pending.
- Artifacts: `work/build-scummvm-wiiu-0.8.0-test-20261026/`:
  `ScummVM-wiiu-0.8.0-candidate-20261026-aroma.zip`, SHA256
  `76e2c6cc3a409756611e7fd6ae631f842ddb2468f6ff273c010bc58e6b1b2337`;
  separate RPX ZIP, ELF/RPX/WUHB, BUILD-INFO, SHA256SUMS and test template.
  Verifier: `work/package-0.8.0-test-20261026.py FULL_RUNTIME_COMMIT`.
- Guide: checkout `backends/platform/sdl/wiiu/ENGINES-TEST-0.8.0.md`; 22 game
  IDs/checklist and `TEST-RESULTS-0.8.0.md`. Bundled root TESTING.md and
  TEST-RESULTS.md provide the same information. At packaging time all 22 games awaited tests. My later October 27 report
  and log are recorded in the current section above; the original ZIP is intact.
  Non-Aroma RPX remains unverified. 0.8.0 is not a finished release yet.
- Existing 0.7.1 and tested 2026.4.0 packages/builds are intact; a new third
  build directory exists for this candidate. No SDK changes, push, tag or
  publication. Pre-existing r51 docs and Android caches preserved. Detailed
  evidence: plan section 46 and `work/logs/engines-0.8.0-20261026-*`.

## Storage cleanup — 2026-10-26

- I authorized deleting obsolete builds to save disk space. At that cleanup,
  two full compilation trees were retained: `work/build-scummvm-wiiu-0.7.1/` and the tested
  `work/build-scummvm-wiiu-2026.4.0/`. All `work/releases/` files are unchanged.
- 16 older build trees were removed after their 31 original ZIPs, RPX/WUHB,
  config/checksum/build records and otherwise-unique staging files were
  archived and verified. Archive: `work/archives/builds-pruned-20261026/`,
  with the former build names as children. Old debug ELF/object/library/
  dependency outputs were discarded. Net recovery: approximately **12.19 GiB**
  after the 848 MiB archive; workspace work/ is now about 4.2 GiB.
- SHA256 verification covers all 5002 files in the two retained trees and
  releases. 0.7.1, retained 2026.4.0 and archived Remote SHA256SUMS pass.
  Source/Git, SDK/default, existing logs and unrelated Android caches remain.
- Old build paths below and in historical logs now refer to removed caches;
  use the archive's same-named child for preserved packages/records. No
  compatibility links recreate build paths. Old packaging helpers need a
  fresh matching source/SDK build; never compile into the evidence archive.
- Audit: `work/logs/build-cleanup-20261026/REPORT.md`, JSON inventories and
  before/after hashes. Plan section 45. No binaries rebuilt or publication
  performed; this cleanup does not update release-publication status.

## Prepared release 0.7.1 — 2026-10-22

- I reported “O teste foi um sucesso” for the delivered upstream 2026.4.0
  predecessor **90b6e646**, Aroma ZIP SHA256
  `10e09be18d6f31731dce9659241f4948276229f5efb5aac8730eb269c7d08d0c`.
  No new log/game/scenario/model details supplied; preserve this as a user
  success report, not a comprehensive regression matrix.
- I requested preparing **0.7.1 for GitHub** and all physical GamePad and
  Wii Remote + Nunchuk buttons in README. Complete tables now cover sticks,
  D-pad, face/shoulder/trigger/stick-click/system buttons, equivalent inputs,
  IR vs analog precision, native keyboard, remapping and Xeen exceptions.
- Exact runtime/release source: **56bbe22e8c7350aa15bf25f7a030fdc633c130af**.
  Intended future tag: v0.7.1 at that commit, not later handoff HEAD.
  Upstream remains 2026.4.0; community version now 0.7.1. Runtime identifier:
  `2026.4.0-wiiu-56bbe22e`. Only port version metadata, build/staging defaults
  and docs differ from the tested predecessor; runtime implementations match.
- Fresh build: `work/build-scummvm-wiiu-0.7.1/`, same pinned r51 SDK, engine/
  codec flags and seven patches, diagnostics off. SDK doctor verified all
  2602 files and 6 symlinks. Config.h, compiler/linker flags and all packaged
  engine/theme/translation data match the tested predecessor exactly.
  Cross-build, ELF/PPC/imports/no strong undefineds, embedded RPX equality,
  unchanged icon, committed docs, ZIP CRC/layout/XML/licenses passed.
- Assets: `work/releases/0.7.1/`:
  Aroma ZIP SHA256 `fc706fbc5cea130f4263f8a253d3b27a4a901fce019787da16aa130e3879beb3`;
  experimental RPX ZIP SHA256
  `00d1e79a0fc3af84745b82329d488a0c88d8cb7544d43353a392bd9be4879488`.
  Also BUILD-INFO, SHA256SUMS and RELEASE-NOTES. Local PUBLISH.md and
  RELEASE-BODY.md prepare the exact source/tag/assets and GitHub text.
  Verifier: `work/package-0.7.1.py FULL_RUNTIME_COMMIT`.
- No separate hardware/Cemu run of the newly versioned 0.7.1 binary. Non-Aroma
  RPX, specific older pending scenarios and broader compatibility remain
  unverified. The reported predecessor success is recorded in public notes.
- **Prepared locally; no push, v0.7.1 tag or GitHub Release created.** Read-only
  fork check found default wiiu-aroma-port and v0.7.0 both at bc0452e7;
  v0.7.1 absent at check. Recheck before future publication. Older packages,
  SDK/default and Android caches preserved. Install ZIPs use committed
  README.WIIU, keeping unrelated local SDK-validation edits out of assets.
- Notes: checkout `backends/platform/sdl/wiiu/RELEASE-0.7.1.md`; detailed
  evidence in plan section 44 and `work/logs/release-0.7.1-*`.

## Upstream 2026.4.0 predecessor — 2026-10-21

- Official ScummVM **2026.4.0** tag merged, upstream commit
  `7d2709da5136866589f7602f5f5a7b17de03420e`; merge milestone `c3a4d080`.
  Runtime/package source: **`90b6e6461bff438c80d25af97e0560234711731f`**.
  That candidate used community Wii U version 0.7.0, independently of its base.
- Fresh full profile built with shared r51/GCC 16.2.0, all seven existing SDL
  patches and diagnostic/test macros disabled. Wii Remote adapter is byte-for-
  byte identical to confirmed `d37ee3f4`: 2 = Escape/back, Nunchuk C = slow
  analog pointer. Native keyboard/touch/audio/rendering/IO changes remain.
- Two merge conflicts resolved: preserve upstream event-manager purge instead
  of polling in Engine destruction; retain upstream SDL 1.x timer fallback
  alongside optional Wii U probes. Other touched port files merged cleanly.
- Input/IR/native keyboard ASan/UBSan host mocks, renderer/timer, SCI/BUN IO,
  MM keymaps, Groovie buffering and actual SDL pixel-conversion checks passed.
  Full cross-build/revision relink, ELF/PPC/imports/no strong undefineds,
  embedded RPX equality, unchanged icon, ZIP integrity/data/licenses passed.
  Generated Xeen mm.dat 1.3 restored to both stages; official translations used.
- Artifacts: `work/build-scummvm-wiiu-2026.4.0/`:
  `ScummVM-wiiu-2026.4.0-aroma.zip` (SHA256
  `10e09be18d6f31731dce9659241f4948276229f5efb5aac8730eb269c7d08d0c`),
  separate experimental RPX ZIP, ELF/RPX/WUHB, BUILD-INFO and SHA256SUMS.
  Verifier: `work/package-upstream-2026.4.0.py` (pass full runtime revision).
  Notes: checkout `backends/platform/sdl/wiiu/UPSTREAM-2026.4.0.md`.
- On October 22 I reported a successful console test of this exact delivered
  candidate before requesting 0.7.1. No new log/scenario details were supplied.
  Earlier “Tudo certo” feedback belongs to d37ee3f4. RPX remains unverified.
- SDK files/default, previous packages and unrelated Android caches untouched.
  Existing r51 documentation edits remain separate. No push/publication or Wii U
  release tag; the official upstream tag was fetched locally for integration.
  Detailed evidence: plan section 43 and `work/logs/upstream-2026.4.0-*`.

## Shared SDK r51 update — 2026-10-21

- Shared default now selects `sdk/versions/r51-wut1.9.1-sdl2.32.7-local`:
  devkitPPC r51/GCC 16.2.0, binutils 2.47.20260726 and newlib 4.6.0.
  WUT/SDL/zlib/JPEG/MP3/Ogg/Vorbis were rebuilt; all seven SDL patches and
  WUT compatibility fixes remain. Stable wut-tools stays at 1.3.4.
- Source **`6fe9a88e6d53f4184dc2300e5c26afb5f7226a5a`**, no tracked changes at
  build time, completed `build-release.sh` in a new directory with all 0.7.0
  engines/features and diagnostics disabled. ELF/PPC, imports, no strong
  undefineds, embedded RPX equality and generated Xeen 1.3 in both stages pass.
  NeptuneGX and SDL/CMake smoke also passed before switching `current`.
- Evidence/artifacts: `../sdk/validation/20261021-r51/`, relative to the outer
  ScummVM workspace; see `REPORT.md`, `BUILD-INFO.json` and `SHA256SUMS.txt`.
  New SDL archive SHA256:
  `81db9275bbd57dd5fb7bd95d62a4c8da2f22f44db9c3ce3d6b30e00077c08d34`.
- This is local cross-build/package validation, **not hardware/Cemu testing**
  or a replacement 0.7.0/Remote release. Existing package hashes and the r50
  profile still pass; `/opt/devkitpro` and unrelated Android caches are intact.
  Hardware reports below continue to refer to their original binaries.
- New commands use `sdk/current`; activated terminals retain their resolved
  profile. Unset `WIIU_SDK_ROOT`, re-source `sdk/env.sh` and use a fresh build
  directory to adopt r51. The r50 profile can still be pinned explicitly.

## Shared SDK migration — 2026-10-20

- I now activate `/home/renan/Documentos/wiiu-dev/sdk/env.sh` for all projects.
  Default at migration: `sdk/current` -> `versions/r50-wut1.9.1-sdl2.32.7-local`.
  `DEVKITPRO`, `DEVKITPPC`, WUT and portlibs resolve to that same profile.
- The old outer-workspace `work/sdk` is a compatibility symlink. The profile
  includes a byte-verified compiler copy; `/opt/devkitpro` was left intact.
  Library/tool bytes and all seven SDL patches are preserved. Only activation
  scripts and dependency metadata were relocated; no SDK library rebuild.
- Fresh NeptuneGX, CMake SDL smoke and minimal SCUMM + JPEG/MP3/Ogg/Vorbis
  builds produced ELF/RPX/WUHB. This is cross-build/package verification only,
  not console testing or a new full 0.7.0 release build.
- Migration logs and report: `../sdk/validation/20261020/REPORT.md` relative to
  this outer workspace. 0.6.0, 0.7.0 and Remote packages still pass checksums.
  Existing build caches/releases were not rewritten; use fresh build dirs.
- Migration retains devkitPPC r50. Any r51 upgrade must use another profile,
  preserve r50 and validate before switching the shared default. Do not
  install SDK changes directly into a profile used by running builds.

## Shared instructions and SDK source cleanup — 2026-10-20

- Shared SDK/validation/provenance/cleanup rules are in the enclosing
  `wiiu-dev/AGENTS.md`; SDK maintenance has `sdk/AGENTS.md`. ScummVM's outer
  instructions now focus on SDL2 architecture and project build/release rules;
  the original bootstrap-heavy text is preserved as an audit snapshot.
- SDK sources/archives were moved to `../sdk/sources/`, platform smoke source
  to `../sdk/tests/sdl-smoke`, backups to `../sdk/backups/scummvm-sdk`, and
  old reference checkouts to `../sdk/references/`. All earlier `work/` paths
  remain compatibility links. The old SDK bootstrap is archived under SDK
  `legacy/`; do not run it against the active profile.
- Source/Git local modifications and files were preserved byte-for-byte;
  active SDK manifest and prepared release packages remain unchanged.
  SDK imports used by host mocks and the seven portable SDL patches in this
  checkout remain useful project files, not redundant SDK installations.
- Audit: `../sdk/audits/20261020-repository-cleanup/REPORT.md`. No emulator or
  console test was performed by this cleanup. Existing source build caches
  moved as historical data; use a new directory before rebuilding dependencies.

## Historical prepared 0.7.0 state

- Branch at verification: `wiiu-aroma-port`. Release binaries were built from
  **`bc0452e70e33061948e48cd5f7c6292f52639f44`**. Later documentation commits
  do not change that binary revision; do not retag a release to current HEAD.
- **0.7.0 is prepared locally. Publication is not verified.** No local v0.7.0
  tag was present at the 2026-10-20 check. This does not prove remote absence.
  Ask or check the remote read-only if publication status matters.
- `meu-github` points to `https://github.com/Rrhapsod/scummvm-wiiu.git`;
  `origin` points to upstream `https://github.com/scummvm/scummvm.git`.
  Verify before any authorized publication. No push/tag is implied by resuming.
- Both installation ZIPs, release notes and build info passed their existing
  SHA256SUMS on 2026-10-20. Keep them unchanged; a documentation handoff is not
  a request to regenerate the release.
- Pre-existing untracked `dists/android/.gradle/` and `dists/android/build/`
  belong to other work. Do not stage, remove or include them in packages.

## Wii Remote 2 / Nunchuk C update — 2026-10-21

- Runtime source/binary revision **`d37ee3f4bc2184b70f80b30d6caac3f84cb69da1`**.
  Remote **2 -> GamePad Y** (Escape/back through the keymap), **Nunchuk C ->
  GamePad R** (slow analog pointer). GamePad/Pro/Classic retain their mappings.
  Aggregation preserves shared held states across equivalent buttons.
- I authorized the new r51 SDK. A fresh full build uses the existing shared
  `r51-wut1.9.1-sdl2.32.7-local` profile, without modifying SDK files/defaults.
  Host ASan/UBSan input/IR and native keyboard regressions, full cross-build,
  revision relink and package checks passed. I subsequently reported “Tudo certo”
  for this mapping/r51 candidate before requesting 2026.4.0; no additional
  log or scenarios were supplied. This report does not cover the new base.
- Artifacts: `work/build-scummvm-wiiu-remote-20261021-escape/`, including
  `ScummVM-wiiu-remote-20261021-escape-aroma.zip` (SHA256
  `0549cf88ef01486386e5802e4514f48d61ec96c43877ad71fdb02807203483a1`),
  separate RPX ZIP, ELF/RPX/WUHB, BUILD-INFO and SHA256SUMS.
  Verifier: `work/package-remote-escape-20261021.py` (pass runtime revision).
  Runtime: `2026.3.1gitd37ee3f4`, port candidate `20261021 (2 = Escape)`.
- Pre-existing uncommitted r51 SDK documentation edits in README.WIIU and this
  handoff were preserved separately from this task's commits. The package build
  records the documentation-only diff against its runtime revision. Android
  caches, SDK profiles and previous release/candidate packages remain untouched.

## Original Wii Remote IR candidate — 2026-10-20

- Source/binary revision **`180f0769abc95e5ed1b13520a82a6805acaa25b5`**.
  Later handoff-only commits do not change it. Runtime identifies
  `2026.3.1git180f0769`, port `0.7.0 + Wii Remote IR candidate 20261020`.
- SDL reads IR from its existing KPAD samples, requests the external Sensor
  Bar and emits absolute mouse movement plus A/B clicks/drags. The Wii U
  adapter keeps all devices open, including a late GamePad, aggregates shared
  joystick buttons and selects the strongest axis. Touch/sticks yield idle IR.
  Disconnect/native keyboard/foreground paths release IR clicks. See the test
  guide for fixed A/B mouse behavior, Nunchuk and remaining keymapper buttons.
- On October 21 I reported that this build worked beautifully on my Wii U.
  My supplied log identifies `180f0769`, October 20 20:53:13–20:55:40, with
  Remote #1 IR movement, two keyboard cancellations and clean shutdown. It
  does not identify a game, Remote model or Sensor Bar type. Preserve this as
  a user hardware report, not a complete model/scenario matrix or r51 test.
  Evidence: `work/logs/remote-success-180f0769-20261021.log`. Non-Aroma remains
  unverified, as do specific combinations not identified by that report.
- Artifacts: `work/build-scummvm-wiiu-remote-20261020/`, with
  `ScummVM-wiiu-remote-20261020-aroma.zip` (SHA256
  `0b5974bdc708f8339f791f2b02ad1c16c862f87656becd1d9762f8e8b74372ba`),
  separate RPX ZIP, ELF/RPX/WUHB, `BUILD-INFO.txt` and `SHA256SUMS.txt`.
  Packaging verifier: `work/package-remote-20261020.py`.
- All seven SDL patches reconstruct the current modified files, retaining
  the documented KPADError adjustment. Host ASan/UBSan checks cover actual
  pointer/adapter code, hotplug/held release, native keyboard input/suspend,
  renderer lifetime and timer behavior. RPX/imports/undefineds, embedded RPX,
  unchanged icon/data, ZIP layout/licenses and Xeen 1.3 passed local checks.
- Prepared 0.7.0 packages retain their original hashes. No tag/push/publication.

## What has actually been tested

I reported successful hardware scenarios for Sam & Max, Last Crusade,
Fate of Atlantis return/reopen, Riven, Blade Runner, Curse, Xeen and QFG4
DOS/Windows. I also tested MP3, MT-32 and existing-save-name editing.
These are scenario reports, not full playthrough or all-edition guarantees.

The repeated-exit renderer fix was confirmed in the reported scenario.
Curse audio and Curse/QFG4 delays improved with the timer/IO changes.
On October 18, I reported good 11th Hour video/audio with candidate **66ba8c9a**.
Its log shows about 29–31 ms drawing/frame instead of 48 ms and normal teardown.
Some late frames and empty-queue observations remain: do not claim universal
Groovie fixes or constant 30 fps.

Still pending in the recorded evidence:

- Separate console execution of the final **0.8.0 ZIP**; its 6e1b8130 browser
  predecessor has my success report and matching mount/Blade Runner log.
- Targeted physical USB save/load/overwrite/relaunch durability and broader
  integrated-engine/game-edition coverage.
- Pro-only keyboard, late GamePad and HOME scenario.
- Console decoding with specifically identified Vorbis assets (host tests pass).
- Non-Aroma RPX compatibility and representative Myst/7th Guest reports.
- Community Clandestiny/Tender Loving Care/Uncle Henry reports; no reproducing
  files/logs were supplied for those cases. Do not invent detection hashes.

## Build and package invariants

- Native ScummVM -> existing SDL2 backend -> WUT. No RetroArch/custom replacement
  backend. Preserve the ScummVM name and existing upstream icon.
- Historical 0.7.1 includes SCUMM v0–v8 (no HE), MM/Xeen (no MM1), SCI/SCI32, Mohawk
  Myst/MystME/Riven, Blade Runner and Groovie/Groovie2; MP3/Vorbis/MT-32/JPEG.
  The desktop compatibility list is not a Wii U support guarantee.
- Release helper: checkout `backends/platform/sdl/wiiu/build-release.sh`.
  Read SDK notes before building. Activate shared `../sdk/env.sh`; legacy
  `work/sdk/env.sh` forwards to it. Existing build caches may have stale paths.
  Fresh SDL (`build-wiiu-remote-20261020`) and ScummVM Remote builds now pass
  at the new location. WUT/codecs themselves were not rebuilt in this task.
- Prepared 0.7.1 uses **seven** incremental SDL patches in README.WIIU
  order; pointer precision adds patch 8 and adaptive stabilization adds
  patch 9 in separate candidate SDK profiles.
  Prepared 0.7.0 binaries used six. Preserved shared-default r51 SDL SHA256:
  `81db9275bbd57dd5fb7bd95d62a4c8da2f22f44db9c3ce3d6b30e00077c08d34`.
  The original October 20 Remote binary used the preserved r50 archive SHA256
  `d29ce16f335358b0327412a14faa993e7718736225f0afc6d9db1bf4c291113c`.
  The previous library (SHA256 `52f44bdc...982d`) and input source backups are
  in `work/sdk-backups/wiimote-before-20261020/`. Seventh patch:
  `sdl2-wiimote-pointer.patch`; it includes the Sensor Bar declaration already
  supported by WUT 1.9.1's imports. Do not rebuild WUT just to add that declaration.
- Xeen requires **mm.dat 1.3**. The 2026.4.0 bundled data also reports 1.3;
  older pre-upgrade bundles reported 1.2. Keep the source-generated archive
  restored by the helper in both stages; a plain staging make can replace it.
  Expected generated SHA256:
  `dae04efe8ce7032b12ba96539cbc0e8e49361edce4f6f66628225377d6286178`.
- Use one build process per build directory. Do not edit a shell build helper
  while it is running. Keep diagnostic candidates separate from final releases.
- Record exact source revision, SDK provenance, enabled features, checksums
  and hardware status. Check embedded RPX equality, ZIP integrity/data/licenses.
  Never bundle games, ROMs, saves, configuration or user logs.
- Current release ZIPs are in `work/releases/0.9.0/`. Older 0.7.0, Remote
  candidates and the user-confirmed upstream-update packages remain separate.

## Communication and next handoff

Speak Portuguese with me. Write public README/release text in English, using
first person for my authorship/tests, not "the maintainer." Keep generic audio
instructions and button/touch guides. MT-32 needs my own matching
`MT32_CONTROL.ROM` and `MT32_PCM.ROM`; do not distribute them.

Normal `SD:/scummvm/scummvm.log` is overwritten on relaunch; the compatibility
diagnostic log appends and may contain several builds. Identify the relevant
session/version before conclusions. Copy evidence before another console run.

When an authorized task changes the project or a handoff is requested, update
this short document with verified state, evidence and pending tests. Append
substantial history to the outer plan when available. A read-only question is
not an instruction to edit files. Do not auto-start old tests/builds/publication
from this document. The latest confirmed game test is The Longest Journey
on candidate a817fa1d. Release 0.9.0 is prepared locally for my review and
publication. Use its recorded staged source tree to identify the release commit.
