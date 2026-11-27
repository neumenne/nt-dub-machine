// Host tests for build b11 (plan step 4): EVOLVE, four slow random curves on the bar grid that
// move TONE / Resonance, Feedback / SPACE, Drift and Stereo width (docs/design/step4-evolve.md).
//
// Through the real adapter (Source/main.cpp, firmware faked by Tests/nt_fake.h) and at the
// engine, against the frozen b10 engine (Tests/refb10), which has no EVOLVE at all.
// Build with -ffp-contract=off: E1 and E10 compare with the b10 engine bit by bit.
//
// White box: the engine and the Evolver are read from the inside (segment starts, bar counter,
// effective controls, smoothed delay time). For that, `class` and `private` are redefined while
// the sources are included; nothing else changes (one translation unit, the same layout).
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2 (10 minute
// runs, the full grid of E5, the long soak, the CPU estimate) and writes the listening files
// Tests/out/step4_*.wav.
//
// A failed expectation is printed and counted and the run continues; the exit status is 1 if
// anything failed. "REPORT" lines are measurements without a pass criterion. Levels in volts.
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <math.h>
#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>
#include "nt_fake.h"
#define class struct
#define private public
#include "../Source/Plugin.cpp"
#include "refb10/Engine.cpp"
#undef private
#undef class

static long checks = 0;
static int failures = 0, failedHere = 0;
static const char *testName = "";
// Harness sanity: stops the run.
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "FAIL (fatal) %s line %d: %s\n", testName, __LINE__, #x);         \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)
// A measured criterion: counted, the run goes on.
#define EXPECT(x)                                                                                  \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            ++failures;                                                                            \
            ++failedHere;                                                                          \
            std::printf("     FAIL %s line %d: %s\n", testName, __LINE__, #x);                     \
        }                                                                                          \
    } while (0)

namespace st4 {
using dub::Stereo;
static bool soak = false;
static void begin(const char *name) {
    testName = name;
    failedHere = 0;
}
static void verdict(const char *text) {
    std::printf("%s %s: %s\n", failedHere ? "FAIL" : "PASS", testName, text);
}
enum { kSr = 48000 };
static const double kPi = 3.14159265358979323846;
static bool subnormal(float v) {
    return v != 0.f && std::fabs(v) < FLT_MIN;
}
static double dB(double ratio) {
    return ratio > 0 ? 20 * std::log10(ratio) : -999.0;
}
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed) {}
    uint32_t next() {
        s = s * 1664525u + 1013904223u;
        return s >> 8;
    }
    int range(int lo, int hi) { // inclusive
        return lo + (int)(next() % (uint32_t)(hi - lo + 1));
    }
    float bipolar() {
        s = s * 1664525u + 1013904223u;
        return (int32_t)s * (1.f / 2147483648.f);
    }
};

// ---- test signals ------------------------------------------------------------------------------
// A minor 7 (A2 C3 E3 G3): sine plus a saw limited to six harmonics per note. Left A2 + C3, right
// E3 + G3 (as in test_b10.cpp).
static std::vector<float> chordL, chordR;
static double note(double f, double t) {
    double s = .6 * std::sin(2 * kPi * f * t);
    for (int h = 1; h <= 6; ++h)
        s += .4 * (2 / kPi) * ((h & 1) ? 1.0 : -1.0) * std::sin(2 * kPi * h * f * t) / h;
    return s;
}
static void makeChord(double seconds) {
    size_t n = (size_t)(seconds * kSr);
    chordL.resize(n);
    chordR.resize(n);
    for (size_t i = 0; i < n; ++i) {
        double t = (double)i / kSr, fade = t < .02 ? t / .02 : 1.0;
        chordL[i] = (float)(fade * .6 * (note(110.0, t) + note(130.81, t)));
        chordR[i] = (float)(fade * .6 * (note(164.81, t) + note(196.0, t)));
    }
}
// The chord, 2 s on and 6 s off (4 bars at 120 BPM), with 20 ms fades.
static Stereo gatedChord(long i) {
    long k = i % (8L * kSr);
    float g = 0;
    if (k < 2L * kSr) {
        float a = k / (.02f * kSr), b = (2L * kSr - k) / (.02f * kSr);
        g = fminf(1.f, fminf(a, b));
    }
    size_t j = (size_t)i % chordL.size();
    return {g * chordL[j], g * chordR[j]};
}
static Stereo chordAt(long i) {
    size_t j = (size_t)i % chordL.size();
    return {chordL[j], chordR[j]};
}
enum Source { kSilence, kChord, kStab, kNoise, kDc, kClicks, kGated, kSources };

// ---- one plug-in instance with its host (as test_b10.cpp) --------------------------------------
struct Unit {
    enum { kGuard = 8 };
    const _NT_factory *fac;
    _NT_algorithmRequirements req;
    std::vector<uint64_t> sram;
    std::vector<float> dram;
    std::vector<int16_t> vmem;
    int16_t *v;
    Algorithm *a;
    std::vector<float> buses;
    int frames;
    long pos = 0;
    float outL[64], outR[64];
    float peak = 0;
    long bad = 0, tiny = 0;
    Source source = kSilence;
    Rng noise{4711};
    Unit(const Unit &) = delete;
    explicit Unit(int blockFrames = 24, int32_t loopSeconds = 8) : frames(blockFrames) {
        fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
        CHECK(fac && frames % 4 == 0 && frames <= 64);
        req = _NT_algorithmRequirements();
        fac->calculateRequirements(req, &loopSeconds);
        CHECK(req.numParameters == pCount && req.dram % 4 == 0);
        sram.assign((req.sram + 7) / 8 + 2, 0xa5a5a5a5a5a5a5a5ull);
        dram.assign(req.dram / 4 + 64, 12345.f);
        _NT_algorithmMemoryPtrs ptrs{(uint8_t *)sram.data(), (uint8_t *)dram.data(), nullptr,
                                     nullptr};
        a = static_cast<Algorithm *>(fac->construct(ptrs, req, &loopSeconds));
        vmem.assign(pCount + 2 * kGuard, 0x5a5a);
        v = vmem.data() + kGuard;
        for (int i = 0; i < pCount; ++i)
            v[i] = a->parameters[i].def;
        a->v = v;
        buses.assign((size_t)kNT_lastBus * frames, 0.f);
    }
    dub::Engine &e() {
        return a->engine;
    }
    bool guardsIntact() const {
        for (int i = 0; i < kGuard; ++i)
            if (vmem[i] != 0x5a5a || vmem[vmem.size() - 1 - i] != 0x5a5a)
                return false;
        for (int i = 0; i < 64; ++i)
            if (dram[dram.size() - 1 - i] != 12345.f)
                return false;
        return sram[sram.size() - 1] == 0xa5a5a5a5a5a5a5a5ull;
    }
    void input(long i, float &l, float &r) {
        l = r = 0;
        switch (source) {
        case kChord:
            l = chordL[(size_t)i % chordL.size()];
            r = chordR[(size_t)i % chordR.size()];
            break;
        case kStab: {
            long k = i % (kSr / 2);
            float env = k < 48 ? k / 48.f : expf(-(k - 48) / (kSr * .06f));
            l = 2.5f * env * chordL[(size_t)(kSr + k) % chordL.size()];
            r = 2.5f * env * chordR[(size_t)(kSr + k) % chordR.size()];
            break;
        }
        case kNoise:
            l = 10.f * noise.bipolar();
            r = 10.f * noise.bipolar();
            break;
        case kDc:
            l = 3.f;
            r = -2.f;
            break;
        case kClicks:
            l = (i % 4801) == 0 ? 10.f : 0.f;
            r = (i % 7001) == 0 ? -10.f : 0.f;
            break;
        case kGated: {
            Stereo s = gatedChord(i);
            l = s.l;
            r = s.r;
            break;
        }
        default:
            break;
        }
    }
    void block() {
        std::fill(buses.begin(), buses.end(), 0.f);
        for (int i = 0; i < frames; ++i) {
            input(pos + i, buses[(size_t)i], buses[(size_t)frames + i]);
            buses[(size_t)2 * frames + i] = ((pos + i) % 5760) < 240 ? 5.f : 0.f; // 125 BPM, 4 PPQN
        }
        fac->step(a, buses.data(), frames / 4);
        for (int i = 0; i < frames; ++i) {
            outL[i] = buses[(size_t)12 * frames + i];
            outR[i] = buses[(size_t)13 * frames + i];
            float m = fmaxf(fabsf(outL[i]), fabsf(outR[i]));
            if (!(m <= 5.f))
                ++bad;
            else if (m > peak)
                peak = m;
            tiny += subnormal(outL[i]) + subnormal(outR[i]);
        }
        pos += frames;
    }
    void run(long blocks) {
        for (long k = 0; k < blocks; ++k)
            block();
    }
    long blocksFor(double s) const {
        return (long)std::ceil(s * kSr / frames);
    }
    // The EVOLVE marker as drawn and its colour. b16 (step 7): a tiny tag "EVO S" (32 bars or
    // slower) or "EVO F" in the tag column at x 222 (y 18..50); the word is checked against
    // the rate. Any other text starting with "EVO" anywhere is a fault.
    bool marker(int &colour) {
        fake::clearScreen();
        fac->draw(a);
        bool found = false;
        const char *want = v[pEvolveRate] >= 3 ? "EVO S" : "EVO F";
        for (const fake::Text &t : fake::drawn)
            if (t.s.compare(0, 3, "EVO") == 0) {
                CHECK(!found && t.x == 222 && t.y >= 18 && t.y <= 50 && t.s == want &&
                      t.size == kNT_textTiny);
                found = true;
                colour = t.colour;
            }
        return found;
    }
};

// ---- an engine with its own memory, prepare() every `frames` samples -------------------------
template <class E> struct Rig {
    std::vector<float> mem, rev;
    E e;
    long n = 0;
    int frames;
    Rig(const Rig &) = delete;
    explicit Rig(int sr = kSr, bool reverb = true, int frames_ = 24, int loopSeconds = 4)
        : mem((size_t)(loopSeconds + 6) * sr * 2 + 32, 0.f),
          rev(reverb ? dub::PlateReverb::floatsNeeded((float)sr) + 32 : 0, 12345.f),
          frames(frames_) {
        e.init(mem.data() + 16, (uint32_t)(loopSeconds * sr), 6u * sr, (float)sr,
               reverb ? rev.data() + 16 : nullptr);
    }
    bool blockStart() const {
        return n % frames == 0;
    }
    Stereo step(Stereo in, float clk = 0, float rst = 0) {
        if (n % frames == 0)
            e.prepare();
        ++n;
        return e.process(in, clk, rst);
    }
    long tinyInMemory() const {
        long t = 0;
        for (float x : mem)
            t += subnormal(x);
        for (float x : rev)
            t += subnormal(x);
        return t;
    }
};
typedef Rig<dub::Engine> Rig11;
typedef Rig<refb10::Engine> Rig10;

// 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V (as the other suites), with the usual measurements.
static void writeWav(const char *name, const std::vector<float> &lr, const char *what) {
    std::string path = std::string("out/") + name + ".wav";
    size_t n = lr.size() / 2;
    double peak = 0, sum = 0, mean = 0, ll = 0, rr = 0, cross = 0, jump = 0;
    long bad = 0, tiny = 0;
    for (size_t i = 0; i < n; ++i) {
        float l = lr[2 * i], r = lr[2 * i + 1];
        if (!std::isfinite(l) || !std::isfinite(r)) {
            ++bad;
            continue;
        }
        tiny += subnormal(l) + subnormal(r);
        peak = std::fmax(peak, std::fmax(std::fabs(l), std::fabs(r)));
        sum += (double)l * l + (double)r * r;
        mean += l + r;
        ll += (double)l * l;
        rr += (double)r * r;
        cross += (double)l * r;
        if (i)
            jump = std::fmax(jump, std::fmax(std::fabs(l - lr[2 * i - 2]), std::fabs(r - lr[2 * i - 1])));
    }
    FILE *f = std::fopen(path.c_str(), "wb");
    if (f) {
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
        for (float x : lr) {
            double s = std::isfinite(x) ? x / 5.18 : 0.0;
            int16_t q = (int16_t)std::lrint(std::fmax(-1.0, std::fmin(1.0, s)) * 32767.0);
            std::fwrite(&q, 2, 1, f);
        }
        std::fclose(f);
    }
    std::printf("     WAV %s Tests/%s | %.1f s | peak %.2f dBFS | RMS %.1f dBFS | largest jump %.3f "
                "FS | DC %+.1e V | L/R corr %+.2f | NaN/Inf %ld | denormal %ld | %s\n",
                f ? "written" : "NOT written (no Tests/out?)", path.c_str(), (double)n / kSr,
                peak > 0 ? 20 * std::log10(peak / 5.18) : -999.0,
                sum > 0 ? 10 * std::log10(sum / (2.0 * n) / (5.18 * 5.18)) : -999.0, jump / 5.18,
                n ? mean / (2.0 * n) : 0.0, ll > 0 && rr > 0 ? cross / std::sqrt(ll * rr) : 0.0,
                bad, tiny, what);
    EXPECT(bad == 0 && tiny == 0 && peak <= 5.0 && 20 * std::log10(peak / 5.18) <= -.3);
}

