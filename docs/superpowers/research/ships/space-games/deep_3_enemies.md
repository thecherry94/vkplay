# Deep study 3: enemies and fights that stay exciting while the player's ships get better

2026-12-30. Marks: **[page]** the page was read, through a tool that summarises, so numbers were copied by a machine once. **[text]** the raw text itself was read. **[excerpt]** only a search tool's summary; check before building on it. **[earlier]** taken from our own notes `1_pilots.md`, `4_balance_and_neighbours.md`, `0_read_in_the_browser.md`. **(opinion)** a player's or critic's view. **(dev)** makers' words. **(mine)** worked out or proposed here, no source behind it.

The strongest three finds: the full table of FreeSpace's difficulty (question 2), the whole chapter on Kingdoms of Amalur's attack budget (question 1), and Halo's playtest, in which the same enemies seemed cleverer only because they lived longer (question 1).

---

## 1. Who shoots when: an attack budget

### Takeaway
Good games ration *attacks*, not enemies, and difficulty raises the ration. The one space game whose numbers are public lets 2, 3, 4, 5 or any number of ships attack the player by difficulty. Ours lets 2: its *easiest* setting. But that game also softens the damage at the same time, so more attackers must be bought with something.

### Cited findings
**Kingdoms of Amalur** (2012; chapter by Michael Dawe in *Game AI Pro*) [text] — [chapter 28](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf)
- Two budgets belong to the *target*, not to the enemies: how much may stand around him ("grid"), and how much may be thrown at him at one moment ("attack"). Each creature costs something of the first, each kind of attack something of the second.
- Its worked example: grid 12; a soldier costs 4, a troll 8, so one of each fills it. Attack 10; troll's charge 6, club 4; soldier's lunge 5, sword 3. If the troll charges, the soldier has to take the sword. (An example in a text; the shipped numbers are not said.)
- Two rings: whoever has a place comes into the outer one, only whoever is striking enters the inner one. Whoever is inside without permission must get out as fast as he can. So the player *sees* who is dangerous.
- Those who wait stand before a free place all around him. That looks like flanking, though nobody knows of anybody else.
- The place is handed back right after the attack, so attackers change all the time. The manager may move a permission to somebody better placed, but never during an attack.
- Difficulty raises both budgets; the costs never change. Cooldowns for each creature, each kind and everybody stop five of the same attack at once.

