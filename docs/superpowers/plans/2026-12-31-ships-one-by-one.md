# Ships, one by one

Follows item 6 of `2026-12-30-the-climb.md`. Philipp, 2026-12-31, on the Gyrfalcon as one skin: "Much better", on its weapons with arms and all of this: "omg I am loving the direction your art style is taking us right now". So every ship gets that look, one at a time, **each shown to him before it goes into the game**.

## First the systems, then the polish

Philipp, 2027-01-01: "Our goal should be to be on the same level or even surpass AAA games in quality. But that polish comes much later. First the core systems and good enough visuals." Good enough is what Harrier and Lancer are. So the ships go on, but beside the systems and not before them:

- **Ships now**: what is under way is finished (the drawings, the civilian craft, the faults of the review). Gnat and Bulwark get their bodies, since parts of theirs float. Marabou, the corvettes and the giants wait with their chosen drawings until a system needs them: the corvettes and giants when the large battle is built.
- **Systems that are missing**, in the order proposed to him:
  0. *The displays anew* (Philipp, the same evening: "Also we need an UI overhaul. It isn't bad but compared to Elite Dangerous we are in kindergarten."): what sets us apart is in `research/ui-2027-01-01/README.md`; three directions as pictures, he picks one, then the kit (`pen.*`), flight, station, workshop. The three budgets of fitting have their
     place in the new workshop from the start.
  1. *Fitting*: energy, weight and heat, three bars in the workshop, a good fitting with one key (`2026-12-30-the-climb.md`, 7).
  2. *More that can happen*: the four kinds of raiders that do not exist yet (Needle, Slinger, Sower, Warden), and jobs that ask for a kind of ship and lead to others.
  3. *A world that remembers*: a nest stays as one left it and ends for good; what he destroys is missing in the accounts of its owner (`specs/2026-12-29-living-universe-design.md`, "In which order").
  4. *The large battle*, for which the corvettes and giants get their new bodies.
  5. Leaving the ship, and landing: each with a design of its own first.
- **Polish later**: close-ups from a hand's breadth, a second pass over paints, rooms for ships one cannot buy.

## Chosen from the drawings (`docs/superpowers/research/ships/drawn`)

