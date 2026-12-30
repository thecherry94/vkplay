"""What the workshop puts into the hatches of a fighter (src/scenes/space/mounts.cpp says where each part is and how it moves). Seen from two metres away.

    python3 tools/space/arms.py assets/models/space

Writes arms.gltf and arms.bin. Each object lies in the frame of the part whose place it takes, looks along -z, and stays within that part's box, so that it goes through the same hatch: a laser 0.27 to each side and from -0.95 to 1.02,
a gun 0.21 and from -1.40 to 1.64, its barrel 0.128 around and from -2.18 to 0.30. All have the same six materials, since things of one run must have equally many. Needs numpy.
"""
import math
import sys

import numpy as np

from girders import *           # noqa: F401,F403

seed(99)
X, Y, Z = np.eye(3)
V = lambda *p: np.array(p, float)
WORN = {"metallicRoughnessTexture": {"index": 2, "extensions": {"KHR_texture_transform": {"scale": [22, 22]}}}, "metallicFactor": 1}
SCRATCHED = {"normalTexture": {"index": 1, "scale": 0.35, "extensions": {"KHR_texture_transform": {"scale": [22, 22]}}}}
worn = lambda c, rough, metal: {"pbrMetallicRoughness": {**WORN, "metallicFactor": metal, "roughnessFactor": rough, "baseColorFactor": [*c, 1]}, **SCRATCHED}
materials.update({"shell": worn((0.56, 0.55, 0.51), 1.0, 0.0), "steel": {"pbrMetallicRoughness": {"baseColorFactor": [0.36, 0.37, 0.39, 1], "metallicFactor": 1, "roughnessFactor": 0.36}, **SCRATCHED},
                  "black": {"pbrMetallicRoughness": {"baseColorFactor": [0.035, 0.036, 0.040, 1], "metallicFactor": 0.3, "roughnessFactor": 0.5}, **SCRATCHED}, "copper": {"pbrMetallicRoughness": {"baseColorFactor": [0.62, 0.30, 0.16, 1], "metallicFactor": 1, "roughnessFactor": 0.30}},
                  "orange": worn((0.62, 0.20, 0.035), 1.0, 0.0), "lit": shine([0.45, 1, 0.75], 2.2)})
ALL = ("shell", "steel", "black", "copper", "orange", "lit")
objects = {}


def done(name):
    """All that has been laid down since the last one, with a speck of each material that it lacks, hidden in its middle."""
    for m in ALL:
        if m not in parts:
            box(m, V(0, 0, 0), X, Y, Z, (0.002, 0.002, 0.002))
    objects[name] = taken()


def rod(m, z0, z1, r, r1=None, x=0.0, y=0.0, n=24):
    tube(m, V(x, y, z0), V(x, y, z1), r, r1, n=n)


def block(m, x, y, z, half, cut=0.012):
    box(m, V(x, y, z), X, Y, Z, half, cut)


def bolts(z, r, many, size=0.011, turned=0.0):
    for k in range(many):
        a = turned + 2 * math.pi * k / many
        d = V(math.cos(a), math.sin(a), 0)
        tube("steel", d * (r - 0.004) + Z * z, d * (r + 0.008) + Z * z, size, n=6)


def cable(points, r=0.012, m="copper"):
    for a, b in zip(points, points[1:]):
        tube(m, V(*a), V(*b), r, n=8, caps=False)
        tube(m, V(*b) - unit(V(*b) - V(*a)) * r * 0.4, V(*b) + unit(V(*b) - V(*a)) * r * 0.4, r * 1.02, n=8)


def hinge():
    tube("steel", V(-0.27, 0, 0), V(0.27, 0, 0), 0.050, n=20)
    for s in (-1, 1):
        tube("black", V(s * 0.215, 0, 0), V(s * 0.262, 0, 0), 0.095, n=24), bolts_x(s * 0.262, s)


def bolts_x(x, s):
    for k in range(6):
        a = math.pi / 3 * k
        tube("steel", V(x, 0.07 * math.cos(a), 0.07 * math.sin(a)), V(x + s * 0.006, 0.07 * math.cos(a), 0.07 * math.sin(a)), 0.009, n=6)


