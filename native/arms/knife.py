#!/usr/bin/env python3
"""knife.py -- M-P8-25 (docs/MODERN.md): makes native/arms/knife.gun, the knife she
has in a headset, and its sheath.

    knife.py native/arms/knife.gun [preview.png]

Made from nothing: every point and every texel comes out of what stands here.  No
model, picture or design of anybody else's is in it, and none of the game's.

Metres.  z goes along the blade to its point, y to its cutting edge, x to its side;
the middle of the fist is at 0.
"""
import io, struct, sys
import numpy as np
from PIL import Image

out = sys.argv[1]
rng = np.random.default_rng(1967)
N = 2048
GUARD, TIP = 0.0615, 0.2320                 # where the blade begins and ends
# the texture's rows: the blade, the handle, the brass and steel, the sheath
BLADE, GRIP, METAL, SHEATH = (0.004, 0.246), (0.254, 0.496), (0.504, 0.616), (0.624, 0.996)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# ---- the shape ---------------------------------------------------------------------

class Shape:
    def __init__(self):
        self.V, self.I, self.n = [], [], 0

    def grid(self, P, UV, wrap=False, flip=False):
        """P: rows x columns x 3, a smooth surface; its normals come from it"""
        P, UV = np.asarray(P, float), np.asarray(UV, float)
        r, c = P.shape[:2]
        if wrap:
            du = np.roll(P[:, :-1], -1, 1) - np.roll(P[:, :-1], 1, 1)
            du = np.concatenate([du, du[:, :1]], 1)
        else:
            du = np.gradient(P, axis=1)
        dv = np.gradient(P, axis=0)
        n = np.cross(du, dv)
        l = np.linalg.norm(n, axis=2, keepdims=True)
        # (where it runs to a point its neighbour's will do)
        bad = l[..., 0] < 1e-12
        n = n / np.maximum(l, 1e-12)
        for i in range(r):
            for j in np.nonzero(bad[i])[0]:
                k = i - 1 if i else i + 1
                n[i, j] = n[k, j]
        if flip:
            n = -n
        q = np.arange(r * c).reshape(r, c) + self.n
        a, b, d, e = q[:-1, :-1].ravel(), q[:-1, 1:].ravel(), q[1:, :-1].ravel(), q[1:, 1:].ravel()
        t = np.concatenate([np.stack([a, b, d], 1), np.stack([b, e, d], 1)])
        if flip:
            t = t[:, ::-1]
        self.V.append(np.concatenate([P.reshape(-1, 3), n.reshape(-1, 3), UV.reshape(-1, 2)], 1))
        self.I.append(t)
        self.n += r * c

    def pack(self):
        V, I = np.concatenate(self.V), np.concatenate(self.I)
        p = V[:, :3]
        area = np.linalg.norm(np.cross(p[I[:, 1]] - p[I[:, 0]], p[I[:, 2]] - p[I[:, 0]]), axis=1)
        I = I[area > 1e-12]
        assert len(V) < 65536
        b = struct.pack('<II', len(V), len(I)) + V.astype('<f4').tobytes() + I.astype('<u2').tobytes()
        return b + bytes(-len(b) % 4), V, I


def spine(z):                               # the back of the blade: straight, then clipped to the point
    t = np.clip((z - 0.166) / (TIP - 0.166), 0, 1)
    return -0.0150 + 0.0165 * t ** 1.35


def edge(z):                                # the edge: a little waist, a belly, the point
    t = np.clip((z - 0.140) / (TIP - 0.140), 0, 1)
    e = 0.0150 - 0.0010 * np.sin(np.clip((z - GUARD) / 0.08, 0, 1) * np.pi)
    return e + (0.0015 - e) * t ** 2.6


def thick(z):
    return 0.0024 * (1 - 0.80 * np.clip((z - 0.15) / (TIP - 0.15), 0, 1) ** 1.6)


