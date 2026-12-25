// The page: the knobs, the filter, the steps and the keyboard around the AcidEngine of acid-processor.js. The controls, their ranges
// and their first places come from the Faust program.
import { demo } from "./demo.js";
import { controlKey, uiItems } from "./faust-wasm-dsp.js";
import { FIRST, PATTERNS, STEPS, invent, read, silent, write } from "./patterns.js";

const $ = (id) => document.getElementById(id);
const described = await fetch("wasm/acid.json").then((r) => r.json());
let context, node;
const send = (...messages) => node?.port.postMessage(messages);
const now = { held: [], step: -1, playing: 0, opening: 0, peak: 0, demo: false };

// ---- The controls: what the program says of each, its value, and what shows it
const items = { Pattern: { min: 1, max: PATTERNS, step: 1, unit: "" } }, settings = { Pattern: 1 }, first = { Pattern: 1 }, shown = {}, setup = [];
for (const item of uiItems(described.ui)) {
  const path = controlKey(item.address), name = path.split("/").at(-1).replaceAll("_", " "), meta = Object.assign({}, ...(item.meta ?? []));
  if (item.type.endsWith("bargraph") || path.startsWith("Steps/") || (path.startsWith("Keyboard/") && name !== "Bend") || name === "Position") continue;
  const menu = [...(meta.style ?? "").matchAll(/'([^']*)':([\d.]+)/g)].map(([, label, value]) => [label, Number(value)]);
  items[name] = { menu, unit: meta.unit ?? "", log: meta.scale === "log", min: item.min ?? 0, max: item.max ?? 1, step: item.step ?? 1 };
  settings[name] = first[name] = item.init ?? 0;
  if (path.startsWith("Setup/")) setup.push(name);
}
settings.Run = first.Run = 1;                                        // Play chooses between the pattern and the keyboard
const patterns = Array.from({ length: PATTERNS }, (_, p) => ({ steps: FIRST[p] ? read(FIRST[p]) : silent(), length: first.Length }));
/** Moves a control from the page. */
function apply(name, value) { show(name, value); send(["set", name, value]); }
/** Shows a value, that the page or the engine changed. */
function show(name, value) {
  settings[name] = value;
  if (name === "Length") patterns[settings.Pattern - 1].length = value;
  for (const f of shown[name] ?? []) f(value);
  if (name === "Pattern") show("Length", patterns[value - 1].length);
}
function watch(name, f) { (shown[name] ??= []).push(f); f(settings[name]); }

