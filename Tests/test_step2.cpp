// Host tests for Beta 0.2 step 2 (limiter, feedback filter, saturation, feedback > 100 %).
// Build with -ffp-contract=off so the comparison with the frozen 0.1.1 DSP is exact.
// Test numbers (T1...) refer to docs/design/step1-2.md section 2.8. All levels in volts.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>
#include "ref011/DubDelay.cpp"
#include "ref011/Engine.cpp"
#include "ref011/RhythmEngine.cpp"
#include "ref011/TapeCharacter.cpp"
#include "ref011/TapeLooper.cpp"
#include "../Source/DubDelay.cpp"
#include "../Source/Engine.cpp"
#include "../Source/RhythmEngine.cpp"
#include "../Source/TapeCharacter.cpp"
#include "../Source/TapeLooper.cpp"

static long checks = 0;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                              \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)

static uint32_t rngState = 1;
static uint32_t rnd() {
    rngState = rngState * 1664525u + 1013904223u;
    return rngState;
}
static float noise() { // uniform -1..1
    return (int32_t)rnd() * (1.f / 2147483648.f);
}
static const double kPi = 3.14159265358979323846;

template <class E> struct Rig {
    std::vector<float> mem;
    E e;
    Rig(int sr, int seconds = 4) : mem((size_t)(seconds + 6) * sr * 2 + 32, 0.f) {
        e.init(mem.data() + 16, (uint32_t)seconds * sr, 6u * sr, (float)sr);
    }
};

// Chord stab + held chord + noise, never above 5 V in total.
static float chord(int i, int sr) {
    static const float f[4] = {110.f, 130.81f, 164.81f, 220.f};
    double t = (double)i / sr, s = 0;
    for (int k = 0; k < 4; ++k)
        s += std::sin(2 * kPi * f[k] * t);
    double period = std::fmod(t, 2.0), env = period < .25 ? 1.0 : (period < 1.0 ? .35 : 0.0);
    return (float)(s * .9 * env);
}

// T1: with the new parameters at their defaults the engine must equal Beta 0.1.1.
template <class C> static void automate(C &c, uint32_t seed) {
    c.freeze = (seed % 23) == 0;
    c.overdub = (seed >> 3) & 1;
    c.reverse = (seed % 7) == 0;
    c.speed = .5f + (seed % 101) * .01f;
    c.dub = (seed % 101) * .01f;
    c.feedback = (seed % 95) * .01f;
    c.repeat = (seed % 90) * .01f;
    c.chaos = (seed % 80) * .01f;
    c.drift = (seed % 100) * .01f;
    c.mix = (seed % 101) * .01f;
    c.width = (seed % 151) * .01f;
    c.division = seed % 10;
    c.loop = seed % 7;
    c.record = (seed >> 5) & 1;
    c.clear = (seed % 211) == 0;
    c.run = (seed % 29) != 0;
    c.ping = (seed >> 7) & 1;
    c.bpm = 60 + seed % 120;
    c.lowpass = 200 + seed % 15801;
    c.highpass = 10 + seed % 1991;
    c.density = seed % 3;
    c.complexity = seed % 4;
}
static void regressionTest() {
    for (int sr : {44100, 48000, 96000}) {
        Rig<ref011::Engine> a(sr);
        Rig<dub::Engine> b(sr);
        uint32_t seed = 7;
        float worst = 0;
        rngState = 99;
        for (int i = 0; i < sr * 30; ++i) {
            if (i % 24 == 0) {
                if (i % (24 * 400) == 0) {
                    seed = seed * 1664525u + 1013904223u;
                    automate(a.e.c, seed >> 8);
                    automate(b.e.c, seed >> 8);
                }
                a.e.prepare();
                b.e.prepare();
            }
            float n = noise() * .6f;
            float l = chord(i, sr) + n, r = chord(i + 37, sr) - n;
            CHECK(fabsf(l) <= 5.f && fabsf(r) <= 5.f);
            auto ya = a.e.process(ref011::Stereo(l, r));
            auto yb = b.e.process(dub::Stereo(l, r));
            float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
            if (d > worst)
                worst = d;
            CHECK(d <= 1e-6f);
        }
        std::printf("PASS T1 regression vs 0.1.1 at %d Hz: max difference %g V over 30 s\n", sr,
                    worst);
    }
}

