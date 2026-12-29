#!/usr/bin/env python3
"""Wallz: build and check everything with Akai's MPC Plugin SDK.

    python tools/build_all.py     native build, skin + previews, logo check, native + arm32 + arm64, UI preview,
                                  host_sim, the plugin's own tests, level and wet checks, preset report check, zip in dist/

The 3D page is baked separately (python tools/stomp3d/bake.py, needs Blender); tools/chassis/ holds the result, so
this needs only Pillow and numpy. MPC_SDK=/path/to/sdk builds it from anywhere else.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
NAME, SLUG = "Wallz", "wallz"


def step(title, cmd, keep=None):
    print("== " + title, flush=True)
    if keep:                                                # show it and keep a copy in tests/
        r = subprocess.run(cmd, cwd=SDK, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print(r.stdout, flush=True)
        with open(os.path.join(PROJ, "build", keep), "w", encoding="utf-8", newline="\n") as f:
            f.write(r.stdout)
        code = r.returncode
    else:
        code = subprocess.call(cmd, cwd=SDK)
    if code != 0:
        sys.exit("FAILED: " + title)


def main():
    if not os.path.isfile(os.path.join(SDK, "tools", "build.py")):
        sys.exit("No MPC Plugin SDK at %s: put this folder in <sdk>/plugins/ or set MPC_SDK." % SDK)
    py = sys.executable
    build = [py, os.path.join(SDK, "tools", "build.py"), PROJ]

    step("native build (parameter list for the skin)", build + ["--target", "native"])
    step("skin", [py, os.path.join(HERE, "make_skin.py"), os.path.join(PROJ, "build", "params.json"), os.path.join(PROJ, "skins"),
                  "--preview", os.path.join(PROJ, "docs", "skin-preview")])
    logo = os.path.join(SDK, "plugins", "GreasyCratez-Handbook", "tools", "logo_check.py")
    if os.path.isfile(logo):
        step("logo check", [py, logo, PROJ])
    step("native + arm32 + arm64, validate", build)
    step("UI preview", [py, os.path.join(SDK, "tools", "preview_ui.py"), PROJ])
    ext = ".dll" if os.name == "nt" else (".dylib" if sys.platform == "darwin" else ".so")
    dll = os.path.join(PROJ, "build", "native", SLUG + ext)
    step("host_sim", [os.path.join(SDK, ".sdk-tools", "host_sim" + (".exe" if os.name == "nt" else "")), dll, "test", "--wav", os.path.join(PROJ, "build", "test.wav")], "host.txt")
    step("engine and panel tests", [py, os.path.join(PROJ, "tools", "run_tests.py")])
    for check in ("level_check.exe", "wet_check.exe"):     # the family's own checks, where the SDK checkout has them
        exe = os.path.join(SDK, "briefs", check)
        if os.path.isfile(exe):
            step(check[:-4].replace("_", " "), [exe, dll], check[:-4] + ".txt")
    exe = os.path.join(SDK, ".sdk-tools", "preset_report_check.exe")
    if os.path.isfile(exe):
        step("preset report check", [exe, dll])

    step("package (dist/)", [py, os.path.join(SDK, "tools", "package.py"), PROJ, "--out", os.path.join(PROJ, "dist")])
    print("\nOutput: " + os.path.join(PROJ, "build", "GreasyCratez - VST - " + NAME))


if __name__ == "__main__":
    main()
