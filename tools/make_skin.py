#!/usr/bin/env python3
"""Wallz skin: writes the Plugin Skins folder (TUI.json, Q-Links.json, every PNG) from code, plus screen previews.

  PEDAL   the pedal (seven knobs, four push buttons with their lamps, two footswitches) and its deck: the strings between
          two bridges, Level, and four Q-Link columns of four.
  MORE    key and tuning, strum, LFO shape, the wooden body.
  MORPH   the second set of knob positions and what the LFO reaches.
  BENT    the circuit-bent board (tools/bent_board.py + tools/bent_spec.py), two Q-Link columns.

Usage:  make_skin.py <build/params.json> <out skins dir> [--preview <dir>] [--scene <dir>] [--page more|morph]
MIT, (c) 2026 GreasyCratez.
"""
import argparse
import json
import math
import os
import shutil
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.environ.get("MPC_SDK") or os.path.join(HERE, "..", "..", ".."), "tools"))
from gen_ui import (Obj, obj, dump_json, entry, component_definition, button_data, knob_filmstrip_data, knob_overlay_data, overlay_component)  # noqa: E402
import bent_board  # noqa: E402
import bent_spec  # noqa: E402
import face3d as F  # noqa: E402
import params as T  # noqa: E402
import stomp3d     # noqa: E402
import skin        # noqa: E402

CHASSIS = os.path.join(HERE, "chassis")
CH = None
FONT_SEMI = F.SEMI
VALUE_COL = (246, 236, 232)
SS = 4

PARAMS = T.NAMES
P = {n: i for i, n in enumerate(PARAMS)}
CHOICES, BOOLS = T.CHOICES, T.BOOLS
DEMO, DEMO_TEXT = dict(T.DEFAULTS), dict(T.TEXTS)
DEMO2 = dict(DEMO, **{"Tune": .9, "Mix": .8, "Drive": .7, "Damping": .25, "Decay": 1.0, "LFO Rate": .75, "LFO Amount": .6, "Mode": 1.0,
                      "Wave": 1, "Aux Mode": 0, "Octave": .5, "Aux": 1, "Engage": 0, "Bend": 1, "Buzz": .7, "Spread": .9})
DEMO2_TEXT = dict(DEMO_TEXT, **{"Tune": "D#4", "Mix": "80 %", "Drive": "70 %", "Damping": "25 %", "Decay": "Endless", "LFO Rate": "22 Hz", "LFO Amount": "60 %",
                                "Buzz": "70 %", "Spread": "90 %"})
LABEL = {"LFO Rate": "RATE", "LFO Amount": "AMOUNT", "Morph Tune": "TUNE", "Morph Decay": "DECAY", "Morph Damp": "DAMPING", "Morph Mix": "MIX", "Morph Drive": "DRIVE",
         "Tune Mod": "ON TUNE", "Mix Mod": "ON MIX", "Drive Mod": "ON DRIVE", "Damp Mod": "ON DAMP", "Decay Mod": "ON DECAY",
         "Strum Time": "TIME"}


def H(name):
    return "Parameter %d" % P[name]


def font(size):
    return ImageFont.truetype(FONT_SEMI, size)


# ------------------------------------------------------------------------------------------------------------------
# The live picture: strings between two bridges. Mode strings them, Tune moves the far bridge (drag it)
# ------------------------------------------------------------------------------------------------------------------
BRIDGE_FRAMES = 64


def mode_strip():
    a, b = CH.at(554, F.DIAL[1] + 6), CH.at(1032, F.DIAL[1] + F.DIAL[3] - 6)
    box = [int(round(a[0])), int(round(a[1])), int(round(b[0] - a[0])), int(round(b[1] - a[1]))]
    w, h = box[2:]
    strip = Image.new("RGBA", (w, h * 4), (232, 196, 190, 0))
    sets = ([0, 12, 19, 24, 28], [0, 3.5, 7, 10.5, 14], [0, 7, 14, 21, 28], list(range(12)))
    for f, semis in enumerate(sets):
        im = Image.new("RGBA", (w * SS, h * SS), (232, 196, 190, 0))
        d = ImageDraw.Draw(im)
        top = max(semis)
        for s in semis:
            y = (h - 7 - (h - 14) * s / top) * SS
            wd = max(1.0, (3.4 - 2.2 * s / top) if len(semis) < 12 else 1.5)
            d.line([(0, y), (w * SS, y)], fill=(150, 118, 118, 255), width=int((wd + 1.2) * SS))
            d.line([(0, y - .35 * SS), (w * SS, y - .35 * SS)], fill=(250, 226, 214, 255), width=int(wd * SS * .8))
        strip.paste(im.resize((w, h), Image.LANCZOS), (0, f * h))
    return strip, box


