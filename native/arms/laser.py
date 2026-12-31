#!/usr/bin/env python3
"""laser.py -- M-P8-40: makes laser.gun, the laser pistol (on earth and in space).  See forge.py."""
from forge import *

BORE = 0.505

def handle(part, half):
    """the slab she holds: a frame of steel, a shell of plastic on each side"""
    line = fillet([(-0.015, 0.300, .01), (-0.014, 0.200, .10), (-0.146, -0.108, .02), (-0.132, -0.150, .02), (0.054, -0.228, .014), (0.066, -0.206, .014), (0.048, -0.135, .10), (0.150, 0.120, .05), (0.152, 0.300, .01)])
    plate(line, -.040, .040, STEEL, part, .009, k=3)
    shell = fillet([(0.004, 0.250, .02), (0.004, 0.196, .10), (-0.124, -0.104, .014), (-0.112, -0.134, .014), (0.036, -0.196, .012), (0.028, -0.130, .10), (0.132, 0.126, .05), (0.134, 0.250, .02)])
    both(lambda sg: flat(shell, sg, .030, half, PLASTIC, part, (.001, .020) if sg > 0 else (.020, .001), k=4, ends=(sg < 0, sg > 0)))
    both(lambda sg: pin(-0.044, -0.110, .0120, half - .0015, BRIGHT, part, .0035, both_=sg))
    both(lambda sg: pin(0.070, 0.216, .0120, half - .0015, BRIGHT, part, .0035, both_=sg))
    ribbon([(0.140, 0.136, 0), (0.250, 0.112, .03), (0.316, 0.126, .05), (0.352, 0.300, 0)], .0065, .0220, STEEL, part)
    y = np.linspace(0.292, 0.150, 12); v = (0.292 - y) / 0.142
    front = 0.262 - .026 * np.sin(v * np.pi * .9) + .018 * v ** 2
    q = np.r_[np.stack([front, y], 1), np.stack([front - .030 + .012 * v, y], 1)[::-1]]
    plate(q if Polygon(q).exterior.is_ccw else q[::-1], -.0130, .0130, BRIGHT, part, .0040)


def handle_skin(c, part, half):
    pl = c.of(part) & c.kind(PLASTIC)
    a, b = c.Y, c.Z - .34 * c.Y
    c.ribs(pl & c.side() & (a < .185) & (a > -.085), a - .35 * b, .0225, .0042, .30, .70)
    for z, y in ((-.044, -.110), (.070, .216)):
        c.slot(z, y, .012, half, .8)


def octagon(x, y0, y1, cx, cy):             # from the front: (x, y), its corners cut
    return fillet([(-x + cx, y0, .006), (x - cx, y0, .006), (x, y0 + cy, .006), (x, y1 - cy, .006), (x - cx, y1, .006), (-x + cx, y1, .006), (-x, y1 - cy, .006), (-x, y0 + cy, .006)])


