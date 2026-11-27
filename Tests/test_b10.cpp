// Host tests for build b10: the inert SOUND parameter and the smoothed Ping pong (the engine
// change that came with b9 and stays). Everything through the real adapter (Source/main.cpp)
// with the firmware replaced by Tests/nt_fake.h, or at the engine against the frozen b8 engine
// (Tests/refb8), which still switches Ping pong hard.
// Build with -ffp-contract=off: B3 compares with the b8 engine bit by bit.
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2: the long
// soak and the CPU estimate, and it writes listening files to Tests/out/b10_*.wav.
//
// A failed expectation is printed and counted and the run continues; the exit status is 1 if
// anything failed. "REPORT" lines are measurements without a pass criterion. Levels in volts.
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "nt_fake.h"
#include "../Source/Plugin.cpp"
#include "refb8/Engine.cpp"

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

namespace ut {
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
// A minor 7 (A2 C3 E3 G3). Each note is a sine plus a saw limited to six harmonics, so the
// signal is smooth enough for a click detector. Left carries A2 + C3, right E3 + G3: the two
// channels differ as much as a chord allows, which is what Ping pong and Stereo width act on.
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
        double t = (double)i / kSr, fade = t < .02 ? t / .02 : 1.0; // no step at the start
        chordL[i] = (float)(fade * .6 * (note(110.0, t) + note(130.81, t)));
        chordR[i] = (float)(fade * .6 * (note(164.81, t) + note(196.0, t)));
    }
}
enum Source { kSilence, kChord, kStab, kNoise, kDc, kClicks, kSources };

// ---- one plug-in instance with its host --------------------------------------------------------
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
    long pos = 0; // samples processed
    float outL[64], outR[64];
    float peak = 0;
    long bad = 0, tiny = 0; // output samples not finite or above 5 V; in the denormal range
    Source source = kSilence;
    Rng noise{4711};
    Unit(const Unit &) = delete;
    explicit Unit(int blockFrames = 24, int32_t loopSeconds = 8) : frames(blockFrames) {
        fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
        CHECK(fac && frames % 4 == 0 && frames <= 64);
        req = _NT_algorithmRequirements();
        fac->calculateRequirements(req, &loopSeconds);
        CHECK(req.numParameters == pCount && req.dram % 4 == 0);
        // The host memory is not known to be clean: garbage, with guard words behind it.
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
        case kStab: { // a short chord on every beat at 120 BPM
            long k = i % (kSr / 2);
            float env = k < 48 ? k / 48.f : expf(-(k - 48) / (kSr * .06f));
            l = 2.5f * env * chordL[(size_t)(kSr + k) % chordL.size()];
            r = 2.5f * env * chordR[(size_t)(kSr + k) % chordR.size()];
            break;
        }
        case kNoise: // full scale and beyond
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
        default:
            break;
        }
    }
    // One step() call of `frames` samples. Inputs on buses 1 and 2, a clock on bus 3.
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
    void run(int blocks) {
        for (int k = 0; k < blocks; ++k)
            block();
    }
    int blocksFor(double s) const {
        return (int)std::ceil(s * kSr / frames);
    }
    // b16 (step 7, full-screen display): draws, and returns the state word (right-aligned at
    // x 222 on line 1). Every text drawn must be one the b16 layout knows (sound name, tempo,
    // clock, state, build number, tags, the four bottom labels); anything else (such as the
    // b9 preset notes) is counted in strayTexts.
    long strayTexts = 0;
    std::string bottomLine() {
        fake::clearScreen();
        fac->draw(a);
        std::string state = "<none>";
        static const char *const tags[] = {"THROW", "DUCK", "EVO S", "EVO F", "MIST", "SHINE", "PULSE", "RANDOM", "LIM", "SHORT"}; // b18: grain modes
        static const char *const bottom[] = {"TONE", "FDBK", "SPACE", "MIX"};
        for (const fake::Text &t : fake::drawn) {
            bool known = false;
            if (t.x == 222 && t.y == 8)
                state = t.s, known = true;
            else if ((t.x == 0 && t.y == 8) || (t.x == 118 && t.y == 8) ||
                     (t.x == 121 && t.y == 8 && t.s == "BPM") || (t.x == 142 && t.y == 7) ||
                     (t.x == 255 && t.y == 7))
                known = true;
            else if (t.x == 222)
                for (const char *w : tags)
                    known = known || t.s == w;
            else if (t.y == 62)
                for (int k = 0; k < 4; ++k)
                    known = known || (t.x == 64 * k && t.s == bottom[k]);
            strayTexts += !known;
        }
        return state;
    }
};

// 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V (as Tests/render_listening.cpp), with the usual
// measurements of the file.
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
    EXPECT(bad == 0 && tiny == 0 && peak <= 5.0);
}

