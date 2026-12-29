#!/usr/bin/env python3
"""p38.py -- M-P8-21 (docs/MODERN.md): makes native/arms/p38.gun, the pistol drawn
in the place of the Walther P38, out of "Service Pistol" by Mateusz Sadek
(Poly Haven, https://polyhaven.com/a/service_pistol, CC0: public domain).

    p38.py <directory with service_pistol_2k.gltf> native/arms/p38.gun

Nothing of the game's own models is in the file. What stands below of them is
where their joints are, measured, so that the slide goes with the slide's and
the magazine with the magazine's.
"""
import io, json, struct, sys
import numpy as np
from PIL import Image

src, out = sys.argv[1].rstrip('/') + '/', sys.argv[2]
g = json.load(open(src + 'service_pistol_2k.gltf'))
raw = open(src + g['buffers'][0]['uri'], 'rb').read()


def accessor(i):
    a = g['accessors'][i]
    v = g['bufferViews'][a['bufferView']]
    n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3}[a['type']]
    t = {5126: '<f4', 5123: '<u2', 5125: '<u4'}[a['componentType']]
    return np.frombuffer(raw, t, a['count'] * n, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(-1, n)


def part(name, laid_out=False):
    n = next(n for n in g['nodes'] if n['name'] == 'service_pistol_' + name)
    p = g['meshes'][n['mesh']]['primitives'][0]
    a = p['attributes']
    at = np.zeros(3) if laid_out else np.array(n.get('translation', [0, 0, 0]))
    return (accessor(a['POSITION']) + at, accessor(a['NORMAL']).astype(float),
            accessor(a['TEXCOORD_0']).astype(float), accessor(p['indices']).reshape(-1, 3).astype(int))


# Metres, muzzle along x, up y, right z -> as the weapon is held (right, up,
# forward; from the middle of the fist), in the first-person models' size.
SIZE, MUZZLE, BORE = 6.3, 1.206, 0.452
BACK = 0.055                                # so that the grip lies in the hand as the old one's does;
FROM = 0.80                                 # the barrel, from here on, is as much longer


def held(p, back=0.0):
    q = np.stack([p[:, 2] * SIZE, (p[:, 1] - 0.061) * SIZE + BORE, (p[:, 0] - 0.1738) * SIZE + MUZZLE - BACK], 1)
    t = np.clip((q[:, 2] - FROM) / 0.12, 0, 1)
    q[:, 2] += BACK * t - back
    return q


#        the part, its joint in the first-person model, in the world's, set back
PARTS = [('pistol_a', 45, 1, 0.0), ('slide_a', 56, 1, 0.0), ('hammer_a', 51, 1, 0.0),
         ('trigger_a', 47, 1, 0.05), ('magazine_empty', 52, 1, 0.0)]

JOINTS = json.load(open(__file__.rsplit('/', 1)[0] + '/p38_joints.json'))


def shape(which):
    V, I, n0 = [], [], 0
    for name, pv, hh, back in PARTS:
        p, n, uv, t = part(name, name.startswith('magazine'))
        p, n = held(p, back), n[:, [2, 1, 0]]
        node = pv if which == 'pv' else hh
        J = np.array(JOINTS[which]['joints'][str(node)])        # held -> the joint's own axes
        W = np.array(JOINTS[which]['model'])                    # held -> the model
        one = np.ones((len(p), 1))
        lp, wp = (np.c_[p, one] @ J.T)[:, :3], (np.c_[p, one] @ W.T)[:, :3]

        def turn(M, a):
            a = a @ np.linalg.inv(M[:3, :3])                    # (inverse transpose, for a row)
            return a / np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-9)
        V.append(np.c_[wp, turn(W, n), lp, turn(J, n), uv, np.full(len(p), node)])
        I.append(t[:, [0, 2, 1]] + n0)
        n0 += len(p)
    V, I = np.concatenate(V), np.concatenate(I)
    b = struct.pack('<II', len(V), len(I))
    f = np.zeros(len(V), dtype=[('f', '<f4', 14), ('n', '<u4')])
    f['f'], f['n'] = V[:, :14], V[:, 14]
    assert len(V) < 65536
    b += f.tobytes() + I.astype('<u2').tobytes()
    print(which, len(V), 'vertices', len(I), 'triangles')
    return b + bytes(-len(b) % 4)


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
            c = np.stack([v[..., 1]] * 3 + [v[..., 0]], 2)      # y in the colour, x in the alpha
        b += dxt(Image.fromarray(np.uint8(c + 0.5), 'RGBA' if normal else 'RGB'), kind)
        levels += 1
        size //= 2
        a = a.reshape(size, 2, size, 2, -1).mean((1, 3))
    return struct.pack('<4I', size * 2 << (levels - 1), levels, len(b), kind == 'DXT5') + b


T = src + 'textures/service_pistol_%s_2k.jpg'
body = shape('pv') + shape('hh')
body += texture(Image.open(T % 'diff').convert('RGB'), 'DXT1', 2048)
body += texture(Image.open(T % 'nor_gl').convert('RGB'), 'DXT5', 2048, True)
body += texture(Image.open(T % 'arm').convert('RGB'), 'DXT1', 1024)
open(out, 'wb').write(struct.pack('<II', 0x4e47464e, 1) + body)
print(out, len(body) + 8)
