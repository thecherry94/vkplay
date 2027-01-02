# Room for two wishes

{{figure: figures/10-fitting.png}}

## Why

Everything in the workshop was a question of money. Whoever had enough bought all of it, and then every Harrier was the same Harrier, and there was nothing left to think about. With limits a ship is a decision: a hunter, a tank, a trader. And two pilots have two different ships.

Limits are also where beginners stumble in other games of this kind. They stand before a table of forty numbers, buy something, and learn afterwards that it does not work. So the question was not only which limits, but how somebody sees them who has never heard of them.

## The idea

**Energy.** The reactor of a ship gives so much, and each weapon and each part takes some of it. What does not fit cannot be bought. What is left over is not wasted: the guns recharge faster.

**Weight.** A hull carries so much. What does not fit cannot be bought, and what does fit is felt: a light ship turns and speeds up faster, a full one slower.

**Heat.** How long somebody can hold all triggers until the guns are too hot. It forbids nothing. It is a clock that one can read before the fight and not in it.

**Two wishes, not four.** That is the whole measure for the numbers. Call it a wish when somebody wants the best of something: the lance, the rail gun, both steps of the shield coils. As it was built a ship uses about six tenths of what it has. Any two wishes fit into what is left, and four hardly ever do. Everything at once would need up to a third more energy than there is, and one and a half to 1.7 times the weight.

**As built, nothing has changed.** All that fitting does is counted from the ship as it left its yard. There the factor is one, not nearly one, and so every fight, every test and every habit from before is still true.

**The way back is always open.** If a ship has limits, one must be able to change one's mind. Everything that can be bought can be taken out again, for seven tenths of its price, as weapons could be before.

**Somebody else has thought about it already.** At the top of the list stand three ready-made fittings: for a fight, for trade, for long trips. One button exchanges everything. Whoever never wants to think about energy takes one of them.

## The details

