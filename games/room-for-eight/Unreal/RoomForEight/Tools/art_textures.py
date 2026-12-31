"""Tiling surface textures and the sky, painted from noise. Called by make_art.py.

Every surface has a normal map and a mask: red is height, green is roughness, blue is a stain and chip pattern.
"""
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree

from art_core import fbm, noise3, rng, unit


def tile_noise(n, low, high, power=1.6, stretch=(1, 1), seed=0):
    """Band limited noise that wraps, 0 to 1."""
    r = np.random.default_rng(seed)
    fy = np.fft.fftfreq(n)[:, None] * n * stretch[1]
    fx = np.fft.fftfreq(n)[None] * n * stretch[0]
    f = np.hypot(fx, fy)
    amp = np.where((f >= low) & (f <= high), 1 / np.maximum(f, 1) ** power, 0)
    x = np.fft.ifft2(np.fft.fft2(r.standard_normal((n, n))) * amp).real
    x = (x - x.mean()) / x.std()
    return np.clip(x * 0.18 + 0.5, 0, 1)


def cells(n, count, warp=0.0, seed=0):
    """Distance to the nearest cell border, in tile widths, and a random value per cell."""
    r = np.random.default_rng(seed)
    side = int(round(count ** 0.5))
    gy, gx = np.mgrid[0:side, 0:side]
    pts = (np.stack([gx, gy], -1).reshape(-1, 2) + r.uniform(0.08, 0.92, (side * side, 2))) / side
    offs = np.array([(x, y) for x in (-1, 0, 1) for y in (-1, 0, 1)])
    allp = (pts[None] + offs[:, None]).reshape(-1, 2)
    y, x = np.mgrid[0:n, 0:n] / n
    q = np.stack([x, y], -1)
    if warp:
        q = q + warp * np.stack([tile_noise(n, 2, 40, 1.4, seed=seed + 5), tile_noise(n, 2, 40, 1.4, seed=seed + 6)], -1)
    d, i = cKDTree(allp).query(q.reshape(-1, 2), k=2)
    a, b = allp[i[:, 0]], allp[i[:, 1]]
    edge = np.abs(((q.reshape(-1, 2) - (a + b) / 2) * unit(b - a)).sum(-1)).reshape(n, n)
    return edge, r.random(len(pts))[i[:, 0] % len(pts)].reshape(n, n)


