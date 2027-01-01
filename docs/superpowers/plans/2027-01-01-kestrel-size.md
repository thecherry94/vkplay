# What a Kestrel of two kilometres would cost in the game

Calculated from the drawings `star.py` and `gardens.py` and from the rules as they stand on 2027-01-01; nothing of it has been tried. The harbour stays where it is: mouth 1,040 m ahead of the place `Kestrel`, hall, pads and the way in untouched.

| | today | the star | the gardens |
|---|---|---|---|
| across, long | 1,360 m, 1,550 m | 2,070 m, 2,040 m | 2,030 m, 1,980 m |
| farthest from the place `Kestrel` | 1,190 (`keeps_away`) | 1,465 m | 1,518 m |
| smallest ball around all of it | | 1,221 m, its middle 380 m towards the mouth | 1,245 m, 400 m towards the mouth |
| how far what turns reaches beyond the mouth | nothing | 12 m (towns), 166 m (rim of the well, at 300 m from the axis) | 102 m (bows of the towns, 870 to 990 m from the axis) |

**How fast the towns turn.** At the rim (1,020 m): 120 s for a turn is 53 m/s and 0.28 g; 150 s is 43 m/s and 0.18 g, a little more than on the Moon; 180 s is 36 m/s and 0.12 g. Today it is 75 m/s at 575 m. At 150 s a gap between two towns of the star is 518 m wide and takes 14 s to pass; a fighter at 100 m/s is through the wheel (324 m deep) in 3.2 s, while a town moves 120 m. My proposal: 150 s.

**What has to move or change**
- The ball that all ways avoid (`keeps_away` in `posts.cpp`): its middle 380 m towards the mouth, and about 1,300 m instead of 1,190. The smaller stations are far enough away (Swift 6.3 km, Rook 7.1, all others beyond 10); the highway and the beats of the Watch are worked out from that ball and shift by themselves, which has to be measured.
- The corvette's quay (340 m above the axis, 260 m behind the mouth) stands where the towers turn. It goes to the large quay behind.
- The twelve berths for long ships at the harbour's sides (297 m from the axis) as well: twelve berths of 175 m fit on the new quays, two above each other at each of six piers, which then have to be 175 m long instead of 150.
- Whoever leaves the hall goes straight on for 206 to 460 m beyond the mouth and then turns. That has to become 500 m at least (the star) or 650 m (the gardens), or a way bends into the towns; to be measured over a whole turn.
- The well's rim stands 166 m before the mouth, with an opening of 560 m: the line of lamps for docking (`kHall`) runs through its middle. Ships that come in from the side meet the rim, so the turn into the line belongs farther out.
- `kStationReach` 850, rocks kept 1,250 m away from the harbour, `kStationFree` 1,500 in the arena: each about 400 m more. The cameras of `visit=` and the place where an evening begins (3,200 m out) still work, the latter shows the whole wheel.
- The rules' shape of Kestrel (`station.cpp`) is rewritten: what turns is measured once for one sixth and repeated.

**On the card.** One sixth is built and placed six times. The drawings have 310,000 faces once and 1.7 million placed; a model with pictures for windows and plates needs less. The stations around Kestrel use 833,000 of 1,300,000 triangles in their berth today, and today's harbour and ring are part of what goes away.
