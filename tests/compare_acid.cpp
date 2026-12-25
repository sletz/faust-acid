// The engine of the plugin against the JSFX, on the passage of tests/web_parity.mjs.
//   compare_acid jsfx.f64 WORST_DB RATE FRAMES MOVE...      the moves that `web_parity.mjs moves` writes: FRAME:STATUS:D1:D2, FRAME:CONTROL=VALUE
#include <chrono>
#include <cstdio>
#include "../plugin/AcidHost.h"

int main(int argc, char **argv) {
    using namespace faustacid;
    int bad = 0;
    for (const char *text : firstPatterns) bad += !read(text) || write(*read(text)) != text;
    unsigned seed = 1;
    for (int i = 0; i < 100; ++i) { const auto made = write(invent(seed)); bad += !read(made) || write(*read(made)) != made; }
    if (bad || read("c2.. x")) return std::fprintf(stderr, "the text of a pattern is not read as it is written\n"), 1;

    const double worst = std::atof(argv[2]);
    const int rate = std::atoi(argv[3]), frames = std::atoi(argv[4]), block = 128;
    std::vector<double> theirs(2 * std::size_t(frames), 0.), left(std::size_t(frames), 0.), right(left);
    std::FILE *f = std::fopen(argv[1], "rb");
    if (!f || std::fread(theirs.data(), 8, theirs.size(), f) != theirs.size()) return std::fprintf(stderr, "cannot read %s\n", argv[1]), 2;
    std::fclose(f);
    Acid acid;
    acid.prepare(rate);
    const auto start = std::chrono::steady_clock::now();
    int next = 5;
    for (int t = 0; t < frames; t += block) {
        for (; next < argc && std::atoi(argv[next]) <= t; ++next) {
            int at, status, a, b;
            const char *name = std::strchr(argv[next], ':') + 1, *equal = std::strchr(name, '=');
            if (equal) acid.set(acid.place(std::string(name, equal)), std::atof(equal + 1));
            else if (std::sscanf(argv[next], "%d:%d:%d:%d", &at, &status, &a, &b) == 4) acid.midi(status, a, b);
        }
        acid.render(left.data() + t, right.data() + t, block);
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    double gap = 0, peak = 0, difference = 0, energy = 0;
    for (std::size_t i = 0; i < theirs.size(); ++i) {
        const double x = theirs[i], d = x - (i % 2 ? right : left)[i / 2];
        gap = std::max(gap, std::abs(d)); peak = std::max(peak, std::abs(x)); difference += d * d; energy += x * x;
    }
    const double db = 20 * std::log10(gap / peak);
    std::printf("the plugin against the JSFX: worst difference %.1f dB under the peak (rms %.1f dB), %.1f %% of real time\n", db, 10 * std::log10(difference / energy), 100 * seconds * rate / frames);
    return db <= worst ? 0 : 1;
}