def build():
    # the trough it is all in, and what goes down from it
    plate(fillet([(-0.070, 0.276, .02), (0.425, 0.276, .05), (0.640, 0.356, .03), (0.640, 0.388, .004), (-0.110, 0.388, .004), (-0.100, 0.316, .03)]), -.128, .128, PAINT, 'body', .024, k=3)
    both(lambda sg: flat(fillet([(0.110, 0.380, .004), (0.625, 0.380, .004), (0.625, 0.470, .012), (0.560, 0.470, .02), (0.520, 0.446, .03), (0.250, 0.446, .03), (0.210, 0.480, .02), (0.110, 0.480, .004)]), sg, .118, .140, PAINT, 'body', .005))
    # the block behind
    for z0, z1, x, y0, y1, bev in ((-0.120, 0.130, .160, .368, .578, (.030, .010)), (0.128, 0.172, .148, .378, .600, (.004, .004)), (0.170, 0.206, .160, .368, .610, .010)):
        plate(octagon(x, y0, y1, .052, .056), z0, z1, PAINT, 'body', bev, to=FRONT, k=3)
    plate(octagon(.118, .394, .552, .040, .042), -.226, -.112, PAINT, 'body', (.026, .002), to=FRONT, k=3)
    plate(octagon(.084, .424, .526, .028, .030), -.252, -.220, BLUED, 'body', (.008, .002), to=FRONT, k=2)
    # and the wall before
    plate(octagon(.160, .366, .624, .050, .060), .606, .672, PAINT, 'body', .012, to=FRONT, k=3)
    plate(octagon(.128, .384, .616, .046, .050), .586, .610, BLUED, 'body', .004, to=FRONT)
    # rods from the one to the other, over the window
    for x, y in ((.078, .590), (-.078, .590), (.124, .520), (-.124, .520)):
        lathe([(.196, .0085), (.600, .0085)], BRIGHT, 'body', (x, y), sides=14)
        for z in (.206, .574):
            lathe([(z, .0085), (z, .0150, .8), (z + .012, .0150, .8), (z + .012, .0085)], STEEL, 'body', (x, y), sides=6)
    # the wheel that turns in it, and what shines in its middle
    for z0, z1 in ((.232, .276), (.500, .544)):
        lathe([(z0, .024), (z0, .066), (z0 + .012, .100, .8), (z0 + .016, .106, 1), (z1 - .016, .106, 1), (z1 - .012, .100, .8), (z1, .066), (z1, .024)], BRASS, 'fan', (0, BORE), sides=48)
    for z in np.linspace(.312, .464, 5):
        lathe([(z - .004, .078), (z - .004, .094, .8), (z + .004, .094, .8), (z + .004, .078), (z - .004, .078)], BRASS, 'fan', (0, BORE), sides=40)
    for i in range(8):
        a = i * np.pi / 4 + .2
        d = np.array([np.cos(a), np.sin(a)])
        with laid(((d[0], -d[1], 0), (d[1], d[0], 0), (0, 0, 1)), (0, BORE, 0)):
            plate(fillet([(.076, .270, .002), (.104, .270, .002), (.104, .506, .002), (.076, .506, .002)]), -.0045, .0045, STEEL, 'fan', .0015, to=ABOVE)
    lathe([(.250, 0.0), (.250, .020), (.264, .034), (.510, .034), (.524, .020), (.524, 0.0)], GLASS, 'core', (0, BORE), sides=28)
    # the sleeve with its fins
    L = [(.668, .070), (.668, .100, .6), (.690, .1035, .8)]
    for z in np.linspace(.712, .958, 9):
        L += [(z - .006, .1035, .7), (z - .005, .078), (z + .010, .078), (z + .011, .1035, .7)]
    lathe(L + [(.992, .1035, .8), (1.006, .096, .8), (1.010, .060)], STEEL, 'body', (0, BORE), sides=52)
    # the barrel, thinner and thinner, with collars, and its mouth
    lathe([(1.004, .076), (1.030, .078, .6), (1.040, .068, .6), (1.044, .060), (1.180, .054), (1.184, .062, .8), (1.206, .061, .8), (1.210, .052), (1.340, .046), (1.344, .054, .8), (1.366, .053, .8), (1.370, .044), (1.530, .037)], BRIGHT, 'body', (0, BORE), sides=40)
    lathe([(1.526, .036), (1.530, .046, .6), (1.552, .060, 1), (1.572, .062, .6), (1.600, .054), (1.690, .040, .6), (1.700, .036, 1), (1.700, .027, .8), (1.688, .025)], BRASS, 'body', (0, BORE), sides=40)
    lathe([(1.688, .0255), (1.693, .018), (1.695, 0.0)], GLASS, 'body', (0, BORE), sides=24)
    # sights
    plate(fillet([(1.556, .552, .003), (1.654, .540, .003), (1.660, .552, .004), (1.640, .628, .008), (1.624, .636, .005), (1.612, .624, .02), (1.572, .572, .01)]), -.0065, .0065, BLUED, 'body', .002)
    both(lambda sg: flat(fillet([(-.066, .572, .003), (-.018, .572, .003), (-.018, .604, .006), (-.030, .616, .006), (-.066, .606, .006)]), sg, .009, .024, BLUED, 'body', .003))
    # a lamp on it
    lathe([(.010, .0), (.010, .0220, .6), (.016, .0220, .6)], BLUED, 'light', (0, 0), sides=20) if 0 else None
    with laid(UPRIGHT, (.078, 0, .054)):
        lathe([(.566, .021), (.586, .021, .8), (.590, .017, .6)], BRIGHT, 'light', sides=22)
        lathe([(.588, .015), (.598, .014), (.605, .008), (.607, 0.0)], GLASS, 'light', sides=20)
    # its left: a wheel to set it with, the box with the cells
    lathe([(-.204, 0.0), (-.204, .034, .3), (-.200, .037, .8), (-.196, .037), (-.196, .046, .3), (-.192, .053, 1), (-.176, .053), (-.174, .058), (-.150, .058)], BLUED, 'body', (.480, -.022), 'x', 40)
    box_ = fillet([(.250, .296, .014), (.440, .292, .014), (.660, .372, .014), (.684, .400, .014), (.684, .452, .014), (.250, .452, .014)])
    flat(box_, -1, .120, .176, ALLOY, 'body', .008, k=3)
    for z, y in ((.276, .318), (.276, .430), (.660, .430), (.440, .314)):
        pin(z, y, .0095, .1755, STEEL, 'body', .003, both_=-1)
    # its right: a cover, a plug
    flat(fillet([(.236, .300, .012), (.424, .296, .012), (.566, .350, .012), (.566, .372, .012), (.236, .372, .012)]), 1, .120, .136, ALLOY, 'body', .004)
    for z, y in ((.256, .336), (.540, .360)):
        pin(z, y, .0085, .1355, STEEL, 'body', .003, both_=1)
    lathe([(.150, .040), (.166, .040, .8), (.172, .034, .8), (.172, .026), (.160, .024), (.160, 0.0)], BLUED, 'body', (.474, .030), 'x', 32)
    handle('body', .064)


