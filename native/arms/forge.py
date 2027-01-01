"""forge.py -- M-P8-30 (docs/MODERN.md): what the weapons' programs in this folder
share: how a shape is put together, laid out flat, given its skins and written.
mpl.py came first and has its own.

Everything is made from nothing: no model, picture or design file of anybody else's
goes into it, and none of the game's; of those, <name>_joints.json has the places of
the joints, measured, so that each part goes with its own.

As a weapon is held: x to the right, y up, z to the muzzle, from the middle of the
fist; one unit is 186 mm.  Wants numpy, scipy, shapely, mapbox_earcut, numba, Pillow.
"""
import io, json, os, struct, sys
import numpy as np
from numba import njit
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
from scipy.interpolate import PchipInterpolator
from shapely.geometry import Polygon, box
import mapbox_earcut as earcut

STEEL, BRIGHT, PLASTIC, INSIDE, BLUED, WOOD, BRASS, ALLOY, PAINT, CORD, GLASS, RUBBER = range(12)
#          its colour, how it varies, how rough, metal or not; worn: the colour, how rough, how easily
LOOK = {
    STEEL: ((97, 95, 93), .22, .44, 1.0, (168, 168, 170), .30, 1.0),
    BLUED: ((74, 75, 79), .20, .30, 1.0, (160, 160, 163), .26, 0.9),
    BRIGHT: ((146, 147, 150), .18, .30, 1.0, (186, 186, 186), .24, 1.0),
    ALLOY: ((150, 150, 150), .12, .42, 1.0, (182, 182, 182), .30, 0.8),
    PLASTIC: ((39, 41.5, 43), .18, .50, 0.0, (56, 59, 61), .42, 1.0),
    RUBBER: ((30, 32, 33), .22, .78, 0.0, (46, 48, 49), .66, 0.6),
    PAINT: ((70, 71, 71), .16, .60, 0.4, (150, 150, 152), .34, 0.9),
    WOOD: ((94, 58, 38), .0, .40, 0.0, (132, 88, 56), .36, 0.55),
    BRASS: ((186, 150, 92), .16, .30, 1.0, (212, 180, 122), .24, 0.7),
    CORD: ((132, 126, 108), .10, .80, 0.0, None, 0, 0),
    GLASS: ((22, 26, 34), .05, .12, 0.0, None, 0, 0),
    INSIDE: ((40, 41, 44), .30, .80, 1.0, None, 0, 0),
}
FONTS = os.environ.get('FORGE_FONTS', '/usr/share/fonts/truetype/dejavu/')
CAPS = [np.array([0.0])]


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
    MAT.append(np.full(len(p), mat)); PART.append([part] * len(p) if isinstance(part, str) else list(part)); CHART.append(np.full(len(p), len(charts)))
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
    L = np.array([(tuple(p) + (0,))[:3] for p in line], float)
    out = [L[0]]                                                # (an edge is worn, not all from it to the next)
    for p, q in zip(L, L[1:]):
        w = q - p
        n = np.hypot(w[0], w[1])
        if n > .022 and max(p[2], q[2]) > 0:
            for f in (.005 / n, 1 - .005 / n):
                out.append(np.array([*(p[:2] + w[:2] * f), 0.0]))
        out.append(q)
    L = np.array(out)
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


def limb(stations, mat, part, power=2.6, sides=36, k=6, ends=(1, 1), edge=0.4, scale=1.0, tilt=None, at=0.0, dome=0.55, x=None):
    """a stock, a grip, a fore-end: (z, y, half as wide, half as deep) along a line seen
    from the side, smooth between them; its sections stand square to the line, or as
    tilt says (degrees from upright).  ends: whether each is closed, with a round edge"""
    S = np.array(stations, float)
    l = np.r_[0, np.cumsum(np.hypot(np.diff(S[:, 0]), np.diff(S[:, 1])))]
    n = max(int(l[-1] / 0.030), len(S) * k // 2, 8)
    t = np.linspace(0, l[-1], n)
    f = PchipInterpolator(l, S)(t)
    d = np.gradient(f[:, :2], axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    if tilt is not None:
        a = np.radians(np.broadcast_to(PchipInterpolator(l, tilt)(t) if np.ndim(tilt) else tilt, n))
        sq = np.stack([np.sin(a), np.cos(a)], 1)                # the way its depth goes (z, y)
        d = np.stack([sq[:, 1], -sq[:, 0]], 1) * np.sign((np.stack([sq[:, 1], -sq[:, 0]], 1) * d).sum(1))[:, None]
    ds = np.stack([-d[:, 1], d[:, 0]], 1)
    rows, eds = [], []
    pw = np.broadcast_to(PchipInterpolator(l, power)(t) if np.ndim(power) else float(power), n)
    r = min(f[0, 2], f[0, 3]) * 0.35, min(f[-1, 2], f[-1, 3]) * 0.35

    def closed(i, sg, r):
        out = []
        for th in np.linspace(0, np.pi / 2, 5)[1:]:
            out.append((f[i, :2] + d[i] * sg * r * dome * np.sin(th), f[i, 2] - r * (1 - np.cos(th)), f[i, 3] - r * (1 - np.cos(th)), pw[i], edge * np.sin(2 * th)))
        c, w, h, p, _ = out[-1]
        for g in (0.6, 0.0):
            out.append((c, w * g, h * g, p, 0.0))
        return out
    mid = [(f[i, :2], f[i, 2], f[i, 3], pw[i], 0.0) for i in range(n)]
    rows = (closed(0, -1, r[0])[::-1] if ends[0] else []) + mid + (closed(n - 1, 1, r[1]) if ends[1] else [])
    a = np.linspace(0, 2 * np.pi, sides + 1)
    off = len(closed(0, -1, r[0])) if ends[0] else 0
    Q, w1 = [], []
    for j, (c, w, h, p, e) in enumerate(rows):
        i = min(max(j - off, 0), n - 1)
        ca, sa = np.cos(a), np.sin(a)
        ca, sa = np.sign(ca) * np.abs(ca) ** (2 / p), np.sign(sa) * np.abs(sa) ** (2 / p)
        zy = c[None] + ds[i][None] * (h * sa)[:, None]
        Q.append(np.stack([at + w * ca, zy[:, 1], zy[:, 0]], 1))
        eds.append(e)
    Q = np.array(Q)
    big = Q[np.argmax([w * h for _, w, h, _, _ in rows])]
    per = np.r_[0, np.cumsum(np.linalg.norm(np.diff(big, axis=0), axis=1))]
    lie = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=2).max(1).clip(1e-5))]
    # (long ones in lengths that fit the picture)
    cut, i = [], 0
    while i < len(Q) - 1:
        j = i + 1
        while j < len(Q) - 1 and lie[j + 1] - lie[i] < 1.9:
            j += 1
        cut.append((i, j)); i = j
    du = np.roll(Q[:, :-1], -1, 1) - np.roll(Q[:, :-1], 1, 1)
    du = np.concatenate([du, du[:, :1]], 1)
    nn = np.cross(du, np.gradient(Q, axis=0))
    c = np.array([r[0] for r in rows])
    m = Q - np.stack([np.full(len(c), at), c[:, 1], c[:, 0]], 1)[:, None]
    sg = np.sign((nn * m).sum())
    nn = nn * sg
    # what a point of it closes with looks along the line
    for j in range(len(Q)):
        if np.ptp(Q[j], 0).max() < 1e-6:
            i = min(max(j - off, 0), n - 1)
            nn[j] = np.array([0, d[i, 1], d[i, 0]]) * (-1 if j < off else 1)
    for i, j in cut:
        uv = np.stack([np.repeat(per[None], j - i + 1, 0), np.repeat(lie[i:j + 1, None] - lie[i], len(a), 1)], 2)
        grid(Q[i:j + 1], uv, mat, part, np.array(eds[i:j + 1])[:, None], scale, n=nn[i:j + 1])