// Click detector of the earlier suites: largest single-sample step of the stereo output.
struct Track {
    float pl = 0, pr = 0, step = 0;
    void feed(float l, float r) {
        step = fmaxf(fabsf(l - pl), fabsf(r - pr));
        pl = l;
        pr = r;
    }
};
static float clickBar(float steadyA, float steadyB) {
    return 2.f * fmaxf(steadyA, steadyB) + .011f;
}

// ---- controls ----------------------------------------------------------------------------------
template <class C> static void automateAll(C &c, Rng &r) {
    static const int ppqn[3] = {1, 4, 24};
    c.freeze = r.range(0, 22) == 0;
    c.overdub = r.range(0, 1);
    c.reverse = r.range(0, 6) == 0;
    c.speed = .25f + r.range(0, 175) * .01f;
    c.dub = r.range(0, 100) * .01f;
    c.feedback = r.range(0, 110) * .01f;
    c.repeat = r.range(0, 100) * .01f;
    c.chaos = r.range(0, 100) * .01f;
    c.drift = r.range(0, 100) * .01f;
    c.mix = r.range(0, 100) * .01f;
    c.width = r.range(0, 150) * .01f;
    c.division = r.range(0, 9);
    c.loop = r.range(0, 6);
    c.record = r.range(0, 1);
    c.clear = r.range(0, 30) == 0;
    c.run = r.range(0, 28) != 0;
    c.bpm = (float)r.range(40, 240);
    c.lowpass = (float)r.range(200, 16000);
    c.highpass = (float)r.range(10, 2000);
    c.density = r.range(0, 2);
    c.complexity = r.range(0, 3);
    c.external = r.range(0, 4) == 0;
    c.ppqn = ppqn[r.range(0, 2)];
    c.seed = r.range(1, 9);
    c.reset = r.range(0, 36) == 0;
    c.filterType = r.range(0, 3);
    c.tone = r.range(-100, 100) * .01f;
    c.resonance = r.range(0, 100) * .01f;
    c.saturation = r.range(0, 100) * .01f;
    c.space = r.range(0, 2) ? r.range(0, 100) * .01f : 0.f;
    c.reverbDecay = r.range(0, 100) * .01f;
    c.damping = r.range(0, 100) * .01f;
    c.wash = r.range(0, 2) ? r.range(0, 100) * .01f : 0.f;
    c.ping = r.range(0, 3) != 0;
}
// The EVOLVE controls of a b11 engine, anything but on: depth "0" in every spelling.
static void evolveOff(dub::Controls &c, Rng &r) {
    static const int rates[] = {4, 8, 16, 32, 64, 1, 0, -3, 1000};
    const float nan = std::numeric_limits<float>::quiet_NaN(),
                inf = std::numeric_limits<float>::infinity();
    const float off[] = {0.f, 0.f, 0.f, -0.f, -1.f, -1e-6f, nan, -inf};
    c.evolve = off[r.range(0, 7)];
    c.evolveRate = rates[r.range(0, 8)];
    c.evolveTone = r.range(0, 1);
    c.evolveFeedback = r.range(0, 1);
    c.evolveSpace = r.range(0, 1);
    c.evolveDrift = r.range(0, 1);
    c.evolveWidth = r.range(0, 1);
}
template <class C> static void copyControls(C &to, const dub::Controls &c) {
    to.loop = c.loop, to.division = c.division, to.density = c.density;
    to.complexity = c.complexity, to.seed = c.seed, to.ppqn = c.ppqn;
    to.repeat = c.repeat, to.drift = c.drift, to.dub = c.dub, to.chaos = c.chaos, to.mix = c.mix;
    to.bpm = c.bpm, to.feedback = c.feedback, to.lowpass = c.lowpass, to.highpass = c.highpass;
    to.speed = c.speed, to.width = c.width, to.filterType = c.filterType, to.tone = c.tone;
    to.resonance = c.resonance, to.saturation = c.saturation, to.space = c.space;
    to.reverbDecay = c.reverbDecay, to.damping = c.damping, to.wash = c.wash;
    to.freeze = c.freeze, to.reverse = c.reverse, to.overdub = c.overdub, to.record = c.record;
    to.clear = c.clear, to.run = c.run, to.reset = c.reset, to.external = c.external;
    to.ping = c.ping;
}
// The owner's setting (b6 listening test): SPACE 35, Reverb decay 40, Damping 60, Feedback 55.
static void ownerSetting(int16_t *v) {
    for (int i = 0; i < pCount; ++i)
        v[i] = parameters[i].def;
    v[pSpace] = 35;
    v[pReverbDecay] = 40;
    v[pDamping] = 60;
    v[pFeedback] = 55;
    v[pOutputMode] = 1;
}
static int rateIndex(int bars) {
    for (int k = 0; k < 5; ++k)
        if (evolveRateBars[k] == bars)
            return k;
    CHECK(false);
    return 0;
}

// ---- curve helpers -----------------------------------------------------------------------------
// The largest step of curve i per block of n samples that its current segment allows: the
// smoothstep slope is at most 1.5 x (to - from) per segment. Allowed on top: 10 % tempo error
// (a measured external clock) and 0.001 bar, the position Evolver::block holds back at the end
// of a bar (barFrac stops at 0.999) and makes up at the downbeat.
static double slopeBound(const dub::Evolver &ev, int i, int n, double beatSamples) {
    const dub::Evolver::Curve &c = ev.curve[i];
    double bar = 4.0 * beatSamples;
    return 1.5 * std::fabs(c.to - c.from) * (1.1 * n / bar + .001) / c.length;
}
// The same without any allowance: how much faster than the plain slope a step was.
static double plainSlope(const dub::Evolver &ev, int i, int n, double beatSamples) {
    const dub::Evolver::Curve &c = ev.curve[i];
    return 1.5 * std::fabs(c.to - c.from) * n / (4.0 * beatSamples * c.length);
}

// =================================================================================================
// E1: bypass. EVOLVE 0 (in every spelling) with any rate and target switch is b10 bit for bit.
// (b11 also flushes the tape colour filter state below 1e-15 V once per block; the reference
// does not. That can only differ after a long silence and by less than 1e-15 V.)
struct Exactness {
    float worst = 0;
    long differing = 0, first = -1;
    bool memoryEqual = false;
    void feed(Stereo a, Stereo b, long i) {
        float d = fmaxf(fabsf(a.l - b.l), fabsf(a.r - b.r));
        if (!(d == 0.f) || std::isnan(a.l) != std::isnan(b.l) || std::isnan(a.r) != std::isnan(b.r)) {
            ++differing;
            if (first < 0)
                first = i;
            if (!(d <= worst))
                worst = std::isfinite(d) ? d : 1e30f;
        }
    }
};
static Exactness engineExact(int sr, int seconds, uint32_t seed) {
    Rig10 a(sr);
    Rig11 b(sr);
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    b.e.crossfadeAllDivisionChanges = false;
    Rng controls(seed), off(seed + 1), sig(seed + 2);
    Exactness x;
    double energy = 0;
    for (long i = 0; i < (long)sr * seconds; ++i) {
        if (i % 24 == 0 && i % (24 * 400) == 0) {
            Rng copy = controls;
            automateAll(a.e.c, controls);
            automateAll(b.e.c, copy);
        }
        if (i % 24 == 0 && i % (24 * 50) == 0)
            evolveOff(b.e.c, off); // rate and switches move much more often
        float l = chordL[(size_t)i % chordL.size()] * 2.f + .5f * sig.bipolar(),
              r = chordR[(size_t)i % chordR.size()] * 2.f - .5f * sig.bipolar();
        float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
        float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
        Stereo ya = a.step({l, r}, clk, rst), yb = b.step({l, r}, clk, rst);
        energy += fabsf(ya.l) + fabsf(ya.r);
        x.feed(ya, yb, i);
    }
    CHECK(energy > sr);
    x.memoryEqual = std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0 &&
                    std::memcmp(a.rev.data(), b.rev.data(), a.rev.size() * sizeof(float)) == 0;
    return x;
}
// Every rate x every combination of the five switches, EVOLVE 0, a fixed audible sound with
// reverb, Wash, resonant band-pass and random slices.
static Exactness switchGrid(double seconds) {
    Exactness x;
    for (int rate = 0; rate < 5; ++rate)
        for (int mask = 0; mask < 32; ++mask) {
            Rig10 a;
            Rig11 b;
            // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
            b.e.crossfadeAllDivisionChanges = false;
            for (refb10::Controls *c : {&a.e.c}) {
                c->space = .35f, c->wash = .3f, c->filterType = 2, c->resonance = .8f;
                c->feedback = .8f, c->repeat = .6f, c->chaos = .5f, c->mix = 1, c->bpm = 240;
            }
            b.e.c.space = .35f, b.e.c.wash = .3f, b.e.c.filterType = 2, b.e.c.resonance = .8f;
            b.e.c.feedback = .8f, b.e.c.repeat = .6f, b.e.c.chaos = .5f, b.e.c.mix = 1;
            b.e.c.bpm = 240;
            b.e.c.evolve = 0;
            b.e.c.evolveRate = evolveRateBars[rate];
            b.e.c.evolveTone = mask & 1, b.e.c.evolveFeedback = mask & 2;
            b.e.c.evolveSpace = mask & 4, b.e.c.evolveDrift = mask & 8, b.e.c.evolveWidth = mask & 16;
            for (long i = 0; i < (long)(seconds * kSr); ++i) {
                Stereo in = chordAt(i);
                x.feed(a.step(in), b.step(in), i);
            }
            if (std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) != 0)
                ++x.differing;
        }
    return x;
}
static Exactness adapterExact(const int16_t *preset, bool moveEvolveControls, int seconds,
                              uint32_t seed) {
    Unit u;
    u.source = kChord;
    for (int i = 0; i < pCount; ++i)
        u.v[i] = preset[i];
    u.v[pClock] = 0;
    std::vector<float> mem((size_t)(8 + 6) * kSr * 2, 0.f),
        rev(dub::PlateReverb::floatsNeeded((float)kSr), 0.f);
    refb10::Engine ref;
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    u.e().crossfadeAllDivisionChanges = false;
    ref.init(mem.data(), 8u * kSr, 6u * kSr, (float)kSr, rev.data());
    Rng r(seed);
    Exactness x;
    for (long k = 0; k < (long)seconds * kSr / 24; ++k) {
        if (moveEvolveControls && k % 200 == 0)
            for (int i = pEvolveRate; i <= pEvolveWidth; ++i)
                u.v[i] = (int16_t)r.range(parameters[i].min, parameters[i].max);
        float inL[24], inR[24];
        for (int i = 0; i < 24; ++i)
            u.input(u.pos + i, inL[i], inR[i]);
        long at = u.pos;
        u.block();
        copyControls(ref.c, u.e().c);
        ref.prepare();
        for (int i = 0; i < 24; ++i)
            x.feed(ref.process({inL[i], inR[i]}), Stereo(u.outL[i], u.outR[i]), at + i);
    }
    CHECK(u.peak > .1f);
    return x;
}
static bool fxEqualsKnobs(const dub::Engine &e) {
    const dub::Effective &f = e.fx;
    const dub::Controls &c = e.c;
    return std::memcmp(&f.tone, &c.tone, 4) == 0 && std::memcmp(&f.resonance, &c.resonance, 4) == 0 &&
           std::memcmp(&f.feedback, &c.feedback, 4) == 0 && std::memcmp(&f.space, &c.space, 4) == 0 &&
           std::memcmp(&f.drift, &c.drift, 4) == 0 && std::memcmp(&f.width, &c.width, 4) == 0;
}
static void bypassTest() {
    begin("E1");
    for (int sr : {44100, 48000, 96000}) {
        Exactness x = engineExact(sr, soak ? 60 : 15, 77u + sr);
        EXPECT(x.worst == 0.f && x.differing == 0 && x.memoryEqual);
        std::printf("     engine b11 vs b10, every control automated (filter types, hold, reverb, "
                    "external clock, Reset CV), EVOLVE 0 / -0 / -1 / NaN / -Inf with random rate "
                    "(incl. 0, -3, 1000) and switches, %d Hz, %d s: max difference %g V, %ld "
                    "samples differ, memory %s\n",
                    sr, soak ? 60 : 15, x.worst, x.differing, x.memoryEqual ? "equal" : "DIFFERS");
    }
    {
        Exactness x = switchGrid(soak ? 4.0 : .6);
        EXPECT(x.worst == 0.f && x.differing == 0);
        std::printf("     engine b11 vs b10, EVOLVE 0, 5 rates x 32 switch combinations, %.1f s each "
                    "(BP res 80, fb 80, SPACE 35, Wash 30, slices, 240 BPM): max difference %g V, "
                    "%ld samples / memories differ\n",
                    soak ? 4.0 : .6, x.worst, x.differing);
    }
    // Through the adapter from the first block, against b10 driven with the adapter's controls.
    int16_t preset[pCount];
    ownerSetting(preset);
    preset[pMix] = 80;
    for (int moving = 0; moving < 2; ++moving) {
        Exactness x = adapterExact(preset, moving, soak ? 40 : 10, 5u + moving);
        EXPECT(x.worst == 0.f && x.differing == 0);
        std::printf("     adapter b11 (EVOLVE 0%s) vs engine b10, owner's setting, MIX 80: max "
                    "difference %g V, %ld samples differ\n",
                    moving ? ", rate and switches moved every 100 ms" : "", x.worst, x.differing);
    }
    // EVOLVE 100 -> 0: once the depth has landed, the effective controls are the knobs exactly,
    // the filter is configured from the knobs again, and the delay coefficients reach the values
    // of an instance that never had EVOLVE on.
    {
        Rig11 a, ref;
        for (dub::Engine *e : {&a.e, &ref.e}) {
            e->c.bpm = 240, e->c.space = .35f, e->c.wash = .3f, e->c.filterType = 2;
            e->c.resonance = .7f, e->c.tone = -.2f, e->c.feedback = .8f, e->c.drift = .5f;
            e->c.width = 1.2f, e->c.mix = 1, e->c.repeat = 0, e->c.chaos = 0;
        }
        a.e.c.evolve = 1;
        a.e.c.evolveRate = 4;
        long landed = -1, offAt = 30L * kSr, notKnobs = 0;
        double maxMove = 0;
        for (long i = 0; i < 70L * kSr; ++i) {
            if (i == offAt)
                a.e.c.evolve = 0;
            if (i % 24 == 0 && i > 2 * kSr && i < offAt) {
                const dub::Effective &f = a.e.fx;
                maxMove = std::fmax(maxMove, std::fabs(f.tone - a.e.c.tone));
            }
            Stereo in = i < 60L * kSr ? chordAt(i) : Stereo();
            if (i == 60L * kSr) { // Clear both: from here on the same input into empty lines
                a.e.c.clear = ref.e.c.clear = true;
            }
            if (i == 60L * kSr + 48)
                a.e.c.clear = ref.e.c.clear = false;
            a.step(in);
            ref.step(in);
            if (a.n % 24 == 1 && i >= offAt) {
                if (landed < 0 && a.e.evolver.d == 0.f)
                    landed = i;
                if (landed >= 0 && !fxEqualsKnobs(a.e))
                    ++notKnobs;
            }
        }
        const dub::DubDelay &p = a.e.delay, &q = ref.e.delay;
        bool targets = p.gTarget == q.gTarget && p.kTarget == q.kTarget &&
                       p.normTarget == q.normTarget && p.lpTarget == q.lpTarget &&
                       p.hpTarget == q.hpTarget && p.driveTarget == q.driveTarget;
        // The coefficients follow their targets with a one-pole that stalls where a * (target -
        // value) drops below half an ulp, up to about 3e-5 away (settle() snaps only closer than
        // 1e-9; the same in b10): equal up to that.
        float coeffDiff = fmaxf(fmaxf(fabsf(p.g - q.g), fabsf(p.k - q.k)),
                                fmaxf(fmaxf(fabsf(p.norm - q.norm), fabsf(p.lpA - q.lpA)),
                                      fabsf(p.hpA - q.hpA)));
        bool coefficients = coeffDiff <= 1e-4f;
        // After the Clear, both run 10 s of silence: how far apart are they (smoother remnants)?
        float dw = fabsf(a.e.widthS.value - ref.e.widthS.value),
              dd = fabsf(a.e.driftS.value - ref.e.driftS.value);
        EXPECT(maxMove > .05);                    // EVOLVE really moved the tone
        EXPECT(landed > 0 && landed - offAt < 4L * kSr);
        EXPECT(notKnobs == 0);
        EXPECT(targets && coefficients);
        std::printf("     EVOLVE 100 -> 0 (240 BPM, rate 4, tone offset up to %.3f before): depth "
                    "exactly 0 after %.2f s; afterwards effective controls == knobs in every block "
                    "(%ld blocks not); delay filter targets %s, smoothed coefficients %s to the "
                    "never-on instance\n",
                    maxMove, (landed - offAt) / (double)kSr, notKnobs, targets ? "bit-equal" : "DIFFER",
                    coefficients ? "equal (float rounding)" : "DIFFER");
        std::printf("     REPORT E1: largest delay coefficient difference %.2e after landing\n", coeffDiff);
        std::printf("     REPORT E1: 40 s after EVOLVE off, smoothed width differs by %.2e, drift by "
                    "%.2e from the never-on instance (one-pole remnants; the output is not compared "
                    "because the line contents differ by design)\n",
                    dw, dd);
    }
    verdict("EVOLVE 0 (any rate, switches, 0/-0/negative/NaN/-Inf) is the b10 engine bit for bit, "
            "at the engine and through the adapter; EVOLVE 100 -> 0 lands on exactly the knobs");
}

