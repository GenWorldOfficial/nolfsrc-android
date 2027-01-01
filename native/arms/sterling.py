#!/usr/bin/env python3
"""sterling.py -- M-P8-30: makes sterling.gun, a submachine gun fed from the left, for the Sterling.  See forge.py."""
from forge import *

Y0, R0 = 0.476, 0.1055                      # the tube


def build():
    on = drum(0.0, Y0, R0)
    S = np.linspace(0, 2 * np.pi * R0, 41)
    # the tube the bolt runs in: a slot for the handle, an opening for what flies out
    ang = lambda a: (np.radians(a) % (2 * np.pi)) * R0
    run = slot(-0.150, 0.255, ang(29), .0130)
    port = fillet([(0.432, ang(332), .012), (0.668, ang(332), .012), (0.668, ang(359.0), .012), (0.432, ang(359.0), .012)])
    wrap(on, S, [-0.870, -0.18, 0.28, 0.42, 0.690], [run, port], .009, PAINT, 'frame')
    lathe([(0.676, .1000), (0.676, .1130, 1), (0.704, .1130, 1), (0.704, .1000)], PAINT, 'frame', (0, Y0), sides=40)
    # its cap behind, with a catch
    lathe([(-0.958, 0.0), (-0.958, .0500), (-0.950, .0900, .6), (-0.940, .1130, 1), (-0.925, .1230, .6), (-0.880, .1230, .8), (-0.868, .1150, .8), (-0.866, .1000)], PAINT, 'frame', (0, Y0), sides=44)
    # the jacket, full of holes
    J = R0 - .001
    on2 = drum(0.0, Y0, J)
    n = 10
    holes = []
    for i in range(9):
        for k in range(n):
            a = (k + .5 * (i % 2) + .25) / n * 2 * np.pi
            if a + .30 < 2 * np.pi:
                holes.append(circle(0.785 + i * .122, a * J, .0238, 14))
    wrap(on2, np.linspace(0, 2 * np.pi * J, 41), [0.700] + [0.724 + i * .122 for i in range(1, 9)] + [1.888], holes, .008, PAINT, 'jacket', rim=.0040)
    lathe([(1.880, .0980), (1.880, .1075, 1), (1.898, .1075, 1), (1.902, .1000, .6), (1.902, .0420), (1.905, .0400), (1.930, .0400, 1), (1.934, .0360, 1), (1.934, .0245, .5)], PAINT, 'jacket', (0, Y0), sides=40)
    lathe([(1.934, .0245), (1.780, .0240)], INSIDE, 'jacket', (0, Y0), sides=18, scale=.4)
    lathe([(1.780, .0243), (1.779, 0.0)], INSIDE, 'jacket', (0, Y0), sides=18, scale=.2)
    lathe([(0.700, .0560), (0.860, .0560), (0.880, .0430), (1.890, .0400)], BRIGHT, 'jacket', (0, Y0), sides=24, scale=.7)
    for a in np.radians((35, 145)):         # two screws in its nose
        lathe([(1.898, .0110), (1.906, .0110, .8), (1.909, .0080, .5), (1.909, 0.0)], BRIGHT, 'jacket', (.075 * np.cos(a), Y0 + .075 * np.sin(a)), sides=14)
    # the bolt and its handle
    lathe([(0.190, 0.0), (0.190, .0880), (0.196, .0935, .8), (0.670, .0935, .8), (0.676, .0880, .8), (0.676, 0.0)], BRIGHT, 'bolt', (0, Y0), sides=36, scale=.6)
    a = np.radians(29)
    u = np.linspace(0, 1, 7)
    t = np.linspace(0, 2 * np.pi, 17)
    o, d, s = np.array([.088 * np.cos(a), Y0 + .088 * np.sin(a)]), np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)])
    L = np.array([(0, .0100), (.022, .0100), (.026, .0155), (.078, .0165), (.086, .0140), (.090, .0080), (.0905, 0.0)])
    Q = np.array([[[*(o + d * l + s * r * np.cos(x)), .236 + r * np.sin(x)] for x in t] for l, r in L])
    nn = np.gradient(L, axis=0); nn = np.stack([-nn[:, 1], nn[:, 0]], 1); nn /= np.linalg.norm(nn, axis=1, keepdims=True); nn[-1] = [1, 0]
    M = np.array([[[*(d * p + s * q * np.cos(x)), q * np.sin(x)] for x in t] for p, q in nn])
    grid(Q, np.stack([np.repeat(t[None] * .0165, 7, 0), np.repeat(L[:, :1], 17, 1)], 2), BRIGHT, 'bolt', np.array([0, 0, .7, .3, .8, .4, 0])[:, None], n=M)
    # where the magazine goes in on the left, its catch
    line = fillet([(0.436, 0.398, .012), (0.652, 0.398, .012), (0.652, 0.528, .012), (0.436, 0.528, .012)])
    plate(line, -0.330, -0.070, PAINT, 'frame', (0.006, 0.001), k=2)
    well = fillet([(0.4460, 0.4045, .006), (0.6460, 0.4045, .006), (0.6460, 0.5185, .006), (0.4460, 0.5185, .006)])
    line = fillet([(0.428, 0.390, .012), (0.660, 0.390, .012), (0.660, 0.536, .012), (0.428, 0.536, .012)])
    plate(line, -0.352, -0.318, PAINT, 'frame', 0.005, holes=(well,))
    plate(fillet([(0.352, 0.412, .02), (0.440, 0.404, .01), (0.440, 0.540, .01), (0.352, 0.530, .02)]), -0.165, -0.060, PAINT, 'frame', 0.008)
    lathe_up((-0.120, 0.396), [(0.535, .0170), (0.570, .0170), (0.572, .0300), (0.576, .0330, .8), (0.588, .0330, .8), (0.592, .0290, .8), (0.592, 0.0)], BLUED, 'frame', 24)
    # the magazine: it bends forward
    x = np.array([-.110, -.38, -.70, -1.00, -1.285]); z = np.array([.545, .546, .580, .672, .815])
    f = PchipInterpolator(-x, z); q = np.linspace(.110, 1.285, 22)
    mid = np.stack([-q, f(q)], 1); t = np.gradient(mid, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); m = np.stack([-t[:, 1], t[:, 0]], 1)
    line = np.r_[mid + m * .0940, (mid - m * .0940)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], 0.4090, 0.5140, BLUED, 'magazine', 0.012, to=ABOVE, k=3)
    e, w = mid[-1], t[-1]
    line = np.array([e + m[-1] * .104 - w * .012, e - m[-1] * .104 - w * .012, e - m[-1] * .104 + w * .022, e + m[-1] * .104 + w * .022])
    plate(fillet([(*p, .008) for p in (line if Polygon(line).exterior.is_ccw else line[::-1])]), 0.4010, 0.5220, BLUED, 'magazine', 0.006, to=ABOVE)
    # M-P8-42: the well through that block, the magazine open at its end, its lips
    pit(('frame',), (-.330, .4615, .5460), (1, 0, 0), (0, 0, 1), .1000, .0570, .235, reach=.008)
    pit(('magazine',), (-.110, .4615, .5450), (-1, 0, 0), (0, 0, 1), .0865, .0450, .190, reach=.05)
    lips((-.110, .4615, .5450), (-1, 0, 0), (0, 0, 1), .0865, .0525, .0245, BLUED, 'magazine')
    # what carries the handle; the handle, the guard, the trigger
    line = fillet([(-0.300, 0.385, .01), (0.530, 0.385, .01), (0.520, 0.350, .02), (0.110, 0.300, .05), (0.060, 0.200, .05), (-0.050, 0.180, .05), (-0.200, 0.250, .06), (-0.300, 0.350, .03)])
    plate(line, -0.0370, 0.0370, PAINT, 'frame', 0.009, k=3)
    limb([(-0.052, 0.300, .036, .092), (-0.095, 0.190, .047, .096), (-0.150, 0.040, .051, .092), (-0.215, -0.140, .053, .094), (-0.268, -0.300, .054, .100)], PLASTIC, 'frame', 2.8, 36, tilt=[-64, -66, -68, -69, -70], ends=(0, 1))
    ribbon([(0.506, 0.352, 0), (0.508, 0.190, .09), (0.440, 0.066, .08), (0.270, 0.018, .09), (0.110, 0.120, .10), (0.075, 0.240, 0)], 0.0068, 0.0215, PAINT, 'frame')
    y = np.linspace(0.316, 0.064, 14); v = (0.316 - y) / 0.252
    front = 0.262 - 0.044 * np.sin(v * np.pi * .8) + 0.022 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .036 + .016 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0140, 0.0140, BLUED, 'trigger', 0.005)
    lathe([(-0.0560, 0.0), (-0.0560, .0230, .5), (-0.0525, .0270, 1), (-0.030, .0270)], PAINT, 'frame', (0.300, 0.010), 'x', 24)
    flat(fillet([(0.020, 0.318, .012), (0.130, 0.316, .010), (0.132, 0.292, .010), (0.020, 0.282, .012)]), -1, 0.0420, 0.0540, PAINT, 'frame', 0.004)
    for z_, y_ in ((-.150, .325), (.200, .345), (.420, .362)):
        pin(z_, y_, .0100, .0365, BLUED, 'frame', .004)
    # the stock, folded under it: two struts and the piece for the shoulder
    line = fillet([(-0.330, 0.318, .025), (-0.285, 0.386, .03), (0.760, 0.366, .10), (1.866, 0.372, .02), (1.872, 0.262, .03), (0.760, 0.262, .10), (-0.285, 0.288, .03)])
    slit = fillet([(0.560, 0.296, .012), (0.560, 0.334, .012), (1.120, 0.334, .012), (1.120, 0.296, .012)])
    both(lambda sg: flat(line, sg, 0.0440, 0.0560, PAINT, 'stock', 0.003, holes=(slit,)))
    line = fillet([(1.860, 0.350, .02), (1.870, 0.262, .02), (1.262, 0.138, .04), (1.196, 0.196, .03), (1.200, 0.262, .03), (1.262, 0.276, .02)])
    hole = fillet([(1.300, 0.246, .015), (1.268, 0.216, .015), (1.290, 0.186, .015), (1.700, 0.270, .015), (1.700, 0.312, .015)])
    plate(line, -0.0400, 0.0400, PAINT, 'stock', 0.007, holes=(hole,))
    pin(-0.250, 0.336, .0160, .0555, BLUED, 'stock', .005)
    pin(1.820, 0.316, .0150, .0555, BLUED, 'stock', .005)
    # the sights
    for x0, x1 in ((.0080, .0290), (-.0290, -.0080)):
        plate(fillet([(-0.862, 0.560, .01), (-0.706, 0.560, .01), (-0.726, 0.636, .03), (-0.762, 0.664, .02), (-0.812, 0.664, .02), (-0.846, 0.630, .03)]), x0, x1, PAINT, 'frame', 0.004)
    plate(fillet([(-0.0085, 0.570, .002), (0.0085, 0.570, .002), (0.0085, 0.640, .002), (0.0035, 0.640, .001), (0.0035, 0.628, .001), (-0.0035, 0.628, .001), (-0.0035, 0.640, .001), (-0.0085, 0.640, .002)]), -0.790, -0.782, BLUED, 'frame', 0.001, to=FRONT)
    plate(fillet([(-0.0660, 0.555, .01), (0.0660, 0.555, .01), (0.0660, 0.592, .006), (-0.0660, 0.592, .006)]), 1.704, 1.850, PAINT, 'jacket', 0.004, to=FRONT)
    for x0, x1 in ((.0500, .0650), (-.0650, -.0500)):
        plate(fillet([(1.706, 0.584, .006), (1.848, 0.584, .006), (1.838, 0.640, .03), (1.806, 0.682, .015), (1.756, 0.682, .015), (1.720, 0.640, .03)]), x0, x1, PAINT, 'jacket', 0.004)
    lathe_up((0, 1.778), [(0.588, .0085), (0.660, .0065), (0.663, 0.0)], BLUED, 'jacket')


