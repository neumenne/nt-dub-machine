// Host tests for build b14/b15 (plan step 6): the built-in sounds on SOUND and the head switch of
// the delay (docs/design/step6-sounds.md). b15 (owner's decision after the b14 listening test):
// a Delay division change by hand head-switches too (Engine::crossfadeAllDivisionChanges = true).
//
// Through the real adapter (Source/main.cpp, firmware faked by Tests/nt_fake.h incl. the
// parameter setter) and at the engine / delay, against the frozen b13 engine AND delay
// (Tests/refb13). Build with -ffp-contract=off: T1 / T2 compare with b13 bit by bit.
//
// White box: the engine and the adapter state are read from the inside (fade counter, pending
// target, jump window, recall cursor). For that, `class` and `private` are redefined while the
// sources are included; nothing else changes (one translation unit, the same layout).
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2 (60 s
// exactness runs and storms, all 112 transitions at full length, the CPU estimate) and writes
// the listening files Tests/out/sound_*.wav and Tests/out/step6_*.wav.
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
#include <memory>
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
#include "refb13/DubDelay.cpp"
#include "refb13/Engine.cpp"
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

namespace st6 {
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

// ---- the design (docs/design/step6-sounds.md), typed in again from the document ---------------
// The 39 sound parameters in the order of the design table, and one row per sound. b18 (Beta
// 0.3, docs/design/step9-grains.md): the nine grain parameters appended; Fog, Deep Water, Tape
// Echo and Clean get the grain defaults, Cloud / Shimmer / Stutter grains, and Cloud Feedback
// 85 -> 80, Shimmer Feedback 70 -> 65 (the grains add energy). b19 (owner on the device):
// Stutter GRAIN 55 -> 85, Grain density 60 -> 90.
enum { kN = 39 };
static const int kDesignParams[kN] = {
    pRepeat,     pDrift,      pDub,         pChaos,      pMix,         pFeedback,
    pLowpass,    pHighpass,   pDivision,    pPing,       pWidth,       pDensity,
    pComplexity, pTone,       pFilterType,  pResonance,  pSaturation,  pSpace,
    pReverbDecay, pDamping,   pWash,        pEvolve,     pEvolveRate,  pEvolveTone,
    pEvolveFeedback, pEvolveSpace, pEvolveDrift, pEvolveWidth, pDuckDepth, pDuckRelease,
    pGrain,      pGrainMode,  pGrainPitch,  pGrainSize,  pGrainSpray,  pGrainDensity,
    pGrainReverse, pGrainFeed, pEvolveGrains};
static const char *const kDesignNames[8] = {"Fog",     "Deep Water", "Tape Echo", "Cloud",
                                            "Shimmer", "Stutter",    "Clean",     "Init"};
// Delay division: 0 1/16, 3 1/8, 4 1/8 dotted, 5 1/4, 6 1/4 dotted, 7 1/2. Filter type: 0 Soft,
// 1 LP, 2 BP, 3 HP. Evolve rate: 0 4, 1 8, 2 16, 3 32, 4 64 bars (Tape Echo and Clean: EVOLVE 0,
// rate left at the default 8 bars).
static const int kDesign[7][kN] = {
    // REP DRF DUB CHA MIX FB  LP    HP  DIV PP WID DEN CPX TONE FLT RES SAT SPC DEC DMP WSH EVO RT T F S D W DD  DR
    // then GRAIN, mode (0 Mist, 1 Shine, 2 Pulse), pitch (3 = 0, 6 = +12), size, spray, density,
    // reverse, feed, Evolve grains (b18)
    {0, 30, 60, 0, 45, 70, 4500, 100, 4, 1, 110, 1, 2, -35, 1, 10, 30, 45, 55, 60, 20, 50, 3, 1, 1, 1, 1, 1, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1},
    {0, 15, 55, 5, 40, 65, 3000, 250, 6, 1, 100, 1, 2, -10, 2, 45, 25, 35, 40, 60, 15, 60, 2, 1, 0, 0, 0, 0, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1},
    {0, 45, 50, 0, 40, 60, 4500, 120, 4, 0, 80, 1, 2, -20, 0, 0, 55, 20, 30, 70, 5, 0, 1, 1, 1, 1, 1, 1, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1},
    {0, 20, 60, 0, 60, 80, 4500, 80, 7, 1, 130, 1, 2, -25, 1, 0, 20, 60, 70, 70, 35, 50, 4, 1, 1, 1, 1, 1, 100, 200, 50, 0, 3, 75, 60, 70, 20, 15, 1},
    {0, 10, 50, 0, 50, 65, 6000, 300, 5, 1, 140, 1, 2, 15, 3, 20, 10, 50, 60, 40, 30, 40, 3, 1, 0, 1, 0, 1, 100, 80, 45, 1, 6, 60, 15, 50, 0, 35, 1},
    {60, 5, 45, 40, 45, 40, 4500, 300, 0, 1, 120, 2, 3, 0, 2, 30, 20, 15, 30, 60, 0, 40, 1, 1, 0, 0, 0, 1, 100, 80, 85, 2, 3, 30, 50, 90, 30, 0, 1},
    {0, 5, 40, 0, 30, 35, 8000, 80, 3, 1, 100, 1, 2, 10, 0, 0, 0, 15, 30, 60, 0, 0, 1, 1, 1, 1, 1, 1, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1}};
// What a recall of `sound` must leave in parameter p (k-th sound parameter). Init = defaults.
static int16_t want(int sound, int k) {
    return sound >= 0 && sound < 7 ? (int16_t)kDesign[sound][k] : parameters[kDesignParams[k]].def;
}
static bool isSoundParam(int p) {
    for (int k = 0; k < kN; ++k)
        if (kDesignParams[k] == p)
            return true;
    return false;
}
static bool isRouting(int p) {
    return (p >= pInL && p <= pResetCv) || p == pThrowCv || p == pDuckCv || p == pFreezeCv;
}
// Write a sound's values straight into v[] (as a recall in one block would).
static void applySound(int16_t *v, int sound) {
    for (int k = 0; k < kN; ++k)
        v[kDesignParams[k]] = want(sound, k);
    v[pSound] = (int16_t)sound;
}
static std::string fileName(const char *s) {
    std::string r;
    for (; *s; ++s)
        r += *s == ' ' ? '_' : *s;
    return r;
}

// ---- test signals ------------------------------------------------------------------------------
// A minor 7 (A2 C3 E3 G3): sine plus a saw limited to six harmonics per note. Left A2 + C3, right
// E3 + G3 (as in test_step4.cpp / test_step5.cpp).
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
static float gate(long i, long period, long len, long offset = 0, float high = 5.f) {
    if (i < offset)
        return 0.f;
    return ((i - offset) % period) < len ? high : 0.f;
}
// kOnce: the chord for 2 s from `onceAt` (20 ms fades), then silence. kSpan: the chord from
// spanFrom to spanTo (20 ms fades), silence around it.
enum Source { kSilence, kChord, kStab, kNoise, kDc, kClicks, kGated, kOnce, kSpan };

// ---- one plug-in instance with its host, three CV buses and the fake parameter setter ----------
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
    long pos = 0, blocks = 0;
    float outL[64], outR[64];
    // What the adapter read for each sample of the last block (for the reference engine).
    float inL[64], inR[64], clk[64], rst[64], th[64], du[64], fr[64];
    float peak = 0;
    long bad = 0, tiny = 0;
    Source source = kSilence;
    long onceAt = 0, spanFrom = 0, spanTo = 0;
    Rng noise{4711};
    Signal cv[3];
    Signal clock; // b15: replaces the fixed 125 BPM pulses on bus 3 when set
    fake::Instance host;
    bool attached = false;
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
        v[pClock] = 0; // no clock pulses into the engine unless a test routes them
        a->v = v;
        buses.assign((size_t)kNT_lastBus * frames, 0.f);
    }
    ~Unit() {
        if (attached)
            fake::detach(&host);
    }
    // Register with the fake host: NT_algorithmIndex reports `index`, writes land after `delay`
    // blocks (0 = inside the call).
    void attach(int delay = 0, int32_t index = 5) {
        host.algorithm = a;
        host.v = v;
        host.table = parameters;
        host.numParameters = pCount;
        host.index = index;
        host.delay = delay;
        fake::attach(&host);
        attached = true;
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
        case kStab: { // the chord as a short stab on every beat at 120 BPM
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
        case kOnce:
            if (i >= onceAt && i < onceAt + 2L * kSr) {
                Stereo s = gatedChord(i - onceAt);
                l = s.l;
                r = s.r;
            }
            break;
        case kSpan:
            if (i >= spanFrom && i < spanTo) {
                float g = fminf(1.f, fminf((i - spanFrom) / (.02f * kSr), (spanTo - i) / (.02f * kSr)));
                l = g * chordL[(size_t)i % chordL.size()];
                r = g * chordR[(size_t)i % chordR.size()];
            }
            break;
        default:
            break;
        }
    }
    float route(int p, int i) const {
        int b = v[p];
        return b > 0 && b <= kNT_lastBus ? buses[(size_t)(b - 1) * frames + i] : 0.f;
    }
    void block() {
        if (attached)
            host.beginBlock();
        std::fill(buses.begin(), buses.end(), 0.f);
        for (int i = 0; i < frames; ++i) {
            input(pos + i, buses[(size_t)i], buses[(size_t)frames + i]);
            buses[(size_t)2 * frames + i] =
                clock ? clock(pos + i) : (((pos + i) % 5760) < 240 ? 5.f : 0.f); // 125 BPM, 4 PPQN
            for (int k = 0; k < 3; ++k)
                if (cv[k])
                    buses[(size_t)(4 + k) * frames + i] = cv[k](pos + i);
        }
        for (int i = 0; i < frames; ++i) {
            inL[i] = route(pInL, i), inR[i] = route(pInR, i), clk[i] = route(pClock, i);
            rst[i] = route(pResetCv, i), th[i] = route(pThrowCv, i), du[i] = route(pDuckCv, i);
            fr[i] = route(pFreezeCv, i);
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
        ++blocks;
    }
    void run(long n) {
        for (long k = 0; k < n; ++k)
            block();
    }
    long blocksFor(double s) const {
        return (long)std::ceil(s * kSr / frames);
    }
    // The text drawn at (x, y): found, string, colour, alignment.
    bool textAt(int x, int y, std::string &s, int &colour, int *align = nullptr) {
        bool found = false;
        for (const fake::Text &t : fake::drawn)
            if (t.x == x && t.y == y) {
                CHECK(!found);
                found = true;
                s = t.s;
                colour = t.colour;
                if (align)
                    *align = t.align;
            }
        return found;
    }
    std::string firstLine() {
        fake::drawn.clear();
        fac->draw(a);
        std::string s;
        int colour;
        // b16 (step 7): the sound name at the very top left (x 0, y 8), full brightness.
        return textAt(0, 8, s, colour) ? s : std::string("<none>");
    }
    long subnormalsInMemory() const {
        long t = 0;
        for (size_t i = 0; i + 64 < dram.size(); ++i)
            t += subnormal(dram[i]);
        return t;
    }
    // Writes into v[] that a recall of `sound` must have left (0 = all there).
    int missing(int sound) const {
        int n = 0;
        for (int k = 0; k < kN; ++k)
            n += v[kDesignParams[k]] != want(sound, k);
        return n;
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
    Stereo step(Stereo in, float clk = 0, float rst = 0, float th = 0, float du = 0, float fr = 0) {
        if (n % frames == 0)
            e.prepare();
        ++n;
        return e.process(in, clk, rst, th, du, fr);
    }
};
typedef Rig<dub::Engine> Rig14;
typedef Rig<refb13::Engine> Rig13;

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
struct Window {
    float step = 0;
    long at = -1, n = 0;
    void feed(const Track &t) {
        if (t.step > step) {
            step = t.step;
            at = n;
        }
        ++n;
    }
};
// The bar of test_b10 B4: a jump of smoothed controls is a cross-fade between two steady sounds;
// the larger steady slope is allowed twice, plus 0.011 V for the fade itself.
static float clickBar(float steadyA, float steadyB) {
    return 2.f * fmaxf(steadyA, steadyB) + .011f;
}
// Broadband energy above 8 kHz: 4th-order Butterworth high-pass (two RBJ biquads) per channel,
// squared and summed over both channels.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void highpass(double f, double q) {
        double w = 2 * kPi * f / kSr, c = std::cos(w), s = std::sin(w), al = s / (2 * q),
               a0 = 1 + al;
        b0 = (1 + c) / 2 / a0, b1 = -(1 + c) / a0, b2 = b0, a1 = -2 * c / a0, a2 = (1 - al) / a0;
    }
    double run(double x) {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
struct HighBand {
    Biquad l1, l2, r1, r2;
    HighBand() {
        l1.highpass(8000, .5411961);
        l2.highpass(8000, 1.3065630);
        r1 = l1;
        r2 = l2;
    }
    double feed(float l, float r) {
        double a = l2.run(l1.run(l)), b = r2.run(r1.run(r));
        return a * a + b * b;
    }
};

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
    to.throwOn = c.throwOn, to.duckDepth = c.duckDepth, to.duckRelease = c.duckRelease;
}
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
    c.throwOn = r.range(0, 3) == 0;
    c.duckDepth = r.range(0, 100) * .01f;
    c.duckRelease = r.range(80, 300) * .001f;
}
// Every knob of the plug-in but SOUND and the routing, to a random value in its range.
static void randomKnobs(int16_t *v, Rng &r) {
    for (int p = 0; p < pCount; ++p) {
        // b17: the grain parameters (appended last) stay at their defaults: a b13 preset has none,
        // and the grains have their own suite (test_grains.cpp).
        if (p == pSound || isRouting(p) || p == pClockSource || p >= pGrain)
            continue;
        int lo = parameters[p].min, hi = parameters[p].max;
        if (p == pClear || p == pReset)
            v[p] = r.range(0, 30) == 0;
        else if (p == pRun)
            v[p] = r.range(0, 28) != 0;
        else if (p == pFreeze)
            v[p] = r.range(0, 22) == 0;
        else
            v[p] = (int16_t)r.range(lo, hi);
    }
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
// T1: SOUND 7 never moved: the adapter is b13 bit for bit, and the host gets no write.
struct Exactness {
    float worst = 0;
    long differing = 0, first = -1;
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
struct ExactCase {
    const char *name;
    int16_t v[pCount];
    double seconds;
    Source src;
    int cv;            // 1: Throw / Duck / Freeze CVs routed and active
    uint32_t moveSeed; // != 0: every knob but SOUND and the routing moves every 200 ms
};
static Exactness adapterExact(const ExactCase &c, long *writes, float *peak) {
    Unit u;
    u.attach(0);
    u.source = c.src;
    for (int i = 0; i < pCount; ++i)
        u.v[i] = c.v[i];
    if (c.cv) {
        u.wire();
        u.cv[0] = [](long i) { return gate(i, 3 * kSr, kSr / 5, kSr); };
        u.cv[1] = [](long i) { return gate(i, kSr / 2, kSr / 100, kSr / 3); };
        u.cv[2] = [](long i) { return gate(i, 7 * kSr, kSr, 4 * kSr); };
    }
    std::vector<float> mem((size_t)(8 + 6) * kSr * 2, 0.f),
        rev(dub::PlateReverb::floatsNeeded((float)kSr), 0.f);
    refb13::Engine ref;
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    u.e().crossfadeAllDivisionChanges = false;
    b18Throw(u.e()); // b19 made THROW stronger; the frozen b13 engine has the b12..b18 tuning
    ref.init(mem.data(), 8u * kSr, 6u * kSr, (float)kSr, rev.data());
    Rng r(c.moveSeed);
    Exactness x;
    const long before = fake::totalCalls;
    for (long k = 0; k < u.blocksFor(c.seconds); ++k) {
        if (c.moveSeed && k % 400 == 399)
            randomKnobs(u.v, r);
        long at = u.pos;
        u.block();
        copyControls(ref.c, u.e().c);
        ref.prepare();
        for (int i = 0; i < 24; ++i)
            x.feed(ref.process({u.inL[i], u.inR[i]}, u.clk[i], u.rst[i], u.th[i], u.du[i], u.fr[i]),
                   Stereo(u.outL[i], u.outR[i]), at + i);
        CHECK(!u.e().c.divisionJump); // never inside a jump window
    }
    *writes = fake::totalCalls - before;
    *peak = u.peak;
    EXPECT(u.guardsIntact() && u.bad == 0 && u.tiny == 0);
    return x;
}
static void bypassTest() {
    begin("T1");
    std::vector<ExactCase> cases;
    ExactCase c;
    auto reset = [&](const char *name) {
        c.name = name;
        for (int i = 0; i < pCount; ++i)
            c.v[i] = parameters[i].def;
        c.v[pClock] = 0;
        c.seconds = soak ? 60 : 15;
        c.src = kChord;
        c.cv = 0;
        c.moveSeed = 0;
    };
    reset("all defaults (SOUND 7), chord");
    cases.push_back(c);
    reset("SPACE 35, EVOLVE 100, Feedback 110");
    c.v[pSpace] = 35, c.v[pEvolve] = 100, c.v[pFeedback] = 110;
    cases.push_back(c);
    reset("THROW / Duck / Freeze CVs active, Duck 100/80");
    c.cv = 1, c.v[pSpace] = 35, c.src = kStab;
    cases.push_back(c);
    reset("owner's setting, gated chord, Wash 30");
    ownerSetting(c.v);
    c.v[pClock] = 0, c.v[pWash] = 30, c.src = kGated;
    cases.push_back(c);
    reset("loop recorded, REPEAT 60, CHAOS 50, EVOLVE 60");
    c.v[pRepeat] = 60, c.v[pChaos] = 50, c.v[pEvolve] = 60, c.v[pSpace] = 20, c.v[pRecord] = 1;
    cases.push_back(c);
    reset("external clock 125 BPM on bus 3, 4 PPQN");
    c.v[pClockSource] = 1, c.v[pClock] = 3, c.v[pSpace] = 35, c.v[pEvolve] = 50;
    cases.push_back(c);
    reset("b13 preset, every knob random, moved every 200 ms (Delay division incl.)");
    c.moveSeed = 77, c.src = kNoise;
    {
        Rng r(76);
        randomKnobs(c.v, r);
    }
    cases.push_back(c);
    reset("as before, other seed, chord, CVs active");
    c.moveSeed = 78, c.cv = 1;
    cases.push_back(c);
    for (const ExactCase &k : cases) {
        long writes = 0;
        float peak = 0;
        Exactness x = adapterExact(k, &writes, &peak);
        EXPECT(x.differing == 0 && writes == 0 && peak > .05f);
        std::printf("     %-66s %4.0f s: max difference %g V, %ld samples differ (first %ld), host "
                    "writes %ld, peak %.2f V\n",
                    k.name, k.seconds, x.worst, x.differing, x.first, writes, peak);
    }
    std::printf("     0.1.1 regression (test_step2 R1, frozen 0.1.1 DSP) and the b8/b10/b11 "
                "references run in their own suites of Tests/run.sh.\n");
    verdict("SOUND 7 never moved: adapter output bit-identical to the frozen b13 engine + delay "
            "(reverb, EVOLVE, THROW / ducker / freeze CVs, external clock, random knobs incl. "
            "Delay division); a b13 preset makes zero host writes");
}

// =================================================================================================
// T2: head switch off-path. DubDelay alone and the engine: no jump = b13 bit for bit.
static void delayExact(uint32_t seed, long samples, long *differing, float *worst, bool *memEqual) {
    const uint32_t cap = 6u * kSr;
    std::vector<float> ma((size_t)cap * 2 + 8, 0.f), mb((size_t)cap * 2 + 8, 0.f);
    dub::DubDelay a;
    refb13::DubDelay b;
    a.init(ma.data(), cap);
    b.init(mb.data(), cap);
    a.setFadeLength(2880);
    Rng r(seed);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    float target = 12000, fbk = .6f, ping = 1, drift = 0;
    *differing = 0;
    *worst = 0;
    for (long i = 0; i < samples; ++i) {
        if (i % 997 == 0) {
            float low = (float)r.range(200, 16000), high = (float)r.range(10, 2000),
                  tone = r.range(-100, 100) * .01f, res = r.range(0, 100) * .01f,
                  sat = r.range(0, 100) * .01f;
            int type = r.range(0, 3);
            a.configure(kSr, low, high, tone, type, res, sat);
            b.configure(kSr, low, high, tone, type, res, sat);
            // Delay time: anywhere, also out of the line, sometimes NaN (glides, as in b13).
            int pick = r.range(0, 9);
            target = pick == 0 ? nan : (pick == 1 ? 1e9f : (float)r.range(-100, (int)cap + 100));
            fbk = r.range(0, 9) == 0 ? nan : r.range(0, 115) * .01f;
            ping = r.range(0, 4) * .25f;
            drift = r.range(-30, 30) * .0005f;
        }
        if (i % 24 == 0) {
            a.hygiene();
            b.hygiene();
        }
        Stereo in(chordL[(size_t)i % chordL.size()] * 2.f + .3f * r.bipolar(),
                  chordR[(size_t)i % chordR.size()] * 2.f);
        if ((i / 48000) % 5 == 4)
            in = Stereo(); // stretches of silence (hygiene path)
        Stereo ya = a.process(in, target, fbk, ping, drift, .0010411f);
        Stereo yb = b.process(in, target, fbk, ping, drift, .0010411f);
        float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
        if (!(d == 0.f)) {
            ++*differing;
            *worst = fmaxf(*worst, std::isfinite(d) ? d : 1e30f);
        }
        CHECK(!a.switching());
    }
    *memEqual = std::memcmp(ma.data(), mb.data(), ma.size() * sizeof(float)) == 0;
}
static void engineExact(int sr, int seconds, uint32_t seed, long *differing, float *worst,
                        bool *memEqual, long *divisionChanges) {
    Rig13 a(sr);
    Rig14 b(sr);
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    b.e.crossfadeAllDivisionChanges = false;
    b18Throw(b.e); // b19 made THROW stronger; the frozen b13 engine has the b12..b18 tuning
    Rng controls(seed), sig(seed + 2), cvs(seed + 3);
    Exactness x;
    float th = 0, fr = 0, du = 0;
    *divisionChanges = 0;
    int lastDiv = a.e.c.division;
    for (long i = 0; i < (long)sr * seconds; ++i) {
        if (i % (24 * 100) == 0) {
            Rng copy = controls;
            automateAll(a.e.c, controls);
            automateAll(b.e.c, copy);
            b.e.c.divisionJump = false;
            *divisionChanges += a.e.c.division != lastDiv;
            lastDiv = a.e.c.division;
        }
        if (i % 97 == 0) {
            th = cvs.range(0, 3) ? 0.f : 5.f;
            fr = cvs.range(0, 5) ? 0.f : 5.f;
            du = cvs.range(0, 7) ? 0.f : 3.f;
        }
        float l = chordL[(size_t)i % chordL.size()] * 2.f + .5f * sig.bipolar(),
              r = chordR[(size_t)i % chordR.size()] * 2.f - .5f * sig.bipolar();
        float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
        float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
        Stereo ya = a.step({l, r}, clk, rst, th, du, fr), yb = b.step({l, r}, clk, rst, th, du, fr);
        x.feed(ya, yb, i);
        CHECK(!b.e.delay.switching());
    }
    *differing = x.differing;
    *worst = x.worst;
    *memEqual = std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0 &&
                std::memcmp(a.rev.data(), b.rev.data(), a.rev.size() * sizeof(float)) == 0;
}
// A hand change of the Delay division after a recall, once its 0.5 s window has passed. b15:
// a head switch (default crossfadeAllDivisionChanges = true); legacy = false: the b13 glide.
static void handChangeAfterWindow(bool legacy, bool *glided, long *fadeBlocks, float *maxPerBlock) {
    Unit u;
    if (legacy)
        u.e().crossfadeAllDivisionChanges = false;
    u.attach(0);
    u.source = kChord;
    u.run(u.blocksFor(.6));
    u.v[pSound] = 0; // Fog: 1/8 dotted
    u.run(u.blocksFor(.2) + 4);
    CHECK(u.v[pDivision] == 4 && u.e().c.divisionJump);
    u.run(u.blocksFor(.6)); // the window is over
    CHECK(!u.e().c.divisionJump);
    u.v[pDivision] = 9; // 1 bar, by hand
    *fadeBlocks = 0;
    *maxPerBlock = 0;
    float last = u.e().delay.delay;
    long moving = 0;
    for (long k = 0; k < u.blocksFor(.5); ++k) {
        u.block();
        *fadeBlocks += u.e().delay.switching();
        float d = u.e().delay.delay;
        if (!(u.e().delay.switching() && k == 0)) // the block of the jump itself
            *maxPerBlock = fmaxf(*maxPerBlock, fabsf(d - last));
        moving += fabsf(d - last) > 1.f;
        last = d;
    }
    // b13 glide: one-pole, 20 ms: at most 24 * (96000 - 18000) / 960 = 1950 samples per block.
    *glided = moving > 100 && *maxPerBlock < 2100.f && fabsf(u.e().delay.delay - 96000.f) < 200.f;
}
static void offPathTest() {
    begin("T2");
    {
        long differing;
        float worst;
        bool memEqual;
        const long n = (soak ? 120L : 20L) * kSr;
        delayExact(31, n, &differing, &worst, &memEqual);
        EXPECT(differing == 0 && memEqual);
        std::printf("     DubDelay b14 vs b13, no jumpTo: random filters / types / saturation every "
                    "21 ms, delay target anywhere incl. NaN and out of the line, feedback 0..1.15 "
                    "incl. NaN, drift, silence: %ld s, %ld samples differ (max %g V), line memory "
                    "%s\n",
                    n / kSr, differing, worst, memEqual ? "equal" : "DIFFERS");
    }
    for (int sr : {44100, 48000, 96000}) {
        long differing, changes;
        float worst;
        bool memEqual;
        const int s = soak ? 60 : 10;
        engineExact(sr, s, 401u + sr, &differing, &worst, &memEqual, &changes);
        EXPECT(differing == 0 && memEqual && changes > 10);
        std::printf("     engine b14 vs b13, every control automated every 50 ms (%ld Delay "
                    "division changes by hand, divisionJump false), THROW / duck / freeze CVs, "
                    "%d Hz, %d s: %ld samples differ (max %g V), memory %s\n",
                    changes, sr, s, differing, worst, memEqual ? "equal" : "DIFFERS");
    }
    bool glided;
    long fadeBlocks;
    float maxPerBlock;
    handChangeAfterWindow(true, &glided, &fadeBlocks, &maxPerBlock);
    EXPECT(glided && fadeBlocks == 0);
    std::printf("     legacy (crossfadeAllDivisionChanges false): hand change 1/8 dotted -> 1 bar "
                "0.6 s after a recall: head switch blocks %ld, glides (largest move %.0f samples per "
                "block, reaches 1 bar): %s\n",
                fadeBlocks, maxPerBlock, glided ? "yes" : "NO");
    handChangeAfterWindow(false, &glided, &fadeBlocks, &maxPerBlock);
    const bool switched = fadeBlocks >= 119 && fadeBlocks <= 121 && maxPerBlock < 1.f;
    EXPECT(switched);
    std::printf("     b15 default: the same hand change outside any window: head switch for %ld "
                "blocks (60 ms = 120), largest move of the delay time between blocks outside the "
                "jump %.2f samples: %s\n",
                fadeBlocks, maxPerBlock, switched ? "head switch, no glide" : "NOT A HEAD SWITCH");
    {
        Unit u;
        EXPECT(dub::Engine().crossfadeAllDivisionChanges && u.e().crossfadeAllDivisionChanges);
    }
    verdict("no division change: DubDelay and engine bit-identical to b13 (with the b15 switch off, "
            "also with hand changes); b15 default true: a hand change outside any window "
            "head-switches");
}

// =================================================================================================
// T3: the zip, now judged. Division changes with the head switch (a recall's 0.5 s window open)
// against the old glide (window closed) as the control.
enum { kMovable = 22 };
static const int movable[kMovable] = {pLoop,      pRepeat,     pDrift,   pDub,      pChaos,
                                      pMix,       pFeedback,   pLowpass, pHighpass, pPing,
                                      pWidth,     pDensity,    pComplexity, pSeed,  pTone,
                                      pFilterType, pResonance, pSaturation, pSpace, pReverbDecay,
                                      pDamping,   pWash};
// The audible base of test_b10 B4: the loop alone, echoes well up, BP with some resonance, a
// little reverb and wash.
static void baseSound(int16_t *v) {
    for (int i = 0; i < pCount; ++i)
        v[i] = parameters[i].def;
    v[pClock] = 0;
    v[pMix] = 100;
    v[pDub] = 60;
    v[pFeedback] = 70;
    v[pRepeat] = 0;
    v[pChaos] = 0;
    v[pDrift] = 0;
    v[pFilterType] = 2;
    v[pResonance] = 50;
    v[pSpace] = 40;
    v[pWash] = 30;
    v[pOutputMode] = 1;
}
struct ZipRun {
    float steady = 0, jump = 0, storm = 0, peak = 0;
    double hfSteadyMax = 0, hfSteadyMean = 0, hfAfter = 0, rate = 0, rateSteady = 0;
    long bad = 0, tiny = 0, fades = 0;
};
// As clickRun of test_b10 B4: starts in `first`, records the chord into a 1-bar loop, plays 12 s,
// then every differing parameter jumps to `second` and back three times, then a storm (every
// 1 ms / 10 ms / 120 ms). headSwitch: each jump opens the window a recall would open.
enum ZipMode { kWindow, kHand, kControl };
static const char *const zipModeName[3] = {"WINDOW", "HAND", "CONTROL"};
static ZipRun zipRun(const int16_t *first, const int16_t *second, int mode, const char *wav) {
    ZipRun out;
    Unit u;
    if (mode == kControl)
        u.e().crossfadeAllDivisionChanges = false; // the b13 glide
    u.source = kChord;
    for (int i = 0; i < pCount; ++i)
        if (i != pLoop)
            u.v[i] = first[i];
    Track track;
    HighBand hb;
    Window steady, jump[3], storm;
    std::vector<float> lr;
    const long b = kSr / 24;
    const long jumpAt[3] = {12 * b, 15 * b + 7, 18 * b + 131};
    const long stormAt = 21 * b + 400, end = 26 * b + 300;
    double hfWin = 0, hfSum = 0;
    int hfWins = 0;
    long hfN = 0;
    int target = 0;
    float lastDelay = u.e().delay.delay, lastJump = u.e().delay.jumpDelay;
    for (long k = 0; k < end; ++k) {
        if (k == 100)
            u.v[pRecord] = 1;
        if (k == 200)
            u.v[pRecord] = 0;
        if (k == 3 * b)
            u.v[pLoop] = first[pLoop];
        bool turn = false;
        for (int n = 0; n < 3; ++n)
            if (k == jumpAt[n])
                turn = true;
        if (k >= stormAt) {
            long s = k - stormAt;
            if (s < 500)
                turn = turn || s % 2 == 0;
            else if (s < 1500)
                turn = turn || s % 20 == 0;
            else if (s < 3900)
                turn = turn || s % 240 == 0;
        }
        if (turn) {
            target ^= 1;
            for (int i = 0; i < pCount; ++i)
                if (first[i] != second[i])
                    u.v[i] = target ? second[i] : first[i];
            if (mode == kWindow)
                u.a->jumpWindow = kSr / 2; // what a recall sets
        }
        u.block();
        out.fades += u.e().delay.switching() && u.e().delay.fadeLeft + 24 >= u.e().delay.fadeLen;
        // Read-head speed: change of the delay time per sample (block average), except in a
        // block in which the head switched (the jump itself is no sweep: the fade covers it).
        float d = u.e().delay.delay, jd = u.e().delay.jumpDelay;
        double rate = std::fabs((double)d - lastDelay) / 24.0;
        bool switched = jd != lastJump;
        lastDelay = d, lastJump = jd;
        for (int n = 0; n < 3; ++n)
            if (k >= jumpAt[n] && k < jumpAt[n] + b / 2 && !switched)
                out.rate = std::fmax(out.rate, rate);
        if (k >= 5 * b && k < 12 * b)
            out.rateSteady = std::fmax(out.rateSteady, rate);
        for (int i = 0; i < 24; ++i) {
            track.feed(u.outL[i], u.outR[i]);
            double h = hb.feed(u.outL[i], u.outR[i]);
            if (k >= 5 * b && k < 12 * b) {
                steady.feed(track);
                hfWin += h;
                if (++hfN == 4800) {
                    out.hfSteadyMax = std::fmax(out.hfSteadyMax, hfWin);
                    hfSum += hfWin;
                    ++hfWins;
                    hfWin = 0, hfN = 0;
                }
            }
            for (int n = 0; n < 3; ++n) {
                if (k >= jumpAt[n] && k < jumpAt[n] + 3 * b)
                    jump[n].feed(track);
            }
            if (k >= stormAt)
                storm.feed(track);
            if (wav && k >= 10 * b) {
                lr.push_back(u.outL[i]);
                lr.push_back(u.outR[i]);
            }
        }
    }
    out.hfSteadyMean = hfWins ? hfSum / hfWins : 0;
    CHECK(u.e().loop.size() == 96000 && u.guardsIntact());
    for (int n = 0; n < 3; ++n)
        out.jump = fmaxf(out.jump, jump[n].step);
    out.steady = steady.step;
    out.storm = storm.step;
    out.peak = u.peak;
    out.bad = u.bad;
    out.tiny = u.tiny;
    if (wav)
        writeWav(wav, lr, mode == kControl ? "CONTROL old glide: jumps at 2.0, 5.0 and 8.1 s, storm from 11.2 s"
                                           : (mode == kHand ? "head switch by hand (b15): jumps at 2.0, 5.0 and 8.1 s, storm from 11.2 s"
                                                            : "head switch in a recall window: jumps at 2.0, 5.0 and 8.1 s, storm from 11.2 s"));
    return out;
}
// The high band in the 100 ms after each of the three jumps, measured in a second pass (same
// instance history, deterministic) so the main loop stays readable.
static double hfAfterJumps(const int16_t *first, const int16_t *second, int mode) {
    Unit u;
    if (mode == kControl)
        u.e().crossfadeAllDivisionChanges = false;
    u.source = kChord;
    for (int i = 0; i < pCount; ++i)
        if (i != pLoop)
            u.v[i] = first[i];
    HighBand hb;
    const long b = kSr / 24;
    const long jumpAt[3] = {12 * b, 15 * b + 7, 18 * b + 131};
    double worst = 0, win = 0;
    int target = 0;
    for (long k = 0; k < 19 * b; ++k) {
        if (k == 100)
            u.v[pRecord] = 1;
        if (k == 200)
            u.v[pRecord] = 0;
        if (k == 3 * b)
            u.v[pLoop] = first[pLoop];
        for (int n = 0; n < 3; ++n)
            if (k == jumpAt[n]) {
                target ^= 1;
                for (int i = 0; i < pCount; ++i)
                    if (first[i] != second[i])
                        u.v[i] = target ? second[i] : first[i];
                if (mode == kWindow)
                    u.a->jumpWindow = kSr / 2;
                win = 0;
            }
        u.block();
        for (int i = 0; i < 24; ++i) {
            double h = hb.feed(u.outL[i], u.outR[i]);
            for (int n = 0; n < 3; ++n)
                if (k >= jumpAt[n] && k < jumpAt[n] + 200)
                    win += h;
        }
        for (int n = 0; n < 3; ++n)
            if (k == jumpAt[n] + 199)
                worst = std::fmax(worst, win);
    }
    return worst;
}
struct ZipCase {
    std::string name;
    int16_t a[pCount], b[pCount];
    const char *wav;
};
static ZipCase makeZip(const char *name, const char *wav = nullptr) {
    ZipCase c;
    c.name = name;
    c.wav = wav;
    baseSound(c.a);
    baseSound(c.b);
    return c;
}
static const double kRateBar = 5.8e-4; // 1 cent of read-head speed (2^(1/1200) - 1)
static int zipAbove = 0;
static void zipCase(const ZipCase &c, int mode) {
    const bool headSwitch = mode != kControl;
    std::string wav = c.wav ? std::string(c.wav) + (mode == kControl ? "_CONTROL_glide" : (mode == kHand ? "_hand" : "")) : "";
    ZipRun ab = zipRun(c.a, c.b, mode, (c.wav && soak) ? wav.c_str() : nullptr),
           ba = zipRun(c.b, c.a, mode, nullptr);
    double hfA = hfAfterJumps(c.a, c.b, mode), hfB = hfAfterJumps(c.b, c.a, mode);
    float bar = clickBar(ab.steady, ba.steady), steady = fmaxf(ab.steady, ba.steady);
    float jump = fmaxf(ab.jump, ba.jump), storm = fmaxf(ab.storm, ba.storm);
    double hfSteady = std::fmax(ab.hfSteadyMax, ba.hfSteadyMax), hf = std::fmax(hfA, hfB);
    double rate = std::fmax(ab.rate, ba.rate);
    // HF level of the 100 ms after the jump as a per-channel RMS in dBFS. Below -80 dBFS a burst
    // is inaudible, and the steady value (near zero) makes the 2x ratio unstable: there the
    // ratio is reported (DOUBT), not judged.
    const double hfDbfs = dB(std::sqrt(hf / (2.0 * 4800)) / kFs);
    const bool hfStrict = hf <= 2 * hfSteady;
    bool clickOk = jump <= bar && storm <= bar, hfOk = hfStrict || hfDbfs < -80.0,
         rateOk = rate <= kRateBar;
    bool ok = clickOk && hfOk && rateOk;
    std::printf("     %-8s %-36s | steady %.4f | jump %.4f (x%5.2f) | storm %.4f | bar %.4f | HF>8k "
                "100 ms after %.3g V^2s (%.0f dBFS) vs steady max %.3g (mean %.3g) x%.2f | read-head speed %.2g "
                "smp/smp (steady %.2g) | peak %.2f V | %s\n",
                zipModeName[mode], c.name.c_str(), steady, jump, jump / steady,
                storm, bar, hf / kSr, hfDbfs, hfSteady / kSr, std::fmax(ab.hfSteadyMean, ba.hfSteadyMean) / kSr,
                hf / (hfSteady > 0 ? hfSteady : 1e-30), rate, std::fmax(ab.rateSteady, ba.rateSteady),
                fmaxf(ab.peak, ba.peak),
                ok ? "ok" : (headSwitch ? "FAILS" : "fails the bar (expected for the control)"));
    EXPECT(ab.bad + ba.bad == 0 && ab.tiny + ba.tiny == 0);
    EXPECT(steady > .003f);
    if (headSwitch) {
        EXPECT(jump <= bar);
        EXPECT(storm <= bar);
        EXPECT(hfOk);
        EXPECT(rate <= kRateBar);
        if (!hfStrict)
            std::printf("     DOUBT T3: %s: high band after the switch x%.2f of the steady maximum, "
                        "but only %.0f dBFS (steady near silence above 8 kHz); judged by the -80 "
                        "dBFS floor, not by the 2x ratio.\n",
                        c.name.c_str(), hf / hfSteady, hfDbfs);
        EXPECT(ab.fades > 0);
    }
    zipAbove += !ok;
}
static void zipTest() {
    begin("T3");
    std::printf("     method: as test_b10 B4b (1-bar loop of the chord, echoes up, two instances "
                "started in A and in B). jump = largest single-sample step in the 3 s after each "
                "of 3 jumps; storm = jumps every 1 / 10 / 120 ms; bar = 2 x steady + 0.011 V. "
                "HF = energy above 8 kHz (4th-order Butterworth high-pass, both channels) in the "
                "100 ms after each jump, against the largest 100 ms window of seconds 5-12 "
                "(criterion <= 2x). Pitch sweep = speed of the read head (change of the delay "
                "time per sample, block average, the block of the switch itself excluded) in the "
                "0.5 s after each jump, criterion <= %.1e (1 cent). SWITCH: each jump opens the "
                "0.5 s window a recall opens (Algorithm::jumpWindow); CONTROL: the same jumps "
                "without it and with crossfadeAllDivisionChanges false (the b13 glide); HAND (b15): the same jumps by hand, no window, the default switch on.\n",
                kRateBar);
    std::vector<ZipCase> cases;
    ZipCase c = makeZip("1/16 <-> 1 bar (Soft, fb 70)", "step6_zip_16th_bar_soft");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeZip("1/16 <-> 1 bar (Soft, fb 110 hold)", "step6_zip_16th_bar_hold");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pFeedback] = c.b[pFeedback] = 110;
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeZip("1/16 <-> 1 bar (BP, fb 70)");
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeZip("1/8 <-> 1/8 dotted (Soft)", "step6_zip_8th_dotted");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pDivision] = 3, c.b[pDivision] = 4;
    cases.push_back(c);
    c = makeZip("all 23 at minimum <-> maximum");
    for (int k = 0; k < kMovable; ++k) {
        c.a[movable[k]] = parameters[movable[k]].min;
        c.b[movable[k]] = parameters[movable[k]].max;
    }
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeZip("Stutter <-> Cloud values (1/16 <-> 1/2)", "step6_zip_stutter_cloud");
    applySound(c.a, 5);
    applySound(c.b, 3);
    c.a[pSound] = c.b[pSound] = 7; // values only (no recall of their own)
    cases.push_back(c);
    zipAbove = 0;
    for (ZipCase &k : cases)
        zipCase(k, kWindow);
    int switchAbove = zipAbove;
    zipAbove = 0;
    for (ZipCase &k : cases)
        zipCase(k, kHand);
    int handAbove = zipAbove;
    zipAbove = 0;
    for (ZipCase &k : cases)
        zipCase(k, kControl);
    std::printf("     REPORT T3: head switch in a recall window %d of %zu cases fail a criterion; by "
                "hand (b15 default, no window) %d of %zu; control (b13 glide, switch off) %d of %zu "
                "fail (expected: most).\n",
                switchAbove, cases.size(), handAbove, cases.size(), zipAbove, cases.size());
    EXPECT(zipAbove >= 1); // the detector sees the zip of the old glide
    verdict("division changes in a recall's window and by hand (b15): no step above the bar, no "
            "high-band burst above 2x steady, no read-head sweep; the old glide (control) fails");
}

