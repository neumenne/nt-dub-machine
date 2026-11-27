#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>
// The firmware imports (NT_globals, drawing) as host stand-ins. SOUND (build b10) and the
// smoothed Ping pong have their own program: test_b10.cpp.
#include "nt_fake.h"
#include "../Source/Plugin.cpp"
static int checks = 0;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        ++checks;                                                                                  \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x);                              \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)
using namespace dub;
struct Fixture {
    std::vector<float> mem;
    Engine e;
    Fixture(int sr = 48000, int seconds = 2) : mem((seconds + 6) * sr * 2 + 32, 12345.f) {
        e.init(mem.data() + 16, seconds * sr, 6 * sr, sr);
    }
    void guards() {
        for (int i = 0; i < 16; ++i) {
            CHECK(mem[i] == 12345.f);
            CHECK(mem[mem.size() - 1 - i] == 12345.f);
        }
    }
};
void loopTests() {
    std::vector<float> mem(2048);
    TapeLooper l;
    l.init(mem.data(), 1024, 48000);
    l.arm(512);
    l.onGrid(false);
    for (int i = 0; i < 512; ++i)
        l.process({1, .3f}, false, false, false, 1);
    CHECK(l.size() == 512);
    CHECK(!l.isRecording());
    for (int i = 0; i < 5000; ++i) {
        Stereo y = l.process({}, true, true, false, 1);
        CHECK(fabsf(y.l - 1) < .001f);
        CHECK(fabsf(y.r - .3f) < .001f);
    }
    l.arm(99999);
    l.onGrid(true);
    CHECK(l.isArmed());
    l.onGrid(false);
    for (int i = 0; i < 1024; ++i)
        l.process({.5f, 0}, false, false, false, 1);
    CHECK(l.size() == 1024);
    for (int i = 0; i < 10000; ++i) {
        if (i % 173 == 0)
            l.event(.93f, .015625f, true);
        Stereo y = l.process({}, true, false, true, 4);
        CHECK(isfinite(y.l));
    }
    l.clear();
    CHECK(l.size() == 0);
    Stereo live = l.process({.2f, .7f}, false, false, false, 1);
    CHECK(live.r == .7f);
    // Reverse reads a ramp in decreasing order away from the seam.
    l.arm(1024);
    l.onGrid(false);
    for (int i = 0; i < 1024; ++i)
        l.process({i * .001f, 0}, false, false, false, 1);
    l.event(.5f, .5f, false);
    for (int i = 0; i < 160; ++i)
        l.process({}, true, false, true, 1);
    Stereo a = l.process({}, true, false, true, 1), b = l.process({}, true, false, true, 1);
    CHECK(b.l < a.l);
    std::puts("PASS loop: capture, silence persistence, freeze, memory cap, reverse, short slices, "
              "clear");
}
void delayTests() {
    std::vector<float> m(96000 * 2, 77);
    DubDelay d;
    d.init(m.data(), 96000);
    d.filters(48000, 4000, 100);
    for (int i = 0; i < 48000; ++i)
        d.process({}, 2400, 0, 0, 0, .01f);
    float max = 0;
    int peak = 0;
    for (int i = 0; i < 5000; ++i) {
        Stereo y = d.process({i == 0 ? 1.f : 0.f, 0}, 2400, 0, 0, 0, .01f);
        CHECK(y.r == 0);
        if (fabsf(y.l) > max) {
            max = fabsf(y.l);
            peak = i;
        }
    }
    CHECK(abs(peak - 2400) <= 1);
    CHECK(max > .8f);
    d.clear();
    for (int i = 0; i < 1000; ++i) {
        Stereo y = d.process({}, 80, .94f, 1, 0, .01f);
        CHECK(y.l == 0 && y.r == 0);
    }
    for (int i = 0; i < 480000; ++i) {
        Stereo y = d.process({i < 1000 ? 20.f : 0.f, -20.f}, 10, .99f, 1, .007f, .01f);
        CHECK(isfinite(y.l) && fabsf(y.l) <= 5.01f);
        CHECK(isfinite(y.r) && fabsf(y.r) <= 5.01f);
    }
    std::puts("PASS delay: impulse at 2400 +/- 1 samples, stereo isolation, logical clear, "
              "feedback bounds");
}
void rhythmTests() {
    RhythmEngine a, b;
    a.reset(123);
    b.reset(123);
    int active = 0, reverse = 0;
    for (int i = 0; i < 10000; ++i) {
        auto x = a.tick(.7f, .9f, 2, 3), y = b.tick(.7f, .9f, 2, 3);
        CHECK(x.active == y.active && x.start == y.start && x.fraction == y.fraction &&
              x.reverse == y.reverse);
        active += x.active;
        reverse += x.reverse;
    }
    CHECK(active > 6500 && active < 7500);
    CHECK(reverse > 0);
    a.reset(123);
    for (int i = 0; i < 100; ++i)
        CHECK(!a.tick(0, 1, 2, 3).active);
    std::puts("PASS rhythm: fixed-seed determinism, zero probability, density/reverse activity");
}
void clockTests() {
    Fixture f;
    auto &e = f.e;
    e.c.repeat = 0;
    e.c.bpm = 120;
    e.prepare();
    for (int i = 0; i < 48000; ++i)
        e.process({});
    CHECK(e.ticks >= 8 && e.ticks <= 9);
    e.c.external = true;
    e.prepare();
    auto t = e.ticks;
    for (int i = 0; i < 24000; ++i)
        e.process({});
    CHECK(e.ticks == t);
    for (int pp : {1, 4, 24}) {
        e.c.ppqn = pp;
        e.prepare();
        for (int i = 0; i < 96000; ++i)
            e.process({}, i % (24000 / pp) < 20 ? 5 : 0);
        CHECK(e.clockLocked);
        CHECK(fabsf(e.tempo() - 120) < .02f);
        CHECK(e.ticks >= 15 && e.ticks <= 17);
    }
    // Clock stops: still locked and running shortly before 2 s, lost (and still running) after.
    t = e.ticks;
    for (int i = 0; i < 91200; ++i)
        e.process({});
    CHECK(e.clockLocked && !e.clockLost);
    for (int i = 0; i < 9600; ++i)
        e.process({});
    CHECK(!e.clockLocked && e.clockLost);
    CHECK(e.ticks >= t + 16 && e.ticks <= t + 17);
    e.c.external = false;
    e.c.run = false;
    e.prepare();
    t = e.ticks;
    for (int i = 0; i < 48000; ++i)
        e.process({});
    CHECK(e.ticks == t);
    e.c.run = true;
    e.prepare();
    e.process({});
    CHECK(e.ticks == 1);
    f.guards();
    std::puts(
        "PASS clock: internal grid, external 1/4/24 PPQN, timeout, source switch, stop/start");
}
// Clock-loss fallback. Wet only, no random events, no drift, so the output is deterministic.
struct ClockRig {
    Fixture f;
    Engine &e;
    int sr;
    long n = 0;
    float prev = 0, prevR = 0, maxStep = 0;
    double energy = 0;
    explicit ClockRig(int rate) : f(rate), e(f.e), sr(rate) {
        e.c.repeat = e.c.drift = e.c.chaos = 0;
        e.c.mix = 1;
        e.c.dub = .5f;
        e.c.feedback = .5f;
        e.c.bpm = 120;
        e.c.external = true;
    }
    void mark() {
        maxStep = 0;
        energy = 0;
    }
    // period: clock pulse spacing in samples, 0 = no clock. reset: 5 V pulse at the start.
    void run(double seconds, int period = 0, int offset = 0, bool reset = false) {
        int count = (int)(seconds * sr);
        for (int i = 0; i < count; ++i, ++n) {
            // As on the device: a control change is always seen by prepare() first.
            if (i == 0 || n % 24 == 0)
                e.prepare();
            float x = sinf(6.2831853f * 110.f * (float)(n % sr) / sr);
            float clk = period && ((i + offset) % period) < 20 ? 5.f : 0.f;
            Stereo y = e.process({x, x}, clk, reset && i < 20 ? 5.f : 0.f);
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f);
            float d = fmaxf(fabsf(y.l - prev), fabsf(y.r - prevR));
            if (d > maxStep)
                maxStep = d;
            prev = y.l;
            prevR = y.r;
            energy += (double)y.l * y.l;
        }
    }
    double rms(double seconds) const {
        return sqrt(energy / (seconds * sr));
    }
};
void clockLossTests() {
    { // No clock ever: silent wait for 2 s, then run at the BPM parameter.
        ClockRig r(48000);
        r.e.c.bpm = 90;
        r.run(.5);
        r.mark();
        r.run(1.4);
        CHECK(r.e.ticks == 0 && !r.e.clockLost && !r.e.clockLocked);
        CHECK(r.rms(1.4) < 1e-4);
        r.run(.2);
        CHECK(r.e.clockLost && !r.e.clockLocked);
        CHECK(r.e.ticks >= 1);
        float fadeIn = r.maxStep;
        r.run(2);
        r.mark();
        auto t = r.e.ticks;
        r.run(2);
        CHECK(r.rms(2) > .2);
        CHECK(fadeIn <= r.maxStep * 1.05f + 1e-4f);
        CHECK(fabsf(r.e.tempo() - 90) < .01f);
        CHECK(r.e.ticks >= t + 11 && r.e.ticks <= t + 13);
        r.e.c.bpm = 120; // nothing was ever measured, so the BPM parameter is live
        r.run(.1);
        CHECK(fabsf(r.e.tempo() - 120) < .01f && r.e.clockLost);
        // A clock arrives for the first time: lock to it.
        r.run(3, 48000 * 60 / 100 / 4);
        CHECK(r.e.clockLocked && !r.e.clockLost && fabsf(r.e.tempo() - 100) < .05f);
        r.f.guards();
    }
    for (int sr : {32000, 44100, 48000, 88200, 96000})
        for (int pp : {1, 4, 24}) {
            ClockRig r(sr);
            r.e.c.ppqn = pp;
            int p100 = sr * 60 / 100 / pp, p125 = sr * 60 / 125 / pp;
            r.run(6, p100);
            CHECK(r.e.clockLocked && !r.e.clockLost && fabsf(r.e.tempo() - 100) < .5f);
            float bpm = r.e.tempo();
            r.mark();
            r.run(3, p100);
            float steadyStep = r.maxStep * 1.05f + 1e-4f;
            double steadyRms = r.rms(3);
            CHECK(steadyRms > .2);
            // Clock stops. No hole, no click, same tempo; "lost" after 2 s and not before.
            r.mark();
            r.run(1.95 - (double)p100 / sr); // the last pulse was up to one period ago
            CHECK(r.e.clockLocked && !r.e.clockLost);
            r.run(.1 + (double)p100 / sr);
            CHECK(!r.e.clockLocked && r.e.clockLost);
            auto t = r.e.ticks;
            for (int k = 0; k < 150; ++k) { // 20 ms windows: even a short dip would show
                double before = r.energy;
                r.run(.02);
                CHECK(sqrt((r.energy - before) / (.02 * sr)) > .7 * steadyRms);
            }
            CHECK(r.e.ticks >= t + 19 && r.e.ticks <= t + 21); // 5 beats, 4 grid ticks each
            CHECK(r.maxStep <= steadyStep);
            CHECK(r.e.tempo() == bpm);
            r.e.c.bpm = 140; // a measured tempo wins over the BPM parameter
            r.run(.1);
            CHECK(r.e.tempo() == bpm);
            // Reset CV, Reset parameter and Run during the fallback: restart at once.
            r.mark();
            r.run(.05, 0, 0, true);
            CHECK(r.e.ticks == 1 && r.e.clockLost);
            r.run(.5);
            CHECK(r.e.ticks >= 3 && r.e.ticks <= 5);
            r.e.c.reset = true;
            r.run(.05);
            r.e.c.reset = false;
            CHECK(r.e.ticks == 1 && r.e.clockLost);
            r.run(.5);
            CHECK(r.rms(1.1) > .5 * steadyRms);
            CHECK(r.maxStep <= steadyStep);
            r.e.c.run = false;
            r.run(1);
            t = r.e.ticks;
            r.run(1);
            CHECK(r.e.ticks == t && r.e.clockLost);
            r.e.c.run = true;
            r.run(.05);
            CHECK(r.e.ticks == 1 && r.e.clockLost && r.e.tempo() == bpm);
            r.run(2);
            // One stray pulse: no click, tempo kept, "lost" again 2 s later.
            r.mark();
            r.run(.05, 1 << 30);
            CHECK(!r.e.clockLost);
            r.run(2.1);
            CHECK(r.e.clockLost && r.e.tempo() == bpm);
            CHECK(r.maxStep <= steadyStep);
            CHECK(r.rms(2.15) > .7 * steadyRms);
            // Clock returns while Run is off: nothing runs; Run on then waits for the clock.
            r.e.c.run = false;
            r.run(1, p100);
            CHECK(!r.e.clockLost);
            r.e.c.run = true;
            r.run(3, p100);
            CHECK(r.e.clockLocked && fabsf(r.e.tempo() - bpm) < .01f);
            r.run(3);
            CHECK(r.e.clockLost);
            // Clock returns at the same tempo but another phase: no click, lock on pulse two.
            r.mark();
            r.run((double)(p100 - p100 / 3 + 30) / sr, p100, p100 / 3);
            CHECK(!r.e.clockLost && !r.e.clockLocked);
            r.run(3, p100, 30);
            CHECK(r.e.clockLocked && !r.e.clockLost && fabsf(r.e.tempo() - bpm) < .01f);
            CHECK(r.maxStep <= steadyStep);
            CHECK(r.rms(3 + (double)(p100 - p100 / 3 + 30) / sr) > .5 * steadyRms);
            // Lost again, then back at another tempo: the delay time glides as it does for a
            // BPM change in internal mode (measured below), nothing harder than that.
            r.run(3);
            CHECK(r.e.clockLost);
            r.mark();
            r.run(4, p125);
            CHECK(r.e.clockLocked && !r.e.clockLost && fabsf(r.e.tempo() - 125) < .7f);
            float relock = r.maxStep;
            ClockRig q(sr);
            q.e.c.external = false;
            q.e.c.bpm = 100;
            q.run(6);
            q.mark();
            q.e.c.bpm = 125;
            q.run(4);
            CHECK(relock <= q.maxStep * 1.5f + 1e-3f);
            r.f.guards();
        }
    { // Slowest accepted clock, 40 BPM at 1 PPQN (1.5 s between pulses): never "lost".
        ClockRig r(48000);
        r.e.c.ppqn = 1;
        for (int k = 0; k < 200; ++k) {
            r.run(.1, 72000, (int)((long)k * 4800 % 72000));
            CHECK(!r.e.clockLost);
        }
        CHECK(r.e.clockLocked && fabsf(r.e.tempo() - 40) < .01f);
    }
    { // With a recorded loop: loss and return leave the loop position alone (no click).
        ClockRig r(48000);
        int p = 48000 * 60 / 100 / 4;
        r.e.c.loop = 3; // 2 beats = 1.2 s
        r.run(4, p);
        r.e.c.record = true;
        r.run(.1, p, (int)(4 * 48000 % p));
        r.e.c.record = false;
        r.run(3.9, p, (int)((long)(4.1 * 48000) % p));
        CHECK(r.e.loop.size() == 57600 && !r.e.loop.isRecording());
        r.mark();
        r.run(6, p);
        float steadyStep = r.maxStep * 1.05f + 1e-4f;
        double steadyRms = r.rms(6);
        CHECK(steadyRms > .2);
        r.mark();
        r.run(5);
        CHECK(r.e.clockLost);
        r.run(4, p, p / 2);
        CHECK(r.e.clockLocked && !r.e.clockLost);
        CHECK(r.maxStep <= steadyStep);
        CHECK(r.rms(9) > .7 * steadyRms);
        r.mark();
        r.run(3);
        r.run(.05, 0, 0, true); // reset in the fallback restarts the loop with its cross-fade
        r.run(2);
        CHECK(r.e.clockLost);
        // The reset jumps to the loop start through the looper's 3 ms cross-fade, exactly as
        // with a clock present. Fading between two phases of the tone is steeper than the tone
        // itself; an unfaded jump would be 20 to 100 times the steady step.
        std::printf("     reset in fallback with loop: max step %.4f V, steady %.4f V\n", r.maxStep,
                    steadyStep);
        CHECK(r.maxStep <= steadyStep * 3);
        r.f.guards();
    }
    std::puts("PASS clock loss: 2 s wait, fallback tempo, no gap, reset/run, click-free re-lock");
}
void engineTests() {
    for (int sr : {32000, 44100, 48000, 88200, 96000}) {
        Fixture f(sr);
        auto &e = f.e;
        e.c.repeat = 0;
        e.c.dub = 0;
        e.c.drift = 0;
        e.c.mix = 1;
        e.c.loop = 0;
        e.c.record = true;
        e.prepare();
        for (int i = 0; i < sr; ++i)
            e.process({1, 0});
        CHECK(e.loop.size() > 0);
        double energy = 0;
        for (int i = 0; i < sr; ++i) {
            auto y = e.process({});
            energy += y.l * y.l;
            CHECK(y.r == 0);
        }
        CHECK(energy > sr * .1);
        uint32_t seed = 0x1234;
        for (int i = 0; i < sr * 20; ++i) {
            if (i % 127 == 0) {
                seed = seed * 1664525 + 1013904223;
                auto &c = e.c;
                c.freeze = seed & 1;
                c.overdub = seed & 2;
                c.reverse = seed & 4;
                c.speed = .25f + (seed % 176) * .01f;
                c.dub = (seed % 101) * .01f;
                c.feedback = (seed & 16) ? 1.10f : .94f;
                c.repeat = .85f;
                c.chaos = .9f;
                c.division = seed % 10;
                c.loop = seed % 7;
                c.record = seed & 8;
                c.clear = (seed % 101) == 0;
                c.run = (seed % 17) != 0;
                c.external = (seed % 19) == 0;
                c.lowpass = 200 + seed % 15801;
                c.highpass = 10 + seed % 1991;
                c.tone = ((int)(seed % 201) - 100) * .01f;
                c.filterType = (seed >> 9) % 4;
                c.resonance = ((seed >> 11) % 101) * .01f;
                c.saturation = ((seed >> 13) % 101) * .01f;
                e.prepare();
            }
            auto y = e.process(
                {i % 997 == 0 ? std::numeric_limits<float>::quiet_NaN() : sinf(i * .11f) * 20,
                 cosf(i * .13f) * 20},
                i % 6000 < 20 ? 5 : 0, i % 70001 < 2 ? 5 : 0);
            CHECK(isfinite(y.l) && isfinite(y.r));
            CHECK(fabsf(y.l) <= 5.f && fabsf(y.r) <= 5.f); // output limiter (Beta 0.2)
        }
        f.guards();
        std::printf("PASS engine stress %d Hz (22 seconds)\n", sr);
    }
    Fixture a, b;
    a.e.c.record = b.e.c.record = true;
    a.e.prepare();
    b.e.prepare();
    for (int i = 0; i < 100000; ++i) {
        Stereo in = {sinf(i * .01f), cosf(i * .03f)};
        auto x = a.e.process(in), y = b.e.process(in);
        CHECK(x.l == y.l && x.r == y.r);
    }
    std::puts("PASS whole-engine deterministic replay");
}
void quantizedTests() {
    Fixture f;
    auto &e = f.e;
    e.c.repeat = 0;
    e.c.drift = 0;
    e.prepare();
    for (int i = 0; i < 1000; ++i)
        e.process({});
    e.c.record = true;
    e.c.loop = 0;
    e.prepare();
    CHECK(e.loop.isArmed());
    e.process({1, 0});
    CHECK(!e.loop.isRecording());
    for (int i = 0; i < 6000; ++i)
        e.process({1, 0});
    CHECK(e.loop.isRecording());
    for (int i = 0; i < 6000; ++i)
        e.process({1, 0});
    CHECK(e.loop.size() == 6000);
    // Full requested four-bar capacity at the minimum tempo and highest supported sample rate.
    Fixture large(96000, 32);
    large.e.c.bpm = 40;
    large.e.c.loop = 6;
    large.e.c.record = true;
    large.e.c.repeat = 0;
    large.e.prepare();
    for (int i = 0; i < 96000 * 25; ++i)
        large.e.process({.2f, .1f});
    CHECK(large.e.loop.size() == 96000 * 24);
    CHECK(!large.e.limited);
    large.guards();
    // Seam joining for an intentionally discontinuous ramp.
    std::vector<float> m(4096);
    TapeLooper l;
    l.init(m.data(), 2048, 48000);
    l.arm(2048);
    l.onGrid(false);
    for (int i = 0; i < 2048; ++i)
        l.process({i / 2048.f, 0}, false, false, false, 1);
    float last = 0, maxJump = 0;
    for (int i = 0; i < 10000; ++i) {
        auto y = l.process({}, true, false, false, 1);
        if (i > 200)
            maxJump = fmaxf(maxJump, fabsf(y.l - last));
        last = y.l;
    }
    CHECK(maxJump < .02f);
    std::puts("PASS quantization, full four bars at 40 BPM/96kHz, seam jump <0.02 for unit ramp");
}
void longSlowTest() {
    // At positions above 2^21 a float cannot reliably advance by 0.125 samples.
    // A double read coordinate preserves the minimum allowed playback rate.
    std::vector<float> memory(3000000 * 2);
    TapeLooper l;
    l.init(memory.data(), 3000000, 96000);
    l.arm(3000000);
    l.onGrid(false);
    for (int i = 0; i < 3000000; ++i)
        l.process({(i % 4096) / 4096.f, 0}, false, false, false, 1);
    l.event(.9f, .05f, false);
    for (int i = 0; i < 500; ++i)
        l.process({}, true, false, false, .125f);
    float a = l.process({}, true, false, false, .125f).l;
    for (int i = 0; i < 1000; ++i)
        l.process({}, true, false, false, .125f);
    float b = l.process({}, true, false, false, .125f).l;
    CHECK(b > a + .02f);
    std::puts("PASS long-loop sub-sample playback beyond float position precision");
}
void adapterTests() {
    // Metadata must match firmware 1.19.0 (API 14).
    CHECK(pluginEntry(kNT_selector_version, 0) == 14);
    CHECK(pluginEntry(kNT_selector_version, 123) == 14);

    auto *fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
    CHECK(fac);
    CHECK(fac->guid == 0x3162444e);
    CHECK(std::strcmp(fac->name, "NT Dub Machine") == 0);
    CHECK(fac->numSpecifications == 1);
    CHECK(fac->specifications[0].min == 8 && fac->specifications[0].max == 32);
    CHECK(fac->specifications[0].def == 16);
    CHECK(fac->calculateRequirements && fac->construct && fac->step && fac->draw);
    CHECK(fac->tags == (kNT_tagEffect | kNT_tagDelay));
    CHECK(!fac->initialise && !fac->calculateStaticRequirements);
    // b10: a text for SOUND ("Init"). The plug-in stores nothing of its own in the preset.
    CHECK(fac->parameterString && !fac->serialise && !fac->deserialise);
    CHECK(!fac->stringParameterBuffer);
    CHECK(!fac->parameterChanged && !fac->midiRealtime && !fac->midiMessage && !fac->midiSysEx);
    // b16 (step 7): own controls (hasCustomUi / customUi / setupUi, tested in test_step7.cpp);
    // still no parameter UI prefix.
    CHECK(fac->hasCustomUi && fac->customUi && fac->setupUi && !fac->parameterUiPrefix);
    std::puts("PASS API14 metadata, NDb1 identity, factory specification and callbacks");
    CHECK(pluginEntry(kNT_selector_numFactories, 0) == 1);
    CHECK(pluginEntry(kNT_selector_factoryInfo, 1) == 0);
    int32_t spec = 8;
    _NT_algorithmRequirements r{};
    fac->calculateRequirements(r, &spec);
    // R2: loop + 6 s delay line as before, plus the reverb lines (89,168 bytes at 48 kHz).
    const uint32_t reverbBytes = 4 * PlateReverb::floatsNeeded(48000);
    CHECK(reverbBytes == 89168);
    CHECK(r.dram == 14 * 48000 * 8 + reverbBytes);
    // Default for new instances is 16 s; a missing specification uses the same default.
    _NT_algorithmRequirements rd{};
    fac->calculateRequirements(rd, nullptr);
    CHECK(rd.dram == 8 * (16 * 48000 + 6 * 48000) + reverbBytes);
    CHECK(rd.dram <= 12u * 1000 * 1000); // CLAUDE.md rule 3: 12 MB at the standard specification
    int32_t specMax = 32;
    _NT_algorithmRequirements rm{};
    fac->calculateRequirements(rm, &specMax);
    CHECK(rm.dram == 8 * (32 * 48000 + 6 * 48000) + reverbBytes);
    CHECK(r.dtc == 0 && r.itc == 0);
    CHECK(r.numParameters == pCount);
    // T12: the first 33 parameters are the Beta 0.1.1 table (presets store values by position).
    // Only the Feedback maximum may differ. The appended ones default to "as 0.1.1".
    struct Row {
        const char *name;
        int min, max, def, unit;
    };
    static const Row old[33] = {
        {"LOOP", 0, 6, 4, kNT_unitEnum},          {"REPEAT", 0, 100, 20, kNT_unitPercent},
        {"DRIFT", 0, 100, 15, kNT_unitPercent},   {"DUB DELAY", 0, 100, 30, kNT_unitPercent},
        {"CHAOS", 0, 100, 10, kNT_unitPercent},   {"MIX", 0, 100, 50, kNT_unitPercent},
        {"Record arm", 0, 1, 0, kNT_unitEnum},    {"Freeze", 0, 1, 0, kNT_unitEnum},
        {"Reverse", 0, 1, 0, kNT_unitEnum},       {"Overdub", 0, 1, 0, kNT_unitEnum},
        {"Speed", 25, 200, 100, kNT_unitPercent}, {"Clear", 0, 1, 0, kNT_unitEnum},
        {"BPM", 40, 240, 120, kNT_unitBPM},       {"Clock source", 0, 1, 0, kNT_unitEnum},
        {"Clock PPQN", 0, 2, 1, kNT_unitEnum},    {"Run", 0, 1, 1, kNT_unitEnum},
        {"Reset", 0, 1, 0, kNT_unitEnum},         {"Feedback", 0, 94, 55, kNT_unitPercent},
        {"Lowpass", 200, 16000, 4500, kNT_unitHz}, {"Highpass", 10, 2000, 100, kNT_unitHz},
        {"Delay division", 0, 9, 4, kNT_unitEnum}, {"Ping pong", 0, 1, 1, kNT_unitEnum},
        {"Stereo width", 0, 150, 100, kNT_unitPercent}, {"Density", 0, 2, 1, kNT_unitEnum},
        {"Complexity", 0, 3, 2, kNT_unitNone},    {"Seed", 1, 32767, 1, kNT_unitNone},
        {"Input L", 0, 64, 1, kNT_unitAudioInput}, {"Input R", 0, 64, 2, kNT_unitAudioInput},
        {"Output L", 0, 64, 13, kNT_unitAudioOutput}, {"Output R", 0, 64, 14, kNT_unitAudioOutput},
        {"Output mode", 0, 1, 0, kNT_unitOutputMode}, {"Clock", 0, 64, 3, kNT_unitCvInput},
        {"Reset CV", 0, 64, 4, kNT_unitCvInput}};
    CHECK(pCount == 64 && ARRAY_SIZE(parameters) == 64); // b12 appended 6 (step 5), b17 9
    for (int i = 0; i < 33; ++i) {
        const _NT_parameter &q = parameters[i];
        CHECK(std::strcmp(q.name, old[i].name) == 0);
        CHECK(q.min == old[i].min && q.def == old[i].def && q.unit == old[i].unit);
        CHECK(q.max == old[i].max || (i == pFeedback && q.max == kFeedbackMaxPercent));
        CHECK(q.scaling == 0);
    }
    // R2: positions 33-36 are the step 2 table, 37-40 the reverb. Presets store by position.
    static const Row added[8] = {
        {"TONE", -100, 100, 0, kNT_unitPercent},      {"Filter type", 0, 3, 0, kNT_unitEnum},
        {"Resonance", 0, 100, 0, kNT_unitPercent},    {"Saturation", 0, 100, 0, kNT_unitPercent},
        {"SPACE", 0, 100, 0, kNT_unitPercent},        {"Reverb decay", 0, 100, 40, kNT_unitPercent},
        {"Damping", 0, 100, 60, kNT_unitPercent},     {"Wash", 0, 100, 0, kNT_unitPercent}};
    CHECK(pTone == 33 && pFilterType == 34 && pResonance == 35 && pSaturation == 36);
    CHECK(pSpace == 37 && pReverbDecay == 38 && pDamping == 39 && pWash == 40);
    for (int i = 0; i < 8; ++i) {
        const _NT_parameter &q = parameters[33 + i];
        CHECK(std::strcmp(q.name, added[i].name) == 0);
        CHECK(q.min == added[i].min && q.max == added[i].max && q.def == added[i].def);
        CHECK(q.unit == added[i].unit && q.scaling == 0);
    }
    CHECK(parameters[pFilterType].enumStrings);
    // b10: position 41 is SOUND with the single value 7 ("Init"). 0-6 stay free for the
    // built-in presets of a later step; it does nothing yet.
    CHECK(pSound == 41);
    {
        const _NT_parameter &q = parameters[pSound];
        // b14 (step 6): 0..7 (seven built-in sounds, 7 = Init), default 7.
        CHECK(std::strcmp(q.name, "SOUND") == 0 && q.min == 0 && q.max == 7 && q.def == 7);
        CHECK(q.unit == kNT_unitHasStrings && q.scaling == 0 && !q.enumStrings);
    }
    CHECK(kNT_unitHasStrings == 16);
    // b11 (step 4): 42 EVOLVE, 43 Evolve rate (4/8/16/32/64 bars, default 8), 44-48 the target
    // switches (Off/On, default On). EVOLVE 0 (default) changes nothing.
    CHECK(pEvolve == 42 && pEvolveRate == 43 && pEvolveTone == 44 && pEvolveFeedback == 45 &&
          pEvolveSpace == 46 && pEvolveDrift == 47 && pEvolveWidth == 48);
    {
        static const Row evo[7] = {
            {"EVOLVE", 0, 100, 0, kNT_unitPercent},     {"Evolve rate", 0, 4, 1, kNT_unitEnum},
            {"Evolve tone", 0, 1, 1, kNT_unitEnum},     {"Evolve feedback", 0, 1, 1, kNT_unitEnum},
            {"Evolve space", 0, 1, 1, kNT_unitEnum},    {"Evolve drift", 0, 1, 1, kNT_unitEnum},
            {"Evolve width", 0, 1, 1, kNT_unitEnum}};
        for (int i = 0; i < 7; ++i) {
            const _NT_parameter &q = parameters[42 + i];
            CHECK(std::strcmp(q.name, evo[i].name) == 0);
            CHECK(q.min == evo[i].min && q.max == evo[i].max && q.def == evo[i].def);
            CHECK(q.unit == evo[i].unit && q.scaling == 0);
            CHECK(i == 0 ? !q.enumStrings : q.enumStrings != nullptr);
        }
        static const char *const rates[5] = {"4 bars", "8 bars", "16 bars", "32 bars", "64 bars"};
        for (int k = 0; k < 5; ++k)
            CHECK(std::strcmp(parameters[pEvolveRate].enumStrings[k], rates[k]) == 0);
        for (int i = pEvolveTone; i <= pEvolveWidth; ++i)
            CHECK(std::strcmp(parameters[i].enumStrings[0], "Off") == 0 &&
                  std::strcmp(parameters[i].enumStrings[1], "On") == 0);
    }
    // b12 (step 5): 49 THROW (Off/On), 50 Duck depth, 51 Duck release, 52-54 the CV inputs Throw,
    // Duck and Freeze (None by default). THROW Off and no CV change nothing.
    CHECK(pThrow == 49 && pDuckDepth == 50 && pDuckRelease == 51 && pThrowCv == 52 &&
          pDuckCv == 53 && pFreezeCv == 54);
    {
        static const Row s5[6] = {
            {"THROW", 0, 1, 0, kNT_unitEnum},           {"Duck depth", 0, 100, 100, kNT_unitPercent},
            {"Duck release", 80, 300, 80, kNT_unitMs},  {"Throw CV", 0, kNT_lastBus, 0, kNT_unitCvInput},
            {"Duck CV", 0, kNT_lastBus, 0, kNT_unitCvInput},
            {"Freeze CV", 0, kNT_lastBus, 0, kNT_unitCvInput}};
        for (int i = 0; i < 6; ++i) {
            const _NT_parameter &q = parameters[49 + i];
            CHECK(std::strcmp(q.name, s5[i].name) == 0);
            CHECK(q.min == s5[i].min && q.max == s5[i].max && q.def == s5[i].def);
            CHECK(q.unit == s5[i].unit && q.scaling == 0);
        }
    }
    // The defaults of SPACE and Wash switch the reverb off: an old preset sounds as before.
    CHECK(parameters[pSpace].def == 0 && parameters[pWash].def == 0);
    for (int i = 0; i < pCount; ++i) { // display rules: ASCII, at most 16 characters
        CHECK(std::strlen(parameters[i].name) <= 16);
        for (const char *ch = parameters[i].name; *ch; ++ch)
            CHECK(*ch >= 32 && *ch < 127);
    }
    // Every parameter is reachable on exactly one page (SPACE, EVOLVE, SOUND and THROW on
    // Performance, the rest of EVOLVE on its own page right after Reverb, then the Duck page).
    CHECK(parameterPages.numPages == 10); // b17: Grain after Reverb
    int seen[pCount] = {};
    bool reverbPageFound = false, soundOnPerformance = false, evolvePageFound = false;
    int reverbPageIndex = -1, evolvePageIndex = -1;
    for (uint32_t pg = 0; pg < parameterPages.numPages; ++pg) {
        const _NT_parameterPage &page = parameterPages.pages[pg];
        CHECK(std::strlen(page.name) <= 16);
        for (const char *ch = page.name; *ch; ++ch)
            CHECK(*ch >= 32 && *ch < 127);
        bool onPage[pCount] = {};
        for (int k = 0; k < page.numParams; ++k) {
            int index = page.params[k];
            CHECK(index < pCount);
            CHECK(!onPage[index]);
            onPage[index] = true;
            ++seen[index];
        }
        if (std::strcmp(page.name, "Evolve") == 0) {
            evolvePageFound = true;
            evolvePageIndex = (int)pg;
            CHECK(page.numParams == 7); // b17: Evolve grains at the end
            static const int want[7] = {pEvolveRate,  pEvolveTone,  pEvolveFeedback,
                                        pEvolveSpace, pEvolveDrift, pEvolveWidth, pEvolveGrains};
            for (int k = 0; k < 7; ++k)
                CHECK(page.params[k] == want[k]);
        }
        if (std::strcmp(page.name, "Reverb") == 0) {
            reverbPageIndex = (int)pg;
            reverbPageFound = true;
            CHECK(page.numParams == 3);
            CHECK(page.params[0] == pReverbDecay && page.params[1] == pDamping &&
                  page.params[2] == pWash);
        }
        CHECK(std::strcmp(page.name, "Presets") != 0);
        if (std::strcmp(page.name, "Performance") == 0) {
            CHECK(page.numParams == 12);
            // EVOLVE, SOUND, THROW (b12), then GRAIN (b17) at the end.
            CHECK(page.params[8] == pEvolve && page.params[9] == pSound && page.params[10] == pThrow &&
                  page.params[11] == pGrain);
            soundOnPerformance = onPage[pSound] && onPage[pSpace] && onPage[pEvolve];
        }
    }
    CHECK(reverbPageFound && soundOnPerformance && evolvePageFound);
    CHECK(evolvePageIndex == reverbPageIndex + 2); // b17: Grain in between
    for (int i = 0; i < pCount; ++i)
        CHECK(seen[i] == 1);
    {
        // R2: the reverb block is the last thing in the DRAM the adapter asks for, and the
        // engine stays inside it. The DRAM starts full of garbage, with guard words behind it.
        for (int32_t seconds : {8, 16, 32}) {
            _NT_algorithmRequirements q{};
            fac->calculateRequirements(q, &seconds);
            CHECK(q.dram % 4 == 0);
            const size_t words = q.dram / 4, guard = 64;
            std::vector<float> dram(words + guard, 12345.f);
            std::vector<uint64_t> sram((q.sram + 7) / 8);
            _NT_algorithmMemoryPtrs ptr{(uint8_t *)sram.data(), (uint8_t *)dram.data(), nullptr,
                                        nullptr};
            auto *b = static_cast<Algorithm *>(fac->construct(ptr, q, &seconds));
            std::vector<int16_t> v(pCount);
            for (int i = 0; i < pCount; ++i)
                v[i] = b->parameters[i].def;
            b->v = v.data();
            v[pSpace] = 60;
            v[pWash] = 50;
            v[pMix] = 100;
            v[pOutputMode] = 1;
            std::vector<float> buses(kNT_lastBus * 24);
            float peak = 0;
            for (int block = 0; block < 4000; ++block) { // 2 s
                for (int i = 0; i < 24; ++i) {
                    float x = sinf((block * 24 + i) * .03f) + sinf((block * 24 + i) * .0171f);
                    buses[i] = x;
                    buses[24 + i] = -.6f * x;
                }
                fac->step(b, buses.data(), 6);
                for (int i = 0; i < 24; ++i) {
                    CHECK(isfinite(buses[12 * 24 + i]) && isfinite(buses[13 * 24 + i]));
                    CHECK(fabsf(buses[12 * 24 + i]) <= 5.f && fabsf(buses[13 * 24 + i]) <= 5.f);
                    peak = fmaxf(peak, fabsf(buses[12 * 24 + i]));
                }
            }
            CHECK(peak > .1f);
            CHECK(b->engine.reverbOn());
            const float *begin = b->engine.reverb.memoryBegin(),
                        *end = begin + b->engine.reverb.memoryFloats();
            CHECK(b->engine.reverb.memoryFloats() == PlateReverb::floatsNeeded(48000));
            CHECK(begin == dram.data() + 2 * (size_t)(seconds * 48000 + 6 * 48000));
            CHECK(end == dram.data() + words);
            for (const float *f = begin; f < end; ++f)
                CHECK(*f != 12345.f && isfinite(*f)); // cleared by the engine, then in use
            for (size_t i = 0; i < guard; ++i)
                CHECK(dram[words + i] == 12345.f);
            fac->draw(b);
        }
        std::puts("PASS R2 reverb memory: last block of the requested DRAM for 8/16/32 s, cleared "
                  "by the engine, guard words behind it untouched with SPACE 60 / Wash 50");
    }
    std::vector<uint64_t> s((r.sram + 7) / 8), m((r.dram + 7) / 8);
    _NT_algorithmMemoryPtrs ptr{(uint8_t *)s.data(), (uint8_t *)m.data(), nullptr, nullptr};
    auto *a = fac->construct(ptr, r, &spec);
    std::vector<int16_t> v(pCount);
    for (int i = 0; i < pCount; ++i)
        v[i] = a->parameters[i].def;
    a->v = v.data();
    v[pMix] = 0;
    for (int n : {4, 24, 32, 64}) {
        std::vector<float> buses(kNT_lastBus * n);
        for (int i = 0; i < n; ++i) {
            buses[i] = .4f;
            buses[n + i] = -.2f;
        }
        v[pOutputMode] = 1;
        fac->step(a, buses.data(), n / 4);
        for (int i = 0; i < n; ++i)
            CHECK(isfinite(buses[12 * n + i]));
        v[pOutL] = 2;
        v[pOutR] = 1;
        fac->step(a, buses.data(), n / 4);
        v[pOutL] = 0;
        v[pOutR] = 0;
        fac->step(a, buses.data(), n / 4);
        v[pInL] = 0;
        v[pInR] = 64;
        fac->step(a, buses.data(), n / 4);
        v[pOutL] = 13;
        v[pOutR] = 14;
    }
    // Establish true dry bypass after smoothing, then assert channel values under aliasing.
    v[pInL] = 1;
    v[pInR] = 2;
    v[pOutL] = 2;
    v[pOutR] = 1;
    v[pOutputMode] = 1;
    std::vector<float> z(kNT_lastBus * 24);
    for (int k = 0; k < 1000; ++k) {
        for (int i = 0; i < 24; ++i) {
            z[i] = .4f;
            z[24 + i] = -.2f;
        }
        fac->step(a, z.data(), 6);
    }
    CHECK(fabsf(z[0] + .2f) < 1e-5f);
    CHECK(fabsf(z[24] - .4f) < 1e-5f);
    v[pOutL] = 13;
    v[pOutR] = 13;
    v[pOutputMode] = 0;
    for (int i = 0; i < 24; ++i) {
        z[i] = .4f;
        z[24 + i] = -.2f;
        z[12 * 24 + i] = 1;
    }
    fac->step(a, z.data(), 6);
    CHECK(fabsf(z[12 * 24] - 1.1f) < 1e-5f);
    v[pInL] = 0;
    v[pInR] = 0;
    v[pOutputMode] = 1;
    fac->step(a, z.data(), 6);
    CHECK(fabsf(z[12 * 24]) < 1e-5f);
    fac->draw(a);
    std::printf("PASS adapter: factory, routing, blocks 4/24/32/64; state %u bytes on host; DRAM "
                "%u bytes (8s loop)\n",
                r.sram, r.dram);
}
void soak() {
    Fixture f(32000);
    f.e.c.repeat = .8f;
    f.e.c.chaos = .8f;
    f.e.c.record = true;
    f.e.c.feedback = 1.10f;
    f.e.prepare();
    double sum = 0;
    for (int i = 0; i < 32000 * 60 * 20; ++i) {
        auto y = f.e.process({sinf(i * .01f) * 2, cosf(i * .013f) * 2});
        CHECK(isfinite(y.l) && isfinite(y.r));
        sum += fabsf(y.l);
    }
    f.guards();
    CHECK(sum > 1);
    std::puts("PASS soak: 20 simulated audio minutes at 32 kHz");
}
int main(int argc, char **) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    loopTests();
    delayTests();
    rhythmTests();
    clockTests();
    clockLossTests();
    engineTests();
    quantizedTests();
    longSlowTest();
    adapterTests();
    if (argc > 1)
        soak();
    std::printf("ALL PASS: %d assertions\n", checks);
}
