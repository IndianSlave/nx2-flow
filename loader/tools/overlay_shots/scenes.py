# SPDX-License-Identifier: GPL-2.0-or-later
"""Pictures of games that don't exist (the same made-up names as menu/tools/make_fake_card.py), to show the overlay over something.
Everything is drawn here: nothing of a real game is in them. Needs numpy and Pillow."""
import math
import random

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

W, H = 1920, 1080


def gradient(stops, w=W, h=H):
    """From top to bottom: [(0..1, (r, g, b)), ...]."""
    y = np.linspace(0, 1, h)
    at = [s[0] for s in stops]
    rows = np.stack([np.interp(y, at, [s[1][k] for s in stops]) for k in range(3)], 1)
    return Image.fromarray(np.repeat(rows[:, None, :], w, 1).astype(np.uint8))


def glow(img, spots, blur):
    """Light added to the picture: [(x, y, radius, colour), ...]."""
    layer = Image.new('RGB', img.size)
    d = ImageDraw.Draw(layer)
    for x, y, r, col in spots:
        d.ellipse([x - r, y - r, x + r, y + r], fill=col)
    return ImageChops.screen(img, layer.filter(ImageFilter.GaussianBlur(blur)))


def label(d, xy, text, size, fill=(255, 255, 255), anchor='la', edge=(20, 20, 30), width=4):
    d.text(xy, text, font=ImageFont.load_default(size), fill=fill, anchor=anchor, stroke_width=width, stroke_fill=edge)


