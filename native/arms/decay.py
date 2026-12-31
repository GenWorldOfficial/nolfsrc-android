#!/usr/bin/env python3
"""decay.py -- M-P8-41: makes decay.gun, the bottle with the powder that dissolves the dead.  See forge.py.
In a frame of its own: y up."""
from forge import *


def square(a, y):                           # a square with round corners, a round neck
    p = 2 + 7 * smooth(.100, .055, y)
    return 1 / (np.abs(np.cos(a)) ** p + np.abs(np.sin(a)) ** p) ** (1 / p)


vessel([(-.258, .046), (-.258, .050), (-.252, .0585), (-.240, .0610), (.020, .0610), (.044, .0600), (.066, .0560), (.084, .0500), (.100, .0480), (.120, .0480), (.134, .0520), (.140, .0590), (.150, .0615), (.164, .0610), (.172, .0580), (.176, .0520)], square, GLASS, 'vial', 96)
plate(fillet([(-.050, -.050, .014), (.050, -.050, .014), (.050, .050, .014), (-.050, .050, .014)]), -.2575, -.2500, GLASS, 'vial', .002, to=ABOVE)
with laid(UPRIGHT):
    lathe([(.1755, .0535), (.1770, .0460), (.1740, .0400)], GLASS, 'vial', sides=48)
    lathe([(.130, 0.0), (.130, .0385, .6), (.134, .0405, .8), (.176, .0430), (.190, .0475), (.244, .0530, .5), (.252, .0520, 1), (.257, .0470, .8), (.258, 0.0)], CORD, 'cork', sides=56)
    lathe([(.104, .0480), (.104, .0505, .5), (.108, .0520, .8), (.114, .0520, .8), (.118, .0505, .5), (.118, .0480)], CORD, 'vial', sides=48)


def skull():
    N = 512
    im = Image.new('L', (N, N), 0); d = ImageDraw.Draw(im)
    f = ImageFont.truetype(FONTS + 'DejaVuSans-Bold.ttf', 76)
    for s in (1, -1):                       # bones
        p, q = np.array([256 - s * 120, 300]), np.array([256 + s * 120, 130])
        d.line([tuple(p), tuple(q)], fill=255, width=26)
        for e, o in ((p, q), (q, p)):
            u = (e - o) / np.linalg.norm(e - o); v = np.array([-u[1], u[0]])
            for t in (1, -1):
                m = e + u * 6 + v * 15 * t; d.ellipse([*(m - 18), *(m + 18)], fill=255)
    d.ellipse([172, 84, 340, 246], fill=255); d.rounded_rectangle([206, 200, 306, 290], 20, fill=255)
    for s in (1, -1):
        d.ellipse([256 + s * 38 - 24, 152, 256 + s * 38 + 24, 202], fill=0)
    d.polygon([(256, 204), (242, 230), (270, 230)], fill=0)
    for x in (232, 256, 280):
        d.line([(x, 252), (x, 290)], fill=0, width=6)
    d.text((256, 400), 'DECAY', 255, font=f, anchor='mm'); d.text((256, 462), 'POWDER', 255, font=ImageFont.truetype(FONTS + 'DejaVuSans-Bold.ttf', 44), anchor='mm')
    return ndimage.gaussian_filter(np.asarray(im, float) / 255, 1.2)


def detail(c):
    g = c.of('vial') & c.kind(GLASS)
    # the powder in it, lighter; the glass is darker where it is thick
    c.paint(np.where(g, smooth(.052, .036, c.Y + .006 * np.sin(c.X * 60) + .004 * np.sin(c.Z * 90)) * .62, 0), (176, 164, 196), .14, 0)
    c.paint(np.where(g, smooth(.030, .056, np.minimum(np.abs(c.X), np.abs(c.Z))) * (c.Y < .06) * .55, 0), (44, 34, 92), .08, 0)
    pic = skull()
    for sg in (1, -1):                      # a label before and behind
        lab = c.inbox(c.X, c.Y, -.043, .043, -.196, -.036, .006)
        w_ = g & (c.N[..., 2] * sg > .7)
        on = smooth(0, .0012, lab)
        c.put(w_, .0008 * on)
        c.paint(np.where(w_, on * 1.18, 0), (226, 214, 178), .72, 0)
        k = 512 / .118
        h = ndimage.map_coordinates(pic, [(-.043 - c.Y) * k * .74, 256 - sg * c.X * k * 1.02], order=1, mode='constant')
        c.paint(np.where(w_ & (lab > .002), h * 1.18, 0), (24, 20, 22), .7, 0)
        c.paint(np.where(w_ & (np.abs(lab - .0045) < .0009), 1.1, 0), (150, 30, 28), .7, 0)
    ck = c.of('cork')
    q = noise3(c.pos, 46, 91, 3)
    c.paint(np.where(ck, smooth(.10, .20, q), 0), (92, 58, 34), .9, 0); c.put(ck, -.0022 * smooth(.10, .22, q))
    s = c.of('vial') & c.kind(CORD)
    c.put(s, -.0014 * smooth(.3, .8, np.abs(((np.arctan2(c.Z, c.X) * 26 / np.pi + c.Y * 120) % 1) - .5) * 2)); c.paint(np.where(s, 1, 0), (150, 34, 30), .7, 0)


finish('decay', {'vial': (1, 0), 'cork': (2, 1)}, detail, 1024, look={GLASS: ((84, 74, 150), .05, .08, 0.0, None, 0, 0), CORD: ((186, 142, 92), .14, .85, 0.0, None, 0, 0)})