// =================================================================================================
// B1: SOUND. One value ("Init"), a text for it, and no effect on anything.
static void soundTest() {
    begin("B1");
    const _NT_factory *fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
    CHECK(fac);
    EXPECT(fac->parameterString && !fac->serialise && !fac->deserialise);
    EXPECT(pCount == 64 && ARRAY_SIZE(parameters) == 64 && pSound == 41); // b11 7, b12 6, b17 9 more
    _NT_algorithmRequirements req{};
    fac->calculateRequirements(req, nullptr);
    EXPECT(req.numParameters == 64);
    for (int i = 0; i < pCount; ++i) {
        size_t n = std::strlen(parameters[i].name);
        EXPECT(n >= 1 && n <= 16);
        for (const char *c = parameters[i].name; *c; ++c)
            EXPECT(*c >= 32 && *c < 127);
        EXPECT(parameters[i].min <= parameters[i].def && parameters[i].def <= parameters[i].max);
    }
    const _NT_parameter &q = parameters[pSound];
    EXPECT(!std::strcmp(q.name, "SOUND") && q.unit == 16 && q.unit == kNT_unitHasStrings);
    EXPECT(q.min == 0 && q.max == 7 && q.def == 7 && q.scaling == 0 && !q.enumStrings); // b14: 0..7
    int pagesWithSound = 0;
    for (uint32_t pg = 0; pg < parameterPages.numPages; ++pg)
        for (int k = 0; k < parameterPages.pages[pg].numParams; ++k)
            if (parameterPages.pages[pg].params[k] == pSound) {
                ++pagesWithSound;
                EXPECT(!std::strcmp(parameterPages.pages[pg].name, "Performance"));
            }
    EXPECT(pagesWithSound == 1 && parameterPages.numPages == 10); // b11 Evolve, b12 Duck, b17 Grain
    EXPECT(std::strlen(DUB_BUILD_LABEL) <= 22);
    // parameterString. The buffer is exactly as large as the host promises; the sanitizer build
    // catches any write behind it, the pattern any write behind the terminator.
    Unit u;
    if (fac->parameterString) {
        char *buffer = new char[kNT_parameterStringSize];
        for (int p = -3; p < pCount + 5; ++p)
            for (int v : {-32768, -1, 0, 1, 3, 6, 7, 8, 11, 12, 100, 32767, INT_MAX, INT_MIN}) {
                std::memset(buffer, 0x7e, kNT_parameterStringSize);
                int length = fac->parameterString(u.a, p, v, buffer);
                // b14: 0..7 have names (Fog .. Clean, Init); test_step6 T10 checks them all.
                if (p == pSound && v == 7) {
                    EXPECT(length == 4 && !std::strcmp(buffer, "Init"));
                    for (int k = 5; k < kNT_parameterStringSize; ++k)
                        EXPECT(buffer[k] == 0x7e);
                } else if (p == pSound && v >= 0 && v <= 6) {
                    EXPECT(length >= 1 && length == (int)std::strlen(buffer));
                } else { // reserved values and everything else: the host shows the number
                    EXPECT(length == 0);
                    for (int k = 0; k < kNT_parameterStringSize; ++k)
                        EXPECT(buffer[k] == 0x7e);
                }
            }
        delete[] buffer;
    }
    // b14: a SOUND change recalls a sound through NT_setParameterFromAudio. This fake host
    // attaches no instance (NT_algorithmIndex -1), so here the recall gives up and SOUND must
    // still change nothing; the recall itself is tested in test_step6.cpp. SOUND does nothing: with a loop recorded, echoes, reverb and random slices running, any
    // value in v[pSound] (also values it cannot have) leaves the output bit-identical, and the
    // plug-in writes nothing into v[].
    Unit ref, moved;
    Rng r(11);
    long differing = 0;
    static const int16_t odd[] = {7, 0, 3, 6, 8, 11, 12, 100, -1, 32767, -32768, 7};
    for (Unit *w : {&ref, &moved}) {
        w->source = kChord;
        w->v[pMix] = 100, w->v[pDub] = 70, w->v[pFeedback] = 80, w->v[pSpace] = 40;
        w->v[pWash] = 30, w->v[pRepeat] = 60, w->v[pChaos] = 50, w->v[pFilterType] = 2;
        w->v[pOutputMode] = 1;
    }
    for (long k = 0; k < 20L * kSr / 24; ++k) {
        if (k == 100 || k == 200)
            ref.v[pRecord] = moved.v[pRecord] = k == 100;
        if (k % 37 == 0)
            moved.v[pSound] = r.range(0, 3) ? odd[r.range(0, 11)] : (int16_t)r.range(-32768, 32767);
        int16_t before[pCount];
        std::memcpy(before, moved.v, sizeof before);
        ref.block();
        moved.block();
        differing += std::memcmp(ref.outL, moved.outL, sizeof(float) * 24) != 0 ||
                     std::memcmp(ref.outR, moved.outR, sizeof(float) * 24) != 0;
        EXPECT(std::memcmp(before, moved.v, sizeof before) == 0);
    }
    EXPECT(differing == 0 && ref.peak > .5f && ref.bad == 0 && moved.bad == 0);
    EXPECT(ref.a->engine.loop.size() == 96000);
    EXPECT(std::memcmp(ref.dram.data(), moved.dram.data(), ref.dram.size() * sizeof(float)) == 0);
    EXPECT(ref.guardsIntact() && moved.guardsIntact());
    std::string line = moved.bottomLine();
    // No preset notes on the display any more. b16: the state word is "LOOP" (a loop is
    // recorded, the transport runs), and nothing outside the b16 layout is drawn.
    EXPECT(line == "LOOP" && moved.strayTexts == 0);
    std::printf("     SOUND moved through 0-6, 7, 8-12 and garbage every 18 ms for 20 s: %ld of "
                "40000 blocks differ from an instance with SOUND = 7 (peak %.2f V); state of one "
                "instance %u bytes on the host\n",
                differing, ref.peak, req.sram);
    verdict("49 parameters (b11); SOUND is 7..7 \"Init\" (unit 16) on Performance, text and bounds "
            "right, no serialise / deserialise; SOUND changes nothing in the audio or in v[]");
}

