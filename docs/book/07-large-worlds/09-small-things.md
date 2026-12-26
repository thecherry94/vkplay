# Small things

## Why

The [town](03-a-town-of-parts.md) has 219 houses, shops one can look into, signs one can read. Then we looked at it by day, and nothing in it was small. A street in which people live and sell is full of paper, and ours had none. It was a street before the
first tenant.

{{figure: figures/07-dressed.png}}

    vkplay --model assets/models/town/town.gltf --camera 36.35,1.62,-49.35,90,-2 --size 1920x1080 --frames 90
        --set renderer=2 --set upscaler=3 --set quality=3 --set local_tone=0.5 --set bloom=0.05 --set auto_exposure=1
        --set exposure=1 --set steam=1 --set particles=1 --set wind=1 --set people=1 --set time_of_day=14
        --set day_speed=0 --set clouds=0.4 --set time=20 --set time=-1@1

## The idea

1. **Look at photographs before building.** What makes a thing look real is seldom what one expects.
2. **Small things follow rules, too.** Somebody has put each of them there, for a reason: hours beside the door, prices along the window, a cat's picture where people wait. What nobody has put there, water has.
3. **What returns is seen.** The smaller a thing is, the more often it is there, and the sooner one notices that it is always the same.

## The details

**A crate is not a box with slits.** Ours were called toys. The plan was to wear them out: scratches, white marks at the corners, colours that the sun has bleached. Then we looked at 13 photographs of crates, bins and machines that are really used. Their colours are as strong as ours. From two metres
one sees no scratch and hardly any dirt. What one sees is a hole for the hand, a thick rim with ribs below it, posts at the corners, and a name. And a stack is of one colour, some crates a little older, with perhaps one stray among them. Ours were red, yellow and blue, like building blocks. So the new
ones are not more worn. They are *crates*.

The same held for the rest. A bin is known by the flange that the lorry takes hold of. A crane game has a door for coins, a chute for prizes and its name on it. The cans in the machines had been plain cylinders and looked like spools of thread, until they got labels.

**One sheet for everything that is printed.** 36 notices of eight kinds, 16 stickers, 32 slips with prices, and a strip of plain papers for what has been torn off. 2048 by 1024 pixels, 0.86 MB. Nobody can read a word of it, since all letters in this town are invented. But one knows at
once which is the list of opening hours and which the lost cat.

**Nobody hangs a paper straight.** In the first version each notice hung at the height of the eyes, with even gaps, turned by up to three degrees. It looked like a noticeboard in an office. Now they are up to nine degrees askew, some have a corner that has come loose, and the tape is not always there.
More important is how many: about a third of the walls has nothing at all, most have a few, and here and there is the one place where everybody hangs their papers, up to eight notices with prices and stickers between them, new ones over bleached ones over the corners of what was torn off. That the old ones are pale costs nothing: they are a material that is
[old](../05b-air-fire-water-glass/06-used-things.md).

**No print twice.** What holds for signs holds for paper: a print that one has just seen must not hang there again. Within 15 metres none does. For that each wall needs papers of its own, and they are stored, 1 MB for all of them.

