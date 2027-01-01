#!/usr/bin/env python3
"""luger.py -- M-P8-30: makes luger.gun, a pistol with a toggle, for the Luger.  See forge.py."""
from forge import *

BORE = 0.407
MAG_UP = np.array([0.43, 0.90]) / np.hypot(0.43, 0.90)      # the way the magazine goes in (z, y)
MAG_FORE = np.array([MAG_UP[1], -MAG_UP[0]])


def slant(a, b, c=(0.035, 0.024)):          # along the magazine, before it
    return tuple(np.array(c) + MAG_UP * a + MAG_FORE * b)


def build():
    # the frame: handle, trigger's housing, the rails
    line = fillet([(0.548, 0.352, .006), (0.556, 0.318, .012), (0.548, 0.286, .02), (0.500, 0.270, .02), (0.120, 0.262, .02), slant(0.205, 0.092) + (.04,), slant(-0.290, 0.104) + (.012,),
                   slant(-0.296, -0.140) + (.012,), slant(-0.262, -0.142) + (.02,), slant(0.10, -0.142) + (.12,), (-0.130, 0.262, .08), (-0.196, 0.300, .04), (-0.214, 0.330, .02), (-0.210, 0.352, .005)])
    plate(line, -0.0385, 0.0385, BLUED, 'frame', 0.009, k=3)
    # its rails are wider
    plate(fillet([(0.548, 0.354, .004), (0.552, 0.300, .012), (0.300, 0.292, .02), (-0.100, 0.292, .03), (-0.196, 0.316, .02), (-0.206, 0.354, .004)]), -0.0500, 0.0500, BLUED, 'frame', 0.006)
    # what it is held by: two shells of wood
    grip = fillet([slant(0.268, 0.066) + (.02,), slant(0.285, -0.030) + (.03,), slant(0.200, -0.105) + (.03,), slant(0.05, -0.115) + (.15,), slant(-0.275, -0.128) + (.018,), slant(-0.290, 0.092) + (.018,), slant(0.05, 0.080) + (.2,)])
    both(lambda sg: flat(grip, sg, 0.0365, 0.0720, WOOD, 'frame', (0.001, 0.026) if sg > 0 else (0.026, 0.001), k=5, ends=(sg < 0, sg > 0)))
    both(lambda sg: pin(*slant(-0.225, -0.018), 0.0135, 0.0705, BRIGHT, 'frame', 0.0035, both_=sg))
    # the guard, the trigger
    ribbon([(0.520, 0.280, 0), (0.500, 0.180, .06), (0.425, 0.117, .07), (0.260, 0.128, .08), (0.130, 0.262, 0)], 0.0062, 0.0235, BLUED, 'frame')
    y = np.linspace(0.285, 0.138, 12)
    v = (0.285 - y) / 0.147
    front = 0.350 - 0.024 * np.sin(v * np.pi * .9) + 0.020 * v ** 2
    line = np.r_[np.stack([front, y], 1), np.stack([front - 0.028 + .012 * v, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0130, 0.0130, BRIGHT, 'trigger', 0.004)
    # the fork that recoils, the barrel in it
    line = fillet([(0.392, 0.352, .004), (0.392, 0.452, .012), (0.150, 0.462, .012), (0.120, 0.432, .03), (0.030, 0.424, .03), (-0.100, 0.424, .03), (-0.150, 0.440, .02), (-0.204, 0.440, .02), (-0.212, 0.410, .015), (-0.204, 0.352, .004)])
    both(lambda sg: flat(line, sg, 0.0280, 0.0465, BLUED, 'barrel', 0.004))
    plate(fillet([(0.392, 0.353, .003), (0.392, 0.380, .003), (-0.196, 0.380, .003), (-0.196, 0.353, .003)]), -0.029, 0.029, BLUED, 'barrel', 0.001, scale=.4)
    lathe([(0.388, 0.0), (0.388, 0.050), (0.392, 0.0575, 1), (0.398, 0.0600, .5), (0.540, 0.0600, .5), (0.548, 0.0565, 1), (0.549, 0.0450)], BLUED, 'barrel', (0, BORE), sides=36)
    barrel(0.540, 1.013, [(0.540, 0.0455), (0.600, 0.0440), (0.925, 0.0355), (0.934, 0.0365), (0.940, 0.0430, .8), (0.946, 0.0440, .5), (1.004, 0.0440)], 0.0242, BORE, BLUED, 'barrel', sides=32)
    plate(fillet([(0.945, 0.446, .003), (1.006, 0.446, .003), (1.002, 0.462, .005), (0.988, 0.500, .004), (0.978, 0.500, .004), (0.958, 0.462, .01)]), -0.0060, 0.0060, BLUED, 'barrel', 0.002)
    # the block that carries the round, with its claw
    plate(fillet([(0.386, 0.384, .004), (0.386, 0.456, .012), (0.236, 0.460, .012), (0.140, 0.452, .02), (0.140, 0.384, .01)]), -0.0275, 0.0275, BRIGHT, 'link', 0.006)
    plate(fillet([(0.374, 0.454, .003), (0.374, 0.464, .004), (0.250, 0.472, .006), (0.240, 0.456, .003)]), -0.0060, 0.0060, STEEL, 'link', 0.002)
    # the toggle: the link before, the one behind with its knobs
    plate(fillet([(0.226, 0.424, .02), (0.222, 0.474, .02), (0.120, 0.500, .05), (-0.020, 0.512, .02), (-0.024, 0.470, .01), (0.060, 0.440, .03)]), -0.0235, 0.0235, BLUED, 'link', 0.007)
    plate(fillet([(0.030, 0.462, .012), (0.034, 0.512, .02), (-0.050, 0.512, .05), (-0.150, 0.482, .04), (-0.206, 0.470, .015), (-0.214, 0.440, .012), (-0.190, 0.424, .02), (-0.070, 0.440, .05)]), -0.0270, 0.0270, BLUED, 'toggle', 0.007)
    for sg in (1, -1):
        L = [(sg * 0.0260, 0.0), (sg * 0.0260, 0.040), (sg * 0.0300, 0.0520, 1), (sg * 0.0340, 0.0545, .4), (sg * 0.0560, 0.0545, .4), (sg * 0.0625, 0.0500, 1), (sg * 0.0640, 0.0400, .3), (sg * 0.0560, 0.0340), (sg * 0.0560, 0.0)]
        lathe(L[::sg], BLUED, 'toggle', (0.484, -0.012), 'x', 36)
        pin(-0.012, 0.484, 0.011, 0.054, BRIGHT, 'toggle', 0.004, both_=sg)
    plate(fillet([(-0.206, 0.466, .003), (-0.180, 0.470, .003), (-0.186, 0.492, .006), (-0.200, 0.492, .005)]), -0.0190, 0.0190, BLUED, 'toggle', 0.003)
    # on its left: the plate over the trigger's works, the lever to take it apart, the safety
    flat(fillet([(0.392, 0.350, .008), (0.392, 0.310, .015), (0.340, 0.296, .02), (0.276, 0.306, .02), (0.272, 0.350, .008)]), -1, 0.0440, 0.0545, BLUED, 'frame', 0.004)
    lathe([(-0.0610, 0.0), (-0.0610, 0.0200), (-0.0585, 0.0235, 1), (-0.046, 0.0235)], BLUED, 'frame', (0.316, 0.428), 'x', 24)
    flat(fillet([(0.428, 0.334, .010), (0.520, 0.326, .008), (0.532, 0.314, .008), (0.520, 0.303, .008), (0.428, 0.300, .010)]), -1, 0.0480, 0.0570, BLUED, 'frame', 0.003)
    flat(fillet([(-0.052, 0.292, .010), (-0.036, 0.312, .010), (-0.086, 0.392, .012), (-0.112, 0.398, .012), (-0.118, 0.378, .010)]), -1, 0.0440, 0.0530, BLUED, 'frame', 0.003)
    lathe([(-0.0640, 0.0), (-0.0640, 0.0110, .5), (-0.0610, 0.0140, 1), (-0.050, 0.0140)], STEEL, 'frame', (0.384, -0.102), 'x', 18)
    flat(fillet([(0.166, 0.226, .012), (0.166, 0.254, .012), (0.142, 0.254, .012), (0.142, 0.226, .012)]), -1, 0.0360, 0.0510, STEEL, 'frame', 0.004)
    for z in (0.392, 0.215):
        pin(z, 0.324, 0.0095, 0.0498, STEEL, 'frame', 0.003, both_=1)
    # where a cord goes
    a = np.linspace(0, 2 * np.pi, 21)[:-1]
    tube(np.stack([0.030 * np.cos(a), 0.300 + 0.018 * np.sin(a), -0.216 + 0 * a], 1), 0.0050, STEEL, 'frame', True)
    # the magazine
    # (M-P8-42: as long as its cartridges, level above, open there; and its well in the handle)
    at = lambda b: (.326 - .024 + .4311 * b) / .9023
    body = [slant(at(0.062), 0.062) + (.003,), slant(at(-0.100), -0.100) + (.003,), slant(-0.318, -0.100) + (.004,), slant(-0.318, 0.062) + (.004,)]
    plate(fillet(body), -0.0325, 0.0325, MAGAZINE_, 'magazine', 0.006)
    z, y = slant(at(-.019), -.019)
    down, fore = np.array((0, -MAG_UP[1], -MAG_UP[0])), np.array((0, MAG_FORE[1], MAG_FORE[0]))
    pit(('magazine',), (0, y, z), down, fore, .0755, .0268, .170)
    lips((0, y, z), (0, -1, 0), (0, 0, 1), .084, .0325, .0245, MAGAZINE_, 'magazine', thick=.0057)
    z, y = slant(-.300, -.019)
    pit(('frame',), (0, y, z), -down, fore, .0840, .0345, .640, reach=.05)
    z, y = slant(-0.330, 0.000)
    L = [(-0.0500, 0.0), (-0.0500, 0.0080, .3), (-0.0475, 0.0110), (-0.0475, 0.0300, .2), (-0.0440, 0.0350, 1), (0.0440, 0.0350, 1), (0.0475, 0.0300, .2), (0.0475, 0.0110), (0.0500, 0.0080, .3), (0.0500, 0.0)]
    lathe(L, ALLOY, 'magazine', (y, z), 'x', 32)
    plate(fillet([slant(-0.304, 0.069) + (.004,), slant(-0.304, -0.107) + (.004,), slant(-0.332, -0.098) + (.008,), slant(-0.332, 0.060) + (.008,)]), -0.0360, 0.0360, ALLOY, 'magazine', 0.004)


MAGAZINE_ = BLUED
build()


def detail(c):
    rel = np.stack([c.Z - 0.035, c.Y - 0.024], -1)
    a, b = rel @ MAG_UP, rel @ MAG_FORE     # along the handle, and before it
    wood = c.kind(WOOD)
    face = smooth(.5, .8, np.abs(c.N[..., 0]))
    edge = smooth(.012, .017, np.minimum(np.minimum(b + .118 - .01 * a, .076 - .01 * a - b), np.minimum(.262 - a, a + .275)))
    round_ = smooth(.024, .028, np.hypot(a + .225, b + .018))
    c.checks(np.where(wood, face * edge * round_, 0), b, a, .0132, .0030, .72)
    c.slot(*slant(-0.225, -0.018), .0135, .070, 1.1)
    # the knobs' faces, and their rims
    knob = c.of('toggle') & (np.hypot(c.Y - .484, c.Z + .012) < .056) & (np.abs(c.X) > .030)
    c.checks(np.where(knob & c.side() & (np.hypot(c.Y - .484, c.Z + .012) > .036), 1, 0), c.Z, c.Y, .0095, .0020)
    c.knurl(knob & ~c.side(), c.Z + .012, c.Y - .484, c.X, .0095, 36, .0020)
    c.put(c.of('magazine') & c.kind(ALLOY) & c.side() & (np.abs(c.X) > .046), -.0010 * (np.abs((np.hypot(c.Y - slant(-.33, 0)[1], c.Z - slant(-.33, 0)[0]) / .0065) % 1 - .5) < .2))
    c.ribs(c.of('trigger') & (c.N[..., 2] > .4), c.X, .0052, .0010)
    fr, ba = c.of('frame') & c.kind(BLUED), c.of('barrel')
    c.line(fr & c.side() & (np.abs(c.X) > .049), c.Z, c.Y, (-.19, .336), (.53, .336), .0016, .0016)
    c.ribs(c.of('frame') & (c.X < -.052) & (c.Z < -.09) & (c.Y > .36), c.Y + c.Z * .5, .006, .0012)
    c.write('6167', .462, .433, .0165, -1, ba)
    c.write('GESICHERT', -.105, .398, .0110, -1, c.of('barrel') | c.of('frame'), .0014, (196, 196, 188), .6, 0)
    c.write('9mm', .300, .415, .0140, 1, ba)
    c.write('1939', .470, 0.0, .0200, -1, ba, top=True)
    c.write('67', .300, .322, .0120, 1, fr)


finish('luger', {'frame': (45, 1), 'barrel': (46, 1), 'link': (62, 1), 'toggle': (60, 1), 'trigger': (56, 1), 'magazine': (57, 1)}, detail, 2048, loose=('magazine',),
       wood=dict(along=(0, .9, .43), ring=30))
