# Talking to all of them: the plan

Philipp, 2026-12-29: "After giving the some more life we can start working on player interaction with stations and other NPCs. Like hailing, comms, trading, docking, cantina, etc. etc. but no walking around stations yet that would blow up the scope for now." And: "scanning other ships for cargo (which they react to depending on your standing with the faction and status) too".

It stands on `src/game/life`: every craft has an owner, an order and a load that are true, every station has real stores and docks.

## In this order

Done on 2026-12-29: 5 and 6 (market, yard, jobs, cantina, hold and money; also smuggling for the player), 4 (docking, by hand and automatic), Kestrel's hall, farms, solar power; and 1 to 3 (standing, hail, scan, smugglers, the Watch). Not done of them: an order such as "drop your load", which needs a hold of one's own (6).

1. **Standing.** `life/standing.*`: a number from -100 to 100 for each owner. Rises with raiders shot near their ships and with trade, falls with hits on them, and what one owner thinks reaches his friends at half. Test: a hit by mistake is forgiven, the second is not.
2. **Hail** (one key, on the target). `life/talk.*` answers by who he is, his order and the standing. A few choices with numbers 1 to 4: where to, what do you carry, stand by, drop your load. Words are written out per kind of person, short and serious.
3. **Scan** (hold a key, within 1.2 km, 3 s). Then the target's line shows what is in the hold. Reactions: a friend says nothing, a trader grumbles, a patrol warns and after the second time the standing falls. New: **smugglers**, a few haulers whose papers say something else than their hold. They run or shoot.
4. **Dock.** Philipp, 2026-12-29: "hailing the station lets you dock there. Player can play a docking mini-game or request automatic docking procedure." So "Request docking" is the first choice when one hails a station. Then two ways: **by hand** (rings of light lead to the berth; the closer one keeps to the line, the angle and the speed, the better the word of the controller, and a clean landing is remembered) or **automatic** (the station takes the ship and flies it in; one looks on). Ask, get a free berth (`Dock`, as craft do), lights lead there, fly in slowly, the ship is held. Port, habitat and store first. The berth is taken for everybody else.
5. **The station's screen.** One window over the picture, the ship in its berth behind it: *market* (the post's own stores; price by how full they are), *yard* (repair, missiles, flares), *jobs* (carry this there; hunt these raiders), *cantina* (three people, each knows something true: who waits for what, where raiders have been seen).
6. **A hold and money** for the player: 12 tonnes, and what he sells is missing or there in the economy.

Each step can be flown by itself. After 3 and after 5 Philipp plays.

## Right after standing, hailing and scans: a Kestrel that deserves its name

Philipp, 2026-12-29: "And next can you make Kestrel station more impressive and give it a large inside hangar with some sort of energy shield protection for inside atmosphere. The infrastructure and building variety also lacks all signs of farming and food production. Also basically no solar energy harvesting at all."

- **Kestrel anew, larger**, with a hall in its hub into which one flies: berths on several decks, cranes, ships that stand there, people's windows on all sides, warm light and a little haze (there is air in it). Its mouth is closed by a **curtain of force**: seen as a thin shimmer that ripples where something passes through. Ships pass, air does not. This is where docking (step 4) lands.
- **Food**: farm rings and terraces under glass on Kestrel itself; at least one more station that only grows (tanks of algae, orchards in drums), and Plover's halls larger and greener.
- **Power from the sun**: wings of solar cells on Kestrel and on every station that needs power, and a power station of its own: a field of mirrors around a tower, or kilometres of cells. `Power` as a ware is not needed: they make fuel cells.
- A new variety of buildings rather than more of the same: what a station does is to be seen from five kilometres away.
- To be kept: the shape measured anew (`hulls.py`), rocks and routes around it, the time (space 3.9 ms, limit 4.2), one look at the picture from inside before it ships.

## Not now

Walking about in stations. Own ships and orders for them: that is the step after, and it uses the same orders as everybody else.

## Marked for later

- **The way back into a lane** (Philipp, 2026-12-29, after flying it: "Kind of. We can keep it like this for now but mark it as room for improvement."): the ring, its arrow and what happens when one flies in. To be asked: was it hard to see, to reach, or to understand?

