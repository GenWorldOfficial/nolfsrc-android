#!/usr/bin/env python3
"""perfume_acid.py -- M-P8-40: makes perfume_acid.gun, the green stone.  See perfume.py."""
from perfume import *

Z, R, Y0, Y1 = .088, .137, -.386, -.020
M_ = (Y0 + Y1) / 2
V = [(x * R, M_ + y * (Y1 - Y0) / 2, Z + z * R) for x, y, z in ((1, 1, 0), (0, 1, 1), (-1, 1, 0), (0, 1, -1), (1, 0, 1), (-1, 0, 1), (-1, 0, -1), (1, 0, -1), (1, -1, 0), (0, -1, 1), (-1, -1, 0), (0, -1, -1))]
crystal(V, [(0, 1, 2, 3), (8, 9, 10, 11), (0, 4, 8, 7), (2, 5, 10, 6), (1, 4, 9, 5), (3, 6, 11, 7), (0, 1, 4), (1, 2, 5), (2, 3, 6), (3, 0, 7), (8, 9, 4), (9, 10, 5), (10, 11, 6), (11, 8, 7)], GLASS, 'base', .055)
with laid(UPRIGHT, (0, 0, Z)):
    lathe([(-.030, .062), (-.012, .062, .7), (-.006, .056, .7), (-.004, .040)], GLASS, 'base', sides=36, scale=.7)
stopper(Z, -.006)


def detail(c):
    g = c.of('base') & c.kind(GLASS)
    p = np.dstack([np.abs(c.X) / R, np.abs(c.Y - M_) / ((Y1 - Y0) / 2), np.abs(c.Z - Z) / R])
    # it is darker in its middle, and light runs about in it
    deep = smooth(.95, .25, np.sort(p, axis=2)[..., 1])
    c.paint(np.where(g, deep * .75, 0), (14, 74, 26), .06, 0)
    q = noise3(np.dstack([c.X + .4 * c.Y, c.Y - .3 * c.Z, c.Z + .2 * c.X]), 11, 77, 2)
    c.paint(np.where(g, smooth(.035, .0, np.abs(q)) * .30, 0), (172, 240, 130), .06, 0)


done('perfume_acid', Z, detail, (1, 4, 2, 3), {GLASS: ((62, 160, 62), .05, .06, 0.0, (190, 240, 170), .10, .5), CORD: ((92, 116, 48), .10, .70, 0.0, None, 0, 0), BRASS: ((190, 124, 80), .10, .24, 1.0, (222, 170, 126), .18, .5)})
