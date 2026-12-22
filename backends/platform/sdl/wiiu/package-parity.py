#!/usr/bin/env python3
"""Verify the linked runtime and package the SD stage for Aroma and experimental RPX use."""
import argparse
import hashlib
import mmap
import os
from pathlib import Path
import re
import runpy
import struct
import subprocess
import tempfile
import zipfile
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path)
parser.add_argument("dest", type=Path)
parser.add_argument("--version", choices=("1.0.0", "1.0.1"), required=True)
args = parser.parse_args()
release = args.version
build = args.build.resolve()
dest = args.dest.resolve()
dest.mkdir(parents=True, exist_ok=True)
stage = build / "wiiu_release"
sdk = Path(os.environ["DEVKITPRO"])
nm = sdk / "devkitPPC/bin/powerpc-eabi-nm"
elf = build / "scummvm.elf"
config = (build / "config.mk").read_text()
plugins = sorted(re.findall(r"^ENABLE_(\w+)\s*=\s*STATIC_PLUGIN$", config, re.M))
symbols = subprocess.check_output([nm, "-C", elf], text=True)
report = (Path(__file__).parent / "PC-PARITY-2026.4.0.md").read_text()
runtime_tables = report.split("### In both desktop references and the Wii U candidate (19)", 1)[1].split("### Detector only", 1)[0]
desktop = {name.upper() for name in re.findall(r"^\| `(\w+)` \|", runtime_tables, re.M)}
if len(desktop) != 113 or set(plugins) != desktop:
    raise SystemExit(f"Desktop runtime mismatch: missing {desktop - set(plugins)}, extra {set(plugins) - desktop}")
if "MidiDriver_MT32::generateSamples(" not in symbols or "MT32Emu::Synth::render(short*" not in symbols:
    raise SystemExit("Missing MT-32 driver or Munt renderer")
linked = set(re.findall(r"\bT g_(\w+)_getObject\(\)$", symbols, re.M))
engine_ids = set(re.findall(r"^LINK_PLUGIN\((\w+)\)", (build / "engines/plugins_table.h").read_text(), re.M))
linked_engines = linked & engine_ids
if linked_engines != desktop:
    raise SystemExit(f"Runtime symbol mismatch: missing {desktop - linked_engines}, extra {linked_engines - desktop}")
detectors = set(re.findall(r"^LINK_PLUGIN\((\w+_DETECTION)\)", (build / "engines/detection_table.h").read_text(), re.M))
linked_detectors = {symbol for symbol in linked if symbol.endswith("_DETECTION")}
if len(detectors) != 126 or detectors != linked_detectors:
    raise SystemExit(f"Detection symbol mismatch: missing {detectors - linked_detectors}, extra {linked_detectors - detectors}")
experimental = report.split("### Detector only", 1)[1].split("## All 28 subengine switches", 1)[0]
extra_ids = {name.upper() for name in re.findall(r"^\| `(\w+)` \|", experimental, re.M)}
if {name.removesuffix("_DETECTION") for name in detectors} != desktop | extra_ids:
    raise SystemExit("Detector IDs differ from the desktop inventory")
subengine_table = report.split("## All 28 subengine switches", 1)[1].split("## What changes for a player", 1)[0]
rows = [row.split("|") for row in subengine_table.splitlines() if row.startswith("| `")]
expected_subengines = {row[2].strip().strip("`").upper() for row in rows if row[4].strip() == "yes"}
expected_subengines.add("MONKEY4")
enabled_subengines = set(re.findall(r"^ENABLE_(\w+)\s*=\s*1$", config, re.M))
if len(rows) != 28 or not expected_subengines <= enabled_subengines:
    raise SystemExit(f"Missing subengine switches: {expected_subengines - enabled_subengines}")
required = ("MT32EMU FAAD A52 FRIBIDI VPX GIF MIKMOD TINYGL FLUIDSYNTH FLAC MPEG2 THEORADEC "
            "OPENGL OPENGL_GAME OPENGL_SHADERS LIBCURL CLOUD SDL_NET ENET IMGUI TTS MPCDEC SCUMMVMDLC")
for flag in required.split():
    if not re.search(r"^USE_" + flag + r"\s*=\s*1$", config, re.M):
        raise SystemExit(f"Missing USE_{flag}")
with elf.open("rb") as stream:
    header = stream.read(20)
