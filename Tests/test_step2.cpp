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
#include "../Source/Evolve.cpp"
#include "../Source/GrainCloud.cpp"
#include "../Source/PlateReverb.cpp"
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

// The limiter sanitises and clamps the output, so "finite and below 5 V" at the output cannot
// reveal a fault inside the delay. These look at the delay itself: filter states and line.
static void checkInternals(dub::Engine &e, const std::vector<float> &mem, int loopFrames, int sr,
                           long i) {
    for (int n = 0; n < 8; ++n) {
        float m = e.delay.stateMagnitude(n);
        CHECK(std::isfinite(m) && m <= 40.f);
    }
    if (i % 4801 == 0) {
        const float *line = mem.data() + 16 + 2 * loopFrames;
        for (int k = 0; k < 6 * sr * 2; k += 53)
            CHECK(std::isfinite(line[k]) && fabsf(line[k]) <= 5.0001f);
    }
}
// T1: with the new parameters at their defaults the engine must equal Beta 0.1.1.
static bool regressionPing = true; // Ping pong for the whole run (see automate)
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
    c.clear = (seed % 31) == 0;
    c.run = (seed % 29) != 0;
    // Ping pong does not move within a run since b9: the engine now cross-fades a Ping pong
    // switch (20 ms) where 0.1.1 switched hard, so with a moving switch the two differ on purpose
    // (0.63 V at 48 kHz when it was toggled here). The regression runs once with it constantly
    // on and once constantly off. The switch itself is tested in test_b10.cpp.
    c.ping = regressionPing;
    c.bpm = 60 + seed % 120;
    c.lowpass = 200 + seed % 15801;
    c.highpass = 10 + seed % 1991;
    c.density = seed % 3;
    c.complexity = seed % 4;
    c.external = (seed % 5) == 0;
    static const int ppqn[3] = {1, 4, 24};
    c.ppqn = ppqn[seed % 3];
    c.seed = 1 + seed % 9;
    c.reset = (seed % 37) == 0;
}
static void regressionRun(int sr) {
    {
        Rig<ref011::Engine> a(sr);
        Rig<dub::Engine> b(sr);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        uint32_t seed = 7;
        float worst = 0;
        double wetEnergy = 0;
        rngState = 99;
        for (int i = 0; i < sr * 30; ++i) {
            if (i % 24 == 0) {
                if (i % (24 * 400) == 0) {
                    seed = seed * 1664525u + 1013904223u;
                    automate(a.e.c, seed >> 8);
                    automate(b.e.c, seed >> 8);
                    // Since b12 a Freeze that ends a running recording cross-fades into the loop
                    // (0.1.1 jumped: a click). That one event is excluded from the exact
                    // comparison: no freeze while a recording runs.
                    if (b.e.loop.isRecording())
                        a.e.c.freeze = b.e.c.freeze = false;
                }
                a.e.prepare();
                b.e.prepare();
            }
            float n = noise() * .6f;
            float l = chord(i, sr) + n, r = chord(i + 37, sr) - n;
            CHECK(fabsf(l) <= 5.f && fabsf(r) <= 5.f);
            // External clock (about 125 BPM at 4 PPQN) and an occasional reset pulse.
            float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
            float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
            auto ya = a.e.process(ref011::Stereo(l, r), clk, rst);
            auto yb = b.e.process(dub::Stereo(l, r), clk, rst);
            wetEnergy += fabs(ya.l - l * (1 - a.e.c.mix));
            float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
            if (d > worst)
                worst = d;
            CHECK(d <= 1e-6f);
        }
        CHECK(wetEnergy > sr); // the wet path really carries signal
        std::printf("PASS T1 regression vs 0.1.1 at %d Hz, Ping pong constantly %s: max difference "
                    "%g V over 30 s\n",
                    sr, regressionPing ? "on" : "off", worst);
    }
}
static void regressionTest() {
    for (int sr : {44100, 48000, 96000}) {
        regressionPing = true;
        regressionRun(sr);
        regressionPing = false;
        regressionRun(sr);
    }
    regressionPing = true;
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
    for (int sr : {44100, 48000, 96000}) { // (c) recovery after 1 s at 10 V, then 0.5 V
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
        CHECK(within >= sr * 5 / 10 && within <= sr * 6 / 10); // neither too slow nor too fast
        CHECK(exact >= 0 && exact <= sr * 2);
        std::printf("     limiter recovery at %d Hz: 0.1 dB after %d ms, exact unity after %d ms\n",
                    sr, within * 1000 / sr, exact * 1000 / sr);
    }
    for (double hz : {20.0, 30.0, 40.0, 50.0, 60.0, 100.0, 1000.0}) { // (d) gain ripple, 7 V sine
        Limiter lim;
        lim.init(sr);
        float lo = 1, hi = 0;
        for (int i = 0; i < sr * 3; ++i) {
            lim.process({7.f * (float)std::sin(2 * kPi * hz * i / sr), 0});
            if (i > sr) {
                lo = fminf(lo, lim.currentGain());
                hi = fmaxf(hi, lim.currentGain());
            }
        }
        float rippleDb = 20.f * log10f(hi / lo);
        CHECK(rippleDb <= .1f);
        std::printf("     limiter gain ripple at %g Hz: %.3f dB\n", hz, rippleDb);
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
    for (float volts : {5.f, 4.95f, 4.9f}) { // (g) after an over, legal input releases fully
        Limiter lim;
        lim.init(sr);
        for (int i = 0; i < sr; ++i)
            lim.process({10.f * (float)std::sin(2 * kPi * 100 * i / sr), 0});
        for (int i = 0; i < sr * 4; ++i) {
            float x = volts * (float)std::sin(2 * kPi * 100 * i / sr);
            Stereo y = lim.process({x, x});
            if (i > sr * 2) {
                CHECK(!lim.active());
                CHECK(y.l == x && y.r == x);
            }
        }
    }
    { // (f) the ceiling also holds in the sample where the release snaps back to unity
        Limiter lim;
        lim.init(sr);
        lim.process({10.f, 0});
        const float hot = nextafterf(5.f, 6.f);
        for (int i = 0; i < sr * 3; ++i) {
            Stereo y = lim.process({hot, -hot});
            CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
        }
    }
    { // NaN and Inf must not break the gain computer
        Limiter lim;
        lim.init(sr);
        const float nan = std::numeric_limits<float>::quiet_NaN(),
                    inf = std::numeric_limits<float>::infinity();
        const Stereo bad[6] = {{nan, 1}, {100, nan}, {inf, 1}, {1, -inf}, {nan, nan}, {-inf, inf}};
        for (const Stereo &b : bad) {
            Stereo y = lim.process(b);
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
            CHECK(lim.currentGain() >= .25f && lim.currentGain() <= 1.f); // never collapses to 0
        }
        Stereo y = lim.process({1, 1});
        CHECK(y.l > .2f && y.r > .2f);
    }
    std::puts("PASS T10 limiter: transparent below 5 V, ceiling, recovery, ripple, stereo link");
}
// Hot input: the new engine equals limiter(0.1.1 engine) bit for bit, so the limiter sits after
// the dry/wet mix and nothing else changed for loud signals.
static void hotRegressionTest() {
    for (int sr : {44100, 48000, 96000}) {
        Rig<ref011::Engine> a(sr);
        Rig<dub::Engine> b(sr);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        dub::Limiter lim;
        lim.init((float)sr);
        uint32_t seed = 11;
        long active = 0;
        rngState = 123;
        for (int i = 0; i < sr * 30; ++i) {
            if (i % 24 == 0) {
                if (i % (24 * 400) == 0) {
                    seed = seed * 1664525u + 1013904223u;
                    automate(a.e.c, seed >> 8);
                    automate(b.e.c, seed >> 8);
                    // Since b12 a Freeze that ends a running recording cross-fades into the loop
                    // (0.1.1 jumped: a click). That one event is excluded from the exact
                    // comparison: no freeze while a recording runs.
                    if (b.e.loop.isRecording())
                        a.e.c.freeze = b.e.c.freeze = false;
                }
                a.e.prepare();
                b.e.prepare();
            }
            float n = noise() * 4.f;
            float l = 4.f * chord(i, sr) + n, r = 4.f * chord(i + 37, sr) - n;
            auto ya = a.e.process(ref011::Stereo(l, r));
            dub::Stereo want = lim.process({ya.l, ya.r});
            auto yb = b.e.process(dub::Stereo(l, r));
            CHECK(fabsf(yb.l - want.l) <= 1e-6f && fabsf(yb.r - want.r) <= 1e-6f);
            CHECK(fabsf(yb.l) <= 5.f && fabsf(yb.r) <= 5.f);
            if (b.e.limiter.working())
                ++active;
        }
        CHECK(active > sr);
    }
    std::puts("PASS hot regression: engine equals limiter(0.1.1 engine) for input up to 18 V");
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


// ---------------------------------------------------------------------------------------------
// Loop filter (DubDelay alone). With feedback 0 and type LP/BP/HP the returned echo is the
// input delayed and passed once through the loop filter, so its level is the filter response.
struct DelayRig {
    std::vector<float> mem;
    dub::DubDelay d;
    float sr, smooth;
    explicit DelayRig(float rate) : mem((size_t)rate * 2 + 16, 0.f), sr(rate) {
        d.init(mem.data(), (uint32_t)rate);
        smooth = 1.f - expf(-1.f / (sr * .02f));
    }
    dub::Stereo run(float x, float samples = 100, float fb = 0, float ping = 0) {
        return d.process({x, x}, samples, fb, ping, 0, smooth);
    }
    void settle(int n = 24000) {
        for (int i = 0; i < n; ++i)
            run(0);
    }
    // Steady-state gain for a sine of the given frequency (a multiple of 10 Hz at 48 kHz).
    double gain(double hz) {
        const int skip = 2400, n = 4800;
        double s = 0, c = 0;
        for (int i = 0; i < skip + n; ++i) {
            double ph = 2 * kPi * hz * i / sr;
            // 10 mV: far below the write saturator, so the measurement is linear.
            float y = 100.f * run(.01f * (float)std::sin(ph)).l;
            if (i >= skip) {
                s += y * std::sin(ph);
                c += y * std::cos(ph);
            }
        }
        return 2 * std::sqrt(s * s + c * c) / n;
    }
};
static double dB(double x) {
    return 20 * std::log10(x > 1e-30 ? x : 1e-30);
}
// The read position must never leave the buffer. Exact-size buffer, so AddressSanitizer sees any
// read past the end; guard values around a second copy catch it without the sanitizer.
static void bufferBoundsTest() {
    const uint32_t frames = 288000; // 6 s at 48 kHz, as on the device
    std::vector<float> exact((size_t)frames * 2, 0.f);
    std::vector<float> guarded((size_t)frames * 2 + 8, 1e30f);
    dub::DubDelay a, b;
    a.init(exact.data(), frames);
    b.init(guarded.data(), frames);
    for (size_t i = 0; i < (size_t)frames * 2; ++i)
        guarded[i] = 0.f;
    // Smoothing 1 puts the delay exactly on 12000.01 samples: once per pass the read position is
    // then a hair below zero and its wrap rounds up to exactly `frames`.
    const float smooth = 1.f;
    rngState = 9;
    for (uint32_t i = 0; i < frames * 4; ++i) {
        float x = noise();
        float drift = (i / frames) == 3 ? .0005f * (float)std::sin(i * .0001) : 0.f;
        dub::Stereo ya = a.process({x, x}, 12000.01f, .5f, 1, drift, smooth);
        dub::Stereo yb = b.process({x, x}, 12000.01f, .5f, 1, drift, smooth);
        CHECK(fabsf(ya.l) <= 5.01f && fabsf(yb.l) <= 5.01f);
        CHECK(ya.l == yb.l && ya.r == yb.r);
    }
    std::puts("PASS delay read position stays inside an exact-size buffer");
}
// T8: magnitude never above unity for any type and resonance; cutoff and peak where expected.
static void filterResponseTests() {
    using dub::DubDelay;
    double worstMax = -200, worstCut = 0, worstPeak = 0;
    for (int type = DubDelay::kLowpass; type <= DubDelay::kHighpass; ++type) {
        // Cutoffs reachable for each type: LP uses "low", HP uses "high", BP sqrt(low*high).
        const float lowSet[5] = {200, 800, 2000, 4500, 8000};
        // High-pass cutoffs start at 100 Hz: below that the fixed 10 Hz one-pole adds its own loss.
        const float highSet[5] = {100, 200, 400, 1000, 2000};
        for (int ci = 0; ci < 5; ++ci) {
            float low = type == DubDelay::kHighpass ? 16000.f : lowSet[ci];
            float high = type == DubDelay::kLowpass ? 10.f : highSet[ci];
            if (type == DubDelay::kBandpass) {
                static const float bpHigh[5] = {25, 100, 400, 1000, 1200};
                high = bpHigh[ci];
                low = high * 16.f; // centre = 4 * high; low stays below the 0.4 * sr clamp
            }
            double fc = type == DubDelay::kLowpass
                            ? low
                            : (type == DubDelay::kHighpass ? high : std::sqrt((double)low * high));
            for (int ri = 0; ri <= 10; ++ri) {
                DelayRig r(48000);
                r.d.configure(48000, low, high, 0, type, ri * .1f, 0);
                r.settle();
                double maxGain = 0, peakHz = 0;
                for (int k = 0; k <= 24; ++k) {
                    double hz = 10 * std::floor(.5 + 5 * std::pow(400.0, k / 24.0)); // 50..20000
                    double gn = r.gain(hz);
                    if (gn > maxGain) {
                        maxGain = gn;
                        peakHz = hz;
                    }
                }
                double fcHz = 10 * std::floor(.5 + fc / 10), atFc = r.gain(fcHz);
                if (atFc > maxGain)
                    maxGain = atFc;
                (void)peakHz;
                worstMax = std::fmax(worstMax, dB(maxGain));
                CHECK(dB(maxGain) <= .05);
                if (type == DubDelay::kBandpass) {
                    // Peak of the band-pass is unity at the centre for every resonance.
                    if (fc >= 300)
                        worstPeak = std::fmax(worstPeak, std::fabs(dB(atFc)));
                    // Below 300 Hz the fixed 10 Hz one-pole high-pass costs up to 0.1 dB more.
                    CHECK(std::fabs(dB(atFc)) <= (fc >= 300 ? .1 : .25));
                    // Centre accuracy: equal level a third of an octave either side (+-3 %).
                    double lo = r.gain(10 * std::floor(.5 + fc * .7937 / 10)),
                           hi = r.gain(10 * std::floor(.5 + fc * 1.26 / 10));
                    if (fc >= 300)
                        CHECK(std::fabs(dB(lo) - dB(hi)) <= (ri >= 5 ? 1.5 : .6));
                } else if (ri == 0) {
                    // Q = 0.5: two real poles at the cutoff, so exactly -6 dB there.
                    worstCut = std::fmax(worstCut, std::fabs(dB(atFc) + 6.02));
                    CHECK(std::fabs(dB(atFc) + 6.02) <= .3);
                } else if (ri == 10) {
                    // Full resonance: peak-normalised to unity close to the cutoff.
                    CHECK(dB(atFc) >= -1.0 && dB(atFc) <= .05);
                }
            }
        }
    }
    std::printf("PASS T8 filter response: max gain %+.3f dB, cutoff error %.3f dB, band-pass peak "
                "error %.3f dB\n",
                worstMax, worstCut, worstPeak);
}
// Soft type through the same measurement must still be the 0.1.1 response (raw first echo).
static void softTapTest() {
    DelayRig r(48000);
    r.d.configure(48000, 1000, 500, 0, dub::DubDelay::kSoft, 1, 0);
    r.settle();
    CHECK(!r.d.filterActive());
    for (double hz : {100.0, 1000.0, 8000.0})
        CHECK(std::fabs(dB(r.gain(hz))) < .05); // unfiltered; 0.03 dB is read interpolation
    std::puts("PASS Soft type: first echo unfiltered, state-variable filter off");
}
// T5: resonance alone must never sustain the loop.
static void noSelfOscillationTest() {
    for (int type = dub::DubDelay::kLowpass; type <= dub::DubDelay::kHighpass; ++type) {
        DelayRig r(48000);
        r.d.configure(48000, 2000, 300, 0, type, 1, 0);
        r.settle();
        double early = 0, late = 0;
        for (int i = 0; i < 48000 * 21; ++i) {
            float y = r.run(i < 48 ? 4.f : 0.f, 4800, .9f, 1).l;
            CHECK(std::isfinite(y));
            if (i >= 48000 && i < 96000)
                early += (double)y * y;
            if (i >= 48000 * 20)
                late += (double)y * y;
        }
        CHECK(early > 1e-6);
        CHECK(std::sqrt(late / early) < 1e-3);
    }
    std::puts("PASS T5 no self-oscillation at feedback 90 %, resonance 100 %");
}
static float chordSteady(int i, int sr) { // noise-free four-note chord, 2 V peak
    static const float f[4] = {110.f, 164.81f, 220.f, 329.63f};
    double s = 0;
    for (int k = 0; k < 4; ++k)
        s += std::sin(2 * kPi * f[k] * i / sr);
    return (float)(s * .5);
}
// T6: switching the filter type must not click. Measured at the delay tap and engine output.
static void typeSwitchTest() {
    const int sr = 48000;
    float steadyTap = 0, steadyOut = 0;
    for (int type = 0; type < 4; ++type) {
        Rig<dub::Engine> r(sr);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 1;
        c.feedback = .7f;
        c.drift = 0;
        c.resonance = .5f;
        c.filterType = type;
        dub::Stereo prev;
        float prevTap = 0;
        for (int i = 0; i < sr * 6; ++i) {
            if (i % 24 == 0)
                r.e.prepare();
            float x = chordSteady(i, sr);
            auto y = r.e.process({x, x});
            float tap = y.l - x; // mix 100 %: wet = source + echo, both below the 5 V soft clip
            if (i > sr * 2) {
                steadyOut = fmaxf(steadyOut, fabsf(y.l - prev.l));
                steadyTap = fmaxf(steadyTap, fabsf(tap - prevTap));
            }
            prev = y;
            prevTap = tap;
        }
    }
    Rig<dub::Engine> r(sr);
    auto &c = r.e.c;
    c.mix = 1;
    c.dub = 1;
    c.feedback = .7f;
    c.drift = 0;
    c.resonance = .5f;
    static const int order[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 2}, {2, 0},
                                     {0, 3}, {3, 1}, {1, 3}, {3, 2}, {2, 1}, {1, 0}};
    float worstOut = 0, worstTap = 0, prevTap = 0;
    dub::Stereo prev;
    for (int i = 0; i < sr * 30; ++i) {
        if (i % (sr / 4) == 0)
            c.filterType = order[(i / (sr / 4)) % 12][1];
        if (i % 24 == 0)
            r.e.prepare();
        float x = chordSteady(i, sr);
        auto y = r.e.process({x, x});
        float tap = y.l - x;
        if (i > sr * 2) {
            worstOut = fmaxf(worstOut, fabsf(y.l - prev.l));
            worstTap = fmaxf(worstTap, fabsf(tap - prevTap));
        }
        prev = y;
        prevTap = tap;
        CHECK(std::isfinite(y.l) && fabsf(y.l) <= 5.f);
        checkInternals(r.e, r.mem, 4 * sr, sr, i);
    }
    CHECK(worstOut <= 1.5f * steadyOut);
    CHECK(worstTap <= 1.5f * steadyTap);
    std::printf("PASS T6 type switching: largest step %.3f V vs steady %.3f V (output)\n", worstOut,
                steadyOut);
}
// T7 (part): full-range jumps of TONE and Resonance every block, and slow sweeps.
static void sweepTest() {
    const int sr = 48000;
    float worstStep[2] = {0, 0};
    for (int mode = 0; mode < 2; ++mode) {
        for (int type = 0; type < 4; ++type) {
            Rig<dub::Engine> r(sr);
            auto &c = r.e.c;
            c.mix = 1;
            c.dub = 1;
            c.feedback = .9f;
            c.filterType = type;
            rngState = 17 + type;
            float peak = 0, step = 0, prevL = 0;
            for (int i = 0; i < sr * 20; ++i) {
                if (i % 24 == 0) {
                    if (mode == 0) { // jumps
                        // High bits: the lowest bit of this generator just alternates.
                        c.tone = ((rnd() >> 16) & 1) ? 1.f : -1.f;
                        c.resonance = ((rnd() >> 16) & 1) ? 1.f : 0.f;
                    } else { // 2 s sweeps
                        double ph = (double)i / (sr * 2);
                        c.tone = (float)std::sin(2 * kPi * ph);
                        c.resonance = (float)(.5 + .5 * std::sin(2 * kPi * ph * 1.3));
                    }
                    r.e.prepare();
                }
                auto y = r.e.process({2.f * (float)std::sin(2 * kPi * 997 * i / sr),
                                      2.f * (float)std::sin(2 * kPi * 997 * i / sr)});
                CHECK(std::isfinite(y.l) && std::isfinite(y.r));
                checkInternals(r.e, r.mem, 4 * sr, sr, i);
                CHECK(!r.e.limiter.active()); // 2 V in: the output stage never has to step in
                peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
                if (i > sr)
                    step = fmaxf(step, fabsf(y.l - prevL));
                prevL = y.l;
            }
            CHECK(peak <= 5.f);
            worstStep[mode] = fmaxf(worstStep[mode], step);
        }
    }
    // A 997 Hz sine at the peak level seen has a largest step of 2*pi*997/sr per volt.
    std::printf("PASS T7 TONE and Resonance: states and line bounded; largest output step %.3f V "
                "(jumps), %.3f V (sweeps)\n",
                worstStep[0], worstStep[1]);
}
// T11: TONE moves the echoes monotonically from dark to bright and never silences them.
static void toneTest() {
    for (int type : {0, 1}) {
        double last = -1;
        for (int step = -4; step <= 4; ++step) {
            DelayRig r(48000);
            r.d.configure(48000, 4500, 100, step * .25f, type, 0, 0);
            r.settle();
            rngState = 3;
            const int delaySamples = 12000;
            double e1 = 0, e3 = 0, d3 = 0;
            float prev = 0;
            for (int i = 0; i < delaySamples * 4; ++i) {
                float y = r.run(i < 2400 ? noise() : 0.f, (float)delaySamples, .7f, 0).l;
                int echo = i / delaySamples;
                if (echo == 1)
                    e1 += (double)y * y;
                if (echo == 3) {
                    e3 += (double)y * y;
                    d3 += (double)(y - prev) * (y - prev);
                }
                prev = y;
            }
            CHECK(e1 > 0 && e3 > 0);
            double brightness = std::sqrt(d3 / e3); // rises with the spectral centroid
            CHECK(brightness > last);
            last = brightness;
            CHECK(dB(std::sqrt(e3 / e1)) >= -30);
        }
    }
    std::puts("PASS T11 TONE: echo 3 brightness rises monotonically, level stays above -30 dB");
}
// T13: after the tail has died there are no denormals in filter states or in the delay line.
static void denormalTest() {
    const int sr = 48000;
    for (int variant = 0; variant < 8; ++variant) {
        int type = variant & 3, block = variant < 4 ? 24 : 128;
        Rig<dub::Engine> r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 1;
        c.feedback = .5f;
        c.filterType = type;
        c.resonance = .8f;
        if (variant >= 4) { // widest low-pass: the fastest decay towards zero
            c.lowpass = 16000;
            c.tone = 1;
        }
        for (int i = 0; i < sr * 62; ++i) {
            if (i % block == 0)
                r.e.prepare();
            float x = i < sr * 2 ? chordSteady(i, sr) : 0.f;
            r.e.process({x, x});
            if (i > sr * 2)
                for (int n = 0; n < 8; ++n) {
                    float m = r.e.delay.stateMagnitude(n);
                    CHECK(m == 0.f || m >= 1e-30f); // subnormals start at 1.2e-38
                }
        }
        r.e.prepare();
        for (int n = 0; n < 8; ++n)
            CHECK(r.e.delay.stateMagnitude(n) == 0.f);
        const float *line = r.mem.data() + 16 + 2 * 2 * sr;
        for (int i = 0; i < 6 * sr * 2; ++i)
            CHECK(line[i] == 0.f);
    }
    std::puts("PASS T13 no denormals: states and delay line reach exact zero in silence");
}
// T9: saturation. Measured at the raw tap (type Soft, feedback 0): the echo is the written signal.
static void saturationTests() {
    const int sr = 48000, n = sr; // one second: every component falls on an exact 1 Hz bin
    auto render = [&](float sat, double hz, float volts, std::vector<double> &y) {
        DelayRig r((float)sr);
        r.d.configure((float)sr, 16000, 10, 0, dub::DubDelay::kSoft, 0, sat);
        r.settle();
        y.resize(n);
        for (int i = 0; i < sr + n; ++i) {
            float v = r.run(volts * (float)std::sin(2 * kPi * hz * i / sr)).l;
            if (i >= sr)
                y[i - sr] = v;
        }
    };
    auto bin = [&](const std::vector<double> &y, int hz) { // amplitude of one 1 Hz bin
        double s = 0, c = 0;
        for (int i = 0; i < n; ++i) {
            s += y[i] * std::sin(2 * kPi * hz * i / (double)n);
            c += y[i] * std::cos(2 * kPi * hz * i / (double)n);
        }
        return 2 * std::sqrt(s * s + c * c) / n;
    };
    std::vector<double> y;
    for (float sat : {0.f, .5f, 1.f}) { // small-signal gain is unity at every setting
        render(sat, 1000, .01f, y);
        CHECK(std::fabs(dB(bin(y, 1000) / .01)) <= .1);
    }
    { // odd-symmetric: no DC and no even harmonics
        render(1, 220, 1, y);
        double mean = 0, fund = bin(y, 220);
        for (double v : y)
            mean += v;
        CHECK(std::fabs(mean / n) <= 1e-3);
        for (int h : {440, 880, 1320})
            CHECK(dB(bin(y, h) / fund) <= -80);
        CHECK(dB(bin(y, 660) / fund) > -40); // it does saturate: third harmonic is there
    }
    for (float sat : {0.f, .5f, 1.f}) { // ceiling 5/D for any input
        DelayRig r((float)sr);
        r.d.configure((float)sr, 16000, 10, 0, dub::DubDelay::kSoft, 0, sat);
        r.settle();
        rngState = 11;
        float peak = 0, limit = 5.f / (1.f + 5.f * sat * sat);
        for (int i = 0; i < sr * 2; ++i)
            peak = fmaxf(peak, fabsf(r.run(noise() * 20.f).l));
        CHECK(peak <= limit * 1.0001f && peak > limit * .98f);
    }
    for (double hz : {997.0, 4999.0})
        for (float sat : {.5f, 1.f}) { // aliasing: everything that is not an odd harmonic
            render(sat, hz, 3, y);
            double total = 0, harmonics = 0, fund = bin(y, (int)hz);
            for (double v : y)
                total += v * v;
            total = total / n * 2; // squared amplitude scale
            for (int k = 1; k * hz < sr / 2; k += 2) {
                double a = bin(y, (int)(k * hz));
                harmonics += a * a;
            }
            double rest = total - harmonics, restDb = dB(std::sqrt(rest > 0 ? rest : 0) / fund);
            // The same, but only folded harmonics that land below 16 kHz (the audible ones).
            double audible = 0;
            for (int k = 1; k < 400; k += 2) {
                double f = k * hz;
                if (f < sr / 2)
                    continue;
                f = std::fmod(f, (double)sr);
                if (f > sr / 2)
                    f = sr - f;
                if (f < 16000) {
                    double a = bin(y, (int)(f + .5));
                    audible += a * a;
                }
            }
            double audibleDb = dB(std::sqrt(audible) / fund);
            std::printf("     aliasing %g Hz 3 V, Saturation %.0f %%: %.1f dBc below 16 kHz, %.1f dBc "
                        "in total\n",
                        hz, sat * 100, audibleDb, restDb);
            CHECK(audibleDb <= (hz < 1000 ? -60 : -20));
            CHECK(restDb <= (hz < 1000 ? -60 : -10));
        }
    std::puts("PASS T9 saturation: unity small-signal gain, no DC or even harmonics, ceiling 5/D");
}
// Moving Saturation must not click or raise the level (no make-up gain).
static void saturationSweepTest() {
    const int sr = 48000;
    float steady = 0, steadyPeak = 0, moving = 0, movingPeak = 0;
    for (int run = 0; run < 3; ++run) { // 0: Saturation 0, 1: Saturation 100, 2: moving
        Rig<dub::Engine> r(sr);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 1;
        c.feedback = .9f;
        c.saturation = run == 1 ? 1.f : 0.f;
        rngState = 23;
        float prev = 0;
        for (int i = 0; i < sr * 20; ++i) {
            if (i % 24 == 0) {
                if (run == 2)
                    c.saturation = i < sr * 10
                                       ? (((rnd() >> 16) & 1) ? 1.f : 0.f)
                                       : (float)(.5 + .5 * std::sin(2 * kPi * i / (sr * 2.0)));
                r.e.prepare();
            }
            float x = 2.f * (float)std::sin(2 * kPi * 997 * i / sr);
            auto y = r.e.process({x, x});
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            checkInternals(r.e, r.mem, 4 * sr, sr, i);
            CHECK(!r.e.limiter.active());
            if (i > sr * 2) {
                float step = fabsf(y.l - prev), peak = fabsf(y.l);
                if (run == 2) {
                    moving = fmaxf(moving, step);
                    movingPeak = fmaxf(movingPeak, peak);
                } else {
                    steady = fmaxf(steady, step);
                    steadyPeak = fmaxf(steadyPeak, peak);
                }
            }
            prev = y.l;
        }
        CHECK(r.e.delay.currentDrive() >= 1.f && r.e.delay.currentDrive() <= 6.f);
    }
    CHECK(moving <= 2.f * steady);           // design T7: no clicks
    CHECK(movingPeak <= steadyPeak * 1.05f); // never louder than the loudest fixed setting
    std::printf("PASS T7 Saturation jumps and sweeps: largest step %.3f V vs steady %.3f V, peak "
                "%.2f V vs %.2f V\n",
                moving, steady, movingPeak, steadyPeak);
    { // Saturation back to 0 lands exactly on drive 1, i.e. on the 0.1.1 path again
        DelayRig r(48000);
        r.d.configure(48000, 4500, 100, 0, 0, 0, 1);
        r.settle();
        CHECK(r.d.currentDrive() == 6.f);
        r.d.configure(48000, 4500, 100, 0, 0, 0, 0);
        r.settle();
        CHECK(r.d.currentDrive() == 1.f);
    }
}

// Tails die while every control jumps each block (time-varying loop, feedback 94 %).
static void modulatedDecayTest() {
    DelayRig r(48000);
    rngState = 101;
    double late = 0;
    for (int i = 0; i < 48000 * 31; ++i) {
        if (i % 24 == 0) {
            r.d.configure(48000, 200 * powf(80.f, (rnd() >> 8) / 16777216.f),
                          10 * powf(200.f, (rnd() >> 8) / 16777216.f),
                          ((rnd() >> 16) & 1) ? 1.f : -1.f, (rnd() >> 16) % 4,
                          ((rnd() >> 16) & 1) ? 1.f : 0.f, ((rnd() >> 16) & 1) ? 1.f : 0.f);
            r.d.hygiene();
            float sum = r.d.weight(0) + r.d.weight(1) + r.d.weight(2) + r.d.weight(3);
            CHECK(fabsf(sum - 1.f) < 1e-4f); // the output weights stay convex
        }
        float y = r.run(i < 48000 ? noise() * 4.f : 0.f, 4800, .94f, 1).l;
        CHECK(std::isfinite(y) && fabsf(y) <= 10.f);
        if (i >= 48000 * 30)
            late += (double)y * y;
    }
    CHECK(late < 1e-12);
    std::puts("PASS tails die while all filter controls jump every block (feedback 94 %)");
}
// A bad control value must not poison the delay for good.
static void badControlRecoveryTest() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (int which = 0; which < 6; ++which) {
        DelayRig r(48000);
        r.d.configure(which == 0 ? nan : 48000.f, which == 1 ? nan : 4500.f,
                      which == 2 ? nan : 100.f, which == 3 ? nan : 0.f, 1,
                      which == 4 ? nan : .5f, which == 5 ? nan : 0.f);
        for (int i = 0; i < 4800; ++i) {
            if (i % 24 == 0)
                r.d.hygiene();
            // Also non-finite per-sample arguments: delay time and feedback.
            r.d.process({1, 1}, i == 100 ? nan : 100.f, i == 200 ? nan : .5f, 0, 0, r.smooth);
        }
        r.d.configure(48000, 4500, 100, 0, 1, .5f, 0);
        double e = 0;
        for (int i = 0; i < 48000; ++i) {
            if (i % 24 == 0)
                r.d.hygiene();
            float y = r.run((float)std::sin(2 * kPi * 440 * i / 48000.0)).l;
            if (i > 24000) {
                CHECK(std::isfinite(y));
                e += (double)y * y;
            }
        }
        CHECK(e > 1000); // the echo is back
    }
    std::puts("PASS non-finite control values heal within a block");
}
// Smoothed weights and gains reach their targets exactly; nothing idles in the denormal range.
static void weightDenormalTest() {
    DelayRig r(48000);
    r.d.configure(48000, 4500, 100, 0, dub::DubDelay::kLowpass, .5f, 0);
    for (int i = 0; i < 48000 * 5; ++i) {
        if (i % 24 == 0)
            r.d.hygiene();
        r.d.process({.1f, .1f}, 100, 0, 0, 0, r.smooth); // feedback 0 as well
    }
    for (int n = 0; n < 4; ++n)
        CHECK(r.d.weight(n) == (n == dub::DubDelay::kLowpass ? 1.f : 0.f));
    Rig<dub::Engine> e(48000);
    e.e.c.mix = e.e.c.dub = e.e.c.drift = e.e.c.width = 0;
    for (int i = 0; i < 48000 * 5; ++i) {
        if (i % 24 == 0)
            e.e.prepare();
        dub::Stereo y = e.e.process({1, -1});
        if (i > 48000 * 4)
            CHECK(y.l == 1.f && y.r == -1.f); // MIX 0 is exactly dry
    }
    std::puts("PASS smoothed weights and gains land exactly on their targets");
}
// Type switching measured at the real delay tap, with a click detector (second difference).
static void typeSwitchTapTest() {
    const int sr = 48000;
    for (float res : {0.f, .5f, 1.f}) {
        float steadyStep = 0, steadyBend = 0;
        for (int pass = 0; pass < 2; ++pass) { // 0: each type alone, 1: switching
            for (int variant = 0; variant < (pass ? 8 : 4); ++variant) {
                DelayRig r((float)sr);
                int type = pass ? 0 : variant;
                float p1 = 0, p2 = 0, worstStep = 0, worstBend = 0;
                for (int i = 0; i < sr * 8; ++i) {
                    if (pass && i >= sr * 3 && (i - variant * 24 * 37) % (sr / 4) == 0)
                        type = (type + 1 + (i / (sr / 4)) % 3) % 4;
                    if (i % 24 == 0) {
                        r.d.configure((float)sr, 4500, 100, 0, type, res, 0);
                        r.d.hygiene();
                    }
                    float x = chordSteady(i, sr);
                    float y = r.d.process({x, x}, 9000, .7f, 1, 0, r.smooth).l;
                    if (i > sr * 2) {
                        worstStep = fmaxf(worstStep, fabsf(y - p1));
                        worstBend = fmaxf(worstBend, fabsf(y - 2 * p1 + p2));
                    }
                    p2 = p1;
                    p1 = y;
                }
                if (!pass) {
                    steadyStep = fmaxf(steadyStep, worstStep);
                    steadyBend = fmaxf(steadyBend, worstBend);
                } else {
                    // A level transient while the comb re-settles is fine (measured up to 1.7x
                    // of the quieter type's own step). A click would bend the waveform sharply.
                    CHECK(worstStep <= 2.f * steadyStep);
                    CHECK(worstBend <= steadyBend + .01f);
                }
            }
        }
    }
    std::puts("PASS T6 at the delay tap: no click on type switches at resonance 0/50/100 %");
}
// Hold keeps a chord a chord: after a minute at 110 % all four notes are still there in about
// the same balance, in every filter type, and nothing has become louder. (With loop gain above 1
// the band-pass loop collapsed to a single growing tone within 15 s.)
static void holdKeepsChordTest() {
    const int sr = 48000, delaySamples = 9600; // 200 ms: every chord note fits whole periods
    static const double f[4] = {110, 165, 220, 330};
    double worstFade = 1;
    for (int type = 0; type < 4; ++type)
        for (float tone : {-1.f, 0.f, 1.f}) {
            DelayRig r((float)sr);
            r.d.configure((float)sr, 2500, 200, tone, type, type ? .5f : 0.f, 0);
            r.settle();
            double early[4], late[4], rmsEarly = 0, rmsLate = 0;
            double sn[4] = {0, 0, 0, 0}, cs[4] = {0, 0, 0, 0};
            for (int i = 0; i < sr * 61; ++i) {
                if (i % 24 == 0)
                    r.d.hygiene();
                double x = 0;
                if (i < delaySamples)
                    for (int k = 0; k < 4; ++k)
                        x += .1 * std::sin(2 * kPi * f[k] * i / sr); // quiet: far below the saturator
                float y = r.d.process({(float)x, (float)x}, (float)delaySamples, 1.10f, 1, 0,
                                      r.smooth).l;
                CHECK(std::isfinite(y));
                bool a = i >= sr * 9 && i < sr * 10, b = i >= sr * 60;
                if (a || b) {
                    for (int k = 0; k < 4; ++k) {
                        sn[k] += y * std::sin(2 * kPi * f[k] * i / sr);
                        cs[k] += y * std::cos(2 * kPi * f[k] * i / sr);
                    }
                    (a ? rmsEarly : rmsLate) += (double)y * y;
                }
                if (i == sr * 10 - 1 || i == sr * 61 - 1)
                    for (int k = 0; k < 4; ++k) {
                        (i < sr * 11 ? early : late)[k] = std::sqrt(sn[k] * sn[k] + cs[k] * cs[k]);
                        sn[k] = cs[k] = 0;
                    }
            }
            CHECK(rmsEarly > 0);
            CHECK(rmsLate <= rmsEarly * 1.02); // never louder
            // Still clearly there. It does fade slowly: each pass goes through the soft saturator,
            // the read interpolation and the 2 Hz DC blocker (about a third per minute at 200 ms).
            CHECK(rmsLate >= rmsEarly * .4);
            worstFade = std::fmin(worstFade, rmsLate / rmsEarly);
            for (int k = 0; k < 4; ++k) {
                CHECK(early[k] > 0);
                double ratio = late[k] / early[k];
                CHECK(ratio > .3 && ratio < 1.1); // every note survives in about the same balance
            }
        }
    std::printf("PASS hold at 110 %%: after 60 s the chord is still a chord in every type and TONE "
                "(level keeps at least %.0f %%)\n",
                100 * std::sqrt(worstFade));
}
// Nothing in the loop has gain above 1, also between 100 and 110 % and at full resonance: after
// a quiet burst no pass ever carries more energy than an earlier one. This is the test that
// would catch a return of the tip-over.
static void holdNeverGrowsTest() {
    const int sr = 48000, delaySamples = 4800;
    for (float fb : {1.02f, 1.05f, 1.08f, 1.10f})
        for (int type = 0; type < 4; ++type)
            for (float tone : {-1.f, 0.f, 1.f}) {
                DelayRig r((float)sr);
                r.d.configure((float)sr, 2500, 200, tone, type, type ? 1.f : 0.f, 0);
                r.settle();
                rngState = 61;
                double lowest = 1e30;
                for (int pass = 0; pass < 200; ++pass) {
                    double energy = 0;
                    for (int i = 0; i < delaySamples; ++i) {
                        if (i % 24 == 0)
                            r.d.hygiene();
                        float x = pass == 0 ? noise() * .01f : 0.f;
                        dub::Stereo y = r.d.process({x, x}, (float)delaySamples, fb, 1, 0, r.smooth);
                        energy += (double)y.l * y.l + (double)y.r * y.r;
                    }
                    if (pass >= 3) { // from the first passes that are pure recirculation
                        // 25 % covers ringing that spills across the window edge. A loop gain of
                        // 1.1 would raise the energy by 21 % on every single pass.
                        // (Below 1e-20 the tail is being flushed to zero; ratios mean nothing.)
                        CHECK(energy <= lowest * 1.25 || energy < 1e-20);
                        lowest = std::fmin(lowest, energy);
                    }
                }
            }
    std::puts("PASS hold 102-110 %: energy per pass never rises, every type, TONE and full resonance");
}
// Re-entering hold must not thump: bass held before, hold left, line emptied, a quiet note played,
// hold entered again. Below 20 Hz there must be next to nothing at the tap.
static void holdReentryTest() {
    const int sr = 48000;
    DelayRig r((float)sr);
    r.d.configure((float)sr, 4500, 100, 0, 0, 0, 0);
    r.settle();
    float fb = 1.10f;
    double lowSin = 0, lowCos = 0, peak = 0;
    for (int i = 0; i < sr * 16; ++i) {
        if (i % 24 == 0)
            r.d.hygiene();
        double t = (double)i / sr;
        float x = 0;
        if (t < 1)
            x = 4.f * (float)std::sin(2 * kPi * 40 * t); // loud bass into the hold
        if (i == sr * 3 + 300)
            fb = 0; // leave hold in the middle of a bass cycle; the line empties
        if (t >= 8 && t < 8.1) // one delay length, so it does not stack on itself
            x = .05f * (float)std::sin(2 * kPi * 1000 * t); // a quiet note
        if (i == sr * 8)
            fb = 1.10f; // hold again, together with the note
        float y = r.d.process({x, x}, 4800, fb, 0, 0, r.smooth).l;
        if (t >= 9 && t < 11) { // 5, 10 and 15 Hz components of the tap
            for (int hz = 5; hz <= 15; hz += 5) {
                lowSin += y * std::sin(2 * kPi * hz * t);
                lowCos += y * std::cos(2 * kPi * hz * t);
            }
            peak = std::fmax(peak, std::fabs(y));
        }
    }
    double low = 2 * std::sqrt(lowSin * lowSin + lowCos * lowCos) / (2.0 * sr);
    CHECK(low <= .002);
    CHECK(peak <= .06 && peak >= .03); // the held note itself, nothing added
    std::printf("PASS hold re-entry: %.4f V below 20 Hz, held note peak %.3f V\n", low, peak);
}
// How much a held signal darkens (reported so that a change is noticed; see design notes).
static void holdDarkeningReport() {
    const int sr = 48000;
    for (double hz : {330.0, 1000.0, 2000.0}) {
        DelayRig r((float)sr);
        r.d.configure((float)sr, 4500, 100, 0, 0, 0, 0);
        r.settle();
        double first = 0, last = 0;
        for (int i = 0; i < sr * 21; ++i) {
            if (i % 24 == 0)
                r.d.hygiene();
            float x = i < 4800 ? .01f * (float)std::sin(2 * kPi * hz * i / sr) : 0.f;
            float y = r.d.process({x, x}, 4800, 1.10f, 0, 0, r.smooth).l;
            if (i >= 4800 && i < 9600)
                first += (double)y * y;
            if (i >= sr * 20 + 4800 && i < sr * 20 + 9600)
                last += (double)y * y;
        }
        double db = 10 * std::log10(last / first);
        std::printf("     hold, 100 ms delay, %4.0f Hz after 200 passes (20 s): %+.1f dB\n", hz, db);
        CHECK(db <= .1 && db >= (hz < 500 ? -2.0 : (hz < 1500 ? -6.0 : -16.0)));
    }
    std::puts("PASS hold darkening stays within the recorded range");
}
// Hold does not let DC pile up in the line (unity loop gain would integrate an offset).
static void holdDcTest() {
    DelayRig r(48000);
    r.d.configure(48000, 4500, 100, 0, 0, 0, 0);
    r.settle();
    float worst = 0;
    for (int i = 0; i < 48000 * 60; ++i) {
        if (i % 24 == 0)
            r.d.hygiene();
        float y = r.d.process({.5f, .5f}, 4800, 1.10f, 0, 0, r.smooth).l; // constant 0.5 V in
        if (i > 48000 * 30)
            worst = fmaxf(worst, fabsf(y));
    }
    CHECK(fabsf(worst - .5f) < .05f); // an integrating loop would sit at the 5 V ceiling
    std::printf("PASS hold at 110 %% with a 0.5 V offset at the input: line settles at %.2f V\n",
                worst);
}
// T4: just below 100 % every type still decays.
static void decayTest() {
    for (int type = 0; type < 4; ++type)
        for (float res : {0.f, 1.f}) {
            DelayRig r(48000);
            r.d.configure(48000, 4500, 100, 0, type, res, 0);
            r.settle();
            rngState = 31;
            double early = 0, late = 0;
            for (int i = 0; i < 48000 * 21; ++i) {
                float y = r.run(i < 4800 ? noise() * 3.f : 0.f, 4800, .99f, 1).l;
                if (i >= 48000 * 5 && i < 48000 * 6)
                    early += (double)y * y;
                if (i >= 48000 * 20)
                    late += (double)y * y;
            }
            CHECK(early > 0);
            CHECK(std::sqrt(late / early) < .5);
        }
    std::puts("PASS T4 feedback 99 %: every filter type decays");
}
// T3: at 110 % the delay holds its content: it never dies, never grows, stays bounded.
static void tipOverTest() {
    for (float sat : {0.f, .5f, 1.f})
        for (int variant = 0; variant < 7; ++variant) {
            int type = variant < 4 ? variant : variant - 3; // 4..6: LP/BP/HP at full resonance
            float res = variant < 4 ? (type ? .3f : 0.f) : 1.f;
            DelayRig r(48000);
            r.d.configure(48000, 4500, 100, 0, type, res, sat);
            r.settle();
            rngState = 41 + type;
            float limit = 5.f / (1.f + 5.f * sat * sat), mid = 0, last = 0;
            const float *line = r.mem.data();
            for (int i = 0; i < 48000 * 120; ++i) {
                float y = r.run(i < 96000 ? noise() * 20.f : 0.f, 9600, 1.10f, 1).l;
                CHECK(std::isfinite(y));
                // The line content is bounded by the saturator (checked below). The Soft tap is
                // an interpolation of it. A filtered tap may ring above it, but stays bounded.
                CHECK(fabsf(y) <= limit * (type ? 2.f : 1.0001f));
                if (i >= 48000 * 59 && i < 48000 * 60)
                    mid = fmaxf(mid, fabsf(y));
                if (i >= 48000 * 119)
                    last = fmaxf(last, fabsf(y));
            }
            for (int i = 0; i < 96000; ++i)
                CHECK(fabsf(line[i]) <= limit * 1.0001f);
            std::printf("     110 %% feedback, Saturation %3.0f %%, type %d, resonance %3.0f %%: "
                        "sustained peak %.2f V (60 s: %.2f V)\n",
                        sat * 100, type, res * 100, last, mid);
            // Held: hot content only settles slowly through the saturator (power law: about
            // 0.7 from 60 s to 120 s; measured 0.59 to 0.74).
            CHECK(mid > .005f && last >= .5f * mid);
            CHECK(last <= mid * 1.05f); // and no longer grows
        }
    std::puts("PASS T3 feedback 110 %: held, never growing, below the saturator ceiling");
}
// T2: worst case through the whole engine. Short form here; --soak runs five minutes each.
static void worstCaseTest(int seconds) {
    const int sr = 48000;
    const float nan = std::numeric_limits<float>::quiet_NaN(),
                inf = std::numeric_limits<float>::infinity();
    for (int type = 0; type < 4; ++type)
        for (float sat : {0.f, 1.f})
            for (float tone : {-1.f, 0.f, 1.f}) {
                Rig<dub::Engine> r(sr, 2);
                auto &c = r.e.c;
                c.mix = 1;
                c.dub = 1;
                c.feedback = 1.10f;
                c.resonance = 1;
                c.filterType = type;
                c.saturation = sat;
                c.tone = tone;
                rngState = 77;
                const float *line = r.mem.data() + 16 + 2 * 2 * sr;
                float limit = 5.f / (1.f + 5.f * sat * sat);
                float early = 0, late = 0;
                double tail = 0;
                int total = seconds * sr, tailStart = total + 18 * sr, end = total + 20 * sr;
                for (int i = 0; i < end; ++i) {
                    if (i % 24 == 0)
                        r.e.prepare();
                    float x = i < total ? noise() * 10.f + 2.f : 0.f;
                    if (i < total && i % 997 == 0)
                        x = (i & 1) ? nan : inf;
                    auto y = r.e.process({x, -x});
                    CHECK(std::isfinite(y.l) && std::isfinite(y.r));
                    CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
                    for (int n = 0; n < 8; ++n) {
                        float sm = r.e.delay.stateMagnitude(n);
                        CHECK(std::isfinite(sm) && sm <= 40.f);
                    }
                    float m = fmaxf(fabsf(y.l), fabsf(y.r));
                    // Growth is judged after the input stops: with input the wet clip pins the
                    // peak at 5 V whatever the loop does.
                    if (i >= total + 4 * sr && i < total + 8 * sr)
                        early = fmaxf(early, m);
                    if (i >= total + 16 * sr)
                        late = fmaxf(late, m);
                    if (i >= tailStart)
                        tail += y.l;
                    // After 8 s the whole 6 s line was written at the settled drive.
                    if (i >= 8 * sr && i % 4801 == 0)
                        for (int k = 0; k < 6 * sr * 2; k += 97)
                            CHECK(fabsf(line[k]) <= limit * 1.0001f);
                }
                // After the input stops the wash may still settle towards its fixed level (a
                // narrow band builds up from little energy); T3 checks that it stops growing.
                (void)early;
                CHECK(late < 4.5f); // the sustained wash sits below the output clip
                CHECK(std::fabs(tail / (2.0 * sr)) <= .01); // no DC builds up in the loop
            }
    std::printf("PASS T2 worst case (%d s per setting): finite, output, states and line bounded, "
                "no DC\n",
                seconds);
}