# ---- Pulse laser: three slim barrels in a drum, a rack of capacitors at each side -------------------------------------
hinge()
block("shell", 0, 0.02, 0.36, (0.165, 0.175, 0.42), 0.05), block("black", 0, -0.10, 0.30, (0.185, 0.055, 0.46), 0.015), block("orange", 0, 0.198, 0.30, (0.055, 0.006, 0.20), 0.003)
for s in (-1, 1):
    for k in range(5):
        z = 0.06 + 0.145 * k
        tube("copper", V(s * 0.205, -0.03, z), V(s * 0.205, 0.115, z), 0.047, n=18), tube("black", V(s * 0.205, 0.115, z), V(s * 0.205, 0.132, z), 0.036, n=14), tube("steel", V(s * 0.205, -0.048, z), V(s * 0.205, -0.03, z), 0.052, n=18)
    block("steel", s * 0.205, -0.066, 0.35, (0.052, 0.014, 0.37), 0.006)
for k in range(11):
    block("steel", 0, 0.03, 0.80 + 0.019 * k, (0.15 - 0.002 * k, 0.15 - 0.002 * k, 0.0045), 0)
rod("black", 0.76, 1.01, 0.10), rod("lit", 1.008, 1.016, 0.055)
rod("steel", -0.18, 0.0, 0.150, n=36), rod("black", -0.215, -0.18, 0.162, n=36), bolts(-0.10, 0.150, 12)
for k in range(3):
    a = math.pi / 2 + 2 * math.pi * k / 3
    x, y = 0.078 * math.cos(a), 0.078 * math.sin(a)
    rod("steel", -0.86, -0.18, 0.040, x=x, y=y), rod("black", -0.945, -0.84, 0.052, x=x, y=y), rod("lit", -0.948, -0.944, 0.026, x=x, y=y, n=16)
    for z in (-0.72, -0.60, -0.48):
        rod("copper", z, z + 0.035, 0.050, x=x, y=y)
for z in (-0.80, -0.36):
    rod("black", z, z + 0.045, 0.142, n=30), bolts(z + 0.022, 0.142, 9)
cable([(0.10, 0.12, 0.0), (0.135, 0.14, -0.10), (0.125, 0.13, -0.30), (0.11, 0.09, -0.40)]), cable([(-0.10, 0.12, 0.0), (-0.135, 0.14, -0.10), (-0.125, 0.13, -0.30), (-0.11, 0.09, -0.40)])
done("arm_pulse")

# ---- Lance: one long rod in five heavy coils, a drum that takes a second to fill ----------------------------------------
hinge()
rod("shell", 0.17, 0.80, 0.235, n=40), rod("shell", 0.80, 0.92, 0.235, 0.15, n=40), rod("shell", 0.09, 0.17, 0.17, 0.235, n=40), rod("black", 0.92, 1.0, 0.11), rod("lit", 1.0, 1.008, 0.05)
for z in (0.24, 0.49, 0.74):
    rod("steel", z, z + 0.028, 0.247, n=40), bolts(z + 0.014, 0.247, 14)
for k in range(8):
    a = 2 * math.pi * (k + 0.5) / 8
    d = V(math.cos(a), math.sin(a), 0)
    box("black" if k % 4 else "orange", d * 0.238 + Z * 0.375, np.cross(Z, d), Z, d, (0.045, 0.085, 0.007), 0.004)
    box("lit" if k % 2 else "black", d * 0.238 + Z * 0.62, np.cross(Z, d), Z, d, (0.010, 0.075, 0.005))
rod("steel", -0.90, 0.10, 0.030), rod("black", -0.945, -0.86, 0.066, 0.075), rod("lit", -0.949, -0.944, 0.040, n=20)
for k in range(5):
    z = -0.80 + 0.165 * k
    rod("copper", z, z + 0.075, 0.112 + 0.010 * k, n=36), rod("black", z - 0.012, z, 0.128 + 0.010 * k, n=36), rod("black", z + 0.075, z + 0.087, 0.128 + 0.010 * k, n=36)
for k in range(4):
    a = math.pi / 4 + math.pi / 2 * k
    d = V(math.cos(a), math.sin(a), 0)
    tube("steel", d * 0.150 - Z * 0.86, d * 0.195 + Z * 0.12, 0.017, n=10)
for s in (-1, 1):
    cable([(s * 0.14, 0.17, 0.20), (s * 0.19, 0.17, 0.06), (s * 0.17, 0.12, -0.10), (s * 0.13, 0.08, -0.16)], 0.020, "black"), cable([(s * 0.11, 0.20, 0.20), (s * 0.15, 0.20, 0.02), (s * 0.12, 0.16, -0.24), (s * 0.10, 0.09, -0.32)], 0.013)
