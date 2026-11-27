// Renders listening examples for the owner into Tests/out/ (not checked in).
// Usage: sh Tests/render.sh. 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V (5 V sits at -0.3 dBFS).
// Files 01-06: step 2. Files step3_*: plate reverb with Wash (R15 in docs/design/step3-reverb.md).
// Every file is measured as it is written; the table is printed at the end. The exit status is
// 1 if a file contains NaN/Inf, exceeds 5 V or has a jump above a quarter of full scale.
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../Source/DubDelay.cpp"
#include "../Source/Engine.cpp"
#include "../Source/Evolve.cpp"
#include "../Source/GrainCloud.cpp"
#include "../Source/PlateReverb.cpp"
#include "../Source/RhythmEngine.cpp"
#include "../Source/TapeCharacter.cpp"
#include "../Source/TapeLooper.cpp"
using namespace dub;
static const int kSr = 48000;
static const double kPi = 3.14159265358979323846;
// Measurements per file. Levels in dBFS (0 dBFS = 5.18 V).
struct Row {
    std::string name;
    double seconds, peakDb, rmsDb, jump, dc, correlation, tail;
    long bad, subnormal;
    bool tailOpen;
};
static std::vector<Row> rows;
static bool failed = false;
static void measure(const std::string &name, const std::vector<float> &lr, double inputUntil) {
    Row r;
    r.name = name;
    size_t frames = lr.size() / 2;
    r.seconds = (double)frames / kSr;
    double peak = 0, sum = 0, mean = 0, ll = 0, rr = 0, cross = 0, jump = 0;
    r.bad = r.subnormal = 0;
    for (size_t i = 0; i < frames; ++i) {
        float l = lr[2 * i], q = lr[2 * i + 1];
        if (!std::isfinite(l) || !std::isfinite(q)) {
            ++r.bad;
            continue;
        }
        r.subnormal += (l != 0.f && std::fabs(l) < FLT_MIN) + (q != 0.f && std::fabs(q) < FLT_MIN);
        peak = std::fmax(peak, std::fmax(std::fabs(l), std::fabs(q)));
        sum += (double)l * l + (double)q * q;
        mean += l + q;
        ll += (double)l * l;
        rr += (double)q * q;
        cross += (double)l * q;
        if (i > 0)
            jump = std::fmax(jump, std::fmax(std::fabs(l - lr[2 * i - 2]), std::fabs(q - lr[2 * i - 1])));
    }
    r.peakDb = peak > 0 ? 20 * std::log10(peak / 5.18) : -999;
    r.rmsDb = sum > 0 ? 10 * std::log10(sum / (2.0 * frames) / (5.18 * 5.18)) : -999;
    r.jump = jump / 5.18; // as a share of full scale
    r.dc = mean / (2.0 * frames);
    r.correlation = ll > 0 && rr > 0 ? cross / std::sqrt(ll * rr) : 0;
    // Tail: time after the last input until the level stays 60 dB below the loudest 100 ms.
    const size_t window = kSr / 10;
    std::vector<double> level;
    for (size_t i = 0; i + window <= frames; i += window) {
        double e = 0;
        for (size_t k = i; k < i + window; ++k)
            e += (double)lr[2 * k] * lr[2 * k] + (double)lr[2 * k + 1] * lr[2 * k + 1];
        level.push_back(e);
    }
    double loudest = 0;
    for (double e : level)
        loudest = std::fmax(loudest, e);
    size_t last = 0; // last window above -60 dB
    for (size_t k = 0; k < level.size(); ++k)
        if (level[k] > loudest * 1e-6)
            last = k + 1;
    r.tailOpen = last >= level.size();
    r.tail = (double)last * window / kSr - inputUntil;
    if (r.tail < 0)
        r.tail = 0;
    if (r.bad || peak > 5.0 || r.jump > .25)
        failed = true;
    rows.push_back(r);
}
static void printTable() {
    std::puts("\nfile                                                    |   s | peak dBFS | RMS dBFS | "
              "largest jump | DC (V)   | L/R corr | tail to -60 dB | NaN/Inf | denormal | verdict");
    for (const Row &r : rows) {
        char tail[32];
        std::snprintf(tail, sizeof tail, r.tailOpen ? "> %.0f s" : "%.1f s", r.tail);
        bool ok = !r.bad && r.peakDb <= -.3 + 1e-3 && r.jump <= .25 && !r.subnormal;
        std::printf("%-55s | %3.0f | %9.2f | %8.1f | %10.3f FS | %+.1e | %+8.2f | %14s | %7ld | %8ld | %s\n",
                    r.name.c_str(), r.seconds, r.peakDb, r.rmsDb, r.jump, r.dc, r.correlation, tail,
                    r.bad, r.subnormal, ok ? "ok" : "CHECK");
    }
}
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
    // The engine owns reverb memory, as on the device. SPACE and Wash stay at 0 here, so the
    // reverb is off and these files are what they were before step 3.
    std::vector<float> mem((size_t)(2 + 6) * kSr * 2 + 32, 0.f), out,
        rev(PlateReverb::floatsNeeded((float)kSr), 0.f);
    Engine e;
    e.init(mem.data() + 16, 2u * kSr, 6u * kSr, (float)kSr, rev.data());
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
    measure(name, out, inputUntil);
    writeWav("out/" + name + ".wav", out);
}
// ---- Step 3: plate reverb with Wash ------------------------------------------------------------
// A D minor chord stab every 2 s (one bar at 120 BPM), decaying, about 2 V peak.
static float stab2(int i, double until) {
    static const double f[3] = {146.83, 174.61, 220.0}; // D minor
    double t = (double)i / kSr;
    if (t >= until)
        return 0;
    double local = std::fmod(t, 2.0), env = std::exp(-local * 7.0) * (local < .004 ? local / .004 : 1);
    double s = 0;
    for (int k = 0; k < 3; ++k)
        s += std::sin(2 * kPi * f[k] * t) + .4 * std::sin(4 * kPi * f[k] * t) +
             .2 * std::sin(6 * kPi * f[k] * t);
    return (float)(s * env * .6);
}
struct Reverb {
    float space = 0, decay = .4f, damping = .6f, wash = 0, feedback = .7f, directDip = .6f;
    bool strongWash = false;
    double seconds = 40, inputUntil = 20;
    // The rest of the setting; the defaults are the typical dub setting described below.
    float mix = .5f, dub = .45f, drift = .3f, lowpass = 2500, highpass = 200, bpm = 120;
    int division = 4;
};
// A typical dub setting: 1/8 dotted, Feedback 70, DUB DELAY 45, MIX 50, ping pong, Lowpass 2500,
// Highpass 200, DRIFT 30 (the owner's test preset with MIX 50).
static void renderReverb(const std::string &name, Reverb s) {
    std::vector<float> mem((size_t)(2 + 6) * kSr * 2 + 32, 0.f), out,
        rev(PlateReverb::floatsNeeded((float)kSr), 0.f);
    Engine e;
    e.reverb.strongWash = s.strongWash; // tuning switches: set before the engine starts
    e.directDip = s.directDip;
    e.init(mem.data() + 16, 2u * kSr, 6u * kSr, (float)kSr, rev.data());
    auto &c = e.c;
    c.mix = s.mix;
    c.dub = s.dub;
    c.drift = s.drift;
    c.repeat = 0;
    c.chaos = 0;
    c.lowpass = s.lowpass;
    c.highpass = s.highpass;
    c.division = s.division;
    c.ping = true;
    c.bpm = s.bpm;
    c.feedback = s.feedback;
    c.space = s.space;
    c.reverbDecay = s.decay;
    c.damping = s.damping;
    c.wash = s.wash;
    int n = (int)(s.seconds * kSr);
    out.reserve((size_t)n * 2);
    for (int i = 0; i < n; ++i) {
        if (i % 24 == 0)
            e.prepare();
        float x = stab2(i, s.inputUntil);
        Stereo y = e.process({x, x});
        out.push_back(y.l);
        out.push_back(y.r);
    }
    measure(name, out, s.inputUntil);
    writeWav("out/" + name + ".wav", out);
}
static std::string three(int percent) {
    char b[8];
    std::snprintf(b, sizeof b, "%03d", percent);
    return b;
}
static void renderStep3() {
    renderReverb("step3_01_reference_space_000", Reverb());
    for (int space : {30, 60, 100}) {
        Reverb s;
        s.space = space * .01f;
        renderReverb("step3_02_space_" + three(space), s);
    }
    for (int decay : {30, 60, 100}) {
        Reverb s;
        s.space = .6f;
        s.decay = decay * .01f;
        renderReverb("step3_03_reverb_decay_" + three(decay) + "_space_060", s);
    }
    for (int damping : {0, 30, 60, 100}) {
        Reverb s;
        s.space = .6f;
        s.damping = damping * .01f;
        renderReverb("step3_04_damping_" + three(damping) + "_space_060", s);
    }
    for (int space : {0, 60})
        for (int wash : {0, 50, 100}) {
            Reverb s;
            s.space = space * .01f;
            s.wash = wash * .01f;
            renderReverb(std::string(space ? "step3_06" : "step3_05") + "_wash_" + three(wash) +
                             "_space_" + three(space),
                         s);
        }
    for (int space : {0, 60}) { // the stronger Wash law, for comparison with 05/06 wash_100
        Reverb s;
        s.space = space * .01f;
        s.wash = 1;
        s.strongWash = true;
        renderReverb("step3_07_strong_wash_100_space_" + three(space), s);
    }
    for (int dip : {60, 0}) { // SPACE 100: direct sound steps back (60) or stays as loud (0)
        Reverb s;
        s.space = 1;
        s.directDip = dip * .01f;
        renderReverb("step3_08_space_100_direct_dip_" + three(dip), s);
    }
    // Extremes, 60 s each (20 s of stabs, 40 s of tail).
    {
        Reverb s;
        s.seconds = 60;
        s.space = 1;
        s.decay = 1;
        s.damping = 0;
        s.wash = 1;
        s.feedback = .99f;
        renderReverb("step3_09_extreme_all_100_damping_000_feedback_099", s);
        s.feedback = 1.10f;
        renderReverb("step3_09_extreme_all_100_damping_000_feedback_110_hold", s);
        s.feedback = .9f;
        renderReverb("step3_09_extreme_all_100_damping_000_feedback_090", s);
        s.strongWash = true;
        renderReverb("step3_09_extreme_strong_wash_all_100_damping_000_feedback_090", s);
        s.feedback = .5f;
        renderReverb("step3_09_extreme_strong_wash_all_100_damping_000_feedback_050", s);
    }
    // The setting in which the host tests found the stronger Wash law building a standing tone
    // on its own: shortest delay (1/16 at 240 BPM), delay filters wide open, no DRIFT, DUB DELAY
    // and MIX 100, Feedback 70, SPACE, Wash and Reverb decay 100, Damping 0. Three minutes:
    // 20 s of stabs, then nothing. The first file is the same with the safe law.
    for (int strong = 0; strong < 2; ++strong) {
        Reverb s;
        s.seconds = 180;
        s.space = 1;
        s.decay = 1;
        s.damping = 0;
        s.wash = 1;
        s.feedback = .7f;
        s.mix = 1;
        s.dub = 1;
        s.drift = 0;
        s.lowpass = 16000;
        s.highpass = 10;
        s.bpm = 240;
        s.division = 0;
        s.strongWash = strong != 0;
        renderReverb(std::string("step3_10_drone_test_") + (strong ? "strong" : "safe") +
                         "_wash_100_short_delay_filters_open_3_minutes",
                     s);
    }
    // The setting the owner liked on the device (b6): SPACE 35, Reverb decay 40, Feedback 55,
    // here with the darker tuning of b7 at four Damping values, and with Wash 50.
    for (int damping : {0, 30, 60, 100}) {
        Reverb s;
        s.space = .35f;
        s.decay = .4f;
        s.feedback = .55f;
        s.damping = damping * .01f;
        renderReverb("step3_11_space_035_decay_040_feedback_055_damping_" + three(damping), s);
    }
    {
        Reverb s;
        s.space = .35f;
        s.decay = .4f;
        s.feedback = .55f;
        s.wash = .5f;
        renderReverb("step3_11_space_035_decay_040_feedback_055_wash_050", s);
    }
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
    renderStep3();
    printTable();
    if (failed)
        std::puts("\nCHECK: at least one file has NaN/Inf, exceeds 5 V or jumps by more than a "
                  "quarter of full scale");
    return failed ? 1 : 0;
}