// =================================================================================================
// T4: hold. Feedback 110 with division jumps during and between fades, 60 s.
static void holdRun(int filterType, bool chordsKeepPlaying, const char *wav, bool byHand = false) {
    Unit u;
    baseSound(u.v);
    u.v[pFilterType] = (int16_t)filterType;
    u.v[pFeedback] = 110;
    u.v[pDivision] = 3;
    u.v[pSpace] = 0, u.v[pWash] = 0;
    u.source = chordsKeepPlaying ? kGated : kOnce;
    u.onceAt = kSr / 2;
    // (time in s, division): clusters inside a fade (+30 ms, +50 ms: pending, newest wins) and
    // between fades (+100 ms: the first fade is over).
    struct Move {
        double t;
        int div;
    } moves[] = {{10, 9},   {10.03, 0}, {10.05, 5}, {20, 7},  {20.1, 8},
                 {30, 0},   {40, 9},    {40.03, 3}, {50, 6},  {50.1, 2}};
    const double judged[] = {10, 20, 30, 40, 50};
    std::vector<double> ms((size_t)u.blocksFor(60.5), 0.0);
    std::vector<float> lr;
    long fades = 0, pendings = 0, maxFadeRun = 0, run = 0;
    float memMax = 0;
    long memBad = 0;
    for (long k = 0; k < (long)ms.size(); ++k) {
        double t = (double)u.pos / kSr;
        for (const Move &m : moves)
            if (t <= m.t && m.t < t + 24.0 / kSr) {
                u.v[pDivision] = (int16_t)m.div;
                if (!byHand)
                    u.a->jumpWindow = kSr / 2;
            }
        u.block();
        bool sw = u.e().delay.switching();
        fades += sw && u.e().delay.fadeLeft + 24 >= u.e().delay.fadeLen;
        pendings += u.e().delay.hasPending;
        run = sw ? run + 1 : 0;
        maxFadeRun = std::max(maxFadeRun, run);
        double s = 0;
        for (int i = 0; i < 24; ++i) {
            s += (double)u.outL[i] * u.outL[i] + (double)u.outR[i] * u.outR[i];
            if (wav && soak) {
                lr.push_back(u.outL[i]);
                lr.push_back(u.outR[i]);
            }
        }
        ms[(size_t)k] = s;
        if (k % 2000 == 0) {
            for (size_t i = 0; i < 2 * (size_t)u.e().delay.filled; ++i) {
                float x = u.e().delay.data[i];
                if (!std::isfinite(x))
                    ++memBad;
                else
                    memMax = fmaxf(memMax, fabsf(x));
            }
        }
    }
    auto rms = [&](double from, double to) {
        long a = (long)(from * kSr / 24), b = (long)(to * kSr / 24);
        double s = 0;
        for (long k = a; k < b; ++k)
            s += ms[(size_t)k];
        return std::sqrt(s / (2.0 * 24 * (b - a)));
    };
    double worst = 0;
    std::string line;
    for (double t : judged) {
        double before = rms(t - 3, t), after = rms(t + 2, t + 5), d = dB(after / before);
        worst = std::fmax(worst, std::fabs(d));
        char buf[64];
        std::snprintf(buf, sizeof buf, " %.0fs %+.2f dB", t, d);
        line += buf;
        if (!chordsKeepPlaying)
            EXPECT(std::fabs(d) <= 3.0);
    }
    const long tinyMem = u.subnormalsInMemory();
    EXPECT(u.bad == 0 && u.tiny == 0 && u.peak <= 5.f && memBad == 0 && memMax <= 5.f);
    EXPECT(tinyMem == 0);
    EXPECT(fades >= 9 && maxFadeRun * 24 <= 2 * 2880 + 48 && !u.e().delay.switching());
    std::printf("     %s%s fb 110%s: peak %.2f V, NaN/over %ld, denormal out %ld / memory %ld, line "
                "max %.2f V; head switches %ld (blocks with a pending target %ld, longest switch "
                "%ld ms); RMS 2-5 s after vs 3 s before:%s%s\n",
                byHand ? "by hand (b15), " : "", filterType == 0 ? "Soft" : (filterType == 2 ? "BP" : "LP"),
                chordsKeepPlaying ? ", chord keeps playing (RMS reported)" : ", chord once at 0.5 s",
                u.peak, u.bad, u.tiny, tinyMem, memMax, fades, pendings, maxFadeRun * 24 * 1000 / kSr,
                line.c_str(), chordsKeepPlaying ? " (not judged: new chords add up)" : "");
    if (wav && soak)
        writeWav(wav, lr, "hold 110 %, division jumps at 10, 20, 30, 40, 50 s (head switch)");
}
static void holdTest() {
    begin("T4");
    holdRun(0, false, "step6_hold_soft_jumps");
    holdRun(2, false, "step6_hold_bp_jumps");
    holdRun(0, true, nullptr);
    holdRun(0, false, "step6_hold_soft_jumps_hand", true);
    holdRun(2, false, nullptr, true);
    verdict("Feedback 110 with head switches during and between fades for 60 s: finite, <= 5 V, "
            "no denormals, the held level stays within +-3 dB, no switch longer than two fades");
}

