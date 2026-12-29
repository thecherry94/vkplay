# A voice nobody understands

{{figure: figures/10-radio.png}}

## Why

Raiders who say nothing are targets. If one of them asks for cover, or says that he knew the one you have just shot for nine years, he is somebody, and one notices when his sentence ends in the middle.

Real voices would need actors, for every line and every language. Films have an old way out: somebody at the other end of a telephone, of whom one hears only that he talks, how fast, and in what mood. The words are to be read.

## The idea

**Speech without language is a buzz, a mouth and a melody.** Vocal cords open slowly and shut at once, a hundred times a second or two hundred: that is a buzz with many overtones. The mouth is a room in front of it, and a room rings at certain tones. Where the tongue lies decides which: 730 and 1150 hertz are an *a*, 310 and 2200 an *i*. And the pitch goes down over a sentence, or up at the end of a question.

So we take the line that is to be read, letter by letter. A vowel becomes another vowel, an *s* becomes a hiss, a *t* a short silence and a puff. Everything keeps its length and its place. What comes out has the rhythm of exactly this sentence, and no sense.

{{code: src/base/voice.cpp#gibberish}}

## The details

**Who is talking is a number.** From it follow how deep the voice is, how large the head (all tones of the mouth go up or down together), how fast and how rough it speaks, how much it sings, and which vowel stands for which. The number is that of the ship, so whoever has spoken before sounds the same again, and has the same name and the same helmet on the little screen.

**The small loudspeaker** hides everything that is wrong. Nothing below 380 hertz and little above 3100, a bit too loud for it, hiss, a crackle here and there, a tone when the key is pressed. Whoever is shot while he talks ends in noise.

**When somebody says something.** The chatter listens to the same list of events as the picture and the sounds. Each kind of event has a weight, a pause that must have passed since the last sentence, and a chance. Of everything that has just happened the heaviest gets a word, and only something heavier may interrupt. A line comes again only when all others for that event have been said.

{{code: src/game/chatter.cpp#chatter}}

**Last words are for those one knows.** Whoever has said something before gets them. For a stranger one of his friends says something.

**The box** has all lines of the text laid out from the start, and shows more and more letters of them; so no word jumps to the next line while one reads it.

{{code: src/scenes/space/hud_screens.cpp#radio}}

## In our code

`src/base/voice.*` makes the sound, in 3 to 7 milliseconds for a sentence, at the moment when it is said; `sound_say` plays it. `src/game/chatter.*` has the words, 160 lines for 26 occasions, and knows when. `radio` in `space_scene.cpp` brings both together.

## Checking it

`game_chatter` lets pilots fight twelve whole visits, 42 minutes, and listens: somebody talks for 36 % of the time, one line in twelve is interrupted, one in 24 comes twice in a visit. All names in a visit are different ones, and each ship keeps its own.

`space_steering_and_marks` makes 200 sentences with 40 voices, among them an empty one and one of letters that are none: all can be played. That a voice is a voice was judged by its picture, in which syllables, melody and the bands of the mouth can be seen. Whether it is bearable no test can say.

## What went wrong

**A bee in a tin.** In the first picture of a sentence all lines ran flat, and everything was equally loud: the small loudspeaker was driven so hard that it swallowed the mouth, and the melody moved by two or three semitones, as in somebody who reads out a telephone book. A third of the drive, twice the melody and a little hill for each syllable made it speech.

**Jokes.** The first 172 lines were funny, or meant to be: soup, insurance, somebody's grandmother. The first player who read them asked for no more of that. A joke is read once, and these people come at every visit; besides, whoever jokes is in no danger, and then the one who shoots at him is not either. Now they are short, rough and tired, and nobody notices them, which is what a radio is for.

## Further reading

- D. Klatt: *Software for a cascade/parallel formant synthesizer* (1980): where all of this comes from, with every number one could want.
