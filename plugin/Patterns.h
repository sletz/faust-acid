// The patterns: sixteen steps, and their text, as in web/patterns.js. A step is a note (c C d D e f F g G a A b, or - for a silent
// one), an octave from 0 to 4 where 2 is the one of the root, A for an accent and S for a slide.
#pragma once
#include <array>
#include <atomic>
#include <cstring>
#include <optional>
#include <string>

namespace faustacid {

constexpr int stepCount = 16, patternCount = 16;

struct Step {
    int on = 0, note = 0, octave = 0, accent = 0, slide = 0;
    int field(int i) const { const int all[] = {on, note, octave, accent, slide}; return all[i]; }
    unsigned packed() const { return unsigned(on | note << 1 | (octave + 2) << 5 | accent << 8 | slide << 9); }
    static Step unpacked(unsigned x) { return {int(x & 1), int(x >> 1 & 15), int(x >> 5 & 7) - 2, int(x >> 8 & 1), int(x >> 9 & 1)}; }
};
constexpr const char *fields[] = {"On", "Note", "Octave", "Accent", "Slide"};     // the rows of controls of dsp/acid.dsp
using Steps = std::array<Step, stepCount>;

constexpr const char *letters = "cCdDefFgGaAb";
// The ones of Acid Reign; the twelve others are empty
constexpr const char *firstPatterns[] = {
    "c2A. c2.. c3.S D2.. -2.. c2A. g1.S A1.. c2.. c3AS c2.. f2.. D2AS c2.. -2.. g2.S",
    "a1A. a1.. a2.S g2.. a1.. c2.S d2.. a1A. a1.. e2.. g2AS a2.. a1.. -1.. d2.S c2..",
    "c1A. c2.. c1.. c2.S D2.. c1A. c2.. A1.S c1.. c2A. c1.. g1.. c1.. c2.S G1.. g1..",
    "f2AS g2.S G2.. -2.. f2.. -2.. c3AS A2.S G2.. -2.. f2.S D2.. c2A. -2.. -2.. D2.S",
};

inline std::string write(const Steps &steps) {
    std::string text;
    for (const auto &s : steps) {
        if (!text.empty()) text += ' ';
        text += {s.on ? letters[s.note] : '-', char('2' + s.octave), s.accent ? 'A' : '.', s.slide ? 'S' : '.'};
    }
    return text;
}
inline std::optional<Steps> read(const std::string &text) {
    if (text.size() != stepCount * 5 - 1) return std::nullopt;
    Steps steps;
    for (std::size_t i = 0; i < stepCount; ++i) {
        const char *w = text.c_str() + 5 * i, *letter = std::strchr(letters, w[0]);
        if ((!letter && w[0] != '-') || w[1] < '0' || w[1] > '4' || !std::strchr("A.", w[2]) || !std::strchr("S.", w[3]) || (i + 1 < stepCount && w[4] != ' ')) return std::nullopt;
        steps[i] = {letter != nullptr, letter ? int(letter - letters) : 0, w[1] - '2', w[2] == 'A', w[3] == 'S'};
    }
    return steps;
}
inline Steps firstOf(int p) { return p < int(std::size(firstPatterns)) ? *read(firstPatterns[p]) : Steps{}; }
// Another bass line: the notes of the minor scale, the first one more often
inline Steps invent(unsigned &seed) {
    const auto any = [&seed](int n) { seed = unsigned(seed * 48271ull % 2147483647ull); return int(seed / 7 % unsigned(n)); };
    static constexpr int notes[] = {0, 0, 0, 0, 3, 3, 5, 7, 7, 10, 10, 2, 8}, octaves[] = {0, 0, 0, 0, 0, 1, 1, -1};
    Steps steps;
    for (auto &s : steps) s = {any(100) < 80, notes[any(13)], octaves[any(8)], any(100) < 28, any(100) < 25};
    steps[0].on = 1;
    return steps;
}

// The patterns that the interface writes and that the audio thread reads
struct Patterns {
    std::atomic<unsigned> steps[patternCount][stepCount]{};
    std::atomic<float> length[patternCount]{};
    std::atomic<bool> edited{true};                      // the audio thread has not read them yet

    Patterns() { for (int p = 0; p < patternCount; ++p) { put(p, firstOf(p)); length[p] = .5f; } }
    Steps get(int p) const { Steps all; for (std::size_t s = 0; s < stepCount; ++s) all[s] = Step::unpacked(steps[p][s]); return all; }
    void put(int p, const Steps &all) { for (std::size_t s = 0; s < stepCount; ++s) steps[p][s] = all[s].packed(); edited = true; }
};

} // namespace faustacid
