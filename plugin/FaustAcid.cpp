#include "FaustAcid.h"
#include "IPlug_include_in_plug_src.h"
#if IPLUG_EDITOR
#include "AcidView.h"
#endif

const std::vector<int> &FaustAcid::shown() {
    static const std::vector<int> all = [] {
        std::vector<int> list;
        for (int i = 0; i < int(model().controls.size()); ++i) if (alone || i != model().tempo) list.push_back(i);     // the tempo is the one of the host
        return list;
    }();
    return all;
}
int FaustAcid::param(const std::string &name) {
    const auto &all = shown();
    return int(std::find(all.begin(), all.end(), model().place(name)) - all.begin());
}

FaustAcid::FaustAcid(const InstanceInfo &info) : iplug::Plugin(info, MakeConfig(int(shown().size()), 1)), moved(shown().size()) {
    for (int i = 0; i < NParams(); ++i) {
        const auto &c = control(i);
        auto &p = *GetParam(i);
        const char *name = c.name.c_str(), *part = c.part.c_str(), *unit = c.unit.c_str();
        if (c.name == "Sequencer") p.InitEnum(name, 0, {"Off", "Keys", alone ? "Play" : "Host"}, 0, part);
        else if (!c.menu.empty()) {
            p.InitEnum(name, int(c.first), int(c.menu.size()), "", 0, part);
            for (const auto &[text, x] : c.menu) p.SetDisplayText(x, text.c_str());
        }
        else if (c.name == "Root" || c.name == "Pattern") p.InitInt(name, int(c.first), int(c.lowest), int(c.highest), unit, 0, part);
        else if (c.log) p.InitDouble(name, c.first, c.lowest, c.highest, c.step, unit, 0, part, IParam::ShapeExp());
        else p.InitDouble(name, c.first, c.lowest, c.highest, c.step, unit, 0, part);
    }
#if IPLUG_EDITOR
    mMakeGraphicsFunc = [&] { return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT)); };
    mLayoutFunc = [&](IGraphics *g) { layoutAcid(*g, *this); };
#endif
}

// The patterns as text and their lengths, then the parameters
bool FaustAcid::SerializeState(IByteChunk &chunk) const {
    for (int p = 0; p < faustacid::patternCount; ++p) {
        const double length = patterns.length[p];
        if (!chunk.PutStr(faustacid::write(patterns.get(p)).c_str()) || !chunk.Put(&length)) return false;
    }
    return SerializeParams(chunk);
}
int FaustAcid::UnserializeState(const IByteChunk &chunk, int at) {
    for (int p = 0; p < faustacid::patternCount && at >= 0; ++p) {
        WDL_String text;
        double length = .5;
        at = chunk.GetStr(text, at);
        if (at >= 0) at = chunk.Get(&length, at);
        if (at < 0) break;
        if (const auto steps = faustacid::read(text.Get())) patterns.put(p, *steps);
        if (length >= .05 && length <= 1) patterns.length[p] = float(length);
    }
    patterns.edited = true;
    return at < 0 ? at : UnserializeParams(chunk, at);
}

#if IPLUG_DSP
void FaustAcid::OnReset() {
    acid.prepare(GetSampleRate());
    patterns.edited = true;
    eventCount = 0;
}

void FaustAcid::ProcessMidiMsg(const IMidiMsg &msg) {
    if (eventCount < int(events.size())) events[std::size_t(eventCount++)] = msg;
    else display.panic = true;
}

void FaustAcid::ProcessBlock(sample **, sample **out, int frames) {
    using namespace faustacid;
    if (patterns.edited.exchange(false)) for (int p = 0; p < patternCount; ++p) {
        acid.setLength(p, double(patterns.length[p]));
        for (int s = 0; s < stepCount; ++s) acid.edit(p, s, Step::unpacked(patterns.steps[p][s]));
    }
    for (int i = 0; i < NParams(); ++i) if (const int c = shown()[std::size_t(i)]; GetParam(i)->Value() != acid.value(c)) acid.set(c, GetParam(i)->Value());
    if constexpr (alone) acid.transport(true, 0);
    else {
        // The tempo of the host, and its place when it runs: the Faust program jumps to it when it is not there
        if (const double tempo = GetTempo(); tempo > 0 && tempo != acid.value(acid.tempo)) acid.set(acid.tempo, tempo);
        acid.transport(GetTransportIsRunning(), 4 * GetPPQPos());
    }
    if (display.panic.exchange(false)) { acid.allOff(); eventCount = 0; }
    int cursor = 0;
    for (int e = 0; e < eventCount; ++e) {
        const auto &m = events[std::size_t(e)];
        const int at = std::clamp(m.mOffset, cursor, frames);
        acid.render(out[0] + cursor, out[1] + cursor, at - cursor);
        cursor = at;
        acid.midi(m.mStatus, m.mData1 & 127, m.mData2 & 127);
    }
    acid.render(out[0] + cursor, out[1] + cursor, frames - cursor);
    if (eventCount) for (int i = 0; i < NParams(); ++i) if (const int c = shown()[std::size_t(i)]; std::exchange(acid.moved[std::size_t(c)], char(0))) {
        GetParam(i)->Set(acid.value(c));
        moved[std::size_t(i)] = true;
    }
    eventCount = 0;

    for (int n = 0; n < Acid::notes; ++n) display.down[n] = acid.down(n);
    display.step = acid.step();
    display.playing = acid.playing();
    display.opening = float(acid.opening());
    display.tempo = float(acid.value(acid.tempo));
    float peak = display.peak.load() * .9f;
    for (int i = 0; i < frames; ++i) peak = std::max(peak, float(std::abs(out[0][i])));
    display.peak = peak;
}

void FaustAcid::OnIdle() {                               // not on the audio thread: tells the host what MIDI moved
    for (int i = 0; i < NParams(); ++i) if (moved[std::size_t(i)].exchange(false)) {
        BeginInformHostOfParamChangeFromUI(i);
        SendParameterValueFromUI(i, GetParam(i)->GetNormalized());
        EndInformHostOfParamChangeFromUI(i);
    }
}
#endif
