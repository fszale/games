"""Small geometry and noise toolbox for make_art.py. Plain numpy, no Unreal.

A Mesh is a soup of triangles. Every corner carries a position, a shading normal, a UV and a mask colour:
  red    edge wear, 1 on a bevel
  green  open to the sky, 0 in a crack
  blue   one random value per piece, for tint variation
  alpha  free use, per material
Winding is fixed at save time from the normals, so builders never have to think about it.
"""
import struct
from concurrent.futures import ThreadPoolExecutor

import numpy as np

rng = np.random.default_rng(808)
_pool = ThreadPoolExecutor(16)


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def rot(pitch=0, yaw=0, roll=0):
    """Unreal's FRotator as a matrix whose rows are the local X, Y and Z axes."""
    p, y, r = np.radians([pitch, yaw, roll])
    sp, cp, sy, cy, sr, cr = np.sin(p), np.cos(p), np.sin(y), np.cos(y), np.sin(r), np.cos(r)
    return np.array([[cp * cy, cp * sy, sp],
                     [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp],
                     [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]])


def frame(x, up=(0, 0, 1)):
    """Rows: x, then y and z with z near up."""
    x = unit(x)
    y = np.cross(up, x)
    if np.linalg.norm(y) < 1e-4:
        y = np.cross((0, 1, 0), x)
    y = unit(y)
    return np.array([x, y, np.cross(x, y)])


# Noise

def _hash(i, j, k, seed):
    n = (i * 374761393 + j * 668265263 + k * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFFFF) / 0xFFFFFF


