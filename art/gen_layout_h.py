"""Normalled: write plugin/Layout.h from layout.py and layout_lib.py, so the plugin's controls sit
exactly on the rendered parts.

    python3 gen_layout_h.py
"""
import os

import layout as L
import layout_lib as LB

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "plugin", "Layout.h")

TYPES = {"knob": "Knob", "trim": "Trim", "encoder": "Encoder", "key": "Key", "fader": "Fader"}
SIZES = {"md": 0, "xs": 1, "e32": 0, "e50": 1}
MARGIN = 12.0       # the sprites' shadow margin (render.py SHADOW_MARGIN)


def f(v):
    return f"{v:.2f}f"


def s(v):
    return f'"{v}"' if v else "nullptr"


def controls_block(mod, name):
    lamp_index = {l["id"]: i for i, l in enumerate(mod.leds)}
    rows = []
    for c in mod.controls:
        t = c["type"]
        lamps = c.get("lamps", [])
        lamp0 = lamp_index[lamps[0]] if lamps else -1
        y = c.get("y", 0.0)
        y0, y1 = c.get("y0", 0.0), c.get("y1", 0.0)
        rows.append(f"    {{Ctl::{TYPES[t]}, {s(c.get('param'))}, {s(c.get('action'))}, {f(c['x'])}, {f(y)}, {SIZES.get(c.get('size'), 0)}, "
                    f"{c.get('steps', 0)}, {lamp0}, {len(lamps)}, {f(y0)}, {f(y1)}, {'true' if c.get('link') else 'false'}}},")
    return f"inline const Control {name}[] = {{\n" + "\n".join(rows) + "\n};\n"


def lamps_block(mod, name):
    rows = []
    for l in mod.leds:
        if l.get("shape") == "bar":
            rows.append(f"    {{\"{l['id']}\", {f(l['x'])}, {f(l['y'])}, {f(l['w'] / 2)}, {f(l['h'] / 2)}, false}},")
        else:
            rows.append(f"    {{\"{l['id']}\", {f(l['x'])}, {f(l['y'])}, {f(l['r'])}, {f(l['r'])}, true}},")
    return f"inline const Lamp {name}[] = {{\n" + "\n".join(rows) + "\n};\n"


def displays_block(mod, name):
    rows = [f"    {{\"{d['id']}\", {f(d['x0'])}, {f(d['y0'])}, {f(d['x1'])}, {f(d['y1'])}}}," for d in mod.displays]
    return f"inline const Display {name}[] = {{\n" + "\n".join(rows) + "\n};\n"


def main():
    out = ["// Written by art/gen_layout_h.py from art/layout.py and art/layout_lib.py: do not edit.",
           "// Positions in points; the panel is 1440 x 760 at 100 %, the library 880 x 600.",
           "#pragma once", "", "namespace nml {", "",
           "enum class Ctl { Knob, Trim, Encoder, Key, Fader };", "",
           "// size: knobs 0 large, 1 small; encoders 0 small, 1 large (endless). steps: a knob that snaps.",
           "// lamp0 / lamps: the key's lamps (indices into the lamp table). y0 / y1: a fader's travel (top, bottom).",
           "struct Control { Ctl type; const char* param; const char* action; float x, y; int size, steps, lamp0, lamps; float y0, y1; bool link; };",
           "struct Lamp { const char* id; float x, y, rx, ry; bool round; };",
           "struct Display { const char* id; float x0, y0, x1, y1; };", "",
           f"constexpr float kW = {L.W}.0f, kH = {L.H}.0f;",
           f"constexpr float kLibW = {LB.W}.0f, kLibH = {LB.H}.0f;",
           f"constexpr float kSpriteMargin = {MARGIN}f;",
           f"constexpr float kKnobR[2] = {{{f(L.KNOB['md'])}, {f(L.KNOB['xs'])}}};",
           f"constexpr float kEncR[2] = {{{f(L.ENC['e32'])}, {f(L.ENC['e50'])}}};",
           f"constexpr float kTrimR = {f(L.TRIM_R)};",
           f"constexpr float kKeyW = {f(L.KEY_W)}, kKeyH = {f(L.KEY_H)};",
           f"constexpr float kFaderCapW = {f(L.FADER_CAP[0])}, kFaderCapH = {f(L.FADER_CAP[1])};",
           f"constexpr float kSweep = {f(L.SWEEP)};", "",
           controls_block(L, "kControls"), lamps_block(L, "kLamps"), displays_block(L, "kDisplays"),
           controls_block(LB, "kLibControls"), lamps_block(LB, "kLibLamps"), displays_block(LB, "kLibDisplays"),
           "// The rail between the modules: each segment's x extent, at kRailY.",
           f"constexpr float kRailY = {f(L.RAIL_Y)};",
           "inline const float kRailSeg[5][2] = {" + ", ".join(f"{{{f(a)}, {f(b)}}}" for a, b in L.RAIL_SEGS) + "};",
           f"constexpr float kHintX = {f(L.HINT_POS[0])}, kHintY = {f(L.HINT_POS[1])};",
           f"constexpr float kListX0 = {f(LB.LIST['x0'])}, kListY0 = {f(LB.LIST['y0'])}, kListX1 = {f(LB.LIST['x1'])}, kListY1 = {f(LB.LIST['y1'])};",
           "", "}  // namespace nml", ""]
    with open(OUT, "w") as fh:
        fh.write("\n".join(out))
    print("wrote", OUT, len(L.controls), "controls,", len(L.leds), "lamps;", len(LB.controls), "library controls")


if __name__ == "__main__":
    main()
