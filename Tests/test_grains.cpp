// Host tests for builds b17 / b18 (Beta 0.3, grains): Source/GrainCloud.*, DubDelay::readBack, the
// grain path in Engine and the nine parameters 55..63 of the adapter (docs/design/step9-grains.md
// and the Verification list G1..G12 of the Beta 0.3 plan). b18: G13 the grain sounds Cloud,
// Shimmer, Stutter recalled through SOUND (Tests/out/sound_*_b19.wav since b19), G14 the grain
// display. b19: grains at half rate, THROW tuning (frozen comparisons use b18Throw), Stutter
// GRAIN 85 / density 90.
//
// Through the real adapter (Source/main.cpp, firmware faked by Tests/nt_fake.h) and at the
// engine / module level, against the frozen b16 engine, delay AND adapter (Tests/refb16). Build
// with -ffp-contract=off: G1 and G10 compare with b16 bit by bit.
//
// White box: `class` and `private` are redefined while the sources are included (as in
// test_step6.cpp / test_step7.cpp), so the grain voices and the delay line can be read.
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2 (longer
// random storms, minutes of runaway, the CPU estimate) and writes Tests/out/grain_*.wav.
// Single tests: test_grains G4 G5 ...
//
// A failed expectation is printed and counted and the run continues; the exit status is 1 if
// anything failed. "REPORT" lines are measurements without a pass criterion, "DOUBT" lines are
// observations for the reviewer. Levels in volts, 0 dBFS = 5.18 V as in the other suites.
#include <algorithm>
#include <cfloat>
#include <chrono>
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
#include "refb16/DubDelay.cpp"
#include "refb16/Engine.cpp"
#include "refb16/main.cpp"
#undef private
#undef class

static long checks = 0;
static int failures = 0, failedHere = 0;
static const char *testName = "";
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "FAIL (fatal) %s line %d: %s\n", testName, __LINE__, #x);         \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)
#define EXPECT(x)                                                                                  \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            ++failures;                                                                            \
            ++failedHere;                                                                          \
            std::printf("     FAIL %s line %d: %s\n", testName, __LINE__, #x);                     \
        }                                                                                          \
    } while (0)

