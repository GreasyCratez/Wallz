"""bent_spec.py - Wallz's BENT page: what goes on the dusty-rose board (drawn by tools/bent_board.py, the family's
shared board; this file only says what is on this plugin's board).

The board is the string bank with the lid off: the strings run from the pegs (left) over the bridge (right), drawn as bare
copper, one spider sitting on threads it has tuned itself. The bends:
  SLIP PEG   a tuning peg that will not hold      -> strings sag flat and get wound back
  CRACK      a split bridge                       -> strings buzz and lose each other
  RUST       corroded strings                     -> dull, sour, short
  STARVE     the string clock starved of current  -> low, grainy, folding
  CROSS      strings wired across each other      -> one string excites the next at the wrong pitch
  STUCK      one string driven for ever           -> a drone under everything
  HAMMER     a damper hammer that will not lift   -> notes thud and choke
  BEND       the toggle that switches all of it in (down = the stock pedal)
Dusty-rose solder mask, REV GC-176.

Q-Links in COLUMNS (the house direction): the shared bent_board.py draws two rows of four panels, so this file
registers a two-column layout at run time (as other plugins of the family do); bent_board.py stays byte-identical.
MIT, (c) 2026 GreasyCratez.
"""
import math

from PIL import Image, ImageDraw

import bent_board as bb

bb.MASKS["dustyrose"] = dict(sub=(52, 34, 38), pour=(128, 88, 94), hi=(146, 102, 108), hi2=(184, 136, 140), hatch=(170, 124, 128),
                             panel=(34, 24, 27), line=(246, 232, 226), dim=(236, 218, 214), edge=(24, 14, 17), bevel=(196, 150, 154))

# ---- the spider on its tuned threads ------------------------------------------------------------------------------
_mascot = bb.mascot_mask


def _mascot_mask(kind, x, y, s=1.0):
    if kind != "spider":
        return _mascot(kind, x, y, s)
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    at = lambda px, py: (bb.P(x + px * s), bb.P(y + py * s))  # noqa: E731
    wd = lambda w: max(1, int(bb.P(w * s)))  # noqa: E731
    line = lambda pts, w, fill=255: d.line([at(*p) for p in pts], fill=fill, width=wd(w), joint="curve")  # noqa: E731
    oval = lambda cx, cy, rx, ry, fill=255: d.ellipse([at(cx - rx, cy - ry), at(cx + rx, cy + ry)], fill=fill)  # noqa: E731
    line([(75, -40), (75, 40)], 2.2)                                                # the thread it hangs from
    for side in (-1, 1):                                                            # four bent legs a side
        for hip, knee, foot in ((( 14, 58), (48, 20), (70, 34)), ((18, 66), (64, 46), (80, 74)),
                                ((18, 76), (62, 84), (72, 122)), ((14, 84), (40, 108), (44, 142))):
            pts = [(75 + side * hip[0], hip[1]), (75 + side * knee[0], knee[1]), (75 + side * foot[0], foot[1])]
            line(pts, 6.5)
            for px, py in pts[1:]:
                oval(px, py, 3.2, 3.2)
    oval(75, 96, 29, 34)                                                            # the abdomen
    oval(75, 58, 21, 18)                                                            # the head
    for dx, r in ((-9, 5.2), (9, 5.2), (-17, 2.6), (17, 2.6)):
        oval(75 + dx, 55 - (3 if r < 3 else 0), r, r, 0)
    for dx in (-9, 9):
        oval(75 + dx + 1, 56, 1.8, 1.8)
    line([(68, 68), (71, 74)], 2.4, 0)
    line([(82, 68), (79, 74)], 2.4, 0)
    # a note on its back: it tunes the web
    oval(70, 108, 8, 6, 0)
    line([(77, 108), (77, 84), (87, 92)], 3.2, 0)
    return m, [], []


bb.mascot_mask = _mascot_mask

# ---- the two-column layout -----------------------------------------------------------------------------------------
COL_X = (40, 962)                 # left / right column of panels
ROW_Y = (44, 186, 328, 470)       # the four panels of a column, top to bottom


def _slot_box(row, col):
    """row 0 = the left column (spec "top"), row 1 = the right column (spec "bottom"); col = place, top to bottom."""
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


_layout = bb.control_layout


def _control_layout(ctl, row, col):
    out = _layout(ctl, row, col)
    for wd in out:
        if wd["kind"] == "bseg":                                  # the shared board's 40 px segments: finger size
            wd.update(y=wd["y"] - 4, h=48)
    return out


bb.control_layout = _control_layout
bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    """The two Q-Link banks as columns, top to bottom (parameter names)."""
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


# ---- the parts -----------------------------------------------------------------------------------------------------
NUT_X, BRIDGE_X = 448, 828
STRINGS = [(250 + 34 * i, 2.8 - .28 * i) for i in range(7)]
SILVER = (238, 224, 214, 235)


