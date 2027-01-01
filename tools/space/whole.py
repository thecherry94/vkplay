"""Is a thing whole? Two questions about a body that girders.py has built, asked by every script that writes craft, each time it runs, with --check as well:
does anything of it hang in space, held by nothing, and does one see into it from behind, through an open corner, an open end, a sheet with one side? Needs numpy.
"""
import sys

import numpy as np

APART = 0.10                                    # metres: what is closer than that to something else holds on to it
TWO_SIDED = ("leaf",)                           # materials that are seen from both sides


def triangles(thing, without=()):
    """Corners of all of them, and the number of the material of each."""
    p, m = [], []
    for k, (name, part) in enumerate(thing.items()):
        if not name.startswith(without):
            i = np.concatenate(part["i"])
            p.append(np.concatenate(part["p"]).astype(float)[i].reshape(-1, 3, 3)), m.append(np.full(len(i) // 3, k))
    return np.concatenate(p), np.concatenate(m)


def pieces_of(t):
    """The number of the piece that each triangle belongs to: pieces share corners."""
    _, corner = np.unique(np.round(t.reshape(-1, 3), 3), axis=0, return_inverse=True)
    corner = corner.reshape(-1, 3)
    label = np.arange(corner.max() + 1)
    while True:
        least = label[corner].min(1)
        new = label.copy()
        np.minimum.at(new, corner.reshape(-1), np.repeat(least, 3))
        if (new == label).all():
            return np.unique(label[corner[:, 0]], return_inverse=True)[1]
        label = new


def to_triangle(p, t):
    """How far points are from triangles, one from one."""
    a, b, c = t[:, 0], t[:, 1], t[:, 2]
    n = np.cross(b - a, c - a)
    long_ = np.linalg.norm(n, axis=1)
    n /= np.maximum(long_, 1e-12)[:, None]
    inside = long_ > 1e-12
    best = np.full(len(p), np.inf)
    for q, r in ((a, b), (b, c), (c, a)):
        e = r - q
        inside &= np.einsum("ij,ij->i", np.cross(e, p - q), n) >= 0
        s = np.clip(np.einsum("ij,ij->i", p - q, e) / np.maximum(np.einsum("ij,ij->i", e, e), 1e-12), 0, 1)
        best = np.minimum(best, np.linalg.norm(p - q - s[:, None] * e, axis=1))
    return np.where(inside, np.abs(np.einsum("ij,ij->i", p - a, n)), best)


def edge_to_edge(p, q, r, s):
    """How far two stretches are from each other where they pass, one pair from one; where they do not pass, their ends say it."""
    d, e, w = q - p, s - r, p - r
    a, b, c = (np.einsum("ij,ij->i", *x) for x in ((d, d), (d, e), (e, e)))
    f, g = np.einsum("ij,ij->i", d, w), np.einsum("ij,ij->i", e, w)
    k = a * c - b * b
    good = k > 1e-9 * np.maximum(a * c, 1e-12)
    x, y = np.where(good, b * g - c * f, 0) / np.where(good, k, 1), np.where(good, a * g - b * f, 0) / np.where(good, k, 1)
    passes = good & (x >= 0) & (x <= 1) & (y >= 0) & (y <= 1)
    return np.where(passes, np.linalg.norm(w + x[:, None] * d - y[:, None] * e, axis=1), np.inf)


def goes_through(p, q, t):
    """Does the stretch from p to q go through the triangle?"""
    a, n = t[:, 0], np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    u, v = np.einsum("ij,ij->i", p - a, n), np.einsum("ij,ij->i", q - a, n)
    s = np.where(u * v < 0, u / np.where(u == v, 1, u - v), 0)
    x = p + s[:, None] * (q - p)
    inside = u * v < 0
    for i in range(3):
        inside &= np.einsum("ij,ij->i", np.cross(t[:, (i + 1) % 3] - t[:, i], x - t[:, i]), n) >= 0
    return inside


def touch(a, b, apart):
    """Do two heaps of triangles come as close as that anywhere?"""
    low, high = a.min(1) - apart, a.max(1) + apart
    i, j = np.nonzero((low[:, None] <= b.max(1)[None]).all(2) & (high[:, None] >= b.min(1)[None]).all(2))
    for k in range(0, len(i), 20000):
        s, t = a[i[k:k + 20000]], b[j[k:k + 20000]]
        for e in range(3):
            if (to_triangle(s[:, e], t) < apart).any() or (to_triangle(t[:, e], s) < apart).any() or goes_through(s[:, e], s[:, (e + 1) % 3], t).any() or goes_through(t[:, e], t[:, (e + 1) % 3], s).any():
                return True
            if any((edge_to_edge(s[:, e], s[:, (e + 1) % 3], t[:, f], t[:, (f + 1) % 3]) < apart).any() for f in range(3)):
                return True
    return False


def hanging(thing, apart=APART):
    """What holds on to nothing: for each such group a material, its middle and its size. The largest group is the thing itself."""
    t, material = triangles(thing)
    piece = pieces_of(t)
    many = piece.max() + 1
    order = np.argsort(piece, kind="stable")
    heaps = np.split(t[order], np.cumsum(np.bincount(piece))[:-1])
    low, high = np.array([h.min((0, 1)) for h in heaps]), np.array([h.max((0, 1)) for h in heaps])
    group = np.arange(many)
    for i in range(many):
        for j in np.flatnonzero((low[i] - apart <= high[i + 1:]).all(1) & (high[i] + apart >= low[i + 1:]).all(1)) + i + 1:
            if group[i] != group[j] and touch(heaps[i], heaps[j], apart):
                group[group == group[j]] = group[i]
    size = {g: (high[group == g].max(0) - low[group == g].min(0)) for g in np.unique(group)}
    main = max(size, key=lambda g: np.linalg.norm(size[g]))
    names = list(thing)
    return [(names[material[order][piece[order] == np.flatnonzero(group == g)[0]][0]], (low[group == g].min(0) + high[group == g].max(0)) / 2, s) for g, s in size.items() if g != main]


def looks():
    """42 ways to look at a thing."""
    g = (1 + 5 ** 0.5) / 2
    p = np.array([v for a in (-1, 1) for b in (-g, g) for v in ((0, a, b), (a, b, 0), (b, 0, a))], float)
    near = np.linalg.norm(p[:, None] - p[None], axis=2)
    i, j = np.nonzero(np.triu((near > 0.1) & (near < 2.1)))
    p = np.concatenate([p, (p[i] + p[j]) / 2])
    return p / np.linalg.norm(p, axis=1, keepdims=True)


def hollow(thing, fine=420):
    """Where one sees the back of a surface, and so right through the thing: a material, a place and the square metres that show. `fine`: in so many parts is its length divided, and a hole has to be three of them wide."""
    t, material = triangles(thing, TWO_SIDED)
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    area = np.linalg.norm(n, axis=1) / 2
    n /= np.maximum(2 * area, 1e-12)[:, None]
    cell = np.linalg.norm(t.max((0, 1)) - t.min((0, 1))) / fine
    dice = np.random.default_rng(1)
    which = np.repeat(np.arange(len(t)), dice.poisson(3 * area / cell ** 2))
    u, v = np.sqrt(dice.random(len(which))), dice.random(len(which))
    p = t[which, 0] * (1 - u)[:, None] + t[which, 1] * (u * (1 - v))[:, None] + t[which, 2] * (u * v)[:, None]
    seen = {}
    for to in looks():
        side = np.cross(to, [0.31, 0.77, 0.56])
        side /= np.linalg.norm(side)
        x, y = (np.floor((p @ d - (p @ d).min()) / cell).astype(int) + 1 for d in (side, np.cross(to, side)))
        wide, high = x.max() + 2, y.max() + 2
        order = np.argsort(p @ to, kind="stable")
        first = np.full(wide * high, -1)
        first[(x * high + y)[order]] = order            # the last one written is the closest
        back = ((first >= 0) & (n[which[first]] @ to < -0.02)).reshape(wide, high)
        for axis in (0, 1):
            back = back & np.roll(back, 1, axis) & np.roll(back, -1, axis)
        for k in first.reshape(wide, high)[back]:
            seen.setdefault((material[which[k]], *np.round(p[k] / (fine * cell) * 12).astype(int)), []).append(p[k])
    names = list(thing)
    return sorted(((names[k[0]], np.mean(q, 0), len(q) * cell ** 2) for k, q in seen.items()), key=lambda x: -x[2])


def must_be_whole(name, thing, open_=False, apart=APART):
    """Stops the script if something hangs or is open. open_: its openings are known, only what hangs is asked for."""
    at = lambda p: " ".join(f"{x:.1f}" for x in p)
    wrong = [f"{m} at {at(p)}, {at(s)} metres large, holds on to nothing" for m, p, s in hanging(thing, apart)] + ([] if open_ else [f"one sees the back of {m} at {at(p)}" for m, p, _ in hollow(thing)])
    if wrong:
        sys.exit(f"{name}: " + "; ".join(wrong[:12]) + (f"; and {len(wrong) - 12} more" if len(wrong) > 12 else ""))


def tries_itself():
    """Boxes of which one knows what is wrong with them."""
    import girders as g
    x, y, z = np.eye(3)

    def made(*boxes):
        for middle, half, sides in boxes:
            g.box("hull", middle, x, y, z, half, 0.3, sides)
        return g.taken()

    all_ = {(k, s) for k in range(3) for s in (1, -1)}
    body = ((0, 0, 0), (2, 1, 3), None)
    for what, thing, hang, open_ in (("a box", made(body), 0, False), ("one without a roof", made(((0, 0, 0), (2, 1, 3), all_ - {(1, 1)})), 0, True), ("one on top of it", made(body, ((0, 1.48, 0), (1, 0.4, 1), None)), 0, False),
                                     ("one 20 centimetres above it", made(body, ((0, 1.6, 0), (1, 0.4, 1), None)), 1, False), ("one that sticks in it, without a common edge", made(body, ((0, 0, 0), (4, 0.3, 0.3), None)), 0, False)):
        got = len(hanging(thing)), bool(hollow(thing))
        if got != (hang, open_):
            sys.exit(f"{what}: {got[0]} things hang and it is {'open' if got[1] else 'closed'}")
    corners = g.CORNERS                                         # as boxes were until 2027
    g.CORNERS = corners[:7]
    if not hollow(made(body)):
        sys.exit("a box with one open corner goes unnoticed")
    print("what hangs and what is open is noticed, and nothing else")


if __name__ == "__main__":
    tries_itself()
