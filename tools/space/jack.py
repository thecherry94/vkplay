"""What carries a weapon out of its hole: a jack, as below a lift table. Two pairs of arms lie flat on the floor of the hole; a hydraulic ram pulls their elbows together, and the table on them rises. On the table a fork turns, and
the weapon tilts between its ears. Philipp, 2026-12-31, about weapons on a hidden post: "the weapon hardpoints are floating. They have no support connectors that move and pivot them out of their boxes in the hull".
Every part is a mesh of its own around the pin it turns on, for a hole one metre wide; src/scenes/space/mounts.cpp (`jack`) works out where each is and has the same numbers. Things lie along z, y is out of the hull.
Three stuffs in every part, since things of one run need equally many: steel, composite, machinery."""
import math

from mathutils import Matrix

from flowing import shell
from facets import chamfered
from shapes import body, box, lathe, loft, moved, pipe

STEEL, DARK, MACHINE = "steel", "dark", "duct"
LINK, PINS = 0.72, 0.10                     # an arm from pin to pin; how far before and behind the middle the pins of table and floor are
TABLE, RACK_TABLE = 0.415, 0.455            # how far below the middle of the weapon the pins of its table are
LOWER_AT, UPPER_AT, THICK = 0.4005, 0.3615, 0.031
CYLINDER, ROD = 0.86, 0.84