namespace tg {
using dub::Stereo;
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
enum { kSr = 48000, kB16Params = 55 };
static const double kPi = 3.14159265358979323846, kFs = 5.18;
static bool subnormal(float v) {
    return v != 0.f && std::fabs(v) < FLT_MIN;
}
static double dB(double x) {
    return 20 * std::log10(std::fmax(x, 1e-12));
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
    float unit() {
        return (next() & 0xffffff) / 16777216.f;
    }
    float bipolar() {
        s = s * 1664525u + 1013904223u;
        return (int32_t)s * (1.f / 2147483648.f);
    }
};

// ---- test signals: A2 C3 E3 G3 (sine plus a band-limited saw), as in the other suites --------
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
// kGated: the chord 2 s on, 6 s off (20 ms fades). kStab: a short stab on every beat at 120 BPM.
// kDub: a dub chord stab on the off-beat every 2 beats for 16 s, then silence (listening files).
enum Source { kSilence, kChord, kGated, kStab, kNoise, kDc, kClicks, kSources, kDub };
static Stereo signal(Source s, long i, Rng &noise) {
    switch (s) {
    case kChord:
        return {chordL[(size_t)i % chordL.size()], chordR[(size_t)i % chordR.size()]};
    case kGated: {
        long k = i % (8L * kSr);
        float g = 0;
        if (k < 2L * kSr)
            g = fminf(1.f, fminf(k / (.02f * kSr), (2L * kSr - k) / (.02f * kSr)));
        size_t j = (size_t)i % chordL.size();
        return {g * chordL[j], g * chordR[j]};
    }
    case kStab: {
        long k = i % (kSr / 2);
        float env = k < 48 ? k / 48.f : expf(-(k - 48) / (kSr * .06f));
        return {2.5f * env * chordL[(size_t)(kSr + k) % chordL.size()],
                2.5f * env * chordR[(size_t)(kSr + k) % chordR.size()]};
    }
    case kDub: {
        if (i >= 16L * kSr)
            return {0.f, 0.f};
        long k = (i + kSr / 4) % kSr - kSr / 2; // off-beat of every second beat
        if (k < 0 || k > kSr / 4)
            return {0.f, 0.f};
        float env = k < 96 ? k / 96.f : expf(-(k - 96) / (kSr * .09f));
        return {2.f * env * chordL[(size_t)(kSr + k) % chordL.size()],
                2.f * env * chordR[(size_t)(kSr + k) % chordR.size()]};
    }
    case kNoise:
        return {10.f * noise.bipolar(), 10.f * noise.bipolar()};
    case kDc:
        return {3.f, -2.f};
    case kClicks:
        return {(i % 4801) == 0 ? 10.f : 0.f, (i % 7001) == 0 ? -10.f : 0.f};
    default:
        return {0.f, 0.f};
    }
}

// ---- one plug-in instance with its host: the current adapter (b17) or the frozen b16 one -------
struct Unit {
    enum { kGuard = 8 };
    bool ref;
    const _NT_factory *fac;
    _NT_algorithmRequirements req;
    std::vector<uint64_t> sram;
    std::vector<float> dram;
    std::vector<int16_t> vmem;
    int16_t *v;
    _NT_algorithm *a;
    int count;
    std::vector<float> buses;
    int frames;
    long pos = 0;
    float outL[64], outR[64];
    float peak = 0;
    long bad = 0, tiny = 0;
    Source source = kSilence;
    Rng noise{4711};
    fake::Instance host;
    bool attached = false;
    std::function<Stereo(long)> input;  // overrides source when set
    std::function<float(long)> clockCv; // bus 3 (route pClock = 3 to use it)
    std::function<float(long)> duckCv;  // bus 6 (route pDuckCv = 6 to use it)
    Unit(const Unit &) = delete;
    explicit Unit(bool reference = false, int blockFrames = 24, int32_t loopSeconds = 8)
        : ref(reference), frames(blockFrames) {
        fac = (const _NT_factory *)(reference ? refb16::refPluginEntry(kNT_selector_factoryInfo, 0)
                                              : pluginEntry(kNT_selector_factoryInfo, 0));
        CHECK(fac && frames % 4 == 0 && frames <= 64);
        req = _NT_algorithmRequirements();
        fac->calculateRequirements(req, &loopSeconds);
        count = req.numParameters;
        CHECK(count == (reference ? (int)refb16::pCount : (int)pCount));
        sram.assign((req.sram + 7) / 8 + 2, 0xa5a5a5a5a5a5a5a5ull);
        dram.assign(req.dram / 4 + 64, 12345.f);
        _NT_algorithmMemoryPtrs ptrs{(uint8_t *)sram.data(), (uint8_t *)dram.data(), nullptr,
                                     nullptr};
        a = fac->construct(ptrs, req, &loopSeconds);
        vmem.assign(count + 2 * kGuard, 0x5a5a);
        v = vmem.data() + kGuard;
        for (int i = 0; i < count; ++i)
            v[i] = a->parameters[i].def;
        v[pClock] = 0;
        v[pOutputMode] = 1; // replace: the output buses carry only the plug-in
        a->v = v;
        buses.assign((size_t)kNT_lastBus * frames, 0.f);
    }
    ~Unit() {
        if (attached)
            fake::detach(&host);
    }
    void attach(int32_t index) {
        host.algorithm = a;
        host.v = v;
        host.table = ref ? refb16::parameters : parameters;
        host.numParameters = count;
        host.index = index;
        host.delay = 0;
        fake::attach(&host);
        attached = true;
    }
    dub::Engine &e() {
        CHECK(!ref);
        return static_cast<Algorithm *>(a)->engine;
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
    void block() {
        if (attached)
            host.beginBlock();
        std::fill(buses.begin(), buses.end(), 0.f);
        for (int i = 0; i < frames; ++i) {
            Stereo s = input ? input(pos + i) : signal(source, pos + i, noise);
            buses[(size_t)i] = s.l, buses[(size_t)frames + i] = s.r;
            if (clockCv)
                buses[(size_t)2 * frames + i] = clockCv(pos + i);
            if (duckCv)
                buses[(size_t)5 * frames + i] = duckCv(pos + i);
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
    void run(long n) {
        for (long k = 0; k < n; ++k)
            block();
    }
    long blocksFor(double s) const {
        return (long)std::ceil(s * kSr / frames);
    }
    void runSeconds(double s, std::vector<float> *lr = nullptr) {
        const long n = blocksFor(s);
        for (long k = 0; k < n; ++k) {
            block();
            if (lr)
                for (int i = 0; i < frames; ++i)
                    lr->push_back(outL[i]), lr->push_back(outR[i]);
        }
    }
};

// ---- an engine with its own memory, prepare() every `frames` samples, any sample rate ---------
template <class E> struct Rig {
    std::vector<float> mem, rev;
    E e;
    long n = 0;
    int frames;
    float sr;
    Rig(const Rig &) = delete;
    explicit Rig(float rate = kSr, bool reverb = true, int frames_ = 24, int loopSeconds = 4)
        : mem((size_t)((loopSeconds + 6) * rate) * 2 + 32, 0.f),
          rev(reverb ? dub::PlateReverb::floatsNeeded(rate) + 32 : 0, 12345.f), frames(frames_),
          sr(rate) {
        e.init(mem.data() + 16, (uint32_t)(loopSeconds * rate), (uint32_t)(6 * rate), rate,
               reverb ? rev.data() + 16 : nullptr);
    }
    Stereo step(Stereo in, float clk = 0, float du = 0) {
        if (n % frames == 0)
            e.prepare();
        ++n;
        return e.process(in, clk, 0, 0, du, 0);
    }
};
typedef Rig<dub::Engine> Rig17;
typedef Rig<refb16::Engine> Rig16;

// ---- watcher of the grain voices: read bounds, distance drift, onsets ---------------------------
// Called after every Engine::process / GrainCloud::process: checks the distance each sounding
// voice will read at next (and the second tap of a fast grain) against the line.
struct VoiceWatch {
    bool on[dub::GrainCloud::kVoices] = {};
    float lastAge[dub::GrainCloud::kVoices] = {}, baseAge[dub::GrainCloud::kVoices] = {},
          step[dub::GrainCloud::kVoices] = {};
    double base[dub::GrainCloud::kVoices] = {};
    long samples = 0, voiceSamples = 0, starts = 0, pulseStarts = 0;
    long belowOne = 0, belowMin = 0, unwritten = 0, clamped = 0, stateBad = 0;
    double maxDrift = 0, maxDriftAt = 0, minMargin = 1e30, minDist = 1e30;
    int maxActive = 0;
    long bad() const {
        return belowOne + unwritten + clamped + stateBad;
    }
    int check(const dub::GrainCloud &g, const dub::DubDelay &d) {
        ++samples;
        int fresh = 0, act = 0;
        for (int i = 0; i < dub::GrainCloud::kVoices; ++i) {
            const auto &x = g.v[i];
            if (!x.on) {
                on[i] = false;
                continue;
            }
            ++act;
            ++voiceSamples;
            if (!on[i] || x.age < lastAge[i]) {
                base[i] = (x.dist0 + x.step * x.age);
                baseAge[i] = x.age;
                step[i] = x.step;
                ++starts;
                ++fresh;
                pulseStarts += x.pulse;
            }
            on[i] = true;
            lastAge[i] = x.age;
            if (!std::isfinite((x.dist0 + x.step * x.age)) || !std::isfinite(x.gain) || !std::isfinite(x.invLen) ||
                subnormal((x.dist0 + x.step * x.age)) || subnormal(x.gain) || x.age > x.len)
                ++stateBad;
            const double exact = base[i] + (double)step[i] * (x.age - baseAge[i]);
            const double drift = std::fabs((x.dist0 + x.step * x.age) - exact);
            if (drift > maxDrift)
                maxDrift = drift, maxDriftAt = exact;
            const float tap = (x.step < 0.f || x.step > 2.f) ? 1.f : 0.f;
            minDist = std::fmin(minDist, (x.dist0 + x.step * x.age));
            if ((x.dist0 + x.step * x.age) < 1.f)
                ++belowOne;
            if ((x.dist0 + x.step * x.age) < g.minDist - .5f)
                ++belowMin;
            const bool full = d.valid() >= d.size();
            if ((x.dist0 + x.step * x.age) + tap > d.size() - 2.f)
                ++clamped;
            if (!full && (x.dist0 + x.step * x.age) + tap > (float)d.valid())
                ++unwritten;
            const double room = (full ? d.size() - 2.0 : (double)d.valid()) - ((x.dist0 + x.step * x.age) + tap);
            minMargin = std::fmin(minMargin, room);
        }
        if (act != g.active)
            ++stateBad;
        maxActive = std::max(maxActive, act);
        return fresh;
    }
    void print(const char *what) const {
        std::printf("     %s: %ld grains, %ld voice-samples, max %d voices; below 1 sample %ld, below "
                    "minDist %ld (closest %.2f), unwritten %ld, past capacity %ld, bad state %ld; "
                    "least room %.1f samples; REPORT max distance drift %.3f samples (at distance "
                    "%.0f)\n",
                    what, starts, voiceSamples, maxActive, belowOne, belowMin,
                    minDist > 1e29 ? 0.0 : minDist, unwritten, clamped, stateBad,
                    minMargin > 1e29 ? 0.0 : minMargin, maxDrift, maxDriftAt);
    }
};

// ---- measurements ---------------------------------------------------------------------------
struct Stats {
    double peak = 0, sum = 0, mean = 0, ll = 0, rr = 0, cross = 0, jump = 0;
    long n = 0, badN = 0, tinyN = 0;
};
static Stats stats(const std::vector<float> &lr, size_t from = 0, size_t to = (size_t)-1) {
    Stats s;
    const size_t frames = lr.size() / 2;
    to = std::min(to, frames);
    for (size_t i = from; i < to; ++i) {
        float l = lr[2 * i], r = lr[2 * i + 1];
        if (!std::isfinite(l) || !std::isfinite(r)) {
            ++s.badN;
            continue;
        }
        ++s.n;
        s.tinyN += subnormal(l) + subnormal(r);
        s.peak = std::fmax(s.peak, std::fmax(std::fabs(l), std::fabs(r)));
        s.sum += (double)l * l + (double)r * r;
        s.mean += l + r;
        s.ll += (double)l * l, s.rr += (double)r * r, s.cross += (double)l * r;
        if (i > from)
            s.jump = std::fmax(s.jump, std::fmax(std::fabs(l - lr[2 * i - 2]),
                                                 std::fabs(r - lr[2 * i - 1])));
    }
    return s;
}
static double rmsOf(const std::vector<float> &lr, size_t from, size_t to) {
    Stats s = stats(lr, from, to);
    return s.n ? std::sqrt(s.sum / (2.0 * s.n)) : 0;
}
// Largest mean-square second difference over 2.5 ms windows (hop 0.5 ms): the click detector.
static double hfMax(const std::vector<float> &lr, size_t from, size_t to) {
    const size_t frames = lr.size() / 2, win = 120, hop = 24;
    to = std::min(to, frames);
    double best = 0;
    for (size_t s0 = std::max<size_t>(from, 2); s0 + win <= to; s0 += hop) {
        double e = 0;
        for (size_t i = s0; i < s0 + win; ++i)
            for (int c = 0; c < 2; ++c) {
                double d = lr[2 * i + c] - 2.0 * lr[2 * (i - 1) + c] + lr[2 * (i - 2) + c];
                e += d * d;
            }
        best = std::fmax(best, e / (2.0 * win));
    }
    return best;
}

// 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V, with the usual measurements and the tail time
// (from tailFrom to the first 50 ms window 60 dB below the loudest 50 ms window before it).
static void writeWav(const char *name, const std::vector<float> &lr, const char *what,
                     double tailFrom = -1) {
    std::string path = std::string("out/") + name + ".wav";
    const size_t n = lr.size() / 2;
    Stats s = stats(lr);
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
            double v = std::isfinite(x) ? x / kFs : 0.0;
            int16_t q = (int16_t)std::lrint(std::fmax(-1.0, std::fmin(1.0, v)) * 32767.0);
            std::fwrite(&q, 2, 1, f);
        }
        std::fclose(f);
    }
    char tail[64] = "";
    if (tailFrom >= 0) {
        const size_t w = kSr / 20, t0 = (size_t)(tailFrom * kSr);
        double loud = 0;
        for (size_t k = 0; k + w <= t0; k += w)
            loud = std::fmax(loud, rmsOf(lr, k, k + w));
        double t60 = -1;
        for (size_t k = t0; k + w <= n; k += w)
            if (rmsOf(lr, k, k + w) < loud * 1e-3) {
                t60 = (double)(k - t0) / kSr;
                break;
            }
        if (t60 >= 0)
            std::snprintf(tail, sizeof tail, " | tail -60 dB %.1f s", t60);
        else
            std::snprintf(tail, sizeof tail, " | tail -60 dB > %.1f s", (double)(n - t0) / kSr);
    }
    double corr = s.ll > 0 && s.rr > 0 ? s.cross / std::sqrt(s.ll * s.rr) : 0;
    std::printf("     WAV Tests/%s | %.1f s | peak %.2f dBFS | RMS %.1f dBFS | DC %.4f V | largest "
                "jump %.3f V | corr %.2f | NaN/Inf %ld | denormals %ld%s\n",
                path.c_str(), (double)n / kSr, dB(s.peak / kFs),
                10 * std::log10(std::fmax(s.sum / (2.0 * std::max<long>(s.n, 1)), 1e-18) / (kFs * kFs)),
                s.mean / (2.0 * std::max<long>(s.n, 1)), s.jump, corr, s.badN, s.tinyN, tail);
    std::printf("         %s%s", what, tailFrom >= 0 ? "" : "\n");
    if (tailFrom >= 0)
        std::printf(" | RMS from %.2f s: %.1f dBFS\n", tailFrom,
                    dB(rmsOf(lr, (size_t)(tailFrom * kSr), n) / kFs));
}

static bool isRouting(int p) {
    return (p >= pInL && p <= pResetCv) || p == pThrowCv || p == pDuckCv || p == pFreezeCv;
}

// =================================================================================================
// G1: GRAIN at its default (all grain parameters at their defaults): b17 is bit-identical to b16,
// at the engine (random controls) and through the whole adapter (b16 scenarios).
static void randomControls(dub::Controls &c, Rng &r) {
    switch (r.range(0, 17)) {
    case 0: c.dub = r.unit(); break;
    case 1: c.feedback = r.range(0, 110) * .01f; break;
    case 2: c.space = r.range(0, 2) ? 0.f : r.unit(); break;
    case 3: c.wash = r.range(0, 2) ? 0.f : r.unit(); break;
    case 4: c.filterType = r.range(0, 3); break;
    case 5: c.division = r.range(0, 9); break;
    case 6: c.throwOn = r.range(0, 4) == 0; break;
    case 7: c.evolve = r.range(0, 1) ? 0.f : r.unit(); break;
    case 8: c.tone = 2 * r.unit() - 1; break;
    case 9: c.resonance = r.unit(); break;
    case 10: c.freeze = r.range(0, 5) == 0; break;
    case 11: c.record = r.range(0, 3) == 0; break;
    case 12: c.mix = r.unit(); break;
    case 13: c.bpm = (float)r.range(40, 240); break;
    case 14: c.divisionJump = r.range(0, 1); break;
    case 15: c.clear = r.range(0, 3) == 0; break;
    case 16: c.seed = r.range(1, 32767); break;
    default: c.saturation = r.unit(), c.drift = r.unit() * .5f; break;
    }
}
template <class A, class B> static void copyShared(A &a, const B &b) {
    a.loop = b.loop, a.division = b.division, a.density = b.density, a.complexity = b.complexity;
    a.seed = b.seed, a.ppqn = b.ppqn, a.repeat = b.repeat, a.drift = b.drift, a.dub = b.dub;
    a.chaos = b.chaos, a.mix = b.mix, a.bpm = b.bpm, a.feedback = b.feedback;
    a.lowpass = b.lowpass, a.highpass = b.highpass, a.speed = b.speed, a.width = b.width;
    a.filterType = b.filterType, a.tone = b.tone, a.resonance = b.resonance;
    a.saturation = b.saturation, a.space = b.space, a.reverbDecay = b.reverbDecay;
    a.damping = b.damping, a.wash = b.wash, a.freeze = b.freeze, a.reverse = b.reverse;
    a.overdub = b.overdub, a.record = b.record, a.clear = b.clear, a.external = b.external;
    a.run = b.run, a.reset = b.reset, a.evolve = b.evolve, a.evolveRate = b.evolveRate;
    a.evolveTone = b.evolveTone, a.evolveFeedback = b.evolveFeedback;
    a.evolveSpace = b.evolveSpace, a.evolveDrift = b.evolveDrift, a.evolveWidth = b.evolveWidth;
    a.throwOn = b.throwOn, a.divisionJump = b.divisionJump, a.duckDepth = b.duckDepth;
    a.duckRelease = b.duckRelease;
}
// otherGrain: GRAIN stays 0 but the other eight grain controls are set to non-defaults.
static long compareEngine(double seconds, uint32_t seed, bool otherGrain, long *clears) {
    Rig17 a;
    Rig16 b;
    b18Throw(a.e); // THROW is among the random controls; b16 has the b12..b18 tuning
    if (otherGrain) {
        a.e.c.grainMode = 1, a.e.c.grainPitch = 6, a.e.c.grainSize = 1, a.e.c.grainSpray = 1;
        a.e.c.grainDensity = 1, a.e.c.grainReverse = 1, a.e.c.grainFeed = 1;
        a.e.c.evolveGrains = false;
    }
    Rng r(seed), na(1);
    long differ = 0;
    bool lastClear = false;
    const long n = (long)(seconds * kSr);
    for (long i = 0; i < n; ++i) {
        if (i % 24 == 0) {
            if (r.range(0, 30) == 0) {
                randomControls(a.e.c, r);
                copyShared(b.e.c, a.e.c);
            }
            if (a.e.c.clear && !lastClear)
                ++*clears;
            lastClear = a.e.c.clear;
        }
        Stereo in = signal((Source)((i / (3 * kSr)) % kSources), i, na);
        const float du = (i / 30000) % 3 == 0 ? 5.f : 0.f;
        Stereo ya = a.step(in, 0, du), yb = b.step(in, 0, du);
        differ += std::memcmp(&ya, &yb, sizeof ya) != 0;
        if (a.e.grainWork)
            ++differ; // the grain path must never run at GRAIN 0
    }
    return differ;
}
// A pair of adapters, b17 and b16, fed and set identically. Returns differing output samples.
struct Pair {
    Unit cur, ref;
    long differ = 0, vDiffer = 0, grainRan = 0;
    explicit Pair(int frames = 24) : cur(false, frames), ref(true, frames) {
        cur.attach(5);
        ref.attach(6);
        b18Throw(cur.e()); // scenarios with THROW (G1, G10): b16 has the b12..b18 tuning
    }
    void set(int p, int value) {
        cur.v[p] = (int16_t)value;
        ref.v[p] = (int16_t)value;
    }
    void source(Source s) {
        cur.source = ref.source = s;
    }
    void block() {
        cur.block();
        ref.block();
        differ += std::memcmp(cur.outL, ref.outL, sizeof(float) * cur.frames) != 0 ||
                  std::memcmp(cur.outR, ref.outR, sizeof(float) * cur.frames) != 0;
        vDiffer += std::memcmp(cur.v, ref.v, sizeof(int16_t) * kB16Params) != 0;
        grainRan += cur.e().grainWork;
    }
    void run(double seconds) {
        const long n = cur.blocksFor(seconds);
        for (long k = 0; k < n; ++k)
            block();
    }
};
static void exactTest() {
    begin("G1");
    const double s = soak ? 3 : 1; // scale of every scenario
    long clears0 = 0, clears1 = 0;
    long e0 = compareEngine(soak ? 120 : 20, 21, false, &clears0);
    long e1 = compareEngine(soak ? 120 : 20, 22, true, &clears1);
    EXPECT(e0 == 0 && e1 == 0 && clears0 > 3 && clears1 > 3);
    std::printf("     engine, %.0f s random controls, six signals, ducker on/off: differing samples "
                "b17 vs b16 = %ld (%ld Clears); with GRAIN 0 but the other grain controls at "
                "extremes %ld (%ld Clears)\n",
                soak ? 120.0 : 20.0, e0, clears0, e1, clears1);
    struct Result {
        const char *name;
        long differ, vDiffer, blocks, ran;
    };
    std::vector<Result> res;
    auto finish = [&](const char *name, Pair &p) {
        res.push_back({name, p.differ, p.vDiffer, p.cur.pos / p.cur.frames, p.grainRan});
        EXPECT(p.differ == 0 && p.vDiffer == 0 && p.grainRan == 0);
        EXPECT(p.cur.bad == 0 && p.ref.bad == 0 && p.cur.host.faults == 0 && p.cur.guardsIntact());
    };
    {
        Pair p;
        p.source(kGated);
        p.run(10 * s);
        finish("Init, gated chord", p);
    }
    {
        Pair p(64);
        p.source(kStab);
        p.set(pFeedback, 80);
        p.run(6 * s);
        finish("Init, stabs, 64-frame blocks", p);
    }
    {
        Pair p(4);
        p.source(kGated);
        p.set(pSpace, 35);
        p.run(4 * s);
        finish("SPACE 35, 4-frame blocks", p);
    }
    {
        // Every built-in sound without grains recalled through SOUND (NT_setParameterFromAudio),
        // 3 s each. b18: Cloud, Shimmer and Stutter (3, 4, 5) set GRAIN and a lower Feedback for
        // Cloud / Shimmer, so they legitimately differ from b16 (checked below); Fog, Deep Water,
        // Tape Echo, Clean and Init write only the grain defaults and must stay b16 bit for bit.
        Pair p;
        p.source(kStab);
        p.run(1.0);
        for (int k : {0, 1, 2, 6, 7, 2, 0, 6}) {
            p.set(pSound, k);
            p.run(3 * s);
        }
        finish("SOUND Fog/DeepW/Tape/Clean/Init in turn", p);
    }
    {
        // The three grain sounds (b18) against b16: the old 55 values differ only in Feedback
        // (Cloud 85 -> 80, Shimmer 70 -> 65; Stutter not at all), the grain path runs, the audio
        // differs; nothing goes out of bounds.
        static const int kGrainSounds[3] = {3, 4, 5};
        static const int kFbB16[3] = {85, 70, 40}, kFbB18[3] = {80, 65, 40};
        for (int g = 0; g < 3; ++g) {
            Pair p;
            p.source(kStab);
            p.run(1.0);
            p.set(pSound, kGrainSounds[g]);
            p.run(3 * s);
            int otherDiffer = 0;
            for (int q = 0; q < kB16Params; ++q)
                otherDiffer += q != pFeedback && p.cur.v[q] != p.ref.v[q];
            EXPECT(otherDiffer == 0 && p.cur.v[pFeedback] == kFbB18[g] &&
                   p.ref.v[pFeedback] == kFbB16[g]);
            EXPECT(p.cur.v[pGrain] > 0 && p.grainRan > 0 && p.differ > 0);
            EXPECT(p.cur.bad == 0 && p.ref.bad == 0 && p.cur.host.faults == 0 &&
                   p.cur.guardsIntact());
            std::printf("     adapter SOUND %-10s (b18 grains, may differ): %ld differing blocks, "
                        "grain path ran %ld, old values off b16 besides Feedback %d, Feedback "
                        "b18 %d / b16 %d\n",
                        soundNames[kGrainSounds[g]], p.differ, p.grainRan, otherDiffer,
                        p.cur.v[pFeedback], p.ref.v[pFeedback]);
        }
    }
    {
        Pair p;
        p.source(kGated);
        p.set(pFeedback, 110);
        p.set(pFilterType, 2);
        p.set(pResonance, 40);
        p.run(10 * s);
        finish("Feedback 110 (hold), BP 40", p);
    }
    {
        Pair p;
        p.source(kGated);
        p.set(pSpace, 60), p.set(pWash, 50), p.set(pReverbDecay, 70), p.set(pEvolve, 100);
        p.set(pEvolveRate, 0);
        p.run(10 * s);
        finish("SPACE 60, Wash 50, decay 70, EVOLVE 100", p);
    }
    {
        Pair p;
        p.source(kStab);
        p.set(pDuckCv, 6), p.set(pSpace, 35), p.set(pThrow, 1);
        p.cur.duckCv = p.ref.duckCv = [](long i) { return (i % 24000) < 1200 ? 5.f : 0.f; };
        p.run(8 * s);
        finish("ducker on every beat, SPACE 35, THROW", p);
    }
    {
        Pair p;
        p.source(kChord);
        p.set(pRecord, 1);
        for (int k = 0; k < (int)(5 * s); ++k) {
            p.run(1.7);
            p.set(pClear, 1);
            p.run(.05);
            p.set(pClear, 0);
        }
        finish("Record arm + Clear every 1.75 s", p);
    }
    {
        // External clock, 4 PPQN at 100 BPM; it stops for 4 s (EXT LOST) and comes back.
        Pair p;
        p.source(kGated);
        p.set(pClockSource, 1), p.set(pClock, 3), p.set(pPpqn, 1);
        auto clk = [](long i) {
            if (i > 5L * kSr && i < 9L * kSr)
                return 0.f;
            return (i % 7200) < 48 ? 5.f : 0.f;
        };
        p.cur.clockCv = p.ref.clockCv = clk;
        p.run(12 * s);
        finish("external clock 4 PPQN, lost and back", p);
    }
    {
        // Random storm over the 55 b16 parameters (routing kept), including SOUND, Clear, Freeze.
        Pair p;
        Rng r(777);
        const long n = p.cur.blocksFor(20 * s);
        for (long k = 0; k < n; ++k) {
            if (k % 200 == 0)
                p.source((Source)r.range(0, kSources - 1));
            if (k % 37 == 0) {
                int q = r.range(0, kB16Params - 1);
                if (!isRouting(q)) {
                    const _NT_parameter &d = parameters[q];
                    int value = r.range(d.min, d.max);
                    // b18: the grain sounds (Cloud, Shimmer, Stutter) are not b16 any more.
                    if (q == pSound && value >= 3 && value <= 5)
                        value = value == 3 ? 0 : (value == 4 ? 6 : 7);
                    p.set(q, value);
                }
            }
            p.block();
        }
        finish("random storm, 55 b16 params (no grain SOUND)", p);
    }
    for (const Result &x : res)
        std::printf("     adapter %-40s: %6ld blocks, differing blocks %ld, v[] differ %ld, grain "
                    "path ran %ld\n",
                    x.name, x.blocks, x.differ, x.vDiffer, x.ran);
    verdict("GRAIN 0: b17 bit-identical to b16 (engine with random controls, adapter in ten "
            "scenarios incl. sounds, hold, reverb, ducker, Clear, external clock); the grain path "
            "never runs");
}

// =================================================================================================
// G2: GRAIN 100 in all 3 modes x 7 pitches x reverse 0/100 x feed 0/100, extreme size, spray and
// density: finite, the output within the limiter ceiling, the grain bus and the line bounded,
// read bounds held (VoiceWatch at the engine, per block through the adapter).
static void matrixTest() {
    begin("G2");
    const double seconds = soak ? 12 : 3;
    double worstOut = 0, worstTail = 0, worstLp = 0, worstLine = 0;
    long nonFinite = 0, over = 0, tiny = 0, boundsBad = 0, combos = 0, tailOver = 0;
    VoiceWatch all;
    for (int mode = 0; mode < 3; ++mode)
        for (int pitch = 0; pitch < 7; ++pitch)
            for (int rev = 0; rev < 2; ++rev)
                for (int feed = 0; feed < 2; ++feed) {
                    Rig17 u;
                    auto &c = u.e.c;
                    c.grain = 1, c.grainMode = mode, c.grainPitch = pitch;
                    c.grainReverse = (float)rev, c.grainFeed = (float)feed;
                    c.grainSize = (pitch & 1) ? 1.f : 0.f, c.grainSpray = 1, c.grainDensity = 1;
                    c.feedback = .85f, c.dub = 1, c.space = (pitch & 2) ? .5f : 0.f;
                    c.wash = (pitch & 2) ? .5f : 0.f, c.evolve = (mode == 1) ? 1.f : 0.f;
                    Rng noise(99 + combos);
                    const long n = (long)(seconds * kSr);
                    for (long i = 0; i < n; ++i) {
                        Stereo in = i < kSr / 2 ? signal(kNoise, i, noise)
                                                : signal(kGated, i, noise);
                        u.e.grainPeak = 0;
                        Stereo y = u.step(in);
                        if (!std::isfinite(y.l) || !std::isfinite(y.r))
                            ++nonFinite;
                        const float m = fmaxf(fabsf(y.l), fabsf(y.r));
                        if (!(m <= dub::Limiter::ceiling))
                            ++over;
                        tiny += subnormal(y.l) + subnormal(y.r) + subnormal(u.e.grainLp.l) +
                                subnormal(u.e.grainLp.r);
                        worstOut = std::fmax(worstOut, m);
                        worstTail = std::fmax(worstTail, u.e.grainPeak);
                        if (!(u.e.grainPeak <= 1.3f * 5.f * 1.5f))
                            ++tailOver;
                        worstLp = std::fmax(worstLp, std::fmax(std::fabs(u.e.grainLp.l),
                                                               std::fabs(u.e.grainLp.r)));
                        if (!std::isfinite(u.e.grainLp.l) || !std::isfinite(u.e.grainLp.r))
                            ++nonFinite;
                        all.check(u.e.grains, u.e.delay);
                        if (i % 4800 == 0) {
                            const auto &d = u.e.delay;
                            const uint32_t k = d.valid() ? (d.write + d.capacity - 1) % d.capacity : 0;
                            worstLine = std::fmax(worstLine, std::fmax(std::fabs(d.data[2 * k]),
                                                                       std::fabs(d.data[2 * k + 1])));
                        }
                    }
                    // The whole line once at the end.
                    for (uint32_t k = 0; k < 2 * u.e.delay.valid(); ++k)
                        worstLine = std::fmax(worstLine, std::fabs(u.e.delay.data[k]));
                    ++combos;
                }
    boundsBad = all.bad();
    EXPECT(combos == 84 && nonFinite == 0 && over == 0 && tiny == 0 && tailOver == 0);
    EXPECT(worstLp <= 20.0 && worstLine <= 5.0 && boundsBad == 0);
    std::printf("     %ld combinations x %.0f s (0.5 s full-scale noise, then the gated chord; size "
                "0/100, spray 100, density 100, Feedback 85, DUB 100, reverb/Wash 50 on half, "
                "EVOLVE 100 for Shine)\n",
                combos, seconds);
    std::printf("     output peak %.3f V (ceiling %.1f V), over %ld, NaN/Inf %ld, denormals %ld; "
                "grain tail peak %.2f V (bound 9.75 V); grain low-pass state %.2f V (bound 20 V); "
                "line peak %.3f V (bound 5 V)\n",
                worstOut, (double)dub::Limiter::ceiling, over, nonFinite, tiny, worstTail, worstLp,
                worstLine);
    all.print("read bounds over all 84 runs");
    verdict("GRAIN 100, every mode/pitch/reverse/feed: finite, <= 5 V, grain bus and line bounded, "
            "every read inside the written line");
}

// =================================================================================================
// G3: clicks when stepping GRAIN, mode, pitch, size, spray, feed, and on Clear during grains.
// Each case runs twice through the adapter from the same start (sustained chord, Feedback 70,
// DUB 60): once with the change at 5 s, once without. Click measure: the largest 2.5 ms
// mean-square second difference in the 300 ms after the change, relative to the largest one of
// the run without the change over 3..5.3 s (its own steady state with grains). Pass: <= 2 (3 dB)
// and the largest sample step <= 0.25 V. Clear is judged against Clear at GRAIN 0 (the b16 Clear).
struct ClickCase {
    const char *name;
    std::function<void(Unit &)> setup, change;
};
static void runClick(const ClickCase &k, bool doChange, std::vector<float> &lr) {
    Unit u;
    u.source = kChord;
    u.v[pFeedback] = 70, u.v[pDub] = 60;
    u.v[pGrain] = 100;
    k.setup(u);
    u.runSeconds(5.0, &lr);
    if (doChange)
        k.change(u);
    u.runSeconds(.4, &lr);
    if (u.v[pClear])
        u.v[pClear] = 0;
}
static void clickTest() {
    begin("G3");
    auto mode = [](int m) { return [m](Unit &u) { u.v[pGrainMode] = (int16_t)m; }; };
    auto none = [](Unit &) {};
    std::vector<ClickCase> cases = {
        {"GRAIN 0->100 Mist", [](Unit &u) { u.v[pGrain] = 0; }, [](Unit &u) { u.v[pGrain] = 100; }},
        {"GRAIN 100->0 Mist", none, [](Unit &u) { u.v[pGrain] = 0; }},
        {"GRAIN 0->100 Shine +12", [](Unit &u) { u.v[pGrain] = 0, u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6; },
         [](Unit &u) { u.v[pGrain] = 100; }},
        {"GRAIN 100->0 Shine +12", [](Unit &u) { u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6; },
         [](Unit &u) { u.v[pGrain] = 0; }},
        {"GRAIN 0->100 Pulse", [](Unit &u) { u.v[pGrain] = 0, u.v[pGrainMode] = 2; },
         [](Unit &u) { u.v[pGrain] = 100; }},
        {"GRAIN 100->0 Pulse", mode(2), [](Unit &u) { u.v[pGrain] = 0; }},
        {"mode Mist->Shine", none, mode(1)},
        {"mode Shine->Pulse", mode(1), mode(2)},
        {"mode Pulse->Mist", mode(2), mode(0)},
        {"pitch 0->+12 Shine", mode(1), [](Unit &u) { u.v[pGrainPitch] = 6; }},
        {"pitch +12->-12 Shine", [](Unit &u) { u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6; },
         [](Unit &u) { u.v[pGrainPitch] = 0; }},
        {"pitch 0->+7 Mist", none, [](Unit &u) { u.v[pGrainPitch] = 5; }},
        {"size 0->100 Mist", [](Unit &u) { u.v[pGrainSize] = 0; }, [](Unit &u) { u.v[pGrainSize] = 100; }},
        {"size 100->0 Pulse", [](Unit &u) { u.v[pGrainMode] = 2, u.v[pGrainSize] = 100; },
         [](Unit &u) { u.v[pGrainSize] = 0; }},
        {"spray 0->100 Mist", [](Unit &u) { u.v[pGrainSpray] = 0; }, [](Unit &u) { u.v[pGrainSpray] = 100; }},
        {"spray 100->0 Shine", [](Unit &u) { u.v[pGrainMode] = 1, u.v[pGrainSpray] = 100; },
         [](Unit &u) { u.v[pGrainSpray] = 0; }},
        {"feed 0->100 Shine +12", [](Unit &u) { u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6; },
         [](Unit &u) { u.v[pGrainFeed] = 100; }},
        {"feed 100->0 Shine +12",
         [](Unit &u) { u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6, u.v[pGrainFeed] = 100; },
         [](Unit &u) { u.v[pGrainFeed] = 0; }},
        {"reverse 0->100 Mist", none, [](Unit &u) { u.v[pGrainReverse] = 100; }},
    };
    const size_t t0 = 5 * kSr, t1 = t0 + (size_t)(.3 * kSr);
    int bad = 0;
    for (const ClickCase &k : cases) {
        std::vector<float> a, b;
        runClick(k, true, a);
        runClick(k, false, b);
        const double hc = hfMax(a, t0 - 120, t1), hs = hfMax(b, 3 * kSr, t1);
        // Steady state of the target setting: the change run from 5.3 s on is not long enough, so
        // also allow the target's own level (the run with the change, 5.3..5.4 s is too short):
        // use the larger of the two static references (before and after settings).
        std::vector<float> c;
        ClickCase after{k.name,
                        [&k](Unit &u) {
                            k.setup(u);
                            k.change(u);
                        },
                        k.change};
        runClick(after, false, c);
        const double ht = hfMax(c, 3 * kSr, t1);
        const double ratio = hc / std::fmax(std::fmax(hs, ht), 1e-12);
        const double jump = stats(a, t0 - 1, t1).jump, jumpS = std::fmax(stats(b, 3 * kSr, t1).jump,
                                                                     stats(c, 3 * kSr, t1).jump);
        const bool ok = ratio <= 2.0 && jump <= .25;
        bad += !ok;
        std::printf("     %-24s HF ratio %.2f (%+.1f dB), largest step %.3f V (static %.3f V)%s\n",
                    k.name, ratio, 10 * std::log10(std::fmax(ratio, 1e-9)), jump, jumpS,
                    ok ? "" : "  <-- FAIL");
    }
    // Clear during grains. Reference: the larger of Clear at GRAIN 0 (the b16 Clear, whose echo
    // also stops at once) and the run with grains without Clear. Reported: the step the grain
    // bus itself makes at the Clear (the engine's grain tail just before it).
    for (int m = 0; m < 3; ++m) {
        ClickCase clr{"Clear", [m](Unit &u) { u.v[pGrainMode] = (int16_t)m; },
                      [](Unit &u) { u.v[pClear] = 1; }};
        ClickCase clr0{"Clear GRAIN 0", [](Unit &u) { u.v[pGrain] = 0; },
                       [](Unit &u) { u.v[pClear] = 1; }};
        std::vector<float> a, b, c;
        runClick(clr, true, a);
        runClick(clr0, true, b);
        runClick(clr, false, c);
        const double hc = hfMax(a, t0 - 120, t1), h0 = hfMax(b, t0 - 120, t1), hs = hfMax(c, 3 * kSr, t1);
        const double ratio = hc / std::fmax(std::fmax(h0, hs), 1e-12);
        const double jump = stats(a, t0 - 1, t1).jump, jump0 = stats(b, t0 - 1, t1).jump;
        // Size of the grain tail at the moment of the Clear (what disappears in one sample).
        double tailAt = 0;
        {
            Unit u;
            u.source = kChord;
            u.v[pFeedback] = 70, u.v[pDub] = 60, u.v[pGrain] = 100;
            clr.setup(u);
            u.runSeconds(5.0);
            const auto &e = u.e();
            const Stereo t = e.grainLp * (e.grainS.value * 1.5f * e.dubS.value);
            tailAt = std::fmax(std::fabs(t.l), std::fabs(t.r));
        }
        const bool ok = ratio <= 2.0 && jump <= .25;
        bad += !ok;
        std::printf("     Clear during %-5s HF %.2e vs Clear at GRAIN 0 %.2e / no Clear %.2e: ratio "
                    "%.2f (%+.1f dB); largest step %.3f V (GRAIN 0: %.3f V); grain tail cut at "
                    "once: %.3f V%s\n",
                    m == 0 ? "Mist" : (m == 1 ? "Shine" : "Pulse"), hc, h0, hs, ratio,
                    10 * std::log10(std::fmax(ratio, 1e-9)), jump, jump0, tailAt,
                    ok ? "" : "  <-- FAIL");
    }
    EXPECT(bad == 0);
    verdict("no click on GRAIN 0<->100, mode, pitch, size, spray, feed, reverse, or on Clear "
            "during grains (HF <= +3 dB vs static, step <= 0.25 V)");
}

// =================================================================================================
// G4 / G5 at module level: a DubDelay holding a steady sine (Feedback 0), one GrainCloud.
// half (b19): the voices run every second sample with n = 2 exactly as Engine::process calls
// them (the compute sample gives the mean of the last two results, the other the last result;
// a tick on the skipped sample is latched). half false: every sample, n = 1 (b17 / b18).
struct Module {
    std::vector<float> mem;
    dub::DubDelay line;
    dub::GrainCloud g;
    VoiceWatch w;
    bool half, odd = false, latched = false;
    Stereo prev, cur;
    explicit Module(float sr = kSr, bool half_ = false) : mem((size_t)(6 * sr) * 2 + 8, 0.f), half(half_) {
        line.init(mem.data(), (uint32_t)(6 * sr));
        line.filters(sr, 16000, 10);
        g.init(sr, 1);
    }
    Stereo step(Stereo in, bool spawn = true, bool tick = false) {
        Stereo y;
        if (!half) {
            y = g.process(line, spawn, tick);
        } else if ((odd = !odd)) {
            prev = cur;
            cur = g.process(line, spawn, tick || latched, 2.f);
            latched = false;
            y = (prev + cur) * .5f;
        } else {
            latched = latched || tick;
            y = cur;
        }
        w.check(g, line);
        line.process(in, 24000, 0, 0, 0, 1);
        return y;
    }
};
// Envelope by a sliding RMS over exactly one period (128 samples = 375 Hz).
static void rippleTest() {
    begin("G4");
    // The window itself: w(u) + w(u + 1/2) over one hop.
    double wmin = 1e9, wmax = 0;
    for (int k = 0; k <= 1000; ++k) {
        double s = 0;
        for (double u : {k / 2000.0, k / 2000.0 + .5}) {
            double x = 2 * u - 1, x2 = x * x, t = (1 - x2) * (1 - .234 * x2);
            s += t * t;
        }
        wmin = std::fmin(wmin, s), wmax = std::fmax(wmax, s);
    }
    std::printf("     window sum of two voices at half hop: %.4f .. %.4f (%.3f dB ripple)\n", wmin,
                wmax, dB(wmax / wmin));
    double ripple[3], ripple0Full = 0;
    const int sprays[3] = {0, 30, 100};
    // k 0..2: b19 half rate (as the engine runs it); k 3: spray 0 at full rate (b18) for reference.
    for (int k = 0; k < 4; ++k) {
        Module m(kSr, k < 3);
        dub::GrainSettings s;
        s.mode = dub::GrainCloud::kShine, s.pitch = 3, s.spray = sprays[k % 3] * .01f, s.size = .5f;
        m.g.configure(s, 24000);
        std::vector<double> y;
        for (long i = 0; i < 4L * kSr; ++i) {
            const float x = .5f * (float)std::sin(2 * kPi * 375.0 * i / kSr);
            Stereo o = m.step({x, x});
            if (i >= kSr)
                y.push_back(o.l);
        }
        double acc = 0, lo = 1e9, hi = 0;
        for (size_t i = 0; i < y.size(); ++i) {
            acc += y[i] * y[i];
            if (i >= 128)
                acc -= y[i - 128] * y[i - 128];
            if (i >= 128) {
                const double r = std::sqrt(std::fmax(acc, 0.0) / 128.0);
                lo = std::fmin(lo, r), hi = std::fmax(hi, r);
            }
        }
        const double rp = dB(hi / std::fmax(lo, 1e-12));
        if (k < 3)
            ripple[k] = rp;
        else
            ripple0Full = rp;
        std::printf("     %s Shine pitch 0, spray %3d, 375 Hz sine 0.5 V: envelope %.4f .. %.4f V RMS, "
                    "ripple %.2f dB%s\n",
                    k < 3 ? "half rate (b19)" : "full rate (b18)", sprays[k % 3], lo, hi, rp,
                    k % 3 == 0 ? "" : "  (REPORT: the two voices read at different jittered distances)");
        EXPECT(m.w.bad() == 0);
    }
    EXPECT(dB(wmax / wmin) < .1 && ripple[0] < .5 && ripple0Full < .5);
    if (ripple[1] >= .5)
        std::printf("     DOUBT Shine at pitch 0 with the default spray 30 is not an even copy: "
                    "%.1f dB envelope ripple on a sine (spray 100: %.1f dB), because the jitter "
                    "puts the two cross-fading voices at different distances (comb at the "
                    "cross-over). Pitch 0 only, as the plan asks; with pitch it is inherent.\n",
                    ripple[1], ripple[2]);
    verdict("Shine pitch 0, spray 0: envelope ripple < 0.5 dB on a steady sine once the line is full");
}
// Goertzel power at fc with a Hann taper (amplitude in volts).
static double toneAt(const std::vector<double> &y, double fc) {
    const double w = 2 * kPi * fc / kSr, cw = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = 0; i < y.size(); ++i) {
        const double h = .5 - .5 * std::cos(2 * kPi * i / (y.size() - 1));
        const double s0 = y[i] * h + cw * s1 - s2;
        s2 = s1, s1 = s0;
    }
    return std::sqrt(std::fmax(s1 * s1 + s2 * s2 - cw * s1 * s2, 0.0)) * 4.0 / y.size();
}
// A two-voice shifter's output is a set of lines at f_in + m / hop (13.3 Hz apart at size 50),
// weighted by the window's spectrum around f_in * ratio: the heard pitch is their power
// centroid. Scan +-100 cents in 1-cent steps; also return the strongest line.
static double centroidNear(const std::vector<double> &y, double f, double *strongest, double *level) {
    double sp = 0, spf = 0, best = 0, bestF = f;
    for (int c = -100; c <= 100; ++c) {
        const double fc = f * std::pow(2.0, c / 1200.0), a = toneAt(y, fc), p = a * a;
        sp += p, spf += p * fc;
        if (a > best)
            best = a, bestF = fc;
    }
    *strongest = bestF;
    *level = best;
    return sp > 0 ? spf / sp : 0;
}
static void pitchTest() {
    begin("G5");
    struct Case {
        int pitch;
        double ratio;
        const char *name;
    } cases[] = {{6, 2.0, "+12"}, {1, std::pow(2.0, -7 / 12.0), "-7"}, {4, std::pow(2.0, 5 / 12.0), "+5"},
                 {0, .5, "-12"}};
    for (const Case &k : cases) {
        // The read speed of every grain against the equal-tempered ratio.
        const double tableCents = 1200 * std::log2(dub::GrainCloud::ratio(k.pitch) / k.ratio);
        for (int half = 1; half >= 0; --half) {
        Module m(kSr, half != 0);
        dub::GrainSettings s;
        s.mode = dub::GrainCloud::kShine, s.pitch = k.pitch, s.spray = 0, s.size = .5f;
        m.g.configure(s, 24000);
        std::vector<double> y;
        const long n = soak ? 4L * kSr : 2L * kSr;
        double speedCents = 0;
        for (long i = 0; i < kSr + n; ++i) {
            const float x = .5f * (float)std::sin(2 * kPi * 440.0 * i / kSr);
            Stereo o = m.step({x, x});
            for (int v = 0; v < dub::GrainCloud::kVoices; ++v)
                if (m.g.v[v].on)
                    speedCents = std::fmax(speedCents, std::fabs(1200 * std::log2((1.0 - m.g.v[v].step) / k.ratio)));
            if (i >= kSr)
                y.push_back(o.l);
        }
        double strongest = 0, level = 0;
        const double want = 440.0 * k.ratio, got = centroidNear(y, want, &strongest, &level);
        const double cents = 1200 * std::log2(got / want);
        const double leak = toneAt(y, 440.0);
        std::printf("     %s Shine %-3s on 440 Hz: centroid %.2f Hz (want %.2f Hz, %+.2f cents); "
                    "strongest line %.2f Hz (%+.1f cents) at %.3f V; grain read speed %+.3f cents "
                    "(table %+.3f); 440 Hz left %.0f dB below\n",
                    half ? "half rate (b19)" : "full rate (b18)", k.name, got, want, cents, strongest, 1200 * std::log2(strongest / want), level,
                    speedCents, tableCents, dB(level / std::fmax(leak, 1e-12)));
        // The strongest line must be the one of the set 440 + m / hop nearest to the target.
        const double hopHz = kSr / (.5 * kSr * (.06 + .19 * .5));
        const bool nearest = std::fabs(strongest - want) <= .5 * hopHz + .5;
        if (std::fabs(cents) >= 5.0)
            std::printf("     DOUBT Shine %s: the heard pitch (centroid) is %+.1f cents off on this "
                        "tone and the strongest line %+.1f cents (the line grid is %.1f Hz)\n",
                        k.name, cents, 1200 * std::log2(strongest / want), hopHz);
        EXPECT(nearest && speedCents < .1 && std::fabs(tableCents) < .05 && level > .1 &&
               m.w.bad() == 0);
        }
    }
    std::printf("     REPORT inherent to a two-voice shifter: the output lines sit at 440 Hz + m x "
                "12.9 Hz (hop 3720 samples at size 50), so a shifted tone is a cluster around the "
                "target, not one line (-7: lines at 285.2 and 298.1 Hz around 293.7 Hz)\n");
    verdict("Shine pitch: read speeds exact to the table, strongest output line the grid line nearest "
            "the target (+12, -7, +5, -12 on 440 Hz)");
}

// =================================================================================================
// G15 (b19): the half rate. The voices run at 24 kHz and are linearly interpolated back to 48 kHz
// (mean of the last two results, then the last result: a [0.5 1 0.5] kernel, one sample late,
// |H(f)| = cos^2(pi f / 48 kHz)). A shifted tone at f0 then has an image at 24 kHz - f0, and a
// shifted tone above 12 kHz folds (aliases) to 24 kHz - f0. Measured at the module (line
// low-pass 6 kHz / high-pass 300 Hz as Shimmer, then the engine's grain one-pole at 7 kHz =
// Shimmer's 6 kHz moved by TONE +15), Shine +12, spray 0, size 50, half vs full rate, as band
// power (+-300 Hz, FFT 65536, Hann: a two-voice shifter gives a cluster of lines, not one).
// Criterion for shifted tones up to 12 kHz: the image is no stronger than the kernel and the
// one-pole predict (+2 dB): nothing but the interpolation image, no aliasing. Above: REPORT.
static void fft(std::vector<double> &re, std::vector<double> &im) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(re[i], re[j]), std::swap(im[i], im[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double a = -2 * kPi / len;
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) {
                const double c = std::cos(a * k), sn = std::sin(a * k);
                const double xr = re[i + k + len / 2] * c - im[i + k + len / 2] * sn;
                const double xi = re[i + k + len / 2] * sn + im[i + k + len / 2] * c;
                re[i + k + len / 2] = re[i + k] - xr, im[i + k + len / 2] = im[i + k] - xi;
                re[i + k] += xr, im[i + k] += xi;
            }
    }
}
static double bandPower(const std::vector<double> &pw, double f, double halfWidth) {
    const double binHz = (double)kSr / (2.0 * (pw.size() - 1));
    double p = 0;
    for (long b = (long)((f - halfWidth) / binHz); b <= (long)((f + halfWidth) / binHz); ++b)
        if (b >= 0 && b < (long)pw.size())
            p += pw[(size_t)b];
    return p;
}
static double onePoleDb(float a, double f) {
    const double w = 2 * kPi * f / kSr, r = 1 - a;
    return dB(a / std::sqrt(1 - 2 * r * std::cos(w) + r * r));
}
static void halfRateTest() {
    begin("G15");
    const float a7 = dub::onePole((float)kSr, 7000.f);
    const double fins[] = {440, 1000, 2000, 3000, 4500, 6500, 8000};
    const size_t N = 65536;
    for (double fin : fins) {
        const double f0 = 2 * fin, fi = 24000 - f0;
        double want[2], img[2];
        for (int half = 0; half < 2; ++half) {
            Module m(kSr, half != 0);
            m.line.filters((float)kSr, 6000, 300);
            dub::GrainSettings s;
            s.mode = dub::GrainCloud::kShine, s.pitch = 6, s.spray = 0, s.size = .5f;
            m.g.configure(s, 24000);
            std::vector<double> re(N), im(N, 0.0);
            Stereo lp;
            for (long i = 0; i < kSr + (long)N; ++i) {
                const float x = .5f * (float)std::sin(2 * kPi * fin * i / kSr);
                Stereo o = m.step({x, x});
                lp = lp + (o + lp * (-1.f)) * a7;
                if (i >= kSr) {
                    const size_t k = (size_t)(i - kSr);
                    re[k] = lp.l * (.5 - .5 * std::cos(2 * kPi * k / (N - 1)));
                }
            }
            fft(re, im);
            std::vector<double> pw(N / 2 + 1);
            for (size_t k = 0; k <= N / 2; ++k)
                pw[k] = re[k] * re[k] + im[k] * im[k];
            want[half] = bandPower(pw, f0, 300), img[half] = bandPower(pw, fi, 300);
        }
        const double rel = 10 * std::log10(img[1] / std::fmax(want[1], 1e-30));
        const double loss = 10 * std::log10(want[1] / std::fmax(want[0], 1e-30));
        const double kern = [](double f) { return 20 * std::log10(std::pow(std::cos(kPi * f / kSr), 2)); }(fi) -
                            20 * std::log10(std::pow(std::cos(kPi * f0 / kSr), 2));
        const double predicted = kern + onePoleDb(a7, fi) - onePoleDb(a7, f0);
        const double fullRel = 10 * std::log10(img[0] / std::fmax(want[0], 1e-30));
        const bool judged = f0 <= 12000;
        if (judged)
            EXPECT(rel <= predicted + 2 && fullRel < -60);
        std::printf("     Shine +12, %4.0f Hz in: shifted %5.0f Hz %+.1f dB vs full rate; image at %5.0f "
                    "Hz %+.1f dB re shifted (kernel + one-pole predict %+.1f dB; full rate %+.0f dB)%s\n",
                    fin, f0, loss, fi, rel, predicted, fullRel,
                    judged ? "" : "  (REPORT: shifted above 12 kHz, folds; line low-pass 6 kHz)");
    }
    verdict("grains at half rate: up to a 12 kHz shifted tone only the interpolation image of the "
            "[0.5 1 0.5] kernel (no aliasing); above 12 kHz reported");
}

