// Host tests for Beta 0.2 step 3 (plate reverb with Wash).
// Build with -ffp-contract=off so the comparison with the frozen 0.1.1 DSP is exact.
// Test numbers (R1...R14) refer to docs/design/step3-reverb.md, section "Tests". Levels in volts.
// A plain run is the short form (sanitizer build, about 1 minute). --soak runs the long forms
// (about 4 minutes at -O2): five minutes per setting, 20 minute random soaks, the fine Wash gain
// sweep and the CPU estimate. --soak --cpu runs the CPU estimate alone.
//
// The two tuning switches (engine.reverb.strongWash, engine.directDip = 0) are measured as
// well, but only reported: they are listening alternatives, not the build as it stands.
//
// A failed expectation is printed and counted, and the run continues, so one run reports
// everything. The exit status is 1 if anything failed. Lines starting with "REPORT" are
// measurements without a pass criterion (the strong Wash law is judged by ear, not here).
#include <cfloat>
#include <chrono>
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
static void begin(const char *name) {
    testName = name;
    failedHere = 0;
}
static void verdict(const char *text) {
    std::printf("%s %s: %s\n", failedHere ? "FAIL" : "PASS", testName, text);
}

static uint32_t rngState = 1;
static uint32_t rnd() {
    rngState = rngState * 1664525u + 1013904223u;
    return rngState;
}
static float noise() { // uniform -1..1
    return (int32_t)rnd() * (1.f / 2147483648.f);
}
static const double kPi = 3.14159265358979323846;
static double dB(double x) {
    return x > 0 ? 20.0 * std::log10(x) : -999.0;
}
static bool subnormal(float v) {
    return v != 0.f && std::fabs(v) < FLT_MIN;
}

// Engine without reverb memory (the 0.1.1 reference, and the new engine as step 2 used it).
template <class E> struct Rig {
    std::vector<float> mem;
    E e;
    Rig(int sr, int seconds = 4) : mem((size_t)(seconds + 6) * sr * 2 + 32, 0.f) {
        e.init(mem.data() + 16, (uint32_t)seconds * sr, 6u * sr, (float)sr);
    }
};
// Engine with reverb memory. The reverb block starts full of garbage and has guard words on
// both sides: the engine has to clear it itself and must stay inside it.
struct RevRig {
    std::vector<float> mem, rev;
    dub::Engine e;
    int sr, loopFrames;
    long n = 0;
    RevRig(int rate, int seconds = 4, bool strongWash = false, float directDip = .6f)
        : mem((size_t)(seconds + 6) * rate * 2 + 32, 0.f),
          rev(dub::PlateReverb::floatsNeeded((float)rate) + 32, 12345.f), sr(rate),
          loopFrames(seconds * rate) {
        e.reverb.strongWash = strongWash;
        e.directDip = directDip;
        e.init(mem.data() + 16, (uint32_t)seconds * rate, 6u * rate, (float)rate, rev.data() + 16);
    }
    const float *line() const {
        return mem.data() + 16 + 2 * (size_t)loopFrames;
    }
    size_t lineFloats() const {
        return (size_t)6 * sr * 2;
    }
    // As on the device: prepare() once per 24-sample block, before the audio of that block.
    dub::Stereo step(float l, float r, float clk = 0, float rst = 0) {
        if (n % 24 == 0)
            e.prepare();
        ++n;
        return e.process({l, r}, clk, rst);
    }
    bool guardsIntact() const {
        for (int i = 0; i < 16; ++i)
            if (rev[i] != 12345.f || rev[rev.size() - 1 - i] != 12345.f || mem[i] != 0.f ||
                mem[mem.size() - 1 - i] != 0.f)
                return false;
        return true;
    }
    double lineRms(float *peak = nullptr) const {
        const float *l = line();
        double s = 0;
        float p = 0;
        for (size_t k = 0; k < lineFloats(); ++k) {
            s += (double)l[k] * l[k];
            float a = fabsf(l[k]);
            if (!(a <= p))
                p = std::isfinite(a) ? a : 1e30f;
        }
        if (peak)
            *peak = p;
        return std::sqrt(s / lineFloats());
    }
    int reverbSubnormals() const {
        int count = 0;
        const float *m = e.reverb.memoryBegin();
        for (uint32_t k = 0; k < e.reverb.memoryFloats(); ++k)
            count += subnormal(m[k]);
        for (int k = 0; k < dub::PlateReverb::kStates; ++k)
            count += subnormal(e.reverb.state(k));
        return count;
    }
};
// The reverb alone, driven as the engine drives it (hygiene once per 24 samples).
struct Plate {
    std::vector<float> mem;
    dub::PlateReverb r;
    int sr;
    long n = 0;
    Plate(int rate, float decay, float damping, bool strongWash = false, bool settle = true)
        : mem(dub::PlateReverb::floatsNeeded((float)rate) + 32, 12345.f), sr(rate) {
        r.strongWash = strongWash;
        r.init(mem.data() + 16, (float)rate);
        while (!r.clearStep(512)) {
        }
        r.configure(decay, damping);
        if (settle) // let the 50 ms coefficient smoothing land
            for (int i = 0; i < rate; ++i)
                step(0);
    }
    dub::Stereo step(float x) {
        if (n++ % 24 == 0)
            r.hygiene();
        return r.process(x);
    }
    bool guardsIntact() const {
        for (int i = 0; i < 16; ++i)
            if (mem[i] != 12345.f || mem[mem.size() - 1 - i] != 12345.f)
                return false;
        return true;
    }
};

// Chord stab + held chord, as in test_step2 (T1 input).
static float chord(int i, int sr) {
    static const float f[4] = {110.f, 130.81f, 164.81f, 220.f};
    double t = (double)i / sr, s = 0;
    for (int k = 0; k < 4; ++k)
        s += std::sin(2 * kPi * f[k] * t);
    double period = std::fmod(t, 2.0), env = period < .25 ? 1.0 : (period < 1.0 ? .35 : 0.0);
    return (float)(s * .9 * env);
}
// Sustained A minor 7 (A2 C3 E3 G3), saw/sine mix, 2 V peak at most.
static float chordTone(long i, int sr, double transpose = 1.0) {
    static const double f[4] = {110.0, 130.81, 164.81, 196.0};
    double t = (double)i / sr, s = 0;
    for (int k = 0; k < 4; ++k) {
        double ph = std::fmod(f[k] * transpose * t, 1.0);
        s += .6 * std::sin(2 * kPi * ph) + .4 * (2 * ph - 1);
    }
    return (float)(s * .5);
}
// The same four notes as plain sines: smooth, for the click tests.
static float chordSines(long i, int sr) {
    static const double f[4] = {110.0, 130.81, 164.81, 196.0};
    double t = (double)(i % (100L * sr)) / sr, s = 0;
    for (int k = 0; k < 4; ++k)
        s += std::sin(2 * kPi * f[k] * t);
    return (float)(s * .4);
}
// The T1 automation of test_step2 (old controls only).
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

// ---------------------------------------------------------------------------------------------
// Measurement tools.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double run(double x) {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
// Band-pass with 0 dB peak (RBJ). Two in series with Q 1.414 make the octave band used here.
static Biquad bandpass(double sr, double hz, double q) {
    double w = 2 * kPi * hz / sr, alpha = std::sin(w) / (2 * q), a0 = 1 + alpha;
    Biquad b;
    b.b0 = alpha / a0;
    b.b1 = 0;
    b.b2 = -alpha / a0;
    b.a1 = -2 * std::cos(w) / a0;
    b.a2 = (1 - alpha) / a0;
    return b;
}
// Decay time by Schroeder backward integration, straight-line fit between two levels of the
// decay curve, extrapolated to 60 dB. hz == 0: broadband. Returns -1 if the record is too short.
// sections: band-pass sections in series. Two are enough while the band carries about as much
// as its neighbours; a band far down a steep slope needs more, or the result is the decay of
// what leaks in from the louder bands.
static double rt60(const std::vector<float> &h, int sr, double hz, double from = -5,
                   double to = -25, int sections = 2) {
    size_t n = h.size();
    std::vector<double> e(n);
    std::vector<Biquad> f((size_t)sections, bandpass(sr, hz > 0 ? hz : 1000, 1.414));
    for (size_t i = 0; i < n; ++i) {
        double v = h[i];
        if (hz > 0)
            for (Biquad &q : f)
                v = q.run(v);
        e[i] = v * v;
    }
    double total = 0;
    for (size_t i = n; i-- > 0;) {
        total += e[i];
        e[i] = total;
    }
    if (!(total > 0))
        return -1;
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    long m = 0;
    bool reached = false;
    for (size_t i = 0; i < n; i += 8) {
        double level = 10 * std::log10(e[i] / total);
        if (level > from)
            continue;
        if (level < to) {
            reached = true;
            break;
        }
        double t = (double)i / sr;
        sx += t;
        sy += level;
        sxx += t * t;
        sxy += t * level;
        ++m;
    }
    if (!reached || m < 10)
        return -1;
    double slope = (m * sxy - sx * sy) / (m * sxx - sx * sx);
    return slope < 0 ? -60.0 / slope : -1;
}
static void fft(std::vector<double> &re, std::vector<double> &im) {
    size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double ang = -2 * kPi / len;
        for (size_t i = 0; i < n; i += len)
            for (size_t k = 0; k < len / 2; ++k) {
                double wr = std::cos(ang * k), wi = std::sin(ang * k);
                size_t u = i + k, v = i + k + len / 2;
                double xr = re[v] * wr - im[v] * wi, xi = re[v] * wi + im[v] * wr;
                re[v] = re[u] - xr;
                im[v] = im[u] - xi;
                re[u] += xr;
                im[u] += xi;
            }
    }
}
// Power spectrum of n samples (n a power of two) under a Hann window.
static std::vector<double> spectrum(const float *x, size_t n) {
    std::vector<double> re(n), im(n, 0.0);
    for (size_t i = 0; i < n; ++i)
        re[i] = x[i] * (.5 - .5 * std::cos(2 * kPi * i / n));
    fft(re, im);
    std::vector<double> p(n / 2);
    for (size_t i = 0; i < n / 2; ++i)
        p[i] = re[i] * re[i] + im[i] * im[i];
    return p;
}
static double band(const std::vector<double> &p, double sr, double lo, double hi) {
    size_t n = p.size() * 2;
    double s = 0;
    for (size_t i = 0; i < p.size(); ++i) {
        double f = (double)i * sr / n;
        if (f >= lo && f < hi)
            s += p[i];
    }
    return s;
}
// Response of the reverb alone to a 100 ms noise burst, recorded from the end of the burst.
static void burstResponse(Plate &p, double seconds, uint32_t seed, std::vector<float> &left,
                          std::vector<float> &right) {
    rngState = seed;
    for (int i = 0; i < p.sr / 10; ++i)
        p.step(noise());
    size_t n = (size_t)(seconds * p.sr);
    left.resize(n);
    right.resize(n);
    for (size_t i = 0; i < n; ++i) {
        dub::Stereo y = p.step(0);
        left[i] = y.l;
        right[i] = y.r;
    }
}
struct Levels {
    double outL = 0, outR = 0, washL = 0, washR = 0, washWindow = 0;
};
// Steady state of the reverb alone for a sine: RMS of the outputs and of the Wash nodes over
// the whole measuring time, and the loudest half second of the Wash nodes.
static Levels sineLevels(Plate &p, double hz, double volts, double settleSeconds,
                         double measureSeconds) {
    long settle = (long)(settleSeconds * p.sr), total = settle + (long)(measureSeconds * p.sr);
    long window = p.sr / 2, inWindow = 0;
    double w = 2 * kPi * hz / p.sr, sums[4] = {0, 0, 0, 0}, wl = 0, wr = 0;
    Levels v;
    for (long i = 0; i < total; ++i) {
        dub::Stereo y = p.step((float)(volts * std::sin(w * i)));
        if (i < settle)
            continue;
        dub::Stereo q = p.r.wash();
        sums[0] += (double)y.l * y.l;
        sums[1] += (double)y.r * y.r;
        sums[2] += (double)q.l * q.l;
        sums[3] += (double)q.r * q.r;
        wl += (double)q.l * q.l;
        wr += (double)q.r * q.r;
        if (++inWindow == window) {
            double worst = std::sqrt((wl > wr ? wl : wr) / window);
            if (worst > v.washWindow)
                v.washWindow = worst;
            wl = wr = 0;
            inWindow = 0;
        }
    }
    double m = (double)(total - settle);
    v.outL = std::sqrt(sums[0] / m);
    v.outR = std::sqrt(sums[1] / m);
    v.washL = std::sqrt(sums[2] / m);
    v.washR = std::sqrt(sums[3] / m);
    return v;
}
static double decaySeconds(float decay) {
    return 1.5 * std::pow(40.0, (double)decay);
}