function make(tag, attributes = {}, ...children) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attributes)) e.setAttribute(k, v);
  e.append(...children);
  return e;
}
const place = (name, value) => { const { min, max, log } = items[name]; return log ? Math.log(value / min) / Math.log(max / min) : (value - min) / (max - min); };
function arc(a, b) { // the part of the ring of a knob between a and b, from 0 to 1
  const p = (x) => { const r = ((-225 + 270 * x) * Math.PI) / 180; return `${(25 * Math.cos(r)).toFixed(2)} ${(25 * Math.sin(r)).toFixed(2)}`; };
  return `M${p(a)}A25 25 0 ${270 * (b - a) > 180 ? 1 : 0} 1 ${p(b)}`;
}
function written(name, x) {
  const { unit, step } = items[name];
  if (name === "Length" || name === "Waveform") return `${Math.round(100 * x)} %`;
  if (name === "Amp Sustain" && x < -59.95) return "none";
  return `${x.toFixed(step >= 1 || Math.abs(x) >= 100 ? 0 : 1)}${unit && ` ${unit}`}`;
}
/** A knob: the mouse up and down, the wheel, the arrows, a double click for its first place. */
function knob(name, label = name, size = "") {
  const { min, max, step, log } = items[name], zero = min < 0 && max > 0 ? place(name, 0) : 0;
  const e = make("div", { class: `knob ${size}`, tabindex: 0, role: "slider", "aria-label": label, "aria-valuemin": min, "aria-valuemax": max });
  e.innerHTML = `<svg viewBox="-30 -30 60 60" aria-hidden="true"><path class="track" d="${arc(0, 1)}"/><path class="value"/><circle class="cap" r="19"/><line class="mark" y1="-8" y2="-16"/></svg><b>${label}</b><output></output>`;
  const to = (x) => {
    const at = Math.min(1, Math.max(0, x)), raw = log ? min * (max / min) ** at : min + at * (max - min);
    const value = Number(Math.min(max, Math.max(min, min + Math.round((raw - min) / step) * step)).toFixed(6));
    if (value !== settings[name]) apply(name, value);
  };
  const by = Math.max(log ? 0 : step / (max - min), 0.01);
  let from = null;
  e.addEventListener("pointerdown", (p) => { e.setPointerCapture(p.pointerId); from = [p.clientY, place(name, settings[name])]; });
  e.addEventListener("pointermove", (p) => { if (from) to(from[1] + (from[0] - p.clientY) / (p.shiftKey ? 900 : 180)); });
  for (const stop of ["pointerup", "pointercancel"]) e.addEventListener(stop, () => { from = null; });
  e.addEventListener("dblclick", () => apply(name, first[name]));
  e.addEventListener("wheel", (w) => { w.preventDefault(); to(place(name, settings[name]) - Math.sign(w.deltaY) * by); }, { passive: false });
  e.addEventListener("keydown", (k) => {
    const move = { ArrowUp: by, ArrowRight: by, ArrowDown: -by, ArrowLeft: -by, PageUp: 0.1, PageDown: -0.1, Home: -1, End: 1 }[k.key];
    if (move) { k.preventDefault(); k.stopPropagation(); to(place(name, settings[name]) + move); }
  });
  watch(name, (value) => {
    const at = place(name, value);
    e.querySelector(".value").setAttribute("d", arc(Math.min(zero, at), Math.max(zero, at)));
    e.querySelector(".mark").setAttribute("transform", `rotate(${-135 + 270 * at})`);
    e.querySelector("output").textContent = written(name, value);
    e.setAttribute("aria-valuenow", value);
    e.setAttribute("aria-valuetext", written(name, value));
  });
  return e;
}
/** Buttons, one of which is down. */
function radio(e, labels, press) {
  const buttons = labels.map((label, i) => { const b = make("button", { role: "radio" }, label); b.addEventListener("click", () => press(i)); return b; });
  e.addEventListener("keydown", (k) => {
    const move = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 }[k.key], at = buttons.indexOf(document.activeElement);
    if (move && at >= 0) { k.preventDefault(); k.stopPropagation(); const b = buttons[(at + move + buttons.length) % buttons.length]; b.click(); b.focus(); }
  });
  e.append(...buttons);
  return { buttons, choose: (i) => buttons.forEach((b, j) => { b.setAttribute("aria-checked", i === j); b.tabIndex = i === j ? 0 : -1; }) };
}

// ---- The knobs
$("knobs").append(...[["Waveform"], ["Cutoff"], ["Resonance"], ["Env Mod", "Envelope"], ["Decay"], ["Accent"], ["Volume"]].map(([name, label]) => knob(name, label)));
$("time").append(knob("Tempo", "Tempo", "small"), knob("Length", "Length", "small"));
for (const name of ["Filter Mode", "Tuning", ...setup.filter((name) => name !== "Filter Mode")]) {
  const { menu } = items[name];
  if (!menu.length) { $("setup-knobs").append(knob(name)); continue; }
  const select = make("select", {}, ...menu.map(([text, value]) => make("option", { value }, text)));
  select.addEventListener("change", () => apply(name, Number(select.value)));
  watch(name, (value) => { select.value = value; });
  $("setup-knobs").append(make("label", {}, name === "Filter Mode" ? "Filter" : name, select));
}

