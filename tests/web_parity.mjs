// The engine of the page against the JSFX, on a stretch of music with all that a player does: notes, then patterns that a key starts, and
// the controllers.
//   node tests/web_parity.mjs events > build/events.txt      the arguments of tests/render_jsfx.cpp
//   node tests/web_parity.mjs compare build/jsfx.f64 [worst accepted, dB]
import fs from "node:fs";
import { AcidEngine } from "../web/acid-engine.js";

const RATE = 48000, BLOCK = 128, FRAMES = Math.floor((12 * RATE) / BLOCK) * BLOCK;
const events = [], at = (seconds) => Math.round((seconds * RATE) / BLOCK) * BLOCK;
const midi = (t, status, a, b = 0) => events.push([at(t), status, a, b]);
const play = (t, d, note, velocity) => { midi(t, 0x90, note, velocity); midi(t + d, 0x80, note); };
// A control that MIDI does not move: a slider of the JSFX, from 1. Its number is 200 here
const slider = (t, name, index, value, theirs = value) => events.push([at(t), 200, name, value, `slider=${index}:${theirs}@${at(t)}`]);
// The controls move while nothing sounds: under a note those of the original jump, and those of the port slide
slider(0, "Filter Mode", 9, 15); slider(0, "Waveform", 1, 0.25); slider(0, "Slide", 10, 90);
midi(0, 0xb0, 74, 20); midi(0, 0xb1, 71, 100); midi(0, 0xb0, 81, 90); midi(0, 0xb0, 7, 110);
play(0.2, 0.2, 36, 90); play(0.5, 0.4, 43, 110); play(0.7, 0.4, 31, 70); play(0.8, 0.2, 48, 100); play(1.1, 0.2, 36, 127); play(1.3, 0.2, 38, 127);
midi(1.2, 0xe0, 0, 80); midi(1.4, 0xe0, 0, 30); midi(1.7, 0xe0, 0, 64);
midi(2, 0xb0, 74, 90); midi(2, 0xb0, 71, 20); play(2.2, 0.3, 60, 80); play(2.4, 0.3, 55, 80); midi(2.6, 0xb0, 123, 0);
slider(3, "Sequencer", 16, 1); midi(3, 0xb0, 74, 30); midi(3, 0xb0, 71, 110);
play(3.2, 1.9, 36, 100);
slider(5.5, "Pattern", 17, 2, 1); play(5.7, 1.5, 33, 100);                            // chosen before, and heard with the next key
play(7.4, 2.6, 41, 100); slider(8, "Pattern", 17, 4, 3);                             // and the next one after its sixteen steps
play(10.4, 1.2, 36, 100);
events.sort((a, b) => a[0] - b[0]);

const [what, file, worst = "-60"] = process.argv.slice(2);
if (what === "events") {
  console.log([RATE, FRAMES, ...events.map((e) => e[4] ?? e.join(":"))].join(" "));
} else if (what === "moves") {                                                         // for tests/compare_acid.cpp
  console.log([RATE, FRAMES, ...events.map((e) => (e[1] === 200 ? `"${e[0]}:${e[2]}=${e[3]}"` : e.join(":")))].join(" "));
} else {
  const root = new URL("../web/wasm/", import.meta.url);
  const acid = new AcidEngine({ module: new WebAssembly.Module(fs.readFileSync(new URL("acid.wasm", root))), json: JSON.parse(fs.readFileSync(new URL("acid.json", root))) }, RATE, BLOCK);
  const bytes = fs.readFileSync(file), theirs = new Float64Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.length));
  const out = [new Float64Array(BLOCK), new Float64Array(BLOCK)];
  let next = 0, difference = 0, energy = 0, peak = 0, gap = 0, where = 0;
  const t0 = performance.now();
  for (let f = 0; f < FRAMES; f += BLOCK) {
    for (; next < events.length && events[next][0] <= f; next += 1) { const [, status, a, b] = events[next]; if (status === 200) acid.set(a, b); else acid.midi(status, a, b); }
    acid.render(...out, BLOCK);
    for (let i = 0; i < 2 * BLOCK; i += 1) {
      const x = theirs[2 * f + i], d = Math.abs(x - out[i % 2][i >> 1]);
      difference += d * d; energy += x * x; peak = Math.max(peak, Math.abs(x));
      if (d > gap) { gap = d; where = f; }
    }
    if (process.env.EACH && f % 24000 < BLOCK) { console.log((f / RATE).toFixed(1), (10 * Math.log10(difference / energy)).toFixed(1)); difference = energy = 0; }
  }
  const time = (performance.now() - t0) / (FRAMES / RATE) / 10, db = 20 * Math.log10(gap / peak);
  console.log(`the page against the JSFX: worst difference ${db.toFixed(1)} dB under the peak, at ${(where / RATE).toFixed(2)} s (rms ${(10 * Math.log10(difference / energy)).toFixed(1)} dB), ${time.toFixed(1)} % of real time`);
  process.exit(db <= Number(worst) ? 0 : 1);
}
