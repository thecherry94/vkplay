"""How far any place is from a ship's hull, for the rules of the game: hits, shields, and what touches rocks. No Blender, only numpy.
  python3 tools/space/hulls.py assets [--check] [only=<name>]
reads the ships in <assets>/models/space and writes <assets>/game/hulls/<kind>.hull, and what one can fly around and into, <assets>/game/places/<file>.hull; --check only compares.

A file: `hull 1`, a line with the number of cells along x, y, z, a line with their size and the lowest corner in metres, a line with the metres that 1 of the
stored numbers means, the number of balls, a line for each (x y z radius), then `cells`, and one signed byte for each cell, x first, then y, then z:
the distance from the middle of the cell to the hull, negative inside.
"""
import json
import os
import resource
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wrecks import read

SHIPS = {"fighter": ("fighter/fighter.gltf", 0.4, None), "light": ("skua/skua.gltf", 0.4, ("skua", "skua_gun")), "heavy": ("marabou/marabou.gltf", 0.8, ("marabou", "marabou_gun")),     # by the kind that tuning.txt knows: whose shape, metres of a cell, which mesh of the file if it is not the first, or which of them together: ships with their barrels out
         "turret": ("nest.gltf", 0.4, "turret"), "reactor": ("nest.gltf", 1.2, "reactor"), "dish": ("nest.gltf", 1.2, "dish"),
         "shuttle": ("station/station.gltf", 0.6, "boat"), "hauler": ("craft.gltf", 1.0, "hauler_craft"), "freighter": ("craft.gltf", 2.0, "freighter_craft"), "tanker": ("craft.gltf", 1.6, "tanker"), "digger": ("craft.gltf", 0.8, "digger"),
         "liner": ("craft.gltf", 1.6, "liner"), "courier": ("craft.gltf", 0.6, "courier"), "cutter": ("craft.gltf", 0.4, "cutter"), "ferry": ("craft.gltf", 1.0, "ferry"), "yacht": ("craft.gltf", 0.5, "yacht"), "frigate": ("corvettes.gltf", 2.0, "osprey"),
         "caracara": ("corvettes.gltf", 2.0, "caracara"), "mounted": ("corvettes.gltf", 0.5, "corvette_turret"), "goshawk": ("corvettes.gltf", 2.0, "goshawk"),
         "lancer": ("lancer.gltf", 0.4, ("lancer", "lancer_fire", "lancer_covers", "lancer_glass")), "gnat": ("gnat.gltf", 0.15, ("gnat", "gnat_fire", "gnat_covers", "gnat_glass")), "bulwark": ("bulwark.gltf", 0.8, ("bulwark", "bulwark_fire", "bulwark_covers", "bulwark_glass")),
         "shrike": ("shrike.gltf", 0.5, ("shrike", "shrike_fire", "shrike_covers", "shrike_shutter_right", "shrike_shutter_left", "shrike_glass")), "gyrfalcon": ("gyrfalcon.gltf", 0.5, ("gyrfalcon", "gyrfalcon_fire", "gyrfalcon_covers", "gyrfalcon_glass")),
         "buzzard": ("buzzard.gltf", 0.5, ("buzzard", "buzzard_fire", "buzzard_covers", "buzzard_glass")),
         "harrier": ("harrier.gltf", 0.5, ("harrier", "harrier_fire", "harrier_covers", "harrier_glass")), "meridian": ("giants.gltf", 8.0, "meridian"), "stranger": ("giants.gltf", 8.0, "stranger"), "great_mouth": ("giants.gltf", 0.8, "great_mouth"), "shielder": ("giants.gltf", 0.6, "shielder")}
PLACES = {"mine": ("mine.gltf", 8.0, 0.0), "shipyard": ("shipyard.gltf", 5.0, 1.0), "nest": ("nest.gltf", 10.0, 0.9),
          **{name: ("outposts.gltf", 5.0, 1.0, name) for name in ("wren", "dipper", "plover", "siskin", "rook", "heron", "swift", "linnet", "quay", "tarn")}, "harbour": ("outposts.gltf", 5.0, 1.0, ("harbour", "harbour_solid"))}                       # by `file=` in system.txt: metres of a cell, and by how many metres it is thicker than what one sees, or a ship would slip through a thin beam between two cells. Lattices count as solid: no ship fits between their beams. No balls: nobody asks what a place touches
LOPSIDED = {"gnat"}                                         # ships whose sides have nothing in common: as they are. All others are measured together with their mirror image
FINER, AROUND, MOST_BALLS = 3, 12, 32                       # small cells in a large one while we measure; large cells around the ship: beyond them distances are only guessed, and shield and `width` together are 3.7 m; balls


