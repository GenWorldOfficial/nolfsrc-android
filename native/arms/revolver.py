#!/usr/bin/env python3
"""revolver.py -- M-P8-30: makes revolver.gun, a short five-shooter, for the .38.  See forge.py."""
from forge import *

MID, BORE = 0.009, 0.443
AXLE = 0.3695                               # the cylinder's
HOLES = [(34, -0.067, 0.394), (35, -0.038, 0.3055), (36, 0.056, 0.3055), (37, 0.085, 0.394), (38, 0.009, 0.449)]
side = lambda a, b, h: SIDE(a, b, h + MID)


def build():
    # the frame round its window
    line = fillet([(0.120, 0.506, .03), (0.200, 0.518, .01), (0.560, 0.518, .008), (0.568, 0.500, .008), (0.568, 0.400, .03), (0.545, 0.330, .06), (0.540, 0.235, .05), (0.486, 0.172, .03),
                   (0.060, 0.172, .02), (0.010, 0.120, .06), (-0.085, -0.090, .02), (-0.170, -0.085, .03), (-0.160, 0.060, .12), (-0.075, 0.255, .08), (-0.030, 0.318, .03), (0.045, 0.330, .03), (0.082, 0.420, .06)])
    gap = fillet([(0.2050, 0.238, .010), (0.4790, 0.238, .010), (0.4790, 0.5015, .010), (0.2050, 0.5015, .010)])
    plate(line, -0.0470, 0.0470, BLUED, 'frame', 0.0105, holes=(gap,), to=side, k=3)
    # the shield behind the cylinder is as round as that
    a = np.linspace(-.35, np.pi + .35, 26)
    line = np.r_[np.stack([MID + .128 * np.cos(a), AXLE + .128 * np.sin(a)], 1), [[MID - .10, .235], [MID + .10, .235]]]
    plate(line, 0.158, 0.2055, BLUED, 'frame', (0.020, 0.002), to=FRONT, k=4)
    # the barrel with the rod's shroud under it, its rib and its sight
    barrel(0.470, 0.768, [(0.470, 0.0500), (0.768, 0.0480)], 0.0240, BORE, BLUED, 'frame', MID, 32)
    plate(fillet([(0.566, 0.400, .01), (0.566, 0.352, .012), (0.690, 0.342, .02), (0.758, 0.362, .02), (0.766, 0.400, .008)]), -0.0225, 0.0225, BLUED, 'frame', 0.009, to=side, k=3)
    plate(fillet([(0.560, 0.480, .003), (0.560, 0.514, .003), (0.640, 0.510, .02), (0.742, 0.545, .006), (0.758, 0.545, .004), (0.766, 0.480, .003)]), -0.0095, 0.0095, BLUED, 'frame', 0.0030, to=side)
    # the guard, the trigger, the hammer
    ribbon([(0.476, 0.190, 0), (0.466, 0.090, .07), (0.405, 0.026, .08), (0.235, 0.004, .09), (0.150, 0.070, .08), (0.110, 0.180, 0)], 0.0068, 0.0215, BLUED, 'frame')
    CAPS.clear()
    y = np.linspace(0.215, 0.060, 12); v = (0.215 - y) / 0.155
    front = 0.312 - 0.045 * np.sin(v * np.pi * .8) + 0.020 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .034 + .016 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0150, 0.0150, STEEL, 'trigger', 0.005, to=side, k=3)
    plate(fillet([(0.150, 0.330, .01), (0.152, 0.478, .012), (0.126, 0.482, .012), (0.095, 0.452, .03), (0.040, 0.468, .03), (-0.020, 0.492, .010), (-0.034, 0.478, .010), (0.010, 0.432, .04), (0.055, 0.385, .04), (0.060, 0.330, .01)]),
          -0.0125, 0.0125, STEEL, 'hammer', 0.004, to=side)
    # the handle: walnut, a little fuller below
    limb([(-0.012, 0.268, .050, .062), (-0.060, 0.190, .060, .088), (-0.092, 0.110, .063, .098), (-0.118, 0.020, .066, .100), (-0.140, -0.070, .068, .098), (-0.150, -0.128, .064, .090)], WOOD, 'frame', 2.7, 40, at=MID, tilt=[-62, -66, -72, -76, -80, -84], ends=(1, 1))
    both(lambda sg: pin(-0.118, -0.012, 0.0125, 0.0640, BRIGHT, 'frame', 0.0035, MID, both_=sg))
    # the catch on the left, the plate on the right with its screws
    flat(fillet([(0.040, 0.300, .012), (0.040, 0.332, .012), (0.118, 0.342, .014), (0.136, 0.322, .012), (0.118, 0.300, .012)]), -1, 0.044, 0.0600, BLUED, 'frame', 0.006, at=MID)
    for z, y_ in ((-0.030, 0.255), (0.145, 0.205), (0.420, 0.198)):
        pin(z, y_, 0.0105, 0.0462, BRIGHT, 'frame', 0.0032, MID, both_=1)
    # the crane, the cylinder with its flutes, the star and its rod
    plate(fillet([(0.482, 0.180, .01), (0.538, 0.180, .02), (0.540, 0.300, .05), (0.535, 0.388, .01), (0.482, 0.388, .008)]), -0.0350, 0.0200, BLUED, 'crane', 0.007, to=side)
    lathe([(0.470, 0.030), (0.500, 0.030)], BLUED, 'crane', (MID, AXLE), sides=20)
    turn = np.linspace(0, 2 * np.pi, 121)[:-1]
    mid = [np.arctan2(y_ - AXLE, x - MID) for _, x, y_ in HOLES]
    r = np.full(len(turn), .1310)
    for m in mid:                           # (a flute between each two)
        d = (turn - m - np.pi / 5 + np.pi) % (2 * np.pi) - np.pi
        r -= .0215 * np.clip(1 - (d / .235) ** 2, 0, 1) ** .7
    ring = np.stack([MID + np.cos(turn), AXLE + np.sin(turn)], 1) - [MID, AXLE]
    holes = [circle(x, y_, .0345, 20) for _, x, y_ in HOLES]
    plate([MID, AXLE] + ring * .1310, 0.2130, 0.3120, BLUED, 'cylinder', (0.004, 0.001), holes=holes, to=FRONT, ends=(1, 0))
    plate([MID, AXLE] + ring * r[:, None], 0.3120, 0.4700, BLUED, 'cylinder', (0.001, 0.009), holes=holes, to=FRONT, k=3, ends=(0, 1))
    plate([MID, AXLE] + ring * .1310, 0.3110, 0.3125, BLUED, 'cylinder', 0.0004, to=FRONT, ends=(0, 1), scale=.6, holes=holes, side=False)
    a = np.linspace(0, 2 * np.pi, 101)[:-1]
    star = .040 + .022 * np.clip(np.cos(5 * (a - mid[4] - np.pi / 5)), -.2, 1)
    plate(np.stack([MID + star * np.cos(a), AXLE + star * np.sin(a)], 1), 0.2095, 0.2140, BRIGHT, 'star', 0.001, to=FRONT)
    lathe([(0.214, 0.0110), (0.700, 0.0110), (0.704, 0.0150, 1), (0.712, 0.0185, .5), (0.750, 0.0185, .5), (0.756, 0.0150, 1), (0.757, 0.0)], BRIGHT, 'rod', (MID, AXLE), sides=20)
    for n, x, y_ in HOLES:
        lathe([(0.2075, 0.0), (0.2075, 0.0120), (0.2085, 0.0130), (0.2085, 0.0340), (0.2100, 0.0380, .7), (0.2150, 0.0380, .5), (0.2160, 0.0325), (0.3500, 0.0325)], BRASS, 'case%d' % n, (x, y_), sides=20, scale=.8)
        lathe([(0.3500, 0.0325), (0.3520, 0.0290), (0.3830, 0.0290), (0.4200, 0.0200), (0.4330, 0.0)], ALLOY, 'case%d' % n, (x, y_), sides=20, scale=.6)


