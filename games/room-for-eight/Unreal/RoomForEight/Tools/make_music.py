"""Composes the score for the Singing Cut as seven loops that play in step. Nothing is sampled.

  python Tools/make_music.py            writes Mus_*.wav to Saved/GeneratedArt, then run make_content.py
  python Tools/make_music.py preview    also writes one minute that walks through the moods

120 beats a minute, 32 bars, 64 seconds, in D. Everything wraps round the end of the loop, echoes included, so there is no seam.
The chants are synthesised stand-ins on invented syllables until real singers are recorded.
"""
import pathlib
import sys
import wave

import numpy as np

RATE, BPM, BARS = 32000, 120, 32
BEAT = RATE * 60 // BPM
BAR = BEAT * 4
N = BAR * BARS
OUT = pathlib.Path(__file__).resolve().parent.parent / "Saved" / "GeneratedArt"
R = np.random.default_rng(1206)
D1 = 36.708


def hz(semitones):
    return D1 * 2 ** (semitones / 12)


def track():
    return np.zeros((N, 2))


def put(t, bar, beat, sound, level=1.0, pan=0.0):
    """Adds a sound, mono or stereo, wrapping past the end. pan runs from -1 left to 1 right."""
    at = np.arange(len(sound)) + int(round(bar * BAR + beat * BEAT))
    if sound.ndim == 1:
        a = (pan + 1) * np.pi / 4
        sound = np.stack([sound * np.cos(a), sound * np.sin(a)], -1)
    np.add.at(t, at % N, sound * level)


def band(x, low, high, soft=0.35):
    """Zero-phase band-pass in the frequency domain, so a full loop filters without a seam."""
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    g = 1 / (1 + (low / np.maximum(f, 1e-3)) ** (2 / soft)) / (1 + (f / high) ** (2 / soft))
    return np.fft.irfft((np.fft.rfft(x, axis=0).T * g).T, len(x), axis=0)


def room(t, seconds, wet, low=180, high=5200):
    """Circular reverb: a decaying burst of filtered noise, different on each side."""
    n = int(seconds * 1.4 * RATE)
    tail = R.standard_normal((n, 2)) * np.exp(-6.9 * np.arange(n) / (seconds * RATE))[:, None]
    tail[: int(0.012 * RATE)] = 0
    h = np.zeros((N, 2))
    h[:n] = tail
    h = band(h, low, high)
    h /= np.sqrt((h ** 2).sum(0))
    return t + wet * np.fft.irfft(np.fft.rfft(t, axis=0) * np.fft.rfft(h, axis=0), N, axis=0)


def env(n, attack, decay):
    s = np.arange(n) / RATE
    return np.minimum(1, s / attack) * np.exp(-s / decay) * np.minimum(1, (n / RATE - s) / 0.01)


def drum(start, end, drop, decay, skin, length=1.2):
    n = int(length * RATE)
    s = np.arange(n) / RATE
    f = end + (start - end) * np.exp(-s / drop)
    body = np.sin(2 * np.pi * np.cumsum(f) / RATE) + 0.35 * np.sin(2 * np.pi * np.cumsum(f * 1.59) / RATE) * np.exp(-s / (decay * 0.4))
    hit = band(R.standard_normal(n), 300, 2600) * np.exp(-s / 0.018) * np.minimum(1, s / 0.0012)
    return np.tanh(1.5 * (body * env(n, 0.002, decay) + skin * hit))


def struck(partials, decay, length=1.6, click=0.3):
    """Ceramic or steel: partials that are not in tune with each other."""
    n = int(length * RATE)
    s = np.arange(n) / RATE
    x = sum(a * np.sin(2 * np.pi * f * s + R.uniform(0, 6)) * np.exp(-s * (1 + f / 2600) / decay) for f, a in partials)
    x += click * band(R.standard_normal(n), 1500, 9000) * np.exp(-s / 0.006)
    return x * env(n, 0.0008, 9) / max(1, np.abs(x).max())


