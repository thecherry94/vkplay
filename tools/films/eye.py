"""How visible is it that a film changes the wrong way?

The difference between a film and the truth is taken apart into waves: each has a
size, a speed and a height. A wave that never changes is a still error and does not
count here. Every other one is multiplied by how well the eye sees waves of its
size and speed in light of that brightness, and all are put together again.

The result is in units of what can just be seen: a flickering grating that a person
finds in half of all trials reads 1, and one of twice its contrast 2.

How well the eye sees is castleCSF: Ashraf, Mantiuk, Chapiro and Wuerger, "castleCSF -
A contrast sensitivity function of color, area, spatiotemporal frequency, luminance
and eccentricity", Journal of Vision 2024. We take its part for brightness, and leave out

  - colour: noise that changes the hue alone is not seen here;
  - the edge of the field of view: the eye looks straight at everything;
  - the loss above 1000 cd/m2, which no usual screen reaches.

Two more things no such formula knows: that a pattern hides noise lying on it, and that
an eye may follow what moves. So this is the eye at rest, and a strict one.
"""
import math

import numpy as np

# book-begin: viewer
# A screen of 24 inches with 1920 x 1080 pixels, at arm's length, in a lit room.
SCREEN_PIXELS, SCREEN_METRES, DISTANCE_METRES = 1920, 0.53, 0.6
PIXELS_PER_DEGREE = 2 * DISTANCE_METRES * math.tan(math.radians(0.5)) * SCREEN_PIXELS / SCREEN_METRES     # 38
WHITE, BLACK = 200.0, 0.6       # cd/m2; black is never quite black, and mirrors the room
FRAMES_PER_SECOND = 60
# The formula is made for patches. The eye adds up what lies within 1.5 degrees of where
# it looks (the value that served ColorVideoVDP best). Waves broader than that patch are
# taken for ones that just fit into it.
PATCH_DEGREES = 1.5
BROADEST = 0.5 / PATCH_DEGREES
# How far around a point its surroundings reach, to whose light the eye is used.
SURROUNDINGS_DEGREES = 0.5
# book-end: viewer


# book-begin: sensitivity
# Two channels of the eye: a slow one for what rests, a fast one for what flickers.
# The numbers are those of the paper's table 5.
def by_size(cycles, light):
    """How well each channel sees waves of a size, in waves per degree, at its best speed."""
    def shape(peak, width):                     # a parabola, if both axes are logarithmic
        return 10 ** (-np.log10(cycles / peak) ** 2 / 2 ** width)

    def adds_up(largest_area, turning_point):   # over as many waves as fit into the patch
        area = largest_area / (1 + (cycles / turning_point) ** 2)
        return cycles * np.sqrt(area / (1 + area / (math.pi * PATCH_DEGREES ** 2)))

    peak = 1.781 * (1 + 91.57 / light) ** -0.2567
    slow = np.where(cycles < peak, np.maximum(shape(peak, 0.000213), 1 - 0.1002), shape(peak, 0.000213))
    return (56.49 * (1 + 7.547 / light) ** -0.1445 * slow * adds_up(157.1, 0.7023),
            2748 * light ** 0.1934 * shape(0.0003167, 2.676) * adds_up(3.816, 3.014))


def by_speed(hertz, light):
    """What is left of that at another speed, in waves per second."""
    peak = 2.415 * np.log10(light) + 4.704      # in bright light the eye is faster
    return (np.exp(-hertz ** 1.331 / 10.58),
            np.exp(-(hertz ** 0.1898 - peak ** 0.1898) ** 2 / 0.08448))


def sensitivity(cycles, hertz, light):
    """1 / the smallest contrast that is seen."""
    return sum(size * speed for size, speed in zip(by_size(cycles, light), by_speed(hertz, light)))
# book-end: sensitivity


def light_of(film):
    """Of pictures in steps of 255: what the screen sends, in cd/m2."""
    share = np.clip(np.asarray(film, np.float32) / 255, 0, 1)
    linear = np.where(share <= 0.04045, share / 12.92, ((share + 0.055) / 1.055) ** 2.4)
    return BLACK + WHITE * (linear @ np.array([0.2126, 0.7152, 0.0722], np.float32))


# book-begin: waves
def wave_heights(film):
    """Every pixel's course over time as a sum of cosines: 0, 1/2, 1, 3/2 ... waves per film.

    That is the course played forwards and then backwards. It has no jump where the end
    meets the beginning, so something that drifts slowly stays slow."""
    frames = len(film)
    wave, frame = np.mgrid[0:frames, 0:frames]
    cosines = np.cos(np.pi * wave * (frame + 0.5) / frames) * (2 / frames)
    return np.tensordot(cosines.astype(np.float32), film, 1)
# book-end: waves


# book-begin: wrong-changes
def wrong_changes(film, truth, in_view=True, lights=4, pixels_per_degree=None):
    """Both in cd/m2, frame by frame. A map: how visible the wrong changes are at each pixel.
    What was not in view all the time (follow.py) is left out."""
    frames, height, width = truth.shape
    cycles = np.hypot(np.fft.fftfreq(height)[:, None], np.fft.rfftfreq(width)[None]).astype(np.float32) * (pixels_per_degree or PIXELS_PER_DEGREE)
    filtered = lambda spectrum, by: np.fft.irfft2(spectrum * by, s=(height, width))

    soft = np.exp(-2 * (np.pi * cycles * SURROUNDINGS_DEGREES) ** 2)
    surroundings = filtered(np.fft.rfft2(truth.mean(0)), soft).clip(BLACK / 2)
    contrast = wave_heights((film - truth) * in_view / surroundings)

    # The eye filters differently in every light. We do it for a few, and mix the two
    # nearest at every pixel.
    levels = np.geomspace(surroundings.min(), surroundings.max() * 1.001, lights)
    place = np.interp(np.log(surroundings), np.log(levels), np.arange(lights)).astype(np.float32)
    share = [np.clip(1 - np.abs(place - i), 0, 1) for i in range(lights)]
    sizes = [by_size(np.maximum(cycles, BROADEST), light) for light in levels]

    total = np.zeros((height, width))
    for wave in range(1, frames):       # not 0: what is wrong and stays as it is
        hertz = wave / 2 * FRAMES_PER_SECOND / frames
        spectrum = np.fft.rfft2(contrast[wave])
        seen = 0
        for light, (slow, fast), here in zip(levels, sizes, share):
            slow_speed, fast_speed = by_speed(hertz, light)
            seen = seen + here * filtered(spectrum, slow * np.float32(slow_speed) + fast * np.float32(fast_speed))
        total += seen ** 2
    return np.sqrt(2 * total) * in_view         # 2: the mean square of a wave is half the square of its height
# book-end: wrong-changes


def one_number(where, in_view=True):
    return float(np.sqrt(np.mean(where ** 2, where=in_view)))
