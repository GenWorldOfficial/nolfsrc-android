#!/usr/bin/env python3
"""mpl.py -- M-P8-29 (docs/MODERN.md): makes native/arms/mpl.gun, the submachine gun
drawn in the place of the Hampton MPL.

    mpl.py native/arms/mpl.gun [preview directory]

Made from nothing: every point and every texel comes out of what stands here.  No
model, picture or design file of anybody else's is in it, and none of the game's.
What stands in mpl_joints.json of the game's are the places of its joints, measured,
so that the magazine goes with the magazine's and the handle with the handle's.

As the weapon is held: x to the right, y up, z to the muzzle, from the middle of the
fist; one unit is 186 mm.  Wants numpy, scipy, shapely, mapbox_earcut, numba, Pillow.
"""
import io, json, struct, sys
import numpy as np
from numba import njit
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
from shapely.geometry import Polygon, box
import mapbox_earcut as earcut
import forge                                # (M-P8-42: pit)

N = 2048
STEEL, BRIGHT, PLASTIC, INSIDE, MAGAZINE = range(5)
BORE = 0.431
FRAME, TRIGGER, MAG, BOLT = 'frame', 'trigger', 'magazine', 'bolt'
rng = np.random.default_rng(1963)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ---- the shape ---------------------------------------------------------------------

P, NOR, LUV, EDGE, MAT, PART, CHART, TRI = [], [], [], [], [], [], [], []
charts = []                                 # (scale, rounds its rims)
count = 0


def add(p, n, uv, edge, tri, mat, part, scale=1.0, rim=0.0):
    """one chart: uv in units, laid out by whoever calls"""
    global count
    p, n, uv, tri = np.asarray(p, float), np.asarray(n, float), np.asarray(uv, float), np.asarray(tri, int)
    n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    g = np.cross(p[tri[:, 1]] - p[tri[:, 0]], p[tri[:, 2]] - p[tri[:, 0]])
    ok = np.linalg.norm(g, axis=1) > 1e-12
    tri, g = tri[ok], g[ok]
    bad = (g * n[tri].sum(1)).sum(1) < 0
    tri[bad] = tri[bad][:, ::-1]
    P.append(p); NOR.append(n); LUV.append(uv)
    EDGE.append(np.broadcast_to(np.asarray(edge, float), len(p)))
    MAT.append(np.full(len(p), mat)); PART.append([part] * len(p)); CHART.append(np.full(len(p), len(charts)))
    TRI.append(tri + count)
    count += len(p)
    charts.append((scale, rim))


def fillet(pts, step=18):
    """a closed line with round corners: (a, b, radius)"""
    q = np.array([p[:2] for p in pts], float)
    out = []
    for i, (a, b, *r) in enumerate(pts):
        r = r[0] if r else 0.008
        c, u, v = q[i], q[i - 1] - q[i], q[(i + 1) % len(q)] - q[i]
        lu, lv = np.hypot(*u), np.hypot(*v)
        u, v = u / lu, v / lv
        half = np.arccos(np.clip(u @ v, -1, 1)) / 2
        if half > 1.55:
            out.append(c)
            continue
        d = min(r / np.tan(half), 0.49 * lu, 0.49 * lv)
        r = d * np.tan(half)
        m = c + (u + v) / np.linalg.norm(u + v) * r / np.sin(half)
        s, e = c + u * d - m, c + v * d - m
        turn = np.pi - 2 * half
        k = max(int(np.ceil(np.degrees(turn) / step)), 1)
        for j in range(k + 1):
            t = j / k
            w = (np.sin((1 - t) * turn) * s + np.sin(t * turn) * e) / np.sin(turn)
            out.append(m + w)
    out = np.array(out)
    keep = np.linalg.norm(out - np.roll(out, 1, 0), axis=1) > 1e-6
    out = out[keep]
    a = 0.5 * np.sum(out[:, 0] * np.roll(out[:, 1], -1) - np.roll(out[:, 0], -1) * out[:, 1])
    return out if a > 0 else out[::-1]


def outward(q):
    """normals of a closed line that goes round its inside"""
    d = np.roll(q, -1, 0) - q
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    e = np.stack([d[:, 1], -d[:, 0]], 1)
    n = e + np.roll(e, 1, 0)
    l = np.linalg.norm(n, axis=1, keepdims=True)
    n /= l
    return n, 2 / l[:, 0]                   # and how much longer a corner's is


def circle(a, b, r, k=24):
    t = np.arange(k) * 2 * np.pi / k
    return np.stack([a + r * np.cos(t), b + r * np.sin(t)], 1)


def slot(a0, a1, b, r, k=8):
    t = np.linspace(-np.pi / 2, np.pi / 2, k + 1)
    return np.concatenate([np.stack([a1 + r * np.cos(t), b + r * np.sin(t)], 1),
                           np.stack([a0 - r * np.cos(t), b - r * np.sin(t)], 1)])


SIDE = lambda a, b, h: np.stack([h, b, a], -1)          # drawn from the side (z, y), thick in x
FRONT = lambda a, b, h: np.stack([a, b, h], -1)         # from the front (x, y), thick in z
ABOVE = lambda a, b, h: np.stack([a, h, b], -1)         # from above (x, z), thick in y


def plate(line, h0, h1, mat, part, bevel=0.007, holes=(), to=SIDE, scale=1.0, ends=(1, 1), k=2, side=True):
    """a line pushed through space, its edges broken; bevel may be a pair (h0's, h1's)"""
    loops = [np.asarray(line)] + [np.asarray(h)[::-1] for h in holes]
    b0, b1 = bevel if isinstance(bevel, tuple) else (bevel, bevel)
    zero = np.zeros(3)
    axis = lambda a, b, h: to(np.asarray(a, float), np.asarray(b, float), np.asarray(h, float))
    for end, (H, sg, r) in enumerate(((h0, -1, b0), (h1, 1, b1))):
        if not ends[end]:
            continue
        V, Nn, U, E, T = [], [], [], [], []
        at, inner = 0, []
        for q in loops:
            n, l = outward(q)
            m = len(q)
            rings = []
            for j in range(k + 1):
                th = np.pi / 2 * j / k
                inset = r * (1 - np.sin(th))
                c = q - n * (l * inset)[:, None]
                out = c + n * (l * (inset - r + r * th))[:, None] if j else c
                h = np.full(m, H - sg * r * (1 - np.cos(th)))
                V.append(axis(c[:, 0], c[:, 1], h))
                Nn.append(axis(n[:, 0] * np.sin(th), n[:, 1] * np.sin(th), np.full(m, sg * np.cos(th))))
                U.append(out * [sg, -1])
                E.append(np.full(m, np.sin(2 * th)))
                rings.append(np.arange(m) + at)
                at += m
            inner.append(rings[0])
            for a, b in zip(rings, rings[1:]):
                a2, b2 = np.roll(a, -1), np.roll(b, -1)
                T += [np.stack([a, a2, b], 1), np.stack([a2, b2, b], 1)]
        allv = np.concatenate(U)
        idx = np.concatenate(inner)
        cut = np.cumsum([len(i) for i in inner]).astype(np.uint32)
        t = np.asarray(earcut.triangulate_float64(allv[idx], cut), int).reshape(-1, 3)
        T.append(idx[t])
        add(np.concatenate(V), np.concatenate(Nn), allv, np.concatenate(E), np.concatenate(T), mat, part, scale)
    if not side:
        return
    for q in loops:                         # the way round, in lengths that fit
        n, _ = outward(q)
        q2, n2 = np.r_[q, q[:1]], np.r_[n, n[:1]]
        l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q2, axis=0), axis=1))]
        lo, hi = h0 + (b0 if ends[0] else 0), h1 - (b1 if ends[1] else 0)
        i = 0
        while i < len(q2) - 1:
            j = i + 1
            while j < len(q2) - 1 and l[j + 1] - l[i] < 1.3:
                j += 1
            m = j - i + 1
            s = slice(i, j + 1)
            V = np.concatenate([axis(q2[s, 0], q2[s, 1], np.full(m, h)) for h in (lo, hi)])
            Nn = np.concatenate([axis(n2[s, 0], n2[s, 1], np.zeros(m))] * 2)
            U = np.concatenate([np.stack([l[s] - l[i], np.full(m, h)], 1) for h in (lo, hi)])
            a = np.arange(m - 1)
            T = np.concatenate([np.stack([a, a + 1, a + m], 1), np.stack([a + 1, a + m + 1, a + m], 1)])
            add(V, Nn, U, 0, T, mat, part, scale)
            i = j


