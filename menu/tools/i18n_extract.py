#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# The menu's texts for a translator: every string in the menu's sources that reads as text shown (a capital letter or a word, not a
# path, a key of menu.cfg or a format), one per line "<English> = ", in lang/template.txt. A text made of pieces shows as the pieces
# the source has; lang/missing-<code>.txt, which the menu writes as it runs in a language, has them whole. Run from menu/:
#   python3 tools/i18n_extract.py [lang/<code>.txt]
# With a language file: the lines it hasn't yet, added at its end, empty after the "=" (its own lines are kept as they are).
import glob
import os
import re
import sys

here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
files = sorted(glob.glob(os.path.join(here, 'source', '*.cpp')) + glob.glob(os.path.join(here, 'source', 'lfs', '*.c')) +
               [os.path.join(here, 'source', 'ui_views.h')])
literal = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
skip_files = ('font_baked.h', 'styles_builtin.h', 'lang_builtin.h', 'stb_image.h')


def shown(s):
    if len(s) < 2 or not re.search(r'[A-Za-z]{2}', s):
        return False
    if s.startswith(('/', 'sdmc:', 'romfs:', 'usb:', 'net:', '%', '#', '.', '_', 'http')) or '\\x' in s:
        return False
    if re.fullmatch(r'[a-z0-9_.:\-/]+', s):  # (a key, a file's name, an id)
        return False
    if re.fullmatch(r'[A-Z0-9_]+', s):  # (a constant's name)
        return False
    return bool(re.search(r'[A-Z]|\s', s))


seen = []
have = set()
for path in files:
    if os.path.basename(path) in skip_files:
        continue
    with open(path, encoding='utf-8', errors='replace') as f:
        text = f.read()
    # (literals one after another with only spaces between are one string, as the compiler joins them)
    joined = []
    for m in literal.finditer(text):
        if joined and text[joined[-1][1]:m.start()].strip() == '':
            joined[-1] = (joined[-1][0], m.end(), joined[-1][2] + m.group(1))
        else:
            joined.append((m.start(), m.end(), m.group(1)))
    for start, _, raw in joined:
        s = raw.replace('\\"', '"')
        line_start = text.rfind('\n', 0, start) + 1
        line = text[line_start:start]
        if '//' in line or 'nx2_log' in line or 'say(' in line or 'Log(' in line or 'printf' in line or '#include' in line:
            continue  # (a comment, or a log line: logs stay in English)
        # (a help's warning after \x02 (or \x03, in red) is drawn, so translated, apart: DrawHelp)
        for part in re.split(r'\\x0[23]', s):
            if shown(part) and part not in have:
                have.add(part)
                seen.append(part)


def key(s):
    return s.replace('=', '\\=')


if len(sys.argv) > 1:
    target = sys.argv[1]
    existing = set()
    if os.path.exists(target):
        with open(target, encoding='utf-8') as f:
            for l in f:
                if ' = ' in l and not l.startswith('#'):
                    existing.add(l.split(' = ', 1)[0].strip())
    new = [s for s in seen if key(s) not in existing]
    with open(target, 'a', encoding='utf-8') as f:
        if new:
            f.write('\n# --- added by tools/i18n_extract.py: to translate\n')
        for s in new:
            f.write(key(s) + ' = \n')
    print(target, len(new), 'new line(s)')
else:
    out = os.path.join(here, 'lang', 'template.txt')
    with open(out, 'w', encoding='utf-8') as f:
        f.write('# The menu\'s texts: copy to lang/<code>.txt and write each one\'s own after " = ". {} in a line is a piece the menu puts in\n'
                '# ("Some on ({} of {}) = Algunos activados ({} de {})"); lines with nothing after "=" stay in English.\n')
        for s in seen:
            f.write(key(s) + ' = \n')
    print(out, len(seen), 'text(s)')
