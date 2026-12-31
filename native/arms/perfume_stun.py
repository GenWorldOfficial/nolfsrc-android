#!/usr/bin/env python3
"""perfume_stun.py -- M-P8-40: makes perfume_stun.gun, the bottle with the stripes.  See perfume.py."""
from perfume import *

Z = .067


def plan(a, y):                             # six lobes that wind about it
    k = np.clip(np.sin(np.clip((y + .372) / .350, 0, 1) * np.pi), 0, 1) ** .7
    return 1 - .085 * k * (1 - np.abs(np.cos(3 * (a + 2.2 * (y + .2)))) ** .8)


vessel([(-.386, .070), (-.386, .084), (-.376, .096), (-.330, .136), (-.265, .170), (-.200, .180), (-.135, .172), (-.080, .144), (-.040, .098), (-.018, .060), (-.006, .046), (.000, .044)], plan, GLASS, 'base', 144, (0, Z))
with laid(UPRIGHT, (0, 0, Z)):
    lathe([(-.380, 0.0), (-.380, .055), (-.386, .062, .5), (-.386, .072)], GLASS, 'base', sides=48, scale=.6)
stopper(Z, -.006)


def detail(c):
    g = c.of('base') & c.kind(GLASS)
    a = np.arctan2(c.Z - Z, c.X)
    lobe = np.abs(((3 * (a + 2.2 * (c.Y + .2)) / np.pi) % 1) - .5) * 2      # 0 on a lobe's back, 1 in the fold (or the other way)
    s = (c.Y + .034 * lobe) / .050
    dark = smooth(.42, .54, np.abs((s % 1) - .5) * 2)
    c.paint(np.where(g, dark * 1.1, 0), (58, 44, 108), .10, 0)
    c.paint(np.where(g, smooth(.10, .02, np.abs(np.abs((s % 1) - .5) * 2 - .48)) * .8, 0), (214, 190, 130), .25, 1)


done('perfume_stun', Z, detail, (1, 2, 4, 3), {GLASS: ((206, 204, 224), .04, .09, 0.0, None, 0, 0), CORD: ((86, 74, 140), .10, .70, 0.0, None, 0, 0), BRASS: ((196, 192, 184), .10, .24, 1.0, (214, 212, 208), .18, .5)})
