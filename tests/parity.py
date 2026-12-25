#!/usr/bin/env python3
"""The port against the JSFX, sample by sample: dsp/acid.dsp rendered by faustprobe, the JSFX by tests/render_jsfx.cpp.

  python3 tests/parity.py RENDER_JSFX AcidReign.jsfx COPY.jsfx

The keyboard, and the patterns that a host starts, are compared with the original itself; the other ways to start a pattern with the copy of
scripts/tap_jsfx.py, that starts it as the original goes on. Each case has a bound in dB below the sound.
"""
import os
import re
import subprocess
import sys
import tempfile
import threading
from concurrent.futures import ThreadPoolExecutor

import numpy as np

RENDER, ORIGINAL, COPY = sys.argv[1:]
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
PROBE = os.environ.get('FAUSTPROBE', 'faustprobe')
BOUND = -110

# The sliders of the JSFX, by the names of dsp/acid.dsp
SLIDERS = {name: i + 1 for i, name in enumerate(('Waveform', 'Tuning', 'Cutoff', 'Resonance', 'Env Mod', 'Decay', 'Accent', 'Volume', 'Filter Mode', 'Slide',
                                                 'Attack', 'Accent Decay', 'Amp Decay', 'Amp Release', 'Amp Sustain', 'Sequencer', 'Pattern', 'Root'))}
FIRST = {'Waveform': 0.85, 'Filter Mode': 15}   # for the first one, the port has the nearest number in single precision
SETUP = ('Filter Mode', 'Slide', 'Attack', 'Accent Decay', 'Amp Decay', 'Amp Release', 'Amp Sustain')
SEQUENCER = ('Sequencer', 'Root', 'Tempo', 'Length', 'Run', 'Position')

SOURCE = open(ORIGINAL, encoding='utf-8').read()
PATTERNS = [p.split() for p in re.findall(r'^set_pattern\(\d+, "(.*)"\);', SOURCE, re.M)]


def path(name):
    group = 'Setup' if name in SETUP else 'Sequencer' if name in SEQUENCER else 'Sound'
    return f'{group}/{name}'.replace(' ', '_')


def steps(pattern):
    """The controls of the steps of one of the four patterns of the original."""
    for i, s in enumerate(PATTERNS[pattern]):
        note = 'cCdDefFgGaAb'.find(s[0])
        for name, value in (('On', note >= 0), ('Note', max(0, note)), ('Octave', int(s[1]) - 2), ('Accent', s[2] == 'A'), ('Slide', s[3] == 'S')):
            yield f'Steps/{name}/{name}_{i + 1}={int(value)}'


def jsfx(path, notes, knobs, frames, rate, transport):
    out = os.path.join(TMP, f'j{threading.get_ident()}.f64')
    args = [f'slider={SLIDERS[k]}:{v}' for k, v in {**FIRST, **knobs}.items() if k != 'Tempo'] + [f'bpm={knobs.get("Tempo", 120)}']
    if transport:
        args.append(f'play={knobs.get("Tempo", 120)}:{transport[1]}@{transport[0]}')
    args += [f'{at}:{144 if v else 128}:{note}:{v}' for at, note, v in notes]
    subprocess.run([RENDER, path, out, str(rate), str(frames), *args], check=True)
    return np.fromfile(out).reshape(-1, 2)[:, 0]


def keyboard(notes, sequencer):
    """What a host does of the notes: the last one that is held plays; one that finds no other is struck."""
    held, gate = [], 0
    for at, note, v in notes:
        if v:
            if not held or sequencer == 1:
                gate = 2 if gate == 1 else 1
                yield at, 'gate', gate
            held.insert(0, note)
            yield at, 'key', note
            yield at, 'accented', int(v >= 100)
        else:
            held.remove(note)
            yield at, *(('key', held[0]) if held else ('gate', 0))


