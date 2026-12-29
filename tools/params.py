#!/usr/bin/env python3
"""params.py - Wallz's parameters for the skin, read from build/params.json (src/Wallz.cpp is the master; build_all.py
writes that file in its first step), and the Q-Link columns of every page. MIT, (c) 2026 GreasyCratez."""
import json
import os

PATH = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "params.json")
with open(PATH, encoding="utf-8") as f:
    DATA = json.load(f)
PARAMS = DATA["params"]
NAMES = [p["name"] for p in PARAMS]
# Tune reads as note names, so the SDK's dump calls it a list; on the panel it is a knob
CHOICES = {p["name"]: p["choices"] for p in PARAMS if p["kind"] == "choice" and p["name"] not in ("Tune", "Morph Tune")}
BOOLS = [p["name"] for p in PARAMS if p["kind"] == "bool"]
DEFAULTS = {p["name"]: p["default"] for p in PARAMS}
TEXTS = {p["name"]: (p["display"] + (" " + p["label"] if p["label"] else "")) for p in PARAMS}

# Q-Link columns, top to bottom, page by page
COLUMNS = [["Tune", "Mode", "Decay", "Damping"], ["Drive", "Mix", "Buzz", "Spread"], ["LFO Rate", "LFO Amount", "Wave", "Strum"], ["Octave", "Aux Mode", "Aux", "Engage"]]
MORE = [["Key", "Tuning", "Fine", "Quantize"], ["Strum Time", "Grid", "Trails", "Strum"], ["Shape", "Skew", "Sync"], ["Body", "Low Cut"]]
MORPH = [["Morph Tune", "Morph Decay", "Morph Damp", "Morph Mix"], ["Morph Drive", "Rise", "Fall", "Aux"], ["Tune Mod", "Mix Mod", "Drive Mod", "Damp Mod"],
         ["Decay Mod", "LFO Amount", "Wave", "LFO Rate"]]
BENT = [["Slip Peg", "Crack", "Rust", "Starve"], ["Cross", "Stuck", "Hammer", "Bend"]]