def pressure_door():
    n = int(2.4 * RATE)
    s = np.arange(n) / RATE
    slam = struck([(71, 1), (113, 0.8), (187, 0.6), (311, 0.5), (523, 0.3), (837, 0.2)], 0.55, 2.4, 0.8)
    hiss = band(R.standard_normal(n), 1800, 7000) * np.clip((s - 0.12) / 0.05, 0, 1) * np.exp(-np.maximum(s - 0.15, 0) / 0.28)
    return slam + 0.16 * hiss


VOWELS = {"a": ((700, 1.0, 110), (1150, 0.55, 120), (2600, 0.16, 180)), "o": ((430, 1.0, 90), (800, 0.45, 100), (2500, 0.08, 180)),
          "e": ((480, 1.0, 90), (1750, 0.40, 130), (2500, 0.20, 180)), "u": ((320, 1.0, 80), (700, 0.30, 90), (2400, 0.04, 160))}


def singer(f0, vowel, seconds, q):
    n = int((seconds + 0.18) * RATE)
    s = np.arange(n) / RATE
    wobble = 1 + 0.006 * np.sin(2 * np.pi * q.uniform(4.6, 5.8) * s + q.uniform(0, 6)) * np.clip(s / 0.5, 0, 1)
    # Slides up into the note, as a shouted chant does.
    pitch = f0 * 2 ** (q.normal(0, 9) / 1200) * wobble * (1 - 0.07 * np.exp(-s / 0.045))
    phase = 2 * np.pi * np.cumsum(pitch) / RATE
    shift = q.uniform(0.92, 1.06)
    x = np.zeros(n)
    for k in range(1, int(4200 / f0)):
        f = f0 * k
        gain = sum(a * np.exp(-0.5 * ((f - c * shift) / w) ** 2) for c, a, w in VOWELS[vowel]) + 0.03
        x += gain / k ** 0.55 * np.sin(k * phase + q.uniform(0, 6))
    x += 0.5 * band(q.standard_normal(n), 500, 3000) * (0.05 + 0.5 * np.exp(-s / 0.03))
    shape = np.clip(s / 0.035, 0, 1) * (0.72 + 0.28 * np.exp(-s / 0.18)) * np.clip((n / RATE - s) / 0.16, 0, 1)
    return x * shape


def chant(t, phrase, first, side, seed, people=7, level=1.0):
    """phrase: (bar, beat, beats held, semitones above D1, vowel). Sung in octaves with a fifth here and there."""
    q = np.random.default_rng(seed)
    for bar, beat, hold, note, vowel in phrase:
        for i in range(people):
            up = (12, 12, 12, 24, 24, 19, 12)[i % 7]
            x = singer(hz(note + up), vowel, hold * 60 / BPM * q.uniform(0.86, 0.97), q)
            put(t, first + bar, beat + q.normal(0, 0.022) % 4 if beat else abs(q.normal(0, 0.018)), x, level * q.uniform(0.7, 1) / people * (0.6 if up == 19 else 1), np.clip(side + q.uniform(-0.45, 0.45), -1, 1))


def breath():
    t = track()
    time = np.arange(N) / RATE
    # Whole numbers of cycles over the loop keep every slow movement seamless.
    cyc = lambda k, p=0.0: np.sin(2 * np.pi * k * np.arange(N) / N + p)
    for side in (0, 1):
        for note, a in ((0, 0.5), (12, 0.42), (19, 0.16), (24, 0.10)):
            for det in (-1, 0, 1):
                f = round((hz(note) + det * 0.11 * (side + 1)) * N / RATE) * RATE / N
                saw = sum(np.sin(2 * np.pi * f * k * time + R.uniform(0, 6)) / k ** 1.5 for k in range(1, 7))
                t[:, side] += 0.10 * a * saw * (0.7 + 0.3 * cyc(3 + det + side, note))
    air = np.stack([band(R.standard_normal(N), 240, 900), band(R.standard_normal(N), 260, 1000)], -1)
    # One breath in and out every two bars.
    swell = np.clip(np.sin(np.pi * ((time / 4) % 1)), 0, 1) ** 2.2
    t += air * (0.30 * swell)[:, None]
    bowl = struck([(587, 1), (1217, 0.5), (1893, 0.35), (2741, 0.2)], 1.5, 4.0, 0.08)
    motor = struck([(58, 1), (117, 0.6), (233, 0.3)], 0.35, 1.0, 0.1)
    for bar in range(0, BARS, 2):
        put(t, bar, 0, drum(88, 41, 0.05, 0.55, 0.12, 2.0), 0.55)
        put(t, bar + 1, 2.5, motor, 0.14, -0.6)
        put(t, bar + 1, 3.0, motor, 0.10, -0.5)
    for bar, beat, pan in ((3, 1, 0.5), (9, 2.5, -0.4), (14, 1, 0.7), (19, 3, -0.6), (25, 1, 0.3), (30, 2.5, 0.6)):
        put(t, bar, beat, bowl, 0.13, pan)
    put(t, 15, 0, pressure_door(), 0.16, -0.7)
    put(t, 31, 0, pressure_door(), 0.13, 0.7)
    return room(t, 3.4, 0.45)


