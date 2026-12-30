# Ships to fly, second draft: after a look at more than 150 other games

2026-12-30. Philipp: "Keep what we currently have as the first draft but I want you to do another research on top of our current one: breadth-first search the entire ecosystem of space games and their design. Then pick the most promising ones and do a depth search for each of them." And: "at the end you hand me over a detailed questionnaire so we can really agree on something."
The first draft is [README.md](README.md) and stays as it was. **Nothing here is decided or built.** The questions are at the end.

Wide: [flown by hand](space-games/1_pilots.md), [open worlds](space-games/2_open_worlds.md), [commanding and building](space-games/3_commanders.md), [balance and neighbours](space-games/4_balance_and_neighbours.md). Deep: [fitting and climbing](space-games/deep_1_fitting_and_climbing.md),
[light and heavy by hand, and FreeSpace 2's large ships](space-games/deep_2_light_and_heavy.md), [enemies](space-games/deep_3_enemies.md), [our nearest relatives](space-games/deep_4_nearest_relatives.md). What only a browser could open: [here](space-games/0_read_in_the_browser.md). Sources and how sure each is stand there.

## What changed my mind

1. **New ships cannot repair fights that stay the same.** It is the complaint that comes back in nearly every game that failed: two kinds of enemies, or enemies that only get more numbers. So raiders are half of this work, not a remark at its end.
2. **Each weight needs its own way to survive, not only more armour.** Titanfall's three weights differ by 1.7 times in health but four times in dodging. EVE: Valkyrie gave heavies four times a fighter's health, found that they were bullet sponges, took 44 % away again and gave them up to half more damage instead:
   one shall fear to fly before a heavy one, and be paid for getting behind it.
3. **A strong right needs a sign and a price.** Every heavy weapon that could be fired and then fled with ruined its game's balance (the gunship of Star Wars: The Old Republic, the tanks of Armored Core VI until a patch of December 2023).
4. **A gun is a decision only if it is really bad at something.** In FreeSpace 2 one gun does 113 a second to shields and nothing to hulls, another 27 and 173. Both groups at once give a third more there, not twice.
5. **My prices were too high.** A dear second ship is a named reason to stop playing our nearest relative. The Buzzard would have been weeks away.
6. **Missing altogether**: which job asks for which ship, trying a ship before paying, what a loss costs, who flies along, and large battles.

## Tried in our own fights

`check_fight`, 200 fights each, three waves, our own pilot of middling skill with two friends, today's fighter unless it says otherwise. A computer's hand is not Philipp's, so only large differences mean something.

| What is different | won | how long a fight |
|---|---|---|
| today: 2 raiders attack him at once | 57 % | 167 s |
| 1 at once | 93 % | 184 s |
| 3 at once | 24 % | 146 s |
| 4 at once | 15 % | 135 s |
| **3 at once, each hits 30 % less** | **67 %** | 166 s |
| **4 at once, each hits 40 % less** | **67 %** | 167 s |
| raiders last half as long again and hit a third less | 58 % | 275 s |
| raiders last twice as long and hit half as much | 62 % | 417 s |
| the poor starter, raiders that hit half as much | 66 % | 295 s |
| the poor starter, raiders that hit about half and are thinner too | 84 % | 202 s |

- **More raiders at once, each less deadly**, gives the same chance and the same length, and more to do. That is the change to make first.
- Raiders that last longer look cleverer (in Halo's test 43 % of the players called tough ones "very intelligent", 8 % the weak ones), but fights grow long quickly: a quarter more is enough, not twice.
- The starter needs thinner raiders near Kestrel; then it is a fine first ship.

## The ships

The eight of the first draft stay. New is the line "survives by", and one right that only heavy ships have.

| | Ship | Guns | Survives by | Hands do |
|---|---|---|---|---|
| light | **Sparrow**, his ship today | 2 S | 3 bursts, small | stays behind somebody, one gun at a time |
| light | **Kite** | 2 M | 3 bursts, quickly back; the fastest | hits and is gone |
| light | **Merlin** | 2 L | 3 bursts | two hard blows, then waits for the store |
| medium | **Harrier** | 1 L, 2 M | 2 bursts, thick hull | takes the shield with one group, the hull with the other |
| medium | **Raven** | 2 M, 2 S | 2 bursts, a good shield | a bit of all, with cargo |
| heavy | **Gyrfalcon** | 1 H, 2 M | 1 burst, thick bow | flies away, turns, comes back fast, one great shot |
| heavy | **Buzzard** | 3 L, 2 M | 1 burst, thickest | stands in the middle, chooses which guns to feed |
| transport | **Pelican** | 2 S | shield, flares, friends | keeps rocks between |

**The heavy ships' right: a steady gun.** Whoever fires a large gun is thrown off for a second; heavy ships are not. Price: the gun glows for 0.6 seconds before it fires, everybody sees it, and there is no burst from then until 1.5 seconds afterwards.

**Guns.** A larger one is larger in each shot, and slower, rather than simply stronger. A mount takes its own size or one smaller. Every group has its own mark for aiming ahead.
**Burst to arrive, coast to shoot, burst to leave.** What a burst has given fades over some 5 seconds instead of at once: that gives a heavy ship about 4 seconds to shoot in a pass, against half a second.
**One store of energy** for all guns, in place of today's heat bar and not beside it. The power keys stay; whoever does not touch them loses little.

## The raiders

Counted in points, not heads: a light one shooting from ahead costs little, one from behind more, a heavy one most, and a fight has a purse of points by difficulty. Nobody shoots from out of sight without being heard, at most one at a time. Each pass ends with two seconds of nearly straight flight: his chance.

| Kind | It asks | One knows it by | Answer |
|---|---|---|---|
| **Hound**, today's light one | can you shake me off? | twin engines, a whine behind one | brake, burst, a rock |
| **Lancer** | step aside, or trade? | one bright lamp, a rising howl | aside, then into his engines |
| **Gnats**, three to five | have you anything small? | a cloud of sparks | scatter gun, laser |
| **Needle** | whose line are you in? | a thin line and a glint from a rock's edge | leave it, come round behind |
| **Bulwark**, today's heavy one | can you get behind me? | a dark plate ahead, a deep drone | round to his engines |
| **Slinger** | cover, or go and get him? | hangs still, the tone of a lock | a rock, then a burst at him |
| **Sower** | must you follow? | a string of blinking mines | cut the corner |
| **Warden** | whom first? | a band of light to the one he protects | him |

Each is met alone before it comes in pairs. Danger goes by place and job, and is said beforehand; nothing silently keeps pace with his ship.
**Rivals**: at most five people with names who come because of how he flies, are heard of first, then seen, then fought, and have a life afterwards. Serious, no jokes.

## Battles of large ships

Philipp remembers FreeSpace 2 for "the scale and battles of the ships and capital ships". How it does that, for one pilot in a small fighter:
- Its fighters are 14 to 20 metres, a corvette some 700, a destroyer 2 kilometres, the two largest 6. **Ours are too short for our speed**: at 180 m/s one is past a corvette of 150 metres in 0.8 seconds, there it takes nine.
- The great beams are **not meant for him**. They are announced by radio, glow, burn for seconds, and then there is a long silence. A wing of 18 enemies comes three by three; at most a dozen or so small ones are there at once.
- **He takes one part off the giant** (a beam, the engines, the flak), and the next battle remembers it: how badly his side's flagship fares depends on how many guns he has silenced the day before.
- Its own mission makers warn of the opposite: fleets thrown together, in which the player changes nothing.

For us: first one battle with a ship of about 700 metres, in which he takes one part away. That also builds what a capital ship of his own will need one day.

## The workshop, money, loss

- **Try before paying**: the Watch lends a medium ship for a job; and in the workshop one can fight chosen enemies without a risk.
- **One limit in the workshop**, a load for each hull, tight for light ships. What is built in is felt a little in turning. Parts from wrecks may be better but heavier, which gives one a reason of one's own to want the next hull.
- **First new ship within about two evenings, later ones about four each.** Kite 5,000, Raven and Merlin 9,000, Pelican 12,000, Harrier 14,000, Gyrfalcon 24,000, Buzzard 30,000, Petrel about 70,000: to be set by what his evenings really bring.
- Ships are kept as they are, free, ready at once. A lost one comes back for a small part of its price; the cargo is gone.
- **The board says what waits and which ship suits it**, and pays more for coming small, rather than forbidding large ones.

## In which order

1. **The fights**: points instead of heads, three to four raiders at once that hit less, Lancer and Gnats, the starter's new numbers. He can fly that before any new ship exists.
2. **Sizes of guns, two groups, one store, and two ships**: Harrier and Gyrfalcon, first as rough hulls to find out whether they are fun, then the real ones. A loan from the Watch to try them.
3. **Money, jobs, loss**, the other raiders, the first rival.
4. **The first battle** around a large ship.
5. **The other ships**, one by one.

## Not known

Hours from ship to ship in any game; how long a stagger or a beam's warning lasts in seconds; whether one store of energy can be read well from the cockpit. We have to find these out by flying.
Two things in the notes are from few voices: what players say of Galaxy Unwritten (37 reviews of 696) and which missions of FreeSpace 2 nobody forgets (about five people).

## Questionnaire

The first answer is always my pick. Whatever is left out, I take the pick. By text it is enough to write "4b, 10a".

**His ship**
1. How poor should the first ship be? a) a third less firepower, same handling b) half the firepower c) only a little weaker than today
2. What happens to the weapons he has bought? a) they stay, as small ones b) money back

