# Deep study 1: fitting and climbing. Starsector, Jump to Lightspeed, Endless Sky

Read on 2026-12-30. Marks: **[data]** a game's own files; **[page]** a page read through a summarising reader, so numbers are as it gave them; **[excerpt]** only a search result's excerpt; **[player]** opinion of a player; **[calc]** worked out here from the numbers named; **[memory]** not looked up; **[mine]** my judgement.
Escape Velocity: Nova brought nothing beyond what `2_open_worlds.md` has, so it only appears where a player compares.

**How far to trust the numbers**
- Starsector: the community wiki, whose ship pages say version 0.98.5a. Most weapon pages say "checked for 0.98a only", so guns and ships may be one patch apart.
- Jump to Lightspeed: masses and speeds of 2004 to 2006 from archived official forums and pages. Everything marked "Restoration" is a fan server of today with its own changes.
- Endless Sky: the development branch, whose ship file was last changed on 17 December 2026. The released game may differ. Speed, turning and firepower are my calculation with each ship's stock parts.

---

## Starsector: what does a hull give, and what does it cost?

### Takeaway
From frigate to battleship the points grow 6 times, the store of flux 8 to 12 times and the price 40 to 55 times, while speed falls to a fifth. Points for each credit get steadily worse: one buys a larger *kind* of ship, not a bargain.

### Cited Findings
All rows [page], one wiki page per ship. L, M, S are mount sizes; B ballistic, E energy, Mi missile, H hybrid, U universal, Sy energy or missile.

