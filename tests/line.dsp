// A bass line that plays by itself: what faustcheck renders for a long time, at other rates and in single precision.
ac = library("../dsp/acid.lib");
ba = library("basics.lib");
line = ac.sequencer[
  tempo = hslider("Tempo", 125, 60, 200, 0.1);
  length = hslider("Length", 0.5, 0.05, 1, 0.01);
  note(s) = (0, 0, 12, 3, 0, 0, 7, 10) : ba.selectn(8, s % 8);
  accent(s) = s % 5 == 2;
  slide(s) = s % 4 == 2;
];
process = line.play(33, 1, 0, 0) : ac.voice[
  running = 1;
  mode = nentry("Mode", 15, 0, 15, 1);
  cutoff = hslider("Cutoff", 600, 314, 2394, 1);
  resonance = hslider("Resonance", 0.8, 0, 1, 0.001);
  envelope = hslider("Envelope", 0.5, 0, 1, 0.001);
].sound;
