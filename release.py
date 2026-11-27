#!/usr/bin/env python3
# release.py: build Guard Parry for Dark Souls II: Scholar of the First Sin (1.0), Standard and Extended.
#
#   release.py <game c000100_pl.tae> <x86_64-w64-mingw32-clang> <out dir>
#
# <game c000100_pl.tae> is the game's own player TAE (timeact/chr/c000100_pl.tae, unpacked with UXM), checked by
# checksum. The compiler is llvm-mingw 20261117 (UCRT), whose build of src/guardparry.c is checked by checksum too.
#
# Each variant's TAE is the game's own with one event added to each of the 11 guard-raise animations: InvokeParry
# (type 1220, in an event group of type 1220) over 0-1/3 s, parameters (0, window frames at 30 fps, 1, 0x47505259).
# The 4th parameter marks the event as Guard Parry's for guardparry.dll, which opens the window on the raise's first
# frame for that many frames. Built in two steps, as the tested files were: tae_addevent.py adds the events (0-0.3 s,
# parameters 0,0,1,0), then their end time and parameters are set in place. The results must match the files
# tested in game byte for byte.
#
# Out: <out>/Guard Parry.zip and <out>/Guard Parry - Extended.zip, each holding its mod folder (guardparry.dll,
# guardparry.ini, timeact/chr/c000100_pl.tae) and DS2_GuardParry_README.txt; every archive is read back.
# Standard library only (tools/ beside the project).
import hashlib
import os
import struct
import subprocess
import sys
import tempfile
import time
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..', '..', 'tools')
sys.path.insert(0, TOOLS)
from tae import Tae                 # noqa: E402

LOCAL_NOW = time.localtime()[:6]
VERSION = '1.0'
MARKER = 0x47505259

GAME_TAE_SHA = '5d1a5cf2884eccf8'   # the game's own c000100_pl.tae (929,040 bytes)
DLL_SHA = '70d4a4f2934a2d92'        # src/guardparry.c, llvm-mingw 20261117: the tested DLL less its PE timestamp
VARIANTS = {
    # Nexus file name: (folder, frames by the raise animation's family, the TAE tested in game)
    'Guard Parry': ('DS2_GuardParry', {20: 6, 25: 5, 29: 6, 36: 4, 44: 6, 45: 4, 46: 0}, '2ad9f50769fc2016'),
    'Guard Parry - Extended': ('DS2_GuardParry_Extended', {f: 7 for f in (20, 25, 29, 36, 44, 45, 46)},
                               '0d000308a141c614'),
}
# The guard-raise animations (AABB0010: AA the family, BB 32/33/34): 20 fists, claws, whips; 25 spears, halberds,
# lances, scythes, twinblades, staffs; 29 swords, daggers, katanas; 36 greatswords, greataxes, great hammers; 44/45/46
# small shields, medium shields, greatshields. Axes and hammers (family 21) have none of their own and play 29's
# (the Mace, checked in game). A few weapons use another class's guard (README.md).
RAISES = [20320010, 20330010, 25330010, 29330010, 36330010, 44320010, 44340010, 45320010, 45340010, 46320010,
          46340010]

INI = """; Guard Parry for Dark Souls II: Scholar of the First Sin
[main]
; Guard recovery: for lock_ms milliseconds after you raise your guard, letting go of block doesn't lower it
; (1 = on, 0 = off).
lock=1
lock_ms=533
; guardparry.log beside this file: 0 = none, 1 = start-up only, 2 = also every parry window and lock.
log=1
"""


# The weapons by the guard animation their WeaponTypeParam row gives them (+0x0C, AABBCC: AA the family; 344 player
# weapons checked, 2026-11-27). Family 21 (axes, hammers, chimes, torches) has no raise animation of its own.
TABLE_STANDARD = """WINDOWS (Standard)
In frames at 30 FPS from the first frame of the raise (6 frames = 0.2 seconds).
- Small shields and the Sanctum Shield: 6. Medium shields: 4. Greatshields: none (guard recovery still applies).
- Daggers, straight swords, curved swords, katanas, thrusting swords: 6.
- Fists, claws, whips, axes, hammers, chimes, torches: 6.
- Spears, halberds, lances, scythes, twinblades, staffs: 5.
- Greatswords, curved greatswords, ultra greatswords, greataxes, great hammers: 4.
- Bows, greatbows and crossbows don't raise a guard: no window.
The window is part of the guard-raise animation. Dark Souls II gives a few weapons another class's guard animations,
so these get that class's frames:
- 6: Bandit Greataxe, Lion Greataxe, Gyrm Greataxe, Black Dragon Greataxe, Crescent Axe and Silverblack Sickle guard
  like axes and hammers; Loyce Greatsword and Charred Loyce Greatsword guard like swords.
- 5: Drakekeeper's Warpick, Archdrake Mace and Bewitched Alonne Sword guard like spears and halberds.
- 4: Gyrm Axe and Butcher's Knife guard like greataxes and great hammers.
Guard Parry - Extended gives every shield and weapon 7 frames instead.
"""
TABLE_EXTENDED = """WINDOWS (Extended)
7 frames at 30 FPS (0.233 seconds) from the first frame of the raise, for every shield and weapon that raises a
guard, greatshields included. Bows, greatbows and crossbows don't raise a guard: no window. Guard Parry (Standard)
varies the window by shield and weapon class instead, with no window for greatshields.
"""