// =================================================================================================
// G6: runaway. Feed 100, Feedback 99/105/110 (and 85/60, where the feed is fully open), Wash 100,
// SPACE 100, Reverb decay 100, Shine +12, GRAIN 100, DUB 100: minutes of noise bursts then
// silence. No growth while bursting; decays when Feedback < 100; holds (no growth) above.
static void runawayTest() {
    begin("G6");
    const double burst = soak ? 300 : 40, quiet = soak ? 60 : 20;
    const int fbs[] = {99, 105, 110, 85, 60};
    for (int fb : fbs) {
        Unit u;
        u.v[pGrain] = 100, u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6, u.v[pGrainFeed] = 100;
        u.v[pFeedback] = (int16_t)fb, u.v[pWash] = 100, u.v[pSpace] = 100, u.v[pReverbDecay] = 100;
        u.v[pDub] = 100, u.v[pGrainSpray] = 50;
        Rng nz(17 + fb);
        u.input = [&](long i) {
            const double t = (double)i / kSr;
            if (t < burst && std::fmod(t, 4.0) < .5)
                return Stereo(10.f * nz.bipolar(), 10.f * nz.bipolar());
            if (t < burst && std::fmod(t, 4.0) < 1.5)
                return signal(kChord, i, nz);
            return Stereo();
        };
        std::vector<float> lr;
        float lineMax = 0, fbMin = 9, fbMax = 0;
        const long n = u.blocksFor(burst + quiet);
        for (long k = 0; k < n; ++k) {
            u.block();
            for (int i = 0; i < u.frames; ++i)
                lr.push_back(u.outL[i]), lr.push_back(u.outR[i]);
            if (k % 50 == 0) {
                const auto &d = u.e().delay;
                for (uint32_t j = 0; j < 2 * d.valid(); j += 97)
                    lineMax = fmaxf(lineMax, fabsf(d.data[j]));
                if ((double)k * u.frames / kSr > 2) {
                    fbMin = fminf(fbMin, d.currentFeedback());
                    fbMax = fmaxf(fbMax, d.currentFeedback());
                }
            }
        }
        // Growth while bursting: RMS of the first and the last 20 % of the burst phase.
        const size_t b0 = (size_t)(burst * kSr);
        const double early = rmsOf(lr, (size_t)(.1 * b0), (size_t)(.3 * b0));
        const double late = rmsOf(lr, (size_t)(.8 * b0), b0);
        // Silence: the first and the last 2 s (the reverb at decay 100 has a long tail).
        const size_t end = lr.size() / 2;
        const double q0 = rmsOf(lr, b0 + kSr / 2, b0 + kSr / 2 + 2 * kSr);
        const double q1 = rmsOf(lr, end - 2 * kSr, end);
        Stats s = stats(lr);
        const bool hold = fb > 100;
        const bool ok = s.badN == 0 && u.bad == 0 && s.peak <= 5.0 && late <= early * 1.41 &&
                        lineMax <= 5.f && (hold ? q1 <= q0 * 1.12 : q1 < q0 * .5);
        EXPECT(ok);
        std::printf("     Feedback %3d: peak %.2f V, NaN/Inf %ld, denormals %ld; RMS burst phase "
                    "early %.3f V late %.3f V (%+.1f dB); silence first 2 s %.4f V last 2 s %.4f V "
                    "(%+.1f dB, %s); line peak %.3f V; delay feedback used %.3f..%.3f%s\n",
                    fb, s.peak, s.badN, s.tinyN, early, late, dB(late / std::fmax(early, 1e-12)),
                    q0, q1, dB(q1 / std::fmax(q0, 1e-12)), hold ? "must not grow" : "must decay",
                    lineMax, fbMin, fbMax, ok ? "" : "  <-- FAIL");
    }
    // How much echo feedback the grain feed takes away (grainFbLimit), at the planned Shimmer.
    for (int feed : {0, 35, 50, 70, 100}) {
        Unit u;
        u.source = kChord;
        u.v[pGrain] = 45, u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6, u.v[pGrainFeed] = (int16_t)feed;
        u.v[pFeedback] = 65;
        u.runSeconds(2.0);
        std::printf("     REPORT Shimmer-like (GRAIN 45, Shine +12, Feedback 65), Grain feed %3d: "
                    "echo feedback used %.3f, grain feed gain %.3f\n",
                    feed, u.e().delay.currentFeedback(), u.e().feedS.value);
    }
    verdict("Feed 100 with Feedback 99/105/110/85/60, Wash 100, SPACE 100, Shine +12: bounded, no "
            "growth, decays below 100 %, holds above");
}

