"""What lives in the mud, the works built against it, and the rain. Imported by make_art.py, with the same rules: X forward, Z up, centimetres."""
import numpy as np

from art_core import fbm, frame, noise3, rot, unit
from art_siege import curve


def goo(m, rows, seed=1, slot="M_Slime"):
    """Strands of mucus. rows: start point, length, thickness. They sag a little and end in a drop."""
    q = np.random.default_rng(seed)
    for at, length, thick in rows:
        at = np.array(at, float)
        t = np.linspace(0, 1, 12)
        path = at + np.stack([np.sin(t * 3 + q.uniform(0, 6)) * thick * 0.8 * t + q.uniform(-0.1, 0.1) * length * t, np.cos(t * 2.4 + q.uniform(0, 6)) * thick * 0.6 * t, -length * t], -1)
        r = thick * (0.95 * (1 - t) ** 2.2 + 0.16 + 0.55 * np.exp(-((t - 0.95) / 0.06) ** 2))
        m.tube(path, r, slot, 7, (0.1, 1, 0.5, 1))


def web(m, a, b, sag, slot="M_Slime", thick=1.2):
    """A strand between two points."""
    a, b = np.array(a, float), np.array(b, float)
    t = np.linspace(0, 1, 12)[:, None]
    m.tube(a + (b - a) * t - np.array([0, 0, 1]) * sag * 4 * t * (1 - t), thick * (0.5 + 2.2 * (t[:, 0] - 0.5) ** 2), slot, 6, (0.1, 1, 0.5, 1))


def lump(m, at, size, slot, seed, seg=30, rows=22, rough=0.22, scale=1.6, wear=0.3, basis=np.eye(3)):
    """A swollen, uneven body."""
    size = np.array(size, float)
    a = np.linspace(0, 2 * np.pi, seg, endpoint=False)
    p = np.linspace(0.02, np.pi - 0.02, rows)
    P, A = np.meshgrid(p, a, indexing="ij")
    d = np.stack([-np.cos(P), np.sin(P) * np.cos(A), np.sin(P) * np.sin(A)], -1)
    n = fbm(d * scale + seed * 3.1, 4, seed) - 0.5
    pit = noise3(d * scale * 3.3 + seed, seed + 5)
    g = d * size * (1 + rough * 2 * n - 0.05 * (pit > 0.72))[..., None]
    col = np.stack([np.clip(n * 2 * wear + 0.2, 0, 1), np.clip(0.75 + n * 1.6, 0.25, 1), np.full_like(P, 0.5), np.ones_like(P)], -1)
    m.loft(g, slot, col, basis, at)


def tooth(m, at, way, length, r=None, bend=0.18, slot="M_Tooth"):
    way = unit(np.array(way, float))
    side = unit(np.cross(way, (0, 0, 1)) + 1e-3)
    up = np.cross(side, way)
    t = np.linspace(0, 1, 8)
    m.tube(np.array(at, float) + way * (length * t)[:, None] + up * (bend * length * t ** 2)[:, None], (r or length * 0.13) * (1 - t) ** 0.8 + 0.12, slot, 8)


def cord(m, points, r0, r1, slot="M_Flesh", seg=8, n=20, ripple=0.10, ripple_len=8):
    m.tube(curve(points, n), np.linspace(r0, r1, n), slot, seg, ripple=ripple, ripple_len=ripple_len)


def bone(m, length, r, slot="M_Pale", seed=0, spines=0, joint=1.4):
    """A limb along +X with a swollen joint at the root, tendons and a few spines."""
    t = np.linspace(0, 1, 26)
    w = r * (1 + (joint - 1) * np.exp(-(t / 0.09) ** 2) + 0.35 * np.exp(-((t - 0.32) / 0.16) ** 2) + 0.35 * np.exp(-((t - 0.97) / 0.05) ** 2)) * (1 - 0.45 * t)
    a = np.linspace(0, 2 * np.pi, 16, endpoint=False)
    rings, cols = [], []
    for x, s in zip(t, w):
        flute = 1 + 0.10 * np.cos(3 * a + x * 3) + 0.10 * (fbm(np.stack([np.cos(a), np.sin(a), np.full(16, x * 5)], -1), 3, seed) - 0.5) * 2
        rings.append(np.stack([np.full(16, x * length), np.cos(a) * s * flute * 0.78, np.sin(a) * s * flute], -1))
        cols.append(np.stack([np.clip(flute * 2 - 1.9, 0, 1), np.clip(flute * 1.8 - 0.9, 0.3, 1), np.full(16, 0.5), np.ones(16)], -1))
    m.loft(rings, slot, np.array(cols))
    for s in (-1, 1):
        m.tube(curve([(length * 0.04, s * r * 0.8, -r * 0.6), (length * 0.4, s * r * 0.9, -r * 0.8), (length * 0.94, s * r * 0.35, -r * 0.4)], 14), np.linspace(r * 0.2, r * 0.09, 14), "M_Flesh", 7)
    q = np.random.default_rng(seed + 40)
    for k in range(spines):
        x = length * (0.12 + 0.7 * k / max(1, spines))
        tooth(m, (x, 0, r * 0.7), (-0.5, q.uniform(-0.4, 0.4), 1), r * q.uniform(1.2, 2.4), r * 0.22, slot="M_Shell")