// =================================================================================================
// T5: all 56 transitions between the 8 sounds, real recalls through the fake host.
struct TransRun {
    float steady = 0, jump = 0, peak = 0;
    long bad = 0, tiny = 0, writes = 0, faults = 0;
    int missing = 0;
    bool loopOk = true;
};
static TransRun transition(int from, int to, bool withLoop, double settle) {
    TransRun out;
    Unit u;
    u.attach(0);
    u.source = kChord;
    const long b = kSr / 24;
    const long recallAt = (long)(.6 * b), changeAt = (long)(settle * b), end = changeAt + 3 * b;
    Track track;
    Window steady, jump;
    for (long k = 0; k < end; ++k) {
        if (k == recallAt)
            u.v[pSound] = (int16_t)from;
        if (withLoop && k == (long)(1.0 * b))
            u.v[pRecord] = 1;
        if (withLoop && k == (long)(1.0 * b) + 100)
            u.v[pRecord] = 0;
        if (k == changeAt) {
            CHECK(u.missing(from) == 0);
            u.v[pSound] = (int16_t)to;
        }
        u.block();
        for (int i = 0; i < 24; ++i) {
            track.feed(u.outL[i], u.outR[i]);
            if (k >= changeAt - (long)(.45 * settle * b) && k < changeAt)
                steady.feed(track);
            if (k >= changeAt)
                jump.feed(track);
        }
        CHECK(u.host.callsInBlock(u.host.block) <= 8);
    }
    out.steady = steady.step;
    out.jump = jump.step;
    out.peak = u.peak;
    out.bad = u.bad;
    out.tiny = u.tiny;
    out.writes = (long)u.host.calls.size();
    out.faults = u.host.faults;
    out.missing = u.missing(to);
    out.loopOk = !withLoop || u.e().loop.size() == 96000;
    return out;
}
static void transitionTest() {
    begin("T5");
    const double settle = soak ? 12 : 7;
    for (int loop = 0; loop < 2; ++loop) {
        TransRun r[8][8];
        float steadyOf[8] = {};
        for (int a = 0; a < 8; ++a)
            for (int b = 0; b < 8; ++b)
                if (a != b) {
                    r[a][b] = transition(a, b, loop == 1, settle);
                    steadyOf[a] = fmaxf(steadyOf[a], r[a][b].steady); // identical before the change
                }
        int above = 0;
        float worstRatio = 0;
        std::string worstName;
        std::printf("     %s: steady step per sound (from its own runs):", loop ? "loop recorded" : "no loop");
        for (int a = 0; a < 8; ++a)
            std::printf(" %s %.4f", kDesignNames[a], steadyOf[a]);
        std::printf("\n");
        for (int a = 0; a < 8; ++a)
            for (int b = 0; b < 8; ++b) {
                if (a == b)
                    continue;
                const TransRun &t = r[a][b];
                float bar = clickBar(steadyOf[a], steadyOf[b]);
                bool ok = t.jump <= bar && t.bad == 0 && t.tiny == 0 && t.peak <= 5.f &&
                          t.faults == 0 && t.missing == 0 && t.loopOk;
                EXPECT(t.jump <= bar);
                EXPECT(t.bad == 0 && t.tiny == 0 && t.peak <= 5.f);
                EXPECT(t.faults == 0 && t.missing == 0 && t.loopOk);
                if (t.jump / bar > worstRatio) {
                    worstRatio = t.jump / bar;
                    worstName = std::string(kDesignNames[a]) + " -> " + kDesignNames[b];
                }
                if (!ok) {
                    ++above;
                    std::printf("     CLICK/FAULT %s -> %s (%s): jump %.4f, bar %.4f (steady %.4f / "
                                "%.4f), peak %.2f V, NaN/over %ld, denormal %ld, faults %ld, "
                                "missing values %d\n",
                                kDesignNames[a], kDesignNames[b], loop ? "loop" : "no loop", t.jump,
                                bar, steadyOf[a], steadyOf[b], t.peak, t.bad, t.tiny, t.faults,
                                t.missing);
                }
            }
        float peak = 0;
        long writes = 0;
        for (int a = 0; a < 8; ++a)
            for (int b = 0; b < 8; ++b)
                if (a != b)
                    peak = fmaxf(peak, r[a][b].peak), writes += r[a][b].writes;
        std::printf("     %s: 56 transitions, %d above the bar or faulty; worst jump / bar %.2f (%s); "
                    "peak %.2f V; %ld host writes in all\n",
                    loop ? "loop recorded" : "no loop", above, worstRatio, worstName.c_str(), peak,
                    writes);
    }
    verdict("all 56 sound changes, with and without a loop: no step above the B4 bar, finite, no "
            "denormals, within the 5 V ceiling, every value arrives");
}

