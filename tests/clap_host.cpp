// The CLAP plugin as a host sees it: loaded, given notes, a transport that runs and that jumps, controllers that its parameters have
// to follow, and a state to save and to load, then closed.
//   clap_host FaustAcid.clap/Contents/MacOS/FaustAcid [bundle path]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <string>
#include <tuple>
#include <vector>
#include "clap/clap.h"

static const void *extension(const clap_host_t *, const char *) { return nullptr; }
static void nothing(const clap_host_t *) {}
static const clap_host_t host{CLAP_VERSION, nullptr, "test", "Grame", "", "1", extension, nothing, nothing, nothing};
static int failures = 0;
static void check(bool good, const char *what) { std::printf("%s %s\n", good ? "ok  " : "FAIL", what); failures += !good; }

union Event { clap_event_header_t header; clap_event_midi_t midi; clap_event_param_value_t param; };

struct Instance {
    const clap_plugin_t *plugin;
    const clap_plugin_params_t *params;
    const clap_plugin_state_t *state;
    std::vector<Event> events;
    std::vector<float> left, right;
    double rate = 48000, beat = 0, tempo = 120;
    bool playing = false;

    Instance(const clap_plugin_factory_t *factory, const char *id) : plugin(factory->create_plugin(factory, &host, id)) {
        plugin->init(plugin);
        params = static_cast<const clap_plugin_params_t *>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
        state = static_cast<const clap_plugin_state_t *>(plugin->get_extension(plugin, CLAP_EXT_STATE));
    }
    ~Instance() { plugin->destroy(plugin); }
    void open(double r) { rate = r; plugin->activate(plugin, rate, 1, 512); plugin->start_processing(plugin); }
    void close() { plugin->stop_processing(plugin); plugin->deactivate(plugin); }
    void midi(int status, int a, int b, int at = 0) {
        Event e{};
        e.midi.header = {sizeof e.midi, std::uint32_t(at), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0};
        e.midi.data[0] = std::uint8_t(status); e.midi.data[1] = std::uint8_t(a); e.midi.data[2] = std::uint8_t(b);
        events.push_back(e);
    }
    clap_param_info_t info(const char *name) const {
        clap_param_info_t about{};
        for (std::uint32_t i = 0; i < params->count(plugin); ++i) if (params->get_info(plugin, i, &about) && !std::strcmp(about.name, name)) return about;
        std::printf("no parameter %s\n", name);
        ++failures;
        return about;
    }
    double get(const char *name) const { double value = -1; params->get_value(plugin, info(name).id, &value); return value; }
    // What this format gives to a parameter: a place from 0 to 1, or the number of a choice
    void set(const char *name, double value) {
        const auto about = info(name);
        Event e{};
        e.param.header = {sizeof e.param, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
        e.param.param_id = about.id; e.param.cookie = about.cookie; e.param.note_id = -1; e.param.port_index = e.param.channel = e.param.key = -1; e.param.value = value;
        events.push_back(e);
    }
    // The next seconds of the left output
    std::vector<double> play(double seconds) {
        std::vector<double> sound;
        while (double(sound.size()) < seconds * rate) {
            const std::uint32_t n = 441;
            left.assign(n, 0); right.assign(n, 0);
            clap_event_transport_t time{};
            time.header = {sizeof time, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_TRANSPORT, 0};
            time.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | (playing ? CLAP_TRANSPORT_IS_PLAYING : 0);
            time.tempo = tempo;
            time.song_pos_beats = clap_beattime(std::llround(beat * double(CLAP_BEATTIME_FACTOR)));
            clap_input_events_t in{&events, [](const clap_input_events_t *l) { return std::uint32_t(static_cast<std::vector<Event> *>(l->ctx)->size()); },
                [](const clap_input_events_t *l, std::uint32_t i) -> const clap_event_header_t * { return &(*static_cast<std::vector<Event> *>(l->ctx))[i].header; }};
            clap_output_events_t out{nullptr, [](const clap_output_events_t *, const clap_event_header_t *) { return true; }};
            float *channels[] = {left.data(), right.data()};
            clap_audio_buffer_t buffer{channels, nullptr, 2, 0, 0};
            clap_process_t process{0, n, &time, nullptr, &buffer, 0, 1, &in, &out};
            plugin->process(plugin, &process);
            events.clear();
            if (playing) beat += n / rate * tempo / 60;
            for (std::uint32_t i = 0; i < n; ++i) { sound.push_back(left[i]); if (!std::isfinite(left[i]) || left[i] != right[i]) ++failures; }
        }
        return sound;
    }
    std::string save() const {
        std::string bytes;
        clap_ostream_t to{&bytes, [](const clap_ostream_t *s, const void *data, std::uint64_t size) { static_cast<std::string *>(s->ctx)->append(static_cast<const char *>(data), size); return std::int64_t(size); }};
        return state->save(plugin, &to) ? bytes : "";
    }
    bool load(const std::string &bytes) const {
        std::pair<const std::string *, std::size_t> at{&bytes, 0};
        clap_istream_t from{&at, [](const clap_istream_t *s, void *data, std::uint64_t size) {
            auto &[text, done] = *static_cast<std::pair<const std::string *, std::size_t> *>(s->ctx);
            const auto n = std::min<std::size_t>(size, text->size() - done);
            std::memcpy(data, text->data() + done, n);
            done += n;
            return std::int64_t(n);
        }};
        return state->load(plugin, &from);
    }
};
static double peak(const std::vector<double> &x, double from = 0, double to = 1) {
    double most = 0;
    for (std::size_t i = std::size_t(from * double(x.size())); i < std::size_t(to * double(x.size())); ++i) most = std::max(most, std::abs(x[i]));
    return most;
}
// The steps of a sound that starts with one of them: which ones are heard in their first half
static std::string steps(const std::vector<double> &x, double each) {
    std::string heard;
    for (int s = 0; (s + 1) * each <= double(x.size()); ++s) heard += peak(x, (s + .1) * each / double(x.size()), (s + .5) * each / double(x.size())) > .02 ? 'x' : '-';
    return heard;
}

int main(int argc, char **argv) {
    void *library = dlopen(argv[1], RTLD_NOW);
    if (!library) return std::fprintf(stderr, "%s\n", dlerror()), 1;
    const auto *entry = static_cast<const clap_plugin_entry_t *>(dlsym(library, "clap_entry"));
    if (!entry || !entry->init(argc > 2 ? argv[2] : argv[1])) return std::fprintf(stderr, "no entry\n"), 1;
    const auto *factory = static_cast<const clap_plugin_factory_t *>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    const auto *about = factory->get_plugin_descriptor(factory, 0);
    char line[200];
    {
        Instance acid(factory, about->id);
        std::printf("%s %s, %u parameters\n", about->name, about->version, acid.params->count(acid.plugin));
        for (const double rate : {44100., 48000., 96000.}) {
            acid.open(rate);
            acid.midi(0x90, 36, 80, 10); acid.midi(0x90, 43, 110, 300);
            const double loud = peak(acid.play(.5));
            acid.midi(0x80, 36, 0); acid.midi(0x80, 43, 0, 1);
            const double after = peak(acid.play(1), .6);
            std::snprintf(line, sizeof line, "%.0f Hz: two notes peak at %.3f, then %.1e", rate, loud, after);
            check(loud > .1 && loud < 1 && after < 1e-6, line);
            acid.close();
        }
    }
    {
        // The transport of the host. The steps 5 and 15 of the first pattern are silent
        Instance acid(factory, about->id);
        const double each = 48000 * 15 / 125.;
        acid.tempo = 125;
        acid.open(48000);
        acid.set("Sequencer", 2); acid.set("Amp Decay", .25);
        check(peak(acid.play(.5)) < 1e-6, "silent as long as the host does not play");
        acid.playing = true;
        const auto first = steps(acid.play(16.05 * each / 48000), each);
        std::snprintf(line, sizeof line, "the pattern with the host: %s", first.c_str());
        check(first.substr(0, 16) == "xxxx-xxxxxxxxx-x", line);
        acid.playing = false;
        check(peak(acid.play(1.5), .8) < 1e-6, "it stops with the host");
        acid.beat = 12 / 4. + 16; acid.playing = true;     // the thirteenth step of the fifth bar
        const auto jumped = steps(acid.play(8.05 * each / 48000), each);
        std::snprintf(line, sizeof line, "from the step 13 of another bar: %s", jumped.c_str());
        check(jumped.substr(0, 8) == "xx-xxxxx" || jumped.substr(0, 8) == "xx-xxxx-", line);
        acid.beat = 0;                                       // a loop of the host, while it plays
        const auto looped = steps(acid.play(6.05 * each / 48000), each);
        std::snprintf(line, sizeof line, "after a jump while it plays: %s", looped.c_str());
        check(looped.substr(0, 6) == "xxxx-x", line);
        acid.close();
    }
    {
        // Controllers, then the state: the parameters and the patterns
        Instance acid(factory, about->id), other(factory, about->id);
        acid.open(48000);
        for (const auto &[status, a, b] : {std::tuple{0xb0, 74, 127}, {0xb1, 71, 0}, {0xb0, 81, 127}, {0xb0, 7, 0}, {0xc0, 6, 0}}) acid.midi(status, a, b);
        acid.play(.05);
        bool good = true;
        for (const auto &[name, wanted] : {std::pair{"Cutoff", 1.}, {"Resonance", 0.}, {"Env Mod", 1.}, {"Volume", 0.}, {"Pattern", 7.}}) if (std::abs(acid.get(name) - wanted) > 1e-3) {
            std::printf("%s is %g and not %g\n", name, acid.get(name), wanted);
            good = false;
        }
        check(good, "the controllers and the program change move the parameters");
        acid.close();
        std::string saved = acid.save();
        const auto at = saved.find("c2A. c2.. c3.S");
        check(at != std::string::npos, "the patterns are in the state");
        if (at != std::string::npos) saved.replace(at, 9, "-2.. G1AS");
        other.open(48000);
        check(other.load(saved) && std::abs(other.get("Cutoff") - 1) < 1e-3 && other.get("Pattern") == 7, "another instance loads the state");
        other.play(.05);
        check(other.save() == saved, "and saves the same one");
        other.set("Volume", .9); other.set("Sequencer", 2); other.set("Pattern", 1); other.play(.05); other.playing = true;
        const auto heard = steps(other.play(.65), 48000 * 15 / 120.);
        std::snprintf(line, sizeof line, "the pattern of the state plays: %s", heard.c_str());
        check(heard.substr(0, 5) == "-xxx-", line);
        other.load(saved.substr(0, 40));
        check(peak(other.play(.5)) > .05, "a state that is cut does not stop it");
        other.close();
    }
    entry->deinit();
    std::printf(failures ? "FAILED\n" : "ok\n");
    return failures ? 1 : 0;
}
