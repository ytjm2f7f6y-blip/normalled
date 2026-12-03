"""Normalled: where everything on the panel is, in points (the window is 1440 x 760 at 100 %).

One table for the print (textures.py), the 3D parts (render.py) and the plugin's controls
(gen_layout_h.py writes plugin/Layout.h from it). x runs right, y runs down.

The arrangement follows the approved mockup (Main.dc.html on the design canvas): a header with
the route selector, a rail showing the signal path, six modules in a row, and below them patch,
generate, motion, macros and voice · out.
"""
import math

W, H = 1440, 760
CHEEK = 22                       # walnut end cheeks
PX0, PX1 = CHEEK, W - CHEEK      # the metal panel
CX0, CX1 = PX0 + 14, PX1 - 14    # inside the panel's margin
CY0, CY1 = 12, H - 12

# Colours (sRGB, 0..1). The ink is a warm cream; the accents follow the mockup's swatches.
def hexc(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))

PANEL = hexc("#1f3d4a")          # petrol
INK = hexc("#e9e2cf")
BAR = hexc("#e6decb")            # the module title bars
HINT = hexc("#ea8a5e")
ACCENT = {"cream": hexc("#e3d9c0"), "orange": hexc("#e08458"), "teal": hexc("#5ea19c"),
          "mustard": hexc("#d6ab55"), "red": hexc("#d4513d")}
DISPLAY = hexc("#f4a83a")        # amber readouts
DISPLAY_DIM = hexc("#7a5422")
DISPLAY_SUB = hexc("#b47c30")

# Part sizes (points)
KNOB = {"md": 28.0, "xs": 18.5}                  # skirt radius
KNOB_TICK_R = {"md": 33.0, "xs": 23.5}           # where the scale's ticks start
ENC = {"e32": 16.0, "e50": 25.0}
TRIM_R = 15.0
KEY_W, KEY_H = 36.0, 24.0
FADER_CAP = (28.0, 18.0)
FADER_SLOT_W = 6.0
LED_R = 3.5
SWEEP = 135.0                    # knobs turn from -135 to +135 degrees
STRIP_FRAMES = 128

controls = []    # what the plugin draws and the person turns or presses
prints = []      # ink on the panel: ("text", ...), ("rect", ...), ("line", ...), ("circle", ...)
leds = []        # lamps: lit by the plugin from the lit render
displays = []    # dark glass the plugin writes on
screws = []
sections = []    # module and box outlines


def text(s, x, y, size, font="label", track=0.0, anchor="mm", ink="ink", rot=0.0):
    prints.append(("text", s, x, y, size, font, track, anchor, ink, rot))


def rect(x0, y0, x1, y1, ink="ink", radius=0.0, outline=0.0):
    prints.append(("rect", x0, y0, x1, y1, ink, radius, outline))


def line(x0, y0, x1, y1, w, ink="ink"):
    prints.append(("line", x0, y0, x1, y1, w, ink))


def led(id_, x, y, r=LED_R, colour="red"):
    leds.append({"id": id_, "x": x, "y": y, "r": r, "colour": colour})


