# A second look: what gives us away now
Date: 2026-12-26. State of the code: main 5310b62, RTX 3080, 1920x1080, `quality=3`. The [first look](2026-12-25-fresh-eyes.md) was a day earlier. Pictures: `out/look2/` (not in Git); `first.png` has the first impressions, `trials.png` the trials.

**In one paragraph.** The surfaces are good now: ground, clouds, cloth, wet streets. What gives us away is the **last step** and **emptiness**. By day `local_tone=0.5` makes HDR photographs of sunny places, by night everything is one even brown; both are
settings, and better ones are tried below. Then the street: signs without writing by day, few people, nothing that drives. And a sixth of the time by day goes to lamps that nobody sees.

**How it was done.** Eight scenes of `show.sh` with exactly its settings, each from the start and from two places; walks on foot in lane, town-day and land, seen as rows of single frames. Ten pictures were saved as light and developed anew by `camera_on_cpu`, which agrees with the engine's own
picture to 0.05 to 1 of 255 (one in the land does not: 0.6 stops, the clouds there differ). Marks: **[M]** measured here, **[C]** calculated, **[G]** guess. I am a model that looks at pictures: no person has judged this, and flicker or the feeling of movement I cannot judge.

## 1. The first two seconds
| Scene | Noticed first, written down before looking closely | Why |
|---|---|---|
| `lane` | A yellow back with blisters fills a quarter of the picture. Then: a film still, all orange and brown | the walk begins 1 m before the camera; drops on the coat up to 2 cm wide [C], real ones have 2 to 5 mm [G]; the tone curve |
| `dry` | The coat is rubber. The street behind it is very good | the same start |
| `dusk` | The coat again, then crates of bright plastic. **From further in: our best picture** | the umbrellas that glow against the sky |
| `court` | Three coloured towels: a demo | pure colours on bare cloth; clean walls |
| `court-dusk` | Dark, and still pure colours in the dark | curve without grey |
| `town` | A painting in teal and brown: nothing white, nothing black | eight of ten pixels lie between 27 and 90 of 255 |
| `town-day` | An HDR photograph: no sun in it. Signs without writing. A long, empty street | `local_tone=0.5`; signs are only light; 21 people in 219 houses |
| `land` | A dull day behind a grey filter; the clouds are not white | the same tone |

## 2. What was called done
| | Holds? | |
|---|---|---|
| Rain | **yes** | shimmers before lamps, gone before dark walls |
| Light through cloth | **yes** | makes `dusk` |
| Ground and plants close up | **yes**, the best of all | from 1.65 m a photograph for some seconds |
| Clouds with towers | **yes** | only the tone keeps them grey |
| Used surfaces | **on walls and metal**, yes | crates, bins, machines and the blue box in the arcade are still toys, and stand in front |
| Hair | **yes** at 3 m | nobody looks at it first any more |
| Clothes with folds | **yes** | |
| Raincoat | **folds yes**, material no | one even colour, drops too large |
| Steam close by | **yes** | no edge, people behind it can be seen |
| An eye that adapts at night | **too much of a good thing** | walls are there again; together with tone by area nothing is bright. See 3 |
| Tone by area | **in the evening yes, by day no** | the evening sky needs its 0.5: with 0.25 the peach-coloured edges are back. At noon the same 0.5 takes the sun away |
| Haze under clouds | **yes** | no white hills before a dark sky any more |

**Found on the way:** puddles in the town's roads end in a straight line across the street, every 11.2 m. `town_road_b` has water across 30 % of both its ends, `town_road_a` none, and they take turns [M]. Seen in the first picture of `town-day`, at one's feet. An hour in `pictures.cpp`.

