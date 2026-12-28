# Sounds at places

## Why

A picture can be judged in silence, a fight cannot. One hears that one is hit before one sees where. An engine that gets higher tells more about speed than any number.

In space there is no air and so no sound. Our ship has a computer that makes the sounds up for its pilot. That excuse is as old as space games, and it is a good one.

## The idea

**Sixty-four voices.** Every sound that is heard just now is a voice: a recording, a place in it, how loud, how fast. A hundred times a second the loudspeakers ask for the next piece, and all voices are added up.

**Distance and side.** A sound loses loudness with distance, a little more slowly than in air, or a fight at 500 metres would be silent. Whether it is on the left or on the right follows from where it lies in the view of the camera.

**Computed, not recorded.** All thirteen sounds come from a small program: noise through filters, tones that glide. They belong to us, and whoever wants a deeper explosion changes a number.

## The details

**Two threads.** The loudspeakers have a thread of their own that cannot wait: when it is late, one hears a crack. The game tells it what to play under a lock that is held for microseconds.

**Nothing may jump.** A loudness that changes from one sample to the next is a click. So loudness and side glide to where they should be, within 30 milliseconds, and a loop that is stopped fades out.

**Too loud together.** Sixty-four voices can add up to far more than a loudspeaker can do, and what is cut off there sounds like tearing paper. A limiter looks at each sample: if it would be too large, everything is held back at once, and let go again slowly.

{{code: src/base/sound.cpp#mix}}

**When all voices are taken** a new sound takes that of the faintest one, if it is louder itself. Loops keep theirs.

**A loop without a seam.** An engine runs for minutes from a recording of two seconds. Its end is blended into its beginning, so that nobody hears it come round.

## In our code

`src/base/sound.h` has the calls, `tools/make_sounds.cpp` computes the files in `assets/sounds`. The library miniaudio opens the device, on Windows and on Linux; mixing is ours, and so can be tested without one. Which event makes which sound stands in `FightShown::happened`.

## Checking it

`sound` mixes into memory. It counts the waves of a tone to see that a file of another rate keeps its pitch, compares left and right for something on the left, turns the listener round, starts 200 sounds at once, and plays each of ours once. Whether they *sound* right no test can say. A person has to listen.

## What went wrong

**Nobody was at home.** In our container the game found no loudspeakers, and said so in one line of its log, as it should. The desktop's sound server listens at a socket outside, and the container has to be given it, and the small library that talks to it.

## Further reading

- [miniaudio](https://miniaud.io): one C file that opens a sound device on every system.
- Hal Chamberlin, *Musical Applications of Microprocessors* (1985): the filter in `make_sounds.cpp`, three lines long, still a good one.