// =================================================================================================
// E2: determinism.
static void determinismTest() {
    begin("E2");
    // Same seed and input: bit-identical (two instances, 240 BPM, rate 4, the chord).
    {
        Rig11 a, b;
        for (dub::Engine *e : {&a.e, &b.e}) {
            e->c.bpm = 240, e->c.evolve = 1, e->c.evolveRate = 4, e->c.seed = 7;
            e->c.space = .35f, e->c.feedback = .7f, e->c.filterType = 1, e->c.resonance = .5f;
        }
        Exactness x;
        long curveDiff = 0;
        for (long i = 0; i < (soak ? 120L : 40L) * kSr; ++i) {
            Stereo in = chordAt(i);
            x.feed(a.step(in), b.step(in), i);
            if (a.n % 24 == 1)
                for (int c = 0; c < 4; ++c)
                    curveDiff += a.e.evolver.x[c] != b.e.evolver.x[c];
        }
        EXPECT(x.differing == 0 && curveDiff == 0);
        std::printf("     same seed (7), same input, EVOLVE 100, 240 BPM, rate 4: %ld samples and "
                    "%ld curve values differ\n",
                    x.differing, curveDiff);
    }
    // Different seeds give different curves (B is the feedback / space curve).
    {
        Rig11 a(kSr, false), b(kSr, false);
        for (dub::Engine *e : {&a.e, &b.e})
            e->c.bpm = 240, e->c.evolve = 1, e->c.evolveRate = 4;
        a.e.c.seed = 7;
        b.e.c.seed = 8;
        double maxB = 0;
        for (long i = 0; i < 60L * kSr; ++i) {
            a.step({});
            b.step({});
            if (a.n % 24 == 1)
                maxB = std::fmax(maxB, std::fabs(a.e.evolver.x[1] - b.e.evolver.x[1]));
        }
        EXPECT(maxB > .3);
        std::printf("     seed 7 vs seed 8 (seed set before the start): curve B differs by up to "
                    "%.3f within 60 s\n",
                    maxB);
    }
    // RhythmEngine untouched: the same ticks and events with EVOLVE 0 and 100. With the Drift
    // target off, the looper is also untouched (Drift moves the tape wow and so the loop speed).
    for (int driftOn = 1; driftOn >= 0; --driftOn) {
        Rig11 a, b;
        for (dub::Engine *e : {&a.e, &b.e}) {
            e->c.bpm = 200, e->c.repeat = .7f, e->c.chaos = .6f, e->c.density = 2;
            e->c.complexity = 3, e->c.seed = 99, e->c.overdub = true, e->c.drift = .5f;
            e->c.evolveRate = 4, e->c.evolveDrift = driftOn;
        }
        b.e.c.evolve = 1;
        long eventsDiff = 0, events = 0, sourceDiff = 0;
        for (long i = 0; i < 40L * kSr; ++i) {
            if (i == kSr / 2)
                a.e.c.record = b.e.c.record = true;
            if (i == 5L * kSr)
                a.e.c.record = b.e.c.record = false;
            Stereo in = chordAt(i);
            uint32_t ta = a.e.ticks;
            a.step(in);
            b.step(in);
            if (a.e.ticks != ta) {
                ++events;
                eventsDiff += a.e.ticks != b.e.ticks || a.e.randomActive != b.e.randomActive ||
                              a.e.rhythm.rng() != b.e.rhythm.rng() || a.e.rhythm.step != b.e.rhythm.step;
            }
            sourceDiff += a.e.lastSource.l != b.e.lastSource.l || a.e.lastSource.r != b.e.lastSource.r;
        }
        EXPECT(eventsDiff == 0 && events > 500);
        EXPECT(a.e.ticks == b.e.ticks);
        if (!driftOn)
            EXPECT(sourceDiff == 0);
        std::printf("     slices (REPEAT 70, CHAOS 60), loop recorded, EVOLVE 0 vs 100, Evolve drift "
                    "%s: %ld of %ld ticks differ in events / rhythm state; loop output differs in "
                    "%ld samples%s\n",
                    driftOn ? "On " : "Off", eventsDiff, events, sourceDiff,
                    driftOn ? " (expected: Drift moves the tape wow, which bends the loop speed)"
                            : "");
    }
    // Every new point is 0.5 to 1.5 away from the previous one and inside [-1, 1] (standalone
    // Evolver, a bar every block, rate 1, 100,000 points per curve, seeds 1..4).
    {
        long outside = 0, points = 0;
        double dmin = 9, dmax = 0, mean = 0;
        for (int seed = 1; seed <= 4; ++seed) {
            dub::Evolver ev;
            ev.restart(seed, 1);
            for (uint32_t t = 1; t <= 16u * 25000u; t += 16) {
                ev.block(24, 1.f, 1, true, t, 12000.f, 48000.f);
                for (int c = 0; c < 4; ++c) {
                    const dub::Evolver::Curve &q = ev.curve[c];
                    if (q.start != (int32_t)((t - 1) / 16))
                        continue;
                    double dist = std::fabs(q.to - q.from);
                    ++points;
                    mean += dist;
                    dmin = std::fmin(dmin, dist);
                    dmax = std::fmax(dmax, dist);
                    outside += dist < .5 - 1e-6 || dist > 1.5 + 1e-6 || std::fabs(q.to) > 1.f;
                }
            }
        }
        EXPECT(outside == 0 && points > 300000);
        std::printf("     %ld new points: distance to the previous point %.3f..%.3f (mean %.3f), "
                    "%ld outside 0.5..1.5 or outside [-1, 1]\n",
                    points, dmin, dmax, mean / points, outside);
    }
    // A seed change while running reseeds and continues: no step in the curves.
    {
        Rig11 a(kSr, false), b(kSr, false);
        for (dub::Engine *e : {&a.e, &b.e})
            e->c.bpm = 240, e->c.evolve = 1, e->c.evolveRate = 4, e->c.seed = 3;
        double worst = 0, ratio = 0, after = 0;
        float prev[4] = {};
        for (long i = 0; i < 40L * kSr; ++i) {
            if (i == 10L * kSr + 5000)
                b.e.c.seed = 4;
            a.step({});
            b.step({});
            if (b.n % 24 == 1) {
                for (int c = 0; c < 4; ++c) {
                    double step = std::fabs(b.e.evolver.x[c] - prev[c]);
                    if (i > 10L * kSr && i < 10L * kSr + 5100) {
                        worst = std::fmax(worst, step);
                        ratio = std::fmax(ratio, step / (slopeBound(b.e.evolver, c, 24, b.e.beatSamples) + 1e-9));
                    }
                    prev[c] = b.e.evolver.x[c];
                    if (i > 20L * kSr)
                        after = std::fmax(after, std::fabs(a.e.evolver.x[c] - b.e.evolver.x[c]));
                }
            }
        }
        EXPECT(ratio <= 1.05 && after > .1);
        std::printf("     Seed 3 -> 4 while running: largest curve step at the change %.2e (x%.2f of "
                    "the slope bound); later the curves differ from seed 3 by up to %.2f\n",
                    worst, ratio, after);
    }
    verdict("same seed and input: bit-identical; another seed: other curves; rhythm events (and "
            "with Evolve drift off the looper) identical with EVOLVE 0 and 100; seed change without "
            "a step");
}