def grid(Q, uv, mat, part, edge=0, scale=1.0, closed=False, flip=False, n=None):
    """rows by columns of points; its normals come from it"""
    Q = np.asarray(Q, float)
    r, c = Q.shape[:2]
    if n is None:
        if closed:
            du = np.roll(Q[:, :-1], -1, 1) - np.roll(Q[:, :-1], 1, 1)
            du = np.concatenate([du, du[:, :1]], 1)
        else:
            du = np.gradient(Q, axis=1)
        n = np.cross(du, np.gradient(Q, axis=0))
        if flip:
            n = -n
    q = np.arange(r * c).reshape(r, c)
    a, b, d, e = q[:-1, :-1].ravel(), q[:-1, 1:].ravel(), q[1:, :-1].ravel(), q[1:, 1:].ravel()
    add(Q.reshape(-1, 3), n.reshape(-1, 3), np.asarray(uv).reshape(-1, 2), np.broadcast_to(edge, (r, c)).reshape(-1),
        np.concatenate([np.stack([a, b, d], 1), np.stack([b, e, d], 1)]), mat, part, scale)


def lathe(line, mat, part, at=(0.0, 0.0), axis='z', sides=32, scale=1.0, inside=False):
    """(along, radius, edge) turned about an axis; corners of more than 35 degrees stay sharp"""
    L = np.array([(p + (0,))[:3] for p in line], float)
    d = np.diff(L[:, :2], axis=0)
    ln = np.hypot(d[:, 0], d[:, 1])
    nn = np.stack([-d[:, 1], d[:, 0]], 1) / ln[:, None]            # (along, outward)
    if inside:
        nn = -nn
    rows, start = [], 0
    along = np.r_[0, np.cumsum(ln)]
    seg = []
    for i in range(len(L)):                                     # pieces between sharp corners
        if i == 0:
            seg = [(0, nn[0])]
        elif i == len(L) - 1:
            seg.append((i, nn[-1])); rows.append(seg)
        elif nn[i - 1] @ nn[i] < 0.82:
            seg.append((i, nn[i - 1])); rows.append(seg); seg = [(i, nn[i])]
        else:
            m = nn[i - 1] + nn[i]
            seg.append((i, m / np.linalg.norm(m)))
    a = np.linspace(0, 2 * np.pi, sides + 1)
    c, s = np.cos(a), np.sin(a)
    big = max(L[:, 1].max(), 1e-4)
    for seg in rows:
        ix = np.array([i for i, _ in seg]); n = np.array([v for _, v in seg])
        z, r = L[ix, 0], L[ix, 1]
        if axis == 'z':
            Q = np.stack([at[0] + r[:, None] * c, at[1] + r[:, None] * s, np.repeat(z[:, None], sides + 1, 1)], 2)
            M = np.stack([n[:, 1:] * c, n[:, 1:] * s, np.repeat(n[:, :1], sides + 1, 1)], 2)
        else:                                                   # about x; at is (y, z)
            Q = np.stack([np.repeat(z[:, None], sides + 1, 1), at[0] + r[:, None] * c, at[1] + r[:, None] * s], 2)
            M = np.stack([np.repeat(n[:, :1], sides + 1, 1), n[:, 1:] * c, n[:, 1:] * s], 2)
        if np.ptp(z) < 0.35 * np.ptp(r):                        # a face: as it is seen
            uv = np.stack([r[:, None] * c, r[:, None] * s], 2)
        else:
            uv = np.stack([np.repeat(a[None, :] * r.max(), len(ix), 0), np.repeat(along[ix][:, None], sides + 1, 1)], 2)
        grid(Q, uv, mat, part, L[ix, 2][:, None], scale, n=M)


def tube(path, r, mat, part, closed=False, sides=10, scale=1.0):
    """a wire along a line in space"""
    Q = np.asarray(path, float)
    if closed:
        Q = np.r_[Q, Q[:1]]
    t = np.gradient(Q, axis=0)
    if closed:
        t[0] = t[-1] = Q[1] - Q[-2]
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    up = np.array([0.31, 0.2, 0.93])
    if closed or abs(t @ up).max() > 0.95:                      # the plane it lies in
        c = np.linalg.svd(Q - Q.mean(0))[2][2]
        up = c
    s = np.cross(t, up); s /= np.linalg.norm(s, axis=1, keepdims=True)
    u = np.cross(s, t)
    a = np.linspace(0, 2 * np.pi, sides + 1)
    M = s[:, None, :] * np.cos(a)[None, :, None] + u[:, None, :] * np.sin(a)[None, :, None]
    l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]
    grid(Q[:, None] + r * M, np.stack([np.repeat(l[:, None], sides + 1, 1), np.repeat(a[None] * r, len(Q), 0)], 2), mat, part, 0, scale, n=M)


