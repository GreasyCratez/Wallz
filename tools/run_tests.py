#!/usr/bin/env python3
"""Compile and run the tests with the SDK's own compiler.   python tools/run_tests.py"""
import os
import subprocess
import sys

PROJ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
venv = os.path.join(SDK, ".sdk-tools", "zigenv", "Scripts" if os.name == "nt" else "bin", "python" + (".exe" if os.name == "nt" else "3"))

os.makedirs(os.path.join(PROJ, "build", "demos"), exist_ok=True)
bad = 0
for name, args in (("engine_test", []), ("demo", [os.path.join(PROJ, "build", "demos")])):
    exe = os.path.join(PROJ, "build", name + ".exe")
    r = subprocess.run([venv, "-m", "ziglang", "c++", "-std=c++17", "-O2", "-I" + os.path.join(SDK, "framework"), os.path.join(PROJ, "tests", name + ".cpp"), "-o", exe], capture_output=True, text=True)
    if r.returncode == 0:
        r = subprocess.run([exe] + args, capture_output=True, text=True)
    print("== %s\n%s%s" % (name, r.stdout, r.stderr if r.returncode else ""))
    bad += bool(r.returncode)
sys.exit(bad)
