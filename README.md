# fm1screen

**fm1.screen~**: the screen of an M-VAVE FM-1, decoded in Max from the audio it streams it on, as a Jitter matrix.

![Help File](./docs/images/helpfile.png)

FM-1 custom firmwares with the *screen stream* (first: [Solinaesque](https://github.com/rev3rend/solinaesque)) present
the FM-1 as a 4-channel USB audio device: channels 1–2 are the sound, channels 3–4 carry a copy of its 240 × 240
screen ([docs/FORMAT.md](docs/FORMAT.md)) in one of two forms, which the object tells apart by itself:

- **4-bit** (version 1): a 16-colour palette, 6 frames a second (Solinaesque, Percolator).
- **1-bit** (version 2, new in 0.2.0): two colours, ~24 frames a second, each frame one instant (Wavegrains, Blue
  Vocoder, Attractors: screens that move a lot).
- **2-bit** (version 3, new in 0.3.0): four colours, 12 frames a second, each frame one instant (Looching 2026: the
  NeXT's four greys).

`fm1.screen~` takes those two channels and outputs the screen as a `jit_matrix` (4 planes, char, ARGB, 240 × 240).

> **Never send the FM-1's inputs 3–4 to a `dac~`, speakers or headphones.** They are data: close to white noise at
> full scale.

## Use

```
[adc~ 3 4]
 |       |
[fm1.screen~]
 |        |
[jit.pwindow]   frame <n>, blocks <good> <bad>, bits <1|2|4>
```

- Max's audio: the FM-1 as the input device, **44100 Hz** (the object warns at any other rate: resampling destroys the
  data), and nothing between `adc~` and `fm1.screen~` that changes the samples.
- On the FM-1, SCREEN OUT ON: Solinaesque and Percolator GLOBAL 3, Looching 2026 Preferences page 2, Wavegrains
  AUDIO, Blue Vocoder GLOBAL KNOB 4 (with USB: COMPUTER).
- The second outlet's `bits` says which form the last frame came in.
- `bang`: the matrix again; `clear`: black, the counts back to 0.
- A recording works too: play channels 3–4 as a pair through `sfplay~ 2` (the help patch has both).
- A save on the FM-1 (any flash write) interrupts its USB audio for a moment: the blocks around it fail their checksum
  and are dropped; the last good half stays on screen.

Open `help/fm1.screen~.maxhelp`: live input or a recording into a `jit.pwindow`.

## Install

Download `fm1screen-X.Y.Z.zip` from the [latest release](https://github.com/rev3rend/fm1screen/releases/latest), unzip
it and put the `fm1screen` folder in Max's `Packages` folder (`~/Documents/Max 9/Packages/` on macOS,
`Documents\Max 9\Packages\` on Windows), then restart Max. The package holds the external for both: macOS (Apple
silicon and Intel, `fm1.screen~.mxo`) and Windows (x64, `fm1.screen~.mxe64`, new in 0.3.1).

## Build

macOS (Apple silicon and Intel in one bundle, ad-hoc signed) or Windows (x64):

```sh
git clone --recursive https://github.com/rev3rend/fm1screen.git   # max-sdk-base is a submodule
cmake -B build -S .
cmake --build build --config Release                                # -> externals/fm1.screen~.mxo (.mxe64)
```

GitHub Actions builds the Windows external on every push (`.github/workflows/windows.yml`: MSVC, its exports and
imports checked, the decoder tests run on Windows) and keeps it as the run's artifact.

## Test

The decoder core is plain C (`source/projects/fm1.screen~/fm1screen_decode.c`) and is tested without Max:

```sh
tests/run_tests.sh [a-recording.wav]
```

`tests/make_stream.py` is an encoder written from [docs/FORMAT.md](docs/FORMAT.md) alone; the test decodes its streams
the way Max gets them (each sample as int16 / 32768, a float, then a double) and checks every frame against the
encoder's pictures, a damaged block (dropped) and a gap in the recording (got over), in 4-bit, in 1-bit, in 2-bit, and in a
stream that takes the three in turn. Given a recording from an FM-1
(2 channels: its 3 and 4; or all 4), it also counts the blocks that check out.

## Release

`./make_release.sh X.Y.Z` (with `package-info.json` at that version): builds, tests and writes
`build/release/fm1screen-X.Y.Z.zip` (docs, externals, help, LICENSE, package-info.json, README.md) and `SHA256SUMS`.
First put the Windows external from the same commit's `windows` run in `externals/`
(`gh run download <run> -n fm1.screen-windows-x64 -D externals`): the script refuses a package without it.

## Licence

GPL-3.0-only (as the FM-1 firmwares). [max-sdk-base](https://github.com/Cycling74/max-sdk-base) (a submodule) is
Cycling '74's, under its own licence.