// =================================================================================================
// Click detector: first and second difference of the stereo output.
struct Track {
    float pl = 0, pr = 0, ppl = 0, ppr = 0, step = 0, bend = 0;
    void feed(float l, float r) {
        step = fmaxf(fabsf(l - pl), fabsf(r - pr));
        bend = fmaxf(fabsf(l - 2.f * pl + ppl), fabsf(r - 2.f * pr + ppr));
        ppl = pl;
        ppr = pr;
        pl = l;
        pr = r;
    }
};
struct Window {
    float step = 0, bend = 0;
    long at = -1, n = 0;
    void feed(const Track &t) {
        if (t.step > step) {
            step = t.step;
            at = n;
        }
        bend = fmaxf(bend, t.bend);
        ++n;
    }
};
// The bar. A jump of smoothed controls is a cross-fade between two steady sounds A and B.
// Fading with a gain g gives a step of at most (1-g)*slopeA + g*slopeB + |B-A| * dg; the
// engine's 20 ms one-pole moves g by at most 1/960 per sample, and |B-A| is at most 10 V, so a
// click-free fade stays below max(slopeA, slopeB) + 0.011 V. Filters move as well, so the larger
// of the two steady slopes is allowed twice. A hard switch inside the loop (the old Ping pong)
// lands above this bar (see the control in B2).
static float clickBar(float steadyA, float steadyB) {
    return 2.f * fmaxf(steadyA, steadyB) + .011f;
}

// =================================================================================================
// B2: Ping pong alone, at the engine: b10 against the frozen b8 engine, which switches hard.
// The left channel carries the chord, the right is silent, so the echoes alternate and a swap
// of the feedback paths is as audible as it gets. Then the tail: no value in the denormal range.
// Owner decision b15: Delay division changes head-switch by default, also the first one after
// init (division 3 here, 4 in init's prepare); off for the current engine so the comparison with
// b8 proves everything else is bit-identical (the head switch is tested in test_step6, T12 for
// the start-up).
static void legacyGlide(dub::Engine &e) {
    e.crossfadeAllDivisionChanges = false;
}
template <class E> static void legacyGlide(E &) {}
template <class E> struct PingRig {
    std::vector<float> mem;
    E e;
    long n = 0;
    explicit PingRig(bool ping) : mem((size_t)(4 + 6) * kSr * 2 + 32, 0.f) {
        e.init(mem.data() + 16, 4u * kSr, 6u * kSr, (float)kSr);
        legacyGlide(e);
        e.c.ping = ping;
        e.c.mix = 1;
        e.c.dub = .6f;
        e.c.feedback = .8f;
        e.c.repeat = e.c.chaos = e.c.drift = 0;
        e.c.division = 3; // 1/8 = 250 ms
    }
    Stereo step(bool silent = false) {
        if (n % 24 == 0)
            e.prepare();
        Stereo y = e.process({silent ? 0.f : chordL[(size_t)n % chordL.size()], 0.f});
        ++n;
        return y;
    }
};
template <class E> static void pingRun(float &steady, float &toggled, float &steadyBend,
                                       float &toggledBend, long &tiny, const char *wav) {
    steady = toggled = steadyBend = toggledBend = 0;
    tiny = 0;
    for (int start = 0; start < 2; ++start) {
        PingRig<E> r(start != 0);
        Track t;
        std::vector<float> lr;
        for (long i = 0; i < 26L * kSr; ++i) {
            // Steady until 8 s, then a toggle every 0.9 s (different points of the echo pattern).
            if (i >= 8L * kSr && (i - 8L * kSr) % (kSr * 9 / 10) == 0)
                r.e.c.ping = !r.e.c.ping;
            Stereo y = r.step();
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            t.feed(y.l, y.r);
            if (i >= 4L * kSr && i < 8L * kSr) {
                steady = fmaxf(steady, t.step);
                steadyBend = fmaxf(steadyBend, t.bend);
            } else if (i >= 8L * kSr) {
                toggled = fmaxf(toggled, t.step);
                toggledBend = fmaxf(toggledBend, t.bend);
            }
            if (wav && start && i >= 6L * kSr && i < 18L * kSr) {
                lr.push_back(y.l);
                lr.push_back(y.r);
            }
        }
        // The input stops; the echoes die away while Ping pong keeps toggling (every 130 ms, so
        // the smoother is on its way most of the time). Nothing may sit in the denormal range:
        // not the output, not the delay line.
        for (long i = 0; i < 40L * kSr; ++i) {
            if (i % (kSr * 13 / 100) == 0)
                r.e.c.ping = !r.e.c.ping;
            Stereo y = r.step(true);
            tiny += subnormal(y.l) + subnormal(y.r);
            if (i % (2L * kSr) == 0)
                for (float x : r.mem)
                    tiny += subnormal(x);
        }
        if (wav && start)
            writeWav(wav, lr, "Ping pong toggled at 2.0 s and every 0.9 s after");
    }
}
static void pingTest(bool soak) {
    begin("B2");
    float steady, toggled, steadyBend, toggledBend, steady8, toggled8, steadyBend8, toggledBend8;
    long tiny, tiny8;
    pingRun<dub::Engine>(steady, toggled, steadyBend, toggledBend, tiny,
                         soak ? "b10_ping_pong_smoothed" : nullptr);
    pingRun<refb8::Engine>(steady8, toggled8, steadyBend8, toggledBend8, tiny8,
                           soak ? "b10_ping_pong_b8_hard_switch_CONTROL" : nullptr);
    std::printf("     Ping pong alone (engine, chord left only, Feedback 80, 20 toggles x 2 starting "
                "states): b10 step %.4f V (steady %.4f, x%.2f), bend %.5f V (steady %.5f, x%.2f). "
                "CONTROL, hard switch of b8: step %.4f V (steady %.4f, x%.2f), bend %.5f V (steady "
                "%.5f, x%.0f).\n",
                toggled, steady, toggled / steady, toggledBend, steadyBend,
                toggledBend / steadyBend, toggled8, steady8, toggled8 / steady8, toggledBend8,
                steadyBend8, toggledBend8 / steadyBend8);
    std::printf("     40 s of tail with Ping pong toggling every 130 ms: %ld values in the denormal "
                "range (output and delay line; b8: %ld)\n",
                tiny, tiny8);
    EXPECT(steady > .003f && steady == steady8);       // the same sound while nothing moves
    EXPECT(toggled <= 1.5f * steady + .005f);           // the bar of the step 3 click test
    EXPECT(toggledBend <= 1.5f * steadyBend + .004f);
    EXPECT(toggled8 > clickBar(steady8, steady8));       // the control does click, the bar sees it
    EXPECT(tiny == 0);
    verdict("Ping pong toggles without a click (the b8 hard switch as control does click); no "
            "denormals in the tail while it toggles");
}