done("arm_lance")

# ---- Scatter gun: a drum of shells, a short fat barrel with a jacket ------------------------------------------------------
block("shell", 0, 0.02, -0.55, (0.175, 0.165, 0.62), 0.045), block("black", 0, 0.02, 0.36, (0.13, 0.13, 0.36), 0.03), block("steel", 0, 0.195, -0.55, (0.05, 0.012, 0.55), 0.004)
tube("steel", V(0, 0.0, 0.18), V(0, 0.0, 0.66), 0.205, n=40), tube("black", V(0, 0, 0.16), V(0, 0, 0.18), 0.19, n=36), tube("black", V(0, 0, 0.66), V(0, 0, 0.68), 0.19, n=36)
for k in range(12):
    a = 2 * math.pi * k / 12
    x, y = 0.158 * math.cos(a), 0.158 * math.sin(a)
    rod("orange", 0.675, 0.692, 0.030, x=x, y=y, n=14), rod("copper", 0.690, 0.697, 0.016, x=x, y=y, n=10)
block("shell", 0, 0, 1.02, (0.12, 0.12, 0.30), 0.03), block("orange", 0.0, 0.124, 1.02, (0.05, 0.004, 0.18), 0.002)
for k in range(7):
    block("black", 0, 0.0, 1.36 + 0.036 * k, (0.115, 0.115, 0.008), 0)
for s in (-1, 1):
    block("black", s * 0.180, 0.03, -0.70, (0.010, 0.055, 0.22), 0.004), tube("steel", V(s * 0.14, -0.12, -1.38), V(s * 0.14, -0.12, 0.30), 0.028, n=14), tube("black", V(s * 0.14, -0.12, -0.40), V(s * 0.14, -0.12, 0.10), 0.042, n=16)
    for k in range(4):
        tube("steel", V(s * 0.176, 0.13, -1.05 + 0.33 * k), V(s * 0.186, 0.13, -1.05 + 0.33 * k), 0.013, n=6)
done("arm_scatter")
rod("steel", -2.02, 0.28, 0.092, n=36), rod("black", -2.17, -1.98, 0.126, 0.108, n=36), rod("black", -2.176, -2.168, 0.082, n=30)
for k in range(9):                              # the jacket: rings and staves with air between them
    rod("black", -1.86 + 0.17 * k, -1.83 + 0.17 * k, 0.122, n=30)
for k in range(8):
    a = 2 * math.pi * k / 8
    tube("steel", V(0.113 * math.cos(a), 0.113 * math.sin(a), -1.86), V(0.113 * math.cos(a), 0.113 * math.sin(a), -0.46), 0.010, n=8)
rod("orange", -0.44, -0.38, 0.120, n=30)
done("arm_scatter_barrel")

# ---- Rail gun: two rails with nothing between them, and all that has to be charged -----------------------------------------
block("shell", 0, 0.0, 0.55, (0.17, 0.17, 0.52), 0.05), block("black", 0, 0.0, -0.45, (0.12, 0.15, 0.55), 0.02), block("shell", 0, 0.155, -0.50, (0.10, 0.045, 0.50), 0.02), block("orange", 0, 0.203, -0.72, (0.045, 0.004, 0.14), 0.002)
for s in (-1, 1):
    for k in range(4):
        z = -0.86 + 0.235 * k
        block("copper", s * 0.150, 0, z, (0.030, 0.085, 0.078), 0.014), block("black", s * 0.150, 0, z + 0.117, (0.040, 0.105, 0.022), 0.006)
    cable([(s * 0.12, 0.13, 0.12), (s * 0.18, 0.12, 0.0), (s * 0.19, 0.11, -0.55), (s * 0.15, 0.11, -0.95)], 0.018, "black"), cable([(s * 0.15, -0.11, 0.10), (s * 0.18, -0.13, 0.0), (s * 0.18, -0.13, -0.60), (s * 0.13, -0.12, -1.0)], 0.018)
    block("black", s * 0.174, 0.02, 0.52, (0.008, 0.07, 0.36), 0.003)
    for k in range(6):
        block("lit" if k < 4 else "black", s * 0.184, 0.02, 0.26 + 0.10 * k, (0.003, 0.018, 0.032))