// ---- The steps: sixteen columns. The rows: a lamp, the twelve notes, then up, down, accent and slide
const NAMES = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"], chosen = () => patterns[settings.Pattern - 1];
const names = [0, 1].map(() => make("div", { class: "names", "aria-hidden": true }));
let focused = 0;
const columns = Array.from({ length: STEPS }, (_, s) => {
  const cells = [make("i", { class: "lamp" }, s + 1)];
  for (let n = 11; n >= 0; n -= 1) cells.push(make("i"));
  cells.push(make("span"), ...["up", "down", "accent", "slide"].map((kind) => make("i", { class: `button ${kind}` })));
  const e = make("div", { class: s % 4 ? "step" : "step beat", role: "group", tabindex: -1 }, ...cells);
  cells.forEach((cell, row) => { cell.at = [s, row]; });
  e.addEventListener("focus", () => { columns[focused].e.tabIndex = -1; focused = s; e.tabIndex = 0; });
  e.addEventListener("keydown", (k) => {
    const [on, note, octave, accent, slide] = chosen().steps[s], moved = (by) => { const n = note + by; return [1, (n + 12) % 12, Math.max(-2, Math.min(2, octave + Math.floor(n / 12))), accent, slide]; };
    const next = { ArrowUp: () => moved(1), ArrowDown: () => moved(-1), Enter: () => [1 - on, note, octave, accent, slide], "+": () => [on, note, Math.min(2, octave + 1), accent, slide], "-": () => [on, note, Math.max(-2, octave - 1), accent, slide],
      a: () => [on, note, octave, 1 - accent, slide], s: () => [on, note, octave, accent, 1 - slide] }[k.key.length === 1 ? k.key.toLowerCase() : k.key];
    const walk = { ArrowRight: 1, ArrowLeft: -1 }[k.key];
    if (k.metaKey || k.ctrlKey || k.altKey || !(next || walk)) return;
    k.preventDefault();
    k.stopPropagation();
    if (walk) columns[(s + walk + STEPS) % STEPS].e.focus(); else edit(s, next());
  });
  return { e, cells };
});
columns[0].e.tabIndex = 0;
$("grid").append(names[0], ...columns.map(({ e }) => e));
/** On a narrow screen the grid has two rows of eight steps, and the second one its own names. */
const narrow = matchMedia("(max-width: 600px)");
function fold() { if (narrow.matches) columns[8].e.before(names[1]); else names[1].remove(); }
narrow.addEventListener("change", fold);
fold();

function draw(s) {
  const [on, note, octave, accent, slide] = chosen().steps[s], { e, cells } = columns[s], root = settings.Root;
  e.classList.toggle("off", !on);
  e.classList.toggle("accented", accent > 0);
  for (let n = 0; n < 12; n += 1) {
    const here = n === note, black = NAMES[(root + n) % 12].length > 1;
    cells[12 - n].className = `${black ? "black" : "white"}${here ? " note" : ""}${here && on && slide ? " tie" : ""}`;
  }
  for (const [i, on_, text] of [[14, octave > 0, octave > 1 ? "2" : "▲"], [15, octave < 0, octave < -1 ? "2" : "▼"], [16, accent, "A"], [17, slide, "S"]]) { cells[i].classList.toggle("on", !!on_); cells[i].textContent = text; }
  const what = on ? [NAMES[(root + note) % 12], octave && `${octave > 0 ? "up" : "down"} ${Math.abs(octave)}`, accent && "accent", slide && "slide"].filter(Boolean).join(", ") : "silent";
  e.setAttribute("aria-label", `Step ${s + 1}: ${what}`);
}
function drawPattern() {
  columns.forEach((_, s) => draw(s));
  picker.buttons.forEach((b, p) => b.classList.toggle("empty", patterns[p].steps.every(([on]) => !on)));
}
function edit(s, step) {
  chosen().steps[s] = step;
  send(["edit", settings.Pattern - 1, s, step]);
  drawPattern();
  keep();
}
function rewrite(steps) { steps.forEach((step, s) => { chosen().steps[s] = step; send(["edit", settings.Pattern - 1, s, step]); }); drawPattern(); keep(); }
// A click writes; the mouse that goes on paints the same thing on the other steps. A finger that moves scrolls the page: it only taps
let brush = null, finger = false;
$("grid").addEventListener("pointerdown", (e) => {
  finger = e.pointerType === "touch";
  if (finger || !e.target.at || e.button) return;
  e.preventDefault();
  $("grid").setPointerCapture(e.pointerId);
  dip(e.target.at);
});
$("grid").addEventListener("click", (e) => { if (finger && e.target.at) { dip(e.target.at); brush = null; } });
function dip(at) {
  const [s, row] = at, [on, note, octave, accent, slide] = chosen().steps[s];
  if (row === 0) { const to = 1 - on; brush = ([, ...rest]) => [to, ...rest]; } else if (row <= 12) {
    const silence = on && note === 12 - row;
    brush = ([was, , ...rest], r) => (r > 12 || r < 1 ? null : silence ? [0, 12 - r, ...rest] : [1, 12 - r, ...rest]);
  } else if (row === 14 || row === 15) {
    const sign = row === 14 ? 1 : -1, to = octave * sign > 0 ? (octave * sign === 1 ? 2 * sign : 0) : sign;
    brush = ([a, b, , ...rest]) => [a, b, to, ...rest];
  } else if (row === 16) { const to = 1 - accent; brush = ([a, b, c, , d]) => [a, b, c, to, d]; } else { const to = 1 - slide; brush = ([a, b, c, d]) => [a, b, c, d, to]; }
  brush.last = "";
  paint(at);
}
function paint([s, row]) {
  if (brush.last === `${s},${row}`) return;
  brush.last = `${s},${row}`;
  const step = brush(chosen().steps[s], row);
  if (step) edit(s, step);
}
$("grid").addEventListener("pointermove", (e) => { const at = brush && document.elementFromPoint(e.clientX, e.clientY)?.at; if (at) paint(at); });
for (const stop of ["pointerup", "pointercancel"]) $("grid").addEventListener(stop, () => { brush = null; });

