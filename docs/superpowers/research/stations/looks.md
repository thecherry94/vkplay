# Why good stations look designed

Looked at on 2027-01-01, before Kestrel was drawn for the second time. Philipp about the first drawing: "Can we scale it up a little and add more detail to the station? The general shape is fine but the proportions feel off and it lacks the certain something of a good space station polished design".

About 60 pictures, not counted exactly, a third of them large and the rest on sheets of small ones: players' screenshots of Elite Dangerous on Steam (most of them Orbis, then Dodec, Coriolis, Ocellus, megaships, asteroid bases), some of Ixion, Everspace 2, EVE and X4, and four paintings of the Stanford torus and of Elysium's ring. No picture is kept here, and no shape is to be copied.
The shares were read off the pixels of pictures taken nearly straight on, so they are good to about a tenth. The Elite wiki (elite-dangerous.fandom.com) asked whether I am human and was left alone.

## Shares

| | share |
|---|---|
| Orbis: hub / ring, across | 0.23 (a second picture 0.23; from an angle 0.33, since the hub stands nearer) |
| Orbis: how thick the ring is, seen from ahead / across | 0.08; of that the outer 60 % light armour, the inner 40 % dark with the towns in it |
| Orbis: how broad the ring is, seen from the side / across | 0.19; the gap between its two rings is nearly as broad |
| Orbis: a spoke, length : width at its foot : at its tip | 9 : 2 : 1 |
| Orbis: modules on the axis / the spine that carries them, thick | 2.5; sky is seen between both |
| Jaques (Ocellus with a ring): length / ring across | 1.7 |
| the same, its masses against the ring | 1, then 0.45 and 0.4 (the two balls), then 0.35 to 0.4 long boxes and fins, the spine 0.08 |
| Ocellus: the large ball / the whole length | 0.34, the small ball at the other end 0.15 |
| Dodec: body / with its arms | 0.31; an arm is a tenth as thick as the body and has five or six pieces |
| Coriolis: rings of the mouth / the face they lie in | 0.77, 0.55, 0.40, 0.25: four steps |
| Ocellus' mouth, from the slot outwards | slot 1, lamps 1.6, wall with the name 2.7, lit offices 4.6, rim 5.5 |
| **our drawing of Kestrel C**: hub / all of it | **0.45** |
| the same: a tower, length : width | **2.6 : 1**, no taper to speak of |
| the same: the axis behind the towns | one stick 0.06 thick with nothing larger than 0.15 on it |

## What makes them look designed

1. **One large thing, two middle ones, a handful of small ones.** The large one is at least twice the next. The middle ones differ in kind: a ball, a pair of boxes, a wheel. Kestrel C had two things of nearly the same size, hub and ring, and then nothing until the crates.
2. **Every joint is a part of its own.** A spoke never ends at a wall. It is thick at the hub and thins out in pieces; before the ring it divides, or cables run from two thirds of its length to the ring; on the Stanford torus its foot widens like a trumpet. Where something turns against something else there is a collar, and a dark gap beside it.
3. **Armour outside, life inside, and a dark line between.** The light plates lie on the side that looks outwards. The ring of the Orbis has two light bands and between them, over a third of its breadth, one dark trench full of pipes, all the way round. The side that looks at the hub is dark, and there are the towns, the green and the lamps.
   So from outside one sees clean plates, from inside a city. We had it nearly the other way: beige emptiness outside, and windows as even as static on all sides.
