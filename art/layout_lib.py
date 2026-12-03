"""Normalled: the patch library, a second panel that opens over the first (880 x 600 points).

Same finish and parts as the main panel (layout.py): banks on the left, the list of patches in a
big readout, a select knob, and a row of keys that start a new patch from each route.
"""
import layout as _M
from layout import (ACCENT, BAR, DISPLAY, FONTS, INK, KEY_H, KEY_W, PANEL, hexc, text_width)  # noqa: F401

W, H = 880, 600
CHEEK = 22
PX0, PX1 = CHEEK, W - CHEEK
CX0, CX1 = PX0 + 14, PX1 - 14
CY0, CY1 = 12, H - 12

controls, prints, leds, displays, screws, sections = [], [], [], [], [], []
RAIL_SEGS = []
METER = None
ENC = _M.ENC
KNOB = _M.KNOB
TRIM_R = _M.TRIM_R
FADER_CAP = _M.FADER_CAP
FADER_SLOT_W = _M.FADER_SLOT_W
STRIP_FRAMES = _M.STRIP_FRAMES
SWEEP = _M.SWEEP
KEY_W, KEY_H = _M.KEY_W, _M.KEY_H


def _swap():
    """Point layout.py's drawing helpers at this page's lists while it is built."""
    saved = (_M.controls, _M.prints, _M.leds, _M.displays, _M.sections)
    _M.controls, _M.prints, _M.leds, _M.displays, _M.sections = controls, prints, leds, displays, sections
    return saved


_saved = _swap()
text, rect, line, key, encoder, display, section = _M.text, _M.rect, _M.line, _M.key, _M.encoder, _M.display, _M.section

# Header
hy = CY0 + 28
text("RUMPUS ROOM RECORDS", CX0 + 6, hy - 9, 16, "title", 0.26, anchor="lm")
text("NORMALLED · TYPE NM 6", CX0 + 6, hy + 9, 9, "label", 0.30, anchor="lm")
line(CX0 + 6, hy + 16.5, CX0 + 6 + 240, hy + 16.5, 1.0)
text("LIBRARY", CX1 - 10, hy - 5, 30, "title", 0.20, anchor="rm")
text("PATCHES · BANKS · ROUTES", CX1 - 10, hy + 16, 9, "label", 0.26, anchor="rm")
_sw1 = CX1 - 10 - text_width("LIBRARY", 30, "title", 0.2) - 18 - 6
for i, c in enumerate(["cream", "orange", "teal", "mustard", "red"][::-1]):
    x1 = _sw1 - i * 29
    rect(x1 - 24, hy - 4, x1, hy + 4, "accent_" + c, radius=2)

MAIN_Y0 = CY0 + 56 + 4
NEW_Y1 = CY1
NEW_Y0 = NEW_Y1 - 96
MAIN_Y1 = NEW_Y0 - 4

# BANK
BANKS = ["generative", "ambient", "complex", "plucked", "pads", "bass", "user", "all"]
x0, x1 = CX0, CX0 + 190
top = section(x0, MAIN_Y0, x1, MAIN_Y1, "bank", "teal")
for i, b in enumerate(BANKS):
    cx = x0 + 190 * (0.27 if i % 2 == 0 else 0.73)
    cy = top + 12 + (MAIN_Y1 - top - 24) * (i // 2 + 0.5) / 4 + 4
    key(None, cx, cy, b, action=f"bank_{b}")

# PATCHES
x0, x1 = CX0 + 190 + 10, CX1 - 150 - 10
top = section(x0, MAIN_Y0, x1, MAIN_Y1, "patches", "mustard")
LIST = {"x0": x0 + 1.5 + 10, "y0": top + 10, "x1": x1 - 1.5 - 10, "y1": MAIN_Y1 - 1.5 - 10}
display("disp_list", LIST["x0"], LIST["y0"], LIST["x1"], LIST["y1"], "list")
TAPE = {"x": x1 - 12 - 62, "y": MAIN_Y0 + 3 + 24 + 1, "text": "don't overwrite 3–6", "w": 124, "rot": -2.5}

# SELECT
x0, x1 = CX1 - 150, CX1
top = section(x0, MAIN_Y0, x1, MAIN_Y1, "select", "red")
cx = (x0 + x1) / 2
encoder(None, cx, top + 70, "e50", "select", label_dy=25 + 4 + 7)
controls[-1]["action"] = "select"
key(None, cx - 34, top + 190, "load", action="load")
key(None, cx + 34, top + 190, "panel", action="panel")
key(None, cx - 34, top + 270, "save", action="save")
key(None, cx + 34, top + 270, "delete", action="delete")

# NEW FROM ROUTE
x0, x1 = CX0, CX1
top = section(x0, NEW_Y0, x1, NEW_Y1, "new from route")
for i, r in enumerate(_M.ROUTE_NAMES):
    cx = x0 + 18 + 40 + (x1 - x0 - 36 - 80) * i / 5
    key(None, cx, NEW_Y1 - 1.5 - 8 - 12 - 4 - KEY_H / 2, r, action=f"new_{i}")

for (sx, sy, a) in ((PX0 + 10, 8, 30), (PX1 - 10, 8, -20), (PX0 + 10, H - 8, 75), (PX1 - 10, H - 8, 5)):
    screws.append((sx, sy, a))

_M.controls, _M.prints, _M.leds, _M.displays, _M.sections = _saved

if __name__ == "__main__":
    print(len(controls), "controls,", len(leds), "lamps,", len(displays), "displays,", len(prints), "print items")