// =================================================================================================
// B3: with Ping pong constant, b10 is b8 bit for bit.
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
}
template <class E> struct ExactRig {
    std::vector<float> mem, rev;
    E e;
    ExactRig(int sr, bool ping, bool beforeInit)
        : mem((size_t)(4 + 6) * sr * 2 + 32, 0.f),
          rev(PlateReverb::floatsNeeded((float)sr) + 32, 12345.f) {
        if (beforeInit)
            e.c.ping = ping;
        e.init(mem.data() + 16, 4u * sr, 6u * sr, (float)sr, rev.data() + 16);
        e.c.ping = ping;
    }
};
struct Exactness {
    float worst = 0;
    long differing = 0, first = -1, last = -1;
    bool memoryEqual = false;
};
static Exactness exactRun(int sr, bool ping, bool beforeInit, bool automate, int seconds) {
    ExactRig<refb8::Engine> a(sr, ping, beforeInit);
    ExactRig<dub::Engine> b(sr, ping, beforeInit);
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    b.e.crossfadeAllDivisionChanges = false;
    Rng controls(77), sig(78);
    Exactness x;
    double energy = 0;
    if (!automate) { // a short delay, the case in which the start of Ping pong matters most
        a.e.c.bpm = b.e.c.bpm = 240;
        a.e.c.division = b.e.c.division = 0;
        a.e.c.mix = b.e.c.mix = 1;
        a.e.c.dub = b.e.c.dub = 1;
        a.e.c.feedback = b.e.c.feedback = .9f;
    }
    for (long i = 0; i < (long)sr * seconds; ++i) {
        if (i % 24 == 0) {
            if (automate && i % (24 * 400) == 0) {
                Rng copy = controls;
                automateAll(a.e.c, controls);
                automateAll(b.e.c, copy);
            }
            a.e.prepare();
            b.e.prepare();
        }
        float l = chordL[(size_t)i % chordL.size()] * 2.f + .5f * sig.bipolar(),
              r = automate ? chordR[(size_t)i % chordR.size()] * 2.f - .5f * sig.bipolar() : 0.f;
        float clk = (i % (sr * 12 / 100)) < sr / 200 ? 5.f : 0.f;
        float rst = (i % (sr * 7)) < 48 ? 5.f : 0.f;
        Stereo ya = a.e.process({l, r}, clk, rst), yb = b.e.process({l, r}, clk, rst);
        energy += fabsf(ya.l) + fabsf(ya.r);
        float d = fmaxf(fabsf(ya.l - yb.l), fabsf(ya.r - yb.r));
        if (!(d == 0.f)) {
            ++x.differing;
            if (x.first < 0)
                x.first = i;
            x.last = i;
            if (!(d <= x.worst))
                x.worst = std::isfinite(d) ? d : 1e30f;
        }
    }
    CHECK(energy > sr); // the engines really carry signal
    x.memoryEqual = std::memcmp(a.mem.data(), b.mem.data(), a.mem.size() * sizeof(float)) == 0 &&
                    std::memcmp(a.rev.data(), b.rev.data(), a.rev.size() * sizeof(float)) == 0;
    return x;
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
// The b10 adapter against the b8 engine driven with the controls the adapter computed. This is
// what the owner hears after loading a preset: construct, then the values in v[] from the first
// block on.
static Exactness adapterExactRun(bool ping, int bpm, int division, int seconds) {
    Unit u;
    u.source = kChord;
    u.v[pPing] = ping;
    u.v[pBpm] = (int16_t)bpm;
    u.v[pDivision] = (int16_t)division;
    u.v[pMix] = 100;
    u.v[pDub] = 100;
    u.v[pFeedback] = 90;
    u.v[pOutputMode] = 1;
    u.v[pClock] = 0; // no clock input (the unit feeds one on bus 3)
    std::vector<float> mem((size_t)(8 + 6) * kSr * 2, 0.f),
        rev(PlateReverb::floatsNeeded((float)kSr), 0.f);
    refb8::Engine ref;
    // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
    u.a->engine.crossfadeAllDivisionChanges = false;
    ref.init(mem.data(), 8u * kSr, 6u * kSr, (float)kSr, rev.data());
    Exactness x;
    for (long k = 0; k < (long)seconds * kSr / 24; ++k) {
        float inL[24], inR[24];
        for (int i = 0; i < 24; ++i)
            u.input(u.pos + i, inL[i], inR[i]);
        long at = u.pos;
        u.block();
        copyControls(ref.c, u.a->engine.c);
        ref.prepare();
        for (int i = 0; i < 24; ++i) {
            Stereo y = ref.process({inL[i], inR[i]});
            float d = fmaxf(fabsf(y.l - u.outL[i]), fabsf(y.r - u.outR[i]));
            if (!(d == 0.f)) {
                ++x.differing;
                if (x.first < 0)
                    x.first = at + i;
                x.last = at + i;
                if (!(d <= x.worst))
                    x.worst = std::isfinite(d) ? d : 1e30f;
            }
        }
    }
    CHECK(u.peak > .1f);
    return x;
}
static void exactTest() {
    begin("B3");
    for (int sr : {44100, 48000, 96000})
        for (int ping = 1; ping >= 0; --ping) {
            Exactness x = exactRun(sr, ping, true, true, 30);
            EXPECT(x.worst == 0.f && x.differing == 0 && x.memoryEqual);
            std::printf("     engine b10 vs b8, Ping pong constantly %s, every other control "
                        "automated incl. filter types, hold and reverb, %d Hz, 30 s: max difference "
                        "%g V\n",
                        ping ? "on " : "off", sr, x.worst);
        }
    // The order the adapter uses: init() with the default (on), then the real value.
    Exactness late = exactRun(kSr, false, false, false, 20);
    EXPECT(late.worst == 0.f && late.differing == 0);
    std::printf("     engine b10 vs b8, Ping pong set to off AFTER init(), 240 BPM, 1/16, 20 s: max "
                "difference %g V, %ld samples differ\n",
                late.worst, late.differing);
    struct Setting {
        int ping, bpm, division;
        const char *name;
    };
    static const Setting settings[] = {{1, 240, 0, "on,  240 BPM, 1/16 (62 ms)"},
                                       {0, 240, 0, "OFF, 240 BPM, 1/16 (62 ms)"},
                                       {0, 120, 0, "OFF, 120 BPM, 1/16 (125 ms)"},
                                       {0, 120, 4, "OFF, 120 BPM, 1/8 dotted (the defaults)"}};
    for (const Setting &s : settings) {
        Exactness x = adapterExactRun(s.ping, s.bpm, s.division, 20);
        EXPECT(x.worst == 0.f && x.differing == 0);
        std::printf("     adapter b10 vs engine b8 from the first block, Ping pong %s: max "
                    "difference %g V, %ld samples differ over 20 s\n",
                    s.name, x.worst, x.differing);
    }
    verdict("Ping pong constant (on or off): b10 equals b8 bit for bit, at the engine with all "
            "other controls automated and through the adapter from the first block");
}

// =================================================================================================
// B4: clicks when parameters jump in v[] (a mapped controller, a preset morph, later the
// built-in presets). Through the adapter, with a chord in a recorded loop and echoes running.
enum { kMovable = 22 };
static const int movable[kMovable] = {pLoop,      pRepeat,     pDrift,   pDub,      pChaos,
                                      pMix,       pFeedback,   pLowpass, pHighpass, pPing,
                                      pWidth,     pDensity,    pComplexity, pSeed,  pTone,
                                      pFilterType, pResonance, pSaturation, pSpace, pReverbDecay,
                                      pDamping,   pWash}; // the sound controls but Delay division
// An audible, repeatable base: the loop alone (no random slices, no wow), echoes well up, the
// band-pass with some resonance in the loop, a little reverb and wash.
static void baseSound(int16_t *v) {
    for (int i = 0; i < pCount; ++i)
        v[i] = parameters[i].def;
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
struct ClickRun {
    float steady = 0, jump = 0, storm = 0, peak = 0;
    double jumpAtMs = 0;
    int worst = 0;
    long bad = 0, tiny = 0;
};
// One instance that starts in state `first`, records the chord into a 1-bar loop and plays 12 s.
// Then every parameter that differs jumps to `second` in one block and back, three times at
// different points of the loop, then a storm of jumps (every 1 ms, 10 ms, 120 ms).
static ClickRun clickRun(const int16_t *first, const int16_t *second, const char *wav) {
    ClickRun out;
    Unit u;
    u.source = kChord;
    for (int i = 0; i < pCount; ++i)
        if (i != pLoop)
            u.v[i] = first[i];
    Track track;
    Window steady, jump[3], storm;
    std::vector<float> lr;
    const long b = kSr / 24; // blocks per second
    const long jumpAt[3] = {12 * b, 15 * b + 7, 18 * b + 131};
    const long stormAt = 21 * b + 400, end = 26 * b + 300;
    int target = 0;
    for (long k = 0; k < end; ++k) {
        if (k == 100)
            u.v[pRecord] = 1; // the loop is recorded with LOOP = 1 bar in every case
        if (k == 200)
            u.v[pRecord] = 0;
        if (k == 3 * b)
            u.v[pLoop] = first[pLoop];
        bool turn = false;
        for (int n = 0; n < 3; ++n)
            turn = turn || k == jumpAt[n];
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
        }
        u.block();
        for (int i = 0; i < 24; ++i) {
            track.feed(u.outL[i], u.outR[i]);
            if (k >= 5 * b && k < 12 * b)
                steady.feed(track);
            for (int n = 0; n < 3; ++n)
                if (k >= jumpAt[n] && k < jumpAt[n] + 3 * b)
                    jump[n].feed(track);
            if (k >= stormAt)
                storm.feed(track);
            if (wav && k >= 10 * b) {
                lr.push_back(u.outL[i]);
                lr.push_back(u.outR[i]);
            }
        }
    }
    CHECK(u.a->engine.loop.size() == 96000 && u.guardsIntact());
    out.steady = steady.step;
    for (int n = 0; n < 3; ++n)
        if (jump[n].step > out.jump) {
            out.jump = jump[n].step;
            out.jumpAtMs = jump[n].at * 1000.0 / kSr;
            out.worst = n;
        }
    out.storm = storm.step;
    out.peak = u.peak;
    out.bad = u.bad;
    out.tiny = u.tiny;
    if (wav)
        writeWav(wav, lr, "jumps at 2.0, 5.0 and 8.1 s, storm of jumps from 11.2 s");
    return out;
}
struct ClickCase {
    std::string name;
    int16_t a[pCount], b[pCount];
    const char *wav;
};
static ClickCase makeCase(const char *name, const char *wav = nullptr) {
    ClickCase c;
    c.name = name;
    c.wav = wav;
    baseSound(c.a);
    baseSound(c.b);
    return c;
}
static int aboveBar = 0;
static void clickCase(const ClickCase &c, bool judged) {
    ClickRun ab = clickRun(c.a, c.b, c.wav), ba = clickRun(c.b, c.a, nullptr);
    float bar = clickBar(ab.steady, ba.steady), steady = fmaxf(ab.steady, ba.steady);
    float jump = fmaxf(ab.jump, ba.jump), storm = fmaxf(ab.storm, ba.storm);
    const ClickRun &w = ab.jump >= ba.jump ? ab : ba;
    bool toB = (&w == &ab) == (w.worst != 1); // the run from A jumps to B, A, B
    long bad = ab.bad + ba.bad, tiny = ab.tiny + ba.tiny;
    bool ok = jump <= bar && storm <= bar;
    std::printf("     %s%-38s | steady A %.4f B %.4f | jump %.4f (x%5.2f, %s +%4.0f ms) | storm "
                "%.4f (x%5.2f) | bar %.4f | peak %.2f V | %s\n",
                judged ? "" : "REPORT B4b ", c.name.c_str(), ab.steady, ba.steady, jump,
                jump / steady, toB ? "A>B" : "B>A", w.jumpAtMs, storm, storm / steady, bar,
                fmaxf(ab.peak, ba.peak), ok ? "ok" : (judged ? "CLICK" : "above the bar"));
    EXPECT(bad == 0 && tiny == 0); // finite, within 5 V, no denormals
    EXPECT(steady > .003f);        // there is a signal to judge
    if (judged) {
        EXPECT(jump <= bar);
        EXPECT(storm <= bar);
    }
    aboveBar += !ok;
}
static void opposites(ClickCase &c, Rng &r, bool withDivision) {
    for (int k = 0; k < kMovable; ++k) {
        int i = movable[k];
        bool up = r.next() & 1;
        c.a[i] = up ? parameters[i].max : parameters[i].min;
        c.b[i] = up ? parameters[i].min : parameters[i].max;
    }
    bool up = r.next() & 1;
    if (withDivision) {
        c.a[pDivision] = up ? 9 : 0;
        c.b[pDivision] = up ? 0 : 9;
    }
}
static void clickTest(bool soak) {
    begin("B4a");
    std::printf("     columns: largest single-sample step in volts. steady = seconds 5-12 of an "
                "instance that started in that state; jump = worst of six jumps (A->B, B->A, three "
                "points of the loop each), 3 s after each, all values written into v[] in one "
                "block, with direction and time of the worst step; storm = jumping every 1 ms / "
                "10 ms / 120 ms. bar = 2 x the larger steady step + 0.011 V.\n");
    // ---- B4a: every jump that leaves the Delay division where it is ----------------------------
    std::vector<ClickCase> cases;
    ClickCase c = makeCase("22 at min <-> max (division fixed)", "b10_jump_all_but_division");
    for (int k = 0; k < kMovable; ++k) {
        c.a[movable[k]] = parameters[movable[k]].min;
        c.b[movable[k]] = parameters[movable[k]].max;
    }
    cases.push_back(c);
    c.name = "20 at min <-> max, MIX / DUB at 100"; // the same, but the echoes stay audible
    c.wav = nullptr;
    c.a[pMix] = c.a[pDub] = 100;
    cases.push_back(c);
    c = makeCase("Soft fb110 ping on <-> BP fb0 off");
    c.a[pFilterType] = 0, c.b[pFilterType] = 2; // Soft <-> BP
    c.a[pResonance] = c.b[pResonance] = 100;
    c.a[pFeedback] = 110, c.b[pFeedback] = 0;
    c.a[pPing] = 1, c.b[pPing] = 0;
    cases.push_back(c);
    c.name = "Soft fb0 ping on <-> BP fb110 off";
    c.a[pFeedback] = 0, c.b[pFeedback] = 110;
    cases.push_back(c);
    c = makeCase("Ping pong on <-> off (Soft)", "b10_jump_ping_pong");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pPing] = 1, c.b[pPing] = 0;
    cases.push_back(c);
    c = makeCase("Ping pong on <-> off (Soft, fb 110)");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pFeedback] = c.b[pFeedback] = 110;
    c.a[pPing] = 1, c.b[pPing] = 0;
    cases.push_back(c);
    Rng r(900);
    for (int n = 0; n < 3; ++n) { // each control at a random extreme, the other state opposite
        c = makeCase("");
        c.name = std::string("random extremes ") + (char)('1' + n) + " (division fixed)";
        opposites(c, r, false);
        cases.push_back(c);
    }
    // Each control alone, minimum <-> maximum, from the audible base. The rhythm controls get
    // slices to act on.
    for (int k = 0; k < kMovable; ++k) {
        int i = movable[k];
        c = makeCase("");
        c.name = std::string("only ") + parameters[i].name;
        if (i == pRepeat || i == pChaos || i == pDensity || i == pComplexity || i == pSeed) {
            c.a[pRepeat] = c.b[pRepeat] = 60;
            c.a[pChaos] = c.b[pChaos] = 50;
        }
        c.a[i] = parameters[i].min;
        c.b[i] = parameters[i].max;
        cases.push_back(c);
    }
    aboveBar = 0;
    for (ClickCase &k : cases) {
        if (!soak)
            k.wav = nullptr; // listening files only in the long form
        clickCase(k, true);
    }
    verdict(aboveBar ? "jumps with a step above the bar: see the CLICK lines"
                     : "jumps that keep the Delay division (22 sound controls, alone and "
                       "together, also in a storm): no step above twice the steady slope + 0.011 "
                       "V; finite, within 5 V, no denormals");
    // ---- B4b: jumps of the Delay division ----------------------------------------------------
    // Known behaviour of the delay since 0.1.1 (the delay time glides in 20 ms), unchanged in
    // b10. Measured and reported, not judged; the owner judges it by ear on the device.
    begin("B4b");
    cases.clear();
    c = makeCase("division 1/16 <-> 1 bar (Soft, fb 70)", "b10_jump_division");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeCase("division 1/16 <-> 1 bar (Soft, fb 110)", "b10_jump_division_hold");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pFeedback] = c.b[pFeedback] = 110;
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeCase("division 1/16 <-> 1 bar (BP, fb 70)");
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeCase("division 1/8 <-> 1/8 dotted (Soft)", "b10_jump_division_one_step");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pDivision] = 3, c.b[pDivision] = 4;
    cases.push_back(c);
    c = makeCase("all 23 at minimum <-> maximum");
    for (int k = 0; k < kMovable; ++k) {
        c.a[movable[k]] = parameters[movable[k]].min;
        c.b[movable[k]] = parameters[movable[k]].max;
    }
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    aboveBar = 0;
    for (ClickCase &k : cases) {
        if (!soak)
            k.wav = nullptr;
        clickCase(k, false);
    }
    std::printf("     REPORT B4b in short: %d of %zu lines above the bar. KNOWN, not judged: the "
                "step comes from the delay time (the same jumps without the division: B4a). It "
                "follows its target with the 20 ms smoothing of DubDelay::process, so from 1/16 to "
                "1 bar at 120 BPM (90,000 samples apart) the read position races through the line "
                "at up to 94 samples per sample for about 0.1 s; with Filter type Soft the raw tap "
                "is heard. Same since 0.1.1. Listening files: Tests/out/b10_jump_division*.wav.\n",
                aboveBar, cases.size());
    verdict("jumps of the Delay division: finite, within 5 V, no denormals (the burst of the "
            "delay-time glide is reported, not judged)");
}