// =================================================================================================
// G7: denormals. After the input stops: no subnormal anywhere in the grain state, the grain bus
// and the output; the low-pass state reaches exactly 0; GRAIN back to 0 leaves everything 0.
static void denormalTest() {
    begin("G7");
    for (int mode = 0; mode < 3; ++mode) {
        Rig17 u;
        auto &c = u.e.c;
        c.grain = 1, c.grainMode = mode, c.grainFeed = .5f, c.feedback = .7f, c.space = .35f;
        c.grainPitch = mode == 1 ? 6 : 3;
        Rng nz(5);
        long tinyOut = 0, tinyState = 0, tinyLine = 0;
        const long on = 3L * kSr, n = on + (soak ? 120L : 60L) * kSr;
        for (long i = 0; i < n; ++i) {
            Stereo y = u.step(i < on ? signal(kChord, i, nz) : Stereo());
            tinyOut += subnormal(y.l) + subnormal(y.r);
            const auto &e = u.e;
            tinyState += subnormal(e.grainLp.l) + subnormal(e.grainLp.r) +
                         subnormal(e.grainS.value) + subnormal(e.feedS.value) +
                         subnormal(e.grainPeak);
            // Only sounding voices: the fields of a voice that never started are not read by the
            // plug-in (and are zero there, the adapter value-initialises Algorithm; here the Rig
            // leaves them as the stack had them).
            for (int k = 0; k < dub::GrainCloud::kVoices; ++k)
                if (e.grains.v[k].on)
                    tinyState += subnormal((e.grains.v[k].dist0 + e.grains.v[k].step * e.grains.v[k].age)) + subnormal(e.grains.v[k].gain) +
                                 subnormal(e.grains.v[k].age);
            if (i % 48000 == 0)
                for (uint32_t j = 0; j < 2 * e.delay.valid(); ++j)
                    tinyLine += subnormal(e.delay.data[j]);
        }
        const bool lpZero = u.e.grainLp.l == 0.f && u.e.grainLp.r == 0.f;
        // GRAIN back to 0: within a second the grain path is off and every value is exactly 0.
        c.grain = 0;
        for (long i = 0; i < kSr; ++i) {
            Stereo y = u.step(Stereo());
            tinyOut += subnormal(y.l) + subnormal(y.r);
        }
        const auto &e = u.e;
        const bool off = !e.grainWork && e.grainS.value == 0.f && e.feedS.value == 0.f &&
                         e.grains.idle() && e.grainLp.l == 0.f && e.grainLp.r == 0.f;
        EXPECT(tinyOut == 0 && tinyState == 0 && tinyLine == 0 && lpZero && off);
        std::printf("     %-5s: %.0f s of silence after 3 s chord: subnormals output %ld, grain state "
                    "%ld, line %ld; low-pass state exactly 0: %s; after GRAIN 0: path off and all "
                    "zero: %s\n",
                    mode == 0 ? "Mist" : (mode == 1 ? "Shine" : "Pulse"), (n - on) / (double)kSr,
                    tinyOut, tinyState, tinyLine, lpZero ? "yes" : "NO", off ? "yes" : "NO");
    }
    verdict("no subnormals in the grain state, bus, line or output after the input stops; exact 0 "
            "when it has died away and after GRAIN 0");
}