def wrap(on, ss, zs, holes, thick, mat, part, rim=0.0045, inner=True, scale=1.0, close=True):
    """a sheet over a surface: on(s, z, deep) gives points and normals; ss: where it is
    creased round it, zs: along it; holes in (z, s) go through"""
    whole = Polygon([(zs[0], ss[0]), (zs[-1], ss[0]), (zs[-1], ss[-1]), (zs[0], ss[-1])], [h for h in holes])
    seen, pts, tri = {}, [], []

    def vertex(a):
        k = (round(a[0], 6), round(a[1], 6))
        if k not in seen:
            seen[k] = len(pts)
            pts.append(a)
        return seen[k]
    from shapely.strtree import STRtree
    H = [Polygon(h) for h in holes]
    tree = STRtree(H) if H else None
    for z0, z1 in zip(zs, zs[1:]):
        for s0, s1 in zip(ss, ss[1:]):
            c = box(z0, s0, z1, s1)
            if tree is not None:
                for i in tree.query(c):
                    c = c.difference(H[i])
            for g in getattr(c, 'geoms', [c]):
                if g.geom_type != 'Polygon' or g.area < 1e-9:
                    continue
                loops = [np.array(x.coords)[:-1] for x in [g.exterior, *g.interiors]]
                q = np.concatenate(loops)
                t = np.asarray(earcut.triangulate_float64(q, np.cumsum([len(x) for x in loops]).astype(np.uint32)), int)
                tri.append([vertex(q[i]) for i in t])
    tri, pts = np.concatenate(tri).reshape(-1, 3), np.array(pts)
    p, n = on(pts[:, 1], pts[:, 0], 0.0)
    add(p, n, pts, 0, tri, mat, part, scale, rim=rim)
    if inner:
        p2, _ = on(pts[:, 1], pts[:, 0], thick)
        add(p2, -n, pts, 0, tri, INSIDE, part, 0.16)
    for h in holes:
        q = np.r_[h, h[:1]]
        o, _ = on(q[:, 1], q[:, 0], 0.0)
        i, _ = on(q[:, 1], q[:, 0], thick)
        c = o.mean(0)
        ln = np.r_[0, np.cumsum(np.linalg.norm(np.diff(o, axis=0), axis=1))]
        t = np.gradient(o, axis=0); t[0] = t[-1] = o[1] - o[-2]
        m = np.cross(t, o - i)
        m *= np.sign((m * (c - o)).sum(1))[:, None]
        grid(np.stack([o, i]), np.stack([np.stack([ln, np.zeros_like(ln)], 1), np.stack([ln, np.full_like(ln, thick)], 1)]),
             mat, part, np.array([[0.8], [0.0]]), 0.5, n=np.stack([m, m]))


def drum(x, y, r):
    """on() of a tube, for wrap: s is an angle times r"""
    def on(s, z, deep=0.0):
        a = np.asarray(s) / r
        n = np.stack([np.cos(a), np.sin(a), np.zeros_like(a)], -1)
        return np.stack([x + n[..., 0] * (r - deep), y + n[..., 1] * (r - deep), np.broadcast_to(z, np.shape(a))], -1), n
    return on


