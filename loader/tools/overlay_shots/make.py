#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""The pictures of the overlay for the README and docs/wiki/Overlay.md, made on a computer: the overlay as runtime/nvnwatch.c draws it,
over games that don't exist (scenes.py). What it says of them is made up too.

    python tools/overlay_shots/make.py [folder for the work] [pictures wanted...]

Run from loader/. Needs numpy, Pillow and a C compiler for this computer (CC, or gcc). The scenes are kept in the folder for the work:
delete one to have it drawn again.
"""
import os
import re
import subprocess
import sys

import numpy as np
from PIL import Image

import scenes

HERE = os.path.dirname(os.path.abspath(__file__))
RUNTIME = os.path.join(HERE, '..', '..', 'runtime')
OUT = os.path.join(HERE, '..', '..', '..', 'docs', 'wiki', 'images')
WORK = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'out', 'overlay_shots')
# picture: (what shots.c drew, the scene under it, how much of the panel's background hides it)
SHOTS = {'full': ('tin-robots', 1), 'graphs': ('lantern-harbor', 0.5), 'compact': ('paper-comet', 1), 'lines': ('paper-comet', 0.75), 'restart': ('tin-robots', 1),
         'menu': None, 'menu-panel': None, 'menu-patches': None}


def read(name):
    return open(os.path.join(RUNTIME, name), encoding='utf8').read().replace('\r\n', '\n')


def parts():
    """The drawing's own code, piece by piece."""
    s = read('nvnwatch.c')

    def cut(a, b, after=None):
        i = s.index(a)
        return s[i:s.index(b, s.index(after, i) + len(after) if after else i)]

    def put(name, text):
        open(os.path.join(WORK, f'part.{name}.h'), 'w', encoding='utf8', newline='\n').write(text)

    put('pixels', cut('enum { OV_RGBA8,', 'static int ov_format(u32 w').replace('static int ov_pf, ov_hdr;', 'static int ov_pf;'))
    put('canvas', cut('extern const u8 nx2_font[];', '// ---- the meters'))
    put('items', cut('static int panel_items(void)', 'static const int mode_items').replace('extern int nx2_compat;', ''))
    put('cat', cut('static char *cat(char *e', '\n', 'static u32 level(u32 pct)') + '\n')
    put('menu', cut('enum { MENU_ROWS', '\n') + '\n' + cut('enum { PAGE_MAIN,', '// A finger on the menu'))
    put('panel', cut("// the panel: a line for each thing shown", '    // the bands:') + '    drawn = c;\n}\n')
    for name in ('patches.h', 'hhboost.h'):
        put(name[:-2], re.sub(r'#include <switch.h>|^.*\bResult\b.*$', '', read(name), flags=re.M))


def raw(name):
    data = open(os.path.join(WORK, name + '.raw'), 'rb').read()
    w, h = np.frombuffer(data, '<i4', 2)
    return np.frombuffer(data, np.uint8, offset=8).reshape(h, w, 4).astype(np.float32)


def scene(name):
    path = os.path.join(WORK, name + '.png')
    if not os.path.exists(path):
        print('drawing', name, flush=True)
        scenes.SCENES[name]().save(path)
    return np.asarray(Image.open(path).convert('RGB')).astype(np.float32)


def shot(name):
    if not SHOTS[name]:
        Image.fromarray(raw(name)[..., :3].astype(np.uint8)).save(os.path.join(OUT, f'overlay-{name}.png'), optimize=True)
        return
    under, solid = SHOTS[name]
    game, p = scene(under).copy(), raw(name)
    h, w = p.shape[:2]
    k = (255 - p[..., 3:]) / 255 * (1 - solid)  # (each pixel's share of the game: hud_draw's and hud_blend's sums)
    lines = os.path.join(WORK, name + '.lines')
    if os.path.exists(lines):
        covered = np.zeros((h, w, 1), bool)
        for y0, y1, right in (map(int, line.split()) for line in open(lines)):
            covered[y0:y1, :right] = True
        k = np.where(covered, k, 1)
    at = game[16:16 + h, 16:16 + w]
    at[:] = np.where(k == 1, at, p[..., :3] + (at - 16) * k)
    img = Image.fromarray(game.clip(0, 255).astype(np.uint8))
    if name == 'restart':
        img = img.crop((0, 0, 960, 540))
    else:
        img = img.resize((1280, 720), Image.LANCZOS)
    img.save(os.path.join(OUT, f'overlay-{name}.jpg'), quality=90, optimize=True)


os.makedirs(WORK, exist_ok=True)
parts()
open(os.path.join(WORK, 'font.bin'), 'wb').write(open(os.path.join(RUNTIME, 'font.bin'), 'rb').read())
exe = os.path.join(os.path.abspath(WORK), 'shots.exe')
subprocess.run([os.environ.get('CC', 'gcc'), '-w', '-O1', '-o', exe, os.path.join(HERE, 'shots.c'), '-I', '.'], cwd=WORK, check=True)
subprocess.run([exe], cwd=WORK, check=True)
for name in sys.argv[2:] or SHOTS:
    shot(name)
    print('overlay-' + name)
