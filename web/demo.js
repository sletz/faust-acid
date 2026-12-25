// The demo of the page: the four patterns, and a hand on the knobs. [time, method of AcidEngine, arguments...]
const TEMPO = 126, BAR = 240 / TEMPO;
// The pattern of each bar, and its root
const LINE = [[1, 36], [1, 36], [1, 36], [1, 36], [2, 36], [2, 36], [3, 41], [3, 41], [1, 36], [1, 39], [4, 36], [4, 36], [1, 36], [1, 36], [3, 36], [1, 36]];
// A knob, and where it is at the start of some bars: between two of them it turns
const HANDS = {
  Cutoff: [[0, 330], [4, 900], [6, 420], [8, 700], [12, 2200], [13, 2200], [15, 600], [16, 380]],
  Resonance: [[0, 45], [4, 78], [8, 70], [11, 92], [14, 88], [16, 60]],
  "Env Mod": [[0, 25], [4, 45], [8, 30], [12, 72], [14, 60], [16, 35]],
  Decay: [[0, 300], [4, 300], [8, 900], [10, 260], [13, 1200], [16, 500]],
  Accent: [[0, 40], [8, 65], [12, 90], [16, 60]],
};
const FIXED = { Waveform: 0, Volume: -13, Slide: 60, Attack: 0, Tempo: TEMPO, "Filter Mode": 15, "Accent Decay": 200, "Amp Decay": 1230, "Amp Release": 1, "Amp Sustain": -60, Tuning: 440, Bend: 0 };

export function demo() {
  const events = Object.entries(FIXED).map(([name, value]) => [0, "change", name, value]);
  LINE.forEach(([pattern, root], bar) => {
    // Chosen in the bar before, a pattern starts with its bar
    const t = Math.max(0, (bar - 0.5) * BAR);
    if (bar === 0 || pattern !== LINE[bar - 1][0]) events.push([t, "change", "Pattern", pattern]);
    events.push([Math.max(0, bar * BAR - 0.03), "change", "Root", root]);
  });
  events.push([0, "change", "Run", 1], [0, "change", "Sequencer", 2], [8 * BAR, "change", "Waveform", 1], [12 * BAR, "change", "Waveform", 0]);
  for (const [name, places] of Object.entries(HANDS)) {
    places.slice(1).forEach(([end, to], i) => {
      const [start, from] = places[i], log = to > 0 && (name === "Cutoff" || name === "Decay");
      for (let t = start; t < end; t += 1 / 16) {
        const x = (t - start) / (end - start);
        if (from !== to || t === start) events.push([t * BAR, "change", name, Math.round(10 * (log ? from * (to / from) ** x : from + (to - from) * x)) / 10]);
      }
    });
  }
  // The last note rings alone
  events.push([16 * BAR, "change", "Sequencer", 0], [16 * BAR, "noteOn", 24, 110], [16 * BAR + 1.2, "noteOff", 24], [16 * BAR + 1.6, "change", "Pattern", 1]);
  return events.sort((a, b) => a[0] - b[0]);
}