def pit(parts, at, d, u, hu, hw, deep, reach=.3, mat=INSIDE, G=None, floor=True, lined=None):
    """M-P8-42: a pit with four walls in what is there already: where a magazine goes in, and
    the magazine itself.  at: the middle of its mouth (x, y, z); d: the way it goes down; u: along
    its mouth; hu, hw: half as long along u, half as wide across it.  G: globals() of a program
    with lists of its own (mpl.py).  lined: the part its walls belong to"""
    G = G or globals()
    at, d, u = (np.asarray(v, float) for v in (at, d, u))
    w = np.cross(d, u)
    planes = [(u, hu), (-u, hu), (w, hw), (-w, hw), (d, deep), (-d, reach)]
    at_, n0 = 0, 0
    for i in range(len(G['P'])):
        n, t = len(G['P'][i]), G['TRI'][i] - at_
        at_ += n
        if G['PART'][i][0] in parts:
            A = np.c_[G['P'][i], G['NOR'][i], G['LUV'][i], G['EDGE'][i]]
            keep, inside = [], A[t]                             # (triangles, 3, 9)
            for m, h in planes:
                if not len(inside):
                    break
                s = (inside[..., :3] - at) @ m - h              # > 0: out of it
                out = (s >= -1e-9).all(1)
                keep.append(inside[out])
                whole = (s <= 1e-9).all(1) & ~out
                nxt = [inside[whole]]
                for T, q in zip(inside[~out & ~whole], s[~out & ~whole]):
                    a, b = [], []
                    for j in range(3):
                        p0, p1, s0, s1 = T[j], T[(j + 1) % 3], q[j], q[(j + 1) % 3]
                        (a if s0 > 0 else b).append(p0)
                        if (s0 > 0) != (s1 > 0):
                            c = p0 + (p1 - p0) * (s0 / (s0 - s1)); a.append(c); b.append(c)
                    for poly, to in ((a, keep), (b, nxt)):
                        to += [np.array([[poly[0], poly[j], poly[j + 1]]]) for j in range(1, len(poly) - 1)]
                inside = np.concatenate(nxt) if nxt else inside[:0]
            if len(inside):
                V, ix = np.unique(np.concatenate(keep).reshape(-1, 9).round(9), axis=0, return_inverse=True)
                t = np.asarray(ix).reshape(-1, 3)
                g = np.cross(V[t[:, 1], :3] - V[t[:, 0], :3], V[t[:, 2], :3] - V[t[:, 0], :3])
                t = t[np.linalg.norm(g, axis=1) > 1e-10]
                G['P'][i], G['NOR'][i], G['LUV'][i], G['EDGE'][i] = V[:, :3], V[:, 3:6], V[:, 6:8], V[:, 8]
                G['MAT'][i], G['CHART'][i], G['PART'][i] = np.full(len(V), G['MAT'][i][0]), np.full(len(V), i), [G['PART'][i][0]] * len(V)
        G['TRI'][i] = t + n0
        n0 += len(G['P'][i])
    G['count'] = n0
    who = lined or parts[0]
    for a, b, ha, hb in ((u, w, hu, hw), (-u, w, hu, hw), (w, u, hw, hu), (-w, u, hw, hu)):
        rows = [[at + a * ha + b * hb * q + d * e for q in np.linspace(-1, 1, 5)] for e in np.linspace(0, deep, 5)]
        uv = [[(hb * q, e) for q in np.linspace(-1, 1, 5)] for e in np.linspace(0, deep, 5)]
        G['grid'](np.array(rows), np.array(uv), mat, who, 0, .5, n=np.broadcast_to(-a, (5, 5, 3)))
    if floor:
        rows = [[at + u * hu * p + w * hw * q + d * deep for q in (-1, 1)] for p in (-1, 1)]
        G['grid'](np.array(rows), np.array([[(hw * q, hu * p) for q in (-1, 1)] for p in (-1, 1)]), mat, who, 0, .2, n=np.broadcast_to(-d, (2, 2, 3)))


def lips(at, d, u, hu, half, r, mat, part, back=-.96, fore=.30, thick=.0075):
    """what holds the topmost cartridge down: two edges bent in over it, as seen along u.
    at: the middle of the magazine's mouth; half: as wide as it is; r: the cartridge"""
    d, u, k = np.asarray(d, float), np.asarray(u, float), r / .029
    w = np.cross(-d, u)
    with laid(np.stack([w, -d, u], 1), at):
        for s in (1, -1):
            line = fillet([(s * half, -.006, .002), (s * half, .022 * k, .010), (s * half * .60, .038 * k, .003), (s * half * .54, .031 * k, .003),
                           (s * (half - thick), .016 * k, .007), (s * (half - thick), -.006, .002)])
            plate(line, hu * back, hu * fore, mat, part, .0018, to=FRONT, scale=.8)


def both(f):                                # the same on the right and on the left
    f(1), f(-1)


def flat(line, sg, x0, x1, mat, part, bevel=0.0035, at=0.0, **k):
    """a plate on one side: from x0 to x1 out from the middle, to the right or the left"""
    h = sorted((at + sg * x0, at + sg * x1))
    plate(line, *h, mat, part, bevel, **k)


def pin(z, y, r, x, mat, part, high=0.005, at=0.0, sides=18, both_=True):
    """a pin's or a screw's head on the flank at x"""
    for sg in ((1, -1) if both_ is True else (both_,)):
        h = at + sg * x
        L = [(h - sg * 0.01, r), (h + sg * high * .7, r, .8), (h + sg * high, r * .72, .5), (h + sg * high * 1.05, 0.0)]
        lathe(L[::sg], mat, part, (y, z), 'x', sides)


def barrel(z0, z1, r, bore, y, mat, part, x=0.0, sides=28, crown=0.006, deep=0.12, back=False):
    """a tube with its mouth open: [(z, radius)...] or one radius"""
    L = [(z0, r), (z1, r)] if np.isscalar(r) else list(r)
    e = L[-1][1]
    if not back:
        L = [(L[0][0], 0.0)] + L
    L = L[:-1] + [(z1 - crown, e, .3), (z1 - crown * .3, e - crown * .7, 1), (z1, e - crown, .6), (z1, bore + 0.002, .4), (z1 - 0.003, bore, .4)]
    lathe(L, mat, part, (x, y), sides=sides)
    lathe([(z1 - 0.003, bore), (z1 - deep, bore * .97)], INSIDE, part, (x, y), sides=20, scale=.5)
    lathe([(z1 - deep, bore * .98), (z1 - deep - .001, 0.0)], INSIDE, part, (x, y), sides=20, scale=.2)


def lathe_up(zx, L, mat, part, sides=16):   # about an upright line; (y, radius) from below
    L = [(tuple(p) + (0,))[:3] for p in L]
    t = np.linspace(0, 2 * np.pi, sides + 1)
    for (y0, r0, e0), (y1, r1, e1) in zip(L, L[1:]):
        m = np.array([y1 - y0, -(r1 - r0)]); w = np.linalg.norm(m); m = m / max(w, 1e-9)
        Q = np.array([[[zx[0] + r * np.cos(a), y, zx[1] + r * np.sin(a)] for a in t] for y, r in ((y0, r0), (y1, r1))])
        M = np.array([[[m[0] * np.cos(a), m[1], m[0] * np.sin(a)] for a in t]] * 2)
        uv = np.array([[[a * max(r0, r1), v] for a in t] for v in (0, w)]) if abs(m[0]) > .5 else Q[..., [0, 2]]
        grid(Q, uv, mat, part, np.array([[e0], [e1]]), n=M)