// ---------------------------------------------------------------------------------------------
// R1: with the four new controls at their defaults an engine that owns reverb memory is the
// 0.1.1 engine, sample for sample. SPACE alone (Wash 0) never touches the delay or the looper.
static void bypassExactTest() {
    begin("R1");
    for (int run = 0; run < 6; ++run) {
        const int sr = run < 2 ? 44100 : (run < 4 ? 48000 : 96000);
        regressionPing = !(run & 1); // constantly on, then constantly off
        Rig<ref011::Engine> a(sr);
        RevRig b(sr);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        uint32_t seed = 7;
        float worst = 0;
        double wetEnergy = 0;
        bool everOn = false;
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
            float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
            float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
            auto ya = a.e.process(ref011::Stereo(l, r), clk, rst);
            auto yb = b.e.process(dub::Stereo(l, r), clk, rst);
            wetEnergy += fabs(ya.l - l * (1 - a.e.c.mix));
            float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
            if (!(d <= worst))
                worst = d;
            everOn = everOn || b.e.reverbOn();
        }
        CHECK(wetEnergy > sr); // the wet path really carries signal
        EXPECT(worst == 0.f);
        EXPECT(!everOn);
        EXPECT(std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0);
        EXPECT(b.guardsIntact());
        std::printf("     defaults, reverb memory present, %d Hz, Ping pong constantly %s: max "
                    "difference to 0.1.1 %g V over 30 s\n",
                    sr, regressionPing ? "on" : "off", worst);
    }
    regressionPing = true;
    // SPACE 60 for two seconds, back to 0, one second of grace: exact again. Reverb decay and
    // Damping move as well. The loop and delay memory stays identical even while SPACE is up.
    for (int sr : {44100, 48000}) {
        Rig<ref011::Engine> a(sr);
        RevRig b(sr);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        uint32_t seed = 7;
        float worstExact = 0, worstOn = 0;
        bool memoryEqualWhileOn = true, wasOn = false, onInExact = false;
        rngState = 99;
        for (int i = 0; i < sr * 30; ++i) {
            int second = i / sr;
            // SPACE up in 4-6, 12-14, 20-22, 28-30 s; one second of grace after it returns
            // to 0; exact again in 0-4, 7-12, 15-20, 23-28 s.
            bool up = second % 8 >= 4 && second % 8 < 6;
            bool exact = second % 8 < 4 || second % 8 == 7;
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
                    b.e.c.reverbDecay = ((seed >> 9) % 101) * .01f;
                    b.e.c.damping = ((seed >> 17) % 101) * .01f;
                }
                b.e.c.space = up ? .6f : 0.f;
                a.e.prepare();
                b.e.prepare();
            }
            float n = noise() * .6f;
            float l = chord(i, sr) + n, r = chord(i + 37, sr) - n;
            float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
            float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
            auto ya = a.e.process(ref011::Stereo(l, r), clk, rst);
            auto yb = b.e.process(dub::Stereo(l, r), clk, rst);
            float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
            if (exact) {
                if (!(d <= worstExact))
                    worstExact = d;
                onInExact = onInExact || b.e.reverbOn();
            } else if (up && d > worstOn)
                worstOn = d;
            wasOn = wasOn || b.e.reverbOn();
            if (up && i % sr == sr / 2)
                memoryEqualWhileOn =
                    memoryEqualWhileOn &&
                    std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0;
        }
        EXPECT(wasOn);
        EXPECT(worstOn > .01f); // the reverb was audible
        EXPECT(worstExact == 0.f);
        EXPECT(!onInExact);
        if (onInExact)
            std::puts("     NOTE R1: one second and more after SPACE returned to 0 the reverb is "
                      "still in its 'on' state");
        EXPECT(memoryEqualWhileOn);
        EXPECT(std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0);
        EXPECT(b.guardsIntact());
        std::printf("     SPACE 60 for 2 s, then 0, %d Hz: difference with SPACE up %.3f V, one "
                    "second after SPACE 0 %g V; loop and delay memory identical throughout\n",
                    sr, worstOn, worstExact);
    }
    // The comparison can fail: the smallest step of SPACE (1 %) and of Wash is visible.
    for (int which = 0; which < 2; ++which) {
        Rig<ref011::Engine> a(48000);
        RevRig b(48000);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        a.e.c.dub = b.e.c.dub = .8f;
        a.e.c.feedback = b.e.c.feedback = .7f;
        (which ? b.e.c.wash : b.e.c.space) = .01f;
        float worst = 0;
        for (int i = 0; i < 48000 * 6; ++i) {
            if (i % 24 == 0) {
                a.e.prepare();
                b.e.prepare();
            }
            float x = chord(i, 48000);
            auto ya = a.e.process(ref011::Stereo(x, x));
            auto yb = b.e.process(dub::Stereo(x, x));
            worst = fmaxf(worst, fabsf(ya.l - yb.l));
        }
        std::printf("     sensitivity: %s 1 %% changes the output by up to %.5f V\n",
                    which ? "Wash" : "SPACE", worst);
        if (which == 0)
            EXPECT(worst > 1e-4f);
        else
            EXPECT(worst > 0.f);
    }
    verdict("bypass exact: defaults equal 0.1.1 (difference 0), SPACE returns to the reference");
}

// ---------------------------------------------------------------------------------------------
// R3: decay time of the reverb alone, Damping 0, in the 250 Hz and 500 Hz octave bands.
static void rt60Test() {
    begin("R3");
    const float decay[4] = {0.f, .3f, .6f, 1.f};
    const double target[4] = {1.5, 4.5, 13.7, 60.0};
    // One burst in one octave band is a noisy estimate at short decays (the fit covers half a
    // second of a 100 Hz wide band), so each figure is the mean of four bursts and both
    // channels; the single values are printed as a range.
    std::puts("     Reverb decay | target | 250 Hz mean (range)      | 500 Hz mean (range)      | "
              "1 kHz | 2 kHz | 4 kHz | broadband  (seconds, T20: fit from -5 to -25 dB)");
    for (int k = 0; k < 4; ++k) {
        double mean[2] = {0, 0}, lo[2] = {1e9, 1e9}, hi[2] = {0, 0}, other[4] = {0, 0, 0, 0};
        int outside = 0;
        for (uint32_t seed : {11u, 12u, 13u, 14u}) {
            Plate p(48000, decay[k], 0);
            std::vector<float> l, r;
            burstResponse(p, target[k] * .8 + 1.5, seed, l, r);
            for (int b = 0; b < 2; ++b)
                for (int ch = 0; ch < 2; ++ch) {
                    double t = rt60(ch ? r : l, 48000, b ? 500 : 250);
                    EXPECT(t > 0);
                    mean[b] += t / 8;
                    lo[b] = std::fmin(lo[b], t);
                    hi[b] = std::fmax(hi[b], t);
                    outside += std::fabs(t / target[k] - 1) > .15;
                }
            const double hz[4] = {1000, 2000, 4000, 0};
            for (int b = 0; b < 4; ++b)
                other[b] += rt60(l, 48000, hz[b]) / 4;
            // The decay gain itself is what the design states.
            double kd = std::exp(-6.9078 * .43588 / decaySeconds(decay[k]));
            EXPECT(std::fabs(p.r.decayGain() - kd) < 1e-4);
            EXPECT(p.guardsIntact());
        }
        std::printf("     %10.0f %% | %6.1f | %5.2f (%5.2f - %5.2f) %+3.0f %% | %5.2f (%5.2f - %5.2f) "
                    "%+3.0f %% | %5.2f | %5.2f | %5.2f | %5.2f\n",
                    decay[k] * 100, target[k], mean[0], lo[0], hi[0],
                    100 * (mean[0] / target[k] - 1), mean[1], lo[1], hi[1],
                    100 * (mean[1] / target[k] - 1), other[0], other[1], other[2], other[3]);
        if (outside)
            std::printf("     NOTE R3: at Reverb decay %.0f %% %d of 16 single measurements are "
                        "more than 15 %% off the target; the mean is what is judged\n",
                        decay[k] * 100, outside);
        EXPECT(std::fabs(mean[0] / target[k] - 1) <= .15);
        EXPECT(std::fabs(mean[1] / target[k] - 1) <= .15);
    }
    verdict("RT60 1.5 / 4.5 / 13.7 / 60 s within 15 % in the 250 and 500 Hz bands (Damping 0, "
            "mean of 4 bursts x 2 channels)");
}

// ---------------------------------------------------------------------------------------------
// R4: half-band filter rejection, and darkness.
// Magnitude of the half-band filter H(z) = (A0(z^2) + A1(z^2) / z) / 2 at frequency f / fs.
static double halfBand(double f) {
    const double c[2] = {.105573, .527864};
    double w = 2 * kPi * f * 2, re = 0, im = 0; // z^2
    for (int k = 0; k < 2; ++k) {
        // A(z) = (c + 1/z) / (1 + c/z)
        double nr = c[k] + std::cos(w), ni = -std::sin(w), dr = 1 + c[k] * std::cos(w),
               di = -c[k] * std::sin(w), d = dr * dr + di * di;
        double ar = (nr * dr + ni * di) / d, ai = (ni * dr - nr * di) / d;
        if (k == 1) { // times 1/z
            double w1 = 2 * kPi * f, cr = std::cos(w1), ci = -std::sin(w1), t = ar * cr - ai * ci;
            ai = ar * ci + ai * cr;
            ar = t;
        }
        re += ar;
        im += ai;
    }
    return .5 * std::sqrt(re * re + im * im);
}
static void darknessTest() {
    begin("R4");
    const int sr = 48000;
    // (a) Input side: a tone above a quarter of the sample rate folds down inside the tank.
    // Driving the mirror frequency directly gives the same tone in the tank, so the ratio of
    // the two output levels is the rejection of the input half-band filter.
    const double mirror[3] = {.2, .15, .1}, documented[3] = {-14, -29, -49};
    for (int k = 0; k < 3; ++k) {
        Plate a(sr, 0, 0), b(sr, 0, 0);
        double inBand = sineLevels(a, mirror[k] * sr, 1, 3, 3).outL;
        double outBand = sineLevels(b, (.5 - mirror[k]) * sr, 1, 3, 3).outL;
        double measured = dB(outBand / inBand),
               theory = dB(halfBand(.5 - mirror[k]) / halfBand(mirror[k]));
        std::printf("     input half-band: %5.0f Hz against %5.0f Hz: %6.1f dB (filter theory %6.1f, "
                    "design note %.0f dB at %.2f fs)\n",
                    (.5 - mirror[k]) * sr, mirror[k] * sr, measured, theory, documented[k],
                    .5 - mirror[k]);
        EXPECT(inBand > 1e-3);
        EXPECT(std::fabs(measured - theory) <= 1.5);
        EXPECT(std::fabs(dB(halfBand(.5 - mirror[k])) - documented[k]) <= 1.0);
    }
    { // (b) Output side: the image of a 4.8 kHz tank tone at 19.2 kHz.
        Plate p(sr, 0, 0);
        const size_t n = 65536;
        std::vector<float> y(n);
        for (long i = 0; i < 3 * sr + (long)n; ++i) {
            float v = p.step((float)std::sin(2 * kPi * 4800.0 * i / sr)).l;
            if (i >= 3 * sr)
                y[i - 3 * sr] = v;
        }
        std::vector<double> s = spectrum(y.data(), n);
        double image = 10 * std::log10(band(s, sr, 18900, 19500) / band(s, sr, 4500, 5100));
        std::printf("     output half-band: image at 19.2 kHz of a 4.8 kHz tone %.1f dB (filter "
                    "theory %.1f dB)\n",
                    image, dB(halfBand(.4) / halfBand(.1)));
        EXPECT(image <= -45);
    }
    // (c) Darkness: spectrum of the tail 0.5 s after a noise burst as density per Hz relative
    // to the 500 Hz octave (white noise in: flat would be 0 dB everywhere), and how fast the
    // treble dies.
    const float damping[4] = {0.f, .3f, .6f, 1.f};
    double tilt[4], top[4], low[4], high[4];
    std::puts("     tail spectrum 0.5-1.9 s after a white noise burst, Reverb decay 60 %, dB per Hz "
              "relative to the 500 Hz octave:");
    std::puts("     Damping | ceiling |  250 |   1k |    2k |    4k |    8k | share above 14.4k | "
              "RT60 500 Hz | RT60 4 kHz");
    for (int k = 0; k < 4; ++k) {
        Plate p(sr, .6f, damping[k]);
        std::vector<float> l, r;
        burstResponse(p, 12.5, 5, l, r);
        std::vector<double> s = spectrum(l.data() + sr / 2, 65536);
        double ref = band(s, sr, 354, 707) / 353;
        auto rel = [&](double lo, double hi) {
            return 10 * std::log10(band(s, sr, lo, hi) / (hi - lo) / ref);
        };
        tilt[k] = rel(2828, 5657);
        top[k] = 10 * std::log10(band(s, sr, 14400, 24000) / band(s, sr, 0, 24000));
        low[k] = rt60(l, sr, 500);
        // Six sections: the 4 kHz octave lies up to 87 dB below the 500 Hz octave here (ceiling),
        // and with two sections the figure was the decay of leaked low mids.
        high[k] = rt60(l, sr, 4000, -5, -25, 6);
        std::printf("     %5.0f %% | %5.0f Hz | %4.1f | %4.1f | %5.1f | %5.1f | %5.1f | %10.1f dB    "
                    " | %7.2f s   | %6.2f s\n",
                    damping[k] * 100, 5000 * std::pow(.12, (double)damping[k]), rel(177, 354),
                    rel(707, 1414), rel(1414, 2828), tilt[k], rel(5657, 11314), top[k], low[k],
                    high[k]);
        // Above 0.3 fs only what the half-band filters let through (their transition band
        // reaches from 0.2 to 0.3 fs, so at Damping 0 a little is left).
        EXPECT(top[k] <= (k == 0 ? -30 : -40));
        EXPECT(high[k] > 0 && high[k] < low[k]); // the treble dies first, at every Damping
        if (k > 0) {
            EXPECT(tilt[k] < tilt[k - 1] - 3); // more Damping is darker
            EXPECT(high[k] < high[k - 1]);     // and the treble dies faster
        }
    }
    EXPECT(high[2] <= .5 * low[2]); // default Damping: 4 kHz lasts at most half as long as 500 Hz
    // (d) The owner's tuning request after hearing b6 on the device ("too bright even at
    // Damping 100"): with a sustained signal the reverb has a real ceiling. Steady white noise
    // in, output spectrum as density per Hz relative to the 500 Hz octave. b6 measured -3 / -6 dB
    // (4 / 8 kHz) at Damping 30 and -5 / -10 / -16 dB (2 / 4 / 8 kHz) at Damping 100.
    // At Damping 100 the 600 Hz ceiling already cuts into the 500 Hz reference octave, so the
    // printed cut is a little smaller than the real one (the checks err on the safe side).
    std::puts("     steady white noise, Reverb decay 40 %, dB per Hz relative to the 500 Hz octave:");
    std::puts("     Damping | ceiling |    1k |    2k |    4k |    8k");
    for (int k = 0; k < 4; ++k) {
        Plate p(sr, .4f, damping[k]);
        for (long i = 0; i < 8L * sr; ++i)
            p.step(noise());
        std::vector<float> y(65536);
        double level[4] = {};
        static double before4k = 0;
        for (int pass = 0; pass < 4; ++pass) {
            for (size_t i = 0; i < y.size(); ++i)
                y[i] = p.step(noise()).l;
            std::vector<double> s = spectrum(y.data(), (int)y.size());
            double ref = band(s, sr, 354, 707) / 353;
            const double edge[5] = {707, 1414, 2828, 5657, 11314};
            for (int b = 0; b < 4; ++b)
                level[b] += 10 * std::log10(band(s, sr, edge[b], edge[b + 1]) /
                                            (edge[b + 1] - edge[b]) / ref) / 4;
        }
        std::printf("     %5.0f %% | %5.0f Hz | %5.1f | %5.1f | %5.1f | %5.1f\n", damping[k] * 100,
                    5000 * std::pow(.12, (double)damping[k]), level[0], level[1], level[2],
                    level[3]);
        if (k == 0) { // brightest setting: open up to about 5 kHz, little above
            EXPECT(level[2] >= -6);
            EXPECT(level[3] <= -15);
        }
        if (k == 1) { // Damping 30: treble up to about 3 kHz
            EXPECT(level[1] >= -4);
            EXPECT(level[2] <= -10);
            EXPECT(level[3] <= -35);
        }
        if (k == 2) { // default (the owner chose 60 by ear on b7): treble up to about 1.4 kHz
            EXPECT(level[1] <= -8);
            EXPECT(level[2] <= -30);
        }
        if (k > 0)
            EXPECT(level[2] < before4k - 8); // every step of Damping takes treble away
        before4k = level[2];
        if (k == 3) { // Damping 100 is really dull
            EXPECT(level[0] <= -8);
            EXPECT(level[1] <= -30);
            EXPECT(level[2] <= -50);
        }
    }
    // How much of a tone above the tank's range comes back as a (wrong) tone inside it.
    for (float d : {0.f, .6f}) {
        Plate a(sr, 0, d), b(sr, 0, d);
        double in = sineLevels(a, 1000, 1, 3, 3).outL, alias = sineLevels(b, 13000, 1, 3, 3).outL;
        std::printf("     REPORT a 13 kHz tone into the reverb comes back (folded to 11 kHz) at "
                    "%.1f dB relative to a 1 kHz tone, Damping %.0f %%\n",
                    dB(alias / in), d * 100);
    }
    verdict("half-band rejection as designed; tail darker with Damping, treble dies first; "
            "ceiling 5 kHz to 600 Hz with a sustained signal");
}

