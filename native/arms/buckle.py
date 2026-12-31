#!/usr/bin/env python3
"""buckle.py -- M-P8-40: makes buckle.gun, the belt's buckle that shoots a hook.  See forge.py.
In a frame of its own: it lies flat, y out of its face, z to where it shoots."""
from forge import *

C, SY = -.118, -.0075


def build():
    ring = circle(0, C, .303, 96)
    hole = fillet([(-.172, C - .170, .034), (.172, C - .170, .034), (.172, C + .164, .034), (-.172, C + .164, .034)])
    plate(ring, -.038, .052, PAINT, 'main', (.022, .026), holes=(hole,), to=ABOVE, k=5)
    # lips of steel about the enamel
    for r, y in ((.2790, .0530), (.2790, -.0390)):
        a = np.linspace(0, 2 * np.pi, 97)[:-1]
        tube(np.stack([r * np.cos(a), y + 0 * a, C + r * np.sin(a)], 1), .0060, BRIGHT, 'main', True, 12, .5)
    for y in (.0530, -.0390):
        h = fillet([(-.186, C - .184, .046), (.186, C - .184, .046), (.186, C + .178, .046), (-.186, C + .178, .046)])
        tube(np.stack([h[:, 0], y + 0 * h[:, 0], h[:, 1]], 1), .0055, BRIGHT, 'main', True, 12, .6)
    # the bar the belt goes round
    lathe([(-.186, .0175), (-.160, .0175, .5), (-.154, .0150), (.154, .0150), (.160, .0175, .5), (.186, .0175)], BRIGHT, 'main', (.006, C - .006), 'x', 22)
    # what holds the hook: a block with a mouth
    plate(fillet([(-.092, .036, .010), (.092, .036, .010), (.092, .112, .010), (-.092, .112, .010)]), -.034, .036, BLUED, 'main', .006, to=ABOVE, k=3)
    lathe([(.176, .024), (.176, .036, .5), (.180, .040, 1), (.192, .040, 1), (.196, .035, .6), (.196, .023)], BRIGHT, 'main', (0, SY), sides=32)
    plate(fillet([(-.036, .050, .008), (.036, .050, .008), (.036, .104, .008), (-.036, .104, .008)]), -.040, .046, ALLOY, 'latch', .006, to=ABOVE, k=3)
    # the button that lets it go
    d = np.array([-.914, 0, -.406]); s = np.cross((0, 1, 0), d)
    with laid(np.stack([s, (0, 1, 0), d], 1), (0, .010, C)):
        lathe([(.290, .030), (.304, .030, .8), (.308, .026, .6), (.308, .021)], BRIGHT, 'button', sides=30)
        lathe([(.306, .020), (.322, .020, .8), (.327, .016, .8), (.328, 0.0)], RUBBER, 'button', sides=28)
    # the hook: a shaft, a point, four barbs that fold
    lathe([(.106, 0.0), (.106, .0190, .5), (.112, .0215, .8), (.122, .0215, .8), (.126, .0150), (.268, .0130), (.272, .0195, .8), (.286, .0215, .8), (.352, .0215, .6), (.360, .0195, .6), (.374, .0135), (.428, .0012, .8), (.429, 0.0)], BRIGHT, 'hook', (0, SY), sides=28)
    for n, a in (('down', -np.pi / 2), ('right', 0), ('up', np.pi / 2), ('left', np.pi)):
        x, y = np.cos(a), np.sin(a)
        with laid(np.array([(0, x, 0), (0, y, 0), (0, 0, 1)]) + np.outer((y, -x, 0), (1, 0, 0)), (0, SY, 0)):
            u = np.linspace(0, 1, 14)           # bent back, and thinner to its end
            m = np.stack([.345 - .060 * u ** 1.6, .012 + .120 * u], 1); t = np.gradient(m, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True)
            o = np.stack([t[:, 1], -t[:, 0]], 1) * (.0100 * (1 - u) ** .7 + .0012)[:, None]
            q = np.r_[m + o, (m - o)[::-1]]
            plate(q if Polygon(q).exterior.is_ccw else q[::-1], -.0062, .0062, BRIGHT, n, .0010)
            pin(.340, .0225, .0050, .0060, BRIGHT, n, .002, sides=12)


build()


def detail(c):
    m = c.of('main')
    en = m & c.kind(PAINT)
    top = en & (np.abs(c.N[..., 1]) > .6)    # (either face may be the one she sees)
    r, a = np.hypot(c.X, c.Z - C), np.arctan2(c.Z - C, c.X)
    c.put(top, -.0016 * smooth(.02, .3, np.abs(((a / (2 * np.pi) * 48) % 1) - .5) * 2))      # rays under the enamel
    c.paint(np.where(top, .55 * smooth(.55, .95, np.abs(((a / (2 * np.pi) * 24) % 1) - .5) * 2), 0), (250, 142, 44), .16, 0)
    la = c.of('latch')
    c.ribs(la & (np.abs(c.N[..., 1]) > .6), c.Z, .0085, .0024)
    c.knurl(c.of('hook') & (c.Z > .284) & (c.Z < .354), c.X, c.Y - SY, c.Z, .0110, 12, .0016)
    c.paint(np.where(c.of('button') & c.kind(RUBBER), 1, 0), (186, 28, 24), .40, 0)


finish('buckle', {'main': (1, 0), 'latch': (2, 0), 'hook': (3, 0), 'down': (4, 0), 'right': (5, 0), 'up': (6, 0), 'left': (7, 0), 'button': (8, 0)}, detail, 1024,
       look={PAINT: ((222, 92, 26), .05, .18, 0.0, (244, 150, 80), .14, .35), BRIGHT: ((196, 196, 198), .08, .16, 1.0, (220, 220, 222), .14, .6), RUBBER: ((120, 30, 26), .1, .5, 0.0, (150, 60, 50), .4, .4)})
