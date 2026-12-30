# Elite Dangerous: weapons by mount size, and small ships against large ones

Read on 2026-12-30.

**How to read the sources**
- **[data]** = numbers from the community planner's open tables, EDCD coriolis-data, last merged 2026-04-24. Damage per second (DPS) etc. are computed here from those fields. Unmodified ("stock") modules unless said.
- **[official]** = Frontier's own update notes, read through Steam's public news feed (`https://api.steampowered.com/ISteamNews/GetNewsForApp/v2/?appid=359320&count=500&feeds=steam_community_announcements`); date and title given.
- **[excerpt]** = seen only in a search engine's excerpt. forums.frontier.co.uk and elitedangerous.com refuse automated reading (403), the Fandom wiki too (402). Weaker evidence.
- **[opinion]** = a player's view. **[calc]** = worked out here, not published by anybody.
- The tables are older than the update of 2026-10-20, which changed several small ships (last section but one).

## 1. Weapon numbers by size (S = 1, M = 2, L = 3, H = 4)

### Takeaway
One size up gives about x1.5 damage per second, x1.5 energy, x1.5 to 1.75 armour piercing, x2 mass and x2.5 to 8 price. Damage per unit of energy stays the same. So size does not make a gun more efficient; it makes it able to hurt hard hulls, and it saves mounts.

### Cited Findings

