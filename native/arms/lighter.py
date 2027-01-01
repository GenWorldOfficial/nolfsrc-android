#!/usr/bin/env python3
"""lighter.py -- M-P8-41: makes lighter.gun, the lighter that welds.  See forge.py.
In a frame of its own: -x is its top, z its width."""
from forge import *

LIE = np.array(((0, -1, 0), (0, 0, -1), (1, 0, 0)), float)       # as it is drawn here (upright: x wide, y up) to how it lies
HINGE = np.array([-.1040, .1200, 0])


def oval(x0, x1, z, r):
    return fillet([(x0, -z, r), (x1, -z, r), (x1, z, r), (x0, z, r)], 12)


with laid(LIE):
    # the case, open above, and the strip at its side that is pushed
    plate(oval(-.0700, .1060, .0460, .036), -.1830, .0830, BRASS, 'case', (.026, .003), to=ABOVE, k=5)
    plate(oval(-.0990, -.0620, .0400, .016), -.1800, .0810, BRASS, 'slide', (.018, .004), to=ABOVE, k=4)
    plate(fillet([(-.028, -.020, .006), (.028, -.020, .006), (.028, .055, .006), (-.028, .055, .006)]), -.1020, -.0960, BLUED, 'slide', .003, to=lambda a, b, h: np.stack([h, b, a], -1))
    # its works: the collar, the chimney with its holes, the wheel, the flint's lever
    plate(oval(-.1040, .1060, .0480, .038), .0800, .1190, BRASS, 'works', (.002, .005), to=ABOVE, k=3)
    ring = oval(-.0560, .0240, .0300, .022)
    plate(ring, .1160, .1640, BRIGHT, 'works', (.001, .003), holes=(oval(-.0490, .0170, .0230, .016),), to=ABOVE)
    with laid(UPRIGHT, (-.016, 0, 0)):
        lathe([(.110, 0.0), (.110, .012), (.150, .012, .5), (.154, .008, .6), (.154, 0.0)], CORD, 'works', sides=16)
    for s in (1, -1):
        plate(fillet([(.030, .114, .004), (.088, .114, .004), (.084, .150, .012), (.066, .160, .012), (.044, .150, .012)]), s * .0190 - .0025, s * .0190 + .0025, BRIGHT, 'works', .001, to=FRONT)
    with laid(np.array(((0, 0, 1), (0, 1, 0), (-1, 0, 0)), float), (.062, .146, 0)):
        lathe([(-.0130, 0.0), (-.0130, .0230, .8), (.0130, .0230, .8), (.0130, 0.0)], STEEL, 'works', sides=40)
        lathe([(-.0230, 0.0), (-.0230, .0060, .8), (.0230, .0060, .8), (.0230, 0.0)], BRIGHT, 'works', sides=14)
    # M-P8-42: the torch. It is folded into the case; to weld it is turned out of it as a pistol is
    # shaped, its barrel before it: a tube with fins, the block under it, a lever, a pipe for the gas
    with laid(UPRIGHT, (-.036, 0, 0)):
        L = [(-.128, .0235), (-.128, .0285, .8), (-.112, .0300, .6), (-.108, .0265)]
        for i in range(6):
            y = -.104 + i * .0130
            L += [(y, .0255), (y + .0012, .0320, .9), (y + .0072, .0320, .9), (y + .0084, .0255)]
        L += [(-.020, .0300, .5), (.070, .0300), (.078, .0260, .8), (.078, 0.0)]
        lathe(L, BRIGHT, 'works', sides=32)
        lathe([(-.100, .0236), (-.128, .0236)], INSIDE, 'works', sides=24, scale=.3)
    plate(fillet([(-.030, -.030, .006), (.040, -.040, .010), (.056, -.026, .010), (.088, .010, .012), (.088, .074, .008), (-.030, .074, .006)]), -.0300, .0300, STEEL, 'works', .007, to=FRONT, k=3)
    plate(fillet([(-.012, -.026, .004), (.034, -.032, .006), (.074, .012, .008), (.074, .062, .006), (-.012, .062, .006)]), -.0335, .0335, BRASS, 'works', .003, to=FRONT)
    plate(fillet([(.030, -.036, .003), (.044, -.036, .003), (.062, -.082, .004), (.058, -.092, .004), (.048, -.088, .004)]), -.0110, .0110, BLUED, 'works', .003, to=FRONT)
    plate(fillet([(.070, .020, .004), (.1035, .024, .004), (.1035, .070, .004), (.070, .072, .004)]), -.0200, .0200, BLUED, 'works', .003, to=FRONT)
    for s in (1, -1):
        rod((.016, .022, s * .0330), (.016, .022, s * .0375), .0110, BRIGHT, 'works')
    q = np.linspace(0, 1, 14)[:, None]
    p0, p1, p2, p3 = (np.array(v) for v in ((.008, -.030, 0), (.008, -.085, 0), (.008, -.118, 0), (-.010, -.120, 0)))
    tube((1 - q) ** 3 * p0 + 3 * q * (1 - q) ** 2 * p1 + 3 * q * q * (1 - q) * p2 + q ** 3 * p3, .0052, BRASS, 'works', sides=12)
    # what comes out of it to weld
    with laid(UPRIGHT, (-.038, 0, 0)):
        lathe([(-.160, 0.0), (-.160, .0140, .8), (-.157, .0165, .8), (-.140, .0190), (-.136, .0222, .8), (-.128, .0222, .8), (-.125, .0200), (-.062, .0200), (-.060, .0180), (-.060, 0.0)], BLUED, 'barrel', sides=28)
    # the lid, thrown open
    turned = np.array(((0, -1, 0), (1, 0, 0), (0, 0, 1)), float)
    with laid(turned, HINGE - turned @ HINGE):
        plate(oval(-.1040, .1060, .0480, .038), .1210, .2140, BRASS, 'lid', (.003, .026), to=ABOVE, k=5)
        plate(oval(-.0940, .0960, .0390, .030), .1195, .1230, INSIDE, 'lid', .001, to=ABOVE, scale=.6)
    rod((-.1060, .1200, -.030), (-.1060, .1200, .030), .0060, BRASS, 'works')
