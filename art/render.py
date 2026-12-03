"""Normalled: renders the panel and its parts with Blender (Cycles), for the plugin.

    python3 textures.py --px 4                                  (the print and wear masks first)
    python3 render.py panel --state bare --px 2 --samples 64    build/panel_bare.jpg
    python3 render.py panel --state lit  --px 2 --samples 32    build/panel_lit.jpg (every lamp on)
    python3 render.py strips [names] --samples 48               build/strips/*.png
    python3 render.py sprites --samples 64                      build/sprites/*.png

World units are points (1 unit = 1 pt at 100 %); canvas y runs down, so Blender Y = -y.
The lights are suns and a studio world, so a part lights the same wherever it sits: the knobs,
keys and fader caps are rendered alone, each casting its shadow onto a catcher, and the plugin
draws them over the bare panel.

The scene helpers are forked from Tandem's renderer (itself from Kontur and Sam's Desk).
"""
import math
import os
import sys

import bpy  # noqa: I001  (bpy first: it puts bmesh and mathutils on the path)
import bmesh
from mathutils import Vector
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib  # noqa: E402

L = importlib.import_module(os.environ.get("NM_LAYOUT", "layout"))     # layout: the panel; layout_lib: the library

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE, os.environ.get("NM_BUILD", "build"))


def _arg(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


PX = float(_arg("--px", 2))
SAMPLES = int(_arg("--samples", 48))
STATE = _arg("--state", "bare")
OUT = _arg("--out")
Z = 4.5                     # the panel's top face
SHADOW_MARGIN = 12.0


# ---------------------------------------------------------------------------
# Scene
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _mats.clear()
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = SAMPLES
    sc.cycles.use_adaptive_sampling = True
    sc.cycles.adaptive_threshold = 0.008
    sc.cycles.max_bounces = 8
    sc.cycles.glossy_bounces = 4
    sc.cycles.transmission_bounces = 6
    sc.cycles.use_denoising = True
    try:
        sc.cycles.denoiser = "OPENIMAGEDENOISE"
    except Exception:
        pass
    sc.view_settings.view_transform = "AgX"
    try:
        sc.view_settings.look = "AgX - Base Contrast"
    except Exception:
        pass
    sc.render.image_settings.color_depth = "8"
    sc.cycles.seed = 7
    sc.render.threads_mode = "AUTO"
    return sc


def look_dir(obj, direction):
    obj.rotation_euler = Vector(direction).normalized().to_track_quat("-Z", "Y").to_euler()


def lights():
    key = bpy.data.lights.new("key", "SUN")
    key.energy = 3.0
    key.angle = math.radians(10)
    key.color = (1.0, 0.965, 0.91)
    ko = bpy.data.objects.new("key", key)
    bpy.context.scene.collection.objects.link(ko)
    look_dir(ko, (0.50, -0.60, -1.25))
    fill = bpy.data.lights.new("fill", "SUN")
    fill.energy = 0.45
    fill.angle = math.radians(28)
    fill.color = (0.90, 0.95, 1.0)
    fo = bpy.data.objects.new("fill", fill)
    bpy.context.scene.collection.objects.link(fo)
    look_dir(fo, (-0.9, 0.25, -1.0))
    # A studio world: a dim room with a big softbox up and to the left, for the reflections.
    w = bpy.data.worlds.new("studio")
    bpy.context.scene.world = w
    w.use_nodes = True
    nt = w.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    dot = nt.nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    dot.inputs[1].default_value = Vector((-0.45, 0.55, 1.0)).normalized()
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.86
    mr.inputs["From Max"].default_value = 0.97
    mr.inputs["To Min"].default_value = 0.0
    mr.inputs["To Max"].default_value = 3.0
    up = nt.nodes.new("ShaderNodeSeparateXYZ")
    amb = nt.nodes.new("ShaderNodeMapRange")
    amb.inputs["From Min"].default_value = -1.0
    amb.inputs["From Max"].default_value = 1.0
    amb.inputs["To Min"].default_value = 0.03
    amb.inputs["To Max"].default_value = 0.30
    add = nt.nodes.new("ShaderNodeMath")
    add.operation = "ADD"
    nt.links.new(tc.outputs["Generated"], dot.inputs[0])
    nt.links.new(dot.outputs["Value"], mr.inputs["Value"])
    nt.links.new(tc.outputs["Generated"], up.inputs[0])
    nt.links.new(up.outputs["Z"], amb.inputs["Value"])
    nt.links.new(mr.outputs["Result"], add.inputs[0])
    nt.links.new(amb.outputs["Result"], add.inputs[1])
    bg.inputs["Color"].default_value = (1.0, 0.96, 0.9, 1)
    nt.links.new(add.outputs["Value"], bg.inputs["Strength"])
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])