const picker = radio($("patterns"), Array.from({ length: PATTERNS }, (_, p) => p + 1), (p) => apply("Pattern", p + 1));
watch("Pattern", (value) => { picker.choose(value - 1); drawPattern(); });
watch("Root", (root) => {
  for (const e of names) e.replaceChildren(make("span"), ...Array.from({ length: 12 }, (_, i) => make("span", i === 11 ? { class: "root" } : {}, NAMES[(root + 11 - i) % 12])), make("span"), ...["Up", "Dn", "Acc", "Sld"].map((t) => make("span", {}, t)));
  drawPattern();
});
$("left").addEventListener("click", () => { const { steps } = chosen(); rewrite([...steps.slice(1), steps[0]]); });
$("right").addEventListener("click", () => { const { steps } = chosen(); rewrite([steps.at(-1), ...steps.slice(0, -1)]); });
$("invent").addEventListener("click", () => rewrite(invent()));
$("clear").addEventListener("click", () => rewrite(silent()));

// The patterns stay in the browser
const STORE = "faust-acid/patterns";
function keep() { try { localStorage.setItem(STORE, JSON.stringify(patterns.map((p) => [write(p.steps), p.length]))); } catch { /* the page works without it */ } }
try {
  JSON.parse(localStorage.getItem(STORE) ?? "[]").slice(0, PATTERNS).forEach(([text, length], p) => {
    const steps = read(text);
    if (steps && length >= 0.05 && length <= 1) patterns[p] = { steps, length };
  });
  show("Pattern", 1);
} catch { /* what is there is not ours: the first patterns */ }
watch("Length", keep);

// ---- Play, and what a key does
let keysMode = 0;
const mode = radio($("mode"), ["Notes", "The pattern"], (i) => { keysMode = i; mode.choose(i); if (settings.Sequencer !== 2) apply("Sequencer", i); });
mode.choose(0);
async function play() { if (!node || context.state !== "running") await start(); send(["demo", null]); apply("Sequencer", settings.Sequencer === 2 ? keysMode : 2); }
$("play").addEventListener("click", play);
watch("Sequencer", (value) => { $("play").textContent = value === 2 ? "Stop" : "Play"; $("play").setAttribute("aria-pressed", value === 2); });