4. **Frames count the size.** Every ten degrees a thin hoop stands a little off the ring of the Orbis, with one rail that runs all the way round through them. That line in the air, no thicker than a hair, makes the ring look finished, and tells how large it is.
5. **The mouth is a well.** Four or five rings, each a step deeper or nearer, each with a treatment of its own: plain plate with the name; a ring of lamps whose beams lie on the plate behind them; offices; a dark groove; then the slot, the brightest and only blue thing. Ribs run across all rings and hold them together. The eye slides down it.
6. **Edges dense, faces calm.** On the Coriolis all machinery and nearly all windows are along the edges of the body, in trenches; the triangles between them are plates, sunk a little, with a dark border. Roughly: a sixth of the surface is dense, two thirds are calm, the rest is dark structure.
7. **Each lamp lights something.** Lamps stand in niches, at the foot of ribs, at the edge of a step, and one sees a pool of light on the plate, not a dot. There are lines too, warm ones, that follow a large edge: thin, unbroken, few. Windows come in fields with borders and plain wall between the fields, never everywhere.
8. **Colour.** Light grey on a quarter to a third, middle and dark grey on most of the rest, one paint on a twentieth, and one colour of light that belongs to the station (orange, or ice blue). The mouth has the other one.
9. **Green is worth more than any detail.** In the Orbis one remembers the inner side of the ring: a strip of gardens that goes up and over one's head. It is also what tells that people live there.
10. **The silhouette has holes.** One sees sky through the ring, between modules and spine, between fins. The masses are heavy because the joints are thin.

Our own ships that Philipp likes (Harrier, Gyrfalcon, Buzzard, Lancer) keep the same rules at their size: seven tenths satin middle grey, a dark part that shows the structure, one paint on a tenth, ten lamps that lie on the hull, and dense places with straight borders: slats, a hatch, an open weapon bay.

## Three distances

| | what has to be read | how large |
|---|---|---|
| 5 km | the outline with its holes; six towns; one lit thing | 100 to 1,000 m |
| 500 m | frames, steps, the trench, decks in fields, the rail, lamps on plates | 5 to 60 m |
| 50 m | seams, hatches, panes with something behind them, railings, trees, a door, letters | 0.3 to 3 m |

## For Kestrel

- Hub no more than a quarter to three tenths of the whole. The harbour cannot get smaller (drum 314 m with its armour), so the whole becomes 1,900 to 2,100 m.
- Towers seven to ten times as long as they are wide at the tip, half as wide there as at the foot; feet that go on over the hub as ribs, heads that divide or widen into the town.
- The mouth as a well of four or five steps, held together by the six ribs.
- Towns: armour and a trench outside, life on the inner side.
- A rail on posts around what turns.
- The axis behind: three masses of different kinds with thin necks between them.

## What became of it

Eight sets of proportions in grey (`drawn/kestrel2/masses.py`, `masses2.py`), two of them drawn finished: **the star** (`star.py`) and **the gardens** (`gardens.py`); `parts.py` is the kit for both, `large_plates.py` makes their skin. What the rules above decided, and what the rounds of drawing taught on top:

- The hub went from 45 to 29 % of the width, a tower from 2.6 : 1 to 12 : 1 seen from ahead, and it widens at both ends by one soft curve: 584 m deep in the hub, 180 m in its middle, 350 m in the street of the town. Before that curve ran on into the town as well, the town hung below it like a lamp on a foot.
- Colour of light has a meaning, or it is decoration: **blue is the way in** (the gap around the mouth, the lamps on the ribs, pads), **warm is where people are**. With lamps in turns of both colours at even distances every ring was a row of polka dots. A wash along a whole edge, strong at six places and nearly nothing between them, reads as light; a pool every 15 degrees reads as a pattern.
- Windows: whole decks are lit or sleep. Lit rooms thrown by chance are static on a screen, lit decks are lines, and lines have a size.
- Size from close by comes from five things, none larger than 3 m: a door, people, a railing, a lamp, furniture before a lit wall. And from a ship one knows: our own Harrier in place of a symbol did more than any seam.
- Glass has to be seen: a little of what scatters light, more where one looks along it.
- Trees as balls on sticks in a row make a model railway of it. Groups of different height, dark, with bushes at their foot.
- A paint of 0.30 is near white under this sun; 0.20 is the light grey that is meant.

What the size would cost in the game (calculated, not tried): `docs/superpowers/plans/2027-01-01-kestrel-size.md`.
