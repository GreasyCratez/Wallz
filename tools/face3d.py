"""Wallz's pages as stomp3d scenes, in flat page positions: a dusty-rose sparkle pedal and its plum-black deck on the
butcher-block desk (PEDAL), and two deck-only pages (MORE, MORPH). make_skin.py --scene exports them,
tools/stomp3d/bake.py [--page=more|morph] bakes tools/chassis*/. The face keeps the places of the pedal it is a study of;
words, picture and name are our own. MIT, (c) 2026 GreasyCratez.
"""
import math
import os
import random
import sys

from PIL import Image, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "stomp3d"))
import stomp3d  # noqa: E402
import art      # noqa: E402
import gc_mark  # noqa: E402
import skin     # noqa: E402

SEMI = os.path.join(HERE, "fonts", "BarlowSemiCondensed-SemiBold.ttf")
BOLD = os.path.join(HERE, "fonts", "TitilliumWeb-Bold.ttf")

# ---- paint -------------------------------------------------------------------------------------------------------
ROSE = (138, 105, 110)              # the metallic powder
INK = (18, 13, 15)
WHITE = (246, 242, 240)
BLACKBAND = (15, 12, 14)
PLUM = (48, 39, 44)                 # the deck
PINK = (226, 176, 180)              # headings on the deck
BONE = (240, 232, 230)
RULE = (100, 80, 88)
GLASS = (11, 9, 10)
PILL, PILL_INK = (236, 208, 208), (28, 18, 22)
CREAM_OFF, CREAM_LIT = (206, 196, 170), (255, 206, 84)

# ---- the pedal -------------------------------------------------------------------------------------------------------
PEDAL = (26, 34, 456, 580)
JACKS = (188, 410)
PLUG = 299
BIG_Y, BIG_D = 131, 94
BIG = (("Tune", 109), ("Mix", 256), ("Drive", 403))
SMALL_Y, SMALL_D = 265, 74
SMALL = (("Damping", 90), ("Decay", 199), ("LFO Rate", 311), ("LFO Amount", 421))
BAND_Y = (343, 415)
BUTTONS = {"Aux Mode": (72, 366), "Mode": (202, 366), "Wave": (378, 366), "Octave": (196, 440)}
BUTTON_D = 22
LAMP_R = 6.5                         # small flush lamps, clear air to their symbols and words
LAMPS = {"Aux Mode": [(103, 364), (103, 394)],
         "Mode": [(231, 364), (288, 364), (231, 394), (288, 394)],
         "Wave": [(409, 364), (409, 394)],
         "Octave": [(244, 440), (278, 440), (312, 440)]}
FOOT_X, FOOT_Y, FOOT_D = (109, 405), 530, 76
LEDS = {"Aux": (109, 444), "Engage": (405, 444)}
PLATE = (164, 484, 184, 84)
NAME_Y = 592

# ---- the deck ----------------------------------------------------------------------------------------------------
DECK = (506, 18, 750, 596)
COLS = (603, 787, 971, 1155)
RULES = (695, 879, 1063)
ROWS = (215, 321, 427, 533)
HEAD_Y = 153
DECK_KNOB = 56
KX, VX = -53, 36
WIN_W, WIN_H = 96, 29
DIAL = (526, 38, 510, 88)
TRACK = (548, 1000)                 # the bridge at the lowest and the highest tune is inside this

# ---- the other pages: one deck over the whole width ----------------------------------------------------------------
WIDE = (22, 18, 1236, 594)
WCOLS = (184, 488, 792, 1096)
WRULES = (336, 640, 944)
WROWS = (202, 307, 412, 517)
WHEAD_Y = 132


def styles():
    # a wide black rim all round the cap: the white mark lies on it at every angle and never over a scoop or off the edge
    black = dict(shape="scoop", skirt=(10, 10, 11), cap_color=(172, 174, 178), rough=.20, coat=.65, skirt_metal=0.0, cap_metal=1.0, cap_rough=.33,
                 spin=.80, conic=1, flutes=8)
    return {"big": dict(black, height=.34, disc=.60, depth=.10), "small": dict(black, height=.29, disc=.55, depth=.10, pointer="line"),
            "deck": dict(black, height=.25, disc=.55, depth=.10, pointer="line")}