def bridge_strip():
    y0, y1 = F.DIAL[1] + 2, F.DIAL[1] + F.DIAL[3] - 2
    a, b = CH.at(F.TRACK[0], y0), CH.at(1036, y1)
    box = [int(round(a[0])), int(round(a[1])), int(round(b[0] - a[0])), int(round(b[1] - a[1]))]
    w, h = box[2:]
    strip = Image.new("RGBA", (w, h * BRIDGE_FRAMES), (0, 0, 0, 0))
    for f in range(BRIDGE_FRAMES):
        im = Image.new("RGBA", (w * SS, h * SS), (8, 6, 7, 0))
        d = ImageDraw.Draw(im)
        x = (CH.at(F.track_x(f / (BRIDGE_FRAMES - 1)), F.DIAL[1] + 40)[0] - box[0]) * SS
        d.rectangle([x + 4 * SS, 4 * SS, w * SS, (h - 4) * SS], fill=(8, 6, 7, 135))       # past the bridge the string is still
        q = lambda dx, y: (x + dx * SS, y * SS)  # noqa: E731
        d.polygon([q(-12, h - 3), q(-4.5, 3), q(4.5, 3), q(12, h - 3)], fill=(236, 214, 190, 255))
        d.polygon([q(-6, h - 3), q(-1.5, 12), q(1.5, 12), q(6, h - 3)], fill=(150, 104, 106, 255))
        d.line([q(-12, h - 3), q(12, h - 3)], fill=(236, 214, 190, 255), width=3 * SS)
        strip.paste(im.resize((w, h), Image.LANCZOS), (0, f * h))
    return strip, box


# ------------------------------------------------------------------------------------------------------------------
# Layout tables (FLAT page positions; tools/face3d.py builds the 3D scenes from them)
# ------------------------------------------------------------------------------------------------------------------
def pill(size, pill_w, pill_h=34, text=None, track=.4):
    """A printed choice; the chosen one sits in a cream pill (the touch area round it stays finger size)."""
    def draw(w, on):
        ink = F.PILL_INK if on else F.BONE
        im = Image.new("RGBA", (w["w"] * SS, w["h"] * SS), (F.PILL if on else ink) + (0,))
        d = ImageDraw.Draw(im)
        cx, cy = im.width / 2, im.height / 2
        if on:
            d.rounded_rectangle([cx - pill_w * SS / 2, cy - pill_h * SS / 2, cx + pill_w * SS / 2, cy + pill_h * SS / 2], radius=7 * SS, fill=F.PILL + (255,))
        f = ImageFont.truetype(FONT_SEMI, int(size * SS))
        x = cx - stomp3d.text_width(FONT_SEMI, int(size * SS), text, track * SS) / 2
        for c in text:
            d.text((x, cy + size * SS * .35), c, font=f, fill=ink + (255,), anchor="ls")
            x += f.getlength(c) + track * SS
        return im.resize((w["w"], w["h"]), Image.LANCZOS)
    return draw


def lamp_strip(p):
    """The lamps of a list as one film strip: frame k = lamp k lit."""
    parts = [CH.patch("led", "lamp %s %d" % (p, i)) for i in range(len(CHOICES[p]))]
    x0, y0 = min(b[0] for _, _, b in parts), min(b[1] for _, _, b in parts)
    x1, y1 = max(b[0] + b[2] for _, _, b in parts), max(b[1] + b[3] for _, _, b in parts)
    strip = Image.new("RGBA", (x1 - x0, (y1 - y0) * len(parts)), (0, 0, 0, 0))
    for k, (im, n, b) in enumerate(parts):
        strip.paste(stomp3d.frame(im, 1, n), (b[0] - x0, k * (y1 - y0) + b[1] - y0))
    return strip, [x0, y0, x1 - x0, y1 - y0]