// ---------------------------------------------------------------------------------------------
// R5: level across Reverb decay, L/R decorrelation, DC.
struct Steady {
    double gain = 0, corr = 0, balance = 0, meanL = 0, meanR = 0;
};
// source 0: noise in the 500 Hz region (where the tank loses next to nothing, so the level law
// gIn = sqrt(1 - kd^2) can be checked). 1: white noise. 2: sustained chord, transposed.
static Steady steadyLevel(float decay, float damping, int source, double transpose) {
    const int sr = 48000;
    Plate p(sr, decay, damping);
    Biquad f1 = bandpass(sr, 500, .7), f2 = f1;
    long settle = (long)((.7 * decaySeconds(decay) + 2) * sr), measure = 8L * sr;
    double in = 0, l = 0, r = 0, lr = 0;
    Steady v;
    rngState = 4242;
    for (long i = 0; i < settle + measure; ++i) {
        float x = source == 2 ? chordTone(i, sr, transpose) : noise();
        if (source == 0)
            x = (float)(2.0 * f2.run(f1.run(x)));
        dub::Stereo y = p.step(x);
        if (i < settle)
            continue;
        in += (double)x * x;
        l += (double)y.l * y.l;
        r += (double)y.r * y.r;
        lr += (double)y.l * y.r;
        v.meanL += y.l / (double)measure;
        v.meanR += y.r / (double)measure;
    }
    v.gain = dB(std::sqrt((l + r) * .5 / in));
    v.corr = lr / std::sqrt(l * r);
    v.balance = dB(std::sqrt(l / r));
    return v;
}
static void levelTest() {
    begin("R5");
    const int sr = 48000;
    const float decay[4] = {0.f, .3f, .6f, 1.f};
    static const char *const names[3] = {"noise around 500 Hz, Damping 0", "white noise, Damping 0        ",
                                         "white noise, Damping 60       "};
    double spread[4];
    for (int source = 0; source < 3; ++source) {
        double lo = 1e9, hi = -1e9;
        for (int k = 0; k < 4; ++k) {
            Steady v = steadyLevel(decay[k], source == 2 ? .6f : 0.f, source ? 1 : 0, 1);
            std::printf("     %s, Reverb decay %3.0f %%: reverb out / in %+5.1f dB, L/R balance "
                        "%+4.1f dB, L/R correlation %+.3f, mean %.1e / %.1e V\n",
                        names[source], decay[k] * 100, v.gain, v.balance, v.corr, v.meanL, v.meanR);
            lo = std::fmin(lo, v.gain);
            hi = std::fmax(hi, v.gain);
            EXPECT(std::fabs(v.corr) <= .1);
            EXPECT(std::fabs(v.balance) <= 1.0);
            EXPECT(std::fabs(v.meanL) <= 2e-3 && std::fabs(v.meanR) <= 2e-3);
        }
        spread[source] = hi - lo;
    }
    // Sustained chords: the level of a steady tone depends on where it sits between the tank
    // modes, more so the longer the decay. Twelve transpositions (A to G sharp) show the range.
    double chordLo = 1e9, chordHi = -1e9;
    for (int k = 0; k < 4; ++k) {
        double sum = 0, lo = 1e9, hi = -1e9, worstCorr = 0, worstBalance = 0;
        for (int semitone = 0; semitone < 12; ++semitone) {
            Steady v = steadyLevel(decay[k], .6f, 2, std::pow(2.0, semitone / 12.0));
            sum += v.gain / 12;
            lo = std::fmin(lo, v.gain);
            hi = std::fmax(hi, v.gain);
            if (std::fabs(v.corr) > std::fabs(worstCorr))
                worstCorr = v.corr;
            if (std::fabs(v.balance) > std::fabs(worstBalance))
                worstBalance = v.balance;
            EXPECT(std::fabs(v.meanL) <= 2e-3 && std::fabs(v.meanR) <= 2e-3);
        }
        std::printf("     REPORT sustained chord (saw/sine), 12 transpositions, Damping 60, Reverb "
                    "decay %3.0f %%: reverb out / in %+5.1f dB on average (%+.1f to %+.1f); L/R "
                    "balance as far as %+.1f dB, L/R correlation as far as %+.2f\n",
                    decay[k] * 100, sum, lo, hi, worstBalance, worstCorr);
        chordLo = std::fmin(chordLo, sum);
        chordHi = std::fmax(chordHi, sum);
    }
    spread[3] = chordHi - chordLo;
    std::printf("     level spread across Reverb decay 0-100 %%: noise around 500 Hz %.2f dB, white "
                "noise %.2f dB at Damping 0 and %.2f dB at Damping 60 (falls: a long tail is "
                "darker), sustained chords on average %.2f dB\n",
                spread[0], spread[1], spread[2], spread[3]);
    EXPECT(spread[0] <= 2.0);
    EXPECT(spread[3] <= 3.0);
    { // DC: 2 V of DC alone (short decay, so the switch-on thump is gone), then under the chord.
        Plate p(sr, 0.f, .6f);
        double mean = 0, thump = 0;
        for (long i = 0; i < 10L * sr; ++i) {
            dub::Stereo y = p.step(2.f);
            thump = std::fmax(thump, std::fmax(std::fabs(y.l), std::fabs(y.r)));
            if (i >= 8L * sr)
                mean = std::fmax(mean, std::fmax(std::fabs(y.l), std::fabs(y.r)));
        }
        std::printf("     2 V DC into the reverb: output 8-10 s later at most %.2e V, switch-on "
                    "thump %.3f V\n",
                    mean, thump);
        EXPECT(mean <= 1e-4);
        Plate q(sr, .6f, .6f);
        double m = 0;
        for (long i = 0; i < 12L * sr; ++i) {
            dub::Stereo y = q.step(2.f + chordTone(i, sr));
            if (i >= 4L * sr)
                m += y.l + y.r;
        }
        m /= 16.0 * sr;
        std::printf("     2 V DC under the chord: mean output %.2e V\n", m);
        EXPECT(std::fabs(m) <= 2e-3);
    }
    verdict("level holds across Reverb decay, L and R decorrelated and balanced, no DC");
}

// ---------------------------------------------------------------------------------------------
// R6: echo density of the impulse response (normalised echo density after Abel and Huang: the
// share of samples outside one standard deviation in a 20 ms window, 1.0 = Gaussian noise).
static double echoDensity(const std::vector<float> &h, int sr, double seconds) {
    long c = (long)(seconds * sr), half = sr / 100, a = c - half < 0 ? 0 : c - half, b = c + half;
    if (b > (long)h.size())
        b = (long)h.size();
    double s = 0;
    for (long i = a; i < b; ++i)
        s += (double)h[i] * h[i];
    double sigma = std::sqrt(s / (b - a));
    long outside = 0;
    for (long i = a; i < b; ++i)
        outside += std::fabs(h[i]) > sigma;
    return sigma > 0 ? (double)outside / (b - a) / .3173 : 0;
}
static void densityTest() {
    begin("R6");
    const int sr = 48000;
    for (float damping : {0.f, .6f}) {
        Plate p(sr, .6f, damping);
        std::vector<float> h(2 * sr);
        float peak = 0;
        for (int i = 0; i < 2 * sr; ++i) {
            h[i] = p.step(i == 0 ? 1.f : 0.f).l;
            peak = fmaxf(peak, fabsf(h[i]));
        }
        int first = 0;
        while (first < 2 * sr && fabsf(h[first]) < 1e-3f * peak)
            ++first;
        const double at[7] = {.03, .05, .1, .2, .4, .8, 1.5};
        double d[7];
        std::printf("     Damping %3.0f %%: first sound after %.1f ms; echo density", damping * 100,
                    first * 1000.0 / sr);
        for (int k = 0; k < 7; ++k) {
            d[k] = echoDensity(h, sr, at[k]);
            std::printf(" %.2f @ %.0f ms%s", d[k], at[k] * 1000, k < 6 ? "," : "\n");
        }
        EXPECT(first * 1000.0 / sr < 40);
        EXPECT(d[3] >= .7);  // 200 ms
        EXPECT(d[4] >= .85); // 400 ms
        EXPECT(d[5] >= .85 && d[6] >= .85);
    }
    verdict("echo density: noise-like (at least 0.7) from 200 ms, at least 0.85 from 400 ms");
}

// ---------------------------------------------------------------------------------------------
// R7: bounds of the reverb alone under abuse.
static void boundsTest() {
    begin("R7 bounds");
    const int sr = 48000;
    const float nan = std::numeric_limits<float>::quiet_NaN(),
                inf = std::numeric_limits<float>::infinity();
    for (int strong = 0; strong < 2; ++strong) {
        Plate p(sr, 1.f, 0.f, strong != 0);
        float node = 0, out = 0, wash = 0;
        bool finite = true, healthy = true;
        rngState = 31;
        long total = 60L * sr;
        for (long i = 0; i < total; ++i) {
            int phase = (int)(i / (10L * sr));
            float x = 0;
            if (phase == 0)
                x = noise() * 20.f;
            else if (phase == 1)
                x = ((i / 109) & 1) ? 20.f : -20.f; // 220 Hz square
            else if (phase == 2)
                x = ((i / 24) & 1) ? 20.f : -20.f; // 1 kHz square
            else if (phase == 3)
                x = 5.f * (float)std::sin(2 * kPi * (150.0 + 40.0 * (i % (10L * sr)) / sr) *
                                          (i % (10L * sr)) / sr);
            else if (phase == 4)
                x = (rnd() >> 8) % 400 == 0 ? (noise() > 0 ? 20.f : -20.f) : 0.f;
            else
                x = noise() * 20.f + 5.f;
            if (phase != 3 && i % 997 == 0)
                x = (i & 1) ? nan : ((i & 2) ? inf : -inf);
            dub::Stereo y = p.step(x), w = p.r.wash();
            finite = finite && std::isfinite(y.l) && std::isfinite(y.r) && std::isfinite(w.l) &&
                     std::isfinite(w.r);
            // Between two hygiene() calls a non-finite input may sit in the half-band state;
            // the tank itself must never see it.
            healthy = healthy && p.r.healthy();
            node = fmaxf(node, p.r.nodeMagnitude());
            out = fmaxf(out, fmaxf(fabsf(y.l), fabsf(y.r)));
            wash = fmaxf(wash, fmaxf(fabsf(w.l), fabsf(w.r)));
        }
        std::printf("     %s Wash law, Reverb decay 100 %%, 20 V noise, squares, sweep, clicks, "
                    "NaN/Inf: tank node at most %.2f V (clamp 40), Wash node %.2f V (clamp 5), "
                    "reverb output %.2f V\n",
                    strong ? "strong" : "safe", node, wash, out);
        EXPECT(finite && healthy);
        EXPECT(node <= 40.f);
        EXPECT(wash <= 5.f);
        EXPECT(out <= 60.f); // 12 taps of at most 40 V x 0.41 would be 98 V; measured far below
        EXPECT(p.guardsIntact());
    }
    verdict("reverb alone stays finite and inside its clamps under 20 V abuse with NaN/Inf");
}