def camera(cx, cy, width, height, px_per_pt):
    cam = bpy.data.cameras.new("cam")
    cam.type = "ORTHO"
    cam.ortho_scale = max(width, height)
    cam.clip_start = 1
    cam.clip_end = 3000
    co = bpy.data.objects.new("cam", cam)
    bpy.context.scene.collection.objects.link(co)
    co.location = (cx, -cy, 1500)
    sc = bpy.context.scene
    sc.camera = co
    sc.render.resolution_x = int(round(width * px_per_pt))
    sc.render.resolution_y = int(round(height * px_per_pt))
    sc.render.resolution_percentage = 100
    return co


# ---------------------------------------------------------------------------
# Materials
def new_mat(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return m, nt, bsdf


def srgb(c):
    def f(v):
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return (f(c[0]), f(c[1]), f(c[2]), 1.0)


def img(path, noncolor=True):
    im = bpy.data.images.load(path, check_existing=True)
    if noncolor:
        im.colorspace_settings.name = "Non-Color"
    return im


def canvas_uv(nt):
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0 / L.W, 1.0 / L.H, 1.0)
    mp.inputs["Location"].default_value = (0.0, 1.0, 0.0)
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    return mp.outputs["Vector"]


def tex(nt, image, vec, interp="Cubic"):
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = image
    t.interpolation = interp
    t.extension = "CLIP"
    nt.links.new(vec, t.inputs["Vector"])
    return t


def M(nt, op, a, b=None, clamp=False):
    n = nt.nodes.new("ShaderNodeMath")
    n.operation = op
    n.use_clamp = clamp
    for i, v in enumerate((a, b)):
        if v is None:
            continue
        if isinstance(v, (int, float)):
            n.inputs[i].default_value = v
        else:
            nt.links.new(v, n.inputs[i])
    return n.outputs[0]


def mix_rgb(nt, fac, a, b, blend="MIX"):
    n = nt.nodes.new("ShaderNodeMix")
    n.data_type = "RGBA"
    n.blend_type = blend
    if isinstance(fac, (int, float)):
        n.inputs[0].default_value = fac
    else:
        nt.links.new(fac, n.inputs[0])
    for idx, v in ((6, a), (7, b)):
        if isinstance(v, tuple):
            n.inputs[idx].default_value = v
        else:
            nt.links.new(v, n.inputs[idx])
    return n.outputs[2]


def noise(nt, vec, scale, detail=2.0, rough=0.5):
    n = nt.nodes.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = scale
    n.inputs["Detail"].default_value = detail
    n.inputs["Roughness"].default_value = rough
    nt.links.new(vec, n.inputs["Vector"])
    return n.outputs["Fac"]


def simple(name, color, metal=0.0, rough=0.4, **extra):
    m, nt, bsdf = new_mat(name)
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Roughness"].default_value = rough
    for k, v in extra.items():
        bsdf.inputs[k].default_value = v
    return m


def plastic(name, c, rough=0.32, sss=0.08, coat=0.25):
    m = simple(name, srgb(c), rough=rough)
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Coat Weight"].default_value = coat
    bsdf.inputs["Coat Roughness"].default_value = 0.15
    bsdf.inputs["Subsurface Weight"].default_value = sss
    bsdf.inputs["Subsurface Radius"].default_value = (1.0, 0.8, 0.6)
    return m


def knurled_black():
    """Black plastic for the knob skirts: satin, with faint mould marks and wear on the ridges."""
    m, nt, bsdf = new_mat("knob_black")
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    n1 = noise(nt, geo.outputs["Position"], 3.0, 6.0, 0.6)
    bsdf.inputs["Base Color"].default_value = (0.010, 0.010, 0.011, 1)
    nt.links.new(M(nt, "ADD", M(nt, "MULTIPLY", n1, 0.16), 0.30), bsdf.inputs["Roughness"])
    bsdf.inputs["Coat Weight"].default_value = 0.15
    bsdf.inputs["Coat Roughness"].default_value = 0.3
    return m


def spun_alu(name="alu", tint=(0.80, 0.80, 0.79), rough=0.24):
    """Spun aluminium: concentric brushing (radial anisotropy) and fine rings."""
    m, nt, bsdf = new_mat(name)
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    obj = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(obj.outputs["Object"], sep.inputs[0])
    rr = M(nt, "SQRT", M(nt, "ADD", M(nt, "MULTIPLY", sep.outputs["X"], sep.outputs["X"]), M(nt, "MULTIPLY", sep.outputs["Y"], sep.outputs["Y"])))
    rings = M(nt, "SINE", M(nt, "MULTIPLY", rr, 9.0))
    bsdf.inputs["Base Color"].default_value = srgb(tint)
    bsdf.inputs["Metallic"].default_value = 1.0
    nt.links.new(M(nt, "ADD", M(nt, "MULTIPLY", rings, 0.04), rough), bsdf.inputs["Roughness"])
    bsdf.inputs["Anisotropic"].default_value = 0.85
    tg = nt.nodes.new("ShaderNodeTangent")
    tg.direction_type = "RADIAL"
    tg.axis = "Z"
    nt.links.new(tg.outputs["Tangent"], bsdf.inputs["Tangent"])
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = 0.08
    bp.inputs["Distance"].default_value = 0.05
    nt.links.new(rings, bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], bsdf.inputs["Normal"])
    _ = geo
    return m


