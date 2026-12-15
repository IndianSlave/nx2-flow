#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Makes a pretend card for the previews (preview/): a few tiny NUP containers of games that don't exist, with made-up
names, icons and covers, laid out as docs/layout.md says. Nothing of a real game is in it.

    python tools/make_fake_card.py <folder>          (needs Pillow)

A container made here has what the menu reads of one and nothing else: the superblock, a table of contents with its packages
(no files), and each package's block of facts.
"""
import hashlib
import io
import os
import random
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

# (title, publisher, version, updates, added contents, a cover: None, 'front' or 'full')
GAMES = [
    ('Lantern Harbor', 'Driftwood Works', '1.2.0', 1, 0, 'full'),
    ('Paper Comet', 'Studio Marmalade', '1.0.0', 0, 0, 'front'),
    ('Mossy Circuit', 'Hollow Pine Games', '2.1.3', 2, 1, 'front'),
    ('Tin Robots Parade', 'Brass Button', '1.0.5', 1, 0, None),
    ('Quiet Tides', 'Driftwood Works', '1.1.0', 1, 2, 'full'),
    ('Orchard of Clocks', 'Nine Lamps', '1.0.0', 0, 0, None),
    ('Café Nébula', 'Studio Marmalade', '3.0.1', 1, 0, 'front'),
]
FACT_NPDM, FACT_ICON, FACT_VERSION, FACT_TITLE, FACT_PUBLISHER = 1, 3, 4, 5, 6  # (numbered from 1, as one kind of container has them)


def picture(seed, size, title=None, wrap=False):
    """An abstract picture: bands and discs in a few colours that go together."""
    rng = random.Random(seed)
    w, h = size
    hue = rng.random()

    def colour(shift, light):
        import colorsys
        r, g, b = colorsys.hls_to_rgb((hue + shift) % 1.0, light, 0.55)
        return int(r * 255), int(g * 255), int(b * 255)

    img = Image.new('RGB', size, colour(0, 0.25))
    d = ImageDraw.Draw(img)
    for k in range(7):
        y = int(h * k / 7)
        d.rectangle([0, y, w, y + h // 7], fill=colour(0.02 * k, 0.22 + 0.05 * k))
    for _ in range(9):
        r = rng.randint(w // 14, w // 4)
        x, y = rng.randint(0, w), rng.randint(0, h)
        d.ellipse([x - r, y - r, x + r, y + r], fill=colour(rng.choice([0.08, 0.45, 0.55]), rng.uniform(0.45, 0.7)))
    if title:
        face_x = int(w * (1 - 0.475)) if wrap else 0
        face_w = w - face_x
        font = ImageFont.load_default(max(14, face_w // 9))
        d.rectangle([face_x, int(h * 0.70), w, int(h * 0.86)], fill=(245, 245, 240))
        words, lines = title.split(), ['']
        for word in words:
            trial = (lines[-1] + ' ' + word).strip()
            if d.textlength(trial, font=font) > face_w * 0.9 and lines[-1]:
                lines.append(word)
            else:
                lines[-1] = trial
        ty = int(h * 0.78) - len(lines) * font.size // 2 - 2
        for line in lines:
            d.text((face_x + (face_w - d.textlength(line, font=font)) / 2, ty), line, fill=(30, 30, 30), font=font)
            ty += font.size + 2
        if wrap:
            spine_x0, spine_x1 = int(w * 0.475), int(w * (1 - 0.475))
            d.rectangle([spine_x0, 0, spine_x1, h], fill=(232, 232, 232))
            d.rectangle([0, 0, spine_x0, h], fill=colour(0, 0.16))
            small = ImageFont.load_default(max(11, h // 34))
            for k in range(6):
                d.rectangle([int(w * 0.04), int(h * (0.56 + 0.05 * k)), int(w * 0.42), int(h * (0.56 + 0.05 * k)) + 4], fill=colour(0, 0.5))
            d.text((int(w * 0.04), int(h * 0.1)), title, fill=(240, 240, 240), font=small)
    return img


def jpeg(img):
    out = io.BytesIO()
    img.save(out, 'JPEG', quality=88)
    return out.getvalue()


def nup(packages):
    """packages: [(title id, version, kind, {fact number: bytes})]. The container's bytes."""
    n = len(packages)
    pool = b''
    toc_size = 0x30 + 0x40 * n + 0x18 * n  # (a root folder each, no files)
    pool_at = toc_size
    toc_size += len(pool)
    meta_at = 0x80 + toc_size
    rows, blocks = b'', b''
    for k, (title, version, kind, facts) in enumerate(packages):
        block = b''.join(struct.pack('<HHI', number, 0, len(data)) + data for number, data in sorted(facts.items()))
        rows += struct.pack('<QIIIIBB', title, k, 0xFFFFFFFF, 0xFFFFFFFF, version, kind, 0).ljust(0x20, b'\0')
        rows += struct.pack('<QI', meta_at + len(blocks), len(block)).ljust(0x20, b'\0')
        blocks += block
    toc = (b'TOC\x01' + struct.pack('<IQQQQ', n, n, 0, pool_at, len(pool))).ljust(0x30, b'\0') + rows
    toc += b''.join(struct.pack('<IIII', 0, 0, 0, 0).ljust(0x18, b'\0') for _ in range(n)) + pool
    assert len(toc) == toc_size
    head = (b'NUP\x01' + b'\0' * 4 + struct.pack('<QQ', 0x80, toc_size) + hashlib.sha256(toc).digest()
            + struct.pack('<QQI', meta_at + len(blocks), 0, n)).ljust(0x80, b'\0')
    return head + toc + blocks


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    card = sys.argv[1]
    games = os.path.join(card, 'nx2-flow', 'games')
    covers = os.path.join(card, 'nx2-flow', 'covers')
    for d in (games, os.path.join(covers, 'full'), os.path.join(card, 'switch', 'nx2-flow'), os.path.join(card, 'roms', 'more', 'deeper'), os.path.join(card, 'empty')):
        os.makedirs(d, exist_ok=True)
    open(os.path.join(card, 'switch', 'nx2-flow', 'nx2-game.nro'), 'wb').write(b'not a program: a stand-in for the previews\n')
    ids = []
    for k, (title, publisher, version, updates, addons, cover) in enumerate(GAMES):
        title_id = 0x0400F00000001000 + (k << 16)
        facts = {FACT_NPDM: b'META' + b'\0' * 0x7C, FACT_ICON: jpeg(picture(k, (256, 256))), FACT_VERSION: b'1.0.0',
                 FACT_TITLE: title.encode('utf-8'), FACT_PUBLISHER: publisher.encode('utf-8')}
        packages = [(title_id, 0, 0, facts)]
        for u in range(updates):
            packages.append((title_id | 0x800, (u + 1) << 16, 1, {FACT_VERSION: version.encode()} if u == updates - 1 else {}))
        for a in range(addons):
            packages.append((title_id + 0x1001 + a, 0, 2, {}))
        open(os.path.join(games, f'{title} [{title_id:016X}].nup'), 'wb').write(nup(packages))
        code = f'ZZ{k:02d}A'  # (a made-up code, in the shape of the ones GameTDB uses)
        if k % 2 == 1:  # (a game's own picture, for the launch screens: every other game has one)
            os.makedirs(os.path.join(card, 'nx2-flow', 'backgrounds'), exist_ok=True)
            picture(k + 7, (1280, 720), title).save(os.path.join(card, 'nx2-flow', 'backgrounds', f'{title_id:016x}.jpg'), quality=85)
        if cover == 'front':
            picture(k, (384, 624), title).save(os.path.join(covers, f'{title_id:016x}.jpg'), quality=88)
        elif cover == 'full':
            picture(k, (808, 624), title, wrap=True).save(os.path.join(covers, 'full', f'{code}.jpg'), quality=88)
            ids.append(f'{title_id:016x}={code}')
    open(os.path.join(covers, 'ids.txt'), 'w', newline='\n').write('\n'.join(ids) + '\n')
    # (the pretend game card's own picture too: the preview's launch screen opens on it)
    picture(11, (1280, 720), "A game card's title").save(os.path.join(card, 'nx2-flow', 'backgrounds', '0100f00000003000.jpg'), quality=85)
    # movies, for a style's Media section (empty files: the preview makes up their pictures), one in a folder, and files it
    # leaves out (another kind, a hidden one)
    movies = os.path.join(card, 'nx2-flow', 'movies')
    os.makedirs(os.path.join(movies, 'Series'), exist_ok=True)
    for name in ('A Long Trip Home.mp4', 'Ocean Lights.mkv', 'Series/Night Drive 01.mkv', 'Mountain Story.MP4', 'notes.txt', '.hidden.mp4'):
        open(os.path.join(movies, name), 'wb').write(bytes(4096))
    # (the previews walk through the styles from the first of the list, which is not the one the menu starts with)
    open(os.path.join(card, 'nx2-flow', 'menu.cfg'), 'w', newline='\n').write('style=Coverflow\nusb=on\nnetwork=on\n')
    open(os.path.join(games, 'not a container.nup'), 'wb').write(b'this is not a NUP container' * 8)
    # an NSP in two parts (its ticket's name gives its title id) and a game card's dump, for the extraction screen
    tik = b'0100f000000020000000000000000000.tik\0'
    pfs0 = b'PFS0' + struct.pack('<III', 1, len(tik), 0) + struct.pack('<QQII', 0, 0x400, 0, 0) + tik
    nsp = pfs0.ljust(0x3000, b'\0')
    open(os.path.join(games, 'Island Racer [0100F00000002000].nsp.001'), 'wb').write(nsp[:0x2000])
    open(os.path.join(games, 'Island Racer [0100F00000002000].nsp.002'), 'wb').write(nsp[0x2000:])
    open(os.path.join(games, 'Card Collection.xci'), 'wb').write((b'\0' * 0x100 + b'HEAD').ljust(0x4000, b'\0'))
    # one game's folder, as after a few runs: two sets of mods, a log, a report
    folder = os.path.join(card, 'nx2-flow', f'{0x0400F00000001000:016x}')
    for d in ('save', 'mods', os.path.join('modsets', 'big textures'), os.path.join('modsets', 'night palette')):
        os.makedirs(os.path.join(folder, d), exist_ok=True)
    for name in ('log.txt', 'crash.txt'):
        open(os.path.join(folder, name), 'w').write('a pretend file, for the previews\n')
    # and its saved data: the default slot and two more, the game set to use one of those
    for slot in ('save', os.path.join('saves', 'second run'), os.path.join('saves', 'before the last door')):
        os.makedirs(os.path.join(folder, slot, 'profile'), exist_ok=True)
        open(os.path.join(folder, slot, 'progress.bin'), 'wb').write(slot.encode() * 4000)
        open(os.path.join(folder, slot, 'profile', 'settings.bin'), 'wb').write(b'pretend' * 100)
    open(os.path.join(folder, 'game.cfg'), 'w', newline='\n').write('save=second run\n')
    # and its patches: a frame rate one on, two resolutions (one on: only one of them at a time), one turned off
    build = '0123456789abcdef0123456789abcdef01234567'
    for sub, name in (('60fps', build + '.ips'), ('1080p', build + '.ips'), ('1440p', build + '.ips.off'),
                      ('no-blur', build + '.ips.off')):
        os.makedirs(os.path.join(folder, 'exefs_patches', sub), exist_ok=True)
        open(os.path.join(folder, 'exefs_patches', sub, name), 'wb').write(b'PATCH' + b'EOF')
    # pretend homebrew programs in /switch/, as the homebrew menu lists them: an NRO header, then its assets (icon, NACP).
    # Each in its own folder (<name>/<name>.nro), or loose (where: '<folder>/' ends in a slash), some in folders of /switch/
    # (the homebrew view's folders), one of them starred as the homebrew menu stars them
    for k, (name, author, version, where) in enumerate([
            ('Pocket Tracker', 'Ada Byte', '1.4.2', ''), ('Retro Arcade', 'Pixel Club', '0.9.0', ''),
            ('Save Keeper', 'Dot Matrix', '2.1.0', ''), ('Star Chart', 'Night Owl', '3.0.1', ''),
            ('Tile Painter', 'Mosaic Lab', '1.1.0', '/'), ('Sound Board', 'Loop Works', '0.4.2', '/'),
            ('Disc Player', 'Spin Club', '2.6.0', 'Emulators'), ('Handheld Classic', 'Spin Club', '1.9.3', 'Emulators'),
            ('Home Computer', 'Byte Garden', '0.7.1', 'Emulators'), ('File Browser', 'Folder Co', '4.2.0', 'Tools/'),
            ('Clock Tuner', 'Tick Labs', '1.0.5', 'Tools/'), ('Net Share', 'Wire Lab', '2.0.0', 'Tools/Network'),
            ('Theme Mixer', 'Hue Shop', '0.3.0', 'Tools/Network/')]):
        icon = jpeg(picture(40 + k * 7, (256, 256)))
        nacp = bytearray(0x4000)
        for lang in range(16):
            nacp[lang * 0x300:lang * 0x300 + len(name)] = name.encode()
            nacp[lang * 0x300 + 0x200:lang * 0x300 + 0x200 + len(author)] = author.encode()
        nacp[0x3060:0x3060 + len(version)] = version.encode()
        size = 0x100
        head = bytearray(size)
        head[0x10:0x14] = b'NRO0'
        head[0x18:0x1C] = struct.pack('<I', size)
        aset = bytearray(0x38)
        aset[0:4] = b'ASET'
        aset[0x08:0x18] = struct.pack('<QQ', 0x38, len(icon))
        aset[0x18:0x28] = struct.pack('<QQ', 0x38 + len(icon), len(nacp))
        slug = name.lower().replace(' ', '-')
        if where.endswith('/'):
            folder = os.path.join(card, 'switch', *where.strip('/').split('/'))
        else:
            folder = os.path.join(card, 'switch', *(where.split('/') if where else []), slug)
        os.makedirs(folder, exist_ok=True)
        open(os.path.join(folder, slug + '.nro'), 'wb').write(bytes(head) + bytes(aset) + icon + bytes(nacp))
        if name == 'Star Chart':
            open(os.path.join(folder, '.' + slug + '.nro.star'), 'wb').close()
    os.makedirs(os.path.join(card, 'switch', 'Games to sort'), exist_ok=True)  # (an empty folder)
    print(f'{len(GAMES)} pretend games in {games}')


if __name__ == '__main__':
    main()