// =================================================================================================
// T6: storm. SOUND changed every 1 / 10 / 120 ms (and 200 ms, so recalls happen) for 60 s.
static void stormRun(double everyMs, double seconds, uint32_t seed) {
    Unit u;
    u.attach(0);
    u.source = kChord;
    Rng r(seed);
    u.run(u.blocksFor(.6));
    const long every = std::max(1L, std::lround(everyMs * kSr / 1000.0 / 24.0));
    const long n = u.blocksFor(seconds);
    long recalls = 0, fadeStarts = 0, maxRun = 0, runLen = 0, pendingWithoutFade = 0,
         fadeOverLen = 0, overWrites = 0;
    int last = 7;
    for (long k = 0; k < n; ++k) {
        if (k % every == 0) {
            int s;
            do
                s = r.range(0, 7);
            while (s == last);
            last = s;
            u.v[pSound] = (int16_t)s;
        }
        int8_t before = u.a->recall;
        u.block();
        recalls += before < 0 && u.a->recall >= 0;
        overWrites += u.host.callsInBlock(u.host.block) > 8;
        const dub::DubDelay &d = u.e().delay;
        fadeStarts += d.switching() && d.fadeLeft + 24 >= d.fadeLen;
        pendingWithoutFade += d.hasPending && !d.switching();
        fadeOverLen += d.fadeLeft > d.fadeLen;
        runLen = d.switching() ? runLen + 1 : 0;
        maxRun = std::max(maxRun, runLen);
    }
    u.run(u.blocksFor(1.0)); // rest
    const dub::DubDelay &d = u.e().delay;
    const int missing = u.missing(last);
    EXPECT(u.bad == 0 && u.tiny == 0 && u.peak <= 5.f && u.guardsIntact());
    EXPECT(pendingWithoutFade == 0 && fadeOverLen == 0 && overWrites == 0 && u.host.faults == 0);
    EXPECT(!d.switching() && !d.hasPending && maxRun * 24 <= 2 * 2880 + 48);
    EXPECT(missing == 0 && u.v[pSound] == last);
    if (everyMs < 150)
        EXPECT(u.host.calls.size() <= kN); // nothing rests 150 ms: at most the final recall
    std::printf("     every %5.0f ms for %2.0f s: %ld recalls started, %zu host writes, %ld head "
                "switches, longest switch %ld ms, pending without a fade %ld, after 1 s rest: %d "
                "values off the last sound (%s), fade %s; peak %.2f V, NaN/over %ld, denormal %ld\n",
                everyMs, seconds, recalls, u.host.calls.size(), fadeStarts, maxRun * 24 * 1000 / kSr,
                pendingWithoutFade, missing, kDesignNames[last], d.switching() ? "STILL RUNNING" : "idle",
                u.peak, u.bad, u.tiny);
}
// The head switch alone: Delay division changed every 1 / 10 / 120 ms inside an open window.
static void engineStorm(double everyMs, double seconds, uint32_t seed) {
    Rig14 g;
    Rng r(seed);
    g.e.c.mix = 1, g.e.c.dub = .6f, g.e.c.feedback = 1.1f, g.e.c.repeat = g.e.c.chaos = 0;
    g.e.c.divisionJump = true;
    const long every = std::max(1L, std::lround(everyMs * kSr / 1000.0));
    float peak = 0;
    long bad = 0, tiny = 0, pendingWithoutFade = 0, maxRun = 0, run = 0;
    for (long i = 0; i < (long)(seconds * kSr); ++i) {
        if (i % every == 0)
            g.e.c.division = r.range(0, 9);
        Stereo y = g.step({chordL[(size_t)i % chordL.size()], chordR[(size_t)i % chordR.size()]});
        float m = fmaxf(fabsf(y.l), fabsf(y.r));
        if (!(m <= 5.f))
            ++bad;
        else
            peak = fmaxf(peak, m);
        tiny += subnormal(y.l) + subnormal(y.r);
        pendingWithoutFade += g.e.delay.hasPending && !g.e.delay.switching();
        run = g.e.delay.switching() ? run + 1 : 0;
        maxRun = std::max(maxRun, run);
    }
    // The storm is over: the pending target (if any) starts, then all is quiet within 2 fades.
    for (long i = 0; i < 2 * 2880 + 24; ++i)
        g.step(Stereo());
    const float target = g.e.beatSamples * dub::Engine::delayBeats(g.e.c.division);
    EXPECT(bad == 0 && tiny == 0 && pendingWithoutFade == 0);
    EXPECT(!g.e.delay.switching() && !g.e.delay.hasPending && fabsf(g.e.delay.delay - target) < 1.f);
    std::printf("     engine, fb 110, division every %5.0f ms inside the window for %2.0f s: peak "
                "%.2f V, NaN/over %ld, denormal %ld, pending without a fade %ld, longest run of "
                "switching %ld ms (continuous while changes keep coming); afterwards the head is "
                "on the last division: %s\n",
                everyMs, seconds, peak, bad, tiny, pendingWithoutFade, maxRun * 1000 / kSr,
                fabsf(g.e.delay.delay - target) < 1.f ? "yes" : "NO");
}
static void stormTest() {
    begin("T6");
    const double s = soak ? 60 : 15;
    stormRun(1, s, 61);
    stormRun(10, s, 62);
    stormRun(120, s, 63);
    stormRun(200, s, 64);
    for (double ms : {1.0, 10.0, 120.0})
        engineStorm(ms, s, 70 + (uint32_t)ms);
    std::printf("     the pending target is one value (DubDelay::pending, a single slot): \"never "
                "more than one\" holds by construction; checked: a pending target only exists "
                "during a fade.\n");
    verdict("SOUND storms: bounded, no stuck fade, the last sound's values arrive after it rested; "
            "division storms inside the window: bounded, the head ends on the last division");
}