# ---------------------------------------------------------------------------
# Parts that print their own scales
def knob(param, x, y, size, label, lo="0", hi="10", sub="", steps=None):
    """A knob centred on (x, y). Its scale: eleven ticks; 0..10 numbers on the large ones."""
    r = KNOB_TICK_R[size]
    for i in range(11):
        a = math.radians(-SWEEP + 27 * i)
        major = i % 5 == 0
        ln = 5.0 if major else 3.0
        w = 1.8 if major else 1.2
        x0, y0 = x + math.sin(a) * r, y - math.cos(a) * r
        x1, y1 = x + math.sin(a) * (r + ln), y - math.cos(a) * (r + ln)
        line(x0, y0, x1, y1, w)
    rn = r + 9
    if size == "md" and lo == "0" and hi == "10":
        for n in range(0, 11, 2):
            a = math.radians(-SWEEP + 27 * n)
            text(str(n), x + math.sin(a) * rn, y - math.cos(a) * rn, 8, "num")
    else:
        for deg, s in ((-142, lo), (142, hi)):
            a = math.radians(deg)
            text(s, x + math.sin(a) * (rn + 4), y - math.cos(a) * (rn + 4), 8, "num")
    skirt = KNOB[size]
    ly = y + skirt + 13 + 7          # the label sits under the knob and its scale
    if label:
        text(label.upper(), x, ly, 11 if size == "md" else 10, "label", 0.14)
    if sub:
        text(sub.upper(), x, ly + 13, 9, "medium", 0.12)
    controls.append({"type": "knob", "param": param, "x": x, "y": y, "size": size, "steps": steps or 0})


def trim(param, x, y, label):
    if label:
        text(label.upper(), x, y + TRIM_R + 3 + 5.5, 9, "label", 0.10)
    controls.append({"type": "trim", "param": param, "x": x, "y": y})


def encoder(param, x, y, size="e32", label=None, label_dy=None):
    if label:
        r = ENC[size]
        text(label.upper(), x, y + r + 4 + 7 if label_dy is None else y + label_dy, 11, "label", 0.14)
    controls.append({"type": "encoder", "param": param, "x": x, "y": y, "size": size})


def key(param, x, cap_y, label, opts=None, action=None, link=False):
    """A square push key: its cap centred on (x, cap_y), lamps above, label below."""
    text(label.upper(), x, cap_y + KEY_H / 2 + 4 + 6, 10, "label", 0.12)
    lamps = []
    if opts:
        n = len(opts)
        gap = 6.0
        widths = [max(7.0, text_width(o.upper(), 8, "label", 0.08)) for o in opts]
        total = sum(widths) + gap * (n - 1)
        xx = x - total / 2
        for o, w in zip(opts, widths):
            cx = xx + w / 2
            text(o.upper(), cx, cap_y - KEY_H / 2 - 4 - 7 - 3 - 5, 8, "label", 0.08)
            lamps.append((cx, cap_y - KEY_H / 2 - 4 - 3.5))
            xx += w + gap
    else:
        lamps.append((x, cap_y - KEY_H / 2 - 4 - 3.5))
    ids = []
    for i, (lx, ly) in enumerate(lamps):
        lid = f"{param or action}_{i}"
        led(lid, lx, ly)
        ids.append(lid)
    controls.append({"type": "key", "param": param, "action": action, "x": x, "y": cap_y, "lamps": ids,
                     "n": len(opts) if opts else 0, "link": link})


def fader(param, x, top, label):
    """A fader: its slot from top + 8 down 242 points; the label under it."""
    slot0, slot1 = top + 8, top + 8 + 242
    travel = slot1 - slot0 - FADER_CAP[1]
    for i in range(11):
        yy = slot0 + FADER_CAP[1] / 2 + travel * i / 10
        major = i % 5 == 0
        line(x - 10 if major else x - 7, yy, x - 3, yy, 1.0)
        line(x + 3, yy, x + 10 if major else x + 7, yy, 1.0)
    text("10", x - 18, slot0 - 1, 9, "medium")
    text("0", x - 18, slot1 + 1, 9, "medium")
    text(label.upper(), x, slot1 + 8 + 7 + 3, 11, "label", 0.14)
    controls.append({"type": "fader", "param": param, "x": x, "y0": slot0 + FADER_CAP[1] / 2, "y1": slot1 - FADER_CAP[1] / 2,
                     "slot0": slot0, "slot1": slot1})


def display(id_, x0, y0, x1, y1, kind="small"):
    displays.append({"id": id_, "x0": x0, "y0": y0, "x1": x1, "y1": y1, "kind": kind})


# Text widths, for laying out the option lamps (filled in by textures.py's font metrics if available).
_FONT_CACHE = {}


