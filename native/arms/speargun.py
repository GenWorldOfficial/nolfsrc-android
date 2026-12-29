#!/usr/bin/env python3
"""speargun.py -- M-P8-30: makes speargun.gun, a diver's gun with rubber bands, for the speargun.  See forge.py."""
from forge import *

TUBE = 0.450
R = {5: 2.4810, 6: 2.3795, 7: 2.1615, 8: 1.9455, 9: 1.7310, 10: 1.5175, 11: 1.3050, 12: 1.0910}
BX = {5: .1635, 6: .1490, 7: .1435, 8: .1390, 9: .1305, 10: .1180, 11: .1020, 12: .0820}
BY = {5: .5215, 6: .5240, 7: .5295, 8: .5295, 9: .5320, 10: .5370, 11: .5425, 12: .5505}


def build():
    # the long tube, its collars
    lathe([(-0.850, 0.0), (-0.850, .0560), (-0.842, .0640, .8), (-0.300, .0640), (-0.250, .0820)], ALLOY, 'body', (0, TUBE), sides=36)
    lathe([(0.480, .0920), (0.500, .0800, .6), (0.506, .0760), (2.460, .0760), (2.470, .0840)], ALLOY, 'body', (0, TUBE), sides=40)
    for z in (0.560, 1.120, 1.640, 2.430):
        lathe([(z, .0750), (z, .0850, 1), (z + .034, .0850, 1), (z + .034, .0750)], BRASS, 'body', (0, TUBE), sides=40)
    # the lock's housing above the hand
    line = fillet([(-0.290, 0.420, .03), (-0.262, 0.536, .04), (-0.100, 0.602, .05), (0.440, 0.602, .05), (0.516, 0.548, .03), (0.520, 0.376, .03), (0.440, 0.348, .03), (-0.180, 0.352, .04)])
    plate(line, -0.1010, 0.1010, PAINT, 'body', 0.024, k=5)
    plate(fillet([(-0.060, 0.596, .006), (0.420, 0.596, .006), (0.404, 0.618, .01), (-0.040, 0.618, .01)]), -0.0480, 0.0480, ALLOY, 'body', 0.005)
    # the track the spear lies on
    line = [(-.0300, .5180), (.0300, .5180), (.0260, .5520), (.0140, .5560), (.0090, .5500), (0.0, .5470), (-.0090, .5500), (-.0140, .5560), (-.0260, .5520)]
    plate(fillet([(*p, .0015) for p in line]), 0.500, 2.500, ALLOY, 'body', .002, to=FRONT)
    # the head: where the bands are tied
    line = fillet([(-0.1880, 2.462, .02), (-0.1960, 2.540, .03), (-0.1240, 2.660, .04), (-0.0900, 2.704, .02), (0.0900, 2.704, .02), (0.1240, 2.660, .04), (0.1960, 2.540, .03), (0.1880, 2.462, .02), (0.0800, 2.440, .02), (-0.0800, 2.440, .02)])
    plate(line, 0.3300, 0.5640, PAINT, 'body', 0.026, to=ABOVE, k=4)
    lathe([(2.700, .0560), (2.710, .0620, 1), (2.724, .0600, 1), (2.724, .0420)], BRASS, 'body', (0, TUBE), sides=32)
    lathe([(2.724, .0420), (2.640, .0400)], INSIDE, 'body', (0, TUBE), sides=22, scale=.4)
    lathe([(2.640, .0405), (2.639, 0.0)], INSIDE, 'body', (0, TUBE), sides=22, scale=.2)
    plate(fillet([(2.586, 0.556, .008), (2.586, 0.600, .02), (2.604, 0.712, .008), (2.624, 0.722, .008), (2.640, 0.600, .02), (2.650, 0.556, .008)]), -.0150, -.0060, BRASS, 'body', .002)
    plate(fillet([(2.586, 0.556, .008), (2.586, 0.600, .02), (2.604, 0.712, .008), (2.624, 0.722, .008), (2.640, 0.600, .02), (2.650, 0.556, .008)]), .0060, .0150, BRASS, 'body', .002)
    # what goes to the shoulder: a yoke
    for sg in (1, -1):
        p = np.array([(sg * .030, TUBE, -.800), (sg * .090, TUBE, -.880), (sg * .180, TUBE, -.970), (sg * .262, TUBE, -1.070), (sg * .288, TUBE, -1.132)])
        u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        tube(PchipInterpolator(u, p)(np.linspace(0, u[-1], 22)), .0270, ALLOY, 'body', sides=16)
    p = np.array([(-.330, TUBE, -1.172), (-.200, TUBE, -1.108), (0, TUBE, -1.085), (.200, TUBE, -1.108), (.330, TUBE, -1.172)])
    u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    f = PchipInterpolator(u, p)(np.linspace(0, u[-1], 28))
    e = np.sin(np.linspace(0, np.pi, 28)) ** .3
    a = np.linspace(0, 2 * np.pi, 19)
    t = np.gradient(f, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); s = np.stack([t[:, 2], 0 * e, -t[:, 0]], 1)
    M = s[:, None] * np.cos(a)[None, :, None] + np.array([0, 1.0, 0]) * np.sin(a)[None, :, None]
    Q = f[:, None] + M * np.array([.034, .074, .034]) * np.maximum(e, .001)[:, None, None]
    grid(Q, np.stack([np.repeat(a[None] * .055, 28, 0), np.repeat(np.linspace(0, u[-1], 28)[:, None], 19, 1)], 2), RUBBER, 'body', 0, closed=False, n=M)
    # the handle, moulded for fingers; guard and trigger
    limb([(0.030, 0.372, .066, .112), (-0.010, 0.250, .066, .098), (-0.048, 0.110, .064, .090), (-0.086, -0.040, .065, .090), (-0.122, -0.190, .067, .094), (-0.146, -0.284, .064, .096)], RUBBER, 'body', 2.6, 38, tilt=[-68, -70, -73, -74, -74, -75], ends=(0, 1))
    ribbon([(0.420, 0.360, 0), (0.418, 0.190, .09), (0.340, 0.100, .09), (0.180, 0.080, .08), (0.030, 0.120, .04)], .0085, .0260, PAINT, 'body')
    y = np.linspace(0.360, 0.136, 13); v = (0.360 - y) / 0.224
    front = 0.262 - 0.036 * np.sin(v * np.pi * .8) + 0.024 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .036 + .014 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -.0160, .0160, BRASS, 'body', .005)
    for z, y_, r in ((-.150, .420, .0170), (.020, .540, .0150), (.330, .540, .0150), (.440, .410, .0170)):
        pin(z, y_, r, .1005, BRASS, 'body', .005)
    # the grip in front that is pumped
    limb([(1.720, 0.352, .086, .070), (1.780, 0.350, .104, .086), (1.900, 0.350, .106, .090), (2.220, 0.350, .106, .090), (2.350, 0.352, .102, .084), (2.412, 0.356, .084, .066)], RUBBER, 'pump', 2.8, 44, tilt=0, dome=.6)
    # the carriage that draws the bands
    line = fillet([(0.640, 0.372, .02), (0.706, 0.596, .04), (0.760, 0.616, .02), (0.978, 0.616, .02), (1.002, 0.590, .02), (0.930, 0.388, .03), (0.880, 0.364, .02)])
    both(lambda sg: flat(line, sg, .0880, .1220, ALLOY, 'push', .010, k=3))
    for z, y_ in ((.745, .592), (.950, .592)):
        plate(fillet([(-.1100, y_ - .012, .006), (.1100, y_ - .012, .006), (.1100, y_ + .020, .008), (-.1100, y_ + .020, .008)]), z - .030, z + .030, ALLOY, 'push', .005, to=FRONT)
    pin(.770, .480, .0230, .1215, BRASS, 'push', .006)
    pin(.900, .540, .0130, .1215, BRASS, 'push', .005)
    # the bands
    for sg, k in ((1, 0), (-1, 9)):
        rows = [(sg * BX[j], BY[j], R[j], 'band%d' % (j + k)) for j in range(5, 13)] + [(sg * .0780, .5560, 1.010, 'push'), (sg * .0740, .5560, .940, 'push')]
        rows = [(sg * .1600, .5200, 2.530, 'band%d' % (5 + k))] + rows
        q = np.array([r_[:3] for r_ in rows])
        a = np.linspace(0, 2 * np.pi, 15)
        M = np.stack([np.cos(a), np.sin(a), 0 * a], 1)
        Q = q[:, None] + M[None] * .0195
        l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        grid(Q, np.stack([np.repeat(a[None] * .0195, len(q), 0), np.repeat(l[:, None], 15, 1)], 2), PAINT, [r_[3] for r_ in rows for _ in a], 0, n=np.repeat(M[None], len(q), 0))
        lathe([(2.440, .0205), (2.440, .0245, .6), (2.470, .0245, .6), (2.470, .0205)], BRASS, 'band%d' % (5 + k), (sg * .1620, .5215), sides=18, scale=.8)
    # the spear: shaft, point, two barbs that fold
    lathe([(1.0080, 0.0), (1.0080, .0150, .6), (1.0400, .0150, .6), (1.0420, .0120), (2.9300, .0120), (2.9340, .0185, .6), (3.0300, .0185, .6), (3.0500, .0160), (3.2000, .0050), (3.2320, 0.0)], BRIGHT, 'spear', (0, .5720), sides=18)
    for sg in (1, -1):
        line = [(sg * .0080, 3.060, .004), (sg * .0300, 3.020, .010), (sg * .2200, 2.862, .003), (sg * .1500, 2.900, .02), (sg * .0100, 2.985, .010)]
        plate(fillet(line), .5640, .5800, BRIGHT, 'spear', .004, to=ABOVE)
    pin_y = [(.5810, .0085), (.5850, .0085, .8), (.5865, .0060, .5), (.5865, 0.0)]
    lathe_up((0, 3.000), pin_y, BRASS, 'spear', 14)


