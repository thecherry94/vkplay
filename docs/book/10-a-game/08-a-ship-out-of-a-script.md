# A ship out of a script

## Why

One's own ship is in every picture of the game. The first one had twenty flat surfaces, which was enough to judge how it flies and too little for everything else. What a good ship has are hundreds of joints, slits, pipes, letters, scratches and stains, and all of them in places where they make sense.

Somebody with years of practice builds that by hand in a few weeks. We cannot, and we do not want to depend on one file that nobody can change any more. So a program builds the ship: `tools/space/fighter.py`, which Blender runs without a window. If the wing shall be longer, one number changes, and joints, dirt and paint follow.

## The idea

**Large, middle, small, in that order.** First a form that one knows from its shadow: a slender hull, two engines, wings that droop, two tilted fins. Then what it has to have to work: intakes, a spine, guns, nozzles. Only then joints and lids. They are dense in some places and leave others in peace, or the eye finds nothing to rest on.

**Joints are cut, not painted.** The camera comes close, and the sun stands low. A groove of 3 centimetres with real walls throws a real shadow. The fine lines between them, and the heads of rivets, are only in the normal map.

**The shape says where it is old.** Paint goes first where something sticks out. Dirt stays where nobody can wipe. Both can be measured: at each pixel of the texture Blender sends rays and asks how open the place is, and compares the surface with itself rounded by 3 centimetres. Where the two differ is an edge.

**Everything else is drawn from outside.** Paint, stripes, letters and streaks are drawings as big as the ship, in metres, seen from above, from below and from both sides. Each pixel of the texture knows where on the ship it lies and looks itself up. So a stripe runs across ten plates without a break, however they are scattered on the sheet.

## The details

**A groove that follows a surface.** Rays are sent from outside onto the hull before anything is cut into it. Where they hit, and which way the surface looks there, makes a line in space. Along that line runs a tool with a square profile, and Blender takes it away from the hull.

