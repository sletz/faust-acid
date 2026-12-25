// The interface: the response of the filter, the knobs, the steps and the keyboard. The same as the page (web/app.js). One control
// draws everything from the parameters and from the patterns, at each frame: it follows the host and MIDI.
#pragma once
#include "FaustAcid.h"
#include "IControls.h"
#include <complex>
#include <functional>

using namespace iplug;
using namespace igraphics;

namespace look {
const IColor night{255, 14, 16, 13}, panel{255, 27, 30, 25}, well{255, 18, 20, 16}, edge{255, 58, 64, 53}, steel{255, 167, 176, 156}, paper{255, 239, 243, 232},
    glow{255, 205, 240, 58}, hot{255, 255, 122, 61}, quiet{255, 146, 155, 135}, dim{255, 100, 108, 91}, ink{255, 26, 29, 24}, blackRow{255, 10, 11, 9}, beat{255, 31, 35, 28},
    pressedBlack{255, 147, 174, 31}, cap{255, 11, 12, 10}, rim{255, 89, 97, 79}, felt{255, 109, 130, 18};
constexpr float margin = 14, left = 28, top = 50, synthBottom = 178, barBottom = 244, gridBottom = 560, keysBottom = 662;
inline IText label(float size, const IColor &color, EAlign align = EAlign::Center) { return IText(size, color, "Roboto-Regular", align, EVAlign::Middle); }
}

class AcidView final : public IControl {
public:
    AcidView(const IRECT &r, FaustAcid &p) : IControl(r), plug(p), seed(unsigned(reinterpret_cast<std::uintptr_t>(this) >> 4) % 100000 + 1) {}
    bool IsDirty() override { return true; }             // the steps and the filter move by themselves

    void Draw(IGraphics &g) override {
        using namespace look;
        hits.clear();
        keys.clear();
        const float right = mRECT.R - margin, inner = right - margin;
        g.FillRect(night, mRECT);
        g.DrawText(label(22, paper, EAlign::Near), "Faust Acid", {margin, 8, 160, 42});
        g.DrawText(label(12, quiet, EAlign::Near), "version " PLUG_VERSION_STR, {130, 11, 260, 43});
        button(g, {right - 76, 9, right, 41}, "GitHub", false, [this] { GetUI()->OpenURL(PLUG_URL_STR); });
        button(g, {right - 160, 9, right - 84, 41}, "Stop all", false, [this] { plug.display.panic = true; if (FaustAcid::alone && value(at("Sequencer")) == 2) choose(at("Sequencer"), 0); });
        g.FillRoundRect(panel, {margin, top, right, keysBottom + 6}, 12);
        g.DrawRoundRect(edge, {margin, top, right, keysBottom + 6}, 12);
        filter(g, {left, top + 12, left + 300, synthBottom - 12});
        const float slot = (inner - left - 316) / 7;
        float x = left + 316;
        for (const auto &[name, text] : {std::pair{"Waveform", "Waveform"}, {"Cutoff", "Cutoff"}, {"Resonance", "Resonance"}, {"Env Mod", "Envelope"}, {"Decay", "Decay"}, {"Accent", "Accent"}, {"Volume", "Volume"}}) {
            knob(g, {x, top + 14, x + slot, synthBottom - 10}, at(name), text, 26);
            x += slot;
        }
        g.DrawLine(edge, margin, synthBottom, right, synthBottom);
        bar(g, {left, synthBottom + 8, inner, barBottom});
        grid(g, {left, barBottom + 10, inner, gridBottom});
        keyboard(g, {left, gridBottom + 14, inner, keysBottom - 6});
        setup(g, {margin, keysBottom + 14, right, mRECT.B - 8});
    }