// R7: gain from the reverb input to the Wash nodes, judged by RMS (the modulated tank turns a
// sine into a sine with sidebands, so the peak says nothing about the gain).
struct WashGain {
    double worst = 0, worstHz = 0, worstWindow = 0, worstWindowHz = 0;
};
static WashGain washSweep(float decay, float damping, bool strong, int stepsPerOctave,
                          double fromHz = 150, double toHz = 5000) {
    WashGain g;
    const int sr = 48000;
    double settle = std::fmax(2.0, .7 * decaySeconds(decay));
    int steps = (int)std::ceil(std::log2(toHz / fromHz) * stepsPerOctave);
    for (int s = 0; s <= steps; ++s) {
        double hz = fromHz * std::pow(2.0, (double)s / stepsPerOctave);
        Plate p(sr, decay, damping, strong, false);
        Levels v = sineLevels(p, hz, 1, settle, 5);
        double gain = std::fmax(v.washL, v.washR) / std::sqrt(.5),
               window = v.washWindow / std::sqrt(.5);
        if (gain > g.worst) {
            g.worst = gain;
            g.worstHz = hz;
        }
        if (window > g.worstWindow) {
            g.worstWindow = window;
            g.worstWindowHz = hz;
        }
    }
    return g;
}
static void washGainTest(bool soak) {
    begin("R7 wash gain");
    const float decay[4] = {0.f, .3f, .6f, 1.f};
    int steps = soak ? 48 : 6;
    for (int strong = 0; strong < 2; ++strong)
        for (float damping : {0.f, .6f}) {
            if (!soak && damping > 0)
                continue;
            for (int k = 0; k < 4; ++k) {
                WashGain g = washSweep(decay[k], damping, strong != 0, steps);
                std::printf("     %s %s Wash law, Reverb decay %3.0f %%, Damping %2.0f %%: worst RMS "
                            "gain input -> Wash node %.3f at %.0f Hz (loudest half second %.3f at "
                            "%.0f Hz)\n",
                            strong ? "REPORT" : "      ", strong ? "strong" : "safe", decay[k] * 100,
                            damping * 100, g.worst, g.worstHz, g.worstWindow, g.worstWindowHz);
                if (!strong) {
                    EXPECT(g.worst > .05); // the path carries signal
                    EXPECT(g.worst <= 1.0);
                }
            }
        }
    if (soak) {
        // The tank modes are about 1 Hz apart and far narrower than the sweep steps at long
        // decays, so walk across two of them in 0.02 Hz steps as well.
        for (int strong = 0; strong < 2; ++strong)
            for (double centre : {300.0, 1000.0}) {
                WashGain g;
                for (int s = 0; s < 120; ++s) {
                    double hz = centre + s * .02;
                    Plate p(48000, 1.f, 0.f, strong != 0, false);
                    Levels v = sineLevels(p, hz, 1, 42, 5);
                    double gain = std::fmax(v.washL, v.washR) / std::sqrt(.5);
                    if (gain > g.worst) {
                        g.worst = gain;
                        g.worstHz = hz;
                    }
                }
                std::printf("     %s %s Wash law, Reverb decay 100 %%, fine scan %.0f-%.1f Hz in "
                            "0.02 Hz steps: worst RMS gain %.3f at %.2f Hz\n",
                            strong ? "REPORT" : "      ", strong ? "strong" : "safe", centre,
                            centre + 2.4, g.worst, g.worstHz);
                if (!strong)
                    EXPECT(g.worst <= 1.0);
            }
    }
    verdict(soak ? "safe Wash law: RMS gain input -> Wash node at most 1.0, 150 Hz-5 kHz in 48 "
                   "steps per octave plus a fine scan"
                 : "safe Wash law: RMS gain input -> Wash node at most 1.0, 150 Hz-5 kHz in 6 "
                   "steps per octave (48 with --soak)");
}
// R7, worst case found by the system itself: the Wash node fed straight back into the reverb
// input with gain 1 through a plain delay. Whatever frequency has the highest gain wins; if no
// frequency has a gain above 1 the loop dies.
static void closedLoopTest(bool soak) {
    begin("R7 closed loop");
    const int sr = 48000, windows = soak ? 60 : 12; // 10 s each
    static const char *const pickName[3] = {"left node", "right node", "both nodes"};
    for (int strong = 0; strong < 2; ++strong)
        for (float decay : {0.f, .6f, 1.f})
            for (int pick = 0; pick < 3; ++pick)
                for (int delay : {1, 18000}) {
                    if (!soak && (pick == 1 || (delay == 1 && pick != 2)))
                        continue;
                    Plate p(sr, decay, 0.f, strong != 0);
                    std::vector<float> ring((size_t)delay, 0.f);
                    size_t pos = 0;
                    double first = 0, last = 0, peakRms = 0, sum = 0;
                    float peak = 0;
                    bool finite = true;
                    rngState = 77;
                    for (long i = 0; i < (long)windows * 10 * sr; ++i) {
                        float x = ring[pos] + (i < sr / 2 ? noise() * .05f : 0.f);
                        p.step(x);
                        dub::Stereo w = p.r.wash();
                        ring[pos] = pick == 0 ? w.l : (pick == 1 ? w.r : .5f * (w.l + w.r));
                        if (++pos == ring.size())
                            pos = 0;
                        finite = finite && std::isfinite(x);
                        sum += (double)x * x;
                        peak = fmaxf(peak, fabsf(x));
                        if (i % (10L * sr) == 10L * sr - 1) {
                            double rms = std::sqrt(sum / (10.0 * sr));
                            sum = 0;
                            if (i < 10L * sr)
                                first = rms;
                            last = rms;
                            peakRms = std::fmax(peakRms, rms);
                        }
                    }
                    bool grows = last > first;
                    if (strong || grows || delay == 18000)
                        std::printf("     %s %s Wash law, Reverb decay %3.0f %%, %s, loop delay %5d: "
                                    "first 10 s %.2e V, last 10 s %.2e V (%s), peak %.3f V\n",
                                    strong ? "REPORT" : "      ", strong ? "strong" : "safe",
                                    decay * 100, pickName[pick], delay, first, last,
                                    grows ? "GROWS" : "dies", peak);
                    EXPECT(finite);
                    EXPECT(peak <= 5.f);
                    if (!strong)
                        EXPECT(!grows);
                }
    verdict("safe Wash law: Wash node -> reverb input at gain 1 dies for every decay and node");
}

