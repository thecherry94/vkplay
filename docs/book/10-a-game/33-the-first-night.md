# The first night

{{figure: figures/10-first-night.png}}

## Why

A game in which one starts with a worn ship and four tonnes of parts has to say what it is about before it lets one carry them. Philipp asked for it in his own words: "one of the first main story missions to be a big epic space battle so new players right away understand what this game is going to be about". So a new pilot begins in the middle of what he will need weeks to come back to: a good ship, a side, and two
giants. Then he loses all of it, and wakes up at a post that nobody has registered.

He also remembered FreeSpace 2, "something about the scale and battles of the ships and capital ships". What that game does with a pilot in a small fighter is written in our research, and the night follows it.

## The idea

**The great weapon is not meant for him.** The beam of the black ship costs a corvette everything and a giant a quarter. It warns for six seconds, glows for three, burns for four, and is silent for three quarters of a minute. The line is fixed when it begins to glow. Whoever dies in it has been told by the radio, by a sound, by light and by a word on the glass.

**He takes away one part.** A fighter cannot fight 700 metres. But the beam has a mouth, a shield lies before the mouth, and two generators feed the shield: those are as large as something one can shoot, and one sees their power run to it. Whether he breaks it decides whether nine hundred people get to their boats. The ship is lost either way.

**Beats, and between them an ordinary fight.** The night is a list of ten: patrol, two strays, it falls out, the first beam, the two giants, the shield, the mouth, boats, the way home, black. Each ends by something that happens or by a clock, whichever comes first. So nobody can be stuck in it, whether he flies away, does nothing, or is lost in the middle. Everything else is what the game does anyway: raiders with a purse, wingmen, turrets.

**A world set aside.** A practice fight already had to put the real world away and bring it back. The night uses the same two functions. Whoever has a pilot can remember it without risk, and whoever closes the game in the middle of it was never away.

## The details

