# Somebody walks

## Why

A renderer that can bend [skins](04-skins.md) needs somebody to bend. The usual way is to
buy a figure and record a person walking. Neither may go into a public repository that is to hold
only what we made ourselves. And a figure from a shop does not teach how a walk works.

So the lane of [A street at night](../05b-air-fire-water-glass/01-a-street-at-night.md) got somebody of its own:
a long raincoat with the hood up, under an umbrella, on the way home. 14 155 triangles, 24 joints,
and every step calculated.

{{figure: figures/06-walker.png}}

    preview_model assets/models/night_alley/night_alley_walker.gltf 06-walker.png 0.75,1.45,0.2,48,-4
        environment=assets/models/night_alley/night_sky.hdr sun_strength=0 exposure=1.3 time=8.2
        width=960 height=540 samples=256

The renderer shows the same with `--scene model --model
assets/models/night_alley/night_alley_walker.gltf --set time=8.2`; without `time` the figure walks.

From afar that was enough. From two metres one saw a doll in a yellow bell, and no work on the formula would have made a face of it.
So there is a second somebody, a real one: face, hands and gait come from people who built such figures for ten years, and
the coat falls as cloth. The files of others stay out of the repository. A script fetches them, a tool of ours turns
them into the lane's, and without them the first figure walks on.

{{figure: figures/06-person.png}}

    scripts/dev.sh person                               (or: cmake -P scripts/fetch-person.cmake)
    vkplay --model assets/downloaded/night_alley_person/night_alley_person.gltf --set time=4.4
        --camera -0.50,1.48,-0.25,180,-4 --frames 120 --screenshot out/person.png
        (and the settings of scripts/show.sh, with rain; here at half its size)

This chapter tells of both. What it says about feet, knees and loops holds for either.

## The idea

**Choose somebody you can make.** Faces and hands are hard, and everybody notices what is wrong
with them. A raincoat hides nearly all of it. What is left is an outline: hood, shoulders,
coat, boots, umbrella. One knows it at once, from behind and from far away.

**The feet decide.** Moving the body and letting the legs swing along looks like skating, because the
feet slide. We begin at the other end. Each foot is put down at a place on the ground and stays there
until it is lifted. The hips follow the way at 1 m/s. Where the knees are then follows
from hips and feet. This is called **inverse kinematics**.

**Cloth without a simulation.** The coat hangs on eight joints of its own that belong to no
bone: four at the waist, four at the knees. They ask at every moment where the legs are, and
swing out just so far that no leg shows through.

**Take from others what you cannot make.** The person is one of 115 in Microsoft's Rocketbox library, under the MIT licence: 7200
triangles around 80 joints, eyelids included, pictures of 2048 x 2048 pixels for the head alone, and walks recorded for the same
skeleton. We take the head, the hands, a strip of trousers and one stride. Everything else is under a coat.

**Bend the street, not the walk.** The recording goes straight ahead, our lane does not. We leave the walk as it is and bend the ground
under it: what stands so many metres ahead in the recording stands as many metres along our way.

{{diagram: diagrams/bent-way.svg}}

**Cloth with a simulation, but not while we draw.** Folds are what makes a coat, and folds are physics. So the coat is cut, put on, and
falls for thirty seconds, once, when the scene is made. That takes a minute and a half. What the renderer gets is a skin like any
other: 150 joints that move the coat nearly as it fell.

## The details

**A stride** takes 1.25 seconds. For 62 % of it a foot is on the ground, so for a while both are.
It lands on the heel with the toes 13 degrees up, lies flat, then rolls over the ball until the heel is
44 degrees up. What touches the ground is the point everything else turns about: first the heel, then the
ball. In the air the foot follows a cubic curve that begins and ends with the speed the ground wants, so nothing
jerks when it leaves or lands.

**The knee** is a corner of a triangle. Hip, knee and ankle: two sides are bones and never
change their length (42 and 40 cm), the third is the distance from hip to ankle. The law of cosines gives the
angle, and the direction of walking says to which side the knee points. Elbows work the same way.

