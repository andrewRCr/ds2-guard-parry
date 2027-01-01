#!/usr/bin/env python3
# SPDX-License-Identifier: MIT

# release.py: build the Guard Parry release for Dark Souls II: Scholar of the First Sin
#
#   release.py <x86_64-w64-mingw32-clang++> <out dir> --loader <loader zip>
#
# the compiler is llvm-mingw 20261117 (UCRT), and the loader zip is Ultimate ASI Loader's release asset named in
# LOADER_URL, downloaded beforehand. checks before writing anything: that the DLL, built as the tests build it
# (build.py), is the build tested in game; that the loader zip and the DLL in it are the ones pinned; that
# THIRD-PARTY.md's notices are the toolchain's own and the loader's license; and that the changelog and both readmes'
# Tested sections name this version.
#
# out: <out>/DS2_GuardParry_<version>.zip, which mirrors the game's folder: EXTRACT_TO_GAME_FOLDER.txt, and in Game/
# the loader as winmm.dll, DS2_GuardParry.asi, DS2_GuardParry.ini, DS2_GuardParry_README.txt (README-release.txt),
# DS2_GuardParry_LICENSE.txt and DS2_GuardParry_THIRD-PARTY.md. text files get Windows line endings. the archive is
# read back. standard library only.

import hashlib
import os
import re
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from build import build   # noqa: E402  the tests' build, so the release is the tested build

NAME = 'Guard Parry'
BASE = 'DS2_GuardParry'
DLL_SHA = '3088e450b9618a0099b220c4a4eeac010745c9d9c89463b105bf1cc22e5d0c6f'  # 1.2.1
# Ultimate ASI Loader, bundled as winmm.dll: its release asset, the DLL in it, and its license (its repository's
# `license` at the release's tag), the text THIRD-PARTY.md's third notice must hold
LOADER_URL = ('https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/download/v10.1.2/'
              'Ultimate-ASI-Loader-NoPDB_x64.zip')
LOADER_ZIP = 'b0ba9ddb919ea41f206c3acfbb016264bfecbb4a1683a8c3529ce02eec330c9f'
LOADER_DLL = 'f85af01776718fada6c3fb555b47d85239c3e81e0221f4af479983e5afa85776'
LOADER_LICENSE = 'ceca73c504e39084b0b80d2a437aea9988313d1915418d3c629c3e4a8313f5a1'
EXTRACT_NOTE = ("Extract everything here into Dark Souls II: Scholar of the First Sin's folder, the one that holds the "
                "Game folder.\r\n").encode()
LOCAL_NOW = time.localtime()[:6]


def sha(b):
    return hashlib.sha256(b).hexdigest()


def crlf(text):
    return text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8')


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def version():
    m = re.search(r'^#define VERSION "([0-9.]+)"$', read(os.path.join(HERE, 'src', 'main.cpp')), re.M)
    if not m:
        sys.exit('src/main.cpp holds no VERSION')
    return m.group(1)


def loader(path):
    """the loader's DLL from its release zip, and what is wrong with either, or None"""
    with open(path, 'rb') as f:
        data = f.read()
    if sha(data) != LOADER_ZIP:
        return None, f'the loader zip is {sha(data)[:16]}..., not the one pinned ({LOADER_ZIP[:16]}...): {LOADER_URL}'
    with zipfile.ZipFile(path) as z:
        dll = z.read('dinput8.dll')
    if sha(dll) != LOADER_DLL:
        return None, f'the loader\'s DLL is {sha(dll)[:16]}..., not the one pinned ({LOADER_DLL[:16]}...)'
    return dll, None


def lines(text):
    """the text's lines without spaces at their ends or blank lines at its end"""
    out = [line.rstrip() for line in text.split('\n')]
    while out and not out[-1]:
        out.pop()
    return out


