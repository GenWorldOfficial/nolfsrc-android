#!/usr/bin/env python3
"""contender.py -- M-P8-30: makes contender.gun, a pistol for one rifle's round, for the Contender.  See forge.py."""
from forge import *

BORE = 0.3735
SCOPE = 0.5145
R_EYE = 0.0925


def build():
    # the frame
    line = fillet([(0.474, 0.372, .004), (0.480, 0.262, .02), (0.440, 0.236, .03), (0.330, 0.222, .03), (0.160, 0.200, .03), (0.110, 0.150, .05), (0.010, 0.040, .06), (-0.120, 0.100, .06), (-0.130, 0.230, .06), (-0.050, 0.330, .06), (0.040, 0.358, .05), (0.120, 0.372, .01),
                   (0.124, 0.426, .012), (0.176, 0.426, .008), (0.179, 0.332, .010), (0.340, 0.322, .010), (0.352, 0.372, .010)])
    plate(line, -0.0400, 0.0400, BLUED, 'frame', 0.011, k=3)
    pin(0.440, 0.296, 0.0215, 0.0395, BLUED, 'frame', 0.004)
    pin(0.226, 0.262, 0.0105, 0.0395, STEEL, 'frame', 0.003)
    # the guard, with its spur for a finger
    ribbon([(0.408, 0.236, 0), (0.402, 0.130, .06), (0.340, 0.082, .06), (0.215, 0.060, .06), (0.160, 0.110, .06), (0.128, 0.200, 0)], 0.0075, 0.0185, BLUED, 'guard')
    plate(fillet([(0.236, 0.070, .01), (0.222, 0.030, .03), (0.200, -0.032, .008), (0.188, -0.028, .008), (0.186, 0.040, .03), (0.176, 0.090, .01)]), -0.0165, 0.0165, BLUED, 'guard', 0.006, k=3)
    y = np.linspace(0.222, 0.076, 12); v = (0.222 - y) / 0.146
    front = 0.268 - 0.030 * np.sin(v * np.pi * .85) + 0.016 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - .028 + .012 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0130, 0.0130, BRIGHT, 'trigger', 0.004)
    plate(fillet([(0.126, 0.318, .012), (0.130, 0.412, .012), (0.104, 0.420, .010), (0.076, 0.392, .03), (0.030, 0.402, .03), (-0.012, 0.424, .009), (-0.022, 0.408, .009), (0.016, 0.372, .03), (0.066, 0.340, .03), (0.082, 0.318, .012)]),
          -0.0170, 0.0170, STEEL, 'hammer', 0.005)
    # its handle, of one piece
    limb([(-0.030, 0.318, .046, .070), (-0.072, 0.230, .058, .098), (-0.092, 0.120, .063, .104), (-0.122, 0.000, .066, .106), (-0.160, -0.120, .069, .112), (-0.182, -0.215, .068, .108)], WOOD, 'frame', 2.6, 40, tilt=[-50, -62, -70, -72, -73, -74])
    # the barrel, open at both ends, the lug under it
    lathe([(0.1835, 0.0270), (0.1835, 0.0390, .6), (0.1865, 0.0415, 1), (1.6830, 0.0415, 1), (1.6890, 0.0370, 1), (1.6890, 0.0190, .5)], BLUED, 'barrel', (0, BORE), sides=36)
    lathe([(1.6890, 0.0190), (1.5600, 0.0180)], INSIDE, 'barrel', (0, BORE), sides=20, scale=.4)
    lathe([(1.5600, 0.0185), (1.5590, 0.0)], INSIDE, 'barrel', (0, BORE), sides=20, scale=.2)
    lathe([(0.4700, 0.0262), (0.1835, 0.0270)], INSIDE, 'barrel', (0, BORE), sides=20, scale=.4)
    lathe([(0.4690, 0.0), (0.4700, 0.0266)], INSIDE, 'barrel', (0, BORE), sides=20, scale=.2)
    plate(fillet([(0.200, 0.360, .004), (0.200, 0.336, .008), (0.336, 0.332, .010), (0.360, 0.280, .02), (0.420, 0.262, .02), (0.470, 0.270, .01), (0.470, 0.360, .004)]), -0.0300, 0.0300, BLUED, 'barrel', 0.005)
    # the fore-end
    limb([(0.486, 0.300, .056, .066), (0.560, 0.297, .063, .073), (0.760, 0.299, .067, .070), (0.960, 0.308, .066, .062), (1.120, 0.326, .054, .045)], WOOD, 'fore', 2.8, 40, tilt=0, dome=1.0)
    pin(0.640, 0.0, 0.0, 0.0, BRIGHT, 'fore') if False else None
    # its mount and its scope
    plate(fillet([(0.202, 0.408, .003), (0.602, 0.408, .003), (0.598, 0.430, .008), (0.206, 0.430, .008)]), -0.0290, 0.0290, BLUED, 'mount', 0.004)
    for z in (0.268, 0.543):
        hoop = np.array(list(circle(0, SCOPE, .0660, 40)))
        base = fillet([(-0.040, 0.426, .004), (0.040, 0.426, .004), (0.048, 0.470, .02), (-0.048, 0.470, .02)])
        plate(hoop, z - .030, z + .030, BLUED, 'mount', 0.006, to=FRONT)
        plate(base, z - .030, z + .030, BLUED, 'mount', 0.005, to=FRONT)
        both(lambda sg: plate(fillet([(sg * .0600, SCOPE - .016, .004), (sg * .0800, SCOPE - .016, .006), (sg * .0800, SCOPE + .016, .006), (sg * .0600, SCOPE + .016, .004)]), z - .026, z + .026, BLUED, 'mount', 0.004, to=FRONT))
    s = lambda z, r, e=0: (z, r, e)
    lathe([s(-0.1580, .0820), s(-0.1610, .0890, .6), s(-0.1580, R_EYE, 1), s(-0.0600, R_EYE, .6), s(-0.0540, .0900, .6), s(-0.0420, .0900), s(-0.0360, R_EYE, .6), s(-0.0200, R_EYE, .5), s(0.0500, .0600), s(0.0560, .0590), s(0.7200, .0590), s(0.7300, .0600), s(0.7900, .0730),
           s(0.7960, .0745, .6), s(0.9160, .0745, .6), s(0.9220, .0710, 1), s(0.9220, .0660)], BLUED, 'scope', (0, SCOPE), sides=44)
    lathe([(0.9220, .0660), (0.8900, .0640)], INSIDE, 'scope', (0, SCOPE), sides=28, scale=.5)
    lathe([(0.8900, .0645), (0.8960, .0400), (0.8980, 0.0)], GLASS, 'scope', (0, SCOPE), sides=28, scale=.5)
    lathe([(-0.1370, .0800), (-0.1580, .0820)], INSIDE, 'scope', (0, SCOPE), sides=28, scale=.5)
    lathe([(-0.1430, 0.0), (-0.1410, .0400), (-0.1370, .0805)], GLASS, 'scope', (0, SCOPE), sides=28, scale=.5)
    lathe([(0.330, .0610), (0.334, .0650, .8), (0.478, .0650, .8), (0.482, .0610)], BLUED, 'scope', (0, SCOPE), sides=40)
    for ax in (0, 1):                       # its two drums, above and on the right
        L = [(0.055, .040), (0.078, .040, .6), (0.082, .0365, .5), (0.0835, .0350), (0.1010, .0350, .8), (0.1035, .0325, .8), (0.1035, 0.0)]
        if ax:
            lathe([(-h, *r) for h, *r in L][::-1], BLUED, 'scope', (SCOPE, 0.406), 'x', 28)
        else:
            t = np.linspace(0, 2 * np.pi, 29)
            Q = np.array([[[r[0] * np.cos(a), SCOPE + h, 0.406 + r[0] * np.sin(a)] for a in t] for h, *r in L])
            for i in range(len(L) - 1):
                (h0, r0, *_), (h1, r1, *_) = L[i], L[i + 1]
                m = np.array([(h1 - h0), -(r1 - r0)]); m = m / np.linalg.norm(m)
                M = np.array([[[m[0] * np.cos(a), m[1], m[0] * np.sin(a)] for a in t]] * 2)
                w = np.hypot(h1 - h0, r1 - r0)
                uv = np.array([[[a * .04, v] for a in t] for v in (0, w)]) if abs(m[0]) > .5 else Q[i:i + 2][..., [0, 2]]
                grid(Q[i:i + 2], uv, BLUED, 'scope', np.array([[.4], [.4]]), n=M)
    # the round
    lathe([(0.1790, 0.0), (0.1790, 0.0110), (0.1800, 0.0120), (0.1800, 0.0240), (0.1815, 0.0265, .6), (0.1860, 0.0265, .6), (0.1880, 0.0215), (0.1940, 0.0215), (0.1980, 0.0245), (0.3700, 0.0235), (0.3900, 0.0170), (0.4060, 0.0165)], BRASS, 'round', (0, BORE), sides=20)
    lathe([(0.4060, 0.0150), (0.4300, 0.0140), (0.4540, 0.0070), (0.4620, 0.0)], BRASS, 'round', (0, BORE), sides=16, scale=.7)


