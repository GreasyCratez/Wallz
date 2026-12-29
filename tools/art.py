"""art.py - Wallz's own picture, black woodcut line work in the white plate between the footswitches: a brick wall whose
courses run on as strings, up over a bridge, with a record rising behind them as the sun. Drawn by code, fixed seed.
MIT, (c) 2026 GreasyCratez.
"""
import math
import random

from PIL import Image, ImageChops, ImageDraw

INK = (18, 14, 15)


def plate(w, h, k, paper=(244, 241, 236), ink=INK, radius=17):
    """w x h flat px at k x. Returns an RGBA picture: a rounded white plate with the woodcut printed on it."""
    S = 2
    q = k * S
    W, H = int(w * q), int(h * q)
    rng = random.Random(176)
    art = Image.new("L", (W, H), 0)                       # 255 = ink
    d = ImageDraw.Draw(art)
    P = lambda x, y: (x * q, y * q)                        # noqa: E731
    line = lambda pts, wd, fill=255: d.line([P(*p) for p in pts], fill=fill, width=max(1, int(wd * q)), joint="curve")  # noqa: E731
    poly = lambda pts, fill=255: d.polygon([P(*p) for p in pts], fill=fill)  # noqa: E731
    disc = lambda x, y, r, fill=255: d.ellipse([P(x - r, y - r), P(x + r, y + r)], fill=fill)  # noqa: E731

    # ---- the sun: a record, its rays cut as tapering wedges
    sx, sy, R = w * .665, h * .52, h * .34
    for i in range(34):
        a = math.tau * i / 34
        r0, r1 = R + 3.2, R + (30 if i % 2 else 19)
        da = .042
        poly([(sx + r0 * math.cos(a - da * .15), sy + r0 * math.sin(a - da * .15)),
              (sx + r1 * math.cos(a - da), sy + r1 * math.sin(a - da)),
              (sx + r1 * math.cos(a + da), sy + r1 * math.sin(a + da))])
    disc(sx, sy, R + 1.6, 0)
    disc(sx, sy, R)
    for i, r in enumerate((.90, .80, .70, .60, .50)):
        for a0 in (200, 20):
            d.arc([P(sx - R * r, sy - R * r), P(sx + R * r, sy + R * r)], a0 + i * 7, a0 + 58 + i * 5, fill=0, width=max(1, int(.55 * q)))
    disc(sx, sy, R * .36, 0)
    disc(sx, sy, R * .27)
    disc(sx, sy, R * .075, 0)

    # ---- the ground under the bridge: short hatching, denser to the right
    base = h * .80
    d.rectangle([P(0, base), P(w, h)], fill=0)
    line([(0, base), (w, base)], 1.1)
    for row, y in enumerate((base + 3.6, base + 7.4, base + 11.4)):
        x = -4 + row * 3
        while x < w:
            ln = rng.uniform(4, 11)
            line([(x, y + rng.uniform(-.5, .5)), (x + ln, y + rng.uniform(-.5, .5))], 1.0 - row * .1)
            x += ln + rng.uniform(2.2, 5)

    # ---- the wall (left) and its courses turning into strings over the bridge
    wall, bx, btop = w * .30, w * .775, h * .34
    courses = 7
    top, ch = h * .09, (base - h * .09) / courses
    d.rectangle([P(0, top - 1.4), P(wall, base)], fill=0)
    for i in range(courses):
        y0 = top + i * ch
        edge = wall + rng.uniform(-6, 5)
        x = -((i % 2) * 9.0) - 3
        while x < edge - 4:
            bw = min(18.0, edge - x)
            if bw < 8:
                break
            x1, x2, y1, y2 = x + .75, x + bw - .75, y0 + .85, y0 + ch - .85
            poly([(x1, y1), (x2 - rng.uniform(0, 1), y1 + rng.uniform(0, .5)), (x2, y2), (x1 + rng.uniform(0, 1), y2)])
            for _ in range(2):                                             # the knife's cuts in each brick
                cx, cy = rng.uniform(x1 + 2, max(x1 + 2.5, x2 - 6)), rng.uniform(y1 + 1.5, y2 - 1.2)
                line([(cx, cy), (cx + rng.uniform(3, 6), cy - rng.uniform(0, .8))], .55, 0)
            x += bw
    for i in range(courses):
        y = top + (i + .5) * ch
        ty = btop + (base - btop) * .06 + i * (base - btop) * .045
        start = wall - 4
        pts = [(start, y)]
        for t in range(1, 21):
            u = t / 20
            s = u * u * (3 - 2 * u)
            pts.append((start + (bx - start) * u, y + (ty - y) * s))
        pts.append((w + 4, ty + (base - ty) * .66))
        line(pts, 3.6, 0)
        line(pts, 2.4 - i * .12)
    # the bridge: a carved arch under the strings
    poly([(bx - 9, base), (bx - 3.5, btop), (bx + 3.5, btop), (bx + 9, base)], 0)
    poly([(bx - 7.5, base), (bx - 2.6, btop + 1.5), (bx + 2.6, btop + 1.5), (bx + 7.5, base)])
    d.ellipse([P(bx - 3.4, base - 9), P(bx + 3.4, base + 3)], fill=0)
    d.rectangle([P(bx - 7, base + .6), P(bx + 7, base + 4)], fill=0)
    line([(bx - 9.5, base), (bx + 9.5, base)], 1.4)
    for dx in (-2.2, 2.2):
        line([(bx + dx * .5, btop + 6), (bx + dx * 1.6, base - 11)], .7, 0)
    # little four-point stars in the sky
    for _ in range(8):
        x, y, r = w * (.345 + .021 * _), h * (.085 + .06 * ((_ * 5) % 4)), 1.3 + .45 * ((_ * 3) % 4)
        poly([(x, y - r), (x + r * .25, y - r * .25), (x + r, y), (x + r * .25, y + r * .25), (x, y + r), (x - r * .25, y + r * .25), (x - r, y), (x - r * .25, y - r * .25)])

    # ---- on the plate: paper, a double frame
    shape = Image.new("L", (W, H), 0)
    ImageDraw.Draw(shape).rounded_rectangle([0, 0, W - 1, H - 1], radius=radius * q, fill=255)
    inner = Image.new("L", (W, H), 0)
    ImageDraw.Draw(inner).rounded_rectangle([P(5, 5), P(w - 5, h - 5)], radius=(radius - 5) * q, fill=255)
    art = ImageChops.multiply(art, inner)
    a = ImageDraw.Draw(art)
    a.rounded_rectangle([P(3.2, 3.2), P(w - 3.2, h - 3.2)], radius=(radius - 3) * q, outline=255, width=int(1.5 * q))
    out = Image.new("RGBA", (W, H), paper + (0,))
    out.putalpha(shape)
    black = Image.new("RGBA", (W, H), ink + (255,))
    out.paste(black, (0, 0), art)
    out.putalpha(shape)
    return out.resize((int(w * k), int(h * k)), Image.LANCZOS)