def limb_x(S, mat, part, sides=18):         # a handle to the right: (x, y, z, radius)
    S = np.array(S, float)
    t = np.linspace(0, 1, len(S)); u = np.linspace(0, 1, 12)
    f = PchipInterpolator(t, S)(u)
    r = f[-1, 3]
    f = np.r_[f, [[f[-1, 0] + r * .5, *f[-1, 1:3], r * .84], [f[-1, 0] + r * .75, *f[-1, 1:3], r * .5], [f[-1, 0] + r * .8, *f[-1, 1:3], 0]]]
    a = np.linspace(0, 2 * np.pi, sides + 1)
    Q = np.stack([np.repeat(f[:, :1], sides + 1, 1), f[:, 1:2] + f[:, 3:] * np.cos(a), f[:, 2:3] + f[:, 3:] * np.sin(a)], 2)
    du = np.roll(Q[:, :-1], -1, 1) - np.roll(Q[:, :-1], 1, 1); du = np.concatenate([du, du[:, :1]], 1)
    n = np.cross(du, np.gradient(Q, axis=0)); n[-1] = [1, 0, 0]
    o = Q - np.stack([f[:, 0], f[:, 1], f[:, 2]], 1)[:, None]
    n *= np.sign((n * o).sum())
    n[-1] = [1, 0, 0]
    l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=2).max(1))]
    grid(Q, np.stack([np.repeat(a[None] * f[:, 3].max(), len(f), 0), np.repeat(l[:, None], sides + 1, 1)], 2), mat, part, 0, n=n)


def cover(z0, z1, y0, y1, half, port, mat, part, thick=0.008, round_=0.045):
    """the lid over a rifle's bolt, open on the right: port is (z, z, y, y)"""
    q = fillet([(half, y0, .001), (half * .97, y0 + (y1 - y0) * .52, .03), (half * .60, y1, round_), (-half * .60, y1, round_), (-half * .97, y0 + (y1 - y0) * .52, .03), (-half, y0, .001)], 12)
    i = np.argmin(np.hypot(q[:, 0] - half, q[:, 1] - y0))
    q = np.roll(q, -i, 0)                                       # from the right over the top to the left
    d = np.diff(q, axis=0)
    l = np.r_[0, np.cumsum(np.hypot(d[:, 0], d[:, 1]))]
    e = np.stack([d[:, 1], -d[:, 0]], 1); e /= np.linalg.norm(e, axis=1, keepdims=True)
    n = np.r_[e[:1], e[1:] + e[:-1], e[-1:]]; n /= np.linalg.norm(n, axis=1, keepdims=True)

    def on(s, z, deep=0.0):
        s = np.asarray(s, float)
        N_ = np.stack([np.interp(s, l, n[:, 0]), np.interp(s, l, n[:, 1]), 0 * s], -1)
        N_ /= np.linalg.norm(N_, axis=-1, keepdims=True)
        return np.stack([np.interp(s, l, q[:, 0]), np.interp(s, l, q[:, 1]), np.broadcast_to(z, s.shape)], -1) - N_ * deep, N_
    s_ = lambda y: np.interp(y, q[:np.argmax(q[:, 1]) + 1, 1], l[:np.argmax(q[:, 1]) + 1])
    h = fillet([(port[0], s_(port[2]), .010), (port[1], s_(port[2]), .010), (port[1], s_(port[3]), .010), (port[0], s_(port[3]), .010)])
    wrap(on, l, [z0, port[0] - .02, port[1] + .02, z1], [h], thick, mat, part)
    c = q.copy()
    plate(c if Polygon(c).exterior.is_ccw else c[::-1], z0 - .004, z0 + .012, mat, part, 0.004, to=FRONT)


# ---- M-P8-40: things that stand upright, or lie askew ----------------------------------

class laid:
    """with laid(R, t): whatever is made in it is turned by R and put at t"""

    def __init__(s, R, t=(0, 0, 0)):
        s.R, s.t = np.array(R, float), np.array(t, float)

    def __enter__(s):
        s.n = len(P)

    def __exit__(s, *_):
        for i in range(s.n, len(P)):
            P[i], NOR[i] = P[i] @ s.R.T + s.t, NOR[i] @ s.R.T


UPRIGHT = ((1, 0, 0), (0, 0, 1), (0, -1, 0))        # what lay along z stands


def along(a, b, up=(0, 1, 0)):
    """with along(a, b): what is made along z goes from a towards b"""
    a, b = np.array(a, float), np.array(b, float)
    d = (b - a) / np.linalg.norm(b - a)
    x = np.cross(up, d)
    x = np.cross((1, 0, 0), d) if np.linalg.norm(x) < 1e-3 else x
    x /= np.linalg.norm(x)
    return laid(np.stack([x, np.cross(d, x), d], 1), a)


def shell(line, top, thick, round_, mat, part, holes=(), to=ABOVE, step=.018, scale=1.0, under=None, dome=1.0):
    """a bent sheet: line and holes in (a, b), top(a, b) the height of its middle; thicker
    inside than at its edge, which is round"""
    from scipy.spatial import Delaunay
    from shapely import contains_xy, distance, points, prepare
    G = Polygon(line, [np.asarray(h) for h in holes])
    rim, pts = G.boundary, []
    for d in (0.0, .04, .16, .36, .64, 1.0):
        g = G.buffer(-d * round_, quad_segs=6) if d else G
        for q in getattr(g, 'geoms', [g]):
            for r in ([q.exterior, *q.interiors] if not q.is_empty else []):
                n = max(int(r.length / (step * .6)), 12)
                pts += [r.interpolate(i / n, True).coords[0] for i in range(n)]
    x0, y0, x1, y1 = G.bounds
    a, b = np.meshgrid(np.arange(x0, x1, step), np.arange(y0, y1, step * .87)); a[::2] += step / 2
    q = np.stack([a.ravel(), b.ravel()], 1)
    prepare(G)
    q = q[contains_xy(G, q[:, 0], q[:, 1])]
    q = q[distance(rim, points(q)) > round_ + step * .4]
    q = np.unique(np.r_[np.array(pts), q].round(6), axis=0)
    t = Delaunay(q).simplices
    c = q[t].mean(1); t = t[contains_xy(G, c[:, 0], c[:, 1])]
    d = np.clip(distance(rim, points(q)) / round_, 0, 1)
    h = thick / 2 * np.sqrt(np.clip(1 - (1 - d) ** 2, 0, 1)) * dome
    for sg in (1, -1):
        def at(k):
            return to(k[:, 0], k[:, 1], top(k[:, 0], k[:, 1]))
        e = 1e-4
        m = np.cross(at(q + [e, 0]) - at(q - [e, 0]), at(q + [0, e]) - at(q - [0, e])); m /= np.linalg.norm(m, axis=1, keepdims=True)
        m *= np.sign((m * to(np.zeros(len(q)), np.zeros(len(q)), np.ones(len(q)))).sum(1))[:, None]
        p = at(q) + sg * h[:, None] * m
        n = np.zeros_like(p); f = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]]); f *= np.sign((f * m[t[:, 0]]).sum(1))[:, None]
        for k in range(3):
            np.add.at(n, t[:, k], f)
        add(p, n * sg, q * [sg, 1], np.where(d < .3, .8 * (1 - d / .3), 0), t, mat if sg > 0 or under is None else under, part, scale)


