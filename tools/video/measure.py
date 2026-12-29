"""What can be measured of a film: how the whole picture and the things in it move, what jumps, flickers, repeats, begins suddenly, and whether the sound fits. No program of its own. Only numpy.

`Watcher` is given one frame after the other and keeps a few numbers of each; `judge` makes the facts of them. Ways and speeds count in widths of the picture: 1 w/s crosses the picture in a second.
A movement of the whole picture is a shift, a zoom and a turn around its middle. As one number: how far its points move on average. Right, down, larger and clockwise are positive.
"""
import math

import numpy as np

WORK = 512                                                      # pixels of the longer side; blocks are compared at half of that
BLOCK, HOP = 32, 16
ROWS, COLUMNS = 8, 12                                           # regions, for changes and flicker
BANDS = 24
CLEAR = 35                                                      # per cent; what moves more unevenly than that is not one thing, but several taken for one
LINES = 7                                                       # rows and columns kept for the slices through time
EPS = 1e-9


def grey(rgb):
    return rgb @ np.array([0.299, 0.587, 0.114], np.float32)


def calm(p):
    """Each pixel with its neighbours, 1 2 1: takes away what a video format adds."""
    q = np.pad(p, 1, mode="edge")
    q = (q[:-2] + 2 * q[1:-1] + q[2:]) * 0.25
    return (q[:, :-2] + 2 * q[:, 1:-1] + q[:, 2:]) * 0.25