build()


def detail(c):
    b = c.of('body')
    rb = c.kind(RUBBER)
    up = np.array([-.262, -.965]); d = np.stack([c.Z - .03, c.Y - .372], -1)
    a = d @ up
    gr = b & rb & (c.Z > -.4)
    c.ribs(gr & (np.abs(c.N[..., 0]) > .5), a, .0230, .0034, .45, .85)
    c.ribs(gr & (c.N[..., 2] < -.4), a, .0230, .0024, .45, .85)
    c.ribs(c.of('pump') & (np.abs(c.N[..., 2]) < .5), c.Z, .0300, .0050, .45, .85)
    c.ribs(b & rb & (c.Z < -.9), c.X, .0260, .0030, .5, .85)
    ho = b & c.kind(PAINT) & c.side() & (np.abs(c.X) > .095)
    c.panel(ho, c.Z, c.Y, -.110, .410, .392, .520, .0030, .03)
    c.write('SEA WOLF', -.060, .4400, .0380, 1, ho, .0016, (232, 226, 206), .6, 0, gap=8)
    c.write('SEA WOLF', .350, .4400, .0380, -1, ho, .0016, (232, 226, 206), .6, 0, gap=8)
    c.write('150 FT.', .240, .4400, .0200, 1, ho, .0014, (232, 226, 206), .6, 0)
    al = b & c.kind(ALLOY)
    c.write('NOT TO BE LOADED OUT OF WATER', 1.175, TUBE - .008, .0180, 1, al)
    for z in (.700, .800, .900, 1.0):
        pass
    for z, y_, r in ((-.150, .420, .0170), (.020, .540, .0150), (.330, .540, .0150), (.440, .410, .0170)):
        c.slot(z, y_, r, .100, z * 7, .0026, .004)
    pu = c.of('push')
    c.checks(np.where(pu & c.side() & (np.abs(c.X) > .118), smooth(0, .004, c.inbox(c.Z, c.Y, .800, .925, .420, .515, .015)), 0), c.Z, c.Y, .0140, .0026)
    ban = ~(b | pu | c.of('pump') | c.of('spear'))
    c.paint(np.where(ban & c.kind(PAINT), 1, 0), (172, 116, 54), .62, 0)


J = {'body': (1, 1), 'push': (2, 1), 'pump': (3, 1), 'spear': (4, 1)}
J.update({'band%d' % n: (n, 1) for n in list(range(5, 13)) + list(range(14, 22))})
finish('speargun', J, detail, loose=('spear',), look={PAINT: ((178, 74, 26), .08, .42, 0.0, (206, 120, 70), .36, .7), ALLOY: ((158, 160, 164), .10, .34, 1.0, (190, 190, 190), .26, .7), RUBBER: ((26, 28, 29), .18, .74, 0.0, (44, 46, 47), .6, .6)})