def walnut():
    m, nt, bsdf = new_mat("walnut")
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (0.7, 0.022, 0.7)
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    grain = nt.nodes.new("ShaderNodeTexWave")
    grain.wave_type = "BANDS"
    grain.inputs["Scale"].default_value = 2.4
    grain.inputs["Distortion"].default_value = 7.0
    grain.inputs["Detail"].default_value = 4.0
    nt.links.new(mp.outputs["Vector"], grain.inputs["Vector"])
    pores = nt.nodes.new("ShaderNodeTexNoise")
    pores.inputs["Scale"].default_value = 3.0
    pores.inputs["Detail"].default_value = 10
    nt.links.new(mp.outputs["Vector"], pores.inputs["Vector"])
    col = mix_rgb(nt, grain.outputs["Fac"], srgb((0.16, 0.085, 0.04)), srgb((0.40, 0.24, 0.12)))
    col = mix_rgb(nt, M(nt, "MULTIPLY", pores.outputs["Fac"], 0.35), col, srgb((0.07, 0.035, 0.015)))
    nt.links.new(col, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.45
    bsdf.inputs["Coat Weight"].default_value = 0.3
    bsdf.inputs["Coat Roughness"].default_value = 0.3
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = 0.1
    nt.links.new(pores.outputs["Fac"], bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], bsdf.inputs["Normal"])
    return m


INKS = ["outline", "faint", "bar", "ink", "accent_cream", "accent_orange", "accent_teal", "accent_mustard", "accent_red"]


def ink_colour(k):
    mix = lambda a, b, t: tuple(a[i] + (b[i] - a[i]) * t for i in range(3))  # noqa: E731
    if k == "outline":
        return mix(L.PANEL, L.INK, 0.5)
    if k == "faint":
        return mix(L.PANEL, L.INK, 0.2)
    if k in ("ink", "rail_lit"):
        return L.INK
    if k == "bar":
        return L.BAR
    return L.ACCENT[k[7:]]


def powder_panel(lit):
    """Petrol powder coat: orange peel and mottling; the print laid on it, a little glossier and
    raised; worn thin where hands go, grimy in the corners, chipped at the edges."""
    m, nt, bsdf = new_mat("panel")
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    pos = geo.outputs["Position"]
    uv = canvas_uv(nt)
    base = tuple(v * 0.88 for v in srgb(L.PANEL)[:3]) + (1.0,)
    p1 = noise(nt, pos, 0.34, 1.0, 0.4)
    p2 = noise(nt, pos, 1.25, 0.0, 0.5)
    mott = noise(nt, pos, 0.006, 2.0, 0.5)
    speck = noise(nt, pos, 4.2, 0.0)
    col = mix_rgb(nt, mott, (base[0] * 0.95, base[1] * 0.96, base[2] * 0.97, 1), (base[0] * 1.05, base[1] * 1.04, base[2] * 1.03, 1))
    sp = M(nt, "MULTIPLY", M(nt, "SUBTRACT", speck, 0.79), 25.0, clamp=True)
    col = mix_rgb(nt, M(nt, "MULTIPLY", sp, 0.3), col, (base[0] * 0.55, base[1] * 0.58, base[2] * 0.6, 1))
    rough = M(nt, "ADD", M(nt, "MULTIPLY", p1, 0.10), 0.48)
    height = M(nt, "ADD", p1, M(nt, "MULTIPLY", p2, 0.08))
    wear = tex(nt, img(os.path.join(BUILD, "wear.png")), uv).outputs["Color"]
    grime = tex(nt, img(os.path.join(BUILD, "grime.png")), uv).outputs["Color"]
    chips = tex(nt, img(os.path.join(BUILD, "chips.png")), uv).outputs["Color"]
    # Polished thin: lighter, a touch greyer, and shinier.
    col = mix_rgb(nt, M(nt, "MULTIPLY", wear, 0.5), col, (base[0] * 1.55, base[1] * 1.45, base[2] * 1.4, 1))
    rough = M(nt, "SUBTRACT", rough, M(nt, "MULTIPLY", wear, 0.12))
    inks = list(INKS) + (["rail_lit"] if lit else [])
    ink_h = None
    for k in inks:
        t = tex(nt, img(os.path.join(BUILD, f"print_{k}.png")), uv)
        msk = t.outputs["Color"]
        edge = M(nt, "MULTIPLY", M(nt, "SUBTRACT", noise(nt, pos, 2.6, 2.0, 0.6), 0.5), 0.3)
        f = M(nt, "ADD", M(nt, "MULTIPLY", M(nt, "ADD", M(nt, "SUBTRACT", msk, 0.5), edge), 3.0), 0.5, clamp=True)
        cov = M(nt, "ADD", M(nt, "MULTIPLY", noise(nt, pos, 0.05, 2.0), 0.05), 0.955, clamp=True)
        pin = M(nt, "SUBTRACT", 1.0, M(nt, "MULTIPLY", M(nt, "MULTIPLY", M(nt, "SUBTRACT", noise(nt, pos, 2.2, 0.0), 0.83), 25.0, clamp=True), 0.5))
        # worn ink: the print rubs away where the paint is worn
        worn = M(nt, "SUBTRACT", 1.0, M(nt, "MULTIPLY", wear, 0.75))
        fac = M(nt, "MULTIPLY", M(nt, "MULTIPLY", M(nt, "MULTIPLY", f, cov), pin), worn, clamp=True)
        c = ink_colour(k)
        col = mix_rgb(nt, fac, col, srgb(c))
        rough = M(nt, "ADD", rough, M(nt, "MULTIPLY", fac, M(nt, "SUBTRACT", 0.34, rough)))
        ink_h = fac if ink_h is None else M(nt, "MAXIMUM", ink_h, fac)
    # Grime over everything, then the chips: paint gone to grey primer and steel.
    col = mix_rgb(nt, M(nt, "MULTIPLY", grime, 0.45), col, (base[0] * 0.42, base[1] * 0.40, base[2] * 0.38, 1))
    rough = M(nt, "ADD", rough, M(nt, "MULTIPLY", grime, 0.15))
    metal = M(nt, "MULTIPLY", chips, 0.9)
    col = mix_rgb(nt, chips, col, srgb((0.55, 0.56, 0.55)))
    rough = mix_rgb(nt, chips, rough, (0.45, 0.45, 0.45, 1))
    height = M(nt, "SUBTRACT", M(nt, "MULTIPLY", height, M(nt, "SUBTRACT", 1.0, M(nt, "MULTIPLY", ink_h, 0.8))), M(nt, "MULTIPLY", chips, 2.0))
    nt.links.new(col, bsdf.inputs["Base Color"])
    nt.links.new(rough, bsdf.inputs["Roughness"])
    nt.links.new(metal, bsdf.inputs["Metallic"])
    bsdf.inputs["Specular IOR Level"].default_value = 0.10      # satin: a dark coat must not grey out
    b1 = nt.nodes.new("ShaderNodeBump")
    b1.inputs["Strength"].default_value = 0.45
    b1.inputs["Distance"].default_value = 0.7
    nt.links.new(height, b1.inputs["Height"])
    b2 = nt.nodes.new("ShaderNodeBump")
    b2.inputs["Strength"].default_value = 0.5
    b2.inputs["Distance"].default_value = 0.05
    nt.links.new(ink_h, b2.inputs["Height"])
    nt.links.new(b1.outputs["Normal"], b2.inputs["Normal"])
    nt.links.new(b2.outputs["Normal"], bsdf.inputs["Normal"])
    return m


