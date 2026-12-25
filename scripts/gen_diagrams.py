#!/usr/bin/env python3
"""The diagrams of the documentation of acid.lib, docs/images/acid-{model,voice,filter,sequencer,library}.svg, in the style of
those of faust-tonewheel. `make diagrams` writes them. The curves are the ones of the library, computed by faustprobe."""
import math
import os
import re
import subprocess
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / 'docs/images'
LIGHT = dict(page='#ffffff', edge='#d0d7de', ink='#24292f', quiet='#57606a', key='#5f7a00', box='#ffffff', line='#6e7781',
             b1='#fdf0e2', b2='#e2f3f0', b3='#e6eff9', b4='#f0ebf7', steel='#9aa5af', brass='#f08a55', felt='#c9b8a2', glow='#d8ee8c')
DARK = dict(page='#0d1117', edge='#30363d', ink='#e6edf3', quiet='#9da7b1', key='#cdf03a', box='#161b22', line='#6e7681',
            b1='#33241a', b2='#12302c', b3='#172536', b4='#271f36', steel='#8c96a0', brass='#ff7a3d', felt='#8a7965', glow='#4c5c10')


def style():
    def colors(c):
        return f'''
    .page {{ fill: {c['page']}; stroke: {c['edge']} }}
    text {{ fill: {c['ink']} }}
    .quiet, .rate, .l, .f {{ fill: {c['quiet']} }}
    .k {{ fill: {c['key']} }}
    .b1 {{ fill: {c['b1']} }} .b2 {{ fill: {c['b2']} }} .b3 {{ fill: {c['b3']} }} .b4 {{ fill: {c['b4']} }}
    .box {{ fill: {c['box']}; stroke: {c['line']} }}
    .key {{ stroke: {c['ink']} }}
    .s, .w, .o {{ stroke: {c['ink']} }}
    .c, .cell {{ stroke: {c['key']} }}
    .thin {{ stroke: {c['quiet']} }}
    .is {{ fill: {c['ink']} }} .ic {{ fill: {c['key']} }}
    .steel {{ fill: {c['steel']}; stroke: {c['ink']} }} .brass {{ fill: {c['brass']}; stroke: {c['ink']} }}
    .felt {{ fill: {c['felt']}; stroke: {c['ink']} }} .ghost {{ stroke: {c['key']} }} .glow {{ fill: {c['glow']} }}
    .on {{ fill: #24292f; font-weight: bold }} .halo {{ stroke: {c['page']} }}'''
    return f'''  <style>
    text {{ font-size: 13px }}
    .bt {{ font-size: 16px; font-weight: bold }}
    .t {{ font-size: 14.5px; font-weight: bold }}
    .rate {{ font-style: italic }}
    .l {{ font-size: 12px }}
    .k, .f {{ font-family: Menlo, Consolas, monospace; font-size: 11.5px }}
    .k {{ font-weight: bold }}
    .box {{ stroke-width: 1.2 }}
    .halo {{ stroke-width: 4; paint-order: stroke }}
    .key {{ stroke-width: 2.2 }}
    .s {{ fill: none; stroke-width: 1.8 }}
    .w, .cell, .o {{ fill: none; stroke-width: 1.7; stroke-linejoin: round; stroke-linecap: round }}
    .o {{ stroke-width: 2.8 }}
    .c {{ fill: none; stroke-width: 1.6; stroke-dasharray: 5 4 }}
    .thin {{ fill: none; stroke-width: 1 }}
    .steel, .brass, .felt {{ stroke-width: 1.2 }}
    .ghost {{ fill: none; stroke-width: 1.4; stroke-dasharray: 5 4 }}{colors(LIGHT)}
    @media (prefers-color-scheme: dark) {{{colors(DARK)}
    }}
  </style>
  <defs>
    <marker id="s" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto-start-reverse"><path d="M0 0 L10 5 L0 10 z" class="is"/></marker>
    <marker id="c" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="9" markerHeight="9" markerUnits="userSpaceOnUse" orient="auto-start-reverse"><path d="M0 0 L10 5 L0 10 z" class="ic"/></marker>
  </defs>'''