// =================================================================================================
// E3: sync with the bar grid.
struct SegLog {
    int32_t start[4], length[4];
};
// Internal clock: every new point starts on a bar line (within one block), at the bars the rate
// and the stagger say.
static void internalSync(int bpm, int rate, double seconds) {
    Rig11 a(kSr, false);
    a.e.c.bpm = (float)bpm, a.e.c.evolve = 1, a.e.c.evolveRate = rate;
    // A Reset at 0.5 s restarts the curves with this rate (from construction they start with the
    // default rate: see initStagger()). Bars are counted from the Reset.
    const long resetAt = kSr / 2;
    long downbeatAt = -1, worstLate = 0, starts = 0, wrongBar = 0, offGrid = 0;
    int32_t lastStart[4];
    double worstRatio = 0, worstPlain = 0;
    float prev[4] = {};
    for (long i = 0; i < (long)(seconds * kSr); ++i) {
        if (i == resetAt)
            a.e.c.reset = true;
        if (i == resetAt + 24)
            a.e.c.reset = false;
        bool prep = a.blockStart();
        uint32_t t = a.e.ticks;
        a.step({});
        if (prep) {
            const dub::Evolver &ev = a.e.evolver;
            for (int c = 0; c < 4; ++c) {
                if (i <= resetAt + 24) {
                    lastStart[c] = ev.curve[c].start;
                } else if (ev.curve[c].start != lastStart[c]) {
                    ++starts;
                    lastStart[c] = ev.curve[c].start;
                    long late = i - downbeatAt; // prepare() ran at sample i
                    worstLate = std::max(worstLate, late);
                    if (late < 0 || late > 24)
                        ++offGrid;
                    int32_t b = ev.curve[c].start, first = rate - c * rate / 4;
                    if (b < first || (b - first) % rate != 0 || ev.curve[c].length != rate)
                        ++wrongBar;
                }
                double step = std::fabs(ev.x[c] - prev[c]);
                if (i > 0) {
                    worstRatio = std::fmax(worstRatio, step / (slopeBound(ev, c, 24, a.e.beatSamples) + 1e-9));
                    worstPlain = std::fmax(worstPlain, step / (plainSlope(ev, c, 24, a.e.beatSamples) + 1e-9));
                }
                prev[c] = ev.x[c];
            }
        }
        if (a.e.ticks != t && ((a.e.ticks - 1) % 16u) == 0)
            downbeatAt = i + 1; // the next prepare() at or after sample i + 1 sees it
    }
    double bars = (seconds - .5) * bpm / 240.0;
    long expected = 0;
    for (int c = 0; c < 4; ++c) {
        int first = rate - c * rate / 4;
        if (bars >= first)
            expected += 1 + (long)((bars - first) / rate);
    }
    EXPECT(offGrid == 0 && wrongBar == 0 && worstLate <= 24);
    EXPECT(std::labs(starts - expected) <= 4);
    EXPECT(worstRatio <= 1.05);
    std::printf("     internal %d BPM, rate %d, %.0f s after a Reset: %ld new points (expected "
                "about %ld), latest %ld samples after the downbeat tick (one block = 24), %ld off "
                "the bar line, %ld at a wrong bar; largest curve step x%.2f of the slope bound "
                "(x%.2f of the plain smoothstep slope: the 0.001 bar made up at a downbeat)\n",
                bpm, rate, seconds, starts, expected, worstLate, offGrid, wrongBar, worstRatio,
                worstPlain);
}
// The stagger from construction on. The adapter constructs the engine with the default controls
// (rate 8, seed 1) and writes the preset's values before the first prepare(). Design: curve i's
// first segment is R - i*R/4 bars of the preset's rate R.
static void initStagger() {
    for (int idx = 0; idx < 5; ++idx) {
        Unit u;
        u.v[pEvolve] = 100;
        u.v[pEvolveRate] = (int16_t)idx;
        u.v[pSeed] = 77;
        u.block();
        const int R = evolveRateBars[idx];
        int wrong = 0;
        char got[64];
        int at = 0;
        for (int c = 0; c < 4; ++c) {
            const dub::Evolver::Curve &q = u.e().evolver.curve[c];
            wrong += q.length != R - c * R / 4;
            at += std::snprintf(got + at, sizeof got - at, "%s%d", c ? "/" : "", q.length);
        }
        // The first targets: drawn from the preset's seed or from the default seed 1?
        dub::Evolver fresh;
        fresh.restart(1, 8);
        bool seedOne = true;
        for (int c = 0; c < 4; ++c)
            seedOne = seedOne && fresh.curve[c].to == u.e().evolver.curve[c].to;
        EXPECT(wrong == 0);
        EXPECT(!seedOne);
        std::printf("     %s from construction, rate %2d bars, Seed 77: first segments %s bars "
                    "(design %d/%d/%d/%d)%s\n",
                    wrong || seedOne ? "FAIL  " : "      ", R, got, R, R - R / 4, R - R / 2, R - 3 * R / 4,
                    seedOne ? "; the first targets are those of Seed 1, not of Seed 77" : "");
    }
}
// External clock, 24 PPQN, about 117 BPM with +-1 ms jitter on every pulse.
static void externalSync(double minutes) {
    Rig11 a(kSr, false);
    a.e.c.external = true, a.e.c.ppqn = 24, a.e.c.evolve = 1, a.e.c.evolveRate = 4;
    a.e.c.bpm = 120;
    Rng jitter(2024);
    const double pulse = 60.0 / 117.0 / 24.0 * kSr; // samples between pulses
    long nextPulse = (long)pulse, k = 1, pulseEnd = -1;
    long total = (long)(minutes * 60 * kSr), starts = 0, offGrid = 0, downbeatAt = -1, beats = 0;
    int32_t lastStart[4];
    for (int c = 0; c < 4; ++c)
        lastStart[c] = a.e.evolver.curve[c].start;
    float prev[4] = {};
    double firstMin = 0, lastMin = 0, firstSlope = 0, lastSlope = 0, worstFrac = 0;
    long badBar = 0;
    for (long i = 0; i < total; ++i) {
        float clk = 0;
        if (i == nextPulse) {
            pulseEnd = i + 96;
            ++k;
            if ((k - 2) % 24 == 0)
                ++beats;
            nextPulse = (long)std::llround(k * pulse + jitter.bipolar() * .001 * kSr);
        }
        if (i < pulseEnd)
            clk = 5.f;
        bool prep = a.blockStart();
        uint32_t t = a.e.ticks;
        float fracBefore = a.e.evolver.barFrac;
        a.step({}, clk);
        if (prep) {
            const dub::Evolver &ev = a.e.evolver;
            // The bar counter as of this prepare(): the ticks before this block's first sample.
            if (t >= 1 && ev.bar != (int32_t)((t - 1) / 16))
                ++badBar;
            for (int c = 0; c < 4; ++c) {
                if (ev.curve[c].start != lastStart[c]) {
                    ++starts;
                    lastStart[c] = ev.curve[c].start;
                    if (i - downbeatAt < 0 || i - downbeatAt > 24)
                        ++offGrid;
                }
                double step = std::fabs(ev.x[c] - prev[c]);
                double bound = slopeBound(ev, c, 24, a.e.beatSamples) + 1e-9;
                if (i > 2 * kSr && i < 62L * kSr) {
                    firstMin = std::fmax(firstMin, step);
                    firstSlope = std::fmax(firstSlope, step / bound);
                }
                if (i > total - 60L * kSr) {
                    lastMin = std::fmax(lastMin, step);
                    lastSlope = std::fmax(lastSlope, step / bound);
                }
                prev[c] = ev.x[c];
            }
            (void)fracBefore;
        }
        if (a.e.ticks != t && ((a.e.ticks - 1) % 16u) == 0) {
            downbeatAt = i + 1;
            if (a.e.ticks > 1) // bar position still missing at the downbeat
                worstFrac = std::fmax(worstFrac, 1.0 - fracBefore);
        }
    }
    double bars = beats / 4.0;
    long expectTicks = beats * 4;
    std::printf("     external 24 PPQN, 117 BPM +-1 ms jitter, %.0f min: %ld beats, %u ticks (4 per "
                "beat would be %ld), %ld new points for %.1f bars, %ld off the bar line, bar counter "
                "wrong in %ld blocks\n",
                minutes, beats, a.e.ticks, expectTicks, starts, bars, offGrid, badBar);
    std::printf("     largest curve step per block: first minute %.2e (x%.2f of the slope bound), "
                "last minute %.2e (x%.2f); largest bar position still missing at a downbeat %.3f "
                "bar (made up there in one block)\n",
                firstMin, firstSlope, lastMin, lastSlope, worstFrac);
    EXPECT(offGrid == 0 && badBar == 0);
    EXPECT(lastMin <= 1.5 * firstMin + 1e-4); // no build-up
    EXPECT(std::labs((long)a.e.ticks - expectTicks) <= 8);
    EXPECT(worstFrac < .1);
}
static void syncTest() {
    begin("E3");
    initStagger();
    internalSync(120, 4, soak ? 300 : 70);
    internalSync(240, 4, soak ? 200 : 60);
    internalSync(123, 8, soak ? 300 : 70);
    if (soak)
        internalSync(240, 64, 600);
    externalSync(soak ? 10 : 2);
    // Clock loss: the curves go on; Run off: they hold; Run on and Reset: no step.
    {
        Rig11 a(kSr, false);
        a.e.c.external = true, a.e.c.ppqn = 24, a.e.c.evolve = 1, a.e.c.evolveRate = 4;
        const long pulse = kSr * 60 / 120 / 24; // 1000 samples, 120 BPM
        long lossStarts = 0, holdChanges = 0, runBlocks = 0;
        double lossMove = 0, worstRestart = 0, worstRestartRatio = 0;
        bool lostSeen = false;
        int32_t lastStart[4];
        for (int c = 0; c < 4; ++c)
            lastStart[c] = a.e.evolver.curve[c].start;
        float prev[4] = {}, held[4] = {}, atLoss[4] = {};
        double prevBound[4] = {};
        const long lossFrom = 30L * kSr, runOff = 90L * kSr, runOn = 110L * kSr, end = 140L * kSr;
        std::vector<long> resets = {120L * kSr + 777, 125L * kSr + 31111, 131L * kSr + 5};
        for (long i = 0; i < end; ++i) {
            float clk = (i < lossFrom && i % pulse < 100) ? 5.f : 0.f;
            if (i == runOff)
                a.e.c.run = false;
            if (i == runOn)
                a.e.c.run = true;
            for (long r : resets) {
                if (i == r)
                    a.e.c.reset = true;
                if (i == r + 24)
                    a.e.c.reset = false;
            }
            bool prep = a.blockStart();
            a.step({}, clk);
            if (!prep)
                continue;
            const dub::Evolver &ev = a.e.evolver;
            lostSeen = lostSeen || a.e.clockLost;
            for (int c = 0; c < 4; ++c) {
                double step = std::fabs(ev.x[c] - prev[c]);
                if (ev.curve[c].start != lastStart[c]) {
                    lastStart[c] = ev.curve[c].start;
                    if (i > lossFrom + 3 * kSr && i < runOff)
                        ++lossStarts;
                }
                if (i == lossFrom)
                    atLoss[c] = ev.x[c];
                if (i > lossFrom && i < runOff)
                    lossMove = std::fmax(lossMove, std::fabs(ev.x[c] - atLoss[c]));
                if (i > runOff + 48 && i < runOn) {
                    holdChanges += ev.x[c] != held[c];
                } else
                    held[c] = ev.x[c];
                bool nearRestart = (i >= runOn && i < runOn + 96);
                for (long r : resets)
                    nearRestart = nearRestart || (i >= r && i < r + 96);
                if (nearRestart) {
                    double bound = std::fmax(prevBound[c], slopeBound(ev, c, 24, a.e.beatSamples)) + 1e-9;
                    worstRestart = std::fmax(worstRestart, step);
                    worstRestartRatio = std::fmax(worstRestartRatio, step / bound);
                }
                prevBound[c] = slopeBound(ev, c, 24, a.e.beatSamples);
                prev[c] = ev.x[c];
            }
            runBlocks += a.e.lastRunning;
        }
        EXPECT(lostSeen && lossStarts >= 20 && lossMove > .3);
        EXPECT(holdChanges == 0);
        EXPECT(worstRestartRatio <= 1.05);
        std::printf("     external clock stops at 30 s: clock lost seen, %ld new points in the 57 s "
                    "after (curves move by up to %.2f); Run off for 20 s: %ld curve values changed "
                    "(must hold); Run on and 3 Resets: largest curve step %.2e (x%.2f of the slope "
                    "bound)\n",
                    lossStarts, lossMove, holdChanges, worstRestart, worstRestartRatio);
    }
    // Reset is deterministic: two instances with different pasts (other depth path, another rate
    // for a while) have the same generator states and the same segment plan right after a Reset.
    {
        Rig11 a(kSr, false), b(kSr, false);
        for (dub::Engine *e : {&a.e, &b.e})
            e->c.bpm = 180, e->c.evolve = 1, e->c.evolveRate = 8, e->c.seed = 5;
        long rngDiff = 0, planDiff = 0, distDiff = 0;
        for (long i = 0; i < 60L * kSr; ++i) {
            if (i == 5L * kSr)
                b.e.c.evolveRate = 4;
            if (i == 20L * kSr)
                b.e.c.evolve = .3f, b.e.c.evolveRate = 8;
            if (i == 30L * kSr + 1234)
                a.e.c.reset = b.e.c.reset = true;
            if (i == 30L * kSr + 1234 + 24)
                a.e.c.reset = b.e.c.reset = false;
            bool prep = a.blockStart();
            a.step({});
            b.step({});
            if (prep && i > 30L * kSr + 1234 + 24 && i < 31L * kSr) {
                for (int c = 0; c < 4; ++c) {
                    const dub::Evolver::Curve &p = a.e.evolver.curve[c], &q = b.e.evolver.curve[c];
                    rngDiff += p.rng != q.rng;
                    planDiff += p.start != q.start || p.length != q.length;
                    // The distance of the new point is drawn from the generator; only the
                    // direction may differ (turned back at the edges).
                    distDiff += std::fabs(std::fabs(p.to - p.from) - std::fabs(q.to - q.from)) > 1e-6f &&
                                std::fabs(p.to) < .999f && std::fabs(q.to) < .999f;
                }
            }
        }
        // Since the b11 review a grid reset restarts the segments but keeps the generators
        // running (a Reset every few bars must not make the movement repeat), so after different
        // pasts the generators may differ; the segment plan must not.
        EXPECT(planDiff == 0);
        std::printf("     Reset after different pasts: generators %s (allowed), segment plan %s, distances "
                    "of the first new points %s (%ld differ, direction may differ by design)\n",
                    rngDiff ? "DIFFER" : "equal", planDiff ? "DIFFERS" : "equal",
                    distDiff ? "differ" : "equal", distDiff);
        // Two Resets within one 1/16 (125 ms at 120 BPM): is the second one seen? c2 gets both,
        // c1 only the first. If the curves of c2 equal those of c1, the second was not seen.
        Rig11 c1(kSr, false), c2(kSr, false);
        for (dub::Engine *e : {&c1.e, &c2.e})
            e->c.bpm = 120, e->c.evolve = 1, e->c.evolveRate = 4;
        const long r1 = 20L * kSr, r2 = r1 + kSr / 20; // 50 ms apart
        long diff = 0;
        double fromDiff = 0, fracDiff = 0;
        for (long i = 0; i < 40L * kSr; ++i) {
            for (Rig11 *r : {&c1, &c2}) {
                if (i == r1 || (r == &c2 && i == r2))
                    r->e.c.reset = true;
                if (i == r1 + 24 || (r == &c2 && i == r2 + 24))
                    r->e.c.reset = false;
            }
            c1.step({});
            c2.step({});
            if (i > r2 + 48 && i < r2 + 96)
                for (int c = 0; c < 4; ++c) {
                    diff += c1.e.evolver.curve[c].rng != c2.e.evolver.curve[c].rng ||
                            c1.e.evolver.curve[c].start != c2.e.evolver.curve[c].start;
                    fromDiff = std::fmax(fromDiff, std::fabs(c1.e.evolver.curve[c].from -
                                                             c2.e.evolver.curve[c].from));
                    fracDiff = std::fmax(fracDiff, std::fabs(c1.e.evolver.barFrac - c2.e.evolver.barFrac));
                }
        }
        bool same = diff == 0 && fromDiff == 0 && fracDiff == 0;
        std::printf("     REPORT E3: two Resets 50 ms apart vs only the first: %s (generator / plan "
                    "differences %ld, start values %.2e, bar position %.4f bar)%s\n",
                    same ? "the same curves" : "different curves", diff, fromDiff, fracDiff,
                    same ? ". The second Reset is not seen by the curves: the ticks went 1 -> 0 -> "
                           "1 inside one block, so Evolver::block never sees them go back; the "
                           "curve position stays 50 ms ahead of the grid until the next downbeat "
                           "(holds there 50 ms). Harmless"
                         : "");
    }
    // The same with Reset CV pulses (handled inside process(), where ticks can go 1 -> 0 -> 1
    // within one block).
    {
        Rig11 c1(kSr, false), c2(kSr, false);
        for (dub::Engine *e : {&c1.e, &c2.e})
            e->c.bpm = 120, e->c.evolve = 1, e->c.evolveRate = 4;
        const long r1 = 20L * kSr + 10, r2 = r1 + kSr / 20;
        double fromDiff = 0, fracDiff = 0;
        for (long i = 0; i < 22L * kSr; ++i) {
            float p1 = (i >= r1 && i < r1 + 48) ? 5.f : 0.f;
            float p2 = p1 + ((i >= r2 && i < r2 + 48) ? 5.f : 0.f);
            c1.step({}, 0, p1);
            c2.step({}, 0, p2);
            if (i > r2 + 48 && i < r2 + 96)
                for (int c = 0; c < 4; ++c) {
                    fromDiff = std::fmax(fromDiff, std::fabs(c1.e.evolver.curve[c].from - c2.e.evolver.curve[c].from));
                    fracDiff = std::fmax(fracDiff, std::fabs(c1.e.evolver.barFrac - c2.e.evolver.barFrac));
                }
        }
        bool same = fromDiff == 0 && fracDiff == 0;
        std::printf("     REPORT E3: two Reset CV pulses 50 ms apart vs only the first: %s (start "
                    "values %.2e, bar position %.4f bar)%s\n",
                    same ? "the same curves" : "different curves", fromDiff, fracDiff,
                    same ? ". The second pulse is not seen by the curves: the ticks went 1 -> 0 -> "
                           "1 inside one block (Reset CV acts in process()), so Evolver::block "
                           "never sees them go back; the curve position stays 50 ms ahead of the "
                           "grid until the next downbeat and waits there. Harmless"
                         : "");
    }
    // A rate change applies at the next point.
    {
        Rig11 a(kSr, false);
        a.e.c.bpm = 240, a.e.c.evolve = 1, a.e.c.evolveRate = 4;
        long changeAt = 10L * kSr + 1000, wrong = 0;
        int32_t lengthAtChange = -1, startAtChange = -1;
        bool sawNew = false;
        for (long i = 0; i < 60L * kSr; ++i) {
            if (i == changeAt) {
                a.e.c.evolveRate = 16;
                lengthAtChange = a.e.evolver.curve[0].length;
                startAtChange = a.e.evolver.curve[0].start;
            }
            bool prep = a.blockStart();
            a.step({});
            if (prep && i > changeAt) {
                const dub::Evolver::Curve &c = a.e.evolver.curve[0];
                if (c.start == startAtChange)
                    wrong += c.length != lengthAtChange;
                else {
                    sawNew = true;
                    wrong += c.length != 16;
                }
            }
        }
        EXPECT(lengthAtChange == 4 && sawNew && wrong == 0);
        std::printf("     rate 4 -> 16 in the middle of a segment: the running segment keeps %d "
                    "bars, the next ones have 16 (%ld blocks wrong)\n",
                    lengthAtChange, wrong);
    }
    verdict("new points on the bar lines (internal, external with jitter), no build-up, curves go "
            "on at clock loss, hold at Run off, no step at Run / Reset, rate change at the next "
            "point");
}

