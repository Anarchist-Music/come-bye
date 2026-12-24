# COME BYE

![Two dogs bringing a flock together over painted tartan](docs/gather.png)

**A sheepdog trial you play as an instrument. 64 sheep, 64 voices: scattered they are a haze, together they are one chord.**

A native Vibe for [VIBE FM](https://thefirmwarehub.com/lab/), by Anarchist. No samples and no pictures inside: every voice,
string, drum, sheep and brush stroke is made by the code.

**[Watch it in a minute](docs/come-bye-60s.mp4)**

*Come bye* is what a shepherd calls to send a dog clockwise around the flock.

## Play it

1. Get `come-bye.wasm` from the [latest release](../../releases/latest).
2. Drop it onto the device in the [VIBE FM Playground](https://play.thefirmwarehub.com/). For the VIBE FM plugin, drop
   `come-bye.zip` onto its window instead.
3. Press **PLAY** and the dogs drive. Or put a finger (or the mouse) on the field: the nearest dog comes to it, and the sheep
   run from the dog.

There are six paddocks, and each one is a chord. Bring the flock into one and that chord blooms, in paint and in sound. Tap a
chord's name and the dogs take them there.

**Shed them.** There are three flocks: the rams walk the bass, the ewes hold the chord, the lambs run the arpeggio. SHED picks
which ones the dogs work, so each can stand in a paddock, and on a chord, of its own.

![The lambs shed into a paddock of their own](docs/shed.png)

**Strum the fences.** Every sheep over a fence plucks a string, on the beat.

**Write your own chords.** Press CHORDS, tap notes, then tap a paddock: that is its chord from now on. Or hold the notes on the
keys and press K1 to K6.

![Writing a chord on the glass](docs/chords.png)

**Whistle at them.** Turn the microphone on (IN 1) and press WHISTLE. Up is *come bye* (clockwise), down is *away* (the other
way), a long level one is *walk up*, a pip is *lie down*.

## Controls

| | |
|---|---|
| Finger or mouse | send a dog |
| K1 to K6, or tap a chord | take them there |
| F1 / F2, held | COME BYE / AWAY: go round them |
| F3, held | walk up to them |
| F4 or the pedal | lie down, and the chord holds |
| F5 | fetch a stray |
| F6 | SHED: which flock the dogs work |
| ENTER, or push DATA | bark: scatter! |
| Pads | rattle the tucker, and they come |
| OCT − / + | which dog, NIP or TUCK |
| Knobs 1 to 4 | nerves, fleece, the fox, the valley (echo) |
| SHIFT + knobs 1 to 4 | rams, ewes, lambs, fences: how loud |
| A | swing the dog around them |
| B | how wide the dog casts |
| SHIFT + A / B | drums / tempo |
| SHIFT + F5 | the beat: none, soft, steady, stomp |
| DATA | another country (6) |
| SHIFT + DATA | the key |
| PLAY / STOP | the dogs drive / THAT'LL DO |
| HOME | all of this, on the screen |

![Thunderhead, with the storm in](docs/storm.png)

## MIDI out

What the flock plays goes out as well: the chord on channel 1, the bass on 2, the arpeggio on 3, the fences on 4 and the drums
on 10.

## What it uses that an FM-1 has not got

The big stage (832 × 480) with several fingers at once, IN 1 for the whistle, the 16 pads with their own lights, four knobs, and
the processor for 64 separate voices and a watercolour that is really wet: water and pigment move on a net under the paper.

## How it works

Every sheep is a voice. Alone, it sings somewhere near its own note; in company it slides onto the chord of the paddock it stands
in. The flock moves by the usual rules (stay close, don't bump, run from the dog), about 150 times a second in the audio flow, so
it sounds the same whether anybody is looking or not.

| | |
|---|---|
| `come-bye/bye.c` | controls, whistles, the screen |
| `come-bye/bye_mob.h` | the sheep, the dogs, the fox |
| `come-bye/bye_dsp.h` | voices, strings, the shearing-shed drums, chords |
| `come-bye/bye_art.h` | tartan, watercolour, the animals |

## Build it

You need the [VIBE FM SDK](https://github.com/Vibe-FM-SDK/vibe-fm-sdk) and Zig 0.13.0.

```sh
git clone https://github.com/Vibe-FM-SDK/vibe-fm-sdk.git
cp -r come-bye vibe-fm-sdk/
cd vibe-fm-sdk
sh tools/build.sh come-bye       # build/come-bye.wasm and build/come-bye.zip
```

## Licence

COME BYE is free software: GPL-3.0-or-later, see [LICENSE](LICENSE). © 2026 Anarchist.

Built with the VIBE FM SDK, © 2026 Sven Trogus, Apache-2.0. The built `.wasm` contains the SDK and its fonts, under their
own licences (`LICENSE`, `LICENSE-FONTS` and `NOTICE` in the SDK's `sdk/` folder). VIBE FM is a trademark of its owner; this is an independent firmware.

No sheep were lost in the making of this. That'll do.
