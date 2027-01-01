# What makes a display look expensive

Philipp, 2027-01-01: "Also we need an UI overhaul. It isn't bad but compared to Elite Dangerous we are in kindergarten."

Looked at that evening: about 100 small and 14 full-size pictures of Elite Dangerous on Steam's community pages (flight from the seat, market, board of jobs, goals, outfitting, stored modules, map of the galaxy, panels beside the seat), beside ten of ours. Nothing is kept here, and no screen is to be copied.

## What Elite does, and we do not

1. **One colour in five strengths.** Everything is orange: 10 % as the ground of a row, 35 % for labels, 70 % for text, all of it for values and lines, and the chosen row is solid orange **with black words**. White is only for titles. Blue, yellow, green, red each mean one thing.
   Ours: navy cards with cyan edges, white, amber, green and red words on every screen, all about equally loud.
2. **It is light, not paper.** Lines and letters glow a little, grounds are almost black and let the scene through, out of focus. Nothing has a frame: a hairline above and one below hold a table together. Ours are opaque boxes with an edge, in boxes with an edge.
3. **Tables.** Columns with quiet heads, numbers flush right, groups with a heading, 17 wares at once, and a small sign beside a number that says good or bad. Ours shows four rows, then 60 % of empty navy.
4. **Three sizes of letters, and large jumps between them.** Title 2.3 %, value 1.6 %, label 1.2 % of the height, and a slot has a numeral twice as high as its text. A wide face in capitals. Ours: a narrow face, nearly everything between 1.9 and 2.6 %.
5. **Pictures instead of words.** An emblem for each owner, a line drawing for each job, a hologram of each part, dots for its size. One sees what a row is before one reads it.
6. **The screen stands in the world.** In flight the displays hang over the console in perspective: the own ship as a hologram in rings that are its shield, the target likewise, a round radar between them, and at the glass only hairlines. At the station the seat is still there, out of focus.
7. **Everything has its place for good.** Who and where at the upper left, time at the upper right, tabs below, the numbers of the ship always at the foot, back at the lower left. One learns it once.
8. **A bar shows a budget**: what is used with weapons in, with weapons out, and the limit as a mark. That is the bar our fitting needs.

## What it does badly, and we must not take over

Philipp's rule stands above all of this: "make sure it is for humans and for readability and clarity". Elite's labels are dim brown on black and too small to read from a chair; sentences stand in capitals; some tasks take five steps; the same orange is a button and a decoration. So:

- body text never below 1.9 % of the height, labels never below 1.5 %, and no text with less than 4.5 times the brightness of its ground;
- capitals for titles and labels only, sentences as one writes them;
- one purpose per screen, about six choices, one button that stands out, Esc back in the same corner (all as decided on 2026-12-30);
- plain words, percentages against what he has.

## What we can build

The renderer already has most of it: a small blurred copy of the picture (bloom), drawing on tilted planes (`Onto`), our own models, from which holograms can be drawn as lines. New are: a wide typeface beside Rajdhani, glow for lines and letters, blur behind a screen, tables, emblems.