def text_width(s, size, font, track):
    try:
        from PIL import ImageFont
        import os
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fonts", FONTS[font])
        k = (font, size)
        if k not in _FONT_CACHE:
            _FONT_CACHE[k] = ImageFont.truetype(path, size * 8)
        f = _FONT_CACHE[k]
        w = sum(f.getlength(c) for c in s) / 8
        return w + track * size * max(0, len(s) - 1)
    except Exception:
        return len(s) * size * 0.6


FONTS = {"label": "Barlow-SemiBold.ttf", "medium": "Barlow-Medium.ttf", "num": "Barlow-SemiBold.ttf",
         "title": "Jost.ttf", "display": "BarlowCondensed-SemiBold.ttf", "marker": "PermanentMarker-Regular.ttf"}


def section(x0, y0, x1, y1, title, accent=None, led_id=None):
    """A module's outline and its cream title bar (the title knocked out of the bar)."""
    sections.append({"x0": x0, "y0": y0, "x1": x1, "y1": y1, "title": title, "accent": accent})
    top = y0 + (3.0 if accent else 1.5)
    rect(x0 + 1.5, top, x1 - 1.5, top + 24, "bar")
    text(title.upper(), (x0 + x1) / 2, top + 12, 12, "label", 0.30, ink="knock")
    if led_id:
        led(led_id, x1 - 1.5 - 9 - 4, top + 8 + 4, 4.0)
    return top + 24


# ---------------------------------------------------------------------------
# Header
HEAD_Y0, HEAD_Y1 = CY0, CY0 + 74
hy = (HEAD_Y0 + HEAD_Y1) / 2
text("RUMPUS ROOM RECORDS", CX0 + 6, hy - 10, 18, "title", 0.26, anchor="lm")
text("TYPE NM 6 · POLYPHONIC MODULAR VOICE", CX0 + 6, hy + 10, 9, "label", 0.30, anchor="lm")
line(CX0 + 6, hy + 17.5, CX0 + 6 + 290, hy + 17.5, 1.0)

ROUTE_X0 = 400
line(ROUTE_X0, hy - 30, ROUTE_X0, hy + 30, 1.0)
knob("route", ROUTE_X0 + 16 + 31.5, hy + 1, "xs", "", lo="1", hi="6", steps=6)
RL_X = ROUTE_X0 + 16 + 63 + 12
text("ROUTE", RL_X, hy - 27.5, 9, "label", 0.20, anchor="lm")
ROUTE_NAMES = ["subtractive", "lp gate", "struck", "strummed", "cross-mod", "deep"]
col_w = [max(text_width(f"{i + 1} {ROUTE_NAMES[i]}".upper(), 10, "label", 0.06), text_width(f"{i + 4} {ROUTE_NAMES[i + 3]}".upper(), 10, "label", 0.06)) + 12 for i in range(3)]
route_items = []
for i, nm in enumerate(ROUTE_NAMES):
    c, r = i % 3, i // 3
    x = RL_X + sum(col_w[:c]) + 16 * c
    y = hy - 10.5 + r * 19
    led(f"route_{i}", x + 3, y, 3.0)
    text(f"{i + 1} {nm}".upper(), x + 12, y, 10, "label", 0.06, anchor="lm")
ROUTE_X1 = RL_X + sum(col_w) + 32 + 16
line(ROUTE_X1, hy - 30, ROUTE_X1, hy + 30, 1.0)
HINT_POS = (RL_X, hy + 26.5)           # the route's hint, written by the plugin

