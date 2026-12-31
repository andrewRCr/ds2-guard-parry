#!/usr/bin/env python3
# SPDX-License-Identifier: MIT

# run.py: build Guard Parry's DLL and its tests, and run them
#
#   run.py <x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>] [case ...]
#
# builds DS2_GuardParry.dll into build/ (which Git ignores) as a release is built, and prints its size and sha256;
# compiles each header of the mod on its own; builds guardparry_test.exe and runs it, under Wine when not on Windows
# (wine from PATH, or --wine; WINEPREFIX as set in the environment). --exe gives the game's own DarkSoulsII.exe, for
# the case that checks the real game's code; without it that case is skipped. the settings file the release ships,
# DS2_GuardParry.ini in the project, is checked to state each value it ships as its default, and is loaded with the
# DLL as one case. exit status 0 if everything passes.

import hashlib
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
SRC = os.path.join(PROJECT, 'src')
FLAGS = ['-std=c++20', '-fno-exceptions', '-fno-rtti', '-O2', '-Wall', '-Wextra', '-Wdocumentation', '-Werror',
         '-I', SRC]
DLL_FLAGS = ['-shared', '-static', '-s', '-Wl,--no-insert-timestamp']


def windows_path(path):
    """the path as a Windows program sees it: as it is on Windows, else on Wine's Z: drive"""
    path = os.path.abspath(path)
    return path if os.name == 'nt' else 'Z:' + path.replace('/', '\\')


def states_its_defaults(path):
    """each setting in the settings file is preceded by a values line whose Default is the value the file ships"""
    try:
        with open(path, encoding='ascii') as f:
            lines = f.read().splitlines()
    except (OSError, UnicodeDecodeError):
        return False
    default, settings = None, 0
    for line in lines:
        if line.startswith('; Default: '):
            default = line[len('; Default: '):].split(' | ')[0]
        elif line and not line.startswith((';', '[')):
            if line.partition('=')[2] != default:
                return False
            default, settings = None, settings + 1
    return settings > 0


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit('usage: run.py <x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>] [case ...]')
    cxx, args = args[0], args[1:]
    opts = {'--wine': 'wine', '--exe': None}
    for opt in opts:
        if opt in args:
            i = args.index(opt)
            opts[opt] = args[i + 1]
            del args[i:i + 2]
    out = os.path.join(PROJECT, 'build')
    os.makedirs(out, exist_ok=True)
    dll = os.path.join(out, 'DS2_GuardParry.dll')  # the export table holds the output's file name
    subprocess.run([cxx, *FLAGS, *DLL_FLAGS, '-o', dll, os.path.join(SRC, 'main.cpp')], check=True)
    with open(dll, 'rb') as f:
        data = f.read()
    print(f'built DS2_GuardParry.dll: {len(data)} bytes, sha256 {hashlib.sha256(data).hexdigest()[:16]}', flush=True)
    failed = 0
    ok = states_its_defaults(os.path.join(PROJECT, 'DS2_GuardParry.ini'))
    print(f'{"ok  " if ok else "FAIL"}  DS2_GuardParry.ini states each shipped value as its default', flush=True)
    failed += not ok
    with tempfile.TemporaryDirectory() as tmp:
        for h in sorted(f'{d}/{f}' for d in ('core', 'features') for f in os.listdir(os.path.join(SRC, d))):
            tu = os.path.join(tmp, h.replace('/', '_') + '.cpp')
            with open(tu, 'w') as f:
                f.write(f'#include "{h}"\n')
            r = subprocess.run([cxx, *FLAGS, '-fsyntax-only', tu], capture_output=True, text=True)
            print(f'{"ok  " if r.returncode == 0 else "FAIL"}  {h} compiles on its own', flush=True)
            if r.returncode:
                print(r.stderr)
                failed += 1
    exe = os.path.join(out, 'guardparry_test.exe')
    subprocess.run([cxx, *FLAGS, '-static', '-o', exe, os.path.join(HERE, 'guardparry_test.cpp'), '-lshell32'],
                   check=True)
    targs = ['--dll', windows_path(dll), '--ini', windows_path(os.path.join(PROJECT, 'DS2_GuardParry.ini'))]
    if opts['--exe']:
        targs += ['--exe', windows_path(opts['--exe'])]
    cmd = [exe, *targs, *args] if os.name == 'nt' else [opts['--wine'], exe, *targs, *args]
    env = dict(os.environ, WINEDEBUG=os.environ.get('WINEDEBUG', '-all'))
    r = subprocess.run(cmd, env=env)
    sys.exit(1 if failed or r.returncode else 0)


if __name__ == '__main__':
    main()