def across(r, x0, x1, y, z, stuff=STEEL, sides=16):
    """A pin from x0 to x1."""
    return moved(lathe([(0, x0), (r, x0), (r, x1), (0, x1)], sides, (0, 0, 0), stuff), Matrix.Translation((0, y, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))


def arm(x, wide):
    """One arm beside the weapon, from its pin at 0 to the elbow at -LINK: a beam with a rib along it, broader in its middle."""
    out = []
    side = [(0.030, 0.045), (0.034, 0.00), (0.040, -0.10), (0.040, -LINK + 0.10), (0.034, -LINK), (0.030, -LINK - 0.045)]
    v = [(x + s * wide / 2, y * t, z) for s in (1, -1) for y, z in side for t in (1, -1)]
    n = len(side)
    f = []
    for a in range(n - 1):
        i, j = 2 * a, 2 * (a + 1)
        f += [(i, i + 1, j + 1, j), (2 * n + i, 2 * n + j, 2 * n + j + 1, 2 * n + i + 1), (i, j, 2 * n + j, 2 * n + i), (i + 1, 2 * n + i + 1, 2 * n + j + 1, j + 1)]
    f += [(0, 2 * n, 2 * n + 1, 1), (2 * n - 2, 2 * n - 1, 4 * n - 1, 4 * n - 2)]
    out.append(body(v, f, MACHINE))
    o = math.copysign(1, x)
    for z in (-0.22, -0.36, -0.50):                                             # it is hollow between its ribs
        out.append(box((x + o * (wide / 2 - 0.001), 0, z), (0.006, 0.044, 0.105), DARK, 0.002))
    for z in (0, -LINK):
        out += [across(0.036, x - wide / 2 - 0.0025, x + wide / 2 + 0.0025, 0, z, STEEL, 20), across(0.014, x - wide / 2 - 0.004, x + wide / 2 + 0.004, 0, z, DARK, 6)]
    return out


def link(x):
    out = [*arm(x, THICK), *arm(-x, THICK)]
    return out


def lower():
    # the shaft of the elbow belongs to the lower arms, the collar in its middle takes the ram
    return [*link(LOWER_AT), across(0.019, -LOWER_AT, LOWER_AT, 0, -LINK), *(across(0.027, s * 0.075 - 0.014, s * 0.075 + 0.014, 0, -LINK, DARK) for s in (1, -1))]


def upper():
    return link(UPPER_AT) + [across(0.016, -UPPER_AT, UPPER_AT, 0, 0.0)]


def eye(z=0.0):
    """The end of a ram around the shaft of an elbow."""
    return [across(0.030, -0.055, 0.055, 0, z, MACHINE, 20)]


def cylinder():
    """From its elbow at 0 to -CYLINDER."""
    out = eye() + [lathe([(0, -0.02), (0.026, -0.02), (0.026, -0.05), (0.030, -0.06), (0.030, -CYLINDER + 0.05), (0.0335, -CYLINDER + 0.045), (0.0335, -CYLINDER), (0.018, -CYLINDER), (0.018, -CYLINDER + 0.03), (0, -CYLINDER + 0.03)][::-1], 24, (0, 0, 0), MACHINE)]
    out += [lathe([(0.0305, z), (0.0335, z), (0.0335, z - 0.022), (0.0305, z - 0.022)], 24, (0, 0, 0), STEEL) for z in (-0.12, -0.40, -0.68)]
    out += [pipe([(0.040, 0.004, -0.13), (0.041, 0.006, -0.30), (0.041, 0.006, -0.60), (0.037, 0.004, -0.74)], 0.0065, DARK, 8)]
    return out


def rod():
    """From the other elbow at 0 to +ROD, bright from use."""
    return eye() + [lathe([(0, 0.02), (0.022, 0.02), (0.022, 0.05), (0.0155, 0.06), (0.0155, ROD), (0, ROD)], 24, (0, 0, 0), STEEL), lathe([(0.0225, 0.022), (0.0265, 0.022), (0.0265, 0.040), (0.0225, 0.040)], 20, (0, 0, 0), DARK)]


def rails(low, pin, long_=0.30):
    """Two cheeks of a table with the pins of the upper arms."""
    out = []
    for s in (1, -1):
        out += [box((s * 0.322, (low + pin) / 2 - 0.004, 0), (0.026, low - pin + 0.050, long_), MACHINE, 0.008), box((s * 0.3365, (low + pin) / 2 + 0.006, 0), (0.004, 0.016, long_ * 0.55), DARK)]
        out += [across(0.017, s * 0.325 - 0.03, s * 0.325 + 0.03, pin, z) for z in (PINS, -PINS)]
    return out


def table():
    out = [*rails(-0.372, -TABLE)]
    out += [box((0, -0.376, 0), (0.64, 0.016, 0.30), MACHINE, 0.004)]
    out += [moved(lathe([(0.10, -0.004), (0.215, -0.004), (0.215, 0.010), (0.205, 0.016), (0.10, 0.016)], 40, (0, 0, 0), STEEL), Matrix.Translation((0, -0.372, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X"))]
    out += [box((s * 0.265, -0.366, z), (0.045, 0.014, 0.045), DARK, 0.004) for s in (1, -1) for z in (0.11, -0.11)]
    return out


def rack_table():
    """For missiles, which only come down: brackets instead of a fork."""
    out = [*rails(-0.410, -RACK_TABLE, 0.34), box((0, -0.413, 0), (0.66, 0.016, 0.52), MACHINE, 0.004)]
    out += [box((s * 0.24, -0.396, z), (0.08, 0.026, 0.09), STEEL, 0.006) for s in (1, -1) for z in (0.19, -0.19)]
    out += [box((0, -0.401, z), (0.40, 0.010, 0.035), DARK, 0.003) for z in (0.10, 0, -0.10)]
    return out


def swivel():
    """The fork: a ring, a yoke, and two ears with the shafts on which the weapon tilts; at one of them the motor."""
    out = [moved(lathe([(0.06, 0), (0.198, 0), (0.198, 0.012), (0.18, 0.020), (0.06, 0.020)], 40, (0, 0, 0), STEEL), Matrix.Translation((0, -0.356, 0)) @ Matrix.Rotation(-math.pi / 2, 4, "X"))]
    out += [box((0, -0.332, 0), (0.655, 0.018, 0.15), MACHINE, 0.005)]
    for s in (1, -1):
        x = s * 0.3275
        ear = [[(x + a * 0.0125, y, z) for y, z in ((-0.338, -0.085), (-0.338, 0.085), (-0.10, 0.060), (0.030, 0.050), (0.052, 0.022), (0.052, -0.022), (0.030, -0.050), (-0.10, -0.060))] for a in (-1, 1)]
        out.append(loft(ear, MACHINE))
        out += [across(0.044, x - 0.018, x + 0.020, 0, 0, STEEL, 28), across(0.024, *sorted((s * 0.245, s * 0.33)), 0, 0, STEEL, 20), across(0.020, x - 0.022, x + 0.024, 0, 0, DARK, 6)]
        out.append(box((s * 0.341, -0.19, 0), (0.005, 0.15, 0.050), DARK, 0.002))
    out.append(box((0.358, -0.105, 0), (0.030, 0.10, 0.075), MACHINE, 0.008))
    return out


def base():
    """On the floor of the hole; the pins of the lower arms are at 0."""
    out = [box((0, -0.036, 0), (0.86, 0.012, 0.36), MACHINE, 0.004)]
    for s in (1, -1):
        for z in (PINS, -PINS):
            out += [box((s * 0.4265, -0.012, z), (0.013, 0.058, 0.075), STEEL, 0.004), across(0.015, *sorted((s * 0.376, s * 0.434)), 0, z)]
    out += [box((x, -0.028, z), (0.03, 0.008, 0.03), DARK, 0.003) for x in (-0.28, 0.28) for z in (-0.14, 0.14)]
    return out


def parts():
    return {"arm_jack_base": base(), "arm_jack_lower": lower(), "arm_jack_upper": upper(), "arm_jack_cylinder": cylinder(), "arm_jack_rod": rod(), "arm_jack_table": table(), "arm_jack_swivel": swivel(), "arm_jack_rack": rack_table()}