class Table:
    """Widgets on one deck: knob, printed choices and keys, placed by column and row."""

    def __init__(self, wg, cols, rows, prefix=""):
        self.wg, self.cols, self.rows, self.prefix = wg, cols, rows, prefix

    def knob(self, p, x, y):
        self.wg.append(dict(kind="knob", id=self.prefix + p, param=p, cx=x + F.KX, cy=y, wx=x + F.VX, wy=y + 15, size=F.DECK_KNOB, style="deck", ww=F.WIN_W, wh=F.WIN_H,
                            label=LABEL.get(p, p.upper()), label_at=(x + F.VX, y - 19)))

    def words(self, p, c, r, names, size, widths, gap, rows=1):
        """Printed choices in one or two rows: widths = the touch cells side by side, gap = how much slimmer the pill is."""
        x, y, n, per = self.cols[c], self.rows[r], len(names), len(names) // rows
        left = x - sum(widths) / 2
        for i, t in enumerate(names):
            k, w = i % per, widths[i % per]
            top = y + 13 - 25 if rows == 1 else y - 33 + 48 * (i // per)
            self.wg.append(dict(kind="legend", id=self.prefix + "%s %d" % (p, i), param=p, idx=i, n=n, x=left + sum(widths[:k]), y=top, w=int(w), h=50 if rows == 1 else 48,
                                text=t, size=size, track=.4, draw_img=pill(size, int(w) - gap + 1, text=t), img="%s%s_%d" % (self.prefix.lower(), p.lower().replace(" ", "_"), i)))
        self.wg[-1].update(label=LABEL.get(p, p.upper()), label_at=(x, y - 28 if rows == 1 else y - 45))

    def key(self, p, c, r, off, on, momentary=False, **more):
        x, y = self.cols[c], self.rows[r]
        stem = "key_%s%s" % (self.prefix.lower(), p.lower().replace(" ", "_"))
        self.wg.append(dict(kind="button", id=self.prefix + p, param=p, cx=x, cy=y + 13, w=128, h=46, sizes=[21], text=off, text_on=on, lit=(236, 170, 160), ink=F.BONE,
                            ink_on=F.PILL_INK, off=stem + "_off.png", on=stem + "_on.png", pad=10, pad_y=10, pure=1.0, glow=.55, momentary=momentary,
                            label=LABEL.get(p, p.upper()), label_at=(x, y - 28), **more))


def face_widgets():
    wg = []
    for p, x in F.BIG:
        wg.append(dict(kind="knob", id="face " + p, param=p, cx=x, cy=F.BIG_Y, wy=None, size=F.BIG_D, style="big"))
    for p, x in F.SMALL:
        wg.append(dict(kind="knob", id="face " + p, param=p, cx=x, cy=F.SMALL_Y, wy=None, size=F.SMALL_D, style="small"))
    for p, spots in F.LAMPS.items():                      # one lamp of each row lit: the row's picture is one film strip
        for i, (x, y) in enumerate(spots):
            wg.append(dict(kind="lamp", id="lamp %s %d" % (p, i), param=p, cx=x, cy=y, color=F.CREAM_LIT, off=F.CREAM_OFF, r=F.LAMP_R, flat=True))
    for p, at in F.LEDS.items():
        wg.append(dict(kind="led", param=p, id="lamp " + p, cx=at[0], cy=at[1], r=F.LAMP_R, flat=True, strip="led_%s.png" % p.lower(), frames=2, glow_box=44,
                       colors=[F.CREAM_LIT], off=F.CREAM_OFF))
    for p, x in zip(("Aux", "Engage"), F.FOOT_X):
        wg.append(dict(kind="stomp", id="stomp " + p, param=p, cx=x, cy=F.FOOT_Y, size=F.FOOT_D))

    t = Table(wg, F.COLS, F.ROWS)
    for c, col in enumerate(T.COLUMNS):
        for r, p in enumerate(col):
            if p == "Mode":
                t.words(p, c, r, ("SINGLE", "THIRDS", "FIFTHS", "CHROMA"), 19, (86, 86), 8, rows=2)
            elif p == "Wave":
                t.words(p, c, r, ("PERIODIC", "RANDOM"), 18, (92, 82), 6)
            elif p == "Octave":
                t.words(p, c, r, ("0", "+1", "-1"), 22, (56, 56, 56), 8)
            elif p == "Aux Mode":
                t.words(p, c, r, ("MORPH", "STRUM"), 20, (82, 82), 8)
            elif p == "Strum":
                t.key(p, c, r, "STRUM", "STRUM", momentary=True)
            elif p == "Aux":
                t.key(p, c, r, "AUX", "AUX ON")
            elif p == "Engage":
                t.key(p, c, r, "OFF", "ON")
            else:
                t.knob(p, F.COLS[c], F.ROWS[r])
    t.knob("Level", F.COLS[3], 84)
    return wg


def page_widgets(page):
    wg = []
    t = Table(wg, F.WCOLS, F.WROWS, page + " ")
    for c, col in enumerate(T.MORE if page == "more" else T.MORPH):
        for r, p in enumerate(col):
            if p in ("Quantize", "Trails", "Sync"):
                t.words(p, c, r, ("OFF", "ON"), 21, (72, 72), 8)
            elif p == "Wave":
                t.words(p, c, r, ("PERIODIC", "RANDOM"), 18, (96, 86), 6)
            elif p == "Strum":
                t.key(p, c, r, "STRUM", "STRUM", momentary=True)
            elif p == "Aux":
                t.key(p, c, r, "AUX", "AUX ON")
            else:
                t.knob(p, F.WCOLS[c], F.WROWS[r])
    return wg


def lamp_strip(p):
    """The lamps of a list as one film strip: frame k = lamp k lit."""
    parts = [CH.patch("led", "lamp %s %d" % (p, i)) for i in range(len(CHOICES[p]))]
    x0, y0 = min(b[0] for _, _, b in parts), min(b[1] for _, _, b in parts)
    x1, y1 = max(b[0] + b[2] for _, _, b in parts), max(b[1] + b[3] for _, _, b in parts)
    w, h = x1 - x0, y1 - y0
    strip = Image.new("RGBA", (w, h * len(parts)), (0, 0, 0, 0))
    for k, (im, n, b) in enumerate(parts):
        cell = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        cell.paste(stomp3d.frame(im, 1, n), (b[0] - x0, b[1] - y0))
        strip.paste(cell, (0, k * h))
    return strip, [x0, y0, w, h]


def extra_widgets():
    """The parts that are ours to place: the strings and their bridge, the lamp rows and the push buttons' touch areas."""
    film, box = mode_strip()
    out = [dict(kind="film", name="strings film", param="Mode", box=box, strip="strings.png", frames=4, film=film)]
    film, box = bridge_strip()
    out.append(dict(kind="slide", name="bridge", param="Tune", box=box, strip="bridge.png", frames=BRIDGE_FRAMES, film=film))
    for p in F.LAMPS:
        film, box = lamp_strip(p)
        out.append(dict(kind="film", name=p + " lamps", param=p, box=box, strip="lamps_%s.png" % p.lower().replace(" ", "_"), frames=len(CHOICES[p]), film=film))
    # a button steps on each tap: one touch area per choice, stacked; only the present choice's is there, and it picks the next
    for p, (x, y) in F.BUTTONS.items():
        n = len(CHOICES[p])
        for i in range(n):
            out.append(dict(kind="next", param=p, idx=i, n=n, box=CH.rect(x - 31, y - 31, 62, 62)))
    return out


# ------------------------------------------------------------------------------------------------------------------
# TUI
# ------------------------------------------------------------------------------------------------------------------
R = "%d %d %d %d"
BGC = "ff5e4330"                                       # the desk's brown, so a late picture never flashes grey


def film_image(image, frames):
    return obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", image), ("numFrames", frames), ("handleName", "Data"))


def is_deck(w):
    return w.get("cx", w.get("x", 0)) > F.DECK[0] and not str(w.get("id", "")).startswith(("face", "stomp", "lamp"))


def frames_of(parts, columns, ch):
    return [skin.qrect(parts, c, pad=2, ch=ch) for c in columns]


def no_repeats(definitions, names):
    """A component name used twice (also on another page) shows stray values on the MPC: stop."""
    for what, got in (("component definition", definitions), ("control", names)):
        twice = sorted({n for n in got if got.count(n) > 1})
        if twice:
            sys.exit("make_skin: %s name used twice: %s" % (what, ", ".join(twice)))


def page_children(face, extra):
    defs, children = [], []
    for w in extra:
        if w["kind"] == "slide":                           # a picture you can drag
            bw, bh = w["box"][2:]
            defs.append((w["name"], component_definition(skin._acts("knob overlay"), [entry("head", "Knob", knob_filmstrip_data(w["strip"], w["frames"], drag="Horizontal"),
                         "0 0 %d %d" % (bw, bh), "No", "Show", "Always")], "00000000")))
        if w["kind"] == "film":
            children.append(entry(w["name"], "Image", film_image(w["strip"], w["frames"]), R % tuple(w["box"]), "No", "Hide", "Always", remap=[("Data", H(w["param"]))]))
    for w in extra:
        if w["kind"] == "slide":
            children.append(entry(w["name"] + " slide", w["name"], obj(("version", 1), ("handleName", "Data")), R % tuple(w["box"]), "Yes", "Hide", "Always", remap=[("Data", H(w["param"]))]))
    order = {"led": 0, "knob": 1, "legend": 2, "button": 3, "stomp": 4}
    for w in sorted(face, key=lambda w_: order[w_["kind"]]):
        remap = [("Data", H(w["param"]))]
        if w["param"] == "Strum":                         # on while the finger is there
            remap = [("Data", "ResetOnGestureEnd/" + H("Strum"))]
        if w["kind"] == "legend":
            children.append(entry(w["id"], "Button", button_data(w["img"] + "_on.png", w["img"] + "_off.png", w["idx"], w["n"]),
                                  R % (w["x"], w["y"], w["w"], w["h"]), "No", "Hide", "Always", remap=remap))
        else:
            child = skin.entry_for(w, H, remap)
            children.append(child)
    for w in extra:
        if w["kind"] == "next":
            children.append(entry("%s next %d" % (w["param"], w["idx"]), "Button", button_data("clear.png", "clear.png", (w["idx"] + 1) % w["n"], w["n"]), R % tuple(w["box"]),
                                  "No", "Hide", "Always", remap=[("Data", H(w["param"]))], invalidating=["IndexedEnabling/%d/%d/%s" % (w["idx"], w["n"], H(w["param"]))]))
    return defs, children


def build_tui(pages, cell_defs):
    """pages: (tab name, widgets, extra, background file, chassis, Q-Link columns)."""
    defs = list(cell_defs.items())
    defs.append(("knob overlay", overlay_component("KnobOverlay", knob_overlay_data(False), BGC)))
    tabs, rects, names = [], {}, []
    for k, (name, face, extra, bg, ch, columns) in enumerate(pages):
        d, children = page_children(face, extra)
        defs.extend(d)
        rects[name] = frames_of([w for w in face if name != "PEDAL" or is_deck(w)], columns, ch)
        names += [dict(dict(c)["componentData"])["name"] for c in children if dict(dict(c)["componentData"])["name"] not in ("Button",)]
        tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", k), ("fnKeySubIndex", 0),
                        ("componentDefinition", component_definition([], children, BGC, bg_image=bg)), ("qlinkBoundsData", rects[name])))
    bdefs, bchildren, brects = bent_board.tui_page(bent_spec.SPEC, H)
    defs.extend(bdefs.items())
    tabs.append(obj(("version", 1), ("tabName", "BENT"), ("fnKeyIndex", len(tabs)), ("fnKeySubIndex", 0),
                    ("componentDefinition", component_definition([], bchildren, "ff1c1418", bg_image="bg_bent.png")), ("qlinkBoundsData", brects)))
    replacements = [obj(("key", H(n)), ("value", list(c))) for n, c in CHOICES.items()]
    replacements += [obj(("key", H(n)), ("value", ["Off", "On"])) for n in BOOLS]
    no_repeats([k for k, _ in defs], [])
    page = obj(("version", 1),
               ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                            ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs]))),
               ("replacementStrings", replacements), ("info", obj(("version", 1), ("type", "CompleteDescription"))), ("tabs", tabs))
    return obj(("pageData", page)), rects


