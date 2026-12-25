#!/usr/bin/env python3
"""Writes a copy of Acid Reign whose sequencer starts as it goes on, and keeps the tempo.

  python3 scripts/tap_jsfx.py AcidReign.jsfx OUT.jsfx

The synthesizer is not changed, nor the notes. What the copy has not:
- a step that a key started lasts one sample too long: the original counts it down to 0, and starts the next one a sample after. When it
  follows a host it does not;
- a ghost note, when the sequencer starts in the middle of a step, or on a silent one: the envelope of the original is born at its attack;
- the oscillator and the filters of a pattern that starts from silence are where the last note left them, and the volume is full for the
  first 5 ms. A note of the keyboard finds them empty, and the volume at its place: so do the notes of the copy;
- the first note after a change of mode stops the one that sounds, even when it only transposes the pattern.
It fails when a line that it changes is not found.
"""
import sys

source, copy = sys.argv[1:]
text = open(source, encoding='utf-8').read()


def replace(a, b):
    global text
    assert text.count(a) == 1, f'{text.count(a)} times: {a}'
    text = text.replace(a, b)


replace('''      seq_cd > 0 ? seq_cd -= 1 : (
        sts = (60.0 / bpm) * 0.25 * srate;
        seq_cd = round_int(sts);
        seq_drift += seq_cd - sts;
        seq_drift < -0.5 ? ( seq_drift += 1.0; seq_cd += 1; ) :
        seq_drift >= 0.5 ? ( seq_drift -= 1.0; seq_cd -= 1; );
''', '''      seq_cd < 0 ? ( seq_cd = 0; seq_due = 0; );
      seq_cd += 1;
      seq_cd - 1 >= seq_due - 0.000001 * (15.0 / bpm) * srate ? (
        sts = (60.0 / bpm) * 0.25 * srate;
        seq_due += sts;
''')
replace('ae_time = 0.0;\nae_on = 0;', 'ae_time = 1000000000;\nae_on = 0;')
replace('      seq_start();\n', '      idle ? reset_all();\n      seq_start();\n')
replace('    slide_next = 0;\n    idle = 0;\n', '    slide_next = 0;\n    idle ? reset_all();\n    idle = 0;\n')
replace('mode_changed = 0; all_notes_off();', 'mode_changed = 0;')
open(copy, 'w', encoding='utf-8').write(text)