Philipp, 2027-01-01: "Bulwark A. Gnat can be the crappy starter ship or one of them. For this Gnat C is perfect. But Gnat A and B are also good design on their own and can be kept for future ships. Marabou A. Petrel B." And then: "Caracara B" (a broad head of armour on a freighter's body, fighters out of the open hold). Built first: Bulwark A and Gnat C, the Gnat with a cockpit of its own, since one is to fly it.
The Stranger was drawn anew, in the same colours ("It's just a block in space"), and so was Kestrel, outside and inside; what he took is below.

**Kestrel C** (Philipp, 2027-01-01: "Kestrel C"): six towns at the ends of six towers around the mouth of the harbour, joined by tubes; a quay of 600 m and the reactor behind. Drawings: `docs/superpowers/research/stations/drawn`. Its hall is drawn apart and chosen later.

**New pilots begin in the Gnat** (Philipp, 2027-01-01, asked whether: "Yes, the Gnat"): after the first night, at Tarn, in debt. The Sparrow becomes the first ship one saves for, 6,000 credits, about one evening. Whoever has a pilot keeps all.

Built on 2027-01-02 (book, "A seat beside the engine"). To know about it: `gnat.py` and `cockpit_gnat.py` make it, `kin.py` only writes the Sparrow now; afterwards `wrecks.py`, `hulls.py assets only=gnat`, `holo_pictures.py`, `test_space`. His is `ShipKind::GnatOwn` (`--set gnat=1`, `practice=12`), the raiders' is `Gnat`; a career begins in it (`kFirstShip`, `career_begins`), and it has no racks (`has_racks`).
A save says `without Sparrow` only of who has none. Small work for it: `is_small` in `purse.h`; after a change to pay or jobs `test_career 4` (about an hour until 6,000 credits) and `test_career fights`; `test_save <copy of a pilot>` says what is his. Measured with a pilot of ours: 67 minutes to the Sparrow, 87 to 98 % come home from the first ambushes.

**The Gnat's key B is a hook** (Philipp, 2027-01-02, after flying it: "The special ability of the Gnat is kinda useless when there is also the CTRL boost", and of three that were offered, hook, patch for the hull, playing dead: "The hook"). A steel cable to an enemy, who drags one behind him, at his engines; around a rock one swings. "Make the hook feel really good like a fishing rod that fights and reels you in. Polish it right from the beginning": so hold to wind in, let go to give line, he fights in bouts and tires, and too much load tears the cable; the cable, the ship and the sound say how much it is, no number. Whoever plans an ability: nothing that Ctrl does already, so the Kite's "one more burst" in the design needs another idea, too.

**All rooms again, in detail** (Philipp, the same evening: "The cockpit interiors could use more love in terms of detail and fidelity though. It feels cheap and shitty inside the cockpit which is the right feeling but the detail level we are aiming for is not quite there yet"): surfaces of their own as the hulls have, the Gnat's room first and shown to him, then Sparrow, Harrier, Gyrfalcon, Shrike, Buzzard.

**Meridian B** (Philipp, 2027-01-01: "Yes B it is. Keep A as a later design for another faction or something."): three hulls, a corvette in the dock behind the middle one. Built with the other giants for the large battle; her end in the first night then follows her shape: the beams tear, the side hulls drift off. Her own weak places, said by who drew her: from the side the superstructure recalls a liner, the side hulls have long plain roofs, the underside is the least worked out, turrets want sliding lids. **Meridian A** waits for another faction: another paint, another name.

**Kestrel, the star; harbour B; stranger A** (Philipp, 2027-01-02, asked for "the entire list of choices": "1. The star 2. B 3. A"). Drawings: `research/stations/drawn/kestrel-star*.jpg` and `harbour-b*.jpg`, `research/ships/drawn/stranger-a*.jpg`.

- *The star*: 2,070 m across, one turn in 150 s; what it costs and what has to move is in `2027-01-01-kestrel-size.md`.
- *Harbour B, quays and streets*: the six ribs of the front go on inside as six quays with the pads, and six streets between them, 18 m lower. Nothing in it turns any more.
- *Stranger A with the fire of B* ("You can do it with B's fire if you'd like", right after the choice): the twisted shells, and along the bent axis of their hollow a line of fire with a point at its front end, which is what one shoots at. The shells peel off one by one at its end.

**Kestrel C, again**: "scale it up a little and add more detail [...] The general shape is fine but the proportions feel off and it lacks the certain something of a good space station polished design": drawn anew before anything is modelled.

Notes of the draughtsmen for whoever builds them: Marabou A needs a bow of its own (all raiders drawn share one), its shoulders' front faces are plain, and its belly was never drawn. Petrel B has five turrets where the rules have six, and its bow is that of the other two. Caracara B has nothing at its stern but engines; its hold just takes a fighter of 26 m.

## What each ship has from now on

- A hull of its own, made as the book says ("A ship that looks built"), with a silhouette of its own and nothing that needs air to fly.
- **A cockpit of its own**: "make sure the cockpit internals and POV view are unique and just as high quality and detailed like the new ship upgrades". A room, colours and instruments that suit what the ship is for. The same room is seen through the glass from outside, with a pilot in it.
- **The ship around him**: "Make sure the updated cockpit visuals capture the ship chassis around you. It shouldn't obstruct the view annoyingly but still be present especially when you look around with middle mouse button. [...] This is meant for all ships now to update and going forward." So the eyes are at the real place in the hull and the real hull is drawn in first person. Ahead only slim frames at the edges. Checked from the seat in all directions one can look (146 degrees to each side, 60 down, 72 up).

## Order

1. **Buzzard** (in the game since 2026-12-31, on his "Let me play it"): the flying tank. Hull `buzzard.py`, cockpit `cockpit_buzzard.py`. What was to do after he had seen the drafts:
   - the rules: `ShipKind::Buzzard`, `tuning.txt`, parts, guns (a gun of size L on the roof, two lasers of size L, racks), hull, pieces, price, docking, a trial fight; key B throws splinters around it, which stop missiles and Gnats, for a third of its weapons' store;
   - in the scene: its mounts and jacks, engines (five mouths), glass, pilot, workshop places, ends;
   - (done on 2026-12-31 with the Shrike and the Gyrfalcon: `Seat` in `cockpit.h`, `seat_of(kind)`; the Buzzard needs a row, `buzzard_cabin` out of `hull_kit.finish(inside=)`, and its meshes in the runs) **cockpits as a table**: `cockpit.h` has one set of numbers (eyes, five screens, radar, warnings, the box on the hood, stick, throttle, lamps); each ship gets a row, and `hud_cockpit.cpp` asks for that of the ship one sits in. `fighter_open` stays for the Sparrow only.
2. **Shrike and Gyrfalcon**: done on 2026-12-31, before the Buzzard, since he saw their weapons hang in the open from the seat.
3. **Harrier**: done on 2027-01-01 (`harrier.py`, `cockpit_harrier.py`; "The exterior is very good", "You can keep adding onto the exterior though", "Also give me a playable version").
4. **Lancer**: done on 2027-01-01 (`lancer.py`); its bow twice, since the first one split in two and weapons belong into compartments that are level with the hull. A raider whom nobody of ours flies has glass and a pilot, but no room seen from inside, until one can be bought.
5. **Close-ups of every ship** (Philipp, 2027-01-01: "Can you take close ups of all our current ships and find more of these detail anomalies?"): `--set visit=4 --set poses=<kind>` with `photo=`.
6. **All corvettes and capital ships in the same style** (Philipp, 2027-01-01: "We will also probably have to update the visuals of the corvette and capital ships so everything fits together with our new ship designs"): Petrel, Goshawk and Osprey, Caracara, the frigate of the Watch, Meridian and the black ship. Each is shown before it goes into the game.
7. New bodies for Gnat and Bulwark first (the close-ups showed parts of both that float), then Marabou, Petrel, Goshawk, and rooms for those that one flies. **Each begins with three or four drawn variants that Philipp chooses from** (`tools/draw/README.md`; of the first realistic picture: "the right direction", "But it needs to be much higher quality and polish for the actual game", so the list at its end says what belongs to a model; as good as Harrier and Lancer is enough for now); the Sparrow keeps its body, which he likes, and gets its own hull around the seat checked.

## Later: the large ones that are still flown by hand

Philipp, 2026-12-31: "Remember like in Elite where you still had 'smaller' ships that were the size of the Anaconda or Imperial Clipper and stuff? We need that too at some point. Bigger beefier 'fighters' that are not corvette or capital ship class. But for now we focus on the smaller fighters". There is a gap between 30 m and the corvettes, which are over 100. Ships of 60 to 90 m with bays for the largest weapons a single pilot may have, and slow enough that where one stands matters more than where one points. Not begun.
