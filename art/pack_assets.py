"""Normalled: copy the finished renders into plugin/assets (what the plugin embeds).

    python3 pack_assets.py
"""
import os
import shutil

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE, os.environ.get("NM_BUILD", "build"))
DEST = os.path.join(HERE, "..", "plugin", "assets")


def main():
    os.makedirs(DEST, exist_ok=True)
    for src, name in (("panel_bare.jpg", "panel_bare.jpg"), ("panel_lit.jpg", "panel_lit.jpg")):
        im = Image.open(os.path.join(BUILD, src)).convert("RGB")
        im.save(os.path.join(DEST, name), quality=92, optimize=True, progressive=False)
    lib = os.path.join(HERE, "build_lib")
    for src, name in (("panel_bare.jpg", "library_bare.jpg"), ("panel_lit.jpg", "library_lit.jpg")):
        im = Image.open(os.path.join(lib, src)).convert("RGB")
        im.save(os.path.join(DEST, name), quality=92, optimize=True, progressive=False)
    for sub in ("strips", "sprites"):
        for f in sorted(os.listdir(os.path.join(BUILD, sub))):
            if f.endswith(".png"):
                Image.open(os.path.join(BUILD, sub, f)).save(os.path.join(DEST, f), optimize=True)
    total = 0
    for f in sorted(os.listdir(DEST)):
        n = os.path.getsize(os.path.join(DEST, f))
        total += n
        print(f"{f:24s} {n / 1e6:6.2f} MB")
    print(f"{'total':24s} {total / 1e6:6.2f} MB")
    _ = shutil


if __name__ == "__main__":
    main()
