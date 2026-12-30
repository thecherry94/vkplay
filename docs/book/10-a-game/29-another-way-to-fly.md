# Another way to fly

{{figure: figures/10-lance.png}}

## Why

Money that buys nothing one feels is a score. The yard sold more room and more fuel; what one did in a fight stayed the same whoever had how much. So there are other weapons to buy now, two for each of the three hatches that a fighter has. The easy way would have been the same laser with larger numbers, and after three of them nobody could go back. A weapon that is worth its
price asks for something else instead.

## The idea

**A sentence before a number.** Each weapon began as what somebody has to do with it. *Get close, closer than you like*: a scatter gun. *Aim first, then hold your breath*: a lance. *Bring it close to something large*: a torpedo. The numbers were then looked for until the sentence was true, and where two weapons had the same sentence, one of them went.

**One machine, other settings.** There are not nine kinds of code. A laser shines while its trigger is held. Give it a time that it shines, a time from one such moment to the next, and a time that the trigger is held before it begins, and the same few lines are a pulse laser or a lance. A gun fires pieces with a spread; one piece and no spread is what it was before.
Missiles leave in salvos of one or of four.

## The details

{{code: src/game/sim/weapons.cpp#laser-in-hits}}

**What a shield does not stop.** A third of the lance goes through. So the points of a hit are divided first, the shield takes its share of the rest, and what is left of it goes on together with what it could not stop. With a share of zero it is the old calculation to the last bit, and the tests of the old weapons passed without a change.

**Heat that is shared.** The rail gun takes its power where the lasers take it. Whoever has both and pulls both triggers sits in a hot ship after three bolts. That is a price without a number on any screen.

**What it costs.** The old weapon is taken back for seven tenths. A swap there and back always loses something, so nobody lives from it, and nobody is afraid to try one.

## In our code

{{file: src/game/tests/test_arms.cpp}} holds each weapon to its sentence. The numbers stand in `assets/game/tuning.txt`, one block for each weapon, and are read again while one flies. What the workshop says and asks is in `kArmsForSale` (`src/game/life/purse.cpp`).

## Checking it

`game_arms`: a pulse is dark most of the time and wins over a beam in 20 seconds, not in three; a lance that is let go too soon has done nothing; of fourteen pieces 14 hit a fighter at 200 metres, 3 at 500 and none at 1,100; a torpedo takes 26 percent of a corvette and never catches somebody who flies away.

`check_fight fights=200 arms=2,0,0` lets a pilot of middling skill fly with a lance. With what a ship is built with he wins 56 to 58 fights of 100, with one other weapon 57 to 69, and with three of them at once 75. The scatter gun was at 73, was made weaker, got a narrower spread for another reason and stood at 80: the last look has to come after the last change. Now it is at 64. He flies no differently for having another weapon, so this says only that none is useless and none wins alone.

## What went wrong

**Nobody could see a second of it.** Two pictures of the lance showed nothing at all, taken in the half second after a hit. A film of two seconds had everything: a ring that closes, light that gathers at the barrels, the hit. What lasts a tenth of a second is looked at in films.

**A trail that began behind the ship.** A bolt flies 50 metres in a step of the rules, and is drawn between two steps. In the first of them that is behind the muzzle. Now it is drawn only as far as it has flown.

**A file that somebody else was reading.** The new numbers were written while the tests of the version before were running, and fourteen of them failed in a third of a second each, for they knew no such numbers. A checkout belongs to one thing at a time.

## Further reading

- Marc LeBlanc, Robin Hunicke, Robert Zubek, "MDA: A Formal Approach to Game Design and Game Research", 2004: from what somebody is to feel back to the rules.