| Hull | Class | Points | Mounts | Flux store / drain per s | Speed | Turn °/s | Armour / hull | Shield takes, per damage | Price |
|---|---|---|---|---|---|---|---|---|---|
| [Lasher](https://starsector.wiki.gg/wiki/Lasher) | frigate | 55 | 5 S B, 2 S Mi | 2100 / 140 | 120 | 60 | 300 / 1750 | 1.0 | 9,000 |
| [Wolf](https://starsector.wiki.gg/wiki/Wolf) | frigate | 55 | 1 M E, 3 S E, 2 S Mi | 2250 / 150 | 150 | 60 | 150 / 1500 | 0.7 | 12,000 |
| [Hammerhead](https://starsector.wiki.gg/wiki/Hammerhead) | destroyer | 95 | 2 M B, 4 S H, 2 S Mi | 5000 / 250 | 90 | 30 | 500 / 5000 | 0.8 | 40,000 |
| [Sunder](https://starsector.wiki.gg/wiki/Sunder) | destroyer | 105 | 1 L E, 2 M E, 3 S B, 2 S Mi | 7500 / 500 | 90 | 30 | 250 / 4000 | 1.2 | 45,000 |
| [Medusa](https://starsector.wiki.gg/wiki/Medusa) | destroyer | 100 | 2 M E, 5 S E, 2 S U | 6000 / 400 | 100 | 40 | 300 / 3000 | 0.6 | 60,000 |
| [Eagle](https://starsector.wiki.gg/wiki/Eagle) | cruiser | 155 (145?) | 3 M B, 3 M E, 5 S E, 2 S Mi | 11,000 / 700 | 60 | 15 | 1000 / 8000 | 0.8 | 100,000 |
| [Dominator](https://starsector.wiki.gg/wiki/Dominator) | cruiser | 200 | 2 L B, 2 M B, 3 M Mi, 9 S B | 10,000 / 500 | 30 | 12 | 1500 / 14,000 | 1.0 | 125,000 |
| [Aurora](https://starsector.wiki.gg/wiki/Aurora) | cruiser | 165 | 2 M E, 2 M Sy, 5 S E, 4 S Sy | 11,000 / 800 | 80 | 25 | 800 / 8000 | 0.6 | 200,000 |
| [Conquest](https://starsector.wiki.gg/wiki/Conquest) | capital | 315 | 4 L B, 2 L Mi, 4 M B, 2 M E, 2 M Mi, 8 S E | 20,000 / 1200 | 55 | 6 | 1200 / 12,000 | 1.4 | 300,000 |
| [Onslaught](https://starsector.wiki.gg/wiki/Onslaught) | capital | 340 | 3 L B, 9 M B, 4 M Mi, 6 S B, 2 fixed guns | 17,000 / 600 | 25 | ? | 1750 / 20,000 | 1.0 | 350,000 |
| [Paragon](https://starsector.wiki.gg/wiki/Paragon) | capital | 345 | 4 L E, 4 M E, 2 M U, 9 S E, 4 S Mi | 25,000 / 1250 | 30 | 5 | 1500 / 18,000 | 0.6 | 500,000 |

- The wiki contradicts itself about the Eagle: 155 points in the box, 145 in its history ([page](https://starsector.wiki.gg/wiki/Eagle)).
- Points buy guns, hull modifications, and two plain things: a **vent** (+10 drain) or a **capacitor** (+200 store), one point each, at most 10, 20, 30 or 50 of each by class ([Flux](https://starsector.wiki.gg/wiki/Flux)) [page].
- The same modification costs more on a larger ship, for example hardened shields 5 / 10 / 15 / 25 ([Hullmod](https://starsector.wiki.gg/wiki/Hullmod)) [page].

### Inferences
- [calc] Price for one point: Lasher 164, Hammerhead 421, Eagle 645, Onslaught 1029, Paragon 1449. The dearest ship in a class is not the one with most points but the one with the best shield, speed and drain: Aurora costs 1.6 times the Dominator with 35 points fewer.
- [calc] All vents take only 14 to 21 % of the points in every class. That is why "vents first" is everybody's first step (below) and hardly a decision.
- [calc] Store divided by drain is 14 to 20 s for nearly all hulls, before vents; only the Onslaught has 28 s. The *rhythm* is kept from small to large, the *amounts* grow.
- [mine] Two ships of one class differ by one sentence each: Dominator guns and plates, Aurora speed and shield. That is the part to copy.

### Gaps
- The Onslaught's turning was not on its page.

---

## Starsector: what does a larger gun give, and what does a smaller one in its place lose?

### Takeaway
Small to medium is two to three times the damage a second and 100 more range, for 2.5 to 3.5 times the points. Medium to large hardly adds lasting damage: it adds a harder single shot or a burst, and 100 to 200 range, for about twice the points. Small guns are the better bargain *per point*, large ones *per mount* and against armour. A gun may go into a mount one size larger, never two.

### Cited Findings
[page], one wiki page each:

| Family | Gun | Size | Points | Damage/s | per shot | Flux/s | Flux per damage | Range | Turret turns °/s | Price |
|---|---|---|---|---|---|---|---|---|---|---|
| pulse, energy | [IR Pulse](https://starsector.wiki.gg/wiki/IR_Pulse_Laser) | S | 4 | 150 | 50 | 120 | 0.8 | 500 | 50 | 250 |
| | [Pulse](https://starsector.wiki.gg/wiki/Pulse_Laser) | M | 10 | 300 | 100 | 240 | 0.8 | 600 | 20 | 1,200 |
| | [Autopulse](https://starsector.wiki.gg/wiki/Autopulse_Laser) | L | 20 | 1500 burst, 300 lasting | 150 | 1250 / 250 | 0.83 | 700 | 20 | 4,500 |
| autocannon, against shields | [Light](https://starsector.wiki.gg/wiki/Light_Autocannon) | S | 4 | 100 | 50 | 80 | 0.8 | 700 | 20 | 125 |
| | [Heavy](https://starsector.wiki.gg/wiki/Heavy_Autocannon) | M | 10 | 214 | 100 | 193 | 0.9 | 800 | 7 | 1,000 |
| explosive, against armour | [Light Mortar](https://starsector.wiki.gg/wiki/Light_Mortar) | S | 2 | 75 | 75 | 50 | 0.67 | 600 | 30 | 75 |
| | [Heavy Mortar](https://starsector.wiki.gg/wiki/Heavy_Mortar) | M | 7 | 220 | 110 | 180 | 0.82 | 700 | 30 | 600 |
| | [Hellbore](https://starsector.wiki.gg/wiki/Hellbore_Cannon) | L | 16 | 250 | 750 | 250 | 1.0 | 900 | 5 | 3,000 |
| the greedy one | [Heavy Blaster](https://starsector.wiki.gg/wiki/Heavy_Blaster) | M | 12 | 500 | 500 | 720 | 1.44 | 600 | 15 | 2,500 |

- Medium and large mounts also take a gun **one size smaller**, if its type is the mount's own type. Hybrid mounts do not take plain small guns ([Weapon](https://starsector.wiki.gg/wiki/Weapon)) [page].
- Four kinds of damage: explosive 50 % on shields and 200 % on armour; kinetic the other way round; energy 100 % on both; fragments 25 % on both. All do 100 % to bare hull ([Damage](https://starsector.wiki.gg/wiki/Damage)) [page].
- Armour takes up to 85 % off a shot, depending on damage *per shot* ([same](https://starsector.wiki.gg/wiki/Damage)) [page].
- A modification for ballistic guns brought small ones back into larger ships: when it was new, 0.95.1a in December 2021, it lengthened their range, with a cap at 900 or 800, on destroyers and larger ([0.95.1a](https://starsector.wiki.gg/wiki/Starsector_0.95.1a)) [page].

### Inferences
- [calc] Damage a second per point: IR Pulse 38, Pulse 30, Autopulse 15 lasting. Light Mortar 38, Heavy Mortar 31, Hellbore 16. A small gun in a medium mount keeps half the damage (a third with the mortars), loses 100 range and gives 5 to 6 points back: half a dozen vents. A medium gun in a large mount keeps nearly all lasting damage, loses the hard shot or the burst and 100 to 200 range, and gives 9 to 10 points back. **A small gun in a large mount is not allowed at all.**
- [calc with the armour formula from memory: share = shot / (shot + armour), at least 15 %] On 1000 armour a light mortar's shot keeps 15 %, a heavy mortar's 18 %, the Hellbore's 60 %. Hellbore and Heavy Mortar have nearly the same damage a second; **the large gun is large in one shot, not in the sum**. This is the cleanest answer found to "what is a bigger gun for".
- [mine] The slow turret of large guns (5 to 7° a second) says "for large targets" without any rule being written.

### Gaps
- The armour formula was not on the page read; it is from memory.

---

## Starsector: how does one store for guns and shield play?

### Takeaway
Fire and stopped hits fill one bar. When it is full one is helpless, and one may empty it by choice, helpless for a shorter time. In a small ship this makes a rhythm of seconds: in, shoot, out, vent. A slow ship cannot leave, so it must win the exchange or have armour good enough to drop its shield.

### Cited Findings
- Guns, a raised shield and most special systems fill the bar with *soft* flux, which drains always. Hits on the shield fill it with *hard* flux, which drains only while the shield is **down** ([Flux](https://starsector.wiki.gg/wiki/Flux)) [page].
- Venting by choice doubles the drain until all is empty; no going back. Overload: half the drain, at least 4 / 6 / 8 / 10 s by class, 1 s more for each 25 damage of the hit, at most 15 s ([same](https://starsector.wiki.gg/wiki/Flux)) [page].
- While venting neither shield nor guns work; the developer's own first lesson says to do it out of danger ([walkthrough](https://fractalsoftworks.com/?p=2609)) [excerpt].
- A Wolf jumps in and out with its own system and is flown as hit and run; its page warns that its generator hardly feeds its guns ([Wolf](https://starsector.wiki.gg/wiki/Wolf)) [page, player].
- An Onslaught "often needs" to fight with its shield down, since it is overfluxed; its burn drive goes only straight on, so facing decides whether it gets away ([Onslaught](https://starsector.wiki.gg/wiki/Onslaught)) [page, player].
- The simulator is one key away in the fitting screen, against any enemy met before ([Refit screen](https://starsector.wiki.gg/wiki/Refit_Screen)) [page].

### Inferences
Second by second [calc; all vents bought, shield up, no hits taken]:

| Ship and guns | bar fills by | full after | vent takes | what the hand does |
|---|---|---|---|---|
| Wolf, one Heavy Blaster | 530/s | **4 s** | 4.5 s | six shots or fewer, away, vent, again |
| Wolf, one Pulse Laser | 50/s | 45 s | 4.5 s | stays and circles; the enemy's hits decide, not the own gun |
| Onslaught, 3 Hellbores, 4 Heavy Mortars, 3 Heavy Autocannons | 1190/s | 14 s | 7.7 s | cannot leave at speed 25; lets the shield down to drain, takes it on armour |

- [mine] The same hull becomes two ways to fly by *one* gun. That is what fitting should do, and it is felt within five seconds.
- [mine] The decision that never gets old is "do I stop this shot with the shield, or take it on the plates?", because hard flux makes a shield cost time later.

### Gaps
- No account found of hours in a frigate against hours in a capital by the same player. One beginner in 2021 still let the computer fly, being "terrible" at it ([forum](https://forum.quartertothree.com/t/starsector-best-space-combat-nine-years-in-the-making-0-95-out/78242?page=53)) [player].

---

## Starsector: which fittings were always best, and what did the developer change?

### Takeaway
What became "always" were plain multipliers: more shield, more range, more drain, and whatever is dearest when a slot costs nothing. The developer cut the number, forbade the free version, or made cheap things better when built in. Reasons are rarely given in the patch notes; those in the blog could not be read.

### Cited Findings
- **Safety Overrides**: doubles the drain, +50/30/20 speed; in return no venting, a third of the fighting time, range beyond 450 nearly gone. Players call it close to mandatory for short-range ships ([page](https://starsector.wiki.gg/wiki/Safety_Overrides)) [page, player]. Not for capitals. April 2021: may no longer be built in free of points, no reason given ([0.95a](https://starsector.wiki.gg/wiki/Starsector_0.95a)); February 2024: not together with Flux Shunt ([0.97a](https://starsector.wiki.gg/wiki/Starsector_0.97a)) [page].
- **Hardened Shields**: 25 % down to 15 % in December 2021 ([0.95.1a](https://starsector.wiki.gg/wiki/Starsector_0.95.1a)) [page].
- **Shield Shunt**, no shield but more armour: bonus 25 % down to 15 % within that patch's test phase, and not to be built in ([same](https://starsector.wiki.gg/wiki/Starsector_0.95.1a)) [page].
- **Free slots pull the dearest thing in.** Two modifications per ship can be made free for good. The maker of another game wrote that this "overly rewards" the most expensive ones and is boring ([Drifters devlog, about 4 years old](https://desire-path-games.itch.io/drifters/devlog/463524/rethinking-hullmods)) [page, opinion of another developer]. In 0.96a (notes of April 2023) Starsector gave extra effects to what is built in: "Cheaper hullmods have stronger bonuses", and those for travel always get one, "since it's still a sacrifice in combat power" ([0.96a](https://starsector.wiki.gg/wiki/Starsector_0.96a)) [page, dev].
- **Stacking**: since 0.8a (2017) reductions multiply, to "avoid unreasonable stacking", such as 50 % and 50 % making zero ([0.8a](https://starsector.wiki.gg/wiki/Starsector_0.8a)) [page, dev].
- **Swarms of one missile**: the Pilum was remade in 2021 so that it is useful alone and does not gain "excessively from being fielded in huge numbers" ([0.95.1a](https://starsector.wiki.gg/wiki/Starsector_0.95.1a)) [page, dev].
- **Range**: the targeting unit gives 10 / 20 / 40 / 60 % (by class, as I read it) for 4 / 8 / 15 / 25 points, and players call it useful on almost any ship ([page](https://starsector.wiki.gg/wiki/Integrated_Targeting_Unit)) [page, player]. It was never cut, as far as I found.
- **Speed for range**: the injector lost its other effects in December 2016 and has cost 25 % range since ([0.8a](https://starsector.wiki.gg/wiki/Starsector_0.8a)) [page].

### Inferences
- [mine] The modifications that stayed interesting carry their price *in the fight*. Those with a price only in points became "always" or "never".
- [mine] A larger range bonus for larger ships is how slow ships are made worth flying: they cannot come closer, so they reach farther.

### Gaps
- The reasoning in the developer's own words: the blog refuses automated reading (402). Nothing of it was read elsewhere, though a translation project holds copies.

---

## Starsector: what confuses beginners?

### Takeaway
That more guns than drain is a mistake, that a mount may stay empty, and which rules of the fitting screen hold where.

### Cited Findings
- Rules of thumb passed on: vents first, then capacitors; guns should not ask for more than about twice the drain ([beginner's guide](https://groups.google.com/g/navirenthe/c/4tvuFIAbi2A), [another](https://docs.google.com/document/d/1d3Xvnw9-rcedZpP7e7lChHSvMUnTyDL7o08dlVPTvuE)) [excerpt; which of the pages says which was not checked].
- The wiki's fitting page has to explain why readiness falls after a change made in space, why a gun does not fit a mount of the "wrong" kind, and advises against two options of the automatic fitting, since they throw out vents ([Refit screen](https://starsector.wiki.gg/wiki/Refit_Screen)) [page].
- In 0.96a automatic fitting began to warn when a ship ends up with too few guns ([0.96a](https://starsector.wiki.gg/wiki/Starsector_0.96a)) [page].

### Inferences
- **Felt by the hand**: the one bar, range, turning, shield up or down, venting. **Bookkeeping**: points themselves, combinations of mount types, readiness, building in.
- **For eight ships flown by hand**: take *one bar for guns and shield, with a vent by choice*. Risk: with a first-person view one does not see one's own shield being hit from behind; the bar must be heard.

### Gaps
- No count of what beginners ask most; these are single pages.

---

## Jump to Lightspeed: how does mass bind a ship?

### Takeaway
The hull is a load limit; every part has a mass; speed comes from the engine, not from the load. From the first ship to the B-Wing the limit grows 20 times, and in a light fighter three good parts already fill it. So a light ship must choose, and a heavy one need not.

### Cited Findings
- The sum of all parts may not exceed the limit. The guides say outright that "mass" is a limit and not the ship's weight ([shipwright guide, 5 November 2004](https://www.swgemu.com/archive/scrapbookv51/data/20070127201527)) [page]. A second limit is the reactor's output; beyond it parts fail or weaken; armour needs none ([official guide, by March 2005](https://www.swgemu.com/archive/scrapbookv51/data/20070130172839)) [page].
- Load limits measured by a player ([25 November 2004, later additions](https://www.swgemu.com/archive/scrapbookv51/data/20070127201538)) [page], share of the engine's speed that the hull lets through ([official chart, 2002 to 2006](https://www.swgemu.com/archive/scrapbookv51/data/20070204120240)) [page], turning (pitch/yaw/roll) and guns from [Restoration](https://swgr.org/wiki/ships), a fan server of today [page]:

| Ship | Load, 2004-05 | Load, Restoration | Speed % then | Turning, Restoration | Guns, Restoration |
|---|---|---|---|---|---|
| Z-95, Scyk, light TIE (first ships) | 12,000 | 12,000 | 95-96 | 600/600/300 | 1 |
| "Heavy" version of the first ships | 97,000 | 97,000 | 95 (Z-95) | 600/600/300 | 1 |
| TIE Fighter | 20,000 | 20,000 | 98 | 500/500/250 | 1 |
| TIE/In | 40,000 | **79,000** | 97 | 400/400/200 | 1 |
| Kihraxz | 40,000 | 41,000 | 100 | 400/400/200 | 1 |
| TIE Interceptor | 50,000 | 51,000 | 100 | 300/300/150 | 1 |
| A-Wing, TIE Advanced | 65,000 | 66,000 | 100 | 250/250/125, 300/300/150 | 1, 2 |
| Dunelizard | 85,000 | **156,000** | 95 | 300/300/150 | 2 |
| Ixiyen | 95,000 | **177,000** | 95 | 200/200/100 | 2 |
| X-Wing | 100,000 | 102,000 | 95 | 350/450/300 since 2025 (200/300/150 before) | 2 |
| Kimogila | 110,000 | **200,000** | 92 | 100/100/50 | 3 |
| Y-Wing | 150,000 | 153,000 | 85 | 80/80/40 | 1 + turret |
| Rihkxyrk | 190,000 | 193,000 | 89 | 100/100/50 | 3 |
| Firespray | 208,000 | 214,000 | 90 | 200/200/100 since 2025 (100/100/50 before) | 4 |
| B-Wing | 240,000 | 245,000 | 85 | 75/75/50 | 4 |
| YT-1300, Decimator (several players) | 5,000,000 | 5,000,000 | 80 | 50/50/37.5 | turrets |

- What parts weigh on Restoration, as goals for a good part ([components](https://swgr.org/wiki/shipcomponents/)) [page]:

| Step (pilot's level) | Gun: mass, damage | Engine: mass, speed | Shield: mass, strength per side | Reactor: mass, output |
|---|---|---|---|---|
| 1 | | 900, 64 | | 1,200, 12,500 |
| 2-3 | 2,350, 550-900 | 3,500, 76 | 2,700, 700 | 3,100, 13,500 |
| 4-5 | 5,825, 1000-1600 | 6,700, 89 | 6,700, 1,300 | 8,000, 14,500 |
| 6-7 | 15,000, 1400-2300 | 15,000, 100 | 17,000, 1,950 | |
| top | 24,000, 2200-3400 | | | |

- Real loadouts, February and March 2005 ([Mass Management guide](https://www.swgemu.com/archive/scrapbookv51/data/20070204123359)) [page, player]: a TIE Interceptor for duels uses 50,074 of 50,333, its shield alone 14,100, its missiles 5,600. Another carries a 14,600 shield and a 13,800 engine. An A-Wing puts 60,000 of 65,000 into shield, gun and engine. A B-Wing uses 200,900 of 239,300 and is not full.
- The same guide: a light fighter picks one to four parts that matter and saves on the rest; the reactor is chosen last, just large enough; one level less on a gun saves 3,000 to 6,000; two light guns often beat a heavy one. For duels engine, then shield, then gun; against computer pilots gun, engine, shield; against large ships shield and gun [player].

### Inferences
- [calc] One step to the next: the gun's mass grows 2.5, 2.6 and 1.6 times, its damage about 1.8, 1.4 and 1.5 times. The engine's mass 17 times from first to last for 1.56 times the speed. **The last tenth of quality is what fills the hull.**
- [calc] Shield + engine + gun take about nine tenths of an A-Wing but, with the same parts, a quarter of a B-Wing. The rule binds light ships hard and heavy ones hardly.
- [mine] Three ships whose load was 85,000 to 110,000 stand at 156,000 to 200,000 on the fan server. I read it as a sign that a hull with too little load is simply left standing; who raised them, and when, was not found.
- [mine] The first ship as a *heavy version*, same turning, eight times the load, is a lovely step: the ship one knows by hand becomes able.

### Gaps
- How much of the game's life the numbers of 2004-05 held. Masses of guns in the original game beyond the few in the guide.

---

## Jump to Lightspeed: hits on single parts, loot, and the way back to light ships

### Takeaway
Parts were real targets with their own strength, and a dead engine stops a ship. Loot was a lottery that a craftsman turned into steady progress. Pilots did go on flying light ships in duels, but only with the best parts; without them light hulls were weak.

### Cited Findings
- Each part has armour first, then its own strength; at zero it is out. Repair wears it down a little for good; some stations repair only to 75 % ([guide](https://www.swgemu.com/archive/scrapbookv51/data/20070130172839)) [page].
- After shield and plates, what is left goes to a part chosen by chance, unless the shooter has chosen one; a dead engine means no movement, a dead shield does not come back ([fan encyclopaedia](https://swg.fandom.com/wiki/Jump_to_Lightspeed_basics)) [excerpt]. A pilot in 2005 says the same against another who thought damage spreads evenly ([thread](https://www.swgemu.com/archive/scrapbookv51/data/20070127185925)) [player].
- Overloading by the droid: more from reactor, engine or guns, in four steps, paid with energy and damage to the part ([components](https://swgr.org/wiki/shipcomponents/)) [page].
- **Loot melted together**: as many parts of one kind as their level, five of level 5 for example; the result has the best value of each line, and 1 % more per level ([2004 guide](https://www.swgemu.com/archive/scrapbookv51/data/20070127201527)) [page]. This cut a level 8 shield from about 43,000 to 25,000 to 28,000 mass ([2005](https://www.swgemu.com/archive/scrapbookv51/data/20070204123359)) [player].
- Who drops what was guessable: Y-Wings guns and reactors, A-Wings boosters and engines ([same](https://www.swgemu.com/archive/scrapbookv51/data/20070204123359)) [player]. So one hunted *that* ship.
- Raw loot is "often" worse than made parts and makes a ship too heavy ([Restoration](https://swgr.org/wiki/shipcomponents/)) [page]. A higher level is not automatically better ([2005](https://www.swgemu.com/archive/scrapbookv51/data/20070204123359)) [player].
- **Light ships at the top**: many of the loadouts shown in 2005 are Interceptors and A-Wings for duels ([same](https://www.swgemu.com/archive/scrapbookv51/data/20070204123359)) [player]. In May 2025 on Restoration a player asked for help for Interceptor and Kihraxz: with 51,000 and 41,000 they are weak without top engines that most do not have. Answer of the lead developer in October: they became **faster** (107 and 110 %), not roomier, and the X-Wing turns better; the proposal argued that a change of mass is harder to take back ([thread](https://swgr.org/post/chassis-improvements-for-classic-x-wing-classic-tie-interceptor-kihraxz-and-kse-firespray.4634/)) [page].
- **What was missed or hated**: the first ship cannot be upgraded or leave its system, starters die in a couple of shots, new hulls had to be bought from other players, taking off and landing breaks the feeling; dogfights were "a blast" ([WorthPlaying, 5 December 2004](https://worthplaying.com/article/2004/12/5/reviews/21010-pc-review-star-wars-galaxies-jump-to-lightspeed/)) [page, opinion]. Too repetitive ([GameBanshee](https://www.gamebanshee.com/uka)) [excerpt; which review says it is unclear].

### Inferences
- **Felt by the hand**: engine (turning above all), a part shot away, overloads, how long the capacitor lasts. **Bookkeeping**: mass, reactor output, levels. But bookkeeping that ends in a feeling: "I left the armour at home to get that engine".
- **Beginners** trip over: mass that is not weight; levels that are not quality; two budgets at once; a list of eight kinds of part with five to eight numbers each.
- **For eight ships flown by hand**: take *a load limit per hull, and wreckage that is better but heavier*. Risk: without a craftsman it is a heap of near-equal parts and an evening in lists.

### Gaps
- Drop rates; how strongly a shot-out part changed fights in practice; a real count of what veterans flew.

---

## Endless Sky: what multiplies how fast against price?

### Takeaway
Ten times the price buys about 4.8 times shield and hull, 4.5 times weapon room, but only 1.9 times engine room; speed and turning fall to about 0.4 and 0.5. Crew grows 14 times. So a large ship is worse per credit and per hand, and better per *place in the fight*.

### Cited Findings
From the open files [ships](https://raw.githubusercontent.com/endless-sky/endless-sky/master/data/human/ships.txt), [engines](https://raw.githubusercontent.com/endless-sky/endless-sky/master/data/human/engines.txt) and [weapons](https://raw.githubusercontent.com/endless-sky/endless-sky/master/data/human/weapons.txt) [data]. "Fitted" is the hull with its stock parts; speed, turning and damage are [calc] after the game's own [display code](https://raw.githubusercontent.com/endless-sky/endless-sky/master/source/ShipInfoDisplay.cpp), without cargo.

| Ship | Class in the file | Hull / fitted, million | Shield / hull | Mass hull / fitted | Speed | Turn °/s | Room all / weapon / engine | Guns / turrets | Crew | Stock damage/s to hull |
|---|---|---|---|---|---|---|---|---|---|---|
| Shuttle | transport | 0.18 / 0.34 | 500 / 600 | 80 / 192 | 802 | 172 | 120 / 10 / 60 | 1 / 0 | 1 | 0 |
| Sparrow | interceptor | 0.23 / 0.44 | 1400 / 300 | 60 / 186 | 1374 | 149 | 130 / 25 / 40 | 4 / 0 | 1 | 156 |
| Wasp | interceptor | 0.40 / 0.65 | 1500 / 500 | 80 / 219 | 1111 | 151 | 150 / 28 / 60 | 5 / 0 | 1 | 138 |
| Fury | interceptor | 0.49 / 0.80 | 2000 / 400 | 105 / 265 | 802 | 125 | 160 / 40 / 60 | 6 / 0 | 1 | 132 |
| Hawk | interceptor | 0.67 / 1.07 | 2500 / 500 | 170 / 362 | 932 | 147 | 200 / 50 / 70 | 2 / 0 | 1 | 288 |
| Quicksilver | light warship | 0.84 / 1.55 | 3000 / 800 | 170 / 400 | 752 | 133 | 240 / 80 / 70 | 2 / 0 | 3 | 372 |
| Headhunter | light warship | 1.85 / 2.66 | 3800 / 700 | 175 / 426 | 777 | 125 | 250 / 60 / 80 | 4 / 1 | 2 | 288 |
| Raven | light warship | 2.20 / 3.11 | 4700 / 1400 | 250 / 532 | 541 | 120 | 280 / 100 / 100 | 4 / 0 | 6 | 796 |
| Manta | medium warship | 3.40 / 4.90 | 5900 / 1500 | 352 / 694 | 412 | 92 | 350 / 140 / 100 | 6 / 0 | 6 | 1052 |
| Firebird | medium warship | 3.70 / 5.10 | 5800 / 3400 | 630 / 995 | 385 | 64 | 400 / 160 / 100 | 4 / 2 | 7 | 834 |
| Bastion | medium warship | 3.86 / 5.75 | 8600 / 5300 | 1100 / 1565 | 271 | 65 | 470 / 190 / 120 | 4 / 3 | 17 | 634 |
| Corvette | medium warship | 4.40 / 6.28 | 6800 / 800 | 380 / 796 | 530 | 80 | 420 / 150 / 100 | 4 / 2 | 8 | 936 |
| Protector | heavy warship | 5.50 / 12.66 | 10,000 / 7800 | 1150 / 1712 | 157 | 37 | 590 / 230 / 100 | 2 / 8 | 30 | 1122 |
| Leviathan | heavy warship | 9.80 / 17.06 | 14,400 / 5000 | 1515 / 2076 | 183 | 62 | 620 / 240 / 120 | 4 / 4 | 43 | 1140 |
| Falcon | heavy warship | 10.90 / 15.58 | 12,800 / 3700 | 1260 / 1810 | 368 | 56 | 560 / 250 / 150 | 4 / 4 | 52 | 1219 |
| Cruiser (needs a licence) | heavy warship | 11.20 / 19.70 | 19,600 / 6400 | 1910 / 2627 | 258 | 49 | 760 / 320 / 170 | 6 / 4 | 81 | 1680 |

Laws over all 35 warships and interceptors in the file, by a straight line through logarithms [calc]:

| For 10 times the fitted price | factor | how well the line fits (1 = exactly) |
|---|---|---|
| shield + hull | 4.8 | 0.98 |
| weapon room | 4.5 | 0.94 |
| stock damage to hull | 3.7 | 0.81 |
| all room | 2.6 | 0.96 |
| engine room | 1.9 | 0.87 |
| turning | 0.49 | 0.79 |
| speed | 0.41 | 0.79 |
| crew | 14 | 0.87 |

- **Guns by size** [data, calc]: Energy Blaster to Heavy Blaster: 3.8 times the room (5 to 19), 7.8 times the price, 3.3 times the damage to hull, 15 % more range. Beam Laser to Heavy Laser: 1.9 times the room, 2.1 times the price, 1.85 times the damage, range 300 to 400. So damage per room stays the same or falls slightly: with few mounts the larger gun is the only way to use the room.
- **Engines by size** [data, calc]: thrust and steering are separate parts. The largest ion steering gives 1.8 times as much turning per room as the smallest, at 22 times the price; atomic parts give more in the same room and cost 5 to 12 times as much.

### Inferences
- [calc] Weapon room divided by engine room tells the character better than price: Wasp 0.5, Sparrow 0.6, Raven 1.0, Corvette 1.5, Cruiser 1.9, Protector 2.3.
- [calc] Fitted price over the step before, along one natural ladder: Sparrow to Fury 1.8, to Raven 3.9, to Corvette 2.0, to Falcon 2.5. The spread of speed (9 times) is far too large for ships flown by hand in one fight.
- [mine] Mass is honest here: every part put in slows turning, since turning is steering divided by the *whole* mass. Nobody has to explain it.

### Gaps
- Stock parts say what a hull is sold with, not what players make of it.

---

## Endless Sky: how long are the steps, what becomes of old ships, what limits capture?

### Takeaway
No player was found who gives hours from ship to ship. Old ships are kept as escorts or sold at a loss that grows with time. Capture is limited by crew, and lately also by a locked ship that has to be paid for.

### Cited Findings
- Steps in money, not time: about 500,000 before leaving the Sparrow, about 5 million for a first large trader (Mule); the Sparrow is called the slowest beginning, the shuttle with hired crew for boarding the quickest ([guide, 30 July 2019](https://gameplay.tips/guides/4843-endless-sky.html)) [page, player].
- Trade grows with the hold and pays late; early on rush deliveries were best, and passengers pay about twice as much as cargo ([2016](https://steamcommunity.com/app/404410/discussions/0/458606248619279472), [2018](https://steamcommunity.com/app/404410/discussions/0/1735466157773053599)) [page, player].
- **Old ships**: full value for 7 days, then falling towards a quarter ([rules](https://raw.githubusercontent.com/endless-sky/endless-sky/master/data/gamerules.txt), [code](https://raw.githubusercontent.com/endless-sky/endless-sky/master/source/Depreciation.cpp)) [data]: 93 % after 30 days, 76 % after 100, 41 % after a year [calc]. They can fly along as escorts, each with crew to pay, or be parked ([2016](https://steamcommunity.com/app/404410/discussions/0/458606248619279472)) [player].
- **Capture**: round by round, each side's strength is its crew, 1 per head in attack and 2 in defence unless a government says otherwise, plus hand weapons; one must have two people left, one for each ship ([code](https://raw.githubusercontent.com/endless-sky/endless-sky/master/source/CaptureOdds.cpp), [defaults](https://raw.githubusercontent.com/endless-sky/endless-sky/master/source/Government.h)) [data]. Some ships blow up, tested once on boarding and once more on capture ([code](https://raw.githubusercontent.com/endless-sky/endless-sky/master/source/BoardingPanel.cpp)) [data].
- Chances without weapons [calc]: 10 people against a Quicksilver's 3: 99 %; against a Raven's 6: 68 %; 20 against a Protector-sized crew of 20: 3 %, 40 against 20: 99 %. So it is a wall, not a slope: twice the crew wins, equal crew loses.
- A captured ship is worth a quarter at once; in the development branch it is also **locked**: its hull counts a fifth, and making it one's own costs the price of the bare hull ([rules](https://raw.githubusercontent.com/endless-sky/endless-sky/master/data/gamerules.txt), [code](https://raw.githubusercontent.com/endless-sky/endless-sky/master/source/Ship.cpp)) [data]. I did not check which release has it.
- Why, perhaps: one player in 2020 made over 99 % of their money by capture and plunder ([thread](https://steamcommunity.com/app/404410/discussions/0/2522527267224399236)) [player]. In 2016 dead crew cost another about 2 million for an Argosy worth 3 to 4 ([thread](https://steamcommunity.com/app/404410/discussions/0/458606248619279472)) [player].
- What annoys: police shoot the disabled prey to pieces before one can board it ([2020](https://steamcommunity.com/app/404410/discussions/0/2522527267224399236)) [player]; 10 to 30 hours of tries for one giant ship ([2018](https://steamcommunity.com/app/404410/discussions/0/3315110799616260950/)) [player].
- **Beginners**: energy that is enough at rest but not when moving, shooting and shielding at once; turning below 70, which makes a ship hard to control ([guide, 2019](https://gameplay.tips/guides/4843-endless-sky.html)) [page, player].

### Inferences
- **Felt by the hand**: turning (mass), speed, energy running out, heat. **Bookkeeping**: the three rooms, crew, wages, value over time. Turrets aim by themselves, so large ships are felt less [mine].
- **For eight ships flown by hand**: take *separate rooms for engines and guns*, so that nobody can turn a transport into a fighter. Risk: invisible to the pilot; with eight ships fixed engines may do the same with no rule at all.

### Gaps
- Hours from ship to ship; which ship players keep to the end.

---

## Rules worth trying

1. **Guns and shield drink from one bar, and one may empty it by choice.** Starsector: fire and stopped hits fill it; vent on purpose 4 to 8 s, or be overloaded for 4 to 15 s.
   *Test:* two numbers per ship in `tuning.txt` (store, drain) and one key, on today's fighter only. Bot fights show who wins; three flights by hand show whether one looks at the enemy or at the bar.
2. **A bigger gun is bigger in one shot, not in the sum.** Starsector: Heavy Mortar 220 a second and Hellbore 250, but 110 against 750 per shot; so it matters against thick plates and hardly against small ships. Its mount turns slowly (30 against 5° a second).
   *Test:* two versions of the autocannon with equal damage a second, one slow and large, against light and heavy raiders; the time to a kill must cross over.
3. **A mount takes its own size or one smaller, never two.** Starsector: small in medium gives a third to half the damage, medium in large nearly the same lasting damage but no hard shot; both give more than half the points back.
   *Test:* on paper first: for each of the eight ships write two loadouts one would really fly. Where the smaller gun is never named, the rule is dead for that ship.
4. **One load limit per hull, tight for light ships.** Jump to Lightspeed: 12,000 to 240,000; engine, shield and gun filled nine tenths of an A-Wing.
   *Test:* a table with six parts in three qualities each; every light hull must allow at most two of the best. Let the bot fly all fillings, 200 fights each: none may win more than about 60 %.
5. **What is put in is felt in turning.** Endless Sky divides steering by the whole mass, so plates and guns cost turning without a rule being told. Our own fights say turning is worth more than anything.
   *Test:* full load -10 %, stripped +10 %. If Philipp cannot tell them apart in a blind flight, leave it out.
6. **Better but heavier, from a wreck one chose.** Jump to Lightspeed: A-Wings dropped engines, Y-Wings guns and reactors; the part was a reason for the next hull.
   *Test:* one named part per raider type, shown before the fight, on the ship. Count how many are fitted, not how many are picked up.
7. **The first ship comes back stronger.** Jump to Lightspeed's "heavy" starters: same turning, eight times the load. On the fan server they carry a pilot through about half the climb ([tips](https://swgr.org/wiki/helpful_tips_for_space)).
   *Test:* one refit for the Sparrow, at about the price of the second ship; see which of the two is bought.
8. **Strong options pay in the fight, not in points.** Safety Overrides: double drain, but no venting, a third of the endurance, short range.
   *Test:* one such switch per class. If a fitting is in more than two thirds of the good loadouts, cut its number or forbid it on one class, as Starsector did.

## Traps

1. **Plain multipliers.** More shield, range or drain with a price only in points becomes "always". Hardened Shields had to fall from 25 to 15 %, and reductions had to multiply so that two halves do not make zero.
2. **A free slot.** It is filled with the dearest thing, as Starsector's built-in modifications were said to be. If a slot is free, make cheap things better in it.
3. **Two or three budgets at once.** Mass and energy (Lightspeed), three rooms with energy and heat (Endless Sky) are what beginners stumble over. One limit in the workshop, one bar in flight.
4. **A light hull with too little room is left standing.** The remedy that kept its character was speed (107 and 110 %), not more load.
5. **Capture as income.** Where it pays, everything else is slow: over 99 % of one player's money. Endless Sky now values the prize at a quarter and locks it.

## Unknown
- The developer's own reasons (Starsector's blog), hours from ship to ship in any of the three, drop rates in Lightspeed, and whether one bar for guns and shield is still readable in first person: none of these games is flown from a seat with such a bar.

## Blocked, worth reading in a browser
- https://fractalsoftworks.com/2011/09/04/ship-loadouts (402): why points, why small guns in larger mounts.
- https://fractalsoftworks.com/2012/06/ (not tried again, same site): ship systems, part 2, the price of a strong ability.
- https://fractalsoftworks.com/2022/04/30/uniquifying-the-factions-part-2 (not tried, same site): how ships of one class are made different.
- https://swg.fandom.com/wiki/Jump_to_Lightspeed_basics (402): damage to parts, step by step.
- https://tvtropes.org/pmwiki/pmwiki.php/YMMV/Starsector (403): what players thought unbeatable or useless, by version.
- Also refused: https://forums.mixnmojo.com/topic/122596-jump-to-lightspeed-manual (403, the manual), https://mobygames.com/game/16209/star-wars-galaxies-jump-to-lightspeed/user-review/2481987 (403), https://indiegraze.com/?p=1336 (404, an interview with Starsector's developer).