{{code: tools/town/small.cpp#no-print-twice}}

**Dice of its own for each front.** Everything here is thrown with dice, but not with those of the town. If a notice took a number from them, every house after it would get other windows. Each front starts its own dice from its number. So one can change one shop, and one shop changes.

**In nobody's way.** Flags, boards and bicycles stand on the pavement, and people do, too. Their ways are in a [text file](../06-moving-worlds/06-a-street-full-of-people.md), which the program that makes the town reads as well: nothing stands within 35 cm of a way, and a flag's cloth keeps half a metre away from faces.
Bicycles stand only where somebody would have left them: before a shutter that is down, by the stairs to the flats, by the laundry.

**The gutter.** Water has put things there, and it leaves them where it goes away itself: along the kerb, and most by the drains. Six small heaps, put down 230 times.

**Flags in the gust.** Each cloth hangs from the arm of its pole and [swings below it](../06-moving-worlds/10-wind-over-land.md) like washing. The first ones stood parallel to the houses. But in a street the wind comes along the street, so it would have pulled them sideways, through their own poles. Now they stand
nearly square to the wall, at 68 to 88 degrees: the gust meets the cloth, and whoever walks along the street can read it.

**One wind.** There were two. Steam, rain and sparks go with a [gust](../05b-air-fire-water-glass/07-fire-and-sparks.md) that comes again every 24 seconds and walks down the street; grass and trees with [fronts](../06-moving-worlds/10-wind-over-land.md) that run over open land. A flag beside a steaming
drain has to follow the steam. So where a scene has a street's gust, and nothing in it that the land's wind bends, everything that sways asks for that one.

## In our code

{{file: tools/town/small.cpp}} has all of it, {{file: tools/night_alley/crates.cpp}} crates and cans. Which wind blows:

{{code: src/base/sway.cpp#which-wind}}

## Checking it

`check_town` reads the finished town, not what the maker meant to do. Which print hangs where it tells from the part of the sheet that each triangle shows.

{{code: tools/check_town.cpp#bare}}

In the committed town that is 704 notices, and 181 flags, bicycles and boards. The same print is never closer than 15.4 m. 2 of 264 fronts are bare.

Five damages must be noticed: a cleaned street, a bicycle on a kerb that is to stay free, one where somebody looks at fruit, a flag beside them, and the papers of one front hung up at the next one as well.

**What it costs**, RTX 3080, 1920x1080 at `quality=3`, 72 people in the streets, the same program with both scenes in turns, the median of two rounds:

| | before | dressed | difference |
|---|---|---|---|
| the walk down the long street, by day | 6.399 ms | 6.428 ms | +0.029 |
| the same walk by night, in the rain | 7.119 ms | 7.192 ms | +0.073 |
| over the square, by day | 6.456 ms | 6.471 ms | +0.015 |
| over the square, by night | 6.852 ms | 6.874 ms | +0.022 |

One per cent of a frame at most, and 14 MiB on the card. 0.01 ms of it is the pass that lets flags swing. Rounds differ by up to 0.1 ms, so the smaller numbers are noise. Small things are cheap for a renderer that sends rays: it pays for pixels, not for things.

## What went wrong

**A concert on every wall.** Each wall chose its notices with dice, among three kinds. In the first picture of the whole street the same small brown poster hung on nearly every house. Dice do not know what the last wall had. (The [town](03-a-town-of-parts.md) had taught us that with signs. We made the mistake
again two days later, with paper.)

**Leaves like receipts.** A leaf in the gutter is four centimetres wide. Surely nobody would see that it was a square? One saw it in the first picture, from three metres: yellow notes, blown into the gutter. They have the shape of ginkgo leaves now, seven corners and a stalk.

**A flag in somebody's shopping.** One flag stood exactly where a woman looks at fruit. Its foot was around her feet. No check had asked, since nothing had ever stood on that pavement before.

**Shadows for sale.** By night the cans in the machines were black. They stood before a bright panel, and that was all the light there was. A lamp behind the edge of each shelf did not help at first: it hung right above the cans, and light that only grazes a surface hardly lights it. Now the cans stand 3 cm further back, the
lamp shines at them at an angle, and the panel is half as bright.

**Old faults, found by dice.** The check for surfaces in the same place tries random points. With new things in the town its dice fell differently, and it found three places that had been there from the start: a brace below the railway, a shelf in the bar, the side of a corner house. Two to four millimetres parted them.

## Try it yourself

**1. How many prints?** No print hangs twice within 15 metres. The long street is 9 m from wall to wall. Take a piece of it that is 12 m long: how many notices can hang there at most, on both sides together, if there are 36 prints? What would you change if you wanted twice as many?

**2. Take the rule away.** In `tools/town/small.cpp` set `kPrintsApart` to 0, build `make_town`, let it write a copy of the town, and run `check_town` on it. How many pairs does it find, and how close is the closest?

### Answers

**1.** 36. Twelve metres along and nine across make a diagonal of 15 m, so in such a piece no two notices are far enough apart to be the same print. The fullest piece has 24, the average 16. For twice as many one needs twice as many prints. Hanging the same ones closer is what we came from.

**2.** `check_town` counts more than 700 pairs, and the closest are 2.5 m apart. That they are not closer still is the work of the second number, `kKindsApart`. And there are 830 notices instead of 700: the rule also decides that some papers find no print that may hang there.

## Further reading

- Joel Burgess and Nathan Purkeypile, [Skyrim's Modular Approach to Level Design](https://www.gamedeveloper.com/design/skyrim-s-modular-approach-to-level-design), 2013: what players notice first when parts return