def port(notes, knobs, frames, rate, transport):
    out = os.path.join(TMP, f'p{threading.get_ident()}.npy')
    knobs = {**FIRST, **knobs}
    pattern = knobs.pop('Pattern', 0)
    args = [a for k, v in knobs.items() for a in ('--set', f'{path(k)}={v}')] + [a for s in steps(pattern) for a in ('--set', s)]
    events = {}                            # the last one of a frame is the one that is heard
    for at, name, v in keyboard(notes, knobs.get('Sequencer', 0)):
        events[at, name] = v
    args += [a for (at, name), v in events.items() for a in ('--at', f'{at}', f'Keyboard/{name}={v}')]
    if transport:
        args += ['--set', f'Sequencer/Position={transport[1] * 4}', '--at', str(transport[0]), 'Sequencer/Run=1']
    r = subprocess.run([PROBE, '--double', '-I', os.path.join(ROOT, 'dsp'), '--sr', str(rate), '-n', str(frames), '--in', 'zero', '--quiet', '--out', out, *args,
                        os.path.join(ROOT, 'dsp', 'acid.dsp')], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(r.stderr[:2000])
    return np.load(out)[:, 0]


# at (seconds), note, velocity (0 for the end of the note)
LINE = [(.05, 36, 80), (.25, 36, 0), (.35, 48, 120), (.45, 43, 90), (.55, 48, 0), (.7, 43, 0), (.75, 31, 127), (.9, 31, 0), (.9, 34, 127), (1.05, 36, 110), (1.2, 36, 0),
        (1.3, 34, 0), (1.6, 60, 60), (1.8, 60, 0)]
HELD = [(.05, 36, 100), (2.4, 36, 0)]
LOUD = {'Resonance': 95, 'Env Mod': 80, 'Accent': 100, 'Cutoff': 400}
KEYS, RUN = {'Sequencer': 1}, {'Sequencer': 2}
# name: notes, knobs, and the frame and the beat where the host starts
CASES = {
    'a line, as it opens': (LINE, {}),
    'a line, at 44100 Hz': (LINE, {}),
    'a line, at 96000 Hz': (LINE, {}),
    'a line, resonance and accent': (LINE, LOUD),
    'a line, a saw': (LINE, {'Waveform': 0, **LOUD}),
    'a line, a square': (LINE, {'Waveform': 1}),
    'low notes': ([(.05, 12, 80), (.4, 12, 0), (.5, 19, 80), (1., 24, 110), (1.5, 24, 0), (1.6, 19, 0)], {'Cutoff': 2000}),
    'high notes': ([(.05, 72, 80), (.4, 72, 0), (.5, 84, 110), (1., 96, 110), (1.5, 96, 0), (1.6, 84, 0)], {'Cutoff': 2394}),
    'tuning, slide, attack': (LINE, {'Tuning': 452.3, 'Slide': 180, 'Attack': 12, 'Env Mod': 70}),
    'no slide': (LINE, {'Slide': 0}),
    'the decays': (LINE, {'Decay': 1700, 'Accent Decay': 900, 'Amp Decay': 90, 'Env Mod': 60}),
    'the release and the sustain': (LINE, {'Amp Release': 80, 'Amp Sustain': -9, 'Amp Decay': 200}),
    'cutoff at its bounds': (LINE, {'Cutoff': 314, 'Env Mod': 100, 'Resonance': 100}),
    **{f'filter mode {m}': (LINE, {'Filter Mode': m, 'Resonance': 70, 'Env Mod': 50}) for m in range(15)},
    **{f'host, pattern {p + 1}': ([], {**RUN, 'Pattern': p, 'Tempo': t, 'Volume': 0, **LOUD}, (.1, b)) for p, (t, b) in enumerate(((120, 0), (133.7, 0), (97, 1), (151, 2)))},
    'copy, a host inside a step: its notes': ([], {**RUN, 'Pattern': 2, 'Tempo': 97, 'Root': 40}, (.1, 1.3)),
    'copy, a key transposes': ([(.4, 43, 100), (1.3, 43, 0)], {**RUN, 'Root': 33}, (.1, 0)),
    'copy, keys, as it opens': (HELD, KEYS),
    'copy, keys, at 44100 Hz': (HELD, {**KEYS, 'Pattern': 1, 'Tempo': 128.5, **LOUD}),
    'copy, keys, pattern 3': (HELD, {**KEYS, 'Pattern': 2, 'Tempo': 140, **LOUD}),
    'copy, keys, one after the other': ([(.05, 36, 90), (.8, 36, 0), (.8, 41, 90), (1.4, 41, 0), (1.6, 29, 90), (2.2, 29, 0)], {**KEYS, 'Pattern': 3, 'Tempo': 125}),
}


def case(item):
    name, (notes, knobs, *transport) = item
    rate = next((r for r in (44100, 96000) if str(r) in name), 48000)
    f = lambda t: int(t * rate) // 64 * 64
    notes, frames = [(f(t), n, v) for t, n, v in notes], f(2.5)
    transport = (f(transport[0][0]), transport[0][1]) if transport else None
    x = jsfx(COPY if name.startswith('copy') else ORIGINAL, notes, knobs, frames, rate, transport)
    y = port(notes, knobs, frames, rate, transport)
    level = lambda a: np.sqrt(np.mean(a ** 2))
    if name.endswith('its notes'):         # the phase of the oscillator is free: only the times of the notes
        starts = [np.flatnonzero(np.diff((np.abs(a[:len(a) // 960 * 960]).reshape(-1, 960).max(1) > .01).astype(int)) > 0) for a in (x, y)]
        good = len(starts[0]) == len(starts[1]) > 5 and not np.any(starts[0] - starts[1])
        return good, -999, f'{name:32s} {len(starts[0])} and {len(starts[1])}, at the same times' if good else f'{name}: {starts}'
    sound, db = level(x), 20 * np.log10(level(y - x) / level(x) + 1e-30)
    away = np.flatnonzero(np.abs(y - x) > 1e-4)
    if os.environ.get('SAVE'):
        np.save(os.path.join(os.environ['SAVE'], re.sub(r'\W+', '_', name) + '.npy'), np.stack([x, y]))
    return db < BOUND and sound > 1e-3, db, f'{name:32s} {db:7.1f} dB' + (f', first away at {away[0] / rate:.4f} s' if db > BOUND and len(away) else '')


def guarded(item):
    try:
        return case(item)
    except Exception as e:
        return False, 0, f'{item[0]}: {e}'


with tempfile.TemporaryDirectory() as TMP, ThreadPoolExecutor(int(os.environ.get('JOBS', 6))) as pool:
    chosen = os.environ.get('CASES', '')      # a part of the names of the cases to run
    results = list(pool.map(guarded, [c for c in CASES.items() if chosen in c[0]]))
for ok, _, line in results:
    print('ok  ' if ok else 'FAIL', line)
bad = sum(not ok for ok, _, _ in results)
print(f'{len(results)} cases, {bad} failed; the worst: {max(db for _, db, _ in results):.1f} dB')
sys.exit(bool(bad))
