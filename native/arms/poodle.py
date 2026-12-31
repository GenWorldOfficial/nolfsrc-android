#!/usr/bin/env python3
"""poodle.py -- M-P8-41: makes poodle.gun, the poodle that is a machine.  See forge.py.
In a frame of its own: it stands, z where it looks."""
from forge import *


def ball(at, r, mat, part, seam=True, sides=36):
    """a pom: two halves with a seam, and studs"""
    t = np.linspace(-np.pi / 2, np.pi / 2, 21)
    with laid(UPRIGHT, at):
        L = [(r * np.sin(a), max(r * np.cos(a), 0)) for a in t]
        lathe(L, mat, part, sides=sides)
        if seam:
            lathe([(-.008, r * .96), (-.008, r * 1.018, .7), (.008, r * 1.018, .7), (.008, r * .96)], STEEL, part, sides=sides)


def leg(x, S, part):
    """(y, z, how wide, how deep) from above"""
    limb([(z, y, w, d) for y, z, w, d in S], PLASTIC, part, 2.6, 28, at=x)


def build():
    # the chest, a shell of its own, and the waist behind it
    limb([(-.120, .100, .150, .170), (-.090, .098, .190, .215), (.020, .070, .262, .272), (.150, .062, .312, .296), (.290, .066, .312, .290), (.380, .090, .270, .250), (.440, .118, .190, .186)], CORD, 'body', 2.3, 64, k=8, dome=.5)
    limb([(-.500, .110, .062, .072), (-.460, .096, .108, .110), (-.360, .080, .142, .142), (-.220, .082, .142, .142), (-.080, .090, .146, .152)], PLASTIC, 'body', 2.4, 52, k=8, dome=.5)
    for z in (-.170, -.140, -.110):
        limb([(z - .009, .092, .152, .156), (z + .009, .092, .152, .156)], RUBBER, 'body', 2.4, 48, tilt=0, dome=.1, k=2)
    # the neck, in rings, with the head on it
    for i in range(7):
        u = i / 6
        with along((0, .270 + .250 * u, .300 + .055 * u), (0, .300 + .250 * u, .307 + .055 * u)):
            r = .112 - .036 * u
            lathe([(0, r * .8), (.003, r, .7), (.026, r, .7), (.030, r * .8)], STEEL if i % 2 else PLASTIC, 'body', sides=36)
    limb([(.232, .630, .070, .070), (.262, .640, .110, .112), (.340, .650, .128, .136), (.430, .640, .116, .120), (.480, .620, .085, .088)], PLASTIC, 'body', 2.3, 48, k=8, dome=.6)
    limb([(.440, .612, .072, .056), (.540, .612, .054, .044), (.660, .606, .047, .038), (.735, .604, .040, .034), (.756, .604, .026, .022)], PLASTIC, 'body', 2.5, 36, k=6, dome=.6)
    ball((0, .634, .752), .0230, RUBBER, 'body', False, 24)
    # the tuft on its head
    limb([(.232, .742, .060, .040), (.262, .775, .118, .078), (.330, .792, .136, .086), (.400, .776, .112, .074), (.430, .745, .058, .040)], CORD, 'body', 2.2, 44, k=8, dome=.7)
    # eyes that light, and lids over them
    for s in (1, -1):
        p, n = np.array([s * .086, .672, .440]), np.array([s * .55, .12, .82]); n /= np.linalg.norm(n)
        with along(p, p + n):
            lathe([(-.020, .034), (.012, .034, .8), (.018, .029, .9), (.018, .024)], STEEL, 'body', sides=30)
            lathe([(.008, .0250), (.020, .019), (.027, .010), (.029, 0.0)], GLASS, 'body', sides=26)
        # the ears: long shells that hang from a joint
        q = fillet([(.235, .690, .03), (.355, .690, .04), (.400, .520, .10), (.408, .390, .06), (.330, .318, .08), (.230, .345, .06), (.216, .480, .10)])
        shell(q, lambda z, y, s=s: s * (.140 + .235 * np.clip(.700 - y, 0, 1) - .30 * np.clip(.700 - y, 0, 1) ** 2), .046, .024, CORD, 'body', to=SIDE, step=.026)
        with laid(np.eye(3)):
            lathe(sorted([(s * .100, .036), (s * .176, .036, .8), (s * .184, .028, .8), (s * .184, 0.0)], key=lambda v: v[0]) if s > 0 else [(s * .184, 0.0), (s * .184, .028, .8), (s * .176, .036, .8), (s * .100, .036)], STEEL, 'body', (.672, .300), 'x', 30)
    # the jaw with its teeth, and those above
    limb([(.632, .566, .036, .012), (.680, .540, .040, .016), (.742, .528, .032, .013), (.752, .528, .020, .008)], STEEL, 'jaw', 2.6, 28, dome=.4)
    for s in (1, -1):
        for z, h in ((.664, .024), (.690, .026), (.716, .034), (.736, .020)):
            with along((s * .0290, .540, z), (s * .0290, 1, z)):
                lathe([(0, .0075), (h * .6, .0050), (h, 0.0)], BRIGHT, 'jaw', sides=10)
            with along((s * .0320, .578, z - .012), (s * .0320, 0, z - .012)):
                lathe([(0, .0075), (h * .5, .0050), (h * .85, 0.0)], BRIGHT, 'body', sides=10)
    # its forelegs: shoulder, a rod with a piston, a pom, a paw
    for s in (1, -1):
        x = s * .160
        leg(x, [(-.180, .215, .054, .070), (-.300, .200, .042, .052), (-.430, .175, .034, .040), (-.560, .165, .032, .036)], 'body')
        rod((x, -.190, .272), (x, -.400, .212), .0140, BRIGHT, 'body', 18)
        rod((x, -.370, .220), (x, -.540, .190), .0085, STEEL, 'body', 14)
        ball((x, -.650, .158), .152, CORD, 'body')
        limb([(.120, -.812, .040, .040), (.180, -.822, .046, .048), (.260, -.826, .044, .044), (.292, -.832, .034, .034)], PLASTIC, 'body', 2.6, 28, at=x, k=6)
        # hind legs: a thigh with its joint, a shin
        x = s * .172
        limb([(-.330, .120, .040, .070), (-.370, .020, .048, .104), (-.420, -.110, .044, .084), (-.445, -.200, .036, .052)], PLASTIC, 'body', 2.5, 32, at=x, k=6)
        L = [(.150, .080), (.214, .080, .8), (.222, .072, .9), (.222, .050), (.214, .046), (.214, 0.0)]
        lathe([(s * a, *r) for a, *r in L][::s], STEEL, 'body', (.030, -.372), 'x', 40)
        screw((s * .214, .030, -.372), (s, 0, 0), .022, BRIGHT, 'body', 6)
        limb([(-.435, -.170, .034, .042), (-.490, -.310, .029, .034), (-.560, -.470, .027, .030), (-.600, -.560, .027, .030)], PLASTIC, 'body', 2.5, 26, at=x)
        rod((x, -.180, -.480), (x, -.400, -.580), .0110, BRIGHT, 'body', 16)
        ball((x, -.640, -.606), .146, CORD, 'hind')
        limb([(-.600, -.800, .036, .036), (-.550, -.810, .044, .046), (-.480, -.812, .042, .042), (-.452, -.818, .032, .032)], PLASTIC, 'paws', 2.6, 28, at=x, k=6)
    # the tail: a spring, a pom
    u = np.linspace(0, 1, 110); a = u * 9 * 2 * np.pi
    m = np.stack([0 * u, .180 + .150 * u, -.440 - .060 * u], 1)
    tube(m + np.stack([.026 * np.cos(a), .010 * np.sin(a), .024 * np.sin(a)], 1), .0070, BRIGHT, 'body', sides=8)
    rod((0, .150, -.430), (0, .345, -.505), .0120, STEEL, 'body', 14)
    ball((0, .432, -.541), .122, CORD, 'tail')
    # a hatch in its back with the key, screws along the seams
    plate(fillet([(-.090, .060, .02), (.090, .060, .02), (.090, .250, .02), (-.090, .250, .02)]), .330, .362, PLASTIC, 'body', .006, to=ABOVE)
    for x, z in ((-.070, .080), (.070, .080), (-.070, .230), (.070, .230)):
        screw((x, .362, z), (0, 1, 0), .010, STEEL, 'body')
    for s in (1, -1):
        for i in range(6):
            a = -.7 + i * .28
            screw((s * (.270 * np.cos(a) + .012), .078 + .262 * np.sin(a), .022), (s * np.cos(a), np.sin(a), -.35), .0095, STEEL, 'body', 12)


