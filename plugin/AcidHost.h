// The instrument around its Faust program: the patterns, and what the notes become. web/acid-engine.js is the same in JavaScript.
// No allocation after the constructor.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#define FAUSTFLOAT double
#include "../generated/acid_dsp.h"
#include "Patterns.h"

namespace faustacid {

// What the Faust program says of a control. `zone` is null for the one of the host, Pattern.
struct Control {
    std::string part, name, unit;                        // the group that it is in; its label
    double first = 0, lowest = 0, highest = 1, step = 1;
    bool log = false;
    std::vector<std::pair<std::string, double>> menu;
    FAUSTFLOAT *zone = nullptr;
};

struct Reader final : UI {
    std::vector<Control> controls;
    std::map<std::string, FAUSTFLOAT *> others;          // the steps, the keyboard, what the host moves and the bargraphs, by their label
    void openTabBox(const char *n) override { groups.push_back(n); }
    void openHorizontalBox(const char *n) override { groups.push_back(n); }
    void openVerticalBox(const char *n) override { groups.push_back(n); }
    void closeBox() override { groups.pop_back(); }
    void addButton(const char *n, FAUSTFLOAT *z) override { others[n] = z; }
    void addCheckButton(const char *n, FAUSTFLOAT *z) override { others[n] = z; }
    void addVerticalSlider(const char *n, FAUSTFLOAT *z, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT c, FAUSTFLOAT d) override { add(n, z, a, b, c, d); }
    void addHorizontalSlider(const char *n, FAUSTFLOAT *z, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT c, FAUSTFLOAT d) override { add(n, z, a, b, c, d); }
    void addNumEntry(const char *n, FAUSTFLOAT *z, FAUSTFLOAT a, FAUSTFLOAT b, FAUSTFLOAT c, FAUSTFLOAT d) override { add(n, z, a, b, c, d); }
    void addHorizontalBargraph(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT) override { others[n] = z; }
    void addVerticalBargraph(const char *n, FAUSTFLOAT *z, FAUSTFLOAT, FAUSTFLOAT) override { others[n] = z; }
    void addSoundfile(const char *, const char *, Soundfile **) override {}
    void declare(FAUSTFLOAT *z, const char *key, const char *value) override {
        if (!std::strcmp(key, "unit")) units[z] = value;
        if (!std::strcmp(key, "style")) styles[z] = value;
        if (!std::strcmp(key, "scale")) scales[z] = value;
    }

private:
    std::vector<std::string> groups;
    std::map<FAUSTFLOAT *, std::string> units, styles, scales;
    void add(const char *name, FAUSTFLOAT *zone, double first, double lowest, double highest, double step) {
        const std::string part = groups.size() > 1 ? groups[1] : "", label = name;
        if (part == "Steps" || part == "Keyboard" || label == "Position" || label == "Length") { others[label] = zone; return; }
        Control c;
        c.part = part; c.name = label; c.unit = units[zone]; c.first = first; c.lowest = lowest; c.highest = highest; c.step = step; c.log = scales[zone] == "log"; c.zone = zone;
        // menu{'Slow':0;'Fast':1}
        const std::string &style = styles[zone];
        for (std::size_t a = style.find('\''); a != std::string::npos; a = style.find('\'', a)) {
            const std::size_t b = style.find('\'', a + 1);
            c.menu.push_back({style.substr(a + 1, b - a - 1), std::atof(style.c_str() + b + 2)});
            a = b + 1;
        }
        controls.push_back(std::move(c));
    }
};

class Acid {
public:
    static constexpr int notes = 128;
    Acid() : program(std::make_unique<acid_dsp>()) {
        Reader reader;
        program->buildUserInterface(&reader);
        controls = std::move(reader.controls);
        Control c;
        c.part = "Sequencer"; c.name = "Pattern"; c.first = c.lowest = 1; c.highest = patternCount;
        controls.push_back(std::move(c));
        for (std::size_t i = 0; i < controls.size(); ++i) places[controls[i].name] = int(i);
        sequencer = place("Sequencer"); pattern = place("Pattern"); tempo = place("Tempo");
        cutoff = place("Cutoff"); resonance = place("Resonance"); envelope = place("Env Mod"); volume = place("Volume");
        for (int s = 0; s < stepCount; ++s) for (int f = 0; f < 5; ++f) cells[std::size_t(s)][std::size_t(f)] = reader.others.at(std::string(fields[f]) + " " + std::to_string(s + 1));
        const auto zone = [&reader](const char *name) { return reader.others.at(name); };
        key = zone("key"); gate = zone("gate"); accented = zone("accented"); bend = zone("Bend"); turning = zone("Run"); position = zone("Position"); length = zone("Length");
        at = zone("Step"); opened = zone("Opening");
        for (int p = 0; p < patternCount; ++p) patterns[std::size_t(p)] = firstOf(p);
        lengths.fill(.5);
        values.resize(controls.size());
        moved.assign(controls.size(), false);
        prepare(48000);
    }
    int place(const std::string &name) const { return places.at(name); }

