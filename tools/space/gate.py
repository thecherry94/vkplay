"""Builds one ring of a fast lane: 190 metres across, three arcs of coils with gaps between them, held together outside, lights along its inner side.

    python3 tools/space/gate.py assets/models/space

Writes gate.gltf and gate.bin: `lane_ring`, its axis along Z. One flies through it, within 75 metres of the middle (kRingRadius in src/game/sim/lane.h). Needs numpy.
"""
import math
import sys

import numpy as np

from girders import *           # noqa: F401,F403
from whole import must_be_whole

seed(5)
X, Y, Z = np.eye(3)
for i in range(3):
    a0, a1 = 2 * math.pi * i / 3 + 0.16, 2 * math.pi * (i + 1) / 3 - 0.16
    body = [(80, -9), (78, -5), (78, 5), (80, 9), (91, 11), (95, 6), (95, -6), (91, -11), (80, -9)]
    swept("hull", body, a0, a1, 18)
    for a, way in ((a0, -1), (a1, 1)):                      # its ends, closed
        c = np.array([frame_at(a, r, z)[0] for r, z in body[:-1]])
        along = frame_at(a, 80)[2]
        for k in range(len(c)):
            p, q, m = c[k], c[(k + 1) % len(c)], c.mean(0)
            t = (m, p, q) if np.dot(np.cross(p - m, q - m), way * along) > 0 else (m, q, p)
            put("dark", np.array(t), np.tile(way * along, (3, 1)), np.tile(np.append(Z, 1.0), (3, 1)), np.array(t)[:, :2] / METRES, [0, 1, 2])
    for k in range(9):                                      # coils around the arc
        a = a0 + (a1 - a0) * (k + 0.5) / 9
        w = 0.022
        coil = [(76.6, -11), (76.6, 11), (93, 13.5), (97.5, 7), (97.5, -7), (93, -13.5), (76.6, -11)]
        swept("dark" if k % 2 else "steel", coil, a - w, a + w, 1)
        with own_dice():                                    # its two faces, from that outline down into the body
            deep = [(86.5 + 0.7 * (r - 86.5), 0.7 * z) for r, z in coil]
            for b, way in ((a - w, -1), (a + w, 1)):
                at = lambda c: frame_at(b, *c)[0]
                for (c, d), (e, f) in zip(zip(coil, coil[1:]), zip(deep, deep[1:])):
                    face = [at(c), at(d), at(f), at(e)]
                    quad("dark" if k % 2 else "steel", *(face if np.dot(np.cross(face[1] - face[0], face[3] - face[0]), way * frame_at(b, 1)[2]) > 0 else face[::-1]))
        p, out, along, up = frame_at(a + (a1 - a0) / 18, 77.6)
        if k < 8:
            box("light blue", p, along, up, out, (3.4, 0.7, 0.35))
            small_things(frame_at(a + (a1 - a0) / 18, 95)[0], out, along, up, 4.5, 4, 2, (0.8, 3))
    p, out, along, up = frame_at((a0 + a1) / 2, 103)        # what feeds it
    box("hull lit", p, along, up, out, (15, 9, 7), 2)
    box("paint", p + out * 7.5, along, up, out, (8, 5, 1.2), 0.4)
    for s in (-1, 1):
        beam(p + along * 13 * s - out * 5, frame_at((a0 + a1) / 2 + 0.24 * s, 95)[0], 1.1)
        box("radiator", p + along * 21 * s + out * 4, along, up, out, (6, 15, 0.4), 0.1)
    box("light red", p + out * 9.2, along, up, out, (0.9, 0.9, 0.6))
    q0, q1 = frame_at(a1, 88)[0], frame_at(a1 + 0.32, 88)[0]        # the gap, bridged outside
    lattice(q0, q1, 2.4, 5, 0.4, up=Z)
ring = taken()
must_be_whole("lane_ring", ring)
write(sys.argv[1], "gate", {"lane_ring": ring}, [f"station/textures/{n}" for n in ("plate_color.jpg", "plate_normal.png", "plate_orm.jpg", "hull_color.jpg", "hull_normal.png", "hull_orm.jpg", "hull_light.png")], "gate ", small=True)
