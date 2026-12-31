#!/usr/bin/env python3
"""atomlaser.py -- M-P8-40: makes atomlaser.gun, the atomic laser (on earth and in space).  See forge.py."""
from forge import *

BORE = 0.524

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


def build():
    # behind: a cap, a great bulb, the ring it is in
    lathe([(-.598, 0.0), (-.598, .022, .3), (-.590, .032, 1), (-.566, .046, .6), (-.552, .050, .8), (-.536, .050, .8), (-.530, .042)], BRIGHT, 'body', (0, .485), sides=36)
    t = np.linspace(0, 1, 26)
    lathe([(-.534 + .254 * u, .040 + .068 * np.sin(np.pi * min(u * .94 + .02, 1)) ** .8 + .030 * u * u) for u in t], GLASS, 'body', (0, .485), sides=52)
    lathe([(-.292, .066), (-.292, .094, .6), (-.284, .102, 1), (-.262, .102, 1), (-.258, .096), (-.246, .096), (-.242, .124, .6), (-.234, .130, 1), (-.214, .130, .8)], BRIGHT, 'body', (0, .478), sides=52)
    # the hull
    limb([(-.236, .474, .122, .128), (-.190, .466, .158, .158), (-.080, .460, .172, .168), (.180, .459, .175, .169), (.430, .463, .166, .165), (.580, .488, .142, .138), (.676, .508, .118, .114)], PAINT, 'body', 2.5, 64, k=8, tilt=0, dome=.3)
    lathe([(.664, .070), (.664, .106, .6), (.670, .112, 1), (.686, .112, 1), (.692, .104, .6), (.692, .070)], BRIGHT, 'body', (0, BORE), sides=48)
    for z in (-.150, .300):                 # bands about it
        f = PchipInterpolator([-.236, -.190, -.080, .180, .430, .580], [(.474, .122, .128), (.466, .158, .158), (.460, .172, .168), (.459, .175, .169), (.463, .166, .165), (.488, .142, .138)])(z)
        limb([(z - .012, f[0], f[1] + .006, f[2] + .006), (z + .012, f[0], f[1] + .006, f[2] + .006)], BRIGHT, 'body', 2.5, 64, tilt=0, dome=.05, k=2)
    # a slide on its top
    plate(fillet([(-.064, -.078, .02), (.064, -.078, .02), (.060, .262, .03), (-.060, .262, .03)]), .596, .640, ALLOY, 'top', (.002, .012), to=ABOVE, k=3)
    both(lambda sg: flat(fillet([(-.070, .634, .003), (-.026, .634, .003), (-.026, .662, .006), (-.036, .672, .006), (-.070, .664, .006)]), sg, .009, .024, BLUED, 'top', .003))
    # the plates on its flanks
    for sg in (1, -1):
        with laid(np.eye(3), (0, 0, 0)):
            flat(fillet([(-.060, .392, .020), (.232, .392, .020), (.262, .440, .020), (.232, .520, .020), (-.060, .520, .020), (-.090, .456, .020)]), sg, .140, .1835, BRASS_, 'body', .006, k=3)
        for z, y in ((-.052, .456), (.226, .456)):
            pin(z, y, .0100, .1830, STEEL, 'body', .003, both_=sg)
    # a wheel to set it with; a plug, and the cord from it
    with laid(UPRIGHT, (-.126, 0, .504)):
        lathe([(.524, 0.0), (.524, .046, .4), (.528, .052, 1), (.546, .052, 1), (.550, .046, .4), (.550, 0.0)], BLUED, 'dial', sides=40)
    with laid(((0, 0, -1), (0, 1, 0), (1, 0, 0)), (0, 0, 0)):
        lathe([(.140, .036), (.170, .036, .8), (.176, .030, .8), (.176, .022), (.190, .020, .6), (.194, .014)], BLUED, 'socket', (.347, .495), sides=28)
    k = np.array([(-.186, .495, .347), (-.206, .488, .352), (-.222, .455, .370), (-.226, .400, .402), (-.214, .345, .436), (-.184, .303, .470), (-.140, .284, .504), (-.100, .288, .532), (-.072, .318, .548), (-.062, .348, .552)])
    u = np.linspace(0, len(k) - 1, 60)
    tube(np.stack([PchipInterpolator(np.arange(len(k)), k[:, i])(u) for i in range(3)], 1), .0115, RUBBER, 'cable', sides=14)
    # a switch
    with laid(((0, 0, -1), (0, 1, 0), (1, 0, 0)), (0, 0, 0)):
        lathe([(.120, .020), (.156, .020, .8), (.160, .014, .6), (.160, .006), (.184, .008, .5), (.188, .005, .5), (.189, 0.0)], BRIGHT, 'body', (-.110, .548), sides=20)
    # the coil
    lathe([(.690, .070), (1.030, .070)], INSIDE, 'back', (0, BORE), sides=28, scale=.5)
    for z in np.linspace(.708, 1.012, 15):
        a = np.linspace(0, 2 * np.pi, 9)
        lathe([(z - .0092 * np.cos(q), .083 + .0110 * np.sin(q)) for q in np.linspace(0, np.pi, 9)], COPPER, 'back', (0, BORE), sides=48)
    for i in range(4):
        q = np.pi / 4 + i * np.pi / 2
        lathe([(.690, .0075), (1.030, .0075)], PLASTIC, 'back', (.094 * np.cos(q), BORE + .094 * np.sin(q)), sides=12)
    lathe([(1.018, .060), (1.018, .098, .7), (1.024, .102, 1), (1.040, .102, .8), (1.044, .094)], BRIGHT, 'front', (0, BORE), sides=48)
    # the barrel, and the horn on it
    lathe([(1.040, .096, .4), (1.060, .088), (1.200, .070), (1.204, .078, .8), (1.222, .077, .8), (1.226, .066), (1.400, .050), (1.404, .058, .8), (1.420, .057, .8), (1.424, .048), (1.584, .038)], ALLOY, 'front', (0, BORE), sides=44)
    lathe([(1.578, .038), (1.590, .046, .4), (1.622, .082, .6), (1.632, .090, 1), (1.644, .090, 1), (1.660, .080, .4), (1.850, .046, .6), (1.860, .040, 1), (1.860, .030, .8), (1.846, .027)], BRIGHT, 'front', (0, BORE), sides=48)
    lathe([(1.846, .0275), (1.852, .018), (1.854, 0.0)], GLASS, 'front', (0, BORE), sides=24)
    plate(fillet([(1.690, .586, .004), (1.780, .566, .004), (1.788, .582, .006), (1.742, .652, .06), (1.640, .744, .006), (1.620, .740, .008), (1.668, .652, .06)]), -.0085, .0085, BLUED, 'sight', .003)
    handle('grip', .066)


