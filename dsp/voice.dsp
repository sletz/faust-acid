declare name "Acid Voice";
declare author "Grame, after Open303 by Robin Schmidt and its JSFX port by chmaha";
declare license "GPL-3.0-or-later";
declare version "0.5.0";
declare options "[midi:on][nvoices:1]";

// The synthesizer alone, for the architectures of Faust that have a keyboard: one voice, struck by each note. A velocity of 100 or
// more is an accent.
ac = library("acid.lib");
ba = library("basics.lib");

freq = hslider("freq[unit:Hz]", 110, 20, 5000, 0.001);
gain = hslider("gain", 0.5, 0, 1, 0.001);
gate = button("gate");

process = ac.voice[
  shape = hslider("[0]Waveform", 0.85, 0, 1, 0.01);
  cutoff = hslider("[1]Cutoff[unit:Hz][scale:log][midi:ctrl 74]", 500, 314, 2394, 1);
  resonance = hslider("[2]Resonance[midi:ctrl 71]", 0.5, 0, 1, 0.001);
  envelope = hslider("[3]Env Mod[midi:ctrl 81]", 0.25, 0, 1, 0.001);
  decay = hslider("[4]Decay[unit:ms][scale:log]", 400, 200, 2000, 1);
  accent = hslider("[5]Accent", 0.5, 0, 1, 0.001);
].sound(ba.hz2midikey(freq), gain >= 0.785, gate > 0, gate > gate');