// =================================================================================================
// E4: bounds of the effective controls, knobs at their extremes, EVOLVE 100, every rate. The
// knobs cycle through all extreme combinations, one per block, so every combination meets many
// curve values. A twin with EVOLVE 0 gets the same knobs: the delay time must be the same.
static void boundsTest() {
    begin("E4");
    static const float tones[] = {-1.f, 0.f, 1.f}, res[] = {0.f, 1.f}, drifts[] = {0.f, 1.f},
                       widths[] = {0.f, 1.5f}, spaces[] = {0.f, 1.f},
                       fbs[] = {0.f, .5f, .9f, .94f, .95f, .96f, .99f, 1.f, 1.05f, 1.1f};
    const int combos = 3 * 2 * 2 * 2 * 2 * 10;
    long violations[8] = {}, blocks = 0, delayDiff = 0;
    double lo[6], hi[6];
    for (int k = 0; k < 6; ++k)
        lo[k] = 1e9, hi[k] = -1e9;
    double fbDown = 0, fbUp = 0;
    for (int rate : {4, 8, 16, 32, 64}) {
        Rig11 a, z;
        for (dub::Engine *e : {&a.e, &z.e})
            e->c.bpm = 240, e->c.evolveRate = rate, e->c.mix = 1, e->c.wash = .5f;
        a.e.c.evolve = 1;
        double seconds = soak ? (2.0 * rate + 6) * 1.0 : std::min(2.0 * rate + 6, 30.0);
        long n = 0;
        for (long i = 0; i < (long)(seconds * kSr); ++i) {
            if (i % 24 == 0) {
                int k = (int)(n++ % combos);
                for (dub::Engine *e : {&a.e, &z.e}) {
                    e->c.tone = tones[k % 3];
                    e->c.resonance = res[(k / 3) % 2];
                    e->c.drift = drifts[(k / 6) % 2];
                    e->c.width = widths[(k / 12) % 2];
                    e->c.space = spaces[(k / 24) % 2];
                    e->c.feedback = fbs[(k / 48) % 10];
                    e->c.filterType = (k / 7) % 4;
                }
            }
            Stereo in = chordAt(i);
            a.step(in);
            z.step(in);
            if (a.n % 24 != 1)
                continue;
            ++blocks;
            const dub::Effective &f = a.e.fx;
            const dub::Controls &c = a.e.c;
            violations[0] += !(f.tone >= -1.f && f.tone <= 1.f);
            violations[1] += !(f.resonance >= 0.f && f.resonance <= 1.f);
            violations[2] += !(f.drift >= 0.f && f.drift <= 1.f) || (c.drift == 0.f && f.drift != 0.f);
            violations[3] += !(f.width >= 0.f && f.width <= 1.5f) || (c.width == 0.f && f.width != 0.f);
            violations[4] += !(f.space >= 0.f && f.space <= 1.f) || (c.space == 0.f && f.space != 0.f);
            float fk = c.feedback;
            bool fbOk = fk >= 1.f ? f.feedback == fk
                                  : (f.feedback >= 0.f && f.feedback < 1.f &&
                                     f.feedback <= fmaxf(fk, .95f));
            violations[5] += !fbOk;
            violations[7] += !(a.e.evolver.x[0] >= -1.f && a.e.evolver.x[0] <= 1.f);
            if (a.e.delay.delay != z.e.delay.delay || a.e.beatSamples != z.e.beatSamples)
                ++delayDiff;
            const float d[6] = {f.tone - c.tone, f.resonance - c.resonance, f.feedback - fk,
                                f.space - c.space, f.drift - c.drift, f.width - c.width};
            for (int q = 0; q < 6; ++q) {
                lo[q] = std::fmin(lo[q], d[q]);
                hi[q] = std::fmax(hi[q], d[q]);
            }
            if (fk < .95f) {
                fbDown = std::fmin(fbDown, f.feedback - fk);
                fbUp = std::fmax(fbUp, f.feedback - fk);
            }
        }
    }
    static const char *names[8] = {"tone [-1,1]", "resonance [0,1]", "drift [0,1], 0 stays 0",
                                   "width [0,1.5], 0 stays 0", "SPACE [0,1], 0 stays 0",
                                   "feedback rule", "(unused)", "curve A [-1,1]"};
    for (int k = 0; k < 8; ++k) {
        EXPECT(violations[k] == 0);
        if (violations[k])
            std::printf("     %s: %ld of %ld blocks out of bounds\n", names[k], violations[k], blocks);
    }
    EXPECT(delayDiff == 0);
    std::printf("     %ld blocks, 480 knob combinations (tone -1/0/1, res 0/1, drift 0/1, width "
                "0/1.5, SPACE 0/1, feedback 0..110 %%, 4 filter types) x rates 4..64 at 240 BPM: "
                "no value out of bounds; delay time and tempo identical to EVOLVE 0 in %ld of %ld "
                "blocks\n",
                blocks, blocks - delayDiff, blocks);
    std::printf("     REPORT E4: offsets seen (effective - knob, clamped at the edges): tone %+.3f..%+.3f, "
                "resonance %+.3f..%+.3f, feedback %+.3f..%+.3f (knob < 95 %%: %+.3f..%+.3f), SPACE "
                "%+.3f..%+.3f, drift %+.3f..%+.3f, width %+.3f..%+.3f\n",
                lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], fbDown, fbUp, lo[3], hi[3], lo[4], hi[4],
                lo[5], hi[5]);
    // delay.configure() at most every 4th block while only EVOLVE moves the filter.
    {
        Rig11 a(kSr, false);
        a.e.c.bpm = 240, a.e.c.evolve = 1, a.e.c.evolveRate = 4, a.e.c.filterType = 1;
        a.e.c.resonance = .5f;
        long configured = 0, blocksRun = 0;
        float lt = a.e.lastTone, lr = a.e.lastResonance;
        for (long i = 0; i < 30L * kSr; ++i) {
            bool prep = a.blockStart();
            a.step(chordAt(i));
            if (!prep || i < kSr)
                continue;
            ++blocksRun;
            if (a.e.lastTone != lt || a.e.lastResonance != lr)
                ++configured;
            lt = a.e.lastTone, lr = a.e.lastResonance;
        }
        EXPECT(configured <= blocksRun / 4 + 1 && configured > blocksRun / 8);
        std::printf("     filter recomputed in %ld of %ld blocks while only EVOLVE moves it (at most "
                    "every 4th)\n",
                    configured, blocksRun);
    }
    verdict("effective tone, resonance, drift, width, SPACE and feedback stay in their bounds for "
            "extreme knobs x EVOLVE 100 x all rates; 0 stays 0; hold untouched; no delay-time zip");
}

