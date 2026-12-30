# Light, medium and heavy in the pilot's own hands (deep study 2)

2026-12-30. FreeSpace 2 (with a long part on its large ships), Armored Core VI and Titanfall 2, War Thunder, Nuclear Option; then what it means for us. Not repeated: the ship table of FreeSpace and the EVE Valkyrie notes (`0_read_in_the_browser.md`), `1_pilots.md`, `4_balance_and_neighbours.md`, the first draft on ships.

**Marks.** [page] page read through a tool that summarises, so wording and small numbers may be off. [text] raw text read. [excerpt] only a search tool's summary; check before building on it. [source] program code of FreeSpace Open, the open successor of the 1999 program: probably close to the original, but it has been changed since. (opinion), (dev), (calc) = worked out here from the figures beside it. *Ours* = my reasoning, no source.

## 1. FreeSpace 2: three kinds of craft

### Takeaway
The classes differ less by how they fly than by **what they are sent to kill and how long they must hold still for it**: an interceptor chases bombs and bombers against a clock, an assault fighter chooses between two guns and spends missiles, a bomber flies straight for half a minute and is helpless meanwhile.

### Cited findings

**Guns, per barrel.** Damage, energy and pause from Tim Wuyts' walkthrough [text] ([index](https://coregamers.com/walkthrough/freespace-2-34), e.g. [Subach](https://coregamers.com/walkthrough/freespace-2-44), [Circe](https://coregamers.com/walkthrough/freespace-2-36), [Maxim](https://coregamers.com/walkthrough/freespace-2-39), [Kayser](https://coregamers.com/walkthrough/freespace-2-37)); per second (calc).

| Gun | hull / shield / parts, each shot | pause | hull per s | shield per s | energy per s | range | for |
|---|---|---|---|---|---|---|---|
| Subach (first gun) | 13.5 / 10.5 / 4.5 | 0.20 s | 68 | 53 | 1.0 | 900 m | always; nearly free |
| Prometheus R | 19.8 / 14.4 / 6.3 | 0.45 | 44 | 32 | 1.3 | 900 | hull |
| Prometheus S | 27 / 30 / 10.5 | 0.35 | 77 | 86 | 2.9 | 1500 | all-round |
| Kayser | 28 / 25 / 9.8 | 0.25 | 112 | 101 | 4.8 | 975 | best and thirsty |
| Circe | 0 / 45 / 0 | 0.40 | 0 | 113 | 2.5 | 1350 | shields only |
| Maxim | 26 / 4 / 20 | 0.15 | 173 | 27 | 6.7 | 3600 | hull and parts; shakes the ship |
| Akheton | 0 / 15 / 30 | 0.35 | 0 | 43 | 4.6 | 750 | parts, without killing |

