# Chassis design: how the look and layout of player ships is made

Researched 2026-12-30. Focus, as changed during the work: light, medium and heavy combat ships flown by one pilot (about 15 to 70 m), then one or two transports. Corvettes and larger are left out.

How to read the marks:
- **[page]** the page itself was read (by a page-reading tool that answers questions about it, so wording is second-hand).
- **[excerpt]** only the search engine's excerpt or summary was seen, the page was not opened or refused. Weaker.
- **[opinion]** a player's or reviewer's view, not a measurement and not a developer.
- "Inferences" are mine, not a source's.

Sites that refused automated reading and were left alone: forums.frontier.co.uk (403), elitedangerous.com (403), pressreader.com (403), elite-dangerous.fandom.com (402), ArtStation (403); inara.cz (503) and elitepve.com (429) were unavailable. **So no developer source of Frontier's could be read in full**; what stands here about Frontier comes from excerpts and from one PC Gamer article of which only the beginning was served.

## Light, medium, heavy: how many guns of which size, where, and how they are told apart

### Takeaway
In both games with good numbers the class is not told by length: Star Citizen's light, medium and single-seat heavy fighters all lie between 15 and 32 m. It is told by mass and thickness, by turn rate (medians 68, 52 and 44 degrees per second) and by the largest gun. Guns grow in size more than in number: a pilot mostly has 2 to 6.

### Cited Findings

