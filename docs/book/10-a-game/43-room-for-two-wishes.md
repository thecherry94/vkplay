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

`game_fitting` goes through all 26,244 ways to fit each ship. From every one, above a limit or not and without a credit in his pocket, a pilot can go back to the weapons the ship was built with. No exchange leaves him with more than he had. Each piece of advice is followed, and then it has to fit. The heat is measured by somebody who holds the triggers until the guns are too hot. And for 400 ships with a reactor and a hull out of thin air the ready-made fittings fit, too.

`game_save` reads a pilot of the last evening before there were limits, who has bought everything for all five ships: he keeps all of it, flies, is told, and has all of it the next evening. `game_workshop` stands before the screen, is refused, does what it is told, and gets it. `hud_workshop` asks of each of these screens, in three looks and on four shapes of picture, whether words lie over words and whether a click finds what it is on.

And `check_fight outfits=100 skill=0.8` flies them: each ship as built, with each ready-made fitting, with all weapons that fit, and with the lightest ones.

TABLE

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
