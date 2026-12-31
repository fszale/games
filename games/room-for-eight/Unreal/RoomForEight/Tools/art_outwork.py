"""The airship, the siege cannon and the outpost. Imported by make_art.py, with the same rules: X forward, Z up, centimetres."""
import numpy as np

from art_core import frame, rot
from art_siege import curve


def stripe(m, a0, a1, b0, b1, at, a, b, sign, slot="M_Saffron"):
    """Slanted hazard bars on a flat face. a and b are the axes they run along and across, at is where the face is on the third."""
    n, high = max(2, int((a1 - a0) / (2.2 * (b1 - b0)))), b1 - b0
    step = (a1 - a0) / n
    c = 3 - a - b
    lo, hi = min(at, at + sign * 0.5), max(at, at + sign * 0.5)
    for k in range(n):
        x = a0 + k * step
        poly = [(x, b0), (x + step * 0.42, b0), (x + step * 0.42 + high * 0.4, b1), (x + high * 0.4, b1)]
        if a > b:
            poly = [(q, p) for p, q in poly]
        m.prism(poly, lo, hi, slot, c, 0)


def register(model, A):
    panel, bolt = A["panel"], A["bolt"]
    UP, FWD = frame((0, 0, 1)), np.eye(3)

    @model
    def DropShip(m):
        """A blunt cargo lifter with four lift engines and an open belly clamp. About 30 m long."""
        P, S = "M_Hull", "M_Steel"
        m.prism([(-1300, -60), (900, -110), (1380, 20), (1330, 190), (900, 330), (-1180, 350), (-1400, 220)], -330, 330, P, 1, 34, taper=0.84)
        m.prism([(820, 300), (1240, 180), (1320, 210), (1000, 420), (700, 430)], -170, 170, S, 1, 16, taper=0.8)
        m.prism([(1010, 318), (1262, 214), (1292, 232), (1030, 372)], -150, 150, "M_VisorSky", 1, 5, taper=0.86)
        # Belly: a keel split by the clamp, with work lights round the opening.
        for s in (-1, 1):
            m.box((-900, s * 150, -170), (760, s * 260, -40), S, 16)
            for x in range(-800, 700, 220):
                m.box((x, s * 262, -140), (x + 150, s * 276, -70), P, 6)
            for x in (-260, 260):
                m.block((x, s * 128, -160), (60, 26, 22), "M_Lamp", 4)
            # Clamp arms, open.
            for x in (-110, 110):
                m.tube(curve([(x, s * 120, -90), (x, s * 190, -190), (x, s * 150, -290), (x, s * 95, -330)], 14), [17] * 10 + [15, 13, 11, 9], S, 10)
                m.lathe([(-26, 0), (-26, 26), (26, 26), (26, 0)], "M_Saffron", 18, FWD, (x, s * 124, -92))
            stripe(m, -420, 420, -168, -150, s * 262, 0, 2, s)
        # Lift engines on stub wings, glowing downwards.
        for x in (-880, 720):
            for s in (-1, 1):
                m.prism([(x - 150, 90), (x + 150, 90), (x + 110, 170), (x - 120, 170)], s * 300, s * 620, P, 1, 14, taper=0.8)
                at = (x, s * 700, 60)
                m.lathe([(-250, 0), (-250, 118), (-225, 150), (60, 176), (190, 150), (225, 96), (225, 0)], P, 26, UP, at, wear=0.25)
                m.lathe([(-256, 0), (-252, 108)], "M_Exhaust", 22, UP, at)
                m.lathe([(-60, 178), (-50, 188), (-10, 188), (0, 180)], S, 26, UP, at, wear=0.4)
                m.lathe([(222, 0), (226, 88)], "M_Rubber", 20, UP, at)
                for k in range(6):
                    m.block(np.array(at) + rot(0, k * 60, 0)[0] * 100 + [0, 0, 226], (90, 10, 14), S, 2, (0, k * 60, 0))
        # Plates, vents, tail.
        for k in range(9):
            for s in (-1, 1):
                m.box((-1080 + k * 210, s * 306, 60), (-900 + k * 210, s * 326, 180), S if k % 3 == 1 else P, 8)
                m.box((-1080 + k * 210, s * 270, 200), (-900 + k * 210, s * 312, 300), P, 8)
        for s in (-1, 1):
            m.prism([(-1420, 250), (-1000, 300), (-1220, 700), (-1400, 700)], s * 236 - 14, s * 236 + 14, P, 1, 8)
            m.block((-1310, s * 236, 712), (60, 24, 24), "M_NavLight", 4)
            m.lathe([(-1500, 0), (-1490, 90), (-1330, 130), (-1100, 120), (-1060, 0)], S, 22, FWD, (0, s * 150, 170), wear=0.3)
            m.lathe([(-1506, 0), (-1494, 80)], "M_Exhaust", 20, FWD, (0, s * 150, 170))
        for k in range(5):
            m.box((-700 + k * 260, -200, 344), (-560 + k * 260, 200, 372), S, 8)

    @model
    def CannonBase(m):
        """The hub the legs fold round. The origin is the ground under it."""
        S, P = "M_Steel", "M_Petrol"
        m.lathe([(8, 0), (8, 62), (16, 74), (30, 76), (36, 66), (60, 60), (66, 70), (92, 70), (98, 62), (98, 0)], S, 32, UP, wear=0.35)
        m.lathe([(98, 0), (98, 56), (112, 56), (114, 50), (114, 0)], "M_Copper", 32, UP, wear=0.4)
        m.lathe([(-14, 0), (-12, 20), (8, 34)], S, 18, UP, wear=0.5)
        for k in range(4):
            b = rot(0, 45 + 90 * k, 0)
            for s in (-1, 1):
                m.box((44, s * 17 - 5, 56), (82, s * 17 + 5, 104), P, 2, m=b)
            m.lathe([(-25, 0), (-25, 9), (25, 9), (25, 0)], "M_Brass", 16, frame(b[1]), b[0] * 64 + [0, 0, 78], wear=0.5)
        for k in range(8):
            b = rot(0, 45 * k + 22.5, 0)
            m.box((66, -11, 34), (76, 11, 62), P if k % 2 else "M_Saffron", 2, m=b)
        for k in range(3):
            a = np.radians(120 * k + 10)
            m.tube(curve([(60 * np.cos(a), 60 * np.sin(a), 40), (92 * np.cos(a + .3), 92 * np.sin(a + .3), 52), (84 * np.cos(a + .7), 84 * np.sin(a + .7), 88), (52 * np.cos(a + .9), 52 * np.sin(a + .9), 106)], 16), 3.6, "M_Rubber", 10, ripple=0.1, ripple_len=3)

    @model
    def CannonLeg(m):
        """One leg along +X from its hip. 190 long with a spade foot."""
        S, P = "M_Steel", "M_Petrol"
        m.prism([(-12, -10), (112, -8), (126, 0), (112, 12), (-4, 17), (-14, 6)], -13, 13, P, 1, 2.4, taper=0.92)
        m.box((10, -15, 12), (100, 15, 18), "M_Saffron", 1.6)
        for x in range(18, 96, 16):
            m.box((x, -15.6, 17), (x + 7, 15.6, 18.8), "M_Rubber", 0.6)
        m.lathe([(30, 0), (30, 7), (128, 7), (130, 4.4), (172, 4.4), (172, 0)], S, 16, FWD, (0, 0, -16), wear=0.6)
        m.lathe([(100, 0), (100, 11), (170, 9), (174, 0)], S, 18, FWD, (0, 0, 2), wear=0.4)
        m.prism([(160, -34), (214, -20), (208, 12), (184, 18), (164, 10)], -34, 34, S, 1, 3, taper=0.7)
        for s in (-1, 0, 1):
            m.prism([(196, -22), (226, -40), (212, -6)], s * 22 - 4, s * 22 + 4, "M_Rust", 1, 1.2)
        stripe(m, 20, 100, -4, 6, 13.2, 0, 2, 1)
        stripe(m, 20, 100, -4, 6, -13.2, 0, 2, -1)

    @model
    def CannonTurret(m):
        """Cheeks, shield and loader. The barrel pivots 74 above the origin."""
        S, P = "M_Steel", "M_Petrol"
        m.lathe([(0, 0), (0, 74), (10, 78), (18, 74), (22, 60), (22, 0)], S, 32, UP, wear=0.4)
        for s in (-1, 1):
            m.prism([(-78, 18), (52, 18), (62, 60), (34, 108), (-40, 112), (-86, 70)], s * 37, s * 53, P, 1, 3, taper=0.96)
            m.lathe([(s * 52, 0), (s * 52, 24), (s * 60, 21), (s * 62, 0)][::s], "M_Brass", 24, frame((0, 1, 0)), (0, 0, 74), wear=0.5)
            for x, z in ((-62, 34), (40, 34), (-30, 98), (26, 96)):
                bolt(m, (x, s * 53, z), (0, s, 0), 3)
            stripe(m, -70, 44, 22, 32, s * 53.4, 0, 2, s)
            # Angled gun shield, split for the barrel.
            m.prism([(70, 10), (80, 8), (62, 128), (52, 130)], s * 30, s * 108, P, 1, 2.4)
            m.prism([(80, 30), (84, 30), (72, 108), (68, 108)], s * 40, s * 98, S, 1, 1.4)
            m.box((48, s * 60, 40), (70, s * 72, 56), S, 2)
            # Ready shells in racks behind the cheeks.
            for k in range(3):
                m.lathe([(0, 0), (0, 9), (40, 9), (52, 6), (60, 0)], "M_Brass", 16, UP, (-66 + k * 24, s * 70, 24), wear=0.5)
                m.lathe([(40, 9.2), (52, 6.2), (60.4, 0)], "M_ArmorRed", 16, UP, (-66 + k * 24, s * 70, 24))
            m.box((-82, s * 58, 18), (-4, s * 82, 25), S, 1.4)
            m.box((-82, s * 80, 44), (-4, s * 83, 50), S, 1)
        m.box((-104, -36, 20), (-74, 36, 84), S, 3)
        m.box((-108, -28, 30), (-102, 28, 60), "M_Lamp", 1)
        m.rod((-96, 52, 60), (-96, 52, 138), 3, S, 10)
        m.tube(curve([(-90, -30, 80), (-104, -44, 118), (-60, -46, 132), (-36, -42, 108)], 16), 5, "M_Rubber", 10, ripple=0.12, ripple_len=4)

    @model
    def CannonBarrel(m):
        """Along +X from the trunnion. The muzzle is at 415."""
        S = "M_Steel"
        m.box((-92, -28, -28), (36, 28, 28), "M_Petrol", 5)
        m.lathe([(-118, 0), (-118, 21), (-110, 26), (-92, 26), (-92, 0)], S, 24, wear=0.5)
        m.lathe([(30, 0), (34, 31), (70, 31), (76, 25), (176, 23), (182, 19), (330, 17), (336, 0)], S, 30, wear=0.35)
        for x in (96, 118, 140, 162):
            m.lathe([(x, 23), (x + 2, 28), (x + 9, 28), (x + 11, 23)], "M_Copper", 28, wear=0.4)
        # Slotted muzzle brake.
        m.lathe([(326, 0), (330, 27), (344, 30), (352, 22), (360, 22), (366, 31), (380, 31), (386, 22), (394, 22), (400, 30), (412, 28), (415, 20), (415, 14), (380, 12)], S, 28, wear=0.6)
        m.lathe([(414.5, 14), (380, 11), (379, 0)], "M_Rubber", 24)
        for s in (-1, 1):
            m.lathe([(-60, 0), (-60, 10), (112, 10), (114, 6), (214, 6), (214, 0)], S, 18, at=(0, s * 22, 34), wear=0.6)
            m.box((204, s * 22 - 8, 14), (216, s * 22 + 8, 42), "M_Petrol", 2)
        m.lathe([(-50, 0), (-50, 9), (96, 9), (96, 0)], "M_Brass", 16, at=(0, 0, 38), wear=0.5)
        stripe(m, -80, 24, -8, 8, 28.4, 0, 2, 1)
        stripe(m, -80, 24, -8, 8, -28.4, 0, 2, -1)

    @model
    def OutpostPad(m):
        """What marks a spot: a foundation frame flush with the salt, corner posts and a folded kit of parts."""
        S = "M_Steel"
        for s in (-1, 1):
            m.box((-210, s * 226 - 9, -8), (214, s * 226 + 9, 3), S, 1.4)
            m.box((s * 206 - 9, -226, -8), (s * 206 + 9, 226, 3), S, 1.4)
            stripe(m, -190, 190, s * 226 - 5, s * 226 + 5, 3.3, 0, 1, 1)
            for x in (-206, 206):
                m.box((x - 11, s * 226 - 11, -4), (x + 11, s * 226 + 11, 26), "M_Saffron", 2)
                m.box((x - 6, s * 226 - 6, 26), (x + 6, s * 226 + 6, 31), "M_Mint", 1)
        for y in (-110, 0, 110):
            m.box((-200, y - 4, -8), (200, y + 4, 1), S, 1)
        # The kit: stacked wall plates strapped to a pallet.
        m.box((-60, -92, 0), (60, 92, 9), "M_Rust", 1.6)
        for k in range(5):
            m.box((-54 + k * 2, -84 + (k % 2) * 5, 10 + k * 8), (52 + k * 1.5, 82 - (k % 3) * 5, 17 + k * 8), "M_Petrol" if k % 2 else "M_Ceramic", 1.4)
        for y in (-50, 50):
            m.box((-57, y - 4, 8), (57, y + 4, 53), "M_Rubber", 1)

    def frame_bits(m):
        S = "M_Steel"
        for s in (-1, 1):
            for x in (-190, 206):
                m.box((x - 7, s * 226 - 7, -10), (x + 7, s * 226 + 7, 234), S, 1.6)
            m.box((-196, s * 226 - 6, 224), (212, s * 226 + 6, 236), S, 1.4)
            m.rod((-190, s * 226, 20), (206, s * 226, 214), 2.6, S, 8)
        for x in (-190, 206):
            m.box((x - 6, -226, 224), (x + 6, 226, 236), S, 1.4)

    @model
    def OutpostFrame(m):
        """The skeleton that rises while it is being built."""
        frame_bits(m)
        for z in (40, 90, 128):
            m.box((198, -222, z - 3), (206, 222, z + 3), "M_Saffron", 1)

    @model
    def Outpost(m):
        """A low breastwork with a roof on posts and an open back. Same bones as the bunkers, half the size. RFEOutwork.cpp owns its blocks."""
        S, P = "M_Steel", "M_Petrol"
        frame_bits(m)
        m.box((-206, -218, -6), (190, 218, 1.4), "M_Deck", 1)
        # Front: a sloped ceramic skirt over a plated wall, with a sill to shoot across.
        m.box((178, -240, 0), (206, 240, 124), P, 2.4)
        for k in range(8):
            y = -238 + k * 59.6
            m.prism([(206, 0), (252, 0), (246, 44), (214, 116), (206, 116)], y + 1, y + 57, "M_Ceramic", 1, 2.4)
            m.box((177, y + 4, 14), (180, y + 54, 106), S if k % 3 else "M_Rust", 1)
        m.box((172, -244, 122), (218, 244, 132), S, 2)
        for s in (-1, 1):
            m.box((-120, s * 222 - 16, 0), (190, s * 222 + 16, 124), P, 2.4)
            m.box((-126, s * 222 - 20, 122), (196, s * 222 + 20, 132), S, 2)
            for k in range(5):
                x = -116 + k * 61
                m.prism([(s * 238, 0), (s * 262, 0), (s * 256, 50), (s * 240, 112)], x + 1, x + 58, "M_Ceramic", 0, 2.2)
                panel(m, (x + 2, s * 206, 16), (x + 56, s * 206, 104), 1, -s, S if k % 2 else P)
            stripe(m, -120, -96, 10, 118, s * 206 - s * 0.6, 0, 2, -s)
        # Roof: a shallow pitched cap with scales, lit underneath.
        m.box((-212, -250, 234), (232, 250, 250), S, 3)
        for k in range(6):
            x = 236 - k * 74
            m.prism([(x, 240 + k * 3), (x, 252 + k * 3), (x - 86, 262 + k * 3), (x - 86, 250 + k * 3)], -254, 254, "M_Petrol" if k % 2 else "M_Ceramic", 1, 2)
        m.box((222, -256, 226), (240, 256, 256), "M_Rust", 2.4)
        for y in (-130, 130):
            m.box((-60, y - 9, 228), (90, y + 9, 234), "M_Lamp", 1)
        # Supply on both sides, a mint strip where it heals.
        for s in (-1, 1):
            m.box((-104, s * 176, 2), (-36, s * 204, 66), "M_Saffron", 2.4)
            m.box((-98, s * 174, 40), (-42, s * 177, 52), "M_Mint", 0.8)
            m.box((-24, s * 180, 2), (30, s * 204, 44), S, 2)
            for k in range(3):
                m.lathe([(0, 0), (0, 7), (26, 7), (30, 4), (30, 0)], "M_Copper", 14, UP, (-12 + k * 16, s * 192, 44))
        m.rod((-170, 236, 232), (-170, 236, 410), 2.4, S, 8)
        m.block((-170, 236, 414), (10, 10, 12), "M_Mint", 2)
