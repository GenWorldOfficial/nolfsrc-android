#!/usr/bin/env python3
"""delisle.py -- M-P8-30: makes delisle.gun, a carbine that is nearly silent, for the De Lisle.  See forge.py."""
from forge import *

MID = 0.002
CAN, R0 = 0.359, 0.1085                     # the silencer
AXIS = 0.4150                               # the bolt's


def build():
    # the stock, of one piece as far as the band
    limb([(-1.500, -0.005, .092, .285), (-1.300, 0.006, .100, .268), (-1.000, 0.020, .100, .226), (-0.680, 0.036, .094, .172), (-0.400, 0.062, .082, .128), (-0.200, 0.118, .073, .104), (-0.040, 0.185, .076, .104), (0.110, 0.258, .092, .122), (0.260, 0.288, .106, .096),
          (0.640, 0.288, .108, .092), (1.030, 0.284, .110, .088), (1.500, 0.270, .110, .074), (1.750, 0.258, .102, .058)], WOOD, 'stock', 2.7, 48, at=MID, tilt=[-4, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], dome=.4)
    plate(fillet([(-1.556, 0.262, .02), (-1.530, 0.292, .02), (-1.500, 0.280, .03), (-1.476, -0.250, .03), (-1.470, -0.298, .02), (-1.500, -0.296, .02)]), MID - .0860, MID + .0860, BRASS, 'stock', 0.018, k=4)
    # the band and what holds a sling
    plate(fillet([(MID - .1200, 0.186, .04), (MID + .1200, 0.186, .04), (MID + .1220, 0.300, .05), (MID + .1120, 0.420, .06), (MID + .0500, 0.476, .06), (MID - .0500, 0.476, .06), (MID - .1120, 0.420, .06), (MID - .1220, 0.300, .05)]), 1.004, 1.058, BLUED, 'frame', 0.006, to=FRONT)
    a = np.linspace(0, 2 * np.pi, 25)[:-1]
    tube(np.stack([MID + .060 * np.cos(a), .150 + .038 * np.sin(a), 1.031 + 0 * a], 1), .0060, BLUED, 'frame', True)
    tube(np.stack([MID + .050 * np.cos(a), -.262 + .034 * np.sin(a), -1.160 + 0 * a], 1), .0060, BLUED, 'stock', True)
    # the silencer
    barrel(1.028, 2.877, [(1.028, .0900), (1.032, .1050, .8), (1.040, R0, .6), (1.800, R0), (1.804, .1070), (1.812, .1070), (1.816, R0), (2.800, R0), (2.804, .1070), (2.812, .1070), (2.816, R0), (2.877, R0)], .0300, CAN, BLUED, 'can', MID, 48, .008, .3)
    # the sights on it
    plate(fillet([(1.236, 0.455, .006), (1.500, 0.455, .006), (1.496, 0.484, .008), (1.270, 0.488, .02), (1.240, 0.476, .008)]), MID - .0480, MID + .0480, BLUED, 'can', 0.005)
    plate(fillet([(1.250, 0.490, .003), (1.476, 0.500, .003), (1.478, 0.510, .003), (1.250, 0.502, .003)]), MID - .0290, MID + .0290, BLUED, 'can', 0.002)
    plate(fillet([(MID - .0400, .494, .004), (MID + .0400, .494, .004), (MID + .0400, .526, .004), (MID + .0060, .526, .002), (MID, .514, .002), (MID - .0060, .526, .002), (MID - .0400, .526, .004)]), 1.462, 1.480, BLUED, 'can', 0.002, to=FRONT)
    plate(fillet([(2.690, 0.455, .006), (2.858, 0.455, .006), (2.856, 0.480, .01), (2.836, 0.532, .006), (2.818, 0.532, .006), (2.760, 0.486, .03), (2.694, 0.478, .01)]), MID - .0110, MID + .0110, BLUED, 'can', 0.003)
    # the receiver: a tube with its opening above on the right
    on = drum(MID, AXIS - .010, .0790)
    S = np.linspace(0, 2 * np.pi * .0790, 33) + .0
    q = lambda d: np.radians(d) * .0790
    port = fillet([(0.520, q(14), .014), (0.930, q(14), .014), (0.930, q(100), .014), (0.520, q(100), .014)])
    wrap(on, S, [0.240, 0.500, 0.950, 1.034], [port], .010, BLUED, 'frame')
    lathe([(0.238, .0560), (0.238, .0740), (0.244, .0800, 1), (0.262, .0800, .6), (0.264, .0785)], BLUED, 'frame', (MID, AXIS - .010), sides=36)
    plate(fillet([(0.545, 0.440, .01), (0.545, 0.492, .01), (0.628, 0.492, .01), (0.628, 0.440, .01)]), MID - .0760, MID - .0300, BLUED, 'frame', 0.006)
    # the bolt with its handle, the piece behind it
    lathe([(0.150, .0300), (0.150, .0430), (0.156, .0460, .8), (0.222, .0460, .6), (0.228, .0430), (0.980, .0430, .6), (0.986, .0380, .8), (0.986, 0.0)], BRIGHT, 'bolt', (MID, AXIS), sides=30)
    pts = np.array([(.030, .415, .180, .0230), (.075, .398, .180, .0195), (.130, .360, .177, .0165), (.170, .322, .172, .0155), (.186, .304, .170, .0165)])
    u = PchipInterpolator(np.linspace(0, 1, 5), pts)(np.linspace(0, 1, 14))
    ball = np.array([.205, .283, .168]); r = .0360
    d = ball - u[-1, :3]; d /= np.linalg.norm(d)
    path = np.r_[u, [[*(ball + d * r * -np.cos(t)), r * np.sin(t) + .0002] for t in np.linspace(.48, np.pi, 11)]]
    t = np.gradient(path[:, :3], axis=0); t[14:] = d; t /= np.linalg.norm(t, axis=1, keepdims=True)
    s = np.cross(t, [0, 0, 1.0]); s /= np.linalg.norm(s, axis=1, keepdims=True); w = np.cross(s, t)
    a = np.linspace(0, 2 * np.pi, 23)
    M = s[:, None] * np.cos(a)[None, :, None] + w[:, None] * np.sin(a)[None, :, None]
    Q = path[:, None, :3] + path[:, None, 3:] * M
    m = M.copy()
    for i in range(14, len(path)):
        m[i] = (Q[i] - ball) / r
    l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path[:, :3], axis=0), axis=1) + np.abs(np.diff(path[:, 3])))]
    grid(Q, np.stack([np.repeat(a[None] * .030, len(path), 0), np.repeat(l[:, None], 23, 1)], 2), BRIGHT, 'handle', 0, n=m)
    lathe([(0.010, 0.0), (0.010, .0330), (0.016, .0400, .8), (0.060, .0400, .8), (0.066, .0340), (0.074, .0340), (0.080, .0410, .6), (0.146, .0410, .8), (0.152, .0360)], BRIGHT, 'cock', (MID, AXIS), sides=28)
    lathe([(-0.0800, 0.0), (-0.0800, .0140, .8), (-0.0760, .0170, .8), (-0.050, .0170)], BLUED, 'frame', (0.380, 0.283), 'x', 18)
    flat(fillet([(0.276, 0.392, .008), (0.276, 0.368, .008), (0.212, 0.386, .010), (0.206, 0.404, .010), (0.222, 0.414, .010)]), -1, .0790, .0900, BLUED, 'frame', .003)
    # under it: guard, trigger, the magazine
    ribbon([(0.090, 0.176, 0), (0.150, 0.150, .04), (0.196, 0.044, .07), (0.260, 0.022, .05), (0.366, 0.022, .06), (0.412, 0.072, .05), (0.418, 0.206, 0)], .0066, .0190, BLUED, 'frame')
    y = np.linspace(0.226, 0.068, 12); v = (0.226 - y) / 0.158
    front = 0.312 - 0.034 * np.sin(v * np.pi * .85) + 0.012 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .028 + .010 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], MID - .0125, MID + .0125, BLUED, 'trigger', .004)
    # (M-P8-42: a well of steel let into the wood, with a collar; the magazine is open above)
    ring = lambda h, z0, z1, r: fillet([(MID - h, z0, r), (MID + h, z0, r), (MID + h, z1, r), (MID - h, z1, r)])
    pit(('stock',), (MID, .130, .5480), (0, 1, 0), (0, 0, 1), .1060, .0480, .185, reach=.1, lined='frame')
    plate(ring(.0615, .4220, .6740, .016), .1240, .2060, BLUED, 'frame', .006, holes=(ring(.0480, .4420, .6540, .006),), to=ABOVE, k=3)
    plate(ring(.0665, .4150, .6810, .018), .1180, .1340, BLUED, 'frame', .005, holes=(ring(.0480, .4420, .6540, .006),), to=ABOVE, k=3)
    line = fillet([(0.460, 0.240, .003), (0.646, 0.240, .003), (0.590, -0.326, .006), (0.402, -0.318, .006)])
    plate(line, MID - .0420, MID + .0420, BLUED, 'magazine', .010, k=3)
    plate(fillet([(0.394, -0.314, .008), (0.392, -0.342, .008), (0.600, -0.350, .008), (0.600, -0.322, .008)]), MID - .0470, MID + .0470, BLUED, 'magazine', .005)
    pit(('magazine',), (MID, .240, .5530), (0, -.9949, -.1005), (0, -.1005, .9949), .0860, .0355, .200)
    lips((MID, .240, .5530), (0, -1, 0), (0, 0, 1), .0880, .0420, .0310, BLUED, 'magazine', thick=.0060)
    for z, y_ in ((0.330, .300), (0.760, .300)):
        pin(z, y_, .0130, .1040, BLUED, 'stock', .004, MID)