# ---------------------------------------------------------------------------
# Geometry
def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def mesh_obj(name, bm, mat=None):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = link(bpy.data.objects.new(name, me))
    if mat:
        o.data.materials.append(mat)
    return o


def box(name, x0, y0, x1, y1, z0, z1, mat, bevel=1.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co.x = (x0 + x1) / 2 + v.co.x * (x1 - x0)
        v.co.y = -(y0 + y1) / 2 + v.co.y * (y1 - y0)
        v.co.z = (z0 + z1) / 2 + v.co.z * (z1 - z0)
    o = mesh_obj(name, bm, mat)
    if bevel > 0:
        b = o.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 4
        b.limit_method = "ANGLE"
    return o


def prism(name, outline, z0, z1, mat, bevel=0.0, taper=1.0, smooth=True):
    bm = bmesh.new()
    vs = [bm.verts.new((x, y, z0)) for x, y in outline]
    f = bm.faces.new(vs)
    ext = bmesh.ops.extrude_face_region(bm, geom=[f])
    for v in [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]:
        v.co.z = z1
        v.co.x *= taper
        v.co.y *= taper
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = mesh_obj(name, bm, mat)
    if smooth:
        for p in o.data.polygons:
            p.use_smooth = True
    if bevel > 0:
        b = o.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 5
        b.limit_method = "ANGLE"
        b.angle_limit = math.radians(40)
        o.modifiers.new("wn", "WEIGHTED_NORMAL")
    return o


def frame_curve(name, outer, inner, extrude, bevel, mat):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.extrude = extrude
    cu.bevel_depth = bevel
    cu.bevel_resolution = 4
    for pts in (outer, inner):
        sp = cu.splines.new("POLY")
        sp.points.add(len(pts) - 1)
        for i, (x, y) in enumerate(pts):
            sp.points[i].co = (x, y, 0, 1)
        sp.use_cyclic_u = True
    o = link(bpy.data.objects.new(name, cu))
    o.data.materials.append(mat)
    return o


def circle_pts(r, n=96, flutes=0, depth=0.0):
    pts = []
    for i in range(n):
        a = 2 * math.pi * i / n
        rr = r
        if flutes:
            rr = r - depth * (0.5 - 0.5 * math.cos(flutes * a)) ** 2
        pts.append((rr * math.cos(a), rr * math.sin(a)))
    return pts


def rounded_rect_pts(w, h, rad, n=8):
    pts = []
    rad = min(rad, w / 2 - 0.01, h / 2 - 0.01)
    for cx_, cy_, a0 in [(w / 2 - rad, h / 2 - rad, 0), (-w / 2 + rad, h / 2 - rad, 90), (-w / 2 + rad, -h / 2 + rad, 180), (w / 2 - rad, -h / 2 + rad, 270)]:
        for i in range(n + 1):
            a = math.radians(a0 + 90 * i / n)
            pts.append((cx_ + rad * math.cos(a), cy_ + rad * math.sin(a)))
    return pts


def bar_pts(x0, x1, w):
    """A thin bar along +y from x0 to x1 (radii), w wide."""
    return [(-w / 2, x0), (w / 2, x0), (w / 2, x1), (-w / 2, x1)]


def place(objs, x, y, z=0.0, rot_deg=0.0):
    for o in objs:
        o.location.x += x
        o.location.y += -y
        o.location.z += z
        if rot_deg:
            o.rotation_euler.z += math.radians(-rot_deg)
    return objs


def parent_to(objs, name="part"):
    root = link(bpy.data.objects.new(name, None))
    for o in objs:
        o.parent = root
    return root


_mats = {}


def mats():
    if not _mats:
        _mats["knob"] = knurled_black()
        _mats["face"] = simple("knob_face", (0.016, 0.016, 0.017, 1), rough=0.22, **{"Coat Weight": 0.5, "Coat Roughness": 0.1})
        _mats["alu"] = spun_alu()
        _mats["cream_paint"] = simple("cream_paint", srgb((0.95, 0.92, 0.84)), rough=0.5)
        _mats["engrave"] = simple("engrave", (0.02, 0.02, 0.02, 1), rough=0.6)
        _mats["nickel"] = simple("nickel", srgb((0.78, 0.76, 0.72)), metal=1.0, rough=0.24)
        _mats["chrome"] = simple("chrome", srgb((0.86, 0.86, 0.86)), metal=1.0, rough=0.10)
        _mats["dark"] = simple("slot", (0.006, 0.006, 0.006, 1), rough=0.8)
        _mats["black_plastic"] = simple("black_plastic", (0.018, 0.018, 0.02, 1), rough=0.38)
        _mats["key"] = plastic("keycap", (0.94, 0.91, 0.82), rough=0.36, sss=0.08)
        _mats["fader"] = plastic("fadercap", (0.93, 0.91, 0.85), rough=0.33, sss=0.05)
        _mats["bezel"] = simple("bezel", srgb((0.20, 0.22, 0.21)), metal=0.3, rough=0.35)
    return _mats


# ---------------------------------------------------------------------------
# Parts, centred on (0, 0) and standing on z = 0, pointing at 12 o'clock.
def moog_knob(r):
    """A knurled black knob with a smooth face, a spun aluminium cap with an engraved line, and a
    cream pointer line painted on the face (the Moog style, as on the mockup)."""
    m = mats()
    k = r / 28.0
    h = 10.0 * k + 2.0
    objs = [prism("skirt_base", circle_pts(r, 160), 0, 1.4 * k + 0.4, m["knob"], bevel=0.5 * k + 0.2),
            prism("knurl", circle_pts(r * 0.985, 480, flutes=60, depth=0.9 * k + 0.2), 1.0 * k, h * 0.72, m["knob"], bevel=0.35, taper=0.965)]
    face_r = r * 0.84
    objs.append(prism("face", circle_pts(face_r, 160), h * 0.70, h, m["face"], bevel=1.2 * k + 0.3, taper=0.985))
    cap_r = r * 0.56
    objs.append(prism("cap_ring", circle_pts(cap_r + 0.6 * k, 128), h - 0.6, h + 0.05, m["black_plastic"], bevel=0.2))
    objs.append(prism("cap", circle_pts(cap_r, 160), h - 0.5, h + 0.35, m["alu"], bevel=0.3 * k + 0.1))
    lw = 2.5 * k + 0.25
    objs.append(prism("pointer", bar_pts(cap_r + 1.4 * k, face_r - 1.6 * k, lw), h - 0.4, h + 0.06, m["cream_paint"], smooth=False))
    objs.append(prism("engrave", bar_pts(2.2 * k, cap_r - 2.0 * k, 1.8 * k + 0.2), h + 0.2, h + 0.38, m["engrave"], smooth=False))
    return objs


def trim_knob(r=L.TRIM_R):
    """A small knurled trimmer: black ridges, a turned aluminium centre, a cream line across it."""
    m = mats()
    h = 7.0
    objs = [prism("knurl", circle_pts(r, 360, flutes=36, depth=0.7), 0, h, m["knob"], bevel=0.45, taper=0.95),
            prism("cap", circle_pts(r * 0.55, 128), h - 0.6, h + 0.5, m["alu"], bevel=0.3)]
    objs.append(prism("line", bar_pts(-r * 0.05, r * 0.86, 3.0), h - 0.1, h + 0.62, m["cream_paint"], smooth=False))
    return objs


def encoder_knob(r):
    """A detented encoder: a finely knurled black body and an aluminium cap with a black line."""
    m = mats()
    h = 8.0 if r > 20 else 6.5
    cap_r = r * (22.0 / 32.0 if r < 20 else 36.0 / 50.0)
    objs = [prism("knurl", circle_pts(r, 400, flutes=45 if r < 20 else 64, depth=0.6), 0, h, m["knob"], bevel=0.45, taper=0.97),
            prism("cap", circle_pts(cap_r, 160), h - 0.6, h + 0.6, m["alu"], bevel=0.35)]
    objs.append(prism("line", bar_pts(cap_r * 0.18, cap_r * 0.86, 3.0), h + 0.45, h + 0.66, m["engrave"], smooth=False))
    return objs


def key_cap(pressed):
    m = mats()
    z0 = 0.3 if pressed else 1.8
    w, h = L.KEY_W, L.KEY_H
    objs = [prism("cap_body", rounded_rect_pts(w, h, 3.0), z0, z0 + 5.5, m["key"], bevel=1.1, taper=0.96)]
    # a faint dish in the top
    objs.append(prism("cap_top", rounded_rect_pts(w - 6, h - 6, 2.0), z0 + 5.15, z0 + 5.45, m["key"], bevel=0.4))
    return objs


def fader_cap():
    m = mats()
    cw, ch = L.FADER_CAP
    objs = [prism("stem", rounded_rect_pts(4.0, 8.0, 1.0), -2.0, 2.0, m["nickel"], bevel=0.3),
            prism("cap", rounded_rect_pts(cw, ch, 3.0), 1.0, 9.5, m["fader"], bevel=1.2, taper=0.94)]
    objs.append(prism("line", [(-cw * 0.40, -1.0), (cw * 0.40, -1.0), (cw * 0.40, 1.0), (-cw * 0.40, 1.0)], 9.3, 9.6, m["engrave"], smooth=False))
    return objs


def screw(rot):
    m = mats()
    objs = [prism("screw_head", circle_pts(4.4, 64), 0, 1.6, m["nickel"], bevel=0.8)]
    s = prism("slot", [(-4.0, -0.5), (4.0, -0.5), (4.0, 0.5), (-4.0, 0.5)], 1.0, 1.7, m["dark"], smooth=False)
    s.rotation_euler.z = math.radians(rot)
    objs.append(s)
    return objs


def led_mat(colour, lit):
    key = f"led_{colour}_{lit}"
    m = mats()
    if key not in m:
        c = {"red": (1.0, 0.035, 0.012), "green": (0.30, 1.0, 0.12), "yellow": (1.0, 0.62, 0.02)}[colour]
        mm, nt, bsdf = new_mat(key)
        if lit:
            bsdf.inputs["Base Color"].default_value = (*c, 1)
            bsdf.inputs["Emission Color"].default_value = (*c, 1)
            bsdf.inputs["Emission Strength"].default_value = 2.2
        else:
            k = 0.16 if colour == "red" else 0.05
            bsdf.inputs["Base Color"].default_value = (c[0] * k, c[1] * k * 0.7, c[2] * k * 0.6, 1)
        bsdf.inputs["Roughness"].default_value = 0.1
        bsdf.inputs["Coat Weight"].default_value = 0.6
        bsdf.inputs["Coat Roughness"].default_value = 0.05
        bsdf.inputs["Transmission Weight"].default_value = 0.25
        m[key] = mm
    return m[key]


def led_obj(spec, lit):
    m = mats()
    colour = spec.get("colour", "red")
    if spec.get("shape") == "bar":
        w, h = spec["w"], spec["h"]
        return [prism("seg", rounded_rect_pts(w, h, 0.8), 0.0, 0.6, led_mat(colour, lit), bevel=0.25)]
    r = spec["r"]
    ring = prism("led_ring", circle_pts(r + 1.0, 48), 0, 0.7, m["chrome"] if r >= 5 else m["black_plastic"], bevel=0.25)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=32, v_segments=16, radius=r)
    lens = mesh_obj("led", bm, led_mat(colour, lit))
    lens.scale = (1, 1, 0.55)
    lens.location = (0, 0, 0.5)
    for p in lens.data.polygons:
        p.use_smooth = True
    return [ring, lens]