// ---------------------------------------------------------------------------------------------
// R8: the engine in silence after a chord. With Feedback below 100 % nothing may sustain itself:
// the level in the delay line falls from window to window. With hold (100 % and above) the line
// keeps its content, exactly as without Wash (separate test below).
struct Silence {
    double first = 0, last = 0, worstRise = 0, outLast = 0;
    float peakLine = 0, peakOut = 0, peakNode = 0;
    bool finite = true, guards = true;
};
static Silence silenceRun(float feedback, int type, float wash, float decay, float space,
                          bool strong, int division, float bpm, int seconds) {
    const int sr = 48000;
    RevRig r(sr, 2, strong);
    auto &c = r.e.c;
    c.mix = 1;
    c.dub = 1;
    c.drift = 0;
    c.repeat = 0;
    c.chaos = 0;
    c.feedback = feedback;
    c.filterType = type;
    c.resonance = type ? 1.f : 0.f;
    c.lowpass = 16000;
    c.highpass = 10;
    c.space = space;
    c.wash = wash;
    c.reverbDecay = decay;
    c.damping = 0;
    c.division = division;
    c.bpm = bpm;
    Silence s;
    rngState = 2024;
    double previous = -1, out = 0;
    const long excite = 4L * sr, window = 6L * sr, total = excite + (long)seconds * sr;
    for (long i = 0; i < total; ++i) {
        float x = i < excite ? chordTone(i, sr) + noise() : 0.f;
        dub::Stereo y = r.step(x, x);
        s.finite = s.finite && std::isfinite(y.l) && std::isfinite(y.r);
        s.peakOut = fmaxf(s.peakOut, fmaxf(fabsf(y.l), fabsf(y.r)));
        s.peakNode = fmaxf(s.peakNode, r.e.reverb.nodeMagnitude());
        out += (double)y.l * y.l + (double)y.r * y.r;
        long k = i - excite;
        if (k >= 0 && k % window == window - 1) {
            float peak = 0;
            double rms = r.lineRms(&peak);
            s.peakLine = fmaxf(s.peakLine, peak);
            if (previous < 0)
                s.first = rms;
            else if (previous > 0)
                s.worstRise = std::fmax(s.worstRise, rms / previous);
            previous = s.last = rms;
            s.outLast = std::sqrt(out / (2.0 * window));
        }
        if (k >= 0 && k % window == 0)
            out = 0;
    }
    s.guards = r.guardsIntact();
    return s;
}
static const char *const typeName[4] = {"Soft", "LP", "BP", "HP"};
static void noSelfOscillationTest(bool soak) {
    begin("R8");
    const int seconds = soak ? 300 : 36;
    const float all[9] = {0.f, .5f, .9f, .94f, .97f, .99f, 1.f, 1.05f, 1.10f};
    const float few[5] = {0.f, .9f, .97f, .99f, 1.10f};
    const float *feedback = soak ? all : few;
    const int count = soak ? 9 : 5;
    for (int strong = 0; strong < 2; ++strong) {
        double worst = 0, slowest = 0;
        float worstFb = 0, slowFb = 0;
        int worstType = 0, slowType = 0, runs = 0, sustained = 0;
        for (int variant = 0; variant < 6; ++variant) {
            // 0-3: the four filter types, dotted eighth at 120 BPM. 4: Soft, shortest delay
            // (1/16 at 240 BPM). 5: Soft, longest delay (one bar at 40 BPM = 6 s).
            int type = variant < 4 ? variant : 0, division = variant < 4 ? 4 : (variant == 4 ? 0 : 9);
            float bpm = variant < 4 ? 120.f : (variant == 4 ? 240.f : 40.f);
            if (!soak && strong && variant > 3)
                continue;
            for (int k = 0; k < count; ++k) {
                Silence s = silenceRun(feedback[k], type, 1.f, 1.f, 1.f, strong != 0, division, bpm,
                                       seconds);
                ++runs;
                EXPECT(s.finite && s.guards);
                EXPECT(s.peakOut <= 5.f && s.peakLine <= 5.0001f && s.peakNode <= 40.f);
                bool hold = feedback[k] >= 1.f;
                double fall = s.first > 0 ? s.last / s.first : 0;
                if (!hold && s.worstRise > worst) {
                    worst = s.worstRise;
                    worstFb = feedback[k];
                    worstType = variant;
                }
                if (!hold && fall > slowest) {
                    slowest = fall;
                    slowFb = feedback[k];
                    slowType = variant;
                }
                if (!strong && !hold) {
                    EXPECT(s.worstRise <= 1.02); // never louder than six seconds before
                    // A real fall. (A 6 s delay at 99 % Feedback falls by 5 dB in 30 s even
                    // without any reverb, so the bar cannot be higher than this.)
                    EXPECT(s.last < s.first * .9);
                }
                if (strong && !hold) {
                    bool stays = s.worstRise > 1.02 || fall > .9;
                    sustained += stays;
                    if (stays || soak)
                        std::printf("     REPORT strong Wash law, Feedback %3.0f %%, %s%s: delay line "
                                    "%.4f V after 6 s, %.4f V after %d s, largest rise per 6 s x "
                                    "%.3f, output at the end %.4f V RMS (%s)\n",
                                    feedback[k] * 100, typeName[type],
                                    variant == 4 ? " short delay" : (variant == 5 ? " 6 s delay" : ""),
                                    s.first, s.last, seconds, s.worstRise, s.outLast,
                                    s.worstRise > 1.02 ? "GROWS" : (fall > .9 ? "SUSTAINS" : "dies"));
                }
            }
        }
        std::printf("     %s %s Wash law, Wash 100, Reverb decay 100, SPACE 100, %d settings, %d s "
                    "of silence each: largest rise of the delay line level per 6 s x %.3f "
                    "(Feedback %.0f %%, variant %d); slowest fall to %.1f dB (Feedback %.0f %%, "
                    "variant %d)%s\n",
                    strong ? "REPORT" : "      ", strong ? "strong" : "safe", runs, seconds, worst,
                    worstFb * 100, worstType, dB(slowest), slowFb * 100, slowType,
                    strong ? (sustained ? "; some settings sustain or grow, see above"
                                        : "; nothing sustained in this run")
                           : "");
    }
    verdict("safe Wash law: below 100 % Feedback the delay line level only falls in silence");
}
// R8: hold is untouched by Wash. Two engines, Wash 0 against Wash 100 (and moving), SPACE the
// same: output and delay line identical, value for value.
static void holdUntouchedTest() {
    begin("R8 hold");
    const int sr = 48000;
    for (int scenario = 0; scenario < 3; ++scenario) {
        // 0: Feedback 110 from the start. 1: Feedback 60 with equal Wash 0, then both to 110 and
        // only then Wash up. 2: Feedback 60 with Wash 100 in one engine (the lines differ), then
        // 110 in both, one second for the Wash gain to fade, then Clear in both: from there on
        // the two must be the same again.
        RevRig a(sr, 2), b(sr, 2);
        for (RevRig *r : {&a, &b}) {
            auto &c = r->e.c;
            c.mix = 1;
            c.dub = 1;
            c.drift = .15f;
            c.repeat = 0;
            c.chaos = 0;
            c.space = .6f;
            c.reverbDecay = 1;
            c.feedback = scenario == 0 ? 1.10f : .6f;
        }
        b.e.c.wash = scenario == 1 ? 0.f : 1.f;
        float worst = 0, before = 0;
        bool linesEqual = true;
        long compareFrom = scenario == 2 ? 6L * sr : 0;
        int compared = 0;
        for (long i = 0; i < 26L * sr; ++i) {
            if (i % 24 == 0) {
                double t = (double)i / sr;
                if (scenario > 0 && t >= 3)
                    a.e.c.feedback = b.e.c.feedback = 1.10f;
                if (scenario == 1 && t >= 3)
                    b.e.c.wash = ((i / 24000) & 1) ? .3f : 1.f; // keeps moving
                if (scenario == 0)
                    b.e.c.wash = ((i / 24000) & 1) ? .3f : 1.f;
                if (scenario == 2)
                    a.e.c.clear = b.e.c.clear = t >= 4 && t < 4.01;
            }
            // Chord for 4 s, and again from 6 s to 10 s (after the Clear of scenario 2).
            double t = (double)i / sr;
            float x = (t < 4 || (t >= 6 && t < 10)) ? chordTone(i, sr) : 0.f;
            dub::Stereo ya = a.step(x, x), yb = b.step(x, x);
            float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
            if (i >= compareFrom) {
                if (!(d <= worst))
                    worst = d;
            } else
                before = fmaxf(before, d);
            // Scenario 2: the whole 6 s line has been rewritten 6 s after the Clear.
            if (i % (2L * sr) == 2L * sr - 1 && i >= compareFrom + (scenario == 2 ? 5L * sr : 0)) {
                linesEqual = linesEqual && std::memcmp(a.line(), b.line(),
                                                       a.lineFloats() * sizeof(float)) == 0;
                ++compared;
            }
        }
        float peak = 0;
        double level = a.lineRms(&peak);
        std::printf("     scenario %d: output difference Wash 100 against Wash 0 %g V, delay line "
                    "identical in %d comparisons: %s; held level %.3f V RMS%s\n",
                    scenario, worst, compared, linesEqual ? "yes" : "NO", level,
                    scenario == 2 ? " (before the Clear the two differed, as they must)" : "");
        EXPECT(worst == 0.f);
        EXPECT(linesEqual && compared > 0);
        EXPECT(level > .05); // something is being held
        EXPECT(b.e.delay.currentFeedback() == a.e.delay.currentFeedback());
        if (scenario == 2)
            EXPECT(before > .01f);
        EXPECT(a.guardsIntact() && b.guardsIntact());
    }
    verdict("hold at 110 % Feedback: output and delay line identical with Wash 100 and Wash 0");
}
// R8: the Wash gain the engine really applies. With DUB DELAY 0 the only thing written into the
// delay line is the Wash return, and for 6 s after a Clear the line reads silence (a 6 s delay
// time), so every sample written is 5 * sat(wash * gain / 5): the applied gain can be read off.
struct LawRig {
    RevRig r;
    long sinceClear = 1L << 40;
    explicit LawRig(bool strong) : r(48000, 2, strong) {
        // Owner decision b15: Delay division changes head-switch by default, also the first one
        // after init (9 here, 4 in init's prepare). That start-up switch reads the just-written
        // samples for 60 ms, so the line is no longer exactly silent for 6 s, which this rig
        // relies on. Off here; the start-up switch is tested in test_step6 T12.
        r.e.crossfadeAllDivisionChanges = false;
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 0;
        c.drift = 0;
        c.repeat = 0;
        c.chaos = 0;
        c.bpm = 40;
        c.division = 9;
        c.lowpass = 16000;
        c.highpass = 10;
        c.space = .3f;
        c.wash = 1;
        c.reverbDecay = .3f;
        c.damping = 0;
        c.feedback = .5f;
    }
    // One sample. gain: the applied Wash gain, or -1 if the Wash node was too quiet to tell.
    // written: true if anything at all was written into the line.
    void step(float &gain, bool &written) {
        auto &e = r.e;
        float x = .5f * (float)std::sin(2 * kPi * 300.0 * (r.n % 48000) / 48000.0);
        if (r.n % 24 == 0) {
            bool was = e.c.clear;
            e.c.clear = sinceClear >= 5L * 48000 + 24000; // a new Clear before the 6 s are over
            if (e.c.clear && !was)
                sinceClear = 0;
        }
        dub::Stereo w = e.reverb.wash();
        r.step(x, x);
        ++sinceClear;
        uint32_t index = e.delay.valid() - 1;
        float l = r.line()[2 * index], rr = r.line()[2 * index + 1];
        written = l != 0.f || rr != 0.f;
        gain = -1;
        // Use the louder node; undo the write saturator (5 * sat(v / 5), v = u * (1 + 8/27 u^2)).
        float node = fabsf(w.l) > fabsf(w.r) ? w.l : w.r, value = fabsf(w.l) > fabsf(w.r) ? l : rr;
        if (fabsf(node) >= .02f && e.reverbOn()) {
            float u = value / 5.f;
            gain = 5.f * u * (1.f + 8.f / 27.f * u * u) / node;
        }
    }
    bool usable() const { // reverb refilled after the flush, line still unread
        return sinceClear > 72000 && sinceClear < 5L * 48000;
    }
};
static void washLawTest() {
    begin("R8 law");
    { // Steady state against the law as built.
        LawRig q(false);
        const float fbs[14] = {0.f,  .3f,  .7f,  .85f,  .9f, .93f,  .95f,
                               .97f, .98f, .99f, .995f, 1.f, 1.05f, 1.10f};
        double worstGainError = 0, worstFbError = 0, worstSum = 0;
        for (int i = 0; i < 72000; ++i) {
            float g;
            bool w;
            q.step(g, w);
        }
        for (float wash : {.25f, .5f, 1.f})
            for (float f : fbs) {
                while (!q.usable() || q.sinceClear > 5L * 48000 - 30000) {
                    float g;
                    bool w;
                    q.step(g, w);
                }
                q.r.e.c.wash = wash;
                q.r.e.c.feedback = f;
                double sum = 0;
                long m = 0;
                bool any = false;
                for (int i = 0; i < 24000; ++i) {
                    float g;
                    bool w;
                    q.step(g, w);
                    if (i >= 21600) {
                        any = any || w;
                        if (g >= 0) {
                            sum += g;
                            ++m;
                        }
                    }
                }
                double law = .5 * wash * dub::clamp((1.f - f) * 10.f, 0.f, 1.f);
                double top = f > .97f ? f : .97f, fbLaw = f < 1.f ? std::fmin(f, top - law) : f;
                double gain = m ? sum / m : 0, fb = q.r.e.delay.currentFeedback();
                CHECK(m > 100);
                worstGainError = std::fmax(worstGainError, std::fabs(gain - law));
                worstFbError = std::fmax(worstFbError, std::fabs(fb - fbLaw));
                if (f < 1.f)
                    worstSum = std::fmax(worstSum, fb + gain - top);
                EXPECT(std::fabs(gain - law) <= .003 + .01 * law);
                EXPECT(std::fabs(fb - fbLaw) <= .002);
                if (f >= 1.f)
                    EXPECT(!any); // hold: nothing from the Wash enters the line, not even a trace
            }
        std::printf("     steady state, 42 settings: applied Wash gain off the law by at most "
                    "%.4f, applied Feedback by at most %.4f, Feedback + Wash gain above "
                    "max(0.97, Feedback) by at most %+.4f\n",
                    worstGainError, worstFbError, worstSum);
        EXPECT(worstSum <= .002);
        EXPECT(q.r.guardsIntact());
    }
    for (int strong = 0; strong < 2; ++strong) { // Jumping controls.
        LawRig q(strong != 0);
        const float fbs[12] = {0.f, .5f, .9f, .95f, .97f, .98f, .99f, .999f, 1.f, 1.02f, 1.05f, 1.10f};
        double worstExcess = -1, worstSum = 0;
        long samples = 0, leaks = 0;
        int next = 0;
        rngState = 606 + strong;
        for (long i = 0; i < 60L * 48000; ++i) {
            if (q.r.n % 24 == 0 && --next <= 0) {
                next = 1 + (rnd() >> 8) % ((rnd() >> 8) % 3 ? 4 : 60);
                q.r.e.c.feedback = fbs[(rnd() >> 8) % 12];
                q.r.e.c.wash = ((rnd() >> 8) % 3) * .5f;
                if ((rnd() >> 8) % 8 == 0)
                    q.r.e.c.space = ((rnd() >> 8) % 3) * .5f;
                if ((rnd() >> 8) % 8 == 0)
                    q.r.e.c.reverbDecay = ((rnd() >> 8) % 3) * .5f;
            }
            float g;
            bool w;
            q.step(g, w);
            float f = q.r.e.c.feedback, fb = q.r.e.delay.currentFeedback();
            float top = (f < 1.f && f > .97f) ? f : .97f;
            // Not judged: the first 1.5 s (the DUB DELAY smoother still fades from its start
            // value to 0, so the dry send is written too), and the time after the 6 s window.
            if (i < 72000 || q.sinceClear < 24 || q.sinceClear >= 5L * 48000)
                continue;
            // No headroom left (hold, or Feedback still on its way down): nothing is written.
            if (fb > top + .002f && w)
                ++leaks;
            if (g >= 0) {
                ++samples;
                double room = std::fmax(0.0, (double)top + .002 - fb);
                worstExcess = std::fmax(worstExcess, g - room);
                if (g > 1e-6)
                    worstSum = std::fmax(worstSum, (double)fb + g - top);
            }
        }
        std::printf("     %s Wash law, controls jumping for 60 s (%ld samples judged): applied "
                    "Feedback + applied Wash gain exceeds max(0.97, Feedback) by at most %+.5f "
                    "(allowed +0.002); writes without headroom: %ld\n",
                    strong ? "strong" : "safe", samples, worstSum, leaks);
        CHECK(samples > 100000);
        EXPECT(worstExcess <= 0);
        EXPECT(leaks == 0);
        EXPECT(q.r.guardsIntact());
    }
    verdict("applied Wash gain follows 0.5 x Wash x fade; Feedback + Wash gain never above "
            "max(0.97, Feedback) + 0.002 while controls jump; nothing enters in hold");
}
// R8: controls jumping in silence (Feedback below 100 %): the delay line level only falls.
static void jumpingSilenceTest(bool soak) {
    begin("R8 jumps");
    const int sr = 48000, seconds = soak ? 300 : 60;
    for (int strong = 0; strong < 2; ++strong)
        for (uint32_t seed : {1u, 2u, 3u}) {
            RevRig r(sr, 2, strong != 0);
            auto &c = r.e.c;
            c.mix = 1;
            c.dub = 1;
            c.drift = 0;
            c.repeat = 0;
            c.chaos = 0;
            c.lowpass = 16000;
            c.highpass = 10;
            c.space = 1;
            c.wash = 1;
            c.reverbDecay = 1;
            c.damping = 0;
            c.feedback = .9f;
            rngState = 900 + seed;
            uint32_t ctl = seed * 7919u;
            double previous = -1, worstRise = 0, first = 0, last = 0;
            bool finite = true;
            int next = 0;
            const long excite = 4L * sr, window = 6L * sr;
            for (long i = 0; i < excite + (long)seconds * sr; ++i) {
                if (i >= excite && i % 24 == 0 && --next <= 0) {
                    ctl = ctl * 1664525u + 1013904223u;
                    uint32_t v = ctl >> 8;
                    next = 1 + v % 400; // up to 0.2 s
                    c.feedback = (v % 7 == 0) ? .995f : ((v >> 3) % 100) * .01f;
                    c.wash = ((v >> 5) % 5) * .25f;
                    c.reverbDecay = ((v >> 9) % 5) * .25f;
                    c.damping = ((v >> 12) % 3) * .5f;
                    c.space = .1f + ((v >> 14) % 10) * .1f;
                    if ((v >> 18) % 16 == 0)
                        c.filterType = (v >> 22) % 4;
                    c.resonance = c.filterType ? 1.f : 0.f;
                }
                float x = i < excite ? chordTone(i, sr) + noise() : 0.f;
                dub::Stereo y = r.step(x, x);
                finite = finite && std::isfinite(y.l) && std::isfinite(y.r) && fabsf(y.l) <= 5.f &&
                         fabsf(y.r) <= 5.f;
                long k = i - excite;
                if (k >= 0 && k % window == window - 1) {
                    double rms = r.lineRms();
                    if (previous < 0)
                        first = rms;
                    else if (previous > 0)
                        worstRise = std::fmax(worstRise, rms / previous);
                    previous = last = rms;
                }
            }
            std::printf("     %s %s Wash law, seed %u, controls jumping in silence for %d s: delay "
                        "line %.4f V -> %.2e V, largest rise per 6 s x %.3f\n",
                        strong ? "REPORT" : "      ", strong ? "strong" : "safe", seed, seconds,
                        first, last, worstRise);
            EXPECT(finite && r.guardsIntact());
            if (!strong) {
                EXPECT(worstRise <= 1.02);
                EXPECT(last < first * .5);
            }
        }
    verdict("safe Wash law: no growth of the delay line level while Feedback, Wash, Reverb decay, "
            "Damping, SPACE and Filter type jump");
}

// ---------------------------------------------------------------------------------------------
// R9: the tail ends, and nothing lingers in the denormal range on the way.
static void zeroTailTest() {
    begin("R9");
    const int sr = 48000;
    bool allZero = true;
    for (float decay : {0.f, .6f, 1.f}) {
        Plate p(sr, decay, .6f);
        rngState = 12;
        for (int i = 0; i < sr; ++i)
            p.step(noise() * 5.f);
        // 60 dB take RT60 seconds; down to the flush threshold (about 1e-25 V) it is 520 dB.
        long limit = (long)((decaySeconds(decay) * 9.5 + 20) * sr), zeroAt = -1, subnormals = 0;
        float residue = 0;
        for (long i = 0; i < limit && zeroAt < 0; ++i) {
            dub::Stereo y = p.step(0);
            for (int k = 0; k < dub::PlateReverb::kStates; ++k)
                subnormals += subnormal(p.r.state(k));
            subnormals += subnormal(y.l) + subnormal(y.r) + subnormal(p.r.wash().l) +
                          subnormal(p.r.wash().r);
            if (i % (sr / 4) == 0) {
                residue = 0;
                const float *m = p.r.memoryBegin();
                for (uint32_t k = 0; k < p.r.memoryFloats(); ++k) {
                    subnormals += subnormal(m[k]);
                    residue = fmaxf(residue, fabsf(m[k]));
                }
                // States 10 and 11 are the two oscillators; they never rest.
                for (int k = 0; k < dub::PlateReverb::kStates; ++k)
                    if (k != 10 && k != 11)
                        residue = fmaxf(residue, fabsf(p.r.state(k)));
                residue = fmaxf(residue, fmaxf(fabsf(y.l), fabsf(y.r)));
                if (residue == 0.f)
                    zeroAt = i;
            }
        }
        if (zeroAt >= 0)
            std::printf("     reverb alone, Reverb decay %3.0f %%: lines, filter states and output "
                        "exactly zero %.1f s after a 5 V burst; values in the denormal range on "
                        "the way: %ld\n",
                        decay * 100, (double)zeroAt / sr, subnormals);
        else
            std::printf("     reverb alone, Reverb decay %3.0f %%: NOT zero after %.0f s, largest "
                        "value left %.3g V; values in the denormal range: %ld\n",
                        decay * 100, (double)limit / sr, residue, subnormals);
        EXPECT(subnormals == 0);
        // Exact zero is not reached, on purpose: the tank input carries a keep-alive constant
        // of 1e-18 V (PlateReverb.cpp, kKeepAlive) instead of a flush on every write, so lines
        // and filters rest near 1e-18..1e-16 V (DC gain of the tank up to 20 at Decay 100).
        // 1e-15 V is -300 dB and the threshold below which the delay line writes zero.
        EXPECT(zeroAt >= 0 || residue <= 1e-15f);
        allZero = allZero && zeroAt >= 0;
        EXPECT(p.guardsIntact());
    }
    // Whole engine: chord, then silence, reverb and Wash on. Every state is watched per sample.
    for (int type = 0; type < 4; ++type) {
        RevRig r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 1;
        c.feedback = .5f;
        c.filterType = type;
        c.resonance = .8f;
        c.space = .6f;
        c.wash = .5f;
        c.reverbDecay = 0;
        long subnormals = 0;
        for (long i = 0; i < 62L * sr; ++i) {
            float x = i < 2L * sr ? chordTone(i, sr) : 0.f;
            dub::Stereo y = r.step(x, x);
            subnormals += subnormal(y.l) + subnormal(y.r);
            for (int k = 0; k < dub::PlateReverb::kStates; ++k)
                subnormals += subnormal(r.e.reverb.state(k));
            for (int k = 0; k < 8; ++k) {
                float m = r.e.delay.stateMagnitude(k);
                subnormals += !(m == 0.f || m >= 1e-30f);
            }
            if (i % sr == 0)
                subnormals += r.reverbSubnormals();
        }
        r.e.prepare();
        float left = 0, lineLeft = 0;
        for (uint32_t k = 0; k < r.e.reverb.memoryFloats(); ++k)
            left = fmaxf(left, fabsf(r.e.reverb.memoryBegin()[k]));
        for (int k = 0; k < dub::PlateReverb::kStates; ++k)
            if (k != 10 && k != 11)
                left = fmaxf(left, fabsf(r.e.reverb.state(k)));
        for (size_t k = 0; k < r.lineFloats(); ++k)
            lineLeft = fmaxf(lineLeft, fabsf(r.line()[k]));
        dub::Stereo y = r.step(0, 0);
        std::printf("     engine, %s, SPACE 60, Wash 50, Reverb decay 0, 60 s of silence: values in "
                    "the denormal range %ld; left in the reverb %.3g V, in the delay line %.3g V, "
                    "output %.3g V\n",
                    typeName[type], subnormals, left, lineLeft, fmaxf(fabsf(y.l), fabsf(y.r)));
        EXPECT(subnormals == 0);
        EXPECT(lineLeft == 0.f); // the delay line does reach exact zero, as in step 2
        EXPECT(left <= 1e-15f); // keep-alive level inside the reverb, see above
        // The up-sampling filters carry the keep-alive too (review finding 1), so the output
        // rests near 1e-18 V instead of exact zero.
        EXPECT(fabsf(y.l) <= 1e-15f && fabsf(y.r) <= 1e-15f);
        allZero = allZero && left == 0.f && y.l == 0.f && y.r == 0.f;
        EXPECT(r.guardsIntact());
    }
    if (!allZero)
        std::puts("     NOTE R9: the reverb does not end in exact zero. A keep-alive constant of "
                  "1e-18 V at the tank input holds lines and filters near 1e-18..1e-16 V. These "
                  "are normal floats, not denormals; the output rests near 1e-18 V.");
    verdict(allZero ? "no value in the denormal range at any time; tail ends in exact zero"
                    : "no value in the denormal range at any time; output and reverb rest below 1e-15 V (not "
                      "exact zero, see note)");
}