    // Not from the audio thread. The controls come back to their first place, and all the keys go up; the patterns stay.
    void prepare(double rate) {
        program->init(int(rate));
        for (std::size_t i = 0; i < controls.size(); ++i) values[i] = controls[i].first;
        count = 0;
        load();
    }
    double value(int control) const { return values[std::size_t(control)]; }
    void set(int control, double x) {
        values[std::size_t(control)] = x;
        if (auto *zone = controls[std::size_t(control)].zone) *zone = x;
        if (control == pattern && !runs()) load();
    }
    // The same, from a controller: the host and the interface have to follow (`moved`).
    void change(int control, double x) { set(control, x); moved[std::size_t(control)] = true; }

    // The transport of the host, at the start of a block: its position is in steps, sixteenths of a whole note
    void transport(bool running, double where) { *turning = running; *position = where; }
    bool runs() const { return value(sequencer) == 2 ? *turning > 0 : value(sequencer) == 1 && count > 0; }
    int step() const { return runs() ? int(*at) : -1; }
    int playing() const { return current; }
    double opening() const { return *opened; }

    // A step of a pattern, and how long its notes are
    void edit(int p, int s, const Step &step) {
        patterns[std::size_t(p)][std::size_t(s)] = step;
        if (p == current) put(s, step);
    }
    void setLength(int p, double x) { lengths[std::size_t(p)] = x; if (p == current) *length = x; }

    void noteOn(int note, int velocity = 80) {
        if (velocity <= 0) { noteOff(note); return; }
        const bool starts = count == 0 || value(sequencer) == 1;
        if (starts && value(sequencer) == 1) load();
        lift(note);
        std::copy_backward(held.begin(), held.begin() + count, held.begin() + count + 1);
        held[0] = note;
        ++count;
        *key = note;
        *accented = velocity >= 100;
        if (starts) *gate = struck = 3 - struck;
    }
    void noteOff(int note) {
        if (!lift(note)) return;
        if (count) *key = held[0]; else *gate = 0;
    }
    void allOff() { count = 0; *gate = 0; *bend = 0; }
    bool down(int note) const { return std::find(held.begin(), held.begin() + count, note) != held.begin() + count; }

    // A MIDI message, of any channel
    void midi(int status, int a, int b) {
        const double x = b / 127.;
        switch (status & 0xf0) {
        case 0x90: noteOn(a, b); break;
        case 0x80: noteOff(a); break;
        case 0xe0: *bend = std::max(-1., (128 * b + a - 8192) / 8191.) * 12; break;
        case 0xc0: if (a < patternCount) change(pattern, a + 1); break;
        case 0xb0:
            if (a == 74) change(cutoff, 314 * std::pow(2394 / 314., x));
            else if (a == 71) change(resonance, 100 * x);
            else if (a == 81) change(envelope, 100 * x);
            else if (a == 7) change(volume, 60 * x - 60);
            else if (a == 120 || a == 123) allOff();
            break;
        default: break;
        }
    }

    template <class Sample> void render(Sample *left, Sample *right, int frames) {
        for (int done = 0; done < frames; done += block) {
            // The chosen pattern waits for the last step of the one that plays
            if (current != int(value(pattern)) - 1 && (!runs() || int(*at) == stepCount - 1)) load();
            const int n = std::min(block, frames - done);
            FAUSTFLOAT *to[] = {made[0], made[1]};
            program->compute(n, nullptr, to);
            for (int i = 0; i < n; ++i) { left[done + i] = Sample(made[0][i]); right[done + i] = Sample(made[1][i]); }
        }
    }

    std::vector<Control> controls;
    std::vector<char> moved;                             // by change()
    int sequencer, pattern, tempo;                       // the places of these controls

private:
    static constexpr int block = 64;
    std::unique_ptr<acid_dsp> program;
    std::map<std::string, int> places;
    std::vector<double> values;
    std::array<Steps, patternCount> patterns{};
    std::array<double, patternCount> lengths{};
    std::array<std::array<FAUSTFLOAT *, 5>, stepCount> cells{};
    FAUSTFLOAT *key, *gate, *accented, *bend, *turning, *position, *length, *at, *opened;
    std::array<int, notes + 1> held{};                   // the notes that are down, the last one first
    int count = 0, current = 0, cutoff, resonance, envelope, volume;
    int struck = 2;                                      // 1 or 2: the other one strikes the next note, even in the same block as the end of the last
    double made[2][block]{};

    void put(int s, const Step &step) { for (int f = 0; f < 5; ++f) *cells[std::size_t(s)][std::size_t(f)] = step.field(f); }
    void load() {
        current = int(value(pattern)) - 1;
        for (int s = 0; s < stepCount; ++s) put(s, patterns[std::size_t(current)][std::size_t(s)]);
        *length = lengths[std::size_t(current)];
    }
    bool lift(int note) {
        const auto end = held.begin() + count, found = std::find(held.begin(), end, note);
        if (found == end) return false;
        std::copy(found + 1, end, found);
        --count;
        return true;
    }
};

} // namespace faustacid