def notices_problem(cxx, third_party):
    """what is wrong with THIRD-PARTY.md's three notices, or None: MinGW-w64's and LLVM's legacy one have to be the
    toolchain's, and the third the loader's license"""
    toolchain = os.path.dirname(os.path.dirname(os.path.abspath(cxx)))
    mingw = read(os.path.join(toolchain, 'x86_64-w64-mingw32', 'share', 'mingw32', 'COPYING.MinGW-w64-runtime.txt'))
    llvm_license = read(os.path.join(toolchain, 'LICENSE.TXT'))
    legacy = llvm_license[llvm_license.index('University of Illinois/NCSA', llvm_license.index('Legacy LLVM License')):]
    blocks = re.findall(r'^```text\n(.*?)^```$', third_party, re.S | re.M)
    if len(blocks) != 3:
        return f'THIRD-PARTY.md has {len(blocks)} notices, not 3'
    if [lines(b) for b in blocks[:2]] != [lines(mingw), lines(legacy)]:
        return "THIRD-PARTY.md's first two notices differ from the toolchain's: another toolchain?"
    if sha(blocks[2].encode()) != LOADER_LICENSE:
        return "THIRD-PARTY.md's third notice isn't Ultimate ASI Loader's license as pinned"
    return None


# without explicit modes zipfile stores 0o600 with no directory bit, and unzip on Linux then makes folders that
# can't be opened
DIR_MODE, FILE_MODE = 0o40755, 0o100644


def entry(path, mode):
    zi = zipfile.ZipInfo(path, LOCAL_NOW)
    zi.external_attr = mode << 16 | (0x10 if path.endswith('/') else 0)
    return zi


def main():
    if len(sys.argv) != 5 or sys.argv[3] != '--loader':
        sys.exit('usage: release.py <x86_64-w64-mingw32-clang++> <out dir> --loader <loader zip>')
    cxx, outdir, loader_zip = sys.argv[1], sys.argv[2], sys.argv[4]
    ver = version()
    with tempfile.TemporaryDirectory() as work, open(build(cxx, work), 'rb') as f:
        dll = f.read()
    third_party = read(os.path.join(HERE, 'THIRD-PARTY.md'))
    loader_dll, problem = loader(loader_zip)
    problems = [p for p in (problem, notices_problem(cxx, third_party)) if p]
    if sha(dll) != DLL_SHA:
        problems.append(f'the DLL is {sha(dll)[:16]}..., not the build tested in game ({DLL_SHA[:16]}...)')
    if not re.search(rf'^## {re.escape(ver)} \(\d{{4}}-\d\d-\d\d\)$', read(os.path.join(HERE, 'CHANGELOG.md')), re.M):
        problems.append(f'CHANGELOG.md has no entry for {ver}')
    if not re.search(rf'^## Tested\n\n{re.escape(ver)} was tested', read(os.path.join(HERE, 'README.md')), re.M):
        problems.append(f"the README's Tested section doesn't name {ver}")
    if f'\nTESTED\n{ver} was tested' not in read(os.path.join(HERE, 'README-release.txt')):
        problems.append(f"README-release.txt's TESTED section doesn't name {ver}")
    if problems:
        sys.exit('nothing written:\n  ' + '\n  '.join(problems))
    readme = read(os.path.join(HERE, 'README-release.txt')).format(name=NAME, version=ver)
    files = [
        ('EXTRACT_TO_GAME_FOLDER.txt', EXTRACT_NOTE),
        ('Game/winmm.dll', loader_dll),
        (f'Game/{BASE}.asi', dll),
        (f'Game/{BASE}.ini', crlf(read(os.path.join(HERE, f'{BASE}.ini')))),
        (f'Game/{BASE}_README.txt', crlf(readme)),
        (f'Game/{BASE}_LICENSE.txt', crlf(read(os.path.join(HERE, 'LICENSE')))),
        (f'Game/{BASE}_THIRD-PARTY.md', crlf(third_party)),
    ]
    os.makedirs(outdir, exist_ok=True)
    dst = os.path.join(outdir, f'{BASE}_{ver}.zip')
    with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr(entry('Game/', DIR_MODE), b'')
        for path, data in files:
            z.writestr(entry(path, FILE_MODE), data, zipfile.ZIP_DEFLATED)
    back = zipfile.ZipFile(dst)
    assert back.testzip() is None
    for i in back.infolist():   # Unix modes, so Linux and Steam Deck unzips make readable folders and files
        assert i.external_attr >> 16 == (DIR_MODE if i.is_dir() else FILE_MODE), (i.filename, oct(i.external_attr))
    got = {n: back.read(n) for n in back.namelist() if not n.endswith('/')}
    assert got == dict(files), dst
    print(f'{dst}: {len(files)} files, ' + ', '.join(f'{p.rsplit("/", 1)[-1]} {sha(d)[:16]}' for p, d in files))


if __name__ == '__main__':
    main()