def display_window(d):
    """A recessed readout window: a dark bevelled frame and smoked green-black glass."""
    m = mats()
    w, h = d["x1"] - d["x0"], d["y1"] - d["y0"]
    big = d["kind"] in ("patch", "notes")
    frame = frame_curve("disp_frame", rounded_rect_pts(w, h, 5.0), rounded_rect_pts(w - 6, h - 6, 3.0), 0.9, 0.5, m["bezel"])
    frame.location.z = 0.4
    mm, nt, bsdf = new_mat("glass_" + d["id"])
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    g = noise(nt, geo.outputs["Position"], 2.5, 2.0)
    col = mix_rgb(nt, M(nt, "MULTIPLY", g, 0.5), srgb((0.075, 0.115, 0.095)), srgb((0.095, 0.135, 0.11)))
    nt.links.new(col, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.6
    bsdf.inputs["Specular IOR Level"].default_value = 0.1
    bsdf.inputs["Coat Weight"].default_value = 0.18
    bsdf.inputs["Coat Roughness"].default_value = 0.45
    glass = prism("disp_glass", rounded_rect_pts(w - 5, h - 5, 3.0), -0.8, 0.2, mm)
    _ = big
    return [frame, glass]


def key_well():
    m = mats()
    return [frame_curve("well", rounded_rect_pts(L.KEY_W + 5, L.KEY_H + 5, 4.0), rounded_rect_pts(L.KEY_W + 0.6, L.KEY_H + 0.6, 3.2), 0.5, 0.3, m["black_plastic"]),
            prism("well_floor", rounded_rect_pts(L.KEY_W + 1, L.KEY_H + 1, 3.2), -0.6, 0.05, m["dark"])]


def fader_slot(c):
    m = mats()
    ln = c["slot1"] - c["slot0"]
    return [frame_curve("slot_lip", rounded_rect_pts(L.FADER_SLOT_W + 3, ln + 3, 4.0), rounded_rect_pts(L.FADER_SLOT_W, ln, 3.0), 0.4, 0.25, m["black_plastic"]),
            prism("slot", rounded_rect_pts(L.FADER_SLOT_W + 0.2, ln + 0.2, 3.0), -2.0, 0.05, m["dark"])]


def knob_seat(r):
    """The nut and washer a knob's shaft goes through: seen at the skirt's edge, and its shadow."""
    m = mats()
    return [prism("washer", circle_pts(r * 0.5, 64), 0, 0.4, m["black_plastic"], bevel=0.15)]


def tape():
    t = L.TAPE
    w, h = float(t["w"]), 22.0
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=80, y_segments=12, size=0.5)
    for v in bm.verts:
        x, y = v.co.x, v.co.y
        v.co.x, v.co.y = x * 2 * w / 2, y * 2 * h / 2
        tt = max(0.0, (x + 0.5 - 0.86) / 0.14)
        v.co.z = 0.2 + 1.2 * tt * tt + 0.04 * math.sin(x * 9.0 + y * 2.0)
    o = mesh_obj("tape", bm)
    for p in o.data.polygons:
        p.use_smooth = True
    uvl = o.data.uv_layers.new(name="UVMap")
    for poly in o.data.polygons:
        for li in poly.loop_indices:
            v = o.data.vertices[o.data.loops[li].vertex_index].co
            uvl.data[li].uv = (v.x / w + 0.5, v.y / h + 0.5)
    m, nt, bsdf = new_mat("tape")
    uvn = nt.nodes.new("ShaderNodeTexCoord")
    ta = tex(nt, img(os.path.join(BUILD, "tape_alpha.png")), uvn.outputs["UV"], "Linear")
    ti = tex(nt, img(os.path.join(BUILD, "tape_ink.png")), uvn.outputs["UV"], "Linear")
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    crepe = noise(nt, geo.outputs["Position"], 1.8, 6.0, 0.7)
    paper = mix_rgb(nt, M(nt, "MULTIPLY", crepe, 0.3), srgb((0.86, 0.81, 0.64)), srgb((0.93, 0.88, 0.72)))
    col = mix_rgb(nt, ti.outputs["Color"], paper, srgb((0.10, 0.09, 0.09)))
    nt.links.new(col, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.78
    nt.links.new(ta.outputs["Color"], bsdf.inputs["Alpha"])
    bsdf.inputs["Subsurface Weight"].default_value = 0.12
    bp = nt.nodes.new("ShaderNodeBump")
    bp.inputs["Strength"].default_value = 0.3
    bp.inputs["Distance"].default_value = 0.15
    nt.links.new(crepe, bp.inputs["Height"])
    nt.links.new(bp.outputs["Normal"], bsdf.inputs["Normal"])
    o.data.materials.append(m)
    o.location = (t["x"], -t["y"], Z + 0.05)
    o.rotation_euler.z = math.radians(-t["rot"])
    return o


# ---------------------------------------------------------------------------
def build_panel(lit):
    reset()
    lights()
    camera(L.W / 2, L.H / 2, L.W, L.H, PX)
    box("floor", -60, -60, L.W + 60, L.H + 60, -8, -6, simple("floor", (0.004, 0.004, 0.004, 1), rough=0.9), bevel=0)
    box("panel", L.PX0 - 0.5, -0.5, L.PX1 + 0.5, L.H + 0.5, 0, Z, powder_panel(lit), bevel=1.4)
    wal = walnut()
    box("cheek_l", 0, -2, L.PX0, L.H + 2, -1, Z + 4.0, wal, bevel=2.5)
    box("cheek_r", L.PX1, -2, L.W, L.H + 2, -1, Z + 4.0, wal, bevel=2.5)
    for (sx, sy, a) in L.screws:
        place(screw(a), sx, sy, Z)
    for d in L.displays:
        place(display_window(d), (d["x0"] + d["x1"]) / 2, (d["y0"] + d["y1"]) / 2, Z)
    for c in L.controls:
        if c["type"] == "key":
            place(key_well(), c["x"], c["y"], Z)
        elif c["type"] == "fader":
            place(fader_slot(c), c["x"], (c["slot0"] + c["slot1"]) / 2, Z)
    # The meter's window.
    mt = L.METER
    if mt:
        place([prism("meter_bed", rounded_rect_pts(mt["x1"] - mt["x0"] + 5, 24, 2.0), -0.4, 0.2, mats()["dark"])],
              (mt["x0"] + mt["x1"]) / 2, mt["y0"] + 9, Z)
    for l in L.leds:
        on = lit or l["id"] == "power"
        place(led_obj(l, on), l["x"], l["y"], Z)
    tape()


def render_panel():
    lit = STATE == "lit"
    build_panel(lit)
    sc = bpy.context.scene
    sc.render.image_settings.file_format = "JPEG"
    sc.render.image_settings.quality = 94
    sc.render.filepath = os.path.join(BUILD, OUT or f"panel_{STATE}.jpg")
    bpy.ops.render.render(write_still=True)
    print("wrote", sc.render.filepath)


# ---------------------------------------------------------------------------
# Sprites: each part alone on a shadow catcher, so its shadow falls on the panel the plugin draws.
def sprite_scene(box_w, box_h):
    sc = reset()
    lights()
    camera(0, 0, box_w, box_h, PX)
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.render.image_settings.compression = 90
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=box_w * 2)
    c = mesh_obj("catcher", bm, simple("catch", (0.5, 0.5, 0.5, 1)))
    c.is_shadow_catcher = True
    return sc