# Right: colour swatches, the name, power.
PWR_X = CX1 - 8 - 14
led("power", PWR_X, hy - 6, 5.0)
text("POWER", PWR_X, hy + 9, 9, "label", 0.20)
NAME_X1 = PWR_X - 14 - 22
text("NORMALLED", NAME_X1, hy - 6, 38, "title", 0.20, anchor="rm")
text("SIX ROUTES · SIXTEEN VOICES · GENERATIVE", NAME_X1, hy + 18, 9, "label", 0.26, anchor="rm")
SW_X1 = NAME_X1 - text_width("NORMALLED", 38, "title", 0.20) - 22 - 6
for i, c in enumerate(["cream", "orange", "teal", "mustard", "red"][::-1]):
    x1 = SW_X1 - i * 36
    rect(x1 - 30, hy - 4.5, x1, hy + 4.5, "accent_" + c, radius=2)

# ---------------------------------------------------------------------------
# The modules
MOD_Y0 = HEAD_Y1 + 4 + 14 + 4
MOD_Y1 = MOD_Y0 + 359
MODULES = ["source", "cross", "resonator", "filter", "amp", "texture"]
MOD_ACCENT = {"source": "cream", "cross": "red", "resonator": "mustard", "filter": "orange", "amp": "cream", "texture": "teal"}
# The amp needs only its four faders' width; the texture gets the room for its freeze key and four trims.
MOD_W = {"amp": 205.0, "texture": 240.0}
_rest = (CX1 - CX0 - 50 - sum(MOD_W.values())) / 4
for _m in MODULES:
    MOD_W.setdefault(_m, _rest)
MOD_X = {}
_x = CX0
for _m in MODULES:
    MOD_X[_m] = _x
    _x += MOD_W[_m] + 10

RAIL_Y = HEAD_Y1 + 4 + 7
RAIL_NODES = []
for i, m in enumerate(MODULES):
    cx = MOD_X[m] + MOD_W[m] / 2
    RAIL_NODES.append(cx)
    led(f"rail_{m}", cx, RAIL_Y, 4.0)
    prints.append(("circle", cx, RAIL_Y, 6.0, 2.0, "ink"))
# The rail's segments: printed faint; the plugin lights the ones the route uses (lit render: solid).
RAIL_SEGS = []
for i in range(5):
    x0, x1 = RAIL_NODES[i] + 6, RAIL_NODES[i + 1] - 6
    RAIL_SEGS.append((x0, x1))
    prints.append(("rail", x0, RAIL_Y - 1, x1, RAIL_Y + 1))