// =================================================================================================
// E5: no runaway. Resonance 100, EVOLVE 100, rate 4, the chord for 20 s, then silence.
struct TailResult {
    double ref, tail60, first, last, peak;
    long bad, gainOver;
    float maxGain;
};
static TailResult tailRun(float fb, float wash, float space, int type, float evolve, double chordS,
                          double silenceS, double window) {
    Rig11 a;
    a.e.c.feedback = fb, a.e.c.wash = wash, a.e.c.space = space, a.e.c.filterType = type;
    a.e.c.resonance = 1, a.e.c.evolve = evolve, a.e.c.evolveRate = 4, a.e.c.mix = 1;
    a.e.c.dub = .6f, a.e.c.repeat = 0, a.e.c.chaos = 0;
    TailResult r{0, 0, 0, 0, 0, 0, 0, 0};
    double sRef = 0, s60 = 0, sFirst = 0, sLast = 0;
    long nRef = 0, n60 = 0, nFirst = 0, nLast = 0;
    const long c = (long)(chordS * kSr), total = c + (long)(silenceS * kSr), w = (long)(window * kSr);
    for (long i = 0; i < total; ++i) {
        Stereo y = a.step(i < c ? chordAt(i) : Stereo());
        if (a.n % 24 == 0 && fb < 1.f) { // the loop gain never above max(knob, 0.97)
            r.maxGain = fmaxf(r.maxGain, a.e.delay.fb);
            r.gainOver += a.e.delay.fb > fmaxf(fb, .97f) + 1e-6f;
        }
        double m = std::fmax(std::fabs(y.l), std::fabs(y.r)), p = (double)y.l * y.l + (double)y.r * y.r;
        if (!(m <= 5.0))
            ++r.bad;
        else
            r.peak = std::fmax(r.peak, m);
        if (i >= c - 5L * kSr && i < c)
            sRef += p, ++nRef;
        if (i >= c + 59L * kSr && i < c + 60L * kSr)
            s60 += p, ++n60;
        if (i >= c && i < c + w)
            sFirst += p, ++nFirst;
        if (i >= total - w)
            sLast += p, ++nLast;
    }
    r.ref = std::sqrt(sRef / std::max(1L, 2 * nRef));
    r.tail60 = std::sqrt(s60 / std::max(1L, 2 * n60));
    r.first = std::sqrt(sFirst / std::max(1L, 2 * nFirst));
    r.last = std::sqrt(sLast / std::max(1L, 2 * nLast));
    return r;
}
static void runawayTest() {
    begin("E5");
    static const char *typeNames[4] = {"Soft", "LP", "BP", "HP"};
    std::vector<float> fbs, washes, spaces;
    std::vector<int> types;
    if (soak) {
        fbs = {.95f, .99f, 1.f, 1.05f, 1.1f};
        washes = {0.f, .5f, 1.f};
        spaces = {.35f, 1.f};
        types = {0, 1, 2, 3};
    } else {
        fbs = {.99f, 1.1f};
        washes = {0.f, 1.f};
        spaces = {.35f};
        types = {0, 2};
    }
    const double chordS = soak ? 20 : 10, holdSilence = soak ? 180 : 60, holdWindow = soak ? 60 : 20;
    const double delayS = .375; // 1/8 dotted at 120 BPM (the default division)
    int settings = 0, notDown40 = 0, rising = 0;
    double worstPeak = 0, maxGainSeen = -1;
    for (float fb : fbs)
        for (float wash : washes)
            for (float space : spaces)
                for (int type : types) {
                    ++settings;
                    if (fb < 1.f) {
                        TailResult e = tailRun(fb, wash, space, type, 1, chordS, 61, 1);
                        TailResult z = tailRun(fb, wash, space, type, 0, chordS, 61, 1);
                        double down = dB(e.tail60 / e.ref), down0 = dB(z.tail60 / z.ref);
                        // The loop gain alone allows at most max(knob, 0.97 with Wash) per pass.
                        double g = wash > 0 ? std::fmax(fb, .97) : fb;
                        double allowed = dB(std::pow(g, 60.0 / delayS)) + 6.0;
                        bool ok = down <= -40.0 || (down <= allowed && down <= down0 + 6.0);
                        if (down > -40.0)
                            ++notDown40;
                        worstPeak = std::fmax(worstPeak, std::fmax(e.peak, z.peak));
                        EXPECT(ok && e.bad == 0 && z.bad == 0);
                        EXPECT(e.gainOver == 0);
                        maxGainSeen = std::fmax(maxGainSeen, e.maxGain - fb);
                        if (down > -40.0 || !ok)
                            std::printf("     %s fb %3.0f %%, Wash %3.0f, SPACE %3.0f, %-4s: tail after "
                                        "60 s %+.1f dB (EVOLVE 0: %+.1f dB; loop-gain ceiling "
                                        "%+.1f dB)%s\n",
                                        ok ? "REPORT" : "FAIL  ", fb * 100, wash * 100, space * 100,
                                        typeNames[type], down, down0, allowed - 6.0,
                                        ok ? " - rings longer, as the knob allows" : "");
                    } else {
                        TailResult e = tailRun(fb, wash, space, type, 1, chordS, holdSilence, holdWindow);
                        double rise = dB(e.last / e.first);
                        worstPeak = std::fmax(worstPeak, e.peak);
                        bool ok = rise <= 1.0 && e.bad == 0;
                        rising += rise > 1.0;
                        EXPECT(ok);
                        if (!ok || type == 2)
                            std::printf("     %s hold %3.0f %%, Wash %3.0f, SPACE %3.0f, %-4s: held "
                                        "%.3f V RMS in the first %.0f s, %.3f V in the last (%+.2f dB), "
                                        "peak %.2f V\n",
                                        ok ? "      " : "FAIL  ", fb * 100, wash * 100, space * 100,
                                        typeNames[type], e.first, holdWindow, e.last, rise, e.peak);
                    }
                }
    EXPECT(worstPeak <= 5.0);
    std::printf("     %d settings (Resonance 100, EVOLVE 100, rate 4, chord %.0f s): %d below 100 %% "
                "not 40 dB down after 60 s (see REPORT lines), %d held settings rising by more "
                "than 1 dB, peak %.2f V; loop gain at most %+.3f above the knob below 100 %%\n",
                settings, chordS, notDown40, rising, worstPeak, maxGainSeen);
    verdict("no runaway: below 100 % the tail falls at least as fast as the knob's loop gain "
            "allows, held echoes do not grow, never above 5 V");
}

// =================================================================================================
// E6: no reverb wake-up with SPACE 0 and Wash 0.
static void reverbWakeTest() {
    begin("E6");
    Rig11 a;
    a.e.c.space = 0, a.e.c.wash = 0, a.e.c.evolve = 1, a.e.c.evolveRate = 4, a.e.c.bpm = 240;
    Rng r(31);
    long woke = 0, clearingBlocks = 0, spaceNot0 = 0, blocks = 0;
    bool cleared = false;
    const long total = (soak ? 600L : 120L) * kSr;
    for (long i = 0; i < total; ++i) {
        if (i % kSr == 0) { // other knobs move; SPACE and Wash stay 0
            a.e.c.feedback = r.range(0, 110) * .01f;
            a.e.c.tone = r.range(-100, 100) * .01f;
            a.e.c.resonance = r.range(0, 100) * .01f;
            a.e.c.filterType = r.range(0, 3);
            a.e.c.drift = r.range(0, 100) * .01f;
            a.e.c.width = r.range(0, 150) * .01f;
            a.e.c.evolveRate = evolveRateBars[r.range(0, 4)];
        }
        a.step(chordAt(i));
        if (a.n % 24 != 1)
            continue;
        ++blocks;
        if (a.e.reverbState == dub::Engine::kReverbClearing && !cleared)
            ++clearingBlocks;
        else
            cleared = true;
        if (cleared)
            woke += a.e.reverbState != dub::Engine::kReverbOff || a.e.reverbOn();
        spaceNot0 += a.e.fx.space != 0.f;
    }
    EXPECT(cleared && woke == 0 && spaceNot0 == 0);
    std::printf("     SPACE 0, Wash 0, EVOLVE 100, other knobs random every second, %.0f min: "
                "clearing took %ld blocks, then the reverb was on / not off in %ld of %ld blocks; "
                "effective SPACE not 0 in %ld blocks\n",
                total / 60.0 / kSr, clearingBlocks, woke, blocks, spaceNot0);
    verdict("SPACE 0 and Wash 0 keep the reverb off with EVOLVE 100");
}