def drums():
    t = track()
    kick, taiko, tom = drum(150, 47, 0.035, 0.20, 0.5, 0.7), drum(112, 58, 0.06, 0.42, 0.7), drum(170, 92, 0.05, 0.26, 0.6, 0.9)
    tile = [struck([(f, 1), (f * 1.53, 0.7), (f * 2.31, 0.5), (f * 3.17, 0.25)], 0.075, 0.5, 0.5) for f in (1480, 1760, 2090)]
    door = pressure_door()
    for bar in range(BARS):
        last = bar % 4 == 3
        for beat in range(4):
            put(t, bar, beat, kick, 0.85)
        for beat, a in ((0, 1), (1.5, 0.62), (2.5, 0.8), (3.5, 0.5)) if bar % 2 == 0 else ((0, 0.9), (0.75, 0.45), (1.5, 0.7), (2.5, 0.85), (3, 0.5)):
            put(t, bar, beat + R.normal(0, 0.008), taiko, 0.62 * a, -0.15)
        for beat in (1, 3):
            put(t, bar, beat, tile[0], 0.30, 0.25)
        for six in range(16):
            if six % 4 == 2 or R.random() < 0.22:
                put(t, bar, six / 4, tile[1 + six % 2], 0.10 + 0.07 * R.random(), 0.55 if six % 2 else -0.5)
        if last:
            for k in range(6):
                put(t, bar, 2.5 + k * 0.25, tom, 0.30 + 0.07 * k, -0.6 + 0.24 * k)
        if bar % 8 == 0:
            put(t, bar, 0, door, 0.55)
    return room(t, 1.5, 0.22, 200, 4500)


