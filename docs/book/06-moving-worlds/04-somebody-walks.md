# Somebody walks

## Why

A renderer that can bend [skins](03-skins.md) needs somebody to bend. The usual way is to
buy a figure and record a person walking. Neither may go into a public repository that is to hold
only what we made ourselves. And a figure from a shop does not teach how a walk works.

So the lane of [A street at night](../05-real-time/10-a-street-at-night.md) got somebody of its own:
a long raincoat with the hood up, under an umbrella, on the way home. 14 155 triangles, 24 joints,
and every step calculated.

{{figure: figures/06-walker.png}}

    preview_model assets/models/night_alley/night_alley_walker.gltf 06-walker.png 0.75,1.45,0.2,48,-4
        environment=assets/models/night_alley/night_sky.hdr sun_strength=0 exposure=1.3 time=8.2
        width=960 height=540 samples=256

The renderer shows the same with `--scene model --model
assets/models/night_alley/night_alley_walker.gltf --set time=8.2`; without `time` the figure walks.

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

**Between the keys** every joint follows a spline of its own. A foot hangs below shin, thigh and
hips, and what each of them is off between two keys adds up. With eight keys to a step the soles sank 5.5 mm into the ground,
with twelve 2.9 mm.

**A loop needs two hidden ends.** After 30 seconds the figure is back at the beginning. It begins behind the
camera and leaves around the corner of the cross street. The flight of the camera takes 30 seconds too, so
the figure never walks through it.

## In our code

A foot on the ground:

{{code: tools/night_alley/walker.cpp#on-the-ground}}

The corner of the triangle:

{{code: tools/night_alley/walker.cpp#reach}}

The room the coat has to make:

{{code: tools/night_alley/walker.cpp#coat-room}}

The pictures of the coat:

{{code: tools/night_alley/raincoat.cpp#coat-pictures}}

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

## What went wrong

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

## Further reading

- Chris Welman, *Inverse Kinematics and Geometric Constraints for Articulated Figure Manipulation*, 1993: the
  general problem, of which ours is the simplest case
- Rick Parent, *Computer Animation: Algorithms and Techniques*, the chapters on walking and on cloth
- Verne Inman, Henry Ralston and Frank Todd, *Human Walking*, 1981: how people really do it