    void OnMouseDown(float x, float y, const IMouseMod &mod) override {
        if (press(x, y, mod.S)) return;
        if (const auto at = cell(x, y); at.first >= 0) { dip(at.first, at.second); return; }
        for (const auto &h : hits) if (h.rect.Contains(x, y)) {
            if (h.action) { const auto action = h.action; action(); return; }
            dragged = h.param;
            moved = 0;
            from = dragged == lengthKnob ? (plug.patterns.length[chosen()] - .05) / .95 : plug.GetParam(dragged)->GetNormalized();
            if (dragged != lengthKnob) plug.BeginInformHostOfParamChangeFromUI(dragged);
            return;
        }
    }
    void OnMouseDrag(float x, float y, float, float dY, const IMouseMod &mod) override {
        if (dragged >= 0) {
            moved -= dY / (mod.S ? 900 : 180);
            turn(dragged, from + moved);
        } else if (held >= 0) press(x, y, mod.S);
        else if (brush) if (const auto at = cell(x, y); at.first >= 0) paint(at.first, at.second);
    }
    void OnMouseUp(float, float, const IMouseMod &) override {
        lift();
        if (std::exchange(brush, nullptr)) saved();
        if (dragged == lengthKnob) saved(); else if (dragged >= 0) plug.EndInformHostOfParamChangeFromUI(dragged);
        dragged = -1;
    }
    void OnMouseDblClick(float x, float y, const IMouseMod &mod) override {
        for (const auto &h : hits) if (!h.action && h.rect.Contains(x, y)) {
            if (h.param == lengthKnob) { plug.patterns.length[chosen()] = .5f; plug.patterns.edited = true; saved(); } else choose(h.param, plug.GetParam(h.param)->GetDefault());
            return;
        }
        OnMouseDown(x, y, mod);
    }
    void OnMouseWheel(float x, float y, const IMouseMod &, float d) override {
        for (const auto &h : hits) if (!h.action && h.rect.Contains(x, y)) {
            if (h.param == lengthKnob) { turn(h.param, (plug.patterns.length[chosen()] - .05) / .95 + (d > 0 ? .02 : -.02)); saved(); return; }
            const auto &p = *plug.GetParam(h.param);
            const double notch = std::max(control(h.param).log ? 0. : control(h.param).step / p.GetRange(), .01);
            choose(h.param, p.FromNormalized(stepped(h.param, p.GetNormalized() + (d > 0 ? notch : -notch))));
            return;
        }
    }
    void OnPopupMenuSelection(IPopupMenu *selected, int) override { if (auto *item = selected ? selected->GetChosenItem() : nullptr) choose(listed, item->GetTag()); }

private:
    struct Hit { IRECT rect; int param; std::function<void()> action; };                 // a knob, or a button when it has an action
    struct Key { IRECT rect; int note; bool black; };
    static constexpr int lengthKnob = 1000;              // it belongs to the pattern: not a parameter
    static constexpr const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    FaustAcid &plug;
    std::vector<Hit> hits;
    std::vector<Key> keys;
    IPopupMenu values;
    int held = -1, dragged = -1, listed = 0;
    double from = 0, moved = 0;
    unsigned seed;
    std::function<void(faustacid::Step &, int)> brush;   // what the mouse paints on the steps
    std::pair<int, int> last{-1, -1};
    std::array<float, 7> trail{};                        // where the filter was
    std::size_t trailAt = 0;
    IRECT cells;                                         // the sixteen columns