// ---------------------------------------------------------------------------------------------
// R10: no clicks. A 220 Hz sine has a small step from sample to sample (0.029 V per volt), so a
// click stands out. Step: first difference. Bend: second difference, which a click raises
// sharply while a mere change of level does not.
struct Click {
    float prev = 0, prev2 = 0, step = 0, bend = 0, lastStep = 0, lastBend = 0;
    void reset() {
        step = bend = 0;
    }
    void feed(float y) {
        lastStep = fabsf(y - prev);
        lastBend = fabsf(y - 2.f * prev + prev2);
        step = fmaxf(step, lastStep);
        bend = fmaxf(bend, lastBend);
        prev2 = prev;
        prev = y;
    }
};
enum Moved { kSpace, kSpaceDipOff, kDecay, kDamping, kWash, kWashSpace, kOnOff };
static void setMoved(dub::Controls &c, Moved which, float v) {
    switch (which) {
    case kSpace:
    case kSpaceDipOff:
    case kOnOff:
        c.space = v;
        break;
    case kDecay:
        c.reverbDecay = v;
        break;
    case kDamping:
        c.damping = v;
        break;
    case kWash:
    case kWashSpace:
        c.wash = v;
        break;
    }
}
static void clickTest() {
    begin("R10");
    const int sr = 48000;
    static const char *const names[7] = {"SPACE 0-100",        "SPACE 0-100, direct dip off",
                                         "Reverb decay 0-100", "Damping 0-100",
                                         "Wash 0-100, SPACE 0", "Wash 0-100, SPACE 60",
                                         "SPACE 0-60 (off/on)"};
    for (int source = 0; source < 2; ++source)
        for (int w = 0; w < 7; ++w) {
            Moved which = (Moved)w;
            RevRig r(sr, 2, false, which == kSpaceDipOff ? 0.f : .6f);
            auto &c = r.e.c;
            c.mix = 1;
            c.dub = .45f;
            c.drift = 0;
            c.repeat = 0;
            c.chaos = 0;
            c.feedback = .7f;
            if (which == kDecay || which == kDamping || which == kWashSpace)
                c.space = .6f;
            const float lo = 0.f, hi = which == kOnOff ? .6f : 1.f;
            Click left, right;
            float steadyStep = 0, steadyBend = 0, moveStep = 0, moveBend = 0;
            const long phaseLength = 6L * sr;
            for (long i = 0; i < 9 * phaseLength; ++i) {
                int phase = (int)(i / phaseLength); // 0, 1 steady at lo / hi; 2..8 moving
                long j = i % phaseLength;
                if (i % 24 == 0) {
                    float v = lo;
                    if (phase == 1)
                        v = hi;
                    else if (phase == 2)
                        v = ((j / 24) & 1) ? hi : lo; // every block
                    else if (phase == 3)
                        v = ((j / 480) & 1) ? hi : lo; // every 10 ms
                    else if (phase == 4)
                        v = ((j / 12000) & 1) ? hi : lo; // every 250 ms
                    else if (phase == 5)
                        v = ((j / 4800) & 1) ? hi : lo; // every 100 ms
                    else if (phase == 6)
                        v = ((j / 26400) & 1) ? hi : lo; // every 550 ms: through off and back
                    else if (phase >= 7)
                        v = hi * (float)(.5 - .5 * std::cos(2 * kPi * j / (sr * 2.0))); // 2 s sweep
                    setMoved(c, which, v);
                }
                float x = source ? chordSines(i, sr)
                                 : (float)std::sin(2 * kPi * 220.0 * (i % sr) / sr);
                dub::Stereo y = r.step(x, x);
                CHECK(std::isfinite(y.l) && std::isfinite(y.r));
                left.feed(y.l);
                right.feed(y.r);
                float step = fmaxf(left.lastStep, right.lastStep),
                      bend = fmaxf(left.lastBend, right.lastBend);
                if (phase < 2 && j > 3L * sr) {
                    steadyStep = fmaxf(steadyStep, step);
                    steadyBend = fmaxf(steadyBend, bend);
                } else if (phase >= 2) {
                    moveStep = fmaxf(moveStep, step);
                    moveBend = fmaxf(moveBend, bend);
                }
            }
            std::printf("     %s on a %s: step %.4f V (steady %.4f), bend %.5f V (steady %.5f)\n",
                        names[w], source ? "sine chord " : "220 Hz sine", moveStep, steadyStep,
                        moveBend, steadyBend);
            EXPECT(steadyStep > .005f);
            EXPECT(moveStep <= 1.5f * steadyStep + .005f);
            // The alternative without the direct dip is a listening option, not the build as
            // it stands: reported, not judged.
            if (which == kSpaceDipOff) {
                if (moveBend > 1.5f * steadyBend + .004f)
                    std::printf("     REPORT direct dip off: the bend is above the bar used here "
                                "(%.5f V allowed)\n",
                                1.5f * steadyBend + .004f);
            } else
                EXPECT(moveBend <= 1.5f * steadyBend + .004f);
            EXPECT(r.guardsIntact());
        }
    // Off/on at every spacing: the fade-out takes about 0.22 s, the flush 22 ms; walk the
    // return to SPACE 60 across all of that. Also Clear pulses at every spacing.
    for (int mode = 0; mode < 2; ++mode) {
        RevRig r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 0; // Clear cuts the echoes at once (as in 0.1.1); here only the reverb is judged
        c.drift = 0;
        c.repeat = 0;
        c.space = .6f;
        c.reverbDecay = 1;
        Click steady, move;
        int offs = 0;
        bool wasOn = false;
        long i = 0;
        for (; i < 6L * sr; ++i) {
            float x = (float)std::sin(2 * kPi * 220.0 * (i % sr) / sr);
            dub::Stereo y = r.step(x, x);
            if (i == 3L * sr)
                steady.reset();
            steady.feed(y.l);
            move.feed(y.l);
        }
        move.reset();
        for (int gap = 1; gap <= 700; gap += (gap < 40 ? 3 : 13)) { // blocks of 0.5 ms
            for (int cycle = 0; cycle < 3; ++cycle)
                for (long k = 0; k < (long)(gap + 700) * 24; ++k, ++i) {
                    if (k % 24 == 0) {
                        if (mode == 0)
                            c.space = k < (long)gap * 24 ? 0.f : .6f;
                        else
                            c.clear = k < 24 || (k >= (long)gap * 24 && k < (long)gap * 24 + 24);
                    }
                    float x = (float)std::sin(2 * kPi * 220.0 * (i % sr) / sr);
                    dub::Stereo y = r.step(x, x);
                    CHECK(std::isfinite(y.l));
                    move.feed(y.l);
                    if (wasOn && !r.e.reverbOn())
                        ++offs;
                    wasOn = r.e.reverbOn();
                }
        }
        std::printf("     %s at spacings from 0.5 to 350 ms on a 220 Hz sine (reverb left the 'on' "
                    "state %d times): step %.4f V (steady %.4f), bend %.5f V (steady %.5f)\n",
                    mode ? "two Clear pulses" : "SPACE 60 -> 0 -> 60", offs, move.step, steady.step,
                    move.bend, steady.bend);
        EXPECT(offs > 20);
        EXPECT(move.step <= 1.5f * steady.step + .005f);
        EXPECT(move.bend <= 1.5f * steady.bend + .004f);
        EXPECT(r.guardsIntact());
    }
    verdict("no click when SPACE, Reverb decay, Damping or Wash move, on off/on cycles, on Clear");
}

// ---------------------------------------------------------------------------------------------
// R11: other sample rates, exact memory.
static void sampleRateTest() {
    begin("R11");
    static const int lengths[14] = {71,  113,  163,  241,  311,  419,  653,
                                    4297, 1747, 3607, 881, 4091, 2579, 3067};
    for (int sr : {32000, 44100, 48000, 88200, 96000}) {
        // The design's formula, computed here independently: n = (ref * fsI + 12000) / 24000.
        long expect = 2 * ((24L * (sr / 2) + 12000) / 24000 + 2);
        for (int k = 0; k < 14; ++k)
            expect += ((long)lengths[k] * (sr / 2) + 12000) / 24000;
        uint32_t needed = dub::PlateReverb::floatsNeeded((float)sr);
        EXPECT((long)needed == expect);
        if (sr == 32000)
            EXPECT(needed * 4 == 59448);
        if (sr == 48000)
            EXPECT(needed * 4 == 89168);
        if (sr == 96000)
            EXPECT(needed * 4 == 178320);
        Plate p(sr, .3f, 0);
        EXPECT(p.r.memoryFloats() == needed && p.r.memoryBegin() == p.mem.data() + 16);
        bool cleared = true;
        for (uint32_t k = 0; k < needed; ++k)
            cleared = cleared && fabsf(p.mem[16 + k]) <= 1e-15f;
        // The whole block was zeroed (it started as garbage), nothing beyond it. Not exactly
        // zero any more: the keep-alive constant has already travelled through the lines.
        EXPECT(cleared && p.guardsIntact());
        std::vector<float> l, r;
        burstResponse(p, 5.5, 11, l, r);
        double t500 = rt60(l, sr, 500), t250 = rt60(l, sr, 250);
        // Every float of the block is in use: after noise no word still holds its cleared zero
        // for long. Count the words that are exactly zero right after a burst.
        Plate q(sr, .3f, 0);
        rngState = 3;
        double in = 0, out = 0, lr = 0, ll = 0, rr = 0;
        for (long i = 0; i < 12L * sr; ++i) {
            float x = noise();
            dub::Stereo y = q.step(x);
            if (i >= 6L * sr) {
                in += (double)x * x;
                out += (double)y.l * y.l + (double)y.r * y.r;
                lr += (double)y.l * y.r;
                ll += (double)y.l * y.l;
                rr += (double)y.r * y.r;
            }
        }
        long unused = 0;
        for (uint32_t k = 0; k < needed; ++k)
            unused += q.mem[16 + k] == 0.f;
        double gain = dB(std::sqrt(out * .5 / in));
        std::printf("     %5d Hz: %6u floats = %6u bytes (formula %ld); RT60 at Reverb decay 30 %%: "
                    "%.2f s (250 Hz), %.2f s (500 Hz), target 4.5; noise level %+.1f dB, L/R "
                    "correlation %+.3f; words never written: %ld\n",
                    sr, needed, needed * 4, expect, t250, t500, gain, lr / std::sqrt(ll * rr),
                    unused);
        EXPECT(std::fabs(t500 / 4.5 - 1) <= .15 && std::fabs(t250 / 4.5 - 1) <= .15);
        EXPECT(unused <= 8); // the modulated lines keep a few words of spare room
        EXPECT(std::fabs(lr / std::sqrt(ll * rr)) <= .3);
        EXPECT(q.guardsIntact() && q.r.healthy());
        // Whole engine at this rate: the block the engine uses is the block it was given.
        RevRig e(sr, 2);
        e.e.c.space = .6f;
        e.e.c.wash = .5f;
        float peak = 0;
        for (long i = 0; i < 4L * sr; ++i) {
            dub::Stereo y = e.step(chordTone(i, sr), chordTone(i + 31, sr));
            peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
        }
        EXPECT(e.e.reverbOn() && e.e.reverb.memoryBegin() == e.rev.data() + 16);
        EXPECT(e.e.reverb.memoryFloats() == needed && e.guardsIntact());
        EXPECT(peak > .1f && peak <= 5.f);
    }
    // Noise level must not depend on the sample rate (checked on the printed numbers below).
    double level[2];
    int k = 0;
    for (int sr : {32000, 96000}) {
        Plate q(sr, .3f, .6f);
        rngState = 3;
        double in = 0, out = 0;
        // Band-limit the comparison: the same 300 Hz - 3 kHz noise at both rates.
        Biquad f1 = bandpass(sr, 1000, .5), f2 = f1;
        for (long i = 0; i < 12L * sr; ++i) {
            float x = (float)f2.run(f1.run(noise()));
            dub::Stereo y = q.step(x);
            if (i >= 6L * sr) {
                in += (double)x * x;
                out += (double)y.l * y.l + (double)y.r * y.r;
            }
        }
        level[k++] = dB(std::sqrt(out * .5 / in));
    }
    std::printf("     band-limited noise (around 1 kHz) through the reverb: %+.2f dB at 32 kHz, "
                "%+.2f dB at 96 kHz\n",
                level[0], level[1]);
    EXPECT(std::fabs(level[0] - level[1]) <= 1.5);
    verdict("32 to 96 kHz: memory exactly as the formula, fully used and not exceeded, same decay");
}