BRASS_, COPPER = ALLOY, BRASS
build()


def detail(c):
    bo = c.of('body')
    pa, al = bo & c.kind(PAINT), bo & c.kind(ALLOY)
    handle_skin(c, 'grip', .066)
    gl = bo & c.kind(GLASS)
    c.paint(np.where(gl, smooth(-.36, -.30, c.Z) * .9, 0), (16, 30, 92), .10, 0)
    c.paint(np.where(gl, .8 * smooth(.35, .05, np.abs(((np.arctan2(c.X, c.Y - .485) / (2 * np.pi) * 10) % 1) - .5) * 2), 0), (110, 170, 250), .10, 0)
    c.write('ATOMIC', -.020, .466, .0290, -1, al, .0012, (30, 44, 92), .6, 0)
    c.write('KEEP CLEAR OF BEAM', -.040, .420, .0125, -1, al, .0010, (150, 28, 22), .6, 0)
    c.write('ATOMIC', -.020, .466, .0290, 1, al, .0012, (30, 44, 92), .6, 0)
    c.write('PILE 3   No. 0017', -.020, .420, .0125, 1, al, .0010, (40, 40, 42), .6, 0)
    c.line(pa, c.Z, c.Y, (-.20, .372), (.60, .372), .0018, .0024)
    c.line(pa & (np.abs(c.X) > .05), c.Z, c.Y, (-.20, .560), (.62, .560), .0018, .0024)
    c.paint(np.where(pa & (np.abs(c.Z - .470) < .010), 1, 0), (222, 206, 160), .4, 0)
    c.paint(np.where(pa & (np.abs(c.Z - .500) < .005), 1, 0), (222, 206, 160), .4, 0)
    # the sign for what is in it
    for x0 in (.375,):
        r, a = np.hypot(c.Z - x0, c.Y - .470), np.arctan2(c.Y - .470, c.Z - x0)
        c.paint(np.where(pa & (np.abs(c.X) > .10) & (r < .040), 1, 0), (232, 184, 44), .45, 0)
        c.paint(np.where(pa & (np.abs(c.X) > .10) & ((r < .0065) | ((r > .0105) & (r < .032) & (((a / (2 * np.pi) * 3 + .25) % 1) < .5))), 1, 0), (26, 24, 24), .5, 0)
    di = c.of('dial')
    c.put(di & (np.abs(c.N[..., 1]) < .6), -.0024 * (np.abs((np.arctan2(c.Z - .504, c.X + .126) * 26 / (2 * np.pi)) % 1 - .5) < .22))
    to = c.of('top') & c.kind(ALLOY)
    c.ribs(to & (c.N[..., 1] > .6) & (c.Z > .120) & (c.Z < .236), c.Z, .0145, .0036)
    c.ribs(c.of('cable'), c.Y + c.Z + c.X * .3, .0120, .0016)
    c.paint(np.where(c.of('front') & c.kind(GLASS), 1, 0), (90, 170, 255), .08, 0)


finish('atomlaser', {'body': (1, 1), 'top': (2, 1), 'dial': (3, 1), 'grip': (4, 1), 'back': (5, 1), 'front': (6, 1), 'sight': (7, 1), 'socket': (8, 1), 'cable': (9, 1)}, detail,
       look={PAINT: ((58, 74, 104), .08, .34, 0.15, (150, 154, 160), .30, .7), GLASS: ((34, 72, 176), .06, .08, 0.0, None, 0, 0), PLASTIC: ((52, 60, 62), .14, .55, 0.0, (78, 86, 88), .45, .9),
             BRASS: ((184, 104, 62), .14, .28, 1.0, (222, 156, 108), .20, .7), ALLOY: ((178, 172, 150), .08, .42, .6, (200, 198, 188), .28, .6)})
