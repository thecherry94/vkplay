# Drawing a ship before it is built

Philipp, 2027-01-01: "In the future for any new ship and station designs: Can you create artistic illustrations of several variants for a new ship and present it to me before creating the actual in-game model. Then we can have discussions based on your
drawings." About the first ones: "The designs are too stylized and many details are too exaggerated. What about the huge research library we can draw from?" They had ink along the edges, and each was built around one loud idea: a shield on a turntable,
slats with cranks, a hull folded around a pin. So:

**A drawing is a photograph of a ship that could fly beside ours tomorrow.** Look at the game first: `docs/book/figures/10-harrier.png`, `10-buzzard.png`, `10-shrike.png`, `10-gyrfalcon.png`, `10-lancer.png`. Then at the example.

About the example beside this file he said: "Yes, that's the right direction. This is a good simplistic concept art of the Bulwark. But it needs to be much higher quality and polish for the actual game." So a drawing of that level is enough to talk about:
work on the shape, not on more detail. What the model needs beyond it stands at the end.

## Read before the first line

In `docs/superpowers/research/ships/`: `elite_looks.md` (why Elite's ships look right, with their proportions) and `space_shapes.md` (ships that never see air) in full; of `chassis_design.md` the parts on silhouette, on where guns sit and on light, medium and
heavy; of `second-draft.md` the tables of ships and raiders, for what the ship is there to do; for corvettes and larger `other_games_big_ships.md` and `deep_2_light_and_heavy.md` in `space-games/`. Say in the report which three findings shaped the design.

## The ship

1. **One hull.** From above a closed, broad shape with straight edges that fills most of its rectangle. Everything else is sunk into it or grows out of it. Write down length, width / length and height / length before the first point, and compare with the table in `elite_looks.md`.
2. **Large flat planes that meet in two to four long creases** from the bow to the stern. In cross-section a flat lens or a flat octagon.
3. **A shell, and what is below it**: calm painted armour above, a gap in shadow, a dark hull below.
4. **The bow is cut**, blunt or notched. The seat lies low behind it, in flat panes in a frame.
5. **Engines are blocks at the stern**, half under armour. Weapons are doors that lie flush, each a compartment of its own.
6. **Calm.** Four fifths of the surface are plates and nothing else. Machinery shows in one or two places with straight borders. Two paints and one line of a third, which covers less than a twentieth.
7. **True sizes.** A person is 1.8 m, a pane 0.5 to 1 m, a hatch 0.7 to 1.2, a lamp 0.2 to 0.3, a thruster 0.6 to 0.9, a railing 1.1, a deck 3. The barrel of a gun on a ship of 35 m is at most 0.35 thick and a seventh of the ship long. Nothing is made larger to be noticed.
8. What one remembers is **where the mass sits**: wide or narrow, hunched or stretched, what stands apart and what is missing. That is also how variants differ. Never a mechanism on show, never an object from elsewhere, never a joke. If its idea needs a sentence to be believed, it is the wrong idea.
9. Nobody builds a hull that splits along its middle, a wing without a reason, a part that hangs by a corner. Whatever is joined has a root, a collar or a beam. No violet. No ship of another game.

10. **Calm is not empty.** Philipp, 2027-01-01, about a black giant that was one bar with three seams: "I don't like the vibe and look and feel of the stranger at all. The colors are cool but the shape is too simple. It's just a block in space", and about a flagship of three layers: "could also use more love". A shape needs three
    sizes at once: three to five large masses that one reads from afar and that change as one flies around; within them twenty to sixty middle ones, such as terraces, recesses, bays, batteries, radiators, a superstructure, gaps with depth; and the small ones of true size, in clusters. What is missing is nearly always the middle.
    The larger the ship, the more of them: a hull of 700 m with the parts of a fighter looks like a model.

**The test:** take away all details. Does the bare hull already look like a ship one would want to fly, or fear? If not, no detail helps.

## The picture

- `python3 tools/draw/plate_sheet.py out/draw/plates.png` once; then a script like `tools/draw/example_bulwark.py` (it shows all of it: a hull through cross-sections, a shell over it that is cut, a cabin, engines, doors, lamps).
- Draft: `bash out/draw/draft.sh <script.py>` (half a minute, waits for its turn); from elsewhere with `VKPLAY_VIEW=-145,22` before it, which writes `<name>_-145.png`. At least from ahead, from behind and from below. Final: `bash out/draw/run.sh <script.py>`.
- Title: its name and a letter, nothing else. `idea`: one or two plain sentences on what it is for and how it is built. At most three notes, none over the ship or another.
- Shapes: `tools/space/shapes.py`, `facets.py` (`cage`, `chamfered`: **half** widths), `flowing.py` (`louvres`, `slots`, `jets`, `well`, `lip`, `outline`), `detail.py` (`Skin(...).hit(from, direction, along)` finds a place on a hull). What is cut into a shell: collect it, cut once.
  A thing that does not show is usually inside another one.
- Sheet of all: `python3 tools/draw/lettering.py sheet <out.jpg> <a.png> <b.png> ...`

## What the model has to have that a drawing has not

The drawing decides the shape, its proportions, where things are and the paints. Nothing of its geometry is used. The model is made as `lancer.py` and `harrier.py` are, and **as good as those two
is good enough for now** (Philipp, 2027-01-01: "Our goal should be to be on the same level or even surpass AAA games in quality. But that polish comes much later. First the core systems and good enough visuals."). So: nothing that floats, is cut off or looks unfinished from the
distance one flies at, and no second round of polish for its own sake. What belongs to it:

- a skin of its own at 4096, its seams following its own creases, edges rounded, wear only where something rubs or burns;
- a shell with a thickness one sees at every edge, and a real gap with something in it below; brackets where it is held;
- a cabin with seat, pilot and displays behind real glass in a frame with depth; for ships one flies a room of its own;
- doors with hinges, a lip and an inside; the weapon on its jack, moving through every position without touching (`test_space`);
- engines with an inside: vanes, a throat, a glow that lies deep, soot behind them, supports that carry them;
- trenches filled with parts that go from somewhere to somewhere: pipes with clamps, flanges, pumps, tanks;
- thrusters, lamps, grilles and lids sunk in, true to size, at places that make sense, none over an edge; words only on calm plates;
- wreckage, hull, parts and lamps as for all others, and the limits of time.

## Stations

Philipp, 2027-01-01, with the new displays and hulls beside it: "Now that the workshop is pretty sophisticated looking will the station follow? It is rather simplistic." What he sees: one mosaic of grey plates with orange squares on everything, at one scale, so that nothing has a size and nothing is made of anything. The rules above hold, and:

- What good stations do and ours do not stands in `docs/superpowers/plans/2026-12-30-corvettes-workshop-harbour-look.md`: a few very large shapes; each kind of part made of its own stuff; windows in decks of 3 m, in rows that follow a street; light from many small lamps, almost black between them.
- A station is built out of bays that repeat: a frame every 20 to 60 m, between two frames always the same few kinds of fields (a wall of homes, tanks, radiators, a dock, glass with green behind it). The eye reads the count, and with it the size.
- Plates on a hull of a kilometre are 6 to 20 m large, and far away only the frames and the light are seen. Detail of the size of a person only where one comes close: docks, pads, doors.
- For size there is always a fighter of 26 m, a freighter of 90 m and something with people in the picture.