// The regression test must be able to fail: any new control away from its default is audible.
static void regressionSensitivityTest() {
    for (int which = 0; which < 3; ++which) {
        Rig<ref011::Engine> a(48000);
        Rig<dub::Engine> b(48000);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        a.e.c.dub = b.e.c.dub = .8f;
        a.e.c.feedback = b.e.c.feedback = .7f;
        if (which == 0)
            b.e.c.tone = -.5f;
        else if (which == 1)
            b.e.c.filterType = 1;
        else
            b.e.c.saturation = .5f;
        float worst = 0;
        double wet = 0;
        for (int i = 0; i < 48000 * 4; ++i) {
            if (i % 24 == 0) {
                a.e.prepare();
                b.e.prepare();
            }
            float x = chord(i, 48000);
            auto ya = a.e.process(ref011::Stereo(x, x));
            auto yb = b.e.process(dub::Stereo(x, x));
            worst = fmaxf(worst, fabsf(ya.l - yb.l));
            wet += fabsf(ya.l - x * .5f);
        }
        CHECK(wet > 100);
        CHECK(worst > .01f);
    }
    std::puts("PASS regression harness is sensitive to TONE, Filter type and Saturation");
}

#include "test_step2_extra.inc"

int main(int argc, char **) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc > 2) { // --soak --moves: only the move tests (for quick checks)
        slowSineMoveTest();
        saturationReleaseTest();
        feedbackReleaseTest();
        sustainReport();
        return 0;
    }
    if (argc > 1) { // --soak: the long version of T2 only
        worstCaseTest(300);
        slowSineMoveTest();
        saturationReleaseTest();
        feedbackReleaseTest();
        hotDryRegressionTest();
        randomControlsTest();
        sustainReport();
        std::printf("ALL PASS step 2 soak: %ld assertions\n", checks);
        return 0;
    }
    regressionTest();
    limiterTests();
    hotRegressionTest();
    engineLimiterTest();
    regressionSensitivityTest();
    bufferBoundsTest();
    softTapTest();
    filterResponseTests();
    noSelfOscillationTest();
    typeSwitchTest();
    sweepTest();
    toneTest();
    saturationTests();
    saturationSweepTest();
    modulatedDecayTest();
    badControlRecoveryTest();
    weightDenormalTest();
    typeSwitchTapTest();
    holdKeepsChordTest();
    holdNeverGrowsTest();
    holdReentryTest();
    holdDarkeningReport();
    holdDcTest();
    decayTest();
    tipOverTest();
    worstCaseTest(20);
    denormalTest();
    std::printf("ALL PASS step 2: %ld assertions\n", checks);
}
