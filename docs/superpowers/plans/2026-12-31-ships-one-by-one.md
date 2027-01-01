# Ships, one by one

Follows item 6 of `2026-12-30-the-climb.md`. Philipp, 2026-12-31, on the Gyrfalcon as one skin: "Much better", on its weapons with arms and all of this: "omg I am loving the direction your art style is taking us right now". So every ship gets that look, one at a time, **each shown to him before it goes into the game**.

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
7. New bodies for Gnat and Bulwark first (the close-ups showed parts of both that float), then Marabou, Petrel, Goshawk, and rooms for those that one flies. **Each begins with three or four drawn variants that Philipp chooses from** (`tools/draw/README.md`; of the first realistic picture: "the right direction", "But it needs to be much higher quality and polish for the actual game", so the list at its end is what each model is measured by); the Sparrow keeps its body, which he likes, and gets its own hull around the seat checked.

## Later: the large ones that are still flown by hand

Philipp, 2026-12-31: "Remember like in Elite where you still had 'smaller' ships that were the size of the Anaconda or Imperial Clipper and stuff? We need that too at some point. Bigger beefier 'fighters' that are not corvette or capital ship class. But for now we focus on the smaller fighters". There is a gap between 30 m and the corvettes, which are over 100. Ships of 60 to 90 m with bays for the largest weapons a single pilot may have, and slow enough that where one stands matters more than where one points. Not begun.
