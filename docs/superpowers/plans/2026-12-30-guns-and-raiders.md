# Guns and raiders: plan for part 1

> For whoever builds it: task by task in this session (superpowers:executing-plans), a commit after each. Spec: `docs/superpowers/specs/2026-12-30-ships-and-fights-design.md`, part 1.

**Goal:** guns with sizes, fixed or gimballed, in groups, fed by one store; the Sparrow at half of today's firepower; three or four raiders at once by a purse of points; Lancer, Gnats and Bulwark; a practice fight in the workshop.

**How:** all of it are rules in `src/game` without Vulkan; numbers in `assets/game/tuning.txt`; `src/scenes/space` only shows. One way of shooting for everybody: a raider's gun is a mount like the player's.

**Holds throughout:** steps of 1/120 s; nothing of `Ship` depends on the renderer; what a weapon does stands in `tuning.txt` alone; a committed test before each rule; no keys on Y or Z.

## What is new in the rules

- `enum class Gun { Beam, Pulse, Lance, Autocannon, Scatter, Rail, None }`, `shines(Gun)`.
- `struct GunFit { Gun gun; uint8_t size; bool fixed; uint8_t groups; }`: size 0 to 3 for S, M, L, H; `groups` has a bit for each of three sets and two buttons (`group_bit(set, button)`).
- `struct Arms { std::array<GunFit, kMostGuns> guns; uint8_t missile; }`, `kMostGuns = 6`. The first fit of a kind of ship: `arms_built(kind)`.
- `struct MountNumbers`' neighbour `GunMount { glm::vec3 place; uint8_t size; bool energy, shells; }`, read from `assets/game/hulls/guns.txt` into `Hulls::guns` by kind.
- `Ship::gun_now[kMostGuns] { wait, charge, on, aim }`, `Ship::store` (1 full), `Ship::dazzled` (seconds), `Ship::made` (how good its make is, 1: as in `tuning.txt`).
- `ShipInput::first, second` (the two buttons), `set` (0 to 2), in place of `laser` and `gun`.
- `tuning.txt`: for each ship `store`, `store_back`, `heat_room`; for each weapon `energy`; `size.*`, `fixed.*`, `dazzle.*`, `fight.purse`, `fight.unseen`, `fight.offers`; the kinds `sparrow`, `lancer`, `gnat`, `bulwark`.

## Tasks

1. **One way of shooting.** `weapons.cpp` goes through the mounts. *Tests* (`test_arms`): with today's fits the points, heat and times of `game_weapons` and `game_arms` stay what they are; two sizes up is 2.25 times the points a second; what a set does not name stays silent.
2. **Fixed, gimballed, dazzled.** *Tests*: a fixed gun shoots along the nose whatever the pointer says, but for 1.2 degrees; its shot counts 1.25 and takes 0.8; a flare thrown by the target makes a gimballed gun miss at 600 m for `dazzle.lasts`, a fixed one not at all.
3. **One store.** *Tests*: it empties and fills as calculated; empty means silence, and a beam begins again only at 0.15; two power units more fill it faster; the shield takes nothing from it.
4. **The Sparrow**, a kind of its own with the fighter's hull; the Watch and friends keep `fighter`. Bought weapons are paid back in full, once, when an older pilot is read. *Tests*: `game_save` with a file of today; half the points of a fighter, the same turning.
5. **The purse.** `raider_costs(kind, seen)`, `turns_are_given` by points: waiting, being in view and being close decide who is next; at most `fight.unseen` from behind; `offers` seconds straight after a pass. By place: `Journey` sets purse and `made`. *Tests*: never more points than the purse; never two unseen; every pass is followed by its straight flight.
6. **Lancer, Gnats, Bulwark**: how each flies is a `Pilot::Manner`. *Tests*: a Lancer passes within 80 m and does not turn back before 1200 m; Gnats never fly alone for long; a Bulwark's bow takes a third from ahead and all from behind.
7. **Workshop**: every mount with its weapons, fixed or gimballed, its groups; the practice fight. *Tests*: `game_workshop`, `space_workshop_selftest`.
8. **Seen and heard**: marks of the group in hand, arcs for energy and heat, a word when dazzled; meshes and tells of the three; the Sparrow's worn paint.
9. **Balance** by `check_fight ship= made= purse=`: Sparrow near the start 80 to 95 %; then all tests, the book's chapter, installation, a real window.

## What is most likely to bite

- A pilot saved today is read, keeps ship, money and jobs, and is paid once, not at every start.
- Somebody with everything on one button, or nothing on any: the workshop says so; the ship can still fly.
- An empty store and a hot laser at once: one can see which of them it is.
- Raiders whose purse is too small for the kind that is there (a Bulwark in a purse of 4): somebody always may attack.
- The corvette's gunners and captains, turrets of the nest and freighters shoot as before.
