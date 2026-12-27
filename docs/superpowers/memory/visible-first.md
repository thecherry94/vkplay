---
name: visible-first
description: A repair counts for Philipp only if a person sees it at normal view; show a film early, before weeks of polishing
metadata:
  type: feedback
---

Judge a repair by what a person sees in the normal picture, not by a percentage. Show Philipp a short before/after film early, before it is polished.

**Why:** on 2026-12-23 shadows of moving things were brought on time after many hours of work ("44 to 113 % of the change missing" became 19 to 31). Philipp looked at both films side by side, at half speed, and said: "I can't even call the difference with my human eyes and brain processing between before and after". Our eye model (`tools/films/eye.py`) had called it clearly visible (6.9, where 1 is just visible), so its numbers are stricter than a viewer.

**How to apply:** before building against a fault, make a film of how it would look if the fault were gone (reference, or perfect light) beside today's picture. If nobody can tell them apart, do not build it. Speed gains and what Philipp has noticed by themselves (light crawling over walls, beads in the asphalt) come first. See [[messages-to-philipp]], [[why-we-optimise]].

How sharp Philipp's eye is (blind tests, 2026-12-24): in a walk through the lane no difference between Ray Reconstruction from 4/9 down to 1/9 of the pixels; close up on a face they picked out the 1/9 clip as "a little more blurry" without being sure, on hammered copper not. Small details they like to have although I found them hard to see: the drips from the awning ("a nice detail touch"). So ask by a short blind film, close up as well as in motion, and do not drop a detail only because I did not see it.
