# Talking to all of them: the plan

Philipp, 2026-12-29: "After giving the some more life we can start working on player interaction with stations and other NPCs. Like hailing, comms, trading, docking, cantina, etc. etc. but no walking around stations yet that would blow up the scope for now." And: "scanning other ships for cargo (which they react to depending on your standing with the faction and status) too".

It stands on `src/game/life`: every craft has an owner, an order and a load that are true, every station has real stores and docks.

## In this order

1. **Standing.** `life/standing.*`: a number from -100 to 100 for each owner. Rises with raiders shot near their ships and with trade, falls with hits on them, and what one owner thinks reaches his friends at half. Test: a hit by mistake is forgiven, the second is not.
2. **Hail** (one key, on the target). `life/talk.*` answers by who he is, his order and the standing. A few choices with numbers 1 to 4: where to, what do you carry, stand by, drop your load. Words are written out per kind of person, short and serious.
3. **Scan** (hold a key, within 1.2 km, 3 s). Then the target's line shows what is in the hold. Reactions: a friend says nothing, a trader grumbles, a patrol warns and after the second time the standing falls. New: **smugglers**, a few haulers whose papers say something else than their hold. They run or shoot.
4. **Dock.** Ask, get a free berth (`Dock`, as craft do), lights lead there, fly in slowly, the ship is held. Port, habitat and store first. The berth is taken for everybody else.
5. **The station's screen.** One window over the picture, the ship in its berth behind it: *market* (the post's own stores; price by how full they are), *yard* (repair, missiles, flares), *jobs* (carry this there; hunt these raiders), *cantina* (three people, each knows something true: who waits for what, where raiders have been seen).
6. **A hold and money** for the player: 12 tonnes, and what he sells is missing or there in the economy.

Each step can be flown by itself. After 3 and after 5 Philipp plays.

## Not now

Walking about in stations. Own ships and orders for them: that is the step after, and it uses the same orders as everybody else.

## Marked for later

- **The way back into a lane** (Philipp, 2026-12-29, after flying it: "Kind of. We can keep it like this for now but mark it as room for improvement."): the ring, its arrow and what happens when one flies in. To be asked: was it hard to see, to reach, or to understand?