def means(p, rows, columns):
    """Means of rows x columns regions."""
    y, x = (np.arange(n + 1) * s // n for n, s in ((rows, p.shape[0]), (columns, p.shape[1])))
    return np.add.reduceat(np.add.reduceat(p, y[:-1], axis=0), x[:-1], axis=1) / (np.diff(y)[:, None] * np.diff(x))


def median(values):
    return float(np.median(values)) if len(values) else 0.0


class Watcher:
    """How each frame differs from the one before."""

    def __init__(self, w, h, every=1, arrows=()):
        self.w, self.h, self.every, self.n = w, h, every, 0
        self.hw, self.hh = w // 2, h // 2
        self.gy, self.gx = (np.arange(0, max(s - BLOCK, 0) + 1, HOP) for s in (self.hh, self.hw))
        self.small = self.hh < BLOCK or self.hw < BLOCK         # too small to follow anything in it
        gy, gx = np.meshgrid(self.gy, self.gx, indexing="ij")
        self.at = np.stack([gy.ravel(), gx.ravel()], axis=1)
        self.middle = np.array([w / 2 - 0.5, h / 2 - 0.5])
        self.where = (self.at[:, 1] + BLOCK / 2 - self.hw / 2) + 1j * (self.at[:, 0] + BLOCK / 2 - self.hh / 2)     # of the blocks, from the middle, in half pixels
        self.reach = math.sqrt((w * w + h * h) / 12)            # how far points are from the middle on average: turns zoom and turning into ways
        hann = np.hanning(BLOCK + 2)[1:-1].astype(np.float32)
        self.window = hann[:, None] * hann
        self.wide = (np.hanning(self.hh + 2)[1:-1, None] * np.hanning(self.hw + 2)[1:-1]).astype(np.float32)
        self.row_at, self.column_at = ([round((i + 0.5) / LINES * s) for i in range(LINES)] for s in (h, w))
        self.chance = np.random.default_rng(1)
        self.old, self.last, self.going, self.last_thing, self.thing_was, self.arrows = None, None, None, None, None, {i: None for i in arrows}
        self.rows, self.thumbs, self.slices_x, self.slices_y, self.kept = [], [], [], [], []

    def see(self, rgb):
        """The next frame, w x h x 3 bytes."""
        p = calm(grey(rgb.astype(np.float32)))
        half = means(p, self.hh, self.hw) if self.w % 2 or self.h % 2 else (p[::2, ::2] + p[1::2, ::2] + p[::2, 1::2] + p[1::2, 1::2]) * 0.25
        light = means(p, ROWS, COLUMNS)
        row = {"light": float(p.mean()), "regions": light, "step": 0.0, "most": 0.0, "changed": 0.0, "bands": np.zeros(BANDS), "gain": np.zeros((ROWS, COLUMNS)), "move": np.zeros(4), "sure": 1.0, "thing": np.full(2, np.nan), "size": 0.0, "place": np.full(2, np.nan)}
        if self.old is not None:
            d = np.abs(p - self.old[0])
            row.update(step=float(d.mean()), most=float(means(d, ROWS, COLUMNS).max()), changed=float((d > 6).mean()), bands=means(d, BANDS, 1)[:, 0], gain=light - self.rows[-1]["regions"])
            if row["most"] > 0.05 and not self.small:
                self.follow(p, half, d, row)
        self.old = p, half
        self.rows.append(row)
        self.thumbs.append(means(p, 36, 64).astype(np.uint8))
        if self.n % self.every == 0:
            self.kept.append(self.n)
            self.slices_x.append(rgb[self.row_at].copy()), self.slices_y.append(rgb[:, self.column_at].transpose(1, 0, 2).copy())
        self.n += 1

    # how far everything went

    def far(self, a, b):
        """The shift that brings most of what changed in the picture to its new place, however far."""
        m = (np.abs(a - b) > 5).astype(np.float32)
        if m.sum() < 6:
            return None
        level = median(np.concatenate([a[::4, ::4].ravel(), b[::4, ::4].ravel()]))
        f = np.fft.rfft2((b - level) * m * self.wide) * np.conj(np.fft.rfft2((a - level) * m * self.wide))
        size = np.abs(f)
        c = np.fft.irfft2(f / (size + 0.05 * size.mean() + EPS) ** 0.8, s=a.shape)
        y, x = np.unravel_index(int(c.argmax()), c.shape)
        y, x = y - self.hh if y > self.hh // 2 else y, x - self.hw if x > self.hw // 2 else x
        return np.array([y, x])

    def pieces(self, p, at):
        view = np.lib.stride_tricks.sliding_window_view(p, (BLOCK, BLOCK))
        return view[at[:, 0].clip(0, view.shape[0] - 1), at[:, 1].clip(0, view.shape[1] - 1)]

    def blocks(self, a, b, guesses):
        """For every block of b that has something in it: from how far it came (x + iy, half pixels), and whether that is certain."""
        new = self.pieces(b, self.at)
        contrast = new.std(axis=(1, 2))
        full = (new.max(axis=(1, 2)) - new.min(axis=(1, 2)) > 14) & (contrast > 0.7)
        way, wrong = np.zeros((len(self.at), 2)), np.full(len(self.at), np.inf)
        if not full.any():
            return way @ np.array([1j, 1]), full & False, full
        i = np.flatnonzero(full)
        new, at, contrast = new[i], self.at[i], contrast[i]
        f_new = np.fft.rfft2((new - new.mean(axis=(1, 2), keepdims=True)) * self.window)

        def attempt(whole, exact):
            old = self.pieces(a, at - whole)
            real = at - (at - whole).clip(0, [self.hh - BLOCK, self.hw - BLOCK])
            e = ((new - old) ** 2).mean(axis=(1, 2)) ** 0.5 + 0.004 * np.abs(exact).sum(axis=1)     # of equal ones the shorter way
            better = (e < wrong[i]) & (np.abs(real - whole).max(axis=1) == 0)
            wrong[i[better]], way[i[better]] = e[better], exact[better]
            return old

        for g in guesses:
            g = np.asarray(g)
            old = attempt(np.tile(g, (len(i), 1)), np.tile(g.astype(float), (len(i), 1)))
            f = f_new * np.conj(np.fft.rfft2((old - old.mean(axis=(1, 2), keepdims=True)) * self.window))
            size = np.abs(f)
            c = np.fft.irfft2(f / (size + 0.1 * size.mean(axis=(1, 2), keepdims=True) + EPS) ** 0.7, s=(BLOCK, BLOCK))
            best = c.reshape(len(i), -1).argmax(axis=1)
            y, x, n = best // BLOCK, best % BLOCK, np.arange(len(i))
            part = []
            for before, after in ((c[n, y - 1, x], c[n, (y + 1) % BLOCK, x]), (c[n, y, x - 1], c[n, y, (x + 1) % BLOCK])):
                top = c[n, y, x]
                part.append(np.clip(0.5 * (after - before) / np.maximum(2 * top - before - after, EPS), -0.5, 0.5))
            whole = np.stack([(y + BLOCK // 2) % BLOCK - BLOCK // 2, (x + BLOCK // 2) % BLOCK - BLOCK // 2], axis=1)
            attempt(whole + g, whole + g + np.stack(part, axis=1))
        known = np.zeros(len(self.at), bool)
        known[i] = wrong[i] < 0.5 * contrast + 1.0
        return way @ np.array([1j, 1]), known, full

    def agree(self, way, where, free, hints):
        """The movement (shift, and zoom + i turn) that explains most of these blocks, found by trying pairs of them."""
        n = len(way)
        shift, spin = [way, np.array([h[0] for h in hints], complex)], [np.zeros(n, complex), np.array([h[1] for h in hints], complex)]
        if free and n > 3:
            i, j = self.chance.integers(0, n, (2, 300))
            apart = where[i] - where[j]
            ok = np.abs(apart) > 2 * BLOCK
            s = (way[i] - way[j])[ok] / apart[ok]
            ok2 = np.abs(s) < 0.4
            spin.append(s[ok2]), shift.append((way[i][ok] - s * where[i][ok])[ok2])
        shift, spin = np.concatenate(shift), np.concatenate(spin)
        off = np.abs(way - shift[:, None] - spin[:, None] * where)
        inside = off < 0.6 + 0.06 * np.abs(way)
        best = int((inside.sum(axis=1) - 0.5 * np.minimum(off, 2).mean(axis=1)).argmax())
        return shift[best], spin[best], inside[best]

    def refine(self, p, points, shift, spin, free):
        """The same movement much finer, from brightness itself (Lucas and Kanade), robust against whatever moves otherwise. In work pixels; None if there is nothing to hold on to."""
        y, x, gx, gy, was = points
        if len(y) < 12:
            return None
        X, Y = x - self.middle[0], y - self.middle[1]
        scale, axes = self.reach, [0, 1, 3, 4] if free else [0, 1]
        J = np.stack([gx, gy, np.ones_like(gx)] + ([(gx * X + gy * Y) / scale, (gy * X - gx * Y) / scale] if free else []), axis=1).astype(np.float32)
        whole, rough = (y, x, was, J), tuple(q[::4] for q in (y, x, was, J)) if len(y) > 2000 else (y, x, was, J)
        v = np.array([shift.real, shift.imag, 0.0] + ([spin.real * scale, spin.imag * scale] if free else []))
        start = v.copy()
        for turn in range(8):
            y, x, was, J = rough if turn < 4 else whole         # the first steps need only a few of them
            u, w = self.moved(x, y, complex(v[0], v[1]), complex(v[3], v[4]) / scale if free else spin)
            ok = self.within(u, w)
            if ok.sum() < 12:
                return None
            r = between(p, u[ok], w[ok]) - was[ok] - v[2]
            s = max(2.0, (6 - turn) * 1.5)
            k = 1 / (1 + (r / s) ** 2) ** 2
            K = J[ok]
            A = K * k[:, None].astype(np.float32)
            step = np.linalg.solve((A.T @ K).astype(float) + np.eye(len(v)) * 1e-2, A.T @ r)
            v -= np.clip(step, -3, 3)
            if turn > 4 and np.abs(step).max() < 0.004:
                break
        if np.abs((v - start)[axes]).max() > 6:
            return None                                         # it ran away
        return complex(v[0], v[1]), complex(v[3], v[4]) / scale if free else spin

    def moved(self, x, y, shift, spin):
        X, Y = x - self.middle[0], y - self.middle[1]
        return x + shift.real + spin.real * X - spin.imag * Y, y + shift.imag + spin.real * Y + spin.imag * X

    def within(self, u, w):
        return (u >= 0) & (u < self.w - 1.001) & (w >= 0) & (w < self.h - 1.001)

    def errors(self, p, points, shift, spin):
        """How badly each cell of the picture follows a movement: mean errors of its points, and which cells have enough of them."""
        y, x, _, _, was = points
        u, w = self.moved(x, y, shift, spin)
        ok = self.within(u, w)
        r = np.minimum(np.abs(between(p, u[ok], w[ok]) - was[ok]), 20)
        cell = (y[ok] * 9 // self.h) * 16 + x[ok] * 16 // self.w
        many = np.bincount(cell, minlength=144)
        return np.bincount(cell, r, minlength=144) / np.maximum(many, 1), many >= 4

    def points(self, inside=None):
        """Places where the old frame has edges, no more than 60 in any cell, so that one busy thing does not outvote a calm picture: rows, columns, slopes, brightness."""
        a = self.old[0]
        gx, gy = (a[1:-1, 2:] - a[1:-1, :-2]) / 2, (a[2:, 1:-1] - a[:-2, 1:-1]) / 2
        ok = np.abs(gx) + np.abs(gy) > 3
        if inside is not None:
            ok &= inside[1:-1, 1:-1]
        i = np.flatnonzero(ok)
        i = i[::max(1, len(i) // 25000) | 1]                    # there may be edges everywhere; an odd step does not keep to columns
        y, x = i // ok.shape[1] + 1, i % ok.shape[1] + 1
        cell = (y * 9 // self.h) * 16 + x * 16 // self.w
        many = np.bincount(cell, minlength=144)
        most = 60 if inside is None else 400
        order = np.argsort(cell, kind="stable")
        rank = np.arange(len(i)) - (np.cumsum(many) - many)[cell[order]]
        gap = np.maximum(1, -(-many // most))[cell[order]]
        k = np.sort(order[rank % gap == 0])
        y, x, i = y[k], x[k], i[k]
        return y, x, gx.ravel()[i], gy.ravel()[i], a[y, x]

    def follow(self, p, half, d, row):
        """Fills in how the whole picture moved, and the largest thing that moves otherwise."""
        guesses = [np.zeros(2, int)]
        for g in (self.far(self.old[1], half), None if self.going is None else np.round([self.going[0].imag / 2, self.going[0].real / 2]).astype(int)):
            if g is not None and all(np.abs(g - q).max() > 3 for q in guesses):
                guesses.append(g)
        way, known, full = self.blocks(self.old[1], half, guesses)
        row["sure"] = float(known.sum() / max(1, full.sum()))
        if self.n in self.arrows:                               # places and ways in widths of the picture, for drawing
            self.arrows[self.n] = (self.where[known] + (self.hw + 1j * self.hh) / 2) / self.hw, way[known] / self.hw
        if not known.any():
            return self.lost(row)
        moving = known & (np.abs(way) > 0.2)
        ideas = [(0j, 0j)]
        if moving.any():
            i = np.flatnonzero(moving)
            s, r, _ = self.agree(way[i], self.where[i], True, [] if self.going is None else [(self.going[0] / 2, self.going[1])])
            ideas.append((2 * s, r))                            # from half pixels to pixels
        if self.going is not None:                              # as it last went, also if it hung for a frame since
            ideas.append(self.going)
        points = self.points()
        found = [q for q in (self.refine(p, points, *idea, True) for idea in ideas) if q is not None]
        shift, spin = self.choose(p, points, found) if found else (0j, 0j)
        size = abs(shift) + abs(spin) * self.reach
        if size < 0.5 and row["step"] > 3 and len(points[0]):
            e, ok = self.errors(p, points, shift, spin)
            if (e[ok] > 5).mean() > 0.6:                        # it does not rest at all: too fast to be followed, or another picture
                return self.lost(row)
        if size > 0.5:
            self.going = shift, spin
        row["move"] = np.array([shift.real, shift.imag, spin.real * self.reach, spin.imag * self.reach])
        self.last = shift, spin
        row["gain"] = means(half - self.brought(shift, spin), ROWS, COLUMNS)

        expected = shift / 2 + spin * self.where
        others = np.flatnonzero(moving & (np.abs(way - expected) > 1 + 0.1 * np.abs(expected)))
        if not len(others):
            return self.hardly(p, d, row)
        s, _, inside = self.agree(way[others], self.where[others], False, [] if self.last_thing is None else [(self.last_thing / 2, 0)])
        group = others[inside]
        if len(group) < 2 and known.sum() > 6 or abs(s) < 0.3:
            return self.hardly(p, d, row)
        mask = np.zeros((self.h, self.w), bool)
        for y, x in self.at[group]:                             # where it was
            y, x = (max(0, int(v)) for v in (2 * (y - s.imag), 2 * (x - s.real)))
            mask[y:y + 2 * BLOCK, x:x + 2 * BLOCK] = True
        self.thing_was = mask.copy(), [np.array([self.where[group].real.mean() / self.hw + 0.5, self.where[group].imag.mean() / self.hh + 0.5]), len(group) / len(self.at)], self.n
        mask &= calm(d) > 3
        fine = self.refine(p, self.points(mask), 2 * s, 0j, False)
        self.last_thing = fine[0] if fine else 2 * s
        row["thing"] = np.array([self.last_thing.real, self.last_thing.imag])
        row["place"], row["size"] = self.thing_was[1]

    def hardly(self, p, d, row):
        """No thing moves far enough to be found; but the one that did a moment ago may still creep."""
        self.last_thing = None
        if self.thing_was is None or self.n - self.thing_was[2] > 3:
            return
        fine = self.refine(p, self.points(self.thing_was[0] & (calm(d) > 1)), 0j, 0j, False)
        if fine and abs(fine[0]) < 1.5:
            row["thing"] = np.array([fine[0].real, fine[0].imag])
            row["place"], row["size"] = self.thing_was[1]

    def choose(self, p, points, found):
        """Which movement is that of the picture: the one that explains most, unless only a corner of the picture follows it. Numbers and a cockpit that rest on top may cover more than half."""
        rest, enough = self.errors(p, points, 0j, 0j)
        best, best_error = (0j, 0j), np.inf
        for shift, spin in found:
            e, ok = self.errors(p, points, shift, spin)
            ok &= enough
            if not ok.any():
                continue
            size = abs(shift) + abs(spin) * self.reach
            goes_on = self.going is not None and size > 1 and abs(shift - self.going[0]) + abs(spin - self.going[1]) * self.reach < 0.3 * size      # what moved so a moment ago needs less proof
            better = np.flatnonzero(ok & (e < 0.7 * rest) & (rest > 1.5))
            clear = ok & (np.abs(e - rest) > 1)
            wide = len(better) > 1 and min((better % 16).std() / 4.6, (better // 16).std() / 2.6) > 0.4
            if size > 1 and not (wide and len(better) >= max(5, 0.12 * ok.sum())) and len(better) < 0.5 * clear.sum() + 3 and not (goes_on and len(better) >= max(4, 0.06 * ok.sum())):
                continue
            worth = float(np.minimum(e, rest + 1)[ok].mean()) + (0.02 * size if size < 1 else 0)
            worth *= 0.8 if goes_on else 1
            if worth < best_error:
                best, best_error = (shift, spin), worth
        return best

    def brought(self, shift, spin):
        """The old frame moved to where the new one should be, at half the size and by whole pixels."""
        y, x = np.mgrid[0:self.hh, 0:self.hw]
        X, Y = x - self.hw / 2 + 0.5, y - self.hh / 2 + 0.5     # backwards: good enough for small turns
        u = np.round(x - shift.real / 2 - spin.real * X + spin.imag * Y).astype(int).clip(0, self.hw - 1)
        v = np.round(y - shift.imag / 2 - spin.real * Y - spin.imag * X).astype(int).clip(0, self.hh - 1)
        return self.old[1][v, u]

    def lost(self, row):
        row["move"], self.last, self.last_thing = np.full(4, np.nan), None, None
        row["sure"] = 0.0


def between(p, x, y):
    """The mean of the four nearest pixels, the closer the more."""
    i, j = x.astype(int), y.astype(int)
    a, b = (x - i).astype(np.float32), (y - j).astype(np.float32)
    return (p[j, i] * (1 - a) + p[j, i + 1] * a) * (1 - b) + (p[j + 1, i] * (1 - a) + p[j + 1, i + 1] * a) * b


# what all frames together say

def alike(a, b):
    """1: the same picture but for its brightness; 0: nothing in common."""
    a, b = a.astype(np.float32) - a.mean(), b.astype(np.float32) - b.mean()
    size = math.sqrt(float((a * a).sum() * (b * b).sum()))
    return float((a * b).sum()) / size if size > 64 * 36 * 0.5 else 1.0


def around(v, i, n):
    """The values up to n places before and after i, without i."""
    return np.concatenate([v[max(0, i - n):i], v[i + 1:i + n + 1]])


def filled(v):
    """Gaps bridged by straight lines."""
    v = v.copy()
    for c in v.reshape(len(v), -1).T:
        gone = np.isnan(c)
        if gone.all():
            c[:] = 0
        elif gone.any():
            c[gone] = np.interp(np.flatnonzero(gone), np.flatnonzero(~gone), c[~gone])
    return v


def runs(mask):
    """Beginnings and ends (not included) of stretches that are true."""
    edges = np.flatnonzero(np.diff(np.concatenate([[False], mask, [False]]).astype(int)))
    return list(zip(edges[::2], edges[1::2]))


def smooth(v, n):
    """Mean of a hump of 2n + 1 frames; at the ends of what is there."""
    if n < 1 or len(v) < 3:
        return v.copy()
    k = np.hanning(2 * n + 3)[1:-1]
    weight = np.convolve(np.ones(len(v)), k, "same") if len(v) >= len(k) else None
    if weight is None:
        return v.copy()
    return np.stack([np.convolve(c, k, "same") / weight for c in v.reshape(len(v), -1).T], axis=1).reshape(v.shape)


def tidy(v, digits=3):
    return None if v is None or not math.isfinite(v) else round(float(v), digits)


def spot(cells):
    """A place in words for some of the regions."""
    x, y = ((cells % COLUMNS) + 0.5) / COLUMNS, ((cells // COLUMNS) + 0.5) / ROWS
    return "the whole picture" if len(cells) > 0.6 * ROWS * COLUMNS else "several places" if max(x.std(), y.std()) > 0.25 else place(x.mean(), y.mean())


def place(x, y):
    """A place in the picture in words, from shares of its width and height."""
    words = " ".join(w for w in ("top" if y < 0.34 else "bottom" if y > 0.66 else "", "left" if x < 0.34 else "right" if x > 0.66 else "") if w)
    return words or "middle"


def find_repeats(most, way):
    """Frames that show the same as the one before although everything moves before and after them. `way`: how far something went in each, in work pixels."""
    n, out = len(most), np.zeros(len(most), bool)
    for i in range(1, n):
        near = around(most, i, 5)
        near = near[near > 0] if i > 5 else near[1:] if i <= 5 and len(near) > 1 else near
        if len(near) >= 3:
            usual = np.percentile(near, 70)
            beside = [v[v > 0.4 * usual] for v in (most[max(1, i - 5):i], most[i + 1:i + 6])]
            out[i] = usual > 0.35 and most[i] < 0.12 * usual and min(map(len, beside)) > 0 and median(around(way, i, 5)[around(most, i, 5) > 0.4 * usual]) > 0.35
    for a, b in runs(out):                                      # a rest of a quarter of a second and more is a rest
        if b - a > 12:
            out[a:b] = False
    return out


def find_torn(bands, repeated):
    """Frames of which only a part above or below some row is new: shown while they were exchanged. (number, share from above)"""
    out = []
    usual = np.stack([np.median(bands[max(0, i - 4):i + 5], axis=0) for i in range(len(bands))])
    for i in range(1, len(bands)):
        moves = usual[i] > 0.6
        if moves.sum() < BANDS // 2 or repeated[i]:
            continue
        old = moves & (bands[i] < 0.15 * usual[i])
        m, o = np.flatnonzero(moves), old[moves]
        if 3 <= o.sum() <= len(m) - 3 and np.abs(np.diff(o.astype(int))).sum() == 1:
            k = int(np.flatnonzero(np.diff(o.astype(int)))[0])
            out.append((i, (m[k] + m[k + 1] + 1) / 2 / BANDS))
    return out


def find_odd(thumbs):
    """As tools/films/jumps.py does it: frames unlike both neighbours while these are alike, and cuts."""
    n, odd, cuts = len(thumbs), [], []
    t = thumbs.astype(np.float32)
    step = np.abs(np.diff(t, axis=0)).mean(axis=(1, 2)) if n > 1 else np.zeros(0)
    for i in range(1, n - 1):
        least = min(step[i - 1], step[i])
        usual = median(np.concatenate([step[max(0, i - 5):i - 1], step[i + 1:i + 5]]))
        if least > 0.8 and least > 1.25 * np.abs(t[i - 1] - t[i + 1]).mean() and least > 1.4 * usual:   # the last: where a movement turns round the frames beside it are alike, too
            odd.append(i)
    for i in range(1, n):
        s = step[i - 1]
        near = around(step, i - 1, 3)
        if s < 2 or i in odd or i - 1 in odd or s < 3 * max(float(np.percentile(near, 80)), 0.3):
            continue
        if (np.abs(t[i] - t[i - 1]) > 3).mean() > 0.35 and alike(thumbs[i - 1], thumbs[i]) < 0.6 and all(alike(thumbs[i - 1], thumbs[j]) < 0.8 for j in range(i, min(n, i + 40), 3)) \
                and all(alike(thumbs[i], thumbs[j]) < 0.8 for j in range(max(0, i - 40), i, 3)):   # after a flash the old picture comes back
            cuts.append(i)
    joined = []                                                 # (first frame of the new, how many frames stand between old and new: white ones, or black)
    for c in cuts:
        if joined and c - joined[-1][0] <= 6:
            joined[-1] = (c, joined[-1][1] + c - joined[-1][0])
        else:
            joined.append((c, 0))
    return odd, joined


def find_flashes(regions, gain, light, times, cuts, odd, busy):
    """Where it suddenly gets bright: (frame, share of the picture, levels, place, whether it goes away again)."""
    n = len(regions)
    if n < 3:
        return []
    r = regions.reshape(n, -1)
    rise = gain.reshape(n, -1)                                  # what movement does not explain
    two = rise.copy()
    two[:-1] += np.maximum(rise[1:], 0)                         # it may take two frames
    usual = np.stack([np.percentile(np.abs(rise[max(0, i - 20):i + 21]), 75, axis=0) for i in range(n)])
    hit = (two > np.maximum(9, 6 * usual)) & (rise > 0.35 * two) & ~busy
    found = []
    for i in np.flatnonzero(hit.any(axis=1)):
        if any(c - between - 1 <= i <= c + 1 for c, between in cuts) and light[i:i + 3].max() < light[max(0, i - 1)] + 30:
            continue
        if found and times[i] - found[-1]["time"] < 0.08:
            found[-1]["where"] |= hit[i]
            continue
        found.append({"frame": int(i), "time": times[i], "where": hit[i].copy()})
    out = []
    for f in found:
        i, where = f["frame"], f["where"]
        if any(i - o in (0, 1) and shift for o, shift in odd):
            continue
        wide = where.reshape(ROWS, COLUMNS)
        wide = np.pad(wide, 1)
        wide = np.any([np.roll(wide, (a, b), (0, 1)) for a in (-1, 0, 1) for b in (-1, 0, 1)], axis=0)[1:-1, 1:-1].ravel()
        if two[i][wide].sum() < 0.5 * two[i][where].sum():      # what a thing brings into one region it takes from the next; only light adds something
            continue
        before = r[max(0, i - 3):i][:, where].mean() if i else r[0][where].mean()
        after = r[i:i + 1 + int(np.searchsorted(times, times[i] + 1.0)) - i][:, where].mean(axis=1)
        top = float(after.max() - before)
        if top * math.sqrt(where.mean()) < 4 or light[i:i + 6].max() - light[max(0, i - 1)] < 0.4 * two[i][where].sum() / r.shape[1]:   # light that comes to one place and leaves another has only moved
            continue
        k = np.flatnonzero(where)
        x, y = ((k % COLUMNS) + 0.5).mean() / COLUMNS, ((k // COLUMNS) + 0.5).mean() / ROWS
        out.append({"frame": i, "time": tidy(times[i]), "levels": tidy(top, 1), "share": tidy(where.mean(), 2), "where": spot(k), "at": [tidy(x, 2), tidy(y, 2)], "falls_back": bool(after[int(after.argmax()):].min() < before + 0.5 * top),
                    "whole_picture_levels": tidy(light[i:i + 6].max() - light[i - 1] if i else 0, 1)})
    return out


def find_blinks(gain, times):
    """Places that go on and off at once several times, always by as much, at no even beat: [{from, to, changes, levels, share, where}]."""
    n = len(gain)
    if n < 8:
        return []
    size = np.abs(gain)
    usual = np.stack([np.median(size[max(0, i - 15):i + 16], axis=0) for i in range(n)])
    hit = (size > np.maximum(3.5, 5 * usual)) * np.sign(gain)
    groups = []
    for c in np.flatnonzero((hit != 0).sum(axis=0) >= 4):
        i = np.flatnonzero(hit[:, c])
        for part in np.split(i, np.flatnonzero(np.diff(times[i]) > 0.7) + 1):
            part = part[np.concatenate([[True], np.diff(hit[part, c]) != 0])]       # there and back again
            v = size[part, c]
            if len(part) >= 4 and v.std() < 0.35 * v.mean():    # of flashes no two are alike
                g = next((g for g in groups if len(g["at"] & set(part)) >= 0.5 * max(len(g["at"]), len(part))), None)
                if g is None:
                    groups.append(g := {"at": set(part), "levels": 0.0, "cells": set()})
                g["levels"] = max(g["levels"], float(v.mean()))
                g["cells"].add(int(c))
    out = []
    for g in groups:
        k, at = np.array(sorted(g["cells"])), sorted(g["at"])
        out.append({"from": tidy(times[at[0]]), "to": tidy(times[at[-1]]), "changes": len(at), "at": [tidy(t) for t in times[at][:30]], "levels": tidy(g["levels"], 1), "share": tidy(len(k) / gain.shape[1], 2), "where": spot(k)})
    return sorted(out, key=lambda g: -g["levels"] * g["share"] ** 0.5)


def find_combs(speed, step, times):
    """Stretches in which movement goes on in every second frame only, or much more in every second one. `step`: how much changes in each frame; that must alternate, too."""
    n = len(speed)
    if n < 16:
        return []

    def alternates(v, least):
        off = np.zeros(n)
        off[1:-1] = v[1:-1] - (v[:-2] + v[2:]) / 2
        return np.abs(np.convolve(off / np.maximum(np.convolve(v, np.ones(9) / 9, "same"), least) * (-1.0) ** np.arange(n), np.ones(9) / 9, "same"))
    found = []
    for a, b in runs((alternates(speed, 0.04) > 0.45) & (alternates(step, 0.05) > 0.2)):
        if found and times[a] - times[found[-1][1] - 1] < 0.4:
            found[-1] = found[-1][0], b
        else:
            found.append((a, b))
    return [{"from": tidy(times[a]), "to": tidy(times[b - 1])} for a, b in found if b - a >= 10]


def regular(v, beat):
    """Is it like itself after a whole swing, and against itself after half of one? `beat`: swings in a frame."""
    def like(k):
        a, b = v[k:], v[:len(v) - k]
        return float((a * b).sum() / math.sqrt(max(EPS, float((a * a).sum() * (b * b).sum()))))
    whole, half = round(1 / beat), round(0.5 / beat)
    return whole < len(v) // 2 and like(whole) > 0.55 and (half < 1 or like(half) < -0.35)


def find_flicker(series, times, rate):
    """Even flicker in many rows of brightness (frames, rows): the strongest beat in windows of a second, and of 2.2 s for slow ones. Returns {row: [(from, to, hertz, levels)]} and how much of the time each is busy with it."""
    n, found, busy = len(series), {}, np.zeros(series.shape, bool)
    if n < 24 or rate < 8:
        return found, busy
    even = np.linspace(times[0], times[-1], n)                  # uneven times would smear a beat
    s = np.stack([np.interp(even, times, c) for c in series.T], axis=1) if np.ptp(np.diff(times)) > 1e-3 else series
    step = (even[-1] - even[0]) / (n - 1)
    for seconds, slowest, fastest in ((1.0, 4.6, 1e9), (2.2, 2.4, 4.6)):
        size = max(24, round(rate * seconds))
        if size > n:
            if seconds > 1:
                break
            size = n
        hz = np.fft.rfftfreq(size * 4, step)
        ok = (hz >= slowest) & (hz < fastest)
        if not ok.any():
            continue
        t, window = np.linspace(-1, 1, size), np.hanning(size + 2)[1:-1]
        basis = np.linalg.qr(np.stack([t ** k for k in range(4)], axis=1))[0]
        for a in range(0, n - size + 1, max(1, size // 4)):
            part = s[a:a + size] - basis @ (basis.T @ s[a:a + size])
            power = np.abs(np.fft.rfft(part * window[:, None], size * 4, axis=0)) ** 2
            high = power[hz >= 1].sum(axis=0) + EPS
            best = np.where(ok[:, None], power, 0).argmax(axis=0)
            swings = 2 * np.sqrt(power[best, np.arange(s.shape[1])]) / window.sum()
            for c in np.flatnonzero(swings > np.where(np.arange(s.shape[1]) == s.shape[1] - 1, 1.0, 1.8)):
                b, swing = best[c], float(swings[c])
                if power[max(0, b - 7):b + 8, c].sum() < 0.65 * high[c] or not 0 < b < len(hz) - 1 or power[b - 1, c] >= power[b, c] or not regular(part[:, c], hz[b] * step):
                    continue
                last = found.setdefault(c, [])
                busy[a:a + size, c] = True
                if last and a <= last[-1][1] and abs(last[-1][2] - hz[b]) < 0.15 * hz[b]:
                    last[-1] = (last[-1][0], a + size, float(hz[b]) if swing > last[-1][3] else last[-1][2], max(swing, last[-1][3]))
                else:
                    last.append((a, a + size, float(hz[b]), swing))
    return found, busy


def flicker_facts(found, times, light):
    """The same place and beat as one entry, the strongest first."""
    groups = []
    for c, spans in found.items():
        for a, b, hz, swing in spans:
            if (times[b - 1] - times[a]) * hz < min(5, 0.8 * (times[-1] - times[0]) * hz):
                continue
            for g in groups:
                if a < g["b"] and b > g["a"] and abs(g["hertz"] - hz) < 0.12 * hz:
                    g["cells"].add(c), g.update(a=min(a, g["a"]), b=max(b, g["b"]))
                    if swing > g["levels"]:
                        g.update(hertz=hz, levels=swing)
                    g["shares"].append(swing / max(8.0, float(light[a:b, c].mean())))
                    break
            else:
                groups.append({"a": a, "b": b, "hertz": hz, "levels": swing, "cells": {c}, "shares": [swing / max(8.0, float(light[a:b, c].mean()))]})
    out = []
    for g in groups:
        cells = np.array([c for c in g["cells"] if c < ROWS * COLUMNS])
        whole = ROWS * COLUMNS in g["cells"]
        share = len(cells) / (ROWS * COLUMNS)
        x, y = (((cells % COLUMNS) + 0.5).mean() / COLUMNS, ((cells // COLUMNS) + 0.5).mean() / ROWS) if len(cells) else (0.5, 0.5)
        out.append({"from": tidy(times[g["a"]], 2), "to": tidy(times[g["b"] - 1], 2), "hertz": tidy(g["hertz"], 1), "levels": tidy(2 * g["levels"], 1), "percent": tidy(200 * median(g["shares"]), 1), "share": tidy(max(share, 1.0 if whole and share > 0.8 else share), 2),
                    "where": spot(cells) if len(cells) else "the whole picture", "at": [tidy(x, 2), tidy(y, 2)], "whole": whole})
    return sorted(out, key=lambda g: -g["levels"] * (0.1 + g["share"]))


def motion_facts(v, times, solid, usual):
    """From velocities (frames, axes) in w/s: how evenly, when it starts and stops, where it changes suddenly, where it jumps. `solid`: frames whose velocity is known and no repetition."""
    n = len(v)
    speed = np.linalg.norm(v, axis=1)
    out = {"speed": speed, "events": [], "changes": [], "jumps": [], "unevenness_percent": None, "uneven": np.zeros(n)}
    out["smooth"], out["acceleration"], out["jerk"] = v.copy(), np.zeros(n), np.zeros(n)
    if n < 8:
        return out
    dt = np.maximum(np.gradient(times), 1e-4)
    rough = np.zeros(n)
    for i in range(1, n):                                       # a velocity that is unlike all of those beside it, which agree
        near = np.concatenate([v[max(1, i - 4):i], v[i + 1:i + 5]])
        if len(near) < 5:
            continue
        m = np.median(near, axis=0)
        off, spread = np.linalg.norm(v[i] - m), np.median(np.linalg.norm(near - m, axis=1))
        rough[i] = off / max(np.linalg.norm(m), 0.05)
        way = off * (times[i] - times[i - 1])
        if way > 0.008 and off > 1.5 * np.linalg.norm(m) and off > 6 * spread and off > 0.4 and 2 < i < n - 3 and solid[i] and solid[i - 1]:
            if all(np.linalg.norm(q - m) < 0.5 * off for q in (v[i - 1], v[i + 1])):
                out["jumps"].append({"frame": i, "time": tidy(times[i]), "way": tidy(way, 4), "usual_way": tidy(np.linalg.norm(m) * (times[i] - times[i - 1]), 4)})
    out["uneven"] = rough
    steady = v.copy()
    bad = ~solid
    for j in out["jumps"]:
        bad[j["frame"]] = True
    steady[bad] = np.nan
    steady = filled(steady)
    if n > 4:                                                   # single wrong readings would look like jerks
        steady[1:-1] = np.median(np.stack([steady[:-2], steady[1:-1], steady[2:]]), axis=0)
    rate = 1 / usual
    s = smooth(steady, max(1, round(0.02 * rate)))              # 20 ms to each side
    a = np.gradient(s, times, axis=0)
    out["smooth"], out["acceleration"], out["jerk"] = s, np.linalg.norm(a, axis=1), np.linalg.norm(np.gradient(a, times, axis=0), axis=1)
    fast, sharp = np.linalg.norm(s, axis=1), np.linalg.norm(steady, axis=1)
    peak = float(np.percentile(fast[1:], 98))
    if peak < 0.03:
        return out
    # from rest to rest
    high, low = max(0.03, 0.2 * peak), max(0.015, 0.06 * peak)
    for a0, b0 in runs(fast > low):
        if fast[a0:b0].max() < high or times[min(b0, n - 1)] - times[a0] < 0.03:
            continue
        top = float(np.percentile(fast[a0:b0], 90))
        full = np.flatnonzero(sharp[a0:b0] >= 0.9 * top) + a0
        rise = fall = None
        if a0 > 2 and len(full):                                # from a tenth to nine tenths
            low_before = np.flatnonzero(sharp[max(0, a0 - 3):full[0]] < 0.1 * top) + max(0, a0 - 3)
            rise = times[full[0]] - times[low_before[-1] if len(low_before) else a0]
        if b0 < n - 1 and len(full):
            low_after = np.flatnonzero(sharp[full[-1]:b0 + 3] < 0.1 * top) + full[-1]
            fall = times[low_after[0] if len(low_after) else b0] - times[full[-1]]
        out["events"].append({"from": tidy(times[a0]), "to": tidy(times[min(b0, n - 1)]), "speed": tidy(top), "rises_in_ms": tidy(None if rise is None else 1000 * rise, 0), "falls_in_ms": tidy(None if fall is None else 1000 * fall, 0),
                              "acceleration": tidy(out["acceleration"][a0:b0].max(), 2), "jerk_against_speed": tidy(out["jerk"][a0:b0].max() / top, 0), "way": tidy(float((fast[a0:b0] * dt[a0:b0]).sum()), 2)})
    # sudden changes, also within a movement
    acc = out["acceleration"]
    enough = max(1.0, 0.25 * float(acc.max()))
    taken = np.zeros(n, bool)
    for i in np.argsort(acc)[::-1][:400]:
        if acc[i] < enough or len(out["changes"]) == 12:
            break
        if taken[i]:
            continue
        e = a[i] / acc[i]
        ahead = a @ e
        x = y = int(i)
        while x > 1 and ahead[x - 1] > 0.12 * acc[i]:
            x -= 1
        while y < n - 1 and ahead[y + 1] > 0.12 * acc[i]:
            y += 1
        taken[max(0, x - 2):y + 3] = True
        x, y = max(1, x - 1), min(n - 1, y + 1)
        change = float(np.linalg.norm(s[y] - s[x]))
        if change < max(0.08, 0.2 * peak) or not solid[max(1, i - 3):i + 4].all():     # beside a cut or a frame that hangs nobody knows
            continue
        turned = float(s[x] @ s[y]) < 0.5 * fast[x] * fast[y] and min(fast[x], fast[y]) > 0.3 * change
        ms = 1000 * change / float(acc[i])                      # how long it would take at its fastest
        kind = "turns round" if turned else "starts" if fast[x] < 0.15 * fast[y] else "stops" if fast[y] < 0.15 * fast[x] else "gets faster" if fast[y] > fast[x] else "gets slower"
        out["changes"].append({"time": tidy(times[i]), "kind": kind, "from_speed": tidy(fast[x]), "to_speed": tidy(fast[y]), "within_ms": tidy(ms, 0), "acceleration": tidy(acc[i], 1), "jerk_against_change": tidy(out["jerk"][x:y + 1].max() / change, 0)})
    out["changes"].sort(key=lambda c: c["time"])
    moving = (fast > 0.05) & (np.arange(n) > 1)
    for c in out["changes"]:                                    # a blow is sudden, but not uneven
        moving &= np.abs(times - c["time"]) > 0.05
    for j in out["jumps"]:
        moving[j["frame"] - 1:j["frame"] + 2] = False
    if moving.sum() > 5:
        second = np.zeros(n)
        second[1:-1] = np.linalg.norm(v[1:-1] - (v[:-2] + v[2:]) / 2, axis=1)
        out["unevenness_percent"] = tidy(100 * float(second[moving].sum() / fast[moving].sum()), 1)
    return out


def fit_sound(sudden, onsets):
    """Which beginning of a sound belongs to which sudden change of the picture: the nearest to each other, if it comes at most 0.25 s after it or 0.12 s before. Positive: the sound is late."""
    pairs = []
    if not sudden or not onsets:
        return pairs
    p, s = np.array([e["time"] for e in sudden]), np.array([o["at"] for o in onsets])
    gap = s[None] - p[:, None]
    for i, j in enumerate(np.abs(gap).argmin(axis=1)):
        if -0.12 <= gap[i, j] <= 0.25 and np.abs(gap[:, j]).argmin() == i:
            pairs.append({"picture": tidy(p[i]), "what": sudden[i]["what"], "sound": tidy(s[j]), "sound_later_by_ms": tidy(1000 * gap[i, j], 0)})
    return pairs


def judge(w, times, film):
    """All facts and curves of what a Watcher saw. `film`: size, rate and notes of the file."""
    n, rows = w.n, w.rows
    get = lambda name: np.array([r[name] for r in rows])        # noqa: E731
    times = np.asarray(times, float)
    gaps = np.diff(times)
    usual = median(gaps) if n > 1 else 1 / film.rate
    jitter = np.abs(gaps - usual)
    if n > 1 and jitter.max() < 1.6e-3:                         # times in whole milliseconds, as some files have them: no unevenness
        times = np.linspace(times[0], times[-1], n)
        gaps, usual = np.diff(times), (times[-1] - times[0]) / (n - 1)
    step, most, light, regions, bands, thumbs = get("step"), get("most"), get("light"), get("regions"), get("bands"), np.array(w.thumbs)
    curves = {"times": times, "step": step, "changed": get("changed"), "light": light, "sure": get("sure"), "gaps": gaps}
    ways = np.linalg.norm(np.nan_to_num(get("move")), axis=1) + np.linalg.norm(np.nan_to_num(get("thing")), axis=1)
    repeated = find_repeats(most, ways)
    odd, cuts = find_odd(thumbs)
    torn = find_torn(bands, repeated)
    late = [int(i) + 1 for i in np.flatnonzero(gaps > 1.5 * usual)] if n > 2 else []

    since = np.concatenate([[usual], gaps]) if n > 1 else np.array([usual])
    move, thing = get("move") / w.w / since[:, None], get("thing") / w.w / since[:, None]
    solid = ~np.isnan(move[:, 0]) & ~repeated & (get("sure") > 0.25)
    for c, between_them in cuts:
        solid[c - between_them:c + 1] = False
    solid[[i for o in odd for i in (o, o + 1)]] = False         # one frame out of line is no change of the movement
    move[~solid & ~repeated] = np.nan
    if n:
        move[0] = move[1] if n > 1 else 0
    move = filled(move)
    whole = motion_facts(move, times, solid, usual)
    # a thing only counts where it is seen for a while
    seen = ~np.isnan(thing[:, 0])
    things = []
    joined = seen.copy()
    for a, b in runs(~seen):
        if b - a <= 4 and a > 0 and b < n:
            joined[a:b] = True
    at = get("place")
    for a, b in runs(joined):
        if b - a >= max(10, 0.2 / usual) and seen[a:b].mean() > 0.6:
            k = max(4, round(0.1 / usual))                      # rest before and after belongs to a start and a stop; but if something still changes there, it was only lost from sight
            lead = a - k if a > k + 1 and median(most[a - k:a - 1]) < 0.3 * median(most[a + 1:a + k]) else a
            tail = b + k if b + k < n and median(most[b + 1:b + k]) < 0.3 * median(most[b - k:b]) else b
            v = np.zeros((tail - lead, 2))
            v[a - lead:b - lead] = np.where(repeated[a:b, None], 0, thing[a:b])
            known = ~np.isnan(v[:, 0]) & ~repeated[lead:tail]
            m = motion_facts(filled(v), times[lead:tail], known, usual)
            m["a"], m["b"] = lead, tail
            things.append(m)
    curves.update(move=move, whole=whole, things=things, regions=regions)

    gain = get("gain").reshape(n, -1)
    for i, _ in torn:
        gain[i:i + 2] = 0                                       # the old part of the picture is no change of light
    for i, between_them in cuts:
        gain[i - between_them:i + 1] = 0
    unmoved = np.cumsum(gain, axis=0)                           # how bright each region is, without what movement carries through it
    beats, busy = find_flicker(np.concatenate([unmoved, light[:, None]], axis=1), times, 1 / usual)
    flicker = flicker_facts(beats, times, np.concatenate([regions.reshape(n, -1), light[:, None]], axis=1))
    second = np.abs(light[1:-1] - (light[:-2] + light[2:]) / 2) if n > 2 else np.zeros(1)
    curves["restless"] = np.concatenate([[0], second, [0]]) if n > 2 else np.zeros(n)

    f = {"width": film.width, "height": film.height, "codec": film.codec, "frames": n, "first_number": int(round(times[0] * film.rate)), "from": tidy(times[0]), "to": tidy(times[-1]), "seconds": tidy(times[-1] - times[0] + usual), "rate_said": tidy(film.rate, 2), "rate": tidy(1 / usual, 2)}
    if film.colours:
        f["colours"] = film.colours
    moves = most > 0.35
    fresh = moves & ~repeated
    f["new_pictures_per_second"] = tidy(fresh.sum() / max(EPS, since[moves | repeated].sum()), 1) if (moves | repeated).sum() > 5 else None
    f["still_share"] = tidy(float((most[1:] < 0.05).mean()) if n > 1 else 1.0, 2)
    f["repeated"] = {"count": int(repeated.sum()), "times": [tidy(t) for t in times[repeated][:60]], "frames": [int(i) for i in np.flatnonzero(repeated)[:60]]}
    apart = np.diff(np.flatnonzero(repeated))
    f["repeated"]["every"] = int(np.median(apart)) if len(apart) >= 4 and np.median(apart) > 1 and (apart == np.median(apart)).mean() > 0.7 and repeated.sum() * np.median(apart) > 0.5 * (moves | repeated).sum() else None
    f["combs"] = [{"what": "the picture", **c} for c in find_combs(whole["speed"], step, times)]
    for m in things:
        f["combs"] += [{"what": "a thing", **c} for c in find_combs(m["speed"], step[m["a"]:m["b"]], times[m["a"]:m["b"]]) if not any(c["from"] < q["to"] and c["to"] > q["from"] for q in f["combs"])]
    f["frame_times"] = {"usual_ms": tidy(1000 * usual, 2), "longest_ms": tidy(1000 * gaps.max(), 1) if n > 1 else None, "spread_ms": tidy(1000 * gaps.std(), 2) if n > 1 else None, "late": [{"frame": i, "time": tidy(times[i]), "ms": tidy(1000 * gaps[i - 1], 1)} for i in late[:60]], "late_count": len(late)}
    f["cuts"] = [{"frame": i, "time": tidy(times[i]), "frames_between": b, "between_is": None if not b else "bright" if light[i - 1] > 150 else "dark" if light[i - 1] < 12 else "something else"} for i, b in cuts]
    f["odd_frames"] = []
    raw, spots = get("move") / w.w, regions.reshape(n, -1)
    for i in odd[:60]:
        off = np.abs(spots[i] - (spots[i - 1] + spots[i + 1]) / 2)
        here = np.flatnonzero(off > 0.4 * off.max())
        hop = float(np.linalg.norm(raw[i] - (raw[i] + raw[i + 1]) / 2))
        f["odd_frames"].append({"frame": i, "time": tidy(times[i]), "where": spot(here),
                                "out_of_line_by": tidy(hop, 4) if hop > 0.004 else None, "brighter_by": tidy(light[i] - (light[i - 1] + light[i + 1]) / 2, 1)})
    flashes = find_flashes(regions, gain, light, times, cuts, [(o["frame"], abs(o["brighter_by"]) < 5) for o in f["odd_frames"]], busy[:, :-1])
    f["torn"] = [{"frame": i, "time": tidy(times[i]), "height": tidy(h, 2)} for i, h in torn[:60]]
    f["flicker"] = flicker[:12]
    even = [(times[a], times[b - 1]) for c in beats.values() for a, b, _, _ in c]
    f["blinks"] = [b for b in find_blinks(gain, times) if b["levels"] * math.sqrt(b["share"]) > 0.4 and not any(a - 0.1 <= b["from"] and b["to"] <= e + 0.1 for a, e in even)][:8]
    f["flashes"] = flashes[:60]
    part = move.copy()
    f["whole_picture"] = {"mean_speed": tidy(whole["speed"][1:].mean() if n > 1 else 0), "peak_speed": tidy(np.linalg.norm(whole["smooth"], axis=1).max()), "unevenness_percent": whole["unevenness_percent"],
                          "way_right": tidy((part[1:, 0] * gaps).sum()), "way_down": tidy((part[1:, 1] * gaps).sum()), "zoom": tidy(math.exp(np.clip((part[1:, 2] * gaps).sum() * w.w / w.reach, -20, 20))), "turn_degrees": tidy(math.degrees((part[1:, 3] * gaps).sum() * w.w / w.reach), 1),
                          "events": whole["events"][:40], "changes": whole["changes"], "jumps": whole["jumps"][:40], "known_share": tidy(solid.mean(), 2)}
    f["things"] = []
    for m in things:
        i = np.flatnonzero(~np.isnan(at[m["a"]:m["b"], 0])) + m["a"]
        f["things"].append({"from": tidy(times[m["a"]]), "to": tidy(times[m["b"] - 1]), "at_first": [tidy(v, 2) for v in at[i[0]]], "at_last": [tidy(v, 2) for v in at[i[-1]]], "peak_speed": tidy(np.linalg.norm(m["smooth"], axis=1).max()),
                            "unevenness_percent": m["unevenness_percent"], "events": m["events"], "changes": m["changes"], "jumps": [{**j, "frame": j["frame"] + int(m["a"])} for j in m["jumps"]]})
    for m in [f["whole_picture"], *f["things"]]:                # there every second step is a jump
        for name in ("jumps", "changes"):
            m[name] = [j for j in m[name] if not any(c["from"] - 0.1 < j["time"] < c["to"] + 0.1 for c in f["combs"])]
    # a thing that jumps too far to be found again: a single change much larger than those around it
    known = {j["frame"] for j in whole["jumps"]} | {j["frame"] for t in f["things"] for j in t["jumps"]} | set(odd) | {i + 1 for i in odd} | {c + k for c, b in cuts for k in range(-b, 1)}
    f["leaps"] = []
    for i in range(4, n - 4):
        near = around(step, i, 4)
        near = near[near > 0.12 * median(near)]
        if len(near) > 4 and step[i] > 1.7 * near.max() and step[i] > 0.25 and near.max() < 1.6 * max(near.min(), EPS) and i not in known and not any(repeated[i - 1:i + 2]) and since[i] < 1.5 * usual and not any(abs(x["frame"] - i) < 3 for x in flashes):
            here = np.abs(regions[i] - regions[i - 1]).ravel()
            here = np.flatnonzero(here > 0.5 * here.max())
            f["leaps"].append({"frame": i, "time": tidy(times[i]), "where": spot(here)})
    f["sudden"] = sudden_of(f)
    f["notes"] = film.notes
    curves["first"] = f["first_number"]
    return f, curves


def sudden_of(f):
    """Everything in the picture that happens at once and could have a sound, or need one."""
    out = [{"time": c["time"], "what": "cut"} for c in f["cuts"]] + [{"time": c["time"], "what": "odd frame"} for c in f["odd_frames"]]
    out += [{"time": c["time"], "what": "jump"} for c in f["whole_picture"]["jumps"] + [j for t in f["things"] if (t["unevenness_percent"] or 0) < CLEAR for j in t["jumps"]]]
    out += [{"time": c["time"], "what": f"something new ({c['where']})"} for c in f["leaps"]]
    out += [{"time": c["time"], "what": f"flash ({c['where']})" if c["falls_back"] else f"light goes on ({c['where']})"} for c in f["flashes"]]
    clear = [t for t in f["things"] if (t["unevenness_percent"] or 0) < CLEAR]     # of a swarm of things nobody can say when it starts
    for name, m in [("the picture", f["whole_picture"])] + [("a thing", t) for t in clear]:
        out += [{"time": c["time"], "what": f"{name} {c['kind']}"} for c in m["changes"] if c["within_ms"] < 120]
    out.sort(key=lambda e: e["time"])
    kept = []
    for e in out:
        if kept and e["time"] - kept[-1]["time"] < 0.03:
            kept[-1]["what"] += " and " + e["what"] if e["what"] not in kept[-1]["what"] else ""
        else:
            kept.append(dict(e))
    return kept


def watch(film, every=None, arrows=()):
    """Looks at all of a Film: the Watcher, its facts and curves, and its sound."""
    w, h = film.work_size(WORK)
    guess = film.rate * min(film.longest, film.whole or film.longest)
    seen = Watcher(w, h, every or max(1, int(guess // 4500)), arrows)
    for _, rgb in film.frames(w, h):
        seen.see(rgb)
    facts, curves = judge(seen, film.times, film)
    sound = film.heard()
    if sound is not None and np.abs(sound[0]).max() > 2e-4:
        import hear
        x, rate = sound
        facts["sound"] = {"lufs": tidy(hear.loudness(x[:, None], rate), 1), "onsets": []}
        env, slow = hear.strength(x, rate, 0.003), hear.strength(x, rate, 0.01)
        top = hear.db(slow.max() ** 2)
        for at in hear.onsets(x, rate, env)[:400]:
            i = int(at * rate)
            level = hear.db(slow[i:i + int(0.1 * rate)].max() ** 2) if i < len(slow) else -99
            if level > top - 30:
                facts["sound"]["onsets"].append({"at": tidy(at + film.begin), "level_db": tidy(level, 1)})
        facts["sound"]["pairs"] = fit_sound(facts["sudden"], facts["sound"]["onsets"])
    else:
        facts["sound"] = None
        if sound is not None:
            film.notes.append("its sound track is silent")
        sound = None
    return seen, facts, curves, sound
