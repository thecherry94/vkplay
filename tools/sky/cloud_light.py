#!/usr/bin/env python3
"""How light finds its way through a cloud: the numbers in src/base/shaders/cloud_light.slang.

    build/linux-release/test_clouds places out/places.bin 4096 256     the truth at 13 000 places in clouds, five hours of the day; a minute on five cores
    python3 tools/sky/cloud_light.py out/places.bin                    fits them; needs numpy, a minute

The truth: light that wanders by chance through our clouds, is scattered as often as it likes and never swallowed (tests/test_cloud_walk.slang).
The shader cannot do that. It knows how much cloud lies between a place and the sun, how much on the other side, and whether other clouds stand before
the sun further away. From that it adds up three things:
 - light that was turned once: exact, nothing to fit;
 - light that was turned a few times and remembers roughly where it came from: it falls off slower and is spread wider;
 - light that has forgotten it and wanders. Of that there is the more, the closer the lit side is compared with the
   way out on the other side: a straight line from one side to the other (two-stream theory, Bohren 1987).

The numbers are fitted to the true thickness of the clouds and not to what the shader finds with its few reads. Those are off now and then, and whoever
fits to a measure that is sometimes wrong gets a formula that believes it less: shades too light and tops too dull.
Only how bright the clouds of an hour are on the whole is asked for with the shader's reads as well.
"""
import sys
import numpy as np

ROUND = 1 / (4 * np.pi)


def lobe(g, c):
    return ROUND * (1 - g * g) / (1 + g * g - 2 * g * c) ** 1.5


def droplet(c):
    return 0.93 * lobe(0.947, c) + 0.07 * lobe(-0.3, c)


def simplex(f, x, rounds):
    """Nelder and Mead 1965: the lowest place of f, without its slopes."""
    x = np.array(x, float)
    points = [x] + [x + np.eye(len(x))[i] * (0.25 * abs(x[i]) + 0.02) for i in range(len(x))]
    values = [f(p) for p in points]
    for _ in range(rounds):
        order = np.argsort(values)
        points, values = [points[i] for i in order], [values[i] for i in order]
        middle = np.mean(points[:-1], 0)
        over = 2 * middle - points[-1]
        value = f(over)
        if value < values[0]:
            further = 3 * middle - 2 * points[-1]
            other = f(further)
            points[-1], values[-1] = (further, other) if other < value else (over, value)
        elif value < values[-2]:
            points[-1], values[-1] = over, value
        else:
            half = 0.5 * (middle + points[-1])
            value = f(half)
            if value < values[-1]:
                points[-1], values[-1] = half, value
            else:
                points = [points[0]] + [0.5 * (points[0] + p) for p in points[1:]]
                values = [values[0]] + [f(p) for p in points[1:]]
    return np.abs(points[int(np.argmin(values))]), min(values)


def main():
    rows = np.fromfile(sys.argv[1], np.float32).reshape(-1, 28).astype(float)
    rows = rows[rows[:, 7] < 0.98]          # within ten degrees of the sun a few places have more light than all others together
    once, few, many, above, ours, ours_above, _, cosine = rows[:, :8].T
    found = dict(before=rows[:, 8], behind=rows[:, 9], open=rows[:, 10], far=rows[:, 11], over=rows[:, 12], under=rows[:, 13])
    real = dict(before=rows[:, 16], behind=rows[:, 18], open=np.exp(-rows[:, 17]), far=np.minimum(rows[:, 17], 400), over=rows[:, 20], under=rows[:, 21])
    sine, amount = rows[:, 24], rows[:, 25]
    hours = [np.nonzero((sine == s) & (amount == a))[0] for s, a in sorted(set(zip(sine, amount)), reverse=True)]
    truth = once + few + many

    def few_of(x, t):
        a, p, g, b = np.abs(x)
        b = min(b, 1)
        return t["open"] * a * np.exp(-p * t["before"]) * (b * lobe(min(g, 0.83), cosine) + (1 - b) * ROUND)      # a sharper lobe would say things about places that are left out

    def many_of(x, t):
        a, p, k, leak, others = np.abs(x)
        line = lambda before: (k * t["behind"] + 0.592) / (k * (before + t["behind"]) + 2 * 0.592)
        lit = line(t["before"]) * (1 - np.exp(-0.134 * (t["before"] + t["behind"]))) * np.exp(-leak * (1 - amount) * t["before"])
        shaded = line(t["before"] + t["far"]) * (others * (1 - amount) + amount)
        return a * ROUND * sine ** p * (t["open"] * lit + (1 - t["open"]) * shaded)

    def off(made, wanted):
        """Every hour counts the same, dark places more than their light would, and the mean of each hour once more."""
        e = 0
        for i in hours:
            whole = truth[i].mean()
            e += np.mean((np.sqrt(made[i]) - np.sqrt(wanted[i])) ** 2) / whole + 2 * (made[i].mean() - wanted[i].mean()) ** 2 / whole ** 2
        return e / len(hours)

    straight = lambda t: t["open"] * np.exp(-t["before"]) * droplet(cosine)
    first, _ = simplex(lambda x: off(few_of(x, real), few), [1, 0.14, 0.8, 0.6], 400)
    second, _ = simplex(lambda x: off(many_of(x, real), many), [2.9, 0.44, 0.043, 0.009, 0.57], 500)
    made = lambda x, t: straight(t) + few_of(x[:4], t) + many_of(x[4:], t)

    def together(x):
        seen = made(x, found)
        return off(made(x, real), truth) + np.mean([(seen[i].mean() / truth[i].mean() - 1) ** 2 for i in hours])

    x, error = simplex(together, np.r_[first, second], 1200)
    print("turned    %.3f exp(-%.3f before), lobe %.3f, its share %.3f" % (x[0], x[1], min(x[2], 0.83), min(x[3], 1)))
    print("wandered  %.3f, steepness ^ %.3f, line %.4f, out at the sides %.4f, behind others %.3f   (off by %.3f)" % (*x[4:], error))
    from_above = lambda x, t: (abs(x[1]) + abs(x[0]) * t["under"]) / (2 * abs(x[1]) + abs(x[0]) * (t["over"] + t["under"]))
    y, error = simplex(lambda x: np.mean([np.mean((from_above(x, real)[i] - above[i]) ** 2) for i in hours]), [0.045, 0.66], 200)
    print("above     %.4f, %.3f   (off by %.3f)" % (*y, error ** 0.5))
    print("\nsine cover |  truth   fitted  with the shader's reads  the shader now | the same, darkest and brightest third in order of the fit")
    for i in hours:
        fitted, seen = made(x, real), made(x, found)
        order = i[np.argsort(seen[i])]
        dark, bright = order[: len(i) // 3], order[-(len(i) // 3):]
        print(f"{sine[i[0]]:.2f} {amount[i[0]]:.1f} | {truth[i].mean():.4f}  {fitted[i].mean():.4f}  {seen[i].mean():.4f}  {ours[i].mean():.4f} | "
              f"{truth[dark].mean():.4f} {seen[dark].mean():.4f}   {truth[bright].mean():.4f} {seen[bright].mean():.4f}")


main()
