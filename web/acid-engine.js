// The instrument around its Faust program, for the AudioWorklet and for Node: plugin/AcidHost.h in JavaScript. It keeps the sixteen
// patterns, writes the one that plays in the controls of dsp/acid.dsp, and makes of the notes its key, its gate and its accent.
import { FaustWasmDsp } from "./faust-wasm-dsp.js";
import { FIELDS, FIRST, PATTERNS, STEPS, read, silent } from "./patterns.js";

const KEPT = ["key", "gate", "accented", "Position"]; // the controls that only the engine moves

export class AcidEngine {
  /** @param {{module, json}} compiled wasm/acid */
  constructor(compiled, sampleRate, block = 128) {
    this.dsp = new FaustWasmDsp(compiled, sampleRate, block);
    this.controls = new Map(); // the label of a control: its place
    this.values = {};          // what the interface shows, and Pattern, from 1 to 16
    this.cells = Array.from({ length: STEPS }, () => []);
    for (const [address, index] of this.dsp.controls) {
      const name = address.split("/").at(-1).replaceAll("_", " "), [field, step] = name.split(" ");
      this.controls.set(name, index);
      if (address.startsWith("Steps/")) this.cells[step - 1][FIELDS.indexOf(field)] = index;
      else if (!KEPT.includes(name)) this.values[name] = this.dsp.exports.getParamValue(0, index);
    }
    this.values.Pattern = 1;
    this.patterns = Array.from({ length: PATTERNS }, (_, p) => ({ steps: FIRST[p] ? read(FIRST[p]) : silent(), length: this.values.Length }));
    this.playing = 0;          // the pattern that is in the program: the chosen one waits for the end of it
    this.held = [];            // the notes that are down, the last one first
    this.gate = 2;             // 1 or 2: the other one strikes the next note, even in the same block as the end of the last
    this.changed = new Set();  // the controls that MIDI or the demo moved, for the interface
    this.peak = 0;
    this.load();
  }
  read(name) { return this.dsp.exports.getParamValue(0, this.controls.get(name)); }
  write(name, value) { this.dsp.exports.setParamValue(0, this.controls.get(name), value); }

  /** A control, by its label, or Pattern. */
  set(name, value) {
    if (!(name in this.values)) throw new Error(`no control ${name}`);
    this.values[name] = value;
    if (name === "Pattern") {
      this.values.Length = this.patterns[value - 1].length;
      if (!this.runs()) this.load();
    } else if (name === "Length") {
      this.patterns[this.values.Pattern - 1].length = value;
      if (this.playing === this.values.Pattern - 1) this.write(name, value);
    } else {
      this.write(name, value);
    }
  }
  /** The same, from a controller or from the demo: the interface has to follow. */
  change(name, value) { this.set(name, value); this.changed.add(name); if (name === "Pattern") this.changed.add("Length"); }

  runs() { return this.values.Sequencer === 2 ? this.values.Run > 0 : this.values.Sequencer === 1 && this.held.length > 0; }
  step() { return this.runs() ? this.read("Step") : -1; }
  /** Writes the chosen pattern in the program. */
  load() {
    this.playing = this.values.Pattern - 1;
    this.patterns[this.playing].steps.forEach((step, s) => this.put(s, step));
    this.write("Length", this.patterns[this.playing].length);
  }
  put(s, step) { step.forEach((value, field) => this.dsp.exports.setParamValue(0, this.cells[s][field], value)); }
  /** A step of a pattern, from 0: on, note, octave, accent, slide. */
  edit(p, s, step) {
    this.patterns[p].steps[s] = step;
    if (p === this.playing) this.put(s, step);
  }

  noteOn(note, velocity = 80) {
    if (velocity <= 0) { this.noteOff(note); return; }
    const starts = this.held.length === 0 || this.values.Sequencer === 1;
    if (starts && this.values.Sequencer === 1) this.load();
    this.held = [note, ...this.held.filter((n) => n !== note)];
    this.write("key", note);
    this.write("accented", velocity >= 100 ? 1 : 0);
    if (starts) this.write("gate", this.gate = 3 - this.gate);
  }
  noteOff(note) {
    if (!this.held.includes(note)) return;
    this.held = this.held.filter((n) => n !== note);
    if (this.held.length) this.write("key", this.held[0]); else this.write("gate", 0);
  }
  allOff() { this.held = []; this.write("gate", 0); }

  /** A MIDI message, of any channel. */
  midi(status, a, b) {
    const x = b / 127;
    switch (status & 0xf0) {
      case 0x90: this.noteOn(a, b); break;
      case 0x80: this.noteOff(a); break;
      case 0xe0: this.change("Bend", Math.max(-1, (128 * b + a - 8192) / 8191) * 12); break;
      case 0xc0: if (a < PATTERNS) this.change("Pattern", a + 1); break;
      case 0xb0:
        if (a === 74) this.change("Cutoff", 314 * (2394 / 314) ** x);
        else if (a === 71) this.change("Resonance", 100 * x);
        else if (a === 81) this.change("Env Mod", 100 * x);
        else if (a === 7) this.change("Volume", 60 * x - 60);
        else if (a === 120 || a === 123) this.allOff();
        break;
      default:
    }
  }

  /** Writes n frames, at most `block`, to `left` and `right`. */
  render(left, right, n) {
    if (this.playing !== this.values.Pattern - 1 && (!this.runs() || this.read("Step") === STEPS - 1)) this.load();
    this.dsp.compute(n);
    const sound = this.dsp.output(0);
    for (let i = 0; i < n; i += 1) {
      left[i] = right[i] = sound[i];
      this.peak = Math.max(this.peak, Math.abs(sound[i]));
    }
  }
}