build()


def detail(c):
    bo = c.of('body')
    pa, al = bo & c.kind(PAINT), bo & c.kind(ALLOY)
    handle_skin(c, 'body', .064)
    for i in range(6):                      # it breathes behind
        c.line(pa & c.side(), c.Z, c.Y, (.086 - i * .0 , 0), (.086, 0)) if 0 else None
        c.line(pa & (c.N[..., 1] > .7) & (c.Y > .57), c.X, c.Z, (-.050, .066 + i * .010), (.050, .066 + i * .010), .0028, .004)
    c.line(pa & c.side() & (c.Y < .388), c.Z, c.Y, (-.06, .372), (.63, .372), .0018, .0020)
    c.write('CAUTION', .300, .420, .0200, -1, al, .0012, (150, 28, 22), .6, 0)
    c.write('INTENSE LIGHT', .300, .388, .0125, -1, al, .0010, (40, 40, 42), .6, 0)
    c.write('CELL 6V x 4', .300, .356, .0110, -1, al, .0010, (40, 40, 42), .6, 0)
    c.write('L-67', .262, .328, .0230, 1, al, .0012, (40, 40, 42), .6, 0)
    c.write('No. 0061', .360, .330, .0130, 1, al)
    c.paint(np.where(pa & c.side() & (np.abs(c.Y - .388) < .0055) & (c.Z < .12) & (c.Z > -.10), 1, 0), (176, 44, 30), .45, 0)
    r = np.hypot(c.Y - .480, c.Z + .022)
    kn = bo & (c.X < -.176) & (r < .054)
    c.put(kn & ~c.side() & (r > .040), -.0025 * (np.abs((np.arctan2(c.Y - .480, c.Z + .022) * 28 / (2 * np.pi)) % 1 - .5) < .22))
    c.line(kn & (c.X < -.200), c.Z, c.Y, (-.022, .480), (-.022, .512), .0030, .0024)
    c.paint(np.where(kn & (c.X < -.200) & (np.abs(c.Z + .022) < .0026) & (c.Y > .482), 1, 0), (225, 220, 205), .5, 0)
    co = c.of('core')
    c.paint(np.where(co, 1, 0), (255, 46, 20), .10, 0)
    c.paint(np.where(co & (np.abs((c.Z / .022) % 1 - .5) < .16), 1, 0), (255, 168, 96), .10, 0)
    c.paint(np.where(c.of('light') & c.kind(GLASS), 1, 0), (90, 255, 110), .10, 0)
    c.paint(np.where(bo & c.kind(GLASS), 1, 0), (255, 60, 36), .08, 0)


H = {'body': (1, 1), 'fan': (2, 1), 'core': (3, 1), 'light': (4, 1)}
finish('laser', H, detail, loose=('core',),
       look={PAINT: ((104, 111, 116), .10, .42, 0.25, (170, 172, 174), .30, .8), PLASTIC: ((46, 50, 50), .14, .55, 0.0, (72, 76, 76), .45, .9), BRASS: ((176, 112, 72), .16, .30, 1.0, (212, 160, 116), .22, .8), ALLOY: ((166, 166, 160), .10, .40, 1.0, (194, 194, 190), .28, .7)})