rod("steel", 1.06, 1.42, 0.13, 0.11, n=30), rod("black", 1.42, 1.62, 0.09, n=24)
for z in (1.12, 1.22, 1.32):
    rod("copper", z, z + 0.04, 0.140, n=30)
rod("black", -1.39, -1.30, 0.145, n=30), bolts(-1.345, 0.145, 10)
done("arm_rail")
for s in (-1, 1):
    block("steel", 0, s * 0.066, -0.93, (0.052, 0.030, 1.20), 0.010), block("copper", 0, s * 0.033, -0.95, (0.034, 0.006, 1.18), 0.002)
    block("steel", 0, s * 0.064, -2.12, (0.044, 0.022, 0.055), 0.012)
for k in range(8):                              # what holds them apart; it does not touch the way between them
    z = -1.95 + 0.27 * k
    for s in (-1, 1):
        block("black", s * 0.070, 0, z, (0.016, 0.104, 0.034), 0.006), block("black", 0, s * 0.103, z, (0.070, 0.010, 0.034), 0.004)
rod("black", 0.06, 0.28, 0.120, n=30)
for s in (-1, 1):
    block("lit", s * 0.088, 0, -1.0, (0.002, 0.006, 0.86))
done("arm_rail_barrel")

# ---- The pod under a wing: a long shell, open below, with two doors. Its frame: the middle of its roof, where the wing is ----
L0, L1, W, D = -2.05, 2.05, 0.54, 0.52
for s in (-1, 1):
    block("shell", s * (W - 0.022), -D / 2, 0.0, (0.022, D / 2 - 0.02, 1.62), 0.008), block("black", s * (W - 0.055), -D / 2, 0.0, (0.012, D / 2 - 0.05, 1.58), 0.004)
    for k in range(5):
        block("steel", s * (W - 0.075), -D / 2, -1.3 + 0.65 * k, (0.016, D / 2 - 0.05, 0.022), 0.004)
    block("orange", s * (W + 0.001), -0.10, -0.9, (0.003, 0.028, 0.42), 0.001), block("steel", s * (W - 0.02), -D + 0.012, 0.0, (0.020, 0.012, 1.60), 0.004)
block("shell", 0, 0.015, 0, (W - 0.01, 0.030, 1.62), 0.01), block("black", 0, -0.030, 0, (W - 0.07, 0.014, 1.56), 0.004), block("shell", 0, 0.10, 0.1, (0.20, 0.10, 1.05), 0.05)
block("lit", 0.0, -0.047, 0.0, (0.010, 0.004, 1.3))
for z0, z1, w0, t0, d0, w1, t1, d1 in ((-1.61, -1.86, W, 0.045, -D, 0.40, -0.01, -0.44), (-1.86, L0, 0.40, -0.01, -0.44, 0.18, -0.10, -0.33), (1.61, 1.90, W, 0.045, -D, 0.42, -0.01, -0.44), (1.90, L1, 0.42, -0.01, -0.44, 0.26, -0.08, -0.36)):
    # One end of it after the other: how wide it is, its upper and its lower edge.
    a = [V(-w0, t0, z0), V(w0, t0, z0), V(w0, d0, z0), V(-w0, d0, z0)]
    b = [V(-w1, t1, z1), V(w1, t1, z1), V(w1, d1, z1), V(-w1, d1, z1)]
    for k in range(4):
        q = (a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k])
        middle, out = sum(q) / 4, sum(q) / 4 - V(0, -D / 2, (z0 + z1) / 2)
        n = np.cross(q[1] - q[0], q[3] - q[0])
        quad("shell", *(q if n @ out > 0 else (q[1], q[0], q[3], q[2])))
    e = b if z1 in (L0, L1) else []
    if len(e):
        quad("black", *(e[::-1] if z1 > 0 else e))
for s in (-1, 1):                               # its inner ends, so that nobody looks into nothing
    block("black", 0, -D / 2, s * 1.60, (W - 0.03, D / 2 - 0.02, 0.014), 0.004)
done("arm_pod")
# A door: it hangs on the pod's edge, which is its own x = 0, and reaches inwards. Both are the same; one is turned round.
block("shell", 0.262, -0.012, 0, (0.255, 0.012, 1.57), 0.006), block("orange", 0.262, 0.006, 0, (0.235, 0.006, 1.53), 0.003)
for k in range(7):
    block("steel", 0.262, 0.017, -1.35 + 0.45 * k, (0.225, 0.010, 0.016), 0.004)
