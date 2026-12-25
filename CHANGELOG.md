# Changelog

## 0.5.0

First version: the Faust port of Acid Reign, the JSFX version of Open303.

- `dsp/acid.lib`: the synthesizer with its oscillator, its filter, its accents and its slides; the sequencer of sixteen steps.
- `dsp/acid.dsp`, the whole instrument, and `dsp/voice.dsp`, the synthesizer alone.
- `docs/acid.md`, its documentation, with diagrams of the instrument, of a few notes, of the filter, of the sequencer and of the
  functions.
- A web page, and an iPlug2 plugin: standalone, VST3, CLAP and Audio Unit, with sixteen patterns, that follow the transport of the host.
- Tests against the JSFX, run by ysfx.
