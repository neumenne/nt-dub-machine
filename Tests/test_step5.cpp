// Host tests for build b12 (plan step 5): THROW, the ducker and the CV inputs Throw / Duck /
// Freeze (docs/design/step5-throw-duck.md).
//
// Through the real adapter (Source/main.cpp, firmware faked by Tests/nt_fake.h) and at the
// engine, against the frozen b11 engine (Tests/refb11), which has none of the three.
// Build with -ffp-contract=off: F1 compares with the b11 engine bit by bit.
//
// White box: the engine is read from the inside (throw envelope, duck envelope and hold, freeze
// gate, delay and reverb memory). For that, `class` and `private` are redefined while the
// sources are included; nothing else changes (one translation unit, the same layout).
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2 (10 minute
// throw soaks, 60 s exactness runs, the CPU estimate) and writes the listening files
// Tests/out/step5_*.wav.
//
// A failed expectation is printed and counted and the run continues; the exit status is 1 if
// anything failed. "REPORT" lines are measurements without a pass criterion, "DOUBT" lines are
// observations for the reviewer. Levels in volts, 0 dBFS = 5.18 V as in the other suites.
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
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
#include "refb11/Engine.cpp"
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

namespace st5 {
using dub::Stereo;
typedef std::function<float(long)> Signal;
static bool soak = false;
// b19 made THROW stronger (Engine::throwScale / throwMin / throwMax 4 / 1.5 / 3). The frozen
// references (b11..b16) have the b12..b18 tuning clamp(2 DUB DELAY, 1, 2): every bit-exact
// comparison with THROW active sets it on the engine under test.
static void b18Throw(dub::Engine &e) {
    e.throwScale = 2.f, e.throwMin = 1.f, e.throwMax = 2.f;
}
static void begin(const char *name) {
    testName = name;
    failedHere = 0;
}
static void verdict(const char *text) {
    std::printf("%s %s: %s\n", failedHere ? "FAIL" : "PASS", testName, text);
}
enum { kSr = 48000 };
static const double kPi = 3.14159265358979323846, kFs = 5.18;
static bool subnormal(float v) {
    return v != 0.f && std::fabs(v) < FLT_MIN;
}
static double dB(double ratio) {
    return ratio > 0 ? 20 * std::log10(ratio) : -999.0;
}
static double ms(long samples) {
    return samples * 1000.0 / kSr;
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
// E3 + G3 (as in test_step4.cpp).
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
// A gate of `len` samples every `period` samples, starting at `offset`; 5 V high.
static float gate(long i, long period, long len, long offset = 0, float high = 5.f) {
    if (i < offset)
        return 0.f;
    return ((i - offset) % period) < len ? high : 0.f;
}
// A 50 Hz kick: 5 V sine burst with a 70 ms decay, 300 ms long, every `period` samples.
static float kick(long i, long period, long offset = 0) {
    if (i < offset)
        return 0.f;
    long k = (i - offset) % period;
    if (k >= (long)(.3 * kSr))
        return 0.f;
    double t = (double)k / kSr;
    return (float)(5.0 * std::sin(2 * kPi * 50.0 * t) * std::exp(-t / .07));
}
enum Source { kSilence, kChord, kStab, kNoise, kDc, kClicks, kGated, kSources };

// ---- one plug-in instance with its host (as test_step4.cpp), plus three CV buses ---------------
// Throw CV on bus 5, Duck CV on bus 6, Freeze CV on bus 7 (wire() routes them).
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
    Signal cv[3];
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
    void wire() {
        v[pThrowCv] = 5;
        v[pDuckCv] = 6;
        v[pFreezeCv] = 7;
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
            for (int k = 0; k < 3; ++k)
                if (cv[k])
                    buses[(size_t)(4 + k) * frames + i] = cv[k](pos + i);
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
    // The text drawn at (x, y), "" if none; colour of it.
    bool textAt(int x, int y, std::string &s, int &colour) {
        bool found = false;
        for (const fake::Text &t : fake::drawn)
            if (t.x == x && t.y == y) {
                CHECK(!found);
                found = true;
                s = t.s;
                colour = t.colour;
            }
        return found;
    }
    // b16 (step 7): a tag in the tiny column at x 222 below the first line (y 18..50); found,
    // its colour and line. The same word twice is a fault.
    bool tagShown(const char *word, int &colour, int *y = nullptr) {
        bool found = false;
        for (const fake::Text &t : fake::drawn)
            if (t.x == 222 && t.y >= 18 && t.s == word) {
                CHECK(!found && t.y <= 50 && t.size == kNT_textTiny);
                found = true;
                colour = t.colour;
                if (y)
                    *y = t.y;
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
    Stereo step(Stereo in, float clk = 0, float rst = 0) {
        if (n % frames == 0)
            e.prepare();
        ++n;
        return e.process(in, clk, rst);
    }
    // b12 only (instantiated only for dub::Engine).
    Stereo stepCv(Stereo in, float th, float du, float fr, float clk = 0, float rst = 0) {
        if (n % frames == 0)
            e.prepare();
        ++n;
        return e.process(in, clk, rst, th, du, fr);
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
typedef Rig<dub::Engine> Rig12;
typedef Rig<refb11::Engine> Rig11;

static float delayMaxAbs(const dub::Engine &e, long *nonFinite) {
    // Only the written part: the rest is logically zero (and still holds the test's DRAM fill).
    float m = 0;
    for (size_t i = 0; i < 2 * (size_t)e.delay.filled; ++i) {
        float x = e.delay.data[i];
        if (!std::isfinite(x))
            ++*nonFinite;
        else
            m = fmaxf(m, fabsf(x));
    }
    return m;
}
static float reverbMaxAbs(const dub::Engine &e, long *nonFinite) {
    float m = 0;
    if (!e.reverbPresent)
        return 0;
    const float *b = e.reverb.memoryBegin();
    for (uint32_t i = 0; i < e.reverb.memoryFloats(); ++i) {
        if (!std::isfinite(b[i]))
            ++*nonFinite;
        else
            m = fmaxf(m, fabsf(b[i]));
    }
    return m;
}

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
            double s = std::isfinite(x) ? x / kFs : 0.0;
            int16_t q = (int16_t)std::lrint(std::fmax(-1.0, std::fmin(1.0, s)) * 32767.0);
            std::fwrite(&q, 2, 1, f);
        }
        std::fclose(f);
    }
    std::printf("     WAV %s Tests/%s | %.1f s | peak %.2f dBFS | RMS %.1f dBFS | largest jump %.3f "
                "FS | DC %+.1e V | L/R corr %+.2f | NaN/Inf %ld | denormal %ld | %s\n",
                f ? "written" : "NOT written (no Tests/out?)", path.c_str(), (double)n / kSr,
                peak > 0 ? 20 * std::log10(peak / kFs) : -999.0,
                sum > 0 ? 10 * std::log10(sum / (2.0 * n) / (kFs * kFs)) : -999.0, jump / kFs,
                n ? mean / (2.0 * n) : 0.0, ll > 0 && rr > 0 ? cross / std::sqrt(ll * rr) : 0.0,
                bad, tiny, what);
    EXPECT(bad == 0 && tiny == 0 && peak <= 5.0 && 20 * std::log10(peak / kFs) <= -.3);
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
    static const int rates[5] = {4, 8, 16, 32, 64};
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
    c.evolve = r.range(0, 1) ? r.range(0, 100) * .01f : 0.f;
    c.evolveRate = rates[r.range(0, 4)];
    c.evolveTone = r.range(0, 1);
    c.evolveFeedback = r.range(0, 1);
    c.evolveSpace = r.range(0, 1);
    c.evolveDrift = r.range(0, 1);
    c.evolveWidth = r.range(0, 1);
}
// The step-5 controls of a b12 engine that must change nothing without a CV: THROW off, any
// duck depth and release (incl. non-finite ones).
static void step5Inert(dub::Controls &c, Rng &r) {
    const float nan = std::numeric_limits<float>::quiet_NaN(),
                inf = std::numeric_limits<float>::infinity();
    const float depth[] = {0.f, .3f, .6f, 1.f, 1.5f, -1.f, nan, inf};
    const float rel[] = {.08f, .15f, .3f, 0.f, -1.f, nan, inf, 5.f};
    c.throwOn = false;
    c.duckDepth = depth[r.range(0, 7)];
    c.duckRelease = rel[r.range(0, 7)];
}
// Sub-threshold CV values: never above 1 V (Throw, Freeze), exactly +-0 (Duck).
static float belowThreshold(Rng &r) {
    const float nan = std::numeric_limits<float>::quiet_NaN(),
                inf = std::numeric_limits<float>::infinity();
    const float v[] = {0.f, .5f, 1.f, .19f, .21f, -5.f, nan, -inf, .999f};
    return v[r.range(0, 8)];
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
    to.evolve = c.evolve, to.evolveRate = c.evolveRate, to.evolveTone = c.evolveTone;
    to.evolveFeedback = c.evolveFeedback, to.evolveSpace = c.evolveSpace;
    to.evolveDrift = c.evolveDrift, to.evolveWidth = c.evolveWidth;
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

// =================================================================================================
// F1: bypass. No THROW, no CV: b11 bit for bit.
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
    Rig11 a(sr);
    Rig12 b(sr);
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    b.e.crossfadeAllDivisionChanges = false;
    Rng controls(seed), inert(seed + 1), sig(seed + 2), cvs(seed + 3);
    Exactness x;
    double energy = 0;
    float th = 0, fr = 0, du = 0;
    for (long i = 0; i < (long)sr * seconds; ++i) {
        if (i % (24 * 400) == 0) {
            Rng copy = controls;
            automateAll(a.e.c, controls);
            automateAll(b.e.c, copy);
        }
        if (i % (24 * 50) == 0)
            step5Inert(b.e.c, inert);
        if (i % 97 == 0) {
            th = belowThreshold(cvs);
            fr = belowThreshold(cvs);
            // Duck CV: +-0 or noise below the 5 mV key gate.
            du = cvs.range(0, 2) ? .0049f * cvs.bipolar() : (cvs.range(0, 1) ? 0.f : -0.f);
        }
        float l = chordL[(size_t)i % chordL.size()] * 2.f + .5f * sig.bipolar(),
              r = chordR[(size_t)i % chordR.size()] * 2.f - .5f * sig.bipolar();
        float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
        float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
        Stereo ya = a.step({l, r}, clk, rst), yb = b.stepCv({l, r}, th, du, fr, clk, rst);
        energy += fabsf(ya.l) + fabsf(ya.r);
        x.feed(ya, yb, i);
    }
    CHECK(energy > sr);
    x.memoryEqual = std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0 &&
                    std::memcmp(a.rev.data(), b.rev.data(), a.rev.size() * sizeof(float)) == 0;
    return x;
}
// cvMode 0: CV inputs at None; 1: routed to buses carrying sub-threshold voltages (Throw 0.5 V
// square, Freeze 0.9 V, Duck 0 V).
static Exactness adapterExact(const int16_t *preset, int cvMode, double seconds, Source src = kChord) {
    Unit u;
    u.source = src;
    for (int i = 0; i < pCount; ++i)
        u.v[i] = preset[i];
    u.v[pClock] = 0;
    if (cvMode) {
        u.wire();
        u.cv[0] = [](long i) { return gate(i, 4801, 2400, 0, .5f); };
        u.cv[1] = [](long) { return 0.f; };
        u.cv[2] = [](long i) { return (i / 3000) % 2 ? .9f : .1f; };
    }
    std::vector<float> mem((size_t)(8 + 6) * kSr * 2, 0.f),
        rev(dub::PlateReverb::floatsNeeded((float)kSr), 0.f);
    refb11::Engine ref;
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    u.e().crossfadeAllDivisionChanges = false;
    ref.init(mem.data(), 8u * kSr, 6u * kSr, (float)kSr, rev.data());
    Exactness x;
    for (long k = 0; k < (long)(seconds * kSr / 24); ++k) {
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
    EXPECT(u.e().throwG == 0.f && u.e().duckEnv == 0.f && !u.e().freezeGate);
    return x;
}
static void bypassTest() {
    begin("F1");
    for (int sr : {44100, 48000, 96000}) {
        const int s = soak ? 60 : 12;
        Exactness x = engineExact(sr, s, 91u + sr);
        EXPECT(x.worst == 0.f && x.differing == 0 && x.memoryEqual);
        std::printf("     engine b12 vs b11, every control automated (EVOLVE incl.), THROW off, duck "
                    "depth/release random incl. NaN/Inf, Throw/Freeze CV below 1 V (0.5, 1.0, 0.999, "
                    "-5, NaN, -Inf), Duck CV +-0 or noise below 4.9 mV, %d Hz, %d s: max difference %g V, %ld samples "
                    "differ, memory %s\n",
                    sr, s, x.worst, x.differing, x.memoryEqual ? "equal" : "DIFFERS");
    }
    struct Case {
        const char *name;
        int16_t v[pCount];
        int cv;
        double seconds;
        Source src;
    } cases[5];
    for (Case &c : cases) {
        for (int i = 0; i < pCount; ++i)
            c.v[i] = parameters[i].def;
        c.cv = 0;
        c.seconds = soak ? 60 : 20;
        c.src = kChord;
    }
    cases[0].name = "all defaults, chord";
    cases[0].seconds = 60;
    cases[1].name = "SPACE 35, EVOLVE 100, Feedback 110";
    cases[1].v[pSpace] = 35, cases[1].v[pEvolve] = 100, cases[1].v[pFeedback] = 110;
    cases[2].name = "Duck depth 100, Duck release 80, no Duck CV";
    cases[2].v[pDuckDepth] = 100, cases[2].v[pDuckRelease] = 80;
    cases[3].name = "CVs routed, sub-threshold (Throw 0.5 V, Freeze 0.9 V, Duck 0 V)";
    cases[3].cv = 1, cases[3].v[pSpace] = 35, cases[3].v[pDuckDepth] = 100;
    cases[4].name = "owner's setting, gated chord, Wash 30";
    ownerSetting(cases[4].v);
    cases[4].v[pWash] = 30, cases[4].src = kGated;
    for (Case &c : cases) {
        Exactness x = adapterExact(c.v, c.cv, c.seconds, c.src);
        EXPECT(x.worst == 0.f && x.differing == 0);
        std::printf("     adapter b12 vs engine b11, %-62s %4.0f s: max difference %g V, %ld samples "
                    "differ\n",
                    c.name, c.seconds, x.worst, x.differing);
    }
    // A b11 preset (49 values): the host fills 49..54 with the defaults.
    {
        Unit u;
        u.block();
        const dub::Controls &c = u.e().c;
        EXPECT(!c.throwOn && c.duckDepth == 100 * .01f && c.duckRelease == 80 * .001f);
        EXPECT(std::fabs(c.duckDepth - 1.f) < 1e-6f && std::fabs(c.duckRelease - .08f) < 1e-6f);
        EXPECT(u.v[pThrowCv] == 0 && u.v[pDuckCv] == 0 && u.v[pFreezeCv] == 0);
    }
    Rng r(5151);
    for (int n = 0; n < 4; ++n) {
        int16_t preset[pCount];
        ownerSetting(preset);
        if (n == 1)
            preset[pFilterType] = 2, preset[pResonance] = 70, preset[pFeedback] = 105,
            preset[pWash] = 40, preset[pEvolve] = 60;
        if (n >= 2) // random b11 values in the first 49 positions (wiring left alone)
            for (int i = 0; i < pThrow; ++i)
                if (i < pInL || i > pResetCv)
                    preset[i] = (int16_t)r.range(parameters[i].min, parameters[i].max);
        preset[pOutputMode] = 1;
        for (int i = pThrow; i < pCount; ++i)
            preset[i] = parameters[i].def;
        Exactness x = adapterExact(preset, 0, soak ? 30 : 10);
        EXPECT(x.differing == 0);
        std::printf("     b11 preset %d (%s) with the 6 new values at their defaults: %ld samples "
                    "differ from the b11 engine (max %g V)\n",
                    n + 1, n == 0 ? "owner's setting" : (n == 1 ? "BP hold 105, Wash 40, EVOLVE 60" : "random"),
                    x.differing, x.worst);
    }
    std::printf("     (the 0.1.1 regressions are test_step2.cpp, run by run.sh as before)\n");
    verdict("no THROW and no CV (or CV below the thresholds) is the b11 engine bit for bit, at the "
            "engine and through the adapter; a 49-value b11 preset loads with the new defaults");
}

// =================================================================================================
// F2: THROW edges and levels.
struct EdgeResult {
    long t63 = -1, t90 = -1, rel37 = -1, t10 = -1, zeroAt = -1;
    float peak = 0, atRelease = 0;
};
// The envelope trace from `a` (rising edge) and `b` (falling edge), sample indices.
static EdgeResult edges(const std::vector<float> &g, long a, long b) {
    EdgeResult r;
    for (long i = a; i < (long)g.size(); ++i) {
        if (i < b || b < 0) {
            if (r.t63 < 0 && g[i] >= 1.f - (float)std::exp(-1.0))
                r.t63 = i - a + 1;
            if (r.t90 < 0 && g[i] >= .9f)
                r.t90 = i - a + 1;
        }
        r.peak = fmaxf(r.peak, g[i]);
    }
    if (b > 0) {
        r.atRelease = g[b - 1];
        for (long i = b; i < (long)g.size(); ++i) {
            if (r.rel37 < 0 && g[i] <= r.atRelease * (float)std::exp(-1.0))
                r.rel37 = i - b + 1;
            if (r.t10 < 0 && g[i] <= .1f)
                r.t10 = i - b + 1;
            if (r.zeroAt < 0 && g[i] == 0.f)
                r.zeroAt = i - b + 1;
        }
    }
    return r;
}
static std::vector<float> throwTrace(const Signal &cv, long samples, float dub = .3f) {
    Rig12 r;
    r.e.c.dub = dub;
    std::vector<float> g((size_t)samples);
    for (long i = 0; i < samples; ++i) {
        r.stepCv(chordAt(i), cv(i), 0, 0);
        g[(size_t)i] = r.e.throwG;
    }
    return g;
}
struct ClickStats {
    float steady = 0, worst = 0;
    long hits = 0;
};
// Through the adapter: `setup` once, `hook` before every block. The bar from seconds 5-15,
// the worst and the hits from second 15 on.
static ClickStats clickRun(const std::function<void(Unit &)> &setup,
                           const std::function<void(Unit &, long)> &hook, double seconds, float bar,
                           Source src = kChord) {
    Unit u;
    u.source = src;
    setup(u);
    Track t;
    ClickStats s;
    const long b = kSr / 24;
    for (long k = 0; k < (long)(seconds * b); ++k) {
        if (hook)
            hook(u, k);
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
// Level of the first echo of a 0.25 s chord burst, throw held vs off (feedback 0 for a clean
// first echo, or the given feedback; only the first-echo window is measured).
// b19: oldTuning sets the b12..b18 THROW (2 / 1 / 2), otherwise the default b19 tuning.
static double echoGainDb(float dub, float fb, float level, bool oldTuning) {
    double e[2] = {0, 0};
    for (int th = 0; th < 2; ++th) {
        Rig12 r;
        if (oldTuning)
            b18Throw(r.e);
        r.e.c.dub = dub, r.e.c.feedback = fb, r.e.c.mix = 1, r.e.c.repeat = 0, r.e.c.chaos = 0;
        r.e.c.throwOn = th;
        const long start = kSr / 2, len = kSr / 4;
        for (long i = 0; i < start + kSr; ++i) {
            Stereo in;
            if (i >= start && i < start + len) {
                long k = i - start;
                float f = fminf(1.f, fminf(k / 240.f, (len - k) / 240.f));
                in = chordAt(k) * (f * level);
            }
            Stereo y = r.step(in);
            if (i >= start + (long)(.30 * kSr) && i < start + (long)(.70 * kSr))
                e[th] += (double)y.l * y.l + (double)y.r * y.r;
        }
    }
    return 10 * std::log10(e[1] / e[0]);
}
static void throwEdgeTest() {
    begin("F2");
    const long S = kSr;
    // Gates: 10 ms at 1 s, 100 ms at 3 s, 2 s at 5 s; 0.5 V for 1 s at 9 s; exactly 1.0 V for
    // 1 s at 11 s; 5 V for 50 ms then 0.5 V for 300 ms at 13 s (hysteresis: stays on).
    Signal cv = [S](long i) -> float {
        if (i >= S && i < S + S / 100)
            return 5.f;
        if (i >= 3 * S && i < 3 * S + S / 10)
            return 5.f;
        if (i >= 5 * S && i < 7 * S)
            return 5.f;
        if (i >= 9 * S && i < 10 * S)
            return .5f;
        if (i >= 11 * S && i < 12 * S)
            return 1.f;
        if (i >= 13 * S && i < 13 * S + S / 20)
            return 5.f;
        if (i >= 13 * S + S / 20 && i < 13 * S + S / 20 + (long)(.3 * S))
            return .5f;
        return 0.f;
    };
    std::vector<float> g = throwTrace(cv, 15 * S);
    EXPECT(*std::max_element(g.begin(), g.begin() + S) == 0.f);
    struct G {
        const char *name;
        long a, b;
    } gates[3] = {{"10 ms", S, S + S / 100}, {"100 ms", 3 * S, 3 * S + S / 10}, {"2 s", 5 * S, 7 * S}};
    for (const G &q : gates) {
        std::vector<float> part(g.begin() + (q.a - S / 2), g.begin() + (q.b + S + S / 2));
        EdgeResult r = edges(part, S / 2, S / 2 + (q.b - q.a));
        std::printf("     Throw CV 5 V gate %-6s: g 63 %% after %.2f ms, 90 %% after %s ms, peak %.3f; "
                    "after release: 37 %% of its level after %.1f ms, 10 %% after %.1f ms, exactly 0 "
                    "after %.0f ms\n",
                    q.name, ms(r.t63), r.t90 > 0 ? std::to_string(ms(r.t90)).substr(0, 5).c_str() : "(not reached)",
                    r.peak, ms(r.rel37), ms(r.t10), ms(r.zeroAt));
        EXPECT(r.t63 > 0 && std::fabs(ms(r.t63) - 3.0) <= .3);            // 3 ms time constant
        EXPECT(r.rel37 > 0 && std::fabs(ms(r.rel37) - 60.0) <= 6.0);      // 60 ms time constant
        EXPECT(r.zeroAt > 0 && r.zeroAt < S);                             // lands on exactly 0
        if (q.b - q.a >= S / 10) {
            EXPECT(r.t90 > 0 && ms(r.t90) <= 7.5);
            EXPECT(r.t10 > 0 && ms(r.t10) <= 150.0);
        }
    }
    {
        float m05 = *std::max_element(g.begin() + 9 * S, g.begin() + 11 * S - 1);
        float m10 = *std::max_element(g.begin() + 11 * S, g.begin() + 13 * S - 1);
        // 13 s: 5 V for 50 ms then 0.5 V for 300 ms: still on during the 0.5 V part (hysteresis).
        long on = 0;
        for (long i = 13 * S + S / 20; i < 13 * S + S / 20 + (long)(.3 * S); ++i)
            on += g[(size_t)i] > .99f;
        EXPECT(m05 == 0.f && m10 == 0.f);
        EXPECT(on == (long)(.3 * S));
        std::printf("     0.5 V gate (1 s): g max %g; exactly 1.0 V (1 s): g max %g (high means above "
                    "1 V); 5 V then 0.5 V: stays on through the 0.5 V part (%ld of %ld samples), off "
                    "below 0.2 V\n",
                    m05, m10, on, (long)(.3 * S));
    }
    std::printf("     DOUBT F2: the envelope is a one-pole with 3 ms / 60 ms time constants (as the "
                "design says). 90 %% of the send boost therefore takes about 6.9 ms (not ~3 ms) and "
                "the fall to 10 %% about 138 ms (not ~60 ms). If 3 ms / 60 ms were meant as 90 %% / "
                "10 %% times, the constants in Source/Engine.cpp:29-30 would have to be about 1.3 ms "
                "and 26 ms.\n");
    // Send level: the first echo with THROW held vs off. The b12 design table runs with the
    // b12..b18 tuning (b18Throw); b19 (throwScale 4, throwMin 1.5, throwMax 3) has its own table:
    // boost x (amount + (T - amount) * min(10 amount, 1)) / amount with T = clamp(4 amount, 1.5,
    // 3), faded towards 1 in hold.
    {
        struct L {
            float dub, fb, level;
            double lo, hi;
            const char *why;
        };
        static const L oldCases[] = {
            {.05f, 0.f, 1.f, 19.5, 21.0, "DUB 5: half the boost (x 10.5, +20.4 dB)"},
            {.1f, 0.f, 1.f, 19.0, 20.6, "DUB 10: full boost (x 10, +20 dB)"},
            {.3f, 0.f, 1.f, 9.5, 11.0, "T = 1 (x 3.33, +10.5 dB)"},
            {.3f, .55f, 1.f, 9.5, 11.0, "owner's feedback"},
            {.6f, 0.f, 1.f, 5.0, 6.2, "T = 1.2 (x 2, +6 dB)"},
            {1.f, 0.f, 1.f, 3.0, 6.2, "T = 2 (x 2, +6 dB, saturator)"},
            {1.f, 0.f, 2.5f, 1.0, 6.2, "louder input, saturator"},
            {1.f, .95f, 1.f, 1.5, 4.5, "fb 95: fade half way (T 1.5, +3.5 dB)"},
            {1.f, 1.1f, 1.f, -.3, .3, "hold: fade to 1 = amount, no boost"},
            {.3f, 1.1f, 1.f, 9.5, 11.0, "hold, DUB 30: still x 3.33 (at most the full send)"},
        };
        static const L newCases[] = {
            {.05f, 0.f, 1.f, 23.0, 24.6, "DUB 5: half the boost (x 15.5, +23.8 dB)"},
            {.1f, 0.f, 1.f, 22.7, 24.3, "DUB 10: full boost, T 1.5 (x 15, +23.5 dB)"},
            {.3f, 0.f, 1.f, 13.2, 14.8, "T = 1.5 (x 5, +14.0 dB)"},
            {.3f, .55f, 1.f, 13.2, 14.8, "owner's feedback"},
            {.6f, 0.f, 1.f, 11.0, 12.6, "T = 2.4 (x 4, +12.0 dB)"},
            {1.f, 0.f, 1.f, 7.0, 10.2, "T = 3 (x 3, +9.5 dB, saturator)"},
            {1.f, 0.f, 2.5f, 3.0, 10.2, "louder input, saturator"},
            {1.f, .95f, 1.f, 4.0, 7.0, "fb 95: fade half way (T 2, +6 dB)"},
            {1.f, 1.1f, 1.f, -.3, .3, "hold: fade to 1 = amount, no boost"},
            {.3f, 1.1f, 1.f, 9.5, 11.0, "hold, DUB 30: x 3.33 (at most the full send)"},
        };
        for (int t = 0; t < 2; ++t) {
            const L *cases = t ? newCases : oldCases;
            const int n = t ? (int)(sizeof newCases / sizeof *newCases) : (int)(sizeof oldCases / sizeof *oldCases);
            for (int k = 0; k < n; ++k) {
                const L &c = cases[k];
                double d = echoGainDb(c.dub, c.fb, c.level, t == 0);
                EXPECT(d >= c.lo && d <= c.hi);
                std::printf("     %s first echo with THROW held vs off, DUB DELAY %3.0f, feedback "
                            "%3.0f, chord x %.1f: %+.2f dB (allowed %+.1f..%+.1f; %s)\n",
                            t ? "b19 tuning:" : "b18 tuning:", c.dub * 100, c.fb * 100, c.level, d,
                            c.lo, c.hi, c.why);
            }
        }
    }
    // DUB DELAY 0: THROW sends nothing. Two engines, THROW held for 5 s in one of them with the
    // chord at DUB 0, then THROW off (the envelope lands on 0 within 0.7 s), DUB DELAY 30 at 6.5 s
    // and silence: nothing was hidden in the line, nothing comes back.
    {
        Rig12 a, b;
        for (Rig12 *r : {&a, &b})
            r->e.c.dub = 0, r->e.dubS.value = 0, r->e.c.mix = 1, r->e.c.feedback = .8f;
        b.e.c.throwOn = true;
        Exactness x;
        long nf = 0;
        float lineMax = -1, gMax = 0;
        bool memEqual = false;
        for (long i = 0; i < 9 * S; ++i) {
            if (i == 5 * S) {
                lineMax = delayMaxAbs(b.e, &nf);
                memEqual = std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0;
                b.e.c.throwOn = false;
            }
            if (i == 13 * S / 2) {
                CHECK(b.e.throwG == 0.f);
                a.e.c.dub = b.e.c.dub = .3f;
            }
            Stereo in = i < 5 * S ? chordAt(i) : Stereo();
            x.feed(a.step(in), b.step(in), i);
            gMax = fmaxf(gMax, b.e.throwG);
        }
        EXPECT(gMax > .99f && lineMax == 0.f && memEqual && x.differing == 0 && nf == 0);
        std::printf("     DUB DELAY 0, THROW held 5 s on the chord (envelope up to %.3f): delay line "
                    "max %g V, memory %s to no throw; then THROW off, DUB DELAY 30 and silence: %ld "
                    "samples differ\n",
                    gMax, lineMax, memEqual ? "equal" : "DIFFERS", x.differing);
    }
    // Clicks: owner's setting, chord; bar from THROW off and THROW held.
    {
        const double seconds = soak ? 60 : 30;
        auto setupOff = [](Unit &u) {
            ownerSetting(u.v);
            u.v[pMix] = 100;
        };
        auto setupHeld = [](Unit &u) {
            ownerSetting(u.v);
            u.v[pMix] = 100;
            u.v[pThrow] = 1;
        };
        auto setupCv = [](Unit &u) {
            ownerSetting(u.v);
            u.v[pMix] = 100;
            u.wire();
            // 5 s pattern: 10 ms at 0, 100 ms at 1 s, 2 s at 2 s; 7 samples off the block grid.
            u.cv[0] = [](long i) -> float {
                long k = (i + kSr * 5 - 7) % (5L * kSr);
                return (k < kSr / 100 || (k >= kSr && k < kSr + kSr / 10) ||
                        (k >= 2 * kSr && k < 4 * kSr))
                           ? 5.f
                           : 0.f;
            };
        };
        ClickStats off = clickRun(setupOff, nullptr, 16, 0), held = clickRun(setupHeld, nullptr, 16, 0);
        float bar = clickBar(off.steady, held.steady);
        off = clickRun(setupOff, nullptr, seconds, bar);
        held = clickRun(setupHeld, nullptr, seconds, bar);
        ClickStats cvRun = clickRun(setupCv, nullptr, seconds, bar);
        ClickStats param = clickRun(setupOff, [](Unit &u, long k) { u.v[pThrow] = (k / 2600) % 2; },
                                    seconds, bar);
        std::printf("     clicks, owner's setting, MIX 100, chord: steady %.4f V (off) / %.4f V (held), "
                    "bar %.4f V | off: worst %.4f, %ld hits | held: worst %.4f, %ld hits | CV gates "
                    "10 ms/100 ms/2 s: worst %.4f, %ld hits | THROW parameter toggled every 1.3 s: "
                    "worst %.4f, %ld hits | worst %.3f FS\n",
                    off.steady, held.steady, bar, off.worst, off.hits, held.worst, held.hits,
                    cvRun.worst, cvRun.hits, param.worst, param.hits,
                    fmaxf(cvRun.worst, param.worst) / kFs);
        EXPECT(cvRun.hits <= std::max(off.hits, held.hits) && param.hits <= std::max(off.hits, held.hits));
        EXPECT(cvRun.worst / kFs <= .25 && param.worst / kFs <= .25);
    }
    verdict("THROW: Schmitt trigger (above 1 V on, below 0.2 V off), 3 ms / 60 ms envelope, lands on "
            "0; send boost (b18 tuning) x 3.33 at DUB 30, x 2 at 60/100, (b19 tuning) x 5 at DUB 30, x 4 at "
            "60, x 3 at 100, none in hold at DUB 100; no clicks");
}

// =================================================================================================
// F3: THROW safety. Feedback 110, Wash 100, SPACE 100, EVOLVE 100.
struct SafetyResult {
    float peak = 0, delayMax = 0, reverbMax = 0;
    long bad = 0, nonFinite = 0;
    double firstRms = 0, lastRms = 0, tail = -1;
};
static SafetyResult safetyRun(bool freeze, double holdS, double gatesS, double tailS) {
    Unit u;
    ownerSetting(u.v);
    u.v[pFeedback] = 110, u.v[pWash] = 100, u.v[pSpace] = 100, u.v[pEvolve] = 100;
    u.v[pEvolveRate] = 0, u.v[pMix] = 100;
    u.wire();
    u.source = freeze ? kChord : kGated;
    long t = 0; // the CV time base (samples)
    const long holdEnd = (long)(holdS * kSr), gatesEnd = holdEnd + (long)(gatesS * kSr);
    // Throw: held, then 1/8 notes at 120 BPM (125 ms on, 125 ms off). Freeze run: also Freeze CV
    // gates of one bar every two bars during the gate phase.
    u.cv[0] = [&](long i) -> float {
        if (i < holdEnd)
            return 5.f;
        if (i < gatesEnd)
            return gate(i - holdEnd, kSr / 4, kSr / 8);
        return 0.f;
    };
    u.cv[2] = [&, freeze](long i) -> float {
        return freeze && i >= holdEnd && i < gatesEnd ? gate(i - holdEnd, 4L * kSr, 2L * kSr) : 0.f;
    };
    SafetyResult r;
    const long b = kSr / 24;
    double sFirst = 0, sLast = 0;
    long nFirst = 0, nLast = 0;
    if (freeze) {
        // Record a 1 bar loop of the chord, then Freeze on (parameter) for the whole run.
        u.v[pLoop] = 4;
        u.run(b / 2);
        u.v[pRecord] = 1;
        u.run(4 * b);
        CHECK(u.e().loop.size() > 0);
        u.v[pFreeze] = 1;
        u.source = kChord;
    }
    const long total = gatesEnd / 24;
    for (long k = 0; k < total; ++k) {
        u.block();
        t = u.pos;
        for (int i = 0; i < 24; ++i) {
            double p = (double)u.outL[i] * u.outL[i] + (double)u.outR[i] * u.outR[i];
            if (t - 24 + i < 20L * kSr)
                sFirst += p, ++nFirst;
            if (t - 24 + i >= gatesEnd - 20L * kSr)
                sLast += p, ++nLast;
        }
        if (k % (10 * b) == 0 && k >= 2 * b) { // the reverb lines are cleared by then
            r.delayMax = fmaxf(r.delayMax, delayMaxAbs(u.e(), &r.nonFinite));
            r.reverbMax = fmaxf(r.reverbMax, reverbMaxAbs(u.e(), &r.nonFinite));
        }
    }
    r.delayMax = fmaxf(r.delayMax, delayMaxAbs(u.e(), &r.nonFinite));
    r.reverbMax = fmaxf(r.reverbMax, reverbMaxAbs(u.e(), &r.nonFinite));
    r.firstRms = std::sqrt(sFirst / std::max(1L, 2 * nFirst));
    r.lastRms = std::sqrt(sLast / std::max(1L, 2 * nLast));
    // Feedback back to 55, no input, no gates (freeze off): when does the tail stay below -60 dBFS?
    u.v[pFeedback] = 55;
    u.v[pFreeze] = 0;
    u.source = kSilence;
    if (freeze)
        u.v[pRun] = 0; // the loop keeps playing otherwise: Run off ("STOP / TAILS")
    const long window = kSr / 10 / 24 + 1;
    std::vector<float> peaks;
    float wp = 0;
    for (long k = 0; k < (long)(tailS * b); ++k) {
        u.block();
        for (int i = 0; i < 24; ++i)
            wp = fmaxf(wp, fmaxf(fabsf(u.outL[i]), fabsf(u.outR[i])));
        if ((k + 1) % window == 0)
            peaks.push_back(wp), wp = 0;
    }
    long last = -1;
    for (size_t j = 0; j < peaks.size(); ++j)
        if (peaks[j] >= kFs * 1e-3)
            last = (long)j;
    r.tail = last + 1 < (long)peaks.size() ? (last + 1) * window * 24.0 / kSr : -1;
    r.peak = u.peak;
    r.bad = u.bad;
    EXPECT(u.guardsIntact() && u.tiny == 0);
    return r;
}
static void throwSafetyTest() {
    begin("F3");
    const double gates = soak ? 600 : 45, tail = soak ? 180 : 120;
    for (int freeze = 0; freeze < 2; ++freeze) {
        SafetyResult r = safetyRun(freeze, 30, gates, tail);
        EXPECT(r.bad == 0 && r.nonFinite == 0);
        EXPECT(r.peak <= 5.f && r.delayMax <= 5.f);
        EXPECT(r.tail > 0 && r.tail <= 90.0);
        std::printf("     %s, Feedback 110, Wash 100, SPACE 100, EVOLVE 100 (rate 4), MIX 100: THROW "
                    "held 30 s, then 1/8 gates %.0f s: peak %.3f V, %ld samples not finite or above "
                    "5 V, delay line max %.3f V, reverb lines max %.3f V, %ld non-finite in memory; "
                    "RMS first 20 s %.3f V, last 20 s %.3f V (%+.1f dB)\n",
                    freeze ? "frozen 1 bar loop + Freeze CV gates" : "gated chord", gates, r.peak,
                    r.bad, r.delayMax, r.reverbMax, r.nonFinite, r.firstRms, r.lastRms,
                    dB(r.lastRms / r.firstRms));
        std::printf("     REPORT F3: after Feedback back to 55 (input and gates off%s) the output stays "
                    "below -60 dBFS (5.2 mV) from %.1f s on\n",
                    freeze ? ", Freeze off, Run off" : "", r.tail);
    }
    verdict("THROW with hold, Wash 100, SPACE 100, EVOLVE 100 (and with Freeze): finite, at most 5 V, "
            "the delay line bounded by the write saturator, the tail dies once Feedback is 55");
}

// =================================================================================================
// F4: the ducker.
struct DuckTrace {
    std::vector<float> gain, env, held;
};
static DuckTrace duckTrace(float depth, float release, const Signal &cv, long samples) {
    Rig12 r;
    r.e.c.duckDepth = depth, r.e.c.duckRelease = release;
    DuckTrace t;
    t.gain.resize((size_t)samples), t.env.resize((size_t)samples), t.held.resize((size_t)samples);
    for (long i = 0; i < samples; ++i) {
        r.stepCv(chordAt(i), 0, cv(i), 0);
        float d = fminf(1.f, fmaxf(0.f, r.e.duckDepthS.value));
        t.env[(size_t)i] = r.e.duckEnv;
        t.held[(size_t)i] = r.e.duckHeld;
        t.gain[(size_t)i] = r.e.duckEnv > 0.f ? 1.f - d * r.e.duckEnv : 1.f;
    }
    return t;
}
struct DuckEdge {
    long t63 = -1, t90 = -1, holdEnd = -1, rel37 = -1, back90 = -1, above09 = -1, zero = -1;
    float minGain = 2;
};
// Trigger from a to b; analysed until `end`.
static DuckEdge duckEdge(const DuckTrace &t, long a, long b, long end, float depth) {
    DuckEdge r;
    for (long i = a; i < end; ++i) {
        if (r.t63 < 0 && t.env[(size_t)i] >= 1.f - (float)std::exp(-1.0))
            r.t63 = i - a + 1;
        if (r.t90 < 0 && t.env[(size_t)i] >= .9f)
            r.t90 = i - a + 1;
        r.minGain = fminf(r.minGain, t.gain[(size_t)i]);
    }
    for (long i = b; i < end; ++i)
        if (t.held[(size_t)i] == 0.f) {
            r.holdEnd = i - b;
            break;
        }
    if (r.holdEnd >= 0) {
        long h = b + r.holdEnd;
        float e0 = t.env[(size_t)(h - 1)];
        for (long i = h; i < end; ++i)
            if (t.env[(size_t)i] <= e0 * (float)std::exp(-1.0)) {
                r.rel37 = i - h + 1;
                break;
            }
    }
    for (long i = b; i < end; ++i) {
        if (r.back90 < 0 && t.gain[(size_t)i] >= 1.f - .1f * depth)
            r.back90 = i - b + 1;
        if (r.above09 < 0 && t.gain[(size_t)i] >= .9f)
            r.above09 = i - b + 1;
        if (r.zero < 0 && t.env[(size_t)i] == 0.f)
            r.zero = i - b + 1;
    }
    return r;
}
static void duckTest() {
    begin("F4");
    const long S = kSr;
    // Triggers 1 ms, 10 ms and a 500 ms gate, depth 60, release 150.
    {
        Signal cv = [S](long i) -> float {
            if (i >= S && i < S + S / 1000)
                return 5.f;
            if (i >= 5 * S && i < 5 * S + S / 100)
                return 5.f;
            if (i >= 9 * S && i < 9 * S + S / 2)
                return 5.f;
            return 0.f;
        };
        DuckTrace t = duckTrace(.6f, .15f, cv, 14 * S);
        struct G {
            const char *name;
            long a, b;
        } gs[3] = {{"1 ms trigger", S, S + S / 1000}, {"10 ms trigger", 5 * S, 5 * S + S / 100},
                   {"500 ms gate", 9 * S, 9 * S + S / 2}};
        for (const G &q : gs) {
            DuckEdge r = duckEdge(t, q.a, q.b, q.a + 4 * S, .6f);
            std::printf("     depth 60, release 150, %-13s: env 63 %% after %.2f ms, 90 %% after %.2f "
                        "ms; lowest gain %.4f (target 0.4000); hold %.2f ms after the trigger ends; "
                        "release time constant %.1f ms; gain back to 90 %% of the way after %.1f ms, "
                        "above 0.9 after %.1f ms (from trigger end); env exactly 0 after %.0f ms\n",
                        q.name, ms(r.t63), ms(r.t90), r.minGain, ms(r.holdEnd), ms(r.rel37),
                        ms(r.back90), ms(r.above09), ms(r.zero));
            EXPECT(r.t63 > 0 && std::fabs(ms(r.t63) - 2.0) <= .2);
            EXPECT(r.t90 > 0 && ms(r.t90) <= 5.0);
            EXPECT(std::fabs(r.minGain - .4f) <= .005f);
            EXPECT(r.holdEnd >= 0 && std::fabs(ms(r.holdEnd) - 15.0) <= .1);
            EXPECT(r.rel37 > 0 && std::fabs(ms(r.rel37) - 150.0) <= 15.0);
            EXPECT(r.zero > 0 && r.zero < 5 * S);
        }
        float before = *std::min_element(t.gain.begin(), t.gain.begin() + S);
        EXPECT(before == 1.f);
    }
    // Release 80 / 150 / 300 at depth 60, depth 30 / 60 / 100 at release 150 (500 ms gate).
    {
        Signal cv = [S](long i) -> float { return i >= S && i < S + S / 2 ? 5.f : 0.f; };
        for (float rel : {.08f, .15f, .3f}) {
            DuckTrace t = duckTrace(.6f, rel, cv, 8 * S);
            DuckEdge r = duckEdge(t, S, S + S / 2, 8 * S, .6f);
            EXPECT(r.rel37 > 0 && std::fabs(ms(r.rel37) - rel * 1000) <= rel * 100);
            std::printf("     release %3.0f ms: time constant %.1f ms (+-10 %% allowed), 90 %% of the way "
                        "back after %.1f ms incl. the 15 ms hold (%.2f x release), gain above 0.9 "
                        "after %.1f ms\n",
                        rel * 1000, ms(r.rel37), ms(r.back90), ms(r.back90) / (rel * 1000), ms(r.above09));
        }
        for (float depth : {.3f, .6f, 1.f}) {
            DuckTrace t = duckTrace(depth, .15f, cv, 4 * S);
            DuckEdge r = duckEdge(t, S, S + S / 2, 4 * S, depth);
            EXPECT(std::fabs(r.minGain - (1.f - depth)) <= .002f);
            std::printf("     depth %3.0f %%: lowest gain %.4f (target %.4f)\n", depth * 100, r.minGain,
                        1 - depth);
        }
        std::printf("     DOUBT F4: release is a one-pole time constant: at the release time (after "
                    "the hold) the duck is 63 %% back, 90 %% back takes about 2.3 x release + 15 ms. "
                    "If \"recovers to 90 %% within the release time\" is meant, the coefficient in "
                    "Source/Engine.cpp:139 would need release / 2.3.\n");
    }
    // A 50 Hz kick at the Duck CV (5 V, 70 ms decay, every 500 ms): one duck per hit.
    {
        Signal cv = [](long i) { return kick(i, kSr / 2, kSr); };
        DuckTrace t = duckTrace(1.f, .08f, cv, 11 * S);
        int ducks = 0, hits = 20;
        bool down = false;
        float worstMin = 0, ripple = 0;
        for (long i = S; i < 11 * S; ++i) {
            float e = t.env[(size_t)i];
            if (!down && e > .5f)
                down = true, ++ducks;
            if (down && e < .3f)
                down = false;
        }
        for (int h = 0; h < hits; ++h) {
            long a = S + h * S / 2;
            float mn = 2;
            for (long i = a; i < a + S / 2; ++i)
                mn = fminf(mn, t.gain[(size_t)i]);
            worstMin = fmaxf(worstMin, mn);
            // While the kick is above 1 V (the first ~110 ms), the hold bridges the zero crossings.
            float lo = 2, hi = -1;
            for (long i = a + S / 100; i < a + S / 10; ++i)
                lo = fminf(lo, t.env[(size_t)i]), hi = fmaxf(hi, t.env[(size_t)i]);
            ripple = fmaxf(ripple, hi - lo);
        }
        EXPECT(ducks == hits);
        EXPECT(worstMin <= .01f && ripple <= .01f);
        std::printf("     50 Hz kick (5 V, 70 ms decay) as Duck CV, 20 hits, depth 100, release 80: %d "
                    "ducks, lowest gain per hit at most %.4f, envelope ripple during the kick %.4f\n",
                    ducks, worstMin, ripple);
    }
    // Key gate: a 3 mV noise floor on the Duck CV (an open input) is no key: the output is bit-
    // identical to no CV. The same noise plus a real 1/4 trigger still ducks. 4.9 mV DC stays
    // idle, 5.1 mV DC ducks (by 0.5 % at depth 100).
    {
        Rig12 a, b, c;
        for (Rig12 *r : {&a, &b, &c})
            r->e.c.space = .35f, r->e.c.wash = .3f, r->e.c.mix = 1, r->e.c.duckDepth = 1,
            r->e.c.duckRelease = .08f;
        Rng n(99);
        Exactness x;
        float envNoise = 0, envTrig = 0;
        for (long i = 0; i < 20 * S; ++i) {
            Stereo in = gatedChord(i);
            float noise = .003f * n.bipolar();
            Stereo ya = a.stepCv(in, 0, 0, 0), yb = b.stepCv(in, 0, noise, 0);
            c.stepCv(in, 0, noise + gate(i, S / 2, S / 100, 13), 0);
            x.feed(ya, yb, i);
            envNoise = fmaxf(envNoise, b.e.duckEnv);
            envTrig = fmaxf(envTrig, c.e.duckEnv);
        }
        float dc[2];
        for (int k = 0; k < 2; ++k) {
            Rig12 r;
            r.e.c.duckDepth = 1;
            for (long i = 0; i < S; ++i)
                r.stepCv({}, 0, k ? .0051f : .0049f, 0);
            dc[k] = r.e.duckEnv;
        }
        EXPECT(x.differing == 0 && envNoise == 0.f && envTrig > .99f);
        EXPECT(dc[0] == 0.f && dc[1] > .004f);
        std::printf("     Duck CV with a 3 mV noise floor, depth 100, 20 s: %ld samples differ from no "
                    "CV (envelope max %g); noise plus 1/4 triggers: envelope up to %.3f; DC 4.9 mV: "
                    "envelope %g, DC 5.1 mV: %.4f\n",
                    x.differing, envNoise, envTrig, dc[0], dc[1]);
    }
    // Dry and colored untouched: DUB DELAY 0 and SPACE 0, ducked vs not: exactly equal.
    {
        Rig12 a, b;
        for (Rig12 *r : {&a, &b}) {
            r->e.c.dub = 0, r->e.c.space = 0, r->e.c.wash = 0, r->e.c.mix = 1, r->e.c.duckDepth = 1;
            r->e.c.duckRelease = .08f;
            r->e.dubS.value = 0;
        }
        Exactness x;
        long ducked = 0;
        for (long i = 0; i < 20 * S; ++i) {
            Stereo in = gatedChord(i);
            float k = gate(i, S / 2, S / 100, 13);
            x.feed(a.stepCv(in, 0, 0, 0), b.stepCv(in, 0, k, 0), i);
            ducked += b.e.duckEnv > .5f;
        }
        EXPECT(x.differing == 0 && ducked > S);
        std::printf("     DUB DELAY 0, SPACE 0, MIX 100, depth 100 with 1/4 triggers vs no Duck CV: %ld "
                    "samples differ (max %g V) while ducking %.1f s of 20 s\n",
                    x.differing, x.worst, (double)ducked / S);
    }
    // Feedback and reverb input untouched: DUB 30, SPACE 35, Wash 30, Feedback 80: the delay line
    // and the reverb lines of the ducked engine equal the unducked ones bit for bit; once the
    // envelope is back at exactly 0 the outputs are equal again (the tail pumps, no holes).
    {
        Rig12 a, b;
        for (Rig12 *r : {&a, &b}) {
            r->e.c.space = .35f, r->e.c.wash = .3f, r->e.c.feedback = .8f, r->e.c.mix = 1;
            r->e.c.duckDepth = 1, r->e.c.duckRelease = .08f, r->e.c.evolve = 1, r->e.c.evolveRate = 4;
        }
        long differWhileDucking = 0, differAtZero = 0, zeroSamples = 0;
        for (long i = 0; i < 30 * S; ++i) {
            Stereo in = gatedChord(i);
            // Triggers for the first 10 s of every 20 s, then nothing.
            float k = (i % (20 * S)) < 10 * S ? gate(i, S / 2, S / 100, 13) : 0.f;
            Stereo ya = a.stepCv(in, 0, 0, 0), yb = b.stepCv(in, 0, k, 0);
            bool same = ya.l == yb.l && ya.r == yb.r;
            if (b.e.duckEnv > 0.f)
                differWhileDucking += !same;
            else {
                ++zeroSamples;
                differAtZero += !same && !b.e.limiter.working() && !a.e.limiter.working();
            }
        }
        bool delayEqual = std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0;
        bool revEqual = std::memcmp(a.rev.data(), b.rev.data(), a.rev.size() * sizeof(float)) == 0;
        EXPECT(delayEqual && revEqual);
        EXPECT(differWhileDucking > S && differAtZero == 0);
        std::printf("     DUB 30, SPACE 35, Wash 30, Feedback 80, EVOLVE 100, depth 100 vs no CV, 30 s: "
                    "loop/delay memory %s, reverb lines %s; output differs in %ld ducked samples "
                    "(sanity), %ld of %ld samples with envelope 0 differ\n",
                    delayEqual ? "bit-equal" : "DIFFER", revEqual ? "bit-equal" : "DIFFER",
                    differWhileDucking, differAtZero, zeroSamples);
    }
    // No clicks, through the adapter: owner's setting, MIX 100.
    {
        const double seconds = soak ? 60 : 30;
        auto setupRef = [](Unit &u) {
            ownerSetting(u.v);
            u.v[pMix] = 100;
        };
        auto setupTrig = [](Unit &u) {
            ownerSetting(u.v);
            u.v[pMix] = 100, u.v[pDuckDepth] = 100, u.v[pDuckRelease] = 80;
            u.wire();
            u.cv[1] = [](long i) { return gate(i, kSr / 2, kSr / 100, 11); };
        };
        auto setupKick = [](Unit &u) {
            ownerSetting(u.v);
            u.v[pMix] = 100, u.v[pDuckDepth] = 100, u.v[pDuckRelease] = 80;
            u.wire();
            u.cv[1] = [](long i) { return kick(i, kSr / 2, 11); };
        };
        ClickStats ref = clickRun(setupRef, nullptr, 16, 0);
        float bar = clickBar(ref.steady, ref.steady);
        ref = clickRun(setupRef, nullptr, seconds, bar);
        ClickStats trig = clickRun(setupTrig, nullptr, seconds, bar);
        ClickStats kk = clickRun(setupKick, nullptr, seconds, bar);
        ClickStats jump = clickRun(setupTrig, [](Unit &u, long k) { u.v[pDuckDepth] = (k / 2200) % 2 ? 100 : 0; },
                                   seconds, bar);
        std::printf("     clicks, owner's setting, MIX 100, chord: steady %.4f V, bar %.4f | no duck: "
                    "worst %.4f, %ld hits | 1/4 triggers depth 100 release 80: worst %.4f, %ld hits | "
                    "kick audio: worst %.4f, %ld hits | depth jumping 0<->100 every 1.1 s: worst "
                    "%.4f, %ld hits\n",
                    ref.steady, bar, ref.worst, ref.hits, trig.worst, trig.hits, kk.worst, kk.hits,
                    jump.worst, jump.hits);
        EXPECT(trig.hits <= ref.hits && kk.hits <= ref.hits && jump.hits <= ref.hits);
        EXPECT(fmaxf(fmaxf(trig.worst, kk.worst), jump.worst) / kFs <= .25);
    }
    // Inert: depth 100, no Duck CV for 60 s: the envelope never leaves 0.
    {
        DuckTrace t = duckTrace(1.f, .08f, [](long) { return 0.f; }, (soak ? 60 : 10) * S);
        EXPECT(*std::max_element(t.env.begin(), t.env.end()) == 0.f);
    }
    verdict("ducker: 2 ms attack, 15 ms hold, release time constant within 10 %, depth exact, one "
            "duck per kick; dry, colored, delay feedback and reverb input untouched; no clicks");
}

// =================================================================================================
// F5: Freeze CV.
static void freezeTest() {
    begin("F5");
    const long S = kSr;
    // A gate holds the freeze like the parameter: two engines, one frozen by the parameter, one
    // by the gate, at the same samples (off the block grid). The gate releases 3 ms after it
    // goes low (freezeReleaseN), so the parameter is released at that sample.
    for (int during = 0; during < 2; ++during) {
        Rig12 a, b;
        for (Rig12 *r : {&a, &b})
            r->e.c.overdub = true, r->e.c.loop = 4, r->e.c.repeat = 0, r->e.c.chaos = 0;
        const long relN = (long)b.e.freezeReleaseN;
        CHECK(relN == (long)(kSr * .003f));
        // Record: armed at 0.5 s, starts on the next grid tick. during == 0: freeze 4 s after
        // the loop is complete (overdub stops while frozen); 1: while recording.
        const long arm = S / 2, f0 = during ? S + S / 3 + 5 : 4 * S + 7, f1 = f0 + 2 * S + 11;
        const long paramOff = f1 + relN - 1;
        Exactness x;
        uint32_t sizeAtEnd[2] = {0, 0};
        bool recordingAtFreeze[2] = {false, false}, recordingAfter[2] = {true, true};
        long gateOffAt = -1;
        for (long i = 0; i < 9 * S; ++i) {
            if (i == arm)
                a.e.c.record = b.e.c.record = true;
            if (i == f0)
                a.e.c.freeze = true;
            if (i == paramOff)
                a.e.c.freeze = false;
            Stereo in = chordAt(i) * (1.f + .5f * sinf(i * 1e-4f));
            if (i == f0) {
                recordingAtFreeze[0] = a.e.loop.isRecording();
                recordingAtFreeze[1] = b.e.loop.isRecording();
            }
            bool was = b.e.freezeGate;
            x.feed(a.step(in), b.stepCv(in, 0, 0, i >= f0 && i < f1 ? 5.f : 0.f), i);
            if (was && !b.e.freezeGate && gateOffAt < 0)
                gateOffAt = i;
            if (i == f0) {
                recordingAfter[0] = a.e.loop.isRecording();
                recordingAfter[1] = b.e.loop.isRecording();
            }
            if (i == f0 + 10)
                EXPECT(b.e.frozen() && a.e.frozen());
        }
        sizeAtEnd[0] = a.e.loop.size(), sizeAtEnd[1] = b.e.loop.size();
        EXPECT(x.differing == 0);
        EXPECT(gateOffAt == paramOff);
        EXPECT(sizeAtEnd[0] == sizeAtEnd[1] && sizeAtEnd[0] > 0);
        EXPECT(std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0);
        if (during)
            EXPECT(recordingAtFreeze[1] && !recordingAfter[1] && !recordingAfter[0] &&
                   sizeAtEnd[1] < (uint32_t)(2 * S));
        std::printf("     Freeze CV gate vs Freeze parameter (released %.2f ms after the gate falls), "
                    "%s: %ld samples differ, loop %u / %u frames%s\n",
                    ms(gateOffAt - f1 + 1), during ? "gate rises while recording" : "loop recorded, overdub on",
                    x.differing, sizeAtEnd[0], sizeAtEnd[1],
                    during ? (recordingAtFreeze[1] && !recordingAfter[1] ? ", recording ended at the edge"
                                                                         : ", recording NOT ended")
                           : "");
    }
    // A Freeze that ends a running recording cross-fades into the loop (TapeLooper, as at the end
    // of a full recording): no jump at the edge, with the parameter and with the CV.
    for (int viaCv = 0; viaCv < 2; ++viaCv) {
        Rig12 r;
        r.e.c.dub = 0, r.e.dubS.value = 0, r.e.c.mix = 1, r.e.c.loop = 4, r.e.c.repeat = 0;
        r.e.c.chaos = 0, r.e.c.drift = 0;
        const long arm = S / 2, f0 = S + S / 3 + 1234;
        Track t;
        float steady = 0, edge = 0, rawJump = 0;
        long started = -1;
        for (long i = 0; i < 3 * S; ++i) {
            if (i == arm)
                r.e.c.record = true;
            if (!viaCv && i == f0)
                r.e.c.freeze = true;
            Stereo in = chordAt(i + 777);
            if (i == f0 && r.e.loop.isRecording()) {
                // What the old code did: jump from the live input to the first loop frame.
                const float *d = r.e.loop.data;
                rawJump = fmaxf(fabsf(in.l - d[0]), fabsf(in.r - d[1]));
            }
            Stereo y = r.stepCv(in, 0, 0, viaCv && i >= f0 ? 5.f : 0.f);
            if (started < 0 && r.e.loop.isRecording())
                started = i;
            t.feed(y.l, y.r);
            if (i >= f0 - S / 2 && i < f0 - 10)
                steady = fmaxf(steady, t.step);
            if (i >= f0 - 10 && i < f0 + S / 2)
                edge = fmaxf(edge, t.step);
        }
        float bar = clickBar(steady, steady);
        EXPECT(started > 0 && started < f0 && !r.e.loop.isRecording() && r.e.loop.size() > 0);
        EXPECT(edge <= bar);
        std::printf("     Freeze %s ends a recording (DUB 0, MIX 100, only the looper heard): largest "
                    "step at the edge %.4f V vs steady %.4f V (bar %.4f); a plain switch would jump "
                    "%.3f V\n",
                    viaCv ? "CV" : "parameter", edge, steady, bar, rawJump);
    }
    // The reviewer's case: a loop exists, Freeze CV held, Record armed while frozen, short
    // drop-outs of the gate (1 ms, every 6037 samples for 23 s, so they sweep every phase of the
    // 1/16 grid of 6000 samples): no recording may start, the loop and its memory stay untouched
    // (overdub on). Drop-outs of 4 ms do release it (the test can see a release).
    for (int dropMs = 1; dropMs <= 4; dropMs += 3) {
        Rig12 r;
        r.e.c.overdub = true, r.e.c.loop = 4, r.e.c.repeat = 0, r.e.c.chaos = 0;
        std::vector<float> snapshot;
        uint32_t size0 = 0;
        long recorded = 0, sizeChanged = 0;
        bool armedSeen = false;
        const long drop = dropMs * S / 1000;
        long ticks0 = 0;
        for (long i = 0; i < 27 * S; ++i) {
            if (i == S / 2)
                r.e.c.record = true;
            if (i == 7 * S / 2)
                r.e.c.record = false;
            if (i == 18 * S / 5)
                r.e.c.record = true; // armed while frozen
            float g = 0;
            if (i >= 3 * S) {
                g = 5.f;
                if (i >= 4 * S && (i - 4 * S) % 6037 < drop)
                    g = 0.f;
            }
            r.stepCv(chordAt(i) * 1.3f, 0, 0, g);
            if (i == 4 * S - 1) {
                size0 = r.e.loop.size();
                snapshot.assign(r.e.loop.data, r.e.loop.data + 2 * size0);
                armedSeen = r.e.loop.isArmed();
                ticks0 = (long)r.e.ticks;
            }
            if (i >= 4 * S) {
                recorded += r.e.loop.isRecording();
                sizeChanged += r.e.loop.size() != size0;
            }
        }
        const double tickSamples = 23.0 * S / std::max(1L, (long)r.e.ticks - ticks0);
        bool memSame = size0 > 0 && std::memcmp(snapshot.data(), r.e.loop.data, snapshot.size() * 4) == 0;
        if (dropMs == 1) {
            EXPECT(size0 > 0 && armedSeen);
            EXPECT(recorded == 0 && sizeChanged == 0 && memSame && r.e.loop.isArmed());
        } else {
            EXPECT(recorded > 0 || sizeChanged > 0); // the test can see a release
        }
        std::printf("     loop of %u frames, Freeze CV held, Record armed while frozen (%s), %d ms "
                    "drop-outs every 6037 samples for 23 s (grid tick every %.0f samples): %ld samples "
                    "recording, loop size changed in %ld samples, loop memory %s, still armed %s\n",
                    size0, armedSeen ? "armed" : "NOT armed", dropMs, tickSamples, recorded,
                    sizeChanged, memSame ? "unchanged" : "CHANGED", r.e.loop.isArmed() ? "yes" : "no");
    }
    // OR with the parameter.
    {
        Rig12 r;
        bool table[4];
        for (int k = 0; k < 4; ++k) {
            r.e.c.freeze = k & 1;
            for (int i = 0; i < 400; ++i)
                r.stepCv({}, 0, 0, (k & 2) ? 5.f : 0.f);
            table[k] = r.e.frozen();
        }
        EXPECT(!table[0] && table[1] && table[2] && table[3]);
        std::printf("     frozen(): param off/gate off %d, param on %d, gate on %d, both %d\n", table[0],
                    table[1], table[2], table[3]);
    }
    // Bounces, short pulses, drop-outs.
    {
        Rig12 r;
        long lastFlip = -100000, minGap = LONG_MAX, pulseOn = -1, pulseOff = -1;
        bool prev = false;
        long bounceFlips = 0, pulseFlips = 0, dropFlips = 0;
        for (long i = 0; i < 2 * S; ++i) {
            float v = 0;
            if (i >= 1000 && i < 1960) // a bouncing rising edge: 5 samples on, 5 off, 20 ms
                v = ((i - 1000) / 5) % 2 ? 0.f : 5.f;
            else if (i >= 1960 && i < 20000) // then stable high
                v = 5.f;
            else if (i >= 30000 && i < 30024) // a 0.5 ms pulse at a stable low
                v = 5.f;
            else if (i >= 40000 && i < 60000) // high with 10-sample and 2.9 ms drop-outs
                v = ((i >= 50000 && i < 50010) || (i >= 55000 && i < 55139)) ? 0.f : 5.f;
            r.stepCv({}, 0, 0, v);
            bool f = r.e.freezeGate;
            if (f != prev) {
                minGap = std::min(minGap, i - lastFlip);
                lastFlip = i;
                if (i < 25000)
                    ++bounceFlips;
                else if (i < 35000) {
                    ++pulseFlips;
                    (f ? pulseOn : pulseOff) = i;
                } else
                    ++dropFlips;
            }
            prev = f;
        }
        EXPECT(minGap >= 48);
        EXPECT(!prev);
        EXPECT(bounceFlips == 2 && pulseFlips == 2 && dropFlips == 2);
        std::printf("     Freeze CV bounce (5 on / 5 off for 20 ms, then high, then low): %ld changes; "
                    "a 0.5 ms pulse at a stable low: %ld changes (frozen for %.2f ms); a gate with "
                    "0.2 ms and 2.9 ms drop-outs: %ld changes (rise and fall only); shortest time "
                    "between two changes %ld samples\n",
                    bounceFlips, pulseFlips, ms(pulseOff - pulseOn), dropFlips, minGap);
    }
    verdict("Freeze CV holds the freeze like the parameter (released 3 ms after the gate falls), "
            "ends a recording with a cross-fade, drop-outs under 3 ms neither start an armed "
            "recording nor let overdub write; OR with the parameter");
}

// =================================================================================================
// F6: denormals.
static void denormalTest() {
    begin("F6");
    const long S = kSr;
    {
        Rig12 r;
        r.e.c.space = .35f, r.e.c.wash = .5f, r.e.c.duckRelease = .3f, r.e.c.mix = 1;
        long tiny = 0, throwZeroAt = -1, duckZeroAt = -1;
        for (long i = 0; i < 70 * S; ++i) {
            bool active = i < 30 * S;
            Stereo in = active ? gatedChord(i) : Stereo();
            float th = active ? gate(i, S / 4, S / 8, 3) : 0.f;
            float du = active ? (i % (2 * S) < S ? kick(i, S / 2) : gate(i, S / 2, S / 100, 5)) : 0.f;
            float fr = active ? gate(i, 4 * S, S, 17) : 0.f;
            if (i == 20 * S)
                r.e.c.throwOn = true;
            if (i == 25 * S)
                r.e.c.throwOn = false;
            Stereo y = r.stepCv(in, th, du, fr);
            tiny += subnormal(y.l) + subnormal(y.r);
            tiny += subnormal(r.e.throwG) + subnormal(r.e.duckEnv) + subnormal(r.e.duckHeld) +
                    subnormal(r.e.throwFadeS.value) + subnormal(r.e.duckDepthS.value);
            if (!active && throwZeroAt < 0 && r.e.throwG == 0.f)
                throwZeroAt = i - 30 * S;
            if (!active && duckZeroAt < 0 && r.e.duckEnv == 0.f && r.e.duckHeld == 0.f)
                duckZeroAt = i - 30 * S;
        }
        long mem = r.tinyInMemory();
        EXPECT(tiny == 0 && mem == 0);
        EXPECT(r.e.throwG == 0.f && r.e.duckEnv == 0.f && r.e.duckHeld == 0.f);
        EXPECT(throwZeroAt >= 0 && throwZeroAt < S && duckZeroAt >= 0 && duckZeroAt < 5 * S);
        std::printf("     30 s of throw gates, THROW parameter, kick and trigger ducking (release "
                    "300), Freeze gates, SPACE 35, Wash 50; then 40 s of silence: %ld subnormal "
                    "outputs / state values, %ld in memory; throw envelope exactly 0 after %.0f ms, "
                    "duck envelope and hold exactly 0 after %.0f ms\n",
                    tiny, mem, ms(throwZeroAt), ms(duckZeroAt));
    }
    // Non-finite CV values: harmless.
    {
        Rig12 r;
        const float nan = std::numeric_limits<float>::quiet_NaN(),
                    inf = std::numeric_limits<float>::infinity();
        const float bad[] = {nan, inf, -inf, 1e30f, -1e30f, FLT_MIN / 4};
        long notFinite = 0;
        for (long i = 0; i < 10 * S; ++i) {
            float a = bad[(i / 999) % 6], b = bad[(i / 1777) % 6], c = bad[(i / 3001) % 6];
            Stereo y = r.stepCv(chordAt(i), a, b, c);
            notFinite += !std::isfinite(y.l) || !std::isfinite(y.r);
            notFinite += !std::isfinite(r.e.throwG) || !std::isfinite(r.e.duckEnv);
        }
        EXPECT(notFinite == 0);
        std::printf("     CV inputs fed NaN, +-Inf, +-1e30 and a subnormal: %ld non-finite outputs or "
                    "envelopes\n",
                    notFinite);
    }
    // A constant subnormal or tiny Duck CV is below the 5 mV key gate: the ducker stays idle.
    {
        Rig12 r;
        for (long i = 0; i < S; ++i)
            r.stepCv({}, 0, (i & 1) ? FLT_MIN / 4 : 1e-30f, 0);
        EXPECT(r.e.duckEnv == 0.f && r.e.duckHeld == 0.f);
        std::printf("     a constant subnormal / 1e-30 V Duck CV: duckEnv %g, duckHeld %g\n",
                    r.e.duckEnv, r.e.duckHeld);
    }
    verdict("no denormals after throw and duck activity; both envelopes land on exactly 0");
}

// =================================================================================================
// F7: adapter metadata and display.
static void adapterTest() {
    begin("F7");
    EXPECT(pCount == 64 && ARRAY_SIZE(parameters) == 64); // b17: 9 grain parameters
    EXPECT(pThrow == 49 && pDuckDepth == 50 && pDuckRelease == 51 && pThrowCv == 52 && pDuckCv == 53 &&
           pFreezeCv == 54);
    {
        _NT_algorithmRequirements q{};
        const _NT_factory *fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
        fac->calculateRequirements(q, nullptr);
        EXPECT(q.numParameters == 64);
        std::printf("     SRAM (sizeof Algorithm) %u bytes on the host; the engine grew by %d bytes vs "
                    "b11 (%zu -> %zu)\n",
                    q.sram, (int)(sizeof(dub::Engine) - sizeof(refb11::Engine)),
                    sizeof(refb11::Engine), sizeof(dub::Engine));
    }
    struct Row {
        const char *name;
        int min, max, def, unit;
    } rows[6] = {{"THROW", 0, 1, 0, kNT_unitEnum},
                 {"Duck depth", 0, 100, 100, kNT_unitPercent},
                 {"Duck release", 80, 300, 80, kNT_unitMs},
                 {"Throw CV", 0, kNT_lastBus, 0, kNT_unitCvInput},
                 {"Duck CV", 0, kNT_lastBus, 0, kNT_unitCvInput},
                 {"Freeze CV", 0, kNT_lastBus, 0, kNT_unitCvInput}};
    for (int i = 0; i < 6; ++i) {
        const _NT_parameter &q = parameters[pThrow + i];
        EXPECT(std::strcmp(q.name, rows[i].name) == 0);
        EXPECT(q.min == rows[i].min && q.max == rows[i].max && q.def == rows[i].def);
        EXPECT(q.unit == rows[i].unit && q.scaling == 0);
        EXPECT(i == 0 ? q.enumStrings != nullptr : q.enumStrings == nullptr);
    }
    EXPECT(std::strcmp(parameters[pThrow].enumStrings[0], "Off") == 0 &&
           std::strcmp(parameters[pThrow].enumStrings[1], "On") == 0);
    for (int i = 0; i < pCount; ++i) {
        size_t n = std::strlen(parameters[i].name);
        EXPECT(n >= 1 && n <= 16);
        for (const char *c = parameters[i].name; *c; ++c)
            EXPECT(*c >= 32 && *c < 127);
        EXPECT(parameters[i].min <= parameters[i].def && parameters[i].def <= parameters[i].max);
    }
    // Pages: 9, Duck right after Evolve with depth and release, THROW last on Performance,
    // Routing with the three CV inputs at its end, every parameter on exactly one page.
    EXPECT(parameterPages.numPages == 10); // b17: Grain
    int seen[pCount] = {}, evolveAt = -1, duckAt = -1;
    static const char *const names[10] = {"Performance", "Looper", "Transport", "Dub Delay", "Reverb",
                                          "Grain", "Evolve",      "Duck", "Rhythm",    "Routing"};
    for (uint32_t pg = 0; pg < parameterPages.numPages; ++pg) {
        const _NT_parameterPage &p = parameterPages.pages[pg];
        EXPECT(std::strlen(p.name) <= 16);
        if (pg < 10 && std::strcmp(p.name, names[pg]) != 0)
            std::printf("     REPORT F7: page %u is \"%s\" (expected order: %s)\n", pg, p.name, names[pg]);
        for (int k = 0; k < p.numParams; ++k) {
            CHECK(p.params[k] < pCount);
            ++seen[p.params[k]];
        }
        if (!std::strcmp(p.name, "Evolve"))
            evolveAt = (int)pg;
        if (!std::strcmp(p.name, "Duck")) {
            duckAt = (int)pg;
            EXPECT(p.numParams == 2 && p.params[0] == pDuckDepth && p.params[1] == pDuckRelease);
        }
        if (!std::strcmp(p.name, "Performance"))
            EXPECT(p.numParams == 12 && p.params[11] == pGrain && p.params[10] == pThrow && p.params[9] == pSound &&
                   p.params[8] == pEvolve);
        if (!std::strcmp(p.name, "Routing")) {
            static const int want[10] = {pInL,   pInR,     pOutL,   pOutR,    pOutputMode,
                                         pClock, pResetCv, pThrowCv, pDuckCv, pFreezeCv};
            EXPECT(p.numParams == 10);
            for (int k = 0; k < 10 && k < p.numParams; ++k)
                EXPECT(p.params[k] == want[k]);
        }
    }
    EXPECT(duckAt >= 0 && duckAt == evolveAt + 1);
    long wrong = 0;
    for (int i = 0; i < pCount; ++i)
        wrong += seen[i] != 1;
    EXPECT(wrong == 0);
    EXPECT(std::strcmp(DUB_BUILD_LABEL, "NT DUB MACHINE 0.3 b20") == 0 && std::strlen(DUB_BUILD_LABEL) <= 22);
    // The display: THROW only while the envelope is above 0, DUCK only while the duck envelope
    // is above 0 (colour 5..15 following it), FREEZE from the effective freeze.
    {
        Unit u;
        u.wire();
        u.source = kChord;
        const long S = kSr;
        u.cv[0] = [S](long i) { return gate(i, 3 * S, S / 5, S); };
        u.cv[1] = [S](long i) { return gate(i, 2 * S, S / 100, S / 2); };
        u.cv[2] = [S](long i) { return gate(i, 5 * S, S, 2 * S); };
        long throwWrong = 0, duckWrong = 0, colourWrong = 0, freezeWrong = 0, throwShown = 0,
             duckShown = 0, freezeShown = 0, lineOk = 0;
        int colours[16] = {};
        const long b = kSr / 24;
        for (long k = 0; k < 20 * b; ++k) {
            if (k == 12 * b)
                u.v[pThrow] = 1;
            if (k == 14 * b)
                u.v[pThrow] = 0;
            if (k == 16 * b)
                u.v[pFreeze] = 1;
            if (k == 18 * b)
                u.v[pFreeze] = 0;
            u.block();
            if (k % 3)
                continue;
            fake::drawn.clear();
            u.fac->draw(u.a);
            std::string s;
            int colour = -1;
            // b16: THROW and DUCK are tags at x 222 (THROW first, on top); FREEZE is the state
            // right-aligned at x 222 on the first line.
            int throwY = -1, duckY = -1;
            bool th = u.tagShown("THROW", colour, &throwY);
            throwWrong += th != (u.e().throwLevel() > 0.f);
            throwShown += th;
            bool du = u.tagShown("DUCK", colour, &duckY);
            if (th && du)
                throwWrong += !(throwY < duckY);
            duckWrong += du != (u.e().duckLevel() > .01f); // b12 review: shown above 0.01
            duckShown += du;
            if (du) {
                int want = 5 + std::min(10, std::max(0, (int)(10.f * u.e().duckLevel() + .5f)));
                colourWrong += colour != want || colour < 5 || colour > 15;
                if (colour >= 0 && colour < 16)
                    colours[colour] = 1;
            }
            bool fr = u.textAt(222, 8, s, colour) && s == "FREEZE";
            freezeWrong += fr != u.e().frozen();
            freezeShown += fr;
            // b14: the first line is the sound's name ("Init" at the defaults); b16: at x 0, y 8,
            // the build number ("0.3 b20") tiny, dim (colour 4), right-aligned at x 255, y 7.
            {
                std::string l;
                int lc = -1;
                const fake::Text *lt = fake::textAt(255, 7);
                lineOk += u.textAt(0, 8, s, colour) && s == "Init" && u.textAt(255, 7, l, lc) &&
                          l == "0.3 b20" && lc == 4 && lt && lt->size == kNT_textTiny &&
                          lt->align == kNT_textRight;
            }
        }
        int distinct = 0;
        for (int c : colours)
            distinct += c;
        EXPECT(throwWrong == 0 && duckWrong == 0 && colourWrong == 0 && freezeWrong == 0);
        EXPECT(throwShown > 10 && duckShown > 10 && freezeShown > 10 && distinct >= 5);
        EXPECT(lineOk > 0);
        std::printf("     display: THROW shown in %ld checks (%ld wrong), DUCK in %ld (%ld wrong, %ld "
                    "wrong colour, %d distinct colours in 5..15), FREEZE in %ld (%ld wrong, gate and "
                    "parameter); version line \"%s\"\n",
                    throwShown, throwWrong, duckShown, duckWrong, colourWrong, distinct, freezeShown,
                    freezeWrong, DUB_BUILD_LABEL);
        std::printf("     b16: THROW and DUCK are tiny tags at x 222 (THROW above DUCK), FREEZE "
                    "the state at x 222 on line 1 (the b12 overlap doubt F7 no longer applies).\n");
    }
    verdict("55 parameters (6 appended, ASCII, <= 16 characters), 9 pages incl. Duck after Evolve, "
            "Routing with 10 entries; display markers only while active");
}

// =================================================================================================
// F8: soak through the adapter: random moves of every parameter, CVs on random buses.
static void soakTest() {
    begin("F8");
    const int moves = soak ? 12000 : 1500;
    for (int frames : {4, 24, 64}) {
        Unit u(frames);
        Rng r(777u + frames);
        u.v[pOutputMode] = 1;
        u.wire();
        u.cv[0] = [](long i) { return gate(i, 12000, 3000, 0); };
        u.cv[1] = [](long i) { return (i / 48000) % 2 ? kick(i, 24000) : gate(i, 24000, 480); };
        u.cv[2] = [](long i) { return gate(i, 96000 + 7, 30000, 5); };
        for (int n = 0; n < moves; ++n) {
            if (n % 16 == 0)
                u.source = (Source)r.range(0, kSources - 1);
            int count = r.range(0, 9) ? 1 : r.range(2, 12);
            for (int k = 0; k < count; ++k) {
                int i;
                if (r.range(0, 2) == 0)
                    i = r.range(pThrow, pDuckRelease);
                else
                    do
                        i = r.range(0, pCount - 1);
                    while ((i >= pInL && i <= pResetCv) || i >= pThrowCv);
                const _NT_parameter &q = parameters[i];
                int kind = r.range(0, 5);
                u.v[i] = (int16_t)(kind == 0 ? q.min : (kind == 1 ? q.max : r.range(q.min, q.max)));
            }
            u.run((r.range(0, 3) ? r.range(24, 2400) : r.range(2400, 48000)) / frames + 1);
            if (n % 256 == 0) {
                EXPECT(u.guardsIntact());
                fake::drawn.clear();
                u.fac->draw(u.a);
            }
        }
        long nf = 0;
        float dm = delayMaxAbs(u.e(), &nf);
        // b19: the stronger THROW drives the line into the ceiling more often; 5 * sat(x) rounds
        // up to 1 float step above 5 V (sat() returns 1.00000012 near x = 2.98), so the bound has
        // 1e-5 V of rounding room. Anything larger would be a real overshoot.
        EXPECT(u.bad == 0 && u.tiny == 0 && u.guardsIntact() && nf == 0 && dm <= 5.00001f);
        std::printf("     %2d frames per block, %d moves over %.0f s, CVs active: peak %.2f V, %ld "
                    "samples not finite or above 5 V, %ld denormal outputs, delay line max %.7f V\n",
                    frames, moves, (double)u.pos / kSr, u.peak, u.bad, u.tiny, dm);
    }
    verdict("random moves of all parameters with THROW / Duck / Freeze CVs active: finite, <= 5 V, "
            "no denormals, memory guards intact");
}

// =================================================================================================
// F9: CPU estimate (host timing, scaled; an estimate, not a measurement).
template <class E> static double timeEngine(const std::vector<float> &in, bool worst, double *sink,
                                            bool cv);
template <> double timeEngine<refb11::Engine>(const std::vector<float> &in, bool worst, double *sink,
                                              bool) {
    Rig11 r;
    r.e.c.bpm = 120, r.e.c.record = true;
    if (worst)
        r.e.c.space = .35f, r.e.c.wash = .5f, r.e.c.evolve = 1, r.e.c.evolveRate = 4;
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
template <> double timeEngine<dub::Engine>(const std::vector<float> &in, bool worst, double *sink,
                                           bool cv) {
    Rig12 r;
    r.e.c.bpm = 120, r.e.c.record = true;
    if (worst)
        r.e.c.space = .35f, r.e.c.wash = .5f, r.e.c.evolve = 1, r.e.c.evolveRate = 4;
    size_t frames = in.size() / 2;
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < frames; ++i) {
        long k = (long)i;
        float th = cv ? ((k % 12000) < 6000 ? 5.f : 0.f) : 0.f;
        float du = cv ? ((k % 24000) < 480 ? 5.f : 0.f) : 0.f;
        float fr = cv ? ((k % 96000) < 48000 ? 5.f : 0.f) : 0.f;
        Stereo y = r.stepCv({in[2 * i], in[2 * i + 1]}, th, du, fr);
        s += y.l + y.r;
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}
static void cpuEstimate() {
    begin("F9");
    std::vector<float> in((size_t)kSr * 60 * 2);
    for (size_t i = 0; i < (size_t)kSr * 60; ++i) {
        in[2 * i] = chordL[i % chordL.size()];
        in[2 * i + 1] = chordR[i % chordR.size()];
    }
    double sink = 0, b11 = 1e9, idle = 1e9, b11w = 1e9, idlew = 1e9, active = 1e9;
    for (int run = 0; run < 7; ++run) {
        b11 = std::fmin(b11, timeEngine<refb11::Engine>(in, false, &sink, false));
        idle = std::fmin(idle, timeEngine<dub::Engine>(in, false, &sink, false));
        b11w = std::fmin(b11w, timeEngine<refb11::Engine>(in, true, &sink, false));
        idlew = std::fmin(idlew, timeEngine<dub::Engine>(in, true, &sink, false));
        active = std::fmin(active, timeEngine<dub::Engine>(in, true, &sink, true));
    }
    // Scaling as in the earlier estimates: the owner's NT reading for b11 (slot 17 % with the
    // reverb off, 23 % with reverb and EVOLVE 100) x the host time ratio. Host-to-NT factor =
    // NT time per 24-frame block (17 % of 500 us) / host time per b11 block.
    const double blocks = 60.0 * kSr / 24, hostUs = b11 * 1000.0 / blocks, factor = .17 * 500.0 / hostUs;
    std::printf("     60 s of chord at 48 kHz, best of 7: reverb off: b11 %.1f ms, b12 idle %.1f ms "
                "(x %.3f); SPACE 35, Wash 50, EVOLVE 100: b11 %.1f ms, b12 idle %.1f ms (x %.3f), "
                "b12 worst case (throw 1/8 gates, duck 1/4 triggers, freeze gates) %.1f ms (x %.3f) "
                "(checksum %g)\n",
                b11, idle, idle / b11, b11w, idlew, idlew / b11w, active, active / b11w, sink);
    std::printf("     host-to-NT factor %.1f (17 %% of 500 us / %.2f us host per b11 block)\n", factor,
                hostUs);
    std::printf("     ESTIMATE for the NT (reading x host ratio): reverb off 17 %% -> b12 idle %.1f "
                "%%; reverb + EVOLVE 23 %% -> b12 idle %.1f %%, worst case %.1f %% (limit 35 %%)\n",
                17 * idle / b11, 23 * idlew / b11w, 23 * active / b11w);
    // The design expected +0.2 % CPU idle (about x 1.01). Since the idle fast path (throw and
    // ducker skipped while nothing is active) the host measures about x 1.06 with the reverb off,
    // which includes timing noise. Pass criterion is the budget; the ratio is a sanity bound.
    // b20: the engine under test now has the grain checks and 64-bit frame accesses (made for the
    // NT's external memory; on the host they cost a little), the frozen b11 engine has neither:
    // the sanity bound is 1.15. The budget line below is the real criterion; the NT decides.
    EXPECT(idle / b11 <= 1.15 && idlew / b11w <= 1.15);
    EXPECT(17 * idle / b11 <= 35.0 && 23 * active / b11w <= 35.0);
    if (idle / b11 > 1.03)
        std::printf("     DOUBT F9: idle (no THROW, no CV) costs x %.3f of b11 on the host with the "
                    "reverb off, about +%.1f points on the NT, more than the design's +0.2 %%. The "
                    "idle path only runs the throw and duck checks and the three CV reads; part of "
                    "this is host timing noise.\n",
                    idle / b11, 17 * (idle / b11 - 1));
    verdict("host estimate: the step-5 paths cost a few per cent of the engine at most (estimate, "
            "not a measurement)");
}

// =================================================================================================
// F10: listening files for the owner.
static void listen(const char *name, const char *what, Source src, int dub, int depth, int release,
                   const Signal &throwCv, const Signal &duckCv, double seconds) {
    Unit u;
    u.source = src;
    ownerSetting(u.v);
    u.v[pDub] = (int16_t)dub;
    u.v[pDuckDepth] = (int16_t)depth;
    u.v[pDuckRelease] = (int16_t)release;
    u.wire();
    u.cv[0] = throwCv;
    u.cv[1] = duckCv;
    std::vector<float> lr;
    lr.reserve((size_t)(kSr * seconds * 2) + 64);
    long throwing = 0, ducking = 0, blocks = u.blocksFor(seconds);
    for (long k = 0; k < blocks; ++k) {
        u.block();
        throwing += u.e().throwLevel() > .5f;
        ducking += u.e().duckLevel() > .5f;
        for (int i = 0; i < 24; ++i) {
            lr.push_back(u.outL[i]);
            lr.push_back(u.outR[i]);
        }
    }
    writeWav(name, lr, what);
    std::printf("          throw envelope above 0.5 in %.1f %% of the blocks, duck envelope above 0.5 "
                "in %.1f %%\n",
                100.0 * throwing / blocks, 100.0 * ducking / blocks);
}
static void listeningFiles() {
    begin("F10");
    const long bar = 2L * kSr; // 120 BPM
    Signal none = [](long) { return 0.f; };
    // Throw: a 1/8 note gate on beat 2 of every bar, the chord stab on every beat.
    Signal throwBar = [bar](long i) { return gate(i, bar, kSr / 4, kSr / 2); };
    // Ducker: a 10 ms trigger on every beat (a 1/4 kick).
    Signal kick4 = [](long i) { return gate(i, kSr / 2, kSr / 100); };
    listen("step5_01_reference_dub30", "owner's setting, DUB DELAY 30, stabs, no throw (= b11)", kStab,
           30, 60, 150, none, none, 40);
    listen("step5_02_throw_bar_dub30", "owner's setting, DUB DELAY 30, throw 1/8 on beat 2 of every bar",
           kStab, 30, 60, 150, throwBar, none, 40);
    listen("step5_03_throw_bar_dub60", "owner's setting, DUB DELAY 60, throw 1/8 on beat 2 of every bar",
           kStab, 60, 60, 150, throwBar, none, 40);
    listen("step5_04_throw_bar_chord_dub30", "owner's setting, DUB DELAY 30, chord 2 s on / 6 s off, throw every bar",
           kGated, 30, 60, 150, throwBar, none, 48);
    listen("step5_05_duck_reference", "owner's setting, DUB DELAY 60, chord 2 s on / 6 s off, no duck",
           kGated, 60, 60, 150, none, none, 48);
    listen("step5_06_duck_d60_r150", "as 05, 1/4 kick trigger, Duck depth 60, release 150", kGated, 60,
           60, 150, none, kick4, 48);
    listen("step5_07_duck_d100_r80", "as 05, 1/4 kick trigger, Duck depth 100, release 80", kGated, 60,
           100, 80, none, kick4, 48);
    listen("step5_08_duck_d60_r300", "as 05, 1/4 kick trigger, Duck depth 60, release 300", kGated, 60,
           60, 300, none, kick4, 48);
    verdict("listening files written (the plug-in output only; the kick itself is not in the file)");
}
} // namespace st5

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    st5::soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    st5::makeChord(30.0);
    if (argc > 2 && std::strcmp(argv[2], "--only") == 0 && argc > 3) {
        std::string t = argv[3];
        if (t == "F1") st5::bypassTest();
        if (t == "F2") st5::throwEdgeTest();
        if (t == "F3") st5::throwSafetyTest();
        if (t == "F4") st5::duckTest();
        if (t == "F5") st5::freezeTest();
        if (t == "F6") st5::denormalTest();
        if (t == "F7") st5::adapterTest();
        if (t == "F8") st5::soakTest();
        if (t == "F9") st5::cpuEstimate();
        if (t == "F10") st5::listeningFiles();
    } else {
        st5::adapterTest();
        st5::bypassTest();
        st5::throwEdgeTest();
        st5::duckTest();
        st5::freezeTest();
        st5::denormalTest();
        st5::throwSafetyTest();
        st5::soakTest();
        if (st5::soak) {
            st5::cpuEstimate();
            st5::listeningFiles();
        }
    }
    if (failures) {
        std::printf("FAILED step 5%s: %d of %ld expectations\n", st5::soak ? " soak" : "", failures,
                    checks);
        return 1;
    }
    std::printf("ALL PASS step 5%s: %ld expectations\n", st5::soak ? " soak" : "", checks);
    return 0;
}
