// Runs a JSFX, unmodified, through ysfx (https://github.com/JoepVanlier/ysfx) and writes what it plays.
//
//   render_jsfx FILE.jsfx OUT.f64 RATE FRAMES [slider=INDEX:VALUE]... [EVENT]...
//
// An EVENT is FRAME:STATUS:DATA1:DATA2, in decimal: 0:144:60:100 plays C4 at the first frame, 48000:176:64:127 presses the
// pedal after a second. slider=1:0.5 sets slider1 before the first frame; slider=1:0.5@4800 moves it at the block of that frame.
// play=BPM:BEAT@FRAME starts the transport of the host at the block of that frame, bpm=BPM sets its tempo.
// BLOCK (default 64) is the size of the blocks. OUT.f64 has the two outputs, one frame after the other, raw, in double precision.
#include "ysfx.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct Event { long frame; unsigned char data[3]; };
struct Move { long frame; int slider; double value; };

static void report(intptr_t, ysfx_log_level level, const char *message) {
    if (level != ysfx_log_info) fprintf(stderr, "ysfx: %s\n", message);
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: render_jsfx FILE.jsfx OUT.f64 RATE FRAMES [slider=I:V[@FRAME]]... [FRAME:STATUS:D1:D2]...\n"); return 2; }
    const char *path = argv[1];
    const double rate = atof(argv[3]);
    const long frames = atol(argv[4]);
    const int block = getenv("BLOCK") ? atoi(getenv("BLOCK")) : 64;

    std::vector<Event> events;
    std::vector<Move> moves;
    double bpm = 120, beat = 0;
    long start = -1;
    for (int i = 5; i < argc; ++i) {
        long f; int s, a, b; double v;
        if (sscanf(argv[i], "slider=%d:%lf@%ld", &s, &v, &f) == 3) moves.push_back({f, s, v});
        else if (sscanf(argv[i], "slider=%d:%lf", &s, &v) == 2) moves.push_back({-1, s, v});
        else if (sscanf(argv[i], "play=%lf:%lf@%ld", &bpm, &beat, &start) == 3 || sscanf(argv[i], "bpm=%lf", &bpm) == 1) continue;
        else if (sscanf(argv[i], "%ld:%d:%d:%d", &f, &s, &a, &b) == 4) events.push_back({f, {(unsigned char)s, (unsigned char)a, (unsigned char)b}});
        else { fprintf(stderr, "what is %s?\n", argv[i]); return 2; }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event &x, const Event &y) { return x.frame < y.frame; });

    ysfx_config_t *config = ysfx_config_new();
    ysfx_register_builtin_audio_formats(config);
    ysfx_set_log_reporter(config, report);
    ysfx_guess_file_roots(config, path);
    ysfx_t *fx = ysfx_new(config);
    if (!ysfx_load_file(fx, path, 0) || !ysfx_compile(fx, ysfx_compile_no_gfx)) { fprintf(stderr, "cannot compile %s\n", path); return 1; }
    ysfx_set_sample_rate(fx, rate);
    ysfx_set_block_size(fx, block);
    ysfx_set_midi_capacity(fx, 1 << 16, true);
    for (const Move &m : moves) if (m.frame < 0) ysfx_slider_set_value(fx, m.slider - 1, m.value, true);
    ysfx_init(fx);

    std::vector<double> left(block), right(block), out;
    out.reserve(2 * frames);
    size_t e = 0;
    for (long done = 0; done < frames; done += block) {
        const int n = (int)std::min<long>(block, frames - done);
        for (const Move &m : moves) if (m.frame >= done && m.frame < done + n) ysfx_slider_set_value(fx, m.slider - 1, m.value, true);
        for (; e < events.size() && events[e].frame < done + n; ++e) {
            ysfx_midi_event_t midi{};
            midi.offset = (uint32_t)(events[e].frame - done);
            midi.size = 3;
            midi.data = events[e].data;
            ysfx_send_midi(fx, &midi);
        }
        ysfx_time_info_t time{};
        time.tempo = bpm;
        const bool playing = start >= 0 && done + n > start;
        time.playback_state = playing ? ysfx_playback_playing : ysfx_playback_stopped;
        time.beat_position = playing ? beat + std::max(0L, done - start) * bpm / 60 / rate : 0;
        time.time_position = time.beat_position * 60 / bpm;
        time.time_signature[0] = time.time_signature[1] = 4;
        ysfx_set_time_info(fx, &time);
        double *outs[2] = {left.data(), right.data()};
        ysfx_process_double(fx, nullptr, outs, 0, 2, n);
        for (int i = 0; i < n; ++i) { out.push_back(left[i]); out.push_back(right[i]); }
    }
    FILE *file = fopen(argv[2], "wb");
    if (!file || fwrite(out.data(), sizeof(double), out.size(), file) != out.size()) { fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
    fclose(file);
    ysfx_free(fx);
    ysfx_config_free(config);
}