// =================================================================================================
// T7: recall logic with the fake host.
struct RecallLog {
    long firstWriteBlock = -1, lastWriteBlock = -1;
    int maxPerBlock = 0, foreign = 0, notDiffering = 0, twice = 0, wrongValue = 0, wrongIndex = 0;
    long calls = 0;
};
// Checks every call made since `fromCall` against the recall of `sound`, given v[] as it was
// before the recall (`before`).
static RecallLog inspect(const Unit &u, size_t fromCall, const int16_t *before, int sound) {
    RecallLog g;
    int seen[pCount] = {};
    for (size_t k = fromCall; k < u.host.calls.size(); ++k) {
        const fake::Call &c = u.host.calls[k];
        ++g.calls;
        if (g.firstWriteBlock < 0)
            g.firstWriteBlock = c.block;
        g.lastWriteBlock = c.block;
        g.wrongIndex += c.algorithm != 5;
        if (c.parameter < 0 || c.parameter >= pCount || !isSoundParam(c.parameter)) {
            ++g.foreign;
            continue;
        }
        int kk = 0;
        while (kDesignParams[kk] != c.parameter)
            ++kk;
        g.wrongValue += c.value != want(sound, kk);
        g.notDiffering += before[c.parameter] == want(sound, kk);
        g.twice += seen[c.parameter]++ > 0;
    }
    for (size_t k = fromCall, run = 0; k < u.host.calls.size(); ++k) {
        run = (k > fromCall && u.host.calls[k].block == u.host.calls[k - 1].block) ? run + 1 : 1;
        g.maxPerBlock = std::max(g.maxPerBlock, (int)run);
    }
    return g;
}
static void recallTest() {
    begin("T7");
    // (a) latch: a SOUND change within 0.5 s of the first step writes nothing, also later.
    for (int frames : {4, 24, 64}) {
        Unit u(frames);
        u.attach(0);
        u.source = kChord;
        u.run(u.blocksFor(.3));
        u.v[pSound] = 3;
        long latchEnd = -1;
        for (long k = 0; k < u.blocksFor(2.0); ++k) {
            bool latched = u.a->latch > 0;
            u.block();
            if (latched && u.a->latch == 0)
                latchEnd = u.pos;
        }
        EXPECT(u.host.calls.empty() && u.missing(7) == 0);
        EXPECT(std::labs(latchEnd - kSr / 2) <= frames);
        // Turning away and back recalls normally afterwards.
        u.v[pSound] = 0;
        u.run(u.blocksFor(.3));
        EXPECT(u.missing(0) == 0 && !u.host.calls.empty());
        std::printf("     %2d-frame blocks: SOUND 3 set at 0.3 s (latched until %.3f s): %s host "
                    "writes in 2 s; later Fog recalls (%zu writes)\n",
                    frames, (double)latchEnd / kSr, "no", u.host.calls.size());
    }
    // (b) after the latch: only the 39 sound parameters, only differing ones, <= 8 per block,
    // values in range and as designed, every other parameter untouched (b18: the nine grain
    // parameters are sound parameters now), the rest time 150 ms.
    for (int delay : {0, 1, 3}) {
        for (int frames : {4, 24, 64}) {
            Unit u(frames);
            u.attach(delay);
            u.source = kChord;
            Rng r(500 + delay * 10 + frames);
            randomKnobs(u.v, r); // a preset with every knob somewhere
            u.v[pSound] = 7;
            u.run(u.blocksFor(.7));
            CHECK(u.host.calls.empty());
            RecallLog total;
            long restWrong = 0, windowWrong = 0, othersMoved = 0;
            for (int s : {0, 1, 2, 3, 4, 5, 6, 7, 5, 0, 6, 3}) {
                if (s == u.v[pSound]) // only a changed SOUND recalls
                    continue;
                int16_t before[pCount];
                std::memcpy(before, u.v, sizeof before);
                size_t from = u.host.calls.size();
                long changeBlock = u.host.block + 1;
                u.v[pSound] = (int16_t)s;
                long windowBlocks = 0;
                for (long k = 0; k < u.blocksFor(1.0); ++k) {
                    u.block();
                    windowBlocks += u.e().c.divisionJump;
                }
                RecallLog g = inspect(u, from, before, s);
                int differing = 0;
                for (int k = 0; k < kN; ++k)
                    differing += before[kDesignParams[k]] != want(s, k);
                // First write: the change block + ceil(150 ms / block) blocks (rest counted from
                // the block after the change).
                long restBlocks = (kSr * 3 / 20 + frames - 1) / frames;
                restWrong += differing && g.firstWriteBlock != changeBlock + restBlocks;
                // The window: 0.5 s from the recall start.
                windowWrong += std::labs(windowBlocks * frames - kSr / 2) > frames;
                for (int p = 0; p < pCount; ++p)
                    othersMoved += !isSoundParam(p) && p != pSound && u.v[p] != before[p];
                EXPECT(g.calls == differing && u.missing(s) == 0);
                total.calls += g.calls;
                total.maxPerBlock = std::max(total.maxPerBlock, g.maxPerBlock);
                total.foreign += g.foreign, total.notDiffering += g.notDiffering;
                total.twice += g.twice, total.wrongValue += g.wrongValue;
                total.wrongIndex += g.wrongIndex;
            }
            EXPECT(total.foreign == 0 && total.notDiffering == 0 && total.twice == 0);
            EXPECT(total.wrongValue == 0 && total.wrongIndex == 0 && total.maxPerBlock <= 8);
            EXPECT(u.host.faults == 0 && fake::strayCalls == 0 && othersMoved == 0);
            EXPECT(restWrong == 0 && windowWrong == 0);
            std::printf("     host delay %d, %2d-frame blocks: 11 recalls, %ld writes (each a "
                        "differing sound parameter: foreign %d, not differing %d, twice %d, wrong "
                        "value %d, wrong index %d, out of range %ld), at most %d per block; other 25 "
                        "moved %ld; first write 150 ms after the change (wrong %ld); window 0.5 s "
                        "(wrong %ld)\n",
                        delay, frames, total.calls, total.foreign, total.notDiffering, total.twice,
                        total.wrongValue, total.wrongIndex, u.host.faults, total.maxPerBlock,
                        othersMoved, restWrong, windowWrong);
        }
    }
    // (c) the rest: a value that stays one block short of 150 ms is not recalled; the next one is.
    {
        Unit u;
        u.attach(0);
        u.source = kChord;
        u.run(u.blocksFor(.7));
        u.v[pSound] = 2; // Tape Echo
        u.run(300);      // rested 299 blocks = 149.5 ms
        u.v[pSound] = 4; // Shimmer
        u.run(1);
        bool tapeWritten = !u.host.calls.empty();
        u.run(u.blocksFor(.5));
        EXPECT(!tapeWritten && u.missing(4) == 0);
        u.v[pSound] = 2;
        size_t n0 = u.host.calls.size();
        u.run(300); // the change block + 299 blocks resting: not yet
        bool early = u.host.calls.size() != n0;
        u.run(1); // rested 300 blocks = 150 ms: the recall starts in this block
        bool started = u.host.calls.size() > n0;
        u.run(10);
        EXPECT(!early && started && u.missing(2) == 0);
        // Back and forth within the rest: to 6 and back to 2 (the sound already there).
        size_t n = u.host.calls.size();
        u.v[pSound] = 6;
        u.run(100);
        u.v[pSound] = 2;
        u.run(u.blocksFor(.5));
        EXPECT(u.host.calls.size() == n);
        std::printf("     rest: Tape Echo held 149.5 ms then Shimmer: Tape Echo written %s, Shimmer "
                    "complete; held 150 ms: recalled; Clean for 50 ms and back: no write\n",
                    tapeWritten ? "YES" : "no");
    }
    // (d) knobs after a recall stay; Init gives the defaults; LOOP, Seed, BPM, routing stay.
    {
        Unit u;
        u.attach(1);
        u.source = kChord;
        u.v[pLoop] = 2, u.v[pSeed] = 99, u.v[pBpm] = 133, u.v[pThrow] = 1, u.v[pSpeed] = 150;
        u.run(u.blocksFor(.7));
        u.v[pSound] = 3; // Cloud
        u.run(u.blocksFor(.5));
        EXPECT(u.missing(3) == 0);
        u.v[pMix] = 77, u.v[pDivision] = 9, u.v[pFeedback] = 20, u.v[pTone] = 90;
        size_t n = u.host.calls.size();
        u.run(u.blocksFor(5));
        bool kept = u.v[pMix] == 77 && u.v[pDivision] == 9 && u.v[pFeedback] == 20 && u.v[pTone] == 90;
        EXPECT(kept && u.host.calls.size() == n);
        u.v[pSound] = 7; // Init
        u.run(u.blocksFor(.5));
        int notDefault = 0;
        for (int k = 0; k < kN; ++k)
            notDefault += u.v[kDesignParams[k]] != parameters[kDesignParams[k]].def;
        bool stayed = u.v[pLoop] == 2 && u.v[pSeed] == 99 && u.v[pBpm] == 133 && u.v[pThrow] == 1 &&
                      u.v[pSpeed] == 150 && u.v[pInL] == 1 && u.v[pOutL] == 13;
        EXPECT(notDefault == 0 && stayed);
        std::printf("     knobs moved after Cloud: kept for 5 s (%s, no write); Init: %d of 39 not "
                    "at the default; LOOP, Seed, BPM, THROW, Speed, routing unchanged: %s\n",
                    kept ? "yes" : "NO", notDefault, stayed ? "yes" : "NO");
    }
    // (e) no algorithm index (-1), garbage SOUND values: no write, nothing breaks.
    {
        Unit u;
        u.attach(0, -1);
        u.source = kChord;
        u.run(u.blocksFor(.7));
        u.v[pSound] = 3;
        u.run(u.blocksFor(.5));
        long strayBefore = fake::strayCalls;
        EXPECT(u.host.calls.empty() && u.a->recall < 0 && fake::strayCalls == strayBefore);
        Unit w;
        w.attach(0);
        w.source = kChord;
        w.run(w.blocksFor(.7));
        for (int16_t g : {8, -1, 100, 32767, -32768}) {
            w.v[pSound] = g;
            w.run(w.blocksFor(.3));
        }
        EXPECT(w.host.calls.empty() && w.bad == 0 && w.missing(7) == 0);
        w.v[pSound] = 7; // from garbage back to Init: the values are the defaults, no write
        w.run(w.blocksFor(.3));
        EXPECT(w.host.calls.empty());
        std::printf("     index -1: no write, recall dropped; SOUND 8 / -1 / 100 / 32767 / -32768: no "
                    "write, audio finite\n");
    }
    // (f) the head switch depends on the division write landing inside the 0.5 s window. Fog
    // (1/8 dotted) -> Stutter (1/16) with the writes landing 0 / 1 / 3 / 50 / 1100 blocks late.
    {
        std::string line;
        for (int delay : {0, 1, 3, 50, 1100}) {
            Unit u;
            u.attach(delay);
            u.source = kChord;
            u.run(u.blocksFor(.6));
            u.v[pSound] = 0;
            u.run(u.blocksFor(.8) + delay);
            CHECK(u.missing(0) == 0);
            u.run(u.blocksFor(.6));
            u.v[pSound] = 5;
            long switched = 0, glideBlocks = 0;
            float last = u.e().delay.delay;
            for (long k = 0; k < u.blocksFor(1.0) + delay; ++k) {
                u.block();
                switched += u.e().delay.switching();
                float d = u.e().delay.delay;
                glideBlocks += !u.e().delay.switching() && fabsf(d - last) > 1.f;
                last = d;
            }
            const bool ok = u.missing(5) == 0 && switched > 0 && glideBlocks == 0;
            if (delay < 900)
                EXPECT(ok);
            char b[96];
            std::snprintf(b, sizeof b, " %d blocks: %s;", delay,
                          ok ? "head switch" : (switched ? "switch + glide" : "GLIDE (zip)"));
            line += b;
        }
        std::printf("     division write landing late (host delay), Fog -> Stutter:%s (window 0.5 s = "
                    "1000 blocks; since b15 a late write head-switches anyway, judged only below 900)\n",
                    line.c_str());
    }
    verdict("latch 0.5 s, 150 ms rest, only differing sound parameters, <= 8 per block, the other 25 "
            "never written, knobs stay, Init = defaults; host delay 0, 1 and 3 blocks");
}

