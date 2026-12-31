"""Models added for the siege: the rest of the Chorus, the Lethari and their machines, the squad and its buildings.

Imported by make_art.py, which owns the build loop. Same rules as there: X forward, Z up, centimetres, everything original.
"""
import numpy as np

from art_core import fbm, frame, noise3, rot, unit


def ring_path(c, r, a0=0.0, a1=2 * np.pi, n=33, x=(1, 0, 0), y=(0, 1, 0)):
    t = np.linspace(a0, a1, n)[:, None]
    return np.asarray(c, float) + np.cos(t) * r * np.asarray(x, float) + np.sin(t) * r * np.asarray(y, float)


def curve(points, n=24):
    """A smooth path through a few points."""
    p = np.asarray(points, float)
    p = np.concatenate([[2 * p[0] - p[1]], p, [2 * p[-1] - p[-2]]])
    out = []
    for t in np.linspace(0, len(p) - 3 - 1e-6, n):
        i = int(t)
        u = t - i
        a, b, c, d = p[i:i + 4]
        out.append(0.5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - a - 3 * c + d) * u ** 3))
    return np.array(out)


def register(model, A):
    from art_mire import goo, lump, tooth
    shell_loft, MESHES = A["shell_loft"], A["MESHES"]

    # ---- Chorus -------------------------------------------------------------------------------------------------

    @model
    def WeeperBody(m):
        """A hunched runner under a swollen sac. The origin is the middle of the chest, on Skirl legs."""
        shell_loft(m, [(-50, 5, 5, 4, 1), (-38, 15, 12, 10, 1.1), (-10, 21, 19, 15, 1.2), (18, 19, 17, 14, 1.3), (36, 10, 9, 9, 1.2)])
        for x, w, l in ((20, 19, 30), (0, 20, 30), (-20, 18, 30)):
            shell_loft(m, [(-l * 0.5, w, 5, 0.5, 1.2), (0, w * 0.95, 7, 1, 1.3), (l * 0.5, 1, 1, 1, 1)], 18, at=(x, 0, 9), basis=rot(-12, 0, 0))
        # Neck arches up and forward to a spout.
        neck = curve([(26, 0, 2), (48, 0, 16), (62, 0, 38), (84, 0, 44), (104, 0, 36)], 26)
        m.tube(neck, np.interp(np.linspace(0, 1, 26), [0, 0.3, 0.7, 0.9, 1], [13, 9, 8, 9.5, 6]), "M_Shell", 16, ripple=0.10, ripple_len=9)
        m.lathe([(-4, 7), (4, 8.5), (10, 6.5), (6, 4)], "M_Shell", 16, frame((1, 0, -0.38)), (103, 0, 36.5), wear=0.4)
        m.lathe([(-3, 0), (3, 4.6), (7, 4.4)], "M_Acid", 14, frame((1, 0, -0.38)), (103, 0, 36.5))
        for s in (-1, 1):
            m.tube(np.array([[80, s * 7.4, 47], [88, s * 7.6, 45], [96, s * 6, 41]]), [0.5, 1.5, 0.5], "M_Coral", 8)
            m.tube(np.array([[-34, s * 14, 0], [-8, s * 20.5, 0], [20, s * 18, -1]]), [0.4, 1.3, 0.4], "M_Acid", 6)
        # Ribs that hold the sac, open at the top so it can be hit.
        for x in (-34, -14, 6):
            m.tube(curve([(x, -19, 6), (x - 4, -30, 28), (x - 8, -22, 54), (x - 10, -12, 66)], 14), np.linspace(3.2, 0.6, 14), "M_Shell", 8)
            m.tube(curve([(x, 19, 6), (x - 4, 30, 28), (x - 8, 22, 54), (x - 10, 12, 66)], 14), np.linspace(3.2, 0.6, 14), "M_Shell", 8)
        lump(m, (-2, 0, -8), (42, 16, 12), "M_Flesh", 6, 20, 14, 0.3)
        goo(m, [((108, 0, 30), 46, 1.9), ((100, 4, 30), 30, 1.4), ((40, 6, -6), 26, 1.4), ((-10, 14, -8), 34, 1.6), ((-30, -10, -8), 40, 1.5)], 13)

    @model
    def WeeperSac(m):
        """Swells before it sprays. Origin at its base."""
        a = np.linspace(0, 2 * np.pi, 28, endpoint=False)
        rings, cols = [], []
        for t in np.linspace(0.02, 0.98, 20):
            r = 25 * np.sin(t * np.pi) ** 0.62 * (1 + 0.12 * (0.5 - t))
            lump = 1 + 0.10 * (fbm(np.stack([np.cos(a) * 1.4, np.sin(a) * 1.4, np.full(28, t * 3)], -1), 2, 91) - 0.5) * 2
            rings.append(np.stack([np.cos(a) * r * 1.25 * lump, np.sin(a) * r * lump, np.full(28, t * 50)], -1))
            vein = np.clip(1 - np.abs(np.sin(a * 5 + t * 5)) * 5, 0, 1)
            cols.append(np.stack([vein * 0.5, np.ones(28), np.full(28, 0.5), vein], -1))
        m.loft(rings, "M_AcidSac", np.array(cols))

    @model
    def BorerBody(m):
        """A squat ringed drum with a grinding mouth at +X. The origin is the middle."""
        st = [(-92, 8, 8, 8, 1), (-78, 30, 24, 22, 1.1), (-40, 46, 40, 34, 1.2), (10, 50, 45, 38, 1.2), (48, 42, 38, 34, 1.15), (66, 30, 28, 26, 1.1)]
        shell_loft(m, st, 40)
        for k, x in enumerate((-62, -38, -14, 10, 34)):
            w = np.interp(x, [s[0] for s in st], [s[1] for s in st])
            shell_loft(m, [(-20, w * 1.10, w * 1.0, 1, 1.1), (0, w * 1.08, w * 0.98, 1, 1.2), (13, w * 0.98, w * 0.9, 1, 1.2), (16, w * 0.6, w * 0.6, 1, 1.1)], 36, at=(x, 0, 2), basis=rot(-4, 0, 0))
        out = frame((1, 0, 0))
        m.lathe([(0, 30), (10, 33), (20, 28), (16, 20), (4, 16)], "M_Shell", 30, out, (62, 0, 0), wear=0.5)
        m.lathe([(0, 0), (2, 16), (10, 14)], "M_Coral", 24, out, (62, 0, 0))
        for k in range(9):
            t = k * 2 * np.pi / 9
            d = np.array([0, np.cos(t), np.sin(t)])
            m.tube(curve([d * 27 + [72, 0, 0], d * 24 + [92, 0, 0], d * 9 + [108, 0, 0]], 10), np.linspace(5.5, 0.5, 10), "M_Shell", 8)
        for s in (-1, 1):
            m.tube(np.array([[-60, s * 40, 4], [-20, s * 50, 6], [30, s * 48, 5]]), [0.6, 2.2, 0.6], "M_Coral", 8)
        for s in (-1, 1):
            m.lathe([(-3, 0), (-3, 16), (0, 18), (3, 16), (3, 0)], "M_Shell", 22, frame((0, 1, 0)), (-30, s * 16, 46))
        for k in range(9):
            t = k * 2 * np.pi / 9 + 0.35
            tooth(m, (74, np.cos(t) * 21, np.sin(t) * 21), (0.8, -np.cos(t) * 0.6, -np.sin(t) * 0.6), 22, 3)
        goo(m, [((90, 6, -22), 30, 2.4), ((84, -10, -20), 36, 2.0), ((100, 0, 6), 40, 2.0), ((10, 30, -30), 24, 2.0), ((-30, -26, -30), 26, 2.0)], 15)

    @model
    def BorerHinge(m):
        """The pale hinge that lifts clear just before each pulse. Origin at its middle."""
        m.lathe([(-15, 0), (-14, 8), (-8, 13), (8, 13), (14, 8), (15, 0)], "M_Hinge", 24, frame((0, 1, 0)))

    @model
    def HusherBody(m):
        """A dark spindle that hangs under two sails. Belly spout points along +X and down. The origin is where the sails meet."""
        shell_loft(m, [(-150, 1, 1, 1, 1), (-110, 10, 9, 9, 1.1), (-50, 24, 24, 26, 1.2), (10, 28, 26, 34, 1.3), (60, 20, 20, 24, 1.3), (100, 9, 10, 10, 1.2), (150, 0.5, 1, 1, 1)], 32, at=(0, 0, -34), basis=rot(-14, 0, 0))
        for x, w in ((40, 24), (10, 28), (-22, 27), (-54, 22), (-84, 15)):
            shell_loft(m, [(-26, w * 1.06, 11, 0.5, 1.2), (0, w, 13, 1, 1.3), (22, w * 0.5, 5, 1, 1.2), (28, 1, 1, 1, 1)], 22, at=(x, 0, -18 + x * -0.24), basis=rot(-22, 0, 0))
        # A crest that sweeps up and back, and the curved horn of the beak.
        m.tube(curve([(70, 0, -40), (92, 0, -14), (84, 0, 30), (40, 0, 62)], 20), np.linspace(8, 0.6, 20), "M_Shell", 12)
        down = frame((0.62, 0, -0.78))
        m.lathe([(-14, 10), (6, 11), (20, 7.5), (30, 4.5), (24, 3)], "M_Shell", 20, down, (44, 0, -66), wear=0.4)
        m.lathe([(0, 0), (4, 4.5), (22, 3.2)], "M_Coral", 16, down, (44, 0, -66))
        for s in (-1, 1):
            m.tube(curve([(-70, s * 17, -26), (-20, s * 27, -36), (40, s * 24, -52), (74, s * 12, -56)], 14), 1.7 * np.sin(np.linspace(0.1, 3.04, 14)), "M_Coral", 8)
        q = np.random.default_rng(66)
        for k in range(11):
            s = q.choice([-1, 1])
            x = q.uniform(-90, 30)
            L = q.uniform(150, 330)
            p = curve([(x, s * 14, -52), (x - L * 0.25, s * q.uniform(14, 44), -80 - L * 0.2), (x - L * 0.6, s * q.uniform(8, 60), -86 - L * 0.42), (x - L, s * q.uniform(0, 70), -70 - L * 0.62)], 22)
            m.tube(p, np.linspace(2.6, 0.25, 22), "M_Flesh", 6)
        lump(m, (-10, 0, -58), (70, 20, 17), "M_Flesh", 8, 22, 16, 0.3)
        goo(m, [((62, 0, -92), 80, 2.4), ((50, 5, -86), 50, 1.8), ((0, 6, -72), 60, 2.0), ((-50, -4, -60), 90, 1.8)], 17)

    @model
    def HusherSail(m):
        """One sail, unrolled along +Y. It curls over at the tip. The far one is the same mesh, mirrored and smaller."""
        t, u = np.linspace(0, 1, 60), np.linspace(0, 1, 41)
        T, U = np.meshgrid(t, u, indexing="ij")
        chord = 300 * np.sin(np.clip(T * 1.06 + 0.10, 0, 1) * np.pi) ** 0.7 + 26 * (1 - T)
        bend = T * 3.5
        y = 330 * np.sin(bend * 0.62) * (1 - 0.18 * T) + 20 * T
        z = 60 + 235 * (1 - np.cos(bend * 0.72)) - 190 * T ** 3
        fold = np.sin(U * np.pi * 14) * (2 + 9 * U)
        x = 40 - chord * (U - 0.12) - 60 * T ** 2
        droop = -110 * U ** 1.6 * np.sin(T * np.pi) + fold
        g = np.stack([x, y + fold * 0.3, z + droop], -1)
        vein = np.clip(1 - np.abs(np.sin(U * np.pi * 14)) * 3.0, 0, 1) * (0.4 + 0.6 * U)
        across = np.exp(-((((T * 9) % 1) - 0.5) / 0.05) ** 2) * 0.4
        col = np.stack([np.clip(U * 4 - 3.0, 0, 1), 0.4 + 0.6 * U, np.full_like(T, 0.5), np.maximum(vein, across)], -1)
        m.sheet(g, "M_Sail", col, uv=np.stack([T * 4, U], -1))
        lead = np.stack([x[:, 0], y[:, 0], z[:, 0]], -1)
        m.tube(np.concatenate([[[0, 0, -4]], lead]), np.linspace(9, 0.8, 61), "M_Shell", 10)

    # ---- Lethari ------------------------------------------------------------------------------------------------

    def vane(m, L, w, curl, slot="M_Indigo", at=(0, 0, 0), basis=np.eye(3), inlay=True, thick=2.4):
        """A curved enamel blade running along +X, pointed at the end, with an ivory line set into its back."""
        t, u = np.linspace(0, 1, 26), np.linspace(-1, 1, 15)
        T, U = np.meshgrid(t, u, indexing="ij")
        half = w * np.sin(np.clip(0.16 + T * 0.84, 0, 1) * np.pi) ** 0.75
        ang = curl * T
        cx = L * (np.sin(ang) / curl if abs(curl) > 1e-3 else T)
        cz = L * ((1 - np.cos(ang)) / curl if abs(curl) > 1e-3 else T * 0)
        n = np.stack([-np.sin(ang), np.zeros_like(T), np.cos(ang)], -1)
        g = np.stack([cx, U * half, cz], -1) + n * (w * 0.30 * (1 - U ** 2))[..., None]
        rim = np.clip(np.abs(U) * 9 - 8, 0, 1)
        col = np.stack([rim * 0.6, np.ones_like(T), np.full_like(T, 0.4), np.ones_like(T)], -1)
        m.sheet(g + n * thick / 2, slot, col, face=n.mean((0, 1)) if curl < 2 else None, m=basis, at=at)
        m.sheet(g - n * thick / 2, "M_Brass", col, face=-n.mean((0, 1)) if curl < 2 else None, m=basis, at=at)
        for c in (0, -1):
            m.tube((g[:, c]) @ basis + at, 1.5, "M_Brass", 6)
        if inlay:
            for side in (-0.42, 0.42):
                k = np.interp(np.linspace(0.12, 0.86, 22), t, np.arange(26)).astype(int)
                j = np.clip(np.round((side * (1 + 0.5 * np.sin(np.linspace(0, 5, 22))) + 1) * 7).astype(int), 0, 14)
                m.tube((g[k, j] + n[k, j] * (thick / 2 + 0.2)) @ basis + at, 1.0 * np.sin(np.linspace(0.2, 2.94, 22)), "M_Ivory", 6)

    @model
    def LethariPilot(m):
        """The living half: a jade mantle, gill fans and tendrils on two brass rings. Faces +X. The origin is the middle of the face."""
        a = np.linspace(0, 2 * np.pi, 36, endpoint=False)
        rings, cols = [], []
        for t in np.linspace(0, 1, 26):
            z = -20 + 62 * t
            w = np.interp(t, [0, 0.2, 0.45, 0.62, 0.8, 1], [12, 17, 18, 24, 15, 1.5])
            d = np.interp(t, [0, 0.2, 0.45, 0.62, 0.8, 1], [10, 14, 14, 16, 11, 1.2])
            frill = 1 + (0.10 * np.sin(a * 9) if 0.52 < t < 0.70 else 0)
            rings.append(np.stack([np.cos(a) * d * frill - 7 * t * t, np.sin(a) * w * frill, np.full(36, z)], -1))
            spot = noise3(np.stack([np.cos(a) * 3, np.sin(a) * 3, np.full(36, t * 6)], -1), 77)
            cols.append(np.stack([np.zeros(36), 0.75 + 0.25 * spot, spot, np.clip(spot * 2 - 1, 0, 1)], -1))
        m.loft(rings, "M_Jade", np.array(cols))
        for s in (-1, 1):
            eye = np.array([11.5, s * 9.5, 1.0])
            out = frame((0.86, s * 0.5, 0.05))
            m.lathe([(-4, 6.4), (0, 6.2), (2.6, 3.6), (3.4, 0)], "M_Visor", 20, out, eye)
            m.tube(eye + out[0] * 3.6 + np.linspace(-3.0, 3.0, 8)[:, None] * out[1], 1.0 * np.sin(np.linspace(0.3, 2.84, 8)), "M_Gold", 6)
            m.tube(ring_path(eye + out[0] * 0.5, 6.4, x=out[1], y=out[2]), 1.3, "M_Jade", 6, caps=False)
            # A heavy brow and a cheek ridge, so the face has a mood from any side.
            m.tube(curve([(13, s * 2.5, 6), (16.5, s * 8, 9.5), (11, s * 16, 9), (2, s * 21, 13)], 14), [1.2, 2.2, 2.9, 3.2, 3.2, 3.0, 2.8, 2.6, 2.3, 2.0, 1.7, 1.3, 0.9, 0.4], "M_Jade", 9)
            m.tube(curve([(12, s * 4, -8), (13.5, s * 11, -8), (6, s * 17, -4)], 10), 1.9 * np.sin(np.linspace(0.3, 2.9, 10)), "M_Jade", 8)
            # Gill fans.
            t, u = np.linspace(0.1, 1, 12), np.linspace(-0.9, 0.9, 22)
            T, U = np.meshgrid(t, u, indexing="ij")
            pleat = 1.6 * np.sin(U * 26) * T
            g = np.stack([-6 - 9 * T + pleat, s * (13 + 24 * T * np.cos(U * 0.9)), 2 + 27 * T * np.sin(U * 1.1)], -1)
            m.sheet(g, "M_Gill", np.stack([T * 0, T * 0 + 1, T * 0.6, np.clip(np.sin(U * 26), 0, 1)], -1), uv=np.stack([U, T], -1))
            c = np.array([27, s * 17, -23.0])
            m.tube(ring_path(c, 8.5, x=(0.5, 0.86 * s, 0), y=(-0.6, 0.35 * s, 0.72)), 1.3, "M_Brass", 8, caps=False)
            for k in range(2):
                m.tube(curve([(9, s * (4 + 5 * k), -17), (18, s * (9 + 6 * k), -30), (26, s * (17 + 5 * k), -30 + 3 * k), c + [-3 + 8 * k, s * 3, 6]], 18), np.linspace(3.2, 0.9, 18), "M_Jade", 9)
        for k in range(6):
            y = (k - 2.5) * 4.6
            m.tube(curve([(9, y, -16), (14 + (k % 2) * 3, y * 1.2, -30), (9, y * 1.5, -44), (14 + 3 * (k % 3), y * 1.6, -54)], 16), np.linspace(3.4, 0.6, 16), "M_Jade", 9)

    @model
    def LethariVane(m):
        """One blade of the iris in front of a pilot. It hinges at the origin and lies along +X."""
        vane(m, 62, 23, 0.95)

    @model
    def LethariThigh(m):
        """100 cm along +X."""
        for y in (-5, 5):
            m.rod((0, y, 0), (100, y * 0.5, 0), 3.4, "M_Brass", 12)
        m.lathe([(-9, 0), (-9, 11), (-6, 13), (6, 13), (9, 11), (9, 0)], "M_Brass", 22, frame((0, 1, 0)), wear=0.5)
        m.lathe([(-8, 0), (-8, 8), (-5, 10), (5, 10), (8, 8), (8, 0)], "M_Brass", 20, frame((0, 1, 0)), (100, 0, 0), wear=0.5)
        vane(m, 92, 15, 0.35, at=(4, 0, 7))
        m.rod((14, 0, -7), (62, 0, -5), 4.6, "M_Steel", 14)
        m.rod((60, 0, -5), (94, 0, -3), 2.4, "M_Brass", 10)

    @model
    def LethariShin(m):
        """100 cm along +X, ending in a split foot."""
        m.tube(curve([(0, 0, 0), (30, 0, 5), (70, 0, 3), (96, 0, 0)], 16), np.linspace(5.5, 3.0, 16), "M_Brass", 12)
        vane(m, 78, 13, 0.25, at=(2, 0, 7))
        for s in (-1, 0, 1):
            m.tube(curve([(88, 0, 0), (94, s * 6, 6 - abs(s) * 10), (100, s * 12, 4 - abs(s) * 14)], 8), np.linspace(3.2, 0.8, 8), "M_Indigo", 8)

    def hull(m, L, W, H, seed):
        """An open shell: brass ribs, a dark inner wall, and enamel vanes lapped over the back like a closed fan."""
        for k, x in enumerate(np.linspace(-0.42, 0.34, 5)):
            r = np.sqrt(max(0.05, 1 - (x / 0.56) ** 2))
            m.tube(np.stack([np.full(41, x * L), np.cos(np.linspace(0, 2 * np.pi, 41)) * W * r * 0.93, np.sin(np.linspace(0, 2 * np.pi, 41)) * H * r * 0.93], -1), 2.6, "M_Brass", 8, caps=False)
        shell_loft(m, [(-L * 0.52, W * 0.1, H * 0.1, H * 0.1, 1), (-L * 0.42, W * 0.55, H * 0.55, H * 0.5, 1), (-L * 0.15, W * 0.86, H * 0.86, H * 0.78, 1), (L * 0.10, W * 0.88, H * 0.88, H * 0.8, 1), (L * 0.16, W * 0.6, H * 0.6, H * 0.55, 1)], 36, slot="M_Steel")
        q = np.random.default_rng(seed)
        for row, (x, n, s) in enumerate(((0.34, 9, 0.74), (0.12, 9, 0.80), (-0.12, 7, 0.78), (-0.32, 5, 0.66))):
            r = np.sqrt(max(0.05, 1 - (x / 0.60) ** 2))
            for k in range(n):
                a = np.pi * (k + 0.5 * (row % 2) - (n - 1) / 2) / n * 1.32 + np.pi / 2
                d = np.array([0, np.cos(a), np.sin(a)])
                base = np.array([x * L, 0, 0]) + d * [0, W * r, H * r]
                back = unit(np.array([-1.0, 0, 0]) + d * 0.18)
                b = np.array([back, np.cross(d, back), d])
                vane(m, L * s * q.uniform(0.46, 0.54), W * 0.30, 0.55 * -1 + 0.2, "M_Indigo" if (k + row) % 3 else "M_Ivory", base, b, inlay=(k + row) % 3 == 1)
        # The lower lip, with its string of shells.
        m.tube(curve([(L * 0.22, -W * 0.86, -H * 0.1), (L * 0.42, -W * 0.5, -H * 0.62), (L * 0.46, 0, -H * 0.76), (L * 0.42, W * 0.5, -H * 0.62), (L * 0.22, W * 0.86, -H * 0.1)], 28), 4.4, "M_Brass", 10)
        for y in (-0.36, -0.12, 0.16, 0.40):
            p = np.array([L * 0.44, W * y, -H * 0.72])
            n = q.uniform(8, 18)
            m.rod(p, p - [0, 0, n], 0.6, "M_Gold", 6)
            shell_loft(m, [(-6, 0.6, 1, 1, 1), (0, 5, 1.6, 1.6, 1.1), (5, 4, 1.2, 1.2, 1), (7, 0.4, 0.4, 0.4, 1)], 12, slot="M_Ivory", at=p - [0, 0, n + 6], basis=np.array([[0, 0, -1.0], [0, 1, 0], [1, 0, 0]]))

    @model
    def StriderHull(m):
        """A one-pilot walking shell. Open at +X. The origin is the middle."""
        hull(m, 150, 58, 62, 5)
        for s in (-1, 1):
            m.lathe([(-10, 0), (-10, 13), (-5, 16), (6, 16), (10, 12), (10, 0)], "M_Brass", 24, frame((0, s, 0)), (-6, s * 54, -22), wear=0.4)

    @model
    def LethariBarrel(m):
        """A slim lance on a gimbal. Fires along +X. The origin is the gimbal."""
        x = frame((1, 0, 0))
        m.lathe([(-20, 0), (-20, 6), (-14, 8), (4, 8), (8, 5), (44, 4), (46, 6), (54, 6), (56, 4), (78, 3.2), (80, 4.6), (86, 4.2), (86, 2.4), (70, 2)], "M_Brass", 20, x, wear=0.3)
        m.lathe([(70, 0), (72, 2.2), (87, 2.0)], "M_JadeGlow", 12, x)
        vane(m, 66, 9, 0.12, at=(-14, 0, 8))
        for k in range(4):
            m.tube(ring_path((14 + k * 8, 0, 0), 5.6, x=(0, 1, 0), y=(0, 0, 1), n=17), 0.9, "M_JadeGlow" if k == 1 else "M_Gold", 6, caps=False)

    @model
    def AnchorHull(m):
        """A siege shell, half again as wide, with a breech ring for the long gun."""
        hull(m, 230, 98, 92, 9)
        m.lathe([(-26, 0), (-26, 34), (-18, 40), (18, 40), (26, 34), (26, 0)], "M_Brass", 32, frame((0, 1, 0)), (-10, 0, 100), wear=0.4)
        for s in (-1, 1):
            vane(m, 150, 34, -0.5, at=(40, s * 46, 96), basis=np.array([[-1, 0, 0.1], [0, -1, 0], [0.1, 0, 1.0]]))

    @model
    def AnchorGun(m):
        """The long gun. Fires along +X. The origin is its trunnion."""
        x = frame((1, 0, 0))
        m.lathe([(-90, 0), (-90, 20), (-80, 25), (-30, 25), (-20, 19), (60, 16), (64, 21), (82, 21), (86, 15), (190, 11), (194, 17), (214, 16), (218, 12), (218, 8), (170, 7)], "M_Brass", 30, x, wear=0.35)
        m.lathe([(160, 0), (164, 7), (219, 6.5)], "M_JadeGlow", 16, x)
        for k in range(3):
            d = rot(0, 0, k * 120)
            vane(m, 150, 17, 0.10, at=np.array([-70, 0, 24.0]) @ d, basis=d)
        for k in range(5):
            m.tube(ring_path((96 + k * 18, 0, 0), 15.5, x=(0, 1, 0), y=(0, 0, 1)), 1.6, "M_JadeGlow" if k % 2 else "M_Gold", 8, caps=False)

    @model
    def SkiffHull(m):
        """A slim flyer. The pilot lies forward under two long vanes. The origin is the middle."""
        shell_loft(m, [(-140, 1, 1, 1, 1), (-100, 14, 10, 10, 1.1), (-30, 34, 24, 26, 1.1), (20, 38, 22, 28, 1.1), (50, 30, 14, 22, 1)], 30, slot="M_Steel")
        for s in (-1, 1):
            vane(m, 200, 34, -0.45, at=(60, s * 30, 16), basis=np.array([[-0.98, s * 0.10, 0.1], [0, -1, s * 0.3], [0.1, s * 0.35, 1.0]]))
            vane(m, 130, 26, 0.5, "M_Ivory", at=(30, s * 32, -8), basis=np.array([[-0.90, s * 0.42, 0], [-s * 0.42, -0.90, 0], [0, 0, 1.0]]))
            m.tube(curve([(0, s * 30, 0), (-16, s * 70, 10), (-20, s * 104, 6)], 14), np.linspace(7, 4.5, 14), "M_Brass", 12)
        vane(m, 170, 22, -0.6, at=(30, 0, 26), basis=np.array([[-1, 0, 0.14], [0, -1, 0], [0.14, 0, 1.0]]))
        m.tube(curve([(48, -30, 0), (74, -20, -18), (80, 0, -24), (74, 20, -18), (48, 30, 0)], 20), 3.4, "M_Brass", 10)

    @model
    def SkiffRing(m):
        """A lift ring that spins round Z. Its glowing core is the weak spot."""
        m.tube(ring_path((0, 0, 0), 40, n=49), 5.0, "M_Brass", 12, caps=False, squash=1.6)
        m.tube(ring_path((0, 0, 0), 33, n=49), 2.0, "M_JadeGlow", 8, caps=False)
        m.lathe([(-9, 0), (-9, 8), (-4, 11), (4, 11), (9, 8), (9, 0)], "M_Gold", 20, frame((0, 0, 1)))
        for k in range(6):
            vane(m, 30, 7, 0.2, at=np.array([8, 0, 0]) @ rot(0, k * 60, 0), basis=rot(0, 0, 34) @ rot(0, k * 60, 0), inlay=False, thick=1.4)

    # ---- Squad --------------------------------------------------------------------------------------------------

    # Three builds on one skeleton. Marine: slate pressure armour. Burner: heavy red, with the tank. Fixer: white, with tools.
    LOOKS = dict(Marine=dict(plate="M_ArmorSlate", bulk=1.14, limb=1.16, trim="M_Saffron"),
                 Burner=dict(plate="M_ArmorRed", bulk=1.34, limb=1.36, trim="M_Rubber"),
                 Fixer=dict(plate="M_ArmorWhite", bulk=1.08, limb=1.08, trim="M_HiVis"))

    def plate(m, slot, at, basis, L, w, h, wear=1.05):
        """A thick curved plate along X with a lip at both ends."""
        shell_loft(m, [(-L / 2, w * 0.80, h * 0.35, 0.6, wear), (-L / 2 + 1.6, w * 0.97, h * 0.86, 0.8, 1.2), (-L * 0.15, w, h, 0.8, 1), (L * 0.2, w * 0.96, h * 0.95, 0.8, 1), (L / 2 - 1.6, w * 0.84, h * 0.74, 0.8, 1.2), (L / 2, w * 0.66, h * 0.3, 0.6, wear)], 24, slot=slot, at=at, basis=basis)

    def torso(m, look):
        k = LOOKS[look]
        P, B, trim = k["plate"], k["bulk"], k["trim"]
        a = np.linspace(0, 2 * np.pi, 36, endpoint=False)
        z = np.linspace(-11, 60, 32)
        w = np.interp(z, [-11, -3, 8, 18, 36, 48, 55, 60], [12, 17.5, 15.5, 15, 19, 20.5, 14, 8]) * B
        d = np.interp(z, [-11, -3, 8, 18, 36, 48, 55, 60], [10, 12, 10.5, 10.5, 13, 12, 9, 7.5]) * B
        c, s = np.cos(a), np.sin(a)
        q = 1 / (np.abs(c) ** 2.8 + np.abs(s) ** 2.8) ** (1 / 2.8)
        m.loft([np.stack([c * q * dd * (1 + 0.02 * np.sin(zz * 1.4)), s * q * ww * (1 + 0.02 * np.sin(zz * 1.4)), np.full(36, zz)], -1) for zz, ww, dd in zip(z, w, d)], "M_Weave", (0, 1, 0.5, 1))
        W, D = lambda h: np.interp(h, z, w), lambda h: np.interp(h, z, d)

        def shield(z0, z1, a0, a1, out, slot, thick=2.0, tint=0.5):
            """A slab of armour bent round the body between two heights and two angles. 0 is the front."""
            v = np.linspace(0, 1, 9)
            t = np.radians(np.linspace(a0, a1, 15))
            g = []
            for x, lift in [(0.0, -thick)] + [(x, out * np.interp(x, [0, 0.12, 0.88, 1], [0.35, 1, 1, 0.35])) for x in v] + [(1.0, -thick)]:
                h = z0 + (z1 - z0) * x
                e = np.interp(np.linspace(0, 1, 15), [0, 0.06, 0.94, 1], [0.1, 1, 1, 0.1])
                r = 1 / (np.abs(np.cos(t)) ** 2.8 + np.abs(np.sin(t)) ** 2.8) ** (1 / 2.8)
                g.append(np.stack([np.cos(t) * r * (D(h) + thick + lift * e), np.sin(t) * r * (W(h) + thick + lift * e), np.full(15, h)], -1))
            g = np.array(g)
            col = np.zeros(g.shape[:2] + (4,)) + [0, 1, tint, 1]
            col[1:3, :, 0] = col[-3:-1, :, 0] = 0.75
            col[:, :2, 0] = col[:, -2:, 0] = 0.75
            mid = np.radians((a0 + a1) / 2)
            m.sheet(g, slot, col, face=(np.cos(mid), np.sin(mid), 0))

        # Breastplate in two halves, belly lames, back plate, and a skirt of tassets.
        for side in (-1, 1):
            shield(29, 53, side * 3, side * 74, 2.6 * B, P, 2.0, 0.45)
            shield(-13, 1, side * 28, side * 88, 2.2 * B, P, 2.4, 0.6)
            shield(28, 54, side * 100, side * 176, 2.0, P, 1.8, 0.35)
        for i in range(3):
            shield(5 + i * 7.6, 12 + i * 7.6, -58 + i * 4, 58 - i * 4, 1.7, P if look != "Fixer" else "M_Weave", 1.5, 0.3 + i * 0.15)
        shield(-14, 0, -20, 20, 1.6, "M_Rubber", 2.2)
        # Raised ribs, rivets and a worn edge band break up the big plates.
        for side in (-1, 1):
            shield(41, 43.4, side * 6, side * 66, 3.7 * B, P, 2.2, 0.2)
            shield(31, 33, side * 6, side * 70, 3.5 * B, "M_Steel", 2.2, 0.2)
            shield(33, 50, side * 78, side * 98, 1.4, "M_Rubber", 1.4)
            for h in (36.5, 47.5):
                for deg in (10, 34, 58):
                    t = np.radians(side * deg)
                    r = 1 / (abs(np.cos(t)) ** 2.8 + abs(np.sin(t)) ** 2.8) ** (1 / 2.8)
                    n = unit(np.array([np.cos(t), np.sin(t), 0]))
                    m.lathe([(-1, 0), (-1, 1.0), (0.5, 0.9), (0.8, 0.5), (0.8, 0)], "M_Steel", 8, frame(n), (np.cos(t) * r * (D(h) + 1.8 + 2.6 * B), np.sin(t) * r * (W(h) + 1.8 + 2.6 * B), h), wear=0.6)
        # Belt.
        for zz, r in ((1.6, 2.2), (4.2, 1.3)):
            ring = np.stack([c * q * (D(zz) + 1.4), s * q * (W(zz) + 1.4), np.full(36, zz)], -1)
            m.tube(ring[np.r_[0:36, 0]], r, "M_Rubber", 8, caps=False)
        front = D(0) + 2.4
        # Shoulders. The bigger the soldier, the more they cover.
        for side in (-1, 1):
            up = np.array([[1, 0, 0], [0, 0.80, side * -0.6], [0, side * 0.6, 0.80]])
            y = side * W(48) * 1.04
            plate(m, P, (0, y, 50), up, 24 * B, 10.5 * B, 8.5 * B)
            plate(m, P, (0, y + side * 5.0 * B, 43), up, 20 * B, 9.0 * B, 6.0 * B)
            m.lathe([(-1, 0), (-1, 3.2), (1.4, 2.8), (1.4, 0)], trim, 16, frame((0, side * 0.8, 0.6)), (0, y + side * 4.6 * B, 50 + 7.0 * B), wear=0.4)
        m.lathe([(54, 10 * B), (60, 11.5 * B), (64, 11 * B), (64.6, 9.6 * B), (62, 7.5)], P if look != "Marine" else "M_Rubber", 28, frame((0, 0, 1)), wear=0.25)

        back = -D(38) - 1.0
        if look == "Marine":
            # A life support pack with vents, two bottles and lamps, plus magazines on the belt and chest.
            m.box((back - 15, -14, 14), (back, 14, 55), P, 2.4)
            m.box((back - 17, -10, 20), (back - 14, 10, 40), "M_Steel", 0.8)
            for h in range(5):
                m.box((back - 18, -9, 22 + h * 3.6), (back - 15, 9, 24 + h * 3.6), "M_Rubber", 0.5)
            for side in (-1, 1):
                m.rod((back - 7, side * 17.5, 12), (back - 7, side * 17.5, 50), 4.4, "M_Steel", 16)
                m.lathe([(0, 0), (0, 2.2), (4, 1.8), (4, 0)], "M_Brass", 12, frame((0, 0, 1)), (back - 7, side * 17.5, 50))
                m.box((back - 16.2, side * 11 - 1.6, 47), (back - 14.8, side * 11 + 1.6, 51), "M_Mint", 0.4)
                m.tube(curve([(back - 6, side * 12, 52), (back + 8, side * 13, 60), (6, side * 9, 61), (D(52) - 2, side * 7, 52)], 18), 1.7, "M_Rubber", 10, ripple=0.14, ripple_len=1.8)
            for y in (-15, -8, 7, 14):
                m.box((front - 3, y - 3.1, -7), (front + 3.4, y + 3.1, 4), "M_Glove", 1.2)
            m.box((D(40) + 3, 5, 38), (D(40) + 6.6, 12, 47), "M_Steel", 0.8)
            m.box((D(40) + 6.2, 6, 43), (D(40) + 7.2, 11, 45.6), "M_Mint", 0.3)
            m.box((D(48) + 2.0, -13, 46.4), (D(48) + 5.2, -5, 48.8), "M_Saffron", 0.4)
        elif look == "Burner":
            # One fat fuel tank in a cage, with gauges, valves and the hose to the projector.
            tank = [(-2, 0), (-2, 6), (1, 11), (5, 13.4), (40, 13.4), (44, 11), (47, 6), (47, 0)]
            m.lathe(tank, P, 32, frame((0, 0, 1)), (back - 15, 0, 8), wear=0.35)
            for h in (15, 31, 47):
                m.lathe([(-1.6, 13.2), (-1.6, 14.8), (1.6, 14.8), (1.6, 13.2)], "M_Steel", 32, frame((0, 0, 1)), (back - 15, 0, h), wear=0.5)
            m.lathe([(-2.4, 13.3), (-2.4, 14.0), (2.4, 14.0), (2.4, 13.3)], "M_Saffron", 32, frame((0, 0, 1)), (back - 15, 0, 39), wear=0.4)
            for side in (-1, 1):
                m.rod((back - 9, side * 18, 10), (back - 9, side * 18, 46), 5.0, "M_Copper", 18)
                m.lathe([(0, 0), (0, 3), (3, 2.6), (3, 1.2), (6, 1.2), (6, 0)], "M_Brass", 14, frame((0, 0, 1)), (back - 9, side * 18, 46))
                m.tube(curve([(back - 9, side * 18, 52), (back - 12, side * 12, 58), (back - 15, side * 4, 57)], 12), 1.5, "M_Brass", 10)
                m.box((back - 6, side * 13 - 2, 14), (back + 2, side * 13 + 2, 50), "M_Steel", 1)
            m.lathe([(0, 0), (0, 4), (4, 3.4), (5, 1.6), (9, 1.6), (9, 0)], "M_Brass", 18, frame((0, 0, 1)), (back - 15, 0, 55))
            t = np.linspace(0, 2 * np.pi, 21)
            m.tube(np.stack([back - 15 + np.cos(t) * 5, np.sin(t) * 5, np.full(21, 63.5)], -1), 0.9, "M_Coral", 8, caps=False)
            m.tube(curve([(back - 15, 13, 14), (back + 4, W(10) + 9, 2), (8, W(10) + 10, 4), (26, 16, 24)], 26), 2.3, "M_Rubber", 12, ripple=0.13, ripple_len=2.2)
            # A thick collar that comes up round the mask, and an apron against the heat.
            t = np.linspace(np.radians(58), np.radians(302), 25)
            g = np.array([np.stack([np.cos(t) * (r + 1) * 0.96, np.sin(t) * r, np.full(25, zz) + 3 * -np.cos(t)], -1) for zz, r in ((52, 17), (58, 19.5), (66, 18.4), (70, 17.0), (69, 15.2), (60, 15))])
            col = np.zeros(g.shape[:2] + (4,)) + [0, 1, 0.4, 1]
            col[2:5, :, 0] = 0.8
            m.sheet(g, P, col, face=(-1, 0, 0.2))
            m.box((D(40) + 2.6, -5, 34), (D(40) + 7, 5, 44), "M_Steel", 1.2)
            m.lathe([(0, 0), (0, 3.6), (1.4, 3.4), (1.4, 0)], "M_Heat", 18, frame((1, 0, 0)), (D(40) + 6.6, 0, 39))
            for y in (-16, 12):
                m.rod((front + 2, y - 2, 0), (front + 2, y + 6, 0), 3.2, "M_Saffron", 12)
        else:
            # A tool chest on the back with a folded arm, a work lamp and an aerial. Reflective straps.
            m.box((back - 17, -15, 12), (back, 15, 47), P, 2.0)
            m.box((back - 18.4, -13, 15), (back - 16, 13, 28), "M_HiVis", 0.8)
            m.box((back - 18.4, -13, 31), (back - 16, 13, 44), "M_Steel", 0.8)
            for y in (-8, 0, 8):
                m.rod((back - 19.4, y - 2.4, 37), (back - 19.4, y + 2.4, 37), 1.0, "M_Rubber", 8)
            m.rod((back - 8, 12, 46), (back - 11, 13, 84), 0.7, "M_Steel", 8)
            m.lathe([(0, 0), (0, 1.8), (3, 1.8), (3, 0)], "M_Coral", 10, frame((0, 0, 1)), (back - 11, 13, 83))
            m.rod((back - 8, -14, 44), (back - 6, -19, 66), 2.2, "M_HiVis", 12)
            m.rod((back - 6, -19, 66), (6, -20, 72), 1.8, "M_Steel", 12)
            m.lathe([(0, 0), (0, 3.4), (7, 4.6), (7.4, 0)], "M_Steel", 18, frame((1, 0, -0.1)), (4, -20, 72), wear=0.4)
            m.lathe([(0, 0), (0, 3.9), (0.5, 3.6), (0.5, 0)], "M_Lamp", 18, frame((1, 0, -0.1)), (11.2, -20, 71.3))
            for side in (-1, 1):
                strap = [(D(52) * 0.6, side * 9, 57), (D(46) + 3.4, side * 9.5, 46), (D(30) + 3.2, side * 9, 30), (D(12) + 2.6, side * 8, 10)]
                m.tube(curve(strap, 20), 2.6, "M_HiVis", 8, squash=0.35)
            shield(15, 19, -90, 90, 1.6, "M_HiVis", 1.8)
            for y, tall in ((-17, 9), (-10, 13), (8, 8), (15, 12)):
                m.box((front - 3, y - 3, 3 - tall), (front + 3.6, y + 3, 4), "M_Saddle", 1.2)
            m.rod((front + 1, -10, 4), (front + 1, -10, 10), 1.2, "M_Steel", 8)
            m.rod((front + 1, 15, 4), (front + 1, 15, 11), 1.0, "M_Copper", 8)

    def head(m, look):
        P, trim = LOOKS[look]["plate"], LOOKS[look]["trim"]
        if look == "Marine":
            # A wide pressure helmet. The gold tinted plate takes most of the front.
            shell_loft(m, [(-16, 5, 6, 8, 1), (-12, 11.5, 12.5, 11.5, 1.1), (-3, 14.2, 15.4, 12, 1.1), (6, 13.4, 14.2, 12, 1.1), (12, 9.6, 9, 10.5, 1.1), (14.6, 4, 3, 5, 1)], 34, slot=P, at=(1, 0, 15))
            t, u = np.linspace(-0.60, 0.62, 16), np.linspace(-1.28, 1.28, 32)
            T, U = np.meshgrid(t, u, indexing="ij")
            g = np.stack([2 + 15.4 * np.cos(U) * np.cos(T * 0.85), 14.2 * np.sin(U) * np.cos(T * 0.5), 14.5 + 15 * np.sin(T)], -1)
            m.sheet(g, "M_VisorGold", (0, 1, 0.5, 1), face=None, normals=unit(g - [-1, 0, 14.5]))
            rim = np.concatenate([g[0], g[1:, -1], g[-1, ::-1][1:], g[::-1, 0][1:]])
            m.tube(rim * [1, 1.01, 1], 1.35, "M_Rubber", 8, caps=False)
            for side in (-1, 1):
                m.lathe([(-1, 0), (-1, 5.6), (2.4, 5.0), (3, 3), (3, 0)], "M_Steel", 18, frame((0, side, 0)), (-3, side * 13.2, 13), wear=0.4)
                m.box((3, side * 14.2 - 1.8, 24), (11, side * 14.2 + 1.8, 28), "M_Steel", 0.8)
                m.box((10.6, side * 14.2 - 1.3, 24.6), (11.8, side * 14.2 + 1.3, 27.4), "M_Lamp", 0.4)
            plate(m, "M_Saffron", (-3, 0, 29.4), rot(-5, 0, 0), 20, 3.0, 2.0)
        elif look == "Burner":
            # A foundry mask: heavy brow, narrow lit slit, two filters.
            shell_loft(m, [(-14, 6, 7, 8, 1), (-10, 12.4, 13, 12, 1.1), (-2, 14.6, 15, 13, 1.1), (7, 14, 14, 13, 1.1), (13, 11, 10, 12, 1.1), (15, 8, 6, 9, 1)], 34, slot=P, at=(1, 0, 14))
            m.prism([(8, 21.5), (19, 19.5), (18.6, 24), (8, 29)], -14, 14, P, 1, 1.4, taper=0.94)
            m.prism([(10, 2), (19.5, 5), (19.5, 15.4), (10, 16)], -12.4, 12.4, "M_Steel", 1, 1.2, taper=0.96)
            m.box((14, -11.8, 15.6), (18.4, 11.8, 19.8), "M_VisorHeat", 0.6)
            for side in (-1, 1):
                f = frame(unit((1, side * 0.55, -0.35)))
                m.lathe([(-6, 0), (-6, 4.6), (0, 4.8), (1, 5.4), (5, 5.4), (5.6, 4.4), (5.6, 0)], "M_Rubber", 18, f, (17, side * 7.5, 5.5), wear=0.3)
                m.lathe([(5.5, 0), (5.5, 3.8), (6, 3.6), (6, 0)], "M_Brass", 18, f, (17, side * 7.5, 5.5))
                m.lathe([(-1, 0), (-1, 5.4), (2.4, 5.0), (3, 3), (3, 0)], "M_Steel", 18, frame((0, side, 0)), (-2, side * 13.8, 13), wear=0.4)
            for k in range(3):
                m.box((-9 + k * 6, -2.4, 27.2), (-5 + k * 6, 2.4, 31.4), "M_Steel", 0.8)
        else:
            # A clear round engineer's bowl with a white crown and a lamp.
            shell_loft(m, [(-15, 5, 7, 8, 1), (-11, 11.5, 13, 12, 1.1), (-3, 13.6, 15.6, 12, 1.1), (4, 12.6, 14.8, 11, 1.1), (8, 9, 11, 8, 1.1), (10, 4, 5, 4, 1)], 34, slot=P, at=(0, 0, 15))
            t, u = np.linspace(-0.72, 0.60, 16), np.linspace(-1.45, 1.45, 34)
            T, U = np.meshgrid(t, u, indexing="ij")
            g = np.stack([1 + 15.2 * np.cos(U) * np.cos(T * 0.9), 14.4 * np.sin(U) * np.cos(T * 0.6), 13.4 + 15 * np.sin(T)], -1)
            m.sheet(g, "M_VisorSky", (0, 1, 0.5, 1), face=None, normals=unit(g - [-1, 0, 13.4]))
            rim = np.concatenate([g[0], g[1:, -1], g[-1, ::-1][1:], g[::-1, 0][1:]])
            m.tube(rim * [1, 1.01, 1], 1.2, "M_HiVis", 8, caps=False)
            m.lathe([(0, 0), (0, 3.6), (4, 4.2), (5, 3.6), (5, 0)], "M_Steel", 18, frame((1, 0, 0)), (7, 0, 30.6), wear=0.4)
            m.lathe([(5, 0), (5, 3.1), (5.5, 2.8), (5.5, 0)], "M_Lamp", 18, frame((1, 0, 0)), (7, 0, 30.6))
            for side in (-1, 1):
                m.lathe([(-1, 0), (-1, 5.2), (2.8, 5.2), (3.4, 4), (3.4, 0)], "M_HiVis", 18, frame((0, side, 0)), (-3, side * 13, 13), wear=0.4)
            plate(m, "M_HiVis", (-5, 0, 29.8), rot(-4, 0, 0), 14, 2.6, 1.6)
        m.lathe([(-3, 9), (0, 9.6), (4, 9.2), (6, 7)], "M_Rubber", 22, frame((0, 0, 1)), wear=0.2)

    def bone(m, L, r, slot, x0, x1, over=1.0):
        t = np.linspace(0, 1, 34)
        rr = np.interp(t, [0, 0.1, 0.35, 0.85, 1], [r * 0.95, r * 1.08, r * 1.05, r * 0.80, r * 0.82]) + 0.16 * np.sin(t * L * 1.3)
        m.tube(np.stack([t * L, t * 0, t * 0], -1), rr, "M_Weave", 20)
        n = (x1 - x0) * L
        plate(m, slot, ((x0 + x1) / 2 * L, 0, r * 0.52), np.eye(3), n, r * 1.06 * over, r * 0.86 * over)
        for side in (-1, 1):
            m.box((x0 * L + 5, side * r * 0.36 - 0.7, r * 1.05 * over), (x1 * L - 6, side * r * 0.36 + 0.7, r * 1.36 * over), slot, 0.5)
        for h in (0.25, 0.8):
            x = (x0 + (x1 - x0) * h) * L
            a = np.linspace(0, 2 * np.pi, 25)
            m.tube(np.stack([np.full(25, x), np.cos(a) * r * 1.07, np.sin(a) * r * 1.07], -1), 0.9, "M_Rubber", 6, caps=False, squash=0.6)

    def thigh(m, look):
        k = LOOKS[look]
        bone(m, 44, 8.6 * k["limb"], k["plate"], 0.10, 0.82)
        if look == "Fixer":
            m.box((14, 7.5, -5), (28, 13, 6), "M_Saddle", 1.4)
        if look == "Marine":
            m.box((13, 8.6, -5), (27, 13, 5), "M_Glove", 1.2)

    def shin(m, look):
        k = LOOKS[look]
        L, P = k["limb"], k["plate"]
        bone(m, 46, 6.9 * L, P, 0.10, 0.80, 1.05)
        # Knee cup, then a boot with a real sole and toe.
        m.lathe([(-4, 0), (-4, 6.4 * L), (0, 7.8 * L), (4, 6.8 * L), (6, 3 * L), (6, 0)], P, 20, frame((0, 0, 1)), (0, 0, 3), wear=0.4)
        m.lathe([(5.6, 0), (5.6, 2.6 * L), (7, 2.2 * L), (7, 0)], k["trim"], 14, frame((0, 0, 1)), (0, 0, 3), wear=0.4)
        m.tube(np.stack([np.linspace(30, 45, 8), np.zeros(8), np.zeros(8)], -1), np.array([7.0, 7.4, 7.2, 7.0, 6.9, 7.0, 7.4, 7.2]) * L, "M_Rubber", 18)
        shell_loft(m, [(-9, 4.6, 4, 1, 1), (-6, 6.6, 8, 1, 1.1), (4, 7.0, 8, 1, 1.1), (13, 6.6, 5, 1, 1.1), (18, 4.6, 2.6, 1, 1)], 24, slot=P if look == "Burner" else "M_Rubber", at=(49.4, 0, 1), basis=np.array([[0, 0, 1.0], [0, 1.0, 0], [-1.0, 0, 0]]) * L)
        m.box((48.6, -6.8 * L, -9 * L), (51.6, 6.8 * L, 19 * L), "M_Rubber", 0.8)

    def arms(m, look):
        """Both arms on a long tool. The origin is the tool's own, so any kit fits the hands. Shoulders sit behind and below."""
        k = LOOKS[look]
        L, P, wide = k["limb"], k["plate"], (k["bulk"] - 1) * 14
        for side, shoulder, elbow, hand in ((1, (-34, 14 + wide, -4), (-20, 25 + wide, -25), (-5, 2, -7)), (-1, (-34, -28 - wide, -4), (-8, -27 - wide * 0.6, -24), (21, -1.5, -4))):
            p = curve([shoulder, np.add(shoulder, elbow) / 2 + [0, side * 2, -1], elbow, np.add(elbow, hand) / 2, hand], 38)
            t = np.linspace(0, 1, 38)
            m.tube(p, (np.interp(t, [0, 0.3, 0.5, 0.7, 1], [6.8, 6.4, 5.8, 5.4, 3.9]) + 0.14 * np.sin(t * 60)) * L, "M_Weave", 18)
            for a, b, r in ((0.04, 0.42, 7.2 * L), (0.56, 0.90, 5.9 * L)):
                i, j = int(a * 37), int(b * 37)
                f = frame(p[j] - p[i], (0, side * 0.8, 0.6))
                plate(m, P, (p[i] + p[j]) / 2 + f[2] * r * 0.42, f, np.linalg.norm(p[j] - p[i]), r, r * 0.85)
            m.lathe([(-3, 0), (-3, 4.2 * L), (0, 4.8 * L), (3, 3.6 * L), (3, 0)], P, 16, frame((0, side, -0.4)), elbow, wear=0.4)
            f = frame(unit(np.subtract(hand, elbow)), (0, 0, 1))
            m.lathe([(-9, 4.4 * L), (-8, 5.8 * L), (-4, 5.6 * L), (-3, 4.2 * L)], k["trim"], 18, f, hand, wear=0.3)
            shell_loft(m, [(-4, 3.4, 3, 3, 1), (1, 5.2, 4, 4, 1.2), (6, 4.8, 3.6, 3.6, 1.2), (9.5, 2.4, 2, 2, 1)], 18, slot="M_Glove", at=hand, basis=f)

    for look in LOOKS:
        for part, make in (("Torso", torso), ("Head", head), ("Arms", arms), ("Thigh", thigh), ("Shin", shin)):
            def build(m, make=make, look=look):
                make(m, look)
            MESHES["SM_%s%s" % (look, part)] = build

    for far in ("Tine", "Kiln", "Spindle"):
        # The same tools, instanced in other hands. The held copies draw in first-person space, so these are separate assets.
        MESHES["SM_%sFar" % far] = MESHES["SM_" + far]

    # ---- Buildings ----------------------------------------------------------------------------------------------

    @model
    def Barracks(m):
        """A long low hall behind the line. The hatch faces +X. The origin is the middle of the floor. RFELane.cpp blocks 700 by 1000 by 290."""
        panel, shingles, stripe, bolt = A["panel"], A["shingles"], A["stripe"], A["bolt"]
        X, Y, H = 330, 490, 250
        for s in (-1, 1):
            m.box((-X, s * Y - 10, 0), (X, s * Y + 10, H), "M_Petrol", 2)
            m.box((X - 12, s * 110, 0), (X + 8, s * Y, H), "M_Petrol", 2)
        m.box((-X - 8, -Y, 0), (-X + 12, Y, H), "M_Petrol", 2)
        m.box((X - 12, -110, 224), (X + 8, 110, H), "M_Petrol", 2)
        m.box((-X - 20, -Y - 26, H), (X + 26, Y + 26, H + 14), "M_Steel", 3)
        m.box((-X, -Y, -4), (X, Y, 3), "M_Deck", 1)
        for s in (-1, 1):
            up = unit(np.array([-s * 1.0, 0, 0.34]))
            shingles(m, np.array([s * (X + 24.0), 0, H + 12]), (0, 1, 0), up, Y * 2 + 50, Y * 2 + 20, 350, 8, 58)
        m.box((-22, -Y - 24, H + 118), (22, Y + 24, H + 134), "M_Rust", 3)
        # Front: ribs, plates, and a glowing number board over the hatch.
        for y in (-470, -300, -130, 130, 300, 470):
            m.prism([(X + 8, 0), (X + 54, 0), (X + 30, H), (X + 8, H)], y - 9, y + 9, "M_Petrol", 1, 1.6)
        for s in (-1, 1):
            for k in range(2):
                a, b = s * (140 + 170 * k), s * (290 + 170 * k)
                panel(m, (X + 8, a, 20), (X + 8, b, 118), 0, 1, "M_Rust" if k else "M_Steel")
                panel(m, (X + 8, a, 124), (X + 8, b, 226), 0, 1, "M_Petrol")
            stripe(m, min(s * 114, s * 126), max(s * 114, s * 126) + 0.01, 20, 220, X + 8.4, 1, 0, 1)
            m.tube(curve([(X + 20, s * 118, 226), (X + 44, s * 124, 236), (X + 60, s * 124, 226)], 10), 2, "M_Steel", 8)
        m.box((X + 6, -86, 228), (X + 14, 86, 246), "M_Lamp", 1)
        m.box((X - 14, -106, 0), (X - 6, 106, 222), "M_Rubber", 0.5)
        m.box((X + 8, -112, 0), (X + 96, 112, 5), "M_Deck", 1.5)
        for y in (-380, -160, 90, 330):
            m.rod((-40, y, H + 100), (-40, y, H + 190), 9, "M_Steel", 14)
            m.lathe([(0, 9), (4, 16), (14, 16), (20, 0)], "M_Rust", 16, frame((0, 0, 1)), (-40, y, H + 186))

    @model
    def Junction(m):
        """The yellow box outside each bunker. Shield charge goes in here and new levels bolt on. Faces +X."""
        m.box((0, -26, -34), (15, 26, 34), "M_Saffron", 2.2)
        m.box((14, -21, -8), (18, 21, 28), "M_Steel", 1.4)
        m.box((17.4, -16, 0), (18.6, 16, 22), "M_Mint", 0.4)
        for y in (-15, 0, 15):
            m.lathe([(0, 5.4), (4, 5.4), (5, 4), (5, 0)], "M_Steel", 18, frame((1, 0, 0)), (14.4, y, -21), wear=0.5)
            m.lathe([(4, 0), (5.6, 2.6), (6, 0)], "M_Copper", 12, frame((1, 0, 0)), (14.4, y, -21))
        for s in (-1, 1):
            m.tube(curve([(8, s * 18, 33), (9, s * 19, 60), (3, s * 24, 92), (0, s * 24, 130)], 18), 3.2, "M_Rubber", 12, ripple=0.10, ripple_len=2.4)
        # The copper fork that marks every working side.
        for s in (-1, 1):
            m.tube(np.array([[18.4, s * 3, -6], [18.4, s * 7.5, 2], [18.4, s * 7.5, 12]]), 1.2, "M_Copper", 8)

    @model
    def Emitter(m):
        """A shield post for a roof corner. One lights up per level."""
        up = frame((0, 0, 1))
        m.lathe([(0, 0), (0, 13), (6, 13), (9, 8), (30, 6.5), (33, 10), (38, 10), (41, 6), (41, 0)], "M_Steel", 20, up, wear=0.4)
        m.lathe([(41, 5), (52, 7.5), (60, 5), (64, 0)], "M_Mint", 18, up)
        for k in range(3):
            d = rot(0, k * 120, 0)
            m.tube(np.array([[9, 0, 34], [13, 0, 48], [9, 0, 64], [4, 0, 70]]) @ d, [1.8, 1.6, 1.2, 0.4], "M_Copper", 8)

    @model
    def Locker(m):
        """An outdoor stand that always holds a Spindle. The origin is the ground under it. Faces +X."""
        m.box((-22, -52, 0), (18, 52, 10), "M_Steel", 2)
        m.box((-22, -46, 10), (-14, 46, 168), "M_Petrol", 2)
        for s in (-1, 1):
            m.box((-22, s * 46 - 4, 10), (6, s * 46 + 4, 172), "M_Saffron", 1.6)
        m.box((-26, -56, 170), (22, 56, 180), "M_Steel", 2)
        m.box((-15, -30, 148), (-12, 30, 162), "M_Lamp", 0.8)
        m.block((-8, 6, 110), (10, 26, 5), "M_Rubber", 0.8)
        m.block((-8, -20, 96), (10, 14, 5), "M_Rubber", 0.8)

    @model
    def Sandbags(m):
        """A broken row of filled salt sacks, 220 wide and 60 high, for soldiers who hold outside."""
        q = np.random.default_rng(12)
        for row, n in enumerate((5, 4, 3)):
            for k in range(n):
                y = (k - (n - 1) / 2) * 44 + q.uniform(-4, 4)
                shell_loft(m, [(-22, 4, 4, 3, 1), (-16, 12, 9, 8, 1.2), (0, 14, 11, 9, 1.25), (16, 12, 9, 8, 1.2), (22, 4, 4, 3, 1)], 18, slot="M_Glove", at=(q.uniform(-3, 3), y, 9 + row * 18), basis=rot(q.uniform(-4, 4), 90 + q.uniform(-9, 9), q.uniform(-5, 5)))

    @model
    def Crack(m):
        """Damage on a wall that faces +X, 100 across at full size. The glowing edge is slot M_Weld."""
        q = np.random.default_rng(31)
        for k in range(8):
            a = k * np.pi / 4 + q.uniform(-0.25, 0.25)
            r, p = 0.0, [np.array([1.0, 0, 0])]
            for j in range(5):
                a += q.uniform(-0.5, 0.5)
                r = q.uniform(6, 11)
                p.append(p[-1] + [0, np.cos(a) * r, np.sin(a) * r])
            m.tube(np.array(p), np.linspace(2.2, 0.3, 6), "M_Weld", 6, squash=1.0)
        for k in range(7):
            a = k * 2 * np.pi / 7 + q.uniform(-0.2, 0.2)
            c = np.array([4.0, np.cos(a) * 26, np.sin(a) * 26])
            s = q.uniform(11, 17)
            poly = [(-s, -s * 0.5), (s * 0.4, -s * 0.8), (s, s * 0.2), (0, s * 0.8)]
            m.prism(poly, -1.2, 1.2, "M_Steel", 0, 0.5, m=rot(q.uniform(-24, 24), q.uniform(-24, 24), np.degrees(a)), at=c)
        m.lathe([(-1, 0), (-1, 15), (1.2, 12), (1.6, 0)], "M_Rubber", 11, frame((1, 0, 0)))

    @model
    def Wreck(m):
        """What a fallen bunker wears: a broken roof, a blocked hatch and shut slits. Same origin as the bunker."""
        q = np.random.default_rng(77)
        for k in range(46):
            c = np.array([q.uniform(-320, 330), q.uniform(-400, 400), 0.0])
            c[2] = 284 + q.uniform(0, 40)
            s = q.uniform(40, 95)
            m.prism([(-s, -s * 0.6), (s * 0.5, -s * 0.7), (s, 0), (s * 0.2, s * 0.7), (-s * 0.8, s * 0.4)], -3, 3, "M_Ceramic" if k % 3 else "M_Rust", 2, 0.8, m=rot(q.uniform(-38, 38), q.uniform(0, 360), q.uniform(-38, 38)), at=c)
        for k in range(9):
            y = q.uniform(-360, 360)
            a, b = np.array([q.uniform(-300, 0), y, 280]), np.array([q.uniform(100, 420), y + q.uniform(-140, 140), q.uniform(120, 420)])
            m.tube(curve([a, (a + b) / 2 + [0, 0, q.uniform(30, 90)], b], 12), 7, "M_Steel", 8)
        # Shut slits.
        for y in range(-300, 170, 60):
            m.block((292, y + 30, 198), (14, 62, 40), "M_Rust", 1.2, (q.uniform(-5, 5), q.uniform(-4, 4), q.uniform(-6, 6)))
        for s in (-1, 1):
            for x in range(-40, 210, 62):
                m.block((x + 31, s * 372, 198), (64, 14, 40), "M_Rust", 1.2, (q.uniform(-4, 4), q.uniform(-4, 4), q.uniform(-6, 6)))
        # The hatch is buried.
        for k in range(26):
            s = q.uniform(18, 46)
            m.block((-318 + q.uniform(-60, 20), q.uniform(-80, 80), q.uniform(0, 170)), (s, s * q.uniform(0.6, 1.4), s * q.uniform(0.3, 0.8)), "M_Rust" if k % 2 else "M_Petrol", 1.5, tuple(q.uniform(-50, 50, 3)))
        m.box((-300, -78, 0), (-272, 78, 216), "M_Steel", 1)

    @model
    def Step(m):
        """The folding step a soldier stands on at a slit. 30 high."""
        m.box((-20, -24, 26), (20, 24, 30), "M_Deck", 0.8)
        for x in (-16, 16):
            for y in (-20, 20):
                m.rod((x, y, 0), (x * 0.8, y, 27), 1.4, "M_Steel", 8)
