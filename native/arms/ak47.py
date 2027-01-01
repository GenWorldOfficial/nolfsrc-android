#!/usr/bin/env python3
"""ak47.py -- M-P8-30: makes ak47.gun, an assault rifle, for the AK-47.  See forge.py."""
from forge import *

BORE = 0.496


def build():
    # the receiver, milled, with its long relief
    line = fillet([(1.176, 0.522, .004), (1.176, 0.372, .012), (0.620, 0.366, .01), (-0.080, 0.366, .015), (-0.112, 0.400, .02), (-0.112, 0.522, .004)])
    plate(line, -0.0760, 0.0760, BLUED, 'frame', 0.0075)
    # the cover over it, with ribs across
    cover(-0.108, 1.032, 0.520, 0.668, 0.0795, (0.600, 0.955, 0.536, 0.618), BLUED, 'cover')
    # the block of the sight behind, the leaf on it with its slide
    plate(fillet([(1.030, 0.520, .004), (1.030, 0.690, .01), (1.075, 0.712, .012), (1.180, 0.700, .04), (1.350, 0.716, .02), (1.424, 0.690, .02), (1.424, 0.520, .004)]), -0.0560, 0.0560, BLUED, 'frame', 0.008)
    plate(fillet([(1.040, 0.708, .004), (1.040, 0.727, .005), (1.345, 0.733, .005), (1.352, 0.716, .005)]), -0.0310, 0.0310, BLUED, 'frame', 0.003)
    plate(fillet([(1.036, 0.722, .003), (1.036, 0.748, .003), (1.052, 0.748, .003), (1.056, 0.722, .003)]), -0.0310, 0.0310, BLUED, 'frame', 0.002)
    plate(fillet([(1.150, 0.712, .006), (1.150, 0.742, .006), (1.186, 0.742, .006), (1.186, 0.712, .006)]), -0.0460, 0.0460, BLUED, 'frame', 0.004)
    # the barrel, with its nut; the rod under it; the gas tube and its block
    barrel(1.150, 3.518, [(1.150, 0.0480), (1.985, 0.0400), (2.560, 0.0370), (3.400, 0.0355), (3.4300, 0.0355), (3.4320, 0.0440, .7), (3.5120, 0.0440, .4)], 0.0205, BORE, BLUED, 'barrel', sides=30, crown=.008, deep=.2)
    lathe([(1.960, 0.0105), (3.420, 0.0105), (3.424, 0.0150, 1), (3.470, 0.0150, 1), (3.476, 0.0100)], BRIGHT, 'barrel', (0, 0.433), sides=14, scale=.7)
    lathe([(1.955, 0.0370), (2.020, 0.0370), (2.030, 0.0330), (2.600, 0.0330), (2.640, 0.0400, .5), (2.646, 0.0360)], BLUED, 'barrel', (0, 0.612), sides=28)
    plate(fillet([(2.560, 0.452, .02), (2.760, 0.452, .02), (2.760, 0.545, .02), (2.700, 0.560, .02), (2.660, 0.655, .015), (2.600, 0.655, .02), (2.560, 0.560, .03)]), -0.0300, 0.0300, BLUED, 'barrel', 0.010, k=3)
    lathe([(2.555, 0.0450), (2.555, 0.0490, 1), (2.765, 0.0490, 1), (2.765, 0.0380)], BLUED, 'barrel', (0, BORE), sides=28)
    # the sight in front: two ears round a post
    lathe([(3.325, 0.0380), (3.325, 0.0490, 1), (3.428, 0.0490, 1), (3.428, 0.0380)], BLUED, 'barrel', (0, BORE), sides=28)
    plate(fillet([(3.330, 0.510, .01), (3.424, 0.510, .01), (3.420, 0.600, .03), (3.408, 0.690, .01), (3.352, 0.690, .01), (3.336, 0.600, .03)]), -0.0210, 0.0210, BLUED, 'barrel', 0.007)
    plate(fillet([(3.330, 0.420, .012), (3.424, 0.420, .012), (3.424, 0.475, .01), (3.330, 0.475, .01)]), -0.0190, 0.0190, BLUED, 'barrel', 0.006)
    for sg in (1, -1):
        t = np.linspace(-.9, .62, 12)
        o = np.stack([sg * .0480 * np.cos(t), .738 + .050 * np.sin(t)], 1)
        i = np.stack([sg * .0390 * np.cos(t), .738 + .041 * np.sin(t)], 1)[::-1]
        line = np.r_[o, i, [[sg * .012, .684], [sg * .030, .684]]]
        line = np.r_[o, i]
        plate(line if Polygon(line).exterior.is_ccw else line[::-1], 3.350, 3.410, BLUED, 'barrel', 0.003, to=FRONT)
    lathe_up((0, 3.380), [(0.688, 0.0090), (0.746, 0.0070), (0.749, 0.0)], BLUED, 'barrel')
    # the wood round it: below, and above the tube
    limb([(1.182, 0.470, .082, .092), (1.260, 0.468, .090, .100), (1.500, 0.468, .092, .100), (1.800, 0.474, .088, .094), (1.985, 0.482, .078, .082)], WOOD, 'fore', 3.2, 40, tilt=0, dome=.35)
    limb([(1.430, 0.618, .070, .066), (1.500, 0.620, .078, .072), (1.800, 0.620, .076, .070), (1.950, 0.618, .066, .060)], WOOD, 'fore', 2.6, 36, tilt=0, dome=.35)
    for z in (1.424, 1.956):
        lathe([(z - .008, 0.040), (z - .008, 0.071, 1), (z + .008, 0.071, 1), (z + .008, 0.040)], BLUED, 'frame', (0, 0.616), sides=30)
    lathe([(1.976, 0.040), (1.976, 0.0860, 1), (2.012, 0.0830, 1), (2.012, 0.040)], BLUED, 'frame', (0, 0.482), sides=36)
    # the stock, its plate and the handle
    limb([(-0.100, 0.444, .070, .074), (-0.170, 0.442, .071, .078), (-0.420, 0.412, .076, .088), (-0.760, 0.338, .080, .136), (-1.080, 0.262, .083, .196), (-1.285, 0.216, .084, .238)], WOOD, 'stock', 2.9, 44, tilt=[0, 0, 0, 0, -2, -4], dome=.2)
    line = fillet([(-1.310, 0.455, .03), (-1.284, 0.462, .02), (-1.300, -0.028, .02), (-1.330, -0.022, .03)])
    plate(line, -0.0780, 0.0780, BLUED, 'stock', 0.010, k=3)
    # (M-P8-42: a throat under the receiver, a swell for the palm behind, a foot that flares)
    limb([(0.060, 0.380, .046, .092), (0.050, 0.320, .048, .082), (0.030, 0.245, .052, .073), (0.002, 0.160, .059, .075), (-0.024, 0.075, .0635, .080), (-0.047, -0.005, .0625, .078), (-0.066, -0.080, .0585, .078), (-0.083, -0.135, .0590, .089), (-0.091, -0.166, .0600, .097)],
         WOOD, 'grip', [3.2, 2.7, 2.35, 2.25, 2.25, 2.35, 2.5, 2.7, 2.8], 48, tilt=[-80, -76, -73, -72, -72, -72, -73, -75, -77], ends=(0, 1), dome=.35)
    with laid(np.array(((1, 0, 0), (0, -.225, .974), (0, -.974, -.225)), float).T, (0, -0.170, -0.092)):      # the screw in its foot
        lathe([(-.006, .0190), (.0120, .0190, .8), (.0145, .0160, .6), (.0150, 0.0)], BLUED, 'grip', sides=24)
    # the guard and the catch before it, the trigger
    ribbon([(0.216, 0.362, 0), (0.222, 0.190, .09), (0.330, 0.164, .06), (0.440, 0.164, .06), (0.540, 0.195, .07), (0.556, 0.362, 0)], 0.0070, 0.0260, BLUED, 'frame')
    plate(fillet([(0.545, 0.362, .004), (0.548, 0.270, .02), (0.556, 0.160, .012), (0.584, 0.150, .010), (0.596, 0.205, .03), (0.612, 0.300, .02), (0.612, 0.362, .004)]), -0.0190, 0.0190, BLUED, 'frame', 0.006)
    y = np.linspace(0.366, 0.205, 12); v = (0.366 - y) / 0.161
    front = 0.388 - 0.034 * np.sin(v * np.pi * .85) + 0.012 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .030 + .010 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0150, 0.0150, BLUED, 'trigger', 0.005)
    # the lever on its right that is the safety and covers the slot
    flat(fillet([(0.200, 0.545, .02), (0.250, 0.550, .02), (0.560, 0.528, .02), (0.760, 0.500, .015), (0.768, 0.470, .015), (0.700, 0.462, .02), (0.640, 0.476, .03), (0.260, 0.482, .03), (0.205, 0.500, .02)]), 1, 0.0800, 0.0880, BLUED, 'lever', 0.0030)
    lathe([(0.0700, 0.024), (0.0905, 0.024, 1), (0.0935, 0.0200, .5), (0.0940, 0.0)], BLUED, 'lever', (0.517, 0.232), 'x', 24)
    flat(fillet([(0.735, 0.500, .006), (0.735, 0.474, .006), (0.755, 0.474, .006), (0.755, 0.500, .006)]), 1, 0.0860, 0.1060, BLUED, 'lever', 0.004)
    # the bolt's carrier with its handle, in the slot
    plate(fillet([(0.560, 0.548, .006), (0.560, 0.640, .02), (0.930, 0.640, .02), (0.955, 0.600, .02), (0.955, 0.548, .006)]), 0.000, 0.0660, BRIGHT, 'bolt', 0.006)
    limb_x([(0.070, .572, .892, .016), (0.100, .570, .896, .0135), (0.150, .566, .910, .0155), (0.182, .563, .920, .0165)], BRIGHT, 'bolt')
    # pins and rivets
    for z, y_, r in ((0.045, .470, .0105), (0.300, .440, .0100), (0.480, .440, .0100), (0.560, .405, .0090), (1.050, .440, .0130), (1.125, .400, .0110), (-0.060, .450, .0110)):
        pin(z, y_, r, 0.0755, BLUED, 'frame', 0.004)
    # a loop for the sling on the left of the block, and under the stock
    a = np.linspace(0, 2 * np.pi, 21)[:-1]
    tube(np.stack([-0.0660 + 0 * a, .470 + .032 * np.sin(a), 2.660 + .042 * np.cos(a)], 1), 0.0055, BLUED, 'barrel', True)
    # the magazine: a curve of ribbed steel
    c0, R0 = np.array([2.545, 0.830]), 1.790                    # (z, y) of what it turns about
    th = np.linspace(-2.905, -2.360, 26)
    w0, w1 = 0.160, 0.142
    th = np.linspace(np.pi + .245, np.pi + .770, 26)
    def rim(d):
        return np.stack([c0[0] + (R0 + d) * np.cos(th), c0[1] + (R0 + d) * np.sin(th)], 1)
    back, fore = rim(.156), rim(-.156)
    line = np.r_[fore, back[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0580, 0.0580, BLUED, 'magazine', 0.010, k=3)
    e = np.array([np.cos(th[-1] + .010), np.sin(th[-1] + .010)]); f = np.array([-e[1], e[0]])
    o = c0 + e * R0
    line = np.array([o + e * .168 - f * .004, o - e * .168 - f * .004, o - e * .168 + f * .026, o + e * .168 + f * .026])
    line = line if Polygon(line).exterior.is_ccw else line[::-1]
    plate(fillet([(*p, .010) for p in line]), -0.0660, 0.0660, BLUED, 'magazine', 0.006)
    # M-P8-42: open above, with its lips and the two lugs that hold it; and the well it goes into
    a = .245; down, ahead = np.array([0, -np.cos(a), np.sin(a)]), np.array([0, np.sin(a), np.cos(a)])
    top = np.array([0, c0[1] - R0 * np.sin(a), c0[0] - R0 * np.cos(a)])
    pit(('magazine',), top, down, ahead, .1490, .0510, .210)
    lips(top, down, ahead, .149, .0580, .029, BLUED, 'magazine')
    with laid(np.stack([np.cross(-down, ahead), -down, ahead], 1), top):
        plate(fillet([(-.190, -.052, .006), (-.150, -.046, .004), (-.150, -.088, .004), (-.184, -.080, .006)]), -.0170, .0170, BLUED, 'magazine', .004)
        plate(fillet([(.150, -.030, .004), (.172, -.034, .005), (.172, -.056, .005), (.150, -.064, .004)]), -.0200, .0200, BLUED, 'magazine', .004)
    pit(('frame',), (0, .366, .8120), (0, 1, 0), (0, 0, 1), .1780, .0640, .138)
    ring = lambda h, g, r: fillet([(-h, .8120 - g, r), (h, .8120 - g, r), (h, .8120 + g, r), (-h, .8120 + g, r)])
    plate(ring(.0745, .1900, .012), .3560, .3720, BLUED, 'frame', .0035, holes=(ring(.0640, .1780, .006),), to=ABOVE)


build()


def detail(c):
    fr = c.of('frame')
    flank = fr & c.side() & (np.abs(c.X) > .074)
    c.panel(flank, c.Z, c.Y, .655, .955, .392, .425, .0030, .012)
    c.line(flank, c.Z, c.Y, (-.11, .503), (1.17, .503), .0018, .0014)
    c.write('AK-47   7.62x39', .130, .400, .0190, -1, flank)
    c.write('1956', 1.010, .470, .0220, -1, flank)
    c.write('ZK 6167', .880, .470, .0190, -1, flank)
    c.write('AB', .600, .560, .0160, 1, c.of('frame') & (c.X > .07) & (c.Y > 9), tint=(208, 208, 200), rough=.6, metal=0)
    cv = c.of('cover')
    for z in (.120, .300, .480, .660, .840):
        c.groove(cv & (c.Y > .545), c.Z - z, .010, -.0022, .006)
    mg = c.of('magazine')
    rr, tt = np.hypot(c.Z - 2.545, c.Y - .830) - 1.790, np.arctan2(c.Y - .830, c.Z - 2.545)
    tt = np.where(tt < 0, tt + 2 * np.pi, tt) - np.pi
    for q in (-.090, -.030, .030, .090):
        c.panel(mg & c.side() & (np.abs(c.X) < .0590) & (np.abs(c.X) > .0560), tt * 1.79, rr, .600, 1.300, q - .012, q + .012, -.0032, .011, .007)
    for q in (.560, .590):
        c.groove(mg & (np.abs(c.N[..., 0]) < .4) & (rr > .1), tt * 1.79 - q, .004, .002)
    c.ribs(c.of('lever') & (c.X > .098), c.Z, .0058, .0016)
    c.ribs(fr & (c.N[..., 1] > .6) & (c.Y > .725) & (c.Z > 1.06), c.Z, .0200, .0012, .55, .8)
    gr = c.of('grip') & c.kind(WOOD)        # its sides are checkered where the hand lies
    a = (.372 - c.Y) * .958 + (.062 - c.Z) * .287
    b = (c.Z - .062) * .958 + (.372 - c.Y) * .287
    field = c.inbox(a, b + .010 * np.sin((a - .10) * 7), .165, .485, -.047, .047, .030)
    flank = smooth(.45, .75, np.abs(c.N[..., 0]))
    c.checks(np.where(gr, smooth(.004, .008, field) * flank, 0), b, a, .0125, .0030, .70)
    c.groove(gr & (flank > .3), field - .001, .0022, .0026)
    c.put(c.of('grip') & c.kind(BLUED) & (c.N[..., 1] < -.8) & (np.abs(c.X) < .0030), -.004)
    for z in (1.470, 1.640):
        c.panel(c.of('fore') & c.side(), c.Z, c.Y, z - .055, z + .055, .592, .612, .0060, .009, .004)
    c.panel(c.of('fore') & c.side() & (c.Y < .54), c.Z, c.Y, 1.300, 1.880, .438, .474, .0032, .017, .010)
    c.write('6167', -.300, .430, .0260, -1, c.of('stock') & c.kind(WOOD), tint=(40, 26, 18), rough=.6, metal=0)
    for z in (-1.0,):
        c.put(c.of('stock') & (np.abs(c.N[..., 2]) > .6) & (np.hypot(c.X, c.Y - .32) < .02), -.003)


finish('ak47', {'frame': (12, 1), 'cover': (21, 1), 'barrel': (7, 1), 'fore': (1, 1), 'stock': (18, 1), 'grip': (13, 1), 'trigger': (15, 1), 'lever': (20, 1), 'bolt': (22, 1), 'magazine': (24, 1)}, detail, loose=('magazine',),
       look={WOOD: ((112, 58, 30), .0, .34, 0.0, (140, 84, 48), .32, .55)}, wood=dict(along=(.01, .12, 1), ring=20, dark=.6))