def points_of(path, apart, beams=False, mesh=None):
    """Points all over the surface of the first mesh in that file, or of the one of that name. beams: most of it is long and thin, so each triangle gets as many across as it is wide; the other way a shipyard had 86 million of them."""
    with open(path) as f:
        file = json.load(f)
    files = []
    for b in file["buffers"]:                    # some ships borrow the shape of others
        with open(os.path.join(os.path.dirname(path), b["uri"]), "rb") as f:
            files.append(f.read())
    data_of = lambda a: files[file["bufferViews"][file["accessors"][a]["bufferView"]].get("buffer", 0)]
    at = []
    for p in [p for m in ([m for m in file["meshes"] if m["name"] in mesh] if isinstance(mesh, tuple) else [next(m for m in file["meshes"] if mesh in (None, m["name"]))]) for p in m["primitives"]]:
        t = read(file, data_of(p["attributes"]["POSITION"]), p["attributes"]["POSITION"])[read(file, data_of(p["indices"]), p["indices"])[:, 0]].reshape(-1, 3, 3)
        if beams:
            ends = np.linalg.norm(t[:, [1, 2, 0]] - t, axis=2)
            t = t[np.arange(len(t))[:, None], (ends.argmax(axis=1)[:, None] + [0, 1, 2]) % 3]          # its longest side first
            long_ = np.maximum(ends.max(axis=1), 1e-9)
            high = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) / long_
            both = np.maximum(1, np.ceil(np.stack([long_, high], 1) / apart)).astype(int)
            for n, m in np.unique(both, axis=0):
                a, b = (x.reshape(-1)[None, :, None] for x in np.meshgrid(np.arange(n + 1) / n, np.arange(m + 1) / m, indexing="ij"))
                c = t[(both == (n, m)).all(axis=1)][:, :, None]
                at.append((((1 - a) * c[:, 0] + a * c[:, 1]) * (1 - b) + c[:, 2] * b).reshape(-1, 3))
            continue
        many = np.maximum(1, np.ceil(np.linalg.norm(t[:, [1, 2, 0]] - t, axis=2).max(axis=1) / apart)).astype(int)
        for k in np.unique(many):
            i, j = np.meshgrid(np.arange(k + 1), np.arange(k + 1), indexing="ij")
            a, b = (x[(i + j) <= k][None, :, None] / k for x in (i, j))
            c = t[many == k][:, :, None]
            at.append((c[:, 0] * (1 - a - b) + c[:, 1] * a + c[:, 2] * b).reshape(-1, 3))
    return np.concatenate(at)


def nearest(marked, most):
    """For each cell how far it is from the nearest marked one, in cells, and the number of that one. One axis after the other: along a line it is enough to know the nearest one of each cell of that line. Beyond `most` nobody asks."""
    best, who = np.where(marked, 0, 1e12).astype(np.float32), np.where(marked, np.arange(marked.size, dtype=np.int32).reshape(marked.shape), 0).astype(np.int32)      # whole numbers, so 32 bits are exact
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
    return np.sqrt(best.astype(float)), who