// =================================================================================================
// G8: read bounds at 32 / 48 / 96 kHz, per sample at the engine: while the line fills, when it
// is full and right after Clear, for every mode, the extreme pitches, reverse and size/spray 100.
// Also the drift of the summed distance (dist += step) against the exact distance.
static void boundsTest() {
    begin("G8");
    const float rates[] = {32000.f, 48000.f, 96000.f};
    long totalBad = 0;
    for (float sr : rates) {
        VoiceWatch w;
        for (int mode = 0; mode < 3; ++mode)
            for (int pitch : {0, 3, 6})
                for (int rev = 0; rev < 2; ++rev) {
                    Rig17 u(sr);
                    auto &c = u.e.c;
                    c.grain = 1, c.grainMode = mode, c.grainPitch = pitch, c.grainReverse = (float)rev;
                    c.grainSize = 1, c.grainSpray = 1, c.grainDensity = 1, c.feedback = .9f;
                    c.bpm = 40; // longest Pulse slices and distances
                    Rng nz(3);
                    const long n = (long)((soak ? 14 : 8) * sr);
                    for (long i = 0; i < n; ++i) {
                        // Clear at 7 s, while grains sound.
                        c.clear = i >= (long)(7 * sr) && i < (long)(7 * sr) + 48;
                        u.step(signal(kChord, i % (long)(sr * 20), nz));
                        w.check(u.e.grains, u.e.delay);
                    }
                }
        char what[64];
        std::snprintf(what, sizeof what, "%.0f kHz, 18 runs", sr / 1000);
        w.print(what);
        totalBad += w.bad();
    }
    // Speed of Mist grains at large distances (the summed distance rounds every sample).
    {
        Module m;
        dub::GrainSettings s;
        s.mode = dub::GrainCloud::kMist, s.pitch = 3, s.spray = 1, s.size = 1, s.density = .5f;
        m.g.configure(s, 24000);
        Rng nz(1);
        for (long i = 0; i < 6L * kSr; ++i)
            m.step(signal(kChord, i, nz), false);
        double worstCents = 0, at = 0;
        float d0[4] = {}, a0[4] = {}, st[4] = {};
        bool was[4] = {};
        for (long i = 0; i < 20L * kSr; ++i) {
            m.step(signal(kChord, i, nz));
            for (int k = 0; k < 4; ++k) {
                const auto &x = m.g.v[k];
                if (x.on && (!was[k] || x.age < a0[k] + .5f)) {
                    if (!was[k])
                        d0[k] = (x.dist0 + x.step * x.age), a0[k] = x.age, st[k] = x.step;
                }
                if (x.on && x.age - a0[k] > 1000) {
                    const double eff = ((x.dist0 + x.step * x.age) - d0[k]) / (x.age - a0[k]);
                    const double cents = 1200 * std::log2((1.0 - eff) / (1.0 - st[k]));
                    if (std::fabs(cents) > std::fabs(worstCents))
                        worstCents = cents, at = (x.dist0 + x.step * x.age);
                }
                was[k] = x.on;
            }
        }
        std::printf("     REPORT Mist (spray 100, size 100, unison with +-6 cent detune): largest "
                    "speed error of a grain from the summed distance %+.1f cents (at distance %.0f "
                    "samples = %.2f s)\n",
                    worstCents, at, at / kSr);
        if (std::fabs(worstCents) > 3)
            std::printf("     DOUBT GrainCloud.cpp `g.dist += g.step`: the step is rounded to the "
                        "ulp of the distance every sample (1/64 sample at 2.7..5.5 s at 48 kHz), so "
                        "the speed is quantised: the +-6 cent detune is lost or doubled at unison, "
                        "up to +-27 cents at -12, and the distance drifts (see G8 above). Fix: keep "
                        "dist0 per voice and read at dist0 + step * age (no accumulation).\n");
    }
    EXPECT(totalBad == 0);
    verdict("every grain read inside the written line, never past capacity, never closer than 1 "
            "sample, at 32 / 48 / 96 kHz (fill, full, Clear)");
}