def module(m, knobs, keys=(), trims=(), title=None):
    x0 = MOD_X[m]
    x1 = x0 + MOD_W[m]
    inner0, inner1 = x0 + 1.5 + 9, x1 - 1.5 - 9
    top = section(x0, MOD_Y0, x1, MOD_Y1, title or m, MOD_ACCENT[m], led_id=f"mod_{m}")
    c0 = top + 8
    if m == "amp":
        display(f"disp_{m}", inner0, c0, inner1, c0 + 36)
    else:
        display(f"disp_{m}", inner0, c0, inner1 - 32 - 8, c0 + 36)
        encoder({"source": "src_model", "cross": "x_model", "resonator": "r_model", "filter": "f_mode", "texture": "t_mode"}[m],
                inner1 - 16, c0 + 18, "e32")
    gy = c0 + 36 + 6
    cw = (inner1 - inner0) / 2
    for k, spec in enumerate(knobs):
        param, label = spec[0], spec[1]
        lo, hi = (spec[2], spec[3]) if len(spec) > 2 else ("0", "10")
        cx = inner0 + cw * (k % 2 + 0.5)
        cy = gy + (k // 2) * 105 + 41
        knob(param, cx, cy, "md", label, lo, hi, steps=spec[4] if len(spec) > 4 else None)
    # the bottom row: keys and trims, spread evenly
    items = [("key",) + tuple(k) for k in keys] + [("trim",) + tuple(t) for t in trims]
    n = len(items)
    if n:
        widths = []
        for it in items:
            if it[0] == "key":
                widths.append(max(38.0, text_width(it[2].upper(), 10, "label", 0.12)))
            else:
                widths.append(max(32.0, text_width(it[2].upper(), 9, "label", 0.10)))
        space = (inner1 - inner0 - sum(widths)) / (n + 1)
        xx = inner0 + space
        bottom = MOD_Y1 - 1.5 - 6
        for it, w in zip(items, widths):
            cx = xx + w / 2
            if it[0] == "key":
                key(it[1], cx, bottom - 12 - 4 - KEY_H / 2, it[2], it[3] if len(it) > 3 else None)
            else:
                trim(it[1], cx, bottom - 11 - 3 - TRIM_R, it[2])
            xx += w + space


module("source", [("src_harmonics", "harmonics"), ("src_timbre", "timbre"), ("src_morph", "morph"), ("src_octave", "octave", "-2", "+2", 5)],
       keys=[("src_aux", "aux out")], trims=[("src_decay", "decay"), ("src_colour", "colour")])
module("cross", [("x_amount", "amount"), ("x_timbre", "timbre"), ("x_carrier", "carrier", "-12", "+12", 25), ("x_level", "level")],
       keys=[("x_intosc", "int osc"), ("x_wave", "wave", ["sin", "tri", "saw"])])
module("resonator", [("r_structure", "structure"), ("r_brightness", "brightness"), ("r_damping", "damping"), ("r_position", "position")],
       trims=[("r_tune", "tune"), ("r_spread", "spread"), ("r_excite", "excite")])
module("filter", [("f_cutoff", "cutoff"), ("f_resonance", "resonance"), ("f_env", "env", "-", "+"), ("f_drive", "drive")],
       keys=[("f_keytrack", "key track")], trims=[("f_velocity", "vel"), ("f_highpass", "hp")])
module("texture", [("t_position", "position"), ("t_size", "size"), ("t_density", "density"), ("t_texture", "texture")],
       keys=[("t_freeze", "freeze")], trims=[("t_blend", "blend"), ("t_spread", "spread"), ("t_feedback", "fdbk"), ("t_reverb", "verb")])
module("amp", [])
AMP_X0 = MOD_X["amp"] + (MOD_W["amp"] - 184) / 2
_amp_top = MOD_Y0 + 3 + 24 + 8 + 36 + 6 + 1
for i, (p, lab) in enumerate([("a_rise", "rise"), ("a_fall", "fall"), ("a_shape", "shape"), ("a_velocity", "vel")]):
    fader(p, AMP_X0 + 23 + 46 * i + 3, _amp_top, lab)

# ---------------------------------------------------------------------------
# The bottom row
BOT_Y0 = MOD_Y1 + 4
BOT_Y1 = CY1
widths = [300, 296, 236, 232]
xs = [CX0]
for w in widths:
    xs.append(xs[-1] + w + 10)
BOX = {"patch": (xs[0], xs[0] + 300), "generate": (xs[1], xs[1] + 296), "motion": (xs[2], xs[2] + 236),
       "macros": (xs[3], xs[3] + 232), "voice": (xs[4], CX1)}


def rows(y0, y1, heights):
    """Rows spread with equal space between them (flex: space-between)."""
    gap = (y1 - y0 - sum(heights)) / (len(heights) - 1)
    out, y = [], y0
    for h in heights:
        out.append((y, y + h))
        y += h + gap
    return out


# PATCH
x0, x1 = BOX["patch"]
top = section(x0, BOT_Y0, x1, BOT_Y1, "patch")
i0, i1 = x0 + 1.5 + 10, x1 - 1.5 - 10
r1, r2, r3 = rows(top + 8, BOT_Y1 - 1.5 - 8, [84, 51, 51])
display("disp_patch", i0, r1[0], i1 - 50 - 10, r1[1], "patch")
encoder(None, i1 - 25, r1[0] + 8 + 25, "e50", "patch", label_dy=25 + 4 + 7)
controls[-1]["action"] = "patch"
TAPE = {"x": x1 - 6 - 56, "y": BOT_Y0 + 3 + 24 + 1, "text": "try: frozen breath", "w": 112, "rot": 3.0}
for (lab, act, xx) in (("browse", "browse", 0), ("save", "save", 1), ("compare", "compare", 2), ("init", "init", 3)):
    cx = i0 + 20 + (i1 - i0 - 40) * xx / 3
    key(None, cx, r2[1] - 12 - 4 - KEY_H / 2, lab, action=act, link=(act == "browse"))
for (lab, act, xx) in (("random", "random", 0), ("undo", "undo", 1), ("redo", "redo", 2)):
    cx = i0 + 20 + (i1 - i0 - 40) * xx / 2
    key(None, cx, r3[1] - 12 - 4 - KEY_H / 2, lab, action=act)

# GENERATE
x0, x1 = BOX["generate"]
top = section(x0, BOT_Y0, x1, BOT_Y1, "generate", led_id="gen_clock")
i0, i1 = x0 + 1.5 + 10, x1 - 1.5 - 10
r1, r2, r3 = rows(top + 8, BOT_Y1 - 1.5 - 8, [54, 82, 64])
key("g_run", i0 + 20, r1[1] - 12 - 4 - KEY_H / 2, "run")
key("g_hold", i0 + 20 + 36 + 12 + 4, r1[1] - 12 - 4 - KEY_H / 2, "hold")
display("disp_notes", i0 + 40 + 12 + 40 + 12, r1[0], i1, r1[1], "notes")
for k, (p, lab, lo, hi) in enumerate([("g_rate", "rate", "slow", "fast"), ("g_spread", "spread", "0", "10"), ("g_bias", "bias", "low", "high"), ("g_repeat", "repeat", "new", "loop")]):
    cx = i0 + 31.5 + (i1 - i0 - 63) * k / 3
    knob(p, cx, r2[0] + 31.5, "xs", lab, lo, hi)
display("disp_scale", i0, r3[1] - 49, i0 + 100, r3[1] - 49 + 32)
encoder("g_scale", i0 + 100 + 8 + 16, r3[1] - 49 + 16, "e32")
text("SCALE", i0 + 70, r3[1] - 7, 11, "label", 0.14)
key("g_steps", i1 - 64 - 22 - 20, r3[1] - 12 - 4 - KEY_H / 2, "steps", ["8", "16"])
key("g_gate", i1 - 32, r3[1] - 12 - 4 - KEY_H / 2, "gate", ["short", "long", "tie"])

# MOTION
x0, x1 = BOX["motion"]
top = section(x0, BOT_Y0, x1, BOT_Y1, "motion", led_id="motion_lfo")
i0, i1 = x0 + 1.5 + 10, x1 - 1.5 - 10
r1, r2, r3 = rows(top + 8, BOT_Y1 - 1.5 - 8, [51, 82, 61])
display("disp_target", i0, r1[1] - 12 - 32, i1 - 36 - 8 - 32 - 8, r1[1] - 12)
encoder("m_target", i1 - 36 - 8 - 16, r1[1] - 12 - 16, "e32")
key("m_sync", i1 - 18, r1[1] - 12 - 4 - KEY_H / 2, "sync")
for k, (p, lab, lo, hi) in enumerate([("m_rate", "rate", "slow", "fast"), ("m_shape", "shape", "0", "10"), ("m_depth", "depth", "0", "10")]):
    cx = i0 + 31.5 + (i1 - i0 - 63) * k / 2
    knob(p, cx, r2[0] + 31.5, "xs", lab, lo, hi)
text("WIRED IN", (i0 + i1) / 2, r3[0] + 5, 9, "label", 0.20)
_bw = text_width("WIRED IN", 9, "label", 0.2) + 32
line((i0 + i1) / 2 - _bw / 2, r3[0] + 13, (i0 + i1) / 2 + _bw / 2, r3[0] + 13, 1.0)
for k, (p, lab) in enumerate([("w_velocity", "vel"), ("w_wheel", "wheel"), ("w_pressure", "press"), ("w_drift", "drift")]):
    cx = i0 + 22 + (i1 - i0 - 44) * k / 3
    trim(p, cx, r3[1] - 11 - 3 - TRIM_R, lab)

# MACROS
x0, x1 = BOX["macros"]
top = section(x0, BOT_Y0, x1, BOT_Y1, "macros")
i0, i1 = x0 + 1.5 + 10, x1 - 1.5 - 10
gap = (BOT_Y1 - 1.5 - 8 - (top + 8) - 2 * 113) / 3
for k, (p, lab, sub) in enumerate([("k_bloom", "bloom", "size blend fall"), ("k_space", "space", "texture damping"),
                                    ("k_grit", "grit", "drive fold"), ("k_drift", "drift", "random spread")]):
    cx = i0 + (i1 - i0) / 4 * (2 * (k % 2) + 1)
    cy = top + 8 + gap + (k // 2) * (113 + gap) + 41
    knob(p, cx, cy, "md", lab, sub=sub)

# VOICE · OUT
x0, x1 = BOX["voice"]
top = section(x0, BOT_Y0, x1, BOT_Y1, "voice · out")
i0, i1 = x0 + 1.5 + 10, x1 - 1.5 - 10
r1, r2, r3 = rows(top + 8, BOT_Y1 - 1.5 - 8, [64, 82, 82])
for k, (p, lab, opts) in enumerate([("v_voices", "voices", ["4", "8", "16"]), ("v_mode", "mode", ["poly", "mono", "uni"]), ("v_bend", "bend", ["2", "12"])]):
    cx = i0 + 36 + (i1 - i0 - 72) * k / 2
    key(p, cx, r1[1] - 12 - 4 - KEY_H / 2, lab, opts)
for k, (p, lab, lo, hi) in enumerate([("v_glide", "glide", "0", "10"), ("v_detune", "detune", "0", "10"), ("v_tune", "tune", "-", "+")]):
    cx = i0 + 31.5 + (i1 - i0 - 63) * k / 2
    knob(p, cx, r2[0] + 31.5, "xs", lab, lo, hi)
knob("v_volume", i0 + 31.5, r3[0] + 31.5, "xs", "volume")
METER = {"x0": i0 + 63 + 12, "x1": i1, "y0": r3[0] + 31.5 - 13, "seg": 14}
_mw = (METER["x1"] - METER["x0"] - 2 * 13) / 14
for ch in range(2):
    for s in range(14):
        sx = METER["x0"] + s * (_mw + 2)
        sy = METER["y0"] + ch * 11
        leds.append({"id": f"meter_{ch}_{s}", "x": sx + _mw / 2, "y": sy + 3.5, "w": _mw, "h": 7, "shape": "bar",
                     "colour": "yellow" if s >= 12 else "green"})
for s, frac in (("-24", 0.0), ("-12", 0.333), ("-6", 0.667), ("0", 1.0)):
    text(s, METER["x0"] + 5 + (METER["x1"] - METER["x0"] - 10) * frac, METER["y0"] + 29, 8, "label", 0.04)

# Screws: the panel's corners and the middle of its top and bottom edges.
for (sx, sy, a) in ((PX0 + 10, 8, 20), (PX1 - 10, 8, -35), (PX0 + 10, H - 8, 65), (PX1 - 10, H - 8, 10), (W / 2, 8, 80), (W / 2, H - 8, -15)):
    screws.append((sx, sy, a))

# The scales the plugin needs to know: a knob with steps snaps to them.
PARAM_OF = {c["param"]: c for c in controls if c.get("param")}

if __name__ == "__main__":
    import collections
    print(len(controls), "controls,", len(leds), "lamps,", len(displays), "displays,", len(prints), "print items")
    print(collections.Counter(c["type"] for c in controls))