def rod(a, b, r, mat, part, sides=16, cap=.25):
    """from a to b, its ends a little round"""
    l = float(np.linalg.norm(np.subtract(b, a))); c = r * cap
    with along(a, b):
        lathe([(0, 0.0), (0, r - c, .6), (c, r, .6), (l - c, r, .6), (l, r - c, .6), (l, 0.0)], mat, part, sides=sides)


def screw(at, n, r, mat, part, sides=16):
    """a screw's head at a place, looking along n"""
    at, n = np.array(at, float), np.array(n, float)
    with along(at - n * .006, at + n):
        lathe([(0, r), (.008, r, .8), (.0105, r * .75, .5), (.011, 0.0)], mat, part, sides=sides)


def vessel(line, plan, mat, part, sides=96, at=(0.0, 0.0), scale=1.0):
    """a bottle's side: line of (y, radius), plan(angle, y): how many times that; at (x, z)"""
    L = np.array(line, float)
    l = np.r_[0, np.cumsum(np.hypot(*np.diff(L, axis=0).T))]
    t = np.linspace(0, l[-1], max(int(l[-1] / .010), 12))
    y, r = PchipInterpolator(l, L[:, 0])(t), PchipInterpolator(l, L[:, 1])(t)
    a = np.linspace(0, 2 * np.pi, sides + 1)
    R = r[:, None] * plan(a[None], y[:, None])
    Q = np.stack([at[0] + R * np.cos(a), np.repeat(y[:, None], sides + 1, 1), at[1] + R * np.sin(a)], 2)
    du = np.roll(Q[:, :-1], -1, 1) - np.roll(Q[:, :-1], 1, 1); du = np.concatenate([du, du[:, :1]], 1)
    n = np.cross(du, np.gradient(Q, axis=0))
    n *= np.sign((n * (Q - np.array([at[0], y.mean(), at[1]]))).sum())
    grid(Q, np.stack([np.repeat(a[None] * r.max(), len(t), 0), np.repeat(t[:, None], sides + 1, 1)], 2), mat, part, 0, scale, n=n)


def crystal(V, faces, mat, part, bevel=.05, scale=1.0):
    """a cut stone: corners and faces (their numbers, in order round them), its edges broken"""
    V = np.array(V, float); mid = V.mean(0)
    N_, In = [], []
    for f in faces:
        f = list(f)
        q = V[f]; c = q.mean(0); n = np.cross(q[1] - q[0], q[2] - q[0]); n /= np.linalg.norm(n); n *= np.sign(n @ (c - mid))
        N_.append(n); In.append({v: c + (V[v] - c) * (1 - bevel) for v in f})
        u = q[1] - q[0]; u /= np.linalg.norm(u); w = np.cross(n, u); p = np.array([In[-1][v] for v in f])
        add(p, np.repeat(n[None], len(f), 0), np.stack([(p - c) @ u, (p - c) @ w], 1), 0, [(0, i, i + 1) for i in range(1, len(f) - 1)], mat, part, scale)
    of = {}
    for i, f in enumerate(faces):
        for a, b in zip(f, [*f[1:], f[0]]):
            of.setdefault((min(a, b), max(a, b)), []).append(i)
    for (a, b), (i, j) in of.items():
        p = np.array([In[i][a], In[i][b], In[j][a], In[j][b]]); n = np.array([N_[i], N_[i], N_[j], N_[j]])
        l, k = np.linalg.norm(p[1] - p[0]), np.linalg.norm(p[2] - p[0])
        add(p, n, [(0, 0), (l, 0), (0, k), (l, k)], .9, [(0, 1, 2), (1, 3, 2)], mat, part, scale)
    for v in range(len(V)):
        i = [k for k, f in enumerate(faces) if v in f]
        p, n = np.array([In[k][v] for k in i]), np.array([N_[k] for k in i])
        ax = n.sum(0); ax /= np.linalg.norm(ax); u = p[0] - p.mean(0); u -= ax * (ax @ u); u /= np.linalg.norm(u); w = np.cross(ax, u)
        o = np.argsort(np.arctan2((p - p.mean(0)) @ w, (p - p.mean(0)) @ u)); p, n = p[o], n[o]
        add(p, n, np.stack([(p - p.mean(0)) @ u, (p - p.mean(0)) @ w], 1), 1, [(0, k, k + 1) for k in range(1, len(p) - 1)], mat, part, scale)


# ---- laid out flat, and painted ----------------------------------------------------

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