shut = np.eye(4); R = LIE @ turned.T @ LIE.T; h = LIE @ HINGE; shut[:3, :3] = R; shut[:3, 3] = h - R @ h


def detail(c):
    # upright again; the lid as if it were shut
    x, y, z = c.Z, -c.X, -c.Y
    lid = c.of('lid')
    x, y = np.where(lid, HINGE[0] + (y - HINGE[1]), x), np.where(lid, HINGE[1] - (x - HINGE[0]), y)
    br = c.kind(BRASS) & c.of('case', 'lid')
    face = br & (np.abs(c.N[..., 1]) > .35)
    badge = c.inbox(x, y, -.030, .066, -.110, -.014, .014)
    c.ribs(br & (badge < 0) & (y < .205) & (y > -.172), x, .0100, .0026, .30, .80)
    ba = face & (badge > 0) & c.of('case')
    c.put(ba, .0010 * smooth(.003, .006, badge))
    c.groove(ba, badge - .010, .0018, .0018)
    # a letter A in it, for Archer
    a, b = (x - .018) * np.where(z > 0, 1, -1), y + .062
    A = np.minimum(np.abs(np.abs(a) - (.028 - b) * .42), 1)
    A = ((A < .0042) & (np.abs(b) < .028)) | ((np.abs(b + .006) < .0032) & (np.abs(a) < (.028 - b) * .42))
    c.put(ba & A, -.0020)
    c.paint(np.where(ba & A, .8, 0), (60, 42, 20), .5, .3)
    c.ribs(c.of('slide') & c.kind(BLUED), y, .0085, .0024)
    c.groove(c.of('works') & c.kind(BRASS) & (y > .09), y - .100, .0016, .0016)
    ch = c.of('works') & c.kind(BRIGHT) & (y > .112) & (np.abs(c.N[..., 1]) > .7) & (x < .024) & (x > -.056)
    hole = np.hypot(((x + .016) / .0165 + .5) % 1 - .5, ((y - .140) / .0165 + .5) % 1 - .5) < .27
    c.put(ch & hole, -.004); c.paint(np.where(ch & hole & (np.abs(x + .016) < .028), 1, 0), (10, 10, 10), .9, 0)
    wh = c.of('works') & c.kind(STEEL) & (y > .112)
    # the torch: slots to cool it, a screw on either side
    to = c.of('works') & c.kind(BRASS) & (y < .07) & (np.abs(z) > .0320)
    for i in range(4):
        d = c.inbox(x - .5 * y, y, .030 + i * .0115 - .0028, .030 + i * .0115 + .0028, .018, .052, .0027)
        c.put(to, -.0030 * smooth(0, .002, d)); c.paint(np.where(to, smooth(.0005, .002, d), 0), (12, 12, 13), .9, 0)
    c.put(c.of('works') & c.kind(BRIGHT) & (np.abs(z) > .0365) & (np.abs(y - .022) < .0020), -.0030)
    c.put(wh & (np.abs(c.N[..., 1]) < .5), -.0028 * (np.abs((np.arctan2(y - .146, x - .062) * 26 / (2 * np.pi)) % 1 - .5) < .22))


finish('lighter', {'case': (1, 1), 'slide': (2, 1), 'works': (3, 1), 'barrel': (4, 1), 'lid': (5, 1)}, detail, 1024, loose=('slide', 'works', 'barrel'), world={'lid': shut},
       look={BRASS: ((214, 170, 88), .08, .20, 1.0, (236, 204, 132), .15, .5), CORD: ((206, 198, 178), .1, .8, 0.0, None, 0, 0)})
