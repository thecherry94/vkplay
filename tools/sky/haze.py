#!/usr/bin/env python3
"""How fine dust scatters light, by Mie's theory: the numbers for haze in src/base/air.cpp.

    python3 tools/sky/haze.py            prints them; needs numpy, takes a few seconds

Haze is a mixture of very small grains (around 0.08 micrometres) and few large ones (around 1.2). Their
sizes are those Schneegans and others give for haze on Earth (2024, figure 6,
after measurements of the AERONET stations). Out of it comes what a renderer wants to know:
 - how much of the light is lost and how much of that scattered, for red, green and blue;
 - into which directions, as a sum of three Henyey-Greenstein lobes that a shader can afford.
The test sky_haze_numbers compares the numbers in air.cpp with these.
"""
import sys

import numpy as np

WAVES = {"red": 0.680, "green": 0.550, "blue": 0.440}       # micrometres, as for the coefficients of clean air
MODES = ((-2.5, 0.6, 1000.0), (0.2, 0.6, 1.0))              # mean and spread of ln(radius), and how many
INDEX = 1.4 + 0.006j                                        # how much they bend and swallow light; Schneegans takes 0.015j, sootier air


def mie(x, m, cosines):
    """One sphere of size x = 2 pi r / wavelength: efficiencies and |S1|^2 + |S2|^2 for each cosine."""
    last = int(x + 4 * x ** (1 / 3) + 4)
    inside = m * x
    below = max(last, int(abs(inside))) + 16
    d = np.zeros(below + 1, complex)                        # logarithmic derivative, from above: stable
    for n in range(below, 0, -1):
        d[n - 1] = n / inside - 1 / (d[n] + n / inside)
    psi0, psi1, chi0, chi1 = np.cos(x), np.sin(x), -np.sin(x), np.cos(x)
    pi0, pi1 = np.zeros_like(cosines), np.ones_like(cosines)
    s1, s2 = np.zeros(len(cosines), complex), np.zeros(len(cosines), complex)
    lost = scattered = 0.0
    for n in range(1, last + 1):
        psi = (2 * n - 1) * psi1 / x - psi0
        chi = (2 * n - 1) * chi1 / x - chi0
        xi, xi1 = psi - 1j * chi, psi1 - 1j * chi1
        a = ((d[n] / m + n / x) * psi - psi1) / ((d[n] / m + n / x) * xi - xi1)
        b = ((d[n] * m + n / x) * psi - psi1) / ((d[n] * m + n / x) * xi - xi1)
        lost += (2 * n + 1) * (a + b).real
        scattered += (2 * n + 1) * (abs(a) ** 2 + abs(b) ** 2)
        tau = n * cosines * pi1 - (n + 1) * pi0
        share = (2 * n + 1) / (n * (n + 1))
        s1 += share * (a * pi1 + b * tau)
        s2 += share * (a * tau + b * pi1)
        pi0, pi1 = pi1, ((2 * n + 1) * cosines * pi1 - (n + 1) * pi0) / n
        psi0, psi1, chi0, chi1 = psi1, psi, chi1, chi
    return 2 / x**2 * lost, 2 / x**2 * scattered, np.abs(s1) ** 2 + np.abs(s2) ** 2


def mixture(wave, cosines, sizes=220):
    """Light lost and scattered per grain (areas, square micrometres) and the phase function."""
    log_r = np.linspace(np.log(0.004), np.log(15.0), sizes)
    lost = scattered = 0.0
    towards = np.zeros_like(cosines)
    for lr in log_r:
        count = sum(many * np.exp(-0.5 * ((lr - mean) / spread) ** 2) / (spread * np.sqrt(2 * np.pi)) for mean, spread, many in MODES)
        r, k = np.exp(lr), 2 * np.pi / wave
        q_lost, q_scattered, s = mie(k * r, INDEX, cosines)
        lost += count * q_lost * np.pi * r * r
        scattered += count * q_scattered * np.pi * r * r
        towards += count * s / (2 * k * k)
    step, grains = log_r[1] - log_r[0], sum(many for _, _, many in MODES)
    return lost * step / grains, scattered * step / grains, towards / scattered


def shares(p):
    """The lobes' shares: never negative, together 1, whatever numbers the fit tries."""
    w = np.exp([p[0], p[1], 0.0])
    return w / w.sum()


def lobes(p, cosines):
    """Three Henyey-Greenstein lobes. p: logarithms of two shares against the third, three g."""
    hg = lambda g: (1 - g * g) / (4 * np.pi * (1 + g * g - 2 * g * cosines) ** 1.5)
    return sum(w * hg(g) for w, g in zip(shares(p), p[2:]))


def fit(cosines, wanted, start=(1.5, 0.0, 0.65, 0.95, -0.1)):
    """Least squares of the logarithm (an eye sees ratios), by Gauss and Newton with damping."""
    p, damping = np.array(start), 1e-2
    angle = np.arccos(cosines)
    weight = np.sqrt(np.gradient(angle) * np.sin(angle) + 2e-4)      # directions by their number, and the peak a little
    miss = lambda p: weight * (np.log(np.maximum(lobes(p, cosines), 1e-9)) - np.log(wanted))
    error = miss(p)
    for _ in range(300):
        slopes = np.stack([(miss(p + np.eye(5)[i] * 1e-5) - error) / 1e-5 for i in range(5)], 1)
        step = np.linalg.solve(slopes.T @ slopes + damping * np.eye(5), -slopes.T @ error)
        new = np.clip(p + step, [-9, -9, 0.0, 0.5, -0.9], [9, 9, 0.95, 0.995, 0.5])
        after = miss(new)
        if (after**2).sum() < (error**2).sum():
            p, error, damping = new, after, damping * 0.5
        else:
            damping *= 3
    return p


def main():
    cosines = np.cos(np.linspace(0, np.pi, 1441))
    ring = -np.gradient(cosines)
    ring[[0, -1]] *= 0.5
    found = {name: mixture(wave, cosines) for name, wave in WAVES.items()}
    base = found["green"][0]
    for name, (lost, scattered, phase) in found.items():
        mean = (phase * cosines * ring).sum() * 2 * np.pi
        print(f"{name:5}  lost {lost / base:.3f} (green = 1), scattered of it {scattered / lost:.3f}, sum of phase {2 * np.pi * (phase * ring).sum():.4f}, mean cosine {mean:.3f}")
    r, b = found["red"][0], found["blue"][0]
    print(f"grows towards blue with the power {np.log(b / r) / np.log(WAVES['red'] / WAVES['blue']):.2f} of 1 / wavelength")
    p = fit(cosines, found["green"][2])
    print("lobes for green: " + ", ".join(f"{shares(p)[i]:.3f} of g {p[2 + i]:.3f}" for i in range(3)))
    for name in found:
        q = fit(cosines, found[name][2], p)
        ratio = lobes(p, cosines) / found[name][2]
        print(f"  {name:5}  own lobes {np.round(np.append(shares(q), q[2:]), 3)}, green's lobes differ by {np.exp(np.sqrt((np.log(ratio) ** 2 * ring).sum() / ring.sum())) - 1:.0%}")
    if "--table" in sys.argv:
        for degrees in (0, 1, 2, 5, 10, 20, 30, 45, 60, 90, 120, 150, 180):
            i = degrees * 8
            print(f"{degrees:4} degrees: " + ", ".join(f"{found[n][2][i]:8.4f}" for n in found) + f"   lobes {lobes(p, cosines)[i]:8.4f}   HG(0.8) {lobes((60, 0, 0.8, 0, 0), cosines)[i]:8.4f}")


if __name__ == "__main__":
    main()
