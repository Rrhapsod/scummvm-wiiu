#!/usr/bin/env python3
from datetime import date
from pathlib import Path
import hashlib
import json
import os
import sys

base, root, cache = map(Path, sys.argv[1:])
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
m = json.loads((base/'MANIFEST.json').read_text())
m.update(profile=root.name, build_date=date.today().isoformat())
m['versions'].update({'SDL2': '2.32.7 with nine Wii U patches and OSMesa context bridge', 'OSMesa': '10.6.9 classic software rasterizer', 'a52dec':'0.7.4','FAAD2':'2.11.2','FriBidi':'1.0.16','giflib':'5.2.2','libvpx':'1.15.2','libmikmod':'3.3.13','libmpcdec':'r495','SDL2_net':'2.2.0 Wii U','mbedTLS':'3.6.8','cURL':'8.23.0','eSpeak NG':'1.52.0, synchronous PCM, big-endian data'})
lock = json.loads((Path(__file__).parent / 'sources.json').read_text())
archives = [cache / name for name in sorted(lock)]
m['provenance']['base_profile'] = base.name
m['provenance']['desktop_parity'] = {
    'parent_manifest_sha256':sha(base/'MANIFEST.json'),
    'recipe':'backends/platform/sdl/wiiu/parity-sdk/rebuild.sh',
    'archives_sha256':{p.name:sha(p) for p in archives},
    'ca_bundle_sha256':sha(root/'portlibs/wiiu/cacert.pem'),
    'ca_source':'https://curl.se/ca/cacert.pem',
    'wut_linker':'CRT init/fini and crtbegin/crtend direct-branch range',
    'SDL2':'single GX2 owner; OSMesa compatibility context, CPU framebuffer',
    'speech_data':'Debian espeak-ng-data 1.52.0+dfsg-5 (s390x); only voice data is installed',
}
m['files'] = {}
m['symlinks'] = {}
for path in sorted(root.rglob('*')):
    name = path.relative_to(root).as_posix()
    if path.is_symlink(): m['symlinks'][name] = os.readlink(path)
    elif path.is_file() and name != 'MANIFEST.json': m['files'][name] = sha(path)
(root/'MANIFEST.json').write_text(json.dumps(m, indent=2, ensure_ascii=False)+'\n')
