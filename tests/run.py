#!/usr/bin/env python3
# SPDX-License-Identifier: MIT

# run.py: build Guard Parry and run every test
#
#   run.py <x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>]
#
# checks that src/arc-modkit/ is the copy its STAMP describes, that each setting in DS2_GuardParry.ini states the value
# it ships and settings.h gives a missing line as its default, and that each header compiles on its own; builds
# DS2_GuardParry.asi (build.py), a test program for each tests/core/<name>_test.cpp and
# tests/features/<name>_test.cpp, and load_test.exe, into build/ (which Git ignores), and runs them. the tests run under
# Wine when not on Windows (wine from PATH, or --wine; WINEPREFIX as set in the environment). --exe gives the game's own
# DarkSoulsII.exe, for the cases that check the real game's code; without it those are skipped. one program can run by
# itself with a case's name. exit status 0 if everything passes.
#
# a test compiles in the sources it names (#include "features/<name>.cpp"), so its cases reach their state; the other
# sources in core/ and features/ are linked in as built once for the tests.

import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
sys.path.insert(0, PROJECT)
from build import CXXFLAGS, SRC, build   # noqa: E402  the release's build, so the DLL tested is built as it is


def modkit_copy_ok():
    """the copy in src/arc-modkit/ hashes to its STAMP (each file's name and contents in name order, CRLF read as LF)"""
    folder = os.path.join(SRC, 'arc-modkit')
    try:
        with open(os.path.join(folder, 'STAMP'), encoding='ascii') as f:
            m = re.search(r'^sha256 ([0-9a-f]{64})$', f.read(), re.M)
    except OSError:
        return False
    h = hashlib.sha256()
    for name in sorted(n for n in os.listdir(folder) if n != 'STAMP' and os.path.isfile(os.path.join(folder, n))):
        with open(os.path.join(folder, name), 'rb') as f:
            h.update(name.encode() + b'\0' + f.read().replace(b'\r\n', b'\n') + b'\0')
    return bool(m) and h.hexdigest() == m.group(1)


def ini_defaults_match():
    """each setting in the shipped ini states its default above it, and that default is both the value shipped and the
    one settings.h gives a missing line; every setting in settings.h is in the ini"""
    with open(os.path.join(SRC, 'core', 'settings.h'), encoding='utf-8') as f:
            code = {m.group(2): {'true': '1', 'false': '0'}.get(m.group(1), m.group(1).split('::')[-1])
                for m in re.finditer(r'^\s+\w+ \w+ = ([\w:]+);\s+///< \[main\] (\w+):', f.read(), re.M)}
    stated, shipped, default = {}, {}, None
    with open(os.path.join(PROJECT, 'DS2_GuardParry.ini'), encoding='ascii') as f:
        for line in f.read().splitlines():
            if line.startswith('; Default: '):
                default = line[len('; Default: '):].split(' | ')[0]
            elif line and not line.startswith((';', '[')):
                key, value = line.split('=', 1)
                stated[key], shipped[key], default = default, value, None
    return bool(code) and stated == shipped == code


def headers():
    """the mod's own headers, as paths from src/"""
    return sorted(f'{folder}/{f}' for folder in ('core', 'features') for f in os.listdir(os.path.join(SRC, folder))
                  if f.endswith('.h'))


def windows_path(path):
    """the path as a Windows program sees it: as it is on Windows, else on Wine's Z: drive"""
    path = os.path.abspath(path)
    return path if os.name == 'nt' else 'Z:' + path.replace('/', '\\')


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit('usage: run.py <x86_64-w64-mingw32-clang++> [--wine <wine>] [--exe <DarkSoulsII.exe>]')
    cxx, args = args[0], args[1:]
    opts = {'--wine': 'wine', '--exe': None}
    while args:
        if args[0] not in opts or len(args) < 2:
            sys.exit(f'unknown argument {args[0]}')
        opts[args[0]] = args[1]
        args = args[2:]
    wine = [] if os.name == 'nt' else [opts['--wine']]
    env = dict(os.environ, WINEDEBUG=os.environ.get('WINEDEBUG', '-all'))
    failed = []

    def report(ok, what):
        print(f'{"ok  " if ok else "FAIL"}  {what}', flush=True)
        if not ok:
            failed.append(what)

    report(modkit_copy_ok(), 'src/arc-modkit matches its STAMP')
    report(ini_defaults_match(), 'DS2_GuardParry.ini states each default, as shipped and as settings.h has it')

    out = os.path.join(PROJECT, 'build')
    objects = os.path.join(out, 'tests')
    os.makedirs(objects, exist_ok=True)
    sources = {f'{folder}/{f}': os.path.join(objects, f[:-4] + '.o') for folder in ('core', 'features')
               for f in sorted(os.listdir(os.path.join(SRC, folder))) if f.endswith('.cpp')}
    tests = [f'{folder}/{f[:-4]}' for folder in ('core', 'features')
             for f in sorted(os.listdir(os.path.join(HERE, folder))) if f.endswith('_test.cpp')] + ['load_test']

    def alone(header):
        tu = os.path.join(objects, header.replace('/', '_') + '.alone.cpp')
        with open(tu, 'w', encoding='utf-8') as f:
            f.write(f'#include "{header}"\n')
        return subprocess.run([cxx, *CXXFLAGS, '-fsyntax-only', tu], capture_output=True, text=True)

    def compile_source(source):
        subprocess.run([cxx, *CXXFLAGS, '-c', '-o', sources[source], os.path.join(SRC, source)], check=True)

    def test_exe(test):
        return os.path.join(objects, os.path.basename(test) + '.exe')

    def compile_test(test):
        path = os.path.join(HERE, test + '.cpp')
        with open(path, encoding='utf-8') as f:
            compiled_in = set(re.findall(r'^#include "((?:core|features)/\w+\.cpp)"', f.read(), re.M))
        linked = [o for src, o in sources.items() if src not in compiled_in] if test != 'load_test' else []
        subprocess.run([cxx, *CXXFLAGS, '-static', '-o', test_exe(test), path, *linked, '-lws2_32'],
                       check=True)  # ws2_32 for the tests' own connections

    def run_test(test):
        given = ['--dll', windows_path(dll), '--ini', windows_path(os.path.join(PROJECT, 'DS2_GuardParry.ini'))]
        if test != 'load_test':
            given = ['--exe', windows_path(opts['--exe'])] if opts['--exe'] else []
        return subprocess.run([*wine, test_exe(test), *given], env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, errors='replace')

    # each step's jobs don't depend on each other, so they run side by side; what they say is printed in order
    with concurrent.futures.ThreadPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        built = pool.submit(build, cxx, out)
        for h, r in [(h, pool.submit(alone, h)) for h in headers()]:
            report(r.result().returncode == 0, f'{h} compiles on its own')
            if r.result().returncode:
                print(r.result().stderr)
        list(pool.map(compile_source, sources))
        list(pool.map(compile_test, tests))
        dll = built.result()
        with open(dll, 'rb') as f:
            data = f.read()
        print(f'built {os.path.basename(dll)}: {len(data)} bytes, sha256 {hashlib.sha256(data).hexdigest()}')
        for test, r in zip(tests, pool.map(run_test, tests)):
            print(f'== {test}\n{r.stdout.rstrip()}', flush=True)
            if r.returncode:
                failed.append(test)

    print('all tests passed' if not failed else 'FAILED: ' + ', '.join(failed))
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
