// The engine of the page without a browser: its demo, its patterns, its keyboard. They must sound and end in silence.
import fs from "node:fs";
import { AcidEngine } from "../web/acid-engine.js";
import { demo } from "../web/demo.js";
import { FIRST, invent, read, silent, write } from "../web/patterns.js";

const root = new URL("../web/wasm/", import.meta.url), RATE = 44100, BLOCK = 128;
const compiled = { module: new WebAssembly.Module(fs.readFileSync(new URL("acid.wasm", root))), json: JSON.parse(fs.readFileSync(new URL("acid.json", root))) };
const db = (x) => (20 * Math.log10(x + 1e-30)).toFixed(1);
let failed = 0;
function check(good, line) { failed += !good; console.log(`${good ? "ok  " : "FAIL"} ${line}`); }
function play(acid, seconds, each = () => {}) {
  const out = [new Float32Array(BLOCK), new Float32Array(BLOCK)];
  let peak = 0, energy = 0, last = 0;
  for (let f = 0; f < seconds * RATE; f += BLOCK) {
    each(f / RATE);
    acid.render(...out, BLOCK);
    last = 0;
    for (const x of out[0]) { peak = Math.max(peak, Math.abs(x)); energy += x * x; last = Math.max(last, Math.abs(x)); }
  }
  return { peak, last, rms: Math.sqrt(energy / (seconds * RATE)) };
}

{
  const acid = new AcidEngine(compiled, RATE, BLOCK), events = demo(), seconds = events.at(-1)[0] + 2, heard = [];
  let next = 0;
  const t0 = performance.now();
  const { peak, last, rms } = play(acid, seconds, (t) => {
    for (; next < events.length && events[next][0] <= t; next += 1) { const [, method, ...args] = events[next]; acid[method](...args); }
    if (acid.step() === 0 && heard.at(-1)?.[0] !== Math.round(t / (240 / 126))) heard.push([Math.round(t / (240 / 126)), acid.playing + 1]);
  });
  check(peak > 0.1 && peak < 1 && last < 1e-5, `the demo: ${seconds.toFixed(1)} s, peak ${db(peak)} dB, rms ${db(rms)} dB, end ${db(last)} dB, ${((performance.now() - t0) / seconds / 10).toFixed(1)} % of real time`);
  check(heard.map(([, p]) => p).join("") === "1111223311441131", `its patterns, each from its first step: ${heard.map(([, p]) => p).join(" ")}`);
}
{
  const texts = [...FIRST, write(silent()), ...Array.from({ length: 50 }, () => write(invent()))];
  check(texts.every((text) => write(read(text)) === text) && read("c2.. x") === null && read("") === null, `${texts.length} patterns, to text and back`);
}
{
  // A pattern that is chosen while another plays starts at its end; an edited step is heard at once
  const acid = new AcidEngine(compiled, RATE, BLOCK);
  acid.set("Run", 1); acid.set("Sequencer", 2);
  play(acid, 0.3);
  acid.set("Pattern", 3);
  play(acid, 0.3);
  const before = acid.playing;
  play(acid, 1.6);
  check(before === 0 && acid.playing === 2 && acid.step() < 3, "a pattern waits for the end of the one that plays");
  acid.set("Pattern", 9);
  const steps = play(acid, 4);
  check(acid.playing === 8 && play(acid, 1).peak < 1e-6 && steps.peak > 0.1, "an empty pattern is silent");
  acid.edit(8, 5, [1, 0, 0, 1, 0]);
  check(play(acid, 2).peak > 0.1, "a step that is written while it plays is heard");
  acid.set("Sequencer", 0);
  check(play(acid, 1).last < 1e-6 && acid.step() === -1, "it stops");
}
{
  // The keyboard: notes that follow each other are struck, notes that overlap slide, and the last one that is held plays
  const acid = new AcidEngine(compiled, RATE, BLOCK);
  acid.noteOn(36, 80); play(acid, 0.1);
  const gate = acid.read("gate");
  acid.noteOn(43, 110); play(acid, 0.1);
  check(acid.read("gate") === gate && acid.read("key") === 43 && acid.read("accented") === 1, "a second note slides, with its accent");
  acid.noteOff(43); check(acid.read("key") === 36 && acid.read("gate") === gate, "the first one comes back");
  acid.noteOff(36); acid.noteOn(48, 80); check(acid.read("gate") > 0 && acid.read("gate") !== gate, "a note after another is struck, even at the same time");
  acid.allOff(); check(play(acid, 1).last < 1e-6, "silence");
  acid.set("Sequencer", 1); acid.noteOn(36); play(acid, 0.4); const s = acid.step(); acid.noteOff(36); play(acid, 0.1);
  check(s === 3 && acid.step() === -1, "a key plays the pattern as long as it is held");
  for (const [status, a, b, name, value] of [[0xb0, 74, 127, "Cutoff", 2394], [0xb1, 71, 0, "Resonance", 0], [0xe0, 127, 127, "Bend", 12], [0xc0, 6, 0, "Pattern", 7], [0xb0, 7, 127, "Volume", 0]]) {
    acid.midi(status, a, b);
    check(Math.abs(acid.values[name] - value) < 1e-6 && acid.changed.has(name), `MIDI: ${name} ${value}`);
  }
}
process.exit(failed);