def condensed(pr, xy, s, size, fill, sx=.86, track=.4, bold=.45, note=True, path=SEMI):
    """Heavy condensed capitals: the semi condensed bold, a little fatter and narrower."""
    K = stomp3d.K
    f = ImageFont.truetype(path, int(round(size * K)))
    ws = [f.getlength(c) for c in s]
    cap = f.getbbox("H")
    ch = cap[3] - cap[1]
    tot = sum(ws) + track * K * (len(s) - 1)
    pad = int(size * K * .5)
    im = Image.new("RGBA", (int(tot) + 2 * pad, int(ch + 2 * pad)), tuple(fill[:3]) + (0,))
    from PIL import ImageDraw
    d = ImageDraw.Draw(im)
    x = pad
    for c, w in zip(s, ws):
        d.text((x, pad - cap[1]), c, font=f, fill=tuple(fill[:3]) + (255,), stroke_width=int(round(bold * K)))
        x += w + track * K
    im = im.resize((int(im.width * sx), im.height), Image.LANCZOS)
    pr.paste(im, xy[0] - im.width / K / 2, xy[1] - im.height / K / 2)
    w = tot * sx / K
    if note:
        pr.note(s, (xy[0] - w / 2, xy[1] - ch / K / 2, xy[0] + w / 2, xy[1] + ch / K / 2), size, fill)
    return w


def sparkle(pr, rect, n, seed, light, dark, size=(.3, .62)):
    rng = random.Random(seed)
    x0, y0, w, h = rect
    for _ in range(n):
        x, y, r = rng.uniform(x0 + 8, x0 + w - 8), rng.uniform(y0 + 8, y0 + h - 8), rng.uniform(*size)
        pr.d.ellipse([x - r, y - r, x + r, y + r], fill=light if rng.random() < .55 else dark)


def _band(pr):
    d = pr.d
    y0, y1 = BAND_Y
    r = 17
    fill = BLACKBAND + (255,)
    # three black panels cut by slanted gaps; the outer corners are round
    d.rounded_rectangle([44, y0, 110, y1], radius=r, fill=fill)
    d.polygon([(70, y0), (178, y0), (164, y1), (70, y1)], fill=fill)
    d.polygon([(188, y0), (358, y0), (344, y1), (174, y1)], fill=fill)
    d.polygon([(368, y0), (430, y0), (430, y1), (354, y1)], fill=fill)
    d.rounded_rectangle([390, y0, 468, y1], radius=r, fill=fill)


def _icon(pr, kind, x, y):
    d, w = pr.d, 2.7
    c = WHITE + (255,)
    if kind == 0:
        d.ellipse([x - 9.5, y - 9.5, x + 9.5, y + 9.5], outline=c, width=w)
    elif kind in (1, 2):
        n, r = (3, 12) if kind == 1 else (5, 10.8)
        pts = [(x + r * math.sin(math.tau * i / n), y + 1.5 - r * math.cos(math.tau * i / n)) for i in range(n + 1)]
        d.line(pts, fill=c, width=w, joint="curve")
    else:
        for dx in (-8, 0, 8):
            d.ellipse([x + dx - 7.5, y - 7.5, x + dx + 7.5, y + 7.5], outline=c, width=2.2)
    pr.note("icon %d" % kind, (x - 13, y - 11, x + 13 + (3 if kind == 3 else 0), y + 11), None, WHITE)


def _pedal(sc):
    pr, d = sc.print, sc.print.d
    sparkle(pr, PEDAL, 24000, 176, (156, 122, 128), (120, 89, 96), size=(.22, .44))
    # in and out, by the jacks
    for x, up in ((JACKS[0], True), (JACKS[1], False)):
        s = 1 if up else -1
        d.polygon([(x, 62 - 8 * s), (x - 9, 62 + 7 * s), (x + 9, 62 + 7 * s)], fill=INK)
    for name, x in BIG:
        condensed(pr, (x, 208), name.upper(), 29, INK, bold=.75)
    for name, x in SMALL:
        condensed(pr, (x, 322), name.upper(), 23, INK, sx=.76, track=.7, bold=.9)
    _band(pr)
    t = dict(track=.5, bold=.3)
    for label, y in (("MORPH", LAMPS["Aux Mode"][0][1]), ("STRUM", LAMPS["Aux Mode"][1][1])):
        pr.text((115, y), label, SEMI, 16, WHITE, anchor="lm", track=.3, bold=.2)
    condensed(pr, (72, 399), "AUX", 17, WHITE)
    for i, (x, y) in enumerate(((255, 364), (312, 364), (255, 394), (317, 394))):
        _icon(pr, i, x, y)
    condensed(pr, (202, 399), "MODE", 17, WHITE)
    condensed(pr, (378, 399), "WAVE", 17, WHITE)
    x = 439
    d.line([(x - 12 + i, 364 - 6.5 * math.sin(math.tau * i / 24)) for i in range(25)], fill=WHITE, width=2.5)
    pts = [(0, 0), (4, -3), (6, 5), (9, -7), (11, 6), (14, -2), (16, -6), (19, 4), (21, 1), (24, 0)]
    d.line([(x - 12 + a, 394 + b) for a, b in pts], fill=WHITE, width=2.2)
    pr.note("sine", (427, 357, 451, 371), None, WHITE)
    pr.note("random", (427, 387, 451, 400), None, WHITE)
    condensed(pr, (197, 467), "OCTAVE", 20, INK, bold=.35)
    for (x, y), label in zip(LAMPS["Octave"], ("0", "+1", "-1")):
        condensed(pr, (x, 465), label, 19, INK, bold=.35)
    condensed(pr, (FOOT_X[0], 590), "AUX", 25, INK, bold=.7)
    condensed(pr, (FOOT_X[1], 590), "ENGAGE", 25, INK, bold=.7)
    x, y, w, h = PLATE
    pr.paste(art.plate(w, h, stomp3d.K), x, y)
    pr.note("picture", (x, y, x + w, y + h), None, (244, 241, 236), wide=True)
    pr.mark(gc_mark, 192, NAME_Y - 3, 82, WHITE)
    condensed(pr, (297, NAME_Y), "WALLZ", 33, WHITE, sx=.9, track=1.2, bold=.55)


