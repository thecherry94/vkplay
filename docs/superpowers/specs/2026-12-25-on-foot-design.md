# On foot — design

2026-12-25. The camera gets feet: one walks through the lane, the town and the court instead of flying through their walls.
The first piece of the engine that is not a picture.

**As built:** as below, and what the walks by chance have asked for: each ray gives two answers, what stays and what can move, or somebody who stands before a wall would hide it; more rays go up, so that
nobody climbs to where there is no room for a head; a key to kneel, or one could jump in under a shelf and never get out; he remembers thin things that he has touched, or he trembles before them; where it is narrow he makes himself thinner by 6 cm; whoever falls for more than four seconds is put back, not three; 490 rays instead of a few hundred. Numbers: `docs/book/09-in-the-world/01-on-foot.md`.

## Who knows where the walls are?

| | The card answers rays | A copy of the triangles for the processor |
|---|---|---|
| Memory | 40 KB | the town: 1.1 million triangles and a tree around them, about 90 MB |
| Before the first picture | a small shader | building that tree: a second or more on all cores, in a town that opens in one |
| Things that move, people who bend | are there anyway, exactly as they are drawn | must be bent and sorted a second time, or be replaced by posts |
| A landscape of 1900 million placed triangles | the same rays | a tree of trees, as on the card, written by us |
| Delay | two frames | none |
| Without a card, for tests | no | yes |
| For physics later | few hundred questions per frame, two frames late | any number, at once |

**The card.** All it needs exists, and what it says is what one sees. The delay is the price, and somebody who walks can pay it: in two frames at 60 a
second he gets 5 cm further, running 14. What a physics engine will want beside it, falling crates that touch each other many times a frame, needs answers
at once. That will be a second source, for the few things near the player that move, and the walker will not notice: it only knows *a function that
answers rays*. In tests this function is a handful of formulas, or `tools/ray_scene` with a whole scene, on the processor.

## Three parts

1. **`world_rays.*`, `world_rays.slang`**: the program hands over up to 512 rays with a frame, and reads what they hit when that frame is done. It knows nothing
   of feet; whoever wants to know later what one looks at asks the same way. No question, no work.
2. **`walker.*`**: pure arithmetic. `walker_rays` says what a walker wants to know, `walker_learn` takes the answers, `walker_step` moves it.
3. **The glue** in `app.cpp`: keys, a key to switch, scripts.

**The questions.** From the middle of the body outwards in 32 directions at five heights (knee to head): walls. From the height of the head straight down, along the same 32
directions, close and further away: a map of heights. It shows the ground, but also tables, railings and low awnings, which rays at five heights would miss.
A few straight up, for a jump.

**The answers** are places in the world, not distances. So it does not matter that the walker has moved on since: a wall is where it is.

**Ground.** Going outwards from the feet, whatever is at most 35 cm higher than the place before is ground; whatever is higher is a wall. The feet do not stand *on* a point but on a mean of the ground within 30 cm.
That turns a kerb into a small ramp and stairs into one long ramp, without any smoothing in time and so the same at every frame rate.

**Walls.** The body is a post, 30 cm around. The near plane's corner is 15.5 cm away from the eye at 16:9, so half of that is a margin. Small steps; after each, whatever is closer than 30 cm pushes the post
out, and speed towards it is gone: what remains slides. Things that move push first and walls last, so nobody can push somebody into a wall.

**Falling** is a real fall. Knees are a spring: after landing the eyes go on for a moment and come back. Whoever falls for more than three seconds is put back where he stood last.

## What a body feels

Everything solid, and panes of glass. Not water, and not what a material calls soft: `"extras": {"soft": 1}` in the glTF file, as for `porosity`. Without a word, what has holes (`MASK`) is soft: leaves mostly.
Our scenes need a word at some twenty materials (leaves, stems, washing, cloth in doors), which means making the lane, the court and the town anew by their tools.

## What it must not cost

0.03 ms on the card, 0.05 on the processor; nothing when flying or in pictures. The camera still moves in the frame in which a key is read: only knowledge is two frames old, never input.

## Scripts

`--on-foot` starts on foot. `--walk <file>` has the format of `--flight`, but somebody walks there: the script presses the keys that take him to where the flight would be.
`--path walk:right,forward[,turn]` holds keys down. The same command gives the same walk.

## Tests

Shapes with known answers on the processor (floor, kerb, stairs, walls at all angles, corner, gap, slope, low ceiling, ledge, somebody who walks into you) at 30, 60, 144 and 240 frames a second, with the
delay of the card. A random walk of an hour through lane, court and town. On the card: its answers against those of the processor, and a walk against a wall in a scene. Mistakes 580 to 599.
