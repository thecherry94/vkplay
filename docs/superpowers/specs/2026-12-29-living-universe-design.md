# A universe that goes on without you

What Philipp has said is marked **[P]**, everything else is a proposal of Claude's and may be thrown over. It belongs to step 3 of the game (factions, jobs) and is written down now, since the
[loading of places](../plans/2026-12-29-places-while-flying.md) is built at the same time and must not stand in its way.

## Decided by Philipp, 2026-12-29

- **[P] Small things are there only as long as somebody needs them.** "Space is so huge we can do it like this for the smaller missions like hideouts: It only exists during the mission or is randomly generated as a signal. Once the player looted everything and leaves it unloads and deletes itself. If the player leaves without looting everything it stays for a little longer in memory."
- **[P] What lasts:** "Only really faction hideouts and especially larger stations at planets and moons should be persistent."
- **[P] What one does there counts:** "Like you blow up a few mining operations at a particular planet of a faction they should feel the sting in their economy."
- **[P] No visit like the last one:** "I want to remove *some* repetition from a repetitive gameplay curve."
- **[P] Jobs:** a station's police wants raiders gone that have been spotted; the nest is the first such place.
- His question was whether there should be two simulations or three: the zone, the system, the galaxy.

## One world, told in three degrees of detail

| | what it is | how often | where it stands |
|---|---|---|---|
| **Around the player** | ships, shots, turrets, as now | 120 times a second | `Fight`, `Journey` |
| **The rest of the system** | a list: this convoy flies from A to B and is there in 90 s; that raid begins in ten minutes | about once a second | a table of a few hundred lines |
| **The galaxy** | for each system who holds it, prices, danger, quarrels | every few minutes, or caught up when one arrives | numbers |

They are not three simulations that have to agree. A thing is always in exactly one of them: when one comes close, a line of the list becomes ships; when one leaves, whatever is left of them becomes a line again. Nothing has to be thrown for far away that nobody will ever see.

## How long a place lives

| | comes | goes |
|---|---|---|
| Station, large mine, yard, **a faction's own hideout** | with the system | never; it changes hands, is damaged, is mended |
| Mining site, outpost, depot of a faction | the faction builds it, where it earns something | blown up, or given up; perhaps rebuilt, which costs the faction |
| Hideout of some raiders, wreck, call for help | with a job, or as a signal | looted and left: at once. Left before that: after a while, twenty minutes perhaps |

For whatever waits, a **note** is enough: which rock, which seed, who is dead, what is taken, how long it still lasts. The rock itself is made again from the seed or loaded from its file. That is less than a hundred bytes, so a thousand of them would do no harm, and a saved game is a list of notes.

Today a nest forgets everything as soon as one has left it (`nest_step`: "whoever comes back finds others there"). That has to become such a note.

## Where it hurts

Each planet keeps an account for each faction: ore, parts, money, ships, and what of all that it makes in an hour. A mining site is a line in it: so much ore an hour.

- Three of five sites gone: 60 % less ore. After the stores are empty the yard builds more slowly, prices rise at the faction's stations there, patrols get thinner, and repairs take longer.
- It is **felt by the player**, or it need not be calculated: prices at the counter, fewer escorts, jobs such as "guard the convoy that brings what is missing", or "nobody guards their depot this week", and people on the radio who say why.
- The faction answers: it hires guards, sets a price on somebody's head, rebuilds, or loses the planet to another one.
- No runaway: whoever is weak gets help from elsewhere, whoever is strong has more to guard. A planet that nobody can win any more is as dull as one that never changes.

## In which order

1. Notes instead of forgetting: a nest that one finds as one has left it, and that ends for good.
2. Jobs at a station that bring such places into being. One faction, one police, the raiders.
3. The list of the system: convoys and raids that happen without the player, and that he can meet.
4. Accounts of the planets.
5. The galaxy, when there is a second system.

## Open

- How long "a little longer" is; whether time goes on while the game is not played (proposal: no).
- Whether a faction can lose everything.
- What a faction is called, wants and looks like. Philipp's to say, or to throw out of what is proposed.
