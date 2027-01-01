# Fitting: energy, weight, heat

Out of the approved design of 2026-12-30 (`ships-and-fights-design.md`): "what the reactor gives, what the hull carries, how much heat it sheds. Three bars, what is and what would be; too much of energy or weight cannot be bought, more weight is felt in turning. Three budgets are where beginners stumbled in other games, so the workshop also offers a good fitting for each ship with one key."

**What it is for.** Today everything in the workshop is a question of money alone: whoever has enough buys all of it, and then there is nothing left to think about. With limits a ship is a decision: a hunter, a tank, a trader. And two pilots have two different Harriers.

## The rules, in words a player understands

- **Energy.** Each ship's reactor gives so much. Each weapon and each part takes some. What does not fit cannot be bought. **What is left over is not wasted:** it fills the store of the guns faster.
- **Weight.** Each hull carries so much. Weapons and parts weigh something. What does not fit cannot be bought. **A light ship turns and speeds up faster**, a full one slower; as it was built it flies as it does today.
- **Heat.** Says how long he can hold all triggers until the guns are too hot. Never forbids anything; above the mark it warns.
- Goods in the hold do not count. Fuel does not count.

## Numbers (to begin with; the tests decide)

- Energy and weight are numbers in `assets/game/tuning.txt`, per ship (`<ship>.reactor`, `<ship>.carries`) and per weapon and part (`fit.<name>.energy`, `fit.<name>.tonnes`), times the size of a mount (1, 1.6, 2.4, 3.4, as prices). A pair counts once, as its price does.
- As built, a ship uses about two thirds of both. All upgrades and the dearest weapons at once would need about one and a half times what there is. Every ship leaves room for two real wishes, not for four.
- Left-over energy: up to +30 % in filling the store, in proportion. Weight: turning and acceleration from +10 % (stripped) to -12 % (full), 0 as built. What is above a limit (an old pilot) goes on flying: store and turning get slower in the same proportion, and nothing may be added until it fits.
- Raiders and everybody else fly as today.

## The workshop

- **The three bars** have their place at the foot of the screen already (`HudFacts::Shop::budgets`, `Pen::limit`): what is, and lighter what would be with the thing he looks at. Energy in whole numbers, weight in tonnes, heat as "6 s until hot". In words beside what he looks at, one line: what it changes ("turns 4 % slower", "store fills 6 % faster").
- **Taking out.** Who has limits must be able to change his mind: an upgrade can be one step lower or out, for 70 % of its price, as weapons are. So a place for an upgrade offers all its steps, "as built" among them.
- **If it does not fit,** the button says why in plain words, and the line below says what would help: "Needs 4 more energy. Take out a step of shield coils, or choose the pulse laser."
- **Ready-made fittings**, one place in the list, at its top: three for each ship, with a name that says what for (for a fight, for trade, for long trips), each with what it does and its price for him, against what he has now. One button. They are computed from what there is, so they always fit, and a fitting he cannot pay for shows what is missing. Whoever never wants to think about energy takes one of these and is never worse off than with a random pile.
- Screens are for people: about six things to choose at a time, plain words, one button, no table of numbers that he has to add up himself.

## Checks

- Nobody gets stuck: from every state that buying can reach, and from every old save, everything can be taken out again and something else put in; money is never made by it.
- Every ready-made fitting fits its ship, for every ship; and wins its kind of fight at least as often as the ship as built (`check_fight`).
- No fitting wins everything: over the six practice fights no single one is the best in all of them, and the best against the worst sensible one differs by less than a factor of two in time.
- As built a ship flies and fights as before, to the bit (`game_*`, `check_fight`).
- Save and load, old saves without these words included; a damaged one is refused as today.
- The screens in all three looks with the longest words (`hud_workshop`), a click finds what it is on.

## Not now

Better reactors and radiators as parts; parts from wrecks; the corvette.

## As it was built (2027-01-01)

Where the design left something open, or the tests said otherwise:

- **As built is the zero of everything.** A ship as it left its yard uses 59 to 67 % of both and flies as before, to the bit. Left-over energy gives 30 % between a reactor that feeds nothing and one that is used up; counted from "as built" that is 4 % faster with the lightest weapons and 10 % slower when all of it is used.
- **Everything at once** needs 1.15 to 1.32 times the energy and 1.49 to 1.73 times the weight. Any two wishes fit (the best of a weapon, or both steps of a part); four of them in one case of twenty at most.
- **Above a limit** whatever takes no more energy and no more weight than before may still be exchanged, or an old pilot could not swap a rail gun for an autocannon before he had sold his tank.
- **Steps are chosen directly:** "as built", I or II, each with what it costs or brings from here. The sentence "the first has to be in before the second" is gone.
- **Parts are as large as the ship** (as its largest mount), and a mount that he aims himself takes a fifth less.
- **Ready-made fittings leave room.** Filled up to the limit they fought worse than the ship as built. The one for a fight is weak against Gnats, and says so.
- **Advice uses the names of the list** ("one step less for the engines"), and is tried out before it is given.
- **Shield coils work in training** now: they belong to the ship and no longer to the purse.
- **Nothing is saved**, since all of it follows from what is in the ship.
