#!/usr/bin/env python3
"""perfume_sleep.py -- M-P8-40: makes perfume_sleep.gun, the bottle with the moon and the stars.  See perfume.py."""
from perfume import *

Z = .067
vessel([(-.386, .070), (-.386, .084), (-.378, .090), (-.350, .090), (-.336, .083), (-.320, .092), (-.270, .140), (-.210, .170), (-.150, .177), (-.095, .164), (-.050, .122), (-.024, .070), (-.012, .046), (.000, .044)], lambda a, y: 1 + 0 * a, GLASS, 'base', 72, (0, Z))
with laid(UPRIGHT, (0, 0, Z)):
    lathe([(-.380, 0.0), (-.380, .055), (-.386, .062, .5), (-.386, .072)], GLASS, 'base', sides=48, scale=.6)
stopper(Z, -.006)


def detail(c):
    g = c.of('base') & c.kind(GLASS)
    a = np.arctan2(c.X, c.Z - Z) * .172        # round it, as long as it is there
    b = c.Y + .165
    gold = np.zeros_like(a)
    for s in (0, 1):                        # a moon on either side
        q = (a + .270 * (1 - 2 * s) + .54) % 1.0807 - .54
        r = np.hypot(q, b)
        moon = smooth(.078, .074, r) * smooth(.066, .070, np.hypot(q - .032, b - .016))
        gold = np.maximum(gold, moon)
    for q0, b0, r0 in ((.0, .055, .030), (.055, -.045, .020), (-.060, -.030, .017), (.105, .060, .015), (-.115, .072, .018), (.540, .050, .028), (.480, -.050, .019), (-.485, -.040, .018), (.430, .068, .014), (-.420, .062, .016), (.205, -.095, .012), (-.330, -.100, .013), (.330, -.098, .015), (-.190, -.092, .012)):
        q, p = (a - q0 + .54) % 1.0807 - .54, b - b0
        r, t = np.hypot(q, p), np.arctan2(q, p)
        k = np.abs(((t / (2 * np.pi) * 5) % 1) - .5) * 2     # five points
        gold = np.maximum(gold, smooth(.0015, -.0015, r - r0 * (.40 + .60 * k ** 1.6)))
    for y in (-.343, -.052):
        gold = np.maximum(gold, smooth(.0050, .0035, np.abs(c.Y - y)))
    c.paint(np.where(g, smooth(-.20, -.40, c.Y) * .75, 0), (10, 52, 62), .08, 0)
    c.paint(np.where(g, gold * 1.15, 0), (236, 204, 118), .24, 1)
    c.H += np.where(g, .0012 * gold, 0)


done('perfume_sleep', Z, detail, (1, 2, 3, 4), {GLASS: ((52, 142, 146), .05, .08, 0.0, None, 0, 0), CORD: ((74, 150, 156), .10, .70, 0.0, None, 0, 0), BRASS: ((206, 172, 104), .10, .24, 1.0, (226, 200, 140), .18, .5)})