{{code: src/game/sim/great.cpp#great}}

**Where a beam ends.** Large ships stop it, small ones do not. Along the line a point goes forward by four fifths of the distance to the measured hull, until it is inside. A hull that somebody has built is then what one sees glow, not a ball around it.

{{code: src/game/story/night.cpp#beats}}

**Nobody steers a giant.** Where it is follows from the time alone, and the black one turns its bow by seven degrees a second to whoever its beam is meant for, but never while it glows. Their turrets, the generators and the mouth ride on them as turrets ride on a corvette.

**Light that says how large it is.** The Meridian is drawn by some hundreds of windows and a lamp every 34 metres along two edges. The black one has no window. It was too black at first: a silhouette that hid stars, and nothing to aim at. A few weak lamps over its back and between the prongs made a shape of it. They were violet, and Philipp did not want that; now they are a cold white, and what the beam takes before it burns glows like coal until it turns white.

{{code: src/scenes/space/night_shown.cpp#great-beam-shown}}

**Both hulls come from the kit of the corvettes**, with plates of 40 to 60 metres in place of ten, and the Harrier as well: built four times too large, so that its seams and hatches come out in the size of a fighter's, and then made smaller. Its three barrels slid straight out of their houses at first. The player compared that with something one does not want to be compared with, and missed the hatches of his old ship. Now two lids open on each engine, light goes on in the bay, and a laser swings up on its arms; below the nose two doors swing down, the large gun is lowered, and its barrel slides out. Laser and gun are the very models of his fighter, 1.4 and 1.7 times as large: whoever has learnt how a weapon looks and moves finds the same one here. (That was the first Harrier. Since January 2027 it has [another body](39-a-ship-that-turns.md), and weapons on jacks.)

**Out of fast flight.** Ships used to be there from one picture to the next, with a white flash: "At the moment they just like teleport in", Philipp wrote, "the large ship from the mission with the huge ass laser just pooped into existence". To the rules they still are there at once, but for one second nobody can see or choose them, and that second belongs to the eye. A point of light says where. Then the ship shoots in from kilometres behind its place, drawn out to a line, and brakes so hard that it stands; the light on its way stays behind and fades. Those who come together come one after the other.

{{figure: figures/10-tear.png}}

The black ship has six and a half seconds. First dark gas winds itself up about a light, wider and brighter, with lightning in it and a sound that one feels more than hears. Then its middle breaks open and the bow comes; what is left of the cloud drifts apart behind it. The cloud is looked through step by step, like the fire of an explosion: noise that was wound up about the axis, the more the closer to the middle, lit from there through whatever lies between. A bolt is where two seams of noise cross: one of them alone is a sheet and looks like a net.

{{code: src/base/shaders/effects.slang#rift}}

There is no way to cut a ship in two at a plane in this renderer, so all that is out of it is squeezed between the plane and the bow, and grows to its true length while it comes. Nobody has time to measure it.

{{code: src/scenes/space/arrivals.cpp#arrival}}

**Weight.** It used to go from its first place to its last along a curve in time. "It looks like it is driving on rails [...] and not PID controlled by thrusters or whatever." Now it has a place and a direction that it wants, and thrusters that can only push with eleven metres a second for each second, and turn it with two degrees. They push by how much is lacking, and against how fast it moves already, with a little less damping than it would take to arrive without going too far. So it sets off slowly, brakes too late by 56 metres and comes back, and its own beam throws it backwards. The flames at its bow and stern burn as hard as the numbers say.

{{code: src/game/story/night.cpp#thrusters}}

**The beam** is red, and does not end with whoever it breaks: it goes on for more than a second and a half, as far as an eye can follow. And it cuts. While it burns on a corvette a glowing line grows round the hull, from the side that the beam comes from; then there are two halves with hot edges that drift apart, and burst some seconds later. The line is the outline of the hull at that place, found by its measured distances.

## In our code

`src/game/story/night.*` has the beats, `night_words.*` what is said, `src/game/sim/great.*` the beam. {{file: src/game/aside.h}} sets a world aside. The two hulls of 700 metres are brought to the card only for the night, into the berth of a station. `career_begins` says what one has afterwards.

## Checking it

`game_night` flies whole nights, a third of a second each. With nobody at the stick the Meridian is lost with everybody on board in six of six. With a simple pilot who flies at what he is asked to break, her people get out in 11 of 16. No night lasts longer than nine minutes, and never more than ten small ships are there. Every line of the radio is said once at most, and none into another, but for the warning.
`game_great` sends a corvette, a giant and a fighter through the beam, and one fighter past it at 60 metres. `space_new_pilot_selftest` starts the game as somebody who has never flown, in a window, with real keys. In the middle of the battle a picture takes 5.2 ms at 2560x1440 on the RTX 3080, in the median.

## What went wrong

**Why turrets?** At first the mouth could only be hurt when the two batteries beside it were gone. After his first night Philipp wrote: "Just don't understand why the turrets need to be destroyed for the laser mouth to become vulnerable. We should have to destroy the shield generator or something." The rule was the same, but it had no reason. Now there is a shield, and what feeds it can be seen.

**He had won, and nobody told him.** In that same night her people got out, and he was shot down some seconds later. All that he could say of the end was: "Got obliterated." So nobody is blown up any more once the boats are away. His ship is shot to a cripple and drifts, whoever hunted him takes him for dead, and when it is dark one reads who got out.


**She died of the beat before.** The Meridian was lost after the second beam, though each should have cost her a quarter. One line asked whether the time of the beat was up, and had been answered before the beat changed: so the first step of each new beat was late already, and to be late meant her end.

**The guns that stood still.** "The lasers of the mission at night ship don't pivot at all", Philipp wrote: the beams swung to the side, and the guns that made them went on looking ahead. On a fighter the first mount is the laser, so whoever drew the weapons asked the first mount where to look. On the Harrier the first mount is the large gun, which is fixed. Now the first mount that turns is asked. The same line had a second victim that nobody had met yet: a fighter with a fixed laser would have had a gun that did not turn either. And each of the Harrier's two lasers drew its beam out of both mouths. The test that moves every weapon through every position only knew the fighter; it now does the same with the Harrier, and found arms that turned around the wrong point and doors that a turning gun would have touched by 8 cm.

**The shuttle.** With one more post in the traffic, a shuttle crossed the line on which Kestrel's computer brings ships in, and killed the pilot of a test that had nothing to do with it. The first explanation, raiders by chance, was wrong and cost a run of 40 seconds; printing who had hit him took one. Now traffic gives way to whoever is being flown in.

**A name with six letters.** MERIDIAN stood on a part of her side that gets narrower, and the M was inside of it. Letters belong where a hull runs straight.

**Bumps that nobody sees.** Ships touch each other as up to 32 balls that fill their hulls. For a fighter that is exact to a hand's breadth; for 700 metres the balls stood out by up to 15 metres, in the very place where one is asked to fly. A giant is now met by the distances that were measured from its hull, as a station is, and a test flies down between the prongs.

**A test that was lucky.** A pilot of ours was to save her people in at least 60 of 100 nights, and was asked 16 times. After the new arrivals it were 9 of 16. With 64 nights each it was 36 before and 35 after them: nothing had changed but the dice.

**Turrets that learnt to hit.** With its new weight the black ship also got a true speed. Before, the rules had been told a wrong one every second step, and its guns, which add the speed of their ship to that of their shots, missed by a little. Now they hit, and of 32 nights with our pilot 3 were won instead of 14. Two explanations were wrong before a list of who had hurt him showed the guns; and a worse aim did not help, so close as he is there. Its guns, its mouth and the generators are now worth 55 in 100 of their kind.

**Shots out of nowhere.** The guns of the black ship fired while it was still in its storm. Whoever arrives counted as "not there yet" for those who aim at him, but nobody had asked the other way round: his own turrets flew, saw and shot. Now no trigger does anything until one has arrived, for everybody, and a test counts the shots of the first 6.4 seconds.

**A storm that sounded like a gun.** For its winding up, the storm borrowed the sound with which the great beam loads, only slower. Philipp heard what it was: "It sounds like a weapon charge but it's not the laser." Whatever climbs in pitch is something that loads. The storm has a sound of its own now, wind and thunder, in which nothing climbs. In its first version 89 % of the energy lay in one tone at 27 Hz, which made up 3 % of what one hears, and left no room for the thunder; that was to be seen in the spectrogram.

**A portal.** The first tear was a crack and then a burning ring, drawn with some dozens of jagged lines. In small pictures it looked fine. "That portal thingy at the beginning when the ship jumps in is kinda crappy and looks cheap": a line has no inside, and a ring is something that one knows from films with magicians. Its largest lamp was missing as well, since it was larger than a lamp may be, and only a line in the log said so. Thrusters were flames of 160 metres, "they shoot out like pillars"; now they are short puffs of cold gas.

**A cut that nobody saw.** Five turrets that burst, the corvette's own explosion and the smoke of the beam's end all came at the very moment of the cut. All of that is gone, and the halves burst later instead.

**A beam that burnt black.** Its light was faded out by the time since its target broke, and went below nothing when the beam lasted longer than that: for half a second it took light away.

## Further reading

- FreeSpace 2 (Volition, 1999): its missions with capital ships; what we took from them is in `docs/superpowers/research/ships/space-games/deep_2_light_and_heavy.md`.