def step(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def save_surface(out, name, height, rough, stain, depth):
    """depth is the full height range as a share of the tile width."""
    n = len(height)
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.5 * n * depth
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 0.5 * n * depth
    nrm = unit(np.stack([-gx, -gy, np.ones_like(gx)], -1))
    Image.fromarray(((nrm * 0.5 + 0.5) * 255).round().astype(np.uint8)).save(out / f"T_{name}_N.png")
    m = np.stack([height, rough, stain], -1)
    Image.fromarray((np.clip(m, 0, 1) * 255).round().astype(np.uint8)).save(out / f"T_{name}_M.png")


def scratches(n, count, length, seed, tilt=0.35):
    r = np.random.default_rng(seed)
    img = np.zeros((n, n))
    for _ in range(count):
        L = int(r.uniform(0.2, 1) * length)
        x, y, a = r.uniform(0, n), r.uniform(0, n), r.normal(0, tilt) + (np.pi / 2 if r.random() < 0.3 else 0)
        t = np.arange(L)
        bend = r.normal(0, 0.0006)
        px = (x + np.cos(a + bend * t) * t).astype(int) % n
        py = (y + np.sin(a + bend * t) * t).astype(int) % n
        img[py, px] = np.maximum(img[py, px], r.uniform(0.3, 1) * np.sin(np.pi * t / L) ** 0.5)
    return img


def surfaces(out):
    n = 2048
    # Salt pan: heaved plates with a crumbled lip, a broken net inside them, wind ripples lying in the low places.
    e1, v1 = cells(n, 25, 0.06, 1)
    e2, v2 = cells(n, 324, 0.035, 2)
    e3, _ = cells(n, 2500, 0.02, 7)
    broad, mid = tile_noise(n, 1, 14, 1.6, seed=4), tile_noise(n, 6, 60, 1.2, seed=5)
    grain = tile_noise(n, 200, 900, 0.3, seed=3)
    crumb = np.exp(-(e3 / 0.0022) ** 1.4) * step(mid, 0.50, 0.66)
    seam = np.exp(-(e1 / 0.0036) ** 1.5) * (0.35 + 0.9 * mid)
    lip = np.exp(-(e1 / 0.020) ** 1.6) * (0.5 + 0.9 * v1)
    net = np.exp(-(e2 / 0.0018) ** 1.3) * step(tile_noise(n, 2, 12, 1.2, seed=6), 0.47, 0.60)
    y, x = np.mgrid[0:n, 0:n] / n
    ripple = 0.5 + 0.5 * np.sin(2 * np.pi * (38 * y + 6 * x + 5.5 * (tile_noise(n, 1, 8, 1.5, seed=8) - 0.5)))
    blown = step(broad, 0.52, 0.66) * (1 - np.clip(lip * 1.6, 0, 1))
    h = 0.30 + 0.34 * lip + 0.20 * seam - 0.22 * net - 0.10 * crumb + 0.26 * (broad - 0.5) + 0.05 * v1 + 0.035 * ripple * blown + 0.030 * (grain - 0.5)
    damp = step(broad, 0.56, 0.72) * (1 - np.clip(seam * 2, 0, 1))
    save_surface(out, "Salt", h, 0.86 - 0.5 * damp + 0.12 * (grain - 0.5), np.clip(0.5 + 0.9 * (broad - 0.5) + 0.35 * (v1 - 0.5) - 0.35 * lip + 0.45 * net + 0.2 * crumb, 0, 1), 0.016)

    # Basalt: long vertical flutes, conchoidal chips and hairline cracks.
    flute = tile_noise(n, 3, 200, 1.1, (1, 6), 11)
    chips, chip_v = cells(n, 220, 0.05, 12)
    crack, _ = cells(n, 36, 0.09, 13)
    fine = tile_noise(n, 30, 800, 0.8, seed=14)
    crack = np.exp(-(crack / 0.0025) ** 1.2) * step(tile_noise(n, 2, 10, 1, seed=15), 0.4, 0.6)
    h = 0.45 + 0.75 * (flute - 0.5) + 0.28 * (chip_v - 0.5) * step(chips, 0, 0.012) + 0.3 * (fine - 0.5) - 0.4 * crack
    save_surface(out, "Rock", h, 0.62 + 0.5 * (fine - 0.5) + 0.25 * (chip_v - 0.5), np.clip(0.5 + 1.1 * (tile_noise(n, 1, 30, 1.4, seed=16) - 0.5) + 0.3 * (chip_v - 0.5), 0, 1), 0.035)

    n = 1024
    # Bone ceramic: glaze crackle, pinholes, rain stains.
    c1, cv = cells(n, 64, 0.05, 21)
    c2, _ = cells(n, 500, 0.03, 22)
    crackle = np.maximum(np.exp(-(c1 / 0.0022) ** 1.3), 0.45 * np.exp(-(c2 / 0.0016) ** 1.3) * step(tile_noise(n, 2, 10, 1, seed=23), 0.45, 0.6))
    pits = step(tile_noise(n, 60, 300, 0.5, seed=24), 0.80, 0.90)
    stain = tile_noise(n, 1, 60, 1.35, (1, 3), 25)
    h = 0.7 - 0.55 * crackle - 0.35 * pits + 0.12 * (tile_noise(n, 2, 30, 1.2, seed=26) - 0.5)
    save_surface(out, "Ceramic", h, 0.52 + 0.35 * crackle + 0.5 * (stain - 0.5) + 0.2 * pits, np.clip(0.42 + 1.25 * (stain - 0.5) + 0.75 * crackle + 0.5 * pits + 0.1 * cv, 0, 1), 0.010)

    # Painted plate: brushed scuffs, deep scratches, chips that follow old dents.
    scr = np.clip(gaussian_filter(scratches(n, 330, 420, 31), 0.55, mode="wrap") * 2.2, 0, 1)
    wear = tile_noise(n, 3, 220, 1.05, seed=32)
    chip = step(wear + 0.10 * (tile_noise(n, 1, 6, 1, seed=33) - 0.5), 0.735, 0.765)
    grime = tile_noise(n, 1, 90, 1.25, (1, 2.4), 34)
    h = 0.75 - 0.35 * scr - 0.45 * chip + 0.10 * (tile_noise(n, 100, 500, 0.3, seed=35) - 0.5) + 0.25 * (tile_noise(n, 1, 6, 1.5, seed=36) - 0.5)
    save_surface(out, "Paint", h, np.clip(0.5 + 0.75 * (grime - 0.5) + 0.1 * scr, 0.1, 1), np.clip(0.75 * chip + 0.55 * scr + 0.55 * np.clip(grime - 0.45, 0, 1), 0, 1), 0.006)

    # Woven suit: ribbed knit with slack folds.
    y, x = np.mgrid[0:n, 0:n] / n
    warp = (tile_noise(n, 1, 8, 1.4, seed=41) - 0.5) * 0.02
    rib = np.abs(np.sin(np.pi * 32 * (x + warp)))
    knit = np.abs(np.sin(np.pi * 64 * y + np.pi * (np.floor(32 * (x + warp)) % 2) * 0.5))
    h = 0.25 + 0.5 * rib ** 0.7 * (0.55 + 0.45 * knit) + 0.15 * (tile_noise(n, 100, 500, 0.4, seed=42) - 0.5)
    save_surface(out, "Weave", h, 0.9 - 0.12 * h, np.clip(0.5 + 1.2 * (tile_noise(n, 1, 12, 1.2, seed=43) - 0.5), 0, 1), 0.018)

    # Chorus shell: overlapping chitin ridges with a wet edge.
    warp = (tile_noise(n, 1, 20, 1.3, seed=51) - 0.5) * 0.12
    saw = (9 * (y + warp)) % 1
    pores = step(tile_noise(n, 40, 200, 0.6, seed=52), 0.7, 0.85)
    h = 0.25 + 0.55 * saw ** 2.2 + 0.2 * (tile_noise(n, 10, 300, 0.9, seed=53) - 0.5) - 0.2 * pores
    # Hide: skinned muscle. Long folds that never run straight, swollen veins across them, and warts of every size.
    sway = (tile_noise(n, 1, 14, 1.4, seed=61) - 0.5) * 0.55
    folds = np.abs(np.sin(np.pi * (5 * (x + sway) + 1.6 * tile_noise(n, 2, 24, 1.2, seed=62)))) ** 0.6
    veins = 1 - np.clip(np.abs(tile_noise(n, 2, 26, 1.1, seed=63) - 0.5) / 0.022, 0, 1)
    veins = np.maximum(veins, 0.7 * (1 - np.clip(np.abs(tile_noise(n, 5, 60, 1.0, seed=64) - 0.5) / 0.018, 0, 1)))
    warts = step(tile_noise(n, 12, 90, 0.7, seed=65), 0.66, 0.84)
    fine = tile_noise(n, 30, 300, 0.7, seed=66)
    hide = 0.18 + 0.36 * folds + 0.22 * veins + 0.26 * warts + 0.12 * (fine - 0.5)
    save_surface(out, "Hide", hide, np.clip(0.62 - 0.30 * folds + 0.2 * (fine - 0.5), 0, 1), np.clip(0.75 * veins + 0.8 * warts + 0.3 * (fine - 0.5), 0, 1), 0.035)
    # Lethari enamel: fine gold lines that run in long scrolls, with small curls hanging off them.
    yy, xx = np.mgrid[0:n, 0:n] / n
    ink = np.zeros((n, n))
    def line(px, py, w):
        nonlocal ink
        pts = np.stack([px % 1, py % 1], -1)
        offs = np.array([(a, b) for a in (-1, 0, 1) for b in (-1, 0, 1)])
        d, _ = cKDTree((pts[None] + offs[:, None]).reshape(-1, 2)).query(np.stack([xx, yy], -1).reshape(-1, 2), distance_upper_bound=0.02)
        ink = np.maximum(ink, np.exp(-(np.minimum(d, 1).reshape(n, n) / w) ** 2))
    s = np.linspace(0, 1, 2600)
    for k in range(3):
        base = k / 3
        line(s, base + 0.055 * np.sin(2 * np.pi * (2 * s + k * 0.31)), 0.0085)
        line(s, base + 0.028 + 0.055 * np.sin(2 * np.pi * (2 * s + k * 0.31)), 0.0040)
        for j in range(4):
            cx = (j + 0.5 * (k % 2)) / 4 + 0.06
            side = 1 if j % 2 else -1
            a = np.linspace(0, 4.4 * np.pi, 700)
            r = 0.078 * (1 - a / (4.7 * np.pi))
            line(cx + r * np.cos(a), base + 0.15 + side * r * np.sin(a) * 0.9, 0.0068)
    soft = tile_noise(n, 2, 40, 1.2, seed=58)
    save_surface(out, "Enamel", 0.5 + 0.35 * ink + 0.08 * (soft - 0.5), 0.45 + 0.3 * (soft - 0.5), np.clip(ink, 0, 1), 0.004)

    save_surface(out, "Shell", h, np.clip(0.62 - 0.35 * saw ** 3 + 0.25 * pores, 0, 1), np.clip(saw ** 4 + 0.6 * (tile_noise(n, 2, 30, 1.2, seed=54) - 0.4), 0, 1), 0.03)


def sprites(out):
    """Four torn puffs in a 4 x 2 sheet, then soft dots. Red is density for smoke, green a hotter core for fire."""
    n = 256
    sheet = np.zeros((n * 2, n * 4, 4))
    y, x = np.mgrid[-1:1:n * 1j, -1:1:n * 1j]
    r = np.hypot(x, y)
    for i in range(4):
        p = np.stack([x * 1.7 + i * 9, y * 1.7, np.full_like(x, i * 3.0)], -1)
        big, small = fbm(p, 5, 60 + i), fbm(p * 2.6, 4, 70 + i, ridged=True)
        fall = np.clip(1 - r - 0.55 * (big - 0.45), 0, 1)
        body = step(fall, 0.02, 0.62) * (0.55 + 0.45 * small) * step(1 - r, 0, 0.18)
        light = np.clip(0.72 - 0.35 * y + 0.5 * (big - 0.5), 0, 1)  # Brighter on top.
        sheet[:n, i * n:(i + 1) * n] = np.stack([light, step(fall, 0.3, 0.85), light, body], -1)
    dot = np.exp(-(r / 0.34) ** 2) * step(1 - r, 0, 0.25)
    for i in range(4):
        sheet[n:, i * n:(i + 1) * n] = np.stack([dot * 0 + 1, dot, dot * 0 + 1, dot], -1)
    Image.fromarray((np.clip(sheet, 0, 1) * 255).round().astype(np.uint8)).save(out / "T_Puffs.png")


def moon(out):
    """One cratered disc, shaded in the engine by its own phase. Red is brightness, green height for the terminator."""
    n = 1024
    y, x = np.mgrid[1:-1:n * 1j, -1:1:n * 1j]
    r2 = x * x + y * y
    z = np.sqrt(np.clip(1 - r2, 0, 1))
    p = np.stack([x, y, z], -1)
    seas = step(fbm(p * 1.9 + 4, 5, 80), 0.44, 0.56)
    h = 0.35 * fbm(p * 7, 5, 81) + 0.2 * fbm(p * 20, 3, 82)
    r = np.random.default_rng(83)
    c = unit(r.standard_normal((420, 3)))
    c[:, 2] = np.abs(c[:, 2])
    size = 0.018 + 0.16 * r.random(420) ** 5
    bright = np.zeros((n, n))
    for q, s in zip(c, size):
        d = np.arccos(np.clip(p @ q, -1, 1)) / s
        h += s * 3.2 * (np.where(d < 1, 0.7 * d ** 2 - 0.7, 0) + 0.55 * np.exp(-((d - 1) / 0.22) ** 2))
        if s > 0.09:
            bright += 0.35 * np.exp(-d / 1.6) * (0.4 + 0.6 * fbm(np.stack([np.arctan2(p[..., 1] - q[1], p[..., 0] - q[0]) * 6, d * 0.3, d * 0], -1), 3, 84))
    gy, gx = np.gradient(h, 2 / n)
    nx, ny, nz = x - gx * 0.045, y + gy * 0.045, z + 0.02
    nn = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2)
    inside = r2 < 0.95
    alb = np.clip(0.60 - 0.30 * seas + np.minimum(bright, 0.3) + 0.35 * (h - h[inside].mean()), 0.08, 1)
    # Blue and alpha hold the relief normal, red the albedo, green the soft edge.
    img = np.stack([alb, step(1 - np.sqrt(r2), 0.0, 0.012), nx / nn * 0.5 + 0.5, ny / nn * 0.5 + 0.5], -1)
    Image.fromarray((np.clip(img, 0, 1) * 255).round().astype(np.uint8)).save(out / "T_Moon.png")