// =================================================================================================
// G9: Pulse onsets only on the engine's 1/16 tick, at most one grain per tick; internal clock
// and external clock (4 and 24 PPQN).
static void pulseTest() {
    begin("G9");
    struct Case {
        const char *name;
        bool external;
        int ppqn;
        float density;
    } cases[] = {{"internal 120 BPM, density 100", false, 4, 1.f},
                 {"internal 120 BPM, density 50", false, 4, .5f},
                 {"external 4 PPQN 100 BPM", true, 4, 1.f},
                 {"external 24 PPQN 100 BPM", true, 24, 1.f}};
    for (const Case &k : cases) {
        Rig17 u;
        auto &c = u.e.c;
        c.grain = 1, c.grainMode = 2, c.grainDensity = k.density, c.grainSpray = .5f;
        c.grainSize = .25f; // 1/16 note
        c.external = k.external, c.ppqn = k.ppqn;
        VoiceWatch w;
        Rng nz(1);
        long offTick = 0, doubles = 0, tickN = 0, starts = 0, lastTick = -1, minGap = 1 << 30,
             maxGap = 0, late = 0, sinceTick = 0;
        const long period = k.external ? (long)(kSr * 60.0 / 100.0 / k.ppqn) : 0;
        const long n = (soak ? 60L : 20L) * kSr;
        for (long i = 0; i < n; ++i) {
            const float clk = k.external && (i % period) < 24 ? 5.f : 0.f;
            const uint32_t before = u.e.ticks;
            u.step(signal(kChord, i, nz), clk);
            const bool tick = u.e.ticks != before;
            const int fresh = w.check(u.e.grains, u.e.delay);
            if (tick) {
                ++tickN;
                if (lastTick >= 0 && i > 3 * kSr)
                    minGap = std::min(minGap, i - lastTick), maxGap = std::max(maxGap, i - lastTick);
                lastTick = i;
                sinceTick = 0;
            }
            starts += fresh;
            // b19: the voices run every second sample; a tick on the skipped sample is latched and
            // the grain starts on the next one, so "on the tick" means the tick's sample or the one
            // after it.
            // b21: the voices are rendered in chunks of GrainCloud::kChunk samples; a Pulse grain
            // starts at the next chunk after its tick (at most kChunk samples, 0.33 ms, later).
            if (fresh && !tick && lastTick >= 0 && i - lastTick <= dub::GrainCloud::kChunk)
                ++late;
            else if (fresh && !tick)
                ++offTick;
            if (fresh > 1 || (fresh && sinceTick > 0))
                ++doubles;
            sinceTick += fresh;
        }
        const bool ok = offTick == 0 && doubles == 0 && starts > 0 && w.bad() == 0 &&
                        (k.density < 1 || starts >= tickN - 12) && starts <= tickN;
        EXPECT(ok);
        std::printf("     %-30s: %ld ticks (gap %ld..%ld samples), %ld grains (%ld up to one chunk after "
                    "the tick), more than one chunk off the tick %ld, two in one tick %ld%s\n",
                    k.name, tickN, minGap, maxGap, starts, late, offTick, doubles, ok ? "" : "  <-- FAIL");
    }
    verdict("Pulse grains start on the 1/16 tick or at most one chunk (16 samples) after it (b21: "
            "chunk rendering), never two per tick; density 100 = one per tick");
}

// =================================================================================================
// G10: a b16 preset (55 values) loads into b17 with GRAIN 0 (the firmware gives the missing nine
// their defaults) and plays bit-identically; nothing writes the grain parameters.
static void presetTest() {
    begin("G10");
    struct Preset {
        const char *name;
        std::vector<std::pair<int, int>> set;
    } presets[] = {
        {"Fog-like with SOUND 0 stored", {{pSound, 0}, {pFeedback, 70}, {pSpace, 45}, {pReverbDecay, 55},
                                          {pWash, 20}, {pEvolve, 50}, {pEvolveRate, 3}, {pTone, -35},
                                          {pFilterType, 1}, {pResonance, 10}, {pSaturation, 30},
                                          {pWidth, 110}}},
        {"hold 110, BP, LOOP 2, Seed 42", {{pFeedback, 110}, {pFilterType, 2}, {pResonance, 40}, {pLoop, 2},
                                           {pSeed, 42}, {pDub, 70}, {pSpace, 35}, {pDuckDepth, 60},
                                           {pDuckRelease, 200}, {pChaos, 40}, {pRepeat, 50}}},
        {"Cloud stored (SOUND 3), THROW 1", {{pSound, 3}, {pFeedback, 85}, {pSpace, 60}, {pReverbDecay, 70},
                                             {pWash, 35}, {pDivision, 7}, {pThrow, 1}, {pMix, 60}}},
    };
    for (const Preset &p : presets) {
        Pair pr;
        // The host loads the preset: 55 stored values; b17's nine new ones keep their defaults.
        int16_t stored[kB16Params];
        for (int i = 0; i < kB16Params; ++i)
            stored[i] = refb16::parameters[i].def;
        stored[pClock] = 0, stored[pOutputMode] = 1;
        for (auto &kv : p.set)
            stored[kv.first] = (int16_t)kv.second;
        for (int i = 0; i < kB16Params; ++i)
            pr.set(i, stored[i]);
        bool defaults = true;
        for (int i = kB16Params; i < pCount; ++i)
            defaults = defaults && pr.cur.v[i] == parameters[i].def;
        pr.source(kGated);
        pr.run(soak ? 30 : 12);
        long grainWrites = 0;
        for (const fake::Call &c : pr.cur.host.calls)
            grainWrites += c.parameter >= kB16Params;
        for (const fake::Call &c : pr.cur.host.uiCalls)
            grainWrites += c.parameter >= kB16Params;
        const bool ok = defaults && pr.cur.v[pGrain] == 0 && pr.differ == 0 && pr.vDiffer == 0 &&
                        pr.grainRan == 0 && grainWrites == 0 &&
                        pr.cur.host.calls.size() == pr.ref.host.calls.size();
        EXPECT(ok);
        std::printf("     %-34s: GRAIN %d, new params at defaults %s, differing blocks %ld, v[] "
                    "differ %ld, grain path ran %ld blocks, writes to 55..63 %ld, recall writes "
                    "%zu (b16 %zu)\n",
                    p.name, pr.cur.v[pGrain], defaults ? "yes" : "NO", pr.differ, pr.vDiffer,
                    pr.grainRan, grainWrites, pr.cur.host.calls.size(), pr.ref.host.calls.size());
    }
    verdict("b16 presets (55 values) load with GRAIN 0 and play bit-identically to b16");
}