**The rest is small.** The hips sink and rise by 13 mm twice in a stride, sway 20 mm towards the foot that
carries, and turn by 5 degrees with the leg that swings; the chest turns 3.5 degrees the other way. The
head stays calm. Passing the bar it looks to the left for three seconds.

**Cloth gives way before the leg arrives.** The room a leg needs changes quickly, cloth does not. So each
joint of the coat takes the largest need of its surroundings in time: it begins earlier, rising by at most
90 degrees per second, and falls back by at most 45. The coat is always as wide as it must
be, never jerks, and seems to have weight.

**One surface.** Coat, hood and sleeves are one formula, made into triangles like the cat of the lane. Folds are part of the
formula: round outside, sharp inside, deeper towards the hem. Flap, belt, slit, collar and pocket flap are strips
laid onto the finished surface. Each corner then gets its weights from where it is.

**What makes it cloth** is finer than a triangle of 2.6 cm: pleats below the belt, creases inside the elbow,
rays from the armpit, seams, hems. They are in a normal map. A repeating picture cannot do this, because a crease
belongs to its place. So every place on the coat has its own spot in one picture of 2048 x 1024 pixels: the body
unrolled like the label of a bottle, each sleeve along its bent middle, and a patch for every strip.

{{figure: figures/06-coat.png}}

This is `assets/models/night_alley/textures/coat_normal.jpg` at half its size, as `make_night_alley` paints it.

The picture is painted from the same places in space as the shape. For each pixel we ask: which point of the coat is
this, how far is it from belt, elbow, armpit, seam and hem? That gives a height in millimetres, and the slope between neighbouring
pixels gives the normal. Nothing in it is narrower than about 4 mm, so nothing glitters when the figure walks.

**Not equally wet.** The umbrella keeps the shoulders dry: roughness up to 0.50 there, down to 0.25 at
the hem, with broad bands where water runs. And the hem is worn and splashed. A thing that shines everywhere alike looks
like rubber.

**Between the keys.** There every joint follows a spline of its own. A foot hangs below shin, thigh and
hips, and what each of them is off between two keys adds up. With eight keys to a step the soles sank 5.5 mm into the ground,
with twelve 2.9 mm.

**A loop needs two hidden ends.** After 30 seconds the figure is back at the beginning. It begins behind the
camera and leaves around the corner of the cross street. The flight of the camera takes 30 seconds too, so
the figure never walks through it.

### The real one

**Every foot bends its own piece of street.** If the whole person were turned at the hips, a foot that stands still in the recording
would be swung around in every bend. So hips and feet are each placed where they are along the way, and the legs are
fitted in between, as above. Standing feet stand.

**Other shoes.** In the file he wears leather shoes, here rubber boots with a thicker heel. In each pose we look
for the lowest point of the sole. While the foot stands, that point stays where it was and lies exactly on the ground; in the air the foot goes back to
its own way. And because every step is put down up to 18 mm longer or shorter than the recorded one, a leg is
sometimes too short. Then the hips go down, by 12 mm at most, beginning a third of a second ahead.

**What is alive.** The head turns to the bar, and the eyes are there 0.18 seconds earlier. Otherwise the gaze rests on something for 1.3
seconds and jumps to the next. It does not nod with the head. Every three seconds he blinks: down in 0.09 seconds, up in 0.2. The
eyeballs are smoother than anything else on him, so that a lamp stands in them as a small bright point.

**Cloth is points and three wishes.** 25 000 points, 11 mm apart. Each falls, and then the wishes are heard in turn: edges want to keep
their length, two neighbouring triangles want to be flat, and nothing wants to be inside a body or another layer. Each
wish moves a few points a little. This is called **position based dynamics**. One round is far from exact, but
with 36 rounds of 0.9 milliseconds for every pose the errors stay small. It is better to make many small steps than to repeat the
wishes in a large one.

