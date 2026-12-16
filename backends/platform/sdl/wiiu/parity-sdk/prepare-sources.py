#!/usr/bin/env python3
"""Verify the source lock and unpack each library into an empty work tree."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import tarfile
import tempfile
import urllib.request

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("cache", type=Path)
parser.add_argument("work", type=Path)
args = parser.parse_args()
recipe = Path(__file__).resolve().parent
args.cache.mkdir(parents=True, exist_ok=True)
args.work.mkdir(parents=True, exist_ok=True)
for name, spec in json.loads((recipe / "sources.json").read_text()).items():
    archive = args.cache / name
    if not archive.exists():
        with tempfile.NamedTemporaryFile(dir=args.cache) as download:
            with urllib.request.urlopen(spec["url"], timeout=90) as source:
                shutil.copyfileobj(source, download)
            download.flush()
            with open(download.name, "rb") as stream:
                if hashlib.file_digest(stream, "sha256").hexdigest() != spec["sha256"]:
                    raise SystemExit(f"Download checksum mismatch for {name}")
            shutil.copyfile(download.name, archive)
    with archive.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != spec["sha256"]:
            raise SystemExit(f"Source checksum mismatch for {name}")
    if name.endswith(".deb"):
        continue
    with tempfile.TemporaryDirectory(dir=args.work) as unpacked:
        with tarfile.open(archive) as package:
            package.extractall(unpacked, filter="data")
        top, = Path(unpacked).iterdir()
        top.rename(args.work / spec["directory"])