def render_to(path):
    sc = bpy.context.scene
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


STRIPS = {
    # name: (builder, radius, frames, sweep in degrees either side)
    "knob_md": (lambda: moog_knob(L.KNOB["md"]), L.KNOB["md"], L.STRIP_FRAMES, L.SWEEP),
    "knob_xs": (lambda: moog_knob(L.KNOB["xs"]), L.KNOB["xs"], L.STRIP_FRAMES, L.SWEEP),
    "trim": (lambda: trim_knob(), L.TRIM_R, L.STRIP_FRAMES, L.SWEEP),
    "enc32": (lambda: encoder_knob(L.ENC["e32"]), L.ENC["e32"], L.STRIP_FRAMES, L.SWEEP),
    "enc50": (lambda: encoder_knob(L.ENC["e50"]), L.ENC["e50"], 64, 180.0),      # turns all the way round
}


def render_strip(name):
    build, r, n, sweep = STRIPS[name]
    n = int(_arg("--frames", n))
    box_pt = 2 * r + 2 * SHADOW_MARGIN
    sprite_scene(box_pt, box_pt)
    root = parent_to(build(), name)
    tmp = os.path.join(BUILD, "frames", name)
    os.makedirs(tmp, exist_ok=True)
    full = sweep >= 180.0
    angles = [360.0 * i / n for i in range(n)] if full else [-sweep + 2 * sweep * i / (n - 1) for i in range(n)]
    paths = []
    for i, a in enumerate(angles):
        root.rotation_euler.z = math.radians(-a)
        p = os.path.join(tmp, f"{i:03d}.png")
        render_to(p)
        paths.append(p)
    ims = [Image.open(p) for p in paths]
    fw, fh = ims[0].size
    out = Image.new("RGBA", (fw, fh * len(ims)))
    for i, im in enumerate(ims):
        out.paste(im, (0, i * fh))
    os.makedirs(os.path.join(BUILD, "strips"), exist_ok=True)
    path = os.path.join(BUILD, "strips", f"{name}.png")
    out.save(path, optimize=True)
    print("wrote", path, out.size, n, "frames")


def render_sprites():
    os.makedirs(os.path.join(BUILD, "sprites"), exist_ok=True)
    for pressed in (False, True):
        sprite_scene(L.KEY_W + 2 * SHADOW_MARGIN, L.KEY_H + 2 * SHADOW_MARGIN)
        place(key_cap(pressed), 0, 0, 0)
        render_to(os.path.join(BUILD, "sprites", f"key_{'down' if pressed else 'up'}.png"))
    sprite_scene(L.FADER_CAP[0] + 2 * SHADOW_MARGIN, L.FADER_CAP[1] + 2 * SHADOW_MARGIN)
    place(fader_cap(), 0, 0, 0)
    render_to(os.path.join(BUILD, "sprites", "fader_cap.png"))


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else "panel"
    if what == "panel":
        render_panel()
    elif what == "strips":
        names = [a for a in sys.argv[2:] if not a.startswith("--") and a in STRIPS] or list(STRIPS)
        for nm in names:
            render_strip(nm)
    elif what == "sprites":
        render_sprites()
