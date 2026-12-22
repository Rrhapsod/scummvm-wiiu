#!/usr/bin/env python3
"""Check both Classic themes against the widgets required with DLC enabled."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

themes = Path(__file__).resolve().parents[6] / 'gui/themes'
with tempfile.TemporaryDirectory() as temp:
    shutil.copytree(themes / 'scummclassic', Path(temp) / 'scummclassic')
    subprocess.run([sys.executable, themes / 'scummtheme.py', 'default', 'scummclassic'],
                   cwd=temp, check=True)
    assert (Path(temp) / 'default.inc').read_bytes() == (themes / 'default.inc').read_bytes()

def widgets(text, dialog):
    body = re.search(r"<dialog name = '" + dialog + r"'.*?</dialog>", text, re.S)
    assert body, dialog
    return set(re.findall(r"<widget name = '([^']+)'", body.group()))

with zipfile.ZipFile(themes / 'scummclassic.zip') as archive:
    for entry in archive.namelist():
        assert archive.read(entry) == (themes / 'scummclassic' / entry).read_bytes(), entry
    for filename, reference in [('classic_layout.stx', 'highres_layout.stx'),
                                ('classic_layout_lowres.stx', 'lowres_layout.stx')]:
        text = archive.read(filename).decode()
        standard = (themes / 'common' / reference).read_text()
        for name in ['DownloadGames', 'DLCDownloads']:
            assert widgets(text, name) == widgets(standard, name), (filename, name)
        assert {'DLCButton', 'DLCPath', 'DLCPathClearButton'} <= widgets(text, 'GlobalOptions_Paths_Container')
print('PASS: built-in and packaged Classic layouts, high/low resolution, DLC paths and dialogs')