// T10: limiter alone.
static void limiterTests() {
    using dub::Limiter;
    using dub::Stereo;
    const int sr = 48000;
    { // (a) any signal at or below 5.0 V passes bit-exact
        Limiter lim;
        lim.init(sr);
        rngState = 5;
        for (int i = 0; i < sr * 5; ++i) {
            Stereo x(noise() * 5.f, i % 3 ? noise() * 5.f : 5.f);
            Stereo y = lim.process(x);
            CHECK(y.l == x.l && y.r == x.r);
            CHECK(!lim.active());
        }
    }
    { // (b) 10 V 100 Hz + 20 V noise never exceeds the ceiling
        Limiter lim;
        lim.init(sr);
        float peak = 0;
        for (int i = 0; i < sr * 5; ++i) {
            Stereo y = lim.process({10.f * (float)std::sin(2 * kPi * 100 * i / sr), noise() * 20.f});
            peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
            CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
        }
        CHECK(peak > 4.99f);
        CHECK(lim.active());
    }
    { // (c) recovery after 1 s at 10 V, then 0.5 V
        Limiter lim;
        lim.init(sr);
        for (int i = 0; i < sr; ++i)
            lim.process({10.f * (float)std::sin(2 * kPi * 1000 * i / sr), 0});
        int within = -1, exact = -1;
        for (int i = 0; i < sr * 3; ++i) {
            float x = .5f * (float)std::sin(2 * kPi * 1000 * i / sr);
            Stereo y = lim.process({x, x});
            if (within < 0 && lim.currentGain() > 0.98855f) // -0.1 dB
                within = i;
            if (exact < 0 && !lim.active()) {
                exact = i;
                CHECK(y.l == x);
            }
            if (exact >= 0)
                CHECK(y.l == x && y.r == x);
        }
        CHECK(within >= 0 && within <= sr * 6 / 10);
        CHECK(exact >= 0 && exact <= sr * 2);
        std::printf("     limiter recovery: within 0.1 dB after %d ms, exact unity after %d ms\n",
                    within * 1000 / sr, exact * 1000 / sr);
    }
    { // (d) gain ripple on a 7 V 40 Hz sine
        Limiter lim;
        lim.init(sr);
        float lo = 1, hi = 0;
        for (int i = 0; i < sr * 3; ++i) {
            lim.process({7.f * (float)std::sin(2 * kPi * 40 * i / sr), 0});
            if (i > sr) {
                lo = fminf(lo, lim.currentGain());
                hi = fmaxf(hi, lim.currentGain());
            }
        }
        float rippleDb = 20.f * log10f(hi / lo);
        CHECK(rippleDb <= .1f);
        std::printf("     limiter gain ripple at 40 Hz: %.3f dB\n", rippleDb);
    }
    { // (e) stereo link: the quiet channel gets the same gain as the hot one
        Limiter lim;
        lim.init(sr);
        for (int i = 0; i < sr; ++i) {
            float l = 12.f * (float)std::sin(2 * kPi * 300 * i / sr), r = .25f;
            Stereo y = lim.process({l, r});
            float g = lim.currentGain();
            CHECK(fabsf(y.r - r * g) <= 1e-6f);
            if (fabsf(l) > 1.f && fabsf(y.l) < 4.999f)
                CHECK(fabsf(y.l / l - g) <= 1e-6f);
        }
    }
    { // NaN and Inf must not break the gain computer
        Limiter lim;
        lim.init(sr);
        lim.process({std::numeric_limits<float>::quiet_NaN(), 1});
        lim.process({std::numeric_limits<float>::infinity(), 1});
        Stereo y = lim.process({1, 1});
        CHECK(std::isfinite(y.l) && std::isfinite(y.r) && std::isfinite(lim.currentGain()));
    }
    std::puts("PASS T10 limiter: transparent below 5 V, ceiling, recovery, ripple, stereo link");
}
// Whole engine: hot dry input is held at 5 V, quiet input is untouched by the limiter.
static void engineLimiterTest() {
    Rig<dub::Engine> r(48000);
    r.e.c.mix = .3f;
    r.e.prepare();
    bool seen = false;
    for (int i = 0; i < 48000 * 4; ++i) {
        if (i % 24 == 0)
            r.e.prepare();
        auto y = r.e.process({15.f * (float)std::sin(2 * kPi * 220 * i / 48000.0), noise() * 20.f});
        CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
        seen = seen || r.e.limiter.active();
    }
    CHECK(seen);
    std::puts("PASS engine output held at 5 V for hot dry input");
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    regressionTest();
    limiterTests();
    engineLimiterTest();
    std::printf("ALL PASS step 2: %ld assertions\n", checks);
}
