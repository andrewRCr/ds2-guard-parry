#!/usr/bin/env python3
# SPDX-License-Identifier: MIT

# release.py: build the Guard Parry release for Dark Souls II: Scholar of the First Sin
#
#   release.py <x86_64-w64-mingw32-clang++> <out dir>
#
# the compiler is llvm-mingw 20261117 (UCRT). CHANGELOG.md's newest entry must be VERSION. the DLL is built from src/
# with the same flags as the tests (tests/run.py) and checked by checksum against the build tested in game. the DLL
# links parts of the toolchain's runtime statically, so THIRD-PARTY.md's notices are checked against the toolchain's
# own files.
#
# out: <out>/DS2_GuardParry_<version>.zip, holding the mod folder DS2_GuardParry/ (DS2_GuardParry.dll, and
# DS2_GuardParry.ini from the project), DS2_GuardParry_README.txt (README-release.txt), LICENSE.txt and
# THIRD-PARTY.md; CHANGELOG.md stays out. text files get Windows line endings. the archive is read back. standard
# library only.

import hashlib
import os
import re
import subprocess
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'tests'))
from run import FLAGS, DLL_FLAGS    # noqa: E402  the tests' build flags, so the release is the tested build

NAME = 'Guard Parry'
VERSION = '1.0.1'
FOLDER = 'DS2_GuardParry'
DLL_SHA = '7e52bee0e3740e7b'        # src/ at VERSION "1.0.1", llvm-mingw 20261117
LOCAL_NOW = time.localtime()[:6]


def sha(b):
    return hashlib.sha256(b).hexdigest()


def crlf(text):
    return text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8')


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def build_dll(cxx, work):
    dll = os.path.join(work, f'{FOLDER}.dll')   # the export table holds the output's file name
    subprocess.run([cxx, *FLAGS, *DLL_FLAGS, '-o', dll, os.path.join(HERE, 'src', 'guardparry.cpp')], check=True)
    with open(dll, 'rb') as f:
        data = f.read()
    assert sha(data).startswith(DLL_SHA), f'DLL differs from the tested build ({sha(data)[:16]}): another compiler?'
    return data


def lines(text):
    """the text's lines without spaces at their ends or blank lines at its end"""
    out = [line.rstrip() for line in text.split('\n')]
    while out and not out[-1]:
        out.pop()
    return out


def check_changelog():
    """CHANGELOG.md's newest entry is the version being built"""
    newest = re.search(r'^## (\S+) \(', read(os.path.join(HERE, 'CHANGELOG.md')), re.M)
    assert newest and newest.group(1) == VERSION, f"CHANGELOG.md's newest entry isn't {VERSION}"


def check_notices(cxx, third_party):
    """THIRD-PARTY.md's notices, its two text blocks, must be the toolchain's: MinGW-w64's and LLVM's legacy one"""
    toolchain = os.path.dirname(os.path.dirname(os.path.abspath(cxx)))
    mingw = read(os.path.join(toolchain, 'x86_64-w64-mingw32', 'share', 'mingw32', 'COPYING.MinGW-w64-runtime.txt'))
    llvm_license = read(os.path.join(toolchain, 'LICENSE.TXT'))
    legacy = llvm_license[llvm_license.index('University of Illinois/NCSA', llvm_license.index('Legacy LLVM License')):]
    blocks = re.findall(r'^```text\n(.*?)^```$', third_party, re.S | re.M)
    assert [lines(b) for b in blocks] == [lines(mingw), lines(legacy)], \
        "THIRD-PARTY.md's notices differ from the toolchain's: another toolchain?"


# without explicit modes zipfile stores 0o600 with no directory bit, and unzip on Linux then makes folders that
# can't be opened
DIR_MODE, FILE_MODE = 0o40755, 0o100644


def entry(path, mode):
    zi = zipfile.ZipInfo(path, LOCAL_NOW)
    zi.external_attr = mode << 16 | (0x10 if path.endswith('/') else 0)
    return zi


def main():
    if len(sys.argv) != 3:
        sys.exit('usage: release.py <x86_64-w64-mingw32-clang++> <out dir>')
    cxx, outdir = sys.argv[1:3]
    check_changelog()
    os.makedirs(outdir, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        dll = build_dll(cxx, work)
    readme = read(os.path.join(HERE, 'README-release.txt')).format(name=NAME, version=VERSION, folder=FOLDER)
    third_party = read(os.path.join(HERE, 'THIRD-PARTY.md'))
    check_notices(cxx, third_party)
    files = [
        (f'{FOLDER}/{FOLDER}.dll', dll),
        (f'{FOLDER}/{FOLDER}.ini', crlf(read(os.path.join(HERE, f'{FOLDER}.ini')))),
        (f'{FOLDER}_README.txt', crlf(readme)),
        ('LICENSE.txt', crlf(read(os.path.join(HERE, 'LICENSE')))),
        ('THIRD-PARTY.md', crlf(third_party)),
    ]
    dst = os.path.join(outdir, f'{FOLDER}_{VERSION}.zip')
    with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr(entry(f'{FOLDER}/', DIR_MODE), b'')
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