def register(model, A):
    loft, panel, bolt = A["shell_loft"], A["panel"], A["bolt"]
    UP, FWD = frame((0, 0, 1)), np.eye(3)

    # ---- Creatures ----------------------------------------------------------------------------------------------

    @model
    def Creep(m):
        """What spreads from a burrow between waves: roots that crawl over the mud, swellings on them, slime between them."""
        q = np.random.default_rng(77)
        for k in range(13):
            a = 2 * np.pi * k / 13 + q.uniform(-0.18, 0.18)
            reach, r0 = q.uniform(430, 860), q.uniform(9, 17)
            pts, at, way = [], np.array([np.cos(a), np.sin(a)]) * 120, a
            for i in range(9):
                pts.append((at[0], at[1], r0 * (0.35 - 0.05 * i) + (3 if i % 3 else 0)))
                way += q.uniform(-0.45, 0.45)
                at = at + np.array([np.cos(way), np.sin(way)]) * (reach - 120) / 8
            cord(m, pts, r0, 1.2, n=44, ripple=0.16, ripple_len=7)
            for i in (3, 5, 6):
                b, w = np.array(pts[i]), a + q.choice((-1, 1)) * q.uniform(0.6, 1.2)
                L = q.uniform(80, 210)
                cord(m, [b, b + (np.cos(w) * L * 0.5, np.sin(w) * L * 0.5, 2), b + (np.cos(w + 0.4) * L, np.sin(w + 0.4) * L, -3)], r0 * 0.4, 0.8, "M_Shell" if k % 3 == 0 else "M_Flesh", 6, 16)
            c = np.array(pts[2 + k % 3])
            lump(m, c + (0, 0, 2), (r0 * 2.4, r0 * 2.0, r0 * 1.5), "M_Flesh", k + 3, 16, 12, 0.35)
            n = np.array(pts[4])
            web(m, c + (0, 0, r0), n + (0, 0, r0 * 0.5), 3, thick=1.6)

    @model
    def ShrikeBody(m):
        """A flayed ray with its mouth underneath. It flies along +X and trails what it has not swallowed."""
        loft(m, [(-70, 2, 3, 3, 1), (-46, 13, 9, 8, 1.1), (-12, 25, 15, 14, 1.2), (24, 27, 16, 15, 1.3), (52, 16, 12, 10, 1.3), (72, 5, 5, 4, 1.1)], 30)
        for k, x in enumerate(np.linspace(-44, 44, 8)):
            w = np.interp(x, [-50, -12, 24, 52], [11, 24, 27, 17])
            for s in (-1, 1):
                m.tube(curve([(x, 0, 16), (x - 3, s * w * 0.6, 14), (x - 9, s * w * 1.02, 2), (x - 14, s * w * 0.7, -12)], 14), 2.4 * np.sin(np.linspace(0.3, 3.0, 14)) + 0.3, "M_Pale", 7)
            tooth(m, (x, 0, 14), (-0.8, 0, 1), 12 + 5 * (k % 2), 2.2, slot="M_Shell")
        # Two long jaws that hang open like shears.
        for s in (-1, 1):
            cord(m, [(50, s * 12, -4), (76, s * 20, -16), (100, s * 15, -34), (112, s * 3, -52)], 6, 1.2, "M_Shell", 10)
            for k in range(6):
                p = curve([(50, s * 12, -4), (76, s * 20, -16), (100, s * 15, -34), (112, s * 3, -52)], 20)[5 + k * 2]
                tooth(m, p, (0.3, -s, -0.25), 9 - k, 1.4)
            for k in range(3):
                m.lathe([(-1.6, 0), (0, 2.6 - 0.5 * k), (1.6, 0)], "M_Coral", 10, frame((0.7, s, 0.3)), (58 - k * 8, s * (15 + k * 3.4), 7 + k))
        m.tube(curve([(46, 0, -8), (66, 0, -14), (80, 0, -22)], 8), [8, 7, 6, 5, 4, 3, 2, 1], "M_Flesh", 10)
        # Gut and tails.
        lump(m, (-4, 0, -15), (34, 15, 12), "M_Flesh", 3, 22, 14)
        q = np.random.default_rng(12)
        for k in range(7):
            y, L = q.uniform(-13, 13), q.uniform(90, 190)
            cord(m, [(-44 + 6 * k, y, -12), (-60 - L * 0.3, y * 1.4, -34), (-60 - L * 0.7, y * 0.6, -30 - 12 * (k % 3)), (-60 - L, y * 1.8, -56 - 10 * (k % 2))], 2.8, 0.3, "M_Flesh", 6, 22)
        goo(m, [((96, 12, -36), 34, 1.6), ((96, -12, -36), 26, 1.4), ((78, 0, -24), 48, 1.9), ((20, 6, -26), 30, 1.6), ((-20, -6, -26), 40, 1.7)], 3)
        m.lathe([(-10, 0), (-8, 6), (0, 8.4), (8, 6), (10, 0)], "M_Hinge", 18, frame((0, 1, 0)), (6, 0, 15))

    @model
    def ShrikeWing(m):
        """Out along +Y from the shoulder. Four fingers with skin between them, torn at the edge."""
        t, u = np.linspace(0, 1, 34), np.linspace(0, 1, 41)
        T, U = np.meshgrid(t, u, indexing="ij")
        fingers = [np.array([[0, 0, 0], [34, 92, 12], [6, 190, 4], [-70, 268, -26]], float), np.array([[0, 0, 0], [12, 92, 10], [-42, 168, 2], [-126, 212, -22]], float),
                   np.array([[0, 0, 0], [-8, 74, 8], [-74, 124, 0], [-150, 138, -16]], float), np.array([[0, 0, 0], [-22, 40, 5], [-78, 60, 0], [-132, 56, -10]], float),
                   np.array([[0, 0, 0], [-26, 8, 2], [-62, 10, 0], [-96, 4, -4]], float)]
        paths = np.stack([curve(f, 34) for f in fingers])
        f = U * 4
        i = np.minimum(f.astype(int), 3)
        w = f - i
        r = np.arange(34)[:, None] * np.ones((1, 41), int)
        g = paths[i, r] * (1 - w)[..., None] + paths[i + 1, r] * w[..., None]
        scallop = np.sin(w * np.pi)
        g = g * (1 - 0.20 * scallop * T ** 2)[..., None]
        g[..., 2] -= scallop * 13 * T
        vein = np.maximum(np.exp(-((0.5 - np.abs(w - 0.5)) / 0.05) ** 2), 0.5 * np.exp(-((((T * 8 + w * 2) % 1) - 0.5) / 0.08) ** 2))
        col = np.stack([np.clip(T * 3.4 - 2.4, 0, 1), 0.35 + 0.65 * T, np.full_like(T, 0.5), vein], -1)
        m.sheet(g, "M_Sail", col, uv=np.stack([U, T], -1))
        for k in range(4):
            m.tube(paths[k], np.linspace(5.2 - k * 0.6, 0.6, 34), "M_Shell", 8, ripple=0.08, ripple_len=17)
        tooth(m, paths[0][15], (0.8, 0.5, 0.6), 22, 3, slot="M_Shell")
        goo(m, [(paths[0][20], 26, 1.2), (paths[1][24], 34, 1.3), (paths[2][20], 22, 1.1)], 8)

    @model
    def SliverBody(m):
        """Starved, tall and pale. The whole front of it is one upright mouth. The origin is the middle of the chest."""
        # A spine that arches, a rib cage with nothing in it.
        spine = curve([(-76, 0, -14), (-44, 0, 10), (0, 0, 20), (40, 0, 16), (64, 0, 30)], 34)
        m.tube(spine, np.interp(np.linspace(0, 1, 34), [0, 0.3, 0.75, 1], [4, 8, 9, 8]), "M_Pale", 14, ripple=0.24, ripple_len=8)
        for k, p in enumerate(spine[6:30:2]):
            depth = 34 * np.sin(np.pi * (k + 1.4) / 13.5)
            for s in (-1, 1):
                m.tube(curve([p, p + [2, s * 15, -4], p + [4, s * 17, -depth * 0.7], p + [10, s * 4, -depth * 1.25]], 14), np.linspace(2.9, 1.0, 14), "M_Pale", 7)
            tooth(m, p + [0, 0, 6], (-0.7, 0, 1), 9 + 9 * np.sin(np.pi * k / 11), 1.9, slot="M_Pale")
        lump(m, (4, 0, -4), (46, 10, 17), "M_Flesh", 9, 20, 16, 0.3)
        lump(m, (-54, 0, -4), (24, 13, 13), "M_Pale", 6, 20, 14)
        # Two half faces that never closed. Teeth all the way down, inside.
        for s in (-1, 1):
            st = curve([(56, s * 5, 66), (74, s * 13, 52), (88, s * 15, 26), (84, s * 12, 0), (66, s * 5, -20)], 26)
            r = 11 * np.sin(np.linspace(0.25, 2.95, 26)) ** 0.7
            m.tube(st, r, "M_Pale", 16, (0.25, 0.9, 0.5, 1), 0.72)
            inner = st - np.stack([np.zeros(26) - 3, s * r * 0.75, np.zeros(26)], -1)
            m.tube(inner, r * 0.5, "M_Flesh", 10)
            for k in range(2, 24, 2):
                tooth(m, inner[k] + [4, 0, 0], (0.55, -s * 0.9, (12 - k) * 0.03), 8 + 5 * (k % 4 == 0), 1.2)
            for z, x in ((52, 70), (44, 78), (34, 84)):
                m.lathe([(-1, 0), (0, 1.9), (1.2, 0)], "M_Coral", 10, frame((0.35, s, 0.2)), (x, s * 21.5, z))
        cord(m, [(58, 0, 34), (74, 0, 26), (90, 0, 14), (100, 0, -8)], 5, 1.0, "M_Flesh", 10)
        for z in (50, 34, 18, 2):
            web(m, (86, -8, z), (86, 8, z - 6), 8)
        # Two small arms folded against the chest and a whip of a tail.
        for s in (-1, 1):
            cord(m, [(48, s * 13, 2), (62, s * 24, -26), (84, s * 18, -30), (96, s * 14, -52)], 4, 1.2, "M_Pale", 8)
            for k in (-1, 0, 1):
                tooth(m, (96, s * 14, -52), (0.4, k * 0.5, -1), 15, 1.3, slot="M_Shell")
        cord(m, [(-74, 0, -14), (-110, 0, -2), (-150, 8, 14), (-196, -6, -4), (-232, 4, 10)], 5.5, 0.5, "M_Pale", 9, 34, 0.18, 9)
        m.lathe([(-9, 0), (-8, 5), (0, 7), (8, 5), (9, 0)], "M_Hinge", 16, frame((0, 1, 0)), (76, 0, 26))
        goo(m, [((92, 6, 6), 46, 1.7), ((90, -7, 18), 62, 1.6), ((86, 2, -14), 38, 2.0), ((30, 8, -22), 30, 1.3), ((-10, -8, -20), 42, 1.4), ((-50, 3, -14), 36, 1.6)], 5)

    @model
    def SliverThigh(m):
        bone(m, 118, 9, "M_Pale", 2, 3)
        goo(m, [((70, 0, -6), 24, 1.1)], 4)

    @model
    def SliverShin(m):
        bone(m, 165, 6.5, "M_Pale", 3, 0, 1.6)
        for k in (-1, 0, 1):
            tooth(m, (160, k * 3, 0), (1, k * 0.35, 0.15), 24, 2.2, slot="M_Shell")

    @model
    def Nest(m):
        """A chimney of ribs and wet tissue that has pushed up through the ground. Origin on the ground."""
        a = np.linspace(0, 2 * np.pi, 72, endpoint=False)
        rings, cols = [], []
        for t in np.linspace(0, 1, 46):
            r = 128 * (1 - t) ** 1.25 + 46 + 24 * np.exp(-((t - 0.93) / 0.07) ** 2) + 74 * np.exp(-(t / 0.10) ** 2)
            z = 350 * t - 14
            n = fbm(np.stack([np.cos(a) * 1.6, np.sin(a) * 1.6, np.full(72, t * 3.2)], -1), 4, 77) - 0.5
            flute = 0.13 * np.abs(np.sin(a * 4.5 + t * 3.2)) ** 0.7
            k = 1 + n * 0.75 + flute
            lean = np.array([26 * np.sin(t * 2.2), 18 * np.sin(t * 3.1), 0])
            rings.append(np.stack([np.cos(a) * r * k, np.sin(a) * r * k, np.full(72, z) + n * 22], -1) + lean)
            cols.append(np.stack([np.clip(flute * 5, 0, 1) * 0.5, np.clip(0.55 + n * 1.8 + flute * 2, 0.15, 1), np.full(72, 0.5), np.ones(72)], -1))
        # The rim turns in and falls away into the throat.
        for t in np.linspace(0, 1, 9):
            r = 52 * (1 - 0.55 * t)
            rings.append(np.stack([np.cos(a) * r, np.sin(a) * r, np.full(72, 338 - 120 * t)], -1) + np.array([22, 2, 0]))
            cols.append(np.tile([0.1, 0.4 - 0.3 * t, 0.5, 1], (72, 1)))
        m.loft(rings, "M_Flesh", np.array(cols))
        m.lathe([(0, 0), (4, 30)], "M_AcidGlow", 24, UP, (22, 2, 262))
        for k in range(11):
            b = k * 2 * np.pi / 11 + 0.2
            d = np.array([np.cos(b), np.sin(b), 0])
            h = 300 + 90 * (k % 3)
            m.tube(curve([d * 196 + [0, 0, -30], d * 168 + [0, 0, 90], d * 96 + [0, 0, 210], d * 74 + [12, 0, h * 0.86], d * 104 + [16, 0, h]], 30), np.linspace(17, 1.4, 30), "M_Shell", 12, ripple=0.10, ripple_len=26)
        # Mouths where they come out, low down.
        for k in range(4):
            b = k * np.pi / 2 + 0.75
            out = frame((np.cos(b), np.sin(b), 0.28))
            at = np.array([np.cos(b), np.sin(b), 0]) * 150 + [0, 0, 70]
            m.lathe([(-34, 0), (-30, 24), (0, 30), (16, 36), (22, 30), (8, 22), (-20, 14)], "M_Flesh", 26, out, at, wear=0.2)
            m.lathe([(-22, 0), (-20, 15)], "M_AcidGlow", 18, out, at)
            for j in range(9):
                c = j * 2 * np.pi / 9
                p = at + (np.cos(c) * out[1] + np.sin(c) * out[2]) * 30 + out[0] * 14
                tooth(m, p, out[0] * 0.6 - (np.cos(c) * out[1] + np.sin(c) * out[2]), 17, 2.6)
            goo(m, [(at + out[0] * 18 + out[1] * 14 - [0, 0, 20], 40, 3), (at + out[0] * 20 - out[1] * 10 - [0, 0, 24], 34, 2.4)], k)
        # Roots over the ground.
        q = np.random.default_rng(9)
        for k in range(17):
            b = q.uniform(0, 6.28)
            d, e = np.array([np.cos(b), np.sin(b), 0]), np.array([-np.sin(b), np.cos(b), 0])
            L = q.uniform(230, 430)
            cord(m, [d * 110 + [0, 0, 60], d * 190 + e * q.uniform(-30, 30) + [0, 0, 12], d * (190 + L * 0.5) + e * q.uniform(-70, 70) + [0, 0, 6], d * (170 + L) + e * q.uniform(-120, 120) + [0, 0, -9]], q.uniform(9, 17), 2, "M_Flesh", 9, 26, 0.14, 17)
        for k in range(7):
            b = k * 0.9
            web(m, (np.cos(b) * 90, np.sin(b) * 90, 260), (np.cos(b + 0.8) * 150, np.sin(b + 0.8) * 150, 120), 34, thick=3.4)

    @model
    def EggSac(m):
        """Something turns over inside. Origin at its foot."""
        a = np.linspace(0, 2 * np.pi, 26, endpoint=False)
        rings, cols = [], []
        for t in np.linspace(0.03, 0.98, 22):
            r = 30 * np.sin(t * np.pi) ** 0.6 * (1.12 - 0.35 * t)
            k = 1 + 0.16 * (fbm(np.stack([np.cos(a) * 1.5, np.sin(a) * 1.5, np.full(26, t * 3)], -1), 3, 21) - 0.5) * 2
            rings.append(np.stack([np.cos(a) * r * k, np.sin(a) * r * k, np.full(26, t * 84 - 6)], -1))
            vein = np.clip(1 - np.abs(np.sin(a * 4 + t * 6 + np.sin(t * 9))) * 6, 0, 1)
            cols.append(np.stack([vein * 0.4, np.ones(26), np.full(26, 0.5), vein], -1))
        m.loft(rings, "M_EggSkin", np.array(cols))
        lump(m, (0, 0, 36), (13, 11, 22), "M_AcidGlow", 5, 16, 12, basis=UP)
        cord(m, [(4, 0, 18), (14, 5, 34), (6, -10, 52), (-8, 2, 60)], 5, 1.5, "M_Flesh", 8)
        for k in range(7):
            b = k * 0.9
            cord(m, [(np.cos(b) * 40, np.sin(b) * 40, -10), (np.cos(b) * 33, np.sin(b) * 33, 12), (np.cos(b + 0.3) * 30, np.sin(b + 0.3) * 30, 40)], 5, 0.8, "M_Flesh", 7, 12)

    @model
    def GlutBody(m):
        """The Glut. A landslide of meat on four legs, plated over the back, with a mouth that takes up its front. Origin at its middle."""
        a = np.linspace(0, 2 * np.pi, 80, endpoint=False)
        X = [-330, -290, -200, -90, 30, 140, 214, 262]
        W, T, B = [18, 96, 176, 214, 208, 176, 146, 128], [20, 74, 128, 158, 150, 122, 92, 66], [16, 84, 138, 168, 160, 126, 60, 14]
        rings, cols = [], []
        for x in np.linspace(-330, 262, 60):
            w, up, dn = (np.interp(x, X, k) for k in (W, T, B))
            c, s = np.cos(a), np.sin(a)
            p = np.stack([np.full(80, x / 150), c * 1.5, s * 1.5], -1)
            n = fbm(p, 5, 31) - 0.5
            sagging = 0.16 * np.clip(-s, 0, 1) * np.abs(np.sin(a * 5 + x * 0.02))
            k = 1 + n * 0.42 + sagging
            rings.append(np.stack([np.full(80, x) + n * 26, c * w * k, np.where(s > 0, s * up, s * dn) * k], -1))
            cols.append(np.stack([np.clip(n * 1.6, 0, 1) * 0.5, np.clip(0.7 + n * 2.2, 0.15, 1), np.full(80, 0.5), np.ones(80)], -1))
        m.loft(rings, "M_Flesh", np.array(cols))
        # Plates grown into the back, each tilted up at the rear, with gaps where the meat shows.
        q = np.random.default_rng(4)
        for row, x in enumerate((178, 104, 24, -56, -136, -214)):
            for y in (-118, -40, 40, 118):
                w = np.interp(x, X, W)
                if abs(y) > w * 0.92:
                    continue
                z = np.interp(x, X, T) * np.sqrt(max(0.05, 1 - (y / w) ** 2)) * 1.03
                size = q.uniform(0.85, 1.25)
                loft(m, [(-58 * size, 46 * size, 16, 2, 1.2), (-10, 48 * size, 22, 4, 1.3), (44 * size, 30 * size, 12, 4, 1.2), (62 * size, 2, 2, 2, 1)], 24, at=(x + q.uniform(-10, 10), y, z - 4), basis=rot(-14 - q.uniform(0, 8), q.uniform(-8, 8), -np.degrees(np.arcsin(np.clip(y / w, -1, 1))) * 0.75))
                if q.random() < 0.6:
                    tooth(m, (x - 20, y, z + 14), (-0.7, y * 0.003, 1), q.uniform(40, 84), 9, slot="M_Shell")
        # The upper lip: a ring of muscle, rows of teeth, pits that see heat.
        lip = np.stack([np.full(40, 0.0) + 262 + 26 * np.sin(np.linspace(0, np.pi, 40)), -132 * np.cos(np.linspace(0, np.pi, 40)), -34 + 92 * np.sin(np.linspace(0, np.pi, 40))], -1)
        m.tube(lip, 23 + 6 * np.sin(np.linspace(0, 19, 40)), "M_Flesh", 16, ripple=0.1, ripple_len=30)
        for r, (drop, back, count, size) in enumerate(((16, 14, 19, 46), (10, -18, 15, 34), (6, -52, 12, 26))):
            for k in range(count):
                t = np.pi * (k + 0.7) / (count + 0.4)
                p = np.array([262 + back + 26 * np.sin(t), -(122 - 12 * r) * np.cos(t), -34 + (86 - 10 * r) * np.sin(t) - drop])
                tooth(m, p, (0.35, np.cos(t) * 0.35, -1), size * q.uniform(0.7, 1.25), size * 0.13)
        lump(m, (180, 0, -34), (96, 92, 70), "M_Maw", 8, 30, 20, 0.12)
        for s in (-1, 1):
            for k in range(4):
                at = (232 - 30 * k, s * (104 + 17 * k), 62 + 16 * (k % 2))
                m.lathe([(-10, 0), (-8, 15), (4, 17), (8, 11), (2, 8)], "M_Flesh", 16, frame((0.6, s, 0.35)), at)
                m.lathe([(0, 0), (2, 8.5)], "M_Coral", 14, frame((0.6, s, 0.35)), at)
            # Feelers beside the mouth.
            for k in range(3):
                cord(m, [(240, s * (120 + 8 * k), -20 - 14 * k), (300, s * (152 + 14 * k), -70 - 20 * k), (330 - 20 * k, s * (128 + 24 * k), -150 - 12 * k), (356 - 30 * k, s * (150 + 20 * k), -206)], 13, 1.6, "M_Flesh", 9, 26, 0.12, 14)
        # Boils along the flank that glow from the inside, and a hanging belly.
        for k in range(16):
            s = -1 if k % 2 else 1
            x = q.uniform(-230, 120)
            w = np.interp(x, X, W)
            lump(m, (x, s * w * 0.96, q.uniform(-90, 20)), np.array([1, 0.8, 1]) * q.uniform(16, 34), "M_AcidGlow" if k % 3 == 0 else "M_Pale", k, 16, 12)
        for k in range(9):
            lump(m, (q.uniform(-200, 110), q.uniform(-90, 90), -150), np.array([1.1, 1, 0.8]) * q.uniform(34, 58), "M_Pale", 30 + k, 20, 14)
        cord(m, [(-310, 0, 0), (-400, 20, -40), (-490, -30, -130), (-590, 20, -190)], 46, 4, "M_Flesh", 14, 34, 0.12, 30)
        goo(m, [((q.uniform(230, 296), q.uniform(-110, 110), q.uniform(-20, 20)), q.uniform(90, 190), q.uniform(3.4, 6)) for _ in range(15)] + [((q.uniform(-200, 120), q.uniform(-110, 110), -150), q.uniform(50, 110), q.uniform(3, 5)) for _ in range(12)], 6)

    @model
    def GlutJaw(m):
        """The lower jaw, split down the middle. It hinges at its origin and opens downwards."""
        q = np.random.default_rng(14)
        for s in (-1, 1):
            p = curve([(-26, s * 104, 6), (40, s * 118, -26), (100, s * 78, -44), (130, s * 16, -40)], 30)
            m.tube(p, 30 * np.sin(np.linspace(0.6, 2.9, 30)) ** 0.6, "M_Shell", 16, ripple=0.06, ripple_len=22)
            m.tube(p + [-6, -s * 14, 14], 15 * np.sin(np.linspace(0.6, 2.9, 30)) ** 0.6, "M_Flesh", 12)
            for k in range(4, 29, 2):
                tooth(m, p[k] + [0, -s * 6, 16], (0.1, -s * 0.25, 1), q.uniform(26, 58), 5.4)
        lump(m, (30, 0, -26), (96, 84, 24), "M_Maw", 6, 26, 16, 0.2)
        cord(m, [(-30, 0, -4), (40, 0, 14), (110, 14, 0), (176, -10, -40), (206, 4, -86)], 24, 5, "M_Maw", 14, 30, 0.10, 14)
        for k in range(6):
            web(m, (-6 + k * 18, -80 + 6 * k, 10), (-6 + k * 18, 80 - 6 * k, 4), 24, thick=3)
        goo(m, [((q.uniform(60, 134), q.uniform(-80, 80), -50), q.uniform(70, 160), q.uniform(3, 5)) for _ in range(9)], 11)

    @model
    def GlutSac(m):
        """The swelling on its back that fills before it throws. It is what to shoot. Origin at its foot."""
        a = np.linspace(0, 2 * np.pi, 48, endpoint=False)
        rings, cols = [], []
        for t in np.linspace(0.02, 0.985, 34):
            r = 92 * np.sin(t * np.pi) ** 0.6 * (1.1 - 0.25 * t)
            k = 1 + 0.18 * (fbm(np.stack([np.cos(a) * 1.7, np.sin(a) * 1.7, np.full(48, t * 3)], -1), 4, 51) - 0.5) * 2
            rings.append(np.stack([np.cos(a) * r * 1.2 * k, np.sin(a) * r * k, np.full(48, t * 160 - 20)], -1))
            vein = np.clip(1 - np.abs(np.sin(a * 6 + t * 7 + np.sin(t * 11))) * 5, 0, 1)
            cols.append(np.stack([vein * 0.5, np.ones(48), np.full(48, 0.5), vein], -1))
        m.loft(rings, "M_AcidSac", np.array(cols))
        for k in range(9):
            b = k * 2 * np.pi / 9
            d = np.array([np.cos(b) * 1.2, np.sin(b), 0])
            cord(m, [d * 92 + [0, 0, -30], d * 100 + [0, 0, 34], d * 76 + [0, 0, 92], d * 40 + [0, 0, 128]], 13, 2, "M_Flesh", 9, 20)

    @model
    def GlutThigh(m):
        bone(m, 260, 48, "M_Flesh", 5, 0, 1.35)
        for k in range(4):
            loft(m, [(-34, 34, 12, 1, 1.2), (0, 34, 16, 2, 1.3), (30, 16, 8, 2, 1.2), (42, 1, 1, 1, 1)], 18, at=(40 + k * 50, 0, 34 - k * 4), basis=rot(-10, 0, 0))
        goo(m, [((90, 10, -34), 60, 3), ((160, -8, -28), 46, 2.6)], 2)

    @model
    def GlutShin(m):
        """Ends in a splayed foot."""
        bone(m, 370, 32, "M_Shell", 7, 5, 1.4)
        for k in (-1.5, -0.5, 0.5, 1.5):
            d = unit(np.array([0.5, k * 0.75, 0.55 if abs(k) < 1 else 0.15]))
            cord(m, [np.array([330, 0, 0]), np.array([352, 0, 0]) + d * 36, np.array([366, 0, 0]) + d * 74], 20, 6, "M_Shell", 10, 14)
            tooth(m, np.array([366, 0, 0]) + d * 68, d * [0.3, 1, 1] + [0.7, 0, 0], 46, 8, slot="M_Tooth")

    # Seen for a blink, a hundred metres out.

    @model
    def FarBrute(m):
        lump(m, (0, 0, 1300), (900, 620, 520), "M_Shell", 3, 34, 24, 0.3)
        lump(m, (720, 0, 1120), (420, 300, 300), "M_Shell", 4, 26, 18, 0.3)
        for x in (-520, 380):
            for s in (-1, 1):
                m.tube(curve([(x, s * 360, 1250), (x + 90, s * 820, 1350), (x - 40, s * 900, 600), (x + 60, s * 860, -200)], 22), np.linspace(190, 70, 22), "M_Shell", 12)
        for k in range(9):
            tooth(m, (-700 + 170 * k, 0, 1650), (-0.5, 0.15 * (k % 3 - 1), 1), 420 + 160 * (k % 3), 60, slot="M_Shell")

    @model
    def FarStalk(m):
        lump(m, (0, 0, 2500), (420, 260, 300), "M_Shell", 5, 26, 18, 0.35)
        for k in range(6):
            b = k * np.pi / 3 + 0.4
            d = np.array([np.cos(b), np.sin(b), 0])
            m.tube(curve([d * 160 + [0, 0, 2450], d * 760 + [0, 0, 3050], d * 1000 + [0, 0, 1500], d * 1250 + [0, 0, -300]], 24), np.linspace(80, 22, 24), "M_Shell", 9)
        for k in range(8):
            b = k * 0.8
            m.tube(curve([(np.cos(b) * 150, np.sin(b) * 120, 2300), (np.cos(b) * 260, np.sin(b) * 200, 1700), (np.cos(b) * 200, np.sin(b) * 260, 1150 + 90 * (k % 3))], 14), np.linspace(34, 4, 14), "M_Shell", 7)

    # ---- Works --------------------------------------------------------------------------------------------------

    @model
    def RainSheet(m):
        """A tube round the eye that the falling streaks are drawn on."""
        a = np.linspace(0, 2 * np.pi, 49)
        g = np.stack([np.stack([np.cos(a) * 100, np.sin(a) * 100, np.full(49, z)], -1) for z in np.linspace(-100, 100, 5)])
        m.sheet(g, "M_Rain", uv=np.stack(np.meshgrid(np.linspace(0, 1, 49), np.linspace(0, 1, 5)), -1))

    @model
    def MountPost(m):
        """A swivel on a braced foot. The gun turns 10 above the origin."""
        S, P = "M_Steel", "M_Petrol"
        m.lathe([(-60, 0), (-60, 17), (-54, 17), (-52, 8), (-10, 7), (-6, 11), (4, 11), (6, 7), (6, 0)], S, 22, UP, wear=0.4)
        for k in range(3):
            b = rot(0, k * 120 + 60, 0)
            m.rod(b[0] * 34 + [0, 0, -58], b[0] * 6 + [0, 0, -18], 2.6, S)
        m.lathe([(-3, 12), (3, 12), (3, 9), (-3, 9)], "M_Saffron", 22, UP, (0, 0, -30))

    @model
    def MountGun(m):
        """Two barrels in one long jacket. Muzzles at 150 along +X, 8 up. Grips behind the pivot."""
        S, P = "M_Steel", "M_Petrol"
        m.prism([(-34, -8), (34, -9), (40, 0), (40, 16), (30, 24), (-26, 24), (-36, 14)], -11, 11, P, 1, 2)
        m.box((-20, -8, 24), (24, 8, 28), S, 1)
        m.prism([(-12, -22), (12, -22), (14, -8), (-14, -8)], -5, 5, S, 1, 1.2)
        for s in (-1, 1):
            m.lathe([(30, 0), (30, 5.2), (52, 5.2), (54, 3.4), (150, 3.0), (150, 1.6), (142, 1.6)], S, 14, FWD, (0, s * 5.4, 8), wear=0.6)
            m.lathe([(58, 3.7), (120, 3.4)], "M_Heat", 14, FWD, (0, s * 5.4, 8))
            m.lathe([(136, 0), (136, 5.0), (152, 5.4), (152, 2.4)], S, 12, FWD, (0, s * 5.4, 8), wear=0.7)
            # Spade grips.
            m.tube(curve([(-34, s * 7, 16), (-46, s * 13, 18), (-50, s * 15, 6), (-46, s * 13, -8), (-34, s * 7, -4)], 18), 2.0, "M_Rubber", 10)
        for k in range(8):
            m.lathe([(0, 10.8), (2.2, 11.4), (4.4, 10.8)], S, 18, FWD, (58 + k * 9.6, 0, 8), squash=0.72, wear=0.5)
        m.prism([(-14, -2), (18, -2), (18, 14), (-14, 14)], 11, 30, "M_Saffron", 1, 1.5, taper=0.95)
        for k in range(11):
            t = k / 10
            m.lathe([(-6, 0), (-6, 1.5), (4, 1.5), (8, 0.2)], "M_Copper", 8, FWD, (2, 14 + 13 * np.sin(t * 2.4), 15 + 6 * np.sin(t * 3.1) - 24 * t ** 2))
        m.box((30, -34, 2), (34, -13, 46), P, 1.4)
        m.box((30, 13, 2), (34, 34, 46), P, 1.4)
        m.box((30, -34, 34), (34, 34, 50), P, 1.4)
        stripe_y = np.linspace(-30, 24, 6)
        for y in stripe_y:
            m.prism([(y, 37), (y + 4, 37), (y + 8, 47), (y + 4, 47)], 34, 34.5, "M_Saffron", 0, 0)
        m.tube(np.array([[18, 0, 28], [18, 0, 36]]), 0.9, S, 8)
        m.lathe([(-0.8, 3.6), (0.8, 3.6), (0.8, 4.6), (-0.8, 4.6), (-0.8, 3.6)], S, 18, FWD, (18, 0, 39.6))

    @model
    def Missile(m):
        m.lathe([(-34, 0), (-34, 5), (-30, 6.4), (20, 6.4), (34, 4.6), (46, 0)], "M_Petrol", 16, FWD, wear=0.3)
        m.lathe([(6, 6.6), (14, 6.6)], "M_Saffron", 16, FWD)
        m.lathe([(-36, 0), (-34, 4.6)], "M_Exhaust", 14, FWD)
        for k in range(4):
            b = rot(0, 0, 45 + 90 * k)
            m.prism([(-34, 6), (-16, 6), (-26, 17), (-36, 17)], -0.8, 0.8, "M_Steel", 1, 0.4, m=b)

    @model
    def TurretPad(m):
        """What shows before there is anything: a bolted ring, cable ends and four corner posts."""
        m.lathe([(-6, 0), (-6, 78), (5, 78), (7, 70), (7, 52), (3, 48), (3, 0)], "M_SteelWall", 34, UP, wear=0.3)
        for k in range(8):
            b = rot(0, 45 * k, 0)
            m.lathe([(0, 0), (0, 4), (9, 4), (10, 0)], "M_Steel", 8, UP, b[0] * 62)
        for k in range(4):
            b = rot(0, 45 + 90 * k, 0)
            m.rod(b[0] * 104 + [0, 0, -10], b[0] * 104 + [0, 0, 70], 2.6, "M_Steel")
            m.lathe([(0, 0), (0, 4), (6, 4), (6, 0)], "M_Mint", 10, UP, b[0] * 104 + [0, 0, 70])
        for k in range(3):
            m.tube(curve([(20 + 6 * k, 10 * k - 10, 2), (30, 14 * k - 12, 22), (54, 20 * k - 16, 16), (74, 26 * k - 20, 2)], 14), 2.4, "M_Rubber", 8)

    @model
    def TurretBase(m):
        """A braced drum, 196 high."""
        S, P = "M_SteelWall", "M_PetrolWall"
        m.lathe([(-8, 0), (-8, 80), (10, 80), (16, 62), (26, 58), (60, 46), (150, 42), (160, 52), (186, 52), (192, 46), (196, 46), (196, 0)], P, 34, UP, wear=0.2)
        for k in range(6):
            b = rot(0, 60 * k + 30, 0)
            m.prism([(50, 6), (92, 0), (92, 12), (58, 92), (44, 112)], -5, 5, S, 1, 1.4, m=b)
            m.box((42, -13, 76), (49, 13, 136), S, 1.6, m=b)
        m.lathe([(158, 53), (166, 54), (178, 54), (186, 53)], "M_Saffron", 34, UP)
        m.box((-58, -20, 30), (-40, 20, 96), "M_Saffron", 2)
        m.box((-60, -14, 60), (-57, 14, 88), "M_Mint", 0.6)
        for s in (-1, 1):
            m.tube(curve([(-50, s * 12, 34), (-74, s * 26, 20), (-60, s * 60, 6), (-20, s * 88, -4)], 18), 3.2, "M_Rubber", 9, ripple=0.1, ripple_len=3)

    @model
    def TurretYoke(m):
        """Turns on the base. The pods tilt 44 above its origin."""
        S, P = "M_Steel", "M_Petrol"
        m.lathe([(0, 0), (0, 50), (9, 50), (12, 40), (12, 0)], S, 30, UP, wear=0.4)
        for s in (-1, 1):
            m.prism([(-26, 8), (26, 8), (14, 62), (-14, 62)], s * 20, s * 30, P, 1, 2, taper=0.96)
            m.lathe([(-7, 0), (-7, 12), (7, 12), (7, 0)], S, 18, frame((0, 1, 0)), (0, s * 31, 44), wear=0.5)
        m.lathe([(0, 0), (0, 10), (20, 13), (24, 0)], S, 18, UP, (-34, 0, 10))
        m.tube(np.array([[-34, 0, 30], [-34, 0, 108]]), 1.4, S, 8)
        m.block((-34, 0, 110), (8, 34, 5), S, 1)
        m.block((-34, 0, 114), (6, 6, 5), "M_Coral", 1)

    @model
    def TurretPods(m):
        """Two pairs of tubes and the eye between them. Muzzles at 80 along +X."""
        S, P = "M_Steel", "M_Petrol"
        m.lathe([(-34, 0), (-34, 6), (34, 6), (34, 0)], S, 16, frame((0, 1, 0)), wear=0.5)
        m.prism([(-24, -14), (22, -14), (30, 0), (22, 15), (-24, 15)], -17, 17, P, 1, 2.4)
        m.lathe([(28, 0), (28, 9), (36, 9), (36, 7), (33, 0)], S, 20, FWD, (0, 0, 1), wear=0.5)
        m.lathe([(33.5, 0), (34, 6.6)], "M_Coral", 18, FWD, (0, 0, 1))
        for s in (-1, 1):
            m.prism([(-70, -34), (74, -34), (78, -28), (78, 28), (74, 34), (-62, 34), (-74, 22)], s * 33, s * 72, P, 1, 3)
            for z in (-16, 16):
                m.lathe([(76, 15), (82, 15), (82, 12.6), (60, 12)], S, 20, FWD, (0, s * 52, z), wear=0.7)
                m.lathe([(60, 0), (60, 12)], "M_Rubber", 20, FWD, (0, s * 52, z))
                m.lathe([(62, 7), (76, 0)], "M_Saffron", 14, FWD, (0, s * 52, z))
                m.lathe([(-76, 13), (-82, 11), (-80, 8), (-70, 7)], S, 18, FWD, (0, s * 52, z), wear=0.6)
            for x in (-44, 4, 48):
                m.box((x, s * 73, -30), (x + 7, s * 75, 30), S, 0.6)
            for x in np.linspace(-58, 40, 6):
                m.prism([(x, 34), (x + 7, 34), (x + 7, 35), (x, 35)], s * 40, s * 66, "M_Saffron", 1, 0)

    @model
    def Mast(m):
        """A lattice mast, 560 high, with a dish and a wind-torn flag."""
        S = "M_SteelWall"
        m.lathe([(-10, 0), (-10, 58), (8, 58), (12, 40), (12, 0)], S, 26, UP, wear=0.3)
        def leg(k, z):
            r = np.interp(z, [0, 560], [30, 7])
            return np.array([np.cos(k * 2.0944) * r, np.sin(k * 2.0944) * r, z])
        for k in range(3):
            m.rod(leg(k, 0), leg(k, 556), 2.6, S)
            for j in range(11):
                z0, z1 = j * 50, j * 50 + 50
                m.rod(leg(k, z0), leg((k + 1) % 3, z1), 1.1, S, 6)
                m.rod(leg(k, z1), leg((k + 1) % 3, z1), 1.1, S, 6)
            b = np.array([np.cos(k * 2.0944 + 1.05), np.sin(k * 2.0944 + 1.05), 0])
            m.tube(np.array([b * 12 + [0, 0, 420], b * 130 + [0, 0, 212], b * 246 + [0, 0, 0]]), 0.8, "M_Rubber", 6)
            m.block(b * 246 + [0, 0, 4], (22, 22, 14), S, 2, (0, np.degrees(k * 2.0944 + 1.05), 0))
        d = frame((0.8, 0.3, 0.45))
        m.lathe([(0, 0), (3, 26), (12, 46), (14, 46), (5, 24), (2, 0)], "M_CeramicWall", 30, d, (12, 4, 380), wear=0.3)
        m.rod(np.array([12, 4, 380.0]), np.array([12, 4, 380]) + d[0] * 40, 1.4, S)
        m.lathe([(38, 0), (38, 4), (46, 4), (46, 0)], "M_Saffron", 12, d, (12, 4, 380))
        m.box((-40, -20, 40), (-16, 20, 110), "M_Saffron", 3)
        m.box((-42, -14, 70), (-39.5, 14, 100), "M_Mint", 0.6)
        m.lathe([(556, 0), (556, 7), (574, 7), (580, 0)], "M_Coral", 14, UP)
        m.rod((0, 0, 556), (0, 0, 660), 1.2, S)
        for z in (470, 500, 530):
            m.rod((-46, 0, z), (46, 0, z), 1.2, S)