def parts(d, lyr):
    _ = lyr
    P = bb.P
    for i, (y, w) in enumerate(STRINGS):                                             # the bank
        d.line([P(NUT_X), P(y), P(BRIDGE_X), P(y)], fill=(70, 36, 40, 255), width=int(P(w + 1.8)))
        d.line([P(NUT_X), P(y - .5), P(BRIDGE_X), P(y - .5)], fill=SILVER, width=int(P(w)))
        d.line([P(BRIDGE_X), P(y), P(BRIDGE_X + 46), P(y + (370 - y) * .22)], fill=SILVER, width=int(P(w * .7)))
        px = NUT_X - 8 - (i % 2) * 18
        d.ellipse([P(px - 8), P(y - 8), P(px + 8), P(y + 8)], fill=(204, 190, 186, 255), outline=(40, 24, 28, 255), width=int(P(1.5)))
        a = i * 1.1
        d.line([P(px - 5 * math.cos(a)), P(y - 5 * math.sin(a)), P(px + 5 * math.cos(a)), P(y + 5 * math.sin(a))], fill=(40, 24, 28, 255), width=int(P(2)))
    wood, edge = (150, 100, 62, 255), (244, 226, 206, 255)                           # the bridge
    d.polygon([P(v) for v in (BRIDGE_X - 17, 486, BRIDGE_X - 7, 232, BRIDGE_X + 7, 232, BRIDGE_X + 17, 486)], fill=wood, outline=edge)
    d.ellipse([P(BRIDGE_X - 6), P(462), P(BRIDGE_X + 6), P(484)], fill=(40, 24, 28, 255))
    bb.silk_text(d, (BRIDGE_X - 44, 506), "BRIDGE", 14, anchor="mm")
    bb.dip(d, 560, 108, 8, 110, 32, ("STRING CLOCK", "2.6-96k"), socket=False, print_size=12)     # Starve
    bb.ceramic(d, 694, 108, 13, "2n2")
    bb.resistor(d, 736, 824, 108)                                                    # Cross
    bb.film_box(d, 552, 522, 52, 26, ".47")                                          # Stuck
    bb.glass_diode(d, 660, 522, (206, 110, 44), (30, 30, 30))


SPEC = dict(
    mask="dustyrose",
    title="WALLZ",
    rev="REV GC-176",
    mascot=("spider", 566, 248, 0.98),
    seed=176,
    top=[
        dict(kind="knob", param="Slip Peg", name="Slip Peg", pad_dx=LPAD, to=(430, 250),
             path=[lpad(0), (364, lpad(0)[1]), (388, 188), (388, 232), (406, 250), (430, 250)]),
        dict(kind="knob", param="Crack", name="Crack", pad_dx=LPAD, to=(418, 320),
             path=[lpad(1), (362, lpad(1)[1]), (380, 320), (418, 320)]),
        dict(kind="knob", param="Rust", name="Rust", pad_dx=LPAD, to=(418, 420),
             path=[lpad(2), (364, lpad(2)[1]), (376, 420), (418, 420)]),
        dict(kind="knob", param="Starve", name="Starve", pad_dx=LPAD, to=(490, 108),
             path=[lpad(3), (352, lpad(3)[1]), (352, 140), (390, 108), (490, 108)]),
    ],
    bottom=[
        dict(kind="knob", param="Cross", name="Cross", pad_dx=RPAD, to=(824, 108),
             path=[rpad(0), (906, rpad(0)[1]), (868, 108), (824, 108)]),
        dict(kind="knob", param="Stuck", name="Stuck", pad_dx=RPAD, to=(690, 522),
             path=[rpad(1), (932, rpad(1)[1]), (916, 342), (916, 420), (874, 462), (874, 480), (832, 522), (690, 522)]),
        dict(kind="knob", param="Hammer", name="Hammer", pad_dx=RPAD, to=(884, 320),
             path=[rpad(2), (940, rpad(2)[1]), (922, 320), (884, 320)]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(616, 108), (680, 108)],
        [(708, 108), (736, 108)],
        [(504, 108), (460, 152), (460, 216)],
        [(578, 522), (638, 522)],
        [(526, 522), (510, 522), (494, 506), (460, 506)],
    ],
    vias=[(460, 216), (460, 506)],
    parts=parts,
    tape=[],
    wires=[],
    leads=[],
    glue=[],
    kapton=[],
    sticker=(706, 50, 5),
    notes=[                                           # each note just under its own control, in the gap the panels leave
        (150, ROW_Y[0] + 115, "peg slips", 18, -3),
        (150, ROW_Y[1] + 115, "split!", 19, -3),
        (150, ROW_Y[2] + 115, "gone rusty", 18, -2),
        (150, ROW_Y[3] + 115, "clock is starved", 18, -3),
        (1074, ROW_Y[0] + 115, "wired across", 18, -3),
        (1074, ROW_Y[1] + 115, "one will not stop", 17, -2),
        (1074, ROW_Y[2] + 115, "stuck down", 18, -3),
    ],
    arrows=[],
    skulls=[(392, 566, 10)],
    stars=[(540, 58), (930, 560)],
    tag=(744, 520),
    legend=(520, 566),
)

PRODUCT = "Wallz"
TABS = ["PEDAL", "MORE", "MORPH", "BENT"]
ACTIVE = 3
DEMO = {"Slip Peg": (0.35, "35 %"), "Crack": (0.2, "20 %"), "Rust": (0.15, "15 %"), "Starve": (0.0, "0 %"),
        "Cross": (0.6, "60 %"), "Stuck": (0.0, "0 %"), "Hammer": (0.45, "45 %"), "Bend": (1, "")}