// =================================================================================================
// T8: one render per sound: 30 s of the chord, then 30 s of silence.
static void soundRenders() {
    begin("T8");
    for (int s = 0; s < 8; ++s) {
        Unit u;
        u.attach(0);
        u.source = kSpan;
        const long start = kSr; // 1 s: after the latch (0.5 s) and the recall (0.6 + 0.15 s)
        u.spanFrom = start;
        u.spanTo = start + 30L * kSr;
        u.v[pOutputMode] = 1;
        u.run(u.blocksFor(.6));
        u.v[pSound] = (int16_t)s;
        while (u.pos < start)
            u.block();
        CHECK(u.missing(s) == 0);
        std::vector<float> lr;
        lr.reserve((size_t)kSr * 60 * 2 + 64);
        long limited = 0, blocksN = 0;
        std::vector<double> win; // 100 ms windows of mean square
        double acc = 0;
        int accN = 0;
        double chordRms = 0;
        long chordN = 0;
        while (u.pos < start + 60L * kSr) {
            u.block();
            ++blocksN;
            limited += u.e().limiter.active();
            for (int i = 0; i < 24; ++i) {
                lr.push_back(u.outL[i]);
                lr.push_back(u.outR[i]);
                double q = .5 * ((double)u.outL[i] * u.outL[i] + (double)u.outR[i] * u.outR[i]);
                acc += q;
                if (++accN == 4800) {
                    win.push_back(acc / 4800);
                    acc = 0, accN = 0;
                }
                const long at = u.pos - 24 + i - start; // pos has moved on already
                if (at >= 10L * kSr && at < 30L * kSr)
                    chordRms += q, ++chordN;
            }
        }
        chordRms = std::sqrt(chordRms / chordN);
        auto rmsAt = [&](double tailSeconds) { // 1 s around this point of the tail
            size_t c = (size_t)((30.0 + tailSeconds) * 10);
            double s2 = 0;
            for (size_t k = c - 5; k < c + 5; ++k)
                s2 += win[k];
            return std::sqrt(s2 / 10);
        };
        double at5 = rmsAt(5), at25 = rmsAt(25);
        double decay = -1;
        for (size_t k = 300; k < win.size(); ++k)
            if (std::sqrt(win[k]) < chordRms * 1e-3) { // -60 dB against the chord part
                decay = (k - 300) / 10.0;
                break;
            }
        std::string name = std::string("sound_") + fileName(kDesignNames[s]);
        char what[200];
        std::snprintf(what, sizeof what, "%s: 30 s chord, 30 s silence", kDesignNames[s]);
        if (soak)
            writeWav(name.c_str(), lr, what);
        double frac = 100.0 * limited / blocksN;
        bool tailOk = at25 < at5 || (at5 == 0 && at25 == 0);
        EXPECT(u.bad == 0 && u.tiny == 0 && u.peak <= 5.f);
        EXPECT(frac < 5.0);
        EXPECT(tailOk);
        EXPECT(u.host.calls.size() <= kN && u.host.faults == 0);
        std::printf("     %-10s peak %.2f V (%.2f dBFS), chord RMS %.1f dBFS, limiter active in "
                    "%.2f %% of the blocks, tail RMS at 5 s %.1f dBFS, at 25 s %.1f dBFS, -60 dB "
                    "after %s s%s\n",
                    kDesignNames[s], u.peak, dB(u.peak / kFs), dB(chordRms / kFs), frac,
                    dB(at5 / kFs), dB(at25 / kFs),
                    decay < 0 ? "> 30" : std::to_string((int)(decay * 10 + .5) / 10.0).substr(0, 4).c_str(),
                    tailOk ? "" : "  RUNAWAY?");
    }
    std::printf("     (Stutter's REPEAT 60 / CHAOS 40 act only on a recorded loop; the renders have "
                "none.)\n");
    verdict("every sound: <= 5 V, limiter rarely working, the tail decays (no hold, no runaway)");
}

