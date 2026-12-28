# Shields that lie on the ship, and hits where one sees them

Philipp, 2026-12-28: "I want to work on the shield visuals and hitbox next." "I want the shield not to be a simple sphere but actually adhere to the contour and shape of the ship it protects." "Also it is not supposed to be visible all around it when being hit but only glowing at the spot of damage impact."

**Today.** A shield is a ball: for a light ship 17 times as large as the ship looks from behind. Without a shield three balls along the hull count: wings and the outer half of the heavy ship's engines cannot be hit, and wings pass through rocks.

**Approaches.** (1) A ball stretched to fit: easy to hit, but still space around the ship; refused by Philipp. (2) Boxes and capsules put together by hand for each ship: exact enough, but work for every new ship, and never quite what one sees. (3) **Chosen:** the distance to the real hull, measured from the ship's own file by a program, in a small grid. Hits, shield and glow ask the same numbers; a new ship gets its own by running the program.

**Parts.**
- `tools/space/hulls.py` reads a ship's glTF file and writes `assets/game/hulls/<ship>.hull`: distances to the hull, negative inside, in cells of 0.4 m (0.8 for the heavy one), and at most 24 balls that fill it. Test: it is what is written.
- `src/game/sim/hull.*` reads it (from outside, so checked), says how far a place is from the hull and which way it looks, and how far a shot gets. No Vulkan.
- Shots, lasers and missiles meet the shield 1.2 m above the hull, or the hull itself; `width` in `tuning.txt` forgives as before. Rocks, the station and other ships meet the balls. A ship leans into its turns: the rules now know of that, since a wing must be where one sees it.
- The picture: where the shield is hit, a patch of about 3 m that lies on the shield's surface glows for less than half a second. Nothing else of the shield is ever seen. The weaker it is, the more holes the patch has. When it fails, the patch bursts into sparks.

**Must stay.** Hitting is fun (it was "hard to hit in a frustrating way" once): measured with `check_fight`, about half of the fights won. Without files of hulls the old balls count, so tests of plain arithmetic stay what they were.
