// Renders listening examples for the owner into Tests/out/ (not checked in).
// Usage: sh Tests/render.sh. 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V (5 V sits at -0.3 dBFS).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../Source/DubDelay.cpp"
#include "../Source/Engine.cpp"
#include "../Source/RhythmEngine.cpp"
#include "../Source/TapeCharacter.cpp"
#include "../Source/TapeLooper.cpp"
using namespace dub;
static const int kSr = 48000;
static const double kPi = 3.14159265358979323846;
static void writeWav(const std::string &path, const std::vector<float> &lr) {
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
        std::exit(1);
    }
    uint32_t bytes = (uint32_t)lr.size() * 2, u32;
    uint16_t u16;
    std::fwrite("RIFF", 1, 4, f);
    u32 = 36 + bytes, std::fwrite(&u32, 4, 1, f);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32 = 16, std::fwrite(&u32, 4, 1, f);
    u16 = 1, std::fwrite(&u16, 2, 1, f);
    u16 = 2, std::fwrite(&u16, 2, 1, f);
    u32 = kSr, std::fwrite(&u32, 4, 1, f);
    u32 = kSr * 4, std::fwrite(&u32, 4, 1, f);
    u16 = 4, std::fwrite(&u16, 2, 1, f);
    u16 = 16, std::fwrite(&u16, 2, 1, f);
    std::fwrite("data", 1, 4, f);
    std::fwrite(&bytes, 4, 1, f);
    for (float v : lr) {
        float s = v / 5.18f;
        s = s > 1 ? 1 : (s < -1 ? -1 : s);
        int16_t i = (int16_t)std::lrintf(s * 32767.f);
        std::fwrite(&i, 2, 1, f);
    }
    std::fclose(f);
    std::printf("wrote %s (%.0f s)\n", path.c_str(), lr.size() / 2.0 / kSr);
}
// A minor-seventh chord stab every two bars at 120 BPM (4 s), decaying, about 2 V peak.
static float stab(int i, double until) {
    static const double f[4] = {146.83, 174.61, 220.0, 261.63}; // D minor 7
    double t = (double)i / kSr;
    if (t >= until)
        return 0;
    double local = std::fmod(t, 4.0), env = std::exp(-local * 7.0) * (local < .004 ? local / .004 : 1);
    double s = 0;
    for (int k = 0; k < 4; ++k) // slightly bright: fundamental plus two harmonics
        s += std::sin(2 * kPi * f[k] * t) + .4 * std::sin(4 * kPi * f[k] * t) +
             .2 * std::sin(6 * kPi * f[k] * t);
    return (float)(s * env * .45);
}
struct Setup {
    int type = 0;
    float resonance = 0, saturation = 0, tone = 0, feedback = .7f;
};
template <class F> static void render(const std::string &name, double seconds, double inputUntil,
                                      Setup s, F automate) {
    std::vector<float> mem((size_t)(2 + 6) * kSr * 2 + 32, 0.f), out;
    Engine e;
    e.init(mem.data() + 16, 2u * kSr, 6u * kSr, (float)kSr);
    auto &c = e.c;
    // The owner's test preset "Dub Machine Test": MIX 40, DUB DELAY 45, DRIFT 30, 1/8 dotted,
    // ping pong, Lowpass 2500, Highpass 200.
    c.mix = .4f;
    c.dub = .45f;
    c.drift = .3f;
    c.repeat = 0;
    c.chaos = 0;
    c.lowpass = 2500;
    c.highpass = 200;
    c.division = 4;
    c.ping = true;
    c.bpm = 120;
    c.filterType = s.type;
    c.resonance = s.resonance;
    c.saturation = s.saturation;
    c.tone = s.tone;
    c.feedback = s.feedback;
    int n = (int)(seconds * kSr);
    out.reserve((size_t)n * 2);
    for (int i = 0; i < n; ++i) {
        if (i % 24 == 0) {
            automate(c, (double)i / kSr);
            e.prepare();
        }
        float x = stab(i, inputUntil);
        Stereo y = e.process({x, x});
        out.push_back(y.l);
        out.push_back(y.r);
    }
    writeWav("out/" + name + ".wav", out);
}
int main() {
    auto none = [](Controls &, double) {};
    static const char *const types[4] = {"Soft", "LP", "BP", "HP"};
    render("01_reference_like_0.1.1", 16, 8, Setup(), none);
    for (int t = 1; t < 4; ++t)
        for (int r : {0, 50, 100}) {
            Setup s;
            s.type = t;
            s.resonance = r * .01f;
            render(std::string("02_type_") + types[t] + "_resonance_" + std::to_string(r), 16, 8, s,
                   none);
        }
    for (int sat : {0, 50, 100}) {
        Setup s;
        s.saturation = sat * .01f;
        s.feedback = .85f;
        render("03_saturation_" + std::to_string(sat) + "_feedback_85", 20, 8, s, none);
    }
    for (int t = 0; t < 4; ++t)
        for (int sat : {0, 50}) {
            Setup s;
            s.type = t;
            s.resonance = t ? .3f : 0;
            s.saturation = sat * .01f;
            s.feedback = 1.10f;
            render(std::string("04_feedback_110_") + types[t] + "_saturation_" + std::to_string(sat),
                   60, 8, s, none);
        }
    {
        Setup s; // feedback 110 for 30 s, then pulled back to 80: the wash decays again
        s.feedback = 1.10f;
        s.saturation = .3f;
        render("05_feedback_110_then_80", 50, 8, s,
               [](Controls &c, double t) { c.feedback = t < 30 ? 1.10f : .8f; });
    }
    for (int t : {0, 1}) {
        Setup s; // TONE swept dark -> bright -> dark over the held echoes
        s.type = t;
        s.feedback = .9f;
        render(std::string("06_tone_sweep_") + types[t], 32, 24, s, [](Controls &c, double t) {
            c.tone = (float)std::sin(2 * kPi * t / 16.0 - kPi / 2);
        });
    }
    return 0;
}
