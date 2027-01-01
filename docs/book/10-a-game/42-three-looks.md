# Three looks

{{figure: figures/10-looks-seat.png}}

## Why

"Also we need an UI overhaul. It isn't bad but compared to Elite Dangerous we are in kindergarten." The displays of [Cockpit glass](23-cockpit-glass.md) could be read, and every screen had one purpose. They also looked like a web page: navy boxes with a cyan edge, in boxes with a cyan edge, and words in five colours that were all equally loud.

## The idea

**Look at why, not at what.** About a hundred pictures of Elite's screens were put beside ten of ours, and the question was not what to take but what makes the difference. The answer is a short list. One colour in five strengths instead of five colours. Light on black instead of paper: lines glow a little, grounds are nearly black, and behind them lies the scene, out of focus. Tables with quiet heads and numbers flush right. Three sizes of letters with large jumps between them. Pictures of things beside their names. And what is bad there was written down as well, so that it would not come along: small dim labels, sentences in capitals, one colour for a button and for a decoration.

**Draw it before building it, again.** Nine pictures, three screens in three styles, over real pictures of the game. The player was to pick one. "All three are good. Build all of them and make it easily switchable."

**So a look is a table.** Three user interfaces would be three times the work and, a month later, three different ones. A screen therefore says what something *means*: this is a value, this is danger, this is the chosen row. What that looks like stands in one table with a column for each look.

{{code: src/scenes/space/look.cpp#looks}}

## The details

**Where a table is not enough.** Ice fills the chosen row with light, Ember makes an arrow of it, Signal draws an edge and a line. That is no colour. So the kit has a function for each part of a screen, and only in there somebody asks which look it is. A row, a limit, a comparison, a ring around a ship: the screen asks for one and gets what belongs there.

{{code: src/scenes/space/pen_kit.cpp#row}}

**A limit in three ways.** How much of something there is can be a bar, a scale with ticks, or cells. In Ember it is often round. All are drawn from the same number, and all say the number as well, for a bar without one is a decoration.

{{code: src/scenes/space/pen_kit.cpp#limits}}

**Words in the open.** At a station there is a dark ground below everything. In flight there may be a white cloud, and a thin white letter on it is gone. Each word that hangs before the world is drawn nine times: eight times dark and a little aside, then once as it is. That needs no box, and nobody notices it.

{{code: src/scenes/space/pen_kit.cpp#open}}

**Measures of a typesetter.** The drafts said "30 pixels high" and the game drew something else, because a font's size is the height of its line, and each face has its own idea of that. The kit knows for every face how high its capitals are and where its line stands, and from then on a number in a draft is the same number in the game.

{{code: src/scenes/space/pen_kit.cpp#write}}

**Light and holograms** have chapters of their own: [displays that shine](../05-real-time/14-displays-that-shine.md) and [ships made of light](41-ships-made-of-light.md).

**Four people at the same time.** Once the kit stood, flight, station and workshop were built side by side, each in files of its own, and light and holograms beside them behind two small headers that gave back nothing at first. They met again after four hours. What had to be joined by hand was the kit, where three had added something at the same place, and the lists of samples.

## In our code

`look.*` is the table, `pen.h` and `pen_kit.cpp` the kit. `hud.cpp`, `hud_marks.cpp`, `hud_parts.cpp` and `hud_cockpit.cpp` are flight, `hud_station.cpp` and `hud_workshop.cpp` the two places where one stops. Key M goes to the next look at any moment. It is kept in `saves/settings.txt`, apart from the pilot, since a pilot can be given up and a taste stays.

## Checking it

**Without the game.** A screen is a function from facts to lines and letters, so it can be drawn without a card: the program `hud_preview` lays it over a saved picture of the game, on the processor, in a second. A hundred small corrections an evening are possible then. In the game each would have been a minute.

**Every word, in every look.** The kit can write down each line that it draws, how large, and where in the picture it has landed. The tests `hud_flight`, `hud_station` and `hud_workshop` draw more than two thousand screens: every page, three looks, four or five shapes of picture, with ordinary words, with the longest there are, and with nothing in a list. No words over other words, none outside, none too small, and a click on a row finds that row. When the parts were joined, they found in seconds what nobody would have seen in an evening: on a picture of 1920 x 1200 the name of somebody on the radio lay over the fuel.

The figure: `vkplay --scene space --size 2560x1440 --set upscaler=3 --set render_lines=540 --set save=0 --set seed=2 --set visit=4 --set ambush=0 --set weapons=1 --set harrier=1 --set first_person=1 --set style=0 --set style=1@237 --set style=2@238 --frames 240 --record 3 --screenshot seat.png`.

## What went wrong

**One name for two things.** The setting was called `look`, and so was the one that turns the pilot's head. The first one in the list won, and looking aside did nothing any more. No test failed: a head that looks ahead is a fine picture. It is called `style` now.

**Bars that ran into each other.** A list of weapons had its place, and grew downwards when a gun had a long name. Now it is asked how high it will be before it is drawn, and it hangs from its lower end.

**Forty thousand corners.** Nine times each word sounds like a lot. It is: a screen in flight has up to 36,000 corners, ten times as many as before. The card draws them in 0.02 ms. What was expensive was something else, a second picture to draw into, as the chapter on light tells.

## Further reading

- Jasper Sharp and others have written much about displays in films and games under the name *FUI*; what we learned most from was looking at one good game for an evening with a list beside it.
