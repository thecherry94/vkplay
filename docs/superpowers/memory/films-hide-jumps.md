---
name: films-hide-jumps
description: looking at single pictures of a film never shows jumps, flicker or abrupt transitions; measure them before showing motion to Philipp
metadata:
  type: feedback
---

On 2026-12-28 Philipp found the transitions of the fast lane "cut off and abrupt", after Claude had looked at 21 stills of the ride and called it beautiful. They guessed the cause themselves: "Probably due to your model being unable to interpret video by itself, right?"

**Why:** a jump lies between two pictures and is in neither of them.
**How to apply:** whatever moves gets two checks before it is shown: `python3 tools/films/jumps.py <folder of --record>` on every frame of the film, and where the motion is calculated a test that asks for *even* motion (differences of differences), as `no_jumps` in `src/game/tests/test_lane.cpp` does. A limit on speed alone let a jump of 140 m pass. See also [[visible-first]].
