"""Models every mesh and paints every texture for Room for Eight. Needs numpy, scipy and Pillow, not Unreal.

  python Tools/make_art.py              everything, about five minutes
  python Tools/make_art.py meshes       only the meshes, under a minute
  python Tools/make_art.py meshes SM_Tine SM_Kiln

Output goes to Saved/GeneratedArt. Run Tools/make_content.py afterwards to import it.
All shapes and pictures are original and computed here. Layout numbers repeat RFELane.cpp, so change both together.
"""
import pathlib
import re
import sys

import numpy as np

import art_mire
import art_outwork
import art_siege
import art_textures
from art_siege import curve
from art_core import Mesh, fbm, frame, noise3, rot, unit

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "Saved" / "GeneratedArt"
REED, BELL = np.array([0, -2250, 0.0]), np.array([0, 2250, 0.0])
TRENCH_Y, TRENCH_HALF, TRENCH_TOP, TRENCH_DEPTH, RAMP, TRENCH_S = 1700, 110, -420, 240, 600, -1880
R = np.random.default_rng(8)
MESHES = {}


def model(f):
    MESHES["SM_" + f.__name__] = f
    return f


def burrows():
    """The one list of holes lives in RFELane.cpp."""
    text = (ROOT / "Source/RoomForEight/RFELane.cpp").read_text(encoding="utf8")
    block = re.search(r"Burrows\[\] = \{(.*?)\n\t\};", text, re.S).group(1)
    return np.array([[float(a), float(b)] for a, b in re.findall(r"\{ (-?\d+), (-?\d+) \}", block)])


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def shingles(m, at, u, v, width0, width1, height, rows, tile, slot="M_Ceramic", thick=3.2, lift=5.0, band=()):
    """Overlapping plates laid up a slope. u runs along the eave, v up the slope."""
    u, v = unit(u), unit(v)
    n = np.cross(u, v)
    if n[2] < 0:
        n = -n
    step = height / rows
    for r in range(rows):
        w = width0 + (width1 - width0) * (r + 0.5) / rows
        edges = np.arange(-w / 2 - (r % 2) * tile / 2, w / 2 + tile, tile) + R.uniform(-tile * 0.12, tile * 0.12)
        edges = np.unique(np.clip(edges, -w / 2, w / 2))
        for a, b in zip(edges[:-1], edges[1:]):
            if b - a < tile * 0.18 or R.random() < 0.015:
                continue
            c = at + u * (a + b) / 2 + v * (r + 0.42) * step + n * (thick + R.uniform(-0.4, 1.0))
            tilt = rot(roll=R.normal(0, 0.7), pitch=R.normal(0, 0.5))
            basis = tilt @ np.array([u, v * np.cos(lift / step) - n * np.sin(lift / step), np.cross(u, v * np.cos(lift / step) - n * np.sin(lift / step))])
            cut = R.uniform(0.04, 0.16) * (b - a)
            h = step * 1.28 + R.uniform(0, 5)
            x, y = (b - a) / 2 - 0.6, h / 2
            poly = [(-x + cut, -y), (x - cut * R.uniform(0.3, 1), -y), (x, -y + cut), (x, y), (-x, y), (-x, -y + cut * R.uniform(0.4, 1.4))]
            m.prism(poly, -thick / 2, thick / 2, slot, 2, 0.8, m=basis, at=c)
            if r in band:
                # A painted band, on each plate by itself, so it breaks where the plates do.
                k = 0.30 * h
                m.prism([(-x + 0.5, -k * 0.75), (x - 0.5, -k * 0.75), (x - 0.5, k * 0.15), (-x + 0.5, k * 0.15)], thick / 2, thick / 2 + 0.35, "M_Saffron", 2, 0.05, m=basis, at=c)


def bolt(m, at, normal, r=1.3, slot="M_Steel"):
    at = np.asarray(at, float)
    m.rod(at - unit(normal) * 0.3, at + unit(normal) * r * 0.7, r, slot, 6, wear=0.6)


def panel(m, a, b, axis, out, slot="M_Petrol", thick=1.6, gap=0.8, bolts=True, bevel=0.7):
    """A plate on a wall. a and b are corners in the wall, axis is the wall's normal axis, out its direction."""
    lo, hi = np.minimum(a, b).astype(float), np.maximum(a, b).astype(float)
    for i in range(3):
        if i != axis:
            lo[i] += gap
            hi[i] -= gap
    lo[axis], hi[axis] = sorted((lo[axis], lo[axis] + out * thick))
    m.box(lo, hi, slot, bevel)
    if bolts:
        others = [i for i in range(3) if i != axis]
        n = np.zeros(3)
        n[axis] = out
        for i in (0, 1):
            for j in (0, 1):
                p = np.where([i, i, i], 0.0, 0.0)
                p = np.zeros(3)
                p[axis] = hi[axis] if out > 0 else lo[axis]
                p[others[0]] = (lo, hi)[i][others[0]] + (4, -4)[i]
                p[others[1]] = (lo, hi)[j][others[1]] + (4, -4)[j]
                bolt(m, p, n, 1.0)


def stripe(m, y0, y1, z0, z1, x, out, lean=20.0, count=3, slot="M_Saffron"):
    """Hazard bars painted on a wall that faces along X."""
    w = (y1 - y0 - lean) / (count * 2 - 1)
    for i in range(count):
        y = y0 + i * 2 * w
        m.prism([(y, z0), (y + w, z0), (y + w + lean, z1), (y + lean, z1)], *sorted((x, x + out * 0.35)), slot, 0, 0.05)


def sag(a, b, drop, n=12, wob=0.0):
    t = np.linspace(0, 1, n)[:, None]
    p = np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
    p[:, 2] -= drop * 4 * (t * (1 - t))[:, 0]
    return p + wob * np.sin(t * np.pi * 3) * [1, 0, 0]


# Small shared things

@model
def Quad(m):
    g = np.array([[[0, -50, 50], [0, 50, 50]], [[0, -50, -50], [0, 50, -50]]], float)
    m.sheet(g, "M_Smoke", normals=np.tile([1.0, 0, 0], (2, 2, 1)), uv=np.array([[[0, 0], [1, 0]], [[0, 1], [1, 1]]], float))


@model
def Chip(m):
    v = R.normal(0, 1, (8, 3))
    v = np.array([[-50, -38, -20], [42, -50, -26], [50, 34, -14], [-34, 50, -22], [-30, -26, 28], [30, -30, 20], [24, 32, 34], [-26, 24, 18]], float)
    m.solid(v, [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], "M_Flat", 3)


@model
def Case(m):
    m.lathe([(-2.3, 0), (-2.3, 0.72), (-2.0, 0.72), (-1.9, 0.58), (-1.7, 0.66), (1.2, 0.64), (1.7, 0.46), (2.4, 0.46), (2.4, 0.36), (1.0, 0.3)], "M_Flat", 12)


@model
def CageLamp(m):
    """Hangs from the origin's ceiling. The bulb sits at the origin so the light comes from inside it."""
    down = frame((0, 0, -1))
    m.lathe([(-16, 0), (-16, 8), (-14, 8.6), (-9, 8.6), (-8, 7.4), (-6.4, 7.4)], "M_Steel", 20, down)
    m.lathe([(-6.4, 6.0), (-2, 6.6), (3, 5.9), (6.4, 4.0), (8.0, 0)], "M_Lamp", 20, down)
    for z, r in ((-5.5, 7.8), (0.5, 8.0), (5.6, 6.3)):
        a = np.linspace(0, 2 * np.pi, 25)
        m.tube(np.stack([np.cos(a) * r, np.sin(a) * r, np.full_like(a, -z)], -1), 0.42, "M_Steel", 6, caps=False)
    t = np.linspace(0, 1, 9)
    for a in np.arange(0, np.pi, np.pi / 4):
        arc = np.linspace(-np.pi / 2, np.pi / 2, 15)
        r, z = np.sin(arc) * 8.0, np.where(np.abs(arc) > 1.25, 7, 0) * 0 - np.cos(arc) * 9.6 + 3.4
        p = np.stack([np.cos(a) * r, np.sin(a) * r, np.where(np.abs(arc) > 1.5, 6, z)], -1)
        m.tube(p, 0.42, "M_Steel", 6)
    m.box((-5, -5, 14), (5, 5, 30), "M_Steel", 0.8)


# The bunker, in its own space. Hidden boxes in RFELane.cpp do the colliding.