def sha(b):
    return hashlib.sha256(b).hexdigest()


def crlf(text):
    return text.replace('\r\n', '\n').replace('\n', '\r\n').encode('utf-8')


def raise_events(data):
    """The 1220 events in the raise animations, by animation."""
    out = {}
    for aid, evs in Tae(data).anims():
        if aid in RAISES:
            out[aid] = [e for e in evs if e['type'] == 1220]
    return out


def build_taes(game_tae, work):
    src = open(game_tae, 'rb').read()
    assert sha(src).startswith(GAME_TAE_SHA), 'not the game\'s own c000100_pl.tae'
    found = raise_events(src)
    assert sorted(found) == RAISES and not any(found.values()), 'raise animations missing or already holding 1220'
    a, b = os.path.join(work, 'game.tae'), os.path.join(work, 'added.tae')
    open(a, 'wb').write(src)
    subprocess.run([sys.executable, '-I', os.path.join(TOOLS, 'tae_addevent.py'), a, b, '1220', '0', '0.3', '0,0,1,0',
                    ','.join(map(str, RAISES))], check=True, stdout=subprocess.DEVNULL)
    added = open(b, 'rb').read()
    out = {}
    for name, (folder, frames, want) in VARIANTS.items():
        t = bytearray(added)
        events = raise_events(added)
        for aid in RAISES:
            (e,) = events[aid]
            assert e['start'] == 0.0
            struct.pack_into('<f', t, e['et_off'], 1 / 3)
            struct.pack_into('<4i', t, e['params'], 0, frames[aid // 1000000], 1, MARKER)
        t = bytes(t)
        back = raise_events(t)
        for aid in RAISES:   # read back: one marked event per raise, 0-1/3 s, the variant's frames
            (e,) = back[aid]
            assert list(e['ints']) == [0, frames[aid // 1000000], 1, MARKER], (name, aid, e['ints'])
            assert t[e['et_off']:e['et_off'] + 4] == struct.pack('<f', 1 / 3)
        assert len(t) == len(added) and sum(x != y for x, y in zip(t, added)) <= 11 * 20
        assert sha(t).startswith(want), f'{name}: TAE differs from the tested one ({sha(t)[:16]})'
        out[name] = t
    return out


def build_dll(clang, work):
    dll = os.path.join(work, 'guardparry.dll')   # the export table holds the output's file name
    subprocess.run([clang, '-O2', '-Wall', '-Wextra', '-Werror', '-shared', '-static', '-s',
                    '-Wl,--no-insert-timestamp', '-o', dll, os.path.join(HERE, 'src', 'guardparry.c')], check=True)
    data = open(dll, 'rb').read()
    assert sha(data).startswith(DLL_SHA), f'DLL differs from the tested build ({sha(data)[:16]}): another compiler?'
    return data


def readme(name, folder, frames):
    standard = frames[46] == 0
    return open(os.path.join(HERE, 'README-release.txt'), encoding='utf-8').read().format(
        name=name, version=VERSION, folder=folder,
        variant='Standard' if standard else 'Extended', window_table=TABLE_STANDARD if standard else TABLE_EXTENDED,
        windows=('small shields 6 frames, medium shields 4, greatshields none; weapons 6, 5 or 4 by their\nguard '
                 'animation (below)') if standard else 'a flat 7 frames for every shield and weapon, greatshields too')


# Without explicit modes zipfile stores 0o600 with no directory bit, and unzip on Linux then makes folders that
# can't be opened (seen 2026-11-27).
DIR_MODE, FILE_MODE = 0o40755, 0o100644


def entry(path, mode):
    zi = zipfile.ZipInfo(path, LOCAL_NOW)
    zi.external_attr = mode << 16 | (0x10 if path.endswith('/') else 0)
    return zi


def main():
    game_tae, clang, outdir = sys.argv[1:4]
    os.makedirs(outdir, exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        taes = build_taes(game_tae, work)
        dll = build_dll(clang, work)
    for name, (folder, frames, _) in VARIANTS.items():
        files = [
            (f'{folder}/guardparry.dll', dll),
            (f'{folder}/guardparry.ini', crlf(INI)),
            (f'{folder}/timeact/chr/c000100_pl.tae', taes[name]),
            ('DS2_GuardParry_README.txt', crlf(readme(name, folder, frames))),
        ]
        dst = os.path.join(outdir, f'{name}.zip')
        with zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for path in (f'{folder}/', f'{folder}/timeact/', f'{folder}/timeact/chr/'):
                z.writestr(entry(path, DIR_MODE), b'')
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
