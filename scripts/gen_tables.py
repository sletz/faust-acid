#!/usr/bin/env python3
"""Writes dsp/acidtables.lib: the waves of the oscillator, computed as the original computes them, and its decimation filter.

  python3 scripts/gen_tables.py AcidReign.jsfx > dsp/acidtables.lib

The waves: a saw, and the same one through a hyperbolic tangent, which makes a square that is not symmetrical. Each one ten times, with
less and less partials: the oscillator plays the richest one that has nothing above the Nyquist frequency of its own rate, four times
the one of the program.
The filter: an elliptic low pass of order 12, that the original computes in one block of coefficients up to 308. Here it is six sections
of order 2, the same filter, that also holds in single precision. The coefficients are read in the JSFX. Needs numpy and mpmath.
"""
import re
import sys

import mpmath as mp
import numpy as np

SIZE, MIPS = 2048, 10
text = open(sys.argv[1], encoding='utf-8').read()


def waves():
    i = np.arange(SIZE)
    half = SIZE // 2
    saw = np.where(i < half, i / (half - 1), -1 + (i - half) / half)
    square = np.roll(-np.tanh(np.exp(36.9 * np.log(10) / 20) * saw + 4.37), half)
    return saw, square


def mips(wave):
    yield wave
    spectrum = np.fft.rfft(wave)
    spectrum[0] = 0
    for t in range(1, MIPS):
        s = spectrum.copy()
        s[SIZE >> (t + 1):] = 0            # what the original keeps: the partials under 512, 256, ... 2
        yield np.fft.irfft(s, SIZE)


def sections():
    mp.mp.dps = 60
    number = lambda name: mp.mpf(re.search(rf'\b{name} = ([-\d.e]+);', text)[1])
    b, a = [number(f'EB{k}') for k in range(13)], [mp.mpf(1)] + [number(f'EA{k}') for k in range(1, 13)]
    pairs = []
    for poly in (b, a):
        roots = mp.polyroots(poly, maxsteps=500, extraprec=500)
        up = sorted((r for r in roots if mp.im(r) > 0), key=mp.arg)
        assert len(up) == 6, roots
        pairs.append(up)
    zeros, poles = pairs
    # The pole nearest to the unit circle takes the zero nearest to it, and so on; the most resonant section is the last
    out = []
    for p in sorted(poles, key=lambda p: -abs(p)):
        z = min(zeros, key=lambda z: abs(z - p))
        zeros.remove(z)
        out.append([-2 * mp.re(z), abs(z) ** 2, -2 * mp.re(p), abs(p) ** 2])
    out.reverse()
    # Each section has a gain of 1 at 0 Hz, and the filter its own
    gains = [(1 + a1 + a2) / (1 + b1 + b2) for b1, b2, a1, a2 in out]
    total = sum(b) / sum(a)
    return [[g, g * b1, g * b2, a1, a2] for g, (b1, b2, a1, a2) in zip(gains, out)], total


saw, square = waves()
print('// The tables of acid.lib, written by scripts/gen_tables.py (make tables): do not edit.')
print('declare name "Tables of the acid bass library";')
print('declare author "Grame, after Open303 by Robin Schmidt and its JSFX port by chmaha";')
print('declare license "GPL-3.0-or-later";\n')
print(f'size = {SIZE};      // of a wave\nmips = {MIPS};        // how many times each wave is there, with half the partials each time\n')
for name, wave in (('saw', saw), ('square', square)):
    values = [f'{v:.9g}' for w in mips(wave) for v in w]
    values = ['0' if float(v) == 0 or abs(float(v)) < 1e-12 else v for v in values]
    print(f'{name} = waveform{{')
    print(',\n'.join('  ' + ', '.join(values[k:k + 12]) for k in range(0, len(values), 12)))
    print('} : !, _;\n'.replace('} : !, _;', '};'))
rows, total = sections()
print('// The low pass before the sampling rate is divided by four: b0, b1, b2, a1, a2 of its six sections, and its gain')
for k, row in enumerate(rows):
    print(f'section({k}) = ' + ', '.join(mp.nstr(v, 17) for v in row) + ';')
print(f'gain = {mp.nstr(total, 17)};')
