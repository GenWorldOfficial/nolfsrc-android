#!/usr/bin/env python3
"""barrette.py -- M-P8-41: makes barrette.gun, the barrette with the poisoned pin and the pick.  See forge.py.
In a frame of its own: y out of its face, z to the pin."""
from forge import *


def bow(z):
    return .046 - .088 * (z / .27) ** 2 - .012 * (z / .27) ** 4


key = np.array([(-.262, .030), (-.250, -.006), (-.205, -.050), (-.150, -.088), (-.080, -.122), (0, -.146), (.080, -.156), (.150, -.146), (.210, -.116), (.252, -.066), (.270, 0), (.256, .064), (.215, .114), (.155, .140), (.095, .144), (.035, .124), (-.025, .082), (-.075, .036), (-.120, .008), (-.160, .000), (-.186, .014), (-.196, .036), (-.188, .056), (-.196, .078), (-.224, .088), (-.250, .070)])
t = np.arange(len(key) + 6) - 3
k = np.array([key[i % len(key)] for i in t]); u = np.arange(0, len(key), .2)
from scipy.interpolate import CubicSpline
line = np.stack([CubicSpline(t, k[:, 1])(u), CubicSpline(t, k[:, 0])(u)], 1)       # (x, z)
line = line if Polygon(line).exterior.is_ccw else line[::-1]
G = Polygon(line)
in_ = np.array(G.buffer(-.0150).exterior.coords)[:-1]
up = lambda d: (lambda x, z: bow(z) + d - .35 * x * x)
shell(line, up(0), .0200, .010, BRASS, 'main', step=.014)
shell(in_[::2], up(.0070), .0150, .012, PAINT, 'main', step=.012)
at = lambda x, z, d=0: (x, float(up(d)(x, z)), z)
q = np.array(G.buffer(-.0125).exterior.coords)[:-1][::2]
tube(np.stack([q[:, 0], up(.0112)(q[:, 0], q[:, 1]), q[:, 1]], 1), .0032, BRASS, 'main', True, 8)
# a stone in its middle, small ones to the tail
for x, z, r in ((-.004, .110, .034), (-.040, .018, .015), (-.058, -.040, .012), (-.062, -.092, .010), (-.052, -.138, .008)):
    p = np.array(at(x, z, .012)); n = np.array([0.0 + .7 * x, 1, .65 * z / .27]); n /= np.linalg.norm(n)
    with along(p, p + n):
        lathe([(-.004, r * 1.22), (.002, r * 1.22, .8), (.005, r * 1.06, .9), (.005, r * .96)], BRASS, 'main', sides=32)
        for a0, a1, r0, r1, h0, h1 in ((0, 0, 1, .62, .003, .003 + r * .38),):
            m = 8 if r > .02 else 6
            for i in range(m):              # facets
                a, b = i * 2 * np.pi / m, (i + 1) * 2 * np.pi / m
                V = np.array([(r * np.cos(a), r * np.sin(a), h0), (r * np.cos(b), r * np.sin(b), h0), (r * r1 * np.cos(b), r * r1 * np.sin(b), h1), (r * r1 * np.cos(a), r * r1 * np.sin(a), h1)])
                nn = np.cross(V[1] - V[0], V[3] - V[0]); add(V, np.repeat(nn[None], 4, 0), [(0, 0), (r, 0), (r, r * .5), (0, r * .5)], .1, [(0, 1, 2), (0, 2, 3)], GLASS, 'main', 1.5)
            a = np.arange(m) * 2 * np.pi / m
            V = np.stack([r * r1 * np.cos(a), r * r1 * np.sin(a), 0 * a + h1], 1); add(V, np.repeat([[0, 0, 1.]], m, 0), V[:, :2], .1, [(0, i, i + 1) for i in range(1, m - 1)], GLASS, 'main', 1.5)
# under it: a bridge, the clasp
plate(fillet([(-.236, -.034, .004), (-.228, -.058, .005), (-.216, -.058, .005), (-.216, -.020, .004)]), -.058, .022, STEEL, 'latch', .002)
plate(fillet([(.198, -.012, .004), (.198, -.076, .006), (.232, -.076, .006), (.232, -.020, .004)]), -.076, .040, STEEL, 'latch', .003, holes=(circle(.215, -.060, .0055, 14),))
plate(fillet([(-.224, -.040, .004), (.226, -.040, .004), (.226, -.0335, .003), (-.224, -.0335, .003)]), -.030, .004, BRIGHT, 'latch', .0015)
rod((-.052, -.030, -.222), (.014, -.030, -.222), .0070, STEEL, 'latch')
# the pin and the pick, each in its sleeve
for x in (.012, -.054):
    with along((x, -.0625, -.007), (x, -.0625, 1)):
        lathe([(0, 0.0), (0, .0080, .6), (.004, .0100, .8), (.250, .0100, .8), (.254, .0084), (.440, .0084, .6), (.446, .0066, 1), (.463, .0060, .6), (.463, 0.0)], BRIGHT, 'sleeves', sides=20)
        for z in (.268, .276, .284):
            lathe([(z, .0080), (z + .001, .0098, .8), (z + .004, .0098, .8), (z + .005, .0080)], BRASS, 'sleeves', sides=20)
with along((.012, -.0625, .452), (.004, -.0625, .553)):
    lathe([(0, .0046), (.098, .0032), (.101, .0030)], BRIGHT, 'pin', sides=14)
with along((.004, -.0625, .552), (-.022, -.0625, .585)):
    lathe([(0, .0030), (.030, .0014), (.042, 0.0)], BRIGHT, 'point', sides=12)
z = np.linspace(.440, .560, 40); v = np.clip((z - .478) / .082, 0, 1)
q = np.r_[np.stack([-.0510 + .0030 * np.sin(v * 5 * np.pi) * (v > 0), z], 1), np.stack([-.0570 + 0 * z - .0010 * v, z], 1)[::-1]]
plate(q if Polygon(q).exterior.is_ccw else q[::-1], -.0650, -.0600, STEEL, 'pick', .0010, to=ABOVE)


def detail(c):
    m = c.of('main')
    e = m & c.kind(PAINT)
    x, z = c.X, c.Z
    # swirls under the enamel
    s = np.sin(38 * (z + .35 * np.sin(6 * x + 1)) + 30 * x)
    c.paint(np.where(e, .35 * smooth(.2, .9, s), 0), (255, 214, 92), .12, 0)
    c.paint(np.where(m & c.kind(BRASS) & (c.N[..., 1] < -.5), 0, 0), (0, 0, 0))
    c.paint(np.where(m & c.kind(GLASS) & (z > .06), 1, 0), (18, 130, 74), .05, 0)
    c.paint(np.where(m & c.kind(GLASS) & (z < .06), 1, 0), (210, 222, 228), .04, 0)
    c.paint(np.where(c.of('point'), .8, 0), (70, 130, 60), .15, .3)


T = np.eye(4); T[2, 2] = .62; T[2, 3] = -.175                       # shut: the pins are in
finish('barrette', {'main': (1, 1), 'latch': (2, 2), 'sleeves': (3, 2), 'pin': (4, 2), 'point': (5, 2), 'pick': (6, 2)}, detail, 1024, world={n: T for n in ('sleeves', 'pin', 'point', 'pick')},
       look={PAINT: ((226, 172, 24), .05, .14, 0.0, (246, 210, 100), .12, .2), BRASS: ((208, 168, 92), .08, .20, 1.0, (232, 202, 136), .16, .5)})