**Star Citizen, numbers of today** (a shop's guide that says it uses the maker's ship matrix of 2026-11-17 and turn rates of version 4.10.3) — [The Impound, fighters guide](https://theimpound.com/pages/fighters-guide) [page]. Gun places from the same page unless noted.

| Ship | Class | L x B x H, m | Hull, t | Pitch/yaw/roll, deg/s | Guns of the pilot |
|---|---|---|---|---|---|
| Arrow | light | 17.3 x 12.3 x 4.5 | 31 | 75/57/205 | wing guns, small turret on the back |
| Buccaneer | light | 16.8 x 15.3 x 5.5 | 37 | 49/42/155 | one S4 above the cockpit, 4 smaller on the wings |
| Gladius | light | 21 x 17.5 x 5.5 | 49 | 68/52/200 | 3 x S3 |
| Talon | light | 24 x 15 x 8 | 46 | 68/54/195 | 2 x S4 |
| Hawk | light | 23 x 17 x 8 | 64 | 63/52/190 | 6 small |
| Hornet F7C Mk II | medium | 22.5 x 22 x 6.5 | 62 | 52/43/148 | 2 x S4 at the wings, nose and centre to choose |
| Hornet F7A Mk II | medium | 22.5 x 22 x 6.5 | 66 | 50/40/143 | 2 x S4 wings, 2 x S3 nose, 2 x S3 in a centre turret |
| Sabre | medium, stealth | 24.5 x 24.5 x 5 | 83 | 62/48/160 | 4 x S3: two in the nose, two in the wings |
| Hurricane | heavy, two seats | 24 x 18.5 x 6.5 | 87 | 46/37/130 | 2, and a turret of 4 on top for the gunner |
| Guardian | heavy, one seat | 24.3 x 16.3 x 9.1 | 113 | 45/45/130 | 2 x S5, forward |
| Guardian MX | heavy, one seat | 26 x 17 x 10 | 124 | not read | 4 x S4, forward |
| F8C Lightning | heavy, one seat | 26 x 25 x 8 | 154 | 38/35/140 | 4 x S3, 4 x S2 |
| Scorpius | heavy, two seats | 32 x 24 x 13 | 91 | 42/34/145 | 4 at the wings, 4 in a turret on rails for the gunner |
| Ares Ion / Inferno | heavy, one gun | 30 x 27 x 6 | 325 | not read | 1 x S7 |
| Vanguard Warden | heavy, long range | 48 x 40 x 9.5 (see conflict) | 238 | 44/38/124 | one S5, 4 x S2 in the nose, manned turret |

- Conflicts: the wiki gives the Vanguard 38.5 x 40 x 8.5 m with smaller numbers in brackets that it does not explain — [Vanguard Warden](https://starcitizen.tools/Vanguard_Warden) [page]; the Gladius 20 x 17 x 5.5 m — [Gladius](https://starcitizen.tools/Gladius) [page]; the Buccaneer 15 x 16 x 4.5 m, one S4 on top, 2 x S3 and 2 x S1 at the wings — [Buccaneer](https://starcitizen.tools/Buccaneer) [page]. Where the Hornet's centre turret sits (top or belly) is contradictory within [its page](https://starcitizen.tools/F7A_Hornet_MkII) [page].
- Sabre's four mounts confirmed: left nose, right nose, left wing, right wing — [Star Citizen Wiki API](https://api.star-citizen.wiki/vehicles/aegs-sabre) [page].
- Straight-line speed hardly differs: 226 m/s light (Gladius), 220 medium (F7A), 210 heavy (F8C, Vanguard) — [Gladius](https://starcitizen.tools/Gladius), [F7A](https://starcitizen.tools/F7A_Hornet_MkII), [F8C](https://starcitizen.tools/F8C_Lightning), [Vanguard](https://starcitizen.tools/Vanguard_Warden) [pages].
- The makers' own size classes: small up to 25 m, medium mostly 25 to 50 m, large 50 to 150 m, capital often above 150 m — [CIG, The Shipyard](https://robertsspaceindustries.com/en/comm-link/engineering/16172-The-Shipyard-Ship-Technical-Information) [page].
- The makers call the Hurricane heavy although it is smaller and lighter than many: heavy means what it is used for (force against strong targets, "faster than it is nimble", poor in long turning fights) — [Q&A Hurricane](https://starcitizen.tools/Comm-Link:Q%26A_-_Anvil_Hurricane_-_Part_I) [page]. That text belongs to the concept years ago.

**Elite Dangerous, guns and handling** (community data set used by the outfitting tool Coriolis; sizes: H huge, L large, M medium, S small) — [EDCD/coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/ships) [data read directly]

| Ship | Pad | Hull, t | Speed/boost | Pitch/roll/yaw | Guns |
|---|---|---|---|---|---|
| Sidewinder | small | 25 | 220/320 | 42/110/16 | 2 S |
| Eagle | small | 50 | 240/350 | 50/120/18 | 3 S |
| Viper | small | 50 | 320/400 | 35/90/15 | 2 M 2 S |
| Cobra Mk III | small | 180 | 280/400 | 40/100/10 | 2 M 2 S |
| Imperial Courier | small | 35 | 280/380 | 38/90/16 | 3 M |
| Vulture | small | 230 | 210/340 | 42/110/17 | 2 L |
| Asp Explorer | medium | 280 | 250/340 | 38/100/10 | 2 M 4 S |
| Alliance Chieftain | medium | 400 | 230/330 | 39/92/16 | 2 L 1 M 3 S |
| Federal Assault Ship | medium | 480 | 210/350 | 38/90/19 | 2 L 2 M |
| Federal Gunship | medium | 580 | 170/280 | 25/80/18 | 1 L 4 M 2 S |
| Fer-de-Lance | medium | 250 | 260/350 | 38/90/12 | 1 H 4 M |
| Mamba | medium | 250 | 310/380 | 27/80/10 | 1 H 2 L 2 S |
| Krait Mk II | medium | 320 | 240/330 | 26/90/10 | 3 L 2 M |
| Python | medium | 350 | 230/300 | 29/90/10 | 3 L 2 M |
| Python Mk II | medium | 450 | 256/345 | 38/93/13 | 4 L 2 M |
| Imperial Clipper | large | 400 | 300/380 | 40/80/18 | 2 L 2 M |
| Type-6 (transport) | medium | 155 | 220/350 | 30/100/17 | 2 S |
| Type-7 (transport) | large | 350 | 180/300 | 22/60/22 | 4 S |

- Frontier describes the Vulture as large mounts worked into a small frame, bought with few mounts — [Inara, Vulture](https://inara.cz/elite/ship/34) [excerpt].
- Length of the Fer-de-Lance 73.6 m — [Elite Dangerous Wiki](https://elite-dangerous.fandom.com/wiki/Fer_de_Lance) [excerpt]. Cobra Mk III 44 m wide, Anaconda 152 x 62 x 32 m [opinion: players' posts] — [Steam thread](https://steamcommunity.com/app/359320/discussions/0/451850849187032741) [page].

**Everspace 2**
- Nine ships in three classes, light, medium, heavy; most guides: light Scout, Vanguard, Stinger; medium Sentinel, Interceptor, Striker; heavy Gunship, Bomber, Vindicator. The first ship given is the medium, balanced Sentinel; the Gunship has two more gun mounts than others — [GamingBolt](https://gamingbolt.com/everspace-2-guide-all-ships-and-their-complete-loadouts), [Attack of the Fanboy](https://attackofthefanboy.com/guides/all-ships-and-ship-types-in-everspace-2/) [excerpts].

### Inferences
- What separates the classes, medians read off the first table: light about 46 t, 68 deg/s pitch, 195 roll; medium about 65 t, 52, 150; heavy about 115 t, 44, 130 (without Guardian MX and Ares, whose turn rates were not read). Ratio of turn rates roughly 1 : 0.75 : 0.65. Mass doubles or triples while length grows by about a quarter.
- Thickness tells more than length: Gladius and Arrow are 4.5 to 5.5 m high, Hornet 6.5, F8C 8, Guardian 9 to 10. A heavy one at the same length has nearly twice the height. (Exception: the stealthy Sabre and the Ares are flat.)
- Working pattern for gun sets: light 2 to 3 small or one oversized gun; medium 4 (two pairs) or 2 larger; heavy either 2 very large, or one huge and 4 medium, or 3 large and 2 medium. Beyond about 6 guns for one pilot the number stops being readable.
- Told apart at a glance, a proposal: light = one mass, cockpit is a third of what one sees, one engine, thin; medium = a body and two clear gun shoulders, two engines; heavy = the guns are shapes of the hull itself, the cockpit is small in it, thick front, wide-set or stacked engines.

### Gaps
- No complete table of Elite's lengths from a source that could be read. Do not take Elite's metres from this file except the few above.
- No statement by a developer that says in words how light, medium and heavy are to be told apart by sight.

## What the pilot sees of the guns, from the cockpit and from behind

### Takeaway
Guns that reach into the pilot's view are a mark of the strong ships people talk about (Vulture, Krait). From behind, what one sees most is the engines and the back, so that side should be designed first.

### Cited Findings
- **Vulture**: two large mounts above and behind the nose cockpit, about halfway along the hull; armour panels slide away to free the guns; the bow is split and closes around the cockpit like claws — [INN review of 2015](https://imperium.news/?p=5061) [page, look is opinion]. A forum review says the front ends of the huge mounts reach past the cockpit glass into the corner of the eye — [Frontier forum review](https://forums.frontier.co.uk/threads/core-dynamics-vulture-a-dave-angel-review.132267) [excerpt, opinion].
- **Krait Mk II**: three large mounts in a triangle on the back behind the cockpit, unseen; two medium ones under the foremost points of the hull on both sides of the cockpit and a little ahead of it, which the pilot sees when they come out — [Elite Dangerous Wiki, through a search](https://elite-dangerous.fandom.com/wiki/File:Krait_MkII_Blueprint.png) [excerpt; the exact page of the text is not certain].
- **Fer-de-Lance**: the bridge sits far back in a bubble; the nose cannot be seen from the seat; wide crescent window, good to the sides and behind the shoulder — [INN review of 2015](https://imperium.news/?p=5036) [page].
- **Buccaneer**: largest gun directly above the cockpit — [The Impound](https://theimpound.com/pages/fighters-guide) [page].
- **Sabre**: all guns fold into the hull to keep its outline small; nose guns tuck back and up, wing guns go into the wings under panels — [CIG Q&A Sabre](https://starcitizen.tools/Comm-Link:Q%26A_-_Aegis_Sabre) [page].
- From behind: a ship artist of Fractured Space advises to design the rear first, because players look at it most of the time — [Creative Bloq](https://www.creativebloq.com/how-to/modelling-a-spaceship-for-gameplay-design) [page].
- Thrusters must sit where physics wants them **and** where the player can see them, so that movement can be read — [80 Level, Dreadnought](https://80.lv/articles/michael-oberschneider-dreadnought-space-design) [page].
- Complaints: target marks hidden by cockpit frames in Gladius and Sabre; the aiming mark almost behind the displays — [Spectrum summaries by players](https://robertsspaceindustries.com/spectrum/community/SC/forum/4/thread/3-1-3-edition-ordered-summary-of-most-severe-ship-) [excerpt, opinion]. The Freelancer's narrow window is a standing complaint — [Freelancer](https://starcitizen.tools/Freelancer) [page].
- The Clipper's view is praised as one of the best, with no view downwards for landing — [Frontier forum](https://forums.frontier.co.uk/threads/an-honest-review-of-the-imperial-clipper.241359) [excerpt, opinion].

### Inferences
- Give each class its own picture from the seat: light = nothing of the ship in sight but a thin frame, much glass; medium = tips of two guns low at left and right; heavy = the guns' housings stand at both edges of the glass, thick frame, hull in front.
- The sight and 15 to 20 degrees around it must be free of frame, guns and muzzle flash. No upright in the middle.
- From behind, guns that sit on top or at the shoulders show in the chase view; guns under the belly do not. If a heavy ship's main gun is ventral, let something of it (doors, a trough, a cooling fin) show from above and behind.

### Gaps
- No measured angles of view, no developer's text on how much of a gun should be in sight.

## Placement of weapon mounts: lessons for play

### Takeaway
Praise goes to mounts close together and near the pilot's line; blame goes to wide-set ones. For fixed guns the spread between mounts should be smaller than the smallest usual target.

### Cited Findings
- **Fer-de-Lance**: huge mount in the middle of the belly, behind the front landing gear, to be seen as a hatch even when closed; four medium on the nose: an inner pair close together a quarter of the way along, an outer pair further back and lower. Guns that turn on the huge mount struggle with targets above the ship's own plane; its aiming point lies a little below that of the others; with all guns fixed, both outer ones hardly hit a Sidewinder together — [INN review of 2015](https://imperium.news/?p=5036) [page]. Players call its convergence among the best of medium ships, all four medium hitting a Viper aimed at its centre — [Steam thread](https://steamcommunity.com/app/359320/discussions/0/6015206719895458391) [page, opinion].
- **Viper**: closely grouped, all four guns hit anything when aimed at the middle [opinion] — same Steam thread.
- **Cobra Mk III**: small mounts far apart; one player fires them one side at a time [opinion] — same Steam thread.
- **Vulture**: spread a little too far for fixed guns against Eagles and Sidewinders — [INN review](https://imperium.news/?p=5061) [page, opinion].
- **Krait Mk II**: named as an example of good convergence — [Frontier forum](https://forums.frontier.co.uk/threads/improving-bad-convergence-hardpoints-for-fixed-weapons.636277) [excerpt, opinion]; another player finds the outer two of the three upper mounts slightly too far apart for hitting single modules with fixed guns [excerpt, opinion; page not identified].
- **Python Mk II**: disputed: worst convergence on a combat ship for slow plasma shots, or no problem at all with short-range scatter guns — [Steam thread](https://steamcommunity.com/app/359320/discussions/0/6015206719895458391) [page, opinion].
- **Imperial Clipper**: the standard example of guns too far apart; almost impossible with fixed guns; owners put turrets on it, whose upper mounts see all around — [Frontier forum](https://forums.frontier.co.uk/goto/post?id=8532630) [excerpt, opinion], [Steam thread](https://steamcommunity.com/app/359320/discussions/0/142261352663102917/) [page, opinion]. It is loved all the same, for looks and speed (same Steam thread).
- **Turrets and sight**: the Freelancer's rear turret is hindered by a hump in front of it — [Freelancer](https://starcitizen.tools/Freelancer) [page]. CCP refused bulk on two Minmatar ships because it would have blocked lines of fire — [Rupture](https://eveonline.com/article/iconic-ships-reimagined-the-minmatar-rupture) [page].
- **Price of easy aiming**: a turning mount takes a gun one size smaller — [CIG, Weapon Hardpoints](https://starcitizen.tools/Comm-Link:The_Shipyard_-_Weapon_Hardpoints) [page]; a manned turret loses one size more — [CIG, Weapon Mount Updates](https://robertsspaceindustries.com/comm-link/transmission/14570-Design-Weapons-Mount-Updates) [page].
- **Built for one large gun**: in Dreadnought's Artillery Cruiser everything is arranged around the gun — [80 Level](https://80.lv/articles/michael-oberschneider-dreadnought-space-design) [page]. Fractured Space points the hull like an arrowhead at the nose where the fire comes from — [PCGamesN](https://www.pcgamesn.com/fractured-space/fractured-space-ship-design) [page].

**How large guns are**
- A size 3 gun 3.2 x 0.4 x 1.0 m, 200 kg — [Panther Repeater](https://starcitizen.tools/CF-337_Panther_Repeater) [page]. A size 5 gun 3.6 x 0.7 x 1.6 m, 3750 kg — [Deadbolt V](https://starcitizen.tools/Deadbolt_V_Cannon) [page]. Both pages also give larger "cargo" sizes (4.4 m and 8.8 m) without explaining them.
- CIG's scale as announced years ago: size 1 about 1 m long, size 10 about 40 m — [Weapon Mount Updates](https://robertsspaceindustries.com/comm-link/transmission/14570-Design-Weapons-Mount-Updates) [page].

### Inferences
- Gun against hull: a size 3 gun is about 16 % of a Gladius and 13 % of a Sabre in length; a size 5 about 9 % of a Vanguard (or 23 % by the cargo length). As a rule: main gun 12 to 20 % of the hull on light and medium ships, and on a heavy one a housing of 20 to 30 %, or it does not read as its reason to be.
- Fixed guns: keep pairs within about 10 m of each other (the smallest targets in our game decide), or converge them on the target's distance. Wide pairs suit seeking, turning or scattering weapons: say so by the shape of the mount.
- Put slow, large shots nearest to the centre line; they forgive offset least. A gun far below the line of sight needs its own aiming mark.
- Each mount deserves a named strength and a blind side: back = free upwards, blind below; belly = the reverse, and unseen by the pilot. A mix lets a pilot choose how to roll in.
- One flaw per ship is good: the Clipper shows that beauty and speed carry a bad gun layout, as long as the ship has another job.

### Gaps
- No positions in metres or angles of convergence from any source. A community tool, Elite Dangerous Ship Anatomy, and pictures on each ship's wiki page are said to have them — [Steam](https://steamcommunity.com/app/359320/discussions/0/537714352002729368) [page]; not readable here.
- "Python (first version)": nothing found on its placement.

## What artists say: silhouette, shape language, forms, function, detail, wear

### Takeaway
All agree on the order: role, then outline and proportion from every side in rough 3D, then large, middle and small parts, and detail last and only where it does something. Manufacturers are kept apart by a short written style guide.

### Cited Findings

**Silhouette and role**
- Homeworld (Rob Cunningham): an outline that can be recognised from every angle, because the camera goes everywhere; ships were treated as the game's characters — [GOG interview](https://gog.com/forum/general/interview_homeworlds_rob_cunningham_18367) [page].
- Fractured Space (Alex Clarke, lead artist): the outline must say exactly what the ship is going to do; large shapes first, then broken into smaller ones, which decides where the scale details go — [PCGamesN](https://www.pcgamesn.com/fractured-space/fractured-space-ship-design) [page].
- Josh Atack (concept artist, introduced by Frontier as one of Elite's): think of all distances and directions; rounded reads as safe and suits passenger craft, wings suggest agility; ask whether the owner is rich or poor, the ship new or battered; judge sketches in their surroundings and beside the other ships — [Creative Bloq](https://www.creativebloq.com/sci-fi/video-game-spaceship-design-21619331) [page].
- Arne Niklas Jansson (Android Arts, one artist's essay): one feature dominates and the rest is scaled down around it; detail never disturbs the outline; show guns openly and make muzzles different from sensors; the cockpit must be found at once; direction of flight must be clear; a good design falls apart when a key part is moved — [Android Arts](https://androidarts.com/spaceships/spaceship_design.htm) [page; the author's name is from my memory].
- A film concept artist says the same: outline and proportions before any idea or decoration — [Creative Bloq or Gizmodo, through a search](https://gizmodo.com/jupiter-ascendings-spaceship-designs-are-even-cooler-th-1684331706) [excerpt].

**Frontier's way**
- Begins with the role and a chart ("backbone") of all ships by value and effectiveness; then asks what makes the ship desirable; rough 3D blockouts, up to dozens of rounds until it clicks. Example: Chieftain, a cheaper hunter of aliens than the Vulture — [PC Gamer](https://www.pcgamer.com/from-rough-sketch-to-final-model-heres-how-frontier-designs-the-ships-of-elite-dangerous/) [excerpt; the page served only its beginning].
- Modules and mounts are mostly settled before the concept artist starts; volumes for each needed part are placed and the hull is built around them (Krait Mk II stream) — [Frontier forum](https://forums.frontier.co.uk/threads/discovery-scanner-5-crafting-the-krait-mkii-with-jordan-clarry-and-pawel-ptaszynski.515445/) [excerpt].
- For the classics the line models of the old games were the blueprint of the outline — [Frontier forum, John Kelly](https://forums.frontier.co.uk/goto/post?id=150306) [excerpt].

**Shape language per manufacturer**
- CIG: style guides with history, technical ability, shape language and usual materials of each maker (Matthew Johns) — [80 Level](https://80.lv/articles/secrets-of-industrial-design-in-games) [page].
- Dreadnought: three makers kept apart by reference, edge, colour of hull, **colour of manoeuvring jets and shape of main nozzles** (round, triangular, many small ones) — [80 Level](https://80.lv/articles/michael-oberschneider-dreadnought-space-design) [page].
- Fractured Space: NASA cylinders; brutalist cubes with open structure, from oil rigs; naval shells — [Creative Bloq](https://www.creativebloq.com/how-to/modelling-a-spaceship-for-gameplay-design), [PCGamesN](https://www.pcgamesn.com/fractured-space/fractured-space-ship-design) [pages].
- EVE: Minmatar show how they are built, plates with gaps, hollow bulk that looks heavy and still light; Caldari closed and uniform; Gallente solid. Failure told openly: too many merged shapes made the new Rupture a busy Caldari ship; flat sides became monolithic until gun covers were tilted — [CCP, Rupture](https://eveonline.com/article/iconic-ships-reimagined-the-minmatar-rupture) [page].
- X4: players miss the clear outlines per people of X3 and call some ships a mix of cubes and prisms — [Egosoft forum](https://forum.egosoft.com/viewtopic.php?p=4763775) [excerpt, opinion].

**Function and believable parts**
- CIG checks landing gear, thrusters, cockpit, distances of controls and weapon places on the rough 3D concept, while it can still change; units that did not match once made a door the pilot did not fit through — [CIG pipeline 2014](https://robertsspaceindustries.com/en/comm-link/transmission/14244-How-Ideas-Take-Flight-The-Star-Citizen-Ship-Pipeline) [page].
- Seats and gear of the Gladiator were animated early to prove that they fold into the hull — [80 Level](https://80.lv/articles/secrets-of-industrial-design-in-games) [page].
- Oversized engines keep a large ship light and fast in the eye — [CCP, Rupture](https://eveonline.com/article/iconic-ships-reimagined-the-minmatar-rupture) [page].

**Detail, colour, wear**
- Split lines on large metal areas to suggest panels; seams, hatches and vents placed after real references — [80 Level](https://80.lv/articles/secrets-of-industrial-design-in-games) [page].
- Homeworld: simple forms and bold colour schemes, after Peter Elson, Chris Foss, John Harris; fine detail that does not repeat, after Masamune Shirow — [GOG interview](https://gog.com/forum/general/interview_homeworlds_rob_cunningham_18367) [page].
- Mistake to avoid: hulls covered evenly with random bumps — [Android Arts](https://androidarts.com/spaceships/spaceship_design.htm) [page].

### Inferences
- A test that needs no card and no eyes: render each ship as a black shape from six sides at 40 pixels length and compare outlines by overlap; any two of the family that overlap by more than about 80 % from two or more sides are too alike.
- Write one line per ship before building: "a ... that ...", its dominant feature, its one flaw.
- Detail in clusters at joints that work (mounts, gear doors, engine roots, hatches), with large calm plates between; wear follows use: soot at muzzles and nozzles, scuffs at steps and gear, never even.

### Gaps
- No GDC talk on player spaceships was found that could be read. Nothing read on ratios of large, middle and small forms.

## How size is conveyed

### Takeaway
By things whose size everybody knows (windows, airlocks, a person) and by a cockpit that keeps its true size while the hull grows. Elite's weak point, by its players' account, is that all cockpits look alike in scale.

### Cited Findings
- Window lights, small stores, airlocks, landing pads; put a figure of 1.8 m beside the ship while modelling — [Creative Bloq](https://www.creativebloq.com/how-to/modelling-a-spaceship-for-gameplay-design) [page]. Windows and bridges borrowed from skyscrapers work even when unrealistic — [PCGamesN](https://www.pcgamesn.com/fractured-space/fractured-space-ship-design) [page].
- Homeworld: logic, painted markings and industrial detail made ships look right beside each other — [GOG interview](https://gog.com/forum/general/interview_homeworlds_rob_cunningham_18367) [page].
- Elite's players: large ships have glass with the proportions of a small craft's; few cues; without movement on a flat screen no feeling of size; others disagree and measured that the scale is true — [Frontier forum](https://forums.frontier.co.uk/goto/post?id=6789144) [excerpts, opinion]. Many are surprised that an Eagle is as long as a small airliner — [Steam](https://steamcommunity.com/app/359320/discussions/0/451850849187032741) [page, opinion].

### Inferences
- Constants for all ships: pilot 1.8 m, seat opening 0.8 to 1.0 m, hatch 0.9 x 2 m, ladder rungs 0.3 m, letters of warnings 5 to 10 cm, plates that one or two people could carry on light ships (up to 1.5 m), craned plates on heavy ones (3 to 6 m).
- On a 15 to 20 m ship the canopy is 15 to 20 % of the length, on a 60 to 70 m ship 4 to 6 %. That alone sorts the family by size.
- Moving parts take longer the larger they are: gun doors about 0.4 s light, 0.8 s medium, 1.5 s heavy.

### Gaps
- Railings, landing gear and speed of moving parts as cues: no source found that says so; the numbers above are my proposals.

## Starter ship, heavy fighter: how they feel

### Takeaway
The Sidewinder is loved because it is nimble, honest and small, not because it is good. Weight in heavy ships is made by turn rate, slow onset, sound and what one sees of the hull.

### Cited Findings
- PCGamesN: old hands keep a place in their heart for the Sidewinder though it is good at nothing — [PCGamesN](https://pcgamesn.com/elite-dangerous/elite-dangerous-guide-beginner-tips-new-players) [excerpt, opinion]. PC Gamer: robust, reliable, very agile; weak hull, slow — [PC Gamer](https://pcgamer.com/pc-gamings-coolest-spaceships) [page, opinion]. It lands where nothing else can — [Medium](https://medium.com/outpost2/why-exobiologists-should-get-a-sidewinder-9a47bf17500e) [excerpt, opinion].
- In numbers it turns better (42 deg/s) than the Viper, Cobra and all medium ships of the table above, and has only 2 small guns — [coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/ships).
- Its engine sound was the prototype for all others in Elite; engine sound must answer each movement, or flying feels bodiless (Joe Hogan) — [Elite community site](https://community.elitedangerous.com/en/node/299) [excerpt].
- One reviewer's ears [opinion]: Vulture: bass thrum, raspy manoeuvring jets, boost as a roar with metallic twangs and ticking; Fer-de-Lance: soft dull rumble, boost as a whine rising into a roar — [INN Vulture](https://imperium.news/?p=5061), [INN Fer-de-Lance](https://imperium.news/?p=5036) [pages].
- CIG lets the stick set the turn rate directly, independent of the moment of inertia, and gives ships of equal mass a character of their own, as cars have — [CIG, Flight Model](https://robertsspaceindustries.com/comm-link/transmission/13951-Flight-Model-And-Input-Controls) [excerpt].
- A camera fixed rigidly to the ship makes any flight feel bad; some lag helps — [why485, smoothing demo](https://why485.itch.io/smoothdamp-example) [excerpt, a developer's opinion].

### Inferences
- Poor but likeable = poor in guns, plates, finish and instruments; never poor in control. Signs of cheapness that charm: patched panel of another colour, a rattle at full thrust, one display that flickers at first, bare metal where paint is worn, a seat too near the glass.
- Strong before the first shot: gun housings in sight, thick frame, deep slow engine onset (0.3 to 0.5 s to full), slight nod of the camera at thrust, guns that lock with a felt blow, small ships' shots that only tick on the hull.

### Gaps
- No developer's text on cockpit frame, shake or camera per class was found; the figures in the inferences are proposals.

## Building many ships efficiently

### Takeaway
One hull with variants, common cockpit and mechanical pieces per maker, and tiling materials with trims instead of a unique picture per ship. Hours per ship are nowhere stated reliably.

### Cited Findings
- CIG: shared parts such as a cockpit across a series as single pieces, so that one change reaches five variants; before that the same change was made five times. Hull cut early into pieces that break separately, so several people can work at once. Sometimes more than 16 rough sketches per ship — [CIG pipeline 2014](https://robertsspaceindustries.com/en/comm-link/transmission/14244-How-Ideas-Take-Flight-The-Star-Citizen-Ship-Pipeline) [page].
- Gladiator: one master material with about 25 parts (tiling metals, glass, lights, decals), trims that tile in one direction, about 512 pixels per metre outside, decals with depth for seams and vents, painted vertex colours for damage — [80 Level](https://80.lv/articles/secrets-of-industrial-design-in-games) [page].
- Everspace 2: 144 wing types, combined with cockpits, bodies and drives over four tiers per class — [GOG interview](https://www.gog.com/news/gog_interview_learn_more_about_the_awesome_everspace_2_straight_from_its_creators) [page]; concept work was mostly 3D blocking because of the modules — [ArtStation, Medium Fighters](https://tec.artstation.com/projects/lDYndk) [excerpt].
- Fractured Space starts by kitbashing existing modules, which keeps scale and style; sister ships share outline and proportions — [Creative Bloq](https://www.creativebloq.com/how-to/modelling-a-spaceship-for-gameplay-design) [page].
- EVE: shared texture sheets repacked so that a faction's variant needs one new small texture — [CCP art blog 2010](https://community.eveonline.com/news/dev-blogs/art-blog-improvement-of-textures-and-a-new-scorpion-model/) [excerpt].

### Inferences
- For models by script: a kit per maker (canopy family, nozzle, manoeuvring jet block, gear leg, gun door, hatch, vent, edge trim, decals), and a hull as few drawn cross-sections. 2 to 3 makers for 6 to 10 ships, each with 2 to 4 hulls, so that a maker is recognised by its nozzle and canopy and a ship by its outline.
- Variants may change the job, not only the paint; but two ships that a player meets as enemies should not share an outline.

### Gaps
- Effort per ship: no figure found that could be cited.

## Transports

### Takeaway
A transport is told by a box one can read as a hold, by weak guns and by slowness; its defence is a turret behind or speed.

### Cited Findings
- Freelancer: 38 x 23.5 x 9.5 m, 219 t, 66 units of cargo, 4 x S3 in two side turrets the pilot fires, a manned turret behind over the cargo door; ramp at the rear; blamed for narrow glass and a blind turret — [Freelancer](https://starcitizen.tools/Freelancer) [page].
- Type-6: 2 small guns, 155 t; Type-7: 4 small guns, 22 deg/s — [coriolis-data](https://github.com/EDCD/coriolis-data/tree/master/ships).
- Even the makers' combat ship can share parts with a freighter: the Chieftain has elements of the Type-9 — [PC Gamer](https://pcgamer.com/from-rough-sketch-to-final-model-heres-how-frontier-designs-the-ships-of-elite-dangerous) [page].

### Inferences
- Large door, visible container size and a ramp say "cargo" faster than any marking. One small transport that is nearly a fighter (speed) and one true box (turret) differ enough.

### Gaps
- Little searched: transports came second in the assignment.

## Which ships players name as best looking or most iconic

### Takeaway
No reliable vote was found. Named often: Imperial Clipper, Cobra Mk III, Asp Explorer, Python, Fer-de-Lance. Reasons fall into two camps: elegant, and honest working machine.

### Cited Findings (all opinion, small numbers)
- Python and Asp Explorer for looking functional — [Frontier forum](https://forums.frontier.co.uk/threads/what-do-you-think-of-the-ships-design.100570/latest) [excerpt; exact thread uncertain]. Cobra as the trademark of the series — [Frontier forum](https://forums.frontier.co.uk/goto/post?id=3654973) [excerpt; exact thread uncertain].
- Clipper: lines, glow, agility; popular in spite of its guns — [Steam](https://steamcommunity.com/app/359320/discussions/0/142261352663102917/) [page]. Clipper and Orca called beautiful; Sidewinder, Cobra and Fer-de-Lance blamed as cheese wedges, others defend them — [Steam](https://steamcommunity.com/app/359320/discussions/0/611702631234149999) [page].
- Fer-de-Lance: an armed yacht, sleek and expensive; Vulture: much gunship in a small package — [INN](https://imperium.news/?p=5036), [INN](https://imperium.news/?p=5061) [pages].
- Star Citizen's yearly vote is mostly won by large ships (Caterpillar 2949, Polaris 2955, Perseus 2956) — [Ship Showdown](https://starcitizen.tools/Ship_Showdown), [The Impound](https://theimpound.com/blogs/star-citizen-news/this-week-in-star-citizen-september-7-2026) [excerpts], so it says little about fighters.

### Inferences
- "Wedge" is the family resemblance of Elite and also its most common blame: three wedges in one family are two too many.

### Gaps
- No counted poll on looks with reasons.

## Read on 2026-12-30 in a real browser, after programs had been refused
- **Frontier's way**, [PC Gamer, 7 May 2018](https://www.pcgamer.com/from-rough-sketch-to-final-model-heres-how-frontier-designs-the-ships-of-elite-dangerous/) [page]: a chart of all ships by worth and strength (the backbone) shows the free place; one role is favoured at the cost of others; then what makes one want it, then trade-offs. The Chieftain has smaller guns than its rivals since it is meant to stay behind them, its armour is good because it looks tough, its shield is weaker. Steps: rough shapes without texture, dozens of rounds until the front has a character (here: a rhino), paint over them, parts of kits stuck on to judge detail, the cockpit tried in the game as early as the hull, struts kept thin, then the final mesh. After a test by players its thrusters were tightened because it slid too much.
- **Where guns sit**, Elite's wiki [pages]: [Vulture](https://elite-dangerous.fandom.com/wiki/Vulture), two large above and behind the cockpit, half way down the hull. [Krait Mk II](https://elite-dangerous.fandom.com/wiki/Krait_Mk_II), three large in a triangle on the back, two medium below the foremost points beside the cockpit, in the pilot's sight. [Python](https://elite-dangerous.fandom.com/wiki/Python), two large beside the spine, two medium behind the cockpit, one large below the nose. [Chieftain](https://elite-dangerous.fandom.com/wiki/Alliance_Chieftain), two large and one medium on the middle line, everything but the medium one above the cockpit. [Mamba](https://elite-dangerous.fandom.com/wiki/Mamba), all on the back: two small ahead of the cockpit, two large beside it, the huge one behind it. [Fer-de-Lance](https://elite-dangerous.fandom.com/wiki/Fer-de-Lance), two medium on the nose, two at the sides half way, the huge one in the middle of the belly. [Asp Explorer](https://elite-dangerous.fandom.com/wiki/Asp_Explorer): what small guns below the cockpit shoot at is hidden from the pilot by the floor.
- **From the seat**, [a player's review of the Vulture](https://forums.frontier.co.uk/threads/core-dynamics-vulture-a-dave-angel-review.132267) [page, opinion]: the housings of the guns reach past the glass; it judders when the throttle opens; dull as bought, a machine once fitted; able to fire nearly without a pause where a Viper with the same damage has to wait; easy enough to teach bad habits.
- **Guns that do not meet**, [forum](https://forums.frontier.co.uk/threads/improving-bad-convergence-hardpoints-for-fixed-weapons.636277) [page, opinion]: the wish that comes up most is guns that meet at the distance of the target. Ours can do that by themselves.