## Next, wished by Philipp on 2026-12-29: hardpoints

"I would like to start working on better ship hardpoints soon. Like in Elite Dangerous where you actually have to deploy them with animation of arming and retracting, etc."

First thoughts, not yet a design: a key puts the weapons out and in; hatches open, mounts swing out and lock, with a sound for each; nothing fires before they are locked. In fast flight, in a lane and in a berth they are in. It should also mean something to others: the Watch and traders react to somebody who flies up with his weapons out, stations ask him to put them away before he docks. Raiders put theirs out when they attack, so one sees it coming. What hangs on which mount can later be bought in the yard. Needs: moving parts in `tools/space/fighter.py` (hatches and mounts as things of their own), their places in the hull that shots meet, a state in `Ship` and in `Saved` for what is mounted.

## After the hardpoints, wished by Philipp on 2026-12-29: subsystems

"Also I want subsystems that can be individually targeted just like in Elite Dangerous. Laser weapons can't really damage them but [once] shields are down ballistics can penetrate them more easily. Things such as
engines, life support, weapon systems themselves, power generator, etc. can all be individually damaged. Make a damage HUD for the ships for this. You can research how Elite: Dangerous solved it and come back with
questions if needed. But hardpoints first."

First step there: look up how Elite solved it, then a short design; questions to him only if some are left. The mounts of the hardpoints are the first subsystem that already has a place in the hull (`src/scenes/space/mounts.*`).

The same evening: "These sub-systems are less relevant for smaller ships but in the future I want to have larger bulkier combat vehicles. Ranging from all sizes up to super-destroyer capital ship." So the design has to
carry every size from the start: a list of subsystems per kind of ship, each with a place and a size on the hull, few on a fighter, many on a capital ship, where one flies along the hull and takes out turrets, shield
generators and engines one after the other. Nothing in it may assume two guns, two lasers or one engine block. `mounts.*` knows three ships by hand today; larger ones should bring their mounts in a file.

**How Elite does it** (looked up on 2026-12-29; https://math.edomh.nl/pages/ship-damage/, a player's page that cites Frontier and calls itself unfinished; the developer's own post could not be read): shield first. Then
the weapon's piercing against the hardness of the hull. Then chance decides whether a shot gets through at all: about 40 % at a whole hull, about 80 % at one that is nearly gone. Modules are balls inside the ship. Outer ones
are hit directly, inner ones only by a shot that got through, along its way and as deep as that weapon goes. What hits a module gives most of its points to it (some 85 %) and the rest to the hull. That page does not say
what a damaged module does.
For us: balls in the ship's own frame fit what `sim/hull.*` already has. Instead of chance by the hull alone: lasers hardly get through, the gun does, a missile hurts what lies on the outside.

## Later, wished by Philipp the same evening: power

"Oh and keep that one for the future, too: Just like in Elite Dangerous, I want to be able to divert power to engine, weapons, or shield with balanced being the default setting." Belongs beside the subsystems: a damaged
generator leaves less to share out. Everybody who flies has the same rule, and pilots use it.

## The cockpit, wished by Philipp the same evening, as the next step

"For immersion reasons as next step: Can we create a believable cockpit view in first person mode? Like in Elite Dangerous. No human pilot model visible yet. That will come after 100% though. I want a really immersive
sci-fi cockpit." And: "holding middle mouse button or something allows you to move your head only to view around without turning. Same for 3rd person with orbit camera." So the missile is on R alone from then on.

## Power and bursts

Philipp, the same night, about the bursts: "Diverting power to and from the engine should have an effect on it." So when power can be diverted (engine, weapons, shield; balanced at first): more for the engines
stores bursts sooner and makes them faster, less for them the other way round. The places for it: the share `power` that `burst_charges` is given, and `n.burst` as it leaves `weakened`. What bursts are for, in
the same words: "a convenient travel tool to close distances that don't justify a cruise and in combat escape + combat tool (quick change of direction etc.)".

Built on 2026-12-30 or the night before it (`sim/power.*`). Raiders and the wingman keep their power even; whether good raiders should shift it (shield when they flee, weapons when they attack) is open. The sound of the burst: "still not there yet but good enough for now", to be done with the sounds that he collects.
