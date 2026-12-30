# The first night: plan

**Spec:** `docs/superpowers/specs/2026-12-30-ships-and-fights-design.md`, part 2. Philipp on 2026-12-30: "Good, start part 2".

**Goal:** a new pilot begins in a Harrier beside the *Meridian*, sees her lost to a black ship as large as she is, takes its great beam away or not, is shot down, and wakes up months later at a shabby post with a Sparrow and a debt. Whoever has a pilot can fly the night too, and loses nothing.

**How:** rules in `src/game` without Vulkan. The night is a world set aside, as the practice fight is (`life/practice.*`), so both share how that is done. A list of beats says what happens when; everything between the beats is an ordinary `Fight`. `src/scenes/space` only shows.

**Holds throughout:** steps of 1/120 s; numbers in `tuning.txt`; a test that fails before each rule; no keys on Y or Z; words short, serious, believable; above 60 pictures a second at 2560x1440 with everybody there, 100 the goal; Philipp's save is never touched by it.

## Tasks

1. **Practice, corrected.** It begins with weapons out (his first one was lost in 27 s, 12 of them with guns in the hull). Behind the gangs one chooses the ship: his own ones, and with `--set range=1` any. A gang for the Petrel. *Tests* in `game_practice`: `armed` is 1 in the first step; a Petrel comes with six turrets and goes back to the quay.
2. **A world set aside.** `game/aside.h`: `struct Aside { Fight fight; Docking docking; Workshop workshop; Desk desk; Drive drive; ... }`, `aside_put(Journey&)`, `aside_back(Journey&)`; practice and night both use it, and `save_of` asks it. *Test*: `game_practice` stays green, `game_night` compares a pilot before and after.
3. **Harrier.** `ShipKind::Harrier`: 26 m, 64 degrees a second, shield and hull 1.8 times the Sparrow's, mounts L (either kind) and 2 M, two bursts. `guns.txt`, `parts.txt`, `tuning.txt`. *Tests*: `game_flight` turns; a fight on its own ground is won 55 to 75 of 100 (`check_fight practice= ship=harrier`). Its ability comes with the others in part 3.
4. **Giants.** `ShipKind::Meridian`, `ShipKind::Stranger`: 700 m, `giant(kind)`; they move on rails of their own (a few m/s, no captain), are hit like any ship, but small guns take less than a thousandth of them. Their turrets, the two batteries and the beam's mouth are ships that ride on them. They break in the middle, twelve seconds long. `big_piece` by kind. *Tests*: `game_giants`: shots meet the measured hull; what rides on it is where it should be; it breaks into pieces that together are as long as it was.
5. **The great beam.** `sim/great.*`: `Rests`, `Warns` 6 s, `Glows` 3 s, `Burns` 4 s, then 45 s of silence. While it burns it costs whatever touches it 200 points a second and a frigate everything; a fighter that keeps 60 m away is never hurt. With its mouth gone it never burns again; with it gone while it glows, the glow bursts. *Tests*: `game_great`.
6. **The night itself.** `story/night.*`: beats Patrol, Strays, Falls out, First beam, The two of them, Batteries, Mouth, Lifeboats, Way home, Black. Each ends by something that happens, or by a clock, so nobody can get stuck. Waves of three, twelve small ones at most. `Night::wound` says what he has broken; it is kept in the save. *Tests*: `game_night`: with nobody at the stick the Meridian dies early in 95 of 100 runs; with a middling pilot people get out in most; every run ends within 15 minutes; at most 12 small ones at once.
7. **Radio.** `story/night_words.*`: who says what at each beat, spoken by `voice_gibberish`, never two at once, the warning before a beam always gets through. *Test*: each beat has words, none longer than 90 letters, none said twice in a run.
8. **Models.** `tools/space/giants.py` from `capital.py`: *Meridian* long and light with a belt of windows, the *Stranger* black, without a window, its mouth between two batteries; both in pieces by distance, below 700,000 triangles each. `tools/space/harrier.py`. Hulls measured; files loaded only for the night, into a berth of `place_loader`. *Tests*: `space_giants_are_what_is_written`, `test_space` for the Harrier's hatches.
9. **Shown and heard.** The beam (core, haze, light on both hulls, by free lamps), its glow, a hull that burns where it was cut, lifeboats, lamps that go out from stern to bow; a mark for the part he is to break; fade to black. Sounds: hum, beam, a hull that gives. Films of each beat, `tools/films/jumps.py`.
10. **Months later.** `post Tarn` beside Pellworm, `kind=shabby`: small, patched, half of its lamps dark. There a new pilot begins, docked, with a debt that jobs pay off as for the Petrel. A first job of somebody who asks no questions.
11. **The way in.** New pilot: the night begins by itself; holding Enter for two seconds skips it. Whoever has a pilot finds it as the last row of the practice fights. `--set night=1..10` begins at a beat, for looking.
12. **All of it together.** Limits, the whole suite, chapter, CLAUDE.md, installation, both real-window tests, one of them with a new pilot.

## What is most likely to bite

- Somebody flies away, or does nothing: every beat also ends by a clock.
- He is shot down in the middle: then the night goes on to its end without him (black, and months later); no beginning again from the start.
- He closes the game during the night: a new pilot begins it again, somebody with a pilot lies in his berth.
- He flies into the beam because nothing told him: warning by radio, glow, a lit line where it will be.
- Two hulls of 700 m, 12 raiders, 14 turrets and wreckage at once on the card: measured with task 8, before the beats are polished.
