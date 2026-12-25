// AudioWorklet of the page: AcidEngine in the audio thread.
import { AcidEngine } from "./acid-engine.js";

registerProcessor("acid", class extends AudioWorkletProcessor {
  constructor({ processorOptions: { compiled } }) {
    super();
    this.acid = new AcidEngine(compiled, sampleRate);
    this.wait = 0;
    this.score = null;
    this.port.onmessage = ({ data }) => {
      for (const [name, ...args] of data) {
        if (name === "demo") this.score = args[0] && { events: args[0], next: 0, time: 0 };
        else this.acid[name](...args);
      }
    };
  }
  process(_, [out]) {
    const n = out[0].length, s = this.score, { acid } = this;
    if (s) {                                   // [time, name of a method, its arguments...], sorted
      while (s.next < s.events.length && s.events[s.next][0] <= s.time) {
        const [, name, ...args] = s.events[s.next];
        acid[name](...args);
        s.next += 1;
      }
      s.time += n / sampleRate;
      if (s.next === s.events.length) this.score = null;
    }
    acid.render(out[0], out[1] ?? out[0], n);
    if ((this.wait -= n) <= 0) {
      this.wait += sampleRate / 45;
      this.port.postMessage({ held: acid.held, step: acid.step(), playing: acid.playing, opening: acid.read("Opening"), peak: acid.peak, demo: this.score !== null,
        changes: [...acid.changed].map((name) => [name, acid.values[name]]) });
      acid.peak = 0;
      acid.changed.clear();
    }
    return true;
  }
});
