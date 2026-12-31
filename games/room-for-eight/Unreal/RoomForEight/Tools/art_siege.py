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
            m.tube(p, np.linspace(2.6, 0.25, 22), "M_Shell", 6)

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
        col = np.stack([np.clip(U * 8 - 7.2, 0, 1), 0.4 + 0.6 * U, np.full_like(T, 0.5), np.maximum(vein, across)], -1)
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

    @model
    def TrooperTorso(m):
        """Hips to collar in a dark woven suit under overlapping white ribs. The origin is the hip joint, 92 cm up."""
        a = np.linspace(0, 2 * np.pi, 32, endpoint=False)
        z = np.linspace(-9, 60, 30)
        w = np.interp(z, [-9, -2, 8, 18, 36, 48, 55, 60], [11, 16.5, 15.5, 14.5, 18.5, 20.5, 14, 7.5])
        d = np.interp(z, [-9, -2, 8, 18, 36, 48, 55, 60], [9, 11, 10, 9.8, 12.5, 11.5, 8.5, 7])
        c, s = np.cos(a), np.sin(a)
        k = 1 / (np.abs(c) ** 2.6 + np.abs(s) ** 2.6) ** (1 / 2.6)
        rings = [np.stack([c * k * dd * (1 + 0.018 * np.sin(zz * 1.4)), s * k * ww * (1 + 0.018 * np.sin(zz * 1.4)), np.full(32, zz)], -1) for zz, ww, dd in zip(z, w, d)]
        m.loft(rings, "M_Weave", (0, 1, 0.5, 1))
        # Rib plates lap down the back and round the sides, open at the breastbone.
        for r in range(6):
            zz = 50 - r * 7.6
            ww, dd = np.interp(zz, z, w) + 1.6, np.interp(zz, z, d) + 1.8
            for side in (-1, 1):
                t = np.linspace(0.10, 2.30 - 0.16 * r, 16)
                ang = np.pi - side * t
                out = np.stack([np.cos(ang) * dd, np.sin(ang) * ww], -1)
                g = []
                for v, lift in ((0, 0.0), (0.12, 1.2), (0.8, 1.7), (1, 0.4)):
                    g.append(np.stack([out[:, 0] * (1 + lift * 0.055), out[:, 1] * (1 + lift * 0.045), zz + 4.4 - v * 9.4 - 1.6 * t], -1))
                g = np.array(g)
                col = np.zeros(g.shape[:2] + (4,)) + [0, 1, 0.3 + 0.08 * r, 1]
                col[0, :, 0] = col[-1, :, 0] = 0.8
                m.sheet(g, "M_Ceramic", col, face=None, normals=unit(np.stack([g[..., 0] / dd ** 2, g[..., 1] / ww ** 2, np.zeros(g.shape[:2]) + 0.01], -1)))
        for zz, r in ((-1, 1.8), (2.4, 1.2)):
            m.tube(np.stack([c * k * (np.interp(zz, z, d) + 0.8), s * k * (np.interp(zz, z, w) + 0.8), np.full(32, zz)], -1)[np.r_[0:32, 0]], r, "M_Rubber", 8, caps=False)
        for y in (-12, -5, 4, 11):
            m.box((9.5, y - 2.8, -5), (14, y + 2.8, 4), "M_Glove", 1.0)
        # Pressure pack with one saffron stripe, and the hose to the collar.
        m.box((-20, -10, 16), (-11, 10, 46), "M_Petrol", 1.6)
        m.box((-20.6, -10.2, 34), (-13, 10.2, 38), "M_Saffron", 0.3)
        for y in (-5, 5):
            m.rod((-17, y, 13), (-17, y, 50), 3.4, "M_Steel", 14)
        m.tube(curve([(-15, 7, 48), (-8, 13, 58), (3, 10, 61)], 14), 1.4, "M_Rubber", 10, ripple=0.14, ripple_len=1.6)
        for side in (-1, 1):
            shell_loft(m, [(-10, 3, 3, 1, 1), (-5, 9, 7, 2, 1.1), (3, 9.5, 7.5, 2, 1.1), (10, 4, 3, 1, 1)], 18, slot="M_Ceramic", at=(0, side * 21, 49), basis=np.array([[1, 0, 0], [0, 0.86, side * -0.5], [0, side * 0.5, 0.86]]))
        m.lathe([(56, 9), (60, 9.6), (63, 8.6), (63, 6)], "M_Rubber", 22, frame((0, 0, 1)), wear=0.2)

    @model
    def TrooperHead(m):
        """A compact sealed helmet. One saffron band marks the brow. The origin is the neck joint."""
        shell_loft(m, [(-13, 4, 5, 6, 1), (-9.5, 9, 10, 9, 1.1), (-2, 11.2, 12.6, 10, 1.1), (6, 10.4, 11.4, 10, 1.1), (11, 7.6, 7, 8.5, 1.1), (13.4, 3, 2.5, 4, 1)], 32, slot="M_Rubber", at=(1, 0, 14))
        # A wide smoked plate wraps the face.
        t, u = np.linspace(-0.62, 0.55, 14), np.linspace(-1.25, 1.25, 28)
        T, U = np.meshgrid(t, u, indexing="ij")
        g = np.stack([1.4 + 13.0 * np.cos(U) * np.cos(T * 0.9), 11.6 * np.sin(U) * np.cos(T * 0.55), 13 + 12.6 * np.sin(T)], -1)
        m.sheet(g, "M_Visor", (0, 1, 0.5, 1), face=None, normals=unit(g - [-1, 0, 13]))
        band = np.stack([1.2 + 13.3 * np.cos(u) * 0.92, 12.1 * np.sin(u) * 0.95, np.full(28, 20.8)], -1)
        m.tube(band, 1.25, "M_Saffron", 8, squash=0.6)
        for side in (-1, 1):
            m.lathe([(-1, 0), (-1, 4.6), (1.4, 4.2), (2, 2.6), (2, 0)], "M_Ceramic", 18, frame((0, side, 0)), (-2, side * 11, 12), wear=0.4)
        m.lathe([(-2, 0), (-2, 3.8), (2, 3.4), (3, 2), (3, 0)], "M_Steel", 16, frame((1, 0, -0.5)), (11.6, 0, 5.4), wear=0.4)
        shell_loft(m, [(-12, 2, 1.5, 0.5, 1), (0, 4.4, 2.4, 0.5, 1), (11, 2, 1.4, 0.5, 1)], 14, slot="M_Ceramic", at=(-2.5, 0, 25.4), basis=rot(-6, 0, 0))

    def bone(m, L, r, plate):
        t = np.linspace(0, 1, 30)
        rr = np.interp(t, [0, 0.1, 0.35, 0.85, 1], [r * 0.95, r * 1.08, r * 1.05, r * 0.78, r * 0.8]) + 0.10 * np.sin(t * L * 1.3)
        m.tube(np.stack([t * L, t * 0, t * 0], -1), rr, "M_Weave", 18)
        x0, x1 = plate
        shell_loft(m, [(x0 * L, r * 0.5, 1.4, 0.4, 1), (x0 * L + 3, r * 0.98, r * 0.62, 0.5, 1.05), (x1 * L - 5, r * 0.82, r * 0.52, 0.5, 1.05), (x1 * L, r * 0.4, 1.2, 0.4, 1)], 18, slot="M_Ceramic", at=(0, 0, r * 0.62))

    @model
    def TrooperThigh(m):
        """44 cm along +X. +Z is the front of the leg."""
        bone(m, 44, 8.2, (0.16, 0.80))

    @model
    def TrooperShin(m):
        """46 cm along +X to the ankle, with the boot. +Z is the front."""
        bone(m, 46, 6.4, (0.06, 0.78))
        m.lathe([(-3, 0), (-3, 6.4), (0, 7.2), (4, 6.2), (5, 0)], "M_Ceramic", 16, frame((0, 0, 1)), (0, 0, 2.5), wear=0.4)
        m.tube(np.stack([np.linspace(33, 47, 8), np.zeros(8), np.zeros(8)], -1), [6.4, 6.8, 6.6, 6.4, 6.3, 6.4, 6.8, 6.6], "M_Rubber", 16)
        m.box((43, -5.2, -8), (50, 5.2, 17), "M_Rubber", 1.8)
        m.box((49.4, -5.6, -8.6), (51.4, 5.6, 17.8), "M_Steel", 0.4)

    @model
    def TrooperArms(m):
        """Both arms on a long tool. The origin is the tool's own, so any kit fits the hands. Shoulders sit behind and below."""
        for side, shoulder, elbow, hand in ((1, (-34, 13, -3), (-20, 22, -24), (-5, 2, -7)), (-1, (-34, -27, -3), (-8, -24, -22), (21, -1.5, -4))):
            p = curve([shoulder, np.add(shoulder, elbow) / 2 + [0, side * 2, -1], elbow, np.add(elbow, hand) / 2, hand], 34)
            t = np.linspace(0, 1, 34)
            m.tube(p, np.interp(t, [0, 0.3, 0.5, 0.7, 1], [6.4, 5.8, 5.2, 4.9, 3.6]) + 0.12 * np.sin(t * 60), "M_Weave", 16)
            for a, b, r in ((0.10, 0.40, 6.2), (0.58, 0.90, 5.0)):
                i, j = int(a * 33), int(b * 33)
                f = frame(p[j] - p[i], (0, side * 0.8, 0.6))
                L = np.linalg.norm(p[j] - p[i])
                shell_loft(m, [(0, r * 0.5, 1, 0.4, 1), (2.5, r * 0.95, r * 0.55, 0.4, 1), (L - 3, r * 0.8, r * 0.48, 0.4, 1), (L, r * 0.4, 1, 0.4, 1)], 16, slot="M_Ceramic", at=p[i] + f[2] * r * 0.62, basis=f)
            f = frame(unit(np.subtract(hand, elbow)), (0, 0, 1))
            shell_loft(m, [(-4, 3, 2.6, 2.6, 1), (1, 4.6, 3.4, 3.4, 1.2), (6, 4.2, 3.0, 3.0, 1.2), (9, 2, 1.6, 1.6, 1)], 16, slot="M_Glove", at=hand, basis=f)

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