class Skin:
    """every texel: where it is on the weapon, and what is made of it"""

    def side(c, sg=0):
        return (c.N[..., 0] > .7) if sg > 0 else (c.N[..., 0] < -.7) if sg < 0 else (np.abs(c.N[..., 0]) > .7)

    def of(c, *names):
        return np.isin(c.WHO, [c.names.index(n) for n in names if n in c.names])

    def kind(c, *k):
        return np.isin(c.KIND, k)

    def put(c, where, h):
        c.H += np.where(where, h, 0)

    def inbox(c, a, b, a0, a1, b0, b1, r=0.012):
        qa, qb = np.abs(a - (a0 + a1) / 2) - (a1 - a0) / 2 + r, np.abs(b - (b0 + b1) / 2) - (b1 - b0) / 2 + r
        return -(np.hypot(np.maximum(qa, 0), np.maximum(qb, 0)) + np.minimum(np.maximum(qa, qb), 0) - r)

    def panel(c, where, a, b, a0, a1, b0, b1, deep=.003, r=.012, soft=.0035):
        """pressed in (deep more than 0) or standing out"""
        c.put(where, -deep * smooth(0, soft, c.inbox(a, b, a0, a1, b0, b1, r)))

    def groove(c, where, d, wide, deep, soft=None):
        """d: how far from its middle"""
        c.put(where, -deep * smooth(wide, wide * .35 if soft is None else wide - soft, np.abs(d)))

    def line(c, where, a, b, p, q, wide=.0022, deep=.0022):
        """a groove from p to q"""
        p, q = np.array(p, float), np.array(q, float)
        d = q - p
        t = np.clip(((a - p[0]) * d[0] + (b - p[1]) * d[1]) / (d @ d), 0, 1)
        c.groove(where, np.hypot(a - p[0] - t * d[0], b - p[1] - t * d[1]), wide, deep)

    def ribs(c, where, a, pitch, deep, lo=.35, hi=.75):
        c.put(where, -deep * smooth(lo, hi, np.abs((a / pitch % 1) - .5) * 2))

    def checks(c, inside, a, b, pitch=.0165, deep=.0034, wide=1.0):
        """checkering; inside: 0..1, how much of it is there"""
        q = np.maximum(np.abs(((a / wide + b) / pitch % 1) - .5), np.abs(((a / wide - b) / pitch % 1) - .5)) * 2
        c.H += inside * (-deep * .25 - deep * smooth(.45, 1, q))

    def knurl(c, where, x, y, z, pitch=.0145, n=28, deep=.003):
        an = np.arctan2(y, x) / (2 * np.pi)
        q = np.maximum(np.abs(((an * n + z / pitch) % 1) - .5), np.abs(((an * n - z / pitch) % 1) - .5)) * 2
        c.put(where, -deep * smooth(.55, .98, q))

    def slot(c, z, y, r, x, turn=.6, wide=.0021, deep=.003, at=0.0, sg=0):
        """a screw's"""
        w = (np.hypot(c.Y - y, c.Z - z) < r) & (np.abs(c.X - at) > x) & c.side(sg)
        c.put(w & (np.abs((c.Y - y) * np.cos(turn) + (c.Z - z) * np.sin(turn)) < wide), -deep)

    def paint(c, m, tint, rough=.6, metal=0.0):
        c.PAINTS.append((np.asarray(m, float), tint, rough, metal))

    def write(c, text, z, y, high, sg, where, deep=.0022, tint=(150, 150, 146), rough=.85, metal=.25, font='DejaVuSansCondensed-Bold.ttf', gap=0, top=False):
        """sg 1: read from the right (the muzzle to the right), -1: from the left; top: from above"""
        f = ImageFont.truetype(FONTS + (font if os.path.exists(FONTS + font) else 'DejaVuSans-Bold.ttf'), 120)
        w = int(sum(f.getlength(k) + gap for k in text)) + 40
        im = Image.new('L', (w, 170), 0)
        dr, x = ImageDraw.Draw(im), 20
        for k in text:
            dr.text((x, 15), k, 255, font=f)
            x += f.getlength(k) + gap
        im = ndimage.gaussian_filter(np.asarray(im, float) / 255, 2.0)
        sc = 88 / high
        a, b = (sg * (c.Z - z) * sc + 20, (y - c.Y) * sc + 125) if not top else (-(c.Z - z) * sc * -sg + 20, (c.X * sg - y) * sc + 125)
        face = (c.side(sg) if not top else c.N[..., 1] > .7)
        t = np.where(face & where, ndimage.map_coordinates(im, [b, a], order=1, mode='constant'), 0)
        c.H -= deep * smooth(.25, .8, t)
        if tint is not None:
            c.paint(smooth(.25, .8, t), tint, rough, metal)