build()


def detail(c):
    st = c.of('stock') & c.kind(WOOD)
    b, a = c.Z + .10, c.Y - .14 - (c.Z + .1) * .40
    fl = smooth(.35, .65, np.abs(c.N[..., 0]))
    can = c.of('can')
    c.write('COMMANDO CARBINE  .45', 1.560, .3560, .0240, -1, can)
    c.write('6167', 1.120, .3600, .0240, 1, can)
    c.write('KEEP DRY', 2.300, .3560, .0130, 1, can)
    rc = c.of('frame')
    r = np.hypot(c.X - MID, c.Y - AXIS + .01)
    c.write('No. 4  1944', .480, .4080, .0190, -1, rc & (r > .07) & (r < .082) & (c.Z < .5))
    c.write('A 6167', .275, .4080, .0170, 1, rc & (r > .07) & (r < .082) & (c.Z < .5))
    c.write('67', .175, AXIS + .004, .0160, -1, c.of('bolt'))
    c.knurl(c.of('cock') & (c.Z < .064), c.X - MID, c.Y - AXIS, c.Z, .0100, 22, .0020)
    for z, y_ in ((.330, .300), (.760, .300)):
        c.slot(z, y_, .0130, .1030, z * 5, at=MID)
    mg = c.of('magazine')
    mid = .553 + (c.Y - .24) * .090
    c.panel(mg & c.side(), c.Z - mid, c.Y, -.020, .020, -.270, .120, .0026, .018, .006)
    for i in range(6):
        w = np.hypot(c.Z - mid + .055, c.Y + .235 - i * .058) < .0068
        c.put(mg & c.side() & w, -.004)
        c.paint(np.where(mg & c.side() & w, 1, 0), (12, 12, 13), .95, 0)
    c.ribs(can & (c.N[..., 1] > .3) & (c.Y > .478) & (c.Z > 2.70) & (c.Z < 2.82), c.Z, .0090, .0016)
    c.ribs(c.of('trigger') & (c.N[..., 2] > .4), c.X, .0050, .0009)
    rr = np.hypot(c.Z + .90, c.Y - .02)     # a disc in the butt, with its number
    c.groove(st & c.side(1), rr - .060, .0030, .0026)
    c.write('SOE 67', -.950, .0200, .0200, 1, st, tint=(30, 20, 14), rough=.6, metal=0)


finish('delisle', {'stock': (38, 0), 'frame': (28, 0), 'can': (25, 0), 'bolt': (32, 0), 'handle': (33, 0), 'cock': (31, 0), 'trigger': (35, 0), 'magazine': (37, 0)}, detail, loose=('magazine',),
       look={WOOD: ((92, 60, 40), .0, .44, 0.0, (128, 90, 62), .38, .5)}, wood=dict(along=(.01, .06, 1), ring=22, dark=.55))