def ribbon(path, half, wide, mat, part):
    """a strip bent along a line (z, y, radius), seen from the side"""
    q = np.array([p[:2] for p in path], float)
    out = [q[0]]
    for (a, b, rad), c, u, v in zip(path[1:-1], q[1:-1], q[:-2], q[2:]):
        u, v = u - c, v - c
        lu, lv = np.hypot(*u), np.hypot(*v)
        d = min(rad, 0.46 * lu, 0.46 * lv)
        for t in np.linspace(0, 1, 8):      # (a curve that leaves both lines gently)
            out.append((1 - t) ** 2 * (c + u / lu * d) + 2 * t * (1 - t) * c + t * t * (c + v / lv * d))
    out = np.array(out + [q[-1]])
    t = np.gradient(out, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    m = np.stack([t[:, 1], -t[:, 0]], 1) * half
    line = np.r_[out + m, (out - m)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -wide, wide, mat, part, 0.0032)


# The receiver: one sheet folded round the bolt above and the barrel below it.
# Its section, from the middle of its bottom round by the right side
WIDE, SLIM, FLOOR, TOP = 0.080, 0.054, 0.366, 0.673


def section():
    half = [(0.0, FLOOR, 0), (SLIM, FLOOR, 0.022), (SLIM, 0.492, 0.016), (WIDE, 0.520, 0.016), (WIDE, TOP, 0.050), (0.0, TOP, 0)]
    pts = half + [(-x, y, r) for x, y, r in half[-2:0:-1]]
    q = fillet(pts, 15)
    # (round corners only; it begins at the bottom's middle)
    i = np.argmin(np.abs(q[:, 0]) + (q[:, 1] - FLOOR) * 10)
    q = np.roll(q, -i, 0)
    q[0] = [0, FLOOR]
    return q


SEC = section()
SECN, _ = outward(SEC)
SEC, SECN = np.r_[SEC, SEC[:1]], np.r_[SECN, SECN[:1]]
SECL = np.r_[0, np.cumsum(np.linalg.norm(np.diff(SEC, axis=0), axis=1))]


def narrow(z):                              # it is slimmer over the barrel's front
    return 1 - 0.14 * smooth(1.19, 1.42, z)


def on(s, z, deep=0.0):
    x, y = np.interp(s, SECL, SEC[:, 0]), np.interp(s, SECL, SEC[:, 1])
    nx, ny = np.interp(s, SECL, SECN[:, 0]), np.interp(s, SECL, SECN[:, 1])
    d = (narrow(z + 1e-3) - narrow(z - 1e-3)) / 2e-3
    n = np.stack([nx, ny, -d * x * nx], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return np.stack([x * narrow(z), y, z], -1) - n * deep, n


def where(x, y):                            # along the section, the nearest to there
    s = np.linspace(0, SECL[-1], 6000)
    p, _ = on(s, np.zeros_like(s))
    return s[np.argmin(np.hypot(p[:, 0] - x, p[:, 1] - y))]


BACK, FORE, THICK = -0.150, 1.900, 0.012
VENTS = [0.965 + 0.122 * i for i in range(7)]
PORT = (0.492, 0.790, 0.388, 0.474)         # z, z, y, y: where the cases fly out, on the right
RUN = (0.690, 1.165)                        # the handle's slot


def receiver():
    r, l = where(0.06, BORE), where(-0.06, BORE)
    top = where(-0.056, 0.655)
    holes = [slot(z, z + 0.050, 0, 0.0205) + [0, s] for z in VENTS for s in (r, l)]
    holes += [slot(z + 0.004, z + 0.046, 0, 0.013) + [0, e] for z in VENTS for e in (0.020, SECL[-1] - 0.020)]
    p0, p1 = where(0.06, PORT[2]), where(0.06, PORT[3])
    holes.append(fillet([(PORT[0], p0, .012), (PORT[1], p0, .012), (PORT[1], p1, .012), (PORT[0], p1, .012)]))
    holes.append(slot(RUN[0] + 0.012, RUN[1] - 0.012, top, 0.012))
    whole = Polygon([(BACK, 0), (FORE, 0), (FORE, SECL[-1]), (BACK, SECL[-1])], holes)
    zs = np.r_[BACK, 0.45, 0.85, np.linspace(1.19, 1.42, 8), FORE]
    seen, pts, tri = {}, [], []

    def vertex(a):
        k = (round(a[0], 6), round(a[1], 6))
        if k not in seen:
            seen[k] = len(pts)
            pts.append(a)
        return seen[k]
    for z0, z1 in zip(zs, zs[1:]):
        for s0, s1 in zip(SECL, SECL[1:]):
            c = whole.intersection(box(z0, s0, z1, s1))
            for g in getattr(c, 'geoms', [c]):
                if g.geom_type != 'Polygon' or g.area < 1e-9:
                    continue
                loops = [np.array(x.coords)[:-1] for x in [g.exterior, *g.interiors]]
                q = np.concatenate(loops)
                t = np.asarray(earcut.triangulate_float64(q, np.cumsum([len(x) for x in loops]).astype(np.uint32)), int)
                tri.append([vertex(q[i]) for i in t])
    tri = np.concatenate(tri).reshape(-1, 3)
    pts = np.array(pts)
    p, n = on(pts[:, 1], pts[:, 0])
    uv = pts * [1, 1]
    add(p, n, uv, 0, tri, STEEL, FRAME, 1.0, rim=0.0055)
    p2, _ = on(pts[:, 1], pts[:, 0], THICK)
    add(p2, -n, uv, 0, tri, INSIDE, FRAME, 0.16)
    for h in holes:                         # their edges, as thick as the sheet
        q = np.r_[h, h[:1]]
        o, _ = on(q[:, 1], q[:, 0])
        i, _ = on(q[:, 1], q[:, 0], THICK)
        c = o.mean(0)
        ln = np.r_[0, np.cumsum(np.linalg.norm(np.diff(o, axis=0), axis=1))]
        t = np.gradient(o, axis=0); t[0] = t[-1] = o[1] - o[-2]
        m = np.cross(t, o - i)
        m *= np.sign((m * (c - o)).sum(1))[:, None]
        grid(np.stack([o, i]), np.stack([np.stack([ln, np.zeros_like(ln)], 1), np.stack([ln, np.full_like(ln, THICK)], 1)]),
             STEEL, FRAME, np.array([[0.8], [0.0]]), 0.6, n=np.stack([m, m]))


def build():
    receiver()
    # what closes it in front, and the nut that holds the barrel
    line = SEC[:-1] * [narrow(FORE), 1]
    n, l = outward(line)
    plate(line + n * 0.0035, FORE - 0.030, FORE + 0.012, STEEL, FRAME, (0.0025, 0.006), to=FRONT)
    n, l = outward(SEC[:-1])
    plate(SEC[:-1] + n * 0.0035, BACK - 0.012, BACK + 0.026, STEEL, FRAME, (0.006, 0.0025), to=FRONT)
    lathe([(FORE + 0.012, 0.052), (FORE + 0.012, 0.058, 1), (FORE + 0.018, 0.064, 1), (FORE + 0.068, 0.064, 1), (FORE + 0.076, 0.057, 1),
           (FORE + 0.076, 0.040)], STEEL, FRAME, (0, BORE), sides=40)
    # the barrel, its crown and its bore
    lathe([(0.800, 0.0), (0.800, 0.050), (0.900, 0.050, 1), (0.912, 0.036), (1.60, 0.036), (1.978, 0.036), (2.022, 0.036, .3), (2.032, 0.031, 1),
           (2.035, 0.0275, .7), (2.030, 0.0242, .6)], BRIGHT, FRAME, (0, BORE), sides=32)
    lathe([(2.030, 0.0242), (1.900, 0.0235)], INSIDE, FRAME, (0, BORE), sides=24, scale=0.5)
    lathe([(1.900, 0.0236), (1.899, 0.0)], INSIDE, FRAME, (0, BORE), sides=20, scale=0.2)
    # the bolt, and the handle that takes it along
    plate(circle(0, BORE, 0.0405, 28), 0.445, 0.797, BRIGHT, BOLT, 0.004, to=FRONT, scale=0.7)
    plate(fillet([(-0.060, 0.520, .02), (0.060, 0.520, .02), (0.060, 0.650, .035), (-0.060, 0.650, .035)]), 0.470, 1.180, BRIGHT, BOLT, 0.006, to=FRONT, scale=0.5)
    a = np.array([-0.056, 0.655]); d = np.array([-0.42, 0.907])
    for r0, r1, u0, u1, m in ((0.0095, 0.0095, -0.02, 0.022, BRIGHT), (0.017, 0.0195, 0.020, 0.072, STEEL)):
        t = np.linspace(0, 2 * np.pi, 21)
        rows = [(u0, 0.0), (u0, r0), (u1 - 0.007, r1), (u1 - 0.002, r1 * 0.90), (u1, r1 * 0.66), (u1 + .001, 0.0)]
        s = np.array([d[1], -d[0]])
        Q = np.array([[[*(a + d * u + s * r * np.cos(x)), 1.131 + r * np.sin(x)] for x in t] for u, r in rows])
        w = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.array(rows), axis=0), axis=1))]
        M = np.array([[[*(d * nu + s * nr * np.cos(x)), nr * np.sin(x)] for x in t] for nu, nr in ((-1, .2), (-.3, 1), (.2, 1), (.6, .8), (1, .3), (1, 0))])
        grid(Q, np.stack([np.repeat(t[None] * r1, len(rows), 0), np.repeat(w[:, None], len(t), 1)], 2), m, BOLT, np.array([0, .5, .2, 1, .5, 0])[:, None], n=M)

    # the frame under it: from the hand's web to the magazine
    line = fillet([(-0.150, 0.655, .012), (-0.205, 0.640, .09), (-0.300, 0.500, .16), (-0.316, 0.410, .08), (-0.250, 0.335, .10), (-0.170, 0.300, .08), (0.436, 0.300, .012),
                   (0.436, 0.372, .004), (-0.150, 0.372, .004)])
    plate(line, -0.0580, 0.0580, STEEL, FRAME, 0.010, k=3)
    # the magazine's housing with the web before it
    line = fillet([(0.436, 0.374, .004), (0.436, 0.092, .012), (0.452, 0.074, .010), (0.662, 0.074, .012), (0.680, 0.092, .02), (0.700, 0.165, .05), (0.812, 0.300, .035), (0.825, 0.374, .004)])
    plate(line, -0.0560, 0.0560, STEEL, FRAME, 0.0095, k=3)
    # ..with a lip round its mouth
    lip = [(-0.0615, 0.446, .014), (0.0615, 0.446, .014), (0.0615, 0.666, .014), (-0.0615, 0.666, .014)]
    plate(fillet(lip), 0.066, 0.094, STEEL, FRAME, 0.0055, to=ABOVE, holes=(fillet([(-0.0455, 0.4640, .006), (0.0455, 0.4640, .006), (0.0455, 0.6470, .006), (-0.0455, 0.6470, .006)]),))
    forge.pit((FRAME,), (0, 0.074, 0.5555), (0, 1, 0), (0, 0, 1), 0.0915, 0.0455, 0.290, reach=.004, mat=INSIDE, G=globals())
    # the catch, behind it
    plate(fillet([(0.398, 0.118, .008), (0.412, 0.108, .006), (0.438, 0.112, .003), (0.438, 0.215, .003), (0.424, 0.215, .006), (0.416, 0.150, .02)]), -0.026, 0.026, STEEL, FRAME, 0.004)
    # the guard: a strip bent round the trigger
    ribbon([(0.450, 0.100, 0), (0.402, 0.067, .09), (0.175, 0.067, .09), (0.092, 0.128, .12), (0.054, 0.312, 0)], 0.0060, 0.027, STEEL, FRAME)
    # the trigger
    y = np.linspace(0.318, 0.112, 14)
    v = (0.318 - y) / 0.206
    front = 0.224 - 0.030 * np.sin(v * np.pi * 0.80) + 0.026 * v ** 2
    back = front - 0.030 + 0.014 * v
    line = np.r_[np.stack([front, y], 1), np.stack([back, y], 1)[::-1]]
    plate(line if Polygon(line).exterior.is_ccw else line[::-1], -0.0165, 0.0165, BRIGHT, TRIGGER, 0.0055, k=3)

    # the grip
    v = np.linspace(0, 1, 44)
    y = 0.335 - 0.590 * v
    mid = -0.052 - 0.165 * v - 0.012 * np.sin(np.pi * v)
    deep = 0.112 - 0.018 * np.sin(np.pi * np.clip(v * 1.35, 0, 1)) + 0.004 * smooth(.8, 1, v)
    wide = 0.0535 + 0.0070 * np.sin(np.pi * np.clip(v * 1.05, 0, 1)) - 0.002 * v
    a = np.linspace(0, 2 * np.pi, 41)
    c, s = np.cos(a), np.sin(a)
    pw = 2 / 2.7
    c, s = np.sign(c) * abs(c) ** pw, np.sign(s) * abs(s) ** pw
    end = np.array([.985, .94, .86, .74, .50, .20, 0.0])
    ye = np.array([-0.2585, -0.2615, -0.2632, -0.2640, -0.2643, -0.2644, -0.2645])
    y2, mid2, deep2, wide2 = np.r_[y, ye], np.r_[mid, np.full(7, mid[-1] - .001)], np.r_[deep, deep[-1] * (1 - (1 - end) * .6)], np.r_[wide, wide[-1] * end]
    deep2[-3:] = deep[-1] * np.array([.55, .22, 0])
    tilt = -0.23                            # its rings lie across it
    Q = np.stack([wide2[:, None] * c, y2[:, None] + tilt * deep2[:, None] * s * smooth(0, .25, np.linspace(0, 1.15, len(y2)))[:, None], mid2[:, None] + deep2[:, None] * s], 2)
    per = np.r_[0, np.cumsum(np.hypot(np.diff(c * .058), np.diff(s * .105)))]
    uv = np.stack([np.repeat(per[None], len(y2), 0), np.repeat(np.r_[0, np.cumsum(np.abs(np.diff(y2)) + .0025)][:, None], len(a), 1)], 2)
    lie = np.r_[0, np.cumsum(np.hypot(np.diff(y2), np.where(np.arange(len(y2) - 1) >= len(y) - 1, np.diff(wide2), 0)))]
    uv = np.stack([np.repeat(per[None], len(y2), 0), np.repeat(lie[:, None], len(a), 1)], 2)
    ed = np.zeros(len(y2)); ed[-6] = 0.5
    grid(Q, uv, PLASTIC, FRAME, ed[:, None], closed=True)
    lathe([(-0.0632, 0.0), (-0.0632, 0.0125, .4), (-0.0612, 0.0145, 1), (-0.050, 0.0145)], BRIGHT, FRAME, (0.030, -0.128), 'x', 20)
    lathe([(0.050, 0.0145), (0.0612, 0.0145, 1), (0.0632, 0.0125, .4), (0.0632, 0.0)], BRIGHT, FRAME, (0.030, -0.128), 'x', 20)

    # the safety, on both sides: a disc and its lever
    for sg in (1, -1):
        L = [(0.056, 0.031), (0.0655, 0.031, 1), (0.0685, 0.028, 1), (0.0685, 0.0)]
        lathe([(sg * h, *r) for h, *r in L][::sg], STEEL, FRAME, (0.338, -0.010), 'x', 28)
        lever = fillet([(-0.026, 0.350, .010), (-0.036, 0.330, .010), (-0.100, 0.312, .009), (-0.104, 0.326, .009), (-0.092, 0.334, .008), (-0.038, 0.352, .010)])
        h = sorted((sg * 0.0590, sg * 0.0730))
        plate(lever, *h, STEEL, FRAME, 0.0035)
    # pins
    for z, y, r in ((0.120, 0.336, .0095), (0.345, 0.336, .0095), (-0.215, 0.440, .0125), (0.745, 0.336, .0110)):
        for sg in (1, -1):
            h = sg * 0.056
            L = [(h, r), (h + sg * 0.0036, r, .8), (h + sg * 0.0052, r * .75, .5), (h + sg * 0.0056, 0.0)]
            lathe(L[::sg], BRIGHT, FRAME, (y, z), 'x', 16)

    # the magazine
    body = [(-0.0415, 0.468, .013), (0.0415, 0.468, .013), (0.0415, 0.6415, .011), (-0.0415, 0.6415, .011)]
    plate(fillet(body), -0.640, 0.228, MAGAZINE, MAG, (0.001, 0.003), to=ABOVE, ends=(0, 1))
    plate(fillet([(-0.047, 0.4620, .012), (0.047, 0.4620, .012), (0.047, 0.652, .014), (-0.047, 0.652, .014)]), -0.661, -0.636, MAGAZINE, MAG, 0.005, to=ABOVE)
    forge.pit((MAG,), (0, 0.2275, 0.5548), (0, -1, 0), (0, 0, 1), 0.0803, 0.0355, 0.180, mat=INSIDE, G=globals())
    for sg in (1, -1):                      # its lips
        lip = [(sg * 0.0415, 0.226, .002), (sg * 0.0415, 0.246, .010), (sg * 0.0235, 0.258, .003), (sg * 0.0205, 0.251, .003), (sg * 0.0345, 0.241, .006), (sg * 0.0345, 0.226, .002)]
        plate(fillet(lip), 0.480, 0.592, MAGAZINE, MAG, 0.0016, to=FRONT, scale=0.8)

    # the sight behind: a hood of two ears, a leaf between them
    plate(fillet([(-0.098, 0.664, .003), (0.125, 0.664, .003), (0.112, 0.686, .02), (0.060, 0.738, .025), (0.040, 0.755, .014), (-0.012, 0.755, .014), (-0.038, 0.738, .025), (-0.086, 0.686, .02)]), 0.0400, 0.0520, STEEL, FRAME, 0.0038)
    plate(fillet([(-0.098, 0.664, .003), (0.125, 0.664, .003), (0.112, 0.686, .02), (0.060, 0.738, .025), (0.040, 0.755, .014), (-0.012, 0.755, .014), (-0.038, 0.738, .025), (-0.086, 0.686, .02)]), -0.0520, -0.0400, STEEL, FRAME, 0.0038)
    plate(fillet([(-0.052, -0.096, .012), (0.052, -0.096, .012), (0.052, 0.122, .012), (-0.052, 0.122, .012)]), 0.664, 0.6785, STEEL, FRAME, 0.004, to=ABOVE)
    leaf = fillet([(-0.026, 0.676, .003), (0.026, 0.676, .003), (0.026, 0.742, .012), (0.0085, 0.742, .003), (0.0065, 0.724, .004), (-0.0065, 0.724, .004), (-0.0085, 0.742, .003), (-0.026, 0.742, .012)])
    plate(leaf, 0.006, 0.018, STEEL, FRAME, 0.0022, to=FRONT)
    lathe([(-0.056, 0.0), (-0.056, 0.0068, .8), (0.056, 0.0068, .8), (0.056, 0.0)], BRIGHT, FRAME, (0.692, 0.012), 'x', 14)
    # and in front
    ear = [(1.752, 0.664, .003), (1.892, 0.664, .003), (1.884, 0.684, .015), (1.850, 0.748, .012), (1.840, 0.756, .008), (1.812, 0.756, .008), (1.800, 0.748, .012), (1.762, 0.684, .015)]
    for x0, x1 in ((0.0305, 0.0415), (-0.0415, -0.0305)):
        plate(fillet(ear), x0, x1, STEEL, FRAME, 0.0035)
    plate(fillet([(-0.0415, 1.756, .010), (0.0415, 1.756, .010), (0.0415, 1.888, .010), (-0.0415, 1.888, .010)]), 0.664, 0.680, STEEL, FRAME, 0.004, to=ABOVE)
    plate(fillet([(1.806, 0.676, .003), (1.846, 0.676, .003), (1.832, 0.740, .004), (1.820, 0.740, .004)]), -0.0060, 0.0060, STEEL, FRAME, 0.0018)
    # where a sling goes: an eye on the left, in front and behind
    a = np.linspace(0, 2 * np.pi, 25)[:-1]
    lathe([(-0.092, 0.0), (-0.092, 0.0105, .6), (-0.089, 0.013, .8), (-0.060, 0.013)], STEEL, FRAME, (0.554, 1.840), 'x', 16)
    tube(np.stack([-0.0800 + 0 * a, 0.545 + 0.045 * np.sin(a) - 0.030, 1.840 + 0.030 * np.cos(a)], 1), 0.0052, BRIGHT, FRAME, True)
    lathe([(-0.092, 0.0), (-0.092, 0.0105, .6), (-0.089, 0.013, .8), (-0.052, 0.013)], STEEL, FRAME, (0.462, -0.222), 'x', 16)
    tube(np.stack([-0.0800 + 0 * a, 0.453 + 0.045 * np.sin(a) - 0.030, -0.222 + 0.030 * np.cos(a)], 1), 0.0052, BRIGHT, FRAME, True)