build()


def detail(c):
    be = c.kind(CORD)
    ch = c.of('body') & be
    # panels in the chest
    trunk = ch & (c.Y < .365) & (c.Y > -.30) & (c.Z < .60) & (c.Z > -.13) & (np.abs(c.X) < .32)
    c.groove(trunk, c.X, .0032, .0040)
    c.groove(trunk & (c.Z > .02), c.Z - .200, .0030, .0036)
    c.line(trunk & (np.abs(c.X) > .1), c.Z, c.Y, (.03, .070), (.44, .070), .0030, .0036)
    # a badge on its flank: a paw in a ring
    for s in (1, -1):
        z, y = c.Z - .290, c.Y - .170
        m = trunk & (c.X * s > .1)
        r = np.hypot(z, y)
        c.paint(np.where(m & (np.abs(r - .052) < .005), 1, 0), (60, 54, 48), .5, 0)
        paw = np.hypot(z, (y + .012) * 1.25) < .020
        for a in (-.9, -.3, .3, .9):
            paw = paw | (np.hypot(z - .030 * np.sin(a), y - .034 * np.cos(a) + .006) < .0085)
        c.paint(np.where(m & paw, 1, 0), (60, 54, 48), .5, 0)
    # curls, pressed in the poms, the ears and the tuft
    o = noise3(c.pos, 15, 71, 1) * 5.5
    o = np.abs((o % 1) - .5) * 2
    curl = be & ~trunk
    c.put(curl, -.0062 * smooth(.45, .02, o))
    c.paint(np.where(curl, .42 * smooth(.35, .0, o), 0), (120, 98, 72), .6, 0)
    pl = c.of('body') & c.kind(PLASTIC)
    w_ = pl & (c.Z < -.08) & (np.abs(c.X) < .15) & (c.Y < .27) & (c.Y > -.08) & (c.Z > -.5)
    c.groove(w_, c.Z + .330, .0028, .0034)
    c.groove(w_, c.X, .0028, .0034)
    c.write('K-9000', .082, .012, .0240, 1, pl & (c.Y > .352) & (c.Y < .37), .0010, (150, 34, 28), .5, 0, top=True)
    c.paint(np.where(c.kind(GLASS), 1, 0), (255, 60, 30), .06, 0)


finish('poodle', {'body': (45, 3), 'jaw': (46, 4), 'tail': (48, 5), 'hind': (45, 1), 'paws': (45, 2)}, detail, 2048,
       look={PLASTIC: ((206, 210, 214), .05, .30, 0.0, (150, 154, 158), .4, .6), CORD: ((202, 184, 152), .07, .42, 0.0, (150, 132, 104), .5, .5), GLASS: ((200, 50, 30), .03, .06, 0.0, None, 0, 0)})
