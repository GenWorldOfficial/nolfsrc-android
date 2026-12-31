"""lipstick.py -- M-P8-41: the three lipsticks that burst, for lipstick_impact.py, _near.py and _timed.py.  See forge.py.
In a frame of their own: y up."""
from forge import *


def build():
    with laid(UPRIGHT):
        # the tube, and the ring it turns in
        lathe([(.020, .030), (.020, .0485, .5), (.026, .0500), (.196, .0500), (.200, .0520, .8), (.206, .0520, .8), (.210, .0500), (.236, .0500, .6), (.242, .0465, 1), (.242, .0390, .8), (.228, .0380)], BRIGHT, 'middle', sides=56)
        lathe([(-.028, .040), (-.028, .0550, .6), (-.024, .0580, 1), (.018, .0580, 1), (.024, .0550, .6), (.024, .045)], BRASS, 'bottom', sides=56)
        # the upper half of what it stands in
        lathe([(-.112, .076), (-.112, .0955, .6), (-.107, .0985, 1), (-.100, .0985, 1), (-.090, .0945), (-.066, .0830), (-.042, .0660), (-.030, .0580, .8), (-.024, .050)], STEEL, 'upper', sides=64)
        # the lower one
        lathe([(-.272, 0.0), (-.272, .012), (-.270, .030), (-.260, .054), (-.243, .074), (-.222, .0885), (-.198, .0965), (-.176, .0985), (-.168, .0985, 1), (-.164, .0955, .8), (-.164, .072)], STEEL, 'lower', sides=64)
        # what is in it, and seen through the windows
        lathe([(-.168, .0740), (-.108, .0740)], GLASS, 'core', sides=48, scale=1.4)
    for i in range(6):
        a = i * np.pi / 3 + np.linspace(-.17, .17, 8)
        q = np.r_[np.stack([.0980 * np.cos(a), .0980 * np.sin(a)], 1), np.stack([.074 * np.cos(a), .074 * np.sin(a)], 1)[::-1]]
        plate(q if Polygon(q).exterior.is_ccw else q[::-1], -.168, -.110, STEEL, 'lower', .002, to=ABOVE)
    # the stick, cut askew
    a = np.linspace(0, 2 * np.pi, 49)
    r_, rows = .0375, []
    top = lambda r: .322 + .030 * r / r_ * np.cos(a)
    for y in np.linspace(.226, .275, 4):
        rows.append((r_, 0 * a + y))
    for f in (.35, .7, 1):
        rows.append((r_, .275 + (top(r_) - .008 - .275) * f))
    for f, d in ((.985, .0045), (.94, .0018), (.86, .0004), (.6, 0), (.3, 0), (0, 0)):
        rows.append((r_ * f, top(r_ * f) - d))
    Q = np.array([np.stack([r * np.cos(a), y, r * np.sin(a)], 1) for r, y in rows])
    du = np.roll(Q[:, :-1], -1, 1) - np.roll(Q[:, :-1], 1, 1); du = np.concatenate([du, du[:, :1]], 1)
    n = np.cross(du, np.gradient(Q, axis=0)); n *= np.sign((n[:4] * (Q[:4] * [1, 0, 1])).sum()); n[-1] = [-.62, .78, 0]
    l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=2).max(1))]
    grid(Q, np.stack([np.repeat(a[None] * r_, len(Q), 0), np.repeat(l[:, None], len(a), 1)], 2), PLASTIC, 'tip', 0, 1.2, n=n)


def made(name, tip, sign):
    """tip: its colour; sign: what is written on it"""
    build()

    def detail(c):
        an = np.arctan2(c.Z, c.X)
        bo = c.of('bottom')
        c.put(bo & (np.abs(c.N[..., 1]) < .5), -.0022 * (np.abs((an * 40 / (2 * np.pi)) % 1 - .5) < .2))
        mi = c.of('middle')
        for y in (.040, .047, .180):
            c.groove(mi, c.Y - y, .0016, .0016)
        c.write(sign, -.0046 * len(sign), .100, .0095, 1, mi & (c.X > .02), .0012, (52, 52, 56), .5, .3)
        for y in (-.200, -.206):
            c.groove(c.of('lower'), c.Y - y, .0014, .0014)
        # in the windows: a lamp, two wheels with figures, a lamp, two more
        co = c.of('core')
        k = np.floor((an / (np.pi / 3)) % 6 + 1e-6)
        q = ((an / (np.pi / 3)) % 1 - .5) * .0775
        y = c.Y + .138
        c.paint(np.where(co, 1, 0), (24, 25, 28), .30, .2)
        lamp = co & (k % 3 == 0) & (np.hypot(q, y) < .0165)
        c.paint(np.where(lamp, 1, 0), tip, .12, 0)
        c.paint(np.where(co & (k % 3 == 0) & (np.abs(np.hypot(q, y) - .0185) < .0018), 1, 0), (190, 190, 192), .2, 1)
        wheel = co & (k % 3 != 0) & (np.abs(np.abs(q) - .0115) < .0085) & (np.abs(y) < .021)
        c.paint(np.where(wheel, 1, 0), (214, 208, 190), .45, 0)
        c.paint(np.where(wheel & ((np.abs(np.abs(q) - .0115) < .0016) & (np.abs(y) < .010) | ((np.abs(y - .010) < .0014) | (np.abs(y + .010) < .0014)) & (np.abs(np.abs(q) - .0115) < .0045)), 1, 0), (22, 22, 24), .5, 0)

    finish(name, {'tip': (45, 2), 'middle': (46, 0), 'bottom': (47, 0), 'core': (48, 1), 'upper': (49, 1), 'lower': (50, 1)}, detail, 1024,
           look={STEEL: ((112, 124, 144), .08, .26, 1.0, (184, 190, 200), .20, .8), BRIGHT: ((198, 198, 200), .06, .16, 1.0, (222, 222, 222), .14, .5), BRASS: ((206, 172, 104), .08, .22, 1.0, (228, 202, 142), .18, .5), PLASTIC: (tip, .03, .30, 0.0, None, 0, 0)})