- **Not every ship may carry every gun**: Perseus, Myrmidon, Pegasus and Loki cannot take the Circe; the Perseus cannot take the Maxim either, Hercules II, Erinyes and Ares take both [text] ([Circe](https://coregamers.com/walkthrough/freespace-2-36), [Perseus](https://coregamers.com/walkthrough/freespace-2-25), [Hercules II](https://coregamers.com/walkthrough/freespace-2-21)). So the pair "one for shields, one for hull" is a right of heavier fighters (and of the Ulysses).
- **What linking costs**: with two banks linked, the pause between shots is multiplied by 1.5 (by 1 + 0.5 for each further bank) [source] ([ship.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/ship/ship.cpp)). So two equal banks give 1.33 times the damage for 1.33 times the energy, and twice the weight of one salvo (calc).
- **Switching pays, a little** (calc, two barrels a bank, all hits, on a Hercules II with shield 610 and hull 275): Circe, then Maxim 3.5 s; both linked all the time 4.5 s.
- Advice in the walkthrough: both guns together for most damage, one alone when energy runs low; pair a thirsty gun with the Subach and fall back on it while the store fills; do not fiddle with the energy sliders all the time; break the shield with guns, finish with a missile [page, opinion] ([tactics](https://coregamers.com/walkthrough/freespace-2-33)).
- **Energy**: twelve units shared by guns, shields and engines. Engines at zero fly at half speed, at a third normally, at full at the "overclocked" speed [source] ([hudets.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/hud/hudets.cpp)); for the Perseus 80 to 100 m/s, a quarter more.
- **Damaged parts have thresholds, not only a bar**: engines below 50 % slow the ship, below 30 % it cannot jump; the weapons part below 70 % makes guns fail now and then, below 20 % always; sensors below 20 % cannot target; communications below 30 % send no messages [source] ([subsysdamage.h](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/ship/subsysdamage.h)).

**Second by second** (put together from the walkthrough, the "Let's Play" and the figures; the order is mine)
- *Interceptor* (Perseus, 140 m/s with afterburner, 265 hull, 350 shield): hears "bombers", turns away from the fighters, burns towards them, shoots **the bomb first, then the bomber**. The walkthrough repeats that order in at least eight missions [text] ([missions 11-15](https://coregamers.com/walkthrough/freespace-2-5), [36-40](https://coregamers.com/walkthrough/freespace-2-11)). Bombs crawl at 65 to 95 m/s ([Helios](https://coregamers.com/walkthrough/freespace-2-48), [Cyclops](https://coregamers.com/walkthrough/freespace-2-45)), so a bomb dropped at 1 km leaves 10 to 15 s to catch it (calc).
- *Heavy assault* (Hercules II, 55 m/s, 120 with afterburner; room for missiles 80/100 against the Perseus' 40/40): opens with a swarm or a long shot (Trebuchet: 5040 m, 350 damage, 6 s between shots), strips the shield, changes gun, finishes. It cannot follow: one player notes enemies at 104 m/s against his practical 56 [page] ([LP, part 4](https://lparchive.org/Freespace-2/Update%204/)).
- *Bomber*: power out of the guns into shields and engines, wingmen take the fighters; slows down to lock, which goes best from afar; burns to full speed; drops two at once; breaks away hard from the blast; looks back to see what it did; calls the supply ship [page] ([LP, Bearbaiting](https://lparchive.org/Freespace-2/Update%2023/), [LP, Ravana](https://lparchive.org/Freespace-2/Update%207/)).

**How a bomber gets through**
- Cyclops: 2000 damage to hull but 40 to shields, 95 m/s, 20 s between shots. Helios: 6800, 65 m/s, 30 s [text] (links above). Drop at about 500 m: farther away the bomb is shot down, closer the blast hits you [text, opinion] ([walkthrough](https://coregamers.com/walkthrough/freespace-2-5)); flak "neutralises" bombs dropped too far off [page] (LP, Ravana).
- The run from 2000 to 500 m at 50 m/s takes 30 s, the Helios 8 s more (calc). An interceptor covers 2 km in 14 s. That gap is the whole drama, and why escorts matter.
- Bombers are thick (Ursa 550 hull, 850 shield, 5 guns and a turret) yet "not a real threat" to a single fighter [page, opinion] (tactics page).

**Praised and blamed**
- Praised: beams and large ships, no ship type locked behind one weapon, fighters and bombers in balance ([Escapist reader's review, 24 Sep 2009](https://forums.escapistmagazine.com/threads/freespace-2-retrospective.30308/), opinion); choosing single guns and parts as targets, clear display ([PC Gamer](https://www.pcgamer.com/freespace-2-review-january-2000-us-edition)); confidence and variety of missions ([M. Rorie, posted 16 Nov 2005](https://forum.egosoft.com/viewtopic.php?t=102204)).
- Blamed: wingmen (evade badly, forget their torpedoes), new ships that hardly differ from old ones (Boanerges and Ursa, Hercules II and I), forced loadouts (same Escapist review). A slow bomber mission against a ship that cannot move: "a fairly boring mission" [page, opinion] (LP, Ravana).

### Inferences
- A heavy ship's two banks are a *decision* only if one gun is really bad at something (Circe 0 to hull, Maxim 27 to shields). Guns that are 20 % better at something ask nothing of the hands.
- Linking at 1.33 instead of 2 keeps the single gun alive and makes the linked salvo the choice for the short window. We could use exactly that.

### Gaps
- Lock times in seconds and turning rates were on no readable page. How often good players really switch guns: nothing measured, only advice.

## 2. How FreeSpace 2 makes its large ships feel huge

### Takeaway
Size is told by **time and by helplessness, not by polygons**: long seconds of flying along a hull, weapons that are not meant for you and are announced before they fire, and one or two parts of the giant that *you* can take away, whose absence is seen in the next battle. And its "huge" battles are small: about a dozen enemies at a time, sent in waves.

### Cited findings

**Sizes** (times calc: FreeSpace interceptor at 80 m/s, ours at 180)

| Ship | length | times a 17 m fighter | to fly along it, there | the same length for us |
|---|---|---|---|---|
| fighter / heavy bomber | 14-20 / 34-41 m [text] | 1 / 2 | | |
| cruiser Fenris | 260 m [excerpt] ([StrategyWiki](https://strategywiki.org/wiki/Descent:_FreeSpace_-_The_Great_War/Galactic_Terran_Alliance_Spacecraft)) | 15 | 3 s | 1.4 s |
| corvette Deimos | 717 m, 80,000 hull [excerpt, from the page of a [fan variant](https://wiki.hard-light.net/index.php/GTDr_Amazon_Adv._VIII-D): check] | 42 | 9 s | 4 s |
| destroyer Hecate | 2174 m, 100,000 hull [excerpt] ([wiki](https://wiki.hard-light.net/index.php/Hecate)) | 128 | 27 s | 12 s |
| juggernaut Sathanas | 5978 m, 1,000,000 [excerpt] ([wiki](https://wiki.hard-light.net/index.php/Sath)) | 350 | 75 s | 33 s |
| Colossus | 6166 m, 1,000,000, 25 m/s [excerpt] ([wiki](https://wiki.hard-light.net/index.php/Colossus)) | 360 | 77 s | 34 s |

- Of the Orion only fan versions turned up (2.0 to 3.0 km). Volition wanted ships "many times larger than fighter crafts" [page] ([Wikipedia](https://en.wikipedia.org/wiki/FreeSpace_2)).

**Beams between large ships**
- Terran heavy beam (BFGreen): range 4000 m, burns 4 s, 41,800 damage, 35 s to recharge. Shivan (BFRed): burns 7 s, 80,850, sustained 8,085 a second, so about 10 s between shots [excerpt] ([BFGreen](https://wiki.hard-light.net/index.php/Bfgreen), [BFRed](https://wiki.hard-light.net/index.php/BFRed)). A fighter has 400 to 1,100 in all: one such beam is worth 40 to 200 fighters; a Hecate stands two to three shots (calc).
- **Announced three times.** By radio: in the very first mission a destroyer demands surrender, warns once more, reports its cannons charging, and all are told to stand clear; the beam seems to stall on the hull, then goes through [page] ([LP, part 1](https://lparchive.org/Freespace-2/Update%201/)). By light and sound: each beam has a *warm-up* with a sound of its own at the cannon and a growing glow, then the shot, then a *warm-down* [source] ([beam.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/weapon/beam.cpp)). Its length in seconds was not found.
- The largest guns are marked for large targets only and do not aim at fighters [source] ([aiturret.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/ai/aiturret.cpp)). One dies in them by being in the way.
- Mission makers hold beams back by script and let them loose at a chosen moment (`beam-free`, `beam-lock`, `beam-protect-ship`) [source] ([sexp.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/parse/sexp.cpp)). The great shot is staged.

**Beams and flak against fighters**
- Anti-fighter beams: range about 1500 m, a pulse every 5 s, up to three shots within 2 to 3 s, far weaker than the great ones [excerpt] ([weak Shivan AAA](https://wiki.hard-light.net/index.php/S-AAA-Weak)). Damage of the normal ones: not found.
- They cannot be dodged by flying well once they burn; what helps is distance, the hull's blind side, or killing the turret first. *My reading*; players agree that such a ship is "too dangerous to approach" (LP, part 4), and one loves being caught by them ([Bowak, 21 Nov 2005](https://forum.egosoft.com/viewtopic.php?t=102204)); another calls them the single most important thing in the game (ElectricMonk, 16 Nov 2005, same thread).
- Flak bursts near you with a deliberate error, and the error grows by up to 65 % when the ship's *weapons part* is damaged [source] ([flak.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/weapon/flak.cpp)). It rattles rather than kills, but it eats bombs, and one cruiser's flak kept killing a bomber pilot [page] ([LP, King's Gambit](https://lparchive.org/Freespace-2/Update%2017/)).
- **Mercy one does not see**: the number of turrets that may aim at the player at once has a limit by difficulty; an old line in the code reads 3 + level², so 3, 4, 7, 12, 19 (calc). The number of fighters attacking the player is limited too [source] (aiturret.cpp, [ai_profiles.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/ai/ai_profiles.cpp)).

**What a small ship may achieve**
- **Bearbaiting**: the player takes the four forward beam cannons off the Sathanas. Two Helios dropped at full speed from close by kill one cannon; he carries four, so he must call for more while flak and fighters go on [text] ([walkthrough](https://coregamers.com/walkthrough/freespace-2-9)). Flak batteries can be shot first, or left to the escort.
- **It decides the next battle.** In *High Noon* the Colossus meets that same ship. The briefing changes with the number of cannons left. All four gone: hardly a scratch; two left: hurt, down to 93 % in one player's test [page] ([LP, High Noon](https://lparchive.org/Freespace-2/Update%2024/)). By the figures above four such beams deal 32,000 a second and would eat a Colossus in about 31 s; each cannon killed takes a quarter of that away (calc on excerpts).
- Smaller versions: disable a cruiser's forward beam before it reaches the convoy ([LP, part 9](https://lparchive.org/Freespace-2/Update%209/)); take the anti-fighter beam off a cruiser so that the bombers get in ([LP, Their Finest Hour](https://lparchive.org/Freespace-2/Update%2032/)); hold a ship by its engines (below 30 % it cannot jump). Two Helios do 14 % to a Hecate (calc): fighters open doors, they do not kill.
- Always a job for the light one too: bombs in flight can be shot.

**Staging over time**
- **Few at a time.** *Dunkerque* has some 58 enemy craft against 8 friendly ones; one "wing" of 18 comes three by three [page] ([LP](https://lparchive.org/Freespace-2/Update%2031/)). *Clash of the Titans II*: at most 13 at once ([LP](https://lparchive.org/Freespace-2/Update%2033/)). *Endgame*: waves about 30 s apart ([LP](https://lparchive.org/Freespace-2/Update%2018/)).
- **Arrivals**: a jump opens for 2 s before the ship moves through it [source] ([shipfx.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/ship/shipfx.cpp)), so one turns one's head in time.
- **Radio counts**: the Bastion's approach is called at about five minutes, 4500 m, 3000 m, 60 s, 30 s (Clash II).
- **Goals change**: escort, ambush, a cruiser, a blockade, and then the Colossus drops out of nowhere and ends the argument (LP, part 9).
- **Retreat and losses that stay**: the headquarters is lost whatever one does, and the player saves the people in it (Dunkerque); the Colossus refuses to leave and dies so that another ship gets through, whatever the player does (Finest Hour; [walkthrough](https://coregamers.com/walkthrough/freespace-2-11)). In *Apocalypse* one starts with the hull and ammunition one has left, is ordered out while the sun is about to burst, and may stay too long; two endings [page] ([LP](https://lparchive.org/Freespace-2/Update%2034/)).

**Named as unforgettable** (few voices, opinion)
- *Apocalypse*, a favourite: action without a pause, and the clock (LP). The Sathanas in the fog with arms far larger than one's fighter (dj.illingworth, 16 Nov 2005, Egosoft thread). Missions where all goes wrong and one holds out until help comes (same). The death of the largest ships with a blue halo, and the undercover missions as a rebel (PC Gamer, 2021 [excerpt], [copy](https://www.pressreader.com/usa/pc-gamer-us/20210518/281685437725724)). Battles as near to a naval battle of World War II as any game had come (PC Gamer, 2000).
- Against it: High Noon after a perfect Bearbaiting is a snooze (LP).

**The nebula**
- It hides the giant: one never sees all of the Sathanas at once, "which adds to the sense of scale". The player creeps to 150 m of a 6 km ship and holds still about 5 s for each of four scans; it ignores him until he fires [page] ([LP, A Monster in the Mist](https://lparchive.org/Freespace-2/Update%2020/)).
- Sensors reach less far, enemies come out of the fog at close range ([LP, part 5](https://lparchive.org/Freespace-2/Update%205/)); reviewers: tense, some dizzy (Wikipedia).
- In today's code a thing 1000 m away keeps about 0.5 % of its contrast, engines are visible 1.5 times and beams at least 4 times as far as hulls [source] ([neb.cpp](https://github.com/scp-fs2open/fs2open.github.com/blob/master/code/nebula/neb.cpp); I read the factors as distances). So first one sees the *shot*, then the ship.
- The price: one LP author complains that he sees none of the action and is tired of it.

**A warning from its own mission makers**: the "Battle of Endor syndrome" (Zarathud, 1998): in fleets thrown together the player has little influence, and any small mistake shows [excerpt] ([wiki](https://wiki.hard-light.net/index.php/FRED_and_the_Battle_of_Endor_Syndrome)). The same page notes that such ships barely hurt each other compared with what the player does.

### Inferences
- **Our speed makes ships small.** At 180 m/s a 150 m corvette is gone in under a second, a FreeSpace corvette in 4 s. For the same feeling a ship needs 2.3 times the length, or something that slows the player near it: a trench between turrets, a job that asks for slow flight, flak that punishes boost. Our stations have speed limits already; hulls under fire could have a reason of the same kind.
- The strongest trick is cheap: *a weapon that is not meant for you*. It needs light, sound, a warning and one line of radio, no new enemy.

### Five rules for a battle of large ships around one player

1. **Announce, charge, fire, silence.** Radio warning, 3 s of glow and rising sound, a beam of 4 s, a long pause (30 s). Never aimed at the player. *Light*: flies through the gap; *medium*: uses the pause; *heavy*: sits in the shadow of its own ship. **Test**: our two corvettes shoot at each other with one long lamp and a sound; ask a player to draw where the danger was. Count deaths by beam: more than one in ten battles is too many.
2. **One part that the player takes away, and everybody sees it gone.** Beam, flak, shield generator, engines. *Light*: shoots torpedoes and small turrets; *medium*: flak and generator; *heavy*: the main gun, with torpedoes at 500 m. **Test** (`check_fight`, two equal corvettes): without a player 50 : 50; with one main gun taken off at 60 s his side should win 75 to 85 %. Nearer 50, he does not matter; at 100 the duel is scenery.
3. **Never more than twelve to fourteen small enemies at once, and at most four or five on the player.** Waves every 30 to 40 s, announced, arriving in pairs or threes through a door of light that opens 2 s before. **Test**: 40 enemies as three waves against all at once; compare survival, frame time, and how many ships a player believes he saw.
4. **The first exchange turns the goal round.** Three acts of 90 to 120 s: a clear task; a large arrival that makes it impossible; hold, disable or leave. Something is lost for good (a ship with a name, a station's dock) and something can be saved. **Test**: a script on the corvette battle we have; afterwards ask "what was your job?" at the end of each act. If the player cannot say, the radio has failed.
5. **Show the giant in pieces and slowly.** First its light through dust or behind a rock, then a flank that takes at least 10 s to pass, at last the whole. *Light*: 150 m along the hull; *medium*: the turrets' belt; *heavy*: the long straight run. **Test**: film the same approach at 180 m/s in clear space, and with dust that takes most contrast at 1 km plus a job at 60 m/s along the hull; ask for the ship's length. The larger guess wins.

### Gaps
- Warm-up time of beams, damage of flak and of normal anti-fighter beams, lengths of Orion, Sobek, Ravana: only on wiki pages that refuse programs. No statement by the makers on how they staged battles was found. "Unforgettable" rests on perhaps five voices.

## 3. Armored Core VI and Titanfall 2

### Takeaway
Armored Core gives the heavy a *right* (heavy guns without stopping) and later had to charge for it. Titanfall gives each weight **another way to survive**, and pays the big moment for being hit as well as for hitting.

### Cited findings: Armored Core VI
- **Stagger.** Every hit has a short *impact* that fades and an *accumulated* part that stays and drains slowly; full bar = helpless and open to extra damage, multiplied by the weapon's "direct hit" value; the player's own is shorter than most enemies' [page] ([DualShockers, 28 Aug 2023](https://www.dualshockers.com/armored-core-6-impact-meter-guide/)). (dev) one weapon to fill, another to cash in ([PlayStation Blog, 21 Aug 2023](https://blog.playstation.com/?p=383443)).
- How long: players say a fixed 2 s, with the bar cleared at 3.5 s [excerpt]; others from a third of a second to 4 s ([thread](https://steamcommunity.com/app/1888160/discussions/0/4036978698783149522/)). Decay: 90 % falls to 45 % within a second, then slowly, and quickly after 5 s without a hit ([RX-3DR, 28 Aug 2023](https://steamcommunity.com/app/1888160/discussions/0/3820795505280359324), opinion). No measured source.
- Complaint: too little damage before, too much during; 1 against 3 should be 1.5 against 2 (stret, same thread).
- **Legs** [page, date of the table unknown] ([Fextralife](https://armoredcore6.wiki.fextralife.com/Legs)): armour 3,400 (light, Kasuar) to 10,040 (tank, Bornemissza), stability 530 to 1,630, load 47,820 to 100,300. Three times the armour and stability, twice the load.
- **Rights**: a tank fires heavy guns without the braced stance and drifts after a quick boost; four legs hover; reverse joints leap; two legs have nothing special ([Samurai Gamers](https://samurai-gamers.com/armored-core-6-fires-of-rubicon/all-leg-units-features)).
- **Overweight** does not cost, it forbids: above the legs' load or the generator's output one cannot start (an upgrade called Weight Control lifts the first). Only the arms may be overloaded, and then aim and recoil suffer. Less weight = quicker recovery of the bar ([stats](https://armoredcore6.wiki.fextralife.com/Stats)).
- **Quick boost has a weight it is made for**: above it, it recovers more slowly. Alula 0.35 s up to 62,400; Buerzel 0.91 s up to 100,600 ([boosters](https://armoredcore6.wiki.fextralife.com/Booster)). A heavy may buy a dodge that carries it, but a slow one.
- **Energy**: unused output refills the store faster; emptying it completely brings a longer wait [excerpt] ([Prima](https://primagames.com/gaming/armored-core-6-all-detailed-ac-stat-and-part-spec-terms-explained)).
- **Repairs.** October 2023: the shotgun and grenade pair cut (figures in `4_balance_and_neighbours.md`). [1.05, 18 Dec 2023](https://www.bandainamcoent.com/news/armored-core-vi-fires-of-rubicon-patch-notes-v-1-05): **tank legs now make a "readying" move before bazookas and grenades**, the fast tank gets less armour and suffers more from weight. [1.06, 6 Feb 2024](https://www.bandainamcoent.com/news/armored-core-vi-fires-of-rubicon-patch-notes-v-1-06): light two-legged and reverse-joint legs get armour and lose weight, the heaviest tank loses armour, stability and speed; missiles fill the bar less; a bug that made a tank's stagger *shorter* is removed. The makers give no reasons.
- After October 2023 players saw medium > light > heavy > medium: on large maps with cover the light one is never caught ([thread, 11 Oct 2023](https://steamcommunity.com/app/1888160/discussions/0/3913123362143391606), opinion).

### Cited findings: Titanfall 2 (players' handbook)

| | health | dodge | defence | walks while shooting |
|---|---|---|---|---|
| Ronin, light ([page](https://titanfall-2-handbook.gitbook.io/titanfall-2-handbook/titan-specific-tech-and-guides/ronin/ronins-arsenal.md)) | 7,500 | 2, each 5 s; out of the world for 1 s every 12.5 s | sword held up: -70 %, without limit, but it cannot shoot | gun reaches 45 m |
| Ion, medium ([page](https://titanfall-2-handbook.gitbook.io/titanfall-2-handbook/titan-specific-tech-and-guides/ion/ions-arsenal.md)) | 10,000 | 1, 6 s | catches shots up to 8 s and throws them back; from *one store* with its laser (55 %) | |
| Legion, heavy ([page](https://titanfall-2-handbook.gitbook.io/titanfall-2-handbook/titan-specific-tech-and-guides/legion/legions-arsenal.md)) | 12,500 | 1, 10 s | shield round the gun, 6 s, then 8 s wait; **it shoots through it** | at 55 % speed; 1,500 a second |
| Scorch, heavy ([page](https://titanfall-2-handbook.gitbook.io/en/scorch/scorchs-arsenal)) | 12,500 | 1, 10 s | heat shield 4 s, 8 s wait; burns whoever is close with 2,000 a second | |

- The core: each bar of 2,500 dealt fills 17.5 %, each bar taken 5 %; damage to an extra shield counts nothing ([handbook](https://titanfall-2-handbook.gitbook.io/en/titan-general/general-titan-mechanics/basics-about-damage-and-hp)). So losing all of one's own health pays 25 % for a heavy, 15 % for a light one (calc). The upgrade "Turbo Engine" gives light and medium one more dodge, heavies a dodge twice as often [excerpt].

### Inferences
- Health differs by 1.7, dodges by four (two in 5 s against one in 10 s), and the *kind* of defence completely: vanish or parry, catch, shoot from behind a shield. That is why three weights stay apart.
- AC VI's lesson on rights: the tank's freedom was kept, but a short visible move was put before the shot. A right without a tell became a dominant build.

### Gaps
- Walking speeds of titans; measured stagger time; makers' reasons.

## 4. War Thunder, and what could replace height (short)

### Takeaway
A pass is: unseen, faster, one short burst, away without looking back. The pleasure is the *plan*; the frustration is a first pass that misses and leaves nothing for a second.

### Cited findings
- **Build**: at least 1 km higher ([guide, 19 Jul 2025](https://wiki.warthunder.com/3446-dive-attack-run-repeat-a-guide-to-boom-and-zoom)); 1.5 to 2 km says a player; 1000 m of dive cost about 250 m for good; he attacks at 860 to 940 km/h, the one who fails at 650 to 750; 50 km/h of difference are underestimated ([forum, May 2025](https://forum.warthunder.com/t/how-you-actually-boom-and-zoom/236727), opinion). A few good hits are enough; shots from too far give one away; keep diving a little after the shot, level out, climb gently (guide).
- **Against it**: turn away so that he has to climb again, each failed dive brings one closer; at high speed he cannot follow a turn; shoot while he leaves; run to friends ([Steam, Aug 2017](https://steamcommunity.com/app/236390/discussions/0/2579854400737500848), opinion).
- **The second pass** excites when the first has cost both something: he has lost height, the other one speed. It is dull or hopeless when a chaser simply keeps up (the same pilot was followed for 9.5 km).
- **Heavy fighters** (Bf 110: poor roll, loses energy quickly, all guns in the middle): against bombers and as escort, first shot from a better place; "turn to engage, not to follow" ([official profile, 4 Dec 2014](https://warthunder.com/en/news/2675--en)).

### Inferences: what replaces height for us (all *ours*)

| Instead of height | How it feels | What it needs |
|---|---|---|
| **A stored burst** (three) | the clearest: a currency one sees and spends on coming *or* going | one burst must always be worth keeping for the way out; raiders must not have as many |
| **Coasting speed** | what the burst has given is kept while one does not steer hard | assist lets speed above the normal fall slowly (4 to 6 s), hard turning eats it, as a turn does in the air |
| **Distance** | time to turn round in peace | raiders lose sight, or tire, beyond 2 to 3 km |
| **Surprise** | engines off, behind a rock, the first shot counts more | raiders need eyes: a cone, noise of engines, a mark "not seen" |
| **Sun at one's back** | a wish from every pilot's book, beautiful | raiders aim worse towards the sun, and *say so* on the radio; else nobody notices |

- **How long is the shot?** From 1200 to 300 m (calc): behind a target, 400 against 180 m/s: 4.1 s; head-on, 400 + 180: 1.6 s; during a burst of 2000 m/s: under half a second. So burst to *arrive*, coast at 350 to 400 to *shoot*, burst to *leave*.
- My choice: burst + coasting first (nearly all is there), surprise next, sun as spice.

### Gaps
- The two older wiki pages on energy fighting refused programs. No measured share of kills by pass or by turning.

## 5. Nuclear Option (short)

### Takeaway
Fifteen craft stay alive because each has a job, and because one battle holds a whole career: poor start, dear jet, loss, poor again.

### Cited findings
- **Craft** (rank, price in millions) [page] ([table](https://nuclearoption.wiki.gg/wiki/Aircraft)): Cricket 0, 11.5, light attack; Compass 1, 22, and Vagrant 1, 29, trainers; Ibis 1, 30, utility helicopter; Chicane 1, 32, attack helicopter; Brawler 2, 36, ground support; Tarantula 2, 118, lifter and gunship; Revoker 3, 65, and Vortex 3, 90, fighters; Ifrit 4, 126; Medusa 4, 145, jamming; Mercator 4, 280, lifter; Darkreach 5, 225, bomber; Alkyon 6, 390; a drone.
- **Score** = square root of a target's price in millions; ranks at 5, 15, 30, 60, 120, 240; one million for each point; **money may buy past the rank**; everybody also gets regular pay; +25 % of the sortie's score for coming back and resupplying ([mechanics](https://nuclearoption.wiki.gg/wiki/Game_Mechanics)).
- **What a loss means** (calc): shooting down an Ifrit pays 11 points, so 11 million; losing one costs 126. One's own jet is worth eleven of the enemy's. The square root also makes cheap targets worthwhile for beginners: a tenth of the price is a third of the points.
- The dear one is spared: "BFG syndrome", hoarded and never used (AdmiralTigerclaw, 17 Jul 2024); Darkreaches seldom seen (28 Jul 2024) ([thread](https://steamcommunity.com/app/2168680/discussions/0/7048779852334171942), opinion).
- **Back to cheap ones?** No evidence that experienced players do. Reasons the wiki gives: it is underrated, sits inside a jet's turning circle, has a cold engine, lands anywhere ([Cricket](https://nuclearoption.wiki.gg/wiki/CI-22_Cricket)). Complaint: only one craft at rank 0 [excerpt].
- **Slow craft are fun by doing something nobody else can** (one author, Aaron Mendoza): the [Medusa](https://www.skywardfm.com/posts/nuclear-option:-meeting-medusa) shoots missiles down with a laser (120 kW from a store of 800 kJ: 6.7 s, calc) that refills faster the faster one flies; the [Tarantula](https://www.skywardfm.com/posts/nuclear-option:-tactical-tarantula) has a cannon at its side, gunners who aim by themselves, and comes home with engines shot out; the [Ibis](https://www.skywardfm.com/posts/nuclear-option:-uh-90-ibis) turns its speed into one hard manoeuvre.

### Gaps
- Whether a jet brought home is paid back; how a loss *feels*: no player's report found.

## 6. Ten seconds in our ships

Everything here is a proposal; the source of each line stands in brackets. Shot = 0.

**Light: "stay behind him"**

| s | hands | because |
|---|---|---|
| -10 to -6 | picks the one who carries the torpedo or flies alone, burst aside round a rock | bombs first (FreeSpace); surprise |
| -6 to -2 | off the throttle, turns inside him, two small guns on the pointer all the time | sits in the jet's turning circle (Cricket) |
| -2 to 0 | waits for his tail, one gun, nearly free | Subach: 1 energy a second |
| 0 to +3 | holds on, short bursts, closer | 45 m gun of Ronin: strongest at close range |
| +3 to +6 | is shot at: burst aside **now**, not armour | two dodges, 7,500 health |
| +6 to +10 | behind him again or gone; no pause | easier to escape than to win (first draft) |

**Medium: "which gun now"**

| s | hands | because |
|---|---|---|
| -10 to -5 | half circle, brings the second bank to the front, power to weapons | ETS, two banks |
| -5 to 0 | the shield gun alone | Circe: 113 a second to shields, 0 to hull |
| 0 | shield breaks, a sound: changes trigger | switching 3.5 s, linking 4.5 s |
| 0 to +2 | hull gun, linked for the last blow | linked salvo: 2 times at once, 1.33 over time |
| +2 to +5 | store nearly empty: small gun goes on, large one waits | fall back on the Subach |
| +5 to +10 | shield half gone: burst aside, refill, choose the next | one store for attack and defence (Ion) |

**Heavy: "one pass, one blow"**

| s | hands | because |
|---|---|---|
| -10 to -6 | flies *away* from the crowd, turns round in peace at 2 km, sun behind | "turn to engage, not to follow" |
| -6 to -3 | burst ahead, then hands off: coasts at 350 to 400 | height turned into speed |
| -3 to 0 | nose on the lead mark, charges; everybody sees the glow; no dodging now | bomber's straight run; the tank's readying move |
| 0 | the great gun, then medium guns into the hole | fill the bar, cash in (AC VI) |
| +0 to +2 | keeps flying straight past him, does not follow | boom and zoom |
| +2 to +6 | turrets or missiles keep off whoever follows; takes hits on the thick side | Legion shoots from behind its shield; damage taken pays |
| +6 to +10 | last burst, or stands and fights: the decision of this ship | second pass |

### One right that only the heavy one has: three candidates

**A. Steady gun** (from the tank's legs). Whoever fires a large gun is thrown off for a second: pointer narrowed to a few degrees, ship slowed, no burst. The heavy one is not; it alone may fly on, turn and fire the small guns during it.
- *Price*: 0.6 s of visible charging, and no burst from the start of the charge until 1.5 s after the shot.
- *Loophole*: fire, then burst away at once (AC VI's tanks until December 2023; the gunship's roll in SWTOR). Hence the lock on bursts. Nor may a tap give the full effect: damage and push grow with the charge.
- *Test*: `check_fight`, heavy ship, with and without the right, and with and without the lock, 200 fights each. Wanted: +10 to 15 points with the lock. If more than half of the gain comes only when the lock is missing, the loophole was the weapon.

**B. Armoured face** (Legion's shield, Ronin's block). Held: hits from the 60 degrees ahead -70 %, small guns shoot through.
- *Price*: 6 s at most, 8 s to refill, from the store of energy that feeds the guns; no burst and no boost while it is up; nothing from behind.
- *Loophole*: hold it always while flying straight at one enemy after the other, or raise it just for the moment of a shot. Hence a start of 0.4 s and a refill only when it is down. The second danger: with raiders on all sides it is useless.
- *Test*: one, three and six raiders. It should help most against one to three and never beat simply shooting; log from which side hits come. If under 40 % come from ahead, drop the idea.

**C. Paid for wounds** (Titanfall's core). Damage taken and dealt charges *one* extra shot of the great gun, or a burst: 5 parts for each bar taken, 17 for each dealt.
- *Price*: one has really lost it; the charge fades in 20 s and is gone after docking.
- *Loophole*: letting a weak raider or a rock hit one's shield, which refills by itself. So only *hull* and only enemies count (the handbook: extra shield pays nothing).
- *Test*: count charges per fight, wanted one to two; then a robot that lets itself be hit on purpose: it must lose more fights than the ordinary one.

**My choice: A first.** It changes the hands every ten seconds, needs no new display and fits "bring the nose round once". C is a good second, since one against many means being hit anyway. Each has to *replace* armour or damage: in our trials heavy ships win 74 % without any right.

## Rules worth trying

1. **Another way to survive for each weight, not more health.** Titanfall: health 1.7 apart, dodges four apart. *Test*: bursts 3 / 2 / 1 with refill 5 / 6 / 10 s, armour 1 / 1.3 / 1.7; all three should win 50 to 65 % of the same fight.
2. **A gun that is really bad at something.** Circe 0 to hull, Maxim 27 to shield against 173 to hull. *Test*: medium ship, a pilot by computer that changes at the break of the shield against one that never does: at least 15 % faster kills, else make the guns more different.
3. **Linked fire: 1.33 times, not twice.** FreeSpace's 1.5 on the pause. *Test*: one number; share of time in which linked fire is used in a real flight: 20 to 60 %.
4. **Burst to arrive, coast to shoot, burst to leave.** 4 s of firing against half a second. *Test*: let speed above normal fall over 5 s instead of at once; heavy ship, pass pilot against circling pilot, two and four raiders: the pass should win by 15 points.
5. **The heavy shot is seen before it comes, and locks the burst.** AC VI 1.05, SWTOR. *Test*: candidate A.
6. **Dodging a large ship's weapon = reading it.** Radio, glow, beam, pause. *Test*: rule 1 of part 2.
7. **The player takes one part from the giant, and the next battle knows it.** Bearbaiting and High Noon. *Test*: 50 : 50 becomes 75 to 85 %, and the wreck of that gun is still there an hour later.
8. **A quarter more for coming home, and square roots for bounties.** Nuclear Option. *Test*: on paper with today's prices: a poor pilot in the first ship earns a third, not a tenth, of what a rich one does; then count how often one breaks off with a hurt ship.

## Traps

1. **A right without a tell or with a way out** becomes the only ship worth flying (AC VI's tanks, SWTOR's gunship).
2. **A stagger bar for the player's victims that makes everything outside it feel weak** (AC VI, 1 against 3). If we try one: 1.5 against 2, and never for the player himself among six raiders (*ours*).
3. **The bomber that flies straight while nothing happens.** A target that cannot move and escorts who do the rest are dull (Slaying Ravana). Thirty seconds of approach need a hunter, a lock and a choice.
4. **A perfect first act that spoils the second** (High Noon without cannons). What the player has won must open something new, not only remove the danger.
5. **Fleets as wallpaper** (Endor syndrome): many ships, no influence. And at our speeds large ships shrink: 150 m pass in 0.8 s.

## Unknown

Lock times and turning rates in FreeSpace 2, warm-up of its beams; measured stagger time; whether good players return to the Cricket; how losing a dear jet feels; makers' own words on heavy against light in any of these games.

## Blocked, worth reading in a browser

1. https://wiki.hard-light.net/index.php/Beam (all beams: warm-up, damage, range; 403 for its site)
2. https://wiki.hard-light.net/index.php/Fs2_shiplist (all large ships, lengths, turrets; not tried after the site refused another page)
3. https://wiki.hard-light.net/index.php/FRED_and_the_Battle_of_Endor_Syndrome (its mission makers on large battles; same)
4. https://steamcommunity.com/sharedfiles/filedetails/?id=3442993140 (AC VI, "practical stats": too many requests, twice)
5. https://old-wiki.warthunder.com/Energy_fighting (401)

Also refused: tvtropes.org (FreeSpace), primagames.com (AC VI stagger), gamespot.com (review), pressreader.com (PC Gamer 2021), the second Steam guide 3159258548 (Nuclear Option for beginners).

**How it was read**: walkthrough pages and FreeSpace Open's code as plain text on the screen, nothing saved; all else through a tool that summarises.