def poured_in(free):
    """What can be reached from the sides of the box through free cells."""
    reached = free.copy()
    reached[1:-1, 1:-1, 1:-1] = False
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
def measured(at, cell, finer, around, most):
    """The signed distances in large cells, and where these are. Our ships are skins with slits and holes in them. So whatever pours in from outside keeps a hand's breadth away from every
    surface, which closes the holes; what lies within that breadth of it is outside as well, and all the rest is inside."""
    h, breadth = cell / finer, cell * 0.9
    low = np.floor(at.min(axis=0) / cell - around) * cell
    fine = (np.round((np.ceil(at.max(axis=0) / cell + around) * cell - low) / cell).astype(int) + 1) * finer
    flat = np.ravel_multi_index(np.floor((at - low) / h).astype(int).T, fine)
    count = np.bincount(flat, minlength=fine.prod()).astype(float)
    full = np.flatnonzero(count)                                # numbers in three dimensions only where something is: for all cells of a shipyard they would take gigabytes
    middle = np.stack([np.bincount(flat, at[:, k], fine.prod())[full] for k in range(3)], 1) / count[full][:, None]
    wall = (count > 0).reshape(fine)
    del flat, count
    away, who = nearest(wall, most)
    close, _ = nearest(poured_in(away * h > breadth), int(breadth / h) + 3)
    inside = close * h > breadth + 0.5 * h
    some = tuple(slice(finer // 2, None, finer) for _ in range(3))
    grid = np.stack(np.meshgrid(*[(low[k] + (np.arange(fine[k]) + 0.5) * h)[some[k]] for k in range(3)], indexing="ij"), -1)
    far = np.where(away[some] < 1e5, np.linalg.norm(grid - middle[np.minimum(np.searchsorted(full, who[some]), len(full) - 1)], axis=-1), 1e3)
    return np.where(inside[some], -far, far), grid
# book-end: measured


def balls_in(far, grid, unit, alike=True):
    """As few balls as fill it, each a little larger than what fits: first the one that holds the most, then the one that holds the most of the rest. alike: left and right are."""
    inner = far < 0.10 * unit
    places, room = grid[inner], np.maximum(-far[inner], 0) + 0.75 * unit
    places = np.round(places, 3)
    left = np.ones(len(places), bool)
    out = []
    while left.any() and len(out) < MOST_BALLS:
        pick = np.flatnonzero(places[:, 0] >= -1e-6) if alike else np.arange(len(places))
        holds = np.array([(left & (((places - places[i]) ** 2).sum(axis=1) < room[i] ** 2)).sum() + 0.01 * room[i] for i in pick])
        i = pick[holds.argmax()]
        if holds.max() < 3:
            break
        p, r = places[i], room[i]
        for q in (p,) if not alike else (p, p * (-1, 1, 1)) if p[0] > 0.3 * r and len(out) + 2 <= MOST_BALLS else (p * (0, 1, 1) if p[0] <= 0.3 * r else p,):
            out.append((*q, r))
            left &= ((places - q) ** 2).sum(axis=1) >= r ** 2
    return out, 1 - left.mean()


def build(path, cell, ship, thicker=0.0, mesh=None):
    name, finer = os.path.basename(path), FINER if ship else 2
    at = points_of(path, cell / finer / 2, thicker > 0, mesh)
    alike = name.split(".")[0] not in LOPSIDED
    if ship and alike:
        at = np.concatenate((at, at * (-1, 1, 1)))
    far, grid = measured(at, cell, finer, AROUND if ship else 2, 13 * finer if ship else 14)        # 14 small cells are 56 m, and no more than 51 can be stored      # alike on both sides, or a ship would be easier to hit from one of them
    far = far - thicker
    unit = cell / 0.4
    balls, share = balls_in(far, grid, unit, alike) if ship else ([], 0)
    step = (0.04 if ship else 0.02) * unit
    stored = np.clip(np.round(far / step), -127, 127).astype(np.int8)
    head = [f"hull 1", " ".join(str(n) for n in far.shape), " ".join(f"{x:.6g}" for x in (cell, *grid[0, 0, 0])), f"{step:.6g}", str(len(balls))]
    head += [" ".join(f"{x:.4g}" for x in b) for b in balls] + ["cells"]
    print(f"{name}: {far.shape} cells, {len(balls)} balls hold {100 * share:.0f} % of it, deepest {far.min():.2f} m, {(far < 0).mean() * far.size * cell ** 3:.0f} cubic metres")
    return ("\n".join(head) + "\n").encode() + stored.transpose(2, 1, 0).tobytes()


MOST_MEMORY = 6 << 30                                       # bytes for each of the three at work: on 2026-12-29 too many of them at once froze the computer


def one(job):
    resource.setrlimit(resource.RLIMIT_AS, (MOST_MEMORY, MOST_MEMORY))
    out = build(*job)
    print(f"  {resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 2 ** 20:.1f} GB at most")
    return out


if __name__ == "__main__":
    assets, wrong = sys.argv[1], 0
    models, game = os.path.join(assets, "models", "space"), os.path.join(assets, "game")
    jobs = {os.path.join(game, "places", f"{file}.hull"): (os.path.join(models, model), cell, False, thicker, *mesh) for file, (model, cell, thicker, *mesh) in PLACES.items()}
    jobs.update({os.path.join(game, "hulls", f"{kind}.hull"): (os.path.join(models, path), cell, True, 0.0, mesh) for kind, (path, cell, mesh) in SHIPS.items()})
    only = [w[5:] for w in sys.argv if w.startswith("only=")]            # only=shipyard: this one alone, the others take a minute
    jobs = {path: job for path, job in jobs.items() if not only or os.path.basename(path)[:-5] in only}
    with ProcessPoolExecutor(3) as pool:
        for path, data in zip(jobs, pool.map(one, jobs.values())):
            if "--check" not in sys.argv:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "wb") as f:
                    f.write(data)
                continue
            with open(path, "rb") as f:
                if f.read() != data:
                    print(f"{path}: what it was measured from has changed, run tools/space/hulls.py")
                    wrong = 1
    sys.exit(wrong)