def lantern_harbor():
    """A walk along a pier at night."""
    rng = random.Random(4)
    sea = 730
    img = gradient([(0, (14, 18, 52)), (0.35, (44, 38, 98)), (0.58, (150, 74, 118)), (0.68, (236, 140, 98)), (1, (236, 140, 98))])
    d = ImageDraw.Draw(img)
    for _ in range(260):
        x, y, r = rng.randint(0, W), int(rng.random() ** 1.6 * 460), rng.choice([1, 1, 1, 2])
        v = rng.randint(120, 255)
        d.ellipse([x - r, y - r, x + r, y + r], fill=(v, v, min(255, v + 20)))
    img = glow(img, [(1330, 250, 150, (120, 110, 130))], 70)
    d = ImageDraw.Draw(img)
    d.ellipse([1235, 155, 1425, 345], fill=(252, 240, 214))
    for x, y, r in ((1290, 220, 22), (1360, 280, 30), (1350, 205, 14)):
        d.ellipse([x - r, y - r, x + r, y + r], fill=(238, 222, 192))
    for k, (base, high, col) in enumerate(((640, 120, (96, 58, 112)), (690, 90, (66, 42, 92)))):  # hills
        pts = [(x, base - high * (0.5 + 0.5 * math.sin(x / (210 - 40 * k) + k * 2)) - 18 * math.sin(x / 47)) for x in range(0, W + 20, 20)]
        d.polygon(pts + [(W, sea), (0, sea)], fill=col)
    lights = []
    x = 420
    while x < W - 240:  # the town across the water
        w, h = rng.randint(80, 140), rng.randint(90, 220)
        col = rng.choice([(48, 32, 70), (56, 36, 74), (42, 30, 62)])
        d.rectangle([x, sea - h, x + w, sea], fill=col)
        d.polygon([(x - 10, sea - h), (x + w // 2, sea - h - rng.randint(36, 70)), (x + w + 10, sea - h)], fill=(34, 22, 50))
        for wy in range(sea - h + 20, sea - 34, 44):
            for wx in range(x + 16, x + w - 26, 34):
                if rng.random() < 0.6:
                    d.rectangle([wx, wy, wx + 16, wy + 22], fill=(255, 206, 110))
                    lights.append((wx + 8, wy + 11, 14, (90, 56, 16)))
        x += w + rng.randint(-6, 24)
    # the lighthouse
    lx = 1710
    d.polygon([(lx - 44, sea), (lx - 28, 330), (lx + 28, 330), (lx + 44, sea)], fill=(226, 214, 210))
    for k in range(3):
        a, b = 390 + k * 120, 440 + k * 120
        fa, fb = 28 + 16 * (a - 330) / 400, 28 + 16 * (b - 330) / 400
        d.polygon([(lx - fa, a), (lx + fa, a), (lx + fb, b), (lx - fb, b)], fill=(196, 64, 70))
    d.rectangle([lx - 36, 316, lx + 36, 332], fill=(60, 40, 64))
    d.rectangle([lx - 22, 272, lx + 22, 316], fill=(255, 232, 150))
    d.polygon([(lx - 32, 272), (lx, 232), (lx + 32, 272)], fill=(60, 40, 64))
    beam = Image.new('RGB', img.size)
    ImageDraw.Draw(beam).polygon([(lx, 294), (-200, -260), (-200, 330)], fill=(66, 58, 42))
    img = ImageChops.screen(img, beam.filter(ImageFilter.GaussianBlur(26)))
    img = glow(img, lights + [(lx, 294, 46, (210, 170, 90))], 14)
    # the water: what is over it, upside down, darker and rippled
    a = np.asarray(img).astype(np.float32)
    rows = np.arange(H - sea)
    src = np.clip(sea - 1 - (rows * 1.25).astype(int), 0, H - 1)
    water = a[src] * np.array([0.5, 0.56, 0.74]) + np.array([6, 12, 28])
    for r in rows:
        water[r] = np.roll(water[r], int(math.sin(r / 3.1) * (2 + r / 16) + math.sin(r / 11) * 7), 0)
    a[sea:] = water
    img = Image.fromarray(a.clip(0, 255).astype(np.uint8))
    d = ImageDraw.Draw(img)
    for _ in range(170):
        y = rng.randint(sea + 6, H)
        x, l = rng.randint(0, W), rng.randint(20, 90)
        d.line([x, y, x + l, y], fill=(150, 120, 150) if rng.random() < 0.4 else (58, 56, 100), width=2)
    # a boat
    d.polygon([(560, 792), (850, 792), (812, 850), (604, 850)], fill=(92, 46, 42))
    d.rectangle([548, 782, 862, 796], fill=(140, 76, 56))
    d.rectangle([700, 560, 710, 784], fill=(74, 44, 44))
    d.polygon([(718, 574), (718, 766), (840, 766)], fill=(230, 206, 184))
    # the pier
    top = 930
    d.rectangle([0, top, W, top + 34], fill=(104, 66, 56))
    for x in range(0, W, 92):
        d.line([x, top, x, top + 34], fill=(70, 42, 40), width=4)
    d.rectangle([0, top, W, top + 6], fill=(156, 104, 78))
    d.rectangle([0, top + 34, W, H], fill=(30, 20, 36))
    for x in range(40, W, 300):
        d.rectangle([x, top + 34, x + 46, H], fill=(64, 40, 42))
    spots = []
    for x in (300, 1010, 1560):  # lamps
        d.rectangle([x - 7, 640, x + 7, top], fill=(44, 30, 42))
        d.line([x, 650, x + 66, 650], fill=(44, 30, 42), width=10)
        d.line([x + 60, 650, x + 60, 684], fill=(44, 30, 42), width=4)
        d.rounded_rectangle([x + 38, 684, x + 82, 742], 14, fill=(255, 190, 84), outline=(84, 44, 34), width=5)
        spots.append((x + 60, 712, 78, (150, 88, 30)))
    img = glow(img, spots, 46)
    d = ImageDraw.Draw(img)
    for x in (1150, 1240, 1330):  # what is picked up
        d.polygon([(x, 800), (x + 20, 828), (x, 856), (x - 20, 828)], fill=(120, 232, 240), outline=(240, 255, 255), width=4)
    # who walks there
    px = 800
    d.ellipse([px - 66, top - 8, px + 66, top + 12], fill=(64, 38, 40))
    d.rounded_rectangle([px - 30, top - 40, px - 6, top], 8, fill=(44, 40, 70))
    d.rounded_rectangle([px + 8, top - 40, px + 32, top], 8, fill=(44, 40, 70))
    d.rounded_rectangle([px - 44, top - 136, px + 44, top - 26], 34, fill=(228, 180, 62))
    d.ellipse([px - 50, top - 224, px + 50, top - 124], fill=(250, 216, 184))
    d.pieslice([px - 58, top - 238, px + 58, top - 118], 180, 360, fill=(228, 180, 62))
    d.rounded_rectangle([px - 60, top - 186, px + 74, top - 170], 8, fill=(206, 152, 46))
    d.ellipse([px + 10, top - 166, px + 20, top - 150], fill=(50, 34, 44))
    d.ellipse([px + 32, top - 166, px + 42, top - 150], fill=(50, 34, 44))
    d.rounded_rectangle([px - 50, top - 134, px + 48, top - 112], 10, fill=(204, 62, 70))
    d.polygon([(px - 44, top - 130), (px - 112, top - 106), (px - 100, top - 84), (px - 40, top - 110)], fill=(204, 62, 70))
    d.line([px + 36, top - 84, px + 84, top - 100], fill=(228, 180, 62), width=20)
    d.rounded_rectangle([px + 68, top - 96, px + 104, top - 46], 10, fill=(255, 214, 120), outline=(90, 50, 40), width=5)
    img = glow(img, [(px + 86, top - 70, 70, (130, 84, 34))], 40)
    d = ImageDraw.Draw(img)
    for k in range(5):  # the game's own signs
        x, y, col = 1560 + k * 62, 62, (232, 66, 84) if k < 4 else (70, 48, 74)
        d.ellipse([x - 24, y - 20, x + 2, y + 6], fill=col)
        d.ellipse([x - 2, y - 20, x + 24, y + 6], fill=col)
        d.polygon([(x - 23, y - 2), (x + 23, y - 2), (x, y + 28)], fill=col)
    label(d, (1832, 108), '128', 44, anchor='ra')
    d.polygon([(1730, 112), (1744, 134), (1730, 156), (1716, 134)], fill=(120, 232, 240), outline=(240, 255, 255), width=3)
    label(d, (W // 2, 1022), 'Light the lamps on the way to the lighthouse   3 / 7', 34, anchor='mm')
    return img


def paper_comet():
    """A paper plane over paper hills: each sheet throws a shadow on the one behind."""
    rng = random.Random(11)
    img = gradient([(0, (96, 190, 214)), (0.7, (214, 236, 214)), (1, (250, 236, 200))])

    def sheet(mask_of, col, shade=9, drop=(10, 12)):
        nonlocal img
        mask = Image.new('L', (W, H))
        mask_of(ImageDraw.Draw(mask))
        shadow = Image.new('L', (W, H))
        shadow.paste(mask, drop)
        shadow = shadow.filter(ImageFilter.GaussianBlur(shade)).point(lambda v: v * 4 // 10)
        img = Image.composite(Image.new('RGB', (W, H), (40, 44, 70)), img, shadow)
        img = Image.composite(gradient([(0, tuple(min(255, c + 16) for c in col)), (1, col)]), img, mask)

    sheet(lambda d: d.ellipse([1290, 90, 1570, 370], fill=255), (250, 206, 92))
    sheet(lambda d: d.ellipse([1330, 130, 1530, 330], fill=255), (255, 226, 132), 5, (4, 5))

    def cloud(x, y, s):
        def draw(d):
            for dx, dy, r in ((0, 0, 60), (70, -30, 76), (150, -6, 62), (210, 14, 42)):
                d.ellipse([x + (dx - r) * s, y + (dy - r) * s, x + (dx + r) * s, y + (dy + r) * s], fill=255)
            d.rectangle([x, y + 10 * s, x + 210 * s, y + 56 * s], fill=255)
        return draw

    for x, y, s in ((560, 210, 0.9), (980, 130, 0.6), (1640, 330, 0.8)):
        sheet(cloud(x, y, s), (250, 250, 246))
    for base, high, wide, phase, col in ((640, 150, 330, 0.4, (122, 190, 176)), (760, 130, 250, 2.1, (92, 166, 140)), (880, 110, 300, 4.0, (238, 158, 108)),
                                         (1000, 90, 230, 1.2, (214, 104, 92))):
        def hill(d, base=base, high=high, wide=wide, phase=phase):
            pts = [(x, base - high * math.sin(x / wide + phase) - 26 * math.sin(x / 83 + phase)) for x in range(-20, W + 40, 20)]
            d.polygon(pts + [(W + 40, H), (-20, H)], fill=255)
        sheet(hill, col)
        if base == 760:
            for x in range(60, W, 170):
                y = base - high * math.sin(x / wide + phase) - 26 * math.sin(x / 83 + phase)
                s = rng.uniform(0.8, 1.3)
                sheet(lambda d: [d.polygon([(x - 46 * s, y + 20 - k * 44 * s), (x + 46 * s, y + 20 - k * 44 * s), (x, y - 62 * s - k * 44 * s)], fill=255) for k in range(3)],
                      rng.choice([(58, 128, 116), (70, 142, 122)]), 5, (5, 6))
    # the ribbon behind the plane, then the plane, folded
    tail = [(x, 560 + 70 * math.sin((x - 300) / 150) - (x - 300) * 0.07) for x in range(240, 900, 6)]
    for off, col in ((-26, (244, 92, 98)), (0, (252, 196, 84)), (26, (86, 172, 214))):
        sheet(lambda d: d.polygon([(x, y + off - 14) for x, y in tail] + [(x, y + off + 14) for x, y in reversed(tail)], fill=255), col, 6, (6, 9))
    sheet(lambda d: d.polygon([(1180, 440), (820, 420), (900, 520)], fill=255), (252, 252, 250))
    sheet(lambda d: d.polygon([(1180, 440), (900, 520), (880, 620)], fill=255), (214, 224, 232), 5, (4, 6))
    sheet(lambda d: d.polygon([(1180, 440), (900, 520), (930, 560)], fill=255), (176, 190, 204), 4, (3, 4))

    def star(cx, cy, r):
        return [(cx + (r if k % 2 == 0 else r * 0.46) * math.sin(k * math.pi / 5), cy - (r if k % 2 == 0 else r * 0.46) * math.cos(k * math.pi / 5)) for k in range(10)]

    for x, y in ((1330, 520), (1450, 470), (1570, 450), (1690, 470), (1810, 520)):
        sheet(lambda d: d.polygon(star(x, y, 40), fill=255), (255, 206, 72), 6, (6, 8))
    d = ImageDraw.Draw(img)
    ink = (52, 56, 84)
    d.text((W - 60, 40), '048,250', font=ImageFont.load_default(76), fill=ink, anchor='ra')
    d.text((W - 60, 128), 'x 12', font=ImageFont.load_default(44), fill=ink, anchor='ra')
    d.polygon(star(W - 176, 152, 24), fill=(244, 92, 98))
    d.rounded_rectangle([660, 1010, 1260, 1034], 12, fill=(250, 244, 226), outline=ink, width=4)
    d.rounded_rectangle([660, 1010, 1040, 1034], 12, fill=(86, 172, 214), outline=ink, width=4)
    return img


def tin_robots(w=W, h=H):
    """Toy robots marching, in 3D: rays walked through distances (numpy). It takes some minutes."""
    def unit(v):
        return v / np.linalg.norm(v, axis=-1, keepdims=True)

    def ball(p, c, r):
        return np.linalg.norm(p - c, axis=-1) - r

    def box(p, c, b, r):
        q = np.abs(p - c) - (np.array(b) - r)
        return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r

    def rod(p, a, b, r):
        a, b = np.array(a, float), np.array(b, float)
        t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - r

    paints = np.array([[0.86, 0.84, 0.80], [0.85, 0.22, 0.20], [0.16, 0.48, 0.80], [0.95, 0.70, 0.16], [0.20, 0.62, 0.42], [0.10, 0.11, 0.14],
                       [1.0, 0.93, 0.62], [0.62, 0.64, 0.68], [0.58, 0.36, 0.72]])
    robots = [(0.0, 0.0, 1, 1.0), (2.5, 1.9, 2, 0.95), (-2.5, 1.7, 3, 0.95), (4.9, 4.3, 4, 0.95), (-4.9, 4.0, 8, 0.95), (0.4, 5.0, 2, 0.95), (2.9, 7.6, 1, 0.95), (-2.6, 7.8, 4, 0.95)]

    def scene(p):
        best, what = p[..., 1].copy(), np.zeros(p.shape[:-1], int)
        for n, (x, z, col, s) in enumerate(robots):
            near = np.flatnonzero(box(p, np.array([x, 1.45 * s, z]), [1.1 * s, 1.5 * s, 0.8 * s], 0.1) < best)  # (only where this one can be the nearest)
            if not len(near):
                continue
            q = (p[near] - np.array([x, 0, z])) / s
            mine, kind = best[near], what[near]

            def put(dist, k):
                closer = dist * s < mine
                mine[closer], kind[closer] = dist[closer] * s, k

            lift = 0.24 if n % 2 else 0.0
            put(box(q, [0, 1.22, 0], [0.52, 0.5, 0.36], 0.12), col)
            put(box(q, [0, 2.1, 0], [0.44, 0.32, 0.34], 0.12), 7)
            put(box(q, [0, 1.25, -0.36], [0.28, 0.2, 0.04], 0.03), 5)
            for k, e in enumerate((-0.16, 0, 0.16)):
                put(ball(q, [e, 1.25, -0.41], 0.055), (6, 3, 1)[k])
            for side in (-1, 1):
                put(ball(q, [side * 0.18, 2.14, -0.34], 0.105), 6)
                put(ball(q, [side * 0.18, 2.14, -0.42], 0.05), 5)
                up = lift if side > 0 else 0.24 - lift
                put(rod(q, [side * 0.24, 0.75, 0], [side * 0.24, 0.2 + up, -up], 0.12), 7)
                put(box(q, [side * 0.24, 0.11 + up, -0.08 - up], [0.2, 0.11, 0.3], 0.07), 5)
                swing = 0.34 if (side > 0) == bool(n % 2) else -0.2
                put(rod(q, [side * 0.6, 1.5, 0], [side * 0.82, 0.98, -swing], 0.1), 7)
                put(ball(q, [side * 0.84, 0.9, -swing * 1.1], 0.17), col)
            put(rod(q, [0, 2.4, 0], [0, 2.74, 0], 0.03), 7)
            put(ball(q, [0, 2.78, 0], 0.085), 1 if col != 1 else 3)
            put(box(q, [0, 1.3, 0.5], [0.05, 0.2, 0.16], 0.04), 3)
            best[near], what[near] = mine, kind
        return best, what

    eye, to = np.array([-2.2, 2.5, -6.4]), np.array([0.25, 1.62, 1.2])
    ahead = unit(to - eye)
    right = unit(np.cross([0, 1, 0], ahead))
    up = np.cross(ahead, right)
    xs, ys = np.meshgrid((np.arange(w) + 0.5 - w / 2) / h, (h / 2 - np.arange(h) - 0.5) / h)
    rays = unit(ahead + xs[..., None] * right + ys[..., None] * up).reshape(-1, 3)
    sun = unit(np.array([-0.55, 0.9, -0.6]))

    def sky(r):
        t = np.clip(r[:, 1:2] * 1.6 + 0.1, 0, 1)
        return (1 - t) * np.array([0.98, 0.86, 0.72]) + t * np.array([0.36, 0.62, 0.86])

    def walk(start, r, steps, most):
        t, live = np.full(len(r), 0.02), np.arange(len(r))
        hit, kind = np.zeros(len(r), bool), np.zeros(len(r), int)
        for _ in range(steps):
            dist, k = scene(start[live] + t[live, None] * r[live])
            got = dist < 0.0015 * (1 + t[live])
            hit[live[got]], kind[live[got]] = True, k[got]
            t[live] += np.where(got, 0, dist)
            live = live[~got & (t[live] < most)]
            if not len(live):
                break
        return t, hit, kind

    def shade(start, r, again):
        out = sky(r)
        t, hit, kind = walk(start, r, 90, 46)
        if not hit.any():
            return out
        p, rr, k = start[hit] + t[hit, None] * r[hit], r[hit], kind[hit]
        n = np.stack([scene(p + e)[0] - scene(p - e)[0] for e in np.eye(3) * 0.002], -1)
        n = unit(n + 1e-9)
        # the sun's shadow, soft
        lit, at = np.ones(len(p)), np.full(len(p), 0.04)
        for _ in range(26):
            dist = scene(p + n * 0.01 + at[:, None] * sun)[0]
            lit = np.minimum(lit, np.clip(11 * dist / at, 0, 1))
            at += np.clip(dist, 0.03, 0.5)
        hid = np.ones(len(p))
        for s in (0.08, 0.2, 0.42):
            hid -= np.clip(s - scene(p + n * s)[0], 0, 1) * 0.75
        col = paints[k].copy()
        floor = k == 0
        tiles = (np.floor(p[:, 0] / 1.3) + np.floor(p[:, 2] / 1.3)) % 2
        col[floor] = np.where(tiles[floor, None] > 0, np.array([0.78, 0.74, 0.67]), np.array([0.62, 0.34, 0.29]))
        bright = np.clip(n @ sun, 0, 1) * lit
        light = bright[:, None] * np.array([1.15, 1.04, 0.86]) + np.clip(hid, 0.15, 1)[:, None] * (0.30 + 0.18 * n[:, 1:2]) * np.array([0.82, 0.94, 1.15])
        c = col * light
        c += (np.clip((n * unit(sun - rr)).sum(-1), 0, 1) ** 60 * lit * np.where(floor, 0.12, 0.7))[:, None]
        c[k == 6] = np.maximum(c[k == 6], paints[6] * 0.95)
        if again:
            bounce = unit(rr - 2 * (rr * n).sum(-1, keepdims=True) * n)
            share = (0.06 + 0.5 * (1 - np.clip(-(rr * n).sum(-1), 0, 1)) ** 4) * np.where(k == 7, 2.4, 1)
            share = np.clip(share, 0, 0.6)[:, None]
            c = c * (1 - share) + shade(p + n * 0.02, bounce, False) * share
        fog = np.clip((t[hit, None] - 10) / 34, 0, 1)
        out[hit] = c * (1 - fog) + sky(rr) * fog
        return out

    img = np.concatenate([shade(np.repeat(eye[None], len(part), 0), part, True) for part in np.array_split(rays, 24)])
    img = (np.clip(img, 0, 1) ** (1 / 1.25) * 255).astype(np.uint8).reshape(h, w, 3)
    img = Image.fromarray(img).resize((W, H), Image.LANCZOS)
    rng = random.Random(8)
    d = ImageDraw.Draw(img)
    for _ in range(120):  # confetti
        x, y, s, a = rng.randint(0, W), int(rng.random() ** 1.3 * 800), rng.randint(6, 13), rng.random() * 6.28
        pts = [(x + s * math.cos(a + k) * (1 if k in (0, math.pi) else 0.6), y + s * math.sin(a + k) * (1 if k in (0, math.pi) else 0.6)) for k in (0, 1.2, math.pi, math.pi + 1.2)]
        d.polygon(pts, fill=rng.choice([(236, 72, 72), (58, 136, 214), (250, 190, 54), (70, 176, 120), (250, 250, 244)]))
    label(d, (W - 60, 44), 'PARADE  2 / 5', 46, anchor='ra')
    label(d, (W - 60, 106), '01:42.6', 64, fill=(255, 226, 120), anchor='ra')
    return img


SCENES = {'lantern-harbor': lantern_harbor, 'paper-comet': paper_comet, 'tin-robots': tin_robots}
if __name__ == '__main__':
    import sys
    for name in sys.argv[2:] or SCENES:
        SCENES[name]().save(f'{sys.argv[1]}/{name}.png')
