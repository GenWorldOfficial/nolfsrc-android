#!/usr/bin/env python3
"""crossbow.py -- M-P8-30: makes crossbow.gun, a hunting bow on a stock, for the crossbow.  See forge.py."""
from forge import *

RAIL = 0.500


def build():
    # the stock and what it is held by
    limb([(-1.030, 0.180, .056, .292), (-0.940, 0.200, .060, .278), (-0.700, 0.310, .060, .180), (-0.500, 0.350, .056, .142), (-0.250, 0.366, .056, .126), (0.000, 0.372, .058, .118), (0.300, 0.392, .056, .098), (0.720, 0.402, .058, .088), (0.900, 0.352, .064, .138), (1.200, 0.342, .065, .148),
          (1.420, 0.372, .062, .118), (1.600, 0.410, .056, .080), (2.000, 0.418, .052, .070)], WOOD, 'stock', 3.0, 44, tilt=[-3, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], dome=.4)
    plate(fillet([(-1.082, 0.458, .04), (-1.024, 0.474, .02), (-1.024, -0.130, .02), (-1.082, -0.116, .04)]), -0.0560, 0.0560, RUBBER, 'stock', 0.018, k=4)
    limb([(0.034, 0.330, .046, .084), (0.012, 0.220, .054, .080), (-0.004, 0.090, .057, .080), (-0.012, -0.040, .057, .082), (-0.010, -0.136, .055, .086)], WOOD, 'stock', 2.6, 36, tilt=[-82, -84, -88, -91, -93], ends=(0, 1))
    # the rail the bolt flies along, with its groove
    line = [(-.0480, .4550), (.0480, .4550), (.0480, .4880), (.0440, .4990), (.0140, .5000), (.0100, .4950), (.0050, .4900), (0.0, .4885), (-.0050, .4900), (-.0100, .4950), (-.0140, .5000), (-.0440, .4990), (-.0480, .4880)]
    plate(fillet([(*p, .0015) for p in line]), 0.440, 2.114, ALLOY, 'stock', 0.003, to=FRONT)
    # the lock: a block of steel with the claws that hold the string, an ear on each side, the sight on it
    plate(fillet([(0.300, 0.452, .02), (0.320, 0.512, .02), (0.480, 0.522, .008), (0.484, 0.496, .004), (0.640, 0.496, .004), (0.660, 0.452, .02)]), -0.0520, 0.0520, BLUED, 'stock', 0.007)
    for x0, x1 in ((.0120, .0300), (-.0300, -.0120)):
        plate(fillet([(0.440, 0.490, .006), (0.440, 0.548, .02), (0.490, 0.562, .01), (0.524, 0.552, .008), (0.520, 0.540, .006), (0.500, 0.536, .006), (0.496, 0.490, .006)]), x0, x1, STEEL, 'stock', 0.003)
    plate(fillet([(0.360, 0.508, .006), (0.360, 0.640, .012), (0.392, 0.640, .012), (0.404, 0.508, .006)]), -0.0170, 0.0170, BLUED, 'sight', 0.005)
    # a ring to look through
    a = np.linspace(0, 2 * np.pi, 25)[:-1]
    tube(np.stack([.020 * np.cos(a), .654 + .020 * np.sin(a), .377 + 0 * a], 1), .0052, BLUED, 'sight', True)
    # guard and trigger
    ribbon([(0.430, 0.310, 0), (0.436, 0.130, .08), (0.380, 0.052, .08), (0.180, 0.044, .08), (0.076, 0.110, .06)], .0068, .0205, BLUED, 'stock')
    y = np.linspace(0.300, 0.080, 13); v = (0.300 - y) / 0.220
    front = 0.252 - 0.040 * np.sin(v * np.pi * .8) + 0.028 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .034 + .014 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -.0140, .0140, BRIGHT, 'trigger', .005)
    plate(fillet([(0.130, 0.292, .01), (0.420, 0.300, .01), (0.420, 0.282, .006), (0.130, 0.274, .006)]), -.0350, .0350, BLUED, 'stock', .004)
    # the block that carries the bow
    line = fillet([(-0.294, 2.052, .02), (-0.100, 1.984, .04), (0.100, 1.984, .04), (0.294, 2.052, .02), (0.294, 2.120, .02), (0.120, 2.160, .03), (-0.120, 2.160, .03), (-0.294, 2.120, .02)])
    plate(line, 0.3560, 0.5180, ALLOY, 'riser', (0.010, 0.010), to=ABOVE, k=3)
    for sg in (1, -1):
        s = [(sg * .070, 2.120, .02), (sg * .284, 2.080, .01), (sg * .292, 2.140, .01), (sg * .090, 2.196, .02)]
        plate(fillet(s), 0.3420, 0.5340, BLUED, 'riser', 0.007, to=ABOVE)
        for x in (.150, .245):
            lathe_up((sg * x, 2.150 - x * .16), [(0.530, .0165), (0.542, .0165, .8), (0.545, .0120, .5), (0.545, 0.0)], BRIGHT, 'riser', 18)
    # the bow: two strips above and two below, on each side
    for sg, n in ((1, (33, 34, 35, 36)), (-1, (33, 37, 38, 39))):
        q = PchipInterpolator([.12, .30, .46, .598, .700, .808, .900, .935], [2.1200, 2.0960, 2.0580, 2.0120, 1.9360, 1.8160, 1.7000, 1.6300])
        x = np.r_[np.linspace(.14, .598, 9), np.linspace(.63, .935, 11)]
        p = np.stack([x, q(x)], 1)
        t = np.gradient(p, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); m = np.stack([-t[:, 1], t[:, 0]], 1)
        w = np.interp(x, [.14, .598, .935], [.0140, .0120, .0095])[:, None]
        hi = np.interp(x, [.14, .5, .935], [.0290, .0250, .0200])[:, None]
        who = ['limb%d' % n[int(np.searchsorted([.595, .753, .865], k))] for k in x]
        for y0 in (.3880, .4880):
            ring = [(-1, -1), (-.7, -1), (.7, -1), (1, -1), (1, -.7), (1, .7), (1, 1), (.7, 1), (-.7, 1), (-1, 1), (-1, .7), (-1, -.7), (-1, -1)]
            Q = np.stack([np.stack([sg * (p[:, 0] + m[:, 0] * w[:, 0] * a), y0 + hi[:, 0] * b, p[:, 1] + m[:, 1] * w[:, 0] * a], 1) for a, b in ring], 1)
            per = np.r_[0, np.cumsum([np.hypot((a1 - a0) * .012, (b1 - b0) * .025) for (a0, b0), (a1, b1) in zip(ring, ring[1:])])]
            l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
            M = np.stack([np.stack([sg * m[:, 0] * (abs(a) > .9) * np.sign(a) * (1 if abs(b) < .9 else .7), np.full(len(x), np.sign(b) * (abs(b) > .9) * (1 if abs(a) < .9 else .7)), m[:, 1] * (abs(a) > .9) * np.sign(a) * (1 if abs(b) < .9 else .7)], 1) for a, b in ring], 1)
            e = np.array([1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1.])
            grid(Q, np.stack([np.repeat(per[None], len(x), 0), np.repeat(l[:, None], len(ring), 1)], 2), PLASTIC, [k for k in who for _ in ring], e[None], n=M)
        # the wheel at its end, turning in a fork
        o = (sg * .985, 1.590)
        W = 'limb%d' % n[3]
        rim = circle(o[0], o[1], .1420, 44)
        cut = []
        for k in range(5):
            b = k * 2 * np.pi / 5 + .4
            r0, r1, h = .044, .108, .44
            t_ = np.linspace(-h, h, 7)
            cut.append(np.r_[np.stack([o[0] + r1 * np.cos(b + t_), o[1] + r1 * np.sin(b + t_)], 1), np.stack([o[0] + r0 * np.cos(b + t_[::-1] * .55), o[1] + r0 * np.sin(b + t_[::-1] * .55)], 1)])
        plate(rim, .4270, .4490, ALLOY, W, .003, holes=cut, to=ABOVE)
        rim2 = circle(o[0] + sg * .020, o[1] - .010, .1050, 36)
        plate(rim2, .4150, .4275, ALLOY, W, .002, to=ABOVE, holes=[circle(o[0] + sg * .020, o[1] - .010, .070, 24)])
        lathe_up(o, [(.3500, 0.0), (.3500, .0160, .7), (.5260, .0160, .7), (.5260, 0.0)], BRIGHT, W, 18)
        for y0 in (.3880, .4880):
            f = fillet([(sg * .895, 1.690, .012), (sg * .955, 1.700, .012), (sg * 1.012, 1.590, .024), (sg * .985, 1.562, .02), (sg * .952, 1.590, .02), (sg * .905, 1.640, .02)])
            plate(f, y0 - .0140, y0 + .0140, BLUED, W, .004, to=ABOVE)
        # the string: from the wheel to the claws; the cable below it
        for (p0, w0), (p1, w1), r in ((((sg * 1.046, .4390, 1.4650), 'string%d' % n[3]), ((sg * .004, .5290, .5130), 'nock'), .0062), (((sg * .930, .4210, 1.6900), 'cable%d' % n[3]), ((0.0, .3260, 1.6580), 'yoke'), .0050)):
            p0, p1 = np.array(p0), np.array(p1)
            d = (p1 - p0) / np.linalg.norm(p1 - p0)
            s_ = np.cross(d, [0, 1, 0]); s_ /= np.linalg.norm(s_); u = np.cross(s_, d)
            a_ = np.linspace(0, 2 * np.pi, 9)
            M = (s_[None] * np.cos(a_)[:, None] + u[None] * np.sin(a_)[:, None])
            Q = np.stack([p0 + r * M, p1 + r * M])
            grid(Q, np.stack([np.repeat(a_[None] * r, 2, 0), np.repeat(np.array([[0], [np.linalg.norm(p1 - p0)]]), 9, 1)], 2), CORD, [w0] * 9 + [w1] * 9, 0, n=np.stack([M, M]), scale=.8)
    lathe([(-.0300, 0.0), (-.0300, .0095), (.0300, .0095), (.0300, 0.0)], CORD, 'nock', (.5290, .5120), 'x', 12)
    # the stirrup for a foot
    p = np.array([(.052, .440, 2.150), (.075, .438, 2.200), (.160, .408, 2.290), (.226, .386, 2.400), (.236, .372, 2.490), (.205, .362, 2.580), (.150, .356, 2.618), (0.0, .354, 2.622)])
    p = np.r_[p, p[-2::-1] * [-1, 1, 1]]
    u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    tube(PchipInterpolator(u, p)(np.linspace(0, u[-1], 46)), .0165, BLUED, 'riser', sides=12)
    # a pin to aim with, on the left
    flat(fillet([(2.020, 0.470, .008), (2.110, 0.470, .008), (2.110, 0.530, .01), (2.084, 0.548, .01), (2.080, 0.640, .008), (2.060, 0.640, .008), (2.056, 0.548, .01), (2.020, 0.530, .01)]), -1, .0980, .1100, BLUED, 'riser', .003)
    lathe([(-.1100, .0060), (-.0300, .0050), (-.0280, .0080, .6), (-.0120, .0080, .6), (-.0100, 0.0)], BRASS, 'riser', (.620, 2.070), 'x', 12)
    # the bolt it shoots: shaft, head, three vanes
    lathe([(.5160, 0.0), (.5160, .0110), (.5400, .0135), (2.3900, .0135), (2.3920, .0150, .5), (2.4300, .0150, .5), (2.4360, .0175, .5), (2.4800, .0165), (2.5600, .0040), (2.5750, 0.0)], ALLOY, 'arrow', (0, .5195), sides=16)
    vane = fillet([(.5900, 0.0, .001), (.6060, .0480, .02), (.6600, .0560, .02), (.8300, .0140, .03), (.8800, 0.0, .001)])
    for an in (90, 210, 330):
        d = np.array([np.cos(np.radians(an)), np.sin(np.radians(an))]); m = np.array([-d[1], d[0]])
        to = lambda a, b, h, d=d, m=m: np.stack([d[0] * b + m[0] * h, d[1] * b + m[1] * h, a], -1)
        n0 = len(P)
        plate(vane + [0, .0120], -.0016, .0016, PAINT, 'arrow', .0006, to=to, k=1)
        for i in range(n0, len(P)):
            P[i] = P[i] + [0, .5195, 0]