build()
P, NOR, LUV, EDGE, MAT, CHART, TRI = (np.concatenate(a) for a in (P, NOR, LUV, EDGE, MAT, CHART, TRI))
PART = np.concatenate([np.array(a) for a in PART])
print(len(P), 'vertices', len(TRI), 'triangles', len(charts), 'charts', P.min(0).round(3), P.max(0).round(3))
assert len(P) < 65536 and len(TRI) < 65536 and np.isfinite(P).all() and np.isfinite(NOR).all()


# ---- laid out flat -----------------------------------------------------------------

def lay(density, gap=5):
    """each chart's place, in texels, on shelves; None: it does not fit"""
    R = []
    for i, (sc, _) in enumerate(charts):
        q = LUV[CHART == i]
        lo, sz = q.min(0), np.ptp(q, 0)
        R.append((i, lo, sz, sc * density))
    size = [(np.ceil(sz * d) + 2 * gap).astype(int) for _, _, sz, d in R]
    turn = [s[1] > s[0] for s in size]
    size = [s[::-1] if t else s for s, t in zip(size, turn)]
    order = sorted(range(len(R)), key=lambda i: (-size[i][1], -size[i][0]))
    sky = np.zeros(N, int)
    place = [None] * len(R)
    for i in order:
        w, h = size[i]
        if w > N:
            return None
        # the lowest place along the skyline
        m = ndimage.maximum_filter1d(sky, w, origin=-(w // 2) if w % 2 else -(w // 2) + 0, mode='constant', cval=1 << 30)
        best = min(range(0, N - w + 1, 2), key=lambda x: sky[x:x + w].max()) if w > 900 else None
        if best is None:
            c = np.arange(0, N - w + 1, 2)
            win = np.lib.stride_tricks.sliding_window_view(sky, w)[::2].max(1)
            best = c[np.argmin(win[:len(c)])]
        y = sky[best:best + w].max()
        if y + h > N:
            return None
        sky[best:best + w] = y + h
        place[i] = (best + gap, y + gap)
    return R, turn, place


lo, hi = 300.0, 1200.0
while hi - lo > 2:
    m = (lo + hi) / 2
    lo, hi = (m, hi) if lay(m) else (lo, m)
DENSITY = lo
R, turn, place = lay(DENSITY)
print('%.0f texels a unit, %.1f a millimetre' % (DENSITY, DENSITY * 0.001 / 0.1864))
UV = np.zeros((len(P), 2))
for (i, a, sz, d), t, (x, y) in zip(R, turn, place):
    k = CHART == i
    q = (LUV[k] - a) * d
    if t:
        q = q[:, ::-1]
    UV[k] = q + [x, y]


@njit(cache=True)
def raster(uv, tri, att, out, own, chart):
    for t in range(len(tri)):
        a, b, c = tri[t]
        x0, y0, x1, y1, x2, y2 = uv[a, 0], uv[a, 1], uv[b, 0], uv[b, 1], uv[c, 0], uv[c, 1]
        d = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(d) < 1e-12:
            continue
        for y in range(max(int(min(y0, y1, y2) - 1), 0), min(int(max(y0, y1, y2) + 2), out.shape[0])):
            for x in range(max(int(min(x0, x1, x2) - 1), 0), min(int(max(x0, x1, x2) + 2), out.shape[1])):
                px, py = x + 0.5, y + 0.5
                w1 = ((px - x0) * (y2 - y0) - (x2 - x0) * (py - y0)) / d
                w2 = ((x1 - x0) * (py - y0) - (px - x0) * (y1 - y0)) / d
                w0 = 1 - w1 - w2
                if w0 < -1e-4 or w1 < -1e-4 or w2 < -1e-4:
                    continue
                own[y, x] = chart[a]
                for k in range(att.shape[1]):
                    out[y, x, k] = w0 * att[a, k] + w1 * att[b, k] + w2 * att[c, k]


A = np.zeros((N, N, 8))
OWN = np.full((N, N), -1)
raster(UV, TRI, np.c_[P, NOR, EDGE, MAT], A, OWN, CHART)
HAVE = OWN >= 0
print('%.0f%% of the picture is used' % (100 * HAVE.mean()))
near = ndimage.distance_transform_edt(~HAVE, return_distances=False, return_indices=True)
A = A[near[0], near[1]]                     # (what lies between them is as the nearest)
OWN2 = OWN[near[0], near[1]]
X, Y, Z = A[..., 0], A[..., 1], A[..., 2]
Nr = A[..., 3:6] / np.maximum(np.linalg.norm(A[..., 3:6], axis=2, keepdims=True), 1e-9)
EDGEM, KIND = A[..., 6], np.rint(A[..., 7]).astype(int)
PARTS = [FRAME, TRIGGER, MAG, BOLT]
WHO = np.array([PARTS.index(str(PART[np.argmax(CHART == i)])) for i in range(len(charts))])[OWN2]


# ---- how much of the room each point sees ------------------------------------------

@njit(cache=True)
def fill(p, tri, g, lo, step):
    for t in range(len(tri)):
        a, b, c = p[tri[t, 0]], p[tri[t, 1]], p[tri[t, 2]]
        l = max(np.sqrt(((b - a) ** 2).sum()), np.sqrt(((c - a) ** 2).sum()), np.sqrt(((c - b) ** 2).sum()))
        n = int(l / (step * 0.5)) + 1
        for i in range(n + 1):
            for j in range(n + 1 - i):
                q = a + (b - a) * (i / n) + (c - a) * (j / n)
                x, y, z = int((q[0] - lo[0]) / step), int((q[1] - lo[1]) / step), int((q[2] - lo[2]) / step)
                g[x, y, z] = 1


@njit(cache=True)
def shade(pos, nor, have, g, lo, step, dirs, far):
    h, w = have.shape
    out = np.ones((h, w))
    for i in range(h):
        for j in range(w):
            if not have[i, j]:
                continue
            n = nor[i, j]
            s = m = 0.0
            for d in dirs:
                c = d[0] * n[0] + d[1] * n[1] + d[2] * n[2]
                if c < 0.06:
                    continue
                m += c
                t = step * 1.8 / max(c, 0.35)
                hit = 0.0
                while t < far:
                    x = int((pos[i, j, 0] + n[0] * step * 0.6 + d[0] * t - lo[0]) / step)
                    y = int((pos[i, j, 1] + n[1] * step * 0.6 + d[1] * t - lo[1]) / step)
                    z = int((pos[i, j, 2] + n[2] * step * 0.6 + d[2] * t - lo[2]) / step)
                    if x < 0 or y < 0 or z < 0 or x >= g.shape[0] or y >= g.shape[1] or z >= g.shape[2]:
                        break
                    if g[x, y, z]:
                        hit = 1 - t / far
                        break
                    t += step * 0.9
                s += c * (1 - hit)
            out[i, j] = s / m
    return out


k = np.arange(160) + 0.5
ph, th = np.arccos(1 - 2 * k / 160), np.pi * (1 + 5 ** 0.5) * k
dirs = np.stack([np.cos(th) * np.sin(ph), np.sin(th) * np.sin(ph), np.cos(ph)], 1)
step = 0.006
AO = np.ones((N // 2, N // 2))
low = P.min(0) - 4 * step
small = lambda a: a[::2, ::2]
for who in range(4):                        # (what comes out of it, or moves in it, does not darken it)
    if who == 0:
        use = np.isin(PART[TRI[:, 0]], [FRAME, BOLT, TRIGGER])
    else:
        use = PART[TRI[:, 0]] == PARTS[who]
    g = np.zeros(tuple(((P.max(0) - low) / step + 6).astype(int)), np.uint8)
    fill(P, TRI[use], g, low, step)
    mask = small(WHO == who) & (ndimage.binary_dilation(small(HAVE), iterations=2))
    a = shade(small(np.dstack([X, Y, Z])), small(Nr).copy(), mask, g, low, step, dirs, 0.22)
    AO[mask] = a[mask]
AO = ndimage.gaussian_filter(AO, 0.8)
AO = np.asarray(Image.fromarray(np.float32(AO)).resize((N, N), Image.BICUBIC), float).clip(0, 1)


# ---- what is on it -----------------------------------------------------------------

def noise3(p, f, seed, octaves=3):
    """soft noise in space, so that it goes on over every seam; -0.5 .. 0.5"""
    out, amp, tot = 0, 1.0, 0
    for o in range(octaves):
        g = np.random.default_rng(seed + o).random((32, 32, 32))
        q = np.stack([(p[..., i] * f * 2 ** o + 100.3 + 7.1 * o) % 32 for i in range(3)])
        out = out + amp * (ndimage.map_coordinates(g, q.reshape(3, -1), order=1, mode='grid-wrap').reshape(q.shape[1:]) - 0.5)
        tot += amp
        amp *= 0.55
    return out / tot


pos = np.dstack([X, Y, Z])
cloud = noise3(pos, 7, 1, 4)
fine = noise3(pos, 60, 11, 2)
grain = np.random.default_rng(5).normal(0, 1, (N, N))
grain = ndimage.gaussian_filter(grain, 0.7) * 1.6
H = np.zeros((N, N))                        # height, in units
PAINT = []                                  # (mask, colour)
right, left = Nr[..., 0] > 0.72, Nr[..., 0] < -0.72
steel, plastic, bright, inside, mag = (KIND == k for k in (STEEL, PLASTIC, BRIGHT, INSIDE, MAGAZINE))
frame = WHO == 0


def sunk(d, deep, soft=0.0035):             # d: how far into it, from its line
    return -deep * smooth(0, soft, d)


def inbox(a, b, a0, a1, b0, b1, r=0.012):   # how far in, with round corners
    qa, qb = np.abs(a - (a0 + a1) / 2) - (a1 - a0) / 2 + r, np.abs(b - (b0 + b1) / 2) - (b1 - b0) / 2 + r
    return -(np.hypot(np.maximum(qa, 0), np.maximum(qb, 0)) + np.minimum(np.maximum(qa, qb), 0) - r)


sides = right | left
# the frame: a panel pressed in over the trigger, one in the housing, spots of the welding
d = inbox(Z, Y, -0.262, -0.170, 0.360, 0.560, 0.03)
d = inbox(Z, Y, 0.485, 0.650, 0.128, 0.335, 0.016)
H += np.where(frame & steel & sides & (Z > 0.44) & (Y < 0.372), sunk(d, 0.0032), 0)
for z in (0.470, 0.545, 0.620, 0.700, 0.775, 0.395, 0.250, 0.060):
    q = np.hypot(Z - z, Y - 0.358) / 0.0105
    H += np.where(frame & steel & sides & (Y < 0.372) & (q < 1), -0.0011 * (1 - q * q), 0)
# the receiver: a bead along its flank, a rib along its top
up = Nr[..., 1] > 0.8
hull = OWN2 == 0
for y in (0.545, 0.606):
    d = 0.0052 - np.hypot(np.abs(Y - y), np.maximum(np.maximum(-0.112 - Z, Z - 1.180), 0))
    H += np.where(hull & sides, 0.0021 * smooth(0, 0.0045, d), 0)
d = 0.0105 - np.hypot(np.abs(X), np.maximum(np.maximum(0.20 - Z, Z - 1.700), 0))
H += np.where(hull & up, sunk(d, 0.0030, 0.004), 0)
for z in (0.830, 1.858):                    # rivets of the front's block and the barrel's
    for y in (0.408, 0.455) if z < 1 else (0.60,):
        q = np.hypot(Z - z, Y - y) / 0.0088
        H += np.where(hull & sides & (q < 1), 0.0019 * np.sqrt(np.clip(1 - q * q, 0, 1)), 0) - np.where(hull & sides & (q >= 1) & (q < 1.35), 0.0006, 0)
# the nut's knurl, the knob's, the lever's
nut = frame & steel & (Z > FORE + 0.017) & (np.hypot(X, Y - BORE) > 0.0615)
an = np.arctan2(Y - BORE, X)
kn = lambda a, b, n: np.maximum(np.abs(((a * n + b) % 1) - 0.5), np.abs(((a * n - b) % 1) - 0.5)) * 2
band = smooth(FORE + 0.020, FORE + 0.025, Z) * smooth(FORE + 0.067, FORE + 0.062, Z)
H += np.where(nut, -0.0030 * band * smooth(0.55, 0.98, kn(an / (2 * np.pi), Z / 0.0145, 28)), 0)
lever = steel & frame & (np.abs(X) > 0.0715) & (Z < -0.03) & (Z > -0.12) & (Y > 0.30) & (Y < 0.36)
H += np.where(lever, -0.0016 * smooth(0.3, 0.7, np.abs(((Z / 0.0078) % 1) - 0.5) * 2) * smooth(-0.058, -0.064, Z), 0)
# slots of the screws in the grip
q = (np.hypot(Y - 0.030, Z + 0.128) < 0.0155) & (np.abs(X) > 0.0625) & bright
H += np.where(q & (np.abs((Y - 0.030) * 0.82 + (Z + 0.128) * 0.57) < 0.0021), -0.0030, 0)
# the trigger's face
q = (WHO == 1) & (np.abs(X) < 0.0125) & (Nr[..., 2] > 0.5)
H += np.where(q, -0.0011 * smooth(0.4, 0.8, np.abs(((X / 0.0062) % 1) - 0.5) * 2), 0)
# the magazine: three beads pressed along it, a rib at its back, numbers' holes
if mag.any():
    for z in (0.512, 0.554, 0.596):
        d = 0.0085 - np.hypot(np.abs(Z - z), np.maximum(np.maximum(-0.560 - Y, Y - 0.120), 0))
        H += np.where(mag & sides, sunk(d, 0.0032, 0.0055), 0)
    for i in range(6):
        q = np.hypot(Z - 0.6235, Y - (-0.545 + 0.105 * i))
        w = mag & right & (q < 0.0068)
        H += np.where(w, -0.004, 0)
        PAINT.append((w, (14, 14, 15), 0.95, 0.0))
    ln = np.minimum(np.abs(Y + 0.6485), 1)
    H += np.where(mag & (ln < 0.0014) & (np.abs(X) > 0.046), -0.0018, 0)
# the grip: ribs across its sides, coarse as they were cast, smooth where the frame meets it
v = (0.335 - Y - 0.10 * (Z + 0.13)) / 0.59
flank = smooth(0.55, 0.80, np.abs(Nr[..., 0]))
fieldd = smooth(0.235, 0.255, v) * smooth(0.935, 0.915, v)
al, ac = (0.335 - Y) * 0.96 - (Z + 0.14) * 0.27, (Z + 0.14) * 0.96 + (0.335 - Y) * 0.27
panel = inbox(ac, al, -0.062, 0.064, 0.150, 0.545, 0.022)
inp = smooth(0.000, 0.004, panel) * flank
check = np.maximum(np.abs(((ac + al) / 0.0170 % 1) - 0.5), np.abs(((ac - al) / 0.0170 % 1) - 0.5)) * 2
rib = np.abs((al / 0.0205 % 1) - 0.5) * 2
H += np.where(plastic, inp * (-0.0008 - 0.0034 * smooth(0.45, 1.0, check)), 0)
H += np.where(plastic, -0.0022 * smooth(0.70, 1.0, rib) * smooth(0.55, 0.85, Nr[..., 2]) * smooth(0.12, 0.18, v) * smooth(0.95, 0.90, v), 0)
H += np.where(plastic & (np.abs(X) < 0.0012) & ((Nr[..., 2] < -0.5) | (Nr[..., 2] > .5)), 0.0010, 0)      # its two halves
H += np.where(plastic, 0.00030 * fine + 0.00012 * grain, 0)


# what is stamped in, and painted
def write(text, z, y, high, side, deep=0.0022, font='DejaVuSansCondensed-Bold.ttf', gap=0):
    """side 1: read from the right (the muzzle to the right), -1: from the left"""
    f = ImageFont.truetype(forge.FONTS + font, 120)
    w = int(sum(f.getlength(c) + gap for c in text)) + 40
    im = Image.new('L', (w, 170), 0)
    dr, x = ImageDraw.Draw(im), 20
    for c in text:
        dr.text((x, 15), c, 255, font=f)
        x += f.getlength(c) + gap
    im = ndimage.gaussian_filter(np.asarray(im, float) / 255, 2.0)
    sc = 88 / high                          # a capital is 88 high
    col, row = side * (Z - z) * sc + 20, (y - Y) * sc + 125
    a = ndimage.map_coordinates(im, [row, col], order=1, mode='constant')
    return np.where((right if side > 0 else left) & (KIND != INSIDE), a, 0), deep


for a in (write('HAMPTON', 0.385, 0.561, 0.0290, -1, gap=9), write('MPL   Kal. 9mm', 0.140, 0.5625, 0.0220, -1),
          write('No. 60167', 0.735, 0.5625, 0.0220, -1), write('60167', 0.150, 0.324, 0.0170, 1), write('ULM  1967', 0.10, 0.5635, 0.0200, 1)):
    t, deep = a
    t = np.where(steel & frame, t, 0)
    H -= deep * smooth(0.25, 0.8, t)
    PAINT.append((t, (150, 150, 146), 0.85, 0.25))
for side in (1, -1):
    for c, z, y, tint in (('S', -0.128, 0.322, (214, 214, 206)), ('E', 0.040, 0.327, (214, 214, 206)), ('D', 0.066, 0.327, (196, 30, 22))):
        t, deep = write(c, z + (0.007 if side < 0 else -0.007), y, 0.0190, side)
        t = np.where(steel & frame & (np.abs(X) < 0.0600), t, 0)
        H -= 0.0016 * smooth(0.25, 0.8, t)
        PAINT.append((smooth(0.3, 0.8, t), tint, 0.6, 0.0))

# round the rims of what was punched out
for i, (_, rim) in enumerate(charts):
    if rim:
        d = ndimage.distance_transform_edt(OWN == i) / DENSITY
        t = np.clip(1 - d / rim, 0, 1)
        ends = (Z < BACK + 0.02) | (Z > FORE - 0.02)
        H -= np.where((OWN2 == i) & ~ends, rim * 0.55 * t * t, 0)
        EDGEM = np.where((OWN2 == i) & ~ends, np.maximum(EDGEM, smooth(0.35, 0.8, t)), EDGEM)

# scratches, along no particular way
S = np.zeros((N, N))
for _ in range(1500):
    x, y, l, an_ = rng.random() * N, rng.random() * N, rng.integers(6, 48), rng.normal(0, 0.35) + (np.pi / 2) * (rng.random() < 0.3)
    q = np.arange(l)
    xs, ys = (x + q * np.cos(an_)).astype(int) % N, (y + q * np.sin(an_)).astype(int) % N
    ok = OWN[ys, xs] == OWN[int(y), int(x)]
    S[ys[ok], xs[ok]] = np.maximum(S[ys[ok], xs[ok]], rng.random() ** 2)
S = ndimage.gaussian_filter(S, 0.45) * 1.5

# where hands and holsters rubbed it: edges first
soft = ndimage.gaussian_filter(np.where(HAVE, EDGEM, 0), 1.3)
wear = np.clip(soft * 1.75 + 1.3 * cloud + 0.7 * fine - 0.28, 0, 1)
wear = smooth(0.22, 0.75, wear) * smooth(0.45, 0.80, AO)
high = ndimage.gaussian_filter(H, 5) - H    # what stands up is rubbed, what lies deep is dirty
wear = np.clip(wear + 0.45 * smooth(0.0006, 0.0018, -high) * smooth(0.05, 0.3, cloud + 0.15) * HAVE, 0, 1)
dirt = np.clip(smooth(0.0004, 0.0020, high) + 1.1 * smooth(0.75, 0.25, AO) * (0.6 + cloud), 0, 1)

col, arm = np.zeros((N, N, 3)), np.zeros((N, N, 3))


def lay_on(m, base, spread, rough, metal, bare=None, brough=0.3):
    c = np.array(base, float)[None, None] * (1 + spread * cloud + 0.10 * fine + 0.030 * grain)[..., None]
    r = rough + 0.22 * cloud + 0.10 * fine + 0.02 * grain
    if bare is not None:
        w = wear[..., None]
        c = c * (1 - w) + np.array(bare, float) * (1 + 0.15 * fine[..., None]) * w
        r = r * (1 - wear) + brough * wear
        s = np.clip(S, 0, 1)
        c = c + (np.array(bare, float) - c) * 0.30 * s[..., None]
        r = r + 0.05 * s
    c = c * (1 - 0.45 * dirt)[..., None]
    r = r + 0.22 * dirt
    col[m], arm[m] = c[m], np.dstack([np.ones_like(r), r, np.full_like(r, metal)])[m]


lay_on(steel, (97, 95, 93), 0.22, 0.44, 1.0, (168, 168, 170), 0.30)
lay_on(mag, (84, 83, 81), 0.24, 0.40, 1.0, (166, 166, 168), 0.30)
lay_on(bright, (146, 147, 150), 0.18, 0.30, 1.0, (186, 186, 186), 0.24)
lay_on(plastic, (39, 41.5, 43), 0.18, 0.50, 0.0, (56, 59, 61), 0.42)
lay_on(inside, (40, 41, 44), 0.30, 0.80, 1.0)
arm[..., 0] = np.clip(AO, 0.0, 1) ** 1.25 * (1 - 0.35 * smooth(0.0008, 0.0026, high))
H -= 0.00012 * np.clip(S, 0, 1) * (KIND != INSIDE)
H += np.where(steel | mag, 0.00004 * grain + 0.00006 * fine, 0)
for m, tint, r, mt in PAINT:
    m = np.asarray(m, float)
    k = m[..., None] * (0.85 - 0.5 * wear[..., None] * (mt == 0))
    col[:] = col * (1 - k) + np.array(tint, float) * k
    arm[..., 1] = arm[..., 1] * (1 - k[..., 0]) + r * k[..., 0]
    arm[..., 2] = arm[..., 2] * (1 - k[..., 0]) + mt * k[..., 0]
arm = np.clip(arm, [0.03, 0.14, 0], 1)

h = H * DENSITY * np.array([c[0] for c in charts])[OWN2]
h = h[near[0], near[1]]
gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5
gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5
nor = np.stack([-gx, gy, np.ones_like(gx)], 2)
nor /= np.linalg.norm(nor, axis=2, keepdims=True)
COL = Image.fromarray(np.uint8(np.clip(col, 0, 255)))
NORM = Image.fromarray(np.uint8(np.clip(nor * 127.5 + 127.5, 0, 255)))
ARM = Image.fromarray(np.uint8(np.clip(arm * 255, 0, 255)))


# ---- into the file (as p38.py's) ---------------------------------------------------

def dxt(im, kind):
    f = io.BytesIO()
    im.save(f, 'DDS', pixel_format=kind)
    return f.getvalue()[128:]


def texture(im, kind, size, normal=False):
    a = np.asarray(im.resize((size, size), Image.BOX), float)
    b, levels = b'', 0
    while size >= 4:
        c = a.copy()
        if normal:
            v = c[..., :3] / 127.5 - 1
            v /= np.maximum(np.linalg.norm(v, axis=2, keepdims=True), 1e-6)
            v = np.clip(v * 127.5 + 127.5, 0, 255)
            c = np.stack([v[..., 1]] * 3 + [v[..., 0]], 2)
        b += dxt(Image.fromarray(np.uint8(c + 0.5), 'RGBA' if normal else 'RGB'), kind)
        levels += 1
        size //= 2
        a = a.reshape(size, 2, size, 2, -1).mean((1, 3))
    return struct.pack('<4I', size * 2 << (levels - 1), levels, len(b), kind == 'DXT5') + b


JOINTS = json.load(open(forge.os.path.join(forge.os.path.dirname(forge.os.path.abspath(__file__)), 'mpl_joints.json')))


def shape(which):
    J = JOINTS[which]
    W = np.array(J['model'])
    one = np.ones((len(P), 1))
    wp = (np.c_[P, one] @ W.T)[:, :3]

    def turn(M, a):
        a = a @ np.linalg.inv(M[:3, :3])
        return a / np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-9)
    f = np.zeros(len(P), dtype=[('f', '<f4', 14), ('n', '<u4')])
    f['f'][:, :3], f['f'][:, 3:6], f['f'][:, 12:] = wp, turn(W, NOR), UV / N
    for part, node in J['parts'].items():
        k = PART == part
        M = np.array(J['joints'][str(node)])
        f['f'][k, 6:9], f['f'][k, 9:12], f['n'][k] = (np.c_[P, one] @ M.T)[k, :3], turn(M, NOR)[k], node
    b = struct.pack('<II', len(P), len(TRI)) + f.tobytes() + TRI.astype('<u2').tobytes()
    return b + bytes(-len(b) % 4)


if len(sys.argv) > 2:
    d = sys.argv[2].rstrip('/') + '/'
    np.savez(d + 'mpl.npz', P=P, N=NOR, UV=UV / N, T=TRI, PART=PART, col=np.asarray(COL), nor=np.asarray(NORM), arm=np.asarray(ARM))
    for n, i in (('col', COL), ('nor', NORM), ('arm', ARM)):
        i.save(d + n + '.png')
if sys.argv[1] != '-':
    body = shape('pv') + shape('hh') + texture(COL, 'DXT1', 2048) + texture(NORM, 'DXT5', 2048, True) + texture(ARM, 'DXT1', 1024)
    open(sys.argv[1], 'wb').write(struct.pack('<II', 0x4e47464e, 1) + body)
    print(sys.argv[1], len(body) + 8)