def blade(s):
    z = np.concatenate([np.linspace(GUARD - 0.004, 0.150, 26), np.linspace(0.1525, TIP, 40)])
    ys, ye, t = spine(z), edge(z), thick(z)
    h = ye - ys
    heel = smooth(GUARD + 0.004, GUARD + 0.012, z)          # the first centimetre is not ground
    bevel = ye - h * (0.02 + 0.40 * heel)
    clip = smooth(0.160, 0.175, z)                          # the false edge along the clip
    top = ys + h * 0.20 * clip
    w = t * (1 - 0.72 * clip)
    u = (z - z[0]) / (z[-1] - z[0])
    vof = lambda y: BLADE[0] + (BLADE[1] - BLADE[0]) * (y + 0.0165) / 0.0330

    def side(sx, a, xa, b, xb, k):
        f = np.linspace(0, 1, k)[None, :]
        y = a[:, None] * (1 - f) + b[:, None] * f
        x = sx * (xa[:, None] * (1 - f) + xb[:, None] * f)
        P = np.stack([x, y, np.repeat(z[:, None], k, 1)], 2)
        UV = np.stack([np.repeat(u[:, None], k, 1), vof(y)], 2)
        s.grid(P, UV, flip=sx > 0)
    thin = np.full_like(z, 0.00012)
    for sx in (1, -1):
        side(sx, ys, w, top, t, 3)                          # clip
        side(sx, top, t, bevel, t, 5)                       # flat
        side(sx, bevel, t, ye, thin, 4)                     # ground
    f = np.array([-1.0, 0.0, 1.0])[None, :]                 # its back
    P = np.stack([w[:, None] * f, np.repeat(ys[:, None], 3, 1), np.repeat(z[:, None], 3, 1)], 2)
    UV = np.stack([np.repeat(u[:, None], 3, 1), np.repeat(METAL[0] + 0.010 + 0.008 * f, len(z), 0)], 2)
    s.grid(P, UV, flip=True)


def lathe(s, z, rx, ry, row, sides=36, y0=None, u0=0.0, u1=1.0, power=2.0):
    """rings along z, superellipses; row: the texture's"""
    z, rx, ry = (np.asarray(a, float) for a in (z, rx, ry))
    y0 = np.zeros_like(z) if y0 is None else np.asarray(y0, float)
    a = np.linspace(0, 2 * np.pi, sides + 1)
    c, d = np.cos(a), np.sin(a)
    c, d = np.sign(c) * np.abs(c) ** (2 / power), np.sign(d) * np.abs(d) ** (2 / power)
    P = np.stack([rx[:, None] * c, y0[:, None] + ry[:, None] * d, np.repeat(z[:, None], sides + 1, 1)], 2)
    l = np.concatenate([[0], np.cumsum(np.hypot(np.diff(z), np.hypot(np.diff(rx), np.diff(ry))))])
    l = l / l[-1]
    UV = np.stack([np.repeat((u0 + (u1 - u0) * l)[:, None], sides + 1, 1),
                   np.repeat((row[0] + (row[1] - row[0]) * a / (2 * np.pi))[None, :], len(z), 0)], 2)
    s.grid(P, UV, wrap=True, flip=False)


def cap(s, z, rx, ry, row, u, power=2.0, up=True, sides=36):
    lathe(s, [z, z + (1e-6 if up else -1e-6)], [rx, 0.0], [ry, 0.0], row, sides, None, u, u + 0.03, power)


RINGS = 17                                  # of leather, on the tang


def knife():
    s = Shape()
    blade(s)
    # the handle: rings of leather pressed together, a little fuller in the middle
    z = np.linspace(-0.0530, 0.0555, 90)
    t = (z + 0.0530) / 0.1085
    swell = 1 + 0.10 * np.sin(np.pi * np.clip(t, 0, 1)) - 0.06 * np.exp(-((t - 0.88) / 0.07) ** 2)
    ring = np.abs(((t * RINGS) % 1) - 0.5) * 2
    groove = 0.00055 * smooth(0.80, 1.0, ring)
    lathe(s, z, 0.0102 * swell - groove, 0.0138 * swell - groove, GRIP, 40, power=2.3)
    brass = (METAL[0] + 0.024, METAL[0] + 0.066)
    # the guard: a plate, rounded, longer to the edge's side
    g = [0.0545, 0.0547, 0.0556, 0.0572, 0.0590, 0.0606, 0.0615, 0.0617]
    k = np.array([0.0, 0.90, 0.975, 1.0, 1.0, 0.975, 0.90, 0.0])
    lathe(s, g, 0.0098 * k, 0.0245 * k, brass, 44, np.full(8, 0.0030), 0.02, 0.45, 2.6)
    # the pommel
    p = [-0.0522, -0.0524, -0.0536, -0.0560, -0.0600, -0.0640, -0.0662, -0.0672, -0.0674]
    k = np.array([0.0, 0.86, 0.97, 1.0, 0.99, 0.94, 0.82, 0.55, 0.0])
    lathe(s, p[::-1], 0.0118 * k[::-1], 0.0152 * k[::-1], brass, 40, None, 0.50, 0.93, 2.4)
    return s


