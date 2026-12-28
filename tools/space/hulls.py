"""How far any place is from a ship's hull, for the rules of the game: hits, shields, and what touches rocks. No Blender, only numpy.
  python3 tools/space/hulls.py assets [--check]
reads the ships in <assets>/models/space and writes <assets>/game/hulls/<kind>.hull; --check only compares.

A file: `hull 1`, a line with the number of cells along x, y, z, a line with their size and the lowest corner in metres, a line with the metres that 1 of the
stored numbers means, the number of balls, a line for each (x y z radius), then `cells`, and one signed byte for each cell, x first, then y, then z:
the distance from the middle of the cell to the hull, negative inside.
"""
import json
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wrecks import read

SHIPS = {"fighter": ("fighter", 0.4), "light": ("skua", 0.4), "heavy": ("marabou", 0.8)}     # by the kind that tuning.txt knows: whose shape, metres of a cell
FINER, AROUND, MOST_BALLS = 3, 12, 32                       # small cells in a large one while we measure; large cells around the ship: beyond them distances are only guessed, and shield and `width` together are 3.7 m; balls


def points_of(folder, name, apart):
    """Points all over the ship's surface."""
    with open(os.path.join(folder, name, f"{name}.gltf")) as f:
        file = json.load(f)
    with open(os.path.join(folder, name, f"{name}.bin"), "rb") as f:
        data = f.read()
    at = []
    for p in file["meshes"][0]["primitives"]:
        t = read(file, data, p["attributes"]["POSITION"])[read(file, data, p["indices"])[:, 0]].reshape(-1, 3, 3)
        many = np.maximum(1, np.ceil(np.linalg.norm(t[:, [1, 2, 0]] - t, axis=2).max(axis=1) / apart)).astype(int)
        for k in np.unique(many):
            i, j = np.meshgrid(np.arange(k + 1), np.arange(k + 1), indexing="ij")
            a, b = (x[(i + j) <= k][None, :, None] / k for x in (i, j))
            c = t[many == k][:, :, None]
            at.append((c[:, 0] * (1 - a - b) + c[:, 1] * a + c[:, 2] * b).reshape(-1, 3))
    return np.concatenate(at)


def nearest(marked, most):
    """For each cell how far it is from the nearest marked one, in cells, and the number of that one. One axis after the other: along a line it is enough to know the nearest one of each cell of that line. Beyond `most` nobody asks."""
    best, who = np.where(marked, 0.0, 1e12), np.where(marked, np.arange(marked.size).reshape(marked.shape), 0)
    for axis in range(3):
        n = marked.shape[axis]
        old, old_who = np.moveaxis(best, axis, 0), np.moveaxis(who, axis, 0)
        new, new_who = old.copy(), old_who.copy()
        for step in range(1, min(n, most + 1)):
            for to, of in ((slice(step, None), slice(None, n - step)), (slice(None, n - step), slice(step, None))):
                closer = old[of] + step * step < new[to]
                new[to] = np.where(closer, old[of] + step * step, new[to])
                new_who[to] = np.where(closer, old_who[of], new_who[to])
        best, who = np.moveaxis(new, 0, axis), np.moveaxis(new_who, 0, axis)
    return np.sqrt(best), who


def poured_in(free):
    """What can be reached from one side of the box through free cells."""
    reached = np.zeros(free.shape, bool)
    reached[0] = free[0]
    while True:
        more = reached.copy()
        for axis in range(3):
            a, b = [slice(None)] * 3, [slice(None)] * 3
            a[axis], b[axis] = slice(1, None), slice(None, -1)
            more[tuple(a)] |= reached[tuple(b)]
            more[tuple(b)] |= more[tuple(a)]
        more &= free
        if (more == reached).all():
            return reached
        reached = more