if header[:6] != b"\x7fELF\x01\x02" or struct.unpack_from(">H", header, 18)[0] != 20:
    raise SystemExit("Expected a big-endian PowerPC ELF32")
if re.search(r"^\s+U\s", subprocess.check_output([nm, "-u", elf], text=True), re.M):
    raise SystemExit("Undefined ELF symbols")
feature_lines = subprocess.check_output([sdk / "devkitPPC/bin/powerpc-eabi-strings", build / "base/version.o"])
features, = (line for line in feature_lines.splitlines() if b"Vorbis FLAC MP3" in line and b"TinyGL" in line)
with elf.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as image:
    for version in (f"2026.4.0-wiiu-{release}".encode(), f"ScummVM Wii U port {release}\n".encode()):
        if image.find(version + b"\0") < 0 or image.find(version + b"-candidate") >= 0:
            raise SystemExit(f"Wrong release version: {version}")
    if release == "1.0.1":
        for marker in (b"Wii U Neverhood: released", b"Wii U Talkie:", b"Wii U McCoy:",
                       b"Wii U detection: standalone", b"WUT sockets closed", b"menu timeout in foreground"):
            if image.find(marker) < 0:
                raise SystemExit(f"Missing 1.0.1 feature: {marker!r}")
        if image.find(b"1.0.1 talkie test") >= 0 or " __wrap___fini_wut_socket" not in symbols:
            raise SystemExit("Unexpected test version or missing socket wrapper")
    if image.find(features + b"\0") < 0:
        raise SystemExit("Feature string from the version object is absent from the linked executable")
layout = runpy.run_path(str(Path(__file__).with_name("order-rpx.py")))
code_usage = layout["code_usage"]((build / "scummvm.rpx").read_bytes())
if code_usage > layout["CODE_BUDGET"]:
    raise SystemExit("RPX text and temporary sections exceed the Aroma startup budget")
blob = (stage / "wiiu/apps/ScummVM.wuhb").read_bytes()
header = struct.unpack_from(">4sI9Q", blob)
if header[0] != b"WUHB":
    raise SystemExit("Invalid WUHB header")
table, total, data = header[8:]
offset = 0
while offset < total:
    _, _, pos, size, _, n = struct.unpack_from(">IIQQII", blob, table + offset)
    name = blob[table + offset + 32:table + offset + 32 + n]
    if name == b"root.rpx":
        if blob[data+pos:data+pos+size] != (build / "scummvm.rpx").read_bytes():
            raise SystemExit("Embedded RPX differs from build")
        break
    offset += 32 + ((n + 3) & ~3)
else:
    raise SystemExit("Missing embedded RPX")
if blob != (build / "ScummVM.wuhb").read_bytes():
    raise SystemExit("Stale WUHB in stage")
with zipfile.ZipFile(stage / "scummvm/data/mm.dat") as data_archive:
    if data_archive.read("xeen/version.txt").strip() != b"1.3":
        raise SystemExit("Wrong Xeen engine data")
resources = report.split("### Resources in the two packages", 1)[1].split("## Shared components", 1)[0]
desktop_files = [name for row in resources.splitlines() if row.startswith(("| Both |", "| Ubuntu only |"))
                 for name in re.findall(r"`([^`]+)`", row)]
data_dir = stage / "scummvm/data"
for name in desktop_files + ["cacert.pem", "espeak-ng-data/phontab", "espeak-ng-data/pt_dict",
                             "shaders/wme_sprite.vertex", "monkey4-patch.m4b"]:
    path = data_dir / name
    present = path.is_dir() if name == "shaders" else path.is_file() and path.stat().st_size > 0
    if not present:
        raise SystemExit(f"Missing SD resource: {name}")
platform = Path(__file__).resolve().parent
meta = platform / f"meta-rpx-{release}.xml"
notes = platform / f"RELEASE-{release}.md"
if ET.parse(meta).findtext("version") != release or (stage / "RELEASE-NOTES.md").read_bytes() != notes.read_bytes():
    raise SystemExit("Stale release metadata")
if (data_dir / "scummclassic.zip").read_bytes() != (platform.parents[3] / "gui/themes/scummclassic.zip").read_bytes():
    raise SystemExit("Stale Classic theme")