def sheath():
    s = Shape()
    z = np.concatenate([np.linspace(0.0640, 0.0700, 5), np.linspace(0.0720, 0.225, 44), [0.2310, 0.2360, 0.2395, 0.2410, 0.2412]])
    narrow = smooth(0.150, 0.2385, z)
    ry = 0.0215 * (1 - 0.62 * narrow ** 1.5)
    rx = 0.0068 * (1 - 0.35 * narrow)
    lip = 1 + 0.10 * np.exp(-((z - 0.0665) / 0.0028) ** 2)
    end = np.ones_like(z)
    end[-4:] = [0.90, 0.62, 0.30, 0.0]
    y0 = -0.0060 * narrow
    lathe(s, z, rx * lip * end, ry * (1 + 0.4 * (lip - 1)) * end, SHEATH, 44, y0, 0.0, 0.93, 3.0)
    # its mouth, dark
    lathe(s, [0.0640, 0.0642, 0.0720, 0.0721][::-1], np.array([0.0068, 0.0040, 0.0036, 0.0])[::-1] * 1.05,
          np.array([0.0215, 0.0175, 0.0170, 0.0])[::-1], (0.990, 0.9955), 44, None, 0.95, 0.995, 3.0)
    return s


# ---- what is on it -----------------------------------------------------------------

def noise(h, w, fy, fx, octaves=4, wrap=True):
    """soft noise, fy by fx waves over the picture"""
    a = np.zeros((h, w))
    amp = 1.0
    for _ in range(octaves):
        g = rng.random((int(fy) + 1, int(fx) + 1))
        if wrap:
            g[-1], g[:, -1] = g[0], g[:, 0]
        im = Image.fromarray(np.float32(g)).resize((w, h), Image.BICUBIC)
        a += amp * (np.asarray(im, float) - 0.5)
        amp *= 0.5
        fy, fx = min(fy * 2, h - 1), min(fx * 2, w - 1)
    return a


def rows(band):
    a, b = int(round(band[0] * N)), int(round(band[1] * N))
    return a, b, b - a


col = np.zeros((N, N, 3)) + 90.0
height = np.zeros((N, N))                   # in texels
arm = np.zeros((N, N, 3))                   # shade, roughness, metal
arm[..., 0], arm[..., 1], arm[..., 2] = 1.0, 0.5, 0.0
U = (np.arange(N) + 0.5) / N