def noise3(p, seed=0):
    """Smooth value noise, 0 to 1. Large fields are split over threads."""
    p = np.asarray(p, float)
    if p.size > 600000:
        flat = p.reshape(-1, 3)
        return np.concatenate(list(_pool.map(lambda q: noise3(q, seed), np.array_split(flat, len(flat) // 60000)))).reshape(p.shape[:-1])
    f = np.floor(p).astype(np.int64)
    t = p - f
    t = t * t * t * (t * (t * 6 - 15) + 10)
    out = 0
    for c in range(8):
        d = np.array([c & 1, c >> 1 & 1, c >> 2 & 1])
        w = np.prod(np.where(d, t, 1 - t), axis=-1)
        q = f + d
        out = out + w * _hash(q[..., 0], q[..., 1], q[..., 2], seed)
    return out


def fbm(p, octaves=4, seed=0, ridged=False):
    p = np.asarray(p, float)
    total, gain, norm = 0, 1.0, 0
    for o in range(octaves):
        n = noise3(p * 2 ** o + o * 17.3, seed + o)
        if ridged:
            n = 1 - np.abs(2 * n - 1)
        total, norm, gain = total + n * gain, norm + gain, gain * 0.5
    return total / norm


class Mesh:
    def __init__(self):
        self.parts, self.slots = [], []

    def slot(self, name):
        if name not in self.slots:
            self.slots.append(name)
        return self.slots.index(name)

    def add(self, p, n, slot, color=(0, 1, 0.5, 1), uv=None, uv_scale=1.0, face=None):
        """face, when given, sets the winding per triangle. p and n are (T, 3, 3). color broadcasts to (T, 3, 4). UVs default to a box projection in metres."""
        p, n = np.asarray(p, float), unit(n)
        if len(p) == 0:
            return
        c = np.broadcast_to(np.asarray(color, float), p.shape[:2] + (4,)).copy()
        if uv is None:
            m = n.sum(1)
            axis = np.abs(m).argmax(1)
            u_axis, v_axis = np.array([1, 0, 0])[axis], np.array([2, 2, 1])[axis]
            t = np.arange(len(p))[:, None]
            k = np.arange(3)[None]
            uv = np.stack([p[t, k, u_axis[:, None]], p[t, k, v_axis[:, None]]], -1) / 100 * uv_scale
            # Offset by piece, so neighbours never share the same scratch.
            uv = uv + c[..., 2:3] * [7.3, 3.7]
        if face is not None:
            back = (np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]) * face).sum(-1) > 0
            p, n, c, uv = p.copy(), n.copy(), c, np.array(uv, float)
            for a in (p, n, uv, c):
                a[back] = a[back][:, [0, 2, 1]]
        self.parts.append((p, n, np.asarray(uv, float), c, np.full(len(p), self.slot(slot), np.uint8)))

    def join(self, other, m=np.eye(3), at=(0, 0, 0), scale=1.0):
        """Adds a turned and moved copy. Unlike the component transforms this bakes the texture in place too."""
        for p, n, uv, c, s in other.parts:
            names = np.array([self.slot(x) for x in other.slots], np.uint8)
            self.parts.append((p * scale @ m + at, n @ m, uv, c, names[s]))
        return self

    # Flat sided solids

    def solid(self, verts, faces, slot, bevel=0.6, rim=None, tint=None, wear=1.0, m=np.eye(3), at=(0, 0, 0)):
        """A convex or gently concave solid. Every edge gets a bevel shaded into both faces, and a worn rim."""
        v = np.asarray(verts, float)
        middle = v.mean(0)
        tint = rng.random() if tint is None else tint
        rim = bevel * 2.5 if rim is None else rim
        tris, norms, cols = [], [], []
        ring, normal, edges, around = {}, {}, {}, {}

        def emit(pts, ns, ws):
            for i in range(1, len(pts) - 1):
                tris.append([pts[0], pts[i], pts[i + 1]])
                norms.append([ns[0], ns[i], ns[i + 1]])
                cols.append([[ws[k] * wear, 1, tint, 1] for k in (0, i, i + 1)])

        def inset(pts, n, d):
            out = []
            for i in range(len(pts)):
                a, b, c = pts[i - 1], pts[i], pts[(i + 1) % len(pts)]
                e, f = unit(b - a), unit(c - b)
                p, q = np.cross(n, e), np.cross(n, f)
                out.append(b + d * (p + q) / max(0.25, 1 + p @ q))
            return np.array(out)

        for fi, face in enumerate(faces):
            pts = v[list(face)]
            n = np.zeros(3)
            for i in range(len(pts)):
                n += np.cross(pts[i] - pts[0], pts[(i + 1) % len(pts)] - pts[0])
            n = unit(n)
            if n @ (pts.mean(0) - middle) < 0:
                n, face, pts = -n, tuple(face)[::-1], pts[::-1]
            normal[fi] = n
            size = min(np.linalg.norm(pts[i] - pts[i - 1]) for i in range(len(pts)))
            b = min(bevel, size * 0.3)
            r = min(rim, size * 0.45 - b) if size * 0.45 > b else 0
            q = inset(pts, n, b)
            ring[fi] = {vi: q[i] for i, vi in enumerate(face)}
            if r > 0.02:
                s = inset(pts, n, b + r)
                emit(s, [n] * len(s), [0] * len(s))
                for i in range(len(q)):
                    j = (i + 1) % len(q)
                    emit([q[i], q[j], s[j], s[i]], [n] * 4, [0.75, 0.75, 0, 0])
            else:
                emit(q, [n] * len(q), [0.5] * len(q))
            for i, vi in enumerate(face):
                edges.setdefault(frozenset((vi, face[(i + 1) % len(face)])), []).append(fi)
                around.setdefault(vi, []).append(fi)
        for e, fs in edges.items():
            if len(fs) == 2:
                a, b = tuple(e)
                f, g = fs
                emit([ring[f][a], ring[f][b], ring[g][b], ring[g][a]], [normal[f], normal[f], normal[g], normal[g]], [1] * 4)
        for vi, fs in around.items():
            if len(fs) >= 3:
                c = unit(sum(normal[f] for f in fs))
                x = frame(c)
                fs = sorted(fs, key=lambda f: np.arctan2(*((ring[f][vi] - v[vi]) @ x[1:].T)))
                emit([ring[f][vi] for f in fs], [normal[f] for f in fs], [1] * len(fs))
        self.add(np.array(tris) @ m + at, np.array(norms) @ m, slot, np.array(cols))
        return self

    def box(self, lo, hi, slot, bevel=0.6, **k):
        x0, y0, z0 = np.minimum(lo, hi)
        x1, y1, z1 = np.maximum(lo, hi)
        v = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        return self.solid(v, [(0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)], slot, bevel, **k)

    def block(self, center, size, slot, bevel=0.6, turn=(0, 0, 0), **k):
        s = np.asarray(size, float) / 2
        return self.box(-s, s, slot, bevel, m=rot(*turn), at=np.asarray(center, float), **k)

    def prism(self, poly, a, b, slot, axis=2, bevel=0.6, taper=1.0, **k):
        """Extrudes a 2D outline along an axis. The outline uses the other two axes in order."""
        poly = np.asarray(poly, float)
        c = poly.mean(0)
        n = len(poly)
        others = [i for i in range(3) if i != axis]
        v = np.zeros((2 * n, 3))
        v[:n, others], v[n:, others] = poly, c + (poly - c) * taper
        v[:n, axis], v[n:, axis] = a, b
        faces = [tuple(range(n)), tuple(range(n, 2 * n))] + [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
        return self.solid(v, faces, slot, bevel, **k)

    # Round and organic

    def sheet(self, grid, slot, color=(0, 1, 0.5, 1), close=False, uv=None, normals=None, m=np.eye(3), at=(0, 0, 0), flip=False, uv_scale=1.0, face=None):
        """A smooth (rows, columns, 3) surface. close joins the last column to the first. face is the side that should show."""
        g = np.asarray(grid, float)
        if normals is None:
            dv = np.gradient(g, axis=0)
            du = (np.roll(g, -1, 1) - np.roll(g, 1, 1)) if close else np.gradient(g, axis=1)
            normals = unit(np.cross(du, dv))
            # Pinched rows, such as the tip of a dome, borrow from their neighbour.
            bad = np.linalg.norm(np.cross(du, dv), axis=-1) < 1e-6
            for r in np.where(bad.all(1))[0]:
                normals[r] = unit(normals[r - 1 if r else 1].mean(0))
        if flip or (face is not None and (normals @ np.asarray(face, float)).sum() < 0):
            normals = -normals
        c = np.broadcast_to(np.asarray(color, float), g.shape[:2] + (4,))
        rows, columns = g.shape[:2]
        if close:
            wrap = np.r_[np.arange(columns), 0]
            g, normals, c = g[:, wrap], normals[:, wrap], c[:, wrap]
            columns += 1
        i, j = np.meshgrid(np.arange(rows - 1), np.arange(columns - 1), indexing="ij")
        i, j = i.ravel(), j.ravel()
        a = np.stack([np.stack([i, i, i + 1], 1), np.stack([i, i + 1, i + 1], 1)], 1).reshape(-1, 3)
        b = np.stack([np.stack([j, j + 1, j + 1], 1), np.stack([j, j + 1, j], 1)], 1).reshape(-1, 3)
        p = g[a, b]
        keep = np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1) > 1e-7
        a, b, p = a[keep], b[keep], p[keep]
        self.add(p @ m + at, normals[a, b] @ m, slot, c[a, b], None if uv is None else np.asarray(uv, float)[a, b], uv_scale)
        return self

    def lathe(self, profile, slot, seg=24, m=np.eye(3), at=(0, 0, 0), tint=None, wear=0.0, squash=1.0):
        """Spins (x, radius) pairs round X. Sharp corners split so machined parts keep crisp edges."""
        pts = np.asarray(profile, float)
        tint = rng.random() if tint is None else tint
        ang = np.linspace(0, 2 * np.pi, seg + 1)
        ring = np.stack([np.cos(ang), np.sin(ang) * squash], -1)
        for (x0, r0), (x1, r1) in zip(pts[:-1], pts[1:]):
            d = np.array([x1 - x0, r1 - r0])
            if np.abs(d).sum() < 1e-6:
                continue
            n = np.array([-d[1], d[0]]) / np.linalg.norm(d)
            g = np.zeros((2, seg + 1, 3))
            g[0, :, 0], g[1, :, 0] = x0, x1
            g[0, :, 1:], g[1, :, 1:] = ring * r0, ring * r1
            ns = np.zeros_like(g)
            ns[..., 0] = n[0]
            ns[..., 1:] = ring * n[1]
            narrow = min(1, 0.9 / max(np.hypot(*d), 0.01))
            uv = np.zeros((2, seg + 1, 2))
            uv[..., 0] = ang * max(r0, r1, 0.5) / 100
            uv[0, :, 1], uv[1, :, 1] = (x0 + r0) / 100, (x0 + r0 + np.hypot(*d)) / 100
            self.sheet(g, slot, (max(wear, narrow * 0.8), 1, tint, 1), normals=ns, uv=uv + tint * 5, m=m, at=at)
        return self

    def rod(self, a, b, radius, slot, seg=12, **k):
        a, b = np.asarray(a, float), np.asarray(b, float)
        n = np.linalg.norm(b - a)
        e = min(radius * 0.25, n * 0.2)
        return self.lathe([(0, 0), (0, radius - e), (e, radius), (n - e, radius), (n, radius - e), (n, 0)], slot, seg, m=frame(b - a), at=a, **k)

    def tube(self, path, radius, slot, seg=8, color=None, squash=1.0, ripple=0.0, ripple_len=2.0, caps=True, uv_scale=1.0):
        """A round pipe along a path. radius may vary per point."""
        p = np.asarray(path, float)
        r = np.broadcast_to(np.asarray(radius, float), len(p)).copy()
        t = unit(np.gradient(p, axis=0))
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        if ripple:
            r = r * (1 + ripple * np.sin(s * 2 * np.pi / ripple_len))
        side = np.zeros_like(p)
        x = frame(t[0])[1]
        for i in range(len(p)):
            x = unit(x - t[i] * (x @ t[i]))
            side[i] = x
        up = np.cross(t, side)
        ang = np.linspace(0, 2 * np.pi, seg, endpoint=False)
        g = p[:, None] + r[:, None, None] * (np.cos(ang)[None, :, None] * side[:, None] + squash * np.sin(ang)[None, :, None] * up[:, None])
        if caps:
            g = np.concatenate([np.repeat(p[:1, None], seg, 1), g, np.repeat(p[-1:, None], seg, 1)])
            s = np.r_[s[0], s, s[-1]]
        uv = np.zeros((len(g), seg, 2))
        self_color = (0.1, 1, rng.random(), 1) if color is None else color
        full = np.concatenate([g, g[:, :1]], 1)
        uv = np.zeros(full.shape[:2] + (2,))
        uv[..., 0] = np.linspace(0, 1, seg + 1) * 2 * np.pi * r.mean() / 100 * uv_scale
        uv[..., 1] = s[:, None] / 100 * uv_scale
        n = unit(full - np.concatenate([p[:1], p, p[-1:]] if caps else [p])[:, None])
        if caps:
            n[0], n[-1] = -t[0], t[-1]
        self.sheet(full, slot, self_color, normals=n, uv=uv)
        return self

    def loft(self, rings, slot, color=(0, 1, 0.5, 1), m=np.eye(3), at=(0, 0, 0), uv_scale=1.0):
        """Closed cross sections joined into a skin, with closed ends."""
        g = np.asarray(rings, float)
        g = np.concatenate([np.repeat(g[:1].mean(1, keepdims=True), g.shape[1], 1), g, np.repeat(g[-1:].mean(1, keepdims=True), g.shape[1], 1)])
        c = np.asarray(color, float)
        if c.ndim == 3:
            c = np.concatenate([c[:1], c, c[-1:]])
        center = g.mean(1, keepdims=True)
        probe = Mesh()
        dv, du = np.gradient(g, axis=0), np.roll(g, -1, 1) - np.roll(g, 1, 1)
        n = np.cross(du, dv)
        n = n * np.sign((n * (g - center)).sum(-1).sum()) if (n * (g - center)).sum() else n
        n = unit(n)
        n[0], n[-1] = unit(center[0, 0] - center[1, 0]), unit(center[-1, 0] - center[-2, 0])
        self.sheet(g, slot, c, close=True, normals=n, m=m, at=at, uv_scale=uv_scale)
        return self

    def triangles(self):
        return sum(len(p[0]) for p in self.parts)

    def save(self, path):
        p, n, uv, c, s = (np.concatenate(x) for x in zip(*self.parts))
        flat = np.einsum("ij,ij->i", np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), n.sum(1)) > 0
        for a in (p, n, uv, c):
            a[flat] = a[flat][:, [0, 2, 1]]
        row = np.concatenate([p.reshape(-1, 3).round(3), n.reshape(-1, 3).round(3), uv.reshape(-1, 2).round(4)], 1).astype("<f4")
        rgba = (np.clip(c.reshape(-1, 4), 0, 1) * 255).round().astype(np.uint8)
        key = np.concatenate([row.view(np.uint8).reshape(len(row), -1), rgba], 1)
        _, first, index = np.unique(np.ascontiguousarray(key).view(np.dtype((np.void, key.shape[1]))).ravel(), return_index=True, return_inverse=True)
        row, rgba = row[first], rgba[first]
        with open(path, "wb") as f:
            f.write(b"RFE1" + struct.pack("<i", len(self.slots)))
            for name in self.slots:
                f.write(struct.pack("<i", len(name)) + name.encode())
            f.write(struct.pack("<ii", len(row), len(index)))
            for block in (row[:, :3], row[:, 3:6], row[:, 6:8]):
                f.write(np.ascontiguousarray(block).tobytes())
            f.write(rgba[:, [2, 1, 0, 3]].tobytes())  # FColor is blue first in memory.
            f.write(index.astype("<i4").tobytes())
            f.write(s.tobytes())
        return len(s)
