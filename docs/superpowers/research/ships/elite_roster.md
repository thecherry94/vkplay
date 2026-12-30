# Elite Dangerous: the ship roster in numbers (state: 30 December 2026)

Source keys used below:
**EDSY** = [data file of the ship planner EDSY](https://edsy.org/eddb.js), last modified 2026-12-10, one day after the Copperhead's update; all numbers in tables 1 and 2 come from it unless said otherwise.
**Coriolis** = [EDCD/coriolis-data, folder ships](https://github.com/EDCD/coriolis-data/tree/master/ships), last commit 2026-04-24; used as a cross-check.
**FD pages** = Frontier's own ship pages, e.g. [Sidewinder](https://www.elitedangerous.com/equipment/starships/sidewinder). Not opened (see Gaps); lengths were read from search results that showed those pages' text.

## What are the numbers of each ship?

### Takeaway
Fifty flyable ships. EDSY is the best single source: it is the only one with the October 2026 rebalance and with the Anaconda Mk II, Lynx Highliner and Copperhead.

### Cited Findings

**How to read it**
- Price is with the cheapest stock modules, not a combat fit. Armour and shield are *base* values: the plain hull multiplies armour by 1.8 (bulkhead bonus 0.8), military-grade by 3.5 (bonus 2.5) — [Coriolis](https://github.com/EDCD/coriolis-data/tree/master/ships). The shield generator modifies the shield value; speed and pitch hold when the outfitted mass equals the thrusters' optimal mass — [EDSY](https://edsy.org/eddb.js)
- Pad S/M/L is the size class in the data. Hard = hull hardness, compared with a weapon's piercing. Mass-lock: a heavier number near you slows or stops your escape jump.
- Rotation in degrees per second. "Fighter" = may carry the bay for a small second craft (now "Vessel Hangar"); ids listed in [EDSY](https://edsy.org/eddb.js).

**Table 1: body** (all EDSY; dimensions: FD pages as shown in search results, `?` = not found)

| Ship | Pad | Price | L x W x H (m) | Hull t | Armour | Shield | Hard | Speed/boost | Pitch/roll/yaw | Mass-lock | Seats | Fighter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Sidewinder | S | 32k | 14.9 x 21.4 x 5.4 | 25 | 60 | 55 | 20 | 220/320 | 43/110/17 | 6 | 1 | - |
| Eagle | S | 45k | 31.2 x 29.7 x 7.1 | 50 | 40 | 80 | 28 | 240/350 | 50/120/18 | 6 | 1 | - |
| Hauler | S | 53k | 28.6 x 26.2 x 10.4 | 14 | 100 | 50 | 20 | 200/300 | 36/100/14 | 6 | 1 | - |
| Adder | S | 88k | ? | 35 | 90 | 60 | 35 | 220/320 | 38/100/14 | 7 | 2 | - |
| Imperial Eagle | S | 111k | ? | 50 | 60 | 80 | 28 | 300/400 | 40/100/15 | 6 | 1 | - |
| Viper Mk III | S | 143k | 29.8 x 24 x 5.4 | 50 | 70 | 105 | 35 | 320/400 | 35/90/15 | 7 | 1 | - |
| Cobra Mk III | S | 350k | 27.1 x 44 x ? | 180 | 120 | 80 | 35 | 280/400 | 40/100/10 | 8 | 2 | - |
| Viper Mk IV | S | 438k | ? | 190 | 150 | 160 | 35 | 280/360 | 33/90/13 | 7 | 1 | - |
| Diamondback Scout | S | 564k | ? | 170 | 120 | 120 | 40 | 280/380 | 42/100/15 | 8 | 1 | - |
| Cobra Mk IV | S | 765k | ? | 210 | 120 | 120 | 35 | 200/300 | 30/90/10 | 8 | 2 | - |
| Dolphin | S | 1.3M | ? | 140 | 110 | 110 | 35 | 250/350 | 30/100/20 | 9 | 1 | - |
| Diamondback Explorer | S | 1.9M | ? | 260 | 150 | 150 | 42 | 260/340 | 35/90/13 | 10 | 1 | - |
| Cobra Mk V | S | 2.0M | 41.2 x 55.1 x ? | 150 | 180 | 160 | 40 | 290/410 | 45/120/33 | 8 | 3 | - |
| Imperial Courier | S | 2.5M | ? | 35 | 80 | 200 | 30 | 280/380 | 38/90/16 | 7 | 1 | - |
| Vulture | S | 4.9M | 43.1 x 34.7 x 12.3 | 230 | 160 | 240 | 55 | 210/340 | 42/110/17 | 10 | 2 | - |
| Kestrel Mk II | S | 14.3M | ? | 190 | 70 | 225 | 55 | 270/360 | 50/120/24 | 11 | 1 | - |
| Type-6 Transporter | M | 1.0M | 48.4 x 27.2 x 15 | 155 | 180 | 125 | 35 | 220/350 | 30/100/17 | 8 | 1 | - |
| Keelback | M | 3.1M | ? | 180 | 270 | 135 | 45 | 200/300 | 27/100/15 | 8 | 2 | yes |
| Asp Scout | M | 4.0M | ? | 140 | 180 | 120 | 52 | 270/360 | 40/110/18 | 8 | 2 | - |
| Asp Explorer | M | 6.7M | 56.4 x 51.3 x 19.7 | 280 | 210 | 140 | 52 | 250/340 | 38/100/10 | 11 | 2 | - |
| Federal Dropship | M | 14.3M | ? | 500 | 300 | 200 | 60 | 200/300 | 30/80/14 | 14 | 2 | - |
| Mandalay | M | 17.6M | 49.6 x 74.4 x 14.9 | 190 | 230 | 220 | 55 | 280/350 | 35/96/28 | 11 | 2 | - |
| Alliance Chieftain | M | 19.4M | 68.1 x 58.5 x 20 | 400 | 280 | 200 | 65 | 230/330 | 38/90/16 | 13 | 2 | - |
| Federal Assault Ship | M | 19.8M | 73.8 x 49.5 x 22.8 | 480 | 300 | 200 | 60 | 210/350 | 38/90/19 | 14 | 2 | - |
| Alliance Crusader | M | 22.9M | ? | 500 | 300 | 200 | 65 | 180/300 | 32/80/16 | 13 | 4 | yes |
| Alliance Challenger | M | 30.5M | ? | 450 | 300 | 220 | 65 | 200/310 | 35/90/16 | 13 | 2 | - |
| Federal Gunship | M | 35.8M | 75.5 x 53.3 x 22.5 | 580 | 350 | 250 | 60 | 170/280 | 25/80/18 | 14 | 2 | yes |
| Krait Phantom | M | 37.5M | ? | 270 | 180 | 200 | 55 | 250/350 | 31/90/10 | 14 | 2 | - |
| Type-8 Transporter | M | 38.5M | ? | 400 | 440 | 228 | 58 | 200/340 | 28/60/18 | 18 | 1 | - |
| Krait Mk II | M | 45.8M | 73.3 x 72 x 13.5 | 320 | 220 | 220 | 55 | 240/330 | 31/90/10 | 16 | 3 | yes |
| Fer-de-Lance | M | 51.6M | 73.6 x 51.6 x 15.4 | 250 | 225 | 300 | 70 | 260/350 | 38/90/12 | 12 | 2 | - |
| Mamba | M | 55.9M | 72.2 x 50.1 x 11.4 | 250 | 230 | 270 | 70 | 310/380 | 30/75/10 | 12 | 2 | - |
| Python | M | 57.0M | 87.8 x 58.1 x 18 | 350 | 260 | 260 | 65 | 230/300 | 29/90/10 | 17 | 2 | - |
| Python Mk II | M | 67.5M | 67.5 x 88.3 x 17.5 | 450 | 280 | 335 | 70 | 256/345 | 37/91/12.5 | 17 | 2 | - |
| Type-11 Prospector | M | 67.9M | 78.6 x 78.3 x 28.7 | 320 | 350 | 275 | 58 | 270/365 | 25/37.5/22 | 15 | 3 | yes |
| Lynx Highliner | M | 69.3M | ? | 260 | 350 | 200 | 55 | 285/350 | 26/60/19 | 16 | 2 | - |
| Copperhead | M | 73.2M | ? | 280 | 215 | 220 | 55 | 270/400 | 31/90/21 | ? | 3 | - |
| Corsair | M | 79.3M | 86.8 x 69.4 x 16 | 265 | 270 | 235 | 65 | 280/355 | 26/80/10 | 17 | 2 | - |
| Type-7 Transporter | L | 17.5M | ? | 300 | 340 | 156 | 54 | 180/300 | 22/60/22 | 10 | 1 | - |
| Imperial Clipper | L | 22.3M | 106.7 x 103.7 x 24.8 | 350 | 270 | 200 | 60 | 300/380 | 40/80/18 | 12 | 2 | - |
| Orca | L | 48.5M | ? | 290 | 220 | 220 | 55 | 300/380 | 25/55/18 | 15 | 2 | - |
| Type-9 Heavy | L | 76.6M | 117.4 x 115.3 x 33.2 | 850 | 480 | 240 | 65 | 130/200 | 20/20/8 | 16 | 4 | yes |
| Beluga Liner | L | 84.5M | ? | 950 | 280 | 280 | 60 | 200/280 | 25/60/17 | 18 | 4 | yes |
| Type-10 Defender | L | 124.8M | 118.4 x 135.1 x 39.3 | 1200 | 580 | 320 | 75 | 180/220 | 22/40/8 | 26 | 4 | yes |
| Anaconda | L | 147.0M | 152.4 x 61.8 x 31 | 400 | 525 | 350 | 65 | 180/240 | 25/60/10 | 23 | 4 | yes |
| Federal Corvette | L | 188.0M | 167.8 x 87.2 x 28.3 | 900 | 370 | 555 | 70 | 200/260 | 28/75/8 | 24 | 4 | yes |
| Caspian Explorer | L | 194.9M | ? | 825 | 345 | 500 | 60 | 210/290 | 30/75/14 | 21 | 4 | yes |
| Imperial Cutter | L | 209.0M | 192.6 x 111.1 x 33.4 | 1100 | 400 | 600 | 70 | 200/320 | 18/45/8 | 26 | 4 | yes |
| Panther Clipper Mk II | L | 301.3M | 146.9 x 117.1 x 33.8 | 1200 | 620 | 350 | 70 | 180/250 | 18/20/10 | 25 | 4 | yes |
| Anaconda Mk II | L | 385.0M | ? | 940 | 745 | 450 | 65 | 190/250 | 27/65/14 | 24 | 4 | yes |
**Table 2: slots** (EDSY). S/M/L/H = small, medium, large, huge. Core: power plant / thrusters / power distributor. "Speed at 0 ENG pips" = share of top speed left without engine power; high = a ship that stays fast while it feeds guns and shields. The three "Fire" columns are **our own yardstick** (see next section): every hardpoint filled with a fixed pulse laser, raw damage per second, then against hull hardness 35 (small ships) and 70 (heavy ones).

| Ship | Hardpoints | Utility | Core PP/Thr/PD | Optional slots | Military | Speed at 0 ENG pips | Boost cost (MJ) | Fire raw | Fire vs 35 | Fire vs 70 |
|---|---|---|---|---|---|---|---|---|---|---|
| Sidewinder | 2S | 2 | 2/2/1 | 2,2,1,1,1,1 | - | 45% | 7 | 16 | 9 | 5 |
| Eagle | 3S | 1 | 2/3/2 | 3,2,1,1,1,1 | 2 | 75% | 8 | 24 | 14 | 7 |
| Hauler | 1S | 2 | 2/2/1 | 3,3,2,1,1,1 | - | 35% | 7 | 8 | 5 | 2 |
| Adder | 1M 2S | 2 | 3/3/2 | 3,3,2,2,1,1,1 | - | 45% | 8 | 28 | 21 | 11 |
| Imperial Eagle | 1M 2S | 1 | 3/3/2 | 3,2,1,1,1,1 | 2 | 70% | 8 | 28 | 21 | 11 |
| Viper Mk III | 2M 2S | 2 | 3/3/3 | 3,3,2,1,1,1 | 3 | 62% | 10 | 40 | 33 | 17 |
| Cobra Mk III | 2M 2S | 2 | 4/4/3 | 4,4,4,2,2,2,1,1 | - | 50% | 10 | 40 | 33 | 17 |
| Viper Mk IV | 2M 2S | 2 | 4/4/3 | 4,4,3,2,2,1,1,1 | 3 | 64% | 10 | 40 | 33 | 17 |
| Diamondback Scout | 2M 2S | 4 | 4/4/3 | 3,3,3,2,1,1 | - | 61% | 10 | 40 | 33 | 17 |
| Cobra Mk IV | 2M 3S | 2 | 4/4/3 | 4,4,4,4,3,3,2,2,1,1 | - | 50% | 10 | 48 | 38 | 19 |
| Dolphin | 2S | 3 | 4/5/3 | 5,4,4,3,2,2,2,1,1 | - | 48% | 10 | 16 | 9 | 5 |
| Diamondback Explorer | 1L 2M | 4 | 4/4/4 | 4,4,3,3,2,2,1,1 | - | 62% | 13 | 42 | 42 | 26 |
| Cobra Mk V | 3M 2S | 4 | 4/4/4 | 5,4,4,4,3,3,3,2,1 | - | 79% | 10 | 52 | 45 | 23 |
| Imperial Courier | 3M | 4 | 4/3/3 | 3,3,2,2,2,1,1,1 | - | 79% | 10 | 36 | 36 | 18 |
| Vulture | 2L | 4 | 4/5/5 | 5,4,2,1,1,1,1 | 5 | 90% | 16 | 36 | 36 | 27 |
| Kestrel Mk II | 3L 2S | 4 | 5/5/5 | 5,4,3,2,2,2,1 | 4 | 89% | 14 | 70 | 63 | 45 |
| Type-6 Transporter | 2S | 3 | 3/4/3 | 6,5,5,4,4,3,2,2,1 | - | 41% | 10 | 16 | 9 | 5 |
| Keelback | 2M 2S | 3 | 4/4/3 | 5,5,4,3,2,2,1 | - | 45% | 10 | 40 | 33 | 17 |
| Asp Scout | 2M 2S | 3 | 4/4/4 | 5,4,3,3,2,2,1 | - | 82% | 13 | 40 | 33 | 17 |
| Asp Explorer | 2M 4S | 4 | 5/5/4 | 6,5,3,3,3,2,2,1 | - | 48% | 13 | 56 | 42 | 21 |
| Federal Dropship | 1L 4M | 4 | 6/6/6 | 6,6,5,5,4,3,3,2,1 | 4,4 | 56% | 19 | 66 | 66 | 38 |
| Mandalay | 4M 2S | 4 | 5/5/5 | 6,5,4,4,3,3,2,1,1,1 | - | 72% | 14 | 64 | 57 | 29 |
| Alliance Chieftain | 2L 1M 3S | 4 | 6/6/6 | 6,5,4,2,2,1 | 4,4,4 | 65% | 19 | 72 | 62 | 40 |
| Federal Assault Ship | 2L 2M | 4 | 6/6/6 | 5,5,4,3,2,2,1 | 4,4 | 71% | 19 | 60 | 60 | 39 |
| Alliance Crusader | 1L 2M 3S | 4 | 6/6/6 | 6,5,3,3,2,2,1 | 4,4,4 | 61% | 19 | 66 | 56 | 32 |
| Alliance Challenger | 1L 3M 3S | 4 | 6/6/6 | 6,6,3,3,2,2,1 | 4,4,4 | 65% | 19 | 78 | 68 | 38 |
| Federal Gunship | 1L 4M 2S | 4 | 6/6/7 | 6,6,5,2,2,1 | 4,4,4 | 59% | 23 | 82 | 75 | 42 |
| Krait Phantom | 2L 2M | 4 | 7/6/7 | 6,5,5,5,3,3,3,2,1 | - | 64% | 13 | 60 | 60 | 39 |
| Type-8 Transporter | 1M 5S | 4 | 5/5/4 | 7,6,6,6,5,5,4,2,1 | - | 45% | 10 | 51 | 35 | 17 |
| Krait Mk II | 3L 2M | 4 | 7/6/7 | 6,6,5,5,4,3,3,2,1 | - | 62% | 13 | 79 | 79 | 52 |
| Fer-de-Lance | 1H 4M | 6 | 6/5/6 | 5,4,4,2,1,1 | - | 85% | 19 | 75 | 75 | 49 |
| Mamba | 1H 2L 2S | 6 | 6/5/6 | 5,4,3,2,2,1 | - | 77% | 16 | 79 | 72 | 56 |
| Python | 3L 2M | 4 | 7/6/7 | 6,6,6,5,5,4,3,3,2,1 | - | 61% | 23 | 79 | 79 | 52 |
| Python Mk II | 4L 2M | 6 | 6/6/6 | 6,4,3,2,1,1 | - | 86% | 20 | 97 | 97 | 66 |
| Type-11 Prospector | 1L 3M 4S | 4 | 6/5/7 | 6,6,6,5,5,5,5,4,3,2,1,1 | - | 70% | 25 | 86 | 72 | 41 |
| Lynx Highliner | 1L 4M | 4 | 5/6/5 | 6,6,6,5,5,4,4,3,2,1 | - | 74% | 14 | 66 | 66 | 38 |
| Copperhead | 2L 4M | 4 | 6/6/7 | 6,6,5,5,5,5,4,4,2,1 | - | 78% | 16 | 85 | 85 | 51 |
| Corsair | 3L 3M | 4 | 7/7/7 | 6,6,6,5,5,5,4,3,2,1 | - | 65% | 19 | 91 | 91 | 58 |
| Type-7 Transporter | 4S | 4 | 5/5/4 | 7,6,6,6,6,5,5,5,3,3,2,1 | - | 33% | 10 | 32 | 18 | 9 |
| Imperial Clipper | 2L 2M | 4 | 6/6/6 | 7,7,6,4,4,3,3,2,2,1 | - | 60% | 19 | 60 | 60 | 39 |
| Orca | 1L 2M | 4 | 5/6/5 | 6,5,5,5,4,3,2,2,1 | - | 67% | 16 | 42 | 42 | 26 |
| Type-9 Heavy | 3M 2S | 4 | 6/7/6 | 8,8,7,6,5,4,4,3,3,2,1 | - | 31% | 19 | 52 | 45 | 23 |
| Beluga Liner | 5M | 6 | 6/7/6 | 6,6,6,6,5,5,4,3,3,3,3,1 | - | 55% | 19 | 60 | 60 | 30 |
| Type-10 Defender | 4L 3M 2S | 8 | 8/7/7 | 8,7,6,5,4,4,3,3,2,1 | 5,5 | 83% | 19 | 124 | 118 | 76 |
| Anaconda | 1H 3L 2M 2S | 8 | 8/7/8 | 7,6,6,6,5,5,5,4,4,4,2,1 | 5 | 44% | 27 | 121 | 114 | 82 |
| Federal Corvette | 2H 1L 2M 2S | 8 | 8/7/8 | 7,7,7,6,6,5,5,4,4,3,1 | 5,5 | 50% | 27 | 112 | 105 | 80 |
| Caspian Explorer | 1L 6M | 6 | 8/7/7 | 7,6,6,5,5,5,5,4,4,3,2,1,1,1 | - | 76% | 25 | 91 | 91 | 50 |
| Imperial Cutter | 1H 2L 4M | 8 | 8/8/7 | 8,8,6,6,6,5,5,4,3,1 | 5,5 | 80% | 23 | 111 | 111 | 76 |
| Panther Clipper Mk II | 2L 4M 4S | 6 | 8/8/7 | 8,8,7,7,6,6,6,5,5,4,2,1 | - | 33% | 19 | 116 | 103 | 60 |
| Anaconda Mk II | 1H 4L 2S | 8 | 8/7/8 | 8,7,7,6,5,5,5,4,4,3,2,1 | 5,5 | 47% | 27 | 115 | 108 | 83 |
**What one hardpoint size is worth** (fixed mounts, size S / M / L / H) — [EDSY](https://edsy.org/eddb.js)

| Weapon | Damage per second | Piercing | Capacitor draw per shot (beam: per s) |
|---|---|---|---|
| Pulse laser | 7.9 / 12.1 / 18.1 / 26.9 | 20 / 35 / 52 / 65 | 0.30 / 0.50 / 0.86 / 1.48 |
| Beam laser | 9.8 / 16.0 / 25.8 / 41.4 | 18 / 35 / 50 / 60 | 1.94 / 3.16 / 5.10 / 8.19 |
| Multi-cannon | 8.6 / 15.6 / 23.1 / 28.0 | 22 / 37 / 54 / 68 | 0.06 / 0.11 / 0.18 / 0.24 |
| Cannon | 11.3 / 17.0 / 23.4 / 31.6 | 35 / 50 / 70 / 90 | 0.46 / 0.70 / 1.07 / 1.61 |
| Plasma accelerator | - / 17.9 / 24.2 / 31.3 (54 / 83 / 125 per shot) | 100 | 8.7 / 13.6 / 21.0 |

- Weapon mass doubles per size: 2 / 4 / 8 / 16 t. Best power plant by size 2 to 8: 9.6, 12, 15.6, 20.4, 25.2, 30, 36 MW — [EDSY](https://edsy.org/eddb.js)
- Best distributor by size 1 to 6: weapon recharge 1.8, 2.2, 2.8, 3.5, 4.3, 5.2 MW; store 14, 18, 24, 32, 41, 50 MJ — [EDSY](https://edsy.org/eddb.js)

**Military rank needed besides money**: Imperial Clipper (Empire 7), Imperial Cutter (Empire 12), Imperial Courier (Empire 3), Federal Dropship (Federation 3), Assault Ship (5), Gunship (7), Corvette (12) — [EDSY](https://edsy.org/eddb.js)

**Dates that could be confirmed**
- Panther Clipper Mk II: 22 July 2025 — [press release](https://www.mynewsdesk.com/uk/bastion-uk/pressreleases/an-icon-reborn-the-panther-clipper-mk-ii-launches-today-in-arx-early-access-3397302)
- Kestrel Mk II: 24 February 2026 — [MMOHuts](https://mmohuts.com/news/elite-dangerous-lays-out-its-2026-roadmap-with-a-new-kestrel-mk-ii-ship-coming-feb-24)
- Anaconda Mk II: 20 October 2026, together with the rebalance of old ships — [Simulation Daily](https://simulationdaily.com/news/elite-dangerous-update-anaconda-mk-ii/)
- Copperhead: announced for 9 December 2026 with the "Law & Disorder" update — [Simulation Daily](https://simulationdaily.com/news/elite-dangerous-law-disorder-copperhead/) (read as a search result only)
- New ships are sold for real money first and for game credits some months later — [Frontier](https://www.elitedangerous.com/it-IT/notizie/arx-ship-early-access-update) (search result only)

**Conflicts and later changes**
- 20 October 2026, what the developers lifted because it had fallen behind: shields of Sidewinder, Eagle and Viper Mk IV; Viper Mk IV also faster; Type-6, Type-7, Clipper and Dropship each one more large internal slot; Type-7, Clipper, Dropship and Asp Scout lighter — [Simulation Daily](https://simulationdaily.com/news/elite-dangerous-update-anaconda-mk-ii/)
- In numbers, old (Coriolis, April) to new (EDSY, December): Sidewinder shield 40 to 55; Eagle 60 to 80; Viper Mk IV speed 270/340 to 280/360, shield 150 to 160; Type-6 shield 90 to 125; Clipper shield 180 to 200, hull 400 to 350 t; Dropship hull 580 to 500 t, speed 180 to 200; Type-7 hull 350 to 300 t; Asp Scout speed 220/300 to 270/360. Any older table, wikis included, shows the old values.
- Unexplained differences between the two files (correction or patch, not known): pitch of Krait Mk II and Phantom 26 (Coriolis) or 31 (EDSY); Mamba 27 or 30; Type-10 20 or 22, its roll 20 or 40; Mandalay hull 230 or 190 t; Caspian 950 or 825 t; Challenger pitch 32 or 35.
- Speeds, pitch, roll and yaw of the newest ships differ by up to 3 % between the files (Kestrel pitch 51.4 against 50). Harmless.
- Krait Mk II height is 13.5 m on one FD page and 14.6 m on another; Anaconda 31.0 m (FD) or 32.0 m ([Steam post, 2016](https://steamcommunity.com/app/359320/discussions/0/451850849187032741)).
- Copperhead: EDSY's entry is unfinished (no mass-lock, no accelerations). A shop's guide gives the same guns (2 large, 4 medium, 4 utility) but calls them rough — [GladiatorBoost](https://gladiatorboost.com/news/elite-dangerous-copperhead-guide-price-smuggling-piracy-build/) (search result only)

### Inferences
- The pad decides width and length loosely, not strictly: small ships run 15 to 43 m long, medium 48 to 88 m, large 107 to 193 m. The Anaconda is long and thin (152 x 62 m).
- Hull mass is no measure of size: Anaconda 400 t at 152 m, Corvette 900 t at 168 m, Gunship 580 t at 76 m.

### Gaps
- No length found for: Adder, Imperial Eagle, Viper Mk IV, both Diamondbacks, Cobra Mk IV, Dolphin, Courier, Keelback, Asp Scout, Dropship, Challenger, Crusader, Phantom, Type-7, Type-8, Orca, Beluga, Caspian, Lynx, Kestrel, Anaconda Mk II, Copperhead. (Some FD pages showed up in searches for these, but their figures were not asked for.)
- The [fandom wiki](https://elite-dangerous.fandom.com/wiki/Ships) answered automated reading with HTTP 402, elitedangerous.com, the Frontier forums, EDSM and MassivelyOP with 403, Inara with 503. None was worked around; the FD figures come from what a search engine shows.
- Release dates of Python Mk II, Type-8, Mandalay, Cobra Mk V (from memory all 2024), Corsair, Type-11, Caspian (from memory 2025) and Lynx Highliner (2026) were not confirmed.

## What patterns are in the numbers?

### Takeaway
From the smallest ship to the largest, price grows about 6000 times (Sidewinder to Corvette), while firepower grows 7, shield 10 and hull 6 times; top speed barely falls and turning falls by about a third. Money buys staying power and options, not a proportionally stronger ship, and small ships stay useful because they turn and get away.

### Cited Findings
Medians per size class, all 50 ships, computed from [EDSY](https://edsy.org/eddb.js) (lowest to highest in brackets):

| | Small (16 ships) | Medium (22) | Large (12) |
|---|---|---|---|
| Price | 0.5M (0.03 to 14) | 37M (1 to 79) | 136M (17 to 385) |
| Hull mass t | 145 | 300 | 875 |
| Hardpoints, number | 3 | 5.5 | 7 |
| Fire, raw | 38 (8 to 70) | 69 (16 to 97) | 101 (32 to 125) |
| Fire against hardness 70 | 17 (2 to 45) | 39 (5 to 66) | 55 (9 to 83) |
| Base shield | 115 (50 to 240) | 220 (120 to 335) | 335 (156 to 600) |
| Base armour | 105 (40 to 180) | 270 (180 to 440) | 385 (220 to 745) |
| Hardness | 35 | 59 | 65 |
| Speed / boost | 265 / 355 | 245 / 348 | 195 / 270 |
| Boost, lowest to highest | 300 to 410 | 280 to 400 | 200 to 380 |
| Pitch deg/s | 39 (30 to 50) | 31 (25 to 40) | 25 (18 to 40) |
| Seconds for half a loop | 4.6 | 5.8 | 7.2 |
| Roll deg/s | 100 | 90 | 60 |
| Yaw deg/s | 15 | 16 | 12 |
| Mass-lock | 7.5 | 14 | 22 |
| Distributor size | 3 | 6 | 7 |

Correlation over all ships with the logarithm of price: shield 0.93, hardness 0.93, armour, mass and cargo room 0.87, fire 0.85, roll -0.65, pitch -0.62, boost -0.41, top speed -0.28, yaw -0.18.

A combat ladder (each step is a purchase a player would notice), relative to the Sidewinder:

| | Sidewinder | Viper Mk III | Vulture | Chieftain | Fer-de-Lance | Corvette |
|---|---|---|---|---|---|---|
| Price | 1 | 4.5 | 154 | 606 | 1611 | 5874 |
| Fire raw | 1 | 2.5 | 2.3 | 4.5 | 4.8 | 7.1 |
| Fire vs 70 | 1 | 3.7 | 6.0 | 8.9 | 10.9 | 17.8 |
| Shield | 1 | 1.9 | 4.4 | 3.6 | 5.5 | 10.1 |
| Armour | 1 | 1.2 | 2.7 | 4.7 | 3.8 | 6.2 |
| Boost speed | 1 | 1.25 | 1.06 | 1.03 | 1.09 | 0.81 |
| Pitch | 1 | 0.81 | 0.98 | 0.88 | 0.88 | 0.65 |

**Ships that break the pattern, and what they pay** (numbers from [EDSY](https://edsy.org/eddb.js))

| Ship | What it has against its class | What it pays |
|---|---|---|
| Vulture (small) | Two large guns and the highest shield of all small ships (240), pitch 42, keeps 90 % of its speed without engine power | Only two guns; size 4 power plant beside size 5 thrusters and distributor; slow for a small ship (210 without boost) |
| Kestrel Mk II (small, 2026) | Three large guns, the best pitch of all ships (50, shared with the Eagle), roll 120, thrust 55 forward and 40 sideways | Armour 70, less than half the Vulture's 160; one seat |
| Imperial Courier (small) | Shield 200 on a 35 t hull, three medium guns, boost 380 | Armour 80; rank |
| Diamondback Explorer (small) | One large gun and long jumps | Boost 340, among the slower small ships |
| Fer-de-Lance (medium) | One huge gun, shield 300, hardness 70, pitch 38, six utility mounts | Optional slots only 5,4,4,2,1,1: hardly any cargo or passengers; mass-lock 12 |
| Mamba (medium) | Same huge gun plus two large, speed 310/380 | Pitch 30, yaw 10: a jouster, no turning fighter |
| Python Mk II (medium) | Four large guns, shield 335, pitch 37 | Internal slots cut from ten to six (6,4,3,2,1,1) |
| Python (medium) | Three large guns and the hold of a large ship on a medium pad | Slowest boost of the all-rounders (300), pitch 29 |
| Federal Gunship (medium) | Seven guns, armour 350, fighter bay | Speed 170/280 and pitch 25, the lowest of the medium ships (pitch shared with the Type-11) |
| Mandalay (medium) | Pitch 35, yaw 28 (highest of the medium ships) and cheap (18M) | No large gun |
| Imperial Clipper (large) | Speed 300/380, pitch 40: a large ship that flies like a small one | Shield 200 and armour 270 as a medium ship; only four guns; needs a large pad; rank |
| Imperial Cutter (large) | Largest shield (600), boost 320, 80 % speed without engine power | Pitch 18, roll 45, slowest turn of the combat ships; rank |
| Federal Corvette (large) | Two huge guns, and pitch 28 as the best of the four big ones | Speed 200/260, small jump drive for its mass; rank |
| Type-10 (large) | Nine guns, eight utility mounts, armour 580 | Speed 180/220, roll 40 |
| Panther Clipper Mk II (large) | Ten hardpoints and by far the most room | Pitch 18, roll 20, keeps 33 % speed without engine power |

### Inferences
- **Size of gun matters twice.** Raw damage from small to huge grows only 3.4 times (pulse laser), and four sizes cost 16 times the mass. But piercing grows too. With the usual rule damage x min(1, piercing / hardness) (well known among players; not looked up here, so treat the last fire columns as an estimate), a small pulse laser does 29 % of its damage to a Corvette, a huge one 93 %: 11 times as much. That is what makes "a small ship with two large guns" a real threat to big ones and a swarm of small guns not.
- **Hardness is the quiet class system**: 20 to 42 for small ships (Vulture and Kestrel 55), 35 to 70 for medium, 54 to 75 for large. It protects big ships from small guns without making them invulnerable, since shields ignore it (known among players, not looked up here).
- **Boost is nearly flat, on purpose.** The medians of small and medium differ by 2 %. The choice to flee exists in every class; what falls with size is rotation and how often one can boost (a boost costs 7 MJ in a Sidewinder, 27 in Corvette and Anaconda).
- **Each ship is bad at one thing one feels.** No ship in the table leads in guns, turning and hull at once. The usual price for combat strength is room inside; for speed on a large hull it is guns and armour; for guns on a small one it is hull or power.
- **Price is spaced by factors, not steps**: 32k, 143k, 350k, 2 to 5M, 15 to 20M, 45 to 60M, 150 to 200M. Between those groups lies a factor of about 2.5 to 10, and about 3 for the last two steps. The last step is as much status (rank) as power.
- **Newer ships are stronger for their price.** Kestrel (14M) out-guns the Chieftain (19M) in our measure (45 against 40) and turns faster; Mandalay costs less than half a Krait. The rebalance of October 2026 lifted old ships instead of lowering new ones. A small roster can avoid that by fixing its budget rule first.
- **For 6 to 10 ships** these are the distinct places the table offers: starter (Sidewinder); fast light fighter (Viper/Eagle); light multi-purpose (Cobra); heavy small gunboat (Vulture); agile medium fighter (Chieftain); gun duellist with a huge weapon (Fer-de-Lance); medium all-rounder with a fighter bay (Krait/Python); freighter (Type-6 to Type-9); fast large ship (Clipper); warship (Corvette/Anaconda). Within one class, neighbours differ by 10 to 25 % in handling but by a gun *size* in weapons, and that is what players talk about.

### Gaps
- The yardstick fills all mounts with pulse lasers. Real strength depends on the distributor, on heat, on mounts that converge badly, and on engineering, which multiplies shields and speed; none of that is in the tables.
- Reloading, gun placement and hull shape (how easy one is to hit) are not in the data.

## What is each ship for, and how do players describe flying it?

### Takeaway
Players talk about four things: does the nose come round, does it slide, do the guns meet at one point, and does the power last. Seldom about top speed or price alone.

### Cited Findings
- **Vulture**: the nimblest of its rivals, tough, easy from the first hour, good guns placed well; short of power, exposed cockpit glass; a hunter of small ships — [Steam, March 2017](https://steamcommunity.com/app/359320/discussions/0/133259227521835664), [Steam, May 2017](https://steamcommunity.com/app/359320/discussions/0/1326718197219015944)
- **Fer-de-Lance**: hard to like at first, rewarding later; strikes hard, empties its capacitor and has to leave; heat; the belly gun is hard to aim; a cockpit strut in the way — same threads and [Steam, a June thread, year not shown](https://steamcommunity.com/app/359320/discussions/0/2279330983555210926)
- **Mamba**: opinions split. Fast in a line, better cooling than its reputation, guns awkward for fixed mounts, sluggish to some — [Steam](https://steamcommunity.com/app/359320/discussions/0/2279330983555210926); less manoeuvrable than the Fer-de-Lance — [TheGamer, 2021](https://www.thegamer.com/elite-dangerous-best-combat-ships/)
- **Python**: sturdy, does everything, slow to turn, wide and easy to hit, wants turrets against small ships — [Steam, May 2017](https://steamcommunity.com/app/359320/discussions/0/1326718197219015944)
- **Krait Mk II**: fun, balanced, many roles and master of none, for many the first ship with a fighter bay — [Steam, May 2021](https://steamcommunity.com/app/359320/discussions/0/4811511685069196675)
- **Chieftain** and **Federal Assault Ship**: agile dodgers with a solid hull — [TheGamer, 2021](https://www.thegamer.com/elite-dangerous-best-combat-ships/)
- **Viper Mk III**: small, fast, cheap, thin; a good first fighter — [TheGamer, 2021](https://www.thegamer.com/elite-dangerous-best-combat-ships/)
- **Anaconda**: a slow tank that can do any job. **Federal Corvette**: slow and heavy with overwhelming guns, best against computer opponents — [TheGamer, 2021](https://www.thegamer.com/elite-dangerous-best-combat-ships/); expensive and awkward to dock — [Steam, May 2021](https://steamcommunity.com/app/359320/discussions/0/4811511685069196675)
- **Imperial Cutter**: the ship that slides. It goes on for kilometres in the old direction after a boost and overshoots its target; loved for shields and freight, less for fights — [Steam threads, 2018 to 2019](https://steamcommunity.com/app/359320/discussions/0/1743356517519544477/) (search result only)
- **Python Mk II**: a pure fighter compared with the Fer-de-Lance all the time; some complain that its guns meet badly on small targets — [Steam](https://steamcommunity.com/app/359320/discussions/0/4363501716025801513) (search result only)

Roles in one line, our reading of the numbers: Sidewinder, starter that can do a little of all. Eagle, cheap dogfighter. Hauler, first cargo box. Viper Mk III, police interceptor. Cobra Mk III, fast smuggler and all-rounder; Mk V its strong modern version. Kestrel, glass cannon. Type-6, first real freighter. Asp Explorer, long journeys with many small guns. Mandalay, agile explorer. Gunship, slow gun platform with a fighter. Clipper, fast elegant trader and raider. Corsair, three large guns and a large hold on a medium pad. Type-9, bulk freight, Type-10 the armed version. Panther Clipper, the most freight of all. Type-11, mining. Caspian, exploration on a large hull. Anaconda, everything at once. Cutter, armoured trader. Corvette, warship. Copperhead, smuggling and stealth.

### Inferences
- The slide of the Cutter is in the data: it accelerates forward as well as a Fer-de-Lance (30) but sideways with 6, the Corvette with 10, the Fer-de-Lance with 20, the Kestrel with 40. High speed with weak sideways thrust is a character of its own, so sideways thrust belongs beside top speed on a data sheet. Forward / sideways, m/s², [EDSY](https://edsy.org/eddb.js): Eagle 45/30, Viper Mk III 55/25, Kestrel 55/40, Vulture 40/20, Fer-de-Lance 30/20, Python 30/16, Corvette 20/10, Cutter 30/6, Type-9 20/10.
- The Fer-de-Lance and Vulture threads praise limits as much as strengths: a ship with one clear weakness gives people something to learn.

### Gaps
- Opinions are few, mostly from 2017 to 2021, and older than several changes. No independent reviews of Kestrel Mk II, Anaconda Mk II, Corsair or Copperhead were found; Frontier's own claims about them were left out.
- Nothing usable found on how the Clipper, Gunship, Type-10, Asp, Type-6 or Cobra feel to fly.