def steel(a, b, base, tint, rough):
    n = b - a
    brushed = noise(n, N, max(n // 3, 2), 10, 3)
    cloud = noise(n, N, 4, 14, 4)
    c = base + 9 * brushed + 10 * cloud
    col[a:b] = c[..., None] * np.array(tint)
    arm[a:b, :, 1] = np.clip(rough + 0.10 * brushed + 0.16 * cloud, 0.12, 0.9)
    arm[a:b, :, 2] = 1.0
    height[a:b] += 0.35 * brushed
    # scratches of use
    for _ in range(90):
        x, y, l, k = rng.random() * N, a + rng.random() * n, rng.integers(20, 170), rng.normal(0, 0.16)
        xs = np.arange(l)
        X, Y = (x + xs).astype(int) % N, (y + xs * k).astype(int)
        ok = (Y >= a) & (Y < b)
        height[Y[ok], X[ok]] -= 0.5 * rng.random()
        col[Y[ok], X[ok]] += rng.uniform(-14, 22)
        arm[Y[ok], X[ok], 1] += 0.10


# the blade
a, b, n = rows(BLADE)
steel(a, b, 188, (0.985, 0.995, 1.0), 0.27)
z = (GUARD - 0.004) + U * (TIP - GUARD + 0.004)
y = (np.arange(n) + 0.5) / n * 0.0330 - 0.0165
Z, Y = np.meshgrid(z, y)
ys, ye = spine(Z), edge(Z)
hh = ye - ys
heel = smooth(GUARD + 0.004, GUARD + 0.012, Z)
bev = ye - hh * (0.02 + 0.40 * heel)
# a fuller along the back, with round ends
fy, fr = -0.0066, 0.0025
along = np.maximum(np.maximum(GUARD + 0.016 - Z, Z - 0.156), 0)
f = np.hypot(Y - fy, along) / fr
dent = np.where(f < 1, 1 - f * f, 0)
height[a:b] -= 26 * dent
arm[a:b, :, 0] *= 1 - 0.45 * dent
col[a:b] *= (1 - 0.16 * dent)[..., None]
ground = smooth(0, 0.0004, Y - bev)                         # the ground part is brighter,
col[a:b] += (15 * ground)[..., None]
arm[a:b, :, 1] -= 0.07 * ground
very = smooth(0.0012, 0.0005, ye - Y)                       # the edge itself brightest
col[a:b] += (34 * very)[..., None]
arm[a:b, :, 1] = np.clip(arm[a:b, :, 1] - 0.10 * very, 0.10, 1)
line = np.exp(-((Y - bev) / 0.00018) ** 2)
col[a:b] -= (24 * line)[..., None]
dark = smooth(GUARD + 0.010, GUARD - 0.002, Z)              # it is dull by the guard
col[a:b] *= (1 - 0.30 * dark)[..., None]
arm[a:b, :, 0] *= 1 - 0.35 * dark

# the handle
a, b, n = rows(GRIP)
t = U * RINGS
which = np.floor(t).astype(int)
tone = rng.normal(0, 1, RINGS + 1)[which]
grain = noise(n, N, 90, 150, 3)
stain = noise(n, N, 5, 9, 4)
hand = np.sin(np.pi * U) ** 0.7                             # polished where the hand is
L = 1 + 0.10 * tone[None, :] + 0.24 * stain + 0.10 * grain
col[a:b] = np.array([112, 66, 38])[None, None, :] * np.clip(L, 0.4, 1.7)[..., None]
r = np.abs((t % 1) - 0.5) * 2
gr = smooth(0.80, 1.0, r)[None, :]
col[a:b] *= (1 - 0.62 * gr)[..., None]
arm[a:b, :, 0] = 1 - 0.55 * gr
arm[a:b, :, 1] = np.clip(0.60 - 0.16 * hand[None, :] + 0.20 * grain + 0.10 * stain + 0.2 * gr, 0.25, 0.95)
arm[a:b, :, 2] = 0
height[a:b] = 2.2 * grain - 7 * gr
for _ in range(60):                                         # knocks
    x, y_, q = rng.integers(0, N), rng.integers(0, n), rng.uniform(3, 11)
    yy, xx = np.ogrid[:n, :N]
    d = np.exp(-(((yy - y_) / q) ** 2 + ((xx - x) / (q * rng.uniform(0.5, 1.8))) ** 2))
    height[a:b] -= 2.6 * d
    col[a:b] *= (1 - 0.14 * d)[..., None]

# the blade's back, and the brass
a, b, n = rows(METAL)
steel(a, b, 172, (0.98, 0.99, 1.0), 0.36)
ba = a + int(0.0215 * N)
steel(ba, b, 196, (1.0, 0.80, 0.47), 0.34)
m = b - ba
tar = noise(m, N, 7, 26, 4)
tarnish = smooth(0.08, 0.5, tar)
col[ba:b] *= (1 - 0.42 * tarnish)[..., None] * np.array([1.0, 0.97, 0.90])
arm[ba:b, :, 1] = np.clip(arm[ba:b, :, 1] + 0.28 * tarnish, 0.15, 0.95)
arm[ba:b, :, 0] = 1 - 0.25 * tarnish

# the sheath
a, b, n = rows(SHEATH)
grain = noise(n, N, 150, 220, 3)
stain = noise(n, N, 6, 8, 5)
fold = noise(n, N, 26, 12, 3)
L = 1 + 0.30 * stain + 0.16 * grain + 0.08 * fold
col[a:b] = np.array([84, 50, 30])[None, None, :] * np.clip(L, 0.35, 1.8)[..., None]
arm[a:b, :, 0] = 1.0
arm[a:b, :, 1] = np.clip(0.58 + 0.16 * grain - 0.12 * stain, 0.3, 0.95)
arm[a:b, :, 2] = 0
height[a:b] = 2.6 * grain + 1.8 * fold
ang = (np.arange(n) + 0.5) / n                              # round it: the edge's side is at a quarter
from_edge = np.abs(ang - 0.25)
seam = np.exp(-(from_edge / 0.006) ** 2)
height[a:b] -= (9 * seam)[:, None]
col[a:b] *= (1 - 0.5 * seam)[:, None, None]
STITCH = 46
for sgn in (-1, 1):                                         # and stitched on both sides of it
    at = 0.25 + sgn * 0.050
    dv = (ang - at) * n
    du = ((U / 0.90 * STITCH) % 1 - 0.5) * (0.90 / STITCH * N)
    run = (U > 0.045) & (U < 0.86)
    q = np.maximum(np.abs(du) - 11, 0)
    d = np.hypot(q[None, :], dv[:, None])
    thread = np.where(run[None, :], np.clip(1 - (d / 5.0) ** 2, 0, 1), 0)
    ditch = np.where(run[None, :], np.exp(-(dv[:, None] / 9.0) ** 2), 0)
    height[a:b] += 9 * np.sqrt(thread) - 5 * ditch
    col[a:b] *= (1 - 0.35 * ditch * (thread <= 0))[..., None]
    col[a:b] = col[a:b] * (1 - (thread > 0.05))[..., None] + np.array([196, 172, 128]) * (0.72 + 0.28 * thread[..., None]) * (thread > 0.05)[..., None]
band = smooth(0.012, 0.016, U) * smooth(0.046, 0.042, U)    # the mouth is folded over
height[a:b] += 8 * band[None, :]
wear = smooth(0.80, 0.93, U)[None, :] * (0.5 + noise(n, N, 20, 30, 3))
col[a:b] *= (1 + 0.35 * np.clip(wear, 0, 1))[..., None]
c = int(0.989 * N)
col[c:b], arm[c:b], height[c:b] = [16, 11, 8], [0.35, 0.95, 0.0], 0

gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.5
gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 0.5
nor = np.stack([-gx * 0.55, gy * 0.55, np.ones_like(gx)], 2)
nor /= np.linalg.norm(nor, axis=2, keepdims=True)

COL = Image.fromarray(np.uint8(np.clip(col, 0, 255)))
NOR = Image.fromarray(np.uint8(np.clip(nor * 127.5 + 127.5, 0, 255)))
ARM = Image.fromarray(np.uint8(np.clip(arm * 255, 0, 255)))


def dxt(im, kind):
    f = io.BytesIO()
    im.save(f, 'DDS', pixel_format=kind)
    return f.getvalue()[128:]


def texture(im, kind, size, normal=False):  # (as p38.py)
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


body = b''
for name, s in (('knife', knife()), ('sheath', sheath())):
    b, V, I = s.pack()
    print(name, len(V), 'vertices', len(I), 'triangles', V[:, :3].min(0).round(4), V[:, :3].max(0).round(4))
    body += b
body += texture(COL, 'DXT1', 1024) + texture(NOR, 'DXT5', 1024, True) + texture(ARM, 'DXT1', 1024)
open(out, 'wb').write(struct.pack('<II', 0x4e4b464e, 1) + body)
print(out, len(body) + 8)
if len(sys.argv) > 2:
    Image.fromarray(np.concatenate([np.asarray(i.resize((900, 900))) for i in (COL, NOR, ARM)], 1)).save(sys.argv[2])