shared = {"RELEASE-NOTES.md": notes}
for folder in ("scummvm/data", "scummvm/doc"):
    for path in sorted((stage / folder).rglob("*")):
        if path.is_symlink() or path.name in ("scummvm.ini", "scummvm-autorun", "__pycache__") or path.suffix.lower() in (".log", ".sav", ".rom", ".elf", ".pyc"):
            raise SystemExit(f"Unexpected file in stage: {path}")
        if path.is_file():
            shared[path.relative_to(stage).as_posix()] = path
aroma = dest / f"ScummVM-wiiu-{release}-aroma.zip"
rpx = dest / f"ScummVM-wiiu-{release}-rpx-experimental.zip"
packages = {
    aroma: {"wiiu/apps/ScummVM.wuhb": build / "ScummVM.wuhb"},
    rpx: {"wiiu/apps/scummvm/ScummVM.rpx": build / "scummvm.rpx",
          "wiiu/apps/scummvm/meta.xml": meta, "README-RPX.md": platform / "README.RPX.md"},
}


def sha256_file(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


with tempfile.TemporaryDirectory(dir=dest) as tmp:
    for target, extra in packages.items():
        entries = shared | extra
        package = Path(tmp) / target.name
        with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            for name, path in entries.items():
                archive.write(path, name)
        with zipfile.ZipFile(package) as archive:
            if archive.namelist() != list(entries):
                raise SystemExit("Wrong archive layout")
            for name, path in entries.items():
                with archive.open(name) as stream:
                    if hashlib.file_digest(stream, "sha256").hexdigest() != sha256_file(path):
                        raise SystemExit(f"ZIP verification failed: {name}")
    for target in packages:
        (Path(tmp) / target.name).replace(target)
release_notes = dest / "RELEASE-NOTES.md"
release_notes.write_bytes(notes.read_bytes())
source = platform.parents[3]
revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=source, text=True).strip()
sections = subprocess.check_output([sdk / "devkitPPC/bin/powerpc-eabi-readelf", "-SW", elf], text=True)
imports = sorted(set(re.findall(r"\.(?:f|d)import_(\w+)", sections)))
if set(imports) != set("coreinit dmae gx2 nn_ac nsyskbd nsysnet padscore proc_ui sndcore2 sysapp vpad".split()):
    raise SystemExit(f"Unexpected Wii U imports: {imports}")
info = [
    f"ScummVM Wii U {release} | ScummVM 2026.4.0-wiiu-{release}",
    "Upstream ScummVM 2026.4.0 (7d2709da5136866589f7602f5f5a7b17de03420e)",
    f"Git HEAD at build time {revision}", f"SDK {sdk.name}",
    f"Build with backends/platform/sdl/wiiu/build-{release}.sh (TinyGL and software OpenGL).",
    f"SDK manifest SHA-256 {sha256_file(sdk / 'MANIFEST.json')}",
    f"ELF SHA-256 {sha256_file(elf)}", f"RPX SHA-256 {sha256_file(build / 'scummvm.rpx')}",
    f"WUHB SHA-256 {sha256_file(build / 'ScummVM.wuhb')}",
    f"RPX text + temporary sections {code_usage} bytes (64 MiB code heap, 2 MiB reserved for overhead)",
    f"Runtime plugins {len(plugins)}; detection plugins {len(detectors)}",
    f"Subengines {len(expected_subengines)}; verified desktop resource entries {len(desktop_files)}",
    "Features " + features.decode().strip(),
    "Imports " + ", ".join(imports), "Cross-build and archive checks passed.",
    "Engine IDs " + ", ".join(plugins),
    "See RELEASE-NOTES.md for test coverage and limitations."
]
if release == "1.0.1":
    info.append("I used -Os with selected -O2 objects, including the MT-32 driver, Munt and Blade Runner obstacles, as listed in wiiu-1.0.1.mk.")
    info.append("SDL2 exit patch SHA-256 " + sha256_file(platform / "sdl2-exit.patch"))
build_info = dest / "BUILD-INFO.txt"
build_info.write_text("\n".join(info) + "\n")
(dest / "SHA256SUMS.txt").write_text("".join(
    f"{sha256_file(path)}  {path.name}\n" for path in (*packages, release_notes, build_info)))
print(f"{len(plugins)} linked engine families, {len(detectors)} detectors, both ZIPs verified")