// =================================================================================================
// G12: host CPU, through the adapter at 24 frames. Scaled as in test_step6 T9 / test_step7 U14:
// the owner's reading for Init without reverb (slot 19 %, b13..b15) anchors the factor.
static double timeBlocks(const std::function<void(Unit &)> &setup, double seconds, double *sink) {
    Unit u;
    u.attach(9);
    u.source = kChord;
    u.run(u.blocksFor(.6)); // past the 0.5 s latch: a SOUND set now is recalled
    setup(u);
    u.run(u.blocksFor(2.0)); // sound recall (150 ms rest, 4 blocks), the line filled
    const long n = u.blocksFor(seconds);
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long k = 0; k < n; ++k) {
        u.block();
        s += u.outL[0];
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    fake::detach(&u.host);
    u.attached = false;
    return std::chrono::duration<double, std::micro>(t1 - t0).count() / n;
}
static void cpuTest() {
    begin("G12");
    double sink = 0;
    struct Case {
        const char *name;
        std::function<void(Unit &)> setup;
        double us;
    };
    auto cloud = [](Unit &u) { u.v[pSound] = 3; };
    auto fog = [](Unit &u) { u.v[pSound] = 0; };
    std::vector<Case> cases = {
        {"Init (no reverb)", [](Unit &) {}, 0},
        {"Init + Mist GRAIN 100", [](Unit &u) { u.v[pGrain] = 100; }, 0},
        {"Fog (device: 27 %)", fog, 0},
        {"Cloud", cloud, 0},
        {"Cloud + Mist GRAIN 100", [cloud](Unit &u) { cloud(u), u.v[pGrain] = 100; }, 0},
        {"Cloud + Mist 100, density 100, +12, rev 20",
         [cloud](Unit &u) {
             cloud(u), u.v[pGrain] = 100, u.v[pGrainDensity] = 100, u.v[pGrainPitch] = 6;
             u.v[pGrainReverse] = 20, u.v[pGrainSpray] = 60;
         },
         0},
        {"Cloud + Shine +12, feed 35", [cloud](Unit &u) {
             cloud(u), u.v[pGrain] = 100, u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6, u.v[pGrainFeed] = 35;
         }, 0},
        {"Cloud + Pulse density 100", [cloud](Unit &u) {
             cloud(u), u.v[pGrain] = 100, u.v[pGrainMode] = 2, u.v[pGrainDensity] = 100, u.v[pGrainSize] = 100;
         }, 0},
    };
    const int runs = 5;
    const double seconds = soak ? 20 : 3;
    for (Case &c : cases) {
        c.us = 1e9;
        for (int r = 0; r < runs; ++r)
            c.us = std::fmin(c.us, timeBlocks(c.setup, seconds, &sink));
    }
    const double init = cases[0].us, fogUs = cases[2].us;
    std::printf("     host us per 24-frame block (best of %d x %.0f s; checksum %g):\n", runs, seconds,
                sink);
    double worst = 0;
    for (const Case &c : cases) {
        const double ntInit = 19.0 * c.us / init, ntFog = 27.0 * c.us / fogUs;
        // Judged on the Fog anchor: the Init anchor overstates the reverb (it predicts Fog at
        // about 30 %, the device measured 27 %, b14). The Init figure stays in the report.
        worst = std::fmax(worst, ntFog);
        std::printf("       %-44s %7.3f us  ESTIMATE NT %.1f %% (Init anchor 19 %%) / %.1f %% (Fog "
                    "anchor 27 %%)%s\n",
                    c.name, c.us, ntInit, ntFog,
                    std::fmax(ntInit, ntFog) > 35 ? "  <-- above 35 %" : "");
    }
    std::printf("     grains add: Init +%.1f %%, Cloud +%.1f %% (Mist 100), +%.1f %% (Mist worst), "
                "+%.1f %% (Shine), +%.1f %% (Pulse) of the host time\n",
                100 * (cases[1].us / init - 1), 100 * (cases[4].us / cases[3].us - 1),
                100 * (cases[5].us / cases[3].us - 1), 100 * (cases[6].us / cases[3].us - 1),
                100 * (cases[7].us / cases[3].us - 1));
    if (soak)
        EXPECT(worst <= 35.0);
    else
        std::printf("     (sanitizer build: the estimate is only judged in --soak at -O2)\n");
    verdict("CPU estimate with grains within the 35 % budget (judged in the -O2 build)");
}

// =================================================================================================
// G13 (b18): the three grain sounds Cloud, Shimmer and Stutter recalled through SOUND (the fake
// NT_setParameterFromAudio). The grain columns are typed in again from the b18 brief (Cloud
// Feedback 85 -> 80, Shimmer 70 -> 65). For each sound and each start (Init, Fog) on a sustained
// chord: the recall runs at most 6 blocks once the 150 ms rest is over, all 39 values land, the
// output stays finite, <= 5 V (-0.3 dBFS) and denormal-free, and the largest sample step after the
// switch stays under the T5 bar of test_step6 (2 x the larger steady step + 0.011 V); also back to
// Init. Then the CPU estimate per sound (G12 anchors) and, with --soak, the listening files
// Tests/out/sound_<name>_b19.wav (16 s of dub stabs, 14 s tail).
static const int kGrainSoundIds[3] = {3, 4, 5};
static const int kGrainSoundCols[3][9] = {
    // GRAIN MODE PITCH SIZE SPRAY DENS REV FEED EVG
    {50, 0, 3, 75, 60, 70, 20, 15, 1}, // Cloud: Mist
    {45, 1, 6, 60, 15, 50, 0, 35, 1},  // Shimmer: Shine +12
    {85, 2, 3, 30, 50, 90, 30, 0, 1}}; // Stutter: Pulse (b19: GRAIN 55 -> 85, density 60 -> 90)
static const int kGrainSoundFb[3] = {80, 65, 40};
static const int kGrainParams[9] = {pGrain,        pGrainMode,    pGrainPitch,
                                    pGrainSize,    pGrainSpray,   pGrainDensity,
                                    pGrainReverse, pGrainFeed,    pEvolveGrains};
static Algorithm &alg(Unit &u) {
    return *static_cast<Algorithm *>(u.a);
}
// Values a recall of `sound` must have left: the table in the source (checked against the design
// in test_step6 T10) and, for the grain sounds, the typed-in grain columns and Feedback.
static int recallMissing(Unit &u, int sound) {
    int n = 0;
    for (int k = 0; k < kSoundParams; ++k)
        n += u.v[soundParams[k]] != soundValue(sound, k);
    for (int g = 0; g < 3; ++g)
        if (kGrainSoundIds[g] == sound) {
            for (int j = 0; j < 9; ++j)
                n += u.v[kGrainParams[j]] != kGrainSoundCols[g][j];
            n += u.v[pFeedback] != kGrainSoundFb[g];
        }
    return n;
}
struct SwitchRun {
    float steadyBefore = 0, jump = 0, peak = 0;
    long bad = 0, tiny = 0, faults = 0, writes = 0, recallBlocks = 0, writeBlocks = 0;
    long restBlocks = 0;
    int missing = 0, maxPerBlock = 0;
    bool grainRan = false;
};
// `from` recalled at 0.6 s, `to` at `settle` s; measured over the 3 s after the change.
static SwitchRun switchRun(int from, int to, double settle) {
    SwitchRun out;
    Unit u;
    u.attach(5);
    u.source = kChord;
    const long b = kSr / 24, recallAt = (long)(.6 * b), changeAt = (long)(settle * b),
               end = changeAt + 3 * b;
    float pl = 0, pr = 0;
    long recallStart = -1, recallEnd = -1, firstWrite = -1, lastWrite = -1;
    size_t from0 = 0;
    for (long k = 0; k < end; ++k) {
        if (k == recallAt)
            u.v[pSound] = (int16_t)from;
        if (k == changeAt) {
            CHECK(recallMissing(u, from) == 0);
            u.v[pSound] = (int16_t)to;
            from0 = u.host.calls.size();
        }
        u.block();
        const Algorithm &a = alg(u);
        if (k >= changeAt) {
            if (a.recall >= 0 && recallStart < 0)
                recallStart = k;
            // The block in which the cursor ran out (recall back to -1) still counts.
            if (recallStart >= 0 && recallEnd < 0 && a.recall < 0)
                recallEnd = k;
            const int c = u.host.callsInBlock(u.host.block);
            out.maxPerBlock = std::max(out.maxPerBlock, c);
            if (c && firstWrite < 0)
                firstWrite = k;
            if (c)
                lastWrite = k;
            out.grainRan = out.grainRan || u.e().grainWork;
        }
        for (int i = 0; i < u.frames; ++i) {
            const float st = fmaxf(fabsf(u.outL[i] - pl), fabsf(u.outR[i] - pr));
            pl = u.outL[i], pr = u.outR[i];
            if (k >= changeAt - (long)(.45 * settle * b) && k < changeAt)
                out.steadyBefore = fmaxf(out.steadyBefore, st);
            if (k >= changeAt)
                out.jump = fmaxf(out.jump, st);
        }
    }
    // A recall that started at once (the first block after a change already counts towards the
    // rest) and ended: blocks from the first write to the end of the recall.
    out.writeBlocks = firstWrite >= 0 ? lastWrite - firstWrite + 1 : 0;
    out.recallBlocks = recallStart >= 0 && recallEnd >= 0
                           ? recallEnd - recallStart + 1
                           : (recallStart < 0 && firstWrite >= 0 ? out.writeBlocks : 999);
    out.restBlocks = recallStart >= 0 ? recallStart - changeAt : -1;
    out.writes = (long)(u.host.calls.size() - from0);
    out.peak = u.peak, out.bad = u.bad, out.tiny = u.tiny, out.faults = u.host.faults;
    out.missing = recallMissing(u, to);
    return out;
}
static float clickBar(float a, float b) {
    return 2.f * fmaxf(a, b) + .011f;
}
static void soundListening(int sound) {
    Unit u;
    u.attach(5);
    u.source = kSilence;
    u.run(u.blocksFor(.6));
    u.v[pSound] = (int16_t)sound;
    u.run(u.blocksFor(.4)); // rest 150 ms + 5 blocks of writes
    CHECK(recallMissing(u, sound) == 0);
    u.source = kDub;
    u.pos = 0; // the stabs start now
    std::vector<float> lr;
    lr.reserve((size_t)kSr * 60 + 64);
    u.runSeconds(30.0, &lr);
    Stats s = stats(lr);
    EXPECT(s.badN == 0 && s.peak <= 5.0 && s.tinyN == 0 && u.e().grainWork);
    char name[64], what[128];
    std::snprintf(name, sizeof name, "sound_%s_b19", soundNames[sound]);
    std::snprintf(what, sizeof what, "SOUND %s (b19, grains at half rate): 16 s dub stabs, 14 s tail",
                  soundNames[sound]);
    writeWav(name, lr, what, 16.25);
}
static void grainSoundTest() {
    begin("G13");
    const double settle = soak ? 12 : 6;
    // Steady step of each grain sound on its own (recalled at 0.6 s, measured before `settle`),
    // and of Init / Fog: the runs into Init give Init's, Fog -> x give Fog's.
    float steadyInit = 0, steadyFog = 0, steadyOf[3] = {};
    struct Row {
        std::string name;
        SwitchRun r;
        float bar;
    };
    std::vector<Row> rows;
    for (int g = 0; g < 3; ++g) {
        const int s = kGrainSoundIds[g];
        SwitchRun a = switchRun(7, s, settle);   // Init -> sound
        SwitchRun f = switchRun(0, s, settle);   // Fog -> sound
        SwitchRun back = switchRun(s, 7, settle); // sound -> Init
        steadyInit = fmaxf(steadyInit, a.steadyBefore);
        steadyFog = fmaxf(steadyFog, f.steadyBefore);
        steadyOf[g] = back.steadyBefore;
        rows.push_back({std::string("Init -> ") + soundNames[s], a, 0});
        rows.push_back({std::string("Fog -> ") + soundNames[s], f, 0});
        rows.push_back({std::string(soundNames[s]) + " -> Init", back, 0});
    }
    for (int g = 0; g < 3; ++g) {
        rows[3 * g].bar = clickBar(steadyInit, steadyOf[g]);
        rows[3 * g + 1].bar = clickBar(steadyFog, steadyOf[g]);
        rows[3 * g + 2].bar = clickBar(steadyOf[g], steadyInit);
    }
    std::printf("     steady step (V, sustained chord): Init %.4f, Fog %.4f, Cloud %.4f, Shimmer "
                "%.4f, Stutter %.4f\n",
                steadyInit, steadyFog, steadyOf[0], steadyOf[1], steadyOf[2]);
    EXPECT(steadyOf[0] <= .25f && steadyOf[1] <= .25f && steadyOf[2] <= .25f);
    for (const Row &x : rows) {
        const SwitchRun &r = x.r;
        const bool intoGrain = x.name.find(" -> Init") == std::string::npos;
        const bool ok = r.recallBlocks <= 6 && r.writeBlocks <= 6 && r.maxPerBlock <= 8 &&
                        r.missing == 0 && r.bad == 0 && r.tiny == 0 && r.peak <= 5.f &&
                        r.faults == 0 && r.jump <= x.bar && (!intoGrain || r.grainRan);
        EXPECT(r.recallBlocks <= 6 && r.writeBlocks <= 6 && r.maxPerBlock <= 8);
        EXPECT(r.missing == 0 && r.faults == 0);
        EXPECT(r.bad == 0 && r.tiny == 0 && r.peak <= 5.f);
        EXPECT(r.jump <= x.bar);
        EXPECT(!intoGrain || r.grainRan);
        std::printf("     %-18s rest %ld blocks, recall %ld blocks (writes in %ld, max %d per "
                    "block, %ld writes), values off %d; peak %.2f V (%.2f dBFS), NaN/over %ld, "
                    "denormal %ld; jump %.4f V, bar %.4f V%s\n",
                    x.name.c_str(), r.restBlocks, r.recallBlocks, r.writeBlocks, r.maxPerBlock,
                    r.writes, r.missing, r.peak, dB(r.peak / kFs), r.bad, r.tiny, r.jump, x.bar,
                    ok ? "" : "  <-- FAIL");
    }
    // CPU per sound, scaled as in G12 (Init 19 %, Fog 27 % on the device).
    double sink = 0;
    const int runs = 5;
    const double seconds = soak ? 20 : 3;
    auto best = [&](int sound) {
        double us = 1e9;
        for (int r = 0; r < runs; ++r)
            us = std::fmin(us, timeBlocks([sound](Unit &u) {
                               if (sound >= 0)
                                   u.v[pSound] = (int16_t)sound;
                           },
                                          seconds, &sink));
        return us;
    };
    const double init = best(-1), fog = best(0);
    double worst = 0;
    for (int g = 0; g < 3; ++g) {
        const double us = best(kGrainSoundIds[g]);
        const double a = 19.0 * us / init, b = 27.0 * us / fog;
        worst = std::fmax(worst, b); // Fog anchor, as in G12
        std::printf("     CPU %-8s %7.3f us per 24-frame block (Init %.3f, Fog %.3f): ESTIMATE NT "
                    "%.1f %% (Init anchor) / %.1f %% (Fog anchor)%s\n",
                    soundNames[kGrainSoundIds[g]], us, init, fog, a, b,
                    std::fmax(a, b) > 35 ? "  <-- above 35 %" : "");
    }
    if (soak) {
        EXPECT(worst <= 35.0);
        for (int g = 0; g < 3; ++g)
            soundListening(kGrainSoundIds[g]);
    } else {
        std::printf("     (sanitizer build: the CPU estimate is only judged in --soak at -O2; WAVs "
                    "only with --soak; checksum %g)\n",
                    sink);
    }
    verdict("Cloud / Shimmer / Stutter recalled through SOUND: <= 6 blocks, all 39 values as "
            "designed, finite and <= 5 V, no click at the switch (T5 bar), CPU estimate");
}