**DOOM** (2016) [page] — [Game Developer](https://www.gamedeveloper.com/design/cyber-demons-the-ai-of-doom-2016-)
- Tokens for each kind of attack (close, far, charge), more on higher difficulty. A demon in a better place can *steal* one, so that whoever is close does something.
- Enemies hit worse the faster the player moves; higher difficulty takes some of that back. No numbers given.

**Halo** (2002), slides by Chris Butcher and Jaime Griesemer [text] — [slides](https://www.jmeiners.com/shamans/papers/ai/the_illusion_of_intelligence.pdf)

| Playtest | too hard | about right | too easy | "very intelligent" | "somewhat" | "not intelligent" |
|---|---|---|---|---|---|---|
| weak enemies | 12 % | 52 % | 36 % | 8 % | 72 % | 20 % |
| tough enemies | 7 % | 92 % | 0 % | 43 % | 57 % | 0 % |

  The slides give neither the number of people nor how much tougher. Their heading: tougher = smarter, smarter = tougher.
- Also there: thrown out were hidden states, randomness and a "fuzzy" model of feelings; kept were predictable reactions, a *breaking point* (flee, go berserk, withdraw), limited knowledge that can be fooled, words and posture that say what somebody intends. Under "avoid": subtlety, looking broken.
- Halo 3's difficulty list holds enemy damage, toughness, rate of fire, error, delay for a new target, pause between bursts, tracking, leading, grenade chance, and the share of enemies promoted to a better rank *with another look* [page] — [Microsoft Learn, Nov 2022](https://learn.microsoft.com/en-us/halo-master-chief-collection/h3/ai/difficultylevels). No values, and no limit on who shoots at once was found.

**Out of view**
- Three schools [page] — [Signals and Light, 1 June 2024](https://signalsandlight.substack.com/p/how-do-enemy-attacks-work-with-the): those out of the picture never attack (named: Bayonetta); they may, but it costs more tickets; or anybody may, with warnings that show the direction. No numbers.
- The same author, 11 May 2024 [page]: tickets are usual from about six active enemies on — [article](https://signalsandlight.substack.com/p/how-do-simultaneous-enemy-attacks).

**Dogfights**
- Rebel Galaxy Outlaw: each pilot has two values, bravery and skill; they decide how he engages, whether he uses countermeasures, how well he notices missiles, how well they surround one. Character comes mostly from the ship and its guns, then from the radio [page] — [Game Developer](https://gamedeveloper.com/design/designing-the-satisfying-space-combat-of-i-rebel-galaxy-outlaw-i-).
- X4 9.00 (beta March, release June 2026) (dev) [page]: pilots' aim is less uniform now; dodging and strafing throw it off, more or less by the pilot's skill — [Egosoft](https://www.egosoft.com/news/archive/2026March_en.php).
- Squadron: Mercenaries (dev) [page]: the first version only jousted. Now a badly hurt pilot takes defensive figures (hard brake, spin on the spot, flight), one who sees a flank takes offensive ones; choice is made anew all the time. No numbers — [devlog](https://ibgoge.itch.io/wing-mercenaries/devlog/718838/recapturing-the-golden-era-of-dogfighting-behind-the-scenes-of-squadron-mercenaries-space-combat-ai).
- Starfield (dev) [earlier]: enemies must at times fly so that one can shoot at them; players mocked the result as asleep.
- Everspace 1 (dev) [page]: a place has points to spend on what is in it, by sector and difficulty; the enemies themselves are *never* random, so that one can learn them — [Game Developer](https://www.gamedeveloper.com/design/game-design-deep-dive-managing-randomization-frustration-in-i-everspace-i-). A budget for a *place*, not for attacks.

### What our raiders do today, in these words
At most 2 attack the player; whoever has waited longest is next, wherever he is; an attack lasts up to 10 s (± 30 %), then at least 4 s away, 70 % of it behind a rock; the others attack his friends or circle at 900 m. Turrets are not counted.
If every shot hit: a light raider needs about 14 s for the player's ship, a heavy one 4.3 s (from `tuning.txt`, heat left out). **So "two attackers" means anything between 7 and 2 seconds to live.** That is the best reason to count points, not heads (mine).

### Proposal: a budget for us
From the sources: two budgets, 4 and 8 for a small and a large one, 12 as the middle, 2-3-4-5 by difficulty, separate limit for missiles, dearer from behind, places handed back at once, a better placed one goes first. **All other numbers are mine, to be measured.**

*Ring*: who may come inside 1100 m and mean the player.

| Kind (see question 3) | costs | | Kind | costs |
|---|---|---|---|---|
| Gnat, each | 1 | | Slinger | 4 |
| Warden | 2 | | Needle | 6 |
| Sower | 3 | | Bulwark (today's heavy) | 8 |
| Hound (today's light), Lancer | 4 | | Corvette | takes 4 off the ring, has turrets of its own (below) |

*Fire*: what may be in the air or before the muzzle at one moment.

| Attack | costs | | Attack | costs |
|---|---|---|---|---|
| Gnat's sting | 1 | | Missile on its way | 5 |
| String of mines | 2 | | Long shot, from the first glint on | 6 |
| Light guns, from within the player's view | 3 | | Heavy: one gun / all guns | 4 / 8 |
| Light guns, from out of view | 5 | | Head-on pass | 5 |

*Totals*

| | Easy | Normal | Hard | Very hard | FreeSpace, for comparison |
|---|---|---|---|---|---|
| Ring | 8 | 12 | 16 | 20 | attackers 2 / 3 / 4 / 5 / any |
| Fire | 8 | 12 | 16 | 20 | |
| Missiles after him at once | 1 | 2 | 3 | 4 | 2 / 3 / 4 / 7 / any |
| Shooting from out of view | 1 | 1 | 2 | 2 | not in its table |
| Turrets of one ship on him | 2 | 3 | 4 | 6 | 3 / 4 / 7 / 12 / 19 |

What it gives: Easy = two Hounds, or one Bulwark: today's rule, but a Bulwark and a Hound no longer come together. Normal = three Hounds, one of them behind, or a Bulwark and a Hound. Hard = a Bulwark, a Hound and a missile.
**Warning**: from today's 2 to Normal is half as much fire again. FreeSpace pays for its extra attackers: at "medium" the player takes 0.65 of the damage and enemies wait 1.75 times as long between shots. So measure before choosing.

*Rhythm* (mine; only the first is backed, by Amalur)
1. The turn ends with the pass, not with the clock; the place goes back at once.
2. Come in 2 to 4 s, in the player's view if possible; shoot 2 to 4 s; then **offer**: fly nearly straight for 1.5 to 2.5 s, engines towards him; then 4 to 8 s away.
3. Who is next: 1 point for each second waited, 5 if he is in the player's view, 3 if he is already closer than 1500 m. Longest wait alone is what makes them come from anywhere.
4. Nobody shoots in the first second after another has begun.
5. After about 45 s of steady fire, 6 to 8 s in which no new turn is given.

*What the waiting ones visibly do* (first two from Amalur, others mine): leave the inner space at once, lamps on; spread around him, before the free places; hop from rock to rock, so that one sees where the next comes from; go for his friends or the freighter; say one short line on the radio ("behind him, now"). Never hang still, never fly circles beside each other.

### Gaps
No maker's number for simultaneous attackers in a space game but FreeSpace's. None for how much of a fight an enemy should be in view. Nothing about waiting enemies in Everspace, Starfield or X4.

---

## 2. FreeSpace's tables: what describes a pilot

### Takeaway
Two layers. A **class** of pilot has four numbers (accuracy, evasion, courage, patience). A **profile** says what difficulty does to everybody. Most of the ladder is *time*: how late he sees, how slowly he turns, how long he waits before he shoots. Hardly any of it is "more health"; the player gets softer instead.

### Cited findings
Defaults of the open source engine, main branch, read 2026-12-30 [page] — [ai_profiles.tbl](https://raw.githubusercontent.com/scp-fs2open/fs2open.github.com/master/code/def_files/ai_profiles.tbl)

| Value | Very easy | Easy | Medium | Hard | Insane |
|---|---|---|---|---|---|
| Ships attacking the player at once | 2 | 3 | 4 | 5 | 99 |
| Missiles on him at once | 2 | 3 | 4 | 7 | 99 |
| Turrets of one ship on him | 3 | 4 | 7 | 12 | 19 |
| Damage he takes | ×0.25 | ×0.5 | ×0.65 | ×0.85 | ×1 |
| Damage to his subsystems, on top of it | ×0.2 | ×0.4 | ×0.6 | ×0.8 | ×1 |
| His shield comes back | ×4 | ×2 | ×1.5 | ×1.25 | ×1 |
| His weapon energy comes back | ×10 | ×4 | ×2.5 | ×2 | ×1.5 |
| Damage he does | ×1 | ×1 | ×1 | ×1 | ×1 |
| Enemies wait between shots | ×4 | ×2.5 | ×1.75 | ×1.25 | ×1 |
| ... between missiles | ×1.4 | ×1.2 | ×1 | ×0.8 | ×0.6 |
| Enemies take so long to turn | ×3 | ×2.2 | ×1.6 | ×1.3 | ×1 |
| Seconds until they look anew where he is | 2 | 1.5 | 1.33 | 0.5 | 0 |
| Seconds added before they count him in range | 2 | 1.4 | 0.75 | 0 | -1 |
| Seconds between two looks at their shields | 5 | 4 | 2.5 | 1.2 | 0.1 |
| Chance to drop a countermeasure | 0.2 | 0.3 | 0.5 | 0.9 | 1.1 |
| Chance of a missile at him, every 10 s | 1/7 | 2/7 | 3/7 | 4/7 | 5/7 |
| Friends wait between shots | ×2 | ×1.4 | ×1.25 | ×1.1 | ×1 |

- Off by default (0 at all levels) but there: glide attack, circling strafe, random side thrust, noticing a **stalemate** and breaking it. The retail game did without them.
- Per pilot class and level: accuracy, evasion, courage, patience; a class may override most of the rows above [page] — [ai.h](https://raw.githubusercontent.com/scp-fs2open/fs2open.github.com/master/code/ai/ai.h). Named figures there: attack, "super attack", squiggle, brake, evade, avoid, get behind, get away, evade weapon, fly away; *attack forever* once the engine is gone.
- An example class "Captain" on the wiki: accuracy 0.5 to 0.7, the other three 10 to 50 [excerpt] — [Ai.tbl](https://wiki.hard-light.net/index.php/Ai.tbl) (refused). Whether that is the shipped class is not known.
- Conflict: one reading says the limit of attackers counts only for a single player, another that it counts per player in multiplayer. No matter for us.

### Inferences (mine)
- Our `skill` moves wobble and lateness, and from a threshold on whom one picks. FreeSpace adds four things we lack as steps: pause between bursts, slowness of turning, seconds until somebody dares to shoot, use of flares.
- Courage and patience are a *character*, not a quality. A cowardly good shot and a brave bad one are two enemies for the price of one.
- FreeSpace's makers refill the player four to ten times faster on easy, which nobody sees, rather than making enemies fall over, which everybody sees.

### Gaps
The shipped classes with their numbers; what a ship does that finds the ration used up.

---

## 3. Enemies as a vocabulary

### Takeaway
Descent's robots work because each changes *where one wants to be*: far from this one, behind that one, never with one's back to a third. Few of them are strong; the pairs are. Overload shows the limits: over 20 kinds that fall into a few, and hate for hits without warning.

### Descent (1995): a dozen
Weapons, behaviour, sounds and threat from the [robot list](https://www.budwin.net/insectoid/dos/descent/d1robots.html) [page]. The questions are my reading; answers marked * are the list's.

| Robot | Question it asks | Known by | Answer |
|---|---|---|---|
| Class 1 Drone (3 m, low) | can you clear a group without wasting anything? | small, in groups, screech | any cheap gun |
| Class 1 Driller (5 m, very high) | do you look before you enter? 20 to 30 of the shield in seconds | pointed ears, screech | surprise it, homing missile* |
| Super Hulk (7 m, extreme) | can you fight at a distance and break a lock? | big, red, homing missiles, by the reactor | from afar*, corners |
| Medium Hulk (7 m, high) | who surprises whom? | large, slow missiles | sidestep, steady fire |
| Medium Lifter (5 m) | can you keep somebody off you? | packs, screech, claws only | fly backwards and shoot |
| Advanced Lifter (5-6 m) | do you watch your back? | *nearly silent*, four claws | look round; spread |
| Secondary Lifter (4 m) | where does the cawing come from? | caws like a crow, two or three | hunt by ear |
| Spider (8 m) | is this the moment to kill it? It breaks into small ones | large, many legs | kill it with room and spread in hand |
| Gopher (5 m, low) | will you run after somebody who drops bombs? | trail of bombs, in numbers | do not follow; cut it off |
| Cloaked Hulk (7 m, very high) | can you shoot at what you hardly see? | shimmer, missiles from nowhere | wait for its shot, area weapons |
| Class 2 Platform, missiles (5 m, extreme) | can you use the pause after three? | bursts of three | from afar, or one big weapon* |
| Supervisor (4 m, unarmed) | do you take the time for a harmless one? | does not shoot; said to alarm others | shoot it early, or leave it |

- (dev) Mike Kulas, 2016 [page]: good AI lets the player learn how to beat it; dodging is easily made so good that it is no fun; the Driller was a leap in difficulty because a level was built around its strengths, instead of using it as a hard enemy where players already knew enough — [answers](https://bestofama.herokuapp.com/amas/45xltb). Planned for Overload: a thief whose death pays, not one who only punishes.

### Overload (2018)
- Its enemies are called Goblin, Ogre, Gorgon, Scorpion, Kraken, Triton, Golem, Shredder, Harpy, Wyvern, Scourge, Hydra, Guardian, Valkyrie, Reaver, Phantom and others [excerpt] — [wiki](https://overload.fandom.com/wiki/Enemy_(entity_type)) (refused: what each does could not be read).
- PC Gamer, 2018 (opinion) [page]: over 20 kinds, but few archetypes: saws that ram, large ones with artillery, small dogfighters with lasers; stress comes from *combining* them; fights do not develop — [review](https://pcgamer.com/overload-review).
- Complaints, weight in the machine's count [page] — [vaporlens](https://vaporlens.app/app/448850/overload.md): steep last third 0.43; unfair enemies 0.29 (hits at once with perfect aim, teleporting, always knowing where one is); endless spawns 0.18; too dark to see them 0.17. Praise for distinct enemies 0.14 to 0.15.

### Eight raiders for open space among rocks (mine)
Jobs, not hulls: Hound, Lancer, Sower and Warden can share the light hull with other parts on it, Slinger, Needle and Bulwark the heavy one. Each has one tell for the eye and one for the ear, and both begin *before* the harm.

| Job | Question | Tell | Answer | Hard for |
|---|---|---|---|---|
| **Hound**: sits behind one | can you shake somebody off? | twin white engines, high whine from behind | brake, burst aside, a rock between | heavy ships |
| **Lancer**: one fast pass, then straight on | step aside, or trade? | one bright lamp ahead 1.2 s before he shoots; rising howl | step aside, then shoot into his engines while he flies away | Buzzard, Gyrfalcon |
| **Gnats**: three to five tiny ones | have you got anything small? | cloud of sparks, buzzing | scatter gun, laser, turret; fly through | Gyrfalcon with its one huge gun |
| **Slinger**: missiles from 2000 m | cover, flares, or go and get him? | stands still while he aims; tone of the lock, flash | a rock into the line, then a burst at him | slow ships in empty space |
| **Needle**: one long shot from a rock's edge | whose line are you in? | thin line and glint for 1.5 to 2 s, rising tone | leave the line, come round behind rocks; he is weak close by | heavy ships; whoever hovers |
| **Warden**: hands his shield to another | whom first? | visible band between the two, low hum | shoot him, or bring a rock between | Sparrow and Kite: too little in one pass |
| **Sower**: runs and drops mines | must you follow him? | string of blinking lamps, ticking | cut the corner; laser on mines; leave him | whoever chases; wide ships among rocks |
| **Bulwark**: thick bow, slow | can you get behind him? | broad dark plate, deep drone, all lamps forward | round to his engines; torpedo; lure him past a rock | small guns from ahead (never nothing) |

- Pairs that ask a new question: Slinger + Hound (hide and somebody sits behind you), Warden + Bulwark, Needle + Sower (the rocks are his), Gnats + Lancer.
- Teach each alone, once, where one can leave; the pair comes later. That is Kulas's lesson from the Driller.
- The raiders who tear one out of fast flight are a *trait* of a group's leader, not a ninth kind.

### Gaps
Behaviour of Overload's kinds; which sounds Descent's players really used; order in which Descent brings its robots, level by level.

---

## 4. TIE Fighter: naked ships, layered goals, a ladder

### Takeaway
The fragile ship is fair because one *is told more and loses less*: goals visible in flight, help on the radio, death after the main goal still counts. Fragility is a mood for some missions, not a rank at the bottom. Yes, one goes back, all the time.

### Cited findings
- Players and critics disagree. Inverse finds it much harder than X-Wing: unclear tasks at first, fragile craft; but the pilot is picked up and sent out again [page] — [Inverse](https://www.inverse.com/gaming/star-wars-tie-fighter-retrospective). Kotaku finds it more forgiving, and one's own fault when one fails, where X-Wing felt punishing [page] — [Kotaku](https://kotaku.com/tie-fighter-the-kotaku-review-1652538943). GameSpot's author was plainly intimidated by the first unshielded missions [excerpt] — [GameSpot](https://gamespot.com/articles/star-wars-tie-fighter-20th-anniversary-retrospective/1100-6419819/) (refused).
- Why X-Wing felt worse (opinion, December 2020) [page]: not strength but silence. Up to an hour without knowing whether one was failing. A second player: TIE Fighter has goals, target data and a better map in flight, though the Rebel ships are sturdier from the first mission — [GOG forum](https://www.gog.com/forum/star_wars_xwing_and_tie_fighter_series/xwing_and_tie_fighter_difficulty_comparison).
- X-Wing's lessons named by PC Gamer [excerpt]: a chain of missions in which one gets stuck, long missions without saving, goals that could not change on the way — [2024](https://www.pcgamer.com/games/sim/classic-90s-space-sim-star-wars-x-wing-had-one-mission-that-was-so-brutally-hard-a-fan-cut-up-his-floppy-disks-and-mailed-them-back-to-lucasarts).
- Goals [page] — [Wikipedia](https://en.wikipedia.org/wiki/Star_Wars:_TIE_Fighter): the main ones move the campaign and the ordinary rank; secondary and secret ones earn a second career in the Emperor's circle. If one is shot down *after* the main goals, the mission counts.
- How mission makers build them [page] — [fan guide to its mission format](https://tac.emperorshammer.org/missioncreation/tm3/winning.html): do not ask for all fighters in a main goal, one that gets away ruins it; ask for about 75 %, and keep 100 % for the secondary or hidden goal. Hidden ones carry points, may be negative, and appear in the list only once done. (A guide for fan missions, not the makers' words.)
- The ladder: in Battle One the plain TIE Fighter is flown in two of six missions, in Battle Two in two of five "from memory"; most missions of the game are flown in something else (a player's account) [page] — [LP Archive](https://lparchive.org/Star-Wars-TIE-Fighter/Update%2002/). One is still put into a bomber now and then [page] — [same](https://lparchive.org/Star-Wars-TIE-Fighter). The Gunboat is far outclassed by the Advanced and stays useful because of its ion guns [page] — [same](https://lparchive.org/Star-Wars-TIE-Fighter/Update%2005/).
- The same player: calling reinforcements is the easiest way to smooth a mission [page] — [same](https://lparchive.org/Star-Wars-TIE-Fighter/Update%2004/).
- X-Wing Alliance [excerpt]: over 50 missions, several with jumps from place to place; reviewers were split over the family's missions: some found them good but in the way of the war story — [Wikipedia](https://en.wikipedia.com/wiki/X-Wing_Alliance) and user reviews. An aside for us: a second thread of story must not stop the first.

### Inferences (mine)
- Fragile and fair needs four things: he sees who aims at him; two hits, never one; numbers on his own side; little lost by dying. We have the third.
- "Secret goals" for us: somebody at a station asks for something *beside* the job, in a low voice. Spare the captain; bring back the box unopened. It pays in standing with one faction, not in money, and is shown only when done.
- A reason to go back into the first ship: the job names it (caves, the highway's 50 m, somebody who must not notice). Not a rule, a client's wish, said before one accepts.

### Gaps
Which ship in which of the missions; the makers on why they dared naked ships (the PC Gamer history is cut off for programs; the coordinator has read parts of it).

---

## 5. Aces: five rivals

### Takeaway
An ace is remembered because he comes *for a reason one has caused*, is announced, flies the same machine better, and has a life afterwards. The conditions work best if they can be guessed.

### Cited findings
- **Ace Combat Zero** (2006) [page] — [main article](https://acecombat.wiki.gg/wiki/Ace_Combat_Zero:_The_Belkan_War): how one treats neutral yellow targets makes one Mercenary, Soldier or Knight. The style picks which squadron waits in the next great fight: in mission 3, 10 and 16 there are three to choose from; the Mercenary gets the hardest, the Knight the least aggressive. Two squadrons (missions 6 and 15) come to everybody. Afterwards a journalist interviews one pilot of each beaten squadron, on film; seeing all takes three playthroughs.
- 169 named aircraft [page] — [list](https://acecombat.wiki.gg/wiki/Ace_Combat_Zero:_The_Belkan_War/Aces). Reasons to appear: four enemies in five minutes; four jammers in two; sixteen targets while no friendly transport is lost. Lives afterwards: instructor, astronaut, restaurant owner, sentenced for crimes against civilians, blind in part and learning to live with it.
- Fans praise [excerpt, TV Tropes]: each squadron is introduced with its emblem, its own music, a weapon of its own (missiles that fly backwards). Complaint: they always come at the end, when one is out of ammunition.
- **Ace Combat 7** (2019) [page] — [list](https://acecombat.wiki.gg/wiki/Ace_Combat_7:_Skies_Unknown/Aces): 24 aces, machines no tougher than others, pilots better; reward is their paint. Only when a mission is replayed, and by conditions such as flying through a certain gap.
- **Shadow of War** (dev, 2017) [page] — [Game Developer](https://www.gamedeveloper.com/design/upgrading-the-nemesis-system-for-i-middle-earth-shadow-of-war-i-): revenge does not arise if the player walks over everybody; so betrayal is a knob that is turned when he does too well.
- **Shadow of Mordor** (dev postmortem, reported 2015) [page] — [Kotaku](https://kotaku.com/shadow-of-mordors-nemesis-system-couldve-been-way-more-1681120649): warring factions with bars for morale and discipline were thrown out because they buried the point: personal villains.
- **Wing Commander** [excerpt] — [wcpedia](https://wcnews.com/wcpedia/Ace): aces are harder than others, with weapons that are not standard; pilots in the bar tell one about them beforehand.

### Plan for five rivals (mine)
Rules for all: the same ship anybody could buy, with **one thing nobody else does**; skill 0.85 to 0.95; he wants to leave at 35 % hull and usually can; never comes when the player is below half of his hull or has no missiles left; at most one meeting in two hours; heard of first (radio, bar), then seen, then fought. Three meetings: he *sees* you, he *fights* you, it is *settled*. Nobody returns from the dead: whoever is blown up stays so, and somebody says so on the radio.

| Rival | Side | Comes because you ... | Does what nobody else does | Speaks | Ends |
|---|---|---|---|---|---|
| **Captain Ilse Varga** | the Watch, their best | break the law, but spare people | cuts the way to the next rock, never follows into it | by the book, uses your full name | recuses herself, or testifies for you |
| **Tomas Reuel** | raiders, once a pilot of Kestrel's | shoot down raiders who flee | drops all speed and lets one fly past, once per fight | tired, names the dead | asks for a truce; you decide |
| **"Oriel"** (nobody knows the name) | hired, by whoever you have cost most | rob or lose large cargoes | first shot from 3000 m, then gone; comes again in the same fight from elsewhere | one sentence, never an answer | shot down, and the contract with your name is found |
| **Sanna and Per Holm** | raiders, brother and sister | win often with the same weapon | one offers himself, the other shoots; they swap | to each other, not to you | one dies, the other changes completely |
| **Marshal Adaeze Brandt** | a rival haulers' guild | take their work, escort others | always brings one more than you, and leaves as soon as that is not so | polite, about money | becomes a client if left alive |

- How they react to flying: note four habits only (whom he spares, what he kills with, which ship he flies, whether he runs) and let each rival say *one* line about one of them. The line proves that the world has noticed; the figure he chooses proves that he has.
- Afterwards: a page at the station with what became of him, in three sober sentences, as Ace Combat Zero does. Cheap, and the part people quote.

### Gaps
Radio lines of aces with an account of what works; any measure of how often a rival should come. No name above was checked against other games.

---

## 6. House of the Dying Sun: three-minute raids

### Takeaway
It works because the fight has an *end that comes towards one*: kill this one, then be gone before the flagship is here. People did not stop because it was bad but because there was no more of it.

### Cited findings
- Missions last a few minutes, reinforcements come fast, a flagship kills within seconds (opinion, 2016) [page] — [PC Gamer](https://www.pcgamer.com/house-of-the-dying-sun-is-the-stylish-child-of-homeworld-and-battlestar). Players advise to leave soon after the flagship arrives [page] — [Steam, June 2016](https://steamcommunity.com/app/283160/discussions/0/350533172691947445).
- About 14 missions, meant to be flown again harder, with more ships and optional goals [page] — [Kotaku](https://kotaku.com/house-of-the-dying-sun-gets-pc-space-combat-super-right-1781612184). Four steps of difficulty for each; higher ones pay much more; three kills earn a reinforcement; it is lost when the last fighter is lost, even if larger ships live [page] — [Typed by Tom, 1 Oct 2025](https://typedbytom.substack.com/p/quest-log-46-house-of-the-dying-sun).
- Goals are persons with a story in one sentence: a cleric, a duchess to be taken alive, a paymaster [page] — [LP Archive](https://lparchive.org/House-of-the-Dying-Sun/Update%2003). Flagships differ (one shielded, one with repair craft) [page] — [same](https://lparchive.org/House-of-the-Dying-Sun/Update%2007/).
- What made people stop [page] — [vaporlens](https://vaporlens.app/app/283160/house_of_the_dying_sun.md): short 0.62; not worth its price 0.35; little reason to repeat 0.33; hardly a story 0.26; only fighters to fight 0.13. Story done in about 2.5 h, everything in about 4.
- The mission people call hardest, Tannhauser Gate, is disliked for *distance*: targets too far for large ships in the time given, and orders that ships do not follow [page, same Steam thread].

### Inferences (mine)
- Pressure is fair if it is a *thing*: a flagship one sees jump in, not a clock on the glass. It must have a warning, an arrival, then some seconds.
- Leaving is a decision only if something is left to gain. So: main goal in 60 to 90 s, a second, richer one that needs another minute, the large ship at about 150 s. The numbers are guesses.
- We have what this game lacked: places, work, people. A raid could be *one kind of job* here, which cures "too short".

### Gaps
Seconds until reinforcements and flagship: nobody writes them down. No postmortem by its maker was found. A video would tell in ten minutes.

---

## 7. When the player buys a better ship

### Takeaway
Players hate a world that silently keeps pace. They accept, even like, a world that answers *for a visible reason*: another place, another job, a name, a countermeasure one has provoked and can undo.

### Cited findings
- **Everspace 2** changed exactly this. Enemies used to follow the player's level within a range for each system; players complained, most at the start. From Ancient Rifts (November 2022) they follow *the world's* progress (story, new systems, also the player's level), one can outgrow them somewhat, and old places rise later with a reason in the story [page] — [Gematsu](https://www.gematsu.com/2022/11/everspace-2-early-access-final-update-ancient-rifts-now-available). A difficulty leap around level 10 is still reported in July 2024, and a mission where the *easy* setting was harder, because the ship one guards had fewer points [page] — [Steam](https://steamcommunity.com/app/1128920/discussions/0/4416424806092345755).
- **Oblivion** (opinion) [excerpt]: bandits in glass armour; growth that one never feels. A former developer called the scaling a mistake, corrected in Skyrim [headline only] — [GamesRadar](https://www.gamesradar.com/games/the-elder-scrolls/as-oblivion-remastered-introduces-new-fans-to-bethesdas-iconic-2006-rpg-ex-elder-scrolls-dev-admits-the-level-scaling-system-was-a-mistake-eventually-fixed-in-skyrim). Skyrim gives each place a range and fixes the level at the first visit.
- **Morrowind** (opinion, essay of 2015) [page] — [Twenty Sided](https://www.shamusyoung.com/twentysidedtale/?p=28747): hardly any scaling, so one truly grows; price: unfair at first, nearly everything easy at the end.
- **Metal Gear Solid V** (2015) [page] — [guide](https://www.gamerguides.com/metal-gear-solid-v-the-phantom-pain/guide/the-basics-6/gameplay-9/dynamic-difficulty): enemies answer habits: many headshots, helmets; many nights, night glasses [excerpt]. Three levels for each, *shown on the map*, and one can send people to stop the supply for a while.
- **Elite Dangerous**, late May 2016 [page] — [PC Gamer, 3 June 2016](https://www.pcgamer.com/elite-dangerous-patch-stops-ai-developing-wmds): better pilots, more interceptions and, by a fault, impossible weapons, such as a rail gun as fast as a pulse laser. Frontier removed the weapons, made top ranks rarer and kept them for the hardest missions. In a forum poll afterwards 51.9 % found the pilots just right, 27.8 % too hard, 16.4 % too easy [excerpt].
- **Everspace 1**, **Amalur**: enemies stay what they are, places get more *points* (question 1).

### Answer for us (mine), in this order
1. **By place.** Worn ships near Kestrel, always. Farther out and in the nest, full ones. Never change a place behind his back; if it changes, the radio says why.
2. **By job.** The board says what waits: "two light ones, perhaps a Bulwark". Dearer jobs have more *points* and more *kinds*, not more hull.
3. **By name.** Reputation brings rivals and hunters (question 5), and lets beginners run away. That is the cheapest reward for growing: Hounds that turn round when the Buzzard arrives.
4. **By answer.** Raiders notice one habit: much torpedo, more Gnats; much sniping, more Lancers. One step only, told by the radio, gone after three jobs or when one destroys the stores it comes from.
5. **By ring.** The budget belongs to the target, so a heavy ship may carry a larger one (+4) and light ones the plain one. It fits the picture, "stands in the middle". Try it last: it is scaling, and only fair because he chose to be large.

What players hate (from the above): the same bandit with better numbers; loot that does not fit him; no place that ever becomes easy; weapons that break the rules one has to obey; a leap without notice; an easy setting that makes something harder.

---

## Rules worth trying

`check_fight` takes another `tuning=<file>`, and counts wins, the share of time somebody attacks the player, the share with an enemy within 1 km, the first shot of a wave, and the longest quiet.

1. **Enemies live longer, and hit less for it.** *Evidence:* Halo's playtest (43 % "very intelligent" against 8 %). Our light raider lives 1.8 s under full fire. *Test:* light raiders' shield and hull ×1.5 and ×2, their guns lowered until the share of wins is as before; then two blind flights by hand: "which raiders were cleverer?"
2. **Count points, not heads.** *Evidence:* Amalur; FreeSpace's ladder. Here a heavy does the damage of 3.4 light ones. *Test:* first only `fight.attackers` 1 to 5, 300 fights each, which shows how steep the ladder is; then points, and compare how widely the player's end hull is scattered.
3. **Who is well placed goes first, and the turn ends with the pass.** *Evidence:* Amalur gives places back at once, DOOM lets them be stolen. *Test:* count the seconds in which an attacker is within 40° of the player's nose, before and after; the aim is half as much again at the same share of wins.
4. **One unseen shooter at most, and he is heard.** *Evidence:* the "costs more" school of cameras; Overload's 0.29 for unfair hits. *Test:* in simulation, the share of damage taken from more than 60° off the nose. By hand: after each loss, "who got you?" Four of five answers must be right.
5. **A pass ends with an offer**: 1.5 to 2.5 s nearly straight. *Evidence:* Starfield's makers; the jousting of Squadron: Mercenaries' first version is the danger on the other side. *Test:* 0, 1.5 and 2.5 s, blind; ask for "stupid" and for "caught him".
6. **Skill is time and character.** Steps for lateness, pause between bursts, turning, flares; beside them courage and patience as dice for each pilot. *Evidence:* FreeSpace. *Test:* 300 fights each of brave-poor against timid-good at equal wins; length and distance have to differ clearly, or it is not worth the words.
7. **Two kinds at a time, each met alone before.** *Evidence:* Kulas on the Driller; PC Gamer on Overload's combinations. *Test:* build Needle and Gnats first, since they need least art; five flights alone, then the pair; does he do something else the second time, without being told?
8. **An end that comes flying.** *Evidence:* Dying Sun; Everspace's lingering. *Test:* one job by hand with a corvette arriving after 150 s, once announced at 120 s and once not. Does he leave, does he stay for the second goal, does he want to go again?

## Traps

1. **Three attackers with today's damage.** FreeSpace gives the player a softer hull at the same time. More at once without that is only a shorter fight.
2. **Rules the enemy breaks**: hits without a sign, always knowing where one is, weapons nobody can buy (Overload; Elite 2016).
3. **A world that keeps pace in silence** (Oblivion, Everspace 2 before November 2022).
4. **Enemies that differ in numbers and paint only.** Overload has over 20, and its reviewer remembered three: saws, artillery, small dogfighters.
5. **Machinery around the rivals.** Mordor threw out factions with bars; Ace Combat Zero's conditions are so hidden that people read tables. Five people, one guessable reason each.

## Blocked, worth reading in a browser

1. https://overload.fandom.com/wiki/Autonomous_Operators (402): what each of Overload's enemies does. The most useful of all; also `/wiki/Challenge_Mode_data` there, which may hold weights for spawning.
2. https://wiki.hard-light.net/index.php/Ai.tbl and `/Ai_profiles.tbl` (403): FreeSpace's pilot classes, and what each value does.
3. https://strategywiki.org/wiki/Star_Wars:_TIE_Fighter/Table_of_Contents (403): which ship in which mission.
4. https://gamespot.com/articles/star-wars-tie-fighter-20th-anniversary-retrospective/1100-6419819/ (403): how flying without shields felt.
5. https://metalgear.fandom.com/wiki/Revenge_System_(enemy_preparedness) (402): thresholds and how answers fade.

Cut off rather than refused: PC Gamer on X-Wing's hardest mission (29 March 2024), GamesRadar on Oblivion, GDC talks of DOOM (2018) and Shadow of War's Chris Hoge (2018, said to be free on GDC's YouTube channel).