{{code: tools/space/shapes.py#groove-tool}}

**Flat triangles only.** A cut leaves long thin triangles beside each groove. If their corners took their normals from their neighbours, the surface would look dented there. They take them from the hull as it was before the cut.

**What nobody sees goes.** From several points on every triangle 28 rays look for a way out. If none finds one, the triangle is left out. Of 100,975 on one side and the middle 72,268 were left in one of the builds.

**One half, but two textures.** The ship is built for its right side and mirrored. If both sides shared their texture, every scratch would be there twice, and one sees that at once from behind. So whatever looks up has a texture of its own on each side. What looks down, and small things, share.

**Small things have no place on the sheet.** Pipes, bolts and the walls of grooves take their colour from a narrow strip with one field for each stuff: steel, copper, rubber. What is saved there makes the hull sharper: 113 pixels a metre.

**Where paint has gone.** Edges, the side that flies in front, and three sizes of chance are added up. Above a limit there is metal, just below it a rim of primer.

{{code: tools/space/paint_fighter.py#worn-through}}

**Heat.** Steel that was hot has a thin skin of oxide, and its colour tells how hot it was: straw, brown, violet, blue. Along the nozzle the colours follow each other in that order, and the last hand's breadth is soot.

**Twelve megabytes.** That is the limit for one ship. Colours come from a table of 256 for each sheet, some of them reserved for the way from one paint to the next, since these are rare and yet make an edge smooth. Normals are kept in 16 bits, tangents in 8, which the extension `KHR_mesh_quantization` allows.

**A family.** In a fight one has a moment to see who that is. So the others got a shadow of their own, and only then colours. Our fighter is round, blue and white, with a glass canopy and wings at its back. The raiders have flat armour with sharp edges, claws that point ahead, a back of plates that lie over each other, slits that glow instead of glass, and engines whose insides show between the plates. What makes the family lies in one file, `raider.py`, and each function there takes a size: the light ship has 18 metres, the heavy one 35, and both came out of the same functions. Pipes in an open bay grow along with the ship. When they did not, bays alone took 53,751 of the heavy ship's 128,779 triangles, for detail that nobody could have made out.

{{code: tools/space/raider.py#back}}

An engine without a skin sounds like more work than one with it, and is less: a drum, broad and narrow by turns, pipes along it, boxes between them, hoops, and at last a few flat plates that leave gaps.

{{code: tools/space/raider.py#bare-engine}}

Their mark is three strokes of a claw. It is drawn from above in metres, right across several plates, so the gaps cut through it as they would through real paint.

{{code: tools/space/paint_raiders.py#claw-mark}}

**What is left of it.** When a ship bursts, plates of nobody's colour used to fly away. Now a program without Blender tears each ship into eight pieces: every triangle goes to the nearest of eight places, but the distances are bent by noise, so the borders are jagged, and where two places are about as near it burnt away. The hull is only a skin. So each piece gets its own inner side, 6 centimetres farther in, and walls along every torn edge. Small things such as pipes and bolts are left out. All three ships together take 97,226 triangles.

{{code: tools/space/wrecks.py#torn}}

## In our code

| File in `tools/space` | What |
|------|------|
| `shapes.py` | closed bodies, cuts, grooves, plates |
| `kit.py` | what other ships can use: nozzles, slits, bays full of pipes, a pilot |
| `yard.py` | hidden triangles out, normals, the other side, the glTF file |
| `surface.py` | places on the sheets, baking, drawings, letters, noise |
| `fighter.py`, `paint_fighter.py` | this ship: its shape, its paint |
| `raider.py`, `paint_raiders.py` | what all ships of the raiders share |
| `skua.py`, `marabou.py` | their light and their heavy ship |
| `wrecks.py` | pieces of all three, for when they burst |
| `look_at.py`, `check_ship.py` | pictures of the finished file; is it what the game needs? |

To build and to look at it:

    blender --background --factory-startup -t 4 --python tools/space/fighter.py -- assets/models/space/fighter
    blender --background --factory-startup -t 4 --python tools/space/look_at.py -- assets/models/space/fighter/fighter.gltf out/ships views=chase,front,wing2,cockpit2

With `draft=1` after the folder it takes a minute instead of five, without textures.

## Checking it

The tests `space_fighter_file`, `space_skua_file` and `space_marabou_file` read the glTF files without Blender: triangles, primitives, bytes, size, normals, tangents, whether every picture is there, whether engines and muzzles are where the game lets flames and shots begin. `--catch` damages the file in eight ways and wants to notice each.

Whether it looks good no test can say. That took eight rounds of pictures from behind, from the front and from close by.

## What went wrong

**Black splinters.** The first cuts left black triangles beside the grooves of round parts. Two things were behind it. Blender puts the pieces of a face together again after a cut, and a face with four corners on a round hull is not flat, so its new triangles went astray. And the faster of its two solvers left holes that made the next cut fail in silence. Now bent faces are split before, all tools of a part are taken away at once with the exact solver, and the volume that is gone must fit the volume of the tools.

**A ship with mould.** The right half was covered in grey spots, the left one was fine. The bodies from which the ship had been put together were still lying in the scene, exactly where its right half was. For the rays that ask how open a place is, everything there was covered. They are thrown away now before the baking.

**Everything too bright.** Blender did not find its table of colours on this computer, said so in one line, and read all textures as if they were linear. The blue looked like chalk. `look_at.py` notices that now and turns the colours itself.

**An engine without a fire.** The heavy ship's middle engine was black inside. The end of its hull had been hollowed out by half a metre, and the bottom of the nozzle, which glows, lay behind that wall. Nothing complains about such a thing: the rays that look for hidden triangles had rightly thrown the glow away. It was seen in the first picture from behind.

**A ship that looked dirty instead of real.**

{{figure: figures/10-clean-paint.png}}

The first ship a player gets had streaks, stains, plates of other ships and scars on every square metre, because she was old. A picture of a loved game beside ours showed what that had cost. In numbers, the fine detail was the same in both. But theirs lay in open hatches and along edges, and ours lay everywhere. The brightest
hundredth of their hull was at 0.88, of ours at 0.52: no lamp could be seen in our paint. And the wall behind our ship was brighter than the ship.

So she got paint of her own (`tools/space/paint_sparrow.py`). Few large areas in two colours, with borders that run at one slant over hull, engines and wings. Lacquer with a roughness of 0.2 instead of 0.5 to 0.9. Wear only at edges, dirt only where no cloth gets to. The grooves between plates were cut half as wide, since a line of three centimetres on
every plate looks drawn. The bake of shape and shadow is kept in a file, so that another paint takes 20 seconds instead of five minutes, and four of them could be compared in the hall.

**The skin of an orange.** As soon as the armour of the large ships had to mirror a lamp, it had waves. A little noise had been added to the height of its plates, to make them less perfect, and rough paint had hidden it for weeks. It is gone. The picture of the relief shrank from 3.9 MB to 78 KB.

## Further reading

- Khronos, *glTF 2.0 Specification*, on tangents, and the extension `KHR_mesh_quantization`.
- Morten Mikkelsen, *Simulation of Wrinkled Surfaces Revisited* (2008): the tangents that both Blender and we use.
