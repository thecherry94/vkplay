"""Rock for what is built in space: its materials, smooth noise, and a surface around whatever a formula calls solid, caves and all. Needs numpy, and girders.py beside it."""
import numpy as np

from girders import hull, more, put, shine

_stone = lambda c, metal=0, rough=1: {"extras": {"stone": 1}, "normalTexture": {"index": 7}, "occlusionTexture": {"index": 8}, "pbrMetallicRoughness": {"baseColorFactor": [*c, 1], "metallicFactor": metal, "roughnessFactor": rough, "baseColorTexture": {"index": 9}, "metallicRoughnessTexture": {"index": 8}}}
STONES = {
    "rock": _stone((0.120, 0.110, 0.101)), "fresh rock": _stone((0.135, 0.104, 0.082)), "ore": _stone((0.125, 0.205, 0.215), 0.6, 0.45),
    "rust": {"pbrMetallicRoughness": {**hull, "baseColorFactor": [0.55, 0.27, 0.13, 1], "roughnessFactor": 1.0}, **more},
    "machine": {"pbrMetallicRoughness": {**hull, "baseColorFactor": [0.92, 0.52, 0.08, 1], "roughnessFactor": 0.95}, **more},
    "molten": shine([1, 0.30, 0.05], 30), "light sodium": shine([1, 0.52, 0.16], 30)}
PICTURES = [f"textures/{n}" for n in ("rock_nor_gl.jpg", "rock_arm.jpg", "rock_diff.jpg")]         # 7 to 9, behind the seven of the station


def lattice_noise(p, many):
    """Smooth, between -1 and 1; `many`: another number, another noise."""
    def value(c):
        h = (c[..., 0] * 0x9E3779B1 ^ c[..., 1] * 0x85EBCA77 ^ c[..., 2] * 0xC2B2AE3D ^ many * 0x27D4EB2F) & 0xFFFFFFFF
        h = ((h ^ h >> 15) * 0x2C1B3C6D) & 0xFFFFFFFF
        return ((h ^ h >> 13) & 0xFFFFFF) / 0x800000 - 1.0
    low = np.floor(p).astype(np.int64)
    f = p - low
    f = f * f * (3 - 2 * f)
    out = 0
    for k in range(8):
        o = np.array([k & 1, k >> 1 & 1, k >> 2])
        out = out + value(low + o) * np.prod(np.where(o, f, 1 - f), axis=-1)
    return out


def layers(p, count, many):
    return sum(lattice_noise(p * 2.03 ** i + 7.7 * i, many + i) * 0.5 ** i for i in range(count))


# book-begin: skin
def skin(solid, low, high, cell):
    """The surface of what `solid` calls negative, in a box: corners and triangles. In each cell through which it goes there is one corner, in the middle of the places where it crosses the edges of that
    cell; and each edge that it crosses joins the four cells around it with two triangles. Nothing has to be a ball, and nothing gapes."""
    n = np.ceil((np.asarray(high) - low) / cell).astype(int) + 1
    axes = [low[k] + cell * np.arange(n[k]) for k in range(3)]
    value = np.empty(n, np.float32)
    for i in range(0, n[0], 8):                                     # in slices, or the noise alone would take gigabytes
        value[i:i + 8] = solid(np.stack(np.meshgrid(axes[0][i:i + 8], axes[1], axes[2], indexing="ij"), -1).reshape(-1, 3)).reshape(-1, n[1], n[2])
    inside = value < 0
    total, count = np.zeros((*(n - 1), 3), np.float32), np.zeros(n - 1, np.uint8)
    crossed = []
    for axis in range(3):
        a, b = [slice(None)] * 3, [slice(None)] * 3
        a[axis], b[axis] = slice(None, -1), slice(1, None)
        at = np.argwhere(inside[tuple(a)] != inside[tuple(b)])
        at = at[(at[:, [(axis + 1) % 3, (axis + 2) % 3]] > 0).all(1) & (at < n - 1).all(1)]
        after = at + np.eye(3, dtype=int)[axis]
        v0, v1 = value[tuple(at.T)], value[tuple(after.T)]
        place = at.astype(np.float32)
        place[:, axis] += v0 / (v0 - v1)
        around = []
        u, v = np.eye(3, dtype=int)[(axis + 1) % 3], np.eye(3, dtype=int)[(axis + 2) % 3]
        for back in (u + v, v, 0 * u, u):                           # the four cells around this edge, one after the other
            c = at - back
            np.add.at(total, tuple(c.T), place), np.add.at(count, tuple(c.T), 1)
            around.append(np.ravel_multi_index(c.T, n - 1))
        crossed.append((np.stack(around, 1), v0 < 0))
    cells = np.flatnonzero(count)
    points = total.reshape(-1, 3)[cells] / count.reshape(-1)[cells][:, None] * cell + low
    triangles = []
    for quads, out in crossed:
        q = np.searchsorted(cells, quads)
        q[~out] = q[~out][:, ::-1]                                  # it looks towards what is empty
        triangles += [q[:, [0, 1, 2]], q[:, [0, 2, 3]]]
    return points.astype(float), np.concatenate(triangles)
# book-end: skin


def normals_of(p, t):
    face = np.cross(p[t[:, 1]] - p[t[:, 0]], p[t[:, 2]] - p[t[:, 0]])
    n = np.stack([np.bincount(t.reshape(-1), np.repeat(face[:, k], 3), len(p)) for k in range(3)], 1)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def put_rock(kinds, p, t, n):
    """kinds: {material: which triangles}. The normals are those of all faces, so that no seam between two kinds is seen."""
    for name, which in kinds.items():
        if not which.any():
            continue
        some, back = np.unique(t[which], return_inverse=True)
        q, m = p[some], n[some]
        side = np.cross(np.where(np.abs(m[:, 1:2]) < 0.9, [[0, 1.0, 0]], [[1.0, 0, 0]]), m)
        side /= np.linalg.norm(side, axis=1, keepdims=True)
        put(name, q, m, np.hstack([side, np.ones((len(q), 1))]), q[:, :2] / 40, back.reshape(-1))
