# Agent instructions for faust-acid

The Faust port of Acid Reign, a JSFX of [DSP-Ports-JSFX](https://github.com/chmaha/DSP-Ports-JSFX) at the commit of
`reference/UPSTREAM_COMMIT`, itself a port of [Open303](https://github.com/RobinSchmidt/Open303). `README.md` describes the port, its
validation and its known differences.

- `dsp/acid.lib` is the DSP, a documented library; `dsp/acidtables.lib` its tables, generated (`make tables`).
- `dsp/acid.dsp` is the whole instrument, sequencer included: the page and the plugin run it. `dsp/voice.dsp` is the synthesizer alone.
  The controls and their labels are only there.
- `plugin/AcidHost.h` and `web/acid-engine.js` are the same host in two languages (patterns, keys, controllers), as
  `plugin/Patterns.h` and `web/patterns.js` (the text of a pattern): change them together, then run `make parity`. They find the
  controls by their **labels**.
- `plugin/AcidView.h` and `web/app.js` are the same interface. Both draw the response of the filter from its formula.
- `make help` lists the commands. `web/wasm/` is generated and committed (`make web`): GitHub Pages serves it from `main`.
  `docs/acid.md` and `tests/acid_tests.dsp` come from the library (`make lib-doc`), the diagrams from `scripts/gen_diagrams.py`
  (`make diagrams`): a field that changes its name changes there too. `generated/`, `build/` and `plugin/resources/` are never
  committed.

## Rules

1. **The JSFX is the reference**; the sources of Open303 explain it. A change of `dsp/` runs `make check`, `make check-robust`,
   `make web`, `make web-test` and `make -j3 parity`. Bounds are not loosened to pass; a deliberate departure goes into the *Known
   differences* of the README.
2. **The copy.** `scripts/tap_jsfx.py` corrects the clock of the JSFX and its first note; it does not touch the synthesizer. The names of
   the cases of `tests/parity.py` that start with `copy` use it. The script fails when a line that it changes is not found.
3. **The sequencer is in the Faust program**, and not in its hosts: they write the steps, the transport and the keys. A pattern that is
   chosen waits for the last step of the one that plays.
4. **A gate is 0, 1 or 2.** A note is struck when it changes: a host goes from 1 to 2, or back, to strike a note in the block where
   the last one ends.
5. **Both compilers.** The library and the programs compile with faust-rs and with the C++ `faust`, and hold in single precision.
   faust-rs has the reserved word `waveform`: no field can have this name.
6. **The filter runs four times in a sample** (`_four`). Its coefficients are the polynomials of Open303: they are the sound of the
   instrument, and are not to be replaced by exact ones.
7. **A knob glides** (`_glide`), from its place and not from 0. In the tests of parity, the knobs move while nothing sounds.
8. **The Faust libraries first.** A block that exists in them is called, not written again.
9. The version is that of `scripts/version.py`; `CHANGELOG.md` has a section for it. A tag `vX.Y.Z` makes GitHub build and
   publish the release (`.github/workflows/plugins.yml`).
10. The names of the instruments that are modelled are not used for this project, its programs or its patterns.
