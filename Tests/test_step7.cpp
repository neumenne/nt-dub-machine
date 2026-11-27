// Host tests for build b16 (plan step 7): own controls (hasCustomUi / customUi / setupUi), the
// full-screen display (draw, history_step, level15) and the Clear fix in Engine::prepare
// (docs/design/step7-ui.md is the spec).
//
// Through the real adapter (Source/main.cpp, firmware faked by Tests/nt_fake.h incl. the UI
// setter, NT_requestSetupUi and NT_drawShapeI) and at the engine, against the frozen b15 engine
// and delay (Tests/refb15). Build with -ffp-contract=off: U12 / U13 compare with b15 bit by bit.
//
// White box: `class` and `private` are redefined while the sources are included (as in
// test_step6.cpp), so the head of the delay and the adapter's history can be read.
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2 (5 minutes
// with FEEDBACK at 110 % through the pot, longer random UI storms, the CPU estimate) and writes
// Tests/out/step7_*.wav.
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
#include "refb15/DubDelay.cpp"
#include "refb15/Engine.cpp"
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

namespace st7 {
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
enum { kSr = 48000 };
static const double kPi = 3.14159265358979323846, kFs = 5.18;
static const float kNaN = std::numeric_limits<float>::quiet_NaN(),
                   kInf = std::numeric_limits<float>::infinity();
static bool subnormal(float v) {
    return v != 0.f && std::fabs(v) < FLT_MIN;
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
enum Source { kSilence, kChord, kGated, kStab, kNoise, kDc, kClicks, kSources };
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

// ---- one plug-in instance with its host ---------------------------------------------------------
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
    fake::Instance host;
    bool attached = false;
    std::function<float(long)> duckCv; // on bus 6 when set (Duck CV input routed there)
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
        v[pClock] = 0;
        v[pOutputMode] = 1; // replace: the output buses carry only the plug-in
        a->v = v;
        buses.assign((size_t)kNT_lastBus * frames, 0.f);
    }
    ~Unit() {
        if (attached)
            fake::detach(&host);
    }
    void attach(int delay = 0, int uiDelay = 0, int32_t index = 5) {
        host.algorithm = a;
        host.v = v;
        host.table = parameters;
        host.numParameters = pCount;
        host.index = index;
        host.delay = delay;
        host.uiDelay = uiDelay;
        fake::attach(&host);
        attached = true;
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
    void block() {
        if (attached)
            host.beginBlock();
        std::fill(buses.begin(), buses.end(), 0.f);
        for (int i = 0; i < frames; ++i) {
            Stereo s = signal(source, pos + i, noise);
            buses[(size_t)i] = s.l, buses[(size_t)frames + i] = s.r;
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
    // The host's side of the controls: one customUi() call.
    void ui(uint32_t controls, uint32_t lastButtons = 0, float p0 = .5f, float p1 = .5f,
            float p2 = .5f, int encL = 0, int encR = 0) {
        _NT_uiData d;
        std::memset(&d, 0, sizeof d);
        d.pots[0] = p0, d.pots[1] = p1, d.pots[2] = p2;
        d.controls = (uint16_t)controls;
        d.lastButtons = (uint16_t)lastButtons;
        d.encoders[0] = (int8_t)encL, d.encoders[1] = (int8_t)encR;
        fac->customUi(a, d);
    }
    void press(uint32_t button) { // a press and its release, as two calls
        ui(button, 0);
        ui(0, button);
    }
    bool draw() {
        fake::clearScreen();
        return fac->draw(a);
    }
    size_t uiCalls() const {
        return host.uiCalls.size();
    }
};

// ---- an engine with its own memory, prepare() every `frames` samples -------------------------
template <class E> struct Rig {
    std::vector<float> mem, rev;
    E e;
    long n = 0;
    int frames;
    Rig(const Rig &) = delete;
    explicit Rig(bool reverb = true, int frames_ = 24, int loopSeconds = 4)
        : mem((size_t)(loopSeconds + 6) * kSr * 2 + 32, 0.f),
          rev(reverb ? dub::PlateReverb::floatsNeeded((float)kSr) + 32 : 0, 12345.f),
          frames(frames_) {
        e.init(mem.data() + 16, (uint32_t)(loopSeconds * kSr), 6u * kSr, (float)kSr,
               reverb ? rev.data() + 16 : nullptr);
    }
    Stereo step(Stereo in, float du = 0) {
        if (n % frames == 0)
            e.prepare();
        ++n;
        return e.process(in, 0, 0, 0, du, 0);
    }
};
typedef Rig<dub::Engine> Rig16;
typedef Rig<refb15::Engine> Rig15;

// 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V, with the usual measurements.
static void writeWav(const char *name, const std::vector<float> &lr, const char *what) {
    std::string path = std::string("out/") + name + ".wav";
    size_t n = lr.size() / 2;
    double peak = 0, sum = 0, mean = 0, ll = 0, rr = 0, cross = 0, jump = 0;
    long badN = 0, tinyN = 0;
    for (size_t i = 0; i < n; ++i) {
        float l = lr[2 * i], r = lr[2 * i + 1];
        if (!std::isfinite(l) || !std::isfinite(r)) {
            ++badN;
            continue;
        }
        tinyN += subnormal(l) + subnormal(r);
        peak = std::fmax(peak, std::fmax(std::fabs(l), std::fabs(r)));
        sum += (double)l * l + (double)r * r;
        mean += l + r;
        ll += (double)l * l, rr += (double)r * r, cross += (double)l * r;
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
    double corr = ll > 0 && rr > 0 ? cross / std::sqrt(ll * rr) : 0;
    std::printf("     WAV Tests/%s | %.1f s | peak %.2f dBFS | RMS %.1f dBFS | DC %.4f V | largest "
                "jump %.3f V | corr %.2f | NaN/Inf %ld | denormals %ld | %s\n",
                path.c_str(), (double)n / kSr, 20 * std::log10(std::fmax(peak, 1e-9) / kFs),
                10 * std::log10(std::fmax(sum / (2.0 * n), 1e-18) / (kFs * kFs)), mean / (2.0 * n),
                jump, corr, badN, tinyN, what);
}

// =================================================================================================
// U1: hasCustomUi bits and the factory entries.
static void bitsTest() {
    begin("U1");
    Unit u;
    EXPECT(u.fac->hasCustomUi && u.fac->customUi && u.fac->setupUi && u.fac->draw);
    const uint32_t bits = u.fac->hasCustomUi(u.a);
    const uint32_t want = kNT_encoderL | kNT_encoderR | kNT_encoderButtonL | kNT_potL | kNT_potC |
                          kNT_potR | kNT_potButtonC | kNT_button1 | kNT_button2;
    EXPECT(bits == want);
    // Left to the host (menu navigation): right encoder press, pot presses L/R, buttons 3 and 4.
    EXPECT(!(bits & (kNT_encoderButtonR | kNT_potButtonL | kNT_potButtonR | kNT_button3 |
                     kNT_button4)));
    std::printf("     hasCustomUi = 0x%04x (want 0x%04x)\n", bits, want);
    verdict("hasCustomUi: encoders L/R, encoder L press, pots L/C/R, pot C press, buttons 1/2; the "
            "host keeps encoder R press, pot L/R presses, buttons 3/4");
}

// =================================================================================================
// U2: encoders. Left: SOUND +-1 clamped to 0..7. Right: MIX +-1 clamped to 0..100. Every write
// through NT_setParameterFromUi with the offset (the fake reports offset 1 and counts misses).
static void encoderTest() {
    begin("U2");
    Unit u;
    u.attach();
    struct Case {
        int p, from, step, want;
    } cases[] = {{pSound, 7, 1, 7},   {pSound, 7, -1, 6}, {pSound, 0, -1, 0}, {pSound, 3, 1, 4},
                 {pSound, 12, -1, 7}, {pMix, 50, 1, 51},  {pMix, 100, 1, 100}, {pMix, 0, -1, 0},
                 {pMix, 37, -1, 36}};
    int wrong = 0;
    for (const Case &c : cases) {
        u.v[c.p] = (int16_t)c.from;
        size_t before = u.uiCalls();
        u.ui(c.p == pSound ? kNT_encoderL : kNT_encoderR, 0, .5f, .5f, .5f,
             c.p == pSound ? c.step : 0, c.p == pMix ? c.step : 0);
        bool ok = u.uiCalls() == before + 1 && u.host.uiCalls.back().parameter == c.p &&
                  u.host.uiCalls.back().value == c.want && u.v[c.p] == c.want;
        wrong += !ok;
        if (!ok)
            std::printf("     %s from %d by %+d: got %d\n", c.p == pSound ? "SOUND" : "MIX", c.from,
                        c.step, u.v[c.p]);
    }
    // No movement, no write.
    size_t before = u.uiCalls();
    u.ui(0, 0, .5f, .5f, .5f, 0, 0);
    EXPECT(u.uiCalls() == before);
    EXPECT(wrong == 0 && u.host.faults == 0 && fake::strayCalls == 0 && u.host.calls.empty());
    // An instance the host does not know (index -1): nothing is written anywhere.
    {
        Unit w;
        long total = fake::totalCalls;
        w.ui(kNT_potL | kNT_potC | kNT_potR | kNT_button1 | kNT_button2 | kNT_potButtonC, 0, 0, 1,
             1, 1, 1);
        EXPECT(fake::totalCalls == total);
    }
    verdict("left encoder SOUND +-1 within 0..7 (garbage 12 -> 7), right encoder MIX +-1 within "
            "0..100; offset right, no faults; no writes for an unknown instance");
}

// =================================================================================================
// U3: pots. Only a pot the host reports as changed is written (soft takeover). TONE -100..100,
// FEEDBACK 0..110, SPACE 0..100, rounded; ends exact; out-of-range and non-finite pots clamp.
static int potWant(int which, float pot) {
    float p = std::isfinite(pot) ? std::fmin(1.f, std::fmax(0.f, pot)) : 0.f;
    if (which == 0)
        return (int)(p * 200.f + .5f) - 100;
    if (which == 1)
        return (int)(p * 110.f + .5f);
    return (int)(p * 100.f + .5f);
}
static void potTest() {
    begin("U3");
    Unit u;
    u.attach();
    const int param[3] = {pTone, pFeedback, pSpace};
    const uint32_t bit[3] = {kNT_potL, kNT_potC, kNT_potR};
    long wrong = 0, nonMonotonic = 0, outOfRange = 0;
    for (int w = 0; w < 3; ++w) {
        int last = -1000;
        for (int k = 0; k <= 1000; ++k) {
            float p = k / 1000.f;
            float pots[3] = {.5f, .5f, .5f};
            pots[w] = p;
            u.ui(bit[w], 0, pots[0], pots[1], pots[2]);
            const int got = u.v[param[w]];
            wrong += got != potWant(w, p);
            nonMonotonic += got < last;
            outOfRange += got < parameters[param[w]].min || got > parameters[param[w]].max;
            last = got;
        }
    }
    // Ends and garbage.
    struct End {
        int w;
        float pot;
        int want;
    } ends[] = {{0, 0.f, -100}, {0, 1.f, 100},  {0, .5f, 0},     {1, 0.f, 0},     {1, 1.f, 110},
                {1, 100.f / 110.f, 100}, {2, 0.f, 0}, {2, 1.f, 100}, {0, -.3f, -100}, {0, 1.7f, 100},
                {1, 2.f, 110}, {2, -5.f, 0}, {0, kNaN, -100}, {1, kNaN, 0}, {2, kNaN, 0},
                {1, kInf, 0},  {1, -kInf, 0}};
    int endWrong = 0;
    for (const End &x : ends) {
        float pots[3] = {.5f, .5f, .5f};
        pots[x.w] = x.pot;
        u.ui(bit[x.w], 0, pots[0], pots[1], pots[2]);
        if (u.v[param[x.w]] != x.want) {
            ++endWrong;
            std::printf("     pot %d at %g: got %d, want %d\n", x.w, x.pot, u.v[param[x.w]], x.want);
        }
    }
    // A pot that is not reported as changed is not written, even if it is far from the value.
    u.v[pTone] = 20, u.v[pFeedback] = 70, u.v[pSpace] = 30;
    size_t before = u.uiCalls();
    u.ui(kNT_encoderL | kNT_encoderR, 0, 0.f, 1.f, 1.f);
    EXPECT(u.uiCalls() == before && u.v[pTone] == 20 && u.v[pFeedback] == 70 && u.v[pSpace] == 30);
    // Three pots in one call: three writes.
    before = u.uiCalls();
    u.ui(kNT_potL | kNT_potC | kNT_potR, 0, .25f, .75f, .1f);
    EXPECT(u.uiCalls() == before + 3 && u.v[pTone] == -50 && u.v[pFeedback] == 83 &&
           u.v[pSpace] == 10);
    EXPECT(wrong == 0 && nonMonotonic == 0 && outOfRange == 0 && endWrong == 0 &&
           u.host.faults == 0);
    std::printf("     3 x 1001 pot positions: %ld off the rounding, %ld steps down, %ld out of "
                "range; %d of %zu ends / garbage wrong\n",
                wrong, nonMonotonic, outOfRange, endWrong, sizeof ends / sizeof ends[0]);
    std::printf("     REPORT U3: a NaN / Inf pot is read as 0, i.e. TONE -100 (darkest), "
                "FEEDBACK 0, SPACE 0 (the firmware is not expected to send one)\n");
    verdict("pots: TONE -100..100, FEEDBACK 0..110 (100 % at 0.909), SPACE 0..100, rounded, "
            "monotonic, ends exact, garbage clamped; unreported pots never written");
}

// =================================================================================================
// U4: centre pot press cycles EVOLVE: Off -> Slow (50, 32 bars) -> Fast (100, 8 bars) -> Off.
static void evolveTest() {
    begin("U4");
    Unit u;
    u.attach();
    EXPECT(u.v[pEvolve] == 0);
    int seq[8][2];
    for (int k = 0; k < 8; ++k) {
        u.press(kNT_potButtonC);
        seq[k][0] = u.v[pEvolve], seq[k][1] = u.v[pEvolveRate];
    }
    EXPECT(seq[0][0] == 50 && seq[0][1] == 3);
    EXPECT(seq[1][0] == 100 && seq[1][1] == 1);
    EXPECT(seq[2][0] == 0);
    EXPECT(seq[3][0] == 50 && seq[3][1] == 3 && seq[4][0] == 100 && seq[4][1] == 1 &&
           seq[5][0] == 0 && seq[6][0] == 50 && seq[7][0] == 100);
    // Holding the press (controls and lastButtons both set) changes nothing.
    size_t before = u.uiCalls();
    for (int k = 0; k < 10; ++k)
        u.ui(kNT_potButtonC, kNT_potButtonC);
    EXPECT(u.uiCalls() == before);
    // A release alone changes nothing.
    u.ui(0, kNT_potButtonC);
    EXPECT(u.uiCalls() == before);
    // The mode is read from the values: EVOLVE 30 at 64 bars is Slow -> Fast; EVOLVE 70 at 4 bars
    // is Fast -> Off; EVOLVE 0 at any rate is Off -> Slow.
    u.v[pEvolve] = 30, u.v[pEvolveRate] = 4;
    u.press(kNT_potButtonC);
    EXPECT(u.v[pEvolve] == 100 && u.v[pEvolveRate] == 1);
    u.v[pEvolve] = 70, u.v[pEvolveRate] = 0;
    u.press(kNT_potButtonC);
    EXPECT(u.v[pEvolve] == 0);
    u.v[pEvolve] = 0, u.v[pEvolveRate] = 0;
    u.press(kNT_potButtonC);
    EXPECT(u.v[pEvolve] == 50 && u.v[pEvolveRate] == 3);
    EXPECT(u.host.faults == 0);
    std::printf("     presses from defaults: %d/%d, %d/%d, %d, %d/%d ... (EVOLVE / rate index)\n",
                seq[0][0], seq[0][1], seq[1][0], seq[1][1], seq[2][0], seq[3][0], seq[3][1]);
    verdict("centre pot press: Off -> Slow (50, 32 bars) -> Fast (100, 8 bars) -> Off, mode read "
            "from the values; holding or releasing does nothing");
}

// =================================================================================================
// U5: button 1 = THROW while held; button 2 toggles Freeze.
static void buttonTest() {
    begin("U5");
    {
        Unit u;
        u.attach();
        u.source = kChord;
        u.run(u.blocksFor(1.0));
        u.ui(kNT_button1, 0); // press
        EXPECT(u.v[pThrow] == 1);
        size_t before = u.uiCalls();
        float level = 0;
        for (int k = 0; k < 400; ++k) { // held for 0.2 s, the host keeps calling
            u.ui(kNT_button1, kNT_button1);
            u.block();
            level = fmaxf(level, u.e().throwLevel());
        }
        EXPECT(u.uiCalls() == before && u.v[pThrow] == 1 && level > .5f);
        u.ui(0, kNT_button1); // release
        EXPECT(u.v[pThrow] == 0);
        u.run(u.blocksFor(.5));
        EXPECT(u.e().throwLevel() < .01f);
        // A missed release: the next call without button 1 held ends THROW.
        u.ui(kNT_button1, 0);
        EXPECT(u.v[pThrow] == 1);
        u.ui(kNT_encoderR, 0, .5f, .5f, .5f, 0, 1); // another control, button 1 not held
        EXPECT(u.v[pThrow] == 0);
        // setupUi (our screen comes back) ends a THROW held by button.
        u.ui(kNT_button1, 0);
        _NT_float3 pots;
        u.fac->setupUi(u.a, pots);
        EXPECT(u.v[pThrow] == 0);
        // THROW set from the menu is left alone by customUi and setupUi.
        u.v[pThrow] = 1;
        before = u.uiCalls();
        u.ui(0, 0);
        u.ui(kNT_encoderR, 0, .5f, .5f, .5f, 0, 1);
        u.fac->setupUi(u.a, pots);
        bool menuKept = u.v[pThrow] == 1;
        for (size_t k = before; k < u.uiCalls(); ++k)
            menuKept = menuKept && u.host.uiCalls[k].parameter != pThrow;
        EXPECT(menuKept);
        u.v[pThrow] = 0;
        EXPECT(u.host.faults == 0 && u.bad == 0);
        std::printf("     THROW: press 1, held 0.2 s (no writes, envelope %.2f), release 0; missed "
                    "release and setupUi end it; menu THROW kept: %s\n",
                    level, menuKept ? "yes" : "NO");
    }
    {
        Unit u;
        u.attach();
        int seq[4];
        for (int k = 0; k < 4; ++k) {
            u.ui(kNT_button2, 0);
            for (int h = 0; h < 5; ++h) // held: no repeat
                u.ui(kNT_button2, kNT_button2);
            u.ui(0, kNT_button2);
            seq[k] = u.v[pFreeze];
        }
        EXPECT(seq[0] == 1 && seq[1] == 0 && seq[2] == 1 && seq[3] == 0);
        EXPECT(u.uiCalls() == 4 && u.host.faults == 0);
        u.ui(kNT_button2, 0);
        u.block();
        EXPECT(u.e().frozen());
        u.ui(0, kNT_button2);
        u.ui(kNT_button2, 0);
        u.block();
        EXPECT(!u.e().frozen());
        std::printf("     Freeze toggles: %d %d %d %d (4 writes for 4 presses incl. holds)\n", seq[0],
                    seq[1], seq[2], seq[3]);
    }
    verdict("button 1: THROW 1 on press, 0 on release, on a missed release and in setupUi, menu "
            "THROW untouched; button 2: Freeze toggles once per press");
}

// =================================================================================================
// U6: left encoder press reloads the selected sound at once; ignored in the 0.5 s start latch.
static void reloadTest() {
    begin("U6");
    long restBlocks = (long)(.15 * kSr / 24);
    {
        Unit u;
        u.attach();
        u.source = kChord;
        u.run(u.blocksFor(.7));
        u.v[pSound] = 0; // Fog, by value: recall after the 150 ms rest
        u.run(u.blocksFor(.5));
        EXPECT(u.v[pMix] == 45 && u.v[pTone] == -35);
        u.v[pMix] = 12, u.v[pTone] = 80; // edited by hand
        u.ui(kNT_encoderButtonL, 0);
        u.ui(0, kNT_encoderButtonL);
        long blocks = 0;
        while ((u.v[pMix] != 45 || u.v[pTone] != -35) && blocks < 2000)
            u.block(), ++blocks;
        EXPECT(blocks >= 1 && blocks <= 8 && blocks < restBlocks);
        std::printf("     press on Fog (MIX 12, TONE 80 edited): back to 45 / -35 after %ld blocks "
                    "(%.1f ms; the rest by value is %ld blocks)\n",
                    blocks, blocks * 24e3 / kSr, restBlocks);
        // Init too.
        u.v[pSound] = 7;
        u.run(u.blocksFor(.5));
        u.v[pMix] = 99;
        u.press(kNT_encoderButtonL);
        u.run(10);
        EXPECT(u.v[pMix] == parameters[pMix].def);
        // Holding the press does not repeat; a selected but not yet rested sound loads at once.
        u.v[pMix] = 99;
        u.ui(kNT_encoderButtonL, kNT_encoderButtonL);
        u.run(10);
        EXPECT(u.v[pMix] == 99);
        u.v[pSound] = 6; // Clean (MIX 30), pressed before the 150 ms rest is over
        u.run(2);
        u.press(kNT_encoderButtonL);
        u.run(10);
        EXPECT(u.v[pMix] == 30);
        EXPECT(u.host.faults == 0 && u.bad == 0);
    }
    {
        // In the start latch: a loading preset stays intact. SOUND says Fog, the values are the
        // preset's own (MIX 12); a press at 0.1 s and one at 0.45 s are dropped.
        Unit u;
        u.attach();
        u.v[pSound] = 0, u.v[pMix] = 12;
        u.run(u.blocksFor(.1));
        u.press(kNT_encoderButtonL);
        u.run(u.blocksFor(.35));
        u.press(kNT_encoderButtonL);
        u.run(u.blocksFor(1.0));
        EXPECT(u.v[pMix] == 12 && u.host.calls.empty() && !u.a->reloadWanted);
        // After the latch a press works.
        u.press(kNT_encoderButtonL);
        u.run(10);
        EXPECT(u.v[pMix] == 45);
        // A press before the very first step() (reloadWanted set before started) is dropped too.
        Unit w;
        w.attach();
        w.v[pSound] = 0, w.v[pMix] = 12;
        w.press(kNT_encoderButtonL);
        w.run(w.blocksFor(1.0));
        EXPECT(w.v[pMix] == 12 && w.host.calls.empty());
        std::printf("     presses at 0 s, 0.1 s and 0.45 s (start latch): dropped, preset intact; "
                    "after the latch: reloads\n");
    }
    verdict("left encoder press reloads the selected sound within a few blocks (no 150 ms rest), "
            "also Init and a not yet rested sound; dropped during the 0.5 s start latch");
}

// =================================================================================================
// U7: setupUi round trip. The pots setupUi reports, fed back as pot moves, give the same values.
static void setupTest() {
    begin("U7");
    Unit u;
    u.attach();
    long wrong = 0, outside = 0;
    for (int w = 0; w < 3; ++w) {
        const int p = w == 0 ? pTone : (w == 1 ? pFeedback : pSpace);
        const uint32_t bit = w == 0 ? kNT_potL : (w == 1 ? kNT_potC : kNT_potR);
        for (int x = parameters[p].min; x <= parameters[p].max; ++x) {
            u.v[p] = (int16_t)x;
            _NT_float3 pots = {-1, -1, -1};
            u.fac->setupUi(u.a, pots);
            outside += !(pots[w] >= 0.f && pots[w] <= 1.f);
            u.v[p] = (int16_t)(x == 0 ? 1 : 0); // move away, then the pot brings it back
            float q[3] = {.5f, .5f, .5f};
            q[w] = pots[w];
            u.ui(bit, 0, q[0], q[1], q[2]);
            wrong += u.v[p] != x;
        }
    }
    u.v[pTone] = -100, u.v[pFeedback] = 110, u.v[pSpace] = 100;
    _NT_float3 pots;
    u.fac->setupUi(u.a, pots);
    EXPECT(pots[0] == 0.f && pots[1] == 1.f && pots[2] == 1.f);
    EXPECT(wrong == 0 && outside == 0 && u.host.faults == 0);
    std::printf("     TONE 201, FEEDBACK 111, SPACE 101 values: %ld not reproduced by their own "
                "pot position, %ld positions outside 0..1\n",
                wrong, outside);
    verdict("setupUi reports TONE / FEEDBACK / SPACE as pot positions in 0..1 that map back to the "
            "same value for every value");
}

// =================================================================================================
// U8: soft takeover. draw() asks for setupUi once when TONE / FEEDBACK / SPACE moved under the
// pots (recall, menu); never for our own pot writes, even if they land a frame late.
static void requestTest() {
    begin("U8");
    // (a) defaults, nothing moves: no request.
    {
        Unit u;
        u.attach();
        long r0 = fake::setupUiRequests;
        for (int k = 0; k < 30; ++k)
            u.run(66), u.draw();
        EXPECT(fake::setupUiRequests == r0);
    }
    // (b) a recall of Fog (TONE -35, FEEDBACK 70, SPACE 45) with the display at 30 fps: once.
    long at30 = -1, atEvery = -1, after = -1;
    {
        Unit u;
        u.attach();
        u.run(u.blocksFor(.7));
        u.draw();
        long r0 = fake::setupUiRequests;
        u.v[pSound] = 0;
        for (int k = 0; k < 15; ++k) // 1 s
            u.run(66), u.draw();
        at30 = fake::setupUiRequests - r0;
        _NT_float3 pots;
        u.fac->setupUi(u.a, pots); // the host answers
        EXPECT(std::fabs(pots[0] - .325f) < 1e-6f && std::fabs(pots[1] - 70.f / 110.f) < 1e-6f &&
               std::fabs(pots[2] - .45f) < 1e-6f);
        r0 = fake::setupUiRequests;
        for (int k = 0; k < 30; ++k)
            u.run(66), u.draw();
        after = fake::setupUiRequests - r0;
    }
    // (c) the same recall with a draw after every block (worst case for the count).
    long framesMoved = 0;
    {
        Unit u;
        u.attach();
        u.run(u.blocksFor(.7));
        u.draw();
        long r0 = fake::setupUiRequests;
        u.v[pSound] = 0;
        int16_t last[3] = {u.v[pTone], u.v[pFeedback], u.v[pSpace]};
        for (long k = 0; k < u.blocksFor(1.0); ++k) {
            u.block();
            const int16_t now[3] = {u.v[pTone], u.v[pFeedback], u.v[pSpace]};
            framesMoved += std::memcmp(now, last, sizeof now) != 0;
            std::memcpy(last, now, sizeof now);
            u.draw();
        }
        atEvery = fake::setupUiRequests - r0;
    }
    EXPECT(at30 == 1 && after == 0);
    EXPECT(atEvery >= 1 && atEvery <= framesMoved);
    // (d) our own pot writes: never a request. d1: random interleaving with the write landing
    // inside the call (the fake's default). d2: single moves landing one frame late. d3: a
    // continuous turn, one write per frame, each landing one frame late (after that frame's
    // draw, before the next one): the design says "never, even if it lands a frame late".
    long ownRequests = 0, isolatedLate = 0, turnLate = 0;
    {
        Unit u;
        u.attach(0, 1); // a UI write lands at the next block
        u.run(u.blocksFor(.7));
        u.draw();
        long r0 = fake::setupUiRequests;
        for (int k = 0; k < 100; ++k) {
            u.ui(kNT_potC, 0, .5f, (k % 2 ? 40.f : 80.f) / 110.f, .5f); // customUi, then draw
            u.draw();
            u.run(66); // the value lands in the first block
            u.draw();
            u.run(66);
        }
        isolatedLate = fake::setupUiRequests - r0;
    }
    {
        Unit u;
        u.attach(0, 1);
        u.run(u.blocksFor(.7));
        u.draw();
        long r0 = fake::setupUiRequests;
        for (int k = 0; k <= 100; ++k) { // FEEDBACK turned from 10 to 110, one step per frame
            u.ui(kNT_potC, 0, .5f, (10 + k) / 110.f, .5f);
            u.draw();
            u.run(66);
        }
        turnLate = fake::setupUiRequests - r0;
    }
    for (int uiDelay : {0}) {
        Unit u;
        u.attach(0, uiDelay);
        u.run(u.blocksFor(.7));
        u.draw();
        long r0 = fake::setupUiRequests;
        Rng r(91u + uiDelay);
        float pos = .5f;
        for (int k = 0; k < 3000; ++k) {
            pos = std::fmin(1.f, std::fmax(0.f, pos + .01f * r.bipolar()));
            const int w = r.range(0, 2);
            const uint32_t bit = w == 0 ? kNT_potL : (w == 1 ? kNT_potC : kNT_potR);
            u.ui(bit, 0, pos, pos, pos);
            if (r.range(0, 1))
                u.block();
            if (r.range(0, 2) == 0)
                u.draw();
        }
        u.run(10);
        u.draw();
        ownRequests += fake::setupUiRequests - r0;
        if (fake::setupUiRequests - r0)
            std::printf("     own pot writes (UI write lands after %d blocks): %ld "
                        "requests\n",
                        uiDelay, fake::setupUiRequests - r0);
    }
    EXPECT(ownRequests == 0 && isolatedLate == 0);
    EXPECT(turnLate == 0);
    if (turnLate)
        std::printf("     FINDING U8: a continuous pot turn whose writes land one frame late (after the "
                    "draw of their frame) asks for setupUi %ld times in 101 frames: in draw() the "
                    "value now (the previous write) differs from seen and from synced (already the "
                    "newer write). On the NT every request re-syncs the pots (soft takeover "
                    "restarts) while the knob is being turned. Harmless only if the firmware's "
                    "NT_setParameterFromUi writes v[] before draw() runs.\n",
                    turnLate);
    // (e) a change from the menu: one request, then quiet; the answer re-syncs.
    long menu = -1, menuAfter = -1;
    {
        Unit u;
        u.attach();
        u.run(10);
        u.draw();
        long r0 = fake::setupUiRequests;
        u.v[pSpace] = 77;
        u.draw();
        menu = fake::setupUiRequests - r0;
        _NT_float3 pots;
        u.fac->setupUi(u.a, pots);
        u.draw();
        u.draw();
        menuAfter = fake::setupUiRequests - r0 - menu;
        EXPECT(std::fabs(pots[2] - .77f) < 1e-6f);
    }
    EXPECT(menu == 1 && menuAfter == 0);
    std::printf("     requests: defaults 0; Fog recall at 30 fps %ld (afterwards %ld); with a draw "
                "after every block %ld (values moved in %ld frames); own pot writes: random "
                "interleaving (lands in the call) %ld, single moves landing a frame late %ld, a "
                "continuous turn landing a frame late %ld; menu SPACE 77: %ld, afterwards %ld\n",
                at30, after, atEvery, framesMoved, ownRequests, isolatedLate, turnLate, menu,
                menuAfter);
    verdict("NT_requestSetupUi once after a recall (30 fps) and once after a menu change; never "
            "for our own pot writes (landing in the call; single moves and a continuous turn "
            "landing one frame late)");
}

// =================================================================================================
// U9: display. draw returns true; every text anchor and shape inside 256 x 64, colours 0..15;
// layout of line 1 and the tags; bounded work per frame.
struct Screen {
    long outside = 0, badColour = 0, maxShapes = 0, maxTexts = 0, tagOverflow = 0, frames = 0;
    long falseReturn = 0;
    void check(bool returned) {
        ++frames;
        falseReturn += !returned;
        for (const fake::Shape &s : fake::shapes) {
            outside += s.x0 < 0 || s.x0 > 255 || s.x1 < 0 || s.x1 > 255 || s.y0 < 0 || s.y0 > 63 ||
                       s.y1 < 0 || s.y1 > 63;
            badColour += s.colour < 0 || s.colour > 15;
        }
        int tags = 0;
        for (const fake::Text &t : fake::drawn) {
            // A rough text box: tiny 4 px per character, normal 6 px (generous), height 5 / 8.
            const int w = (int)t.s.size() * (t.size == kNT_textTiny ? 4 : 6);
            const int x0 = t.align == kNT_textRight ? t.x - w : (t.align == kNT_textCentre ? t.x - w / 2 : t.x);
            const int h = t.size == kNT_textTiny ? 5 : 8;
            outside += x0 < -1 || x0 + w > 257 || t.y - h < -1 || t.y > 63;
            badColour += t.colour < 0 || t.colour > 15;
            if (t.x == 222 && t.y >= 18) {
                ++tags;
                tagOverflow += t.y > 50;
            }
        }
        tagOverflow += tags > 5;
        maxShapes = std::max(maxShapes, (long)fake::shapes.size());
        maxTexts = std::max(maxTexts, (long)fake::drawn.size());
    }
};
static void displayTest() {
    begin("U9");
    Screen sc;
    {
        Unit u;
        u.attach();
        u.source = kChord;
        u.run(u.blocksFor(.7));
        bool r = u.draw();
        sc.check(r);
        const fake::Text *name = fake::textAt(0, 8), *label = fake::textAt(255, 7),
                         *tempo = fake::textAt(118, 8), *bpm = fake::textAt(121, 8);
        EXPECT(name && name->s == "Init" && name->colour == 15 && name->size == kNT_textNormal);
        EXPECT(label && label->s == "0.3 b21" && label->colour == 4 && label->size == kNT_textTiny &&
               label->align == kNT_textRight);
        EXPECT(tempo && tempo->s == "120" && tempo->align == kNT_textRight && bpm && bpm->s == "BPM");
        // Bottom labels and bars: four boxes, the FDBK mark at 100 %.
        int boxes = 0, marks = 0;
        for (const fake::Shape &s : fake::shapes) {
            boxes += s.shape == kNT_box && s.y0 == 56 && s.y1 == 62;
            marks += s.shape == kNT_line && s.y0 == 55 && s.y1 == 63;
        }
        EXPECT(boxes == 4 && marks == 1);
        const char *labels[4] = {"TONE", "FDBK", "SPACE", "MIX"};
        for (int k = 0; k < 4; ++k) {
            const fake::Text *t = fake::textAt(64 * k, 62);
            EXPECT(t && t->s == labels[k] && t->size == kNT_textTiny);
        }
        // Unipolar bars draw nothing at 0, a bar at the top; TONE 0 draws nothing, +-100 a bar.
        auto barRects = [&](int x) {
            int n = 0;
            for (const fake::Shape &s : fake::shapes)
                n += s.shape == kNT_rectangle && s.y0 == 58 && s.x0 >= x + 24 && s.x1 <= x + 60;
            return n;
        };
        u.v[pSpace] = 0, u.v[pMix] = 0, u.v[pFeedback] = 0, u.v[pTone] = 0;
        u.draw();
        EXPECT(barRects(0) == 0 && barRects(64) == 0 && barRects(128) == 0 && barRects(192) == 0);
        u.v[pSpace] = 100, u.v[pMix] = 100, u.v[pFeedback] = 110, u.v[pTone] = -100;
        u.draw();
        sc.check(true);
        EXPECT(barRects(0) == 1 && barRects(64) == 1 && barRects(128) == 1 && barRects(192) == 1);
        u.v[pTone] = 100;
        u.draw();
        sc.check(true);
        EXPECT(barRects(0) == 1);
        for (int i = 0; i < pCount; ++i)
            u.v[i] = parameters[i].def;
        u.v[pClock] = 0, u.v[pOutputMode] = 1;
        // External clock without pulses: EXT WAIT, then EXT LOST after 2 s.
        u.v[pClockSource] = 1;
        u.run(10);
        u.draw();
        const fake::Text *ext = fake::textAt(142, 7);
        EXPECT(ext && ext->s == "EXT WAIT" && ext->size == kNT_textTiny);
        u.run(u.blocksFor(2.5));
        u.draw();
        ext = fake::textAt(142, 7);
        EXPECT(ext && ext->s == "EXT LOST" && ext->colour == 15);
        u.v[pClockSource] = 0;
        u.run(2);
        u.draw();
        EXPECT(!fake::textAt(142, 7));
        // State word.
        auto state = [&]() {
            u.draw();
            const fake::Text *t = fake::textAt(222, 8);
            return t ? t->s : std::string("<none>");
        };
        std::string s0 = state();
        u.v[pFreeze] = 1;
        u.run(2);
        std::string s1 = state();
        u.v[pFreeze] = 0;
        u.v[pRun] = 0;
        u.run(2);
        std::string s2 = state();
        u.v[pRun] = 1;
        u.v[pRecord] = 1;
        u.run(2);
        std::string s3 = state();
        EXPECT(s0 == "" && s1 == "FREEZE" && s2 == "STOP" && (s3 == "REC" || s3 == "ARMED"));
        std::printf("     line 1: \"%s\" x 0, tempo \"%s\" right at 118, label \"%s\" tiny colour %d "
                    "right at 255; state: \"%s\" / \"%s\" / \"%s\" / \"%s\"\n",
                    name ? "Init" : "?", "120", "0.3 b21", 4, s0.c_str(), s1.c_str(), s2.c_str(),
                    s3.c_str());
    }
    // Random states through the adapter: everything stays on the screen, at most 5 tags.
    {
        Unit u;
        u.attach();
        Rng r(7007);
        u.duckCv = [](long i) { return (i / 24000) % 2 ? 5.f : 0.f; };
        u.v[pDuckCv] = 6;
        const int moves = soak ? 4000 : 600;
        for (int n = 0; n < moves; ++n) {
            if (n % 16 == 0)
                u.source = (Source)r.range(0, kSources - 1);
            for (int k = r.range(1, 4); k-- > 0;) {
                int i;
                do
                    i = r.range(0, pCount - 1);
                while ((i >= pInL && i <= pResetCv) || i == pThrowCv || i == pDuckCv || i == pFreezeCv ||
                       i == pOutputMode);
                const _NT_parameter &q = parameters[i];
                int kind = r.range(0, 4);
                u.v[i] = (int16_t)(kind == 0 ? q.min : (kind == 1 ? q.max : r.range(q.min, q.max)));
            }
            if (r.range(0, 3) == 0) // and the controls
                u.ui((uint32_t)r.range(0, 0x3fff), (uint32_t)r.range(0, 0x1ff), r.unit(), r.unit(),
                     r.unit(), r.range(-1, 1), r.range(-1, 1));
            u.run(r.range(1, 400));
            sc.check(u.draw());
        }
        EXPECT(u.bad == 0 && u.guardsIntact() && u.host.faults == 0);
    }
    EXPECT(sc.outside == 0 && sc.badColour == 0 && sc.tagOverflow == 0 && sc.falseReturn == 0);
    // Bound: 54 mist + 54 bars + 53 EVOLVE segments + 4 boxes + 4 bars + 1 mark, and since b18 up
    // to two grain sparkles per column (108).
    EXPECT(sc.maxShapes <= 278 && sc.maxTexts <= 20);
    std::printf("     %ld frames: draw false %ld, outside the screen %ld, colour out of 0..15 %ld, "
                "tags beyond y 50 or more than 5: %ld; at most %ld shapes and %ld texts per frame\n",
                sc.frames, sc.falseReturn, sc.outside, sc.badColour, sc.tagOverflow, sc.maxShapes,
                sc.maxTexts);
    verdict("draw returns true; line 1, tags and bottom bars where the design puts them; all "
            "drawing inside 256 x 64 with colours 0..15 over random states; bounded work");
}

// =================================================================================================
// U10: history. One column per 1/32 note of the current tempo; the picture stands still while
// frozen; echoes run to the right; THROW columns bright; level15 monotonic.
static void historyTest() {
    begin("U10");
    // level15: 0 for <= 0 and NaN, k at 5 V (k/15)^2, 15 from 5 V, monotonic.
    {
        long down = 0, wrongEdge = 0;
        int last = 0;
        for (int i = 0; i <= 60000; ++i) {
            const int k = level15(i * 1e-4f);
            down += k < last;
            last = k;
        }
        for (int k = 1; k <= 15; ++k) {
            const float edge = 5.f * (k * k) / 225.f;
            wrongEdge += level15(edge) != k || level15(edge * .999f) != k - 1;
        }
        EXPECT(down == 0 && wrongEdge == 0 && level15(0.f) == 0 && level15(-1.f) == 0 &&
               level15(kNaN) == 0 && level15(5.f) == 15 && level15(100.f) == 15 &&
               level15(kInf) == 15 && level15(.55f) == 4 && level15(.56f) == 5 &&
               level15(.023f) == 1 && level15(.02f) == 0);
        std::printf("     level15: 60001 levels 0..6 V, %ld steps down, %ld edges wrong; 5 V = %d, "
                    "0.56 V = %d, 23 mV = %d, NaN = %d\n",
                    down, wrongEdge, level15(5.f), level15(.56f), level15(.023f), level15(kNaN));
    }
    // Column rate at several tempos and block sizes.
    {
        long worst = 0;
        double worstErr = 0;
        for (int bpm : {120, 90, 133, 40, 240}) {
            for (int frames : {4, 24, 64}) {
                Unit u(frames);
                u.v[pBpm] = (int16_t)bpm;
                u.run(4);
                long moves = 0;
                uint8_t h = u.a->head;
                const double seconds = 10.0;
                for (long k = 0; k < u.blocksFor(seconds); ++k) {
                    u.block();
                    moves += u.a->head != h;
                    h = u.a->head;
                }
                const double want = seconds * bpm / 60.0 * 8.0;
                const double err = std::fabs(moves - want) / want;
                // Since the review fix history_step keeps the remainder: on average a column
                // lasts exactly its length (integer samples of the 1/32 note).
                const double every = (uint32_t)(kSr * 60.f / bpm / 8.f);
                const double exact = seconds * kSr / every;
                if (std::fabs(moves - exact) > 1.01)
                    ++worst;
                worstErr = std::fmax(worstErr, err);
                if (bpm == 120 && frames == 24)
                    EXPECT(moves == 160 || moves == 159);
            }
        }
        // worstErr includes the +-1 column of where the 10 s window starts (2 % at 40 BPM).
        EXPECT(worst == 0 && worstErr < .02);
        if (worstErr > .02)
            std::printf("     DOUBT U10: columns drift from the 1/32 note: up to %.1f %%. Display "
                        "only.\n",
                        worstErr * 100);
        std::printf("     columns per 10 s at 40/90/120/133/240 BPM, blocks 4/24/64: all within one "
                    "column of the exact rate, at most %.2f %% off the 1/32 note "
                    "(120 BPM, 24 frames: 160 = 62.5 ms each)\n",
                    worstErr * 100);
    }
    // Echoes run to the right: the drawn bars move by 4 px per column; frozen: nothing moves.
    {
        Unit u;
        u.source = kStab;
        u.v[pFeedback] = 70;
        u.run(u.blocksFor(2.0));
        auto bars = [&]() {
            u.draw();
            std::vector<std::pair<int, int>> b; // x, colour of the echo bars
            for (const fake::Shape &s : fake::shapes)
                if (s.shape == kNT_rectangle && s.x1 == s.x0 + 2 && s.y0 < 31 && s.y1 > 31)
                    b.push_back({s.x0, s.colour * 100 + (s.y1 - s.y0)});
            return b;
        };
        long shiftWrong = 0, steps = 0, nonEmpty = 0;
        for (int n = 0; n < 40; ++n) {
            const uint8_t h = u.a->head;
            std::vector<std::pair<int, int>> before = bars();
            while (u.a->head == h)
                u.block();
            std::vector<std::pair<int, int>> after = bars();
            ++steps;
            nonEmpty += !before.empty();
            // Everything that was at x moved to x + 4 (the last column, x 212, drops off).
            for (const auto &b : before)
                if (b.first + 4 <= 212) {
                    bool found = false;
                    for (const auto &c : after)
                        found = found || (c.first == b.first + 4 && c.second == b.second);
                    shiftWrong += !found;
                }
            for (const auto &c : after) // and nothing new appeared except at x 0
                if (c.first > 0) {
                    bool found = false;
                    for (const auto &b : before)
                        found = found || (b.first + 4 == c.first && b.second == c.second);
                    shiftWrong += !found;
                }
        }
        EXPECT(shiftWrong == 0 && nonEmpty > 30);
        // Frozen: two seconds, no column added, the same picture.
        u.v[pFreeze] = 1;
        u.run(2);
        u.draw();
        const std::vector<fake::Shape> frozenAt = fake::shapes;
        const uint8_t h = u.a->head;
        uint8_t cols[kColumns];
        std::memcpy(cols, u.a->echoCol, sizeof cols);
        u.run(u.blocksFor(2.0));
        u.draw();
        bool same = fake::shapes.size() == frozenAt.size() && u.a->head == h &&
                    std::memcmp(cols, u.a->echoCol, sizeof cols) == 0;
        for (size_t k = 0; same && k < frozenAt.size(); ++k)
            same = std::memcmp(&frozenAt[k], &fake::shapes[k], sizeof(fake::Shape)) == 0;
        EXPECT(same);
        u.v[pFreeze] = 0;
        u.run(u.blocksFor(.2));
        EXPECT(u.a->head != h);
        std::printf("     %ld column steps with bars: %ld bars not moved by exactly 4 px; frozen 2 s: "
                    "picture %s\n",
                    steps, shiftWrong, same ? "unchanged" : "CHANGED");
    }
    // THROW: the columns during the throw are drawn full bright, also where the echo is quiet.
    {
        Unit u;
        u.source = kSilence;
        u.v[pDub] = 0; // no regular send: only the throw feeds the line... the columns still mark
        u.run(u.blocksFor(1.0));
        u.v[pThrow] = 1;
        u.run(u.blocksFor(.5));
        u.v[pThrow] = 0;
        u.run(u.blocksFor(.3));
        int marked = 0;
        for (int k = 0; k < kColumns; ++k)
            marked += u.a->throwMark[k];
        u.draw();
        long bright = 0, notBright = 0;
        for (int k = 0; k < kColumns; ++k) {
            const int i = (u.a->head + k) % kColumns;
            if (!u.a->throwMark[i])
                continue;
            bool found = false;
            for (const fake::Shape &s : fake::shapes)
                if (s.shape == kNT_rectangle && s.x0 == 4 * k && s.x1 == 4 * k + 2 && s.y0 < 31 &&
                    s.y1 > 31)
                    found = true, bright += s.colour == 15, notBright += s.colour != 15;
            notBright += !found;
        }
        // 0.5 s = 8 columns at 120 BPM, plus the release tail above 0.05.
        EXPECT(marked >= 8 && marked <= 12 && notBright == 0 && bright == marked);
        // Without THROW, a quiet echo is not full bright.
        Unit q;
        q.source = kStab;
        q.v[pMix] = 20, q.v[pDub] = 20, q.v[pFeedback] = 20;
        q.run(u.blocksFor(3.0));
        q.draw();
        long dimBars = 0, fullBars = 0;
        for (const fake::Shape &s : fake::shapes)
            if (s.shape == kNT_rectangle && s.x1 == s.x0 + 2 && s.y0 < 31 && s.y1 > 31)
                dimBars += s.colour < 15, fullBars += s.colour == 15;
        EXPECT(dimBars > 0);
        std::printf("     THROW 0.5 s: %d columns marked, %ld drawn colour 15, %ld not; a quiet "
                    "echo without THROW: %ld dim bars, %ld full\n",
                    marked, bright, notBright, dimBars, fullBars);
    }
    verdict("level15 monotonic with the right edges; one column per 1/32 note (exact on average); "
            "bars move right 4 px per column; frozen picture stands still; THROW columns at 15");
}


// =================================================================================================
// U11: meters. echoPeak is the echo as heard (before the ducker), reverbPeak the heard reverb;
// the adapter reads and resets them once per block; nothing where there is nothing.
static void meterTest() {
    begin("U11");
    Rng nz(5);
    // Engine level: DUB DELAY 0 and SPACE 0: no echo and no reverb meter; with echoes / reverb:
    // finite and within 5 V.
    struct Case {
        float dub, space;
        bool echo, reverb;
    } cases[] = {{0.f, 0.f, false, false}, {.6f, 0.f, true, false}, {.6f, .5f, true, true}};
    for (const Case &c : cases) {
        Rig16 r;
        r.e.c.dub = c.dub, r.e.c.space = c.space, r.e.c.feedback = .7f;
        float echo = 0, rev = 0;
        bool finite = true;
        for (long i = 0; i < 5L * kSr; ++i) {
            r.step(signal(kStab, i, nz));
            finite = finite && std::isfinite(r.e.echoPeak) && std::isfinite(r.e.reverbPeak);
            if (i >= kSr) // after the first second: the controls have glided from their defaults
                echo = fmaxf(echo, r.e.echoPeak), rev = fmaxf(rev, r.e.reverbPeak);
            if (i % 24 == 23)
                r.e.echoPeak = r.e.reverbPeak = 0;
        }
        EXPECT(finite && (echo > .05f) == c.echo && (rev > .01f) == c.reverb && echo <= 5.f &&
               rev <= 5.f);
        if (!c.echo)
            EXPECT(echo == 0.f);
        if (!c.reverb)
            EXPECT(rev == 0.f);
        std::printf("     DUB DELAY %.1f SPACE %.1f: echo meter max %.3f V, reverb meter max %.3f V\n",
                    c.dub, c.space, echo, rev);
    }
    // Adapter: reset after every block (history_step), and the column holds the block maxima.
    {
        Unit u;
        u.source = kStab;
        u.v[pSpace] = 50;
        long notReset = 0;
        for (long k = 0; k < u.blocksFor(3.0); ++k) {
            u.block();
            notReset += u.e().echoPeak != 0.f || u.e().reverbPeak != 0.f;
        }
        int lit = 0, mist = 0;
        for (int k = 0; k < kColumns; ++k)
            lit += u.a->echoCol[k] > 0, mist += u.a->reverbCol[k] > 0;
        EXPECT(notReset == 0 && lit > 20 && mist > 20);
        std::printf("     adapter: meters reset after %s block; %d of 54 columns with echo, %d with "
                    "reverb mist (stab, SPACE 50)\n",
                    notReset ? "NOT every" : "every", lit, mist);
    }
    verdict("echo / reverb meters zero without echo / reverb, finite and <= 5 V otherwise, reset "
            "by the adapter every block, columns filled");
}

// =================================================================================================
// U12: the meters only observe. The b16 engine against the frozen b15 engine (Tests/refb15),
// random controls incl. reverb, ducker, THROW, EVOLVE, hold, divisions: bit-identical, without
// Clear (both settings of the switch), and with Clear when the switch is false.
template <class C> static void randomControls(C &c, Rng &r, bool allowClear) {
    switch (r.range(0, 15)) {
    case 0: c.dub = r.unit(); break;
    case 1: c.feedback = r.unit() * 1.1f; break;
    case 2: c.space = r.range(0, 2) ? r.unit() : 0.f; break;
    case 3: c.wash = r.unit(); break;
    case 4: c.filterType = r.range(0, 3); break;
    case 5: c.division = r.range(0, 9); break;
    case 6: c.throwOn = r.range(0, 3) == 0; break;
    case 7: c.evolve = r.range(0, 1) ? r.unit() : 0.f; break;
    case 8: c.tone = r.bipolar(), c.resonance = r.unit(); break;
    case 9: c.freeze = r.range(0, 5) == 0; break;
    case 10: c.record = r.range(0, 2) == 0; break;
    case 11: c.mix = r.unit(); break;
    case 12: c.bpm = (float)r.range(40, 240); break;
    case 13: c.divisionJump = r.range(0, 1); break;
    case 14: c.clear = allowClear && r.range(0, 3) == 0; break;
    default: c.saturation = r.unit(), c.drift = r.unit() * .5f; break;
    }
}
static long compareB15(bool flag, bool clears, double seconds, uint32_t seed, long *clearsSeen) {
    Rig16 a;
    Rig15 b;
    a.e.crossfadeAllDivisionChanges = b.e.crossfadeAllDivisionChanges = flag;
    b18Throw(a.e); // THROW is among the random controls; b15 has the b12..b18 tuning
    Rng r(seed), na(1), nb(1);
    long differ = 0;
    bool lastClear = false;
    const long n = (long)(seconds * kSr);
    for (long i = 0; i < n; ++i) {
        if (i % 24 == 0) {
            if (r.range(0, 30) == 0) {
                randomControls(a.e.c, r, clears);
                b.e.c.dub = a.e.c.dub, b.e.c.feedback = a.e.c.feedback, b.e.c.space = a.e.c.space;
                b.e.c.wash = a.e.c.wash, b.e.c.filterType = a.e.c.filterType;
                b.e.c.division = a.e.c.division, b.e.c.throwOn = a.e.c.throwOn;
                b.e.c.evolve = a.e.c.evolve, b.e.c.tone = a.e.c.tone;
                b.e.c.resonance = a.e.c.resonance, b.e.c.freeze = a.e.c.freeze;
                b.e.c.record = a.e.c.record, b.e.c.mix = a.e.c.mix, b.e.c.bpm = a.e.c.bpm;
                b.e.c.divisionJump = a.e.c.divisionJump, b.e.c.clear = a.e.c.clear;
                b.e.c.saturation = a.e.c.saturation, b.e.c.drift = a.e.c.drift;
            }
            if (a.e.c.clear && !lastClear)
                ++*clearsSeen;
            lastClear = a.e.c.clear;
            a.e.echoPeak = a.e.reverbPeak = 0; // as the adapter does
        }
        Stereo in = signal((Source)((i / (3 * kSr)) % kSources), i, na);
        (void)nb;
        const float du = (i / 30000) % 3 == 0 ? 5.f : 0.f; // the ducker on and off
        Stereo ya = a.step(in, du), yb = b.step(in, du);
        differ += std::memcmp(&ya, &yb, sizeof ya) != 0;
    }
    return differ;
}
static void exactTest() {
    begin("U12");
    const double seconds = soak ? 120 : 20;
    long c0 = 0, c1 = 0, c2 = 0;
    long d0 = compareB15(true, false, seconds, 11, &c0);
    long d1 = compareB15(false, false, seconds, 12, &c1);
    long d2 = compareB15(false, true, seconds, 13, &c2);
    EXPECT(d0 == 0 && d1 == 0 && d2 == 0 && c2 > 3);
    std::printf("     %.0f s random controls, six test signals, ducker CV on/off: differing samples "
                "b16 vs b15 = %ld (switch true, no Clear), %ld (switch false, no Clear), %ld (switch "
                "false, %ld Clears)\n",
                seconds, d0, d1, d2, c2);
    verdict("meters only observe: b16 engine bit-identical to b15 without Clear, and with Clear "
            "when crossfadeAllDivisionChanges is false (the b15 glide)");
}

// =================================================================================================
// U16 (b19): the THROW tuning. Engine::throwScale / throwMin / throwMax 2 / 1 / 2 is the b12..b18
// THROW: bit-identical to the frozen b15 engine with THROW held on a chord. The b19 default
// (4 / 1.5 / 3) raises the thrown echo more; the dB difference is reported (DUB DELAY 45, MIX 40,
// Feedback 70). THROW stays bounded near hold (Feedback 95..110) and with Saturation 0 / 100.
// Writes Tests/out/throw_b18_vs_b19.wav: THROW off, then b18 tuning, then b19 tuning (8 s each).
// Chord 1 s from 0.5 s (20 ms fades), THROW held 0.5..1.5 s; 8 s. Echo energy from 1.6 s to 8 s
// (the thrown echoes after the chord) goes to *tail.
template <class R> static void throwRun(R &r, bool throwOn, std::vector<float> &lr, double *tail) {
    r.e.c.dub = .45f, r.e.c.mix = .4f, r.e.c.feedback = .7f;
    const long n = 8L * kSr, a = kSr / 2, b = kSr + kSr / 2;
    *tail = 0;
    for (long i = 0; i < n; ++i) {
        r.e.c.throwOn = throwOn && i >= a && i < b;
        Stereo in;
        if (i >= a && i < b) {
            long k = i - a;
            float g = fminf(1.f, fminf(k / (.02f * kSr), (b - i) / (.02f * kSr)));
            in = Stereo(g * chordL[(size_t)k], g * chordR[(size_t)k]);
        }
        Stereo y = r.step(in);
        lr.push_back(y.l), lr.push_back(y.r);
        if (i >= kSr * 16 / 10)
            *tail += (double)y.l * y.l + (double)y.r * y.r;
    }
}
static void throwTuningTest() {
    begin("U16");
    {
        EXPECT(dub::Engine().throwScale == 4.f && dub::Engine().throwMin == 1.5f &&
               dub::Engine().throwMax == 3.f);
        std::vector<float> l15, lOld, lNew, lOff, wav;
        double t15, tOld, tNew, tOff;
        bool memEqual;
        {
            Rig15 q;
            Rig16 r;
            b18Throw(r.e);
            throwRun(q, true, l15, &t15);
            throwRun(r, true, lOld, &tOld);
            memEqual = std::memcmp(r.mem.data(), q.mem.data(), r.mem.size() * sizeof(float)) == 0;
        }
        {
            Rig16 r;
            throwRun(r, true, lNew, &tNew);
        }
        {
            Rig16 r;
            throwRun(r, false, lOff, &tOff);
        }
        long differ = 0, differNew = 0;
        for (size_t i = 0; i < l15.size(); ++i) {
            differ += std::memcmp(&l15[i], &lOld[i], sizeof(float)) != 0;
            differNew += std::memcmp(&l15[i], &lNew[i], sizeof(float)) != 0;
        }
        const double dOld = 10 * std::log10(tOld / tOff), dNew = 10 * std::log10(tNew / tOff),
                     dDiff = 10 * std::log10(tNew / tOld);
        // Nominal first-echo send: b18 T = clamp(0.9, 1, 2) = 1 (x 2.22, +6.9 dB), b19
        // T = clamp(1.8, 1.5, 3) = 1.8 (x 4, +12.0 dB): +5.1 dB, less where the loop saturates.
        EXPECT(differ == 0 && memEqual && differNew > 0);
        EXPECT(dDiff >= 3.0 && dDiff <= 6.0);
        std::printf("     DUB DELAY 45, MIX 40, Feedback 70, chord 1 s thrown: b18 tuning vs frozen "
                    "b15 %ld samples differ, memory %s; b19 tuning differs in %ld\n",
                    differ, memEqual ? "equal" : "DIFFERS", differNew);
        std::printf("     thrown echo (1.6..8 s) vs THROW off: b18 tuning %+.2f dB, b19 tuning %+.2f "
                    "dB; b19 vs b18 %+.2f dB (nominal +5.1 dB, allowed +3.0..+6.0)\n",
                    dOld, dNew, dDiff);
        wav = lOff;
        wav.insert(wav.end(), lOld.begin(), lOld.end());
        wav.insert(wav.end(), lNew.begin(), lNew.end());
        writeWav("throw_b18_vs_b19", wav,
                 "DUB 45 MIX 40 FB 70, chord thrown 0.5..1.5 s: 0-8 s THROW off, 8-16 s b18 tuning, "
                 "16-24 s b19 tuning");
    }
    // Bounded: b19 tuning near hold and with Saturation 0 / 100, THROW toggled (0.35 s every
    // 0.7 s), stabs (2.5x chord) or full-scale noise with SPACE 35.
    {
        const double seconds = soak ? 30 : 6;
        long bad = 0, over = 0, lineBad = 0, runs = 0;
        float peak = 0, lineMax = 0, revMax = 0;
        for (float fb : {.95f, 1.f, 1.05f, 1.1f})
            for (float sat : {0.f, 1.f})
                for (float dub : {.45f, 1.f})
                    for (int src = 0; src < 2; ++src) {
                        Rig16 r;
                        r.e.c.feedback = fb, r.e.c.saturation = sat, r.e.c.dub = dub, r.e.c.mix = 1;
                        r.e.c.space = src ? .35f : 0.f;
                        Rng nz(900 + runs);
                        for (long i = 0; i < (long)(seconds * kSr); ++i) {
                            r.e.c.throwOn = (i % (kSr * 7 / 10)) < kSr * 35 / 100;
                            Stereo y = r.step(signal(src ? kNoise : kStab, i, nz));
                            if (!std::isfinite(y.l) || !std::isfinite(y.r))
                                ++bad;
                            else {
                                float m = fmaxf(fabsf(y.l), fabsf(y.r));
                                peak = fmaxf(peak, m);
                                over += m > 5.f;
                            }
                            if (i % (kSr / 4) == kSr / 4 - 1)
                                for (size_t j = 0; j < 2 * (size_t)r.e.delay.filled; ++j) {
                                    float x = r.e.delay.data[j];
                                    if (!std::isfinite(x))
                                        ++lineBad;
                                    else
                                        lineMax = fmaxf(lineMax, fabsf(x));
                                }
                        }
                        if (r.e.reverbPresent) {
                            const float *b = r.e.reverb.memoryBegin();
                            for (uint32_t j = 0; j < r.e.reverb.memoryFloats(); ++j)
                                if (!std::isfinite(b[j]))
                                    ++lineBad;
                                else
                                    revMax = fmaxf(revMax, fabsf(b[j]));
                        }
                        ++runs;
                    }
        // The line ceiling is 5 * sat(x / 5): a float rounding of up to 1e-5 V above 5 V is the
        // saturator (the same with the b18 tuning: 5.00000048 V), not a THROW overshoot.
        EXPECT(bad == 0 && over == 0 && lineBad == 0 && lineMax <= 5.00001f && peak > .5f);
        std::printf("     b19 THROW toggled, Feedback 95/100/105/110 x Saturation 0/100 x DUB 45/100 x "
                    "stabs / full-scale noise + SPACE 35: %ld runs of %.0f s, peak %.2f V, NaN/Inf "
                    "%ld, above 5 V %ld, delay line max %.9g V (non-finite %ld), reverb memory max "
                    "%.2f V\n",
                    runs, seconds, peak, bad, over, lineMax, lineBad, revMax);
    }
    verdict("b19 THROW: b18 tuning bit-identical to b15, b19 tuning raises the thrown echo; bounded "
            "near hold and with Saturation 0 / 100");
}

// =================================================================================================
// U13: Clear. Switch true (default): the head is placed on the division in the same prepare(),
// no glide up from 1 sample and no head switch. Switch false: exactly b15 (U12 and here).
struct ClearRun {
    std::vector<float> lr;
    float delayAfter = 0, target = 0, maxDev = 0, minDelay = 1e9f;
    bool switching = false;
    long glideSamples = 0, differBefore = 0;
};
template <class R> static float headOf(R &r) {
    return r.e.delay.delay;
}
template <class R> static float targetOf(R &r) {
    return r.e.beatSamples * r.e.delayBeats(r.e.c.division);
}
template <class R>
static void clearRun(R &r, bool flag, int newDivision, ClearRun &out, double seconds) {
    r.e.crossfadeAllDivisionChanges = flag;
    r.e.c.feedback = .8f, r.e.c.dub = .6f;
    Rng nz(3);
    const long n = (long)(seconds * kSr), clearAt = 3L * kSr / 2; // 1.5 s, in the chord; a multiple of 24
    for (long i = 0; i < n; ++i) {
        if (i == clearAt) {
            r.e.c.clear = true;
            if (newDivision >= 0)
                r.e.c.division = newDivision;
        }
        if (i == clearAt + 24)
            r.e.c.clear = false;
        Stereo y = r.step(signal(kGated, i, nz));
        if (i == clearAt) { // right after the prepare() with Clear and the first sample
            out.delayAfter = headOf(r);
            out.target = targetOf(r);
            out.switching = r.e.delay.switching();
        }
        if (i >= clearAt && i < clearAt + kSr / 2) {
            const float d = headOf(r);
            out.maxDev = fmaxf(out.maxDev, fabsf(d - targetOf(r)));
            out.minDelay = fminf(out.minDelay, d);
            out.glideSamples += fabsf(d - targetOf(r)) > 1.f;
            out.switching = out.switching || r.e.delay.switching();
        }
        out.lr.push_back(y.l), out.lr.push_back(y.r);
    }
}
static void clearTest() {
    begin("U13");
    const double seconds = soak ? 30 : 6;
    for (int nd : {-1, 6}) {
        ClearRun a16, a15, f16, f15;
        {
            Rig16 r;
            clearRun(r, true, nd, a16, seconds);
        }
        {
            Rig15 r;
            clearRun(r, true, nd, a15, seconds);
        }
        {
            Rig16 r;
            clearRun(r, false, nd, f16, seconds);
        }
        {
            Rig15 r;
            clearRun(r, false, nd, f15, seconds);
        }
        const size_t clearAt = 3 * (size_t)kSr; // 1.5 s, stereo
        const bool sameBefore = std::memcmp(a16.lr.data(), a15.lr.data(), clearAt * sizeof(float)) == 0;
        const bool falseSame = f16.lr.size() == f15.lr.size() &&
                               std::memcmp(f16.lr.data(), f15.lr.data(), f16.lr.size() * sizeof(float)) == 0;
        EXPECT(sameBefore);
        // b16, switch true: on target at once, no switch, no glide.
        EXPECT(a16.delayAfter == a16.target && !a16.switching && a16.maxDev < .01f &&
               a16.glideSamples == 0 && a16.minDelay > 100.f);
        // b15, to prove the test sees the old behaviour: Clear alone glides up from the cleared
        // head (1 sample; ~20 samples after the first smoothed step), the "zip"; Clear with a
        // division change in the same block head-switches from the cleared position.
        if (nd < 0)
            EXPECT(a15.minDelay < 100.f && a15.glideSamples > 100 && !a15.switching);
        else
            EXPECT(a15.switching);
        // Switch false: b16 = b15 bit for bit, i.e. the old glide (also with a division change).
        EXPECT(falseSame && f16.minDelay < 100.f && f16.glideSamples > 100 &&
               f16.glideSamples == f15.glideSamples);
        std::printf("     Clear%s: b16 head %.1f samples right after (target %.1f, switching %s, "
                    "off target > 1 sample for %ld samples); b15 lowest %.1f samples, gliding %ld "
                    "samples, head switch %s; switch false: b16 %s b15 (glide %ld samples)\n",
                    nd >= 0 ? " with a division change to 1/4 dotted" : "", a16.delayAfter,
                    a16.target, a16.switching ? "YES" : "no", a16.glideSamples, a15.minDelay,
                    a15.glideSamples, a15.switching ? "yes (from the cleared head)" : "no",
                    falseSame ? "==" : "!=", f16.glideSamples);
        if (soak && nd < 0) {
            writeWav("step7_clear_b16", a16.lr, "b16: Clear at 1.5 s, the head placed at once");
            writeWav("step7_clear_b15", a15.lr, "b15: Clear at 1.5 s, the glide from 1 sample (zip)");
        }
    }
    // Through the adapter: Clear by parameter.
    {
        Unit u;
        u.source = kChord;
        u.v[pFeedback] = 80;
        u.run(u.blocksFor(2.0));
        u.v[pClear] = 1;
        u.block();
        const float d = u.e().delay.delay,
                    t = u.e().beatSamples * dub::Engine::delayBeats(u.e().c.division);
        const bool sw = u.e().delay.switching();
        u.v[pClear] = 0;
        float dev = 0;
        for (long k = 0; k < u.blocksFor(.5); ++k) {
            u.block();
            dev = fmaxf(dev, fabsf(u.e().delay.delay - t));
        }
        EXPECT(d == t && !sw && dev < .01f && u.bad == 0);
        std::printf("     adapter, Clear parameter 0 -> 1: head %.1f samples after the block "
                    "(target %.1f), switching %s, then off by at most %.3f samples\n",
                    d, t, sw ? "YES" : "no", dev);
    }
    verdict("Clear: with the switch true the head is on the division in the same block (no zip, "
            "no head switch); with the switch false b16 is b15 bit for bit (the old glide)");
}
// =================================================================================================
// U14: CPU (host timing, scaled; an estimate, not a measurement). history_step alone and draw().
static double timeBlocks(bool reverb, double seconds, double *sink) {
    Unit u;
    u.source = kChord;
    if (reverb)
        u.v[pSpace] = 35;
    u.run(u.blocksFor(.6));
    const long n = u.blocksFor(seconds);
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long k = 0; k < n; ++k) {
        u.block();
        s += u.outL[0];
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    return std::chrono::duration<double, std::micro>(t1 - t0).count() / n;
}
static void cpuTest() {
    begin("U14");
    double sink = 0;
    Unit u;
    u.source = kChord;
    u.run(u.blocksFor(1.0));
    // history_step alone, with live meters (as after a block).
    const long n = soak ? 20000000 : 2000000;
    double hist = 1e9;
    for (int run = 0; run < 5; ++run) {
        auto t0 = std::chrono::steady_clock::now();
        for (long k = 0; k < n; ++k) {
            u.e().echoPeak = (k & 255) * .01f;
            u.e().reverbPeak = (k & 127) * .01f;
            history_step(*u.a, 24);
        }
        auto t1 = std::chrono::steady_clock::now();
        hist = std::fmin(hist, std::chrono::duration<double, std::micro>(t1 - t0).count() / n);
        sink += u.a->head;
    }
    double init = 1e9, space = 1e9;
    for (int run = 0; run < 5; ++run) {
        init = std::fmin(init, timeBlocks(false, soak ? 20 : 4, &sink));
        space = std::fmin(space, timeBlocks(true, soak ? 20 : 4, &sink));
    }
    // draw(): its cost must not depend on how much audio ran since the last frame.
    double drawAfter1 = 1e9, drawAfterMany = 1e9;
    size_t shapes1 = 0, shapesMany = 0, texts1 = 0, textsMany = 0;
    for (int run = 0; run < 5; ++run) {
        for (int many = 0; many < 2; ++many) {
            u.run(many ? u.blocksFor(5.0) : 1);
            const int frames = 2000;
            auto t0 = std::chrono::steady_clock::now();
            for (int f = 0; f < frames; ++f)
                u.draw();
            auto t1 = std::chrono::steady_clock::now();
            const double us = std::chrono::duration<double, std::micro>(t1 - t0).count() / frames;
            (many ? drawAfterMany : drawAfter1) = std::fmin(many ? drawAfterMany : drawAfter1, us);
            (many ? shapesMany : shapes1) = fake::shapes.size();
            (many ? textsMany : texts1) = fake::drawn.size();
        }
    }
    // Scaling as in test_step6 T9: the owner's reading for this path (slot 19 %, Init, no
    // reverb, b13 .. b15) taken as the adapter at Init. Factor = NT us per block / host us.
    const double factor = .19 * 500.0 / init;
    const double histNt = 19.0 * hist / init;
    std::printf("     host us per 24-frame block: adapter Init %.3f, SPACE 35 %.3f; history_step "
                "alone %.4f us (%.2f %% of an Init block); host-to-NT factor %.1f (checksum %g)\n",
                init, space, hist, 100 * hist / init, factor, sink);
    std::printf("     ESTIMATE for the NT: history_step %.2f %% CPU (Init %.0f %%, SPACE 35 %.1f %%, "
                "limit 35 %%)\n",
                histNt, 19.0, 19.0 * space / init);
    std::printf("     draw(): %.2f us host after 1 block, %.2f us after 5 s of audio; %zu / %zu "
                "shapes, %zu / %zu texts (the fake only records, so the firmware's raster cost is "
                "not in this number)\n",
                drawAfter1, drawAfterMany, shapes1, shapesMany, texts1, textsMany);
    EXPECT(histNt < .5);
    EXPECT(19.0 * space / init <= 35.0);
    EXPECT(drawAfterMany < 3.0 * drawAfter1 + 1.0 && shapesMany <= 170 && shapes1 <= 170);
    verdict("history_step negligible on the NT estimate, the whole adapter within 35 %; draw() "
            "bounded and independent of the audio since the last frame");
}

// =================================================================================================
// U15: soak through the adapter: FEEDBACK at 110 % by the centre pot for 5 minutes (soak; 30 s in
// the short form) with the controls, the display and random signals; bounded, finite.
static void soakTest() {
    begin("U15");
    for (int frames : {24, 4, 64}) {
        Unit u(frames);
        u.attach();
        u.ui(kNT_potC, 0, .5f, 1.f, .5f);
        CHECK(u.v[pFeedback] == 110);
        Rng r(3131u + frames);
        const double seconds = soak ? (frames == 24 ? 300 : 60) : (frames == 24 ? 30 : 8);
        const long n = u.blocksFor(seconds);
        std::vector<float> lr;
        const bool wav = soak && frames == 24;
        float peakLate = 0, lastL = 0, lastR = 0, jumpLate = 0;
        long nf = 0;
        for (long k = 0; k < n; ++k) {
            if (k % 4000 == 0)
                u.source = (Source)r.range(0, kSources - 1);
            if (k % 97 == 0) {
                // A random control, but FEEDBACK stays at 110 (pot C is never reported moved).
                const int c = r.range(0, 7);
                if (c == 0) u.ui(kNT_encoderR, 0, .5f, 1.f, .5f, 0, r.range(-1, 1));
                if (c == 1) u.ui(kNT_potL, 0, r.unit(), 1.f, .5f);
                if (c == 2) u.ui(kNT_potR, 0, .5f, 1.f, r.unit());
                if (c == 3) u.ui(kNT_button1, 0), u.run(r.range(10, 2000)), u.ui(0, kNT_button1);
                if (c == 4 && r.range(0, 3) == 0) u.press(kNT_button2);
                if (c == 5) u.press(kNT_potButtonC);
                if (c == 6 && r.range(0, 7) == 0) { // a sound, then FEEDBACK back to 110
                    u.ui(kNT_encoderL, 0, .5f, 1.f, .5f, r.range(-1, 1), 0);
                    u.press(kNT_encoderButtonL);
                    u.run(20);
                    u.ui(kNT_potC, 0, .5f, 1.f, .5f);
                }
                if (c == 7 && r.range(0, 15) == 0) { // Clear
                    u.v[pClear] = 1, u.block(), u.v[pClear] = 0;
                }
            }
            u.block();
            if (k % 66 == 0)
                u.draw();
            for (int i = 0; i < frames; ++i) {
                if (!std::isfinite(u.outL[i]) || !std::isfinite(u.outR[i]))
                    ++nf;
                if (k > n / 2) {
                    peakLate = fmaxf(peakLate, fmaxf(fabsf(u.outL[i]), fabsf(u.outR[i])));
                    if (u.source == kSilence)
                        jumpLate = fmaxf(jumpLate, fmaxf(fabsf(u.outL[i] - lastL), fabsf(u.outR[i] - lastR)));
                }
                lastL = u.outL[i], lastR = u.outR[i];
                if (wav && k < u.blocksFor(30.0))
                    lr.push_back(u.outL[i]), lr.push_back(u.outR[i]);
            }
        }
        EXPECT(nf == 0 && u.bad == 0 && u.tiny == 0 && u.guardsIntact() && u.host.faults == 0);
        EXPECT(u.peak <= 5.f);
        std::printf("     %2d frames, %.0f s, FEEDBACK %d %%: peak %.2f V (%.2f dBFS; second half "
                    "%.2f V), NaN/Inf %ld, over 5 V %ld, denormals %ld, faults %ld; REPORT largest "
                    "step in the second half during silence %.3f V\n",
                    frames, seconds, u.v[pFeedback], u.peak, 20 * std::log10(fmax(u.peak, 1e-9) / kFs),
                    peakLate, nf, u.bad, u.tiny, u.host.faults, jumpLate);
        if (wav)
            writeWav("step7_soak_fb110", lr, "first 30 s of the 5-minute FEEDBACK 110 soak, UI moves");
    }
    verdict("FEEDBACK 110 % via the centre pot with random UI, Clear, sounds and display: finite, "
            "<= 5 V, no denormals, memory guards intact");
}
} // namespace st7

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    st7::soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    st7::makeChord(30.0);
    std::vector<std::string> only;
    for (int i = 1; i < argc; ++i)
        if (argv[i][0] == 'U')
            only.push_back(argv[i]);
    auto want = [&](const char *t) {
        return only.empty() || std::find(only.begin(), only.end(), t) != only.end();
    };
    auto t0 = std::chrono::steady_clock::now();
    if (want("U1")) st7::bitsTest();
    if (want("U2")) st7::encoderTest();
    if (want("U3")) st7::potTest();
    if (want("U4")) st7::evolveTest();
    if (want("U5")) st7::buttonTest();
    if (want("U6")) st7::reloadTest();
    if (want("U7")) st7::setupTest();
    if (want("U8")) st7::requestTest();
    if (want("U9")) st7::displayTest();
    if (want("U10")) st7::historyTest();
    if (want("U11")) st7::meterTest();
    if (want("U12")) st7::exactTest();
    if (want("U13")) st7::clearTest();
    if (want("U14")) st7::cpuTest();
    if (want("U15")) st7::soakTest();
    if (want("U16")) st7::throwTuningTest();
    auto t1 = std::chrono::steady_clock::now();
    const double s = std::chrono::duration<double>(t1 - t0).count();
    if (failures)
        std::printf("FAILED test_step7: %ld checks, %d failed (%.0f s)\n", checks, failures, s);
    else
        std::printf("PASS test_step7: %ld checks (%.0f s)\n", checks, s);
    return failures ? 1 : 0;
}