build()


def detail(c):
    d = np.stack([c.Z + .118, c.Y - .010], -1)
    up = np.array([.235, .972]); a, b = d @ up, d @ np.array([up[1], -up[0]])
    wood = c.kind(WOOD)
    flank = smooth(.45, .75, np.abs(c.N[..., 0]))
    field = smooth(0, .004, c.inbox(b, a, -.066, .070, -.108, .155, .035)) * smooth(.024, .028, np.hypot(c.Z + .118, c.Y + .012))
    c.checks(np.where(wood, flank * field, 0), b, a, .0138, .0032, .72)
    c.groove(wood, c.X - MID, .0012, .0010)
    c.slot(-.118, -.012, .0125, .0635, .4, at=MID)
    for z, y_ in ((-.030, .255), (.145, .205), (.420, .198)):
        c.slot(z, y_, .0105, .046, z * 9, at=MID, sg=1)
    fr = c.of('frame') & c.kind(BLUED)
    # the side plate's line, on the right
    for p, q in (((-.05, .30), (.03, .315)), ((.03, .315), (.09, .40)), ((.09, .40), (.185, .40)), ((.185, .40), (.19, .182))):
        c.line(fr & c.side(1), c.Z, c.Y, p, q, .0013, .0014)
    c.ribs(c.of('frame') & (c.X < MID - .055) & (c.Y > .29) & (c.Y < .345) & (c.Z < .14), c.Z + c.Y * .4, .0075, .0018)
    c.ribs(c.of('hammer') & (c.N[..., 1] > .2) & (c.Z < .05), c.Z, .0085, .0020)
    c.ribs(c.of('trigger') & (c.N[..., 2] > .4), c.X, .0064, .0010)
    c.knurl(c.of('rod') & (c.Z > .705), c.X - MID, c.Y - AXLE, c.Z, .0085, 16, .0018)
    c.ribs(fr & (c.N[..., 1] > .1) & (c.Y > .518) & (c.Z > .62) & (c.Z < .745), c.Z, .0085, .0016)
    c.groove(fr & (c.N[..., 1] > .7) & (c.Y > .51) & (c.Z < .56), c.X - MID, .0085, .0075, .002)
    c.write('.38 SPECIAL', .545, .4300, .0170, 1, fr & (c.Z > .47))
    c.write('J 40167', .300, .2020, .0150, 1, fr)
    c.write('.38', .640, .3700, .0140, -1, fr & (c.Z > .56))
    for n, x, y_ in HOLES:                  # the primers
        r = np.hypot(c.X - x, c.Y - y_)
        c.groove(c.of('case%d' % n) & (c.N[..., 2] < -.8), r - .0125, .0016, .0016)
    # a wear line round the cylinder, from its stop
    cy = c.of('cylinder') & (np.abs(c.N[..., 2]) < .3)
    c.paint(np.where(cy & (np.abs(c.Z - .238) < .0045), .55 + c.fine, 0).clip(0, .8), (150, 150, 152), .3, 1.0)


J = {'frame': (23, 5), 'trigger': (24, 5), 'hammer': (27, 5), 'crane': (31, 5), 'rod': (32, 5), 'star': (33, 5), 'cylinder': (39, 5)}
J.update({'case%d' % n: (n, 5) for n, _, _ in HOLES})
finish('revolver', J, detail, 2048, loose=('star', 'rod', 'crane') + tuple('case%d' % n for n, _, _ in HOLES), wood=dict(along=(0, 1, .25), ring=24))
