// A note that is held, with its number as a control: what faustcheck listens to for the pitch and the clicks.
ac = library("../dsp/acid.lib");
key = hslider("key", 48, 24, 96, 1);
gate = button("gate");
process = ac.voice[
  shape = hslider("Waveform", 0.85, 0, 1, 0.01);
  tuning = hslider("Tuning", 440, 400, 480, 0.1);
  bend = hslider("Bend", 0, -12, 12, 0.01);
  cutoff = hslider("Cutoff", 1000, 314, 2394, 1);
  resonance = hslider("Resonance", 0.3, 0, 1, 0.001);
  envelope = hslider("Envelope", 0.2, 0, 1, 0.001);
  decay = hslider("Decay", 400, 200, 2000, 1);
  accent = hslider("Accent", 0.5, 0, 1, 0.001);
  volume = hslider("Volume", 0.5, 0, 1, 0.001);
  attack = hslider("Attack", 0, 0, 30, 0.1);
  ampSustain = hslider("Sustain", 0.7, 0, 1, 0.001);
  mode = nentry("Mode", 15, 0, 15, 1);
].sound(key, 0, gate > 0, gate > gate');