**How bent is bent?** For cloth that was cut flat and hardly stretches there is a beautiful shortcut: the sum of four points, each times a fixed
number, is zero where two triangles lie flat, and grows evenly the more they are bent. The four numbers follow from the
cut, once and for all. A strip 10 cm long, held at one end, hangs down by 4.65 mm in our solver. The formula for a beam says 5.36.

**Folds are cloth that is too much.** The first coat was cut around a smooth shape and fitted it. It fell, and nothing happened: whoever looked at it saw a rubber doll. Four times as many triangles did not help. What makes a fold is cloth that finds no room. So every point of the cut says how much larger the cloth is there
than the shape it was cut around: sleeves by 22 per cent in length and 16 in width, the body by 21 around, the hood by 20 both ways, and at the wrists it is a third *smaller*, because a tab holds it together. Only the lengths change that the edges want to have. Along a seam the thread is 5 per cent shorter than the cloth, and
that alone puckers it as in a shop.

{{figure: figures/06-raincoat-before-after.png}}

**It must grow into its size.** Cloth that is a fifth too large from one moment to the next crumples like a paper bag, in waves as short as the triangles allow. So it becomes larger in the 1.2 seconds in which the arms go down, and is eight times as stiff meanwhile. Then it finds a few large folds.

**Oilskin remembers.** A shirt is flat again when one takes it off. Oilskin, bent sharply once, keeps a crease, and bends there more easily the next time. So two triangles do not always want to be flat. If they are bent more than a radius of 5.6 cm allows, the angle they long for goes along. That is what gives the coat flat faces with edges between
them, which the light catches, and not the soft waves of a curtain. Where it lies double it stays smooth: at the hem, the cuffs, the closure, and in the peak of the hood, which is stiff.

**Few triangles, many folds.** The coat falls with 50 000 triangles and is drawn with 22 000. What gets lost goes into the picture. Each pixel of the pattern belongs to one place of the fine cloth and to one of the drawn cloth. The normal map says how the first is turned, seen from the second. It is taken at one moment, after three seconds of walking. Large folds
move with the joints; small ones stay where they are in the cloth, as creases do.

The same fine cloth tells how sharply it is bent. Ridges are rubbed: paler and duller. Dirt stays in the valleys. And there is no longer one yellow, but a bleached and a warm one, with streaks where rain ran down.

**The body the cloth knows** is not the person. It is 24 rods with round ends, thicker by the clothes that one wears under a coat. Five more rods
lie between the legs, because stiff cloth does not get in there, and once in, it never came out again.

**A sewing pattern.** Rain sticks to a thing that bends by its texture coordinates (see [Wet
things](../05b-air-fire-water-glass/05-wet.md)). If a pattern is stretched, so are its drops. So the coat is laid flat as a tailor would, front, back, sleeves
and a hood of three pieces, and one pixel is one millimetre everywhere. Seams run where the pieces meet. All that is sewn on, the closure with its press studs, flaps, hems,
a blue lining, a cord, has its place on the pattern and goes where the cloth goes.

{{figure: figures/06-pattern.png}}

This is `oilskin_normal.jpg` at half its size, as `make_night_alley` paints it: each pixel asks which point of the coat it is, and how far that is from the next seam, hem, elbow or
fold.

**Joints for something that has none.** We know where each point of the coat is at each of 901 moments, and look for 150 stiff pieces and
four weights for each point that say the same. Both at once is hard. But if the weights are known, each piece is one
best rotation; and if the pieces are known, the weights of one point are a system of a few equations. So they take turns, ten times. On average the
coat is then 2.7 mm from where it fell. What is sewn on hangs on the same joints as the cloth below it, or it would come through.

**How fine must it be?** That is two questions. *To fall*, cloth needs triangles that are smaller than its creases. At 18 mm it has none, at 12 mm they are there, at 8 mm it looks much the same and takes more than three times as long. We took 11. *To be drawn*, 22 000 are enough, because the picture has the rest; what shows first is the rim of the hood close to the face. The face
itself has the 2900 triangles that it came with. Cut into four each and rounded, it looked the same from 80 cm.

