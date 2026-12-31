#!/usr/bin/env python3
"""coin.py -- M-P8-40: makes coin.gun, a coin.  See forge.py.  In a frame of its own: y is its axis."""
from forge import *

R, T = .0790, .0050
with laid(UPRIGHT):
    lathe([(-T, 0.0), (-T, R * .5), (-T, R - .0022, .7), (-T + .0008, R - .0006, 1), (-T + .0016, R, .6), (T - .0016, R, .6), (T - .0008, R - .0006, 1), (T, R - .0022, .7), (T, R * .5), (T, 0.0)], BRIGHT, 'coin', sides=96, scale=2.6)


def struck(face):
    """a face's picture, 0..1 high, as wide as the coin"""
    N = 1024
    im = Image.new('L', (N, N), 0); d = ImageDraw.Draw(im); m = N / 2
    font = lambda s: ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', s)

    def round_(text, r, size, mid, gap=1.12, inward=False):
        f = font(size); wide = [f.getlength(k) * gap for k in text]; at = -sum(wide) / 2
        for k, w_ in zip(text, wide):
            a = (at + w_ / 2) / r; at += w_
            t = Image.new('L', (size * 2, size * 2), 0); ImageDraw.Draw(t).text((size, size), k, 255, font=f, anchor='mm')
            q = mid + (-a if inward else a)                     # from the top, with the clock
            t = t.rotate(-np.degrees(q) + (180 if inward else 0), Image.BICUBIC)
            im.paste(255, (int(m + r * np.sin(q)) - size, int(m - r * np.cos(q)) - size), t)
    for i in range(96):                     # beads inside the rim
        a = i * np.pi / 48
        d.ellipse([m + 468 * np.cos(a) - 7, m + 468 * np.sin(a) - 7, m + 468 * np.cos(a) + 7, m + 468 * np.sin(a) + 7], fill=200)
    if face:                                # a compass
        round_('FORTUNE FAVOURS', 400, 62, 0); round_('THE BOLD', 400, 62, np.pi, inward=True)
        for r in (318, 300):
            d.ellipse([m - r, m - r, m + r, m + r], outline=210, width=6)
        for n, r, w_, v in ((8, 180, 34, 130), (4, 280, 52, 235)):
            for i in range(n):
                a = i * 2 * np.pi / n + (np.pi / 8 * 0)
                if n == 8 and i % 2 == 0:
                    continue
                p, s = np.array([np.sin(a), -np.cos(a)]), np.array([np.cos(a), np.sin(a)])
                o = np.array([m, m])
                d.polygon([tuple(o + p * r), tuple(o + (p + s) * w_ * .72), tuple(o)], fill=v)
                d.polygon([tuple(o + p * r), tuple(o + (p - s) * w_ * .72), tuple(o)], fill=int(v * .55))
        d.ellipse([m - 24, m - 24, m + 24, m + 24], fill=255)
    else:                                   # a wreath, and what it is worth
        round_('ONE CROWN', 400, 66, 0); round_('1967', 400, 66, np.pi, inward=True)
        for s in (-1, 1):
            for i in range(11):
                a = np.pi + s * (.22 + i * .235)
                c_ = np.array([m + 268 * np.sin(a), m - 268 * np.cos(a)])
                for o in (-1, 1):
                    b = a + s * np.pi / 2 + o * .62
                    p, q = np.array([np.sin(b), -np.cos(b)]), np.array([np.cos(b), np.sin(b)])
                    d.polygon([tuple(c_), tuple(c_ + p * 34 + q * 14), tuple(c_ + p * 74), tuple(c_ + p * 34 - q * 14)], fill=215)
        # a crown
        d.polygon([(m - 130, m + 62), (m - 158, m - 70), (m - 78, m - 6), (m, m - 112), (m + 78, m - 6), (m + 158, m - 70), (m + 130, m + 62)], fill=220)
        d.rectangle([m - 130, m + 78, m + 130, m + 106], fill=235)
        for x, y in ((-158, -84), (0, -128), (158, -84)):
            d.ellipse([m + x - 17, m + y - 17, m + x + 17, m + y + 17], fill=255)
    return ndimage.gaussian_filter(np.asarray(im, float) / 255, 2.2)


def detail(c):
    r = np.hypot(c.X, c.Z)
    flat_ = np.abs(c.N[..., 1]) > .8
    c.put(flat_, -.0011 * smooth(R * .955, R * .935, r))
    for sg, f in ((1, struck(0)), (-1, struck(1))):
        k = 1024 / (2 * R * .955)
        h = ndimage.map_coordinates(f, [512 - c.Z * k, 512 + sg * c.X * k], order=1, mode='constant')
        w_ = flat_ & (c.N[..., 1] * sg > 0) & (r < R * .94)
        c.put(w_, .0011 * h)
        c.paint(np.where(w_, .45 * (1 - smooth(.05, .5, h)), 0), (118, 122, 124), .34, 1)
    c.put(~flat_ & (np.abs(c.N[..., 1]) < .5), -.0008 * smooth(.3, .7, np.abs(((np.arctan2(c.Z, c.X) / (2 * np.pi) * 110) % 1) - .5) * 2))


finish('coin', {'coin': (1, 0)}, detail, 1024, look={BRIGHT: ((190, 192, 192), .06, .20, 1.0, (218, 218, 216), .16, .6)})