build()


def detail(c):
    fr = c.of('frame')
    gr = c.kind(PLASTIC)
    up = np.array([-.33, -.944]); d = np.stack([c.Z + .05, c.Y - .30], -1)
    a, b = d @ up, d @ np.array([up[1], -up[0]]) * -1
    fl = smooth(.5, .8, np.abs(c.N[..., 0]))
    c.checks(np.where(gr, fl * smooth(0, .004, c.inbox(b, a, -.066, .066, .150, .545, .03)), 0), b, a, .0180, .0036, .8)
    c.groove(gr, c.X, .0014, .0012)
    r = np.hypot(c.X, c.Y - Y0)
    tube_ = fr & (r > .1035) & (r < .108)
    c.write('STERLING', -.330, .470, .0310, -1, tube_, gap=6)
    c.write('9mm  L2A3', -.090, .470, .0200, -1, tube_)
    c.write('KR 6167', .110, .470, .0200, -1, tube_)
    c.write('PATCHETT PAT.', -.700, .470, .0170, 1, tube_)
    c.knurl(fr & (r > .120) & (c.Z < -.875), c.X, c.Y - Y0, c.Z, .020, 34, .0022)
    c.write('SAFE', -.098, .356, .0130, -1, fr & (np.abs(c.X) < .040), tint=(208, 208, 200), rough=.6, metal=0)
    c.write('34  1', .148, .356, .0130, -1, fr & (np.abs(c.X) < .040), tint=(208, 208, 200), rough=.6, metal=0)
    mg = c.of('magazine')
    f = PchipInterpolator([.110, .38, .70, 1.00, 1.285], [.545, .546, .580, .672, .815])
    off = c.Z - f(np.clip(-c.X, .11, 1.285))
    flat_ = mg & (np.abs(c.N[..., 1]) > .7)
    for q in (-.045, .045):
        c.panel(flat_, -c.X, off, .400, 1.215, q - .017, q + .017, .0030, .016, .006)
    c.knurl(fr & (c.Y > .57) & (c.X < -.08) & (np.abs(c.N[..., 1]) < .5) & (c.Z > .3), c.X + .120, c.Z - .396, c.Y, .0085, 22, .0018)
    c.ribs(c.of('trigger') & (c.N[..., 2] > .4), c.X, .0056, .0010)


finish('sterling', {'frame': (26, 1), 'jacket': (42, 1), 'bolt': (38, 1), 'magazine': (40, 1), 'trigger': (47, 1), 'stock': (44, 1)}, detail, loose=('magazine',),
       look={PAINT: ((62, 63, 64), .16, .58, 0.55, (150, 150, 152), .34, .9)})