SUN = (32.0, 17.0)   # Azimuth east of north and elevation, matching the light in RFELane.cpp.


def sky(out, w=8192, h=2048):
    """Equirectangular dome, 360 degrees by -4 to 90. Colour is the finished sky, moons included."""
    az = np.radians(np.linspace(0, 360, w, endpoint=False))[None]
    el = np.radians(np.linspace(90, -4, h))[:, None]
    d = np.stack(np.broadcast_arrays(np.cos(el) * np.cos(az), np.cos(el) * np.sin(az), np.sin(el)), -1).astype(np.float32)
    sa, se = np.radians(SUN)
    sun = np.array([np.cos(se) * np.cos(sa), np.cos(se) * np.sin(sa), np.sin(se)])
    near = np.clip(d @ sun, -1, 1)
    up = np.clip(d[..., 2], 0, 1)
    top, mid, low = np.array([0.040, 0.055, 0.100]), np.array([0.115, 0.150, 0.235]), np.array([0.36, 0.40, 0.49])
    t = up[..., None] ** 0.55
    base = np.where(t < 0.45, low + (mid - low) * (t / 0.45), mid + (top - mid) * ((t - 0.45) / 0.55))
    warm = np.array([1.0, 0.74, 0.46])
    glow = np.exp((near - 1) * 14)[..., None] * 0.50 + np.exp((near - 1) * 160)[..., None] * 1.6
    base = base + warm * glow * (0.35 + 0.65 * np.exp(-up * 3))[..., None]

    # A broken deck on a flat layer, painted once from above, then lit by walking through it toward the sun.
    m, half = 5632, 6.4
    ax = np.linspace(-half, half, m, dtype=np.float32)
    gx, gy = np.meshgrid(ax, ax, indexing="ij")
    q = np.stack([gx * 1.05, gy * 0.72, np.zeros_like(gx)], -1)
    w1, w2 = fbm(q * 0.8 + 5, 3, 91), fbm(q * 0.8 + 25, 3, 92)
    q = q + np.stack([w1 - 0.5, w2 - 0.5, np.zeros_like(w1)], -1) * 0.9
    deck = 0.58 * fbm(q * 0.75, 7, 93) + 0.27 * fbm(q * 2.6, 6, 96) + 0.15 * (1 - fbm(q * 5.2, 4, 98, ridged=True))
    under = sun[:2] / (sun[2] + 0.16)
    deck -= 0.20 * np.exp(-(((gx - under[0]) / 0.75) ** 2 + ((gy - under[1]) / 0.55) ** 2))
    thickness = step(deck, 0.44, 0.63)
    del q, w1, w2
    walk = np.zeros_like(thickness)
    toward = unit(sun[:2]) * m / (2 * half)
    for k in range(1, 7):
        reach = 0.028 * k ** 1.35
        walk += np.roll(thickness, (-int(toward[0] * reach), -int(toward[1] * reach)), (0, 1)) * 0.9 ** k
    flat = d[..., :2] / (d[..., 2:] + 0.16)
    at = [np.clip((flat[..., k] + half) / (2 * half) * (m - 1), 0, m - 1) for k in (0, 1)]
    thick = map_coordinates(thickness, at, order=1)
    shadow = map_coordinates(walk, at, order=1)
    del thickness, walk, deck, gx, gy
    cover = step(thick, 0.02, 0.42)
    # Two moons, seen in daylight: the big one gibbous, the small one a crescent. Each gets a thin place in the cloud.
    sharp = np.asarray(Image.open(out / "T_Moon.png"), float) / 255
    disc = np.zeros(d.shape[:2])
    for m_az, m_el, radius, thin, turn, sun_side in ((-17, 23.5, 4.3, 0.72, 0.0, (0.72, -0.25, 0.42)), (-7, 33, 1.5, 0.80, 2.1, (0.93, -0.12, -0.40))):
        a, e = np.radians([m_az, m_el])
        m = np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)])
        right, over = np.array([-np.sin(a), np.cos(a), 0]), np.array([-np.sin(e) * np.cos(a), -np.sin(e) * np.sin(a), np.cos(e)])
        ang = np.arccos(np.clip(d @ m, -1, 1))
        cover = cover * (1 - thin * np.exp(-(ang / np.radians(radius * 1.7)) ** 3))
        x, y = d @ right / np.sin(np.radians(radius)), d @ over / np.sin(np.radians(radius))
        u, v = x * np.cos(turn) - y * np.sin(turn), x * np.sin(turn) + y * np.cos(turn)
        at = [np.clip((1 - v) / 2 * 1023, 0, 1023), np.clip((u + 1) / 2 * 1023, 0, 1023)]
        # Shrink with a matching blur, or the craters turn to sparkle.
        blur = 1024 * 360 / (w * 2 * radius) / 2.2
        picture = gaussian_filter(sharp, (blur, blur, 0))
        tex = np.stack([map_coordinates(picture[..., k], at, order=1) for k in range(4)], -1)
        nx, ny = tex[..., 2] * 2 - 1, tex[..., 3] * 2 - 1
        nx, ny = nx * np.cos(turn) + ny * np.sin(turn), -nx * np.sin(turn) + ny * np.cos(turn)
        nz = np.sqrt(np.clip(1 - nx ** 2 - ny ** 2, 0, 1))
        shine = np.clip(np.stack([nx, ny, nz], -1) @ unit(np.array(sun_side)) * 1.35 + 0.02, 0, 1)
        inside = step(1 - np.hypot(x, y), 0, 0.02) * (d @ m > 0)
        disc = disc + inside * (0.03 + tex[..., 0] * shine)
    through = np.exp(-1.05 * shadow)
    shade = np.array([0.072, 0.084, 0.122]) + np.array([0.105, 0.115, 0.145]) * ((1 - thick) * 0.9)[..., None]
    silver = (np.exp((near - 1) * 6) * 1.25 + np.exp((near - 1) * 45) * 1.6)[..., None]
    cloud = shade + (np.array([0.34, 0.37, 0.42]) + warm * silver) * (through * (1 - 0.55 * thick))[..., None]
    cloud = cloud + (low * 0.85 - cloud) * np.exp(-up * 13)[..., None] * 0.7
    base = base + np.array([0.62, 0.72, 0.84]) * (disc * 0.62)[..., None]
    img = base + (cloud - base) * (cover * 0.96)[..., None]
    # Shafts fall from the bright gap toward the split peak.
    fan = np.arctan2(d[..., 2] - sun[2] - 0.12, d[..., 1] - sun[1])
    beam = fbm(np.stack([fan * 9, np.zeros_like(fan), np.zeros_like(fan)], -1), 4, 95)
    below = np.clip((sun[2] + 0.02 - d[..., 2]) * 6, 0, 1) * np.exp(-((d[..., 1] - sun[1] + 0.12) / 0.46) ** 2) * (d[..., 0] > 0)
    img = img + np.array([1.0, 0.82, 0.60]) * (below * step(beam, 0.42, 0.72) * 0.17)[..., None]
    # Haze swallows the horizon, close to the engine fog colour.
    hz = np.exp(-np.clip(np.degrees(np.arcsin(np.clip(d[..., 2], -1, 1))), 0, 90) / 2.6)[..., None]
    fog = np.array([0.270, 0.315, 0.405]) + warm * np.exp((near - 1) * 9)[..., None] * 0.36
    img = img + (fog - img) * hz * 0.9
    srgb = np.where(img <= 0.0031308, img * 12.92, 1.055 * np.clip(img, 1e-6, 1) ** (1 / 2.4) - 0.055)
    srgb = srgb + (rng.random(srgb.shape[:2])[..., None] - 0.5) / 255 * 1.5
    Image.fromarray((np.clip(srgb, 0, 1) * 255).round().astype(np.uint8)).save(out / "T_Sky.png")

    # The nearer layer is a tiling cloud field with light from one side.
    n = 1024
    c = tile_noise(n, 2, 160, 1.5, (1, 1.8), 97)
    off = np.roll(np.roll(c, 9, 0), -5, 1)
    a = step(c, 0.52, 0.80)
    l = np.clip(0.55 + (c - off) * 3.5 - 0.3 * a, 0, 1)
    Image.fromarray((np.stack([l, l, l, a], -1) * 255).round().astype(np.uint8)).save(out / "T_Clouds.png")


def everything(out):
    surfaces(out)
    sprites(out)
    moon(out)
    sky(out)