**What it costs.** On the RTX 3080, 1920x1080 with Ray Reconstruction, while the figure comes from 8 m away up to the camera, in ms (the
middle one of three runs, of each the median of 480 frames, 2026-12-24):

| | nobody | our own figure | the real one |
|---|---|---|---|
| skins | 0 | 0.008 | 0.009 |
| refitting and building his trees | 0 | 0.104 | 0.122 |
| G-buffer | 0.17 | 0.175 | 0.183 |
| paths | 2.54 | 2.88 | 2.98 |

So 37 000 triangles instead of 14 000 cost 0.12 ms more in these passes. (The whole frame differed by 0.12 to 0.17 ms in three series; the rest is noise of
other passes.) What costs most is not that somebody has more triangles, but that somebody is there.

The coat with folds came later. It took the figure from 37 000 triangles to 41 000, and a frame from 5.67 to 5.69 ms (median over the whole walk, `quality=3`, 2026-12-25). That is less than two runs of the same program differ. The folds themselves cost nothing: they are in a picture that was there before.

## In our code

A foot on the ground:

{{code: tools/night_alley/walker.cpp#on-the-ground}}

The corner of the triangle:

{{code: tools/night_alley/walker.cpp#reach}}

The room the coat has to make:

{{code: tools/night_alley/walker.cpp#coat-room}}

The pictures of the coat:

{{code: tools/night_alley/raincoat.cpp#coat-pictures}}

And the real one. The street that is bent:

{{code: tools/night_alley/person_walks.cpp#bend-the-street}}

Soles that hold:

{{code: tools/night_alley/person_walks.cpp#soles}}

One pose of cloth:

{{code: tools/cloth.cpp#cloth-step}}

The coat, put on and worn:

{{code: tools/night_alley/person_walks.cpp#wear-the-coat}}

How much too large it is, and where:

{{code: tools/night_alley/oilskin.cpp#looser}}

The folds that go into the picture:

{{code: tools/night_alley/oilskin.cpp#folds-into-picture}}

Four weights for one point, and the turns that weights and joints take:

{{code: tools/cloth_joints.cpp#best-weights}}

{{code: tools/cloth_joints.cpp#fit-joints}}

What every place on the coat looks like:

{{code: tools/night_alley/oilskin.cpp#coat-spot}}

And the files of others, of which nothing is believed:

{{code: tools/person.cpp#read-person}}

## Checking it

`check_night_alley night_alley_walker.gltf walks` bends the figure as the renderer does, on the CPU:

- 60 times a second: a corner of a sole that touches the ground may not move by more than 8 mm while it does
  (5.0 measured), nor sink by more than 4 (2.9). No camera may come too close, and the one of the flight is asked
  at the time it is there: 0.50 m.
- At 215 moments: no leg cuts the coat, and the figure cuts nothing in the lane, neither what stands still nor lanterns
  and umbrellas in the wind.
- Where the loop starts again, no camera may see the figure. One does, looking back through the whole lane:
  19 m away, it sees somebody appear before the fence.

Four kinds of damage prove it (`night_alley_walks_catches_*`): a coat that gives no way, a body 5 % faster
than its feet, a way through the red umbrella, and a walk that begins before the camera.

**The real one** passes the same check: soles slide by 5.3 mm at most and are never deeper than 1.4 mm in the ground, no leg comes through the coat,
and the same four kinds of damage are noticed (`night_alley_person_walks`). It needs the fetched files. What does not:

- `cloth`: free fall, the speed at which level cloth falls through air (2.38 m/s, calculated 2.39), the strip that hangs down, cloth that ground takes
  along, two layers on a ball, heavy cloth that falls onto a thin rod. A strip that hung over a rod and is then let go: in free fall a shirt opens to 176 degrees, oilskin to 27. A sheet of 12 cm that was cut a fifth too large is 14.4 cm wide. And a mesh that known joints have moved is found again to 0.4 mm.
- `oilskin`: a fine and a coarse cut are the same coat, to 2.1 mm. If all the fine cloth looks up a little more than the drawn one, so does the picture; if it looks to his right, the picture looks to the left, since one sees him from the front.
- `person`: a person of two joints that the test writes itself, and 1500 damaged copies of it. They may be refused. Nothing may break, and what is
  accepted must be whole.

| N | Mistake | Noticed by |
|---|---|---|
| 320 | a hood keeps nothing dry | `wet_on_cpu` |
| 321 | stiffness counts twice | `cloth` |
| 322 | the body's movement is forgotten in friction | `cloth` |
| 323 | layers of cloth do not feel each other | `cloth` |
| 324 | joints shift but never turn | `cloth` |
| 325 | feet are turned with the hips' piece of street | `person_walk_break_325`: a sole slides by 15 mm |
| 326 | soles are not held | `person_walk_break_326`: 11 mm |
| 327 | being pushed out of a body gives cloth speed | `cloth` |
| 631 | oilskin forgets its creases | `cloth`: 176 degrees |
| 632 | nobody tells the cloth that it is too large | `cloth`: 12.0 cm |
| 633 | a buttoned cuff slips | `cloth` |
| 634 | the folds are painted upside down | `oilskin` |
| 635 | what is sewn on does not turn with the body | `cloth`: 170 mm |

## What went wrong

**A coat that shot itself away.** Cloth inside the body is moved out, and in this method speed is simply the way a point has come. So being moved out
*was* speed. In the film the hem flickered. The test we then wrote lifts a ball by 3 cm under a sheet, and the sheet flew 1.6 m high. The first repair, taking that speed
away again, let it fly 4.5 m: now the edges around the moved points were stretched and snapped back. What helped was patience. Cloth that is too deep comes out at half
a metre per second, not at once.

**The sleeve that slipped off.** Patience was half of the answer. Taut cloth pulls, and an arm that pushes back only gently is pulled through. The right sleeve hung
empty at his side, his bare forearm came out of his chest, and the check of the lane said "0 problems": no leg came through the coat. We saw it in a
picture. Now whatever moves into a body is stopped within the same step, and only what was inside before comes out slowly. And the tool refuses to write a coat whose cuff is more than 9 cm
from the wrist.

**A sleeve that swallowed the hand.** Longer sleeves slid down over the fingers until the tool said that the cuff was 16 cm from the wrist. A narrow cuff should stop at the thumb, we thought, but ours simply stretched over it. Now each point of the cuff is on a leash: it gets no further than 7.5 cm from the wrist. That is what a button does.

**Waves like a zip.** Fine ripples ran along the upper arms, all of the same width. They followed the grid the cloth had been cut from: rows of long thin triangles buckle first. Before it is sewn, every point now moves towards the middle of its neighbours, twelve times. A trace of it can still be found in the picture above.

**A hood that stayed behind.** The hood sits on the head by a handful of points, and they went where the head went. But they did not *turn* with it. For twenty seconds nobody noticed. Then he goes round the corner, and the hood looked on down the lane, with its peak over his left eye. The tight hood of the first coat had been dragged along
by friction. Now those points turn as the head does, and the tool refuses a coat whose hood moves by more than 5 cm before the face; with the mistake it stops after 6.4 seconds. We had looked at him from all sides, but only in the first ten seconds.

**Too long for its boots.** The check found that a leg came through the coat, at 9 of 215 moments: the hem had caught on the tops of the boots. It is 4 cm higher now.

**A notch in the hem.** A small dark patch flickered at the lower edge. The inside of the hem was blue like the lining, and in a tight fold it came through by some millimetres. But a hem is the *same* cloth, turned in. It is yellow now, and the patch has gone.

**Soles in the ground, but only in the file.** In the program each sole stood at 0.0 mm. In the file it was 5 mm deep. We had written down how each
joint turns, and that the hips move, as with our own figure. But in a recorded person some bones also shift against each other, by a few millimetres. Now every joint
that shifts has keys for it.

**Black splinters along the hood.** The lining lay 2 mm inside the cloth and still came through, because each had found its own weights. Two answers that
are each right to 2 mm can lie on the wrong side of each other.

**Warts.** Drops of rain sat on his forehead as they do on painted metal. A face is neither paint nor cloth, and it is under a hood. A material can now say that rain never gets to
it.

**A black wedge at the side.** The coat's front corners swung out by up to 22 degrees, the back ones by 13, and between them
the cloth turned black. A bent normal knows how its joints have turned. It does not know that the cloth between two joints
is now slanted because one has turned further than the other. So it pointed away from the camera
where the surface did not. The cure was less difference: corners swing forwards and backwards, hardly sideways, and pull each other
along.

**A ballgown.** The first coat had four joints. A knee pushed the front away, and from there the cloth went
straight on, out to the hem. Real cloth is pushed out *at the knee* and hangs down below it. That needed the second
row.

**An inflated figure.** The first coat had folds in its shape and the same gloss everywhere, and from far away it was fine. From
two metres it looked like a balloon. Its outline was that of a bottle, too: neck and shoulders
flowed into each other. The second had shoulders, but it shrugged: the middle of each sleeve ran on into the body, upwards, and lifted the
cloth. Now a sleeve ends round where the arm begins.

**Glitter.** The first surface had raindrops from the picture of the umbrellas, tiny and nearly as smooth as a mirror. On something that
walks, each lights up for one frame and is gone in the next.

**Toes in the asphalt.** The toes stay flat while the foot rolls over the ball, and point down when it leaves the ground.
At first they did so too early: the tip was 26 mm below the street. Now they bend only as far as their height allows.

**Through the camera.** The first way led straight through the camera of the view "back". The check said so before
anybody could be startled by it.

## Try it yourself

**1. The last centimetres of a leg.** Thigh and shin are 42 and 40 cm long. How far is the knee bent if hip and ankle are 78 cm apart? And at 79, 81 and 82? The law of cosines says

    cos(knee) = (42² + 40² − distance²) / (2 · 42 · 40)

What would one see if the hips of somebody who walks were off by a few millimetres from frame to frame?

### Answers

**1.** 144, 149, 162 and 180 degrees. From 78 to 79 cm the knee opens by 5 degrees, from 81 to 82 by 18. Close to straight a millimetre at the hip becomes a jerk at the knee. So the legs must never get quite straight, and the hips go down a little before a long step.

## Further reading

- Chris Welman, *Inverse Kinematics and Geometric Constraints for Articulated Figure Manipulation*, 1993: the
  general problem, of which ours is the simplest case
- Rick Parent, *Computer Animation: Algorithms and Techniques*, the chapters on walking and on cloth
- Verne Inman, Henry Ralston and Frank Todd, *Human Walking*, 1981: how people really do it
- Mar Gonzalez-Franco and others, *The Rocketbox Library and the Utility of Freely Available Rigged Avatars*, 2020: where our person comes from
- Miles Macklin, Matthias Müller and Nuttapong Chentanez, *XPBD: Position-Based Simulation of Compliant Constrained Dynamics*, 2016, and Macklin and
  others, *Small Steps in Physics Simulation*, 2019: the cloth
- Miklós Bergou and others, *A Quadratic Bending Model for Inextensible Surfaces*, 2006: the four numbers
- Gong and others, *Cloth Animation with Time-dependent Persistent Wrinkles*, Computer Graphics Forum 2025: creases that depend on how long cloth was pressed, which ours do not
- Binh Huy Le and Zhigang Deng, *Smooth Skinning Decomposition with Rigid Bones*, 2012: joints for something that has none
