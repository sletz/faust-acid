# Faust Acid

An acid bass synthesizer and its sixteen step sequencer, computed from a model of their circuits, as a Faust library, a plugin and a
web page. One oscillator goes through a filter of four poles that sings; accents add up, notes slide into each other, and the pattern
goes round. No recording is played.

This is the Faust port of [Acid Reign](https://github.com/chmaha/DSP-Ports-JSFX), the JSFX version by chmaha of
[Open303](https://github.com/RobinSchmidt/Open303) by Robin Schmidt. All the signal processing is Faust, and the sequencer too.

**[Try it in the browser](https://sletz.github.io/faust-acid/)** ·
**[Documentation of the library, with its diagrams](docs/acid.md)** ·
**[Plugins for macOS and Windows](https://github.com/sletz/faust-acid/releases)**

![The web page while the demo plays: the response of the filter, the knobs, the sixteen steps and the keyboard](docs/images/web.jpg)

*The web page: the curve is the response of the filter, that opens and closes with each note.*

![The plugin: the same controls, the same steps, and sixteen patterns](docs/images/plugin.jpg)

*The plugin (iPlug2).*

## What is in it

| | |
| --- | --- |
| [`dsp/acid.lib`](dsp/acid.lib) | the library, prefix `ac`: the synthesizer, its oscillator, its filter, the sequencer |
| `dsp/acidtables.lib` | the two waves, and the filter that brings the sound back to the sampling rate |
| [`dsp/acid.dsp`](dsp/acid.dsp) | the synthesizer and its sequencer in one program: what the page and the plugin run |
| [`dsp/voice.dsp`](dsp/voice.dsp) | the synthesizer alone, for the architectures of Faust that have a MIDI keyboard |
| [`plugin/`](plugin) | the iPlug2 plugin: standalone, VST3, CLAP, Audio Unit |
| [`web/`](web) | the page and its AudioWorklet |

**The oscillator** is a saw, a square that is made of it, or anything between the two.

**The filter** has four poles that load each other, and a high pass in its feedback: the bass goes round the loop less than the rest.
It runs four times for each sample. Fifteen other responses are in its menu.

**An accent** is louder, has a shorter envelope, and opens the filter more. The circuit has no time to empty between two accents: the
second one opens it more than the first.

**A slide** holds a note until the next one, that is not struck: the pitch glides, and the envelopes go on.

![The stages of the instrument, from the steps to the output](docs/images/acid-model.svg)

The [documentation of the library](docs/acid.md) also shows the envelopes of a few notes, the responses of the filter, the signals of
the sequencer, and the functions.

## Controls

| | |
| --- | --- |
| Waveform | from the saw to the square |
| Cutoff, Resonance | of the filter |
| Envelope, Decay | how far each note opens the filter, and for how long |
| Accent | how much an accent adds |
| Volume | |
| Sequencer | **Notes**: the keyboard plays the synthesizer. **Keys**, or **The pattern** in the page: a key plays the pattern, from its own note, as long as it is held. **Host**, or **Play** in the page and in the application: the pattern follows the transport and the tempo of the host, or plays by itself; a key that is held transposes it |
| Pattern | sixteen of them. The first four are the ones of the original. While one plays, the next one waits for its end |
| Length | how long a note is held in its step, for each pattern |
| Random, Clear, and the arrows | another line, an empty pattern, and the steps one place to the side |
| Filter, Tuning, Root, Slide, Attack, Accent Decay, Amp Decay, Amp Release, Amp Sustain | inside the instrument |

In the grid, a click writes the note of a step, and another one makes the step silent; a drag paints the same thing on the other steps.
Under the notes, each step has its octave, its accent and its slide.

A MIDI velocity of 100 or more is an accent, and notes that overlap slide. The controllers are those of the original:

| Controller | |
| --- | --- |
| 74, 71, 81, 7 | cutoff, resonance, envelope, volume |
| Pitch bend | 12 semitones up or down |
| Program change | the pattern |

The page keeps the patterns in the browser, and the plugin in the project of the host.

## The library

```faust
ac = library("acid.lib");
ba = library("basics.lib");

// eight steps that go round, and a filter that somebody opens
line = ac.sequencer[tempo = 128; note(s) = (0, 0, 12, 0, 3, 0, 10, 12) : ba.selectn(8, s % 8); accent(s) = s % 5 == 2; slide(s) = s % 8 > 5;];
acid = ac.voice[running = 1; resonance = 0.8; cutoff = hslider("cutoff[scale:log]", 500, 314, 2394, 1);];
process = line.play(33, checkbox("run"), 0, 0) : acid.sound;
```

`voice` and `sequencer` are environments: a knob or a step is changed by replacing its field. The filter also works on any sound:

```faust
process = _ : ac.filter(15, hslider("cutoff", 800, 200, 20000, 1), 0.8) : _;
```

The library compiles with [faust-rs](https://github.com/grame-cncm/faust-rs) and with the C++ compiler of Faust, in single or in
double precision. Every function is documented in [docs/acid.md](docs/acid.md); `make check-lib` compiles and runs what the
documentation shows, with both.

## The plugin

To build it, with `faust-rs`, the headers of `faust`, CMake and a C++20 compiler:

```sh
make iplug2     # iPlug2 and the VST3 and CLAP SDKs, at pinned versions, in build/iPlug2
make plugin     # build/plugin/out/FaustAcid.{app,vst3,clap,component}; installs nothing
```

[The workflow](.github/workflows/plugins.yml) builds the same on GitHub, for macOS (Apple silicon and Intel) and Windows, and
runs Steinberg's validator and `auval` on the macOS plugins. The archives are kept with each run; a tag `vX.Y.Z` publishes them as
a [release](https://github.com/sletz/faust-acid/releases).

The binaries are **not notarized** by Apple: on macOS, run this on the unpacked folder first.

```sh
xattr -dr com.apple.quarantine "Faust Acid"
```

Then copy the plugins you use into the folders of `~/Library/Audio/Plug-Ins` (`Components`, `VST3`, `CLAP`), or open the
application.

## The web page

`make web-serve` serves it on <http://127.0.0.1:8100/web/>; the compiled program is in the repository. It plays from the mouse, the
computer keyboard, a touch screen or a MIDI keyboard.

## Checked

### Against the original

`make parity` runs the JSFX in [ysfx](https://github.com/JoepVanlier/ysfx), gives both the same notes, and subtracts the results.

When a key starts its patterns, the sequencer of the JSFX is one sample late at each step, and it can play a note that is not in the
pattern. There, the port is compared with a copy of the JSFX without this, that `scripts/tap_jsfx.py` makes. Its synthesizer is not
changed.

| | Compared | Difference |
| --- | --- | ---: |
| Notes, slides, accents, all the knobs, the sixteen filters | with the JSFX as it is, 28 cases, at 44.1, 48 and 96 kHz | under -161 dB |
| The patterns, that follow a host | with the JSFX as it is, 4 tempos | under -161 dB |
| The patterns, that a key starts or transposes | with the copy, 6 cases, one of them for the times of its notes only | under -161 dB |
| The web page (WebAssembly) and the plugin (C++) | with the copy, 12 seconds of music, controllers included | -90 dB, worst sample |

This worst sample comes just after a move of the knobs, that glide here and that jump in the JSFX. Elsewhere, the difference of the page
and of the plugin is under -125 dB (rms).

`make check-robust` runs [faustcheck](https://github.com/grame-cncm/faustcheck) on the programs: controls at their bounds and jumping
between them, second `init`, two minutes at 192 kHz, other sample rates, single against double precision, pitch, clicks. Two
deviations are accepted, with their reasons: in `extremes-baseline.json`, the filter rings very loud on the highest notes with
everything at its maximum, exactly as the original does; in `long-baseline.json`, the phase of the oscillator drifts in single precision.

### Cost

On one core of an Apple M5 at 48 kHz: 1 % for the plugin, under 2 % for the WebAssembly in Node.

## Known differences with the original

- **It opens with the filter of the instrument**, as Open303 does. The JSFX opens with its low pass of 18 dB per octave. Both are in the
  menu.
- **The tempo is exact.** When a key starts a pattern, the original adds one sample to each step.
- **A pattern starts clean.** The original can play a short note before a step that is silent, and starts from what the last note left in
  its filters.
- **The knobs glide**, in 5 ms, and Decay acts on the note that sounds. In the original they jump at the next block.
- **In Keys**, when one of two held keys goes up, the pattern goes on from the other one.
- **Random** takes its notes from a minor scale, and the first one more often. The original takes any note.
- The interface is new, and one can draw several steps with one gesture.

One thing is kept as it is. In the fifteen other responses of the filter, the JSFX runs three versions of the ladder one after the other.
In the sources of Open303, the first two are in comments. So their poles are at three times the cutoff that is shown, and they
saturate: this is the sound of the JSFX.

## Not affiliated

This project has no link with the makers of the instruments that it models, nor with the owners of their names.

## License

GPL-3.0-or-later, as the JSFX version: see [LICENSE](LICENSE), and [NOTICE](NOTICE) for who wrote what. The model of the instrument
is the work of Robin Schmidt (MIT license); the JSFX version, that the port follows, is the work of chmaha.
