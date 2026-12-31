"""perfume.py -- M-P8-40: the three perfume bottles, for perfume_sleep.py, _stun.py and _acid.py.  See forge.py.
In a frame of their own: y up, z to where they spray."""
from forge import *

DEEP = .0


def stopper(z, neck):
    """what every one of them has on its neck: a collar, a ball that sprays, a hose, a bulb to squeeze"""
    with laid(UPRIGHT, (0, 0, z)):
        lathe([(neck, .030), (neck, .052, .6), (neck + .006, .057, 1), (neck + .034, .057, 1), (neck + .040, .052, .6), (neck + .044, .036), (neck + .050, .032), (.064, .030), (.068, .040, .8), (.078, .040, .8), (.084, .026), (.112, .020)], BRASS, 'base', sides=44)
        t = np.linspace(-1.25, 1.35, 15)
        lathe([(.132 + .033 * np.sin(a), .031 * np.cos(a)) for a in t] + [(.170, .004, .6), (.172, 0.0)], BRASS, 'ball', sides=36)
    lathe([(z + .026, .0120), (z + .034, .0125, .8), (z + .040, .0110, .6), (z + .044, .0080, .6), (z + .050, .0085, .8), (z + .052, .0050, .8), (z + .049, .0040)], BRASS, 'nozzle', (0, .131), sides=22)
    lathe([(z + .0495, .0042), (z + .0490, 0.0)], INSIDE, 'nozzle', (0, .131), sides=12)
    # the hose, and the bulb in its net
    u = np.linspace(0, 1, 20)
    a, b, c, d = np.array([z - .022, .142]), np.array([z - .055, .150]), np.array([z - .060, .185]), np.array([z - .093, .206])
    q = ((1 - u) ** 3)[:, None] * a + (3 * u * (1 - u) ** 2)[:, None] * b + (3 * u * u * (1 - u))[:, None] * c + (u ** 3)[:, None] * d
    tube(np.stack([0 * u, q[:, 1], q[:, 0]], 1), .0090, CORD, 'link', sides=14)
    limb([(z - .088, .201, .013, .013), (z - .108, .215, .015, .015)], BRASS, 'bulb', 2.0, 24, ends=(1, 1))
    n = len(P)
    limb([(z - .106, .213, .018, .018), (z - .124, .227, .044, .044), (z - .160, .255, .074, .072), (z - .200, .287, .083, .081), (z - .238, .316, .070, .069), (z - .262, .336, .040, .040), (z - .270, .342, .016, .016)], CORD, 'bulb', 2.0, 48, k=8, dome=.8)
    for i in range(n, len(P)):              # its cheeks go in
        PART[i] = ['left' if x < -.040 else 'right' if x > .040 else 'bulb' for x in P[i][:, 0]]
    # a tassel's knob at its end
    limb([(z - .270, .342, .010, .010), (z - .284, .353, .015, .015), (z - .296, .362, .008, .008)], BRASS, 'bulb', 2.0, 20)


def dress(c, z):
    """the net over the bulb and round the hose; what the brass has"""
    co = c.kind(CORD)
    ax = np.array([.776, -.630])            # from its end to its mouth (z, y)
    a = (c.Z - z + .185) * ax[0] + (c.Y - .275) * ax[1]
    b = np.arctan2(c.X, (c.Z - z + .185) * ax[1] - (c.Y - .275) * ax[0]) / (2 * np.pi)
    bulb = co & c.of('bulb', 'left', 'right')
    for s in (1, -1):
        c.put(bulb, .0030 * smooth(.62, .90, np.abs(((b * 14 + s * a / .036) % 1) - .5) * 2))
        c.put(co & c.of('link'), -.0014 * smooth(.35, .8, np.abs((((c.Y + c.Z) / .012 + s * c.X * 40) % 1) - .5) * 2))
    ba = c.of('base') & c.kind(BRASS)
    r = np.arctan2(c.X, c.Z - z)
    c.put(ba & (np.abs(c.N[..., 1]) < .5) & (c.Y < .060), -.0022 * (np.abs((r * 30 / (2 * np.pi)) % 1 - .5) < .2))


def done(name, z, detail, joints, look):
    base, link, ball, nozzle = joints
    J = {'base': (base, 0), 'link': (link, 0), 'ball': (ball, 0), 'nozzle': (nozzle, 0), 'bulb': (5, 0), 'left': (7, 0), 'right': (8, 0)}

    def all_(c):
        dress(c, z)
        detail(c)
    finish(name, J, all_, 1024, look=look)
