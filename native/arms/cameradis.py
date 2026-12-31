#!/usr/bin/env python3
"""cameradis.py -- M-P8-41: makes cameradis.gun, what puts cameras out.  See forge.py.
In a frame of its own: y up, z to the camera."""
from forge import *

box_ = lambda x0, x1, y0, y1, r=.012: fillet([(x0, y0, r), (x1, y0, r), (x1, y1, r), (x0, y1, r)])


def build():
    # the body: a trough, higher before
    plate(fillet([(-.632, -.050, .012), (-.632, .030, .02), (-.600, .086, .03), (.190, .092, .02), (.256, .060, .03), (.262, -.090, .03), (.215, -.168, .02), (.020, -.170, .03), (-.045, -.056, .03)]), -.182, .182, PAINT, 'body', .016, k=4)
    # cooling fins along its flanks
    both(lambda s: [plate(box_(z - .004, z + .004, -.036, .030, .003), *sorted((s * .176, s * .1905)), ALLOY, 'body', .0015) for z in np.linspace(-.380, -.150, 12)])
    # what it does it with: a dish and a horn in it, under the hood
    with laid(np.eye(3), (0, -.045, 0)):
        lathe([(.256, .118), (.276, .118, .8), (.282, .112, .9), (.280, .104), (.268, .070), (.262, .030)], BRIGHT, 'body', sides=52)
        lathe([(.258, .030), (.262, .022), (.330, .016), (.338, .026, .8), (.350, .026, .8), (.354, .016), (.356, 0.0)], BRASS, 'body', sides=30)
    # a carrying strap's bar behind, a cable to the front
    u = np.linspace(0, 1, 40)
    q = np.stack([.110 + .050 * np.sin(u * np.pi), .094 + .010 * np.sin(u * np.pi) + 0 * u, -.330 + .420 * u], 1)
    tube(q, .0085, RUBBER, 'body', sides=12)
    for p in (q[0], q[-1]):
        with laid(UPRIGHT, (p[0], 0, p[2])):
            lathe([(.080, .016), (.100, .016, .8), (.106, .011, .8), (.106, .008)], BRIGHT, 'body', sides=22)
    # a dial with its needle, on top
    with laid(UPRIGHT, (-.040, 0, -.250)):
        lathe([(.084, .064), (.100, .064, .8), (.106, .058, .9), (.106, .052), (.101, .050)], BRIGHT, 'body', sides=44)
        lathe([(.101, .051), (.1015, 0.0)], GLASS, 'body', sides=40, scale=2)
    # the battery that is pushed under it
    plate(fillet([(-.640, -.082, .010), (-.596, -.196, .012), (-.100, -.208, .014), (-.054, -.176, .02), (-.058, -.074, .012), (-.100, -.064, .010), (-.620, -.066, .010)]), -.168, .168, ALLOY, 'battery', .012, k=3)
    # clamps
    for n, s, z in (('c24', -1, -.461), ('c31', 1, -.461), ('c29', 1, -.061), ('c30', -1, -.061)):
        plate(box_(z - .046, z + .046, .034, .099, .010), *sorted((s * .146, s * .2045)), BRIGHT, n, .005)
        screw((s * .2040, .066, z), (s, 0, 0), .013, STEEL, n)
    # its poles
    for n, x in (('t26', .098), ('t27', -.101)):
        with along((x, -.160, -.600), (x, -.205, -.655)):
            lathe([(-.010, .020), (.030, .020, .6), (.034, .028, .8), (.052, .028, .8), (.058, .020, .8), (.062, 0.0)], BRASS, n, sides=26)
    # a switch on its left
    flat(box_(-.421, -.346, -.156, -.110, .006), -1, .160, .184, BLUED, 'switch', .003)
    rod((-.178, -.133, -.384), (-.206, -.121, -.372), .0085, BRIGHT, 'switch')
    # the bar the hood turns on, and its two wheels
    plate(box_(.142, .236, .016, .130, .020), -.188, .188, STEEL, 'bar', .006)
    for n, s in (('wr', 1), ('wl', -1)):
        L = [(.186, 0.0), (.186, .080), (.190, .104, .7), (.198, .109, 1), (.226, .109, 1), (.232, .102, .7), (.236, .060), (.250, .052), (.256, .056, .7), (.284, .054, .8), (.291, .046, .8), (.291, 0.0)]
        lathe([(s * a, *r) for a, *r in L][::s], BLUED, n, (.072, .1885), 'x', 48)
        screw((s * .290, .072, .1885), (s, 0, 0), .016, BRIGHT, n)
    # the hood
    side = fillet([(.196, .070, .02), (.626, .070, .016), (.628, -.066, .03), (.486, -.214, .03), (.064, -.214, .012), (.064, -.168, .008), (.150, -.160, .03), (.140, .020, .06)])
    for s in (1, -1):
        plate(side, *sorted((s * .1950, s * .2240)), CORD, 'hood', .010, k=3)
    plate(box_(-.216, .216, .232, .626, .012), .050, .076, CORD, 'hood', .008, to=ABOVE, k=3)
    plate(box_(-.212, .212, -.076, .072, .010), .602, .629, CORD, 'hood', .008, to=FRONT, k=3)
    q = np.array([(.616, -.060), (.476, -.206)]); d = (q[1] - q[0]) / np.linalg.norm(q[1] - q[0]); n = np.array([-d[1], d[0]]) * .011
    line = np.array([q[0] + n, q[1] + n, q[1] - n, q[0] - n]); plate(line if Polygon(line).exterior.is_ccw else line[::-1], -.212, .212, CORD, 'hood', .003)
    plate(box_(.330, .486, -.214, -.194, .006), -.212, .212, CORD, 'hood', .005)