def build_qlinks():
    def qmap(cols):
        m = {}
        for c, params in enumerate(cols):
            for r, p in enumerate(params):
                m[13 + c - 4 * r] = P[p]
        return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))

    pages = (T.COLUMNS, T.MORE, T.MORPH, bent_spec.qlink_columns(bent_spec.SPEC))
    entries = [obj(("Tab", i + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(c))) for i, c in enumerate(pages)]
    return obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("Screen Mode Q-Links", obj(("version", 4), ("map", entries))), ("Program Mode Q-Links", qmap(T.COLUMNS)))


# ------------------------------------------------------------------------------------------------------------------
def render_preview(bg, face, extra, assets, rects=(), demo=None, texts=None):
    demo, texts = demo or DEMO, texts or DEMO_TEXT
    norm = lambda p: float(demo.get(p, 0))  # noqa: E731
    im = bg.convert("RGBA")
    for w in extra:
        if w["kind"] in ("film", "slide"):
            n = w["frames"]
            im.alpha_composite(stomp3d.frame(assets[w["strip"]], int(round(norm(w["param"]) * (n - 1))), n), tuple(w["box"][:2]))
    for w in face:
        if w["kind"] == "legend":
            on = int(round(norm(w["param"]) * (w["n"] - 1))) == w["idx"]
            im.alpha_composite(assets[w["img"] + ("_on.png" if on else "_off.png")], (w["x"], w["y"]))
        else:
            skin.preview(im, w, assets, norm, texts.get(w["param"], ""), font(21), VALUE_COL)
    for q in rects:
        x, y, w_, h = map(int, q.split())
        ImageDraw.Draw(im).rounded_rectangle([x, y, x + w_, y + h], radius=10, outline=(255, 162, 26, 255), width=3)
    return im


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("params")
    ap.add_argument("out")
    ap.add_argument("--preview")
    ap.add_argument("--scene", help="only write the 3D scene for tools/stomp3d/bake.py into this folder")
    ap.add_argument("--page", default="")
    a = ap.parse_args()
    if a.scene:
        # the bake's legibility gate reads the choices as words (width, size, neighbours), not as pictures
        strip = lambda wg: [{k: v for k, v in w.items() if k != "draw_img"} for w in wg]  # noqa: E731
        (F.build_page(a.page, strip(page_widgets(a.page))) if a.page else F.build(strip(face_widgets()))).export(a.scene)
        return
    global CH
    if os.path.isdir(a.out):
        shutil.rmtree(a.out)
    os.makedirs(a.out)
    assets = {}

    def save(name, im):
        assets[name] = im
        im.save(os.path.join(a.out, name), optimize=True)

    line = dict(color=(248, 248, 248), edge=(2, 2, 2, 120), bar=True)
    pointers = {"big": dict(line, width=8.8, edge=None, bar=False), "small": dict(line, width=5.0, edge=None), "deck": dict(line, width=4.0, edge=None)}
    pages, bgs, defs = [], {}, {}
    for page, name, columns in (("", "PEDAL", T.COLUMNS), ("more", "MORE", T.MORE), ("morph", "MORPH", T.MORPH)):
        CH = stomp3d.Chassis(CHASSIS + ("_" + page if page else ""))
        wg = page_widgets(page) if page else face_widgets()
        face = skin.place(CH, [w for w in wg if w["kind"] != "lamp"])
        extra = [] if page else extra_widgets()
        for w in face:                                   # one pointer strip per page's knobs: their lean differs across the page
            if w["kind"] == "knob" and page:
                w["strip"] = "ptr_%s_%s.png" % (page, w["style"])
        skin.save_parts(CH, face, save, pointers, FONT_SEMI)
        for w in extra:
            if "film" in w:
                save(w["strip"], w["film"])
        bg = CH.background()
        bgs[name] = (bg, face, extra)
        bg.convert("RGB").save(os.path.join(a.out, "bg_%s.png" % name.lower()), optimize=True)
        defs.update(skin.defs(face, VALUE_COL, height=25.0))
        pages.append((name, face, extra, "bg_%s.png" % name.lower(), CH, columns))
    bg_bent = bent_board.render_page(bent_spec.SPEC)
    bg_bent.save(os.path.join(a.out, "bg_bent.png"), optimize=True)
    for n, im in bent_board.make_assets(bent_spec.SPEC).items():
        save(n, im)

    tui, rects = build_tui(pages, defs)
    for name, data in (("TUI.json", tui), ("Q-Links.json", build_qlinks())):
        with open(os.path.join(a.out, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(dump_json(data) + "\n")

    if a.preview:
        if os.path.isdir(a.preview):
            shutil.rmtree(a.preview)
        os.makedirs(a.preview)
        shots = []
        for name, (bg, face, extra) in bgs.items():
            shots.append((name + " (clean)", render_preview(bg, face, extra, assets)))
            shots.append((name + " (Q-Links)", render_preview(bg, face, extra, assets, rects[name])))
        bg, face, extra = bgs["PEDAL"]
        shots.append(("PEDAL (played)", render_preview(bg, face, extra, assets, (), DEMO2, DEMO2_TEXT)))
        shots.append(("BENT", bent_board.page_with_widgets(bg_bent, bent_spec.SPEC, assets, bent_spec.DEMO)))
        for name, im in shots:
            im.convert("RGB").save(os.path.join(a.preview, "Wallz - %s.png" % name))
    total = sum(os.path.getsize(os.path.join(a.out, n)) for n in os.listdir(a.out))
    print("make_skin: %d files, %.1f KB" % (len(os.listdir(a.out)), total / 1024))


if __name__ == "__main__":
    main()