// =================================================================================================
// E7: clicks. Through the adapter, the chord into a live input, 240 BPM, rate 4.
struct ClickStats {
    float steady = 0, worst = 0;
    long hits = 0;
};
// mode 0: EVOLVE 0; 1: EVOLVE 100; 2: EVOLVE jumps 0 <-> 100 every second. The bar comes from
// the EVOLVE 0 run (seconds 5-15).
static ClickStats clickRun(const int16_t *preset, int mode, double seconds, float bar) {
    Unit u;
    u.source = kChord;
    for (int i = 0; i < pCount; ++i)
        u.v[i] = preset[i];
    u.v[pEvolve] = mode == 1 ? 100 : 0;
    Track t;
    ClickStats s;
    const long b = kSr / 24;
    for (long k = 0; k < (long)(seconds * b); ++k) {
        if (mode == 2 && k % b == 0)
            u.v[pEvolve] = (int16_t)((k / b) % 2 ? 100 : 0);
        u.block();
        for (int i = 0; i < 24; ++i) {
            t.feed(u.outL[i], u.outR[i]);
            if (k >= 5 * b && k < 15 * b)
                s.steady = fmaxf(s.steady, t.step);
            if (k >= 15 * b) {
                s.worst = fmaxf(s.worst, t.step);
                s.hits += bar > 0 && t.step > bar;
            }
        }
    }
    EXPECT(u.bad == 0 && u.tiny == 0 && u.guardsIntact());
    return s;
}
static void clickTest() {
    begin("E7");
    struct Case {
        const char *name;
        int16_t v[pCount];
    } cases[3];
    ownerSetting(cases[0].v);
    cases[0].name = "owner's setting";
    ownerSetting(cases[1].v);
    cases[1].name = "BP res 80, fb 90, MIX 100, width 150";
    cases[1].v[pFilterType] = 2, cases[1].v[pResonance] = 80, cases[1].v[pFeedback] = 90;
    cases[1].v[pMix] = 100, cases[1].v[pWidth] = 150, cases[1].v[pDrift] = 60;
    ownerSetting(cases[2].v);
    cases[2].name = "LP res 100, fb 105 (hold), SPACE 100";
    cases[2].v[pFilterType] = 1, cases[2].v[pResonance] = 100, cases[2].v[pFeedback] = 105;
    cases[2].v[pSpace] = 100, cases[2].v[pWash] = 50, cases[2].v[pMix] = 100;
    const double seconds = soak ? 70 : 30;
    for (Case &c : cases) {
        c.v[pBpm] = 240;
        c.v[pEvolveRate] = (int16_t)rateIndex(4);
        ClickStats zero = clickRun(c.v, 0, seconds, 0);
        float bar = clickBar(zero.steady, zero.steady);
        zero = clickRun(c.v, 0, seconds, bar);
        ClickStats on = clickRun(c.v, 1, seconds, bar), jump = clickRun(c.v, 2, seconds, bar);
        std::printf("     %-38s | steady %.4f V | bar %.4f | EVOLVE 0: worst %.4f, %ld hits | "
                    "EVOLVE 100: worst %.4f, %ld hits | EVOLVE 0<->100 every 1 s: worst %.4f, %ld "
                    "hits | worst %.3f FS\n",
                    c.name, zero.steady, bar, zero.worst, zero.hits, on.worst, on.hits, jump.worst,
                    jump.hits, fmaxf(fmaxf(zero.worst, on.worst), jump.worst) / 5.18f);
        EXPECT(zero.steady > .003f);
        EXPECT(on.hits <= zero.hits && jump.hits <= zero.hits);
        EXPECT(on.worst / 5.18f <= .25f && jump.worst / 5.18f <= .25f);
    }
    verdict("EVOLVE 100 (240 BPM, rate 4) and EVOLVE jumping 0 <-> 100 every second: no more steps "
            "above the bar (2 x steady + 0.011 V) than EVOLVE 0");
}

// =================================================================================================
// E8: denormals and non-finite EVOLVE controls.
static void denormalTest() {
    begin("E8");
    const double minutes = soak ? 10 : 1.5;
    for (int withReverb = 0; withReverb < 2; ++withReverb) {
        Rig11 a;
        a.e.c.evolve = 1, a.e.c.evolveRate = 4, a.e.c.bpm = 240, a.e.c.filterType = 2;
        a.e.c.resonance = .9f, a.e.c.feedback = .9f, a.e.c.mix = 1;
        a.e.c.space = withReverb ? .35f : 0.f;
        a.e.c.wash = withReverb ? .5f : 0.f;
        long tiny = 0, tinyMem = 0, nonzero = 0;
        const long chord = 5L * kSr, total = chord + (long)(minutes * 60 * kSr);
        for (long i = 0; i < total; ++i) {
            Stereo y = a.step(i < chord ? chordAt(i) : Stereo());
            tiny += subnormal(y.l) + subnormal(y.r);
            if (i > total - kSr)
                nonzero += y.l != 0.f || y.r != 0.f;
            if (i % (10L * kSr) == 0)
                tinyMem += a.tinyInMemory();
        }
        tinyMem += a.tinyInMemory();
        EXPECT(tiny == 0 && tinyMem == 0);
        std::printf("     chord 5 s then %.1f min of silence, EVOLVE 100, BP res 90, fb 90, %s: %ld "
                    "denormal outputs, %ld denormal values in the lines (checked every 10 s); "
                    "last second %s\n",
                    minutes, withReverb ? "SPACE 35 / Wash 50" : "reverb off", tiny, tinyMem,
                    nonzero ? "not yet silent" : "exactly 0");
    }
    // Non-finite and absurd EVOLVE controls at the engine.
    {
        const float nan = std::numeric_limits<float>::quiet_NaN(),
                    inf = std::numeric_limits<float>::infinity();
        const float depths[] = {nan, inf, -inf, 1e30f, -1e30f, 1.f, .5f, -nan, 1.0000001f};
        const int rates[] = {4, 0, -1, INT_MIN, 1, 64, 1000, 3};
        Rig11 a;
        a.e.c.bpm = 240, a.e.c.space = .35f, a.e.c.feedback = .8f;
        long bad = 0, badFx = 0, badCurve = 0;
        Rng r(8);
        for (long i = 0; i < 30L * kSr; ++i) {
            if (i % (kSr / 2) == 0) {
                a.e.c.evolve = depths[r.range(0, 8)];
                a.e.c.evolveRate = rates[r.range(0, 7)];
                a.e.c.reset = r.range(0, 3) == 0;
            }
            Stereo y = a.step(chordAt(i));
            bad += !(std::isfinite(y.l) && std::isfinite(y.r) && fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
            if (a.n % 24 == 1) {
                const dub::Effective &f = a.e.fx;
                badFx += !(std::isfinite(f.tone) && std::isfinite(f.resonance) &&
                           std::isfinite(f.feedback) && std::isfinite(f.space) &&
                           std::isfinite(f.drift) && std::isfinite(f.width));
                float d = a.e.evolver.d;
                badFx += !(d >= 0.f && d <= 1.f);
                for (int c = 0; c < 4; ++c) {
                    const dub::Evolver::Curve &q = a.e.evolver.curve[c];
                    badCurve += !(a.e.evolver.x[c] >= -1.f && a.e.evolver.x[c] <= 1.f) ||
                                q.length < 1 || !std::isfinite(q.from) || !std::isfinite(q.to);
                }
            }
        }
        // NaN in the knobs EVOLVE moves, with EVOLVE 100: the effective values stay finite.
        a.e.c.evolve = 1, a.e.c.evolveRate = 4;
        a.e.c.tone = a.e.c.resonance = a.e.c.feedback = a.e.c.space = a.e.c.drift = a.e.c.width = nan;
        for (long i = 0; i < 5L * kSr; ++i) {
            Stereo y = a.step(chordAt(i));
            bad += !(std::isfinite(y.l) && std::isfinite(y.r));
            if (a.n % 24 == 1) {
                const dub::Effective &f = a.e.fx;
                badFx += !(std::isfinite(f.tone) && std::isfinite(f.resonance) &&
                           std::isfinite(f.feedback) && std::isfinite(f.space) &&
                           std::isfinite(f.drift) && std::isfinite(f.width));
            }
        }
        EXPECT(bad == 0 && badFx == 0 && badCurve == 0);
        std::printf("     EVOLVE NaN / +-Inf / +-1e30, rate INT_MIN / -1 / 0 / 1000, Resets, then NaN "
                    "in all six knobs at EVOLVE 100: %ld bad output samples, %ld blocks with a "
                    "non-finite effective control or depth out of [0,1], %ld bad curve states\n",
                    bad, badFx, badCurve);
    }
    // Rate INT_MAX at a restart: the Evolver clamps the rate to 1..1024 bars, so i*R cannot
    // overflow (UBSan would report it in the sanitizer build). Unreachable through the adapter
    // (4..64 bars), reachable through Controls::evolveRate.
    {
        dub::Evolver ev;
        ev.restart(1, INT_MAX);
        long wrong = 0;
        for (int i = 0; i < 4; ++i)
            wrong += ev.curve[i].length != 1024 - (i * 1024) / 4;
        EXPECT(wrong == 0);
        std::printf("     Evolver::restart(seed, INT_MAX): rate clamped to 1024 bars, %ld of 4 "
                    "first segment lengths wrong (curve 3: %d bars)\n",
                    wrong, ev.curve[3].length);
    }
    verdict("no denormals in 10 min of tail with EVOLVE 100; non-finite or absurd EVOLVE controls "
            "harmless");
}

// =================================================================================================
// E9: soak through the adapter, random moves of every parameter incl. the seven new ones.
static long totalTiny = 0;
static void soakRun(int frames, int moves, uint32_t seed) {
    Unit u(frames);
    Rng r(seed);
    u.v[pOutputMode] = 1;
    long evolveOnMoves = 0;
    for (int n = 0; n < moves; ++n) {
        if (n % 16 == 0)
            u.source = (Source)r.range(0, kSources - 1);
        int count = r.range(0, 9) ? 1 : r.range(2, 12);
        for (int k = 0; k < count; ++k) {
            int i;
            if (r.range(0, 2) == 0)
                i = r.range(pEvolve, pEvolveWidth); // a third of the moves on EVOLVE
            else
                do
                    i = r.range(0, pCount - 1);
                while (i >= pInL && i <= pResetCv);
            const _NT_parameter &q = parameters[i];
            int kind = r.range(0, 5);
            u.v[i] = (int16_t)(kind == 0 ? q.min : (kind == 1 ? q.max : r.range(q.min, q.max)));
            if (i == pSound && kind >= 4)
                u.v[i] = (int16_t)r.range(-32768, 32767);
        }
        evolveOnMoves += u.v[pEvolve] > 0;
        u.run((r.range(0, 3) ? r.range(24, 2400) : r.range(2400, 48000)) / frames + 1);
        if (n % 512 == 0) {
            EXPECT(u.guardsIntact());
            int colour;
            u.marker(colour);
        }
    }
    for (int i = 0; i < pCount; ++i)
        u.v[i] = parameters[i].def;
    u.v[pOutputMode] = 1;
    u.source = kChord;
    float before = u.peak;
    u.peak = 0;
    u.run(u.blocksFor(3.0));
    EXPECT(u.peak > .1f);
    EXPECT(u.bad == 0 && u.guardsIntact());
    totalTiny += u.tiny; // judged in E13 (present in b10 as well)
    std::printf("     %2d frames per block, %d moves (EVOLVE above 0 after %ld of them) over %.0f s: "
                "peak %.2f V, %ld samples not finite or above 5 V, %ld denormal outputs\n",
                frames, moves, evolveOnMoves, (double)u.pos / kSr, fmaxf(before, u.peak), u.bad,
                u.tiny);
}
static void soakTest() {
    begin("E9");
    int each = soak ? 6000 : 600;
    soakRun(24, each, 2001);
    soakRun(64, each, 2002);
    soakRun(4, each / 2, 2003);
    soakRun(32, each / 2, 2004);
    std::printf("     REPORT E9: %ld denormal output samples in the soak (cause and judgement: E13; "
                "they appear with EVOLVE held at 0 too)\n",
                totalTiny);
    verdict("random moves of all 49 parameters through the adapter: finite, within 5 V, memory "
            "guards intact");
}

// =================================================================================================
// E10: adapter. A b10 preset (42 values) loads with the new values at their defaults and sounds
// as before; the EVO marker.
static void adapterTest() {
    begin("E10");
    // The host fills the values the preset does not have with the defaults.
    {
        Unit u;
        u.block();
        const dub::Controls &c = u.e().c;
        EXPECT(c.evolve == 0.f && c.evolveRate == 8 && c.evolveTone && c.evolveFeedback &&
               c.evolveSpace && c.evolveDrift && c.evolveWidth);
    }
    Rng r(4242);
    int16_t preset[pCount];
    long worstDiff = 0;
    for (int n = 0; n < 4; ++n) {
        ownerSetting(preset);
        if (n == 1)
            preset[pFilterType] = 2, preset[pResonance] = 70, preset[pFeedback] = 105, preset[pWash] = 40;
        if (n >= 2) // random b10 values in the first 42 positions (wiring left alone)
            for (int i = 0; i < pSound; ++i)
                if (i < pInL || i > pResetCv)
                    preset[i] = (int16_t)r.range(parameters[i].min, parameters[i].max);
        preset[pOutputMode] = 1;
        for (int i = pEvolve; i < pCount; ++i)
            preset[i] = parameters[i].def;
        Exactness x = adapterExact(preset, false, soak ? 30 : 10, 1);
        EXPECT(x.differing == 0);
        worstDiff = std::max(worstDiff, x.differing);
        std::printf("     b10 preset %d (%s) with the new values at their defaults: %ld samples "
                    "differ from the b10 engine (max %g V)\n",
                    n + 1, n == 0 ? "owner's setting" : (n == 1 ? "BP hold 105, Wash 40" : "random"),
                    x.differing, x.worst);
    }
    // The marker: absent at EVOLVE 0, present with EVOLVE above 0 (b16: the parameter, not the
    // smoothed depth), colour 5..15 following curve A.
    {
        Unit u;
        u.v[pBpm] = 240;
        u.v[pEvolveRate] = (int16_t)rateIndex(4);
        int colour = -1;
        long shownAtZero = 0, wrongColour = 0, mismatch = 0, shownBlocks = 0, absentWithDepth = 0;
        int seen[16] = {};
        const long b = kSr / 24;
        for (long k = 0; k < 90 * b; ++k) {
            if (k == 5 * b)
                u.v[pEvolve] = 100;
            if (k == 70 * b)
                u.v[pEvolve] = 0;
            u.block();
            if (k % 10)
                continue;
            bool shown = u.marker(colour);
            // b16: the tag follows the EVOLVE parameter (the mode the centre pot press sees),
            // not the smoothed depth: it appears with the knob and goes with it.
            const bool on = u.v[pEvolve] > 0;
            if (!on)
                shownAtZero += shown;
            else if (!shown)
                ++absentWithDepth;
            if (shown) {
                ++shownBlocks;
                wrongColour += colour < 5 || colour > 15;
                if (colour >= 0 && colour <= 15)
                    seen[colour] = 1;
                float a = u.e().evolveCurve(0);
                int want = 5 + std::min(10, std::max(0, (int)(5.f * (a + 1.f) + .5f)));
                mismatch += colour != want;
            }
        }
        int distinct = 0;
        for (int i = 0; i < 16; ++i)
            distinct += seen[i];
        bool goneAtEnd = !u.marker(colour);
        EXPECT(shownAtZero == 0 && absentWithDepth == 0 && wrongColour == 0 && mismatch == 0);
        EXPECT(shownBlocks > 1000 && distinct >= 3 && goneAtEnd);
        std::printf("     EVO marker (b16 tag \"EVO F\" at x 222): shown in %ld checks (shown at "
                    "EVOLVE 0: %ld), absent with EVOLVE > 0 in %ld; colours %d distinct values, %ld outside 5..15, %ld off curve A; "
                    "gone after EVOLVE back to 0: %s\n",
                    shownBlocks, shownAtZero, absentWithDepth, distinct, wrongColour, mismatch,
                    goneAtEnd ? "yes" : "NO");
        std::printf("     REPORT E10: version \"%s\" (%zu characters), b16 tag EVO S / EVO F at x 222\n",
                    DUB_BUILD_LABEL, std::strlen(DUB_BUILD_LABEL));
    }
    verdict("a b10 preset (42 values) loads with EVOLVE off and sounds as b10 bit for bit; the EVO "
            "marker appears only with EVOLVE > 0, colour 5..15 from curve A");
}

// =================================================================================================
// E13: not EVOLVE, found by the E9 soak: the tape colour filter (TapeCharacter::tone) has no
// denormal flush. With DUB DELAY 0 (nothing else in the wet path) an impulse decays through
// the denormal range at the output. The same in b10 (and since 0.1.1).
template <class R> static long impulseTiny(long &first) {
    R a(kSr, false);
    a.e.c.dub = 0, a.e.c.mix = .5f;
    long t = 0;
    first = -1;
    for (long i = 0; i < kSr; ++i) {
        Stereo y = a.step({i == 1000 ? 5.f : 0.f, 0.f});
        if (subnormal(y.l) || subnormal(y.r)) {
            if (first < 0)
                first = i;
            ++t;
        }
    }
    return t;
}
static void tapeDenormalTest() {
    begin("E13");
    long f10, f11;
    long t10 = impulseTiny<Rig10>(f10), t11 = impulseTiny<Rig11>(f11);
    EXPECT(t11 == 0);
    std::printf("     engine defaults, DUB DELAY 0, one 5 V impulse at sample 1000, then silence: "
                "%ld denormal output samples from sample %ld on (b10: %ld from %ld). Cause: "
                "TapeCharacter::process, tone state without a flush (Source/TapeCharacter.cpp:15)\n",
                t11, f11, t10, f10);
    verdict("no denormals at the output after an impulse with DUB DELAY 0 (pre-existing, not EVOLVE)");
}

// =================================================================================================
// E11: CPU estimate (host timing, scaled; an estimate, not a measurement).
template <class E> static double timeEngine(const std::vector<float> &in, float space, float evolve,
                                            double *sink, void (*setup)(E &)) {
    Rig<E> r;
    r.e.c.space = space;
    r.e.c.wash = space > 0 ? .5f : 0.f;
    r.e.c.bpm = 240;
    setup(r.e);
    (void)evolve;
    size_t frames = in.size() / 2;
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < frames; ++i) {
        Stereo y = r.step({in[2 * i], in[2 * i + 1]});
        s += y.l + y.r;
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}
static void setup10(refb10::Engine &) {}
static void setupOff(dub::Engine &e) {
    e.c.evolve = 0;
}
static void setupOn(dub::Engine &e) {
    e.c.evolve = 1, e.c.evolveRate = 4;
}
static void cpuEstimate() {
    begin("E11");
    std::vector<float> in((size_t)kSr * 60 * 2);
    for (size_t i = 0; i < (size_t)kSr * 60; ++i) {
        in[2 * i] = chordL[i % chordL.size()];
        in[2 * i + 1] = chordR[i % chordR.size()];
    }
    double sink = 0, t10 = 1e9, tOff = 1e9, tOn = 1e9, r10 = 1e9, rOff = 1e9, rOn = 1e9;
    for (int run = 0; run < 7; ++run) {
        t10 = std::fmin(t10, timeEngine<refb10::Engine>(in, 0, 0, &sink, setup10));
        tOff = std::fmin(tOff, timeEngine<dub::Engine>(in, 0, 0, &sink, setupOff));
        tOn = std::fmin(tOn, timeEngine<dub::Engine>(in, 0, 1, &sink, setupOn));
        r10 = std::fmin(r10, timeEngine<refb10::Engine>(in, .35f, 0, &sink, setup10));
        rOff = std::fmin(rOff, timeEngine<dub::Engine>(in, .35f, 0, &sink, setupOff));
        rOn = std::fmin(rOn, timeEngine<dub::Engine>(in, .35f, 1, &sink, setupOn));
    }
    // The Evolver alone, per block.
    dub::Evolver ev;
    ev.restart(1, 4);
    const long calls = 2000000;
    uint32_t ticks = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long k = 0; k < calls; ++k) {
        if (k % 125 == 0)
            ++ticks; // 240 BPM: a 1/16 every 125 blocks
        ev.block(24, 1.f, 4, true, ticks, 12000.f, 48000.f);
        sink += ev.value(k & 3);
    }
    auto t1 = std::chrono::steady_clock::now();
    double perBlockUs = std::chrono::duration<double, std::micro>(t1 - t0).count() / calls;
    // Scaling as in the earlier estimates: the owner's reading on the NT for b8/b10 (slot 16 %
    // with the reverb off, 22 % with SPACE 35) x the host time ratio. Block budget at 48 kHz /
    // 24 frames: 500 us; host-to-NT factor = NT time per block / host time per block for b10.
    const double blocks = 60.0 * kSr / 24, hostB10Us = t10 * 1000.0 / blocks;
    const double factor = .16 * 500.0 / hostB10Us;
    std::printf("     60 s of chord at 48 kHz, 240 BPM, best of 7: b10 %.1f ms, b11 EVOLVE 0 %.1f ms "
                "(x %.3f), b11 EVOLVE 100 rate 4 %.1f ms (x %.3f); with SPACE 35: b10 %.1f, EVOLVE "
                "0 %.1f (x %.3f), EVOLVE 100 %.1f (x %.3f) (checksum %g)\n",
                t10, tOff, tOff / t10, tOn, tOn / t10, r10, rOff, rOff / r10, rOn, rOn / r10, sink);
    std::printf("     Evolver::block alone: %.3f us per block on the host; host-to-NT factor %.1f "
                "(16 %% of 500 us / %.2f us host per b10 block) -> about %.3f %% of the NT block "
                "budget\n",
                perBlockUs, factor, hostB10Us, perBlockUs * factor / 500.0 * 100.0);
    std::printf("     ESTIMATE for the NT (reading x host ratio): reverb off 16 %% -> EVOLVE 0 %.1f %%, "
                "EVOLVE 100 %.1f %%; SPACE 35 22 %% -> EVOLVE 0 %.1f %%, EVOLVE 100 %.1f %% (limit "
                "35 %%)\n",
                16 * tOff / t10, 16 * tOn / t10, 22 * rOff / r10, 22 * rOn / r10);
    // tOff and rOff time the CURRENT engine, so later builds add their own cost to these ratios
    // (b12: about x 1.17). The EVOLVE cost itself is the Evolver check below; what must hold for
    // every build is the device budget, with margin.
    EXPECT(22 * rOn / r10 <= 30.0 && 16 * tOff / t10 <= 30.0);
    EXPECT(perBlockUs * factor / 500.0 * 100.0 < 1.0);
    verdict("host estimate: EVOLVE costs well under 1 % of the block budget (estimate, not a "
            "measurement)");
}