// ---------------------------------------------------------------------------------------------
// R12: every control random, hot input with NaN and Inf.
static float wild(uint32_t v) { // a control value, sometimes out of range or not a number
    switch (v % 23) {
    case 0:
        return std::numeric_limits<float>::quiet_NaN();
    case 1:
        return std::numeric_limits<float>::infinity();
    case 2:
        return -3.f;
    case 3:
        return 7.f;
    case 4:
    case 5:
    case 6:
        return 0.f;
    case 7:
    case 8:
        return 1.f;
    default:
        return ((v >> 5) % 101) * .01f;
    }
}
static void stressTest(int sr, int seconds, uint32_t seed, bool strong, bool wildControls) {
    RevRig r(sr, 2, strong);
    auto &c = r.e.c;
    const float nan = std::numeric_limits<float>::quiet_NaN(),
                inf = std::numeric_limits<float>::infinity();
    rngState = seed;
    uint32_t ctl = seed * 2654435761u + 1;
    bool finite = true, bounded = true, healthy = true, lineOk = true;
    float node = 0, state = 0, peak = 0;
    long subnormals = 0, onSamples = 0;
    int next = 0;
    for (long i = 0; i < (long)seconds * sr; ++i) {
        if (i % 24 == 0 && --next <= 0) {
            ctl = ctl * 1664525u + 1013904223u;
            uint32_t v = ctl >> 4;
            next = 1 + (v % 5 == 0 ? (v >> 3) % 2000 : (v >> 3) % 6);
            c.freeze = (v % 13) == 0;
            c.overdub = (v >> 1) & 1;
            c.reverse = (v >> 2) & 1;
            c.speed = .25f + ((v >> 3) % 176) * .01f;
            c.dub = ((v >> 4) % 101) * .01f;
            c.feedback = ((v >> 6) % 4 == 0) ? 1.10f : ((v >> 8) % 111) * .01f;
            c.repeat = .85f;
            c.chaos = .9f;
            c.drift = ((v >> 5) % 101) * .01f;
            c.division = (v >> 7) % 10;
            c.loop = (v >> 9) % 7;
            c.record = (v >> 10) & 1;
            c.clear = (v % 41) == 0;
            c.run = (v % 17) != 0;
            c.external = (v % 19) == 0;
            c.lowpass = 200 + (v >> 3) % 15801;
            c.highpass = 10 + (v >> 5) % 1991;
            c.tone = ((int)((v >> 2) % 201) - 100) * .01f;
            c.filterType = (v >> 11) % 4;
            c.resonance = ((v >> 13) % 101) * .01f;
            c.saturation = ((v >> 15) % 3) ? 0.f : ((v >> 17) % 101) * .01f;
            c.width = ((v >> 6) % 151) * .01f;
            c.mix = ((v >> 12) % 3) ? 1.f : ((v >> 14) % 101) * .01f;
            c.bpm = 40 + (v >> 8) % 201;
            uint32_t a = ctl * 2246822519u, b = ctl * 3266489917u, d = ctl * 668265263u,
                     e = ctl * 374761393u;
            if (wildControls) {
                c.space = wild(a >> 7);
                c.reverbDecay = wild(b >> 7);
                c.damping = wild(d >> 7);
                c.wash = wild(e >> 7);
            } else {
                c.space = ((a >> 9) % 4 == 0) ? 0.f : ((a >> 12) % 101) * .01f;
                c.reverbDecay = ((b >> 9) % 101) * .01f;
                c.damping = ((d >> 9) % 101) * .01f;
                c.wash = ((e >> 9) % 3 == 0) ? 0.f : ((e >> 12) % 101) * .01f;
            }
        }
        float x = noise() * 20.f, y0 = noise() * 20.f;
        if (i % 997 == 0)
            x = (i & 1) ? nan : inf;
        if (i % 1499 == 0)
            y0 = -inf;
        dub::Stereo y =
            r.step(x, y0, i % (sr / 8) < 20 ? 5.f : 0.f, i % (sr * 3 + 7) < 2 ? 5.f : 0.f);
        finite = finite && std::isfinite(y.l) && std::isfinite(y.r);
        bounded = bounded && fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f;
        peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
        healthy = healthy && r.e.reverb.healthy();
        node = fmaxf(node, r.e.reverb.nodeMagnitude());
        onSamples += r.e.reverbOn();
        for (int k = 0; k < 8; ++k) {
            float m = r.e.delay.stateMagnitude(k);
            if (!(m <= state))
                state = std::isfinite(m) ? m : 1e30f;
        }
        if (i % sr == sr - 1) {
            float p = 0;
            r.lineRms(&p);
            lineOk = lineOk && p <= 5.0001f;
            subnormals += r.reverbSubnormals();
            const float *m = r.e.reverb.memoryBegin();
            for (uint32_t k = 0; k < r.e.reverb.memoryFloats(); ++k)
                finite = finite && std::isfinite(m[k]);
        }
    }
    std::printf("     %5d Hz, %4d s, %s%s: output peak %.3f V, tank node at most %.2f V, delay "
                "filter state %.1f V, reverb on %.0f %% of the time, denormal-range values %ld\n",
                sr, seconds, wildControls ? "controls incl. NaN/Inf/out of range" : "controls in range",
                strong ? ", strong Wash" : "", peak, node, state, 100.0 * onSamples / ((double)seconds * sr),
                subnormals);
    EXPECT(finite);
    EXPECT(bounded);
    EXPECT(healthy && node <= 40.f);
    EXPECT(state <= 60.f);
    EXPECT(lineOk);
    EXPECT(subnormals == 0);
    EXPECT(onSamples > 0);
    EXPECT(r.guardsIntact());
}
// Design, risks: "a non-finite tank node triggers flush and restart". Neither the input nor the
// controls can make the tank non-finite (see the stress tests), so this test damages the reverb
// memory from outside. Judged: the output stays finite and within 5 V, the delay line stays
// clean, and the reverb is clean and running again soon. Reported only: how much of the output
// is lost on the way (the check looks at one tank sample per block, so it can miss).
static void poisonTest() {
    begin("R12 recovery");
    const int sr = 48000, every = sr * 3 / 2;
    const float bad[3] = {std::numeric_limits<float>::quiet_NaN(),
                          std::numeric_limits<float>::infinity(),
                          -std::numeric_limits<float>::infinity()};
    RevRig r(sr, 2);
    auto &c = r.e.c;
    c.mix = 1;
    c.dub = .45f;
    c.feedback = .7f;
    c.space = .6f;
    c.wash = 1;
    c.reverbDecay = 1;
    rngState = 4711;
    bool finite = true, lineFinite = true, recovered = true, wasOn = false;
    long zeroed = 0, worstRecovery = 0, sincePoison = -1;
    int flushes = 0, bursts = 0, poisoned = 0;
    float normalPeak = 0, peakNow = 0;
    double before = 0, after = 0;
    for (long i = 0; i < 40L * sr; ++i) {
        // Every 1.5 s between 6 s and 30 s: one bad value somewhere in the reverb memory.
        if (i >= 6L * sr && i < 30L * sr && i % every == 0) {
            uint32_t at = (rnd() >> 4) % r.e.reverb.memoryFloats();
            r.rev[16 + at] = bad[(i / every) % 3];
            sincePoison = 0;
            ++poisoned;
            bursts += peakNow > 2.f * normalPeak;
            peakNow = 0;
        }
        float x = chordTone(i, sr);
        dub::Stereo y = r.step(x, x);
        finite = finite && std::isfinite(y.l) && std::isfinite(y.r) && fabsf(y.l) <= 5.f &&
                 fabsf(y.r) <= 5.f;
        float m = fmaxf(fabsf(y.l), fabsf(y.r));
        if (i >= 2L * sr && i < 6L * sr)
            normalPeak = fmaxf(normalPeak, m);
        if (i >= 6L * sr && i < 30L * sr + every)
            peakNow = fmaxf(peakNow, m);
        zeroed += i > sr && y.l == 0.f && y.r == 0.f; // samples lost at the output
        if (wasOn && !r.e.reverbOn())
            ++flushes;
        wasOn = r.e.reverbOn();
        if (sincePoison >= 0) {
            ++sincePoison;
            // Recovered: on, and no bad value left anywhere in the tank.
            if (sincePoison % 2400 == 0) {
                bool clean = r.e.reverbOn() && r.e.reverb.healthy();
                for (uint32_t k = 0; clean && k < r.e.reverb.memoryFloats(); ++k)
                    clean = std::isfinite(r.e.reverb.memoryBegin()[k]);
                if (clean) {
                    worstRecovery = sincePoison > worstRecovery ? sincePoison : worstRecovery;
                    sincePoison = -1;
                } else if (sincePoison > sr * 5 / 4)
                    recovered = false;
            }
        }
        if (i % sr == sr - 1) {
            float p = 0;
            r.lineRms(&p);
            lineFinite = lineFinite && p <= 5.0001f;
        }
        if (i >= 4L * sr && i < 6L * sr)
            before += (double)y.l * y.l;
        if (i >= 38L * sr)
            after += (double)y.l * y.l;
    }
    bursts += peakNow > 2.f * normalPeak;
    std::printf("     %d bad values (NaN, +Inf, -Inf) written into the reverb memory while it "
                "runs: %d flushes, tank clean and on again after at most %.0f ms; level before "
                "%.3f V and 8 s after the last one %.3f V RMS\n",
                poisoned, flushes, worstRecovery * 1000.0 / sr, std::sqrt(before / (2.0 * sr)),
                std::sqrt(after / (2.0 * sr)));
    std::printf("     REPORT on the way: %ld output samples lost (exact zero, in runs of up to one "
                "block), %d of %d cases with a burst above twice the normal peak of %.2f V. A "
                "non-finite or absurd tank value sets a sticky flag and is flushed at the next "
                "block\n",
                zeroed, bursts, poisoned, normalPeak);
    EXPECT(finite);
    EXPECT(lineFinite);
    EXPECT(recovered && sincePoison < 0);
    EXPECT(flushes >= poisoned / 2);
    EXPECT(after > .25 * before);
    EXPECT(r.e.reverbOn() && r.e.reverb.healthy() && r.guardsIntact());
    verdict("damaged tank memory: output finite and within 5 V, delay line clean, tank recovers");
}
static void randomStressTest(bool soak) {
    begin("R12");
    if (!soak) {
        for (int sr : {32000, 44100, 48000, 88200, 96000}) {
            stressTest(sr, 20, 1000 + sr, false, false);
            stressTest(sr, 10, 2000 + sr, false, true);
        }
        stressTest(48000, 20, 77, true, true);
        verdict("random controls and hot input with NaN/Inf at 32-96 kHz: finite, 5 V, bounded");
    } else {
        stressTest(48000, 1200, 5, false, false);
        stressTest(48000, 1200, 6, false, true);
        stressTest(32000, 1200, 7, false, true);
        stressTest(96000, 1200, 8, false, true);
        stressTest(48000, 1200, 9, true, true);
        verdict("20 minute soaks with random controls and NaN/Inf: finite, 5 V, bounded");
    }
}
// Feedback at maximum with everything else at maximum, input never stopping.
static void maximumSoak(int seconds) {
    begin("R7 soak");
    const int sr = 48000;
    for (int strong = 0; strong < 2; ++strong)
        for (int type = 0; type < 4; ++type)
            for (float feedback : {1.10f, .99f}) {
                RevRig r(sr, 2, strong != 0);
                auto &c = r.e.c;
                c.mix = 1;
                c.dub = 1;
                c.feedback = feedback;
                c.filterType = type;
                c.resonance = 1;
                c.space = 1;
                c.wash = 1;
                c.reverbDecay = 1;
                c.damping = 0;
                rngState = 77;
                bool ok = true, lineOk = true;
                float node = 0, peak = 0;
                double tail = 0, sumSquares = 0;
                long total = (long)seconds * sr;
                for (long i = 0; i < total + 20L * sr; ++i) {
                    float x = i < total ? chordTone(i, sr) * 2.f + noise() * 6.f : 0.f;
                    dub::Stereo y = r.step(x, -x * .7f);
                    ok = ok && std::isfinite(y.l) && std::isfinite(y.r) && fabsf(y.l) <= 5.f &&
                         fabsf(y.r) <= 5.f && r.e.reverb.healthy();
                    node = fmaxf(node, r.e.reverb.nodeMagnitude());
                    peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
                    if (i >= total + 14L * sr) {
                        tail += y.l + y.r;
                        sumSquares += (double)y.l * y.l + (double)y.r * y.r;
                    }
                    if (i % (10L * sr) == 0) {
                        float p = 0;
                        r.lineRms(&p);
                        lineOk = lineOk && p <= 5.0001f;
                    }
                }
                std::printf("     %s Wash law, Feedback %3.0f %%, %s, everything at maximum, %d s of "
                            "hot input: output peak %.3f V, tank node at most %.2f V; 14-20 s after "
                            "the input stops %.3f V RMS, DC %.1e V\n",
                            strong ? "strong" : "safe", feedback * 100, typeName[type], seconds, peak,
                            node, std::sqrt(sumSquares / (12.0 * sr)), tail / (12.0 * sr));
                EXPECT(ok && lineOk);
                EXPECT(node <= 40.f);
                EXPECT(std::fabs(tail / (12.0 * sr)) <= .01);
                EXPECT(r.guardsIntact());
            }
    verdict("bounded with Feedback, SPACE, Wash, Reverb decay and Resonance at maximum");
}

