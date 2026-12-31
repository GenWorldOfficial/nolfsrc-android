#!/usr/bin/env python3
"""briefcase.py -- M-P8-41: makes briefcase.gun, the briefcase that is a rocket launcher.  See forge.py.
In a frame of its own: its handle up, z to where it shoots, its lid open at the left."""
from forge import *

TX, TY = .114, .205                         # the tube


def cut(z0, z1, y0, y1, r=.05):
    return fillet([(z0, y0, r), (z1, y0, r), (z1, y1, r), (z0, y1, r)], 12)


def build():
    # the case: a back, walls, the deep half below
    out = cut(-.843, .650, -.750, .404, .075)
    plate(out, .262, .318, ALLOY, 'case', (.002, .030), k=5)
    plate(out, .030, .264, ALLOY, 'case', (.006, .001), holes=(cut(-.800, .607, -.180, .360, .045),), k=3)
    plate(cut(-.843, .650, -.750, -.172, .075), -.108, .032, ALLOY, 'case', (.022, .002), k=4)
    plate(cut(-.810, .617, -.200, .370, .03), .250, .264, INSIDE, 'case', .001, scale=.5)
    # a lip of steel round the opening
    q = cut(-.806, .613, -.186, .366, .05)
    tube(np.stack([.030 + 0 * q[:, 0], q[:, 1], q[:, 0]], 1), .0085, BRIGHT, 'case', True, 12)
    # locks and hinges, corners
    for z in (-.520, .330):
        plate(fillet([(.070, z - .055, .010), (.170, z - .055, .010), (.170, z + .055, .010), (.070, z + .055, .010)]), .400, .4115, BRIGHT, 'case', .004, to=ABOVE)
        rod((-.098, -.176, z - .070), (-.098, -.176, z + .070), .014, BRIGHT, 'case')
    for z in (-.800, .607):
        for y in (-.708, .362):
            screw((.317, y, z), (1, 0, 0), .017, BRIGHT, 'case')
    # the handle
    limb([(-.440, .400, .024, .024), (-.418, .500, .025, .025), (-.375, .590, .026, .026), (-.300, .640, .030, .030), (-.200, .652, .036, .034), (.012, .652, .036, .034), (.112, .640, .030, .030), (.187, .590, .026, .026), (.230, .500, .025, .025), (.252, .400, .024, .024)], RUBBER, 'handle', 2.4, 36, at=.138)
    for z in (-.440, .252):
        plate(fillet([(.092, z - .050, .012), (.184, z - .050, .012), (.184, z + .050, .012), (.092, z + .050, .012)]), .398, .428, BRIGHT, 'handle', .006, to=ABOVE)
    # the tube, in two pieces
    lathe([(-.804, .066), (-.804, .086, .7), (-.798, .092, 1), (-.770, .092, .8), (-.764, .082), (-.420, .082), (-.414, .092, .8), (-.292, .092, .8), (-.292, .070)], PAINT, 'breech', (TX, TY), sides=48)
    lathe([(-.803, .068), (-.760, .064), (-.755, 0.0)], INSIDE, 'breech', (TX, TY), sides=32, scale=.5)
    lathe([(.125, .070), (.125, .092, .7), (.150, .092, .8), (.156, .080), (.770, .080), (.776, .090, .8), (.782, .097, 1), (.850, .097, 1), (.860, .090, .8), (.860, .074, .6), (.846, .070)], PAINT, 'barrel', (TX, TY), sides=52)
    lathe([(.850, .0705), (.600, .068), (.599, 0.0)], INSIDE, 'barrel', (TX, TY), sides=40, scale=.5)
    # the drum between them, in its rings
    for n, z0, z1 in (('ring', -.008, .126), ('back', -.450, -.391)):
        lathe([(z0, .040), (z0, .120, .7), (z0 + .008, .130, .9), (z1 - .008, .130, .9), (z1, .120, .7), (z1, .040)], BRIGHT if n == 'ring' else STEEL, n, (TX, TY + .018), sides=56)
    for n, x, y in (('r7', .238, .122), ('r8', -.012, .131), ('r9', .118, .333)):
        rod((x, y, -.440), (x, y, .108), .0105, BRIGHT, n)
    # two rockets wait in it
    for n, x, y in (('low', .110, .066), ('high', .116, .212)):
        y0 = y if n == 'low' else .205
        r = .040 if n == 'low' else .062
        lathe([(-.288, 0.0), (-.288, r * .5), (-.270, r * .72, .6), (-.250, r * .72, .6), (-.246, r), (.240, r, .4), (.244, r * .93), (.256, r * .93), (.260, r), (.340, r * .97), (.430, r * .72), (.500, r * .36), (.536, r * .10), (.540, 0.0)], CORD, n, (x, y0), sides=40)
        for i in range(4):
            a = np.pi / 4 + i * np.pi / 2
            with laid(((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1)), (x, y0, 0)):
                plate(fillet([(r * .9, -.250, .003), (r * 1.28, -.270, .004), (r * 1.28, -.190, .006), (r * .9, -.140, .003)]), -.003, .003, STEEL, n, .001, to=ABOVE)
    # what holds them: two frames
    hole = cut(-.300, .474, -.170, .040, .03)
    plate(cut(-.350, .524, -.622, .010, .03), .180, .200, STEEL, 'inner', .004)
    plate(cut(-.350, .524, -.622, .020, .03), -.036, -.018, STEEL, 'outer', .004, holes=(cut(-.300, .474, -.166, -.020, .02),))
    # the box with what aims it: wires, valves, a gauge
    plate(cut(-.300, .558, -.160, .036, .02), .000, .120, PAINT, 'works', .010, k=3)
    for z in (-.220, -.130, -.040):
        with laid(((0, 0, -1), (0, 1, 0), (1, 0, 0)), (0, -.064, z)):
            lathe([(-.002, .034), (.012, .034, .8), (.018, .026, .8), (.018, .022)], BRIGHT, 'works', sides=28)
            lathe([(.010, .024), (.052, .024, .3), (.066, .016), (.071, .006), (.072, 0.0)], GLASS, 'works', sides=26)
    with laid(((0, 0, -1), (0, 1, 0), (1, 0, 0)), (0, -.062, .110)):
        lathe([(-.002, .070), (.018, .070, .8), (.024, .062, .9), (.024, .056), (.018, .054)], BRIGHT, 'works', sides=44)
        lathe([(.018, .055), (.0185, 0.0)], CORD, 'works', sides=40, scale=2)
    for i, z in enumerate((.260, .320, .380, .440, .500)):
        u = np.linspace(0, 1, 26)
        tube(np.stack([-.004 - .030 * np.sin(u * np.pi), -.110 + .130 * u + 0 * u, z - .16 * u ** 2 * (i % 2) + .010 * np.sin(u * 9 + i)], 1), .0065, RUBBER, 'works', sides=10)
        for y, d in ((-.110, 0), (.020, -.16 * (i % 2) + .010 * np.sin(9 + i))):
            screw((-.001, y, z + d), (-1, 0, 0), .0110, BRASS, 'works')
    # what fires it, behind
    plate(cut(-.484, -.398, .040, .130, .012), .002, .218, BLUED, 'p12', .005)
    plate(cut(-.460, -.412, -.150, .050, .012), .054, .160, STEEL, 'p13', .005)
    limb([(-.440, .066, .030, .028), (-.440, -.080, .028, .026), (-.440, -.300, .024, .022), (-.440, -.516, .026, .026)], BLUED, 'p14', 2.2, 24, at=.102)
    plate(cut(-.778, -.310, -.690, -.070, .03), .016, .180, PAINT, 'p16', .010, k=3)
    # the flap it looks through
    plate(fillet([(.034, -.664, .02), (.302, -.664, .02), (.302, -.166, .02), (.034, -.166, .02)]), .650, .672, BRIGHT, 'flap', .006, to=FRONT)
    with laid(np.eye(3), (.168, -.300, 0)):
        lathe([(.668, .072), (.690, .072, .8), (.697, .064, .9), (.697, .056), (.684, .052)], BLUED, 'flap', sides=44)
        lathe([(.684, .053), (.690, .030), (.692, 0.0)], GLASS, 'flap', sides=36)
    # the lid, hanging open
    a = np.radians(11.5); R = ((np.cos(a), -np.sin(a), 0), (np.sin(a), np.cos(a), 0), (0, 0, 1))
    with laid(R, np.array([-.205, -.438, 0]) - np.array(R) @ np.array([-.205, -.438, 0])):
        o = cut(-.840, .650, -.725, -.150, .075)
        plate(o, -.262, -.205, ALLOY, 'lid', (.030, .002), k=5)
        plate(o, -.206, -.150, ALLOY, 'lid', (.001, .006), holes=(cut(-.800, .610, -.686, -.190, .045),), k=3)
        plate(cut(-.806, .616, -.692, -.184, .04), -.206, -.198, CORD, 'lid', .001)


