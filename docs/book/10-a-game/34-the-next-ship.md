# The next ship

{{figure: figures/10-next-ship.png}}

## Why

Somebody who begins in a small and half as strong ship needs something to long for, and it must not be a bigger number. The plan for it was agreed on before anything was built: each ship gives the hands something else to do, and a dearer one never feels worse to fly. This is the first step: a heavy fighter that one can buy, and in every ship one thing that no other can do.

## The idea

**A key that belongs to the ship.** `B` does another thing in each of them. The Gnat, with which one begins, gives its old engine [a kick](45-a-seat-beside-the-engine.md) and then coughs. The Sparrow *goes dark*: for four seconds missiles and raiders have lost it. The Harrier has a *snap turn*: its nose comes round at once while it drifts on as it flew, so whoever sat behind it looks into all of its guns. Both have a price at once and not only a clock: the shield is open meanwhile, and what hits then goes into the hull. So neither is a button that one presses whenever it is ready.

**Several ships, one purse.** What he flies stands where it always stood, in the purse: weapons, upgrades, fuel. The other ships are parked, each with its own. Changing ships exchanges the two. Everything else in the game goes on asking the purse, and did not have to learn that there is more than one.

**Try it, see it, then pay.** The ship that he looks at in the list stands in the hall, life size. In the room for training there is one fight in a Harrier for whoever has none.

## The details

**Hidden is one question.** `hidden(ship)` is asked by everybody who chooses somebody to shoot at: pilots, gunners, captains, missiles and the marks on the glass. A raider whose man has gone dark forgets him as if he were lost, and turns to somebody else or circles; when he is there again his turn is given to him anew. The same question hides ships that are still falling out of fast flight.

{{code: src/game/sim/ability.cpp#ability}}

**The same order of mounts in every ship**: what shines, what throws something, and then the rest. The Harrier's two lasers are one choice with one price. At first its large gun was the first of the list, and everything that knew "the first mount is the laser" was wrong about it.

**What it costs.** The first new ship shall cost what five evenings bring. How much that is nobody knows before it has been played, so the game writes it down when a window closes. The first number came from Philipp's own pilot: about 12,000 in three evenings, two large jobs among them. So the Harrier costs 22,000 for now. A ship that is lost comes back for a twentieth of its price, and what somebody cannot pay he owes.

## In our code

{{file: src/game/sim/ability.h}} has the abilities, {{file: src/game/life/purse.h}} the table `kOwn` and what is parked, {{file: src/game/life/workshop.cpp}} the list of ships and what is said about them, {{file: src/scenes/space/workshop_shown.cpp}} where the eye stands for each of them. While he looks at another ship than his own, the picture is made from a copy of the world in which his ship is of that kind.

## Checking it

`game_ability`: a missile loses its target, engines and guns are silent, the shield is open and comes back whole; 0.7 seconds turn the nose by 168 degrees instead of 37; in six fights 18 raiders attack before, none while he is dark, 18 afterwards; and no other ship can do any of it. `game_climb`: too poor, bought, fitted, saved, read again, changed back, too full for the smaller hold, lost with and without money, tried without owning it, and flown by itself into all ten berths without touching anything.

How strong it is was measured with a pilot of our own, 150 fights each: three Skuas are beaten in 87 of 100 fights instead of 65, a Bulwark in 59 instead of 11, and the best that raiders have in none, as before. That leaves something for the ships after it.

## What went wrong

**The robots in the hall** were built around a small fighter, and stood in the wings of a broad one. They are things of their own now, with another place for each width.

**The quay in the hall.** The list of ships had always shown the corvette at her quay, whatever one looked at. The first picture of the Harrier's page was a beautiful picture of the Petrel.

**Somebody else's pilot.** In the hall one looks through the ships, and the one on the pad becomes another each time. It keeps its number, since to everybody else it is still the player's. But what stands on the stage was remembered by that number alone: a fire, panes or a pilot that was there already was only moved. So whoever looked at the Gyrfalcon after the Harrier saw it with the Harrier's fire, panes and pilot, and a Sparrow that became a fighter kept its worn paint. Only the large hulls were right, because each kind has a list of its own. Now a thing remembers of which kind its ship was when it came (`follow` in {{file: src/scenes/space/fight_shown.cpp}}). The test {{file: src/scenes/space/test_shown.cpp}} needs no card: a stand-in for the renderer writes down what comes and goes, and after each change from one of eight ships to another the same things have to stand there as if he had come in it. 22 of 56 changes were wrong.

## Further reading

- The plan and what comes next: `docs/superpowers/plans/2026-12-30-the-climb.md`.
