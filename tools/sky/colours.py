#!/usr/bin/env python3
"""Which three colours of light stand for all of them in air: the matrix in src/base/air.cpp.

    test_air spectrum > spectrum.txt && python3 tools/sky/colours.py spectrum.txt [--all]

The file has the sky for 45 colours, for 9 heights of the sun and 9 places each: the truth, as red, green
and blue of a screen. This program tries every three pure colours and finds for each the matrix that comes closest to
it (least squares of the relative error), then prints the best. White is the light of a clear noon, sun at
60 degrees, as in a camera set to daylight.
"""
import itertools
import sys

import numpy as np

LUMINANCE = np.array([0.2126, 0.7152, 0.0722])
SUNS, PLACES = (60, 30, 10, 5, 2, 0, -2, -4, -6), 9


def on_the_ground(light):
    """Sun and sky at noon on a level floor, roughly: the first case is the sun, the next four the sky."""
    return light[..., 0] * np.sin(np.radians(60)) + np.pi * light[..., 1:5].mean(-1)


def main():
    lines = [line.split()[1:] for line in open(sys.argv[1]) if line.startswith("wave")]
    numbers = np.array(lines, float)
    waves, eye, light = numbers[:, 0], numbers[:, 1:4], numbers[:, 4:]
    truth = eye.T @ light
    truth /= on_the_ground(truth)[:, None]
    brightness = LUMINANCE @ truth
    use = brightness > 1e-9
    at = lambda wave: np.array([np.interp(wave, waves, case) for case in light.T])
    error = lambda found: np.sqrt((((found - truth)[:, use] / brightness[use]) ** 2).mean())

    usual = np.stack([at(w) for w in (0.680, 0.550, 0.440)])
    usual /= on_the_ground(usual)[:, None]
    best = None
    for three in itertools.product(np.arange(0.590, 0.691, 0.01), np.arange(0.520, 0.581, 0.01), np.arange(0.430, 0.481, 0.01)):
        three_lights = np.stack([at(w) for w in three])
        fitted = np.linalg.lstsq((three_lights[:, use] / brightness[use]).T, (truth[:, use] / brightness[use]).T, rcond=None)[0].T
        off = error(fitted @ three_lights)
        if best is None or off < best[0]:
            best = off, three, fitted, fitted @ three_lights
    off, three, matrix, found = best
    print(f"usual (680, 550, 440 nm as red, green, blue): {error(usual):.3f} off, of the brightness; best three: {[round(1000 * w) for w in three]}: {off:.3f}")
    # Sunlight outside the air shall count as 1.
    print("matrix, row by row:\n", np.array2string(matrix / (LUMINANCE @ matrix.sum(1)), precision=5, suppress_small=True))
    if "--all" in sys.argv:
        colour = lambda c: " ".join(f"{x:5.2f}" for x in c / (LUMINANCE @ c))
        for case in np.flatnonzero(use):
            print(f"sun {SUNS[case // PLACES]:3}, place {case % PLACES}: truth {colour(truth[:, case])} | usual {colour(usual[:, case])} | three {colour(found[:, case])}, brightness {LUMINANCE @ found[:, case] / brightness[case]:.2f}")


if __name__ == "__main__":
    main()