# book-begin: measured
def measured(at, cell):
    """The signed distances in large cells, and where these are. Our ships are skins with slits and holes in them. So whatever pours in from outside keeps a hand's breadth away from every
    surface, which closes the holes; what lies within that breadth of it is outside as well, and all the rest is inside."""
    h, breadth = cell / FINER, cell * 0.9
    low = np.floor(at.min(axis=0) / cell - AROUND) * cell
    fine = (np.round((np.ceil(at.max(axis=0) / cell + AROUND) * cell - low) / cell).astype(int) + 1) * FINER
    flat = np.ravel_multi_index(np.floor((at - low) / h).astype(int).T, fine)
    count = np.bincount(flat, minlength=fine.prod()).astype(float)
    middle = np.stack([np.bincount(flat, at[:, k], fine.prod()) for k in range(3)], 1) / np.maximum(count, 1)[:, None]
    wall = (count > 0).reshape(fine)
    away, who = nearest(wall, int(13 * FINER))
    close, _ = nearest(poured_in(away * h > breadth), int(breadth / h) + 3)
    inside = close * h > breadth + 0.5 * h
    some = tuple(slice(FINER // 2, None, FINER) for _ in range(3))
    grid = np.stack(np.meshgrid(*[low[k] + (np.arange(fine[k]) + 0.5) * h for k in range(3)], indexing="ij"), -1)[some]
    far = np.where(away[some] < 1e5, np.linalg.norm(grid - middle[who[some]], axis=-1), 1e3)
    return np.where(inside[some], -far, far), grid
# book-end: measured


def balls_in(far, grid, unit):
    """As few balls as fill it, each a little larger than what fits: first the one that holds the most, then the one that holds the most of the rest. Left and right are alike."""
    inner = far < 0.10 * unit
    places, room = grid[inner], np.maximum(-far[inner], 0) + 0.75 * unit
    places = np.round(places, 3)
    left = np.ones(len(places), bool)
    out = []
    while left.any() and len(out) < MOST_BALLS:
        pick = np.flatnonzero(places[:, 0] >= -1e-6)
        holds = np.array([(left & (((places - places[i]) ** 2).sum(axis=1) < room[i] ** 2)).sum() + 0.01 * room[i] for i in pick])
        i = pick[holds.argmax()]
        if holds.max() < 3:
            break
        p, r = places[i], room[i]
        for q in (p, p * (-1, 1, 1)) if p[0] > 0.3 * r and len(out) + 2 <= MOST_BALLS else (p * (0, 1, 1) if p[0] <= 0.3 * r else p,):
            out.append((*q, r))
            left &= ((places - q) ** 2).sum(axis=1) >= r ** 2
    return out, 1 - left.mean()


def build(folder, name, cell):
    at = points_of(folder, name, cell / FINER / 2)
    far, grid = measured(np.concatenate((at, at * (-1, 1, 1))), cell)        # alike on both sides, or a ship would be easier to hit from one of them
    unit = cell / 0.4
    balls, share = balls_in(far, grid, unit)
    step = 0.04 * unit
    stored = np.clip(np.round(far / step), -127, 127).astype(np.int8)
    head = [f"hull 1", " ".join(str(n) for n in far.shape), " ".join(f"{x:.6g}" for x in (cell, *grid[0, 0, 0])), f"{step:.6g}", str(len(balls))]
    head += [" ".join(f"{x:.4g}" for x in b) for b in balls] + ["cells"]
    print(f"{name}: {far.shape} cells, {len(balls)} balls hold {100 * share:.0f} % of it, deepest {far.min():.2f} m, {(far < 0).mean() * far.size * cell ** 3:.0f} cubic metres")
    return ("\n".join(head) + "\n").encode() + stored.transpose(2, 1, 0).tobytes()


def one(job):
    return build(*job)


if __name__ == "__main__":
    assets, wrong = sys.argv[1], 0
    os.makedirs(os.path.join(assets, "game", "hulls"), exist_ok=True)
    with ProcessPoolExecutor(3) as pool:
        files = pool.map(one, [(os.path.join(assets, "models", "space"), name, cell) for name, cell in SHIPS.values()])
        for kind, data in zip(SHIPS, files):
            path = os.path.join(assets, "game", "hulls", f"{kind}.hull")
            if "--check" not in sys.argv:
                with open(path, "wb") as f:
                    f.write(data)
                continue
            with open(path, "rb") as f:
                if f.read() != data:
                    print(f"{path}: the ship has changed, run tools/space/hulls.py")
                    wrong = 1
    sys.exit(wrong)