{{code: src/game/life/fitting.cpp#fitting}}

**Whole numbers.** What a thing takes is its number in `tuning.txt` times the size of its mount, 1, 1.6, 2.4 or 3.4, as with prices, and then it is rounded. Not at the end, on the screen, but for each thing. Otherwise a pilot reads 31 and 4 and 36, and trusts nothing any more.

**Parts are as large as the ship.** Coils for a Buzzard are larger than those for a Sparrow: a step counts as much as the largest mount of the ship says.

**From one point to two others.** Turning is 1 as built, 1.10 with the lightest weapons and no parts, 0.88 with all that the hull carries, and straight in between. Above the limit the line just goes on. That is for pilots from before there were limits: a Harrier with everything in it turns 31 % slower and recharges 19 % slower, but nothing was taken from anybody.

**May he have it?** If all of it fits afterwards, yes. If not, only if it takes no more energy and no more weight than what he has now. This one sentence is for both: nobody can go above a limit, and whoever is above it can go down on every way, in any order.

**Advice that is true.** "Needs 1 more energy" says why, but not what to do. So the yard tries it: a step less of each part, two of them, the same weapon in a mount that he aims himself, another weapon there or elsewhere. What fits in the end is said in one sentence: *To make room: one step less for the engines, or aim the lance yourself.* Nobody has written that sentence for this case.

{{code: src/game/life/fitting.cpp#fit-helps}}

**Wishes in place of lists.** A ready-made fitting is no list of parts for each ship, since there would be one wrong list with each new ship. It is a few wishes in their order, and each is fulfilled as far as there is still room.

{{code: src/game/life/fitting.cpp#ready-made}}

**Nothing to save.** What a ship takes and what that does follow from what is in it. So not a word was added to the file of a pilot, and there is no old file that lacks one.

## In our code

{{file: src/game/life/fitting.h}} has the rules, the advice and the ready-made fittings. What they do to a ship is three numbers in `Ship::fitted`, which are 1, 1 and 0 for everybody but the player. `src/game/life/workshop.cpp` puts all of it into words and bars, `Pen::limit` draws a limit in the way of each look: what it is now, what it would be, and hollow what would be free again. The numbers stand in `assets/game/tuning.txt`, `<ship>.reactor`, `<ship>.carries` and `fit.*`. A new ship for sale needs its two, and the test says so by their names if they are missing.

## Checking it

`game_fitting` goes through all 26,244 ways to fit each ship (4,374 for the Shrike, whose large gun nobody can take out, and 2,916 for the Gnat, which carries no missiles). From every one, above a limit or not and without a credit in his pocket, a pilot can go back to the weapons the ship was built with. No exchange leaves him with more than he had. Each piece of advice is followed, and then it has to fit. The heat is measured by somebody who holds the triggers until the guns are too hot. And for 400 ships with a reactor and a hull out of thin air the ready-made fittings fit, too.

`game_save` reads a pilot of the last evening before there were limits, who has bought everything for all five ships: he keeps all of it, flies, is told, and has all of it the next evening. `game_workshop` stands before the screen, is refused, does what it is told, and gets it. `hud_workshop` asks of each of these screens, in three looks and on four shapes of picture, whether words lie over words and whether a click finds what it is on.

And `check_fight outfits=100 skill=0.8` flies them: each ship as built, with each ready-made fitting, with all weapons that fit, and with the lightest ones.

The best way to read it is by columns. Won of 100 fights, and the seconds until then (where nobody wins, until it was over), with our own pilot at skill 0.8; *turns* is against the ship as built:

| Ship, fitting | Turns | Two Skuas | Three Skuas | Lancer | Six Gnats | Bulwark | Their best | All |
|---|---|---|---|---|---|---|---|---|
| **Sparrow**, as built | 1.00 | 99 / 46 | 92 / 156 | 100 / 76 | 100 / 95 | 27 / 145 | 0 / 32 | 70 |
| for a fight | 0.94 | 100 / 18 | 100 / 70 | 100 / 55 | 98 / 185 | 49 / 82 | 0 / 33 | 74 |
| for trade | 0.92 | 100 / 56 | 96 / 155 | 100 / 72 | 100 / 134 | 24 / 157 | 0 / 34 | 70 |
| for long trips | 0.92 | 100 / 56 | 96 / 155 | 100 / 72 | 100 / 134 | 24 / 157 | 0 / 34 | 70 |
| all weapons | 0.95 | 100 / 24 | 96 / 67 | 100 / 38 | 100 / 116 | 38 / 95 | 0 / 29 | 72 |
| the lightest | 1.04 | 100 / 58 | 89 / 155 | 100 / 74 | 100 / 89 | 27 / 161 | 0 / 35 | 69 |
| **Harrier**, as built | 1.00 | 100 / 6 | 98 / 33 | 100 / 30 | 88 / 240 | 94 / 42 | 1 / 103 | 80 |
| for a fight | 0.94 | 100 / 6 | 100 / 24 | 100 / 20 | 67 / 296 | 100 / 21 | 13 / 68 | 80 |
| for trade | 0.91 | 100 / 6 | 99 / 35 | 100 / 36 | 87 / 237 | 97 / 37 | 4 / 110 | 81 |
| for long trips | 0.91 | 100 / 6 | 97 / 34 | 100 / 33 | 91 / 214 | 97 / 37 | 1 / 85 | 81 |
| all weapons | 0.95 | 100 / 9 | 99 / 33 | 100 / 11 | 7 / 363 | 97 / 37 | 5 / 62 | 68 |
| the lightest | 1.06 | 100 / 6 | 100 / 38 | 100 / 31 | 97 / 143 | 98 / 35 | 1 / 56 | 83 |
| **Gyrfalcon**, as built | 1.00 | 100 / 10 | 100 / 36 | 100 / 37 | 95 / 265 | 99 / 52 | 1 / 104 | 82 |
| for a fight | 0.94 | 100 / 6 | 100 / 28 | 100 / 33 | 78 / 278 | 98 / 38 | 4 / 85 | 80 |
| for trade | 0.92 | 100 / 19 | 99 / 50 | 100 / 40 | 86 / 295 | 94 / 66 | 0 / 42 | 80 |
| for long trips | 0.92 | 100 / 20 | 100 / 46 | 100 / 38 | 85 / 274 | 97 / 66 | 0 / 44 | 80 |
| all weapons | 0.95 | 100 / 47 | 97 / 90 | 100 / 20 | 10 / 295 | 60 / 96 | 0 / 45 | 61 |
| the lightest | 1.07 | 100 / 9 | 100 / 29 | 100 / 35 | 98 / 167 | 99 / 49 | 0 / 48 | 83 |
| **Shrike**, as built | 1.00 | 100 / 17 | 92 / 74 | 100 / 40 | 47 / 407 | 98 / 45 | 0 / 41 | 73 |
| for a fight | 0.95 | 100 / 6 | 100 / 42 | 100 / 37 | 30 / 391 | 100 / 33 | 2 / 75 | 72 |
| for trade | 0.92 | 100 / 17 | 86 / 84 | 100 / 47 | 60 / 312 | 93 / 65 | 2 / 160 | 74 |
| for long trips | 0.91 | 100 / 17 | 89 / 88 | 100 / 54 | 64 / 267 | 89 / 63 | 4 / 116 | 74 |
| all weapons | 0.98 | 100 / 7 | 97 / 35 | 100 / 34 | 44 / 294 | 98 / 32 | 2 / 94 | 74 |
| the lightest | 1.06 | 100 / 16 | 97 / 69 | 100 / 39 | 83 / 248 | 98 / 37 | 3 / 94 | 80 |
| **Buzzard**, as built | 1.00 | 100 / 9 | 91 / 47 | 100 / 37 | 98 / 36 | 78 / 79 | 0 / 46 | 78 |
| for a fight | 0.93 | 100 / 19 | 98 / 53 | 100 / 28 | 75 / 218 | 100 / 32 | 11 / 73 | 81 |
| for trade | 0.93 | 100 / 7 | 91 / 36 | 100 / 39 | 99 / 32 | 88 / 67 | 0 / 46 | 80 |
| for long trips | 0.92 | 100 / 7 | 98 / 47 | 100 / 40 | 97 / 34 | 94 / 64 | 0 / 44 | 82 |
| all weapons | 0.95 | 100 / 22 | 97 / 65 | 100 / 31 | 44 / 332 | 98 / 32 | 9 / 72 | 75 |
| the lightest | 1.04 | 100 / 7 | 92 / 33 | 100 / 36 | 100 / 23 | 78 / 60 | 1 / 128 | 79 |

Nothing is the best in every column. In a Sparrow a lance ends the fight against two Skuas after 18 seconds instead of 46, and in a Harrier it beats the best that raiders have 13 times instead of once; but against six Gnats it does worse than everything without one. All weapons at once is a mistake in a Harrier and in a Gyrfalcon: 68 and 61 of 100 fights instead of 80 and 82. Of what is sensible, the ship as built and the three ready-made fittings, the slowest needs between 1.1 and 1.4 times as long as the quickest; only in the Buzzard it is 1.9 times, since its lance needs 218 seconds for six Gnats and everything else half a minute. Three Skuas are what waits on the way, and nine of ten of these fights are won in any case. So they were flown 400 times more for each: as built, for trade and for long trips a Sparrow wins 94, 93 and 93 of 100, a Harrier 99, 97 and 99, a Gyrfalcon always but for one or two in 400, a Shrike 92, 94 and 94, and a Buzzard 95, 96 and 95. That is the same.

One thing in it is no good news. The lightest ship of all does very well, and mounts that are aimed by hand, which are left out here, do even better: a Harrier with two of them needs 19 seconds where the others need 70. But our pilots aim better than a hand does, and they do so with or without all of these rules.

## What went wrong

**The fitting for a fight fought worse.** Its first version took whatever still fitted: racks, nozzles, more racks, until the hull was full. A Harrier fitted for a fight won 79 of 100 fights, one as it was built 80, and against six Gnats 63 instead of 92. What had been put into it because there was room made it turn 9 % slower. Now it has four wishes, and 13 tonnes are left over on purpose.

**A number that nobody would believe.** The second version had a pulse laser and a rail gun, and our pilots won a little more with them. On the screen it said *For a fight*, and below it: *damage a second, 21 % less than what you have*. Both were true, since a rail gun is good because of what it hits and not because of how much. But somebody who has never heard of any of this reads the title, reads the number, and trusts neither. The lance says 2.2 times, and it is weak against Gnats, which are quicker than a lance. That stands there, too.

**A clock that was slow.** Two pulse lasers and two rail guns were said to be hot after 4.0 seconds, and they were after 2.6. The heat of a rail gun had been spread evenly over the time between two shots. But it comes with each shot, and the first one is fired at once. Somebody who stood in an empty sky and held all triggers found it.

**Coils that rested in training.** A shield with coils recovers faster, and that stood where money and jobs are worked out, once in a step. A training fight has no money and no jobs, so there the coils did nothing. They belong to the ship now and work wherever it flies.

**Two words for one thing, and one word for two.** The list says *Engines*, and the advice said *Take out the burst nozzles*. Whoever wants to follow it looks for nozzles. Now it uses the names of the list. And a laser had a line *Energy a second* beside a bar that is called *Energy*, and a line *Until it is hot: 5 s* above a clock that said 2.6. Each was right about something else. One has another name, the other is gone.

**Words over words.** What would help came to stand on the last three numbers of the comparison. There is not always room for seven numbers, two sentences, a reason and a remedy. The reason and the remedy count more, so now numbers are left out, from the end.

## Further reading

- Elite Dangerous and EVE Online have both had such rules for many years, and their players have written more about them than their makers. What one learns from them first is how large the help has to be that somebody builds around a good rule.
- [The hall below the pad](30-the-hall-below-the-pad.md) and [Three looks](42-three-looks.md) say how the screens are made on which all of this stands.