@model
def Bunker(m):
    P, S, C = "M_Petrol", "M_Steel", "M_Ceramic"
    # Floor plates with a drain channel.
    for i, x in enumerate(np.arange(-270, 270, 90)):
        for j, y in enumerate(np.arange(-350, 350, 100)):
            m.box((x + 0.7, y + 0.7, -3), (x + 89.3, y + 99.3, 2 - 0.25 * R.random()), "M_Deck", 0.6)
    m.box((-300, -380, -6), (300, 380, -0.8), S, 0)
    for side in (-1, 1):
        m.box((-262, side * 352 - 0, 2), (262, side * 340, 6), S, 1)

    # Front wall under the slit: frames, set-back panels and a lit vent like the one in the brief.
    m.box((276, -380, -4), (300, 205, 150), P, 0)
    m.box((276, 275, -4), (300, 380, 182), P, 0)
    m.box((276, 205, -4), (300, 275, 50), P, 0)
    m.box((276, 205, 120), (300, 275, 182), P, 0)
    for y in (-346, -232, -118, -4, 110, 198, 282, 344):
        m.box((267, y - 4, 2), (278, y + 4, 150 if y < 200 else 182), S, 1)
    for a, b in ((-342, -236), (-228, -122), (-114, -8), (0, 106), (114, 194)):
        panel(m, (276, a, 6), (276, b, 66), 0, -1, thick=3)
        panel(m, (276, a, 68), (276, b, 146), 0, -1, thick=2)
    panel(m, (276, 286, 6), (276, 340, 178), 0, -1, thick=2.5)
    m.box((266, 6, 12), (276, 100, 17), S, 1)
    for y in (-62, 54):
        m.box((268, y - 17, 84), (275, y + 17, 126), S, 1.4)
        for k in range(5):
            m.box((267.2, y - 11 + k * 5, 92), (269, y - 8.6 + k * 5, 118), "M_Lamp", 0.3)
    # Pale chipped sill, cast in uneven lengths.
    cuts = [-316, -238, -170, -84, -10, 58, 116, 176]
    for a, b in zip(cuts[:-1], cuts[1:]):
        top = 182 - R.random() * 0.5
        m.prism([(256, 143 + R.uniform(-2, 2)), (252, 150), (259, top - 4), (264, top), (307, top), (311, top - 5), (311, 146)], a + 0.5, b - 0.5, C, 1, 1.4)
        if R.random() < 0.75:
            # A broken lip with dark aggregate showing.
            y = R.uniform(a + 14, b - 14)
            m.block((257.0, y, 172 + R.uniform(-5, 5)), (7, R.uniform(10, 24), R.uniform(6, 13)), "M_Rock", 1.6, (R.uniform(-20, 20), R.uniform(-9, 9), R.uniform(-25, 25)))
    # Spent brass rolled against the sill's back edge.
    for _ in range(17):
        y, x = R.uniform(-300, 160), R.uniform(280, 304)
        m.lathe([(-2.3, 0), (-2.3, 0.75), (-1.9, 0.6), (1.2, 0.65), (1.8, 0.46), (2.4, 0.46), (2.4, 0)], "M_Copper", 8, rot(0, R.uniform(0, 360), 0), (x, y, 182.7), wear=0.4)
    # Side posts of the slit, then the lintel beam.
    m.box((266, -380, 140), (300, -311, 216), P, 2)
    m.box((266, 171, 140), (300, 208, 216), P, 2)
    m.box((270, 206, 178), (300, 380, 216), P, 1)
    m.box((270, -380, 214), (300, 380, 252), P, 1.5)
    m.prism([(258, 246), (260, 219), (264, 215.5), (305, 214.6), (309, 220), (309, 246)], -350, 350, P, 1, 1.6)
    m.box((256.5, -350, 217.4), (260, 350, 221), S, 0.8)
    for y in np.arange(-330, 340, 55):
        bolt(m, (258.4, y, 241), (-1, 0, 0), 1.6)
    stripe(m, 20, 122, 223, 243, 258.6, -1, 18)
    for y in (-190, 2, 150, 250):
        m.box((256.8, y - 1, 220), (259.4, y + 1, 246), S, 0.4)
    # Breach surround.
    for a, b in (((264, 196, 42), (277, 206, 128)), ((264, 274, 42), (277, 284, 128)), ((264, 196, 42), (277, 284, 51)), ((264, 196, 119), (277, 284, 128))):
        m.box(a, b, S, 1.5)

    # Flanks: lower wall, slit shelf, upper wall.
    for s in (-1, 1):
        y, o = s * 350, -s
        wall = sorted((s * 356, s * 380))
        m.box((-300, wall[0], -4), (280, wall[1], 178), P, 0)
        m.box((-300, wall[0], 178), (-40, wall[1], 216), P, 0)
        m.box((210, wall[0], 178), (280, wall[1], 216), P, 0)
        m.box((-300, wall[0], 214), (280, wall[1], 252), P, 1)
        ends = np.arange(-262, 281, 77.4)
        for a, b in zip(ends[:-1], ends[1:]):
            panel(m, (a, s * 356, 8), (b, s * 356, 92), 1, o, thick=4)
            panel(m, (a, s * 356, 94), (b, s * 356, 174), 1, o, thick=2.6)
            if b < -30 or a > 200:
                panel(m, (a, s * 356, 180), (b, s * 356, 244), 1, o, thick=3)
        for a, b in zip((-40, 26, 96, 156), (26, 96, 156, 210)):
            m.box((a + 0.4, s * 345, 170), (b - 0.4, s * 386, 182 - R.random() * 0.5), C, 1.4)
        m.box((-42, s * 346, 214), (212, s * 384, 221), S, 1)
        # Conduit, with a few saddle clamps.
        for k, z in enumerate((226, 232)):
            m.tube(sag((-262, s * (346 - k), z), (262, s * (346 - k), z), 1.5, 16), 1.7 - 0.3 * k, "M_Rubber", 8)
        for x in (-200, -80, 60, 180):
            m.box((x - 3, s * 341, 222), (x + 3, s * 352, 236), S, 0.6)
        # Outside: ribbed armour and a painted warning.
        for x in (-280, -140, 0, 140, 280):
            # The two under the side slit stop at its sill, so nothing stands in the line of fire.
            low = x in (0, 140)
            top = [(s * 401, 160), (s * 380, 174)] if low else [(s * 398, 206), (s * 380, 252)]
            m.prism([(s * 380, -6), (s * 412, -6), (s * 410, 24)] + top, x - 13, x + 13, P, 0, 2.5)
            m.prism([(s * 408, 20), (s * 413, 20), (s * (404 if low else 401), 150 if low else 196), (s * (399 if low else 396), 150 if low else 196)], x - 7, x + 7, S, 0, 1)
            for z in (12, 60, 120) if low else (12, 60, 120, 180):
                bolt(m, (x - 10, s * (412 - z * 0.066), z), (0, s, 0.07), 1.7)
                bolt(m, (x + 10, s * (412 - z * 0.066), z), (0, s, 0.07), 1.7)
        # Between the ribs hang ceramic plates, with a painted band above them.
        for x in np.arange(-280, 280, 140):
            shingles(m, (x + 70, s * 386, 2), (1, 0, 0), (0, -s * 0.035, 1), 114, 114, 168, 4, 42, lift=5.0, thick=4.2, band=(2,))
        for k, x in enumerate((-262, -192, -122)):
            for j in range(3):
                m.prism([(x + 2 + j * 15, 186), (x + 10 + j * 15, 186), (x + 22 + j * 15, 240), (x + 14 + j * 15, 240)], *sorted((s * 380, s * 380.5)), "M_Saffron", 1, 0.05)

    # Painted bars and pipework on the back wall.
    for s in (-1, 1):
        m.tube(np.array([[-311, s * 336, 0], [-311, s * 336, 120], [-311, s * 330, 200], [-318, s * 330, 262]]), 4.2, "M_Steel", 10)
        m.tube(np.array([[-309, s * 322, 0], [-309, s * 322, 150], [-312, s * 318, 262]]), 2.2, "M_Copper", 8)
        for z in (30, 105, 180):
            m.box((-316, min(s * 316, s * 344), z), (-300, max(s * 316, s * 344), z + 5), S, 0.6)

    # South wall and hatch.
    for s in (-1, 1):
        lo, hi = sorted((s * 75, s * 356))
        m.box((-300, lo, -4), (-276, hi, 252), P, 0)
        for a, b in zip(np.linspace(lo + 8, hi - 4, 4)[:-1], np.linspace(lo + 8, hi - 4, 4)[1:]):
            panel(m, (-276, a, 8), (-276, b, 86), 0, 1, thick=4)
            panel(m, (-276, a, 88), (-276, b, 244), 0, 1, thick=2.2)
            panel(m, (-300, a, 8), (-300, b, 118), 0, -1, thick=4)
        shingles(m, (-303, (lo + hi) / 2 + s * 6, 116), (0, 1, 0), (0.02, 0, 1), hi - lo - 26, hi - lo - 26, 124, 3, 46, lift=5.0, thick=4.2, band=(0,))
        for y in (s * 104, s * 226, s * 362):
            m.prism([(-300, -6), (-322, -6), (-320, 20), (-312, 210), (-300, 250)], y - 11, y + 11, P, 1, 2)
        m.box((-306, s * 75, 0), (-264, s * 88, 226), S, 2)
        for z in np.arange(16, 200, 26):
            m.block((-307, s * 81.5, z), (1.2, 11, 12), "M_Saffron", 0.2, (0, 0, 0))
        m.box((-306, lo if s > 0 else hi, 0), (-300, (lo if s > 0 else hi) + s * 2, 215), S, 0.4)
        # Door leaves slid open into the wall.
        m.box((-292, s * 75, 2), (-284, s * 79, 214), S, 1)
    m.box((-306, -90, 215), (-264, 90, 252), S, 2)
    m.box((-300, -76, 0), (-268, 76, 3), S, 0.8)

    # Ceiling: stained slab, beams and a run of cable to the slit.
    m.box((-300, -380, 249), (300, 380, 256), "M_Rust", 0)
    for x in (-205, -120, -40, 45, 125, 205):
        m.box((x - 7, -352, 239), (x + 7, 352, 250), S, 1.4)
    for y in (-352, 340):
        m.box((-270, y, 236), (262, y + 12, 250), S, 1.4)
    for k in range(5):
        y0, y1, z = -344, 344, 246 - 3.4 * (k % 3)
        x = 246 - 4.2 * (k // 2) - k
        knots = np.linspace(y0, y1, 6) + R.uniform(-14, 14, 6)
        path = np.concatenate([sag((x, a, z), (x, b, z), R.uniform(1, 4 + 2 * (k % 2)), 9, 1.0)[:-1] for a, b in zip(knots[:-1], knots[1:])] + [[[x, y1, z]]])
        m.tube(path, 1.5 + 0.5 * (k % 2), "M_Rubber", 8)
    for y in (-268, -140, 0, 142, 262):
        m.box((228, y - 2.6, 236), (252, y + 2.6, 250), S, 0.7)
    for y in (-225, 110):
        m.tube(np.array([[238, y + 18, 243], [214, y + 14, 246], [190, y + 4, 246], [172, y, 246]]), 1.2, "M_Rubber", 8)
    # Fuse box left of the slit.
    m.box((256, -345, 160), (268, -318, 206), P, 1.6)
    m.box((254.6, -341, 180), (256.4, -322, 201), S, 0.6)
    for k in range(3):
        m.box((253.8, -338, 184 + k * 5), (255, -326, 186.4 + k * 5), "M_Lamp", 0.2)
    m.tube(np.array([[262, -338, 206], [262, -338, 222], [256, -336, 236], [246, -330, 244]]), 1.8, "M_Rubber", 8)
    m.tube(np.array([[262, -324, 160], [262, -324, 120], [262, -330, 60], [262, -332, 6]]), 1.6, "M_Rubber", 8)

    # Outside front: the sloped skirt, tiled, with petrol cheeks and hazard bars.
    tilt = rot(20, 0, 0)
    for y0, y1 in ((-377, 193), (292, 378)):
        c = np.array([330, (y0 + y1) / 2, 74.0])
        m.block(c, (14, y1 - y0, 176), P, 1.5, (20, 0, 0))
        base = c + tilt[0] * 7 - tilt[2] * 86
        shingles(m, base, (0, 1, 0), tilt[2], y1 - y0 - 6, y1 - y0 - 6, 158, 4, 58, lift=6.0, thick=5.0, band=(2,))
        m.box((285, y0, 148), (314, y1, 160), S, 1.5)
    for y in (-380, -190, 0, 196, 290, 380):
        m.prism([(300, -6), (384, -6), (382, 16), (322, 176), (300, 176)], y - 11, y + 11, P, 1, 2.4)
        for z in (30, 80, 130):
            bolt(m, (383 - (z - 8) * 0.37, y - 7, z), (0.93, 0, 0.36), 1.8)
            bolt(m, (383 - (z - 8) * 0.37, y + 7, z), (0.93, 0, 0.36), 1.8)

    # Roof: fascia, four hipped slopes of overlapping plates and a small deck with masts.
    m.box((-330, -410, 250), (330, 410, 268), P, 2)
    for y in np.arange(-390, 400, 60):
        for x, o in ((330, 1), (-330, -1)):
            m.box((x, y - 3, 252), (x + o * 4, y + 3, 266), S, 0.8)
    eave, knee, deck, z0, zk, z1 = np.array([352, 434]), np.array([262, 336]), np.array([150, 215]), 260, 314, 344
    m.solid([(sx * e[0], sy * e[1], z) for e, z in ((eave - 18, z0), (deck, z1 - 14)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
            [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], S, 1)
    for axis, sign in ((0, 1), (0, -1), (1, 1), (1, -1)):
        along = np.eye(3)[1 - axis]
        # Two pitches, steep at the eave, so the roof reads as a shell and not as a lid.
        for lower, upper, za, zb, rows in ((eave, knee, z0, zk, 3), (knee, deck, zk, z1, 3)):
            run = lower[axis] - upper[axis]
            up = np.array([0, 0, float(zb - za)])
            up[axis] = -sign * run
            at = np.array([0, 0, float(za)])
            at[axis] = sign * lower[axis]
            shingles(m, at, along, up, lower[1 - axis] * 2, upper[1 - axis] * 2 + 16, np.hypot(run, zb - za), rows, 78, lift=10.0, thick=6.0, band=(1,) if lower is eave and axis == 1 else ())
    # Painted beams over the hips and across the long sides.
    for sx in (-1, 1):
        for sy in (-1, 1):
            for (a, za), (b, zb) in (((eave - 4, z0 + 4), (knee, zk + 9)), ((knee, zk + 9), (deck, z1 + 8))):
                p, q = np.array([sx * a[0], sy * a[1], za]), np.array([sx * b[0], sy * b[1], zb])
                f = frame(q - p, (0, 0, 1))
                m.box((0, -11, -9), (np.linalg.norm(q - p), 11, 5), P, 2, m=f, at=p)
        for y in (-190, 0, 190):
            for (a, za), (b, zb) in (((eave[0] - 4, z0 + 4), (knee[0], zk + 9)), ((knee[0], zk + 9), (deck[0], z1 + 8))):
                p, q = np.array([sx * a, y, za]), np.array([sx * b, y, zb])
                f = frame(q - p, (0, 0, 1))
                m.box((0, -8, -9), (np.linalg.norm(q - p), 8, 5), P, 2, m=f, at=p)
    m.box((-156, -222, z1 - 14), (156, 222, z1 + 6), P, 2)
    m.box((-70, -110, z1 + 4), (60, 40, z1 + 22), S, 2.5)
    for k in range(5):
        m.box((-60 + k * 24, -100, z1 + 21), (-48 + k * 24, 30, z1 + 25), P, 0.8)
    for x, y, h in ((90, 180, 190), (110, 150, 120), (-120, -190, 150)):
        m.rod((x, y, z1), (x, y, z1 + h), 1.8, S, 8)
        m.rod((x, y, z1), (x, y, z1 + 30), 4, S, 10)
        m.rod((x, y - 14, z1 + h * 0.8), (x, y + 14, z1 + h * 0.8), 0.9, S, 6)
        m.rod((x, y, z1 + h), (x, y, z1 + h + 5), 2.4, "M_Lamp", 8)
    # Hoods over the hatch and the slit.
    m.prism([(-300, 246), (-352, 238), (-352, 243), (-300, 260)], -110, 110, P, 1, 1)
    m.prism([(300, 238), (346, 228), (346, 234), (300, 252)], -330, 190, P, 1, 1)
    # Salt drifted against the walls.
    for x0, x1, y0, y1 in ((-330, 380, -455, -378), (-330, 380, 378, 455)):
        xs, t = np.linspace(x0, x1, 40), np.linspace(0, 1, 9)
        X, T = np.meshgrid(xs, t, indexing="ij")
        Y = y0 + (y1 - y0) * T
        near = T if y0 < 0 else 1 - T
        Z = -3 + (26 * noise3(np.stack([X / 90, Y * 0, Y * 0 + y0], -1)) + 6) * near ** 2.4
        m.sheet(np.stack([X, Y, Z], -1), "M_Salt", face=(0, 0, 1))


# Ways across

@model
def Causeway(m):
    w, e, mid, top = -300, -60, -180, 240
    end, flat = 1800, 1200
    P, S = "M_Petrol", "M_Steel"
    for y in np.arange(-flat, flat, 40):
        m.box((w + 6, y + 0.8, top - 7), (e - 6, y + 39.2, top - 0.4 * R.random()), "M_Deck", 0.9)
    for x in (w, e - 10, mid - 6):
        m.box((x, -flat - 6, top - 24), (x + 10, flat + 6, top - 0.6), P, 1.6)
    for y in np.arange(-flat, flat + 1, 80):
        m.box((w + 4, y - 4, top - 20), (e - 4, y + 4, top - 8), S, 1)
    # Two long trusses.
    for x in (w + 10, e - 16):
        m.box((x, -flat, top - 62), (x + 6, flat, top - 54), S, 1)
        for i, y in enumerate(np.arange(-flat, flat, 80)):
            a, b = (top - 56, top - 22) if i % 2 else (top - 22, top - 56)
            m.rod((x + 3, y, a), (x + 3, y + 80, b), 2.4, S, 6)
    for s in (-1, 1):
        slope = unit(np.array([0, -s * 600, 240.0]))
        n = np.cross((1.0, 0, 0), slope)
        n = n if n[2] > 0 else -n
        basis = np.array([(1, 0, 0), slope, n])
        base = np.array([mid, s * end, 0.0])
        L = np.hypot(600, 240)
        for t in np.arange(0, L - 1, 40.4):
            m.box((-114, t + 0.8, -6), (114, t + 39.4, -0.3), "M_Deck", 0.9, m=basis, at=base)
            m.box((-104, t + 17, -0.5), (104, t + 21, 0.9), S, 0.4, m=basis, at=base)
        for x in (-120, 110):
            m.box((x, 0, -26), (x + 10, L + 6, -0.5), P, 1.6, m=basis, at=base)
    posts = np.arange(-flat + 60, flat + 1, (flat * 2 - 120) / 4)
    for y in posts:
        m.prism([(mid - 35, y - 30), (mid + 35, y - 30), (mid + 35, y + 30), (mid - 35, y + 30)], -10, top - 24, P, 2, 3, taper=0.8)
        for z in (30, 100, 170):
            m.box((mid - 35, y - 30, z), (mid + 35, y + 30, z + 7), S, 1.2)
        for x in (w + 14, e - 14):
            m.rod((mid, y, top - 90), (x, y, top - 26), 4, S, 8)
        m.box((mid - 60, y - 52, -4), (mid + 60, y + 52, 6), "M_Ceramic", 3)
    # South rail with lamp posts. Kick plate matches the hidden one.
    m.box((w - 8, -flat, top - 2), (w, flat, top + 22), P, 1.2)
    for y in np.arange(-flat + 10, flat, 119):
        m.rod((w - 4, y, top), (w - 4, y, top + 92), 2.2, S, 8)
    for z in (52, 92):
        m.rod((w - 4, -flat, top + z), (w - 4, flat, top + z), 2.4, S, 10)
    for y in posts:
        m.rod((w - 4, y, top), (w - 4, y, top + 132), 3, S, 8)
        m.rod((w - 4, y, top + 130), (w + 6, y, top + 130), 2.6, S, 8)
    for s in range(-1160, 1160, 200):
        stripe_y = s + 30
        m.prism([(stripe_y, top + 2), (stripe_y + 12, top + 2), (stripe_y + 26, top + 20), (stripe_y + 14, top + 20)], w - 0.1, w + 0.3, "M_Saffron", 0, 0.05)
    # Shell ribs on the open side.
    for y in (-760, 40, 700):
        for k in range(4):
            y0 = y - 85 + k * 42.5
            z = top + 112 - R.uniform(0, 14)
            m.prism([(e - 14, top - 10), (e, top - 10), (e - 1, z - 8), (e - 5, z), (e - 12, z)], y0 + 0.8, y0 + 41.7, "M_Ceramic", 1, 1.8)
        m.box((e - 18, y - 88, top - 2), (e - 13, y + 88, top + 12), S, 1)
        m.box((e - 17, y - 86, top + 60), (e - 13.5, y + 86, top + 67), S, 0.8)
    for k in range(3):
        m.tube(np.concatenate([sag((mid - 40 + k * 14, a, top - 34), (mid - 40 + k * 14, a + 240, top - 34), 9 + 3 * k, 10) for a in range(-1200, 1200, 240)]), 2.2, "M_Rubber", 8)


@model
def Trench(m):
    P, S = "M_Petrol", "M_Steel"
    d, h, inner = TRENCH_DEPTH, TRENCH_HALF, TRENCH_S + 2 * TRENCH_HALF
    deep = TRENCH_TOP - RAMP

    def wall(a, b, y, axis, out):
        """One side, panelled in three rows between ribs. axis 1 walls run along X."""
        n = max(1, int(round((b - a) / 110)))
        ends = np.linspace(a, b, n + 1)
        for s, t in zip(ends[:-1], ends[1:]):
            for z0, z1, th in ((-238, -170, 3.5), (-168, -84, 2.2), (-82, -20, 3)):
                p, q = ((s + 4, y, z0), (t - 4, y, z1)) if axis == 1 else ((y, s + 4, z0), (y, t - 4, z1))
                panel(m, p, q, axis, out, thick=th, bolts=z0 == -168)
        for s in ends:
            lo, hi = ((s - 4, y, -240), (s + 4, y + out * 6, -2)) if axis == 1 else ((y, s - 4, -240), (y + out * 6, s + 4, -2))
            m.box(lo, hi, S, 1)
        lo, hi = ((a, y - out * 6, -240), (b, y + out * 0.6, 1)) if axis == 1 else ((y - out * 6, a, -240), (y + out * 0.6, b, 1))
        m.box(lo, hi, P, 0)
        # A pipe and a strip of light at shoulder height.
        p, q = (((a, y + out * 7, -52), (b, y + out * 7, -52)) if axis == 1 else ((y + out * 7, a, -52), (y + out * 7, b, -52)))
        m.rod(p, q, 3.2, "M_Rubber", 10)

    for s in (-1, 1):
        y = s * TRENCH_Y
        wall(TRENCH_S, TRENCH_TOP, y + s * h, 1, -s)
        wall(inner, TRENCH_TOP, y - s * h, 1, s)
        for x in np.arange(TRENCH_S, deep, 60):
            m.box((x + 0.8, y - h + 1, -d - 6), (min(x + 59.2, deep), y + h - 1, -d + 0.3 * R.random()), "M_Deck", 0.8)
        L = np.hypot(RAMP, d)
        slope = unit(np.array([RAMP, 0, d], float))
        basis = np.array([slope, (0, 1, 0), np.cross(slope, (0, 1, 0))])
        for t in np.arange(0, L - 1, 43):
            m.box((t + 0.8, -h + 1, -6), (min(L, t + 42.2), h - 1, 0.0), "M_Deck", 0.8, m=basis, at=np.array([deep, y, -d]))
            m.box((t + 19, -h + 14, -0.5), (t + 23, h - 14, 1.0), S, 0.4, m=basis, at=np.array([deep, y, -d]))
        x = deep + 30
        while x > TRENCH_S + 60:
            lid(m, max(TRENCH_S, x - 270), x, y - h, y + h, 1)
            x -= 330
        # Kerb round the open ramp.
        for yy in (y - h - 9, y + h):
            m.box((deep - 20, yy, -8), (TRENCH_TOP + 10, yy + 9, 1.6), S, 1.2)
        stripe_x = TRENCH_TOP + 4
        m.box((stripe_x, y - h, -6), (stripe_x + 10, y + h, 1.2), "M_Saffron", 0.8)
    wall(-TRENCH_Y - h, TRENCH_Y + h, TRENCH_S, 0, 1)
    wall(-TRENCH_Y + h, TRENCH_Y - h, inner, 0, -1)
    for y in np.arange(-TRENCH_Y + h, TRENCH_Y - h, 60):
        m.box((TRENCH_S + 1, y + 0.8, -d - 6), (inner - 1, min(y + 59.2, TRENCH_Y - h), -d + 0.3 * R.random()), "M_Deck", 0.8)
    y = -TRENCH_Y + h + 40
    while y < TRENCH_Y - h - 60:
        lid(m, TRENCH_S, inner, y, min(y + 270, TRENCH_Y - h), 0)
        y += 330


def lid(m, x0, x1, y0, y1, axis):
    """Roof plate over the trench, flush with the salt."""
    m.box((x0, y0, -17), (x1, y1, -4), "M_Steel", 0.8)
    n = 4
    e = np.linspace((x0, x1)[0] if axis else y0, x1 if axis else y1, n + 1)
    for a, b in zip(e[:-1], e[1:]):
        lo, hi = ((a + 0.6, y0 + 1, -6), (b - 0.6, y1 - 1, 0.6)) if axis else ((x0 + 1, a + 0.6, -6), (x1 - 1, b - 0.6, 0.6))
        m.box(lo, hi, "M_Petrol" if R.random() < 0.3 else "M_Deck", 1.6)


@model
def Cover(m):
    def low(at, depth, wide, high):
        n = max(3, int(wide / 62))
        ends = np.linspace(-wide / 2, wide / 2, n + 1) + np.r_[0, R.uniform(-8, 8, n - 1), 0]
        for a, b in zip(ends[:-1], ends[1:]):
            z, d = high - R.uniform(0, 5), depth / 2
            m.prism([(-d, -8), (d, -8), (d - 1, z * 0.55), (d - 6, z - 7), (d - 12, z), (-d + 9, z), (-d + 1, z - 10)], a + 0.7, b - 0.7, "M_Ceramic", 1, 2.2, m=np.eye(3), at=at)
            m.box((-d - 3, a + 6, -4), (-d + 2, a + 13, high * 0.72), "M_Steel", 1.2, at=at)
        m.box((-depth / 2 - 5, -wide / 2 - 4, -6), (depth / 2 + 5, wide / 2 + 4, 9), "M_Steel", 1.8, at=at)
        m.box((-depth / 2 - 2, -wide / 2, high * 0.45), (-depth / 2 + 1, wide / 2, high * 0.45 + 7), "M_Petrol", 1, at=at)
        for _ in range(9):
            p = at + [R.uniform(-1, 1) * (depth + 30), R.uniform(-0.6, 0.6) * wide, 1]
            m.block(p, R.uniform(4, 15, 3), "M_Ceramic", 1, R.uniform(0, 360, 3))

    for at, *size in ((REED + [820, -330, 0], 34, 260, 92), (REED + [820, 60, 0], 34, 200, 78), (REED + [1250, -120, 0], 40, 300, 116),
                      (REED + [1250, 420, 0], 40, 200, 116), (REED + [-760, -150, 0], 34, 300, 92), (REED + [-1080, -150, 0], 40, 300, 116),
                      (BELL + [620, 420, 0], 34, 240, 92), (BELL + [760, 0, 0], 40, 260, 116)):
        low(at, *size)
    for metres in (15, 30, 50, 75):
        p, w = REED + [292 + metres * 100, -760, 0], 26 + metres * 0.8
        m.rod(p + [6, 0, -10], p + [6, 0, 200], 5, "M_Steel", 10)
        m.box(p + [1, -w, 190], p + [5, w, 242 + metres * 0.2], "M_Petrol", 1.5)
        m.box(p + [0.4, -w, 186], p + [6, w, 191], "M_Steel", 1)
        m.rod(p + [6, 0, 0], p + [6, 0, 16], 11, "M_Ceramic", 12)


# Land

def ridge(x, y):
    """The low split ridge across the fan, which hides the runners' burrows from both bunkers."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    bend = 160 * np.sin(y / 1300)
    along = smooth(y, -7600, -5600) * (1 - smooth(y, 300, 1700))
    saddle = np.exp(-((y + 2750) / 620) ** 4)
    crest = 272 + 120 * (1 - saddle) * (0.6 + 0.4 * np.sin(y / 700))
    up, down = smooth(x + bend * (1 - saddle), 7750, 8900), 1 - smooth(x, 8960, 10150)
    return along * crest * up * down


def ground_height(x, y):
    x, y = np.broadcast_arrays(np.asarray(x, float), np.asarray(y, float))
    p = np.stack([x, y, np.zeros_like(x)], -1)
    small = 3.4 * (fbm(p / 420, 3, 5) - 0.5) + 1.6 * (noise3(p / 70, 6) - 0.5)
    far = np.maximum(np.maximum(-7000 - x, x - 9500), np.abs(y) - 7000)
    wild = smooth(far, 0, 9000)
    dunes = wild * 260 * (fbm(p / 5200, 4, 7) - 0.42) * 2 + smooth(far, 20000, 70000) * 900 * fbm(p / 30000, 3, 8)
    # Behind the bunkers the land climbs, so the pan reads as a basin.
    back = smooth(-x, 5000, 22000) * 1700 * fbm(p / 9000, 4, 9)
    return small - 1.0 + ridge(x, y) + dunes + back


@model
def Salt(m):
    def lines(lo, hi, step, out, extra=()):
        near = np.arange(lo, hi + 1, step, float)
        away = [step]
        while sum(away) < out:
            away.append(away[-1] * 1.13)
        away = np.cumsum(away)
        a = np.concatenate([lo - away[::-1], near, hi + away])
        extra = np.array(extra, float)
        a = a[np.all(np.abs(a[:, None] - extra[None]) > step * 0.3, 1)] if len(extra) else a
        return np.sort(np.concatenate([a, extra]))

    inner = TRENCH_S + 2 * TRENCH_HALF
    ys = [s * (TRENCH_Y + t * TRENCH_HALF) for s in (-1, 1) for t in (-1, 1)]
    xs = lines(-2600, 7600, 55, 150000, (TRENCH_S, inner, TRENCH_TOP))
    yl = lines(-5000, 4600, 55, 150000, ys)
    X, Y = np.meshgrid(xs, yl, indexing="ij")
    Z = ground_height(X, Y)
    g = np.stack([X, Y, Z], -1)
    dx, dy = np.gradient(Z, xs, axis=0), np.gradient(Z, yl, axis=1)
    n = unit(np.stack([-dx, -dy, np.ones_like(Z)], -1))
    cx, cy = (xs[:-1] + xs[1:]) / 2, (yl[:-1] + yl[1:]) / 2
    CX, CY = np.meshgrid(cx, cy, indexing="ij")
    leg = (np.abs(np.abs(CY) - TRENCH_Y) < TRENCH_HALF) & (CX > TRENCH_S) & (CX < TRENCH_TOP)
    link = (CX > TRENCH_S) & (CX < inner) & (np.abs(CY) < TRENCH_Y)
    keep = ~(leg | link)
    for c in (REED, BELL):
        keep &= ~((np.abs(CX) < 280) & (np.abs(CY - c[1]) < 340))
    for bx, by in burrows():
        d = np.hypot(X - bx, Y - by)
        cell = np.minimum(np.minimum(d[:-1, :-1], d[1:, :-1]), np.minimum(d[:-1, 1:], d[1:, 1:]))
        size = np.maximum((xs[1:] - xs[:-1])[:, None], (yl[1:] - yl[:-1])[None])
        keep &= cell > 132
    i, j = np.where(keep)
    a = np.stack([np.stack([i, i, i + 1], 1), np.stack([i, i + 1, i + 1], 1)], 1).reshape(-1, 3)
    b = np.stack([np.stack([j, j + 1, j + 1], 1), np.stack([j, j + 1, j], 1)], 1).reshape(-1, 3)
    p = g[a, b]
    m.add(p, n[a, b], "M_Salt", (0, 1, 0.5, 1), uv=p[..., :2] / 100)


@model
def Dune(m):
    """Collision for the ridge only. Never drawn."""
    x, y = np.arange(7700, 10301, 100), np.arange(-7700, 1801, 100)
    X, Y = np.meshgrid(x, y, indexing="ij")
    m.sheet(np.stack([X, Y, ridge(X, Y) - 3], -1), "M_Salt", flip=False, normals=np.tile([0.0, 0, 1], X.shape + (1,)))


def fin(m, x, y, sx, sy, h, pitch, yaw, roll, seed, slot="M_Rock", rows=None, cols=None, base=-90):
    """A stack of leaning basalt slabs. They share one lean, split along the long side and break off at different heights."""
    q = np.random.default_rng(seed * 31 + 5)
    long, short = max(sx, sy), min(sx, sy)
    turn = rot(0, yaw + (0 if sx >= sy else 90))
    n = 2 if long < 420 else 3 if long < 700 else 4
    # The tallest slab stands off centre and its neighbours step down from it.
    peak, side = q.uniform(0.25, 0.75), q.choice([-1, 1])
    for k in range(n):
        u = (k + 0.5) / n
        high = h * (1 - 0.62 * abs(u - peak) ** 0.8) * q.uniform(0.86, 1.06)
        c = np.array([(u - 0.5) * long * 0.92, q.uniform(-0.12, 0.12) * short, 0]) @ turn
        slab(m, x + c[0], y + c[1], long / n * 1.55, short * q.uniform(0.78, 1.0), high, pitch * 0.4, yaw + (0 if sx >= sy else 90) + q.uniform(-9, 9), roll * 0.6, side * q.uniform(0.55, 1.0),
             seed + k * 3.7, slot, rows, max(24, int((cols or 40) * 0.8)), base)


def slab(m, x, y, sx, sy, h, pitch, yaw, roll, slant, seed, slot, rows, cols, base):
    rows = rows or max(16, int(h / 24))
    q = np.random.default_rng(int(seed * 10))
    turn = rot(pitch, yaw, roll)
    ang = np.linspace(0, 2 * np.pi, cols, endpoint=False)
    # Rounded box outline, evenly spaced.
    c, s = np.cos(ang), np.sin(ang)
    k = 1 / (np.abs(c) ** 5 + np.abs(s) ** 5) ** (1 / 5)
    out = np.stack([c * k * sx / 2, s * k * sy / 2], -1)
    t = np.linspace(0, 1, rows)
    # Plates: long runs of the outline share one height and one offset.
    plate = np.stack([out[:, 0] / 90 + seed, out[:, 1] / 120, np.zeros(cols)], -1)
    step = np.round(noise3(plate, 31) * 5) / 5
    # One end of the crest is high and the other has sheared away.
    top = np.clip(0.80 + 0.24 * slant * out[:, 0] / (sx / 2) + 0.20 * (step - 0.5) + 0.10 * noise3(plate * 4, 32), 0.3, 1.1)
    g = np.zeros((rows, cols, 3))
    for r in range(rows):
        tt = np.minimum(t[r], top)
        z = tt * h
        p = np.stack([out[:, 0], out[:, 1], np.zeros(cols)], -1)
        lean = np.stack([slant * 0.20 * z, 0.05 * z * np.sin(seed), z], -1)
        groove = fbm(np.stack([out[:, 0] / 34, out[:, 1] / 34, z / 420 + seed], -1), 4, 33, ridged=True)
        big = fbm(np.stack([out[:, 0] / 190, out[:, 1] / 190, z / 210 + seed], -1), 3, 34)
        ledge = np.round(fbm(np.stack([out[:, 0] / 150, out[:, 1] / 150, z / 95 + seed], -1), 2, 35) * 6) / 6
        taper = 1 - 0.50 * tt ** 1.6 - 0.12 * step * tt
        rad = taper * (0.80 + 0.30 * (big - 0.5) * 2 * 0.6 + 0.26 * (groove - 0.5) + 0.22 * (ledge - 0.5)) + 0.16 * (1 - tt) ** 6
        g[r] = p * rad[:, None] + lean
        g[r, :, 2] += (big - 0.5) * 30 * tt
    apex = g[-1].mean(0)
    for f in (0.66, 0.33, 0.0):
        ring = apex + (g[rows - 1] - apex) * f
        ring[:, 2] = g[rows - 1, :, 2] * f + (g[rows - 1, :, 2].max() * 0.93) * (1 - f) + (0 if f == 0 else 14) * (noise3(ring / 25, 36) - 0.5)
        g = np.concatenate([g, ring[None]])
    g = g @ turn + [x, y, 0]
    g[..., 2] += base
    wear = np.clip(np.gradient(np.gradient(np.linalg.norm(g - g.mean(1, keepdims=True), axis=-1), axis=1), axis=1) * -0.09, 0, 1)
    color = np.stack([wear, np.clip(0.55 + (g[..., 2]) / 260, 0.35, 1), np.full(wear.shape, q.random()), np.ones(wear.shape)], -1)
    # Facet the big planes, keep the grooves soft.
    probe = Mesh()
    probe.sheet(g, slot, color, close=True)
    p, n, uv, c4, s4 = probe.parts[0]
    face = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    # The grid winds one way throughout, so one sign puts every face outward.
    face = unit(face * np.sign(((p.mean(1) - g.reshape(-1, 3).mean(0)) * face).sum()))
    n = n * np.sign((n * face[:, None]).sum())
    mixed = n * 0.35 + face[:, None] * 0.65
    mixed = np.where((mixed * face[:, None]).sum(-1, keepdims=True) > 0.05, mixed, face[:, None])
    m.add(p, mixed, slot, c4, face=face)


FINS = [
    # Rock screen in front of Bell. The only way round is past its east end.
    (1000, 1330, 260, 470, 760, 9, 14, 7), (1150, 1710, 240, 460, 880, 11, 8, -6), (1250, 2080, 260, 460, 1020, 8, 4, 9),
    (1310, 2440, 240, 440, 860, 13, -4, 6), (1330, 2790, 230, 400, 700, 10, -10, 8),
    # East wall of the bend.
    (300, 3950, 700, 320, 900, 0, 12, -8), (1100, 4330, 800, 360, 1100, 4, -6, -7), (2100, 4500, 900, 380, 950, 0, -14, -9),
    # Split ridge between the two approaches.
    (1900, 620, 900, 300, 640, 6, 18, 8), (2900, 900, 1000, 340, 820, -5, 8, -10), (4100, 1250, 1100, 380, 700, 7, 14, 9), (1500, -20, 260, 220, 330, 10, 32, 10),
    # The cleft Bell's runners come through, and the wall that hides their burrows.
    (3950, 1750, 420, 520, 760, 5, 6, 6), (3960, 2230, 440, 560, 980, 4, -5, -5), (3990, 2720, 420, 560, 1120, 6, 4, 5), (4000, 3130, 400, 480, 900, 3, 0, 3),
    (4020, 3990, 460, 560, 1150, 5, 8, -5), (4300, 4480, 760, 520, 1000, 0, 20, -6), (3300, 4500, 760, 400, 820, 3, -8, -7),
    (5000, 2350, 900, 420, 780, 4, 12, 7), (6350, 3300, 420, 900, 820, -6, 4, 6), (5600, 4500, 1100, 480, 900, 2, -6, -8),
]


@model
def Rock(m):
    for i, f in enumerate(FINS):
        fin(m, *f, seed=100 + i * 7)
        # Smaller splinters crowd the foot of each one, inside its own outline.
        x, y, sx, sy, h = f[:5]
        for k in range(3):
            a = R.uniform(0, 2 * np.pi)
            d = np.array([np.cos(a) * sx * 0.40, np.sin(a) * sy * 0.40]) @ rot(0, f[6])[:2, :2]
            fin(m, x + d[0], y + d[1], sx * 0.28, sy * 0.26, h * R.uniform(0.25, 0.55), R.uniform(-12, 12), R.uniform(0, 90), R.uniform(-12, 12), 900 + i * 13 + k, rows=16, cols=24)


@model
def RockFar(m):
    q = np.random.default_rng(808)
    for i in range(34):
        x, y = q.uniform(5200, 24000), q.choice([-1, 1]) * q.uniform(4400, 16000) - 1200
        fin(m, x, y, q.uniform(300, 1000), q.uniform(200, 420), q.uniform(350, 1300), q.uniform(-20, 20), q.uniform(0, 180), q.uniform(-20, 20), 300 + i, rows=22, cols=36, base=-120)
    for i in range(11):
        fin(m, q.uniform(-7000, -3000), q.uniform(-7000, 7000), 420, 260, q.uniform(260, 620), q.uniform(-18, 18), q.uniform(0, 180), q.uniform(-18, 18), 400 + i, rows=18, cols=30)
    # Shoulders either side of the fan ridge's saddle.
    for i, (x, y, h) in enumerate(((9050, -4100, 700), (9250, -4900, 980), (8950, -5800, 620), (9300, -6700, 880), (9150, -1300, 760), (9000, -450, 1020), (9300, 450, 800), (8900, 1300, 640))):
        fin(m, x, y, 420, 760, h, q.uniform(4, 14), q.uniform(-12, 12), q.uniform(-8, 8), 500 + i, rows=26, cols=44, base=-120)


@model
def Rubble(m):
    q = np.random.default_rng(12)
    kinds = []
    for i in range(7):
        k = Mesh()
        th, ph = np.linspace(0, np.pi, 8), np.linspace(0, 2 * np.pi, 11, endpoint=False)
        T, F = np.meshgrid(th, ph, indexing="ij")
        d = np.stack([np.sin(T) * np.cos(F), np.sin(T) * np.sin(F), np.cos(T)], -1)
        r = 0.55 + 0.75 * noise3(d * 1.6 + i * 9, 40)
        cut = np.round(noise3(d * 2.4 + i * 5, 41) * 3) / 3
        k.sheet(d * (r * (0.75 + 0.35 * cut))[..., None] * [1.2, 0.9, 0.65], "M_Rock", (0.1, 0.8, q.random(), 1), close=True)
        kinds.append(k)

    def drop(x, y, s, slot):
        k = kinds[q.integers(7)]
        k.slots = [slot]
        m.join(k, rot(q.uniform(-25, 25), q.uniform(0, 360), q.uniform(-25, 25)), (x, y, float(ground_height(x, y)) + s * 0.12), s)

    for f in FINS:
        x, y, sx, sy, h = f[:5]
        for _ in range(26):
            a = q.uniform(0, 2 * np.pi)
            e = 0.5 + abs(q.normal(0, 0.16))
            d = np.array([np.cos(a) * sx * e, np.sin(a) * sy * e]) @ rot(0, f[6])[:2, :2]
            drop(x + d[0], y + d[1], min(q.uniform(5, 26), 60 * abs(q.normal(0, 0.5)) + 5), "M_Rock")
    for _ in range(520):
        x, y = q.uniform(450, 7600), q.uniform(-4800, 1000)
        if abs(y - REED[1]) < 700 and x < 1500:
            continue
        drop(x, y, 4 + 13 * q.random() ** 3, "M_Rock" if q.random() < 0.45 else "M_SaltChunk")
    # Dark basalt breaks through the crust in low shoals, thick in the middle and gone at the edge.
    for _ in range(46):
        cx, cy = q.uniform(500, 9000), q.uniform(-6800, 3000)
        if np.hypot(cx - 200, abs(cy) - 2250) < 1100:
            continue
        turn, long = q.uniform(0, np.pi), q.uniform(150, 420)
        for _ in range(int(long / 5)):
            a, e = q.normal(0, 0.42), q.normal(0, 0.16)
            x, y = cx + long * (a * np.cos(turn) - e * np.sin(turn)), cy + long * (a * np.sin(turn) + e * np.cos(turn))
            drop(x, y, max(3.0, q.uniform(7, 23) * np.exp(-(a * a * 2.4 + e * e * 12))), "M_Rock")
    for _ in range(130):
        # Pressure plates of salt, heaved up at an angle.
        x, y = q.uniform(700, 9000), q.uniform(-6500, -3000) if q.random() < 0.6 else q.uniform(-1200, 200)
        s = q.uniform(18, 70)
        w = q.uniform(0.6, 1.3) * s
        m.prism([(-w, -s * 0.5), (w * 0.7, -s * 0.6), (w, s * 0.2), (w * 0.1, s * 0.7), (-w * 0.9, s * 0.3)], -4, 4, "M_SaltChunk", 2, 1.4, m=rot(q.uniform(8, 26), q.uniform(0, 360), q.uniform(-10, 10)), at=np.array([x, y, 2.0]))


def erode(Z, cell, drops=9000, rounds=26, steps=60, seed=1):
    """Rain. Drops run downhill, cut where they are fast and settle where they slow, which leaves branching ridges."""
    q = np.random.default_rng(seed)
    z = (Z / cell).ravel().copy()
    n0, n1 = Z.shape
    for _ in range(rounds):
        x, y = q.uniform(1, n0 - 3, drops), q.uniform(1, n1 - 3, drops)
        vx, vy, speed, water, load = np.zeros(drops), np.zeros(drops), np.ones(drops), np.ones(drops), np.zeros(drops)
        for _ in range(steps):
            i, j = x.astype(int), y.astype(int)
            u, v, k = x - i, y - j, i * n1 + j
            a, b, c, d = z[k], z[k + 1], z[k + n1], z[k + n1 + 1]
            gx, gy = (c - a) * (1 - v) + (d - b) * v, (b - a) * (1 - u) + (d - c) * u
            old = (a * (1 - v) + b * v) * (1 - u) + (c * (1 - v) + d * v) * u
            vx, vy = vx * 0.12 - gx * 0.88, vy * 0.12 - gy * 0.88
            size = np.maximum(np.hypot(vx, vy), 1e-6)
            vx, vy = vx / size, vy / size
            x, y = np.clip(x + vx, 1, n0 - 3), np.clip(y + vy, 1, n1 - 3)
            i2, j2 = x.astype(int), y.astype(int)
            u2, v2, k2 = x - i2, y - j2, i2 * n1 + j2
            new = (z[k2] * (1 - v2) + z[k2 + 1] * v2) * (1 - u2) + (z[k2 + n1] * (1 - v2) + z[k2 + n1 + 1] * v2) * u2
            fall = new - old
            room = np.maximum(-fall, 0.01) * speed * water * 5
            settle = np.where(fall > 0, np.minimum(fall, load), np.where(load > room, (load - room) * 0.25, -np.minimum((room - load) * 0.22, np.maximum(-fall, 0))))
            load = load - settle
            change = np.zeros(z.size)
            for kk, w in ((k, (1 - u) * (1 - v)), (k + 1, (1 - u) * v), (k + n1, u * (1 - v)), (k + n1 + 1, u * v)):
                change += np.bincount(kk, settle * w * 0.5, z.size)
            # Many drops meet in a gully. Together they may move no more than a sliver at a time.
            z += np.clip(change, -0.035, 0.035)
            speed = np.sqrt(np.clip(speed ** 2 - fall * 3, 0.01, 9))
            water *= 0.975
    return z.reshape(Z.shape) * cell


@model
def Peaks(m):
    step = 190.0
    x, y = np.arange(26000, 72001, step), np.arange(-52000, 52001, step)
    X, Y = np.meshgrid(x, y, indexing="ij")
    p = np.stack([X, Y, np.zeros_like(X)], -1)
    edge = smooth(X, 26500, 38000) * (1 - smooth(X, 60000, 71500)) * (1 - smooth(np.abs(Y), 38000, 51000))
    bend = np.stack([fbm(p / 9000 + 3, 3, 63), fbm(p / 9000 + 9, 3, 64), np.zeros_like(X)], -1) - 0.5
    crag, big = fbm(p / 5200 + bend * 1.3, 6, 60, ridged=True), fbm(p / 14000 + bend * 0.6, 4, 61)
    Z = edge * (400 + big ** 1.6 * 4200 * (0.30 + 1.15 * crag ** 1.5))
    # One mountain on a wide foot, split from the summit down by a single straight cut.
    c = np.array([41500, 1500])
    # Ribs run out from the summit and fork on the way down.
    turn = np.arctan2(Y - c[1], (X - c[0]) * 0.92)
    d0 = np.hypot((X - c[0]) * 0.92, Y - c[1])
    rib = fbm(np.stack([np.cos(turn) * 2.6 + bend[..., 0], np.sin(turn) * 2.6 + bend[..., 1], d0 / 16000], -1), 5, 68, ridged=True)
    skew = (crag - 0.45) * 3800 + bend[..., 0] * 4500 - (rib - 0.5) * 7000
    d = np.hypot((X - c[0]) * 0.92, Y - c[1])
    foot = np.clip(1 - np.maximum(d + skew * np.clip(d / 5000, 0, 1), 0) / 15000, 0, 1)
    Z += edge * (4200 * foot ** 1.6 + 7200 * foot ** 4.2) * (0.86 + 0.28 * rib)
    Z = erode(Z, step)
    line = Y - c[1] - (X - c[0]) * 0.05 + (fbm(p / 1500, 3, 67) - 0.5) * 260
    wide = 130 + 0.085 * np.maximum(0, Z - 3600)
    cut = np.exp(-(np.abs(line) / wide) ** 2.4) * (np.abs(X - c[0]) < 5200)
    # Each half ends in a blade that leans away from the cut.
    blade = np.exp(-np.abs(np.abs(line) - 620) / 420) * np.exp(-((X - c[0]) / 1300) ** 2)
    Z += blade * np.where(line < 0, 1700, 900) * (0.55 + 0.6 * crag)
    Z -= cut * np.maximum(0, Z - 3900) * 0.94
    Z -= 260
    dx, dy = np.gradient(Z, step)
    hollow = np.clip(0.62 - (np.gradient(dx, axis=0) + np.gradient(dy, axis=1)) * 1.3, 0.25, 1)
    m.sheet(np.stack([X, Y, Z], -1), "M_Peaks", np.stack([np.zeros_like(Z), hollow, big, np.ones_like(Z)], -1), face=(0, 0, 1))


@model
def SkyDome(m):
    el, az = np.radians(np.linspace(90, -4, 49)), np.radians(np.linspace(0, 360, 145))
    E, A = np.meshgrid(el, az, indexing="ij")
    d = np.stack([np.cos(E) * np.cos(A), np.cos(E) * np.sin(A), np.sin(E)], -1)
    uv = np.stack([A / (2 * np.pi), (np.pi / 2 - E) / np.radians(94)], -1)
    m.sheet(d * 400000, "M_Sky", normals=-d, uv=uv)


@model
def CloudDome(m):
    el, az = np.radians(np.linspace(70, 3, 30)), np.radians(np.linspace(0, 360, 97))
    E, A = np.meshgrid(el, az, indexing="ij")
    d = np.stack([np.cos(E) * np.cos(A), np.cos(E) * np.sin(A), np.sin(E)], -1)
    fade = smooth(np.degrees(E), 3, 11) * (1 - smooth(np.degrees(E), 38, 66))
    m.sheet(d * 62000, "M_CloudLayer", np.stack([fade * 0, fade * 0 + 1, fade * 0, fade], -1), normals=-d, uv=d[..., :2] / (d[..., 2:] + 0.22) * 0.55)


# Craft. One unit is a centimetre, seen from hundreds of metres.

@model
def Tug(m):
    P, S = "M_Hull", "M_Steel"
    m.prism([(-900, -200), (700, -230), (1050, -60), (1000, 130), (560, 210), (-900, 230)], -260, 260, P, 1, 18, taper=0.86)
    m.box((250, -170, 180), (720, 170, 420), P, 22)
    m.box((640, -150, 300), (730, 150, 370), "M_Lamp", 5)
    m.box((-760, -210, 210), (180, 210, 300), S, 14)
    for s in (-1, 1):
        m.lathe([(-1250, 0), (-1230, 120), (-1100, 190), (-300, 210), (260, 150), (330, 60), (330, 0)], P, 24, at=(-120, s * 470, -20), wear=0.2)
        m.lathe([(-1262, 0), (-1250, 105)], "M_Exhaust", 20, at=(-120, s * 470, -20))
        m.box((-620, s * 230, -50), (-60, s * 330, 60), S, 14)
        m.box((-1150, s * 250, 20), (-860, s * 270, 420), P, 8)
        m.block((-120 + 250, s * 690, -20), (40, 24, 24), "M_NavLight", 3)
    for k in range(7):
        m.box((-700 + k * 120, -262, -120 + 30 * (k % 2)), (-620 + k * 120, 262, 120), S, 8)
    for a, b in (((-900, 0, -120), (-1700, 0, -420)), ((-900, 150, -120), (-1700, 0, -420)), ((-900, -150, -120), (-1700, 0, -420))):
        m.rod(a, b, 9, S, 6)
    m.box((-1850, -110, -520), (-1650, 110, -360), S, 14)


@model
def Transport(m):
    P, S = "M_Hull", "M_Steel"
    m.prism([(-2300, -330), (1900, -380), (2500, -170), (2380, 140), (1500, 400), (-2100, 430), (-2450, 100)], -480, 480, P, 1, 40, taper=0.82)
    m.box((1450, -260, 330), (2060, 260, 560), P, 30)
    m.box((1990, -220, 440), (2075, 220, 510), "M_Lamp", 6)
    for k in range(6):
        x = -1900 + k * 520
        m.box((x, -560, -330), (x + 440, 560, 250), P if k % 2 else S, 26)
        m.box((x + 60, -575, -40), (x + 380, 575, 10), "M_Lamp" if k in (1, 4) else S, 6)
    for s in (-1, 1):
        for x, z in ((-1700, 330), (900, 330)):
            m.lathe([(-560, 0), (-540, 150), (-420, 230), (300, 250), (520, 180), (560, 0)], P, 22, at=(x, s * 820, z), wear=0.2)
            m.lathe([(-570, 0), (-560, 130)], "M_Exhaust", 18, at=(x, s * 820, z))
            m.box((x - 200, s * 480, z - 60), (x + 200, s * 640, z + 40), S, 14)
        m.block((400, s * 590, -80), (60, 40, 40), "M_NavLight", 4)
    m.box((-2300, -30, 400), (-1700, 30, 980), P, 16)
    m.block((-2200, 0, 1000), (50, 40, 40), "M_NavLight", 4)


# Fixtures

@model
def Rack(m):
    """Mounted on the south wall. X points into the room."""
    m.box((-8, -44, -52), (-3, 44, 48), "M_Petrol", 2)
    m.box((-3, -46, -56), (4, 46, -48), "M_Steel", 1.5)
    m.box((-3, -46, 44), (6, 46, 50), "M_Steel", 1.5)
    for y in (-46, 40):
        m.box((-6, y, -56), (5, y + 6, 50), "M_Steel", 1.4)
    for y in (-20, 16):
        m.box((-3, y - 2.5, -10), (17, y + 2.5, -6.5), "M_Steel", 0.8)
        m.box((14, y - 2.5, -10), (17, y + 2.5, 0), "M_Steel", 0.8)
    # Supply bin: the stock that a working bunker keeps full.
    m.box((-3, -40, -46), (15, 40, -26), "M_Petrol", 1.6)
    m.box((14.5, -36, -43), (16, 36, -39), "M_Steel", 0.5)
    for k in range(9):
        m.box((0, -35 + k * 8, -30), (11, -29.5 + k * 8, -20 - R.uniform(0, 3)), "M_Steel" if k % 3 else "M_Copper", 0.7)
    m.box((-2.6, -38, 30), (-1, 38, 40), "M_Saffron", 0.4)
    m.box((4, 34, 32), (7.5, 40, 38), "M_Lamp", 0.6)


@model
def Switch(m):
    m.box((-8, -19, -26), (0, 19, 26), "M_Petrol", 2)
    m.box((0, -15, -22), (4, 15, 22), "M_Steel", 1.6)
    m.lathe([(4, 0), (4, 7), (6, 7.4), (7, 6), (7, 0)], "M_Steel", 20, at=(0, 0, 13))
    m.rod((4, 0, -9), (13, 0, -4), 2.0, "M_Saffron", 12)
    m.rod((3, -6, -9), (3, 6, -9), 3, "M_Steel", 12)
    m.tube(np.array([[-2, 8, 26], [-2, 8, 44], [-4, 12, 70], [-6, 12, 96]]), 1.6, "M_Rubber", 8)


@model
def Breach(m):
    """A ragged hot edge around the 70 cm hole. Slot 0 glows with the weld."""
    for side in range(4):
        turn = np.array([[1, 0, 0], *np.round(rot(0, 0, side * 90))[1:]])
        ys = np.linspace(-37, 37, 16)
        g = []
        for y in ys:
            bite = 33 + 4.5 * R.random()
            g.append([[-15, y, 38], [-11, y, bite], [0, y, bite - 1.5 * R.random()], [11, y, bite], [15, y, 38]])
        m.sheet(np.array(g), "M_Weld", (0.6, 1, 0.5, 1), m=turn, face=(0, 0, -1))
    for k in range(10):
        a = R.uniform(0, 2 * np.pi)
        at = np.array([R.uniform(-8, 8), np.clip(np.cos(a) * 52, -36, 36), np.clip(np.sin(a) * 52, -36, 36)])
        m.block(at, (R.uniform(10, 18), R.uniform(3, 8), R.uniform(2, 5)), "M_Rust", 0.8, (R.uniform(-30, 30), R.uniform(-60, 60), np.degrees(a)))


@model
def BreachStrip(m):
    """One of the closing strips. RFESeam stacks them."""
    h = 70 / 6 / 2
    m.box((-6, -35.5, -h + 0.2), (4, 35.5, h - 0.2), "M_Steel", 0.9)
    m.tube(np.stack([np.full(40, 4.0), np.linspace(-35, 35, 40), np.full(40, -h)], -1) + R.normal(0, 0.18, (40, 3)), 1.0, "M_Copper", 7, ripple=0.3, ripple_len=2.4)
    for y in (-30, 29):
        bolt(m, (4, y, 0.5), (1, 0, 0), 1.2)


@model
def BracePlate(m):
    m.prism([(-48, -36), (-36, -48), (36, -48), (48, -36), (48, 36), (36, 48), (-36, 48), (-48, 36)], -3.5, 3.5, "M_Petrol", 0, 1.8)
    for a in (-45, 45):
        m.block((4.6, 0, 0), (3, 10, 116), "M_Steel", 1, (0, 0, a))
    m.block((6, 0, 0), (5, 22, 22), "M_Steel", 1.4)
    stripe(m, -44, -8, -40, -24, 3.5, 1, 9, 2)
    for y in (-38, 38):
        for z in (-32, 32):
            bolt(m, (3.5, y, z), (1, 0, 0), 2)


# Chorus

@model
def Burrow(m):
    a = np.linspace(0, 2 * np.pi, 49)
    ring = np.stack([np.cos(a), np.sin(a)], -1)
    rough = noise3(np.stack([ring[:, 0] * 3, ring[:, 1] * 3, a * 0], -1), 70)
    rough[-1] = rough[0]
    rows = []
    for r, z in ((236, -3), (205, 1), (176, 5 ), (152, 9), (138, 7), (129, 0), (124, -20), (119, -70), (116, -150), (112, -330)):
        rr = r + (rough - 0.5) * (34 if r > 140 else 8)
        rows.append(np.column_stack([ring * rr[:, None], z + (rough - 0.5) * (7 if 0 < z else 0)]))
    m.sheet(np.array(rows[:6]), "M_Salt", face=(0, 0, 1))
    dark = np.stack([np.zeros((5, 49)), np.linspace(0.9, 0.05, 5)[:, None] * np.ones((1, 49)), np.full((5, 49), 0.5), np.ones((5, 49))], -1)
    shaft = np.array(rows[5:])
    m.sheet(shaft, "M_SaltChunk", dark, normals=unit(-shaft * [1, 1, 0]))
    m.rod((0, 0, -332), (0, 0, -326), 130, "M_Rock", 24)


@model
def BurrowPlate(m):
    """A sixth of the lid. Hinged at the origin and reaching inward along -X."""
    r = 130.0
    half = np.tan(np.radians(30)) * r - 1.2
    poly = [(2, -half), (2, half), (-r * 0.5, half * 0.5), (-r + 4, 1.6), (-r + 4, -1.6), (-r * 0.55, -half * 0.45)]
    m.prism(poly, -9, 2.2, "M_SaltChunk", 2, 2.2, tint=0.5)
    m.prism([(-8, -half * 0.8), (-8, half * 0.8), (-r * 0.7, half * 0.2), (-r * 0.7, -half * 0.2)], -17, -8, "M_Rock", 2, 3)


def shell_loft(m, stations, seg=28, slot="M_Shell", at=(0, 0, 0), basis=np.eye(3), rough=0.5, seed=0):
    """stations: x, half width, top, bottom, keel sharpness."""
    st = np.array(stations, float)
    t = np.linspace(0, len(st) - 1, (len(st) - 1) * 5 + 1)
    s = np.stack([np.interp(t, np.arange(len(st)), st[:, k]) for k in range(st.shape[1])], -1)
    for k in range(1, s.shape[1]):
        s[1:-1, k] = (s[:-2, k] + 2 * s[1:-1, k] + s[2:, k]) / 4
    a = np.linspace(0, 2 * np.pi, seg, endpoint=False)
    rings, cols = [], []
    for x, w, top, bottom, sharp in s:
        c, q = np.cos(a), np.sin(a)
        y = np.sign(c) * np.abs(c) ** (1 / sharp) * w
        z = np.where(q > 0, np.abs(q) ** sharp * top, -np.abs(q) ** 0.9 * bottom)
        rings.append(np.stack([np.full(seg, x), y, z], -1))
        cols.append(np.stack([np.clip(np.abs(q) ** 14, 0, 1) * 0.8, 0.55 + 0.45 * (q > -0.3), np.full(seg, 0.5), np.ones(seg)], -1))
    m.loft(rings, slot, np.array(cols), basis, at)


@model
def SkirlBody(m):
    """Origin is the middle of the chest. The sail hinges just behind it."""
    shell_loft(m, [(-66, 3, 3, 3, 1), (-52, 11, 9, 7, 1.1), (-28, 17, 17, 12, 1.2), (2, 22, 24, 16, 1.35), (30, 19, 19, 14, 1.4), (48, 10, 11, 9, 1.2)])
    # Plates over the back, each lifting at its rear edge.
    for x, w, l, z in ((22, 20, 40, 17), (-4, 21, 36, 20), (-30, 16, 34, 14), (-50, 10, 26, 8)):
        shell_loft(m, [(-l * 0.5, w * 1.02, 6.5, 0.5, 1.2), (0, w * 0.95, 8, 1, 1.3), (l * 0.42, w * 0.6, 4, 1, 1.2), (l * 0.5, 1, 1, 1, 1)], 20, at=(x, 0, z - 2), basis=rot(-9, 0, 0))
    # The long wedge of a head, low and forward, with mandibles.
    shell_loft(m, [(-20, 12, 10, 9, 1.2), (0, 14, 12, 9, 1.35), (24, 9, 8, 6, 1.3), (54, 2.6, 3, 2, 1.1), (72, 0.3, 0.3, 0.3, 1)], at=(50, 0, -2), basis=rot(-19, 0, 0))
    for s in (-1, 1):
        p = np.array([[58, s * 9, -11], [74, s * 13, -20], [92, s * 10, -30], [106, s * 3, -36]])
        m.tube(p, [3.4, 3.0, 2.0, 0.3], "M_Shell", 8)
        # Eyes in a slit, and the seams that carry the glow.
        m.tube(np.array([[60, s * 11.2, 1.5], [70, s * 10.6, -2.4], [82, s * 7.6, -7.2]]), [1.1, 1.5, 0.4], "M_Coral", 8)
        m.tube(np.array([[-44, s * 13.6, 2], [-22, s * 18.4, 3], [4, s * 21.4, 3.5], [30, s * 19, 2]]), [0.4, 1.2, 1.4, 0.4], "M_Coral", 6)
        for x, r in ((34, 7), (-26, 6.6)):
            m.lathe([(-8, 0), (-7, r * 0.8), (0, r), (6, r * 0.7), (8, 0)], "M_Shell", 14, frame((0, s, 0)), (x, s * 15, 2))
    # Ribs along the flanks and a comb of short horns down the spine break the outline.
    for k, x in enumerate(np.linspace(-50, 36, 9)):
        w = np.interp(x, [-52, -28, 2, 30, 48], [9, 17, 24, 19, 11])
        for s in (-1, 1):
            m.tube(curve([(x + 5, s * w * 0.55, 12), (x, s * w * 1.02, 4), (x - 7, s * w * 0.72, -9)], 9), [0.5, 1.5, 2.0, 2.1, 2.0, 1.8, 1.4, 0.9, 0.3], "M_Shell", 6)
        if x < -14 or x > 8:
            m.tube(curve([(x, 0, 15), (x - 5, 0, 23), (x - 15, 0, 28 + 3 * (k % 2))], 7), np.linspace(2.4, 0.2, 7), "M_Shell", 6)
    # The pale hinge. It is the weak spot, so it has to read at range.
    m.lathe([(-13, 0), (-12, 5), (-7, 7.4), (7, 7.4), (12, 5), (13, 0)], "M_Hinge", 20, frame((0, 1, 0)), (-9, 0, 25))
    for s in (-1, 1):
        m.lathe([(-2.5, 0), (-2.5, 9), (0, 10), (2.5, 9), (2.5, 0)], "M_Shell", 20, frame((0, 1, 0)), (-9, s * 13.5, 25))
    for k in range(5):
        x = -58 - k * 9
        m.lathe([(-6, 0), (-5, 4 - k * 0.6), (4, 5 - k * 0.7), (6, 0)], "M_Shell", 12, rot(-10 - k * 9, 0, 0), (x, 0, 1 - k * 1.4 - k * k * 0.5))
    # Raw meat under the plates, teeth in the wedge, and what runs out of it.
    art_mire.lump(m, (2, 0, -9), (44, 15, 13), "M_Flesh", 4, 20, 14, 0.3)
    for s in (-1, 1):
        for k in range(5):
            art_mire.tooth(m, (72 + k * 7.5, s * (10 - k * 1.5), -9 - k * 3.4), (0.3, s * 0.1, -1), 10 - k * 0.8, 1.3)
    art_mire.goo(m, [((102, 3, -34), 34, 1.6), ((88, -9, -26), 24, 1.3), ((72, 9, -18), 30, 1.4), ((10, 6, -20), 26, 1.5), ((-22, -7, -16), 32, 1.4)], 7)


def limb(m, length, stations, spur):
    st = np.array(stations, float)
    t = np.linspace(0, 1, 22)
    r = np.interp(t, st[:, 0], st[:, 1])
    a = np.linspace(0, 2 * np.pi, 14, endpoint=False)
    rings = [np.stack([np.full(14, x * length), np.cos(a) * w * 0.62, np.sin(a) * w * (1 + 0.35 * (np.sin(a) > 0.8))], -1) for x, w in zip(t, r)]
    m.loft(rings, "M_Shell", (0.15, 1, 0.5, 1))
    for x, s in spur:
        m.solid([(x * length - 7, -1.4, s * 3), (x * length + 5, -1.4, s * 3), (x * length + 5, 1.4, s * 3), (x * length - 7, 1.4, s * 3), (x * length - 12, 0, s * 13)],
                [(0, 1, 2, 3), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], "M_Shell", 0.3)


@model
def SkirlThigh(m):
    limb(m, 74, [(0, 6.5), (0.1, 8), (0.35, 9), (0.75, 5), (0.94, 5.6), (1, 4)], ((0.7, 1),))


@model
def SkirlShin(m):
    limb(m, 118, [(0, 4.6), (0.06, 6.4), (0.2, 6.6), (0.55, 3.4), (0.85, 1.9), (1, 0.35)], ((0.12, 1), (0.34, 1)))


@model
def SailPleat(m):
    """One fold of the sail, 100 cm tall. Slot 0 is the membrane. Vertex alpha marks the veins."""
    half = np.tan(np.radians(9.7))
    t, u = np.linspace(0.03, 1, 26), np.linspace(-1, 1, 13)
    T, U = np.meshgrid(t, u, indexing="ij")
    scallop = 1 - 0.13 * np.cos(U * np.pi / 2) * smooth(T, 0.72, 1)
    notch = 0.060 * noise3(np.stack([U * 4, T * 0, T * 0 + 2], -1), 71) * smooth(T, 0.86, 1)
    z = 100 * T * scallop - 100 * notch
    y = 100 * T * half * U
    x = 5.5 * T * (1 - np.abs(U)) - 9 * T ** 2 + 1.0 * np.sin(T * 9 + U * 3) * T
    vein = np.maximum(np.exp(-(U / 0.10) ** 2), np.exp(-((np.abs(U) - 0.97) / 0.06) ** 2))
    branch = np.exp(-(((np.abs(U) - ((T * 7.0) % 1) * 0.95) / 0.09) ** 2)) * 0.55
    col = np.stack([smooth(T, 0.74, 1), 0.35 + 0.65 * T, np.full_like(T, 0.5), np.maximum(vein, branch)], -1)
    g = np.stack([x, y, z], -1)
    m.sheet(g, "M_Sail", col, uv=np.stack([U * 0.5 + 0.5, T], -1))
    k = 14
    spine = np.stack([np.interp(np.linspace(0.02, 0.95, k), t, x[:, 6]) + 0.4, np.zeros(k), np.interp(np.linspace(0.02, 0.95, k), t, z[:, 6])], -1)
    m.tube(spine, np.linspace(1.5, 0.3, k), "M_Shell", 6)


@model
def Spitter(m):
    """A rooted throat. The muzzle is 215 cm up and faces +X."""
    up = frame((0, 0, 1), (1, 0, 0))
    a = np.linspace(0, 2 * np.pi, 30, endpoint=False)
    zs = np.linspace(-8, 206, 36)
    rad = np.interp(zs, [-8, 14, 46, 90, 128, 156, 182, 200, 206], [40, 30, 20, 15.5, 17, 25, 28, 21, 12])
    rings, cols = [], []
    for z, r in zip(zs, rad):
        tw = z * 0.012
        flute = 1 + 0.13 * np.cos(6 * (a + tw)) + 0.05 * np.cos(13 * a - z * 0.05)
        band = 1 + 0.05 * np.abs(np.sin(z * 0.16))
        rings.append(np.stack([np.cos(a) * r * flute * band + 7 * np.sin(z / 62), np.sin(a) * r * flute * band, np.full(30, z)], -1))
        cols.append(np.stack([np.clip(np.cos(6 * (a + tw)), 0, 1) * 0.5, 0.45 + 0.55 * (flute > 1), np.full(30, 0.5), np.ones(30)], -1))
    m.loft(rings, "M_Shell", np.array(cols))
    # Root claws.
    for k in range(6):
        d = np.array([np.cos(k * np.pi / 3 + 0.3), np.sin(k * np.pi / 3 + 0.3), 0])
        p = [d * 16 + [0, 0, 34], d * 38 + [0, 0, 40 - 5 * (k % 2)], d * 62 + [0, 0, 18], d * 76 + [0, 0, -10]]
        m.tube(np.array(p), [8, 7.5, 5, 1], "M_Shell", 10)
    # Hood plates round the head and the glowing throat.
    for k in range(5):
        ang = np.radians(-112 + k * 56 + 180)
        d = np.array([np.cos(ang), np.sin(ang), 0])
        shell_loft(m, [(-34, 1, 1, 1, 1), (-20, 11, 5, 1, 1.2), (6, 15, 7, 2, 1.3), (30, 9, 5, 1, 1.2), (46, 0.5, 0.5, 0.5, 1)], 16, at=np.array([0, 0, 172]) + d * 25, basis=np.array([unit(np.array([0, 0, 1]) + d * 0.18), np.cross((0, 0, 1), d) * -1, unit(d - np.array([0, 0, 0.18]))]))
    out = frame((1, 0, 0.12))
    m.lathe([(-10, 13), (6, 15), (18, 12.5), (26, 8.5), (30, 9.5), (33, 7), (30, 5), (10, 5)], "M_Shell", 20, out, (6, 0, 200), wear=0.3)
    m.lathe([(8, 0), (9, 4.8), (27, 5.2)], "M_Coral", 16, out, (6, 0, 200))
    for s in (-1, 1):
        m.tube(np.array([[22, s * 16, 150], [26, s * 13, 172], [22, s * 15, 192]]), [0.5, 1.8, 0.5], "M_Coral", 8)
    # Weak spot.
    m.lathe([(-11, 0), (-9, 9), (0, 12), (8, 9), (10, 0)], "M_Hinge", 18, frame((0, 1, 0)), (-6, 0, 212))
    for k, z in enumerate((52, 84, 118, 148)):
        art_mire.lump(m, (9 * (-1) ** k, 15 * (-1) ** (k // 2), z), (13, 13, 17), "M_Flesh", k, 16, 12, 0.3)
    art_mire.goo(m, [((38, 0, 196), 70, 2.4), ((32, 8, 194), 44, 1.8), ((30, -9, 192), 56, 1.8), ((20, 16, 150), 40, 1.6), ((-20, -14, 160), 60, 1.7)], 9)


@model
def Spike(m):
    m.lathe([(-42, 0), (-34, 1.6), (-6, 3.4), (4, 3.2), (34, 0)], "M_Shell", 8, wear=0.3)
    m.lathe([(-46, 0), (-30, 2.6), (-8, 3.9), (-4, 0)], "M_Coral", 8)
    for k in range(3):
        d = np.array([0, np.cos(k * 2.094), np.sin(k * 2.094)])
        m.tube(np.array([d * 3 + [2, 0, 0], d * 7 + [-10, 0, 0], d * 8 + [-26, 0, 0]]), [1.4, 1.0, 0.2], "M_Shell", 6)


# What the soldier carries. X forward, Y right, Z up. Aiming brings z 7.6 to the exact middle of the view.

def rail(m, x0, x1, z, half=1.5, slot="M_Steel"):
    m.box((x0, -half * 0.6, z - 0.9), (x1, half * 0.6, z), slot, 0.15)
    for x in np.arange(x0, x1 - 0.6, 1.15):
        m.box((x, -half, z - 0.15), (x + 0.68, half, z + 0.55), slot, 0.12)


@model
def Tine(m):
    P, S = "M_Petrol", "M_Steel"
    # Receiver, with shaped petrol covers over dark metal.
    m.prism([(-13, -3.6), (15, -3.6), (15, 3.0), (11, 4.2), (-10, 4.2), (-13, 2.6)], -2.3, 2.3, S, 1, 0.35)
    m.prism([(-12, 0.2), (-3, 0.2), (0, -1.6), (10, -1.6), (12, 0.4), (12, 3.0), (9.5, 4.6), (-9, 4.6), (-12, 2.8)], -2.85, 2.85, P, 1, 0.45)
    m.prism([(-9, -3.2), (3, -3.2), (1.5, -0.8), (-7.5, -0.8)], -2.6, 2.6, P, 1, 0.3)
    # Ejection port, bolt handle and pins on the right.
    m.box((0.5, 2.3, 0.8), (8.0, 3.0, 2.9), S, 0.2)
    m.box((1.2, 2.9, 1.1), (6.4, 3.12, 2.5), "M_Copper", 0.12)
    m.rod((8.6, 2.6, 2.2), (8.6, 5.0, 2.6), 0.55, S, 10)
    for x, z in ((-10, 1.2), (-5, -2.2), (10.4, 0.4), (12.6, -2.4)):
        for s in (-1, 1):
            m.rod((x, s * 2.5, z), (x, s * 3.05, z), 0.55, S, 10)
    # Stock with a ceramic cheek piece.
    m.prism([(-34, -9.0), (-31, -9.6), (-13, -3.4), (-13, 2.4), (-31, 2.0), (-34, 1.2)], -1.9, 1.9, S, 1, 0.5)
    m.prism([(-31, -1.6), (-15, 0.2), (-14, 3.2), (-30, 3.0)], -2.4, 2.4, P, 1, 0.5)
    m.box((-28, -1.7, 2.6), (-16, 1.7, 3.9), "M_Ceramic", 0.5)
    m.box((-35.6, -2.0, -9.4), (-33.8, 2.0, 1.4), "M_Rubber", 0.5)
    # Grip and guard.
    m.prism([(-7.0, -3.2), (-2.6, -3.2), (-5.2, -14.2), (-9.8, -13.6)], -1.55, 1.55, "M_Rubber", 1, 0.5)
    m.tube(np.array([[-2.6, 0, -3.6], [-2.4, 0, -6.4], [0.4, 0, -7.2], [2.2, 0, -6.2], [2.4, 0, -3.6]]), 0.42, S, 8)
    m.tube(np.array([[-0.4, 0, -3.6], [-0.2, 0, -5.0], [0.5, 0, -6.1]]), 0.36, S, 8)
    # Magazine well.
    m.prism([(0.4, -3.2), (7.6, -3.2), (7.6, -6.4), (0.4, -5.8)], -2.0, 2.0, S, 1, 0.35)
    # Handguard with cooling slots, then barrel and brake.
    m.prism([(-2.6, -2.7), (2.6, -2.7), (3.0, -0.6), (2.5, 2.4), (-2.5, 2.4), (-3.0, -0.6)], 15, 36, P, 0, 0.45)
    for x in np.arange(17, 34, 3.4):
        for s in (-1, 1):
            m.block((x + 1, s * 2.72, 0.9), (2.1, 0.5, 1.3), S, 0.12, (0, 0, s * 13))
    m.box((15.5, -1.7, -3.9), (33, 1.7, -2.5), "M_Rubber", 0.4)
    m.rod((14, 0, 0.6), (50, 0, 0.6), 0.95, S, 16)
    m.rod((36, 0, -1.3), (43, 0, -1.3), 0.7, S, 12)
    m.lathe([(0, 1.0), (0, 1.55), (0.5, 1.75), (2.0, 1.75), (2.1, 1.25), (2.9, 1.25), (3.0, 1.75), (4.4, 1.75), (4.5, 1.25), (5.3, 1.25), (5.4, 1.75), (6.8, 1.65), (7.0, 1.1), (6.0, 0.8)], S, 18, at=(49, 0, 0.6), wear=0.25)
    m.prism([(35.6, -2.2), (38.4, -1.8), (38.4, 2.6), (36.4, 4.6), (35.6, 4.6)], -1.9, 1.9, S, 1, 0.4)
    rail(m, -9, 34, 5.0)
    # Copper tuning fork front sight. The gap is the aim point.
    m.box((33.2, -1.9, 5.0), (36.4, 1.9, 6.0), "M_Copper", 0.3)
    for s in (-1, 1):
        m.prism([(s * 0.62, 5.8), (s * 1.75, 5.8), (s * 1.9, 7.4), (s * 1.5, 10.2), (s * 1.12, 10.4), (s * 1.0, 8.0), (s * 0.62, 7.0)], 34.2, 35.5, "M_Copper", 0, 0.14)
    # Low rear shoulders that frame the fork without covering it.
    m.box((-6.6, -1.9, 5.2), (-4.0, 1.9, 6.0), S, 0.2)
    for s in (-1, 1):
        m.prism([(s * 1.5, 5.8), (s * 2.1, 5.8), (s * 2.1, 7.0), (s * 1.75, 7.2)], -6.2, -4.6, S, 0, 0.14)
    m.box((-1.0, -2.96, 1.4), (6, -2.8, 2.4), "M_Ceramic", 0.06)


@model
def TineMagazine(m):
    """Placed at (4, 0, -9) in the rifle's space."""
    m.prism([(-3.3, 4.6), (3.3, 4.4), (4.6, -4.4), (3.8, -7.4), (-2.4, -8.0), (-2.8, -4.0)], -1.55, 1.55, "M_Steel", 1, 0.35)
    m.prism([(-2.0, 2.0), (2.4, 1.8), (3.4, -4.4), (-1.6, -5.0)], -1.75, 1.75, "M_Petrol", 1, 0.25)
    for s in (-1, 1):
        m.block((0.8, s * 1.8, -1.4), (0.8, 0.25, 4.6), "M_Copper", 0.08, (6, 0, 0))
    m.box((-3.0, -1.9, -8.8), (4.2, 1.9, -7.2), "M_Rubber", 0.4)


@model
def Kiln(m):
    P, S = "M_Petrol", "M_Steel"
    m.prism([(-18, -5.0), (12, -5.4), (15, -2.0), (15, 3.4), (10, 5.0), (-14, 5.0), (-18, 2.8)], -3.0, 3.0, S, 1, 0.5)
    m.prism([(-16, -1.6), (9, -2.2), (12, 0.6), (12, 3.6), (8, 5.4), (-13, 5.4), (-16, 3.4)], -3.6, 3.6, P, 1, 0.55)
    # Heat jacket. Its own slot glows as the tool overheats.
    m.lathe([(0, 2.6), (1, 3.4), (22, 3.4), (24, 2.8), (24, 1.8)], "M_Heat", 22, at=(14, 0, 1), wear=0.1)
    for a in np.arange(0, 360, 45):
        m.block(np.array([26, 0, 1]) + rot(roll=a)[2] * 3.7, (20, 1.1, 1.4), S, 0.25, (0, 0, a))
    for x in (15, 26, 37):
        m.lathe([(0, 3.2), (0, 4.4), (1.6, 4.4), (1.6, 3.2)], S, 22, at=(x, 0, 1), wear=0.3)
    m.lathe([(0, 2.2), (0, 2.8), (8, 3.2), (11, 4.2), (12, 4.2), (12, 3.2), (5, 2.2)], S, 22, at=(38, 0, 1), wear=0.35)
    m.lathe([(0, 0), (6, 2.0)], "M_Heat", 16, at=(39, 0, 1))
    # Twin fuel bottles under the arm.
    for s in (-1, 1):
        m.lathe([(-9, 0), (-8.4, 1.8), (-7, 2.6), (7, 2.6), (8.4, 1.8), (9, 0)], "M_Saffron" if s < 0 else "M_Ceramic", 18, at=(-2, s * 2.7, -7.8), wear=0.15)
        for x in (-7, 3):
            m.lathe([(0, 2.5), (0, 2.9), (1.4, 2.9), (1.4, 2.5)], S, 18, at=(x, s * 2.7, -7.8), wear=0.4)
        m.tube(np.array([[7, s * 2.7, -7.8], [11, s * 2.9, -7.6], [13.5, s * 2.9, -5], [15, s * 2.2, -2.4]]), 0.75, "M_Copper", 10)
    m.prism([(-14.6, -4.6), (-10.4, -4.6), (-12.6, -15.4), (-17, -14.8)], -1.6, 1.6, "M_Rubber", 1, 0.5)
    m.prism([(-34, -6.0), (-18, -4.0), (-18, 3.2), (-32, 3.4), (-34, 2.4)], -1.8, 1.8, S, 1, 0.5)
    m.prism([(17, -4.0), (26, -4.0), (24.6, -9.4), (19.6, -9.4)], -1.4, 1.4, "M_Rubber", 1, 0.45)
    # Pressure dial and a copper post sight.
    m.lathe([(0, 0), (0, 2.1), (1.3, 2.1), (1.4, 1.7), (1.2, 0)], S, 20, frame((-1, 0, 0.7)), (-9, 0, 5.8), wear=0.3)
    m.lathe([(1.42, 0), (1.42, 1.5)], "M_Lamp", 18, frame((-1, 0, 0.7)), (-9, 0, 5.8))
    m.box((37, -0.35, 5.0), (38.4, 0.35, 7.7), "M_Copper", 0.12)
    for s in (-1, 1):
        m.box((36.6, s * 1.7, 4.8), (38.8, s * 2.2, 8.6), "M_Copper", 0.15)
    m.box((36.6, -2.2, 4.6), (38.8, 2.2, 5.3), "M_Copper", 0.2)


@model
def Spindle(m):
    P, S = "M_Petrol", "M_Steel"
    # A bobbin of copper wire feeding a forked weld head.
    m.prism([(-12, -3.0), (10, -3.4), (13, -1), (13, 2.8), (9, 4.4), (-9, 4.4), (-12, 2.4)], -2.5, 2.5, P, 1, 0.5)
    m.box((-10, -2.7, -0.6), (9, 2.7, 0.6), S, 0.3)
    side = frame((0, 1, 0))
    m.lathe([(-4.6, 0), (-4.6, 7.4), (-3.8, 7.6), (-3.4, 6.9), (-3.4, 0)], S, 28, side, (-2, 0, 7.4), wear=0.3)
    m.lathe([(3.4, 0), (3.4, 6.9), (3.8, 7.6), (4.6, 7.4), (4.6, 0)], S, 28, side, (-2, 0, 7.4), wear=0.3)
    t = np.linspace(0, 1, 260)
    m.tube(np.stack([-2 + np.cos(t * 26 * np.pi) * 5.6, -3.0 + 6.0 * t, 7.4 + np.sin(t * 26 * np.pi) * 5.6], -1), 0.33, "M_Copper", 6)
    m.lathe([(-3.4, 0), (-3.4, 5.4), (3.4, 5.4), (3.4, 0)], "M_Copper", 22, side, (-2, 0, 7.4))
    for a in range(0, 360, 60):
        m.block(np.array([-2, 4.7, 7.4]) + np.array([np.cos(np.radians(a)), 0, np.sin(np.radians(a))]) * 4, (1.8, 0.5, 1.8), P, 0.2, (a, 0, 0))
    m.rod((12, 0, 0.8), (31, 0, 0.8), 2.0, S, 18)
    m.lathe([(0, 2.0), (0, 2.8), (3, 3.1), (9, 3.1), (11, 2.2), (11, 1.4)], P, 20, at=(18, 0, 0.8), wear=0.3)
    for s in (-1, 1):
        m.prism([(30, s * 1.0), (33, s * 2.7), (43, s * 2.2), (47, s * 0.7), (46, s * 0.4), (41, s * 1.2), (33, s * 1.4), (30.4, s * 0.4)], 0.1, 1.5, "M_Copper", 2, 0.16)
    m.tube(np.array([[3, 0, 9.5], [10, 0, 7.6], [18, 0, 5.0], [27, 0, 3.0], [34, 0, 1.6], [44, 0, 0.9]]), 0.3, "M_Copper", 6)
    m.prism([(-8.6, -2.6), (-4.4, -2.6), (-6.6, -13.6), (-11, -13.0)], -1.5, 1.5, "M_Rubber", 1, 0.5)
    m.tube(np.array([[-12, 0, 0], [-17, 1, -1.5], [-22, 4, -8], [-26, 8, -20]]), 1.1, "M_Rubber", 10)
    m.box((-7, 2.5, 1.6), (0, 3.0, 3.4), S, 0.2)
    for k in range(3):
        m.box((-6 + k * 2, 2.95, 2.1), (-4.8 + k * 2, 3.12, 2.9), "M_Mint", 0.06)


# Arms. Gloves close round the tool, sleeves are ribbed knit with ceramic plates strapped on.

def finger(m, center, a, b, r0, a0, a1, along, thick, lift=0.0):
    t = np.linspace(a0, a1, 11)
    p = np.array(center) + along + (np.cos(t)[:, None] * a + np.sin(t)[:, None] * b) * (r0 + lift * np.sin(np.linspace(0, np.pi, 11)))[:, None]
    w = thick * np.interp(np.linspace(0, 1, 11), [0, 0.32, 0.36, 0.40, 0.66, 0.70, 0.74, 0.95, 1], [1, 0.94, 1.08, 0.94, 0.90, 1.03, 0.88, 0.8, 0.55])
    m.tube(p, w, "M_Glove", 10)


# What the player wears changes with the tool: plate colour, and how thick the sleeve is.
WEARS = {"SM_TineArms": ("M_ArmorSlate", 1.10), "SM_KilnArms": ("M_ArmorRed", 1.26), "SM_SpindleArms": ("M_ArmorWhite", 1.06)}
THICK = 1.0


def sleeve(m, wrist, elbow, r0=3.4, r1=5.2):
    r0, r1 = r0 * (1 + (THICK - 1) * 0.5), r1 * THICK
    wrist, elbow = np.asarray(wrist, float), np.asarray(elbow, float)
    d = elbow - wrist
    L = np.linalg.norm(d)
    t = np.linspace(0, 1.6, 90)
    f = frame(d)
    bend = np.where(t > 1, (t - 1) ** 2 * 10, 0)
    path = wrist + d * t[:, None] - np.array([0, 0, 1]) * bend[:, None]
    s = t * L
    folds = 0.17 * np.sin(s * 1.75 + 1.5 * np.sin(s * 0.31)) * np.interp(t, [0, 0.12, 0.5, 0.8, 1.2, 1.6], [0.2, 0.6, 0.55, 1.5, 1.6, 0.8])
    r = np.interp(t, [0, 0.12, 0.6, 1.0, 1.6], [r0, r0 * 1.14, r1 * 1.04, r1, r1 * 1.15]) + folds
    m.tube(path, r, "M_Weave", 26)
    # Cuff, then two overlapping forearm plates on the outside.
    for k, (o, w) in enumerate(((-0.6, 0.45), (0.5, 0.35), (1.5, 0.45))):
        a = np.linspace(0, 2 * np.pi, 27)
        m.tube(wrist + f[0] * o + (np.cos(a)[:, None] * f[1] + np.sin(a)[:, None] * f[2]) * (r0 + 0.25), w, "M_Rubber", 8, caps=False)
    for x0, x1, span, h in ((0.16, 0.50, 1.15, 0.9), (0.44, 0.86, 1.25, 1.1)):
        xs, th = np.linspace(x0, x1, 9), np.linspace(-span, span, 13)
        outer, inner = [], []
        for x in xs:
            edge = min(1, (x - x0) / 0.04 + 0.35, (x1 - x) / 0.04 + 0.35)
            rr = np.interp(x, t, np.interp(t, [0, 0.12, 0.6, 1.0, 1.6], [r0, r0 * 1.14, r1 * 1.04, r1, r1 * 1.15])) + 0.35
            # Shoulders drop away at the plate's sides.
            up = rr + h * edge * np.clip((span - np.abs(th)) * 7, 0.25, 1)
            dirs = np.cos(th)[:, None] * f[2] + np.sin(th)[:, None] * f[1]
            outer.append(wrist + d * x + dirs * up[:, None])
            inner.append(wrist + d * x + dirs * (rr - 0.4))
        outer, inner = np.array(outer), np.array(inner)
        rimmed = np.concatenate([inner[:1], outer, inner[-1:]])
        rimmed = np.concatenate([np.concatenate([inner[:1, :1], inner[:, :1], inner[-1:, :1]]), rimmed, np.concatenate([inner[:1, -1:], inner[:, -1:], inner[-1:, -1:]])], 1)
        col = np.zeros(rimmed.shape[:2] + (4,)) + [0, 1, R.random(), 1]
        col[1:3, :, 0] = col[-3:-1, :, 0] = 0.8
        col[:, 1:3, 0] = col[:, -3:-1, 0] = 0.8
        m.sheet(rimmed, "M_Ceramic", col, face=f[2])
        mid = (x0 + x1) / 2
        a = np.linspace(0, 2 * np.pi, 27)
        m.tube(wrist + d * mid + (np.cos(a)[:, None] * f[1] + np.sin(a)[:, None] * f[2]) * (np.interp(mid, [0, 0.6, 1], [r0, r1 * 1.04, r1]) + 0.55), 0.5, "M_Rubber", 6, caps=False, squash=0.5)


def palm(m, a, b, width, thick, up):
    """A soft block from the wrist a to the knuckles b."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    f = frame(b - a, up)
    th = np.linspace(0, 2 * np.pi, 20, endpoint=False)
    c, s = np.cos(th), np.sin(th)
    k = 1 / (np.abs(c) ** 3 + np.abs(s) ** 3) ** (1 / 3)
    rings = []
    for t, w, h in zip(np.linspace(0, 1, 9), np.interp(np.linspace(0, 1, 9), [0, 0.3, 0.8, 1], [0.72, 0.95, 1, 0.8]), np.interp(np.linspace(0, 1, 9), [0, 0.4, 0.85, 1], [1.05, 1.05, 0.9, 0.55])):
        rings.append(a + (b - a) * t + (c * k * width * w)[:, None] * f[1] + (s * k * thick * h)[:, None] * f[2])
    m.loft(np.array(rings), "M_Glove", (0.1, 1, 0.5, 1))


def grip_hand(m, top, rake, elbow, width=1.6):
    """Right hand on a raked pistol grip. top is the grip's upper middle."""
    top = np.asarray(top, float)
    down = unit(np.array([rake, 0, -1.0]))
    fwd, right = np.array([1.0, 0, 0]), np.array([0, 1.0, 0])
    wrist = top + down * 3.0 + [-6.4, 1.6, -1.2]
    palm(m, wrist, top + down * 3.6 + [-0.8, 2.4, 0.2], 3.4, 1.5, (0, 1, 0.1))
    palm(m, wrist, top + down * 4.4 + [-1.6, -0.6, 0], 3.2, 1.7, (0, 1, 0.1))
    for k in range(3):
        finger(m, top + down * (3.3 + k * 2.15), fwd, right, 2.95, 1.9 - k * 0.05, -1.75, np.zeros(3), 1.08)
    # Trigger finger lies straight along the frame.
    m.tube(np.array([top + down * 1.2 + [-1.4, 3.0, 0], top + down * 0.9 + [2.4, 3.2, 0.2], top + down * 1.2 + [5.4, 2.5, 0.0], top + down * 1.6 + [7.2, 1.2, -0.2]]), [1.1, 1.05, 0.95, 0.6], "M_Glove", 10)
    m.tube(np.array([top + down * 2.2 + [-4.0, -1.4, 0], top + down * 0.7 + [-1.6, -2.9, 0.3], top + down * 0.4 + [2.0, -3.0, 0.3]]), [1.3, 1.15, 0.75], "M_Glove", 10)
    for k in range(3):
        m.block(top + down * (3.3 + k * 2.1) + [1.6, 3.6, 0], (2.2, 0.8, 1.6), "M_Ceramic", 0.3, (0, 24, 0))
    sleeve(m, wrist + [-1.0, 0.3, -0.5], elbow)


def cup_hand(m, at, elbow, r=3.9, drop=1.2):
    """Left hand cradling a fore-end that runs along X."""
    at = np.asarray(at, float)
    left, up, fwd = np.array([0, -1.0, 0]), np.array([0, 0, 1.0]), np.array([1.0, 0, 0])
    wrist = at + [-7.2, -3.6, -5.4]
    palm(m, wrist, at + [2.6, -0.9, -r - 0.2 - drop * 0.3], 3.6, 1.5, (0, -0.5, 1))
    for k in range(4):
        finger(m, at, -left, up, r + 0.4, -2.05, 0.62 - 0.10 * abs(k - 1.2), fwd * (k * 2.15 - 2.2), 1.08 - 0.05 * (k == 3))
    m.tube(np.array([at + [-4.0, -3.0, -3.8], at + [-1.8, -4.4, -1.6], at + [0.8, -4.1, 1.0], at + [2.4, -3.2, 2.6]]), [1.4, 1.3, 1.12, 0.7], "M_Glove", 10)
    for k in range(4):
        m.block(at + [k * 2.15 - 2.2, 3.4, -3.4], (1.6, 1.7, 0.8), "M_Ceramic", 0.3, (0, 0, -42))
    sleeve(m, wrist + [-0.6, -0.4, -0.5], elbow)


@model
def TineArms(m):
    grip_hand(m, (-4.8, 0, -3.4), -0.22, (-39, 13, -25))
    cup_hand(m, (24, 0, -0.4), (-9, -19, -27))


@model
def KilnArms(m):
    grip_hand(m, (-12.5, 0, -4.8), -0.2, (-42, 14, -25))
    # The left hand holds the short fore-grip.
    down = np.array([-0.05, 0, -1.0])
    top = np.array([21.8, 0, -4.0])
    wrist = top + [-5.6, -4.0, -4.6]
    palm(m, wrist, top + [-0.6, -2.4, -3.6], 3.4, 1.5, (0, -1, 0.1))
    for k in range(4):
        finger(m, top + down * (0.9 + k * 2.0), np.array([1.0, 0, 0]), np.array([0, -1.0, 0]), 2.8, 1.9, -1.7, np.zeros(3), 1.05)
    sleeve(m, wrist + [-0.8, -0.4, -0.4], (-13, -22, -28))


@model
def SpindleArms(m):
    grip_hand(m, (-6.4, 0, -2.8), -0.22, (-38, 16, -25))
    # The bracing palm, open and turned forward.
    at = np.array([29, -20, -3.0])
    wrist = at + [-6.5, -1.5, -5.5]
    palm(m, wrist, at + [1.0, 0.2, 2.2], 3.9, 1.5, (-1, 0.1, 0.5))
    f = unit(np.array([0.32, 0.05, 1.0]))
    side = np.array([0, 1.0, 0])
    for k, (l, s) in enumerate(((7.4, -0.10), (8.2, 0.0), (7.8, 0.10), (6.2, 0.24))):
        b = at + [1.0, (1.5 - k) * 2.05, 1.6]
        d = unit(f - side * s)
        m.tube(np.array([b, b + d * l * 0.4 + [-0.2, 0, 0], b + d * l * 0.75 + [0.1, 0, 0], b + d * l + [0.9, 0, 0]]), [1.1, 1.05, 0.95, 0.6], "M_Glove", 10)
    m.tube(np.array([at + [-2.6, 2.6, -3.0], at + [-0.4, 5.2, -1.4], at + [1.6, 6.8, 1.4]]), [1.4, 1.2, 0.7], "M_Glove", 10)
    sleeve(m, wrist + [-0.8, -0.2, -0.9], (-4, -30, -28))


art_siege.register(model, globals())
art_outwork.register(model, globals())
art_mire.register(model, globals())


OUTDOORS = {"Bunker", "Causeway", "Trench", "Cover", "Barracks", "Wreck", "Locker", "Sandbags"}
OUTDOORS |= {"SM_" + n for n in OUTDOORS}


def build(names):
    OUT.mkdir(parents=True, exist_ok=True)
    total = 0
    for name in names:
        global R, THICK
        plate, THICK = WEARS.get(name, ("M_Ceramic", 1.0))
        R = np.random.default_rng(abs(sum(map(ord, name))))
        m = Mesh()
        MESHES[name](m)
        if name in WEARS:
            m.slots = [plate if s == "M_Ceramic" else s for s in m.slots]
        if name in OUTDOORS:
            m.slots = [s + "Wall" if s in ("M_Petrol", "M_Steel", "M_Ceramic") else s for s in m.slots]
        count = m.save(OUT / (name + ".rfemesh"))
        total += count
        print(f"{name:16} {count:8} triangles  {', '.join(m.slots)}", flush=True)
    print(total, "triangles")


if __name__ == "__main__":
    args = sys.argv[1:]
    if not args or "textures" in args:
        OUT.mkdir(parents=True, exist_ok=True)
        art_textures.everything(OUT)
    for part in ("surfaces", "sky"):
        # One group of pictures on its own, which can run beside the other.
        if part in args:
            getattr(art_textures, part)(OUT)
    if not args or "meshes" in args:
        build([a for a in args if a.startswith("SM_")] or list(MESHES))