## 3. Beside photographs and the best games
Fourteen photographs of such places from Wikimedia Commons: six streets by night, five by day, three of open land ([alley](https://commons.wikimedia.org/wiki/File:Omoide_Yokocho_(53330977901).jpg), [rain by night](https://commons.wikimedia.org/wiki/File:Walking_around_Kabukicho,_Shinjuku_at_night._(29362470401).jpg),
[street by day](https://commons.wikimedia.org/wiki/File:Streets_of_Kamagasaki.jpg), [hills](https://commons.wikimedia.org/wiki/File:Over_meadow_and_trees_to_Eildon_Hill_North_-_geograph.org.uk_-_6410725.jpg)). A small sample, but it points one way. Brightness, 0 to 255 [M]:

| | darkest 10 % | middle | brightest 10 % | brightest 1 % |
|---|---|---|---|---|
| Streets by night, 6 photographs | 6 to 25 | 28 to 75 | **124 to 213** | **245 to 254** |
| Ours: lane, dry, town, 9 pictures | 22 to 29 | 40 to 62 | **81 to 113** | **144 to 234** |
| Streets by day, 5 photographs | 14 to 36 | 95 to 126 | 151 to 211 | 206 to 250 |
| Ours: town-day, 3 | 11 to 38 | 94 to 98 | 152 to 174 | 195 to 243 |
| Open land, 3 photographs | **30 to 62** | 84 to 153 | 185 to 213 | 207 to 243 |
| Ours: land, 3 | **66 to 71** | 111 to 120 | 167 to 188 | 204 to 226 |

By night we lie outside everything photographed, in the bright parts. In the land the dark parts are missing. The street by day lies inside, at its dull end: there it is the eye that objects, not the number.

**The three things over all:** (1) light has no top by night, and no bottom in the land; (2) nobody is there: photographs of such streets hold dozens of people, bicycles, birds, vans; (3) nothing is small: a real shopping street is full of writing, notices and prices, ours has a few large signs.
| Scene | The three |
|---|---|
| lane, dry, dusk | contrast by night; the coat in front; toy crates in front |
| town | contrast; few people; large signs, no small ones |
| town-day | no sun; blank signs; an empty road |
| court, court-dusk | pure colours; bare, clean surfaces; nobody works there |
| land | grey tone; everything equally green; nothing moves but plants |

**The games.** Digital Foundry's review of GTA 6 praises, by [report](https://shazoo.ru/2026/11/18/194300/digital-foundry-razobrala-gta-6-1440p-30-fps-i-vozmozno-lucsaia-trassirovka-lucei-v-igrax), density up to the horizon, chains of headlights, dirt and wear on glass, wrappers and televisions, and strong contrast between sun and
shade. Crimson Desert keeps about fifty people in view, and players [asked for that to stay](https://shazoo.ru/2026/05/29/184750/igroki-crimson-desert-v-vostorge-ot-togo-chto-razrabotchiki-sokhranili-plotnye-tolpy-liudei-na-ulitsakh-gorodov). Forza Horizon 6 shows the other side: its Tokyo is
called [beautiful but barren](https://www.thedrive.com/news/forza-horizon-6s-take-on-tokyo-looks-beautiful-but-barren.md), for want of traffic and people. That is where our town stands. I read reports, not the videos.

## 4. The next list, by gain for the effort
All days of work are guesses.

| | What one gains | Cause | Trial | ms, MiB | Work |
|---|---|---|---|---|---|
| **1** | **Sun by day.** Street and meadow become a sunny day | settings that do not follow the hour | **done**: `local_tone=0.25`, in the street with `exposure=1.6`: brightest 10 % from 174 to 209, the middle of the photographs. In the land 1.6 is a little too much (middle 160, no photograph above 153); 1 to 1.3 fits. **In the evening 0.5 must stay** | 0, 0 | a day: the strength follows the height of the sun, or better the difference between sky and ground |
| **2** | **Night with bright lights**, and colours that differ | curve, settings | **done**: `tonemapper=4 local_tone=0.2`. In the lane the median saturation falls from 0.78 to 0.51 (photographs: 0.30 to 0.77), the brightest 1 % rises from 183 to 244, the brightest 10 % from 105 to 120 (photographs: from 124). Dark parts stay as they are: perhaps `exposure_strength` 0.2, not tried. The court gains as well. Then 40 % white balance (in Python): walls stop being orange | 0, 0 | an hour; Philipp's word on the curve. White balance: half a day |
| **3** | **Signs one can read by day** | content: they only glow, their paint is grey | **done**: the same picture as base colour, six materials. The street has a face at once | 0, 0 | an hour, and the town made anew |
| **4** | **More people in the street** | content | **done**: 16 more beside the 21, on the rounds we have, from the 14 bodies. By night they make the street; by day it is still not full. 0.13 to 0.22 ms for all 16 | 0.2, 25 | one to two days: rounds, tints, `check_people`; then things that drive or are parked, three to five days [G] |
| **5** | **Small things**: notices, prices, stickers, menus, flags, litter, bicycles, cables; worn crates and bins, which stand in front everywhere | content | one house front dressed by hand, beside today's | 0 to 0.1, 10 to 20 [G] | three to five days |
| **6** | **A first picture that sells**: nobody in front of the lens | setting | **done**, in the film: he walks 2 m ahead, and the lane is seen | 0, 0 | minutes: let the clock begin 2 to 3 s later; drops a third as large, an hour |
| **7** | **Puddles without straight ends** | content, see 2 | none needed | 0, 0 | an hour |
| **8** | **A court somebody works in**: faded dye, stained walls, one person | content (it was left new on purpose) | `ages` on its walls and cloth: a few numbers in the file | 0.1, 8 [G] | two days |

**Weighed and not on the list.**
- **Uneven stones and kerbs: no.** Tried: 1188 slabs and kerb stones tilted by about 1 degree and moved by 6 mm. One has to be told where to look, by day and by night. (Cost 0.08 ms.) Twice as much would be a broken street.
- **A real picture behind the large shop window: no.** Tried at the start of `town`: other, not better.
- **Corners and grain: later.** Tried on lane and street: a hint of a photograph, no more. White balance is worth it (2). Motion blur: not tried.
- **Skin and eyes: no.** In no scene the first, second or third thing. The people stand in the light well.
- **Birds, a train, people who react:** after 4. Birds are cheap life for the land; not tried.

## 5. Where the time goes
`passes.py` with the views as `show.sh` has them, two rounds of 600 frames [M]:

| ms | lane | town-day | land |
|---|---|---|---|
| **frame** | **6.04** | **6.58** | **7.19** |
| Ray Reconstruction | 2.72 | 2.79 | 2.83 |
| paths | 1.88 | 2.58 | 1.89 |
| G-buffer | 0.25 | 0.26 | 0.96 |
| what bends and moves, wind | 0.20 | 0.23 | 0.85 |
| clouds | | 0.62 | 0.60 |
| the other passes together | 0.87 | 0.61 | 0.42 |

The columns add up to more than the frame by day (7.1 and 7.6): the clouds run beside other passes, so they really add 0.1 to 0.25 ms [C], not 0.6.

**Worth trying, one thing above all: lamps by day.** With `lights=0` no ray is aimed at a lamp: **town-day 6.58 to 5.53 ms, a sixth of the frame** (both rounds: 0.99 and 1.11). Our strongest lamp glows with 20; noon light on the ground is 8,000 in the same numbers (`day_sky.cpp`). The pictures of street and arcade cannot be told apart at full size (mean difference 1.7 and 2.3 of 255
between single pixels; mean brightness the same), and in 40 frames from a camera at rest nothing flickers more (0.133 from frame to frame in both, the worst hundredth 1.15 in both). Even in the lane at half past five it is not seen.
Built properly: the paths ask for no lamp while daylight outshines all of them by some hundred times, and the change back lies in the dusk, where it must not be seen. A day or two.

**Second, one blind film:** two surfaces a path instead of three (`rt_bounces=2`) saves 0.49 ms in the street by day, 0.29 in the lane, 0.11 in the land. The pictures get 0.4 to 1.1 of 255 darker on average; deep shop rooms lose more (up to 37 in one spot), and I see it
only with both pictures side by side. By the rule of the house Philipp's eye decides. It also makes the known loss of light larger, and it was not measured together with `lights=0`.
**Next to look at:** the land's G-buffer (0.96 ms, four times that of the street: rays through grass and leaves). Ray Reconstruction is 39 to 45 % of every frame and does not get smaller by anything we do in front of it.

## What I am unsure of
- **1 and 2 are taste as well as measurement.** Philipp should see both as films, today's beside the trial, before anything is changed.
- The photographs are few, and people chose and edited them. For the night the difference is clear, for the street by day it is my eye alone.
- `lights=0` was looked at in one street, one arcade and the lane at dusk, not in a walk, and not in rooms that only lamps light.
- Nothing was run on the laptop.
