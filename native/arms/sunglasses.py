#!/usr/bin/env python3
"""sunglasses.py -- M-P8-41: makes sunglasses.gun, the sunglasses with the camera.  See forge.py.
In a frame of their own: as they are worn, z before her."""
from forge import *
from scipy.interpolate import CubicSpline

bend = lambda x, y=0: .404 - .118 * (np.abs(x) / .42) ** 2.2 - .10 * np.asarray(y) ** 2


def loop(key, n=8):
    key = np.array(key, float); m = len(key); t = np.arange(-3, m + 3); k = key[t % m]; u = np.arange(0, m, 1 / n)
    q = np.stack([CubicSpline(t, k[:, 0])(u), CubicSpline(t, k[:, 1])(u)], 1)
    return q if Polygon(q).exterior.is_ccw else q[::-1]


half = [(0, .078), (.050, .094), (.110, .128), (.200, .146), (.300, .142), (.385, .122), (.418, .092), (.408, .050), (.388, -.020), (.350, -.090), (.285, -.138), (.210, -.152), (.135, -.136), (.075, -.086), (.042, -.012), (.020, .022)]
line = loop(half + [(0, .030)] + [(-x, y) for x, y in half[:0:-1]])
eye = [(.060, .034), (.100, .078), (.170, .106), (.250, .106), (.325, .084), (.352, .040), (.338, -.030), (.290, -.088), (.215, -.112), (.145, -.098), (.090, -.050)]
R_ = loop(eye); L_ = loop([(-x, y) for x, y in eye])
shell(line, bend, .0360, .0150, PLASTIC, 'frame', holes=(R_, L_), to=FRONT, step=.016)
for q, s in ((R_, 1), (L_, -1)):
    g = np.array(Polygon(q).buffer(.004).exterior.coords)[:-1]
    bulge = lambda x, y, s=s: bend(x, y) + .018 * np.clip(1 - ((x - s * .21) / .16) ** 2 - (y / .125) ** 2, 0, 1)
    shell(g[::2], lambda x, y: bulge(x, y) + .004, .0050, .004, GLASS, 'outer', to=FRONT, step=.020)
    shell(g[::2], lambda x, y: bulge(x, y) - .006, .0050, .004, GLASS, 'inner', to=FRONT, step=.020)
    # rivets at the corners
    for y in (.098, .078):
        p = np.array([s * .384, y, float(bend(.384, y)) + .0165]); screw(p, np.array([s * .42, 0, .9]), .0060, BRIGHT, 'frame', 14)
    # the temple
    z = np.linspace(.300, -.388, 40); v = (.300 - z) / .688
    x = s * (.400 + .018 * np.sin(np.pi * np.clip(v * 1.15, 0, 1)) - .030 * smooth(.55, 1, v))
    y0 = PchipInterpolator([0, .2, .5, .75, .93, 1], [.052, .036, -.010, -.058, -.098, -.112])(v); hh = PchipInterpolator([0, .12, .5, .8, .95, 1], [.036, .026, .024, .032, .034, .018])(v)
    a = np.linspace(0, 2 * np.pi, 25); ca, sa = np.cos(a), np.sin(a)
    ca, sa = np.sign(ca) * np.abs(ca) ** .8, np.sign(sa) * np.abs(sa) ** .8
    Q = np.stack([x[:, None] + .0095 * ca, y0[:, None] + hh[:, None] * sa, np.repeat(z[:, None], 25, 1)], 2)
    c0, c1 = Q[:1].mean(1, keepdims=True), Q[-1:].mean(1, keepdims=True)
    Q = np.concatenate([np.repeat(c0, 25, 1), Q[:1] * .5 + c0 * .5, Q, (Q[-1:] - c1) * .75 + c1 + [0, 0, -.007], (Q[-1:] - c1) * .3 + c1 + [0, 0, -.011], np.repeat(c1, 25, 1) + [0, 0, -.012]])
    du = np.roll(Q[:, :-1], -1, 1) - np.roll(Q[:, :-1], 1, 1); du = np.concatenate([du, du[:, :1]], 1)
    n = np.cross(du, np.gradient(Q, axis=0)); n *= np.sign((n[5:-5] * (Q[5:-5] - Q[5:-5].mean(1, keepdims=True))).sum()); n[0] = [0, 0, 1]; n[-1] = [0, 0, -1]
    l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q.mean(1), axis=0), axis=1) + .002)]
    grid(Q, np.stack([np.repeat(np.linspace(0, .11, 25)[None], len(Q), 0), np.repeat(l[:, None], 25, 1)], 2), PLASTIC, 'right' if s > 0 else 'left', 0, n=n)
    # its hinge
    rod((s * .392, .030, .296), (s * .392, .078, .296), .0085, BRIGHT, 'frame')
    plate(fillet([(.225, .040, .004), (.292, .038, .004), (.292, .070, .004), (.225, .064, .004)]), *sorted((s * .3880, s * .3930)), BRIGHT, 'right' if s > 0 else 'left', .001)
# the camera's eye over the nose, and what lets it go
with laid(np.eye(3), (0, .054, 0)):
    lathe([(.408, .0170), (.424, .0170, .8), (.428, .0145, .8), (.428, .0110), (.420, .0095)], BRIGHT, 'frame', sides=28)
    lathe([(.420, .0100), (.424, .0060), (.425, 0.0)], GLASS, 'frame', sides=20)


def detail(c):
    fr = c.of('frame') & c.kind(PLASTIC)
    ls = c.of('outer', 'inner')
    c.paint(np.where(ls, smooth(-.12, .10, c.Y) * .85, 0), (46, 16, 12), .05, .15)
    c.paint(np.where(c.of('frame') & c.kind(GLASS), 1, 0), (30, 20, 70), .04, 0)
    st = c.of('left', 'right') & c.kind(PLASTIC)
    mid = np.interp(-c.Z, [-.300, -.162, .044, .216, .340, .388], [.052, .036, -.010, -.058, -.098, -.112])
    c.groove(st & c.side(), c.Y - mid, .0030, .0020)
    c.paint(np.where(st & c.side() & (np.abs(c.Y - mid) < .0022), 1, 0), (196, 196, 200), .2, 1)


finish('sunglasses', {'frame': (1, 0), 'outer': (3, 0), 'inner': (4, 0), 'right': (2, 1), 'left': (5, 1)}, detail, 1024,
       look={PLASTIC: ((196, 212, 220), .03, .16, 0.0, (220, 230, 234), .14, .2), GLASS: ((150, 62, 40), .03, .05, 0.1, None, 0, 0)})
