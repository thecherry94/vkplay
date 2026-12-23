"""Tests of eye.py and follow.py on calculated films whose answer is known. No graphics card.

    test_eye.py             all checks, then all of them again with mistakes made on purpose
"""
import contextlib
import io
import math
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "book")]
import eye              # noqa: E402
import films            # noqa: E402
import follow           # noqa: E402
import make_diagrams    # noqa: E402
import noise as noises  # noqa: E402

FRAMES, HEIGHT, WIDTH = 60, 96, 192
TIME = np.arange(FRAMES)[:, None, None] / eye.FRAMES_PER_SECOND
Y, X = np.mgrid[0:HEIGHT, 0:WIDTH]


def wall(steps):
    """A film of an even wall, in steps of 255."""
    return np.full((FRAMES, HEIGHT, WIDTH, 3), steps, np.float32)


def noise(steps, seed=1):
    """Patches of 8 x 8 pixels, new ones in every frame."""
    small = np.random.default_rng(seed).normal(0, steps, (FRAMES, HEIGHT // 8, WIDTH // 8))
    return np.kron(small, np.ones((1, 8, 8)))[..., None]


def patches(x):
    """A row of soft patches, 32 pixels apart, moved to the right by x pixels."""
    return np.cos((X - x) * np.pi / 32)[..., None] ** 2 * (np.abs(Y - HEIGHT / 2) < 16)[..., None]


def seen(film, truth):
    return eye.one_number(eye.wrong_changes(eye.light_of(film), eye.light_of(truth)))


def old_swim(film, truth):
    return films.size_of(films.changes(*([films.blocks(p, 8) for p in f] for f in (film, truth))))


# ---- What is known --------------------------------------------------------------
def nothing_moves():
    truth = wall(120)
    truth[:, :, 60:] = 40
    film = truth + 10 * (X % 16 < 8)[None, ..., None]
    return seen(film, truth) < 1e-3 and seen(truth, truth) == 0


def just_visible_is_one():
    """A flickering grating that somebody just about sees, by the formula, reads 1."""
    right = True
    for light, period, hertz in ((100, 8, 10), (100, 32, 2), (10, 16, 5), (2, 64, 1.5), (150, 4, 0.5)):
        contrast = 1 / eye.sensitivity(eye.PIXELS_PER_DEGREE / period, hertz, light)
        truth = np.full((FRAMES, HEIGHT, WIDTH), float(light))
        film = truth * (1 + contrast * np.cos(2 * np.pi * (X / period)) * np.cos(2 * np.pi * hertz * (TIME + 0.5 / eye.FRAMES_PER_SECOND)))
        value = eye.one_number(eye.wrong_changes(film, truth))
        print(f"    {light} cd/m2, {period} pixels per wave, {hertz} Hz: contrast {100 * contrast:.2f} % reads {value:.3f}")
        right &= abs(value - 1) < 0.03
    return right


def slow_beats_fast():
    """Patches that creep over a wall, against the same ones flickering 30 times a second."""
    truth = wall(120)
    creep = truth + 4 * np.stack([patches(12 * t) for t in TIME[:, 0, 0]])
    flicker = truth + 4 * np.stack([patches(0) * (i % 2) for i in range(FRAMES)])
    new, old = (f(creep, truth) / f(flicker, truth) for f in (seen, old_swim))
    print(f"    creeping against flickering: {new:.2f} times as visible, {old:.2f} by the old swim")
    # The eye, by the formula: patches 32 pixels apart, passing at 12 pixels a second, against 30 Hz.
    return new > 3 and old < 0.3


def dark_wall_shows_more():
    """The same noise in steps of 255 is a larger share of a dark wall's light."""
    dark, bright = wall(40), wall(200)
    new, old = (f(dark + noise(3), dark) / f(bright + noise(3), bright) for f in (seen, old_swim))
    print(f"    the same steps on a dark and a bright wall: {new:.2f} times as visible, {old:.2f} by the old swim")
    return 1.3 < new < 4 and abs(old - 1) < 0.01


def bright_wall_shows_more():
    """Of noise that is the same share of the light, the eye sees less in the dark."""
    value = {}
    for light in (2, 100):
        truth = np.full((FRAMES, HEIGHT, WIDTH), float(light))
        value[light] = eye.one_number(eye.wrong_changes(truth * (1 + 0.01 * noise(1)[..., 0]), truth))
    print(f"    1 % of noise: {value[100]:.2f} at 100 cd/m2, {value[2]:.2f} at 2 cd/m2")
    return value[100] > 1.3 * value[2]


def map_shows_where():
    truth = wall(120)
    film = truth + noise(4) * (X < WIDTH // 2)[None, ..., None]
    where = eye.wrong_changes(eye.light_of(film), eye.light_of(truth))
    middle = lambda x: where[:, x - 8:x + 8]
    return middle(WIDTH // 4).min() > 10 * middle(WIDTH * 3 // 4).max()


def curve_is_the_published_one():
    """As the book's drawing has it, which is another spelling; and as is known of eyes."""
    s = eye.sensitivity
    if not all(math.isclose(s(c, h, light), make_diagrams.eye_sees(c, h, light), rel_tol=1e-5)
               for c in (0.4, 1.0, 3.0, 12.0) for h in (0.5, 4.0, 30.0) for light in (1.0, 20.0, 180.0)):
        return False
    finest = max(np.geomspace(0.5, 30, 200), key=lambda c: s(c, 0.5, 100))
    return (2 < finest < 5 and 200 < s(finest, 0.5, 100) < 300              # waves of a third of a degree, seen from a contrast of 0.4 % on
            and s(1, 10, 100) > s(1, 1, 100) and s(8, 10, 100) < s(8, 1, 100)     # broad things: flicker shows more; fine ones: rest does
            and s(1, 30, 100) < s(1, 8, 100) / 4                            # 30 Hz is nearly too fast
            and s(1, 30, 2) < s(1, 30, 100) / 3)                            # and in the dark more so


def camera_is_the_renderers():
    """Turning left moves things to the right, looking up moves them down, a step to the right moves them left."""
    ahead = np.array([[[0.0, 0.0, -2.0]]])
    where = lambda *pose: np.array(follow.seen_at(pose, ahead, 720, 1280)[:2]).ravel() - (639.5, 359.5)
    pixels = 720 / 2 / math.tan(math.radians(30))       # one metre, a metre away; 60 degrees from top to bottom
    return (np.allclose(where(0, 0, 0, 5, 0), (pixels * math.tan(math.radians(5)), 0))
            and np.allclose(where(0, 0, 0, 0, 5), (0, pixels * math.tan(math.radians(5))))
            and np.allclose(where(0.1, 0, 0, 0, 0), (-pixels * 0.05, 0))
            and np.allclose(where(0, 0.1, 0, 0, 0), (0, pixels * 0.05)))


def what_sticks_to_a_wall_is_still():
    """The camera walks past a wall with a wrong shadow on it. The eye follows the wall, so nothing changes; if
    the shadow is a different one in every frame, that is seen as before."""
    poses = [(0.02 * i, 0.01 * i, 0, 10 + 0.1 * i, -5) for i in range(FRAMES)]
    def wall_at(pose):                      # a wall 3 metres ahead: how far away, and where on it
        ray = follow.points((0, 0, 0, *pose[3:]), np.ones((HEIGHT, WIDTH)))
        far = (-3 - pose[2]) / ray[..., 2]
        return far, follow.points(pose, far)
    shadow = lambda p, phase=0: 10 * np.cos(2 * np.pi * (p[..., 0] + phase) / 0.4) * np.cos(2 * np.pi * p[..., 1] / 0.4)
    truth = np.full((FRAMES, HEIGHT, WIDTH), 60.0)
    far = wall_at(poses[FRAMES // 2])[0]
    def seen_on_it(film):
        pictures, in_view = follow.follow([film, truth], poses, far)
        return eye.one_number(eye.wrong_changes(*pictures, in_view), in_view), in_view.mean()
    sticks, share = seen_on_it(truth + np.stack([shadow(wall_at(p)[1]) for p in poses]))
    creeps, _ = seen_on_it(truth + np.stack([shadow(wall_at(p)[1], 0.004 * i) for i, p in enumerate(poses)]))
    at_rest = eye.one_number(eye.wrong_changes(truth + np.stack([shadow(wall_at(p)[1]) for p in poses]), truth))
    print(f"    a shadow that sticks to the wall reads {sticks:.2f}, one that creeps over it {creeps:.1f}; an eye at rest would read {at_rest:.1f}")
    return share > 0.5 and sticks < 0.03 * creeps and at_rest > 20 * sticks


def noise_needs_no_truth():
    """Films with different random numbers, and nobody says what is right: the noise of one film comes out."""
    truth = wall(120)
    truth[:, :, 60:] = 60
    films = np.stack([eye.light_of(truth + noise(3, seed)) for seed in range(1, 5)])
    known = np.mean([eye.one_number(eye.wrong_changes(film, eye.light_of(truth))) for film in films])
    still, far = [(0, 0, 0, 0, 0)] * FRAMES, np.full((HEIGHT, WIDTH), 3.0)
    lens = math.degrees(2 * math.atan(HEIGHT / noises.SCREEN_HEIGHT * math.tan(math.radians(30))))     # one pixel is one on the screen, as above
    where, in_view = noises.seen(films, still, far, lens)
    told = [eye.one_number(w, in_view) for w in where]
    print(f"    noise that reads {known:.2f} against the truth reads {', '.join(f'{t:.2f}' for t in told)} without it")
    return len(told) == 3 and all(abs(t / known - 1) < 0.1 for t in told)


def a_long_lens_follows_too():
    """Places in the world and pixels fit together, through a lens of 11 degrees as well."""
    ahead = np.array([[[0.1, 0.0, -2.0]]])
    x, y, _ = follow.seen_at((0, 0, 0, 0, 0), ahead, 90, 160, 11)
    back = follow.points((0, 0, 0, 0, 0), np.full((90, 160), 2.0), 11)
    return math.isclose(x.item(), 79.5 + 0.05 * 45 / math.tan(math.radians(5.5))) and abs(np.degrees(np.arctan2(back[0, 80, 1], -back[0, 80, 2])) - 5.44) < 0.01


CHECKS = [nothing_moves, just_visible_is_one, slow_beats_fast, dark_wall_shows_more, bright_wall_shows_more, map_shows_where, curve_is_the_published_one, camera_is_the_renderers,
          what_sticks_to_a_wall_is_still, noise_needs_no_truth, a_long_lens_follows_too]


# ---- Mistakes on purpose: each must fail a check -----------------------------------
# Number: what, in which module, what stands there instead.
by_size, by_speed, wave_heights, forward, tall = eye.by_size, eye.by_speed, eye.wave_heights, follow.forward, follow.tall
MISTAKES = {
    270: ("all speeds weigh the same", eye, {"by_speed": lambda hertz, light: (1.0, 0.0)}),
    271: ("all sizes weigh the same", eye, {"by_size": lambda cycles, light: (100 + 0 * cycles, 100 + 0 * cycles)}),
    272: ("the eye is as good in the dark", eye, {"by_size": lambda cycles, light: by_size(cycles, 100), "by_speed": lambda hertz, light: by_speed(hertz, 100)}),
    273: ("speeds taken for twice as fast", eye, {"wave_heights": lambda film: wave_heights(film)[np.arange(len(film)) // 2]}),
    274: ("a still error counts as a change", eye, {"wave_heights": lambda film: np.roll(wave_heights(film), 1, 0)}),
    275: ("sizes in waves per pixel, not per degree", eye, {"PIXELS_PER_DEGREE": 1.0}),
    276: ("the eye does not follow", follow, {"follow": lambda films, poses, distances: (films, np.ones(distances.shape, bool))}),
    277: ("yaw turned the wrong way", follow, {"forward": lambda yaw, pitch: forward(-yaw, pitch)}),
    290: ("two films differ by the noise of both, taken for that of one", noises, {"apart": lambda films: (films[0] - film for film in films[1:])}),
    291: ("every lens taken for one of 60 degrees", follow, {"tall": lambda fov: tall(60)}),
}


def main():
    wrong = []
    for check in CHECKS:
        print(f"{check.__name__}", flush=True)
        if not check():
            wrong.append(check.__name__)
            print("    WRONG")
    for number, (what, module, broken) in MISTAKES.items():
        right = {name: getattr(module, name) for name in broken}
        for name, value in broken.items():
            setattr(module, name, value)
        with contextlib.redirect_stdout(io.StringIO()):
            found = [check.__name__ for check in CHECKS if not check()]
        for name, value in right.items():
            setattr(module, name, value)
        print(f"mistake {number}, {what}: {'found by ' + ', '.join(found) if found else 'NOT NOTICED'}", flush=True)
        if not found:
            wrong.append(f"mistake {number}")
    if wrong:
        sys.exit("WRONG: " + ", ".join(wrong))
    print("all as it should be")


if __name__ == "__main__":
    main()
