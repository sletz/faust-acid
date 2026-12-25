#pragma once
#include "IPlug_include_in_plug_hdr.h"
#include "AcidHost.h"

// The parameters are the controls of the Faust program that a player moves, and the pattern. The steps of the patterns are not
// parameters: they are saved with the state of the plugin.
class FaustAcid final : public iplug::Plugin {
public:
#ifdef APP_API
    static constexpr bool alone = true;                  // no host: the application has its tempo, and plays when it is asked to
#else
    static constexpr bool alone = false;
#endif
    // What the audio thread shows to the interface, and what it asks for besides MIDI and the patterns.
    struct Display {
        std::atomic<bool> down[faustacid::Acid::notes]{};
        std::atomic<float> opening{0}, peak{0}, tempo{120};
        std::atomic<int> step{-1}, playing{0};
        std::atomic<bool> panic{false};
    };

    explicit FaustAcid(const iplug::InstanceInfo &info);
    bool SerializeState(iplug::IByteChunk &chunk) const override;
    int UnserializeState(const iplug::IByteChunk &chunk, int startPos) override;
#if IPLUG_DSP
    void ProcessBlock(iplug::sample **in, iplug::sample **out, int frames) override;
    void ProcessMidiMsg(const iplug::IMidiMsg &msg) override;
    void OnReset() override;
    void OnIdle() override;
#endif
    // The description of the controls, that does not change, and the ones that are parameters, in their order
    static const faustacid::Acid &model() { static const faustacid::Acid acid; return acid; }
    static const std::vector<int> &shown();
    static const faustacid::Control &control(int param) { return model().controls[std::size_t(shown()[std::size_t(param)])]; }
    static int param(const std::string &name);
    Display display;
    faustacid::Patterns patterns;

private:
    faustacid::Acid acid;
    std::vector<std::atomic<bool>> moved;                // by a controller: the host does not know yet
    std::array<iplug::IMidiMsg, 2048> events{};
    int eventCount = 0;
};
