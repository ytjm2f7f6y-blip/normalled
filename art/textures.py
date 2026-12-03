"""Normalled: the panel's print and wear, as greyscale masks for the renderer.

    python3 textures.py [--px 4] [--preview]

Writes build/print_<ink>.png (one per ink: the legends, the title bars, the outlines, the accents,
the rail), build/wear.png, build/grime.png and build/chips.png, all covering the whole 1440 x 760
window at --px pixels per point. With --preview, also a flat 2D picture of the panel
(build/preview.png) for checking the layout before rendering.
"""
import math
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import importlib

L = importlib.import_module(os.environ.get("NM_LAYOUT", "layout"))     # layout: the panel; layout_lib: the library

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE, os.environ.get("NM_BUILD", "build"))


def _arg(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


PX = float(_arg("--px", 4))
SW, SH = int(L.W * PX), int(L.H * PX)

_fonts = {}


def font(kind, size):
    k = (kind, size)
    if k not in _fonts:
        f = ImageFont.truetype(os.path.join(HERE, "fonts", L.FONTS[kind]), max(1, int(round(size * PX))))
        if kind == "title":
            f.set_variation_by_name("Medium")
        _fonts[k] = f
    return _fonts[k]


def draw_text(d, s, x, y, size, kind, track, anchor):
    """Text with tracking (letter spacing in em), anchored l/m/r horizontally and m vertically."""
    f = font(kind, size)
    tr = track * size * PX
    widths = [f.getlength(c) for c in s]
    total = sum(widths) + tr * max(0, len(s) - 1)
    X = x * PX
    if anchor[0] == "m":
        X -= total / 2
    elif anchor[0] == "r":
        X -= total
    Y = y * PX
    for c, w in zip(s, widths):
        d.text((X, Y), c, font=f, fill=255, anchor="lm")
        X += w + tr


def P(v):
    return v * PX


def new():
    return Image.new("L", (SW, SH), 0)


def print_masks():
    m = {k: new() for k in ("ink", "bar", "knock", "outline", "faint", "rail_lit",
                            "accent_cream", "accent_orange", "accent_teal", "accent_mustard", "accent_red")}
    D = {k: ImageDraw.Draw(v) for k, v in m.items()}
    for it in L.prints:
        kind = it[0]
        if kind == "text":
            _, s, x, y, size, fk, track, anchor, ink, rot = it
            draw_text(D[ink], s, x, y, size, fk, track, anchor)
        elif kind == "rect":
            _, x0, y0, x1, y1, ink, radius, outline = it
            D[ink].rounded_rectangle([P(x0), P(y0), P(x1), P(y1)], radius=P(radius), fill=255)
        elif kind == "line":
            _, x0, y0, x1, y1, w, ink = it
            D[ink].line([P(x0), P(y0), P(x1), P(y1)], fill=255, width=max(1, int(round(P(w)))))
            for (xx, yy) in ((x0, y0), (x1, y1)):           # round ends
                r = P(w) / 2
                D[ink].ellipse([P(xx) - r, P(yy) - r, P(xx) + r, P(yy) + r], fill=255)
        elif kind == "circle":
            _, x, y, r, w, ink = it
            D[ink].ellipse([P(x - r), P(y - r), P(x + r), P(y + r)], outline=255, width=int(round(P(w))))
        elif kind == "rail":
            _, x0, y0, x1, y1 = it
            D["faint"].rectangle([P(x0), P(y0), P(x1), P(y1)], fill=255)
            D["rail_lit"].rectangle([P(x0), P(y0), P(x1), P(y1)], fill=255)
    # Section outlines (half-strength ink) and the accent stripes across their tops.
    stripes = []
    for s in L.sections:
        box = [P(s["x0"]), P(s["y0"]), P(s["x1"]), P(s["y1"])]
        D["outline"].rounded_rectangle(box, radius=P(5), outline=255, width=int(round(P(1.5))))
        if s["accent"]:
            band = new()
            ImageDraw.Draw(band).rounded_rectangle(box, radius=P(5), fill=255)
            clip = new()
            ImageDraw.Draw(clip).rectangle([box[0], box[1], box[2], box[1] + P(3)], fill=255)
            stripes.append((s["accent"], ImageChops.multiply(band, clip)))
    for acc, a in stripes:
        m["accent_" + acc] = ImageChops.lighter(m["accent_" + acc], a)
        m["outline"] = ImageChops.subtract(m["outline"], a)        # the stripe covers the outline under it
    # The titles are knocked out of the bars.
    m["bar"] = ImageChops.subtract(m["bar"], m["knock"])
    del m["knock"]
    # Light anti-aliasing: the masks are drawn hard at 4 px per point.
    return {k: v.filter(ImageFilter.GaussianBlur(PX * 0.12)) for k, v in m.items()}


def tape_alpha():
    """The masking tape on the patch box, with its handwriting."""
    t = L.TAPE
    w, h = t["w"], 22
    im = Image.new("L", (int(P(w)), int(P(h))), 0)
    d = ImageDraw.Draw(im)
    pts = [(0.02, 0.08), (0.0, 0.4), (0.03, 0.72), (0.01, 1.0), (0.98, 0.94), (1.0, 0.62), (0.97, 0.3), (0.99, 0.0)]
    d.polygon([(P(w) * a, P(h) * b) for a, b in pts], fill=255)
    ink = Image.new("L", im.size, 0)
    f = font("marker", 11)
    ImageDraw.Draw(ink).text((P(w) / 2, P(h) / 2 + P(0.5)), t["text"], font=f, fill=255, anchor="mm")
    return im, ink


# ---------------------------------------------------------------------------
# Wear
def noise_field(w, h, cell, seed, octaves=4):
    """Smooth value noise in 0..255, built from upscaled random grids."""
    import numpy as np
    rng = np.random.default_rng(seed)
    acc = np.zeros((h, w), np.float32)
    amp = 1.0
    for _ in range(octaves):
        cw, ch = max(2, int(w / cell) + 2), max(2, int(h / cell) + 2)
        small = Image.fromarray((rng.random((ch, cw)) * 255).astype(np.uint8), "L")
        acc += amp * np.asarray(small.resize((w, h), Image.BICUBIC), np.float32)
        amp *= 0.5
        cell = max(2, cell / 2)
    acc -= acc.min()
    acc /= max(1e-6, acc.max())
    return Image.fromarray((acc * 255).astype(np.uint8), "L")


def wear_masks():
    """grime: dirt in the low spots and along the edges. wear: paint polished thin where hands go
    (round the knobs, along the front edge) and scratches. chips: paint gone at the edges."""
    sw, sh = SW // 4, SH // 4          # quarter resolution, scaled up: wear is soft
    rnd = random.Random(7)
    # Grime: low-frequency blotches, more toward the panel's edges and corners, and in the cheeks' shadow.
    g = noise_field(sw, sh, 90, 11, 5)
    edge = Image.new("L", (sw, sh), 0)
    ed = ImageDraw.Draw(edge)
    for i in range(30):
        t = i / 30
        ed.rectangle([t * 22 * PX / 4 * 4, t * 18 * PX / 4 * 4, sw - t * 22 * PX, sh - t * 18 * PX], outline=int(255 * (1 - t) ** 2), width=int(PX * 2))
    edge = edge.filter(ImageFilter.GaussianBlur(8 * PX / 4))
    grime = ImageChops.multiply(g.point(lambda v: max(0, v - 120) * 2.2), Image.new("L", (sw, sh), 255))
    grime = ImageChops.lighter(grime.point(lambda v: v * 0.7), edge.point(lambda v: v * 0.8))
    # Grime collects round the knobs' skirts and the keys' wells.
    rings = Image.new("L", (sw, sh), 0)
    rd = ImageDraw.Draw(rings)
    s = PX / 4 * 4 / 4
    for c in L.controls:
        x, y = c["x"] * PX / 4, c["y"] * PX / 4 if "y" in c else 0
        if c["type"] == "knob":
            r = (L.KNOB[c["size"]] + 2.5) * PX / 4
            rd.ellipse([x - r, y - r, x + r, y + r], outline=150, width=max(1, int(PX / 2)))
        elif c["type"] == "key":
            rd.rectangle([x - 20 * PX / 4, y - 14 * PX / 4, x + 20 * PX / 4, y + 14 * PX / 4], outline=110, width=max(1, int(PX / 2)))
    rings = rings.filter(ImageFilter.GaussianBlur(1.2 * PX / 4))
    grime = ImageChops.lighter(grime, rings)
    grime = grime.resize((SW, SH), Image.BICUBIC)

    # Wear: polished patches round the much-used knobs, the front edge, and scratches.
    wear = Image.new("L", (sw, sh), 0)
    wd = ImageDraw.Draw(wear)
    busy = {"f_cutoff": 1.0, "f_resonance": 0.6, "src_timbre": 0.8, "src_harmonics": 0.7, "t_blend": 0.6, "v_volume": 0.9,
            "k_bloom": 0.7, "k_space": 0.8, "g_rate": 0.6, "r_brightness": 0.6, "a_fall": 0.7, "m_depth": 0.5}
    for c in L.controls:
        k = busy.get(c.get("param"), 0.0)
        if not k:
            continue
        x, y = c["x"] * PX / 4, c["y"] * PX / 4 if "y" in c else c["y0"] * PX / 4
        r = (L.KNOB.get(c.get("size"), 16) + 14) * PX / 4
        wd.ellipse([x - r, y - r * 0.9, x + r, y + r * 1.1], fill=int(120 * k))
    front = int(SH / 4 - 40 * PX / 4)
    for i in range(40):
        wd.line([0, front + i * PX / 4, sw, front + i * PX / 4], fill=int(70 * (i / 40) ** 2))
    wear = wear.filter(ImageFilter.GaussianBlur(10 * PX / 4))
    wear = ImageChops.multiply(wear, noise_field(sw, sh, 25, 5, 3).point(lambda v: min(255, v * 1.6)))
    wear = wear.resize((SW, SH), Image.BICUBIC)
    sc = Image.new("L", (SW, SH), 0)
    sd = ImageDraw.Draw(sc)
    for _ in range(70):                       # fine scratches, mostly short and shallow
        x, y = rnd.uniform(L.PX0, L.PX1), rnd.uniform(0, L.H)
        a = rnd.uniform(0, math.pi)
        ln = rnd.choice([rnd.uniform(6, 25), rnd.uniform(20, 70)])
        pts = []
        for j in range(8):
            t = j / 7
            pts.append((P(x + math.cos(a) * ln * t + math.sin(t * 3) * 1.5), P(y + math.sin(a) * ln * t)))
        sd.line(pts, fill=rnd.randint(110, 230), width=max(1, int(PX * rnd.uniform(0.18, 0.4))))
    sc = sc.filter(ImageFilter.GaussianBlur(PX * 0.15))
    wear = ImageChops.lighter(wear, sc)

    # Chips: small flakes of paint missing at the edges and round two screws.
    chips = Image.new("L", (SW, SH), 0)
    cd = ImageDraw.Draw(chips)

    def flake(cx, cy, r):
        pts = []
        n = rnd.randint(6, 10)
        for j in range(n):
            a = 2 * math.pi * j / n + rnd.uniform(-0.3, 0.3)
            rr = r * rnd.uniform(0.45, 1.0)
            pts.append((P(cx + math.cos(a) * rr), P(cy + math.sin(a) * rr * 0.7)))
        cd.polygon(pts, fill=255)
    for _ in range(26):
        side = rnd.choice(["t", "b", "l", "r"])
        if side in "tb":
            cx = rnd.uniform(L.PX0 + 20, L.PX1 - 20)
            cy = 1.5 if side == "t" else L.H - 1.5
        else:
            cx = L.PX0 + 1.5 if side == "l" else L.PX1 - 1.5
            cy = rnd.uniform(20, L.H - 20)
        flake(cx, cy, rnd.uniform(2.0, 6.5))
    for (sx, sy, _a) in L.screws[:3]:
        for _ in range(3):
            flake(sx + rnd.uniform(-6, 6), sy + rnd.uniform(-5, 5), rnd.uniform(1.2, 2.6))
    chips = chips.filter(ImageFilter.GaussianBlur(PX * 0.2))
    return {"grime": grime, "wear": wear, "chips": chips}


# ---------------------------------------------------------------------------
def srgb255(c):
    return tuple(int(round(v * 255)) for v in c)


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


INK_COLOURS = {
    "ink": L.INK, "bar": L.BAR, "outline": mix(L.PANEL, L.INK, 0.5), "faint": mix(L.PANEL, L.INK, 0.2),
    "rail_lit": L.INK, **{"accent_" + k: v for k, v in L.ACCENT.items()},
}


def preview(masks, wear):
    """A flat picture of the panel: print, parts as plain shapes. For checking the layout only."""
    im = Image.new("RGB", (SW, SH), srgb255(L.PANEL))
    for k, msk in masks.items():
        if k == "rail_lit":
            continue
        im.paste(Image.new("RGB", im.size, srgb255(INK_COLOURS[k])), (0, 0), msk)
    im.paste(Image.new("RGB", im.size, (20, 16, 10)), (0, 0), wear["grime"].point(lambda v: v * 0.4))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, P(L.PX0), SH], fill=(90, 56, 28))
    d.rectangle([P(L.PX1), 0, SW, SH], fill=(90, 56, 28))
    for c in L.controls:
        t = c["type"]
        if t == "knob":
            r = P(L.KNOB[c["size"]])
            d.ellipse([P(c["x"]) - r, P(c["y"]) - r, P(c["x"]) + r, P(c["y"]) + r], fill=(18, 18, 18))
            rc = r * 0.56
            d.ellipse([P(c["x"]) - rc, P(c["y"]) - rc, P(c["x"]) + rc, P(c["y"]) + rc], fill=(200, 202, 204))
        elif t == "trim":
            r = P(L.TRIM_R)
            d.ellipse([P(c["x"]) - r, P(c["y"]) - r, P(c["x"]) + r, P(c["y"]) + r], fill=(18, 18, 18))
        elif t == "encoder":
            r = P(L.ENC[c["size"]])
            d.ellipse([P(c["x"]) - r, P(c["y"]) - r, P(c["x"]) + r, P(c["y"]) + r], fill=(25, 25, 25))
        elif t == "key":
            d.rounded_rectangle([P(c["x"] - 18), P(c["y"] - 12), P(c["x"] + 18), P(c["y"] + 12)], radius=P(3), fill=(240, 234, 216))
        elif t == "fader":
            d.rounded_rectangle([P(c["x"] - 3), P(c["slot0"]), P(c["x"] + 3), P(c["slot1"])], radius=P(3), fill=(20, 20, 20))
            y = (c["y0"] + c["y1"]) / 2
            d.rounded_rectangle([P(c["x"] - 14), P(y - 9), P(c["x"] + 14), P(y + 9)], radius=P(3), fill=(230, 226, 214))
    for disp in L.displays:
        d.rounded_rectangle([P(disp["x0"]), P(disp["y0"]), P(disp["x1"]), P(disp["y1"])], radius=P(5), fill=(30, 36, 32))
    for l in L.leds:
        col = (240, 65, 44) if l.get("colour", "red") == "red" else ((127, 191, 90) if l["colour"] == "green" else (245, 204, 69))
        if l.get("shape") == "bar":
            d.rectangle([P(l["x"] - l["w"] / 2), P(l["y"] - l["h"] / 2), P(l["x"] + l["w"] / 2), P(l["y"] + l["h"] / 2)], fill=col)
        else:
            r = P(l["r"])
            d.ellipse([P(l["x"]) - r, P(l["y"]) - r, P(l["x"]) + r, P(l["y"]) + r], fill=col)
    for (sx, sy, _a) in L.screws:
        d.ellipse([P(sx - 5), P(sy - 5), P(sx + 5), P(sy + 5)], fill=(200, 196, 184))
    return im


if __name__ == "__main__":
    os.makedirs(BUILD, exist_ok=True)
    masks = print_masks()
    for k, v in masks.items():
        v.save(os.path.join(BUILD, f"print_{k}.png"), optimize=True)
    ta, ti = tape_alpha()
    ta.save(os.path.join(BUILD, "tape_alpha.png"))
    ti.save(os.path.join(BUILD, "tape_ink.png"))
    wear = wear_masks()
    for k, v in wear.items():
        v.save(os.path.join(BUILD, f"{k}.png"), optimize=True)
    if "--preview" in sys.argv:
        preview(masks, wear).resize((int(L.W * 1.5), int(L.H * 1.5)), Image.LANCZOS).save(os.path.join(BUILD, "preview.png"))
    print("wrote masks to", BUILD)
