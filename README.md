# fm1screen

**fm1.screen~**: the screen of an M-VAVE FM-1, decoded in Max from the audio it streams it on, as a Jitter matrix.

FM-1 custom firmwares with the *screen stream* (first: [Solinaesque](https://github.com/rev3rend/solinaesque)) present
the FM-1 as a 4-channel USB audio device: channels 1–2 are the sound, channels 3–4 carry a copy of its 240 × 240
screen at 6 frames a second (4 bits a pixel, a 16-colour palette, a checksum: [docs/FORMAT.md](docs/FORMAT.md)).
`fm1.screen~` takes those two channels and outputs the screen as a `jit_matrix` (4 planes, char, ARGB, 240 × 240).

> **Never send the FM-1's inputs 3–4 to a `dac~`, speakers or headphones.** They are data: close to white noise at
> full scale.

## Use

```
[adc~ 3 4]
 |       |
[fm1.screen~]
 |        |
[jit.pwindow]   frame <n>, blocks <good> <bad>
```

- Max's audio: the FM-1 as the input device, **44100 Hz** (the object warns at any other rate: resampling destroys the
  data), and nothing between `adc~` and `fm1.screen~` that changes the samples.
- On the FM-1 (Solinaesque): GLOBAL 3 (press GLO three times) → SCREEN OUT ON.
- `bang`: the matrix again; `clear`: black, the counts back to 0.
- A recording works too: play channels 3–4 as a pair through `sfplay~ 2` (the help patch has both).
- A save on the FM-1 (any flash write) interrupts its USB audio for a moment: the blocks around it fail their checksum
  and are dropped; the last good half stays on screen.

Open `help/fm1.screen~.maxhelp`: live input or a recording into a `jit.pwindow`.

## Install

Download `fm1screen-X.Y.Z.zip` from the [latest release](https://github.com/rev3rend/fm1screen/releases/latest), unzip
it and put the `fm1screen` folder in Max's `Packages` folder (`~/Documents/Max 9/Packages/`), then restart Max. The
release's external is for macOS (Apple silicon and Intel). On Windows, build it (below); that build is untested.

## Build

macOS (Apple silicon and Intel in one bundle, ad-hoc signed) or Windows (x64):

```sh
git clone --recursive https://github.com/rev3rend/fm1screen.git   # max-sdk-base is a submodule
cmake -B build -S .
cmake --build build --config Release                                # -> externals/fm1.screen~.mxo (.mxe64)
```

## Test

The decoder core is plain C (`source/projects/fm1.screen~/fm1screen_decode.c`) and is tested without Max:

```sh
tests/run_tests.sh [a-recording.wav]
```

`tests/make_stream.py` is an encoder written from [docs/FORMAT.md](docs/FORMAT.md) alone; the test decodes its streams
the way Max gets them (each sample as int16 / 32768, a float, then a double) and checks every frame against the
encoder's pictures, a damaged block (dropped) and a gap in the recording (got over). Given a recording from an FM-1
(2 channels: its 3 and 4; or all 4), it also counts the blocks that check out.

## Release

`./make_release.sh X.Y.Z` (with `package-info.json` at that version): builds, tests and writes
`build/release/fm1screen-X.Y.Z.zip` (docs, externals, help, LICENSE, package-info.json, README.md) and `SHA256SUMS`.

## Licence

GPL-3.0-only (as the FM-1 firmwares). [max-sdk-base](https://github.com/Cycling74/max-sdk-base) (a submodule) is
Cycling '74's, under its own licence.