class Drawing:
    def __init__(self, height, title, desc):
        self.out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 {height}" font-family="Helvetica, Arial, sans-serif" '
                    'role="img" aria-labelledby="title desc">', f'  <title id="title">{title}</title>', f'  <desc id="desc">{desc}</desc>', style(),
                    f'  <rect x="0.5" y="0.5" width="999" height="{height - 1}" rx="12" class="page"/>']
        self.head, self.bands = len(self.out), []   # the bands are drawn first, under the arrows

    def add(self, s):
        self.out.append('  ' + s)

    def text(self, x, y, s, cls='', anchor='middle'):
        self.add(f'<text x="{x}" y="{y}" class="{cls}" text-anchor="{anchor}">{escape(s)}</text>')

    def band(self, y, h, n, title, rate=''):
        self.bands.append(f'  <rect x="10" y="{y}" width="980" height="{h}" rx="10" class="b{n}"/>')
        self.text(34, y + 24, title, 'bt', 'start')
        if rate:
            self.text(974, y + 24, rate, 'rate', 'end')

    def box(self, x, y, w, h, title, *lines, key=False):
        """A line is plain text, k:fields or f:names of the library."""
        self.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" class="box{" key" if key else ""}"/>')
        at = y + h / 2 - (len(lines) * 17) / 2 + 5
        self.text(x + w / 2, at, title, 't')
        for i, line in enumerate(lines):
            m = re.match(r'([kf]):(.*)', line)
            self.text(x + w / 2, at + 18 + 17 * i, m[2] if m else line, m[1] if m else 'd')

    def path(self, d, cls, marker=''):
        self.add(f'<path d="{d}" class="{cls}"{marker}/>')

    def arrow(self, *points, kind='s', head=True):
        self.path('M' + ' L'.join(f'{x} {y}' for x, y in points), kind, f' marker-end="url(#{kind})"' if head else '')

    def dot(self, x, y, cls='is'):
        self.add(f'<circle cx="{x}" cy="{y}" r="3.2" class="{cls}"/>')

    def legend(self, y, *items):
        x = 34
        for kind, name, meaning in items:
            if kind in 'sc':
                self.arrow((x, y - 4), (x + 36, y - 4), kind=kind)
                x += 44
            else:
                self.text(x, y, name, kind, 'start')
                x += round(len(name) * 7 + 9)
            self.text(x, y, meaning, 'd', 'start')
            x += round(len(meaning) * 6.4 + 26)

    def save(self, name):
        (DOCS / name).write_text('\n'.join(self.out[:self.head] + self.bands + self.out[self.head:]) + '\n</svg>\n', encoding='utf-8')


def curves(frames, *expressions, every=1):
    """The values of expressions of the library, one list for each output."""
    command = [os.environ.get('FAUSTPROBE', 'faustprobe'), '--double', '-I', str(ROOT / 'dsp'), '--sr', '48000', '--in', 'zero', '-n', str(frames), '--every', str(every)]
    for e in expressions:
        command += ['--eval', e]
    done = subprocess.run(command + [str(ROOT / 'dsp/acid.lib')], capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stderr)
    rows = [[float(x) for x in line.split(',')[1:]] for line in done.stdout.splitlines() if re.match(r'\d+,', line)]
    return [list(c) for c in zip(*rows)]


def plot(points, x, y):
    return 'M' + ' L'.join(f'{x(a):.1f} {y(b):.1f}' for a, b in points)