// =================================================================================================
// T9: CPU estimate (host timing, scaled; an estimate, not a measurement).
static double timeUnit(int sound, bool forceFade, bool forceWrites, double seconds, double *sink) {
    Unit u;
    u.attach(0);
    u.source = kChord;
    u.v[pOutputMode] = 1;
    u.run(u.blocksFor(.6));
    if (sound != 7) {
        u.v[pSound] = (int16_t)sound;
        u.run(u.blocksFor(.3));
        CHECK(u.missing(sound) == 0);
    }
    u.v[pRecord] = 1;
    const long n = u.blocksFor(seconds);
    const int16_t division = u.v[pDivision];
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long k = 0; k < n; ++k) {
        if (forceFade && k % 100 == 0) { // a new switch every 50 ms: one is always running
            u.v[pDivision] = (int16_t)(((k / 100) & 1) ? 9 : division);
            u.a->jumpWindow = kSr / 2;
        }
        if (forceWrites) { // 8 differing values every block
            for (int q = 0; q < 8; ++q)
                u.v[kDesignParams[q]] ^= 1;
            u.a->recall = (int8_t)sound;
            u.a->cursor = 0;
        }
        u.block();
        s += u.outL[0] + u.outR[23];
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    if (forceWrites)
        CHECK(u.host.calls.size() >= (size_t)n * 8);
    u.host.calls.clear();
    return std::chrono::duration<double, std::micro>(t1 - t0).count() / n;
}
static void controlsOf(int sound, double seconds, std::vector<dub::Controls> &cs) {
    Unit u;
    u.attach(0);
    u.source = kChord;
    u.run(u.blocksFor(.6));
    if (sound != 7)
        u.v[pSound] = (int16_t)sound;
    u.run(u.blocksFor(.3));
    u.v[pRecord] = 1;
    cs.clear();
    for (long k = 0; k < u.blocksFor(seconds); ++k) {
        u.block();
        cs.push_back(u.e().c);
    }
}
template <class E, class Copy>
static double timeEngineWith(const std::vector<dub::Controls> &cs, bool forceFade, double *sink,
                             Copy copy) {
    Rig<E> r(kSr, true, 24, 8);
    double s = 0;
    long i = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t k = 0; k < cs.size(); ++k) {
        copy(r.e.c, cs[k], forceFade, (long)k);
        for (int n = 0; n < 24; ++n, ++i) {
            Stereo y = r.step({chordL[(size_t)i % chordL.size()], chordR[(size_t)i % chordR.size()]});
            s += y.l;
        }
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    return std::chrono::duration<double, std::micro>(t1 - t0).count() / cs.size();
}
static void cpuEstimate() {
    begin("T9");
    const double seconds = 20;
    double sink = 0;
    std::vector<dub::Controls> cloud, init;
    controlsOf(3, seconds, cloud);
    controlsOf(7, seconds, init);
    auto copy13 = [](refb13::Controls &to, const dub::Controls &c, bool, long) { copyControls(to, c); };
    // b18: Cloud recalls grains (GRAIN 50, Mist). The b13 comparison is about the head switch
    // and the recall, so the engine runs Cloud with the grain path off there (to.grain = 0, the
    // b14..b17 Cloud apart from Feedback 80); Cloud with its grains is timed separately (e18).
    auto copy14 = [](dub::Controls &to, const dub::Controls &c, bool fade, long k) {
        to = c;
        to.grain = 0.f;
        if (fade) {
            to.division = ((k / 100) & 1) ? 9 : c.division;
            to.divisionJump = true;
        }
    };
    auto copy18 = [](dub::Controls &to, const dub::Controls &c, bool, long) { to = c; };
    double e13 = 1e9, e14 = 1e9, e14f = 1e9, u7 = 1e9, uC = 1e9, uW = 1e9, e13i = 1e9, e18 = 1e9;
    for (int run = 0; run < 5; ++run) {
        e13i = std::fmin(e13i, timeEngineWith<refb13::Engine>(init, false, &sink, copy13));
        e13 = std::fmin(e13, timeEngineWith<refb13::Engine>(cloud, false, &sink, copy13));
        e14 = std::fmin(e14, timeEngineWith<dub::Engine>(cloud, false, &sink, copy14));
        e14f = std::fmin(e14f, timeEngineWith<dub::Engine>(cloud, true, &sink, copy14));
        e18 = std::fmin(e18, timeEngineWith<dub::Engine>(cloud, false, &sink, copy18));
        u7 = std::fmin(u7, timeUnit(7, false, false, seconds, &sink));
        uC = std::fmin(uC, timeUnit(3, false, false, seconds, &sink));
        uW = std::fmin(uW, timeUnit(3, true, true, seconds, &sink));
    }
    // Scaling: the owner's NT reading for b13 (slot 19 %, his preset, reverb off) is taken as the
    // b14 adapter at Init (SOUND 7: the b13 audio path plus the idle sound check).
    // Host-to-NT factor = NT time per 24-frame block (19 % of 500 us) / host time per block.
    const double factor = .19 * 500.0 / u7;
    std::printf("     host us per 24-frame block, best of 5 x %.0f s: engine b13 Init %.2f, b13 "
                "Cloud %.2f, b14 Cloud %.2f (x %.3f), b14 Cloud with a head switch always running "
                "%.2f (x %.3f of b13 Cloud); adapter b14 Init %.2f, Cloud %.2f, Cloud + switch "
                "always running + 8 writes every block %.2f (checksum %g)\n",
                seconds, e13i, e13, e14, e14 / e13, e14f, e14f / e13, u7, uC, uW, sink);
    std::printf("     b18: engine Cloud with its grains (GRAIN 50 Mist) %.2f us (x %.3f of b13 Cloud, "
                "x %.3f of Cloud without grains)\n",
                e18, e18 / e13, e18 / e14);
    std::printf("     host-to-NT factor %.1f (19 %% of 500 us / %.2f us host per Init block)\n",
                factor, u7);
    const double ntC = 19 * uC / u7, ntW = 19 * uW / u7;
    std::printf("     ESTIMATE for the NT (b13 reading 19 %% x host ratio): Cloud %.1f %%, worst block "
                "(Cloud, reverb + EVOLVE, switch running, 8 writes) %.1f %% (limit 35 %%). Cross "
                "check: b11 read 23 %% with SPACE 35 (Slot), the reverb ratio here is x %.2f. The "
                "cost of NT_setParameterFromAudio itself on the NT is unknown (the fake only "
                "records).\n",
                ntC, ntW, uC / u7);
    EXPECT(e14 / e13 <= 1.10);
    EXPECT(ntW <= 35.0);
    if (ntW > 30.0)
        std::printf("     DOUBT T9: worst block estimated at %.1f %%, within 5 points of the budget.\n", ntW);
    verdict("host estimate: the head switch and the recall add little; worst block within the "
            "35 % budget (estimate, not a measurement)");
}

// =================================================================================================
// T10: tables, names, display.
static void tableTest() {
    begin("T10");
    const _NT_factory *fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
    CHECK(fac && fac->parameterString);
    // SOUND: 0..7, default 7, strings.
    const _NT_parameter &q = parameters[pSound];
    EXPECT(pSound == 41 && q.min == 0 && q.max == 7 && q.def == 7 && q.unit == kNT_unitHasStrings);
    EXPECT(pCount == 64); // b17: grains
    // The table in the source equals the design, value for value and parameter for parameter.
    EXPECT(kSoundParams == kN && ARRAY_SIZE(soundParams) == kN && kBuiltIn == 7); // b18: 30 -> 39
    int listWrong = 0, tableWrong = 0, rangeWrong = 0, rawRangeWrong = 0, valueWrong = 0;
    for (int k = 0; k < kN; ++k) {
        listWrong += soundParams[k] != kDesignParams[k];
        for (int k2 = 0; k2 < k; ++k2)
            listWrong += soundParams[k] == soundParams[k2]; // no parameter twice
        listWrong += soundParams[k] == pSound || isRouting(soundParams[k]) || soundParams[k] == pLoop ||
                     soundParams[k] == pSeed || soundParams[k] == pThrow;
    }
    for (int s = 0; s < 7; ++s)
        for (int k = 0; k < kN; ++k) {
            const _NT_parameter &p = parameters[soundParams[k]];
            tableWrong += sounds[s][k] != kDesign[s][k];
            rawRangeWrong += sounds[s][k] < p.min || sounds[s][k] > p.max;
            rangeWrong += soundValue(s, k) < p.min || soundValue(s, k) > p.max;
            valueWrong += soundValue(s, k) != sounds[s][k];
        }
    for (int k = 0; k < kN; ++k)
        valueWrong += soundValue(7, k) != parameters[soundParams[k]].def;
    EXPECT(listWrong == 0 && tableWrong == 0 && rawRangeWrong == 0 && rangeWrong == 0 && valueWrong == 0);
    std::printf("     39 sound parameters as designed (wrong %d, none of SOUND / LOOP / Seed / THROW "
                "/ routing); 7 x 39 table values against the design: %d differ, %d outside the "
                "parameter range (raw), recall values off %d; Init = defaults\n",
                listWrong, tableWrong, rawRangeWrong, valueWrong);
    // parameterString: 0..7 the names, ASCII, <= 12 characters; nothing else.
    Unit u;
    char *buffer = new char[kNT_parameterStringSize];
    int nameWrong = 0, otherWrong = 0;
    for (int p = -2; p < pCount + 3; ++p)
        for (int v : {-32768, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 100, 32767}) {
            std::memset(buffer, 0x7e, kNT_parameterStringSize);
            int n = fac->parameterString(u.a, p, v, buffer);
            if (p == pSound && v >= 0 && v <= 7) {
                bool ascii = true;
                for (int i = 0; i < n; ++i)
                    ascii = ascii && buffer[i] >= 32 && buffer[i] < 127;
                nameWrong += !(n >= 1 && n <= 12 && buffer[n] == 0 && ascii &&
                               std::strcmp(buffer, kDesignNames[v]) == 0);
                for (int i = n + 1; i < kNT_parameterStringSize; ++i)
                    nameWrong += buffer[i] != 0x7e;
            } else {
                otherWrong += n != 0;
                for (int i = 0; i < kNT_parameterStringSize; ++i)
                    otherWrong += buffer[i] != 0x7e;
            }
        }
    delete[] buffer;
    EXPECT(nameWrong == 0 && otherWrong == 0);
    std::printf("     parameterString: 0..7 = Fog, Deep Water, Tape Echo, Cloud, Shimmer, Stutter, "
                "Clean, Init (ASCII, <= 12, wrong %d); any other parameter / value: the number "
                "(wrong %d)\n",
                nameWrong, otherWrong);
    // Display: name, "*" once a sound parameter differs, the build number right-aligned (b16:
    // tiny and dim at the top right, x 255, y 7, colour 4).
    {
        Unit w;
        w.attach(0);
        w.source = kChord;
        auto line = [&]() { return w.firstLine(); };
        std::string label;
        int colour = -1, align = -1;
        fake::drawn.clear();
        w.fac->draw(w.a);
        bool labelOk = w.textAt(255, 7, label, colour, &align) && label == "0.3 b19" && colour == 4 &&
                       align == kNT_textRight;
        {
            const fake::Text *t = fake::textAt(255, 7);
            labelOk = labelOk && t && t->size == kNT_textTiny;
        }
        EXPECT(labelOk);
        EXPECT(std::strcmp(DUB_BUILD_LABEL, "NT DUB MACHINE 0.3 b19") == 0);
        std::string l0 = line();
        w.v[pMix] = 51;
        std::string l1 = line();
        w.v[pMix] = 50;
        w.v[pSeed] = 9; // not a sound parameter
        w.v[pLoop] = 1;
        std::string l2 = line();
        w.run(w.blocksFor(.7));
        w.v[pSound] = 0;
        std::string l3 = line(); // resting: the new name with "*" (values still Init's)
        long b0 = w.host.block;
        std::string during;
        while (w.missing(0) && w.host.block < b0 + 2000) {
            w.block();
            if (w.a->recall >= 0)
                during = line();
        }
        // The cursor walks over the rest of the table; since the review the "*" also stays hidden
        // for the first 50 ms of the window (late writes may still be landing).
        w.run(w.blocksFor(.06));
        std::string l4 = line();
        w.v[pDuckRelease] = 81;
        std::string l5 = line();
        w.v[pDuckRelease] = 80;
        std::string l6 = line();
        std::vector<std::string> names;
        for (int s2 = 0; s2 < 8; ++s2) {
            w.v[pSound] = (int16_t)s2;
            w.run(w.blocksFor(.3));
            names.push_back(line());
        }
        bool namesOk = true;
        for (int s2 = 0; s2 < 8; ++s2)
            namesOk = namesOk && names[(size_t)s2] == kDesignNames[s2];
        w.v[pSound] = 12; // garbage: shown as the nearest (Init)
        std::string l7 = line();
        EXPECT(l0 == "Init" && l1 == "Init*" && l2 == "Init" && l4 == "Fog" && l5 == "Fog*" && l6 == "Fog");
        EXPECT(namesOk && (during.empty() || during == "Fog"));
        std::printf("     first line: defaults \"%s\", MIX 51 \"%s\", Seed / LOOP moved \"%s\", "
                    "resting on Fog \"%s\", during the recall \"%s\", after \"%s\", Duck release 81 "
                    "\"%s\", back \"%s\", all eight recalled: %s, SOUND 12 \"%s\"; build number "
                    "\"%s\" at x 255 y 7 colour %d %s\n",
                    l0.c_str(), l1.c_str(), l2.c_str(), l3.c_str(), during.c_str(), l4.c_str(),
                    l5.c_str(), l6.c_str(), namesOk ? "names right" : "NAMES WRONG", l7.c_str(),
                    label.c_str(), colour, align == kNT_textRight ? "right-aligned" : "NOT right-aligned");
        if (l3 == "Fog*")
            std::printf("     DOUBT T10: during the 150 ms rest the line already shows the new name "
                        "with \"*\" (\"Fog*\"), because the values are still the old sound's.\n");
    }
    // With a host delay of 1 block: right after the last write the values have not landed yet.
    {
        Unit w;
        w.attach(1);
        w.source = kChord;
        w.run(w.blocksFor(.7));
        w.v[pSound] = 3;
        long starred = 0, after = 0;
        for (long k = 0; k < w.blocksFor(.3); ++k) {
            bool was = w.a->recall >= 0;
            w.block();
            if (was && w.a->recall < 0)
                after = 1;
            if (after && after <= 3) {
                starred += w.firstLine() == "Cloud*";
                ++after;
            }
        }
        std::printf("     REPORT T10: host delay 1 block: \"Cloud*\" shown in %ld of the 3 blocks "
                    "after the recall ended (the last writes land one block later); %s\n",
                    starred, w.firstLine().c_str());
        EXPECT(w.firstLine() == "Cloud");
    }
    verdict("SOUND 0..7 with the eight names, table = design and inside every range, the first "
            "line shows the name and \"*\" correctly, build number dim at the right");
}