def track_x(v):
    return TRACK[0] + 34 + (TRACK[1] - TRACK[0] - 34) * v


def _words(pr, widgets):
    for c in widgets:
        if c.get("label"):
            pr.text(c["label_at"], c["label"], BOLD, 19, BONE, track=.8)


def _deck(sc, widgets):
    pr, d = sc.print, sc.print.d
    sparkle(pr, DECK, 5000, 177, (92, 72, 82), (34, 26, 30))
    for x, t in zip(COLS, ("STRINGS", "DRIVE", "MOVE", "PLAY")):
        pr.text((x, HEAD_Y), t, BOLD, 20, PINK, track=2.6)
    for x in RULES:
        d.line([(x, HEAD_Y - 8), (x, 594)], fill=RULE, width=1.2)
    _words(pr, widgets)
    x, y, w, h = DIAL
    d.rounded_rectangle([x, y, x + w, y + h], radius=9, fill=GLASS + (255,))
    # the near bridge the strings leave from
    d.polygon([(x + 12, y + h - 8), (x + 17, y + 9), (x + 23, y + 9), (x + 28, y + h - 8)], fill=(188, 160, 150))


def build(widgets):
    sc = stomp3d.Scene(
        slabs=[dict(id="pedal", rect=list(PEDAL), height=.92, radius=26, color=ROSE, finish="flake", finish_opts=dict(flake_scale=190, flake_amount=.34, flake_from=.55), flake_color=(184, 150, 156), bevel=.07, collars=JACKS, plugs=(PLUG,)),
               dict(id="deck", rect=list(DECK), height=.40, radius=16, color=PLUM, finish="powder", bevel=.07)],
        styles=styles(), camera=dict(zoom=.975, sy=-.010), lens_off=CREAM_OFF)
    _pedal(sc)
    _deck(sc, widgets)
    for name, (x, y) in BUTTONS.items():
        sc.push("key " + name, x, y, BUTTON_D, black=True)
    x, y, w, h = DIAL
    sc.screen(x + w / 2, y + h / 2, w, h, (112, 92, 98), bezel=5, height=.05, metal=.8, rough=.35, radius=9)
    skin.scene(sc, widgets, SEMI, window=GLASS, rim=(106, 84, 92), key=(52, 42, 48))
    return sc


PAGES = {"more": ("MORE", (("KEY", 0), ("STRUM", 1), ("LFO SHAPE", 2), ("WOOD", 3))),
         "morph": ("MORPH", (("MORPH TO", 0), ("DRIVE + TIMES", 1), ("LFO REACHES", 2), ("LFO", 3)))}
NOTES = {"more": "Key holds the root to a note: Tune then picks the octave. Tuning swaps the pedal's own intervals for a chord.",
         "morph": "Aux Mode = Morph: the Aux footswitch glides from the pedal's knobs to these, in Rise and Fall time."}


def build_page(name, widgets):
    sc = stomp3d.Scene(slabs=[dict(id="deck", rect=list(WIDE), height=.40, radius=18, color=PLUM, finish="powder", bevel=.07)],
                       styles=styles(), camera=dict(zoom=.975, sy=-.010))
    pr, d = sc.print, sc.print.d
    sparkle(pr, WIDE, 7000, 178, (92, 72, 82), (34, 26, 30))
    condensed(pr, (116, 68), PAGES[name][0], 40, BONE, track=2, bold=.5)
    pr.text((214, 70), NOTES[name], SEMI, 21, PINK, anchor="lm", track=.3)
    for head, c in PAGES[name][1]:
        pr.text((WCOLS[c], WHEAD_Y), head, BOLD, 20, PINK, track=2.6)
    for x in WRULES:
        d.line([(x, WHEAD_Y - 10), (x, 580)], fill=RULE, width=1.2)
    _words(pr, widgets)
    skin.scene(sc, widgets, SEMI, window=GLASS, rim=(106, 84, 92), key=(52, 42, 48))
    return sc