    static int at(const std::string &name) { static std::map<std::string, int> all; const auto found = all.find(name); return found != all.end() ? found->second : all[name] = FaustAcid::param(name); }
    static const faustacid::Control &control(int param) { return FaustAcid::control(param); }
    double value(int param) const { return plug.GetParam(param)->Value(); }
    int chosen() const { return std::clamp(int(value(at("Pattern"))) - 1, 0, faustacid::patternCount - 1); }
    static bool black(int note) { const int k = note % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

    // ---- The keys. Their bottom, and shift, give an accent
    void send(bool on, int note, int velocity = 0) {
        IMidiMsg m;
        if (on) m.MakeNoteOnMsg(note, velocity, 0); else m.MakeNoteOffMsg(note, 0);
        plug.SendMidiMsgFromUI(m);
    }
    void lift() { if (held >= 0) send(false, std::exchange(held, -1)); }
    bool press(float x, float y, bool loud) {
        const Key *found = nullptr;
        for (const auto &k : keys) if (k.rect.Contains(x, y) && (!found || k.black)) found = &k;
        if (!found) { lift(); return false; }
        if (held != found->note) {
            const int before = std::exchange(held, found->note);
            send(true, held, loud || y > found->rect.T + .82f * found->rect.H() ? 110 : 80);
            if (before >= 0) send(false, before);        // after the new one: the pitch slides
        }
        return true;
    }
    void keyboard(IGraphics &g, IRECT r) {
        using namespace look;
        constexpr int low = 24, high = 72;
        int whites = 0;
        for (int n = low; n <= high; ++n) whites += !black(n);
        const float w = r.W() / float(whites);
        for (int pass = 0; pass < 2; ++pass) {
            int position = 0;
            for (int n = low; n <= high; ++n) {
                const bool b = black(n), down = plug.display.down[n];
                if (b == (pass == 1)) {
                    const IRECT k = b ? IRECT(r.L + position * w - .3f * w, r.T, r.L + position * w + .3f * w, r.T + .62f * r.H())
                                      : IRECT(r.L + position * w + .5f, r.T, r.L + (position + 1) * w - .5f, r.B);
                    g.FillRoundRect(down ? (b ? pressedBlack : glow) : b ? ink : paper, k, 3);
                    if (n % 12 == 0) g.DrawText(label(11, dim), ("C" + std::to_string(n / 12 - 1)).c_str(), {k.L, k.B - 17, k.R, k.B - 2});
                    keys.push_back({k, n, b});
                }
                position += !b;
            }
        }
        g.FillRect(felt, {r.L, r.T - 4, r.R, r.T});
    }

    // ---- The parameters
    void choose(int param, double x) {
        plug.BeginInformHostOfParamChangeFromUI(param);
        plug.SendParameterValueFromUI(param, plug.GetParam(param)->ToNormalized(x));
        plug.EndInformHostOfParamChangeFromUI(param);
    }
    /// The patterns are not parameters: a parameter that is sent again tells the host that there is something to save.
    void saved() { const int param = at("Pattern"); choose(param, value(param)); }
    void turn(int param, double normalized) {
        if (param == lengthKnob) {
            plug.patterns.length[chosen()] = float(.05 + .95 * std::clamp(normalized, 0., 1.));
            plug.patterns.edited = true;
        } else plug.SendParameterValueFromUI(param, stepped(param, normalized));
    }
    double stepped(int param, double normalized) const {
        const auto &p = *plug.GetParam(param);
        const double x = p.FromNormalized(std::clamp(normalized, 0., 1.)), step = control(param).step;
        return p.ToNormalized(std::clamp(p.GetMin() + std::round((x - p.GetMin()) / step) * step, p.GetMin(), p.GetMax()));
    }
    std::string number(int param) const {
        const auto &c = control(param);
        const double x = value(param);
        if (c.name == "Waveform") return std::to_string(int(std::lround(100 * x))) + " %";
        if (c.name == "Amp Sustain" && x < -59.95) return "none";
        if (c.name == "Root") return std::string(names[int(x) % 12]) + std::to_string(int(x) / 12 - 1);
        char text[40];
        std::snprintf(text, sizeof text, "%.*f%s%s", c.step >= 1 || std::abs(x) >= 100 ? 0 : 1, x, c.unit.empty() ? "" : " ", c.unit.c_str());
        return text;
    }

    // ---- What the panels are made of
    void button(IGraphics &g, IRECT r, const char *text, bool on, std::function<void()> action, const IColor *color = nullptr, float size = 14) {
        using namespace look;
        g.FillRoundRect(on ? glow : well, r, 6);
        g.DrawRoundRect(on ? glow : edge, r, 6);
        g.DrawText(label(size, on ? night : color ? *color : paper), text, r);
        hits.push_back({r, -1, std::move(action)});
    }
    void ring(IGraphics &g, IRECT r, float at, float zero, const char *name, const char *text, int param, float size) {
        using namespace look;
        const float x = r.MW(), y = r.T + size + 4, turn = 270 * at - 135, none = 270 * zero - 135, a = turn * float(PI) / 180, in = .72f * size;
        g.DrawArc(edge, x, y, size, -135, 135, nullptr, 3);
        g.DrawArc(glow, x, y, size, std::min(turn, none), std::max(turn, none), nullptr, 3);
        g.FillCircle(cap, x, y, in);
        g.DrawCircle(rim, x, y, in);
        g.DrawLine(paper, x + .4f * in * std::sin(a), y - .4f * in * std::cos(a), x + .86f * in * std::sin(a), y - .86f * in * std::cos(a), nullptr, 2.2f);
        g.DrawText(label(13, paper), name, {r.L, y + size + 1, r.R, y + size + 17});
        g.DrawText(label(12, quiet), text, {r.L, y + size + 16, r.R, y + size + 32});
        hits.push_back({r, param, nullptr});
    }
    void knob(IGraphics &g, IRECT r, int param, const char *name, float size = 17) {
        const auto &p = *plug.GetParam(param);
        ring(g, r, float(p.GetNormalized()), p.GetMin() < 0 && p.GetMax() > 0 ? float(p.ToNormalized(0)) : 0.f, name, number(param).c_str(), param, size);
    }

    // ---- What plays, the pattern, and what is done to it
    void bar(IGraphics &g, IRECT r) {
        using namespace look;
        const int mode = int(value(at("Sequencer"))), pattern = chosen();
        const float y = r.MH();
        int i = 0;
        for (const char *text : {"Notes", "Keys", FaustAcid::alone ? "Play" : "Host"}) {
            button(g, {r.L + 66.f * i, y - 19, r.L + 66.f * i + 63, y + 19}, text, mode == i, [this, i] { choose(at("Sequencer"), i); });
            ++i;
        }
        float x = r.L + 214;
        g.DrawText(label(13, quiet, EAlign::Near), "Pattern", {x, y - 10, x + 50, y + 10});
        x += 54;
        for (int p = 0; p < faustacid::patternCount; ++p) {
            const IRECT b{x + 33.f * (p % 8), y + (p / 8 ? 2.f : -27.f), x + 33.f * (p % 8) + 30, y + (p / 8 ? 27.f : -2.f)};
            bool empty = true;
            for (const auto &s : plug.patterns.get(p)) empty &= !s.on;
            button(g, b, std::to_string(p + 1).c_str(), p == pattern, [this, p] { choose(at("Pattern"), p + 1); }, empty ? &dim : nullptr, 13);
            if (plug.display.step >= 0 && plug.display.playing == p) g.DrawRoundRect(hot, b.GetPadded(1.5f), 7, nullptr, 2);
        }
        x += 278;
        const auto change = [this](auto what) { return [this, what] { auto steps = plug.patterns.get(chosen()); what(steps); plug.patterns.put(chosen(), steps); saved(); }; };
        button(g, {x, y - 17, x + 34, y + 17}, "<", false, change([](faustacid::Steps &s) { std::rotate(s.begin(), s.begin() + 1, s.end()); }));
        button(g, {x + 38, y - 17, x + 72, y + 17}, ">", false, change([](faustacid::Steps &s) { std::rotate(s.begin(), s.end() - 1, s.end()); }));
        button(g, {x + 80, y - 17, x + 152, y + 17}, "Random", false, change([this](faustacid::Steps &s) { s = faustacid::invent(seed); }));
        button(g, {x + 156, y - 17, x + 214, y + 17}, "Clear", false, change([](faustacid::Steps &s) { s = {}; }));
        const float length = plug.patterns.length[pattern];
        ring(g, {r.R - 78, r.T - 6, r.R, r.B + 4}, (length - .05f) / .95f, 0, "Length", (std::to_string(int(std::lround(100 * length))) + " %").c_str(), lengthKnob, 15);
        if constexpr (FaustAcid::alone) knob(g, {r.R - 160, r.T - 6, r.R - 82, r.B + 4}, at("Tempo"), "Tempo", 15);
        else {
            char text[40];
            std::snprintf(text, sizeof text, "%.1f bpm", double(plug.display.tempo));
            g.DrawText(label(14, paper), text, {r.R - 172, y - 18, r.R - 82, y});
            g.DrawText(label(12, quiet), "from the host", {r.R - 172, y, r.R - 82, y + 16});
        }
    }

    // ---- The steps. The rows: a lamp, the twelve notes, then up, down, accent and slide
    static constexpr float lamp = 20, row = 15.2f, gap = 8, low = 24;
    std::pair<int, int> cell(float x, float y) const {
        if (!cells.Contains(x, y)) return {-1, 0};
        const int s = std::clamp(int((x - cells.L) / cells.W() * 16), 0, 15);
        const float in = y - cells.T;
        if (in < lamp) return {s, 0};
        if (in < lamp + 12 * row) return {s, 1 + int((in - lamp) / row)};
        const float after = in - lamp - 12 * row - gap;
        return after < 0 || after >= 4 * low ? std::pair{-1, 0} : std::pair{s, 14 + int(after / low)};
    }
    void grid(IGraphics &g, IRECT r) {
        using namespace look;
        const int root = int(value(at("Root"))), now = plug.display.playing == chosen() ? int(plug.display.step) : -1;
        const auto steps = plug.patterns.get(chosen());
        cells = {r.L + 38, r.T, r.R, r.T + lamp + 12 * row + gap + 4 * low};
        const float w = cells.W() / 16, first = r.T + lamp, second = first + 12 * row + gap;
        for (int n = 0; n < 12; ++n) g.DrawText(label(12, n ? quiet : glow, EAlign::Far), names[(root + n) % 12], {r.L, first + (11 - n) * row, r.L + 32, first + (12 - n) * row});
        int line = 0;
        for (const char *text : {"Up", "Dn", "Acc", "Sld"}) { g.DrawText(label(12, quiet, EAlign::Far), text, {r.L, second + line * low, r.L + 32, second + (line + 1) * low}); ++line; }
        for (int s = 0; s < 16; ++s) {
            const auto &step = steps[std::size_t(s)];
            const IRECT column{cells.L + s * w, cells.T, cells.L + (s + 1) * w - 3, cells.B};
            const IColor color = step.accent ? hot : glow;
            if (s == now) { g.FillRoundRect(IColor(26, 255, 255, 255), column.GetPadded(1), 4); g.FillRoundRect(hot, {column.L, column.T, column.R, column.T + lamp - 3}, 3); }
            g.DrawText(label(12.5f, s == now ? night : quiet), std::to_string(s + 1).c_str(), {column.L, column.T, column.R, column.T + lamp - 3});
            for (int n = 0; n < 12; ++n) {
                const IRECT c{column.L, first + (11 - n) * row, column.R, first + (12 - n) * row - 2.2f};
                const bool here = n == step.note;
                if (here && step.on && step.slide) {
                    g.FillRoundRect(color.WithOpacity(.25f), c, 2.5f);
                    g.PathRoundRect(c, 2.5f);
                    g.PathFill(IPattern::CreateLinearGradient(c.MW(), c.T, c.R, c.T, {{color, 0.f}, {color.WithOpacity(0.f), 1.f}}));
                } else g.FillRoundRect(here && step.on ? color : black(root + n) ? blackRow : s % 4 ? well : beat, c, 2.5f);
                if (here && !step.on) g.DrawRoundRect(edge, c, 2.5f);
            }
            const auto flag = [&](int i, bool on, const char *text, const IColor &shine) {
                const IRECT c{column.L, second + i * low, column.R, second + (i + 1) * low - 3};
                g.FillRoundRect(on ? shine.WithOpacity(.16f) : well, c, 3);
                g.DrawRoundRect(on ? shine : edge, c, 3);
                const IColor written = on ? shine : step.on ? quiet : edge;
                if (text) g.DrawText(label(12.5f, written), text, c);
                else { const float x = c.MW(), y = c.MH(), up = i ? -1.f : 1.f; g.FillTriangle(written, x - 4, y + 3 * up, x + 4, y + 3 * up, x, y - 4 * up); }
            };
            flag(0, step.octave > 0, step.octave > 1 ? "2" : nullptr, glow);
            flag(1, step.octave < 0, step.octave < -1 ? "2" : nullptr, glow);
            flag(2, step.accent, "A", hot);
            flag(3, step.slide, "S", glow);
        }
    }
    // A click writes; the mouse that goes on paints the same thing on the other steps
    void dip(int s, int r) {
        using faustacid::Step;
        const Step step = plug.patterns.get(chosen())[std::size_t(s)];
        if (r == 0) brush = [to = !step.on](Step &x, int) { x.on = to; };
        else if (r <= 12) brush = [silence = step.on && step.note == 12 - r](Step &x, int at) { if (at >= 1 && at <= 12) { x.on = !silence; x.note = 12 - at; } };
        else if (r <= 15) {
            const int sign = r == 14 ? 1 : -1, was = step.octave * sign, to = was > 0 ? (was == 1 ? 2 * sign : 0) : sign;
            brush = [to](Step &x, int) { x.octave = to; };
        } else if (r == 16) brush = [to = !step.accent](Step &x, int) { x.accent = to; };
        else brush = [to = !step.slide](Step &x, int) { x.slide = to; };
        last = {-1, -1};
        paint(s, r);
    }
    void paint(int s, int r) {
        if (last == std::pair{s, r}) return;
        last = {s, r};
        auto steps = plug.patterns.get(chosen());
        brush(steps[std::size_t(s)], r);
        plug.patterns.put(chosen(), steps);
    }

    // ---- The filter: its response where the envelope has it, and where it was just before
    double response(double f, double cutoff) const {
        using C = std::complex<double>;
        const double r = (1 - std::exp(-3 * value(at("Resonance")) / 100)) / (1 - std::exp(-3.));
        const int mode = int(value(at("Filter Mode")));
        const C high = C(0, f / 150) / C(1, f / 150);
        const auto decibels = [](C x) { return 10 * std::log10(std::norm(x) + 1e-12); };
        if (mode == 15) {                                // four poles that load each other
            const C p(0, f / cutoff * std::sqrt(2.)), y3 = p + 2., y2 = y3 * y3 - 1., y1 = y3 * y2 - y3;
            return decibels(2 * (1 + r) / ((p / 2. + 1.) * y1 - y2 + 17 * r * high));
        }
        // How much each mode takes of the four poles, as in _ladder of dsp/acid.lib
        static constexpr double mix[15][5] = {{1}, {0, 1}, {0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 0, 1}, {1, -1}, {1, -2, 1}, {1, -3, 3, -1}, {1, -4, 6, -4, 1}, {0, 0, 1, -2, 1}, {0, 0, 0, 1, -1},
            {0, 1, -3, 3, -1}, {0, 0, 1, -1}, {0, 1, -2, 1}, {0, 1, -1}};
        const C one = 1. / C(1, f / (3 * cutoff));       // the JSFX runs this ladder three times
        C pole = 1, sum = 0;
        for (int i = 0; i < 5; ++i) { sum += mix[mode][i] * pole; if (i < 4) pole *= one; }
        return decibels(sum / (1. + 4 * r * high * pole));
    }
    void curve(IGraphics &g, IRECT r, double cutoff, const IColor &color, float thick) {
        g.PathClear();
        bool inside = false;
        for (float x = 0; x <= r.W(); x += 2) {
            const float y = std::max(r.T + 1, r.T + r.H() * float(.36 - response(50 * std::pow(200., x / r.W()), cutoff) / 62));
            const bool in = y < r.B;
            if (in && inside) g.PathLineTo(r.L + x, y); else if (in) g.PathMoveTo(r.L + x, y);
            inside = in;
        }
        g.PathStroke(color, thick);
    }
    void filter(IGraphics &g, IRECT r) {
        using namespace look;
        g.FillRoundRect(well, r, 8);
        for (const auto &[f, text] : {std::pair{100., "100"}, {300., "300"}, {1000., "1k"}, {3000., "3k"}}) {
            const float x = r.L + r.W() * float(std::log(f / 50) / std::log(200.));
            g.DrawLine(beat, x, r.T, x, r.B - 16);
            g.DrawText(label(11, quiet), text, {x - 20, r.B - 17, x + 20, r.B - 3});
        }
        const float opening = plug.display.opening, cutoff = opening > 0 ? opening : float(value(at("Cutoff")));
        for (std::size_t i = 0; i < trail.size(); ++i) if (const float was = trail[(trailAt + i) % trail.size()]; was > 0) curve(g, r, was, glow.WithOpacity(.05f + .03f * float(i)), 1.5f);
        curve(g, r, cutoff, glow, 2);
        trail[trailAt] = cutoff;
        trailAt = (trailAt + 1) % trail.size();
        g.DrawText(label(12, paper, EAlign::Far), (std::to_string(int(cutoff)) + " Hz").c_str(), {r.R - 80, r.T + 5, r.R - 8, r.T + 20});
        const float peak = plug.display.peak, db = std::clamp(1.f + std::log10(peak + 1e-9f) / 3.f, 0.f, 1.f);
        g.FillRect(peak > .98f ? hot : glow, {r.L, r.B - 2, r.L + db * r.W(), r.B});     // the level of the output, over 60 dB
    }

    // ---- What a player moves less
    void setup(IGraphics &g, IRECT r) {
        using namespace look;
        std::vector<int> shown;
        for (int i = 0; i < plug.NParams(); ++i) if (control(i).part == "Setup" && control(i).menu.empty()) shown.push_back(i);
        const float list = 168, each = (r.W() - list) / float(shown.size() + 2);
        const int mode = at("Filter Mode");
        const IRECT b{r.L, r.T + 6, r.L + list - 12, r.T + 40};
        button(g, b, control(mode).menu[std::size_t(value(mode))].first.c_str(), false, [this, b, mode] {
            listed = mode;
            values.Clear();
            for (const auto &[text, x] : control(mode).menu) values.AddItem(new IPopupMenu::Item(text.c_str(), x == value(mode) ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags, int(x)));
            GetUI()->CreatePopupMenu(*this, values, b);
        });
        g.DrawText(label(13, paper), "Filter", {b.L, b.B + 1, b.R, b.B + 17});
        float x = r.L + list;
        knob(g, {x, r.T, x + each, r.B}, at("Tuning"), "Tuning");
        knob(g, {x + each, r.T, x + 2 * each, r.B}, at("Root"), "Root");
        x += 2 * each;
        for (const int i : shown) { knob(g, {x, r.T, x + each, r.B}, i, control(i).name.c_str()); x += each; }
    }
};

inline void layoutAcid(IGraphics &g, FaustAcid &plug) {
    g.LoadFont("Roboto-Regular", ROBOTO_FN);
    g.AttachCornerResizer(EUIResizerMode::Scale, false);
    g.AttachPanelBackground(look::night);
    g.EnableMouseOver(true);
    g.AttachControl(new AcidView({0, 0, PLUG_WIDTH, PLUG_HEIGHT}, plug));
}
