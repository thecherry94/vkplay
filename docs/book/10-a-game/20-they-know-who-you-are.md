# They know who you are

{{figure: figures/10-hail.png}}

## Why

Two hundred and seventy ships flew around our station, each with a name, an owner and an order, and none of them noticed the player. He could shoot one, and the next one flew past him as if nothing had happened. A world in which nobody remembers is scenery, however busy it is.

## The idea

**One number for each owner.** The port, the diggers, the guild and the Watch each have an opinion of the player, from -100 to 100, and five words for it: hostile, unfriendly, neutral, friendly, trusted. Whatever he does to a ship is done to whoever owns it. Their friends hear of it and think two fifths as much of it, and the Watch hears of everything bad at half.

{{code: src/game/life/standing.cpp#standing}}

**Everything else asks that number.** Whether a trader tells what he carries, whether a patrol greets, whether three fighters come and demand that the engines be turned off. So there is one place at which deeds become consequences, and a new deed or a new consequence is one line.

**What they say is so.** A conversation in a game is usually written by somebody who does not know what is going on. Ours is not written but read out: "Siskin. We will be there in 3 minutes" is where that craft really flies, and "Ore, badly. 40 tonnes are left" is what lies in the smelter. There are few sentences, but they are worth asking for.

{{code: src/game/life/contact.cpp#talk}}

## The details

**Once is a mistake.** In a fight among traders a stray shot is bound to happen. The first hit on somebody costs nothing but a sharp word. Whoever goes on for more than a second and a half, or does it again after a pause, does it on purpose.

{{code: src/game/life/contact.cpp#hits}}

**A hold is opened by looking at it for three seconds** from within 1200 metres. Nobody likes that, and how much he says depends on what he thinks of the player. Among the small and fast ones every ninth has something with him that is in no paper. Asked what he carries, he talks a little too much: "Just what is in the papers. No need to look." That is the hint.

{{code: src/game/life/contact.cpp#scan}}

**Somebody runs.** A craft on its rails has no pilot who could decide to flee. So it gets a new course, from where it is and in the direction in which it flies, to the nearest lane, and its clock goes faster: after three seconds more than twice as fast. Nothing else changes, and still he runs, with up to 215 metres a second. The player's ship has 400 with its boost. Whoever is caught and shot down counts for the Watch as a good deed.

**A third of them do not run alone**: two raiders have been waiting close by.

**Who has paid.** Below -50 the Watch hunts the player, three fighters at first and more each time. Whoever is lost begins again at -20. Without that, one evening of nonsense would spoil the game for good. And bad opinions heal by one point a minute, though not all the way.

## In our code

`src/game/life/standing.*` and `contact.*`. The scene says only what the hand wants (`ContactHand`: a target, a key held, an answer from 1 to 4), and takes what somebody replies (`Contact::reply`). `craft_runs` in `life.cpp` is the flight.

## Checking it

`game_contact` flies beside real craft of the simulation. It looks into an honest hold and compares it with what is really there; scans a patrol twice; asks a trader where he goes, and every station what it needs, and looks whether that is true; hits somebody once and twice; and meets 14 smugglers. All of them ran, 6 had friends, and all got away, since nobody shot at them. Their speed never differed by more than 25 metres a second from what was said of it.

## What went wrong

**Policemen who talked like robbers.** Our raiders have a hundred and sixty sentences, and whoever fights against the player says them. When the Watch came for him, they said "You picked a bad place to be brave". Now whoever flies a fighter keeps quiet on that channel.

**An answer that was a grammar mistake.** "plates is always welcome." Sentences made of parts are read by people, so the test prints all of them, and somebody has to read them.

## Further reading

- Chris Crawford, *Chris Crawford on Interactive Storytelling* (2004): why it is better to let people have opinions than to write down what they say.