def finish(name, joints, detail, size=2048, loose=(), out=None, seed=5, look=None, wood=None, dark=1.0, world=None):
    """lays it out, paints it and writes <name>.gun.  joints: {part: (joint in her hand, in the world)}
    world: {part: 4x4}, where a part is otherwise as it lies in the world"""
    global P, NOR, LUV, EDGE, MAT, CHART, TRI, PART
    here = os.path.dirname(os.path.abspath(__file__)) + '/'
    N = size
    rng = np.random.default_rng(seed)
    P, NOR, LUV, EDGE, MAT, CHART, TRI = (np.concatenate(a) for a in (P, NOR, LUV, EDGE, MAT, CHART, TRI))
    PART = np.concatenate([np.array(a) for a in PART])
    print(name, len(P), 'vertices', len(TRI), 'triangles', len(charts), 'charts', P.min(0).round(3), P.max(0).round(3))
    assert len(P) < 65536 and len(TRI) < 65536 and np.isfinite(P).all() and np.isfinite(NOR).all()
    assert set(PART) <= set(joints), set(PART) - set(joints)

    def lay(density, gap=4):
        R = []
        for i, (sc, _) in enumerate(charts):
            q = Q[i]
            R.append((i, q[0], q[1], sc * density))
        sz = [(np.ceil(s * d) + 2 * gap).astype(int) for _, _, s, d in R]
        turn = [s[1] > s[0] for s in sz]
        sz = [s[::-1] if t else s for s, t in zip(sz, turn)]
        if sum(a * b for a, b in sz) > N * N:
            return None
        sky, place = np.zeros(N, int), [None] * len(R)
        for i in sorted(range(len(R)), key=lambda i: (-sz[i][1], -sz[i][0])):
            w, h = sz[i]
            if w > N:
                return None
            win = np.lib.stride_tricks.sliding_window_view(sky, w)[::2].max(1)
            x = 2 * int(np.argmin(win))
            y = win[x // 2]
            if y + h > N:
                return None
            sky[x:x + w] = y + h
            place[i] = (x + gap, y + gap)
        return R, turn, place
    Q = []
    for i in range(len(charts)):
        q = LUV[CHART == i]
        Q.append((q.min(0), np.ptp(q, 0)))
    lo, hi = N * .08, N * 1.2
    while hi - lo > 2:
        m = (lo + hi) / 2
        lo, hi = (m, hi) if lay(m) else (lo, m)
    D = lo
    R, turn, place = lay(D)
    UV = np.zeros((len(P), 2))
    for (i, a, sz, d), t, (x, y) in zip(R, turn, place):
        k = CHART == i
        q = (LUV[k] - a) * d
        UV[k] = (q[:, ::-1] if t else q) + [x, y]
    A, OWN = np.zeros((N, N, 8)), np.full((N, N), -1)
    raster(UV, TRI, np.c_[P, NOR, EDGE, MAT], A, OWN, CHART)
    HAVE = OWN >= 0
    print('  %.0f texels a unit, %.1f a millimetre, %.0f%% used' % (D, D * .001 / .1864, 100 * HAVE.mean()))
    near = ndimage.distance_transform_edt(~HAVE, return_distances=False, return_indices=True)
    A, OWN2 = A[near[0], near[1]], OWN[near[0], near[1]]
    c = Skin()
    c.X, c.Y, c.Z = A[..., 0], A[..., 1], A[..., 2]
    c.N = A[..., 3:6] / np.maximum(np.linalg.norm(A[..., 3:6], axis=2, keepdims=True), 1e-9)
    c.EDGE, c.KIND = A[..., 6], np.rint(A[..., 7]).astype(int)
    c.names = sorted(set(PART))
    first = np.array([np.argmax(CHART == i) for i in range(len(charts))])
    c.WHO = np.array([c.names.index(str(PART[j])) for j in first])[OWN2]
    c.OWN, c.H, c.PAINTS = OWN2, np.zeros((N, N)), []

    # how much of the room each point sees
    k = np.arange(140) + .5
    ph, th = np.arccos(1 - 2 * k / 140), np.pi * (1 + 5 ** .5) * k
    dirs = np.stack([np.cos(th) * np.sin(ph), np.sin(th) * np.sin(ph), np.cos(ph)], 1)
    step = max(.006, np.prod(np.ptp(P, 0) + .05) ** (1 / 3) / 420)
    q = N // 1024
    AO = np.ones((N // q, N // q))
    low = P.min(0) - 4 * step
    small = lambda a: a[::q, ::q].copy()
    groups = [[n for n in c.names if n not in loose]] + [[n] for n in c.names if n in loose]
    for g_ in groups:
        use = np.isin(PART[TRI[:, 0]], g_)
        g = np.zeros(tuple(((P.max(0) - low) / step + 6).astype(int)), np.uint8)
        fill(P, TRI[use], g, low, step)
        mask = small(c.of(*g_)) & ndimage.binary_dilation(small(HAVE), iterations=2)
        a = shade(small(np.dstack([c.X, c.Y, c.Z])), small(c.N), mask, g, low, step, dirs, .20)
        AO[mask] = a[mask]
    AO = ndimage.gaussian_filter(AO, .7)
    AO = np.asarray(Image.fromarray(np.float32(AO)).resize((N, N), Image.BICUBIC), float).clip(0, 1)

    c.pos = pos = np.dstack([c.X, c.Y, c.Z])
    c.cloud, c.fine = cloud, fine = noise3(pos, 7, 1, 4), noise3(pos, 60, 11, 2)
    grain = ndimage.gaussian_filter(np.random.default_rng(5).normal(0, 1, (N, N)), .7) * 1.6
    detail(c)
    H = c.H
    for i, (_, rim) in enumerate(charts):   # round the rims of what was punched out
        if rim:
            d = ndimage.distance_transform_edt(np.pad(OWN == i, 1))[1:-1, 1:-1] / (D * charts[i][0])
            t = np.clip(1 - d / rim, 0, 1)
            zz = c.Z[OWN == i]
            w = (OWN2 == i) & (c.Z > zz.min() + rim) & (c.Z < zz.max() - rim)
            H -= np.where(w, rim * .5 * t * t, 0)
            c.EDGE = np.where(w, np.maximum(c.EDGE, smooth(.35, .8, t)), c.EDGE)
    f = N / 2048
    S = np.zeros((N, N))
    for _ in range(int(1500 * f * f)):
        x, y, l, an = rng.random() * N, rng.random() * N, max(int(rng.integers(6, 48) * f), 4), rng.normal(0, .35) + (np.pi / 2) * (rng.random() < .3)
        q = np.arange(l)
        xs, ys = (x + q * np.cos(an)).astype(int) % N, (y + q * np.sin(an)).astype(int) % N
        ok = OWN[ys, xs] == OWN[int(y), int(x)]
        S[ys[ok], xs[ok]] = np.maximum(S[ys[ok], xs[ok]], rng.random() ** 2)
    S = ndimage.gaussian_filter(S, .45) * 1.5
    soft = ndimage.gaussian_filter(np.where(HAVE, c.EDGE, 0), 1.3 * f)
    wear = np.clip(soft * 1.75 + 1.3 * cloud + .7 * fine - .28, 0, 1)
    wear = smooth(.22, .75, wear) * smooth(.45, .80, AO)
    high = ndimage.gaussian_filter(H, 5 * f) - H
    wear = np.clip(wear + .45 * smooth(.0006, .0018, -high) * smooth(.05, .3, cloud + .15) * HAVE, 0, 1)
    dirt = np.clip(smooth(.0004, .0020, high) + 1.1 * smooth(.75, .25, AO) * (.6 + cloud), 0, 1)
    col, arm = np.zeros((N, N, 3)), np.zeros((N, N, 3))
    L = dict(LOOK)
    L.update(look or {})
    # wood: rings of a tree that lies along it, a little askew
    if (c.KIND == WOOD).any():
        w = dict(dark=.62, along=(.02, .10, 1.0), ring=26.0, wild=.16)
        w.update(wood or {})
        v = np.array(w['along'], float); v /= np.linalg.norm(v)
        a = pos @ v
        flat_ = pos - a[..., None] * v
        warp = noise3(flat_ * 2.2 + (a * .55)[..., None] * v, 3, 31, 3)
        rr = np.hypot(flat_[..., 0] + .55, flat_[..., 1] - .1) + w['wild'] * warp
        ring = np.abs((rr * w['ring']) % 1 - .5) * 2
        ring = smooth(.15, .95, ring) * (.55 + .9 * (noise3(flat_ * 1.0 + (a * .3)[..., None] * v, 4, 41, 2) + .5))
        fib = noise3(flat_ + (a * .045)[..., None] * v, 150, 51, 2)
        pore = smooth(.16, .30, noise3(flat_ + (a * .05)[..., None] * v, 230, 61, 1))
        c.tree = 1 - (1 - w['dark']) * np.clip(ring, 0, 1.2) + .22 * fib - .22 * pore + .28 * cloud
    for k, (base, spread, rough, metal, bare, brough, ease) in L.items():
        m = c.KIND == k
        if not m.any():
            continue
        b = np.array(base, float)[None, None]
        v = c.tree[..., None] if k == WOOD else (1 + spread * cloud + .10 * fine + .030 * grain)[..., None]
        q = b * v
        r = rough + .22 * cloud * (.5 if k in (WOOD, GLASS) else 1) + .10 * fine * (k != GLASS) + .02 * grain * (k != GLASS)
        if k == WOOD:
            q = q * np.array([1.0, 1.0, .96]) ** (1 - v) + (1 - v) * np.array([6.0, -4, -6])
            r = r + .18 * pore
            H[m] -= (.00035 * pore + .00012 * fib)[m]
        if bare is not None:
            w = (wear * ease)[..., None]
            q = q * (1 - w) + np.array(bare, float) * (1 + .15 * fine[..., None]) * w * (np.clip(v, .7, 1.2) if k == WOOD else 1)
            r = r * (1 - w[..., 0]) + brough * w[..., 0]
            s = np.clip(S, 0, 1) * ease
            q = q + (np.array(bare, float) - q) * .30 * s[..., None]
            r = r + .05 * s
        q = q * (1 - .45 * dirt)[..., None]
        r = r + .22 * dirt
        col[m], arm[m] = q[m], np.dstack([np.ones_like(r), r, np.full_like(r, metal)])[m]
    arm[..., 0] = np.clip(AO, 0, 1) ** 1.25 * (1 - .35 * smooth(.0008, .0026, high))
    H -= .00012 * np.clip(S, 0, 1) * ~np.isin(c.KIND, (INSIDE, GLASS, CORD))
    H += np.where(np.isin(c.KIND, (STEEL, BLUED, ALLOY)), (.00004 * grain + .00006 * fine) * np.where(c.KIND == STEEL, 1, .35), 0)
    H += np.where(c.KIND == PAINT, .00010 * grain + .00050 * noise3(pos, 95, 21, 2), 0)
    H += np.where(np.isin(c.KIND, (PLASTIC, RUBBER)), .00030 * fine + .00012 * grain, 0)
    for m, tint, r, mt in c.PAINTS:
        k = m[..., None] * (.85 - .5 * wear[..., None] * (mt == 0))
        col = col * (1 - k) + np.array(tint, float) * k
        arm[..., 1] = arm[..., 1] * (1 - k[..., 0]) + r * k[..., 0]
        arm[..., 2] = arm[..., 2] * (1 - k[..., 0]) + mt * k[..., 0]
    arm = np.clip(arm, [.03, .12, 0], 1)
    h = (H * D * np.array([a[0] for a in charts])[OWN2])[near[0], near[1]]
    gx, gy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * .5, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * .5
    nor = np.stack([-gx, gy, np.ones_like(gx)], 2)
    nor /= np.linalg.norm(nor, axis=2, keepdims=True)
    COL, NORM, ARM = (Image.fromarray(np.uint8(np.clip(i, 0, 255))) for i in (col * dark, nor * 127.5 + 127.5, arm * 255))

    out = out or (sys.argv[2] if len(sys.argv) > 2 else None)
    if out:
        np.savez(out.rstrip('/') + '/%s.npz' % name, P=P, N=NOR, UV=UV / N, T=TRI, PART=PART, col=np.asarray(COL), nor=np.asarray(NORM), arm=np.asarray(ARM))
    if len(sys.argv) > 1 and sys.argv[1] == '-':
        return
    J = json.load(open(here + name + '_joints.json'))

    def shape(w, which):
        P, NOR = globals()['P'].copy(), globals()['NOR'].copy()
        W, one = np.array(J[which]['model']), np.ones((len(P), 1))
        for part, M in (world or {}).items() if w else ():
            k, M = PART == part, np.array(M, float)
            P[k] = P[k] @ M[:3, :3].T + M[:3, 3]
            NOR[k] = NOR[k] @ np.linalg.inv(M[:3, :3]); NOR[k] /= np.linalg.norm(NOR[k], axis=1, keepdims=True)

        def turned(M, a):
            a = a @ np.linalg.inv(M[:3, :3])
            return a / np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-9)
        f = np.zeros(len(P), dtype=[('f', '<f4', 14), ('n', '<u4')])
        f['f'][:, :3], f['f'][:, 3:6], f['f'][:, 12:] = (np.c_[P, one] @ W.T)[:, :3], turned(W, NOR), UV / N
        for part, node in joints.items():
            k = PART == part
            if k.any():
                M = np.array(J[which]['joints'][str(node[w])])
                f['f'][k, 6:9], f['f'][k, 9:12], f['n'][k] = (np.c_[P[k], one[k]] @ M.T)[:, :3], turned(M, NOR[k]), node[w]
        b = struct.pack('<II', len(P), len(TRI)) + f.tobytes() + TRI.astype('<u2').tobytes()
        return b + bytes(-len(b) % 4)
    body = shape(0, 'pv') + shape(1, 'hh') + texture(COL, 'DXT1', N) + texture(NORM, 'DXT5', N, True) + texture(ARM, 'DXT1', N // 2)
    open(here + name + '.gun', 'wb').write(struct.pack('<II', 0x4e47464e, 1) + body)
    print(' ', name + '.gun', len(body) + 8)
