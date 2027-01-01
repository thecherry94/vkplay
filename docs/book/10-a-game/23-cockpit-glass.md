# Cockpit glass

{{figure: figures/10-jobs.png}}

## Why

The first screen of a station listed everything that could be done there, and it worked. The player who had asked for jobs did not take a single one: "I was kinda put off by the UI." Jobs were one line each. What somebody said on the radio stood right on the stars, without anything behind it. A game can be complete and still not be played, because nobody likes to read it.

## The idea

**Draw it before building it.** Three styles were drawn as a web page, over real pictures of the game, each with the same three moments: a station, a talk, and flight. That took an hour. The player picked one, and since then there is a picture to compare with. An argument about taste became a comparison.

**A list and a sheet.** On the left stands what there is, short enough to compare: what, how far, how long, how much. On the right stands everything about the one that is chosen. A list with descriptions in it would be neither.

**One colour means one thing.** Blue is glass and everything that is only there. Amber is what is chosen, what a price is, and the one button that Enter presses. If two things on a page are amber, one of them is wrong.

## The details

**Glass that hides.** Real glass would show the stars behind the words. Ours lets five percent through, just enough to be felt, and that needs no blur. Two of its corners are cut off, always the same two.

{{code: src/scenes/space/pen.cpp#glass}}

**First where, then what.** Pages stood side by side as tabs, and each new thing to do became one more row somewhere. In the end parts of a ship and training fights lay in the same list. "Like why is there not a clean separation", the player asked, and there was no answer. Now a station asks one question, *Where to?*, with five large cards. Behind each card is one kind of thing, a list and a sheet. Esc goes back one step, from everywhere, and it is always written in the same corner.

{{code: src/scenes/space/hud_screens.cpp#cards}}

**Marks lie below glass.** Names of far stations are drawn all over the picture, in whatever order they come. A draw list has channels for that: marks go into the lower one, panels into the upper one, and nobody has to think about the order any more.

**Letters.** The typeface is Rajdhani, under a free licence. The build fetches it at a fixed version and checks it, as it does with everything foreign. ImGui makes letters at any size when they are first needed, so all sizes are shares of the picture's height. What it calls the size of a letter is the height of the whole line, 1.28 times what a web page calls it. Without that number the copy never looks like the draft.

{{code: src/scenes/space/pen.cpp#letters}}

**Descriptions that are true.** Behind every job is a real shortage, so its description can say how much is left and what will stand still without it. The words for "is almost out of", "is running short of" and "is using up its" depend on the number that follows them.

{{code: src/game/life/about.cpp#about}}

**Passing over is not choosing.** On the old screen a row was chosen as soon as the pointer touched it. With a button at the foot of the sheet that is a trap: on the way to it the pointer crosses other rows. Now it lights them up, and a click chooses.

**Words that find room.** In flight everything moves, and two names that stand apart now lie over each other in the next second. So there is a list of what is written already. The instruments of the ship take their place first, then the target, the goal and what he has to do, and last what only has a name. Each name knows some places beside its mark, takes the first one that is free, and is left out if none is. Its mark stays.

{{code: src/scenes/space/hud_marks.cpp#room-for-words}}

**What it costs.** Five pairs of runs with and without the new display, taking turns: 4.66 and 4.67 ms a frame at 2560x1440 in a fight. The pass that draws it takes 0.01 ms.

**Enter, pressed twice.** Whoever takes a job sees it among his own right away, and the same button would now give it up. So Enter never does that. One has to press A, or the button that is not lit.

**Where to?** A job names a station, and a station can be anywhere around the ship. When it is out of the picture, an arrow points to it.

## In our code

`src/scenes/space/pen.*` is the look: letters, panels, rows, keys, bars, icons. `hud_screens.cpp` holds what several screens share and what somebody says (cards, radio, talk), `hud_station.cpp` the pages of a station, `hud.cpp` what lies over the world in flight, `hud_marks.cpp` the marks in it. `cmake/Fonts.cmake` fetches the typeface.

{{code: src/scenes/space/hud_screens.cpp#talk}}

## Checking it

One function knows where rows, pages and buttons lie, and whoever asks what is under the pointer uses the same numbers as whoever draws.

{{code: src/scenes/space/hud_station.cpp#places}}

`hud_station` draws every page in every look at five shapes of screen, with the longest words and with nothing in a list, and keeps a list of all that is written. No words may lie over other words, none may leave the picture or be smaller than 22 of 1440 lines. Then it moves a pointer over the whole picture and clicks into the middle of each row, card, key and button that it has read: each click has to find what stands there, never two things at once, and in a long list the chosen row and the next one can always be seen. It is run a second time with one name moved on purpose, and has to notice. `game_trade` reads the description of every job of every station, and asks whether it names where to go. It also presses Enter twice.

The figure: `vkplay --scene space --size 1280x720 --set upscaler=3 --set render_lines=540 --set seed=2 --set ambush=0 --set visit=38 --set dock=2 --set page=1 --frames 1300 --screenshot jobs.png`.

{{figure: figures/10-hail.png}}

`hud_flight` reads what stands before a pilot. The pen writes down every line of words that it draws, how large, and where in the picture it has landed, also on a tilted pane. The test draws 32 states of a flight, each with ordinary, long and hardly any words, in all three looks and at four sizes of the picture, and asks: does a line lie over another one, does it leave the picture, does it come close to the sight, are its letters at least 22 of 1440 lines high, and are they all there? It takes a second and no graphics card. Before it asks, it commits each of these faults once itself.

## What went wrong

**Large where it did not matter.** Philipp, after some days with it: "The UI is too obtrusive in places where it doesn't matter so much and too small or not highlighted enough where it really matters. Like the
huge docking window". He was right. Whoever hailed a station lost a third of the picture to a window with a large face, the box with a station's name hung before that station, and three lines told him each
time what he had long known. At the same time a shield with 15 of 100 left was a thin blue line at the lower edge. So everything was asked two questions: when is it read, and what happens if it is not? Talk
became a line for each answer, and lies side by side once it has been read. Names stand beside things without a box. Hints are for new pilots, or for whoever presses K. Money goes when weapons come out.
What decides a fight got the room: the distance of an enemy and what is left of him, numbers at shield and hull, and when one of them is low, that number in red below the crosshair, where the eyes are.

**"Running short" at 57 percent.** The first descriptions said of every station that it was running short, because that is the reason for the job. The number stood in the same sentence and said otherwise.

**A button that was too small for its words.** "Buy a drink, 10" was wider than the button. Whoever measures the words can make the button wider, but then drawing and pointing disagree about where the next one lies. The price moved to the sheet, where all prices are.

**A key that closed the game.** Esc had always closed the window. With "Esc: back" on every screen, one press too many would have thrown the player out. So the scene is asked first whether it has a step to go back, a training fight included, and before the cards of a station it takes two presses, with a line that says so.

## Further reading

- The documentation of Dear ImGui's draw lists: `imgui.h`, "Drawing API". All of this is lines, polygons and letters, no window and no widget.