Fixed versions, all [data], from the files in [coriolis-data/modules/hardpoints](https://github.com/EDCD/coriolis-data/tree/master/modules/hardpoints). "Energy/s" is the draw on the weapon capacitor in MJ/s while firing; "sust." includes reloading; ammo is magazine/reserve.

| Weapon | Size | Dmg/shot | DPS (sust.) | Piercing | Energy/s | Heat/s | Power MW | Ammo | Shot speed m/s | Range / falloff starts m | Price Cr |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Pulse laser | S | 2.05 | 7.9 | 20 | 1.15 | 1.27 | 0.39 | none | instant | 3000 / 500 | 2,200 |
| | M | 3.5 | 12.1 | 35 | 1.72 | 1.93 | 0.60 | | | same | 17,600 |
| | L | 5.98 | 18.1 | 52 | 2.61 | 2.91 | 0.90 | | | same | 70,400 |
| | H | 10.24 | 26.9 | 65 | 3.89 | 4.32 | 1.33 | | | same | 177,600 |
| Burst laser | S | 1.72 | 8.1 | 20 | 1.18 | 1.80 | 0.65 | none | instant | 3000 / 500 | 4,400 |
| | M | 3.53 | 13.0 | 35 | 1.85 | 2.88 | 1.05 | | | same | 23,000 |
| | L | 7.73 | 20.8 | 52 | 2.98 | 4.57 | 1.66 | | | same | 140,400 |
| | H | 20.61 | 32.3 | 65 | 4.66 | 7.09 | 2.58 | | | same | 281,600 |
| Beam laser | S | (steady) | 9.8 | 18 | 1.94 | 3.5 | 0.62 | none | instant | 3000 / 600 | 37,430 |
| | M | | 16.0 | 35 | 3.16 | 5.1 | 1.01 | | | same | 299,520 |
| | L | | 25.8 | 50 | 5.10 | 7.2 | 1.62 | | | same | 1,177,600 |
| | H | | 41.4 | 60 | 8.19 | 9.9 | 2.61 | | | same | 2,396,160 |
| Multi-cannon | S | 1.12 | 8.6 (6.6) | 22 | 0.46 | 0.69 | 0.28 | 100/2100 | 1600 | 4000 / 2000 | 9,500 |
| | M | 2.19 | 15.6 (12.2) | 37 | 0.79 | 1.29 | 0.46 | same | 1600 | same | 38,000 |
| | L | 3.93 | 23.1 (18.7) | 54 | 1.06 | 1.65 | 0.64 | same | 1600 | same | 140,400 |
| | H | 2 x 4.63 | 28.0 (25.0) | 68 | 0.73 | 1.18 | 0.73 | same | 1600 | same | 1,177,600 |
| Cannon | S | 22.5 | 11.2 (9.0) | 35 | 0.23 | 0.70 | 0.34 | 6/120 | 1200 | 3000 / none | 21,100 |
| | M | 36.5 | 16.8 (13.7) | 50 | 0.32 | 0.97 | 0.49 | same | 1051 | 3500 / none | 168,430 |
| | L | 54.9 | 23.1 (19.1) | 70 | 0.45 | 1.34 | 0.67 | same | 959 | 4000 / none | 675,200 |
| | H | 82.1 | 31.2 (26.2) | 90 | 0.61 | 1.83 | 0.92 | same | 900 | 4500 / none | 2,700,800 |
| Fragment cannon | S | 12 x 1.43 | 95 (9.3) | 20 | 1.17 | 2.2 | 0.45 | 3/180 | 667 | 2000 / 1800 | 36,000 |
| | M | 12 x 3.0 | 180 (19.3) | 30 | 1.85 | 3.5 | 0.74 | same | 667 | same | 291,840 |
| | L | 12 x 4.57 | 249 (29.1) | 45 | 2.59 | 5.0 | 1.02 | same | 667 | same | 1,167,360 |
| Plasma accelerator | M | 54.3 | 17.9 (12.8) | 100 | 2.85 | 5.2 | 1.43 | 5/100 | 875 | 3500 / 2000 | 834,200 |
| | L | 83.4 | 24.2 (17.9) | 100 | 3.94 | 6.3 | 1.97 | same | 875 | same | 3,051,200 |
| | H | 125.2 | 31.3 (24.1) | 100 | 5.26 | 7.4 | 2.63 | same | 875 | same | 13,793,600 |
| Rail gun | S | 23.3 | (14.3) | 100 | about 2.7 per shot | 12 per shot | 1.15 | 1/80 | instant | 3000 / 1000 | 51,600 |
| | M | 41.5 | (22.7) | 100 | about 5.1 per shot | 20 per shot | 1.63 | 1/80 | instant | same | 412,800 |
| Missiles, unguided | S/M/L | 50 | 25 (19 to 21) | 60 | 0.12 | 1.8 | 0.4 / 1.2 / 1.62 | 8/16, 12/48, 12/96 | 750 | - | 32,175 / 240,400 / 1,021,500 |
| Missiles, seeking | S/M/L | 40 | 13.3 (8) | 60 | 0.08 | 1.2 | 0.6 / 1.2 / 1.62 | 6/6, 6/18, 6/36 | 625 | - | 72,600 / 512,400 / 1,471,030 |
| Torpedo | S/M/L | 120 | one at a time | ignores hardness | 0 | 45 to 55 per shot | 0.4 / 0.4 / 0.6 | 1/1, 1/2, 4/4 | 250 | - | 11,200 / 44,800 / 157,960 |

(Rail values per shot follow from the table's rate, which leaves out the charging time; do not use its DPS.)

- Sizes that do not exist [data]: no **turret** of any main family at size 4; plasma accelerators are fixed only and start at M; rail guns are fixed only, S and M; fragment cannons, missiles and torpedoes stop at L. — [coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/modules/hardpoints)
- Mass is 2 / 4 / 8 / 16 t for sizes 1 to 4, for every weapon; own hit points 40 / 51 / 64 / 80 (a few exceptions). — [coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/modules/hardpoints)
- Falloff in the planner: full damage up to the falloff distance, then linear down to zero at the maximum range. — [Coriolis Calculations.js](https://github.com/EDCD/coriolis/blob/master/src/app/shipyard/Calculations.js)
- Damage types: lasers thermal, cannons/multi-cannons/fragments kinetic, missiles explosive, plasma 60 % "absolute" (ignores resistances), 20 % kinetic, 20 % thermal; rail 2/3 thermal, 1/3 kinetic. — [coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/modules/hardpoints); the plasma split was set on purpose by update 2.2.03, 2017-01-10 [official]
- Since the same update pulse and burst have essentially the same damage per energy, so the choice between them is damage per second against power and heat. — [official], "Elite Dangerous 2.2.03 Update", 2017-01-10
- Late additions follow another idea: Mk II Plasma Shock Accelerator (L only, Kestrel, 2026-02-24): 13.9 per shot at 7.8 shots/s in bursts of 18, 1200 m/s, piercing 60, no reserve ammunition because it is fed with fuel. — [data] and [official] "Kestrel Mk. II Update". A "Rapid Plasma Accelerator" (L only) that is easier to hit with came 2026-12-09. — [official] "Law & Disorder Update"

### Inferences
- [calc] Steps of a fixed pulse laser: DPS x1.53, 1.50, 1.49; energy x1.50, 1.52, 1.49. Damage per MJ is 6.9 to 7.0 at every size.
- [calc] Families grow differently. Damage per shot grows faster than DPS, because big guns fire more slowly (huge burst laser 12 times the small one's damage per shot, 4 times its DPS). The huge multi-cannon gains only 21 % DPS over the large one: its worth is piercing, at an energy draw *below* the large one.
- Four patterns a designer can copy: (a) **straight scale** (lasers); (b) **bigger, slower, further** (cannon: shots 25 % slower, range +50 %); (c) **same warhead, bigger magazine** (missiles, torpedoes: 24, 60 and 108 rockets); (d) **size only for special guns** (plasma from M up, rails only up to M).
- Gaps in the table shape the ships: rails and torpedoes are the small ship's way round hardness; plasma is the privilege of M and up; a huge mount must be aimed by the pilot.

### Gaps
- Mines, Guardian and anti-alien weapons left out. Turret turning rates per size are not in the tables.

## 2. Armour piercing, hull hardness, subsystems

### Takeaway
Hull damage is multiplied by min(1, piercing / hardness). Nothing applies to shields. Small lasers lose 70 % on the hull of a big ship; a size-4 laser loses nothing or almost nothing.

### Cited Findings
- Rule: hull damage x min(1, piercing / hardness), after resistances; shields ignore it. — [ED math pages](https://math.edomh.nl/pages/ship-damage/), same formula in [Coriolis source](https://github.com/EDCD/coriolis/blob/master/src/app/shipyard/Calculations.js)
- Hardness [data], [ships](https://github.com/EDCD/coriolis-data/tree/master/ships): Sidewinder 20, Eagle 28, Courier 30, Viper / Cobra III / Adder 35, Cobra V 40, Asp Explorer 52, Vulture / Krait II / Mandalay / Kestrel 55, Type-8 58, FAS / Clipper / Caspian 60, Anaconda / Python / Chieftain / Type-9 / Corsair 65, Fer-de-Lance / Mamba / Python II / Corvette / Cutter / Panther 70, Type-10 75.
- It began as fixed penalties by size class; Frontier's Mark Allen said the scale is finer than that, and it became a value per ship and per weapon. A player remembers designer Mike Evans calling it extra balance so that a starter ship is not too strong against larger ones. — [Hardpoint and ship size](https://forums.frontier.co.uk/threads/hardpoint-and-ship-size.147180/page-2), [Weapon damage reduction](https://forums.frontier.co.uk/threads/weapon-damage-reduction-mechanics.167184/) [excerpt; the second statement is hearsay]
- Subsystems: every weapon has a chance to breach the hull, for most 40 % on an intact hull rising to 80 % on a nearly dead one; most missiles 0 %. Neither engineering nor piercing changes the chance. — [community penetration notes](https://docs.google.com/document/d/1ckmUHRprZRlsBJIxK6ESWOPn1_uP68Gq3Sk_uYERP9s/); same 0.4 to 0.8 in [data], cannons 0.6 to 0.8, unguided missiles 1.0
- When a module is hit, about 80 % or more of the shot goes to the module and the rest to the hull. Hardness has already been applied. Normal depth about 75 % of the ship's height; a rail goes through any ship. — [ED math pages](https://math.edomh.nl/pages/ship-damage/) (marked as work in progress)
- What players aim at: power plant (a dead one drops output to about 40 %), drives of somebody who flees, frame shift drive to prevent escape, distributor against fast-charging shields. — [advanced PvP guide](https://forums.frontier.co.uk/goto/post?id=3764472), [forum](https://forums.frontier.co.uk/threads/what-is-the-point-of-targeting-subsystems.552377/page-3) [excerpt, opinion]
- Answer to it: Module Reinforcement Packages (2.2.03, 2017-01-10) [official]; they take 30 % or 60 % of module damage until used up. — [data](https://github.com/EDCD/coriolis-data/blob/master/modules/internal/module_reinforcement_package.json)

### Inferences
[calc] Seconds for ONE fixed pulse laser to bring down the bare stock hull, all hits, no shields or resistances (share of damage that gets through in brackets):

| Target (hardness, stock hull) | S | M | L | H |
|---|---|---|---|---|
| Sidewinder (20, 108) | 14 (100 %) | 9 | 6 | 4 |
| Viper (35, 126) | 28 (57 %) | 10 | 7 | 5 |
| Vulture (55, 288) | 100 (36 %) | 37 (64 %) | 17 (95 %) | 11 |
| Fer-de-Lance (70, 405) | 180 (29 %) | 67 (50 %) | 30 (74 %) | 16 (93 %) |
| Python (65, 468) | 193 (31 %) | 72 (54 %) | 32 (80 %) | 17 |
| Anaconda (65, 945) | 390 (31 %) | 145 (54 %) | 65 (80 %) | 35 |
| Corvette (70, 666) | 296 (29 %) | 110 (50 %) | 49 (74 %) | 27 (93 %) |

- Raw DPS differs 3.4 to 1 between huge and small, but 11 to 1 on a hull of 65 to 70. Against a Sidewinder it stays 3.4 to 1: small guns stay honest among small ships, big guns gain nothing there except shot damage.
- Hardness is nearly flat from 55 to 75 for all medium and large ships. So "medium" fighters are as hard as capital ones, and the rule really separates *small mounts* from everybody else, not medium from large. This is a likely root of the complaint that small ships are obsolete.
- Exceptions make small ships viable: the Vulture and the Kestrel are small hulls with 2 and 3 large mounts; rails, plasma and torpedoes ignore hardness.
- Modules are a second, much smaller health bar that a small gun can reach too, but through the same hardness loss: precision and time, not a full way round.

### Gaps
- No first-hand Frontier text on why the rule was made could be opened.

## 3. Fixed, gimballed, turreted; turret boats

### Takeaway
You pay for aiming help with damage: roughly 100 : 80 : 52. Players respect that trade, but turrets are widely called weak, slow on large mounts and useful mainly on ships that cannot turn. Fun with turrets comes from presence and time on target; the dullness complaint is about ships that fight without the pilot.

### Cited Findings
- DPS relative to fixed [data]: pulse S 100/78/50, L 100/82/52; beam L 100/79/56; multi-cannon L 100/82/50; cannon L 100/71/48. Turrets draw about 55 to 70 % of a fixed laser's energy and cost far more (large beam 1.18 M fixed, 2.40 M gimballed, 19.4 M turret). Piercing is the same in all three. — [coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/modules/hardpoints)
- In 2017 Frontier deliberately favoured fixed mounts: fixed cannon damage +25 % (others +15 %), all fixed lasers -10 % energy. — [official] 2.2.03, 2017-01-10
- Turret tracking was sped up a lot for small, slightly for medium, not for large and above. Turrets track better when the pilot matches the target's movement; Frontier said this emphasises skill. — [official] "Horizons Update 2.1.03", 2016-06-22
- Turret modes: fire at will, target only, forward fire. — [Steam, 2019-06-19](https://steamcommunity.com/app/359320/discussions/0/1645418261863085411)
- Why gimbals: a weaker gun that hits beats a stronger one that misses; good for most situations; chaff confuses them (deselect the target and they fire like fixed ones). Why fixed: most damage, short windows, good convergence. Why turrets: very slow ships with many mounts, or to keep a debuff on. [opinion] — [Steam, July 2019](https://steamcommunity.com/app/359320/discussions/0/1642042464755620606)
- Large turrets turn more slowly than small ones and lose small targets [opinion]. — [Steam, 2019-06-19](https://steamcommunity.com/app/359320/discussions/0/1645418261863085411)
- For turret boats [opinion]: immersion and style, steady time on target, pressure on targets that slip out of the sights. Against: gimbals are better even on a Type-10; letting the ship farm while away "not really playing". — [Steam "Best turret boat ?", 4-6 Oct, year not shown, but after the Panther Clipper's release in July 2025](https://steamcommunity.com/app/359320/discussions/0/596287646583817746/)
- Type-10, a ship made for turrets [opinion]: loved for its view, "flying fortress" feeling and for carrying fighters; called poor in agility, possibly not fun for full-time combat, a waste of credits for fighting. — [Steam, March 2019](https://steamcommunity.com/app/359320/discussions/0/1837937637885004705/)
- A Corvette owner found turrets half-baked and hardly flew the ship [opinion]. — [Steam, 2017-08-09](https://steamcommunity.com/app/359320/discussions/0/1470841715958162099/)
- One player calls fighting pirates with turrets on a large ship boring and too slow; another finds the same ships fun because they wipe everything out. — [forum thread on the big three](https://forums.frontier.co.uk/goto/post?id=6320729) [excerpt; which linked thread it came from is not certain]
- Crewed turrets: a human gunner steers one reticle in third person and all turrets in their arc follow it; the gunner can also use missiles all round. — [official] "2.3 Dev Update", 2017-01-31

### Inferences
- The threads that ask "do big ships dogfight?" hold more fun than dullness when the pilot aims a huge gimballed gun by turning the ship. Dullness appears when hull and shields are long bars and the turrets decide. For a corvette with auto-turrets: give the pilot at least one weapon that only pointing the ship can use, and make turret results depend on how the pilot flies (Frontier's 2016 rule).
- No turrets at size 4 is a cheap way to guarantee that.

### Gaps
- No survey, only threads. "Boring" is a minority statement in what could be read.

## 4. What keeps the pilot of a big ship busy

### Takeaway
Facing, energy and timing, not firing. A large ship cannot feed all its guns, turns slowly, and lives by shield cells whose heat and delay must be planned.

### Cited Findings
- Six pips over systems, engines, weapons; Frontier's beginner guide calls constant re-adjustment crucial. — [official] "Getting Started in Elite Dangerous", 2025-10-02
- Shield resistance from SYS pips 0 / 18 / 33 / 47 / 60 % for 0 to 4 pips; capacitor recharge grows with (pips/4)^1.1. — [Coriolis source](https://github.com/EDCD/coriolis/blob/master/src/app/shipyard/Calculations.js); 60 % at 4 pips also [forum](https://forums.frontier.co.uk/goto/post?id=6625644) [excerpt]
- Best normal distributor, weapon capacitor and recharge at 4 pips [data]: size 1: 14 MJ, 1.8/s; size 5: 41, 4.3; size 6: 50, 5.2; size 7: 61, 6.1; size 8: 72, 7.2. — [power_distributor.json](https://github.com/EDCD/coriolis-data/blob/master/modules/standard/power_distributor.json)
- Shield cell banks, A-rated [data]: 5 s spin-up; size 4: 3 s of healing, 410 heat; size 8: 17 s, 800 heat; 3 to 4 charges. Heat capacity: Anaconda 334, Corvette 333, Sidewinder 140. No effect on collapsed shields. — [shield_cell_bank.json](https://github.com/EDCD/coriolis-data/blob/master/modules/internal/shield_cell_bank.json)
- Rails with Feedback Cascade cut a cell's healing, up to 90 %, needing 2 to 3 hits and up to 5 with small weapons against size 8: a duel of timing. — [official] 2.2.03, 2017-01-10
- Large-ship fighting against aliens: tank instead of dodge, time cells (fire the second before the first has ended), manage pips, fly backwards, use sideways and vertical thrust. — [AX Large Ship Guide](https://docs.google.com/document/d/1qhious8ZpUl12D9GDXWyZInqs-BLzst3yHjemIqsH24/) (says itself it may be outdated)
- Players on big ships [opinion]: many modules and utilities to run, awareness, poor convergence, heat spikes, blind spots; reverse flight; flight assist off to turn faster; turn before the enemy arrives; launch a fighter. — [Steam, June 2020](https://steamcommunity.com/app/359320/discussions/0/2521401367313145857), [Steam, Aug 2017](https://steamcommunity.com/app/359320/discussions/0/1470841715958162099/)
- Fighters: the pilot may fly one while the ship follows or holds with turrets; said to pair well with a turreted mother ship. — [official] "Gamescom 2016: Recaps!", 2016-08-21
- Each extra player aboard brings one more pip and a rebuy discount of 30 % (raised from 25 %). — [official] "2.3 Dev Update" 2017-01-31, "Update 2.3.01" 2017-04-25
- Turning, deg/s pitch / roll / yaw [data]: Eagle 50/120/18, Vulture 42/110/17, Kestrel 51/123/25, Fer-de-Lance 38/90/12, Python 29/90/10, Corvette 28/75/8, Anaconda 25/60/10, Type-10 20/20/8, Cutter 18/45/8. — [ships](https://github.com/EDCD/coriolis-data/tree/master/ships)

### Inferences
[calc] All mounts firing fixed guns, best stock distributor, 4 pips in weapons: how much of the draw can be fed for ever, and how long a full capacitor lasts.

| Ship (mounts) | Pulse DPS | Pulses | Beams | Multi-cannons |
|---|---|---|---|---|
| Sidewinder (2S) | 16 | 78 %, 28 s | 46 %, 7 s | 100 % |
| Vulture (2L) | 36 | 82 %, 45 s | 42 %, 7 s | 100 % |
| Fer-de-Lance (1H 4M) | 75 | 48 %, 9 s | 24 %, 3 s | 100 % |
| Python (3L 2M) | 79 | 54 %, 12 s | 28 %, 4 s | 100 % |
| Python Mk II (4L 2M) | 97 | 37 %, 6 s | 19 %, 2 s | 89 % |
| Anaconda (1H 3L 2M 2S) | 121 | 41 %, 7 s | 21 %, 3 s | 100 % |
| Corvette (2H 1L 2M 2S) | 112 | 44 %, 8 s | 22 %, 3 s | 100 % |

- Firepower grows 7 times from Sidewinder to Anaconda, weapon energy only 4 times. **Big ships have more guns than they can feed; small ships can nearly hold the trigger.** So the big ship's pilot chooses *which* guns now, and mixes in ammunition weapons. This is the best single trick against "the big ship just shoots everything".
- The rest of the gap is facing: a Corvette takes 13 s for a full pitch circle, an Eagle 7 s.

### Gaps
- Heat simulation is not in the planner data; whether a cell overheats a given ship was not calculated.

## 5. Small ships beside large ones: why flown, what is complained about, what Frontier said

### Takeaway
Frontier never wanted equality: a large ship should win one against one, and small ones should have fun handling, numbers and jobs of their own. Players' main complaints are defence stacking through engineering, and that credits stopped being a real price. Since 2024 and above all in 2026, Frontier strengthens small ships by new hulls with large guns and by raising old ones.

### Cited Findings
**Intent**
- Lead designer Sandro Sammarco (reported 2017-03-02 after a Viper took about 20 % hull off a Corvette and lost): the Corvette should win such duels; ships are not meant to be equally capable; mismatches should take several small ships; small ones are "more fun to fly" in his opinion; the long-term answer may be activities where small ships excel or large ones are not allowed (he called that spit-balling). — [Steam thread quoting him](https://steamcommunity.com/app/359320/discussions/0/133258593387049138/), original in the forum thread "Some demonstrations of the new hull changes"
- 2.3 beta, early 2017: diminishing returns on shield boosters from about +80 %, cap +150 %, and harder hulls for the largest ships, to move their durability from shields to hull. Held back at the end of the beta: too little feedback and time. — [feedback thread](https://forums.frontier.co.uk/showthread.php/332706-Shield-Booster-and-ship-armour-changes-feedback-thread), [Beta Closing Statement](https://forums.frontier.co.uk/showthread.php/321293-Beta-Closing-Statement/page4) [excerpt]. The planner's code still notes that diminishing returns are not in the game. — [Coriolis source](https://github.com/EDCD/coriolis/blob/master/src/app/shipyard/Calculations.js)
- 2.2.03 (2017-01-10) also doubled the hull of haulers and gave combat ships extra military slots; the notes speak of increased time to kill and raised bounties 15 % for it. — [official]
- 3.0 (2018): engineering became steady progress without random results. — [official] recap 2018-01-24
- Kestrel Mk II (2026-02-24): small hull announced as performing above its class: 3L 2S, 360 m/s boost, special thrusters with more sideways thrust while boosting. — [official]; mounts from [data](https://github.com/EDCD/coriolis-data/blob/master/ships/kestrel.json)
- 2026-10-20 [official, "Anaconda MK II Update"] raised older ships: Sidewinder shield 40 to 55 and faster turning, Eagle shield 60 to 80, Viper IV shield 150 to 160 and faster, Asp Scout +1 utility and faster, Clipper lighter, shield 180 to 200.

**Why small ships are still flown** [opinion]
- Handling; cheap losses; being able to choose or leave a fight by speed; small landing pads; landing in rough terrain; skill as a point of honour. — [Steam 2015](https://steamcommunity.com/app/359320/discussions/0/523890681404637093), [Steam, May 2021](https://steamcommunity.com/app/359320/discussions/0/3088885996479902157/), [Steam, May 2019](https://steamcommunity.com/app/359320/discussions/0/1652171126119083162)
- Vulture and Imperial Courier are named most as small ships that hold their own. — [Steam, May 2019](https://steamcommunity.com/app/359320/discussions/0/1652171126119083162)

**Complaints** [opinion]
- Medium combat ships turn almost like small ones and out-gun them; money is no counterweight; hull resistances, hardness and small distributors press small ships out. — [Steam, 2019-05-22](https://steamcommunity.com/app/359320/discussions/0/1652171126119083162), [Steam, 2021-05-28](https://steamcommunity.com/app/359320/discussions/0/3088885996479902157/)
- Durability options were added without equal growth of damage; duels of 10 to 30 minutes between armoured ships; "bullet sponge" enemies. — ["Hitpoint inflation is insane"](https://forums.frontier.co.uk/goto/post?id=7807166), [Let's talk about combat](https://forums.frontier.co.uk/goto/post?id=7340842), [Bullet Sponge NPCs](https://forums.frontier.co.uk/goto/post?id=7417743) [excerpt]
- The other end: an unprepared Corvette lost its shields in about 10 s and died in about 30 s to a medium ship (March 2023); answers: not engineered enough. — [Steam](https://steamcommunity.com/app/359320/discussions/0/3785877016606870107)
- Python Mk II (2024-05-07): first sold for real money (16,250 ARX, about 13 dollars), for credits from 2024-08-07; "pay to win" and "slippery slope" protests. — [PCGamesN](https://www.pcgamesn.com/elite-dangerous/new-ship-real-money), [PC Gamer, 2024-05-08](https://pcgamer.com/games/sim/elite-dangerous-gets-its-own-kick-in-the-steam-ratings-shin-over-real-money-ship-sales) (headline and summary only). On balance players argued the opposite: more large mounts but a size 6 distributor instead of 7. — [Steam, 2024-05-02](https://steamcommunity.com/app/359320/discussions/0/4363501716025801513)

**Engineering numbers** [data, grade 5]: heavy-duty shield booster +31 to 38 % on top of its 20 %; overcharged weapon +60 to 70 % damage, +35 % energy; dirty drives +33 to 40 % thrust; charge-enhanced distributor +36 to 45 % recharge; heavy-duty hull reinforcement +60 to 72 %. — [blueprints.json](https://github.com/EDCD/coriolis-data/blob/master/modifications/blueprints.json). Utility mounts for boosters: Eagle 1, Sidewinder / Viper / Cobra III 2, Vulture / Python / Kestrel 4, Fer-de-Lance / Mamba 6, Anaconda / Corvette / Cutter 8. — [ships](https://github.com/EDCD/coriolis-data/tree/master/ships)

### Inferences
- [calc] Boosters only, best grade: shield x2.3 with 2 mounts, x3.6 with 4, x4.9 with 6, x6.2 with 8 (stock: up to x2.6). Damage from engineering grows about x1.7. So the *same upgrade system* widens the gap between small and large, and lengthens every fight. This follows from unlimited adding on a number of slots that grows with ship size.
- Stock, the gap is far milder: base shield 40 to 105 for small starters, 160 to 240 for small fighters, 200 to 335 for medium combat ships (Asp 140), 180 to 600 for large.
- What works for keeping small ships alive: energy per gun, turning, signature and speed, piercing exceptions, and jobs. What did not: price.

### Gaps
- No Frontier statement was found on why small ships were raised in October 2026, nor a player consensus on it.
- Release-time reviews of the Kestrel or Anaconda Mk II balance not found.

## 6. Money and progress

### Takeaway
Prices rise about 6,500 times from the first ship to the last, and fitting often costs more than the hull. Losing a ship costs 5 %. The climb is praised for its first dozens of hours and criticised later, since the work does not change. Reliable times to a medium or large ship do not exist.

### Cited Findings
Prices Cr with the class A core modules (planner sum) and military armour [data], [ships](https://github.com/EDCD/coriolis-data/tree/master/ships), [modules](https://github.com/EDCD/coriolis-data/tree/master/modules); sums are [calc]:

| Ship | Pad | Price | A-rated core | Core / price | Military armour |
|---|---|---|---|---|---|
| Sidewinder | S | 32,000 | 0.54 M | 17 | 0.08 M |
| Eagle | S | 44,800 | 1.3 M | 29 | 0.09 M |
| Viper | S | 142,931 | 1.9 M | 13 | 0.13 M |
| Cobra III | S | 349,718 | 5.1 M | 15 | 0.34 M |
| Vulture | S | 4.9 M | 10.0 M | 2.0 | 4.4 M |
| Kestrel Mk II | S | 14.3 M | 12.4 M | 0.9 | 4.4 M (same figure as the Vulture's in the data, perhaps a placeholder) |
| Alliance Chieftain | M | 19.4 M | 39 M | 2.0 | 17 M |
| Krait Mk II | M | 45.8 M | 74 M | 1.6 | 41 M |
| Fer-de-Lance | M | 51.6 M | 24 M | 0.5 | 46 M |
| Python / Python II | M | 57.0 M / 67.5 M | 74 M / - | 1.3 | 51 M |
| Anaconda | L | 147 M | 240 M | 1.6 | 132 M |
| Corvette | L | 188 M | 240 M | 1.3 | 169 M |
| Cutter | L | 209 M | 360 M | 1.7 | 188 M |

- Rebuy usually 5 % of ship and modules (Sidewinder 1,600). — [community wiki](https://elite-dangerous.fandom.com/zh/wiki/%E4%BF%9D%E9%9A%AA) [excerpt]. Corvette hull 9.4 M. — [gamerant and others](https://gamerant.com/elite-dangerous-large-ship-ranked-cost/) [excerpt; which listed guide gave the figure is not certain]
- No loss when selling ships or modules; the guide warns not to fly what one cannot rebuy, else back to a Sidewinder. — [official] "Getting Started", 2025-10-02. Rebuy is lower for beginners until their first rank (2019-04-10). A loan of up to 10 M covers a rebuy (2026-12-09). — [official]
- Mining was the best income for long; Frontier announced it would considerably cut its payouts. — ["Game Balancing" announcement](https://forums.frontier.co.uk/goto/post?id=8804170) [excerpt, date not seen]
- Claimed incomes vary wildly [opinion]: about 1 M/h for a beginner's delivery missions; about 40 M in 2 h from exobiology; a 200 M ship in a weekend or a week. — [Steam, posts of 5-7 April, year not shown; it discusses the Caspian, released December 2025](https://steamcommunity.com/app/359320/discussions/0/800092239616424048/). A thread claims 1,000 M in under 10 hours on a new account. — [forum](https://forums.frontier.co.uk/threads/zero-to-hero-1bn-cr-in-less-than-10-hours-on-a-new-account.621007/page-2) [excerpt]
- Critic: saving for the first ships is gripping, but progress flattens after a few dozen hours, since bigger ships do the same work for bigger numbers. — [PCGamesN review, page updated 2020-04-02](https://www.pcgamesn.com/elite-dangerous/elite-dangerous-review)
- Material rewards for engineering were raised in update 18.08, August 2024. — [update notes](https://www.elitedangerous.com/update-notes/4-0-18-08) [excerpt]

### Inferences
- Steps: x11 Sidewinder to Cobra, x14 to Vulture, x4 to Chieftain, x2.5 to 3 to Python class, x2.6 to Anaconda, x1.4 to Cutter. Early steps feel huge, late ones are flat; the fitting becomes the real price.
- A step should change what one *does*, not only the number, going by the main criticism.

### Gaps
- Hours to a medium or large ship: only anecdotes, spread more than tenfold.

## 7. Rules a combat designer can take from this

### Takeaway
Scale guns gently, let hardness do the separating, feed large ships too little energy, cap defensive stacking, and give small ships guns and jobs that break the ladder.

### Cited Findings
- Everything here rests on the findings above; none of it is a published rule of Frontier's.

### Inferences
1. Per size: DPS x1.5, energy x1.5, mass x2, piercing about 20 / 35 / 52 / 65. Damage per shot x1.7 with a slower rate.
2. Hull damage x min(1, piercing / hardness); shields exempt. Spread hardness more evenly than Elite (light 20 to 35, medium 45 to 55, heavy 60 to 70, corvette 80 and up), so that medium guns have a real place.
3. Give each family its own way of growing (section 1) and leave holes in the table.
4. Always two or three guns that ignore hardness, each with a price: ammunition, heat, slow shot, or a hard aim.
5. Mount types 100 / 80 / 50; no turrets on the largest mounts; turrets better when the pilot flies well.
6. Weapon energy should grow about half as fast as firepower.
7. Limit stacked defence (Elite tried +150 % and dropped it) or stacking belongs to the biggest ship alone.
8. Let at least one small ship carry large guns: the Vulture is the well-liked model, the Kestrel Frontier's newest try (no player verdict found).
9. A large ship should win one against one, lose to several (players in the 2017 thread say three or four), and be unable to do some jobs.
10. Hull cheap, fitting dear, losing about 5 %; each class with work of its own.

### Gaps
- Not tested in any simulation; the kill times are bare arithmetic.