// ---- The keyboard
const LOW = 24, HIGH = 72, isBlack = (n) => [1, 3, 6, 8, 10].includes(n % 12), whites = (n) => Math.floor(n / 12) * 7 + [0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6][n % 12]; // white keys below
const width = 100 / (whites(HIGH) + 1 - whites(LOW)), keys = Array.from({ length: HIGH - LOW + 1 }, (_, k) => {
  const n = LOW + k, x = (whites(n) - whites(LOW)) * width, e = make("i", isBlack(n) ? { class: "black" } : {});
  if (n % 12 === 0) e.append(make("small", {}, `C${n / 12 - 1}`));
  e.note = n;
  e.style.left = `${isBlack(n) ? x - 0.3 * width : x}%`;
  e.style.width = `${isBlack(n) ? 0.6 * width : width}%`;
  return e;
});
$("keys").append(...keys);
const pointers = new Map();
/** The bottom of a key is loud: an accent. */
function press(e) {
  const key = document.elementFromPoint(e.clientX, e.clientY), note = key?.note, was = pointers.get(e.pointerId);
  if (note === was) return;
  if (note !== undefined) { const box = key.getBoundingClientRect(); send(["noteOn", note, e.shiftKey || (e.clientY - box.top) / box.height > 0.82 ? 110 : 80]); }
  if (was !== undefined) send(["noteOff", was]);                  // after the new one: the pitch slides
  pointers.set(e.pointerId, note);
}
$("keys").addEventListener("pointerdown", async (e) => { e.preventDefault(); if (!node) { await start(); return; } $("keys").setPointerCapture(e.pointerId); press(e); });
$("keys").addEventListener("pointermove", (e) => { if (pointers.has(e.pointerId)) press(e); });
for (const stop of ["pointerup", "pointercancel"]) $("keys").addEventListener(stop, (e) => { const note = pointers.get(e.pointerId); if (note !== undefined) send(["noteOff", note]); pointers.delete(e.pointerId); });