build()


def detail(c):
    b = c.of('body') & c.kind(PAINT)
    c.line(b & c.side(), c.Z, c.Y, (-.62, -.046), (.24, -.046), .0020, .0026)
    c.write('MODEL 4', -.340, .046, .0230, 1, b, .0012, (222, 214, 186), .6, 0)
    c.write('MODEL 4', -.340, .046, .0230, -1, b, .0012, (222, 214, 186), .6, 0)
    c.write('CAMERA DISABLER', -.140, .122, .0150, -1, b, .0012, (222, 214, 186), .6, 0, top=True)
    # the dial's face
    gl = c.of('body') & c.kind(GLASS)
    x, z = -(c.X + .040), -(c.Z + .250) * -1
    r, a = np.hypot(x, z + .016), np.arctan2(x, z + .016)
    c.paint(np.where(gl, 1.1, 0), (232, 224, 196), .10, 0)
    c.paint(np.where(gl & (np.abs(r - .044) < .0020) & (np.abs(a) < .95), 1.15, 0), (26, 24, 24), .1, 0)
    c.paint(np.where(gl & (r > .044) & (r < .053) & (np.abs(a) < .97) & (np.abs(((a + .95) / .19 + .5) % 1 - .5) < .10), 1.15, 0), (26, 24, 24), .1, 0)
    c.paint(np.where(gl & (np.abs(r - .049) < .004) & (a > .42) & (a < .95), 1.15, 0), (190, 26, 22), .1, 0)
    c.paint(np.where(gl & (r < .050) & (np.abs(x * np.cos(.5) + (z + .016) * np.sin(.5)) < .0016) & (z > -.016), 1.15, 0), (190, 26, 22), .1, 0)
    # the battery: ribs, and a sign that warns, below and at the flanks
    ba = c.of('battery')
    under = ba & (c.N[..., 1] < -.7)
    lab = c.inbox(c.Z, c.X, -.450, -.190, -.105, .105, .010)
    c.ribs(under & (lab < -.006), c.X, .0190, .0034, .35, .75)
    on = smooth(0, .0015, lab) * under
    c.paint(on * 1.1, (236, 194, 36), .5, 0)
    c.paint(np.where(under & (np.abs(lab - .008) < .0018), 1.1, 0), (24, 22, 22), .5, 0)
    z, x = c.Z + .375, c.X                  # a bolt in a triangle
    tri = np.minimum(np.minimum(z + .050, (.055 - z) * .5 - np.abs(x) * .87 + .010), 1)
    c.paint(np.where(under & (np.abs(tri - .004) < .0040) & (lab > .012), 1.1, 0), (24, 22, 22), .5, 0)
    bolt = (np.abs(x - np.where(z > 0, .010 - z * .30, -.010 - z * .30)) < .0052) & (np.abs(z + .008) < .032)
    c.paint(np.where(under & bolt, 1.1, 0), (24, 22, 22), .5, 0)
    for i in range(4):
        c.paint(np.where(under & (np.abs(c.Z + .292 - i * .022) < .0042) & (np.abs(c.X) < (.082 if i % 3 else .060)), 1.0, 0), (40, 36, 34), .5, 0)
    c.write('HIGH VOLTAGE', -.470, -.150, .0260, 1, ba & c.side(), .0012, (170, 30, 26), .6, 0)
    c.write('HIGH VOLTAGE', -.200, -.150, .0260, -1, ba & c.side(), .0012, (170, 30, 26), .6, 0)
    # the wheels' grips
    w_ = c.of('wr', 'wl')
    an = np.arctan2(c.Y - .072, c.Z - .1885)
    c.put(w_ & (np.abs(c.N[..., 0]) < .5) & (np.hypot(c.Y - .072, c.Z - .1885) > .09), -.0040 * (np.abs((an * 32 / (2 * np.pi)) % 1 - .5) < .2))
    c.put(w_ & (np.abs(c.N[..., 0]) < .5) & (np.hypot(c.Y - .072, c.Z - .1885) < .07), -.0030 * (np.abs((an * 20 / (2 * np.pi)) % 1 - .5) < .2))
    h = c.of('hood')
    c.groove(h & c.side(), c.inbox(c.Z, c.Y, .250, .560, -.110, .046, .03), .0030, .0024)
    c.write('AIM HERE', .300, -.045, .0300, 1, h & c.side(), .0010, (40, 44, 50), .6, 0)
    c.write('AIM HERE', .520, -.045, .0300, -1, h & c.side(), .0010, (40, 44, 50), .6, 0)


finish('cameradis', {'body': (23, 1), 'battery': (25, 2), 'c24': (24, 1), 'c31': (31, 1), 'c29': (29, 1), 'c30': (30, 1), 't26': (26, 2), 't27': (27, 2), 'switch': (28, 2), 'bar': (54, 1), 'wr': (55, 5), 'wl': (56, 4), 'hood': (57, 3)}, detail, 1024,
       look={PAINT: ((104, 112, 88), .12, .50, 0.1, (156, 158, 146), .36, .8), CORD: ((214, 216, 212), .04, .34, 0.0, (170, 172, 172), .4, .5), ALLOY: ((158, 162, 166), .08, .40, 1.0, (190, 192, 194), .28, .7)})