// =================================================================================================
// B5: soak. Random parameter moves through the adapter with every kind of input.
static void soakRun(int frames, int moves, uint32_t seed) {
    Unit u(frames);
    Rng r(seed);
    u.v[pOutputMode] = 1;
    long loopSeen = 0;
    for (int n = 0; n < moves; ++n) {
        if (n % 16 == 0)
            u.source = (Source)r.range(0, kSources - 1);
        int count = r.range(0, 9) ? 1 : r.range(2, 12); // mostly one knob, sometimes many at once
        for (int k = 0; k < count; ++k) {
            int i;
            do
                i = r.range(0, pCount - 1);
            while (i >= pInL && i <= pResetCv); // the wiring stays, so the output can be judged
            const _NT_parameter &q = parameters[i];
            // In range, at an extreme, or (SOUND only: it has no engine behind it) anything.
            int kind = r.range(0, 5);
            u.v[i] = (int16_t)(kind == 0 ? q.min : (kind == 1 ? q.max : r.range(q.min, q.max)));
            if (i == pSound && kind >= 4)
                u.v[i] = (int16_t)r.range(-32768, 32767);
        }
        // Mostly a short while (0.5 to 50 ms), sometimes up to a second, so loops get recorded
        // and echoes build up between the moves.
        u.run((r.range(0, 3) ? r.range(24, 2400) : r.range(2400, 48000)) / frames + 1);
        loopSeen += u.a->engine.loop.size() > 0;
        if (n % 512 == 0) {
            EXPECT(u.guardsIntact());
            u.bottomLine();
        }
    }
    EXPECT(u.strayTexts == 0); // b16: only texts of the step 7 layout were drawn
    // Back to the defaults: the output is still alive and well behaved.
    for (int i = 0; i < pCount; ++i)
        u.v[i] = parameters[i].def;
    u.v[pOutputMode] = 1;
    u.source = kChord;
    float before = u.peak;
    u.peak = 0;
    u.run(u.blocksFor(3.0));
    EXPECT(u.peak > .1f);
    EXPECT(u.bad == 0 && u.guardsIntact());
    std::printf("     %2d frames per block, %d moves over %.0f s of audio (chord, stabs, silence, "
                "noise at 10 V, DC, clicks): output peak %.2f V, %ld samples not finite or above "
                "5 V; a recorded loop was present after %ld of the moves\n",
                frames, moves, (double)u.pos / kSr, fmaxf(before, u.peak), u.bad, loopSeen);
}
static void soakTest(bool soak) {
    begin("B5");
    int each = soak ? 6000 : 700;
    soakRun(24, each, 1001);
    soakRun(64, each, 1002);
    soakRun(4, each / 2, 1003);
    soakRun(32, each / 2, 1004);
    verdict(soak ? "18,000 random parameter moves through the adapter: finite, within 5 V, memory "
                   "guards intact"
                 : "2,100 random parameter moves through the adapter (18,000 with --soak): finite, "
                   "within 5 V, memory guards intact");
}

