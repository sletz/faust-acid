// The patterns as text: sixteen steps, each a note (c C d D e f F g G a A b, or - for a silent step), an octave from 0 to 4 where 2 is
// the one of the root, A for an accent and S for a slide. The first four are the ones of Acid Reign.
export const STEPS = 16, PATTERNS = 16;
const LETTERS = "cCdDefFgGaAb";
export const FIRST = [
  "c2A. c2.. c3.S D2.. -2.. c2A. g1.S A1.. c2.. c3AS c2.. f2.. D2AS c2.. -2.. g2.S",
  "a1A. a1.. a2.S g2.. a1.. c2.S d2.. a1A. a1.. e2.. g2AS a2.. a1.. -1.. d2.S c2..",
  "c1A. c2.. c1.. c2.S D2.. c1A. c2.. A1.S c1.. c2A. c1.. g1.. c1.. c2.S G1.. g1..",
  "f2AS g2.S G2.. -2.. f2.. -2.. c3AS A2.S G2.. -2.. f2.S D2.. c2A. -2.. -2.. D2.S",
];
/** The fields of a step, in the order of its numbers: the rows of controls of dsp/acid.dsp. */
export const FIELDS = ["On", "Note", "Octave", "Accent", "Slide"];
export const silent = () => Array.from({ length: STEPS }, () => [0, 0, 0, 0, 0]);
/** The steps of a text, or null when it is not one. */
export function read(text) {
  const words = String(text).trim().split(/\s+/);
  if (words.length !== STEPS || !words.every((w) => /^[cCdDefFgGaAb-][0-4][A.][S.]$/.test(w))) return null;
  return words.map(([note, octave, accent, slide]) => [Number(note !== "-"), Math.max(0, LETTERS.indexOf(note)), octave - 2, Number(accent === "A"), Number(slide === "S")]);
}
export const write = (steps) => steps.map(([on, note, octave, accent, slide]) => `${on ? LETTERS[note] : "-"}${octave + 2}${accent ? "A" : "."}${slide ? "S" : "."}`).join(" ");
/** Another bass line: the notes of the minor scale, the first one more often. `random` gives a number from 0 to 1. */
export function invent(random = Math.random) {
  const notes = [0, 0, 0, 0, 3, 3, 5, 7, 7, 10, 10, 2, 8], octaves = [0, 0, 0, 0, 0, 1, 1, -1];
  return silent().map((_, s) => [Number(s === 0 || random() < 0.8), notes[Math.floor(random() * notes.length)], octaves[Math.floor(random() * octaves.length)], Number(random() < 0.28), Number(random() < 0.25)]);
}
