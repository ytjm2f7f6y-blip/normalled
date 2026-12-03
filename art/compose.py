"""Normalled: put the rendered parts on the rendered panel, the way the plugin draws them.

    python3 compose.py [--build build] [--panel panel_bare.jpg] [--px 2] [--out composed.jpg]

For checking the art without building the plugin: every knob at its default, keys up, the lamps
of a typical patch lit from the lit render.
"""
import os
import sys

from PIL import Image

import layout as L

HERE = os.path.dirname(os.path.abspath(__file__))


def _arg(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


BUILD = os.path.join(HERE, _arg("--build", "build"))
PANEL = _arg("--panel", "panel_bare.jpg")
LIT = _arg("--lit", "panel_lit.jpg")
PX = float(_arg("--px", 2))
SPRITE_PX = float(_arg("--sprite-px", 2))
OUT = _arg("--out", "composed.jpg")
MARGIN = 12.0

DEFAULTS = {}
try:
    sys.path.insert(0, os.path.join(HERE, "..", "engine"))
except Exception:
    pass


def strip_frame(name, frac):
    im = Image.open(os.path.join(BUILD, "strips", f"{name}.png"))
    fw = im.size[0]
    n = im.size[1] // fw
    i = max(0, min(n - 1, int(round(frac * (n - 1)))))
    return im.crop((0, i * fw, fw, (i + 1) * fw))


def paste_centered(base, sprite, x, y):
    s = PX / SPRITE_PX
    if s != 1:
        sprite = sprite.resize((max(1, int(round(sprite.size[0] * s))), max(1, int(round(sprite.size[1] * s)))), Image.LANCZOS)
    base.alpha_composite(sprite, (int(round(x * PX - sprite.size[0] / 2)), int(round(y * PX - sprite.size[1] / 2))))


def main():
    base = Image.open(os.path.join(BUILD, PANEL)).convert("RGBA")
    lit_path = os.path.join(BUILD, LIT)
    lit = Image.open(lit_path).convert("RGBA") if os.path.exists(lit_path) else None
    if base.size != (int(L.W * PX), int(L.H * PX)):
        base = base.resize((int(L.W * PX), int(L.H * PX)), Image.LANCZOS)
    if lit and lit.size != base.size:
        lit = lit.resize(base.size, Image.LANCZOS)
    lit_ids = {"route_2", "rail_source", "rail_resonator", "rail_amp", "rail_texture", "mod_source", "mod_resonator", "mod_amp",
               "mod_texture", "power", "x_intosc_0", "x_wave_0", "f_keytrack_0", "g_steps_1", "g_gate_1", "v_voices_1", "v_mode_0", "v_bend_0"}
    lit_ids |= {f"meter_{c}_{s}" for c in range(2) for s in range(10 - c)}
    if lit:
        for l in L.leds:
            if l["id"] in lit_ids:
                r = (l.get("w", 2 * l.get("r", 3)) / 2 + 3, l.get("h", 2 * l.get("r", 3)) / 2 + 3)
                box = (int((l["x"] - r[0]) * PX), int((l["y"] - r[1]) * PX), int((l["x"] + r[0]) * PX), int((l["y"] + r[1]) * PX))
                base.paste(lit.crop(box), box[:2])
        for i, (x0, x1) in enumerate(L.RAIL_SEGS):
            if i in (0, 1, 2, 3, 4):
                box = (int(x0 * PX), int((L.RAIL_Y - 2) * PX), int(x1 * PX), int((L.RAIL_Y + 2) * PX))
                base.paste(lit.crop(box), box[:2])
    key_up = Image.open(os.path.join(BUILD, "sprites", "key_up.png"))
    key_down = Image.open(os.path.join(BUILD, "sprites", "key_down.png"))
    fcap = Image.open(os.path.join(BUILD, "sprites", "fader_cap.png"))
    for c in L.controls:
        t = c["type"]
        v = 0.5 if c.get("param") is None else (hash(c["param"]) % 100) / 100
        if t == "knob":
            paste_centered(base, strip_frame("knob_" + c["size"], v), c["x"], c["y"])
        elif t == "trim":
            paste_centered(base, strip_frame("trim", v), c["x"], c["y"])
        elif t == "encoder":
            paste_centered(base, strip_frame("enc32" if c["size"] == "e32" else "enc50", v), c["x"], c["y"])
        elif t == "key":
            paste_centered(base, key_down if c.get("param") in ("x_intosc", "f_keytrack") else key_up, c["x"], c["y"])
        elif t == "fader":
            paste_centered(base, fcap, c["x"], c["y1"] + (c["y0"] - c["y1"]) * v)
    base.convert("RGB").save(os.path.join(BUILD, OUT), quality=92)
    print("wrote", os.path.join(BUILD, OUT))


if __name__ == "__main__":
    main()
