declare name "Acid";
declare author "Grame, after Open303 by Robin Schmidt and its JSFX port by chmaha";
declare license "GPL-3.0-or-later";
declare version "0.5.0";
declare options "[midi:on]";

// The whole instrument: the sequencer and the synthesizer. Compile it without `-nvoices`: it is monophonic, and its keyboard is
// the job of the program that runs it, that writes `key`, `gate` and `accented`.
ac = library("acid.lib");
ba = library("basics.lib");
ro = library("routes.lib");

sound(x) = hgroup("[0]Sound", x);
setup(x) = hgroup("[1]Setup", x);
clock(x) = hgroup("[2]Sequencer", x);
steps(x) = vgroup("[3]Steps", x);
keyboard(x) = hgroup("[4]Keyboard", x);

// The keyboard. A note that starts when the one before ends has to be struck: the gate then goes from 1 to 2, or back
key = keyboard(nentry("[0]key", 36, 0, 127, 1));
gate = keyboard(nentry("[1]gate", 0, 0, 2, 1));
accented = keyboard(checkbox("[2]accented"));
strike = (gate > 0) & (gate != gate');

// Off: the keyboard plays the synthesizer. Keys: it plays the pattern as long as a key is held, from this key. Run: the
// pattern plays by itself, or with the transport of a host, that gives its Position; a key that is held still transposes it
mode = clock(nentry("[0]Sequencer[style:menu{'Off':0;'Keys':1;'Run':2}]", 0, 0, 2, 1));
run = ba.selectn(3, int(mode), 0, gate > 0, clock(checkbox("[1]Run")));
root = ba.if((mode == 2) & (gate == 0), clock(nentry("[2]Root", 36, 0, 127, 1)), key);
position = ba.if(mode == 2, clock(nentry("[5]Position[hidden:1]", 0, 0, 1000000000, 0.0001)), 0);
line = ac.sequencer[
  tempo = clock(hslider("[3]Tempo[unit:bpm]", 120, 20, 300, 0.1));
  length = clock(hslider("[4]Length", 0.5, 0.05, 1, 0.01));
  on(s) = pick(s, cell) with { cell(i) = steps(hgroup("[0]On", nentry("[%2i]On %j", ba.take(j, (1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1)), 0, 1, 1))) with { j = i + 1; }; };
  note(s) = pick(s, cell) with { cell(i) = steps(hgroup("[1]Note", nentry("[%2i]Note %j", ba.take(j, (0, 0, 0, 3, 0, 0, 7, 10, 0, 0, 0, 5, 3, 0, 0, 7)), 0, 11, 1))) with { j = i + 1; }; };
  octave(s) = pick(s, cell) with { cell(i) = steps(hgroup("[2]Octave", nentry("[%2i]Octave %j", ba.take(j, (0, 0, 1, 0, 0, 0, -1, -1, 0, 1, 0, 0, 0, 0, 0, 0)), -2, 2, 1))) with { j = i + 1; }; };
  accent(s) = pick(s, cell) with { cell(i) = steps(hgroup("[3]Accent", nentry("[%2i]Accent %j", ba.take(j, (1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0)), 0, 1, 1))) with { j = i + 1; }; };
  slide(s) = pick(s, cell) with { cell(i) = steps(hgroup("[4]Slide", nentry("[%2i]Slide %j", ba.take(j, (0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1)), 0, 1, 1))) with { j = i + 1; }; };
];
// The control of a step among sixteen: Note 1, Note 2, ... Note 16
pick(s, cell) = par(i, 16, cell(i)) : ba.selectn(16, int(s));
restart = strike & (mode == 1);
step = line.step(root, run, restart, position) : clock(hbargraph("[6]Step[hidden:1]", 0, 15));

player = line.play(root, run, restart, position), (key, accented, gate > 0, strike) : ro.interleave(4, 2) : par(i, 4, choose) with {
  choose(a, b) = ba.if(mode > 0, a, b);
};

voice = ac.voice[
  shape = sound(hslider("[0]Waveform", 0.85, 0, 1, 0.01));
  tuning = sound(hslider("[1]Tuning[unit:Hz]", 440, 400, 480, 0.1));
  cutoff = sound(hslider("[2]Cutoff[unit:Hz][scale:log][midi:ctrl 74]", 500, 314, 2394, 1));
  resonance = sound(hslider("[3]Resonance[unit:%][midi:ctrl 71]", 50, 0, 100, 0.1)) / 100;
  envelope = sound(hslider("[4]Env Mod[unit:%][midi:ctrl 81]", 25, 0, 100, 0.1)) / 100;
  decay = sound(hslider("[5]Decay[unit:ms][scale:log]", 400, 200, 2000, 1));
  accent = sound(hslider("[6]Accent[unit:%]", 50, 0, 100, 0.1)) / 100;
  volume = sound(hslider("[7]Volume[unit:dB][midi:ctrl 7]", -6, -60, 0, 0.1)) : ba.db2linear;
  mode = setup(nentry("[0]Filter Mode[style:menu{'Flat':0;'Low Pass 6':1;'Low Pass 12':2;'Low Pass 18':3;'Low Pass 24':4;'High Pass 6':5;'High Pass 12':6;'High Pass 18':7;'High Pass 24':8;'Band Pass 12/12':9;'Band Pass 6/18':10;'Band Pass 18/6':11;'Band Pass 6/12':12;'Band Pass 12/6':13;'Band Pass 6/6':14;'Acid':15}]", 15, 0, 15, 1));
  slide = setup(hslider("[1]Slide[unit:ms]", 60, 0, 300, 1));
  attack = setup(hslider("[2]Attack[unit:ms]", 0, 0, 30, 0.1));
  accentDecay = setup(hslider("[3]Accent Decay[unit:ms][scale:log]", 200, 30, 3000, 1));
  ampDecay = setup(hslider("[4]Amp Decay[unit:ms][scale:log]", 1230, 16, 3000, 1));
  ampRelease = setup(hslider("[5]Amp Release[unit:ms][scale:log]", 1, 0.5, 100, 0.1));
  ampSustain = setup(hslider("[6]Amp Sustain[unit:dB]", -60, -60, 0, 0.1)) : \(dB).(ba.if(dB > -59.95, ba.db2linear(dB), 0));
  bend = keyboard(hslider("[3]Bend[unit:st][midi:pitchwheel]", 0, -12, 12, 0.001));
  running = run;
  show = sound(hbargraph("[8]Opening[unit:Hz][hidden:1]", 200, 20000));
];

process = player : voice.sound : attach(_, step) <: _, _;