def response(expressions, points=240, low=20, high=20000):
    """The level of filters in dB, and the frequencies."""
    command = [os.environ.get('FAUSTPROBE', 'faustprobe'), '--double', '-I', str(ROOT / 'dsp'), '--sr', '48000', '-n', '24000', '--freqresp', f'{points}:{low}:{high}']
    for e in expressions:
        command += ['--eval', e]
    done = subprocess.run(command + [str(ROOT / 'dsp/acid.lib')], capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(done.stderr)
    rows = [[float(x) for x in line.split(',')] for line in done.stdout.splitlines() if re.match(r'\d+\.?\d*,', line)]
    return [r[0] for r in rows], [[r[1 + 2 * i] for r in rows] for i in range(len(expressions))]


def model():
    d = Drawing(850, 'The structure of the instrument of acid.lib',
                'The sequencer reads its steps, or somebody plays a keyboard: both give a key, an accent, a gate and a strike. They move the pitch, the envelope of the '
                'filter, the accents and the level. An oscillator goes through a high pass, the filter and a decimation, four times in a sample, then through an all pass, '
                'a high pass, a notch and the level.')
    d.band(10, 150, 1, 'Which note', 'sequencer.play')
    d.box(34, 46, 190, 98, 'Clock', 'counts the time of a step,', 'or follows a host', 'k:tempo')
    d.box(272, 46, 200, 98, 'Steps', 'sixteen, each one with', 'k:on, note, octave', 'k:accent, slide', key=True)
    d.box(520, 46, 200, 98, 'Hold', 'until the end of the note,', 'or tied to the next one', 'k:length')
    d.box(778, 46, 196, 98, 'Keyboard', 'or MIDI: a key that is hit', 'while another is down slides')
    d.arrow((224, 95), (272, 95), kind='c')
    d.arrow((472, 95), (520, 95), kind='c')
    d.text(749, 100, 'or', 't')
    d.band(200, 158, 2, 'What moves', 'voice.sound')
    d.arrow((620, 144), (620, 180), (194, 180), (194, 236), kind='c')
    for x in (377, 620):
        d.arrow((x, 180), (x, 236), kind='c')
        d.dot(x, 180, 'ic')
    d.arrow((876, 144), (876, 236), kind='c')
    d.arrow((620, 180), (876, 180), kind='c', head=False)
    d.dot(876, 180, 'ic')
    d.text(202, 174, 'key, accented, gate, strike', 'k', 'start')
    d.box(34, 236, 190, 104, 'Pitch', 'glides to a note', 'that is not struck', 'k:slide, tuning, bend')
    d.box(272, 236, 210, 104, 'Envelope of the filter', 'shorter on an accent', 'k:decay, accentDecay', 'k:envelope, attack', key=True)
    d.box(520, 236, 200, 104, 'Accents', 'several in a row', 'add up', 'k:accent', key=True)
    d.box(778, 236, 196, 104, 'Level', 'an accent makes it louder', 'k:ampDecay, ampSustain', 'k:ampRelease')
    d.band(392, 214, 3, 'The sound', 'four times in a sample')
    d.box(34, 432, 190, 104, 'Oscillator', 'a saw, a square,', 'or between the two', 'k:shape', 'f:oscillator', key=True)
    d.box(272, 448, 110, 72, 'High pass', '44 Hz')
    d.box(430, 432, 290, 104, 'Filter', 'four poles that load each other', 'k:cutoff, resonance, mode', 'f:filter', key=True)
    d.box(515, 552, 120, 44, 'High pass', '150 Hz')
    d.box(778, 432, 196, 104, 'Decimation', 'twelve poles, that leave', 'nothing over the half of', 'the sampling rate')
    d.arrow((129, 340), (129, 432), kind='c')
    d.arrow((450, 340), (450, 432), kind='c')
    d.arrow((620, 340), (620, 432), kind='c')
    d.text(440, 384, 'how far it opens, show', 'l', 'end')
    for a, b in ((224, 272), (382, 430), (720, 778)):
        d.arrow((a, 484), (b, 484))
    d.arrow((744, 484), (744, 574), (635, 574))
    d.dot(744, 484)
    d.arrow((515, 574), (406, 574), (406, 490))
    d.text(650, 592, 'the resonance', 'l', 'start')
    d.arrow((876, 536), (876, 624), (21, 624), (21, 722), (34, 722))
    d.band(656, 126, 4, 'The output', 'once in a sample')
    d.box(34, 690, 150, 64, 'All pass', '14 Hz')
    d.box(222, 690, 150, 64, 'High pass', '24 Hz')
    d.box(410, 690, 150, 64, 'Notch', '7.5 Hz')
    d.box(620, 690, 130, 64, 'Level', 'keeps from clicking')
    d.box(788, 690, 110, 64, 'Volume', 'k:volume')
    for a, b in ((184, 222), (372, 410), (560, 620), (750, 788), (898, 932)):
        d.arrow((a, 722), (b, 722))
    d.text(938, 727, 'out', 't', 'start')
    d.arrow((974, 288), (983, 288), (983, 642), (685, 642), (685, 690), kind='c')
    d.legend(822, ('k', 'cutoff', 'field of voice or of sequencer'), ('f', 'filter', 'function of the library'), ('s', '', 'sound'), ('c', '', 'what moves it'))
    d.save('acid-model.svg')


def voice():
    step, notes = 12000, 4.4
    s = f'int(ba.time / {step})'
    played = f'({s} < 4)'
    accented = f'(({s} == 1) | ({s} == 2))'
    gate = f'({played} & (((ba.time % {step}) < {step // 2}) | ({s} == 2)))'
    strike = f'(({s} < 3) & ((ba.time % {step}) == 0))'
    knobs = 'cutoff = 500; envelope = 0.4; accent = 0.8; decay = 500; volume = 1;'
    sound = curves(int(notes * step), f'voice[{knobs}].sound(36 + 12 * ({s} >= 3), {accented}, {gate}, {strike})')[0]
    # The bargraph has the value of the end of each block
    command = [os.environ.get('FAUSTPROBE', 'faustprobe'), '--double', '-I', str(ROOT / 'dsp'), '--sr', '48000', '--in', 'zero', '-n', str(int(notes * step)), '--block', '48', '--every', '48', '--bargraphs',
               '--eval', f'voice[{knobs} show(x) = x : hbargraph("opening", 0, 20000);].sound(36 + 12 * ({s} >= 3), {accented}, {gate}, {strike})', str(ROOT / 'dsp/acid.lib')]
    done = subprocess.run(command, capture_output=True, text=True, check=True).stdout
    opening = [float(line.split(',')[2]) for line in done.splitlines() if re.match(r'\d+,', line)]
    d = Drawing(620, 'Four notes of the voice of acid.lib',
                'The first note is plain, the two next ones are accented, the last one slides to the octave. Under them: the gate, the pitch that glides, how far the filter '
                'opens, that goes higher at each accent, and the sound.')
    x0, x1 = 130, 966
    X = lambda t: x0 + t / notes / step * (x1 - x0)
    d.text(34, 34, 'Four notes', 'bt', 'start')
    d.text(140, 34, 'each one a quarter of a second after the other', 'd', 'start')
    for i, (name, more) in enumerate((('a plain note', 'strike'), ('an accent', 'accented, strike'), ('another one', 'accented, strike'), ('a slide', 'no strike'))):
        d.bands.append(f'  <rect x="{X(i * step):.1f}" y="52" width="{X(step) - x0 - 3:.1f}" height="542" rx="8" class="b{(1, 4, 4, 2)[i]}"/>')
        d.text(round(X((i + .5) * step), 1), 72, name, 't')
        d.text(round(X((i + .5) * step), 1), 89, more, 'k')
    for y, h, name, unit in ((104, 46, 'gate', ''), (166, 82, 'pitch', 'in Hz'), (264, 152, 'filter', 'in Hz'), (432, 150, 'sound', '')):
        d.path(f'M{x0} {y + h} H{x1}', 'thin', ' opacity="0.6"')
        d.text(34, y + h / 2, name, 't', 'start')
        if unit:
            d.text(34, y + h / 2 + 16, unit, 'l', 'start')
    held = [t for i in range(4) for t in ((i * step, 0), (i * step, 1), (i * step + (step if i == 2 else step // 2), 1), (i * step + (step if i == 2 else step // 2), 0))]
    held = [p for p in held if p != (3 * step, 0)]
    d.path(plot([(0, 0)] + held + [(notes * step, 0)], X, lambda v: 150 - 38 * v), 's')
    for i in range(3):
        d.path(f'M{X(i * step) + 1:.1f} 150 V104', 'o')
    low, high, pole = 440 * 2 ** (-33 / 12), 440 * 2 ** (-21 / 12), math.exp(-1 / (0.06 * 48000))
    P = lambda f: 240 - (f / low - 1) * 62
    d.path(plot([(0, low), (3 * step, low)] + [(3 * step + t, high + (low - high) * pole ** t) for t in range(0, int((notes - 3) * step), 120)], X, P), 'cell')
    d.text(x0 - 8, round(P(low) + 4, 1), f'{low:.0f}', 'l', 'end')
    d.text(x0 - 8, round(P(high) + 4, 1), f'{high:.0f}', 'l', 'end')
    d.text(round(X(3 * step) + 66, 1), 224, 'slide', 'k', 'start')
    O = lambda f: 416 - math.log(f / 250) / math.log(16) * 146
    for f in (500, 1000, 2000, 4000):
        d.path(f'M{x0} {O(f):.1f} H{x1}', 'thin', ' opacity="0.3"')
        d.text(x0 - 8, round(O(f) + 4, 1), str(f), 'l', 'end')
    d.path(plot([(48 * (i + 1), f) for i, f in enumerate(opening)], X, O), 'o')
    d.text(round(X(step * .3), 1), round(O(opening[70]) - 14, 1), 'decay', 'k', 'start')
    d.text(round(X(step * 1.42), 1), round(O(opening[250 + 100]) - 14, 1), 'accentDecay', 'k', 'start')
    top = max(map(abs, sound))
    S = lambda v: 507 - v / top * 72
    wide = 72
    columns = [(t, sound[t:t + wide]) for t in range(0, len(sound), wide)]
    d.add('<path d="' + ' '.join(f'M{X(t):.1f} {S(max(c)):.1f} V{S(min(c)) + .5:.1f}' for t, c in columns) + '" class="cell"/>')
    for i in range(5):
        d.text(round(X(i * step), 1), 612, f'{i * .25:g} s' if i else '0', 'l')
    d.save('acid-voice.svg')


def filters():
    d = Drawing(700, 'The filter of acid.lib',
                'At the top: four poles that load each other, with a high pass of 150 Hz in the feedback, and their response for three resonances and for three cutoffs. At '
                'the bottom, the responses of the fourteen other modes.')
    d.text(34, 34, 'The filter of the instrument', 'bt', 'start')
    d.text(268, 34, 'four poles that load each other: each one is slowed by the next', 'd', 'start')
    d.arrow((34, 104), (66, 104))
    d.add('<circle cx="78" cy="104" r="12" class="box"/>')
    d.text(78, 109, '+', 't')
    d.arrow((90, 104), (126, 104))
    for i in range(4):
        x = 126 + 76 * i
        d.box(x, 78, 50, 52, 'pole', str(i + 1), key=True)
        if i < 3:
            d.arrow((x + 50, 94), (x + 76, 94))
            d.arrow((x + 76, 116), (x + 50, 116), kind='c')
    d.arrow((404, 104), (462, 104))
    d.dot(434, 104)
    d.box(184, 168, 176, 50, 'High pass, 150 Hz', 'k:resonance')
    d.arrow((434, 104), (434, 193), (360, 193))
    d.arrow((184, 193), (78, 193), (78, 116))
    d.text(66, 134, '\u2212', 't', 'end')
    d.text(34, 246, 'The bass does not go round the loop: the resonance thins it less than in a', 'd', 'start')
    d.text(34, 263, 'plain ladder. The loop runs four times in a sample, and its gain is a', 'd', 'start')
    d.text(34, 280, 'polynomial of the cutoff, as in the original.', 'd', 'start')

    def frame(x, y, w, h, title, note, low=-60, high=30):
        X, Y = lambda f: x + math.log(f / 20) / math.log(1000) * w, lambda v: y + (high - v) / (high - low) * h
        d.text(x, y - 24, title, 't', 'start')
        d.text(x, y - 8, note, 'l', 'start')
        d.add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" class="box"/>')
        d.path(' '.join(f'M{X(f):.1f} {y} v{h}' for f in (100, 1000, 10000)) + ' ' + ' '.join(f'M{x} {Y(v):.1f} h{w}' for v in range(low + 20, high, 20)), 'thin', ' opacity="0.35"')
        for f, name in ((100, '100'), (1000, '1 kHz'), (10000, '10 kHz')):
            d.text(round(X(f), 1), y + h + 15, name, 'l')
        for v in range(low + 20, high, 20):
            d.text(x - 5, round(Y(v) + 4, 1), str(v).replace('-', '\u2212'), 'l', 'end')
        return X, Y

    def draw(X, Y, expressions, classes, low=-60):
        f, levels = response(expressions)
        for level, cls in zip(levels, classes):
            d.path(plot([(a, b) for a, b in zip(f, level) if b >= low], X, Y), cls)

    three = ('thin', 's', 'cell')
    X, Y = frame(524, 86, 200, 176, 'Resonance: 0, 0.5, 1', 'cutoff at 1 kHz, in dB')
    draw(X, Y, [f'filter(15, 1000, {r})' for r in (0, .5, 1)], three)
    X, Y = frame(772, 86, 200, 176, 'Cutoff: 300, 800, 2400 Hz', 'resonance 0.8')
    draw(X, Y, [f'filter(15, {c}, 0.8)' for c in (300, 800, 2400)], three)
    d.bands.append('  <rect x="10" y="312" width="980" height="378" rx="10" class="b3"/>')
    d.text(34, 340, 'The other modes', 'bt', 'start')
    d.text(178, 340, 'poles one after the other, that saturate, at three times the cutoff. Here for a weak sound: 1 kHz, resonance 0.3', 'd', 'start')
    four = ('thin', 's', 'ghost', 'cell')
    names = {1: '6 dB per octave', 2: '12', 3: '18', 4: '24', 5: '6 dB per octave', 6: '12', 7: '18', 8: '24', 9: '12/12', 10: '6/18', 11: '18/6', 12: '6/12', 13: '12/6', 14: '6/6'}
    for i, (title, modes, classes) in enumerate((('Low pass', range(1, 5), four), ('High pass', range(5, 9), four), ('Band pass', range(9, 15), ('cell', 'ghost', 's', 'thin', 'o', 'c')))):
        X, Y = frame(66 + 320 * i, 396, 262, 200, title, 'in dB', low=-70, high=20)
        draw(X, Y, [f'*(1e-7) : filter({m}, 1000, 0.3) : *(1e7)' for m in modes], classes, low=-70)
        for j, (m, cls) in enumerate(zip(modes, classes)):
            x, y = 66 + 320 * i + (j % 3) * 92, 634 + 20 * (j // 3)
            d.path(f'M{x} {y} h20', cls)
            d.text(x + 25, y + 4, f'{m}: {names[m].replace(" dB per octave", " dB/oct")}', 'l', 'start')
    d.save('acid-filter.svg')


def sequencer():
    on, note, octave, accent, slide = (1, 1, 1, 0, 1, 1, 1, 1), (0, 0, 3, 0, 7, 0, 10, 5), (0, 0, 0, 0, 0, 1, 0, 0), (1, 0, 0, 0, 1, 0, 0, 1), (0, 1, 0, 0, 0, 1, 1, 0)
    pick = lambda name, values: f'{name}(s) = ({", ".join(map(str, values))}) : ba.selectn(8, s % 8);'
    line = 'sequencer[' + ' '.join(pick(*x) for x in (('on', on), ('note', note), ('octave', octave), ('accent', accent), ('slide', slide))) + ']'
    step = 6000
    key, accented, gate, strike = curves(8 * step, f'{line}.play(36, 1, 0, 0)')
    d = Drawing(560, 'Eight steps of the sequencer of acid.lib, and the signals that it makes',
                'At the top the steps: their notes, their octaves, their accents and their slides. At the bottom the key, the accent, the gate and the strike that the voice gets. '
                'A step that slides holds its note until the next one, that is not struck.')
    x0, x1 = 130, 966
    w = (x1 - x0) / 8
    X = lambda t: x0 + t / step * w
    d.text(34, 34, 'Eight steps', 'bt', 'start')
    d.text(140, 34, 'the note is in semitones over root', 'd', 'start')
    for s in range(8):
        d.bands.append(f'  <rect x="{x0 + s * w:.1f}" y="52" width="{w - 3:.1f}" height="494" rx="6" class="b{1 if s % 4 else 4}"/>')
        d.text(round(x0 + (s + .5) * w, 1), 72, f's = {s}', 'k')
    N = lambda n: 200 - n * 9.2
    d.path(' '.join(f'M{x0} {N(n):.1f} H{x1}' for n in range(13)), 'thin', ' opacity="0.25"')
    for n in (0, 7, 12):
        d.text(x0 - 8, round(N(n) - .5, 1), str(n), 'l', 'end')
    d.text(34, 146, 'note', 't', 'start')
    d.text(34, 162, 'note, octave', 'k', 'start')
    for s in range(8):
        n = note[s] + 12 * octave[s]
        if on[s]:
            d.add(f'<rect x="{x0 + s * w + 3:.1f}" y="{N(n) - 8.7:.1f}" width="{w - 9:.1f}" height="8.7" rx="3" class="{"brass" if accent[s] else "ic"}"/>')
        else:
            d.text(round(x0 + (s + .5) * w, 1), 156, 'on(s) = 0', 'k')
        for i, (flag, letter) in enumerate(((accent[s], 'A'), (slide[s], 'S'))):
            x, y = round(x0 + (s + .5) * w - 20 + 40 * i, 1), 226
            d.add(f'<circle cx="{x}" cy="{y}" r="11" class="{("brass", "glow")[i] if flag else "box"}"/>')
            d.text(x, y + 5, letter, 't' if flag and i else 'on' if flag else 'quiet')
    d.text(34, 230, 'accent, slide', 'k', 'start')

    def edges(values):
        out = [(0, values[0])]
        for t in range(1, len(values)):
            if values[t] != values[t - 1]:
                out += [(t, values[t - 1]), (t, values[t])]
        return out + [(len(values), values[-1])]
    for y, h, name, values, low, high, cls in ((262, 90, 'key', key, 36, 48, 'cell'), (372, 36, 'accented', accented, 0, 1, 's'), (428, 36, 'gate', gate, 0, 1, 'o')):
        d.path(f'M{x0} {y + h} H{x1}', 'thin', ' opacity="0.6"')
        d.text(34, y + h / 2 + 5, name, 't', 'start')
        d.path(plot(edges(values), X, lambda v: y + h - (v - low) / (high - low) * h), cls)
    for k in (36, 48):
        d.text(x0 - 8, 352 - (k - 36) / 12 * 90 + 4, str(k), 'l', 'end')
    d.text(34, 507, 'strike', 't', 'start')
    d.path(f'M{x0} 520 H{x1}', 'thin', ' opacity="0.6"')
    for t, v in enumerate(strike):
        if v:
            d.path(f'M{X(t):.1f} 520 V486', 'o')
    d.path(f'M{X(0) + 2:.1f} 474 H{X(step // 2) - 2:.1f}', 'thin', ' marker-start="url(#s)" marker-end="url(#s)"')
    d.text(round(X(step / 2) + 5, 1), 478, 'length', 'k', 'start')
    d.text(round(X(2.5 * step), 1), 505, 'it slides: no strike', 'l')
    d.text(round(X(6.98 * step), 1), 505, 'two slides in a row', 'l')
    d.text(x0, 540, '15 / tempo seconds for each step', 'l', 'start')
    d.save('acid-sequencer.svg')


def library():
    d = Drawing(560, 'The functions and the files of acid.lib',
                'The page and the plugin run acid.dsp, the synthesizer with its sequencer. voice.dsp is the synthesizer for a MIDI keyboard. They call sequencer.play and '
                'voice.sound, that are made of the same oscillator and filter as the functions that give them alone. The waves and the filters of the decimation are in '
                'acidtables.lib.')
    d.band(10, 176, 1, 'Programs')
    d.box(34, 46, 220, 50, 'Web page', 'f:web/acid-engine.js', key=True)
    d.box(302, 46, 220, 50, 'Plugin', 'f:plugin/AcidHost.h', key=True)
    d.box(754, 46, 220, 50, 'Your own', 'another sound in the filter ...')
    d.box(134, 126, 288, 50, 'acid.dsp', 'the synthesizer and its sequencer')
    d.box(484, 126, 220, 50, 'voice.dsp', 'for a MIDI keyboard')
    d.arrow((194, 96), (194, 126))
    d.arrow((362, 96), (362, 126))
    d.band(214, 94, 2, 'Entry points')
    d.box(34, 246, 200, 50, 'sequencer.play', 'an environment', key=True)
    d.box(302, 246, 200, 50, 'voice.sound', 'an environment', key=True)
    d.box(570, 246, 180, 50, 'oscillator', 'the waves alone')
    d.box(794, 246, 180, 50, 'filter', 'for any sound')
    d.arrow((184, 176), (184, 246))
    d.arrow((362, 176), (362, 246))
    d.arrow((524, 176), (524, 271), (502, 271))
    d.arrow((824, 96), (824, 246))
    d.arrow((824, 200), (680, 200), (680, 246))
    d.dot(824, 200)
    d.band(336, 94, 3, 'Parts')
    d.box(34, 368, 200, 50, 'The clock', 'f:_clock')
    d.box(302, 368, 200, 50, 'The waves', 'f:_oscillator')
    d.box(538, 368, 212, 50, 'The ladder', 'f:_coefficients, _ladder')
    d.box(794, 368, 180, 50, 'The decimation', 'f:_elliptic')
    d.arrow((134, 296), (134, 368))
    d.arrow((362, 296), (362, 368))
    d.arrow((430, 296), (430, 314), (644, 314), (644, 368))
    d.arrow((610, 296), (610, 346), (470, 346), (470, 368))
    d.arrow((834, 296), (834, 346), (700, 346), (700, 368))
    d.arrow((900, 296), (900, 368))
    d.band(458, 66, 4, 'Data')
    d.box(120, 467, 854, 48, 'The two waves, each one ten times, and the filter of the decimation', 'f:acidtables.lib')
    d.arrow((402, 418), (402, 467))
    d.arrow((884, 418), (884, 467))
    d.legend(546, ('s', '', 'calls'))
    d.save('acid-library.svg')


DOCS.mkdir(parents=True, exist_ok=True)
model()
voice()
filters()
sequencer()
library()