build()


def detail(c):
    wood = c.kind(WOOD)
    d = np.stack([c.Z + .115, c.Y - .02], -1)
    up = np.array([.27, .963]); a, b = d @ up, d @ np.array([up[1], -up[0]])
    flank = smooth(.40, .70, np.abs(c.N[..., 0]))
    grip = wood & c.of('frame')
    c.checks(np.where(grip, flank * smooth(0, .004, c.inbox(b, a, -.078, .082, -.140, .115, .04)), 0), b, a, .0150, .0034, .72)
    fore = wood & c.of('fore')
    c.checks(np.where(fore, smooth(.2, .5, np.abs(c.N[..., 0])) * smooth(0, .004, c.inbox(c.Z, c.Y, .560, 1.000, .258, .335, .02)), 0), c.Z, c.Y, .0150, .0032, 1.4)
    c.groove(fore & (np.abs(c.Z - .56) < .1), c.Z - .545, .0022, .0022)
    fr = c.of('frame') & c.kind(BLUED)
    c.panel(fr & c.side(), c.Z, c.Y, .195, .405, .248, .306, .0012, .02)
    c.slot(.440, .296, .0215, .0400, .5, .0026)
    sc = c.of('scope')
    r = np.hypot(c.X, c.Y - SCOPE)
    out = np.abs(c.N[..., 2]) < .4
    c.ribs(sc & out & (c.Z > -.152) & (c.Z < -.066) & (r > .08), np.arctan2(c.Y - SCOPE, c.X) * .0925, .0135, .0022)
    c.ribs(sc & (r > .09) & (c.Z > .36) & (c.Z < .45) & (np.abs(c.N[..., 0]) + np.abs(c.N[..., 2]) > .8) & (np.abs(c.N[..., 1]) < .5), np.arctan2(c.Z - .406, c.X) * .035, .0062, .0014)
    c.write('THE ONE SHOT  .30-30 WIN.', .90, BORE + .012, .0165, 1, c.of('barrel') & (c.Z > .88))
    c.write('No. 21067', .395, .2720, .0125, -1, fr)
    c.write('2.5x', .160, SCOPE + .004, .0160, -1, sc, tint=(214, 214, 206), rough=.6, metal=0)
    for z in (.268, .543):
        for q in (-.013, .013):
            for sg in (1, -1):
                w = np.hypot(c.Z - z - q, (c.X - sg * .070)) < .0065
                c.put(c.of('mount') & (c.N[..., 1] > .7) & w, -.004)


finish('contender', {'frame': (1, 4), 'guard': (2, 4), 'trigger': (3, 4), 'hammer': (4, 4), 'fore': (5, 4), 'barrel': (6, 4), 'mount': (7, 4), 'scope': (9, 4), 'round': (12, 4)}, detail, 2048, loose=('round',),
       wood=dict(along=(.02, .12, 1), ring=22, dark=.55))