def pulse():
    t = track()
    line = {0: 0, 1: 0, 2: 3, 3: -2}
    for bar in range(BARS):
        root = 12 + line[(bar // 2) % 4]
        bright = 420 + 900 * (0.5 - 0.5 * np.cos(2 * np.pi * bar / 16))
        for six in range(16):
            if six % 4 == 0:
                continue  # Leaves the floor to the kick.
            note = root + (12 if six in (7, 14) else 0)
            n = int(0.115 * RATE)
            s = np.arange(n) / RATE
            f = hz(note)
            cut = bright * (1.0 + 2.2 * np.exp(-s / 0.03))
            x = sum(np.sin(2 * np.pi * f * k * s) / k / (1 + (f * k / cut) ** 4) for k in range(1, 40))
            x = np.tanh(1.8 * x) * env(n, 0.002, 0.10)
            put(t, bar, six / 4, x, 0.42 if six % 4 == 2 else 0.27, 0.12 if six % 2 else -0.12)
        put(t, bar, 0.5, np.sin(2 * np.pi * hz(root) * np.arange(BEAT * 3) / RATE) * env(BEAT * 3, 0.03, 1.2), 0.22)
    return room(t, 0.7, 0.10, 300, 3500)


CALL = [(0, 0, 1.5, 0, "e"), (0, 1.5, 0.5, 0, "a"), (0, 2, 1.8, 3, "o"), (1, 0, 0.9, 5, "a"), (1, 1, 0.9, 3, "e"), (1, 2, 2, 0, "o")]
RISE = [(0, 0, 1.5, 0, "e"), (0, 1.5, 0.5, 3, "a"), (0, 2, 1.8, 7, "a"), (1, 0, 0.9, 5, "o"), (1, 1, 0.9, 3, "e"), (1, 2, 2, 0, "u")]
SHOUT = [(0, 0, 0.45, 0, "e"), (0, 1, 0.45, 0, "e"), (0, 2, 0.45, 3, "a"), (0, 3, 0.45, 0, "o"), (1, 0, 0.45, 0, "e"), (1, 1, 0.45, 0, "e"), (1, 2, 1.8, -2, "o")]


def voices():
    """First group, on the left. Sings two bars and leaves two for the answer."""
    t = track()
    for i, phrase in enumerate((CALL, CALL, RISE, SHOUT, CALL, RISE, RISE, SHOUT)):
        chant(t, phrase, i * 4, -0.35, 11 + i)
    return room(t, 2.2, 0.38, 200, 4200)


def answer():
    """Second group, on the right, higher and later, over the first group's rest."""
    t = track()
    for i, phrase in enumerate((CALL, RISE, RISE, SHOUT, RISE, CALL, RISE, SHOUT)):
        up = [(b, at, hold, note + (7 if i % 4 == 2 else 0), v) for b, at, hold, note, v in phrase]
        chant(t, up, i * 4 + 2, 0.45, 71 + i)
    return room(t, 2.2, 0.38, 200, 4200)


def march():
    """The Lethari walk in half time: one great drum, one brass ring, and small clockwork between."""
    t = track()
    deep = drum(96, 36, 0.07, 0.75, 0.35, 2.4)
    ring = struck([(196, 1), (293, 0.8), (415, 0.55), (622, 0.45), (932, 0.3), (1397, 0.2)], 0.9, 3.4, 0.25)
    low_ring = struck([(98, 1), (147, 0.7), (233, 0.5), (392, 0.35), (587, 0.2)], 1.3, 3.8, 0.2)
    tick = [struck([(f, 1), (f * 1.41, 0.5), (f * 2.76, 0.3)], 0.05, 0.3, 0.2) for f in (2350, 3140, 2790)]
    for bar in range(BARS):
        put(t, bar, 0, deep, 0.95)
        put(t, bar, 2, deep, 0.55, 0.1)
        put(t, bar, 2, ring, 0.42, 0.3 if bar % 2 else -0.3)
        if bar % 4 == 3:
            put(t, bar, 3, deep, 0.45)
            put(t, bar, 3.5, deep, 0.55)
        if bar % 4 == 0:
            put(t, bar, 0, low_ring, 0.55)
        # Seven ticks against eight, so the clockwork always seems a little foreign.
        for k in range(7):
            put(t, bar, k * 4 / 7, tick[k % 3], 0.13 if k else 0.2, 0.7 * np.sin(k * 2.1))
    return room(t, 2.6, 0.30, 160, 5200)


def glass():
    """Bowed glass and brass horns in slow, widening steps."""
    t = track()
    q = np.random.default_rng(404)
    chords = ((24, 31, 38), (25, 32, 37), (24, 30, 37), (22, 29, 36))
    for i in range(BARS // 2):
        notes = chords[(i // 2) % 4]
        n = int(5.2 * RATE)
        s = np.arange(n) / RATE
        swell = np.clip(s / 1.4, 0, 1) ** 1.5 * np.clip((5.2 - s) / 2.0, 0, 1)
        for k, note in enumerate(notes):
            f = hz(note + 12) * 2 ** (q.normal(0, 4) / 1200)
            beat = 1 + 0.25 * np.sin(2 * np.pi * (3.1 + 0.4 * k) * s)
            x = (np.sin(2 * np.pi * f * s) + 0.28 * np.sin(2 * np.pi * f * 2.76 * s) + 0.10 * np.sin(2 * np.pi * f * 5.4 * s)) * swell * beat
            put(t, i * 2, 0, x, 0.24, (k - 1) * 0.6)
        if i % 2 == 0:
            for beat, note, hold in ((0, 12, 1.8), (2, 13, 0.9), (3, 19, 0.9), (4, 18, 3.4)):
                m = int(hold * BEAT)
                u = np.arange(m) / RATE
                f = hz(note) * (1 + 0.004 * np.sin(2 * np.pi * 4.5 * u))
                ph = 2 * np.pi * np.cumsum(f) / RATE
                horn = sum(np.sin(j * ph) / j ** (0.9 + 1.2 * np.exp(-u / 0.12)) for j in range(1, 12)) * np.clip(u / 0.07, 0, 1) * np.clip((hold * 60 / BPM - u) / 0.1, 0, 1)
                put(t, i * 2, beat, np.tanh(horn * 0.8), 0.30, -0.15)
    return room(t, 3.6, 0.5, 220, 6000)


def save(name, x):
    data = (np.clip(x, -1, 1) * 32000).astype("<i2")
    with wave.open(str(OUT / (name + ".wav")), "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    # Loudness of each loop, as the level of its busy parts.
    stems = {"Breath": (breath, 0.075), "Drums": (drums, 0.120), "Pulse": (pulse, 0.075), "Voices": (voices, 0.085), "Answer": (answer, 0.085)}
    made = {}
    for name, (make, level) in stems.items():
        x = make()
        x -= x.mean(0)
        blocks = np.sqrt((x[: N // 1600 * 1600] ** 2).reshape(-1, 1600, 2).mean((1, 2)))
        made[name] = x * level / np.sqrt(np.mean(np.sort(blocks)[len(blocks) // 2:] ** 2))
    peak = np.abs(sum(made.values())).max()
    scale = min(1, 0.95 / max(peak, max(np.abs(x).max() for x in made.values())))
    for name, x in made.items():
        x *= scale
        jump = np.abs(x[0] - x[-1]).max() / (np.abs(np.diff(x, axis=0)).max() + 1e-9)
        print("%-7s peak %.2f rms %.3f seam %.2f of the largest step" % (name, np.abs(x).max(), np.sqrt((x ** 2).mean()), jump))
        save("Mus_" + name, x)
    print("all five together peak at %.2f" % np.abs(sum(made.values())).max())
    # The Lethari march shares the grid, so a change of enemy lands on the next bar. It replaces the drums, pulse and chants.
    other = {}
    for name, (make, level) in {"March": (march, 0.115), "Glass": (glass, 0.080)}.items():
        x = make()
        x -= x.mean(0)
        blocks = np.sqrt((x[: N // 1600 * 1600] ** 2).reshape(-1, 1600, 2).mean((1, 2)))
        other[name] = x * level / np.sqrt(np.mean(np.sort(blocks)[len(blocks) // 2:] ** 2)) * scale
    down = min(1, 0.95 / np.abs(sum(other.values()) + made["Breath"]).max())
    for name, x in other.items():
        jump = np.abs(x[0] - x[-1]).max() / (np.abs(np.diff(x, axis=0)).max() + 1e-9)
        print("%-7s peak %.2f rms %.3f seam %.2f of the largest step" % (name, np.abs(x * down).max(), np.sqrt((x ** 2).mean()) * down, jump))
        save("Mus_" + name, x * down)
    if "preview" in sys.argv:
        t = np.arange(N) / RATE
        ramp = lambda *points: np.interp(t, [p[0] for p in points], [p[1] for p in points])[:, None]
        mix = made["Breath"] * ramp((0, 1), (12, 1), (12.2, 0.6), (56, 0.5), (58, 1)) + (made["Drums"] + 0.9 * made["Pulse"]) * ramp((0, 0), (12, 0), (12.1, 1), (56, 1), (57.4, 0)) \
            + made["Voices"] * ramp((0, 0), (20, 0), (20.2, 0.9), (56, 1), (57.4, 0)) + made["Answer"] * ramp((0, 0), (34, 0), (34.2, 1), (56, 1), (57.4, 0))
        save("preview", mix * np.clip(t / 0.5, 0, 1)[:, None] * np.clip((64 - t) / 3, 0, 1)[:, None] / max(1, np.abs(mix).max() / 0.95))