**How ships differ**

3. How much worse do heavy ships turn? a) clearly: half as fast as light ones b) a little: about a quarter slower c) much: a third of the speed
4. Aiming? a) small guns follow the pointer far, large ones less, the huge one looks where the nose does b) all follow the pointer, as today c) all look where the nose does
5. Triggers? a) two groups, both at once gives a third more b) everything on one trigger c) three groups or more
6. Energy? a) one store for all guns in place of the heat bar b) one store for guns and shield together c) as today
7. How special are guns? a) strongly: one that breaks shields hardly scratches hulls b) mildly, as today
8. What may only heavy ships do? a) fire large guns steadily, with a visible charge b) hold up a thick bow for some seconds c) turn damage they take into one great shot d) nothing of the kind
9. Special abilities? a) first only that one, others when flying is fun b) one for every ship from the start c) none

**Enemies**

10. How many at once? a) three or four, each less deadly b) two, as today c) few, but very strong
11. Which new kinds first? (several) Lancer, Gnats, Needle, Bulwark, Slinger, Sower, Warden. My pick: Lancer, Gnats, Bulwark
12. What makes it harder? a) places and jobs, and one is told b) it grows with his ship
13. Rivals with names? a) yes, few and serious b) later c) no

**The climb**

14. Which new ships first? a) Harrier and Gyrfalcon b) only the Harrier c) only the Gyrfalcon d) the Merlin
15. When does he own his first new ship? a) after about two evenings b) after one c) after about five
16. Trying a ship before buying it? (several) on loan for a job; a practice fight in the workshop. My pick: both
17. What does losing a ship cost? a) a small part of its price and the cargo b) only the cargo c) the ship is gone
18. The workshop's rule? a) sizes of mounts and one limit for weight b) only sizes c) deeper: energy, weight and heat
19. Better but heavier parts from wrecks? a) yes, after the first new ships b) from the start c) no

**Large battles**

20. When? a) after the first two new ships b) before them c) only with a capital ship of his own
21. How large are the largest ships? a) 700 metres first, 2 kilometres later b) up to 300 metres c) several kilometres at once

**And**

22. What must on no account happen? What did I forget?