build()


def detail(c):
    st = c.of('stock')
    wood = st & c.kind(WOOD)
    grip = wood & (c.Y < .30) & (np.abs(c.Z - .01) < .12)
    fl = smooth(.4, .7, np.abs(c.N[..., 0]))
    c.checks(np.where(grip, fl * smooth(0, .004, c.inbox(c.Z, c.Y, -.066, .076, -.110, .215, .03)), 0), c.Z, c.Y, .0150, .0034, .75)
    c.checks(np.where(wood, smooth(.4, .7, np.abs(c.N[..., 0])) * smooth(0, .004, c.inbox(c.Z, c.Y, .900, 1.330, .270, .400, .05)), 0), c.Z, c.Y, .0150, .0032, 1.3)
    al = st & c.kind(ALLOY)
    for i in range(20):
        c.line(al & (c.N[..., 1] > .7), c.Z, c.X, (.75 + i * .06, .030), (.75 + i * .06, .043), .0014, .0012)
    c.write('150 LBS', .150, 2.00, .0200, 1, c.of('riser'))
    c.write('HUNTER 67', 1.560, .4760, .0170, -1, al)
    c.write('HUNTER 67', 1.600, .4760, .0170, 1, al)
    rb = c.kind(RUBBER)
    c.ribs(rb & (c.N[..., 2] < -.6), c.Y, .026, .0030, .55, .85)
    li = np.zeros_like(st)
    for n in range(33, 40):
        li |= c.of('limb%d' % n)
    c.paint(np.where(li & c.kind(PLASTIC) & (np.abs(np.abs(c.X) - .50) < .012), .9, 0), (198, 164, 70), .5, 0)
    ar = c.of('arrow')
    c.paint(np.where(ar & c.kind(PAINT) & (c.Y > .533), 1, 0), (196, 40, 30), .6, 0)
    c.paint(np.where(ar & c.kind(PAINT) & (c.Y <= .533), 1, 0), (214, 200, 168), .7, 0)
    c.ribs(ar & c.kind(PAINT), c.Z + c.Y * .8, .0075, .0010)
    for z, y_, r in ((.900, .402, 0),):
        pass
    cord = c.kind(CORD)
    c.ribs(cord, c.Z * .7 + np.abs(c.X) * .7 + np.arctan2(c.N[..., 1], c.N[..., 2] + 1e-6) * .003, .0085, .0012)
    c.paint(np.where(cord & (np.abs(c.X) < .11) & (c.Z < .75), .9, 0), (60, 34, 28), .8, 0)


J = {'stock': (23, 1), 'riser': (28, 1), 'sight': (25, 1), 'trigger': (24, 1), 'arrow': (31, 1), 'nock': (42, 1), 'string36': (41, 1), 'string39': (40, 1), 'cable36': (36, 1), 'cable39': (39, 1), 'yoke': (45, 1)}
J.update({'limb%d' % n: (n, 1) for n in range(33, 40)})
finish('crossbow', J, detail, loose=('arrow',), look={WOOD: ((86, 54, 36), .0, .36, 0.0, (128, 86, 58), .32, .5), PAINT: ((200, 190, 170), .05, .7, 0.0, None, 0, 0), ALLOY: ((96, 98, 100), .10, .40, 1.0, (178, 178, 178), .30, .9)}, wood=dict(along=(.01, .03, 1), ring=26, dark=.5))