build()


def detail(c):
    al = c.kind(ALLOY)
    ca, li = c.of('case') & al, c.of('lid') & al
    # its ribs, as such cases have
    for y in (-.600, -.480, .140, .260) + (-.040, -.160, -.280):
        c.groove(ca & (c.X > .20) & c.side(1), c.Y - y, .0100, .0060)
    for y in (-.600, -.480, -.300):
        c.groove(li & c.side(-1), c.Y - y, .0100, .0060)
    for z in (-.590, .400):
        c.groove(ca & (np.abs(c.N[..., 1]) > .7), c.Z - z, .0080, .0040)
    # in the lid: how to use it, and what it does
    pa = c.of('lid') & c.kind(CORD) & (c.N[..., 0] > .5)
    y = c.Y + .438
    lab = c.inbox(c.Z, y, -.500, .310, -.200, .210, .016)
    c.paint(np.where(pa, 1, 0), (58, 62, 64), .8, 0)
    c.checks(np.where(pa & (lab < 0), .8, 0), c.Z, c.Y, .040, .0040)
    c.paint(np.where(pa & (lab > 0), 1.18, 0), (238, 192, 34), .5, 0)
    band = pa & (lab > 0) & ((lab < .034))
    c.paint(np.where(band & ((((c.Z + c.Y) / .070) % 1) < .5), 1.18, 0), (26, 24, 24), .5, 0)
    red = pa & (c.inbox(c.Z, y, -.440, .250, .062, .158, .008) > 0)
    c.paint(np.where(red, 1.18, 0), (190, 26, 22), .5, 0)
    c.write('DANGER', -.330, -.345, .0720, 1, pa, .0006, (244, 240, 226), .5, 0, gap=22)
    for t, yy in (('ROCKET LAUNCHER', -.446), ('KEEP CLEAR OF THE REAR', -.498), ('DO NOT USE INDOORS', -.550)):
        c.write(t, -.400, yy, .0340, 1, pa, .0006, (26, 24, 24), .5, 0)
    # rockets: a red nose, bands
    for n, r in (('low', .040), ('high', .062)):
        k = c.of(n) & c.kind(CORD)
        c.paint(np.where(k & (c.Z > .330), 1.1, 0), (176, 26, 22), .35, 0)
        for z in (.205, -.180):
            c.paint(np.where(k & (np.abs(c.Z - z) < .012), 1.1, 0), (232, 186, 40), .4, 0)
    for n in ('breech', 'barrel'):
        c.paint(np.where(c.of(n) & c.kind(PAINT) & (np.abs(c.Z - (.700 if n == 'barrel' else -.560)) < .016), 1.1, 0), (232, 186, 40), .45, 0)
    c.write('UNITY', .320, TY - .012, .0440, 1, c.of('barrel'), .0010, (226, 218, 188), .5, 0)
    # the gauge
    g = c.of('works') & c.kind(CORD)
    y, z = c.Y + .062, -(c.Z - .110)
    r, a = np.hypot(z, y + .014), np.arctan2(z, y + .014)
    c.paint(np.where(g & (np.abs(r - .044) < .0022) & (np.abs(a) < .95), 1.1, 0), (26, 24, 24), .2, 0)
    c.paint(np.where(g & (r > .044) & (r < .054) & (np.abs(a) < .97) & (np.abs(((a + .95) / .19 + .5) % 1 - .5) < .1), 1.1, 0), (26, 24, 24), .2, 0)
    c.paint(np.where(g & (r < .050) & (np.abs(z * np.cos(.4) - (y + .014) * np.sin(.4)) < .0018) & (y > -.014), 1.1, 0), (190, 26, 22), .2, 0)
    w_ = c.of('works') & c.kind(RUBBER)
    for i, t in enumerate(((180, 30, 26), (214, 170, 36), (36, 84, 160), (40, 120, 60), (180, 30, 26))):
        c.paint(np.where(w_ & (np.abs(c.Z - (.260 + i * .060) + .16 * np.clip((c.Y + .11) / .13, 0, 1) ** 2 * (i % 2)) < .024), 1, 0), t, .5, 0)
    va = c.of('works') & c.kind(GLASS)
    c.paint(np.where(va, 1, 0), (240, 132, 36), .06, 0)
    c.paint(np.where(c.of('flap') & c.kind(GLASS), 1, 0), (36, 40, 90), .04, 0)
    c.ribs(c.of('handle') & c.kind(RUBBER) & (c.Z > -.25) & (c.Z < .06) & (c.Y < .640), c.Z, .0240, .0040)


J = {'case': (2, 1), 'lid': (15, 2), 'handle': (1, 3), 'breech': (3, 4), 'barrel': (11, 4), 'ring': (10, 4), 'back': (6, 4), 'r7': (7, 4), 'r8': (8, 4), 'r9': (9, 4), 'low': (18, 4), 'high': (20, 4), 'inner': (4, 1), 'outer': (5, 1), 'works': (17, 1), 'p12': (12, 1), 'p13': (13, 1), 'p14': (14, 1), 'p16': (16, 1), 'flap': (19, 1)}
finish('briefcase', J, detail, 2048,
       look={ALLOY: ((206, 207, 208), .02, .36, .75, (222, 222, 222), .28, .5), PAINT: ((88, 98, 62), .10, .46, 0.1, (150, 154, 136), .34, .7), CORD: ((216, 212, 196), .05, .36, 0.0, (150, 150, 150), .3, .4), GLASS: ((200, 110, 40), .03, .06, 0.0, None, 0, 0)})