// ---------------------------------------------------------------------------------------------
// R13: host timing. An estimate only; the device reading decides.
static double timeEngine(const std::vector<float> &input, bool memory, float space, float wash,
                         double *sink) {
    const int sr = 48000;
    std::vector<float> mem((size_t)(4 + 6) * sr * 2 + 32, 0.f),
        rev(dub::PlateReverb::floatsNeeded((float)sr), 0.f);
    dub::Engine e;
    e.init(mem.data() + 16, 4u * sr, 6u * sr, (float)sr, memory ? rev.data() : nullptr);
    e.c.space = space;
    e.c.wash = wash;
    for (int i = 0; i < sr; ++i) { // warm up: reverb cleared and on
        if (i % 24 == 0)
            e.prepare();
        e.process({input[2 * i], input[2 * i + 1]});
    }
    auto t0 = std::chrono::steady_clock::now();
    double s = 0;
    size_t frames = input.size() / 2;
    for (size_t i = 0; i < frames; ++i) {
        if (i % 24 == 0)
            e.prepare();
        dub::Stereo y = e.process({input[2 * i], input[2 * i + 1]});
        s += y.l + y.r;
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}
static void cpuEstimate() {
    begin("R13");
    const int sr = 48000, seconds = 60;
    std::vector<float> input((size_t)sr * seconds * 2);
    for (int i = 0; i < sr * seconds; ++i) {
        input[2 * i] = chord(i, sr);
        input[2 * i + 1] = chord(i + 37, sr);
    }
    double sink = 0, none = 1e9, off = 1e9, on = 1e9, full = 1e9;
    for (int run = 0; run < 9; ++run) {
        none = std::fmin(none, timeEngine(input, false, 0, 0, &sink));
        off = std::fmin(off, timeEngine(input, true, 0, 0, &sink));
        on = std::fmin(on, timeEngine(input, true, .6f, .5f, &sink));
        full = std::fmin(full, timeEngine(input, true, 1.f, 1.f, &sink));
    }
    double ratio = on / none, ratioOff = off / none, ratioFull = full / none;
    // Scaling, as in step 2 (docs/design/step1-2.md 2.6): the engine without reverb reads
    // 16.3 % on the device (owner's reading of b3; 15 to 19 % have been seen), and extra host
    // time is taken to cost the same share of that on the device.
    const double device = 16.3;
    double points = (ratio - 1) * device, pointsFull = (ratioFull - 1) * device;
    std::printf("     60 s of chord at 48 kHz, best of 9 (input prepared beforehand): engine "
                "without reverb memory %.1f ms, reverb present but off %.1f ms (x %.3f), SPACE 60 "
                "/ Wash 50 %.1f ms (x %.3f), SPACE 100 / Wash 100 %.1f ms (x %.3f)\n",
                none, off, ratioOff, on, ratio, full, ratioFull);
    std::printf("     ESTIMATE for the device (%.1f %% without reverb x host ratio): reverb costs "
                "+%.1f points (%.1f %% in total); with 15 to 19 %% as the base +%.1f to +%.1f "
                "points. Design estimate: about 5 (4 to 7). (checksum %g)\n",
                device, points, device + points, (ratio - 1) * 15, (ratio - 1) * 19, sink);
    if (points > 6.0 && points <= 8.0)
        std::printf("     WARNING R13: predicted %.1f points is above the 6.0 target (fail line "
                    "8.0)\n",
                    points);
    EXPECT(points <= 8.0);
    EXPECT(pointsFull <= 8.0);
    EXPECT(ratioOff <= 1.05); // off costs nothing worth mentioning
    EXPECT(device + points <= 35.0);
    verdict(points <= 6.0 ? "host estimate: reverb within 6.0 points on the device (estimate, not "
                            "a measurement)"
                          : "host estimate above the 6.0 point target (estimate, not a "
                            "measurement)");
}

// ---------------------------------------------------------------------------------------------
// R14: Clear, mono, L = -R.
static void clearMonoTest() {
    begin("R14");
    const int sr = 48000;
    // No stale tail: whatever was in the tank before an off/on cycle or a Clear is gone after.
    for (int scenario = 0; scenario < 3; ++scenario) {
        // 0: SPACE 60 -> 0, wait until off, -> 60. 1: Clear while on. 2: SPACE back to 60 in
        // the very block in which the flush has started.
        RevRig r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 0; // only the reverb is heard after the input stops
        c.drift = 0;
        c.repeat = 0;
        c.space = .6f;
        c.reverbDecay = 1;
        double sum = 0;
        for (long i = 0; i < 6L * sr; ++i) {
            float x = i < 4L * sr ? chordTone(i, sr) * 2.f : 0.f;
            dub::Stereo y = r.step(x, x);
            if (i >= 5L * sr)
                sum += (double)y.l * y.l + (double)y.r * y.r;
        }
        double before = std::sqrt(sum / (2.0 * sr)); // level of the tail before
        EXPECT(before > .02);
        EXPECT(r.e.reverbOn());
        // Trigger. "up" is the moment SPACE comes back (scenarios 0 and 2) or the moment the
        // reverb is back on after the Clear (scenario 1).
        long up = -1;
        bool sawOff = false, raised = false;
        float early = 0, later = 0, fade = 0;
        if (scenario == 1)
            c.clear = true;
        else
            c.space = 0;
        for (long i = 0; i < 7L * sr; ++i) {
            if (r.n % 24 == 0 && i > 0) {
                c.clear = false;
                // Scenario 2 raises SPACE as soon as the flush has begun; if the reverb never
                // leaves the on state, after one second anyway (and the test says so).
                if (!raised && ((scenario == 0 && i >= 2L * sr) ||
                                (scenario == 2 && (sawOff || i >= sr)))) {
                    c.space = .6f;
                    raised = true;
                    up = i;
                }
            }
            dub::Stereo y = r.step(0, 0);
            float m = fmaxf(fabsf(y.l), fabsf(y.r));
            if (up < 0 && !r.e.reverbOn())
                sawOff = true;
            if (scenario == 1 && up < 0 && sawOff && r.e.reverbOn())
                up = i;
            if (up < 0) {
                if (sawOff)
                    fade = fmaxf(fade, m); // flushing or off: silence
            } else if (i - up < sr / 200)
                early = fmaxf(early, m);
            else
                later = fmaxf(later, m);
        }
        std::printf("     %s: tail before %.3f V RMS; reverb left the on state: %s; first 5 ms "
                    "after coming back %.2e V peak (%.0f dB), following seconds %.2e V (%.0f dB); "
                    "while flushing %.2e V\n",
                    scenario == 0 ? "SPACE 60 -> 0 (2 s) -> 60"
                                  : (scenario == 1 ? "Clear with the reverb on"
                                                   : "SPACE 60 -> 0 -> 60 during the flush"),
                    before, sawOff ? "yes" : "NO", early, dB(early / before), later,
                    dB(later / before), fade);
        EXPECT(sawOff);
        EXPECT(up >= 0);
        EXPECT(early <= 1e-3 * before);
        EXPECT(later <= 1e-3 * before);
        EXPECT(fade <= 1e-3 * before);
        EXPECT(r.guardsIntact());
    }
    { // Wash alone (SPACE never above 0): the reverb switches off again when Wash returns to 0.
        RevRig r(sr, 2);
        auto &c = r.e.c;
        c.wash = 1;
        for (long i = 0; i < 3L * sr; ++i)
            r.step(chordTone(i, sr), chordTone(i, sr));
        bool wasOn = r.e.reverbOn();
        c.wash = 0;
        long offAfter = -1;
        for (long i = 0; i < 3L * sr; ++i) {
            r.step(chordTone(i, sr), chordTone(i, sr));
            if (offAfter < 0 && !r.e.reverbOn())
                offAfter = i;
        }
        // Off, not only flushing: raising SPACE now starts the reverb at once.
        c.space = .5f;
        r.step(0, 0);
        bool restarts = r.e.reverbOn();
        std::printf("     Wash 100 -> 0 with SPACE 0: reverb leaves the on state after %.0f ms, "
                    "starts at once when SPACE is raised: %s\n",
                    offAfter * 1000.0 / sr, restarts ? "yes" : "no");
        EXPECT(wasOn && offAfter >= 0 && offAfter < sr);
        EXPECT(restarts);
    }
    { // Stereo width 0: the reverb return is mono too.
        RevRig r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = .45f;
        c.space = 1;
        c.wash = .5f;
        c.width = 0;
        float diff = 0, level = 0, wide = 0;
        for (long i = 0; i < 8L * sr; ++i) {
            if (i == 5L * sr)
                c.width = 1;
            dub::Stereo y = r.step(chordTone(i, sr), chordTone(i + 301, sr) * .5f);
            if (i >= 2L * sr && i < 5L * sr) {
                diff = fmaxf(diff, fabsf(y.l - y.r));
                level = fmaxf(level, fabsf(y.l));
            }
            if (i >= 6L * sr)
                wide = fmaxf(wide, fabsf(y.l - y.r));
        }
        std::printf("     Stereo width 0, SPACE 100: largest L-R difference %.2e V at %.2f V "
                    "signal; with width 100 %.2f V\n",
                    diff, level, wide);
        EXPECT(level > .2f);
        // Not exactly 0: the MIX smoother stops 3e-5 short of 1 (as in 0.1.1), so that much of
        // the stereo dry input is left.
        EXPECT(diff <= 1e-4f);
        EXPECT(wide > .05f); // and the reverb really is stereo otherwise
    }
    { // L = -R: the reverb send is the mono sum, so the reverb hears nothing. Stays stable.
        RevRig r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = .45f;
        c.space = 1;
        c.wash = 1;
        c.feedback = .9f;
        float node = 0, sum = 0, level = 0;
        bool finite = true;
        for (long i = 0; i < 8L * sr; ++i) {
            float x = chordTone(i, sr);
            dub::Stereo y = r.step(x, -x);
            finite = finite && std::isfinite(y.l) && std::isfinite(y.r);
            node = fmaxf(node, r.e.reverb.nodeMagnitude());
            sum = fmaxf(sum, fabsf(y.l + y.r));
            level = fmaxf(level, fabsf(y.l));
        }
        std::printf("     input L = -R, SPACE 100, Wash 100: tank node at most %.2e V, output "
                    "L+R at most %.2e V at %.2f V signal (the reverb send is mono: nothing to "
                    "reverberate)\n",
                    node, sum, level);
        EXPECT(finite && r.e.reverbOn());
        EXPECT(level > .1f);
        EXPECT(node <= 1e-4f);
        EXPECT(sum <= 1e-4f);
    }
    verdict("Clear and off/on leave no stale tail; width 0 is mono; L = -R is stable and dry");
}

// ---------------------------------------------------------------------------------------------
// Findings of the independent review (2026-11-25), each failing before its fix.
static void reviewFindingsTest(bool soak) {
    begin("review 1");
    // No value in the denormal range at larger blocks and tiny SPACE, idle and while SPACE is
    // toggled with Wash holding the tank on.
    for (int block : {24, 28, 32, 64, 128}) {
        for (int scenario = 0; scenario < 2; ++scenario) {
            const int sr = 48000;
            uint32_t lf = 2u * sr, df = 6u * sr, rf = dub::PlateReverb::floatsNeeded((float)sr);
            std::vector<float> mem(2 * (size_t)(lf + df) + rf, 0.f);
            dub::Engine e;
            e.init(mem.data(), lf, df, (float)sr, mem.data() + 2 * (size_t)(lf + df));
            e.c.repeat = 0;
            e.c.mix = 1;
            e.c.space = scenario ? .6f : .01f;
            e.c.wash = scenario ? .5f : 0;
            e.c.reverbDecay = 0;
            long bad = 0, seconds = soak ? 180 : 40;
            for (long i = 0; i < seconds * sr; ++i) {
                if (i % block == 0) {
                    if (scenario)
                        e.c.space = (i / (sr / 2)) % 2 ? 0.f : .6f;
                    e.prepare();
                    for (int k = 0; k < dub::PlateReverb::kStates; ++k)
                        if (k != 10 && k != 11)
                            bad += subnormal(e.reverb.state(k));
                }
                float x = i < 4L * sr ? chord((int)i, sr) : 0.f;
                dub::Stereo y = e.process({x, x});
                bad += subnormal(y.l) + subnormal(y.r);
            }
            std::printf("     %3d-frame blocks, %s, %ld s: values in the denormal range %ld\n",
                        block, scenario ? "SPACE toggled 0/60, Wash 50" : "SPACE 1 %, idle",
                        seconds, bad);
            EXPECT(bad == 0);
        }
    }
    verdict("no denormals at 24 to 128 frame blocks, at SPACE 1 % and while SPACE is toggled");
    begin("review 2");
    // A legal 5 V square at the longest decay must not trip the flush (it reaches about 40 V
    // inside the tank; the trip used to sit at 40 V and dropped the tail every 30 s).
    for (double hz : {654.82, 588.02, 457.17}) {
        const int sr = 48000;
        Plate p(sr, 1.f, 0.f);
        bool healthy = true;
        float node = 0;
        for (long i = 0; i < 60L * sr; ++i) {
            p.step(std::fmod(i * hz / sr, 1.0) < .5 ? 5.f : -5.f);
            healthy = healthy && p.r.healthy();
            node = fmaxf(node, p.r.nodeMagnitude());
        }
        std::printf("     5 V square at %.2f Hz, Reverb decay 100, 60 s: tank node peak %.1f V, "
                    "%s\n",
                    hz, node, healthy ? "never flushed" : "FLUSHED");
        EXPECT(healthy);
        EXPECT(node <= 60.f);
    }
    verdict("a 5 V square at the longest decay does not trip the tank flush");
    begin("review 3");
    // Odd sample rates: the interpolated read used to extrapolate wildly when its position
    // rounded up to the buffer length (spikes of 85 to 266 V within 30 minutes).
    for (int sr : {28000, 37000, 56000, 75000}) {
        Plate p(sr, .6f, 0.f);
        float peak = 0;
        bool healthy = true;
        long seconds = soak ? 1800 : 240;
        for (long i = 0; i < seconds * sr; ++i) {
            dub::Stereo y = p.step((float)std::sin(2 * kPi * 220.0 * (double)(i % sr) / sr));
            peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
            healthy = healthy && p.r.healthy() && std::isfinite(y.l) && std::isfinite(y.r);
        }
        std::printf("     %d Hz, 1 V sine for %ld s: reverb output peak %.2f V, %s\n", sr, seconds,
                    peak, healthy ? "healthy" : "BROKEN");
        EXPECT(healthy);
        EXPECT(peak <= 5.f);
    }
    verdict("odd sample rates: the modulated read never extrapolates");
}
int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    if (argc > 2 && std::strcmp(argv[2], "--cpu") == 0) { // --soak --cpu: only the timing
        cpuEstimate();
        return failures ? 1 : 0;
    }
    if (soak) {
        washGainTest(true);
        closedLoopTest(true);
        noSelfOscillationTest(true);
        jumpingSilenceTest(true);
        maximumSoak(300);
        randomStressTest(true);
        reviewFindingsTest(true);
        cpuEstimate();
    } else {
        bypassExactTest();
        rt60Test();
        darknessTest();
        levelTest();
        densityTest();
        boundsTest();
        washGainTest(false);
        closedLoopTest(false);
        noSelfOscillationTest(false);
        holdUntouchedTest();
        washLawTest();
        jumpingSilenceTest(false);
        zeroTailTest();
        clickTest();
        sampleRateTest();
        randomStressTest(false);
        poisonTest();
        maximumSoak(20);
        clearMonoTest();
        reviewFindingsTest(false);
    }
    if (failures) {
        std::printf("FAILED step 3%s: %d of %ld expectations\n", soak ? " soak" : "", failures,
                    checks);
        return 1;
    }
    std::printf("ALL PASS step 3%s: %ld expectations\n", soak ? " soak" : "", checks);
    return 0;
}