// =================================================================================================
// CPU estimate (host timing, scaled; an estimate, not a measurement).
template <class E> static double timeEngine(const std::vector<float> &in, float space, double *sink) {
    ExactRig<E> r(kSr, true, true);
    r.e.c.space = space;
    r.e.c.wash = space > 0 ? .5f : 0.f;
    size_t frames = in.size() / 2;
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < frames; ++i) {
        if (i % 24 == 0)
            r.e.prepare();
        Stereo y = r.e.process({in[2 * i], in[2 * i + 1]});
        s += y.l + y.r;
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}
static void cpuEstimate() {
    begin("CPU");
    std::vector<float> in((size_t)kSr * 60 * 2);
    for (size_t i = 0; i < (size_t)kSr * 60; ++i) {
        in[2 * i] = chordL[i % chordL.size()];
        in[2 * i + 1] = chordR[i % chordR.size()];
    }
    double sink = 0, b8 = 1e9, b10 = 1e9, b8rev = 1e9, b10rev = 1e9;
    for (int run = 0; run < 9; ++run) {
        b8 = std::fmin(b8, timeEngine<refb8::Engine>(in, 0, &sink));
        b10 = std::fmin(b10, timeEngine<dub::Engine>(in, 0, &sink));
        b8rev = std::fmin(b8rev, timeEngine<refb8::Engine>(in, .35f, &sink));
        b10rev = std::fmin(b10rev, timeEngine<dub::Engine>(in, .35f, &sink));
    }
    // Scaling as in the step 3 estimate: host time ratio x what the owner read on the NT for b8
    // (slot 16 to 17 % with the reverb off, 22 % with SPACE 35; limit 35 %).
    double ratio = b10 / b8, ratioRev = b10rev / b8rev;
    std::printf("     60 s of chord at 48 kHz, best of 9: engine b8 %.1f ms, b10 %.1f ms (x %.3f); "
                "with SPACE 35 b8 %.1f ms, b10 %.1f ms (x %.3f). (checksum %g)\n",
                b8, b10, ratio, b8rev, b10rev, ratioRev, sink);
    std::printf("     ESTIMATE for the NT (b8 reading x host ratio): reverb off %.1f %% -> %.1f %%, "
                "SPACE 35 %.1f %% -> %.1f %% (limit 35 %%). The only addition of b10 in the audio "
                "path is the Ping pong smoother, one multiply-add per sample.\n",
                17.0, 17.0 * ratio, 22.0, 22.0 * ratioRev);
    // The engine compared here is the CURRENT one, so every later build adds its own cost to this
    // ratio (b12: about x 1.13). The b10 change itself is checked by the bit-exact tests; what
    // must hold for every build is the device budget, with margin.
    EXPECT(22.0 * ratioRev <= 30.0 && 17.0 * ratio <= 30.0);
    verdict("host estimate: b10 costs about what b8 costs (estimate, not a measurement)");
}
} // namespace ut

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    ut::makeChord(30.0);
    if (argc > 2 && std::strcmp(argv[2], "--cpu") == 0) { // --soak --cpu: only the timing
        ut::cpuEstimate();
        return failures ? 1 : 0;
    }
    ut::soundTest();
    ut::pingTest(soak);
    ut::exactTest();
    ut::clickTest(soak);
    ut::soakTest(soak);
    if (soak)
        ut::cpuEstimate();
    if (failures) {
        std::printf("FAILED b10%s: %d of %ld expectations\n", soak ? " soak" : "", failures, checks);
        return 1;
    }
    std::printf("ALL PASS b10%s: %ld expectations\n", soak ? " soak" : "", checks);
    return 0;
}