// =================================================================================================
// G14 (b18): the grain display. The tag MIST / SHINE / PULSE (x 222, tiny) is drawn exactly while
// Engine::grainLevel() > 0, with the current mode's word; sparkles (kNT_line with x0 == x1 and
// y0 == y1) only in the middle area x 0..215, y 12..50, colours 0..15, none with GRAIN 0; Shine
// pitched up only in the upper half (y < 31), pitched down only in the lower half (y > 31); the
// picture stands still while frozen.
struct Screen {
    std::vector<fake::Shape> sparkles, all;
    std::string tag;
    int tagColour = -1, tags = 0;
};
static Screen drawUnit(Unit &u) {
    fake::clearScreen();
    Screen s;
    s.tags = u.fac->draw(u.a) ? 0 : -100;
    for (const fake::Shape &q : fake::shapes) {
        s.all.push_back(q);
        if (q.shape == kNT_line && q.x0 == q.x1 && q.y0 == q.y1)
            s.sparkles.push_back(q);
    }
    for (const fake::Text &t : fake::drawn)
        if (t.x == 222 && t.y >= 18 && t.y <= 50 &&
            (t.s == "MIST" || t.s == "SHINE" || t.s == "PULSE"))
            s.tag = t.s, s.tagColour = t.colour, ++s.tags;
    return s;
}
static bool sameShapes(const std::vector<fake::Shape> &a, const std::vector<fake::Shape> &b) {
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::memcmp(&a[i], &b[i], sizeof a[i]) != 0)
            return false;
    return true;
}
static void displayTest() {
    begin("G14");
    static const char *const words[3] = {"MIST", "SHINE", "PULSE"};
    long draws = 0, tagWrong = 0, wordWrong = 0, colourWrong = 0, outside = 0, halfWrong = 0;
    long sparklesSeen = 0, sparklesAtZero = 0, shineUp = 0, shineDown = 0;
    // (a) scripted: Init, GRAIN 100 per mode, GRAIN back to 0 (the tag stays while the level
    // fades and goes once it is 0), and Shine at +12 / -12 / 0.
    auto judge = [&](Unit &u, const Screen &s) {
        ++draws;
        const bool on = u.e().grainLevel() > 0.f;
        tagWrong += (s.tags == 1) != on || s.tags > 1 || s.tags < 0;
        if (on && s.tags == 1)
            wordWrong += s.tag != words[limitInt(u.v[pGrainMode], 0, 2)];
        if (s.tags == 1)
            colourWrong += s.tagColour < 5 || s.tagColour > 15;
        const bool shine = u.v[pGrainMode] == 1;
        const int pitch = u.v[pGrainPitch] - 3;
        for (const fake::Shape &q : s.sparkles) {
            ++sparklesSeen;
            outside += q.x0 < 0 || q.x0 > 215 || q.y0 < 12 || q.y0 > 50 || q.colour < 0 ||
                       q.colour > 15;
            if (shine && pitch > 0)
                halfWrong += q.y0 >= 31, ++shineUp;
            if (shine && pitch < 0)
                halfWrong += q.y0 <= 31, ++shineDown;
        }
    };
    long tagOffAfter = -1; // blocks from GRAIN 0 until the tag went
    {
        Unit u;
        u.attach(5);
        u.source = kChord;
        u.v[pFeedback] = 70, u.v[pDub] = 60;
        for (int k = 0; k < 2000; ++k) { // 1 s, GRAIN 0: neither tag nor sparkle
            u.block();
            if (k % 50 == 0) {
                Screen s = drawUnit(u);
                judge(u, s);
                sparklesAtZero += (long)s.sparkles.size();
            }
        }
        for (int m = 0; m < 3; ++m) {
            u.v[pGrainMode] = (int16_t)m;
            u.v[pGrain] = 100;
            for (int k = 0; k < 6000; ++k) {
                u.block();
                if (k % 25 == 0)
                    judge(u, drawUnit(u));
            }
            u.v[pGrain] = 0;
            long off = -1;
            for (int k = 0; k < 6000; ++k) {
                u.block();
                Screen s = drawUnit(u);
                judge(u, s);
                if (off < 0 && s.tags == 0)
                    off = k;
            }
            tagOffAfter = std::max(tagOffAfter, off < 0 ? 99999L : off);
        }
        // Shine at +12, -12, +5, -5, 0 with GRAIN 100.
        u.v[pGrainMode] = 1, u.v[pGrain] = 100;
        for (int pitch : {6, 0, 4, 2, 3}) {
            u.v[pGrainPitch] = (int16_t)pitch;
            for (int k = 0; k < 4000; ++k) {
                u.block();
                if (k % 20 == 0)
                    judge(u, drawUnit(u));
            }
        }
    }
    // (b) random states: modes, pitches, GRAIN, tempo, Freeze, SPACE, EVOLVE, draws in between.
    {
        Unit u;
        u.attach(5);
        Rng r(1404);
        u.source = kStab;
        const long n = u.blocksFor(soak ? 120 : 30);
        for (long k = 0; k < n; ++k) {
            if (k % 300 == 0) {
                u.v[pGrain] = (int16_t)(r.range(0, 2) ? r.range(0, 100) : 0);
                u.v[pGrainMode] = (int16_t)r.range(0, 2);
                u.v[pGrainPitch] = (int16_t)r.range(0, 6);
                u.v[pGrainFeed] = (int16_t)r.range(0, 100);
                u.v[pGrainDensity] = (int16_t)r.range(0, 100);
                u.v[pFreeze] = r.range(0, 5) == 0;
                u.v[pSpace] = (int16_t)(r.range(0, 1) ? 0 : 35);
                u.v[pEvolve] = (int16_t)(r.range(0, 1) ? 0 : 100);
                u.v[pBpm] = (int16_t)r.range(parameters[pBpm].min, parameters[pBpm].max);
                if (k % 1200 == 0)
                    u.source = (Source)r.range(0, kSources - 1);
            }
            u.block();
            if (k % 7 == 0)
                judge(u, drawUnit(u));
        }
        EXPECT(u.bad == 0 && u.host.faults == 0 && u.guardsIntact());
    }
    // (c) Freeze: the picture (every shape) stands still for 3 s, then moves again after release.
    bool frozenStill = false, movesAgain = false, frozenHadSparkles = false;
    {
        Unit u;
        u.attach(5);
        u.source = kChord;
        u.v[pFeedback] = 70, u.v[pDub] = 60, u.v[pGrain] = 100, u.v[pGrainMode] = 1;
        u.v[pGrainPitch] = 6;
        u.runSeconds(4.0);
        u.v[pFreeze] = 1;
        u.runSeconds(.2);
        CHECK(u.e().frozen());
        Screen s0 = drawUnit(u);
        frozenHadSparkles = !s0.sparkles.empty();
        frozenStill = true;
        for (int k = 0; k < 30; ++k) {
            u.runSeconds(.1);
            Screen s = drawUnit(u);
            judge(u, s);
            frozenStill = frozenStill && sameShapes(s.all, s0.all);
        }
        u.v[pFreeze] = 0;
        u.runSeconds(1.0);
        movesAgain = !sameShapes(drawUnit(u).all, s0.all);
    }
    EXPECT(tagWrong == 0 && wordWrong == 0 && colourWrong == 0);
    EXPECT(outside == 0 && halfWrong == 0 && sparklesAtZero == 0);
    EXPECT(sparklesSeen > 0 && shineUp > 0 && shineDown > 0);
    EXPECT(tagOffAfter >= 0 && tagOffAfter < 4000); // gone within 2 s
    EXPECT(frozenStill && frozenHadSparkles && movesAgain);
    std::printf("     %ld draws: tag wrong %ld (word %ld, colour %ld); %ld sparkles, outside the "
                "middle / colour %ld, Shine half rule broken %ld (up %ld, down %ld checked), "
                "with GRAIN 0 %ld; tag gone %ld blocks (%.0f ms) after GRAIN 0; frozen: picture "
                "still %s (sparkles %s), moves again after release %s\n",
                draws, tagWrong, wordWrong, colourWrong, sparklesSeen, outside, halfWrong, shineUp,
                shineDown, sparklesAtZero, tagOffAfter, tagOffAfter * 24 * 1000.0 / kSr,
                frozenStill ? "yes" : "NO", frozenHadSparkles ? "yes" : "none", movesAgain ? "yes" : "NO");
    verdict("grain tag only while grainLevel > 0, sparkles inside x 0..215 / y 12..50 with colours "
            "0..15, Shine up / down halves, the picture stands still while frozen");
}

// =================================================================================================
// Listening files (--soak): a dub chord stab, 16 s of stabs then 14 s of tail.
static void listeningFiles() {
    begin("WAV");
    struct File {
        const char *name, *what;
        std::function<void(Unit &)> setup;
    } files[] = {
        {"grain_off", "reference: Feedback 85, DUB 50, SPACE 35, no grains",
         [](Unit &) {}},
        {"grain_mist", "Mist GRAIN 100, spray 60, reverse 20, density 50, size 50",
         [](Unit &u) { u.v[pGrain] = 100, u.v[pGrainSpray] = 60, u.v[pGrainReverse] = 20; }},
        {"grain_shine12_feed", "Shine +12 GRAIN 60, feed 35, Feedback 65 (Shimmer-like)",
         [](Unit &u) {
             u.v[pGrain] = 60, u.v[pGrainMode] = 1, u.v[pGrainPitch] = 6, u.v[pGrainFeed] = 35;
             u.v[pFeedback] = 65;
         }},
        {"grain_pulse", "Pulse GRAIN 70, size 25 (1/16), spray 50, reverse 30, Feedback 55",
         [](Unit &u) {
             u.v[pGrain] = 70, u.v[pGrainMode] = 2, u.v[pGrainSize] = 25, u.v[pGrainSpray] = 50;
             u.v[pGrainReverse] = 30, u.v[pFeedback] = 55;
         }},
    };
    for (const File &f : files) {
        Unit u;
        u.source = kDub;
        u.v[pFeedback] = 85, u.v[pDub] = 50, u.v[pSpace] = 35;
        f.setup(u);
        std::vector<float> lr;
        u.runSeconds(30.0, &lr);
        if (std::strcmp(f.name, "grain_off") != 0)
            EXPECT(u.e().grainWork);
        Stats s = stats(lr);
        EXPECT(s.badN == 0 && s.peak <= 5.0 && s.tinyN == 0);
        writeWav(f.name, lr, f.what, 16.25);
    }
    verdict("listening files written (Tests/out/grain_*.wav)");
}
} // namespace tg

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    tg::soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    tg::makeChord(30.0);
    std::vector<std::string> only;
    for (int i = 1; i < argc; ++i)
        if (argv[i][0] == 'G' || std::strcmp(argv[i], "WAV") == 0)
            only.push_back(argv[i]);
    auto want = [&](const char *t) {
        return only.empty() || std::find(only.begin(), only.end(), t) != only.end();
    };
    auto t0 = std::chrono::steady_clock::now();
    if (want("G1")) tg::exactTest();
    if (want("G2")) tg::matrixTest();
    if (want("G3")) tg::clickTest();
    if (want("G4")) tg::rippleTest();
    if (want("G5")) tg::pitchTest();
    if (want("G6")) tg::runawayTest();
    if (want("G7")) tg::denormalTest();
    if (want("G8")) tg::boundsTest();
    if (want("G9")) tg::pulseTest();
    if (want("G10")) tg::presetTest();
    if (want("G12")) tg::cpuTest();
    if (want("G13")) tg::grainSoundTest();
    if (want("G14")) tg::displayTest();
    if (want("G15")) tg::halfRateTest();
    if (tg::soak && want("WAV")) tg::listeningFiles();
    auto t1 = std::chrono::steady_clock::now();
    const double s = std::chrono::duration<double>(t1 - t0).count();
    if (failures)
        std::printf("FAILED test_grains: %ld checks, %d failed (%.0f s)\n", checks, failures, s);
    else
        std::printf("PASS test_grains: %ld checks (%.0f s)\n", checks, s);
    return failures ? 1 : 0;
}