// ---- The filter: its response at the frequency where the envelope has it, and where it was just before
const canvas = $("view"), pen = canvas.getContext("2d"), trail = [];
// The poles of the ladders, as in _ladder of dsp/acid.lib without what saturates: how much each mode takes of them
const MIX = [[1, 0, 0, 0, 0], [0, 1, 0, 0, 0], [0, 0, 1, 0, 0], [0, 0, 0, 1, 0], [0, 0, 0, 0, 1], [1, -1, 0, 0, 0], [1, -2, 1, 0, 0], [1, -3, 3, -1, 0], [1, -4, 6, -4, 1], [0, 0, 1, -2, 1], [0, 0, 0, 1, -1], [0, 1, -3, 3, -1], [0, 0, 1, -1, 0], [0, 1, -2, 1, 0], [0, 1, -1, 0, 0]];
const times = ([a, b], [c, d]) => [a * c - b * d, a * d + b * c], plus = ([a, b], [c, d]) => [a + c, b + d], scaled = (k, [a, b]) => [k * a, k * b];
const over = (x, y) => scaled(1 / (y[0] ** 2 + y[1] ** 2), times(x, [y[0], -y[1]])), decibels = ([a, b]) => 10 * Math.log10(a * a + b * b + 1e-12);
function response(f, cutoff) {
  const r = (1 - Math.exp((-3 * settings.Resonance) / 100)) / (1 - Math.exp(-3)), high = over([0, f / 150], [1, f / 150]), acid = settings["Filter Mode"] === 15;
  if (acid) {
    const p = [0, (f / cutoff) * Math.SQRT2], y3 = plus(p, [2, 0]), y2 = plus(times(y3, y3), [-1, 0]), y1 = plus(times(y3, y2), scaled(-1, y3));
    const x = plus(plus(times(plus(scaled(0.5, p), [1, 0]), y1), scaled(-1, y2)), scaled(17 * r, high));
    return decibels(over([2 * (1 + r), 0], x));
  }
  const one = over([1, 0], [1, f / (3 * cutoff)]), poles = [[1, 0]];                 // the JSFX runs this ladder three times
  for (let i = 0; i < 4; i += 1) poles.push(times(poles[i], one));
  const mixed = MIX[settings["Filter Mode"]].reduce((sum, c, i) => plus(sum, scaled(c, poles[i])), [0, 0]);
  return decibels(over(mixed, plus([1, 0], scaled(4 * r, times(high, poles[4])))));
}
function curve(cutoff, w, h) {
  pen.beginPath();
  for (let x = 0; x <= w; x += 2) { const y = h * (0.36 - response(50 * 200 ** (x / w), cutoff) / 62); if (x) pen.lineTo(x, y); else pen.moveTo(x, y); }
}
function drawView() {
  const ratio = devicePixelRatio || 1, w = canvas.clientWidth, h = canvas.clientHeight;
  if (canvas.width !== Math.round(w * ratio) || canvas.height !== Math.round(h * ratio)) { canvas.width = Math.round(w * ratio); canvas.height = Math.round(h * ratio); }
  pen.setTransform(ratio, 0, 0, ratio, 0, 0);
  pen.clearRect(0, 0, w, h);
  pen.font = "11px system-ui, sans-serif";
  pen.textAlign = "center";
  for (const [f, text] of [[100, "100"], [300, "300"], [1000, "1k"], [3000, "3k"]]) {
    const x = (w * Math.log(f / 50)) / Math.log(200);
    pen.fillStyle = "#23271f"; pen.fillRect(x, 0, 1, h - 16);
    pen.fillStyle = "#929b87"; pen.fillText(text, x, h - 5);
  }
  pen.lineWidth = 1.5;
  trail.forEach((cutoff, i) => { curve(cutoff, w, h); pen.strokeStyle = `rgba(205, 240, 58, ${0.05 + (0.2 * i) / trail.length})`; pen.stroke(); });
  const cutoff = now.opening || settings.Cutoff;
  curve(cutoff, w, h);
  pen.strokeStyle = "#cdf03a"; pen.lineWidth = 2; pen.stroke();
  pen.fillStyle = "#eff3e8"; pen.textAlign = "right"; pen.fillText(`${Math.round(cutoff)} Hz`, w - 8, 16);
  pen.fillStyle = now.peak > 0.98 ? "#ff7a3d" : "#cdf03a";
  pen.fillRect(0, h - 2, Math.max(0, Math.min(1, 1 + (20 * Math.log10(now.peak + 1e-9)) / 60)) * w, 2); // the level of the output, over 60 dB
}
for (const name of ["Cutoff", "Resonance", "Filter Mode"]) watch(name, () => { if (!node) requestAnimationFrame(drawView); });

// ---- Sound
// All the clicks made while it loads wait for the same engine.
let loading;
async function load() {
  context = new AudioContext({ latencyHint: "interactive" });
  context.onstatechange = status;
  $("status").textContent = "Loading…";
  const [module] = await Promise.all([fetch("wasm/acid.wasm").then((r) => r.arrayBuffer()).then((b) => WebAssembly.compile(b)), context.audioWorklet.addModule("acid-processor.js")]);
  node = new AudioWorkletNode(context, "acid", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { compiled: { module, json: described } } });
  node.onprocessorerror = () => { $("status").textContent = "The audio engine stopped: reload the page"; };
  node.port.onmessage = ({ data }) => telemetry(data);
  patterns.forEach(({ steps, length }, p) => { send(["set", "Pattern", p + 1], ["set", "Length", length], ...steps.map((step, s) => ["edit", p, s, step])); });
  send(...Object.entries(settings).filter(([name]) => name !== "Length").map(([name, x]) => ["set", name, x]));
  node.connect(context.destination);
}
async function start() {
  await (loading ??= load());
  await context.resume();
  status();
}
function status() {
  const on = context?.state === "running" && node;
  $("audio").textContent = on ? "Audio on" : "Start audio";
  $("audio").classList.toggle("lit", !on);
  $("status").textContent = on ? `${context.sampleRate / 1000} kHz` : "Audio is off";
}
function telemetry(t) {
  trail.push(now.opening || t.opening);
  if (trail.length > 7) trail.shift();
  const ended = now.demo && !t.demo;
  Object.assign(now, t);
  $("demo").setAttribute("aria-pressed", t.demo);
  for (const [name, value] of t.changes) show(name, value);
  if (ended && settings.Sequencer !== 2) apply("Sequencer", keysMode);
  columns.forEach(({ e }, s) => e.classList.toggle("now", s === t.step && t.playing === settings.Pattern - 1));
  picker.buttons.forEach((b, p) => b.classList.toggle("playing", t.step >= 0 && t.playing === p));
  for (const key of keys) key.classList.toggle("down", t.held.includes(key.note));
  requestAnimationFrame(drawView);
}