// =================================================================================================
// E12: listening files for the owner, owner's setting, the chord 2 s on / 6 s off.
static void listen(const char *name, const char *what, int evolve, int rate,
                   const bool *targets /* tone, feedback, space, drift, width */) {
    Unit u;
    u.source = kGated;
    ownerSetting(u.v);
    u.v[pEvolve] = (int16_t)evolve;
    u.v[pEvolveRate] = (int16_t)rateIndex(rate);
    if (targets)
        for (int k = 0; k < 5; ++k)
            u.v[pEvolveTone + k] = targets[k];
    std::vector<float> lr;
    lr.reserve((size_t)kSr * 60 * 2);
    for (long k = 0; k < u.blocksFor(60.0); ++k) {
        u.block();
        for (int i = 0; i < 24; ++i) {
            lr.push_back(u.outL[i]);
            lr.push_back(u.outR[i]);
        }
    }
    writeWav(name, lr, what);
}
static void listeningFiles() {
    begin("E12");
    listen("step4_01_evolve_000_reference", "EVOLVE 0 (reference, = b10)", 0, 8, nullptr);
    listen("step4_02_evolve_050_rate_4", "EVOLVE 50, rate 4 bars", 50, 4, nullptr);
    listen("step4_03_evolve_100_rate_4", "EVOLVE 100, rate 4 bars", 100, 4, nullptr);
    listen("step4_04_evolve_050_rate_8", "EVOLVE 50, rate 8 bars", 50, 8, nullptr);
    listen("step4_05_evolve_100_rate_8", "EVOLVE 100, rate 8 bars", 100, 8, nullptr);
    static const bool tone[5] = {1, 0, 0, 0, 0}, fbSpace[5] = {0, 1, 1, 0, 0},
                      drift[5] = {0, 0, 0, 1, 0}, width[5] = {0, 0, 0, 0, 1};
    listen("step4_06_only_tone", "EVOLVE 100, rate 4, only tone", 100, 4, tone);
    listen("step4_07_only_feedback_space", "EVOLVE 100, rate 4, only feedback + space", 100, 4, fbSpace);
    listen("step4_08_only_drift", "EVOLVE 100, rate 4, only drift (DRIFT 15)", 100, 4, drift);
    listen("step4_09_only_width", "EVOLVE 100, rate 4, only width", 100, 4, width);
    verdict("listening files written: owner's setting, chord 2 s on / 6 s off, 60 s each");
}
} // namespace st4

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    st4::soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    st4::makeChord(30.0);
    if (argc > 2 && std::strcmp(argv[2], "--only") == 0 && argc > 3) {
        std::string t = argv[3];
        if (t == "E1") st4::bypassTest();
        if (t == "E2") st4::determinismTest();
        if (t == "E3") st4::syncTest();
        if (t == "E4") st4::boundsTest();
        if (t == "E5") st4::runawayTest();
        if (t == "E6") st4::reverbWakeTest();
        if (t == "E7") st4::clickTest();
        if (t == "E8") st4::denormalTest();
        if (t == "E9") st4::soakTest();
        if (t == "E10") st4::adapterTest();
        if (t == "E11") st4::cpuEstimate();
        if (t == "E12") st4::listeningFiles();
        if (t == "E13") st4::tapeDenormalTest();
    } else {
        st4::bypassTest();
        st4::determinismTest();
        st4::syncTest();
        st4::boundsTest();
        st4::runawayTest();
        st4::reverbWakeTest();
        st4::clickTest();
        st4::denormalTest();
        st4::soakTest();
        st4::adapterTest();
        st4::tapeDenormalTest();
        if (st4::soak) {
            st4::cpuEstimate();
            st4::listeningFiles();
        }
    }
    if (failures) {
        std::printf("FAILED step 4%s: %d of %ld expectations\n", st4::soak ? " soak" : "", failures,
                    checks);
        return 1;
    }
    std::printf("ALL PASS step 4%s: %ld expectations\n", st4::soak ? " soak" : "", checks);
    return 0;
}
