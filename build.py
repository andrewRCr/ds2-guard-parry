#!/usr/bin/env python3
# SPDX-License-Identifier: MIT

# build.py: build Guard Parry
#
#   build.py <x86_64-w64-mingw32-clang++> [out dir]
#
# the compiler is llvm-mingw's (UCRT). out (default build/): DS2_GuardParry.asi, a DLL built from every .cpp under src/,
# with no PE timestamp, so the same compiler gives the same bytes. it exports only what main.cpp marks for export.
# prints its size and sha256.
#
# the sources are listed sorted by file name, not path: the order decides the functions' order in the DLL, so a file
# moved between src/'s folders leaves the bytes unchanged. two sources with one name would make that order unclear,
# so the build stops. includes name a file's path from src/ (-I src).

import hashlib
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'src')
CXXFLAGS = ['-std=c++20', '-fno-exceptions', '-fno-rtti', '-O2', '-Wall', '-Wextra', '-Wdocumentation', '-Werror',
            '-I', SRC]
DLL_FLAGS = ['-shared', '-static', '-s', '-Wl,--no-insert-timestamp', '-Wl,--exclude-all-symbols']
DLL = 'DS2_GuardParry.asi'


def cpp_files(src):
    """every .cpp under src, sorted by file name"""
    found = {}
    for folder, _, files in os.walk(src):
        for f in files:
            if f.endswith('.cpp'):
                if f in found:
                    sys.exit(f'two sources named {f}: {found[f]} and {os.path.join(folder, f)}')
                found[f] = os.path.join(folder, f)
    return [found[f] for f in sorted(found)]


def build(cxx, out):
    """build the DLL into the folder out, and return its path"""
    os.makedirs(out, exist_ok=True)
    dll = os.path.join(out, DLL)
    subprocess.run([cxx, *CXXFLAGS, *DLL_FLAGS, '-o', dll, *cpp_files(SRC)], check=True)
    return dll


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit('usage: build.py <x86_64-w64-mingw32-clang++> [out dir]')
    dll = build(sys.argv[1], os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else os.path.join(HERE, 'build'))
    with open(dll, 'rb') as f:
        data = f.read()
    print(f'{hashlib.sha256(data).hexdigest()}  {DLL} ({len(data)} bytes)', flush=True)


if __name__ == '__main__':
    main()