for k in range(5):
    tube("steel", V(0, 0, -1.32 + 0.66 * k - 0.07), V(0, 0, -1.32 + 0.66 * k + 0.07), 0.018, n=12)
block("black", 0.40, -0.026, 0.9, (0.06, 0.003, 0.28), 0.001)
done("arm_pod_door")


def missile(x, y, r, z0, z1, body="shell", band="orange", fins=4):
    tip = z0 + 4.2 * r
    rod(body, tip, z1 - 1.4 * r, r, x=x, y=y, n=28), rod(body, z0 + 1.6 * r, tip, 0.66 * r, r, x=x, y=y, n=28), rod("black", z0, z0 + 1.6 * r, 0.20 * r, 0.66 * r, x=x, y=y, n=28)
    rod("steel", z1 - 1.4 * r, z1 - 0.7 * r, r * 0.97, 0.80 * r, x=x, y=y, n=28), rod("black", z1 - 0.72 * r, z1, 0.62 * r, 0.78 * r, x=x, y=y, n=24)
    for z in (tip + 1.2 * r, z1 - 5.0 * r):
        rod(band, z, z + 0.55 * r, r * 1.012, x=x, y=y, n=28)
    rod("black", (tip + z1) / 2, (tip + z1) / 2 + 0.12 * r, r * 1.01, x=x, y=y, n=28)
    for k in range(fins):
        a = math.pi / 4 + 2 * math.pi * k / fins
        d = V(math.cos(a), math.sin(a), 0)
        for z, long, high in ((z1 - 2.6 * r, 1.1 * r, 0.62 * r), (tip + 3.0 * r, 0.6 * r, 0.38 * r)):
            box("black", V(x, y, z) + d * (r + high / 2 - 0.01), d, np.cross(Z, d), Z, (high / 2, 0.006, long), 0.003)


def rack(high=0.40):
    """What lets them down: two beams with cylinders, and rails. Its middle is where it hangs in the pod's roof."""
    for z in (-0.85, 0.85):
        block("steel", 0, -0.03, z, (0.40, 0.022, 0.055), 0.008)
        for s in (-1, 1):
            tube("steel", V(s * 0.30, -0.03, z), V(s * 0.30, high, z), 0.022, n=14), tube("black", V(s * 0.30, -0.02, z), V(s * 0.30, high * 0.45, z), 0.034, n=16)


# Seekers: three beside each other.
rack()
for x in (-0.255, 0, 0.255):
    missile(x, -0.175, 0.098, -1.42, 1.38), block("black", x, -0.063, 0, (0.030, 0.014, 1.0), 0.004)
done("arm_seekers")
# A swarm: two rows of four tubes, a cover on each.
rack()
block("shell", 0, -0.20, 0.0, (0.43, 0.150, 1.12), 0.03), block("black", 0, -0.20, -1.125, (0.415, 0.137, 0.02), 0.01), block("orange", 0, -0.351, 0.35, (0.16, 0.003, 0.30), 0.001)
for y in (-0.135, -0.268):
    for k in range(4):
        x = -0.309 + 0.206 * k
        rod("steel", -1.165, -1.13, 0.058, x=x, y=y, n=22), rod("orange", -1.21, -1.15, 0.012, 0.045, x=x, y=y, n=18), rod("black", 1.12, 1.15, 0.050, x=x, y=y, n=18)
for s in (-1, 1):
    block("steel", s * 0.434, -0.20, -0.5, (0.006, 0.10, 0.32), 0.003), block("lit", s * 0.434, -0.20, 0.7, (0.007, 0.010, 0.16))
done("arm_swarm")
# A torpedo: one, as thick as all of them.
rack()
missile(0, -0.255, 0.205, -1.50, 1.46, "black", "orange"), block("steel", 0, -0.045, 0, (0.075, 0.020, 1.05), 0.006)
for z in (-0.55, 0.45):
    rod("steel", z, z + 0.05, 0.214, x=0, y=-0.255, n=32)
done("arm_torpedo")

write(sys.argv[1], "arms", objects, [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg")], "arm ", small=True)
for name, o in objects.items():
    p = np.concatenate([np.concatenate(m["p"]) for m in o.values()])
    print(f"{name:20} {sum(len(i) for m in o.values() for i in m['i']) // 3:6} triangles  {np.round(p.min(0), 3)} {np.round(p.max(0), 3)}")