// =================================================================================================
// T11 (b15): head switch for hand changes by default. Tempo changes still glide (no division
// change, no switch); a hand division storm through the adapter stays bounded.
static void tempoGlideRun(bool external, long *switchBlocks, long *movingBlocks, float *maxMove,
                          float *peak, long *bad) {
    Unit u;
    u.source = kChord;
    u.v[pFeedback] = 80, u.v[pMix] = 60;
    if (external) {
        // 24 PPQN at about 117 BPM, every pulse +-1 ms off (deterministic jitter), 5 ms high;
        // the tempo steps to about 90 BPM after 8 s.
        u.v[pClockSource] = 1, u.v[pClock] = 3, u.v[pPpqn] = 2;
        std::vector<long> *edges = new std::vector<long>();
        Rng r(919);
        double t = 0;
        while (t < 20.0 * kSr) {
            double period = (t < 8.0 * kSr ? 60.0 / 117.0 : 60.0 / 90.0) * kSr / 24.0;
            t += period;
            edges->push_back((long)(t + r.range(-48, 48)));
        }
        std::shared_ptr<std::vector<long>> keep(edges);
        u.clock = [keep](long i) {
            auto it = std::upper_bound(keep->begin(), keep->end(), i);
            if (it == keep->begin())
                return 0.f;
            return (i - *(it - 1)) < 240 ? 5.f : 0.f;
        };
    }
    *switchBlocks = *movingBlocks = 0;
    *maxMove = 0;
    float last = u.e().delay.delay;
    for (long k = 0; k < u.blocksFor(20.0); ++k) {
        if (!external && k % u.blocksFor(2.5) == 0 && k)
            u.v[pBpm] = (int16_t)(k / u.blocksFor(2.5) % 2 ? 90 : 160); // tempo jumps by hand
        u.block();
        *switchBlocks += u.e().delay.switching();
        float d = u.e().delay.delay;
        if (k) { // block 0 places the head from the cleared state (start-up, checked in T12)
            *movingBlocks += fabsf(d - last) > .5f;
            *maxMove = fmaxf(*maxMove, fabsf(d - last));
        }
        last = d;
    }
    *peak = u.peak;
    *bad = u.bad + u.tiny;
}
static void handStorm(double everyMs, double seconds, uint32_t seed, bool hold) {
    Unit u;
    u.source = kGated;
    u.v[pFeedback] = hold ? 110 : 70, u.v[pMix] = 70, u.v[pSpace] = 35;
    Rng r(seed);
    const long every = std::max(1L, std::lround(everyMs * kSr / 1000.0 / 24.0));
    long pendingWithoutFade = 0, fadeStarts = 0;
    for (long k = 0; k < u.blocksFor(seconds); ++k) {
        if (k % every == 0)
            u.v[pDivision] = (int16_t)r.range(0, 9);
        u.block();
        const dub::DubDelay &d = u.e().delay;
        pendingWithoutFade += d.hasPending && !d.switching();
        fadeStarts += d.switching() && d.fadeLeft + 24 >= d.fadeLen;
    }
    u.run(u.blocksFor(.2)); // two fades at most
    const dub::DubDelay &d = u.e().delay;
    const float target = u.e().beatSamples * dub::Engine::delayBeats(u.v[pDivision]);
    const bool settled = !d.switching() && !d.hasPending && fabsf(d.delay - target) < 1.f;
    const long tinyMem = u.subnormalsInMemory();
    EXPECT(u.bad == 0 && u.tiny == 0 && u.peak <= 5.f && tinyMem == 0 && u.guardsIntact());
    EXPECT(pendingWithoutFade == 0 && settled);
    std::printf("     Delay division by hand every %5.0f ms for %2.0f s, fb %d: %ld head switches, "
                "peak %.2f V, NaN/over %ld, denormal out %ld / memory %ld, afterwards on the last "
                "division: %s\n",
                everyMs, seconds, hold ? 110 : 70, fadeStarts, u.peak, u.bad, u.tiny, tinyMem,
                settled ? "yes" : "NO");
}
static void handSwitchTest() {
    begin("T11");
    {
        Unit u;
        EXPECT(dub::Engine().crossfadeAllDivisionChanges && u.e().crossfadeAllDivisionChanges);
        EXPECT(std::strcmp(DUB_BUILD_LABEL, "NT DUB MACHINE 0.3 b19") == 0);
        std::printf("     default crossfadeAllDivisionChanges: %s (engine and adapter); label \"%s\"\n",
                    u.e().crossfadeAllDivisionChanges ? "true" : "FALSE", DUB_BUILD_LABEL);
    }
    for (bool external : {false, true}) {
        long sw, moving, bad;
        float maxMove, peak;
        tempoGlideRun(external, &sw, &moving, &maxMove, &peak, &bad);
        // A glide, not a jump: the one-pole moves at most 2.5 % of the distance per block.
        EXPECT(sw == 0 && moving > 50 && maxMove < 1500.f && bad == 0 && peak <= 5.f);
        std::printf("     %s: head switch blocks %ld (must be 0), blocks with the delay time "
                    "moving %ld, largest move %.0f samples per block (a glide), peak %.2f V\n",
                    external ? "external clock 24 PPQN, +-1 ms jitter, 117 -> 90 BPM"
                             : "BPM jumps by hand 120 -> 90 / 160 every 2.5 s",
                    sw, moving, maxMove, peak);
    }
    const double s = soak ? 60 : 15;
    for (double ms : {1.0, 10.0, 120.0})
        handStorm(ms, s, 300 + (uint32_t)ms, false);
    handStorm(10, s, 333, true);
    handStorm(120, s, 334, true);
    std::printf("     the judged hand changes (click bar, high band, read-head speed, also in hold) "
                "are the HAND lines of T3 and the \"by hand\" lines of T4.\n");
    verdict("b15: hand division changes head-switch by default; tempo changes (BPM, external clock "
            "with jitter) still glide without a switch; hand division storms stay bounded");
}

// =================================================================================================
// T12 (b15): the first block after construct. Engine::init runs prepare() with the default
// Controls (Delay division 4 = 1/8 dotted), so a preset with any other division starts with a
// head switch from the cleared read position (1 sample) to its target: for 60 ms the old head
// reads the sample written just before, i.e. the input goes straight back into the loop.
// Expected: no head switch from the cleared position at start-up (the delay starts on its
// target, or at least behaves as in b13). Measured against an ideal start (the delay already on
// its target) and against the b13 start (glide from 1 sample).
static void startRun(int div, int fb, int mode, std::vector<float> &out, bool *switchedAtStart,
                     float *oldHead) {
    Unit u;
    baseSound(u.v);
    u.v[pFilterType] = 0, u.v[pDivision] = (int16_t)div, u.v[pFeedback] = (int16_t)fb;
    u.v[pSpace] = 0, u.v[pWash] = 0;
    u.source = kOnce;
    u.onceAt = 0;
    if (mode == 1)
        u.e().crossfadeAllDivisionChanges = false; // the b13 start
    if (mode == 2) {                                // ideal: already on the target
        u.e().lastDivision = div;
        u.e().delay.delay = 24000.f * dub::Engine::delayBeats(div);
    }
    out.clear();
    for (long k = 0; k < u.blocksFor(6.0); ++k) {
        u.block();
        if (k == 0) {
            *switchedAtStart = u.e().delay.switching();
            *oldHead = u.e().delay.oldDelay;
        }
        for (int i = 0; i < 24; ++i) {
            out.push_back(u.outL[i]);
            out.push_back(u.outR[i]);
        }
    }
}
static void startupTest() {
    begin("T12");
    for (int fb : {70, 110})
        for (int div : {0, 5, 9}) {
            std::vector<float> o[3];
            bool sw[3];
            float old[3];
            for (int m = 0; m < 3; ++m)
                startRun(div, fb, m, o[m], &sw[m], &old[m]);
            double e0 = 0, e1 = 0, sig = 0;
            for (size_t i = 0; i < o[0].size(); ++i) {
                e0 += std::pow((double)o[0][i] - o[2][i], 2);
                e1 += std::pow((double)o[1][i] - o[2][i], 2);
                sig += (double)o[2][i] * o[2][i];
            }
            const bool fromCleared = sw[0] && old[0] < 2.f;
            EXPECT(!fromCleared);
            std::printf("     preset Delay division %d, fb %3d, chord at 0 s: b15 start %s (old head "
                        "at %.0f samples); deviation from an ideal start over 6 s: b15 %.1f dB, b13 "
                        "start (glide from 1 sample) %.1f dB, relative to the signal\n",
                        div, fb, sw[0] ? "HEAD-SWITCHES from the cleared position" : "no switch", old[0],
                        10 * std::log10(e0 / sig), 10 * std::log10(e1 / sig));
        }
    std::printf("     division 4 (the init default) starts without a switch; the effect is small (see "
                "the dB), but in hold it stays in the loop, and the hold DC blocker is excited (see "
                "test_step3 R8, which assumes an exactly silent line).\n");
    verdict("start-up: no head switch from the cleared read position for a preset whose Delay "
            "division is not 1/8 dotted");
}

} // namespace st6

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    st6::soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    st6::makeChord(30.0);
    std::vector<std::string> only;
    for (int i = 1; i < argc; ++i)
        if (argv[i][0] == 'T')
            only.push_back(argv[i]);
    auto want = [&](const char *t) {
        return only.empty() || std::find(only.begin(), only.end(), t) != only.end();
    };
    auto t0 = std::chrono::steady_clock::now();
    if (want("T10")) st6::tableTest();
    if (want("T7")) st6::recallTest();
    if (want("T1")) st6::bypassTest();
    if (want("T2")) st6::offPathTest();
    if (want("T3")) st6::zipTest();
    if (want("T4")) st6::holdTest();
    if (want("T5")) st6::transitionTest();
    if (want("T6")) st6::stormTest();
    if (want("T11")) st6::handSwitchTest();
    if (want("T12")) st6::startupTest();
    if (want("T8") && (st6::soak || !only.empty())) st6::soundRenders();
    if (want("T9") && (st6::soak || !only.empty())) st6::cpuEstimate();
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%s: %ld checks, %d failed (%.0f s)\n", failures ? "FAILED test_step6" : "PASSED test_step6",
                checks, failures, s);
    return failures ? 1 : 0;
}
