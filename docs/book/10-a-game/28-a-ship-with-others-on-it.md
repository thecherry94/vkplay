# A ship with others on it

{{figure: figures/10-corvette.png}}

## Why

Until now every ship in a fight was a fighter or little more. Whoever wants super-destroyers one day begins with something that is eight times as long as a fighter, shoots to all sides, and does not go up in
a flash: a corvette of 150 metres.

## The idea

**A turret is a ship.** It has a place, a nose, a hull and somebody who aims it, and all of that a ship has already. The raiders' nest had turrets that are ships which cannot fly. On a corvette they ride:
`Ship::rides` names who carries them, and after everybody has moved they are put where their mount is. So they can be chosen, hit, lost and shown on the display, and no other rule had to learn about them. A
ship may carry thirty-two.

**One shield for all.** A turret has none. As long as the ship below it has one, whatever hits the turret is paid by that. That makes the order of a fight: first the shield, then the turrets on the side from
which one comes, or the engines from behind.

**A captain is no pilot.** His ship turns by seven degrees a second. He thinks twice a second, keeps whom he fights nine hundred metres away and shows him his side, where most turrets see him.

**It breaks up.** With no hull left it does not burst. For six seconds one thing in it after the other does, then it falls into eight pieces, and each begins where it was in the ship.

## The details

What rides goes and turns with its ship. Its up is always the deck's, or its barrels would lie across each other after a few turns; and it looks no deeper than six degrees below its deck.

{{code: src/game/sim/world.cpp#rides}}

{{code: src/game/sim/weapons.cpp#covered}}

{{code: src/game/pilots/captain.cpp#captain}}

**How it looks.** Sixty pictures of Elite Dangerous at one pixel to one said what ours lacked: there, plates are few, ten to twenty-five metres long, with corners cut at an angle, a raised rim and a sunken
field with fine lines. Between them lies a dark band with the machines. A first draft with plates of random size and colour had as many parts and looked like a patchwork. `Field` in
{{file: tools/space/capital.py}} draws such a plate on any side of a hull. Rooms with people behind the windows, railings one metre high and numbered doors say how large it is.

**Nothing is baked.** The materials repeat, each with its true size in metres, so a rivet is as large on a corvette as it will be on a station, and all three ships are made in four seconds. A fighter with a sheet of its own takes
four to five minutes.

## In our code

`fight_capital` puts a ship into a fight with its captain and somebody at each turret. Where the turrets sit is in `assets/game/hulls/mounts.txt`, and once more in {{file: tools/space/corvettes.py}}, which
builds their sockets.

Rook Control sets a price on the raiders' corvette. It waits forty-two thousand kilometres from Kestrel; whoever flees finds it somewhere else. After 45 seconds of fight two of the Watch come, and after 95 their own
corvette, if they think well of the player.

## Checking it

`game_corvette`: turrets stay on their mounts to a millionth of a metre while the ship turns, none looks through its deck, a shot at a turret costs the shield of the ship first, it breaks up for six seconds and takes
everybody with it. Three fighters who fly by themselves win 6 of 12 fights, in 89 seconds each. And somebody takes the job, flies there, wins and is paid.

## What went wrong

With the first numbers three fighters won 12 of 12, in 43 seconds and without a loss. With shots of 6 points instead of 4.2 they lost all twelve: with six guns on one target there is little between
harmless and deadly.

Fighters steer clear of others by the distance between their middles. For something 150 metres long that is much too little, so whoever attacks adds its reach.

Explosions became smoke at once. Gas now cools a fifth more slowly and is whiter while it is hot, and a large burst throws seven balls of fire instead of four.

One more patrol shuffled who flies where around Kestrel, and two tests failed that had passed by luck. Whoever climbed steeply turned his nose by 230 degrees a second as he passed the vertical, where the direction over
ground turns round within no time; now he looks where he looks on average over two and a half seconds, and it is 110. And whoever fled felt a blow of 38 m/s where the mean over his way stopped growing.

{{code: src/game/life/life.cpp#past-the-vertical}}

## Further reading

What makes large things look large: "Interstellar Illusions" of 99% Invisible, on the small parts of models in films.