// ---- Buttons
$("audio").addEventListener("click", () => (context?.state === "running" ? context.suspend() : start()));
function stop() { held.clear(); send(["demo", null], ["allOff"]); apply("Sequencer", keysMode); apply("Bend", 0); }
$("demo").addEventListener("click", async () => { if (now.demo) stop(); else { await start(); send(["allOff"], ["demo", demo()]); } });
$("panic").addEventListener("click", stop);
$("reset").addEventListener("click", () => {
  for (const [name, value] of Object.entries(first)) if (!["Sequencer", "Length"].includes(name) && value !== settings[name]) apply(name, value);
  for (let p = PATTERNS; p > 0; p -= 1) { apply("Pattern", p); apply("Length", first.Length); rewrite(FIRST[p - 1] ? read(FIRST[p - 1]) : silent()); }
});

// By position, so that AZERTY and QWERTY play the same keys
const ROWS = [["KeyZ", "KeyS", "KeyX", "KeyD", "KeyC", "KeyV", "KeyG", "KeyB", "KeyH", "KeyN", "KeyJ", "KeyM"],
  ["KeyQ", "Digit2", "KeyW", "Digit3", "KeyE", "KeyR", "Digit5", "KeyT", "Digit6", "KeyY", "Digit7", "KeyU", "KeyI", "Digit9", "KeyO", "Digit0", "KeyP"]];
const held = new Map();
let octave = 3;
addEventListener("click", (e) => { if (e.detail) e.target.closest("button")?.blur(); }); // the space bar is for Play, not for the last button clicked
addEventListener("keydown", (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey || e.target.matches("select, input")) return;
  if (e.code === "Escape") stop();
  if (e.code === "Space" && !e.target.matches("button, summary")) { e.preventDefault(); if (!e.repeat) play(); return; }
  if (e.repeat) return;
  octave = Math.max(1, Math.min(5, octave + ({ ArrowLeft: -1, ArrowRight: 1 }[e.code] ?? 0)));
  ROWS.forEach((row, i) => {
    const k = row.indexOf(e.code);
    if (k < 0 || held.has(e.code)) return;
    const note = 12 * (octave + i) + k;
    held.set(e.code, note);
    send(["noteOn", note, e.shiftKey ? 110 : 80]);
  });
});
addEventListener("keyup", (e) => { const note = held.get(e.code); if (note !== undefined) { held.delete(e.code); send(["noteOff", note]); } });
addEventListener("blur", () => { held.forEach((note) => send(["noteOff", note])); held.clear(); });

let access = null;
$("midi").addEventListener("click", async () => {
  if (!navigator.requestMIDIAccess) { $("status").textContent = "This browser has no MIDI input: use Chrome, Edge or Firefox"; return; }
  try {
    access ??= await navigator.requestMIDIAccess();
  } catch (e) { $("status").textContent = `MIDI refused by the browser: ${e.message}`; return; }
  await start();
  access.onstatechange = listen;
  listen();
});
function listen() {
  const inputs = [...access.inputs.values()].filter((input) => input.state === "connected");
  for (const input of inputs) input.onmidimessage = ({ data: [state, a = 0, b = 0] }) => send(["midi", state, a, b]);
  $("midi").textContent = `MIDI: ${inputs.length || "no"} input${inputs.length > 1 ? "s" : ""}`;
  $("midi").title = inputs.map((input) => input.name).join(", ") || "Plug in a MIDI keyboard: it will be found";
  $("midi").setAttribute("aria-pressed", inputs.length > 0);
}

drawView();
addEventListener("resize", drawView);
