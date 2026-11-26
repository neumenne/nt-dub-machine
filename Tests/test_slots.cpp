// Host tests for build b9: user slots "User 1-4" (parameters SOUND and "Save to", the slots in
// the NT preset JSON) and the smoothed Ping pong. Everything runs through the real adapter
// (Source/main.cpp) with the firmware replaced by Tests/nt_fake.h.
// Build with -ffp-contract=off: T12 compares with the frozen b8 engine (Tests/refb8) bit by bit.
//
// A plain run is the short form (sanitizer build). --soak runs the long forms at -O2: the
// 10,000-operation soak, the full click table, the CPU estimate, and it writes listening
// files to Tests/out/b9_*.wav.
//
// A failed expectation is printed and counted and the run continues; the exit status is 1 if
// anything failed. "REPORT" lines are measurements or observations without a pass criterion
// (mostly: what happens under an assumption about the firmware that only the device can settle).
// Levels in volts. Two host models are used throughout: a value written with
// NT_setParameterFromAudio is visible in v[] at once ("delay 0"), or from the next block on
// ("delay 1").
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

// ---- what a recall may touch, written down independently of the table in main.cpp -----------
static bool sound[pCount];
static void classify() {
    static const char *const names[23] = {
        "LOOP",         "REPEAT",   "DRIFT",          "DUB DELAY", "CHAOS",        "MIX",
        "TONE",         "SPACE",    "Feedback",       "Lowpass",   "Highpass",     "Delay division",
        "Ping pong",    "Stereo width", "Filter type", "Resonance", "Saturation",  "Reverb decay",
        "Damping",      "Wash",     "Density",        "Complexity", "Seed"};
    for (int i = 0; i < pCount; ++i) {
        sound[i] = false;
        for (const char *n : names)
            if (std::strcmp(parameters[i].name, n) == 0)
                sound[i] = true;
    }
}
static int16_t inRange(int value, int i) {
    const _NT_parameter &q = parameters[i];
    return (int16_t)(value < q.min ? q.min : (value > q.max ? q.max : value));
}
// What a recall must write for parameter i from a slot holding count values.
static int16_t wanted(const int16_t *stored, int count, int i) {
    return inRange(i < count ? stored[i] : parameters[i].def, i);
}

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
    fake::Instance host;
    std::vector<float> buses;
    int frames;
    long pos = 0; // samples processed
    float outL[64], outR[64];
    float peak = 0;
    long bad = 0; // output samples that are not finite or above 5 V
    long saves = 0, loads = 0, inits = 0, empties = 0, lastSavePos = -1;
    Source source = kSilence;
    Rng noise{4711};
    Unit(const Unit &) = delete;
    explicit Unit(int delay, int blockFrames = 24, int32_t loopSeconds = 8) : frames(blockFrames) {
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
        host.algorithm = a;
        host.v = v;
        host.table = parameters;
        host.numParameters = pCount;
        host.delay = delay;
        static int32_t nextIndex = 5; // every instance has its own place in the preset
        host.index = nextIndex = nextIndex >= 30 ? 5 : nextIndex + 1;
        for (fake::Instance *other : fake::instances)
            CHECK(other->index != host.index);
        fake::attach(&host);
    }
    ~Unit() {
        fake::detach(&host);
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
        host.beginBlock();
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
        }
        if (a->messageLeft == seconds(2.f)) { // a message was raised in this block
            if (a->message == kSavedMessage) {
                ++saves;
                lastSavePos = pos;
            } else if (a->message == kLoadedMessage)
                ++loads;
            else if (a->message == kInitMessage)
                ++inits;
            else if (a->message == kEmptyMessage)
                ++empties;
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
    bool quiet() const {
        return a->recall < 0 && host.pending.empty();
    }
    // Runs at least one block, then until no recall is running and every write has landed.
    // Returns the blocks used, or -1 if that never happens.
    int settle(int limit = 40) {
        for (int k = 1; k <= limit; ++k) {
            block();
            if (quiet())
                return k;
        }
        return -1;
    }
    void pastLatch() {
        run(blocksFor(.5) + 2);
    }
    std::string bottomLine() {
        fake::drawn.clear();
        fac->draw(a);
        return fake::lineAt(60);
    }
};

// What the plug-in asked the host to do from call number `from` on.
struct Audit {
    int savePairs = 0;   // "Save to" back to 0 followed by SOUND to a user slot, same block
    int soundWrites = 0; // writes to sound parameters
    int other = 0;       // anything else: never allowed
    int maxPerBlock = 0;
    int wrongIndex = 0;
};
static Audit audit(const Unit &u, size_t from = 0) {
    Audit r;
    const std::vector<fake::Call> &c = u.host.calls;
    long block = -1;
    int inBlock = 0;
    for (size_t k = from; k < c.size(); ++k) {
        if (c[k].block != block) {
            block = c[k].block;
            inBlock = 0;
        }
        r.maxPerBlock = std::max(r.maxPerBlock, ++inBlock);
        r.wrongIndex += c[k].algorithm != (uint32_t)u.host.index;
        if (c[k].parameter == pSaveTo && c[k].value == 0 && k + 1 < c.size() &&
            c[k + 1].block == block && c[k + 1].parameter == pSound &&
            c[k + 1].value >= kSoundUser1 && c[k + 1].value <= kSoundLast) {
            ++r.savePairs;
            ++k;
            r.maxPerBlock = std::max(r.maxPerBlock, ++inBlock);
            r.wrongIndex += c[k].algorithm != (uint32_t)u.host.index;
        } else if (c[k].parameter >= 0 && c[k].parameter < pCount && sound[c[k].parameter]) {
            ++r.soundWrites;
        } else {
            ++r.other;
        }
    }
    return r;
}
static bool cleanHost(const Unit &u) {
    return u.host.faults == 0 && fake::strayCalls == 0;
}
static bool noDuplicates(const Unit &u, size_t from) {
    bool seen[pCount] = {};
    for (size_t k = from; k < u.host.calls.size(); ++k) {
        int p = u.host.calls[k].parameter;
        if (p < 0 || p >= pCount || seen[p])
            return false;
        seen[p] = true;
    }
    return true;
}
static void randomValues(int16_t *v, Rng &r, const int16_t *differFrom = nullptr) {
    for (int i = 0; i < pCount; ++i) {
        if (i == pSound || i == pSaveTo)
            continue;
        const _NT_parameter &q = parameters[i];
        do
            v[i] = (int16_t)r.range(q.min, q.max);
        while (differFrom && q.min < q.max && v[i] == differFrom[i]);
    }
}
// Sets "Save to" and runs until the save fires. Returns the number of blocks that saw the value
// before the block that saved (0.25 s worth), or -1 if nothing was saved within the limit.
// Waits first until the plug-in has armed itself (see below).
static int saveTo(Unit &u, int slot, int limit = -1) {
    // "Save to" is armed by "-" seen outside the 0.5 s latch (after construct, a preset load or
    // the previous save): wait for that first, as a user would.
    u.v[pSaveTo] = 0;
    for (int k = 0; k < u.blocksFor(.5) + 8 && !u.a->saveArmed; ++k)
        u.block();
    long before = u.saves;
    u.v[pSaveTo] = (int16_t)slot;
    if (limit < 0)
        limit = u.blocksFor(.25) + 20;
    for (int k = 0; k < limit; ++k) {
        u.block();
        if (u.saves != before) {
            // Let the two writes land, and let the plug-in see "-" once (that re-arms it).
            u.block();
            for (int m = 0; m < 16 && !u.host.pending.empty(); ++m)
                u.block();
            return k;
        }
    }
    return -1;
}
static bool slotIs(const Unit &u, int slot, const int16_t *values, int count) {
    if (u.a->slots.count(slot) != count)
        return false;
    for (int i = 0; i < count; ++i)
        if (u.a->slots.value(slot, i) != values[i])
            return false;
    return true;
}

// ---- preset JSON helpers -----------------------------------------------------------------------
static void toJson(Unit &u, fake::Json &j) {
    j.start();
    _NT_jsonStream stream(&j);
    u.fac->serialise(u.a, stream);
}
static bool fromJson(Unit &u, fake::Json &j) {
    j.calls = 0;
    _NT_jsonParse parse(&j, 0);
    return u.fac->deserialise(u.a, parse);
}
static const char *const kSlotMember[4] = {"dubU1", "dubU2", "dubU3", "dubU4"};
static void addSlot(fake::Json &j, int slot, const int16_t *values, int n) {
    j.name(kSlotMember[slot]);
    j.array(n);
    for (int i = 0; i < n; ++i)
        j.integer(values[i]);
}
// The top-level member `name` as a list of integers. False if absent or not a flat int array.
static bool findArray(const fake::Json &j, const char *name, std::vector<int> &out) {
    out.clear();
    if (j.t.empty() || j.t[0].type != fake::Token::kObject)
        return false;
    int i = 1;
    for (int m = 0; m < j.t[0].n; ++m) {
        if ((size_t)i >= j.t.size() || j.t[(size_t)i].type != fake::Token::kName)
            return false;
        bool hit = j.t[(size_t)i].s == name;
        int next = fake::skipValue(j, i + 1);
        if (next < 0)
            return false;
        if (hit) {
            const fake::Token &arr = j.t[(size_t)i + 1];
            if (arr.type != fake::Token::kArray || next != i + 2 + arr.n)
                return false;
            for (int k = 0; k < arr.n; ++k) {
                if (j.t[(size_t)(i + 2 + k)].type != fake::Token::kInt)
                    return false;
                out.push_back(j.t[(size_t)(i + 2 + k)].n);
            }
            return true;
        }
        i = next;
    }
    return false;
}
static bool sameTokens(const fake::Json &a, const fake::Json &b) {
    if (a.t.size() != b.t.size())
        return false;
    for (size_t k = 0; k < a.t.size(); ++k)
        if (a.t[k].type != b.t[k].type || a.t[k].n != b.t[k].n || a.t[k].s != b.t[k].s)
            return false;
    return true;
}

// =================================================================================================
// T1: the class table, and no recall ever writes anything but a sound parameter.
static void classTableTest() {
    begin("T1");
    int count = 0, byPage = 0;
    bool onSoundPage[pCount] = {};
    for (uint32_t pg = 0; pg < parameterPages.numPages; ++pg) {
        const _NT_parameterPage &page = parameterPages.pages[pg];
        bool soundPage = !std::strcmp(page.name, "Performance") ||
                         !std::strcmp(page.name, "Dub Delay") || !std::strcmp(page.name, "Reverb") ||
                         !std::strcmp(page.name, "Rhythm");
        for (int k = 0; k < page.numParams; ++k)
            if (soundPage && page.params[k] != pSound)
                onSoundPage[page.params[k]] = true;
    }
    for (int i = 0; i < pCount; ++i) {
        count += sound[i];
        byPage += onSoundPage[i];
        EXPECT(isSound[i] == sound[i]);      // the table in main.cpp against the list of 23 names
        EXPECT(onSoundPage[i] == sound[i]);  // and against the pages
    }
    EXPECT(count == 23 && byPage == 23);
    EXPECT(!sound[pSound] && !sound[pSaveTo] && !sound[pSpeed] && !sound[pBpm] && !sound[pInL]);
    // 300 recalls from random slots into random current values, both host models. Every call
    // made during a recall must target a sound parameter of this instance, with the offset.
    long writes = 0;
    for (int delay = 0; delay < 2; ++delay) {
        Unit u(delay);
        Rng r(100 + (uint32_t)delay);
        int16_t stored[4][pCount];
        fake::Json j;
        j.name("dubUv");
        j.integer(1);
        for (int k = 0; k < 4; ++k) {
            randomValues(stored[k], r);
            stored[k][pSound] = stored[k][pSaveTo] = 0;
            addSlot(j, k, stored[k], pCount);
        }
        CHECK(fromJson(u, j));
        u.pastLatch();
        for (int n = 0; n < 150; ++n) {
            randomValues(u.v, r);
            int16_t before[pCount];
            std::memcpy(before, u.v, sizeof before);
            int target = kSoundInit + (n % 5 == 0 ? 0 : r.range(1, 4));
            if (target == u.v[pSound])
                target = target == kSoundLast ? kSoundInit : target + 1;
            size_t mark = u.host.calls.size();
            u.v[pSound] = (int16_t)target;
            EXPECT(u.settle() > 0);
            Audit q = audit(u, mark);
            EXPECT(q.other == 0 && q.savePairs == 0 && q.wrongIndex == 0);
            writes += q.soundWrites;
            for (int i = 0; i < pCount; ++i) {
                if (i == pSound)
                    continue;
                if (sound[i])
                    EXPECT(u.v[i] == (target == kSoundInit
                                          ? parameters[i].def
                                          : wanted(stored[target - kSoundUser1], pCount, i)));
                else
                    EXPECT(u.v[i] == before[i]); // routing, transport, looper, Save to
            }
        }
        EXPECT(cleanHost(u) && u.guardsIntact() && u.saves == 0);
    }
    EXPECT(writes > 3000);
    std::printf("     300 recalls (Init and User 1-4, both host models): %ld host writes, all to the "
                "23 sound parameters, algorithm index and parameter offset correct\n",
                writes);
    verdict("23 sound parameters (table = name list = pages); a recall writes nothing else");
}

// =================================================================================================
// T2: save -> change everything -> recall, for each of the four slots.
static void roundTripTest() {
    begin("T2");
    for (int delay : {0, 1, 3}) {
        Unit u(delay);
        Rng r(200 + (uint32_t)delay);
        int16_t saved[4][pCount];
        int fired = -1;
        for (int k = 0; k < 4; ++k) {
            randomValues(u.v, r);
            u.run(3);
            std::memcpy(saved[k], u.v, sizeof saved[k]);
            saved[k][pSaveTo] = (int16_t)(k + 1); // the slot holds what v[] was when it fired
            fired = saveTo(u, k + 1);
            EXPECT(fired == u.blocksFor(.25));
            EXPECT(slotIs(u, k, saved[k], pCount));
            EXPECT(u.v[pSaveTo] == 0 && u.v[pSound] == kSoundUser1 + k);
            for (int i = 0; i < pCount; ++i)
                if (i != pSound && i != pSaveTo)
                    EXPECT(u.v[i] == saved[k][i]); // saving changes nothing else
            EXPECT(u.bottomLine() == std::string("SAVED U") + (char)('1' + k) + " - SAVE PRESET");
        }
        EXPECT(u.saves == 4);
        u.pastLatch();
        for (int round = 0; round < 3; ++round)
            for (int k = 0; k < 4; ++k) {
                int16_t changed[pCount];
                randomValues(u.v, r, saved[k]);
                std::memcpy(changed, u.v, sizeof changed);
                size_t mark = u.host.calls.size();
                u.run(4);
                EXPECT(u.host.calls.size() == mark); // hand edits alone trigger nothing
                // Recall: via Init when SOUND already shows this slot.
                if (u.v[pSound] == kSoundUser1 + k) {
                    u.v[pSound] = kSoundInit;
                    EXPECT(u.settle() > 0);
                    for (int i = 0; i < pCount; ++i)
                        if (sound[i])
                            EXPECT(u.v[i] == parameters[i].def);
                    EXPECT(u.bottomLine() == "SOUND INIT");
                }
                u.v[pSound] = (int16_t)(kSoundUser1 + k);
                int blocks = u.settle();
                EXPECT(blocks > 0 && blocks <= 3 + delay);
                for (int i = 0; i < pCount; ++i) {
                    if (i == pSound || i == pSaveTo)
                        continue;
                    if (sound[i])
                        EXPECT(u.v[i] == saved[k][i]);
                    else
                        EXPECT(u.v[i] == changed[i]);
                }
                EXPECT(u.v[pSound] == kSoundUser1 + k && u.v[pSaveTo] == 0);
                EXPECT(u.bottomLine() == std::string("LOADED U") + (char)('1' + k));
                for (int m = 0; m < 4; ++m) // recalling never alters a slot
                    EXPECT(slotIs(u, m, saved[m], pCount));
            }
        Audit q = audit(u);
        EXPECT(q.savePairs == 4 && q.other == 0 && q.wrongIndex == 0 && q.maxPerBlock <= 8);
        EXPECT(cleanHost(u) && u.guardsIntact() && u.saves == 4 && u.bad == 0);
        std::printf("     host delay %d block(s): 4 slots saved (save fires %d blocks = %.3f s after "
                    "the value appears), 12 recalls exact, %d sound writes\n",
                    delay, fired, fired * 24.0 / kSr, q.soundWrites);
    }
    verdict("save, change all 41 other parameters, recall: sound parameters back exactly, the "
            "rest untouched (host delay 0, 1 and 3 blocks)");
}

// =================================================================================================
// T3: an empty slot does nothing.
static void emptySlotTest() {
    begin("T3");
    for (int delay = 0; delay < 2; ++delay) {
        Unit u(delay);
        Rng r(300);
        u.pastLatch();
        randomValues(u.v, r);
        int16_t before[pCount];
        std::memcpy(before, u.v, sizeof before);
        for (int k = 0; k < 4; ++k) {
            u.v[pSound] = (int16_t)(kSoundUser1 + k);
            u.block();
            EXPECT(u.a->message == kEmptyMessage && u.a->messageSlot == k + 1 && u.a->recall < 0);
            EXPECT(u.bottomLine() == std::string("U") + (char)('1' + k) + " EMPTY");
            u.run(10);
            EXPECT(u.host.calls.empty());
            for (int i = 0; i < pCount; ++i)
                if (i != pSound)
                    EXPECT(u.v[i] == before[i]);
        }
        EXPECT(u.empties == 4 && u.loads == 0 && u.inits == 0);
        // The note stays two seconds, then the normal bottom line is back.
        u.run(u.blocksFor(2.0) - 12);
        EXPECT(u.bottomLine() == "U4 EMPTY");
        u.run(3);
        std::string normal = u.bottomLine();
        EXPECT(normal == "RUN" || normal == "STOP / TAILS" || normal == "LOOP LENGTH LIMITED");
        // Values SOUND cannot take on this build (0-6 are reserved, the rest is nonsense).
        static const int odd[] = {0, 3, 6, 12, 100, -1, 32767, -32768};
        long messages = u.empties + u.loads + u.inits + u.saves;
        for (int value : odd) {
            u.v[pSound] = (int16_t)value;
            u.run(5);
            EXPECT(u.a->recall < 0);
        }
        EXPECT(u.host.calls.empty() && messages == u.empties + u.loads + u.inits + u.saves);
        for (int i = 0; i < pCount; ++i)
            if (i != pSound)
                EXPECT(u.v[i] == before[i]);
        EXPECT(cleanHost(u) && u.guardsIntact());
    }
    verdict("empty slot and out-of-range SOUND values: zero host calls, nothing changes, "
            "\"U<n> EMPTY\" for 2 s");
}

// =================================================================================================
// T4: the latch. A preset whose SOUND is not Init must load without a recall.
struct LatchResult {
    size_t calls;
    bool untouched;
    long loads;
};
// values arrive before block valuesAt (0 = present from the first block); deserialise is called
// before block parseAt (-1 = never). Slot 2 holds S; the preset holds P with SOUND = User 2.
static LatchResult latchScenario(int delay, int frames, int valuesAt, int parseAt,
                                 const int16_t *S, const int16_t *P, double seconds) {
    Unit u(delay, frames);
    fake::Json j;
    j.name("dubUv");
    j.integer(1);
    addSlot(j, 1, S, pCount);
    int blocks = u.blocksFor(seconds);
    for (int b = 0; b < blocks; ++b) {
        if (b == valuesAt)
            std::memcpy(u.v, P, sizeof(int16_t) * pCount);
        if (b == parseAt)
            CHECK(fromJson(u, j));
        u.block();
    }
    LatchResult res;
    res.calls = u.host.calls.size();
    res.untouched = std::memcmp(u.v, P, sizeof(int16_t) * pCount) == 0;
    res.loads = u.loads;
    CHECK(cleanHost(u) && u.guardsIntact());
    return res;
}
static void latchTest() {
    begin("T4");
    Rng r(400);
    int16_t S[pCount], P[pCount];
    randomValues(S, r);
    S[pSound] = S[pSaveTo] = 0;
    randomValues(P, r, S);
    P[pSound] = kSoundUser1 + 1;
    P[pSaveTo] = 0;
    for (int delay = 0; delay < 2; ++delay) {
        // Values and JSON present from the first block.
        LatchResult q = latchScenario(delay, 24, 0, 0, S, P, 3.0);
        EXPECT(q.calls == 0 && q.untouched && q.loads == 0);
        // Values arrive some blocks after construct; JSON before, with, or after them.
        static const int late[] = {1, 2, 5, 50, 500, 990};
        for (int at : late) {
            q = latchScenario(delay, 24, at, 0, S, P, 3.0);
            EXPECT(q.calls == 0 && q.untouched && q.loads == 0);
            q = latchScenario(delay, 24, at, at, S, P, 3.0);
            EXPECT(q.calls == 0 && q.untouched && q.loads == 0);
            q = latchScenario(delay, 24, at, at + 7, S, P, 3.0);
            EXPECT(q.calls == 0 && q.untouched && q.loads == 0);
        }
        // JSON long after the values (the latch of construct has run out by then): SOUND was
        // followed while the slot was still empty, so nothing is recalled either.
        q = latchScenario(delay, 24, 3, 2000, S, P, 3.0);
        EXPECT(q.calls == 0 && q.untouched && q.loads == 0);
        // No JSON at all (a preset from b8 or older): the slot is empty.
        q = latchScenario(delay, 24, 3, -1, S, P, 3.0);
        EXPECT(q.calls == 0 && q.untouched);
        // Other block sizes: the latch is counted in samples.
        for (int frames : {4, 64}) {
            q = latchScenario(delay, frames, 2, 2, S, P, 2.0);
            EXPECT(q.calls == 0 && q.untouched && q.loads == 0);
        }
    }
    // Where the protection ends: values that arrive later than the latch are a SOUND change.
    int lastSafe = -1, firstRecall = -1;
    for (int at = 980; at <= 1020; ++at) {
        LatchResult q = latchScenario(0, 24, at, 0, S, P, 1.5);
        if (q.calls == 0 && q.untouched)
            lastSafe = at;
        else if (firstRecall < 0)
            firstRecall = at;
    }
    EXPECT(lastSafe >= 999 && firstRecall == lastSafe + 1);
    std::printf("     REPORT latch length: preset values that reach v[] up to block %d (%.4f s) "
                "after construct / deserialise are safe; from block %d on SOUND = User n counts as "
                "a turn of the knob and the slot is recalled over the preset's values. Whether the "
                "NT ever lets step() run that long before the values are in v[] is a device "
                "question.\n",
                lastSafe, lastSafe * 24.0 / kSr, firstRecall);
    // After the latch a change does recall; a preset with SOUND = Init never recalls, however
    // late its values arrive.
    for (int delay = 0; delay < 2; ++delay) {
        Unit u(delay);
        fake::Json j;
        j.name("dubUv");
        j.integer(1);
        addSlot(j, 1, S, pCount);
        std::memcpy(u.v, P, sizeof P);
        CHECK(fromJson(u, j));
        u.run(u.blocksFor(.5) - 1);
        EXPECT(u.host.calls.empty() && u.a->latch > 0);
        u.run(3);
        EXPECT(u.host.calls.empty() && u.a->latch == 0);
        u.v[pSound] = kSoundInit;
        EXPECT(u.settle() > 0 && u.inits == 1);
        for (int i = 0; i < pCount; ++i)
            if (sound[i])
                EXPECT(u.v[i] == parameters[i].def);
        u.v[pSound] = kSoundUser1 + 1;
        EXPECT(u.settle() > 0 && u.loads == 1);
        for (int i = 0; i < pCount; ++i)
            if (sound[i])
                EXPECT(u.v[i] == wanted(S, pCount, i));
            else if (i != pSound)
                EXPECT(u.v[i] == P[i]);
        EXPECT(cleanHost(u));
        Unit w(delay);
        int16_t Q[pCount];
        std::memcpy(Q, P, sizeof Q);
        Q[pSound] = kSoundInit;
        w.run(3000); // 1.5 s with the defaults, then the preset's values
        std::memcpy(w.v, Q, sizeof Q);
        w.run(3000);
        EXPECT(w.host.calls.empty() && std::memcmp(w.v, Q, sizeof Q) == 0);
    }
    // A turn of SOUND inside the latch is swallowed for good (reported, not judged).
    {
        Unit u(0);
        Rng q(401);
        u.run(2);
        randomValues(u.v, q);
        CHECK(saveTo(u, 1) >= 0);
        u.pastLatch();
        randomValues(u.v, q);
        CHECK(saveTo(u, 2) >= 0); // SOUND = User 2 now, latch running
        u.run(u.blocksFor(.2));
        size_t mark = u.host.calls.size();
        u.v[pSound] = kSoundUser1; // the user turns to User 1 0.2 s after saving
        u.run(u.blocksFor(2.0));
        bool swallowed = u.host.calls.size() == mark && u.loads == 0;
        std::printf("     REPORT a turn of SOUND within 0.5 s after a save (or a preset load): %s. "
                    "The display then shows User 1 while the sound of User 2 keeps playing, until "
                    "SOUND is turned away and back.\n",
                    swallowed ? "followed without a recall" : "recalled");
    }
    verdict("no recall within 0.5 s of construct / deserialise, also when the preset's values "
            "arrive later (up to 0.5 s); a change after the latch recalls");
}

// =================================================================================================
// T5: saving.
static void saveTest() {
    begin("T5");
    for (int delay = 0; delay < 2; ++delay)
        for (int frames : {4, 24, 32, 64}) {
            Unit u(delay, frames);
            Rng r(500 + (uint32_t)frames);
            randomValues(u.v, r);
            u.run(5);
            int16_t at[pCount];
            std::memcpy(at, u.v, sizeof at);
            at[pSaveTo] = 2;
            int fired = saveTo(u, 2);
            // Fires in the first block in which the value has rested 0.25 s.
            EXPECT(fired == (12000 + frames - 1) / frames);
            EXPECT(u.saves == 1 && slotIs(u, 1, at, pCount));
            EXPECT(u.v[pSaveTo] == 0 && u.v[pSound] == kSoundUser1 + 1);
            EXPECT(u.a->slots.empty(0) && u.a->slots.empty(2) && u.a->slots.empty(3));
            // No recall of itself: a knob moved right after saving stays where it was put, the
            // "SAVED" note is not replaced, nothing else is written for 2.5 s.
            size_t mark = u.host.calls.size();
            u.run(3);
            u.v[pMix] = (int16_t)(at[pMix] == 37 ? 38 : 37);
            u.v[pFeedback] = (int16_t)(at[pFeedback] == 11 ? 12 : 11);
            bool recallSeen = false;
            for (int b = 0; b < u.blocksFor(1.9); ++b) {
                u.block();
                recallSeen = recallSeen || u.a->recall >= 0;
            }
            EXPECT(u.bottomLine() == "SAVED U2 - SAVE PRESET");
            u.run(u.blocksFor(.6));
            EXPECT(!recallSeen && u.host.calls.size() == mark && u.loads == 0 && u.saves == 1);
            EXPECT(u.v[pMix] != at[pMix] && u.v[pFeedback] != at[pFeedback]);
            EXPECT(slotIs(u, 1, at, pCount));
            Audit q = audit(u);
            EXPECT(q.savePairs == 1 && q.soundWrites == 0 && q.other == 0 && q.maxPerBlock == 2);
            EXPECT(cleanHost(u) && u.guardsIntact());
            if (frames == 24)
                std::printf("     host delay %d: save fires in block %d after the value appears "
                            "(%.4f s), exactly once; no recall of itself\n",
                            delay, fired, fired * (double)frames / kSr);
        }
    // The host does not take "Save to" back (it stays on the slot): still one save only. A new
    // save needs "-" first.
    {
        Unit u(0);
        Rng r(510);
        randomValues(u.v, r);
        u.pastLatch();
        u.v[pSaveTo] = 3;
        for (int b = 0; b < u.blocksFor(2.0); ++b) {
            u.block();
            u.v[pSaveTo] = 3; // undo the spring-back
        }
        EXPECT(u.saves == 1);
        u.v[pSaveTo] = 4; // straight to another slot, never through "-"
        for (int b = 0; b < u.blocksFor(1.0); ++b) {
            u.block();
            u.v[pSaveTo] = 4;
        }
        EXPECT(u.saves == 1 && u.a->slots.empty(3));
        u.v[pSaveTo] = 0;
        u.block();
        EXPECT(saveTo(u, 4) == u.blocksFor(.25) && u.saves == 2);
    }
    // Already non-zero when the instance starts: never saves, also not after 5 s, also not when
    // it moves to another slot without passing "-".
    for (int delay = 0; delay < 2; ++delay) {
        Unit u(delay);
        u.v[pSaveTo] = 3;
        u.run(u.blocksFor(5.0));
        u.v[pSaveTo] = 1;
        u.run(u.blocksFor(2.0));
        EXPECT(u.saves == 0 && u.host.calls.empty());
        for (int k = 0; k < 4; ++k)
            EXPECT(u.a->slots.empty(k));
        u.v[pSaveTo] = 0;
        u.block();
        EXPECT(saveTo(u, 1) == u.blocksFor(.25)); // armed by "-"
    }
    // The same stuck value, but it reaches v[] a few blocks after construct (the host model T4
    // uses for SOUND). The slot must not be overwritten here either.
    for (int at : {1, 5, 100}) {
        Unit u(0);
        Rng r(520);
        int16_t S[pCount];
        randomValues(S, r);
        S[pSound] = S[pSaveTo] = 0;
        fake::Json j;
        j.name("dubUv");
        j.integer(1);
        addSlot(j, 2, S, pCount);
        CHECK(fromJson(u, j));
        u.run(at);              // step() runs on the defaults ("Save to" = "-")
        randomValues(u.v, r, S); // then the preset's values arrive, "Save to" stuck on User 3
        u.v[pSaveTo] = 3;
        u.run(u.blocksFor(2.0));
        EXPECT(u.saves == 0);
        EXPECT(slotIs(u, 2, S, pCount)); // the slot the preset carried is still what it was
        if (u.saves)
            std::printf("     ^ values arrive %d block(s) after construct with \"Save to\" = User 3: "
                        "saved %ld time(s), slot 3 of the loaded preset overwritten, SOUND set to "
                        "%d\n",
                        at, u.saves, u.v[pSound]);
    }
    // An instance that is already armed loads a preset whose "Save to" is stuck: deserialise
    // disarms it, whether the values arrive with it or some blocks later.
    for (int at : {0, 3, 200}) {
        Unit u(1);
        Rng r(525);
        int16_t S[pCount];
        randomValues(S, r);
        u.pastLatch();
        EXPECT(u.a->saveArmed);
        fake::Json j;
        addSlot(j, 2, S, pCount);
        CHECK(fromJson(u, j));
        u.run(at);
        randomValues(u.v, r, S);
        u.v[pSaveTo] = 3;
        u.run(u.blocksFor(2.0));
        EXPECT(u.saves == 0 && slotIs(u, 2, S, pCount) && u.host.calls.empty());
    }
    // Within 0.5 s after a save "-" does not arm yet; a second save needs "-" after that.
    {
        Unit u(0);
        u.pastLatch();
        CHECK(saveTo(u, 1) >= 0);
        u.v[pSaveTo] = 0;
        u.run(u.blocksFor(.1));
        u.v[pSaveTo] = 2; // 0.1 s after the first save
        u.run(u.blocksFor(1.0));
        EXPECT(u.saves == 1 && u.a->slots.empty(1));
        std::printf("     REPORT \"Save to\" set again within 0.5 s after a save (\"-\" only seen "
                    "inside the latch) does not save; it needs \"-\" once more after the 0.5 s.\n");
    }
    // Values that only pass. Each rests just under 0.25 s.
    for (int delay = 0; delay < 2; ++delay) {
        Unit u(delay);
        int rest = u.blocksFor(.25); // the value is seen by this many blocks: one too few
        for (int round = 0; round < 3; ++round)
            for (int value : {1, 2, 3, 4, 3, 2, 1, 0}) {
                u.v[pSaveTo] = (int16_t)value;
                u.run(rest);
            }
        EXPECT(u.saves == 0 && u.host.calls.empty());
        // One block more and it saves: the boundary is exactly 0.25 s.
        u.v[pSaveTo] = 2;
        u.run(rest + 1);
        EXPECT(u.saves == 1);
        u.v[pSaveTo] = 0;
        u.pastLatch();
        // Scrolling 1 -> 2 -> 3 -> 4 and resting on 4 saves User 4 only.
        for (int value : {1, 2, 3}) {
            u.v[pSaveTo] = (int16_t)value;
            u.run(u.blocksFor(.2));
        }
        u.v[pSaveTo] = 4;
        u.run(rest);
        EXPECT(u.saves == 1);
        u.run(1);
        EXPECT(u.saves == 2);
        u.run(3);
        EXPECT(u.a->slots.empty(0) && u.a->slots.empty(2) && !u.a->slots.empty(3));
    }
    // Values "Save to" cannot have: nothing happens.
    {
        Unit u(0);
        for (int value : {5, 64, -1, 32767, -32768}) {
            u.v[pSaveTo] = (int16_t)value;
            u.run(u.blocksFor(.6));
            u.v[pSaveTo] = 0;
            u.run(3);
        }
        EXPECT(u.saves == 0 && u.host.calls.empty() && u.guardsIntact());
    }
    // The host does not know the algorithm (NT_algorithmIndex = -1): no call with a bad index.
    {
        Unit u(0);
        Rng r(530);
        u.host.index = -1;
        randomValues(u.v, r);
        u.pastLatch();
        u.v[pSaveTo] = 2;
        u.run(u.blocksFor(1.0));
        EXPECT(u.saves == 1 && u.host.calls.empty() && fake::strayCalls == 0);
        u.v[pSaveTo] = 0;
        u.pastLatch();
        randomValues(u.v, r);
        u.v[pSound] = kSoundInit;
        u.run(3);
        u.v[pSound] = kSoundUser1 + 1;
        u.run(20);
        EXPECT(u.host.calls.empty() && fake::strayCalls == 0 && u.a->recall < 0);
    }
    // A save that falls into a running recall waits for it: the slot is never a mix.
    for (int delay = 0; delay < 2; ++delay)
        for (int early = 1; early < 4; ++early) {
            Unit u(delay);
            Rng r(540 + (uint32_t)early);
            int16_t A[pCount], B[pCount];
            randomValues(u.v, r);
            CHECK(saveTo(u, 1) >= 0);
            std::memcpy(A, u.v, sizeof A);
            u.pastLatch();
            u.v[pSound] = kSoundInit;
            CHECK(u.settle() > 0);
            randomValues(u.v, r, A);
            std::memcpy(B, u.v, sizeof B);
            // SOUND is turned to User 1 `early` blocks before "Save to" = User 3 has rested 0.25 s.
            u.v[pSaveTo] = 3;
            u.run(u.blocksFor(.25) - early);
            u.v[pSound] = kSoundUser1;
            u.run(40);
            EXPECT(u.saves == 2 && u.loads == 1);
            int mixed = 0;
            for (int i = 0; i < pCount; ++i)
                if (sound[i]) {
                    EXPECT(u.v[i] == A[i]); // the recall ran to its end
                    mixed += u.a->slots.value(2, i) != A[i];
                } else if (i != pSound && i != pSaveTo)
                    EXPECT(u.a->slots.value(2, i) == B[i]);
            EXPECT(mixed == 0 && u.a->slots.count(2) == pCount); // User 3 holds User 1's sound
            EXPECT(u.v[pSaveTo] == 0 && u.v[pSound] == kSoundUser1 + 2 && cleanHost(u));
        }
    verdict("a save fires once after 0.25 s, springs \"Save to\" back, sets SOUND, never recalls "
            "itself; stuck and passing values do not save");
}

// =================================================================================================
// T6: the slots in the preset JSON.
static void fuzzDocument(fake::Json &j, Rng &r) {
    using fake::Token;
    static const char *const names[] = {"dubU1", "dubU2", "dubU3", "dubU4", "dubUv",
                                        "dubU5", "dubU",  "dubU10", "x",    ""};
    static const int odd[] = {-1, 0, 1, 42, 43, 44, 63, 64, 65, 70, 1000, INT_MAX, INT_MIN};
    static const int numbers[] = {0, 1, -1, 32767, -32768, 32768, -32769, 100000, INT_MAX, INT_MIN};
    j.t.clear();
    j.calls = 0;
    auto anyInt = [&]() {
        return r.range(0, 3) ? r.range(-200, 200) : numbers[r.range(0, 9)];
    };
    auto anyToken = [&]() {
        Token::Type type = (Token::Type)r.range(0, 7);
        j.t.push_back({type, r.range(0, 5) ? r.range(-3, 80) : odd[r.range(0, 12)], 1.5f,
                       names[r.range(0, 9)]});
    };
    if (r.range(0, 9) == 0) { // pure noise
        for (int n = r.range(0, 60); n > 0; --n)
            anyToken();
        return;
    }
    int members = r.range(0, 8);
    j.t.push_back({Token::kObject, r.range(0, 5) ? members : odd[r.range(0, 12)], 0.f, ""});
    for (int m = 0; m < members; ++m) {
        if (r.range(0, 19))
            j.t.push_back({Token::kName, 0, 0.f, names[r.range(0, 9)]});
        switch (r.range(0, 9)) {
        case 0:
            j.integer(anyInt());
            break;
        case 1:
            j.string("text");
            break;
        case 2: // a nested object
            j.t.push_back({Token::kObject, 2, 0.f, ""});
            j.t.push_back({Token::kName, 0, 0.f, "a"});
            j.array(2);
            j.integer(1);
            j.integer(2);
            j.t.push_back({Token::kName, 0, 0.f, "dubU1"});
            j.t.push_back({Token::kNull, 0, 0.f, ""});
            break;
        case 3: // no value at all
            break;
        default: { // an array, sometimes lying about its length, sometimes with foreign elements
            int n = r.range(0, 3) ? r.range(0, 80) : pCount;
            j.array(r.range(0, 4) ? n : odd[r.range(0, 12)]);
            for (int k = 0; k < n; ++k) {
                if (r.range(0, 60) == 0)
                    anyToken();
                else
                    j.integer(anyInt());
            }
        }
        }
    }
    if (r.range(0, 3) == 0 && !j.t.empty()) // cut off
        j.t.resize((size_t)r.range(0, (int)j.t.size()));
}
static void jsonTest(bool soak) {
    begin("T6");
    Rng r(600);
    // Round trip into a fresh instance.
    for (int delay = 0; delay < 2; ++delay) {
        Unit a(delay), b(delay);
        int16_t saved[4][pCount];
        a.run(2);
        for (int k : {0, 2}) {
            randomValues(a.v, r);
            std::memcpy(saved[k], a.v, sizeof saved[k]); // SOUND as it was: Init, then User 1
            saved[k][pSaveTo] = (int16_t)(k + 1);
            CHECK(saveTo(a, k + 1) >= 0);
            a.pastLatch();
        }
        fake::Json j;
        toJson(a, j);
        EXPECT(j.faults == 0 && j.open.size() == 1); // well formed, every array closed
        // "dubUv": 1, then one flat array of 43 integers per used slot, in slot order.
        EXPECT(j.t.size() == 1 + 2 + 2 * (2 + pCount) && j.t[0].n == 3);
        EXPECT(j.t[1].type == fake::Token::kName && j.t[1].s == "dubUv");
        EXPECT(j.t[2].type == fake::Token::kInt && j.t[2].n == 1);
        EXPECT(j.t[3].s == "dubU1" && j.t[4].type == fake::Token::kArray && j.t[4].n == pCount);
        std::vector<int> list;
        for (int k : {0, 2}) {
            EXPECT(findArray(j, kSlotMember[k], list) && (int)list.size() == pCount);
            for (int i = 0; i < pCount && i < (int)list.size(); ++i)
                EXPECT(list[(size_t)i] == saved[k][i]);
        }
        EXPECT(!findArray(j, "dubU2", list) && !findArray(j, "dubU4", list));
        randomValues(b.v, r);
        EXPECT(fromJson(b, j));
        EXPECT(b.a->latch == seconds(.5f) && b.a->recall < 0);
        EXPECT(slotIs(b, 0, saved[0], pCount) && slotIs(b, 2, saved[2], pCount));
        EXPECT(b.a->slots.empty(1) && b.a->slots.empty(3));
        fake::Json again;
        toJson(b, again);
        EXPECT(sameTokens(j, again));
        b.pastLatch();
        for (int k : {0, 2}) {
            b.v[pSound] = (int16_t)(kSoundUser1 + k);
            EXPECT(b.settle() > 0);
            for (int i = 0; i < pCount; ++i)
                if (sound[i])
                    EXPECT(b.v[i] == saved[k][i]);
        }
        EXPECT(cleanHost(a) && cleanHost(b) && a.guardsIntact() && b.guardsIntact());
    }
    // Unknown members of every shape are skipped, before, between and after ours.
    {
        Unit u(0);
        int16_t S[pCount], T[pCount];
        randomValues(S, r);
        randomValues(T, r);
        S[pSound] = S[pSaveTo] = T[pSound] = T[pSaveTo] = 0;
        using fake::Token;
        fake::Json j;
        j.name("future");
        j.integer(5);
        j.name("text");
        j.string("dubU1");
        j.name("nested");
        j.array(3);
        j.integer(1);
        j.array(2);
        j.integer(2);
        j.integer(3);
        j.object(1);
        j.t.push_back({Token::kName, 0, 0.f, "dubU2"});
        j.integer(1);
        addSlot(j, 1, S, pCount);
        j.name("object");
        j.object(2);
        j.t.push_back({Token::kName, 0, 0.f, "a"});
        j.object(1);
        j.t.push_back({Token::kName, 0, 0.f, "dubU3"});
        j.array(2);
        j.integer(1);
        j.integer(2);
        j.t.push_back({Token::kName, 0, 0.f, "c"});
        j.t.push_back({Token::kNull, 0, 0.f, ""});
        j.name("dubUv");
        j.integer(1);
        j.name("flag");
        j.t.push_back({Token::kBool, 1, 0.f, ""});
        addSlot(j, 3, T, pCount);
        j.name("last");
        j.t.push_back({Token::kFloat, 0, 2.5f, ""});
        EXPECT(fromJson(u, j));
        EXPECT(slotIs(u, 1, S, pCount) && slotIs(u, 3, T, pCount));
        EXPECT(u.a->slots.empty(0) && u.a->slots.empty(2));
        // No version member, or a version this build does not know: the slots still load.
        for (int version : {-1, 0, 2, 999}) {
            Unit w(0);
            fake::Json k;
            if (version >= 0) {
                k.name("dubUv");
                k.integer(version);
            }
            addSlot(k, 0, S, pCount);
            EXPECT(fromJson(w, k) && slotIs(w, 0, S, pCount));
        }
        std::printf("     REPORT \"dubUv\" is read and ignored: a preset written by a later format "
                    "(dubUv 2, 999) or without the member loads its arrays as format 1.\n");
    }
    // Arrays shorter and longer than this build's 43 values. A second slot follows each time: it
    // only loads correctly if the first array was consumed completely.
    {
        int16_t next[pCount];
        randomValues(next, r);
        next[pSound] = next[pSaveTo] = 0;
        static const int lengths[] = {0, 1, 6, 17, 18, 26, 33, 34, 37, 41, 42, 43, 44, 63, 64, 65, 70, 200};
        for (int n : lengths) {
            Unit u(0);
            std::vector<int16_t> values((size_t)n + 1);
            for (int i = 0; i < n; ++i) // in range where the parameter exists, a pattern beyond
                values[(size_t)i] = i < pCount && i != pSound && i != pSaveTo
                                        ? (int16_t)r.range(parameters[i].min, parameters[i].max)
                                        : (int16_t)(1000 + i);
            fake::Json j;
            j.name("dubUv");
            j.integer(1);
            addSlot(j, 0, values.data(), n);
            addSlot(j, 1, next, pCount);
            EXPECT(fromJson(u, j));
            int kept = n < 64 ? n : 64;
            EXPECT(slotIs(u, 0, values.data(), kept));
            EXPECT(slotIs(u, 1, next, pCount));
            randomValues(u.v, r);
            int16_t before[pCount];
            std::memcpy(before, u.v, sizeof before);
            u.pastLatch();
            u.v[pSound] = kSoundUser1;
            EXPECT(u.settle() > 0);
            for (int i = 0; i < pCount; ++i) {
                if (i == pSound)
                    continue;
                if (n == 0 || !sound[i]) // an empty array is an empty slot
                    EXPECT(u.v[i] == before[i]);
                else // stored value, or the default for what the saving build did not have
                    EXPECT(u.v[i] == (i < kept ? values[(size_t)i] : parameters[i].def));
            }
            EXPECT(n == 0 ? u.empties == 1 : u.loads == 1);
            // What is written back: the kept values, never more than 64.
            fake::Json out;
            toJson(u, out);
            std::vector<int> list;
            EXPECT(out.faults == 0);
            EXPECT(findArray(out, "dubU1", list) == (n > 0) && (int)list.size() == kept);
            EXPECT(cleanHost(u) && u.guardsIntact());
        }
        std::printf("     arrays of 0 to 200 values: consumed completely, at most 64 kept; sound "
                    "parameters beyond a short array (33 = a slot from before TONE, 37 = before "
                    "the reverb) recall as their defaults\n");
    }
    // Out-of-range values are clamped when recalled; nothing out of range reaches the host.
    {
        static const int wild[] = {32767, -32768, 100000, -100000, INT_MAX, INT_MIN, 12, -12};
        for (int value : wild) {
            Unit u(0);
            fake::Json j;
            j.name("dubU3");
            j.array(pCount);
            for (int i = 0; i < pCount; ++i)
                j.integer(value);
            EXPECT(fromJson(u, j));
            for (int i = 0; i < pCount; ++i) // kept as a 16-bit value
                EXPECT(u.a->slots.value(2, i) == (value > 32767 ? 32767 : (value < -32768 ? -32768 : value)));
            randomValues(u.v, r);
            u.pastLatch();
            u.v[pSound] = kSoundUser1 + 2;
            EXPECT(u.settle() > 0);
            for (int i = 0; i < pCount; ++i)
                if (sound[i])
                    EXPECT(u.v[i] == inRange(value > 32767 ? 32767 : (value < -32768 ? -32768 : value), i));
            EXPECT(u.host.faults == 0); // the fake counts every value outside min..max
        }
    }
    // Slots that are not in the JSON are empty afterwards.
    {
        Unit u(0);
        u.run(2);
        for (int k = 1; k <= 4; ++k) {
            randomValues(u.v, r);
            CHECK(saveTo(u, k) >= 0);
        }
        int16_t S[pCount];
        randomValues(S, r);
        fake::Json j;
        j.name("dubUv");
        j.integer(1);
        addSlot(j, 1, S, pCount);
        EXPECT(fromJson(u, j));
        EXPECT(u.a->slots.empty(0) && slotIs(u, 1, S, pCount) && u.a->slots.empty(2) &&
               u.a->slots.empty(3));
        fake::Json none; // an object without members
        EXPECT(fromJson(u, none));
        for (int k = 0; k < 4; ++k)
            EXPECT(u.a->slots.empty(k));
        // The same slot twice: the last one counts.
        int16_t T[pCount];
        randomValues(T, r);
        fake::Json twice;
        addSlot(twice, 0, S, pCount);
        addSlot(twice, 0, T, 40);
        EXPECT(fromJson(u, twice) && slotIs(u, 0, T, 40));
        // A recall that is running when a preset loads is dropped.
        u.pastLatch();
        randomValues(u.v, r, T);
        u.v[pSound] = kSoundUser1;
        u.block();
        EXPECT(u.a->recall >= 0);
        EXPECT(fromJson(u, twice));
        EXPECT(u.a->recall < 0 && u.a->latch == seconds(.5f));
        size_t mark = u.host.calls.size();
        u.run(u.blocksFor(1.0));
        EXPECT(u.host.calls.size() == mark);
    }
    // Parser failures: false, no crash, the instance keeps working.
    {
        using fake::Token;
        int16_t S[pCount], old[4][pCount];
        randomValues(S, r);
        struct Broken {
            const char *what;
            fake::Json j;
        };
        std::vector<Broken> broken(8);
        broken[0].what = "no tokens at all";
        broken[0].j.t.clear();
        broken[1].what = "top level is an array";
        broken[1].j.t.clear();
        broken[1].j.array(0);
        broken[2].what = "dubU2 is a number";
        addSlot(broken[2].j, 0, S, pCount);
        broken[2].j.name("dubU2");
        broken[2].j.integer(5);
        broken[3].what = "a string inside dubU2";
        addSlot(broken[3].j, 0, S, pCount);
        addSlot(broken[3].j, 1, S, pCount);
        broken[3].j.t[broken[3].j.t.size() - 20] = {Token::kString, 0, 0.f, "x"};
        broken[4].what = "document ends inside dubU2";
        addSlot(broken[4].j, 0, S, pCount);
        addSlot(broken[4].j, 1, S, pCount);
        broken[4].j.t.resize(broken[4].j.t.size() - 30);
        broken[5].what = "dubUv is a string";
        broken[5].j.name("dubUv");
        broken[5].j.string("one");
        addSlot(broken[5].j, 0, S, pCount);
        broken[6].what = "more members announced than present";
        addSlot(broken[6].j, 0, S, pCount);
        broken[6].j.t[0].n = 3;
        broken[7].what = "an unknown member without a value";
        addSlot(broken[7].j, 0, S, pCount);
        broken[7].j.name("x");
        for (Broken &b : broken) {
            Unit u(0);
            u.run(2);
            for (int k = 0; k < 4; ++k) {
                randomValues(u.v, r);
                std::memcpy(old[k], u.v, sizeof old[k]);
                old[k][pSaveTo] = (int16_t)(k + 1);
                CHECK(saveTo(u, k + 1) >= 0);
            }
            u.pastLatch();
            bool ok = fromJson(u, b.j);
            EXPECT(!ok);
            EXPECT(u.a->latch == seconds(.5f) && u.a->recall < 0);
            char state[5] = "....";
            for (int k = 0; k < 4; ++k)
                state[k] = slotIs(u, k, old[k], pCount) ? 'o' : (slotIs(u, k, S, pCount) ? 'n' : (u.a->slots.empty(k) ? '-' : '?'));
            std::printf("     REPORT deserialise returns false (%s): slots 1-4 afterwards %s "
                        "(o = as before the call, n = from the document, - = empty)\n",
                        b.what, state);
            for (int k = 0; k < 4; ++k)
                EXPECT(state[k] != '?'); // never a half-written slot
            u.run(50);
            fake::Json out;
            toJson(u, out);
            EXPECT(out.faults == 0 && u.bad == 0 && u.guardsIntact());
        }
        std::printf("     REPORT after a failed deserialise the slots read so far are replaced and "
                    "the others keep their old content (they are not cleared). What the NT does "
                    "with the preset when deserialise returns false is a device question.\n");
    }
    // Random token lists.
    {
        int documents = soak ? 100000 : 20000;
        long accepted = 0, maxCalls = 0;
        Unit u(1);
        Rng q(601);
        fake::Json j, out;
        for (int n = 0; n < documents; ++n) {
            fuzzDocument(j, q);
            size_t tokens = j.t.size();
            bool ok = fromJson(u, j);
            accepted += ok;
            maxCalls = std::max(maxCalls, j.calls);
            // Never more parser calls than a small multiple of the tokens: no endless loop.
            EXPECT(j.calls <= 6 * (long)tokens + 16);
            EXPECT(u.a->latch == seconds(.5f) && u.a->recall < 0);
            for (int k = 0; k < 4; ++k)
                EXPECT(u.a->slots.count(k) >= 0 && u.a->slots.count(k) <= 64);
            if (n % 97 == 0) {
                toJson(u, out);
                EXPECT(out.faults == 0);
                u.v[pSound] = (int16_t)q.range(kSoundInit, kSoundLast);
                u.run(u.blocksFor(.5) + 8);
                EXPECT(u.host.faults == 0 && u.bad == 0);
            }
        }
        EXPECT(accepted > documents / 20 && accepted < documents);
        EXPECT(cleanHost(u) && u.guardsIntact());
        std::printf("     %d random token lists (wrong counts, foreign elements, cut off, noise): "
                    "%ld accepted, the rest refused; at most %ld parser calls per document; no "
                    "sanitizer finding\n",
                    documents, accepted, maxCalls);
    }
    verdict("JSON round trip, unknown members, short / long arrays, clamping, missing slots, "
            "parser failures, fuzz");
}

// =================================================================================================
// T7: a recall is rationed.
static void rationTest() {
    begin("T7");
    for (int delay = 0; delay < 2; ++delay)
        for (int frames : {4, 24, 64}) {
            Unit u(delay, frames);
            Rng r(700);
            int16_t lo[pCount], hi[pCount];
            for (int i = 0; i < pCount; ++i) {
                lo[i] = parameters[i].min;
                hi[i] = parameters[i].max;
            }
            fake::Json j;
            addSlot(j, 0, lo, pCount);
            addSlot(j, 1, hi, pCount);
            CHECK(fromJson(u, j));
            u.pastLatch();
            u.v[pSound] = kSoundUser1 + 1; // start from the maxima
            CHECK(u.settle() > 0);
            for (int n = 0; n < 40; ++n) {
                // Worst case: every one of the 23 sound parameters differs.
                bool up = n & 1;
                size_t mark = u.host.calls.size();
                long first = u.host.block + 1;
                u.v[pSound] = (int16_t)(kSoundUser1 + up);
                int blocks = u.settle();
                Audit q = audit(u, mark);
                EXPECT(q.soundWrites == 23 && q.other == 0 && q.maxPerBlock == 8);
                EXPECT(noDuplicates(u, mark));
                EXPECT(u.host.callsInBlock(first) == 8 && u.host.callsInBlock(first + 1) == 8 &&
                       u.host.callsInBlock(first + 2) == 7 && u.host.callsInBlock(first + 3) == 0);
                EXPECT(blocks == 3 + delay);
                for (int i = 0; i < pCount; ++i)
                    if (sound[i])
                        EXPECT(u.v[i] == (up ? hi[i] : lo[i]));
            }
            // Nothing to do: a recall onto values that are already there writes nothing and is
            // over in the same block.
            u.v[pSound] = kSoundInit;
            CHECK(u.settle() > 0);
            for (int i = 0; i < pCount; ++i)
                if (sound[i])
                    u.v[i] = hi[i];
            size_t mark = u.host.calls.size();
            long loads = u.loads;
            u.v[pSound] = kSoundUser1 + 1;
            EXPECT(u.settle() == 1 && u.host.calls.size() == mark && u.loads == loads + 1);
            EXPECT(cleanHost(u) && u.guardsIntact());
        }
    std::printf("     worst case (all 23 sound parameters differ): 8 + 8 + 7 host calls in 3 "
                "consecutive blocks (1.5 ms at 24 frames), each parameter once\n");
    // A recall interrupted by the next turn of SOUND.
    for (int delay = 0; delay < 4; ++delay) {
        int stale = 0, mixedIntoEmpty = 0, wrong = 0;
        Rng r(710);
        Unit u(delay);
        u.pastLatch();
        for (int n = 0; n < 200; ++n) {
            int16_t A[pCount], B[pCount], start[pCount];
            u.v[pSound] = kSoundInit;
            CHECK(u.settle() > 0);
            randomValues(A, r);
            randomValues(B, r, A);
            // Half of the parameters of B equal the current sound: a recall of B skips those.
            randomValues(start, r, A);
            for (int i = 0; i < pCount; ++i)
                if (sound[i] && (r.next() & 1))
                    B[i] = start[i];
            // Straight into the slots (no JSON here: that would start a 0.5 s latch each time).
            u.a->slots.store(0, A, pCount);
            u.a->slots.store(1, B, pCount);
            for (int i = 0; i < pCount; ++i)
                if (i != pSound && i != pSaveTo)
                    u.v[i] = start[i];
            u.run(1);
            bool intoEmpty = n % 4 == 3;
            size_t mark = u.host.calls.size();
            u.v[pSound] = kSoundUser1; // recall A ...
            u.run(1 + (n % 2));        // ... and one or two blocks later the next turn
            size_t second = u.host.calls.size();
            // ... to the other slot, or to something that recalls nothing: an empty slot or a
            // reserved value.
            u.v[pSound] = (int16_t)(intoEmpty ? (n % 8 == 3 ? kSoundUser1 + 2 : 3) : kSoundUser1 + 1);
            int blocks = u.settle();
            EXPECT(blocks > 0); // it always terminates
            EXPECT(noDuplicates(u, second) && audit(u, mark).other == 0 &&
                   audit(u, mark).maxPerBlock <= 8);
            int differs = 0, partly = 0;
            for (int i = 0; i < pCount; ++i)
                if (sound[i]) {
                    differs += u.v[i] != B[i];
                    partly += u.v[i] != A[i];
                }
            if (intoEmpty)
                mixedIntoEmpty += partly > 0; // the first recall must have run to its end
            else if (differs) {
                ++stale;
                if (delay < 2)
                    ++wrong;
            }
        }
        EXPECT(cleanHost(u) && u.guardsIntact());
        if (delay < 2) {
            EXPECT(wrong == 0); // the last SOUND value wins completely
            std::printf("     host delay %d: 150 recalls interrupted by a second turn of SOUND 1 "
                        "or 2 blocks later: the second slot always arrives complete\n",
                        delay);
        } else {
            std::printf("     REPORT host delay %d blocks (if the NT lands parameter writes that "
                        "late): in %d of 150 interrupted recalls the final sound is not the slot "
                        "SOUND shows (a late write of the first recall lands after the second "
                        "recall compared that parameter).\n",
                        delay, stale);
        }
        EXPECT(mixedIntoEmpty == 0);
        if (delay == 0)
            std::printf("     a turn to an empty slot or a reserved value during a recall (50 "
                        "cases per host delay): the running recall finishes, no mixed sound\n");
    }
    verdict("at most 8 host calls per block, 3 blocks for the worst case, each parameter once; an "
            "interrupted recall ends on the last slot");
}

// =================================================================================================
// T8: what serialise sees around a save, and the UserSlots class itself.
static void snapshotTest() {
    begin("T8");
    for (int delay = 0; delay < 2; ++delay)
        for (int existing = 0; existing < 2; ++existing) {
            Unit u(delay);
            Rng r(800);
            int16_t oldV[pCount], newV[pCount];
            u.pastLatch();
            if (existing) {
                randomValues(u.v, r);
                std::memcpy(oldV, u.v, sizeof oldV);
                oldV[pSaveTo] = 2;
                CHECK(saveTo(u, 2) >= 0);
                u.pastLatch();
            }
            randomValues(u.v, r, existing ? oldV : nullptr);
            u.run(2);
            std::memcpy(newV, u.v, sizeof newV);
            newV[pSaveTo] = 2;
            u.v[pSaveTo] = 2;
            int oldSeen = 0, newSeen = 0, mixed = 0, flips = 0, last = 0;
            fake::Json j;
            std::vector<int> list;
            for (int b = 0; b < u.blocksFor(.25) + 40; ++b) {
                toJson(u, j); // the host may write the preset between any two blocks
                int kind = 0; // 1 = old (or absent while the slot was empty), 2 = new
                bool found = findArray(j, "dubU2", list);
                if (!found)
                    kind = existing ? 0 : 1;
                else if ((int)list.size() == pCount) {
                    bool isOld = existing, isNew = true;
                    for (int i = 0; i < pCount; ++i) {
                        isOld = isOld && list[(size_t)i] == oldV[i];
                        isNew = isNew && list[(size_t)i] == newV[i];
                    }
                    kind = isNew ? 2 : (isOld ? 1 : 0);
                }
                oldSeen += kind == 1;
                newSeen += kind == 2;
                mixed += kind == 0;
                flips += last && kind != last;
                last = kind;
                EXPECT(j.faults == 0);
                u.block();
            }
            EXPECT(mixed == 0 && flips == 1 && u.saves == 1 + existing);
            EXPECT(oldSeen == u.blocksFor(.25) + 1 && newSeen == 39);
        }
    // The class on its own.
    {
        UserSlots s;
        UserSlots::Record rec;
        int16_t values[80];
        for (int i = 0; i < 80; ++i)
            values[i] = (int16_t)(i * 7 - 100);
        for (int k = -2; k < 7; ++k) {
            EXPECT(s.empty(k) && s.count(k) == 0 && s.value(k, 0) == 0);
            s.snapshot(k, rec);
            EXPECT(rec.count == 0);
        }
        s.store(1, values, 80); // cut to the capacity
        EXPECT(s.count(1) == 64 && s.value(1, 63) == values[63] && s.value(1, 64) == 0 &&
               s.value(1, -1) == 0 && s.value(1, 1000) == 0);
        s.store(-1, values, 10); // slots that do not exist: ignored
        s.store(4, values, 10);
        s.store(1000, values, 10);
        EXPECT(s.empty(0) && s.count(1) == 64 && s.empty(2) && s.empty(3));
        s.snapshot(1, rec);
        EXPECT(rec.count == 64 && std::memcmp(rec.v, values, 64 * sizeof(int16_t)) == 0);
        s.store(2, values, 43);
        s.store(1, values + 5, 10);
        EXPECT(s.count(1) == 10 && s.value(1, 0) == values[5] && s.value(1, 10) == 0);
        s.store(1, nullptr, 43); // no data: empty
        EXPECT(s.empty(1));
        s.store(2, values, -5);
        EXPECT(s.empty(2));
        s.store(3, values, 1);
        s.clear(3);
        EXPECT(s.empty(3));
        EXPECT(sizeof(UserSlots::Record) == 130 && UserSlots::kCapacity >= pCount);
    }
    std::printf("     REPORT not testable on the host: a save that interrupts serialise in the "
                "middle of UserSlots::snapshot (on the NT the audio interrupt can do that). By "
                "reading: snapshot repeats when the generation counter moved, which is right when "
                "the writer always runs to completion inside the reader (audio interrupting the "
                "UI). It does not notice a store that is still in progress when the copy starts "
                "and ends (odd counter), i.e. step() and serialise truly in parallel on two "
                "cores, or deserialise (writer outside the audio callback) interrupted by a "
                "recall. Device / firmware question.\n");
    verdict("serialise between any two blocks around a save: the slot is whole, old or new");
}

// =================================================================================================
// T11: metadata and texts.
static void metadataTest() {
    begin("T11");
    const _NT_factory *fac = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
    CHECK(fac && fac->parameterString);
    EXPECT(pCount == 43 && ARRAY_SIZE(parameters) == 43 && ARRAY_SIZE(isSound) == 43);
    _NT_algorithmRequirements req{};
    fac->calculateRequirements(req, nullptr);
    EXPECT(req.numParameters == 43);
    for (int i = 0; i < pCount; ++i) {
        size_t n = std::strlen(parameters[i].name);
        EXPECT(n >= 1 && n <= 16);
        for (const char *c = parameters[i].name; *c; ++c)
            EXPECT(*c >= 32 && *c < 127);
        EXPECT(parameters[i].min <= parameters[i].def && parameters[i].def <= parameters[i].max);
    }
    EXPECT(pSound == 41 && pSaveTo == 42);
    EXPECT(parameters[pSound].unit == 16 && parameters[pSaveTo].unit == 17);
    EXPECT(!std::strcmp(parameters[pSound].name, "SOUND") &&
           !std::strcmp(parameters[pSaveTo].name, "Save to"));
    EXPECT(parameters[pSound].min == 7 && parameters[pSound].max == 11 &&
           parameters[pSound].def == 7);
    EXPECT(parameters[pSaveTo].min == 0 && parameters[pSaveTo].max == 4 &&
           parameters[pSaveTo].def == 0);
    // parameterString. The buffer is exactly as large as the host promises; the sanitizer build
    // catches any write behind it, the pattern any write behind the terminator.
    Unit u(0);
    char *buffer = new char[kNT_parameterStringSize];
    auto text = [&](int p, int v, int &length) -> std::string {
        std::memset(buffer, 0x7e, kNT_parameterStringSize);
        length = fac->parameterString(u.a, p, v, buffer);
        if (length == 0) {
            for (int k = 0; k < kNT_parameterStringSize; ++k)
                EXPECT(buffer[k] == 0x7e || (k == 0 && buffer[k] == 0)); // nothing written
            return std::string();
        }
        EXPECT(length > 0 && length < kNT_parameterStringSize);
        EXPECT(buffer[length] == 0 && (int)std::strlen(buffer) == length);
        for (int k = length + 1; k < kNT_parameterStringSize; ++k)
            EXPECT(buffer[k] == 0x7e);
        for (int k = 0; k < length; ++k)
            EXPECT(buffer[k] >= 32 && buffer[k] < 127);
        return std::string(buffer);
    };
    int length = 0;
    EXPECT(text(pSound, 7, length) == "Init" && length == 4);
    EXPECT(text(pSound, 8, length) == "User 1" && length == 6);
    EXPECT(text(pSound, 9, length) == "User 2");
    EXPECT(text(pSound, 10, length) == "User 3");
    EXPECT(text(pSound, 11, length) == "User 4");
    EXPECT(text(pSaveTo, 0, length) == "-" && length == 1);
    EXPECT(text(pSaveTo, 1, length) == "User 1");
    EXPECT(text(pSaveTo, 2, length) == "User 2");
    EXPECT(text(pSaveTo, 3, length) == "User 3");
    EXPECT(text(pSaveTo, 4, length) == "User 4" && length == 6);
    for (int v = 0; v <= 6; ++v) { // reserved for the built-in presets: the host shows the number
        text(pSound, v, length);
        EXPECT(length == 0);
    }
    for (int p = -3; p < pCount + 5; ++p)
        for (int v : {-32768, -1, 0, 1, 4, 5, 6, 7, 11, 12, 100, 32767, INT_MAX, INT_MIN}) {
            std::string s = text(p, v, length);
            bool ours = (p == pSound && v >= 7 && v <= 11) || (p == pSaveTo && v >= 0 && v <= 4);
            EXPECT(ours ? length > 0 : length == 0);
        }
    delete[] buffer;
    // The four notes on the bottom display line, for every slot.
    for (int slot = 1; slot <= 4; ++slot) {
        static const char *const expect[4] = {"SAVED U# - SAVE PRESET", "U# EMPTY", "LOADED U#",
                                              "SOUND INIT"};
        static const Message kinds[4] = {kSavedMessage, kEmptyMessage, kLoadedMessage, kInitMessage};
        for (int m = 0; m < 4; ++m) {
            show(*u.a, kinds[m], slot);
            std::string want = expect[m], got = u.bottomLine();
            for (char &c : want)
                if (c == '#')
                    c = (char)('0' + slot);
            EXPECT(got == want);
            EXPECT(got.size() <= 22); // the display line (see Version.h)
        }
    }
    u.a->messageSlot = 255; // nonsense in the state must not overrun the text buffer
    u.a->message = kSavedMessage;
    EXPECT(u.bottomLine().size() == 22);
    u.a->message = 200;
    EXPECT(u.bottomLine() == "SOUND INIT");
    u.run(u.blocksFor(2.0) + 1);
    EXPECT(u.bottomLine() == "RUN");
    EXPECT(std::strlen(DUB_BUILD_LABEL) <= 22);
    std::printf("     state of one instance: %u bytes on the host (SRAM), of which the four slots "
                "%zu bytes\n",
                req.sram, sizeof(UserSlots));
    verdict("43 parameters, ASCII names of at most 16 characters, units 16 / 17, parameterString "
            "texts and bounds, display notes");
}

// =================================================================================================
// T9: clicks. Through the adapter, with a chord in a recorded loop and the echoes running.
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
    float steady = 0, steadyBend = 0, recall = 0, recallBend = 0, storm = 0, peak = 0;
    double recallAtMs = 0;
    int worst = 0; // which of the three recalls was the worst
    long bad = 0;
};
static void writeWav(const char *name, const std::vector<float> &lr, const char *what);
// One instance that starts in state `first` (slot User 1), records the chord into a 1-bar loop
// and plays 12 s. Then SOUND goes to User 2 (= state `second`) and back, three times at
// different points of the loop, then a storm of turns. byHand: SOUND is left alone and the same
// values are written straight into v[], all in one block (what the same jump costs without the
// slot logic: a mapped controller, or b8 with every knob moved at once); no storm then.
static ClickRun clickRun(const int16_t *first, const int16_t *second, int delay, bool byHand,
                         const char *wav) {
    ClickRun out;
    Unit u(delay);
    u.source = kChord;
    fake::Json j;
    j.name("dubUv");
    j.integer(1);
    addSlot(j, 0, first, pCount);
    addSlot(j, 1, second, pCount);
    for (int i = 0; i < pCount; ++i)
        if (sound[i] && i != pLoop)
            u.v[i] = first[i];
    u.v[pOutputMode] = 1;
    u.v[pSound] = kSoundUser1;
    CHECK(fromJson(u, j));
    Track track;
    Window steady, recall[3], storm;
    std::vector<float> lr;
    const long b = kSr / 24; // blocks per second
    const long switchAt[3] = {12 * b, 15 * b + 7, 18 * b + 131};
    const long stormAt = 21 * b + 400, end = byHand ? stormAt : 26 * b + 300;
    int target = 0; // slot SOUND shows
    for (long k = 0; k < end; ++k) {
        if (k == 100)
            u.v[pRecord] = 1; // the loop is recorded with LOOP = 1 bar in every case
        if (k == 200)
            u.v[pRecord] = 0;
        if (k == 3 * b)
            u.v[pLoop] = first[pLoop];
        bool turn = false;
        for (int n = 0; n < 3; ++n)
            turn = turn || k == switchAt[n];
        if (k >= stormAt && !byHand) {
            long s = k - stormAt; // every 2 blocks for 0.25 s, every 10 ms for 0.5 s, every 120 ms
            if (s < 500)
                turn = turn || s % 2 == 0;
            else if (s < 1500)
                turn = turn || s % 20 == 0;
            else if (s < 3900)
                turn = turn || s % 240 == 0;
        }
        if (turn) {
            target ^= 1;
            if (byHand) {
                for (int i = 0; i < pCount; ++i)
                    if (sound[i])
                        u.v[i] = target ? second[i] : first[i];
            } else
                u.v[pSound] = (int16_t)(kSoundUser1 + target);
        }
        u.block();
        for (int i = 0; i < 24; ++i) {
            track.feed(u.outL[i], u.outR[i]);
            if (k >= 5 * b && k < 12 * b)
                steady.feed(track);
            for (int n = 0; n < 3; ++n)
                if (k >= switchAt[n] && k < switchAt[n] + 3 * b)
                    recall[n].feed(track);
            if (k >= stormAt)
                storm.feed(track);
            if (wav && k >= 10 * b) {
                lr.push_back(u.outL[i]);
                lr.push_back(u.outR[i]);
            }
        }
    }
    CHECK(u.a->engine.loop.size() == 96000 && cleanHost(u) && u.guardsIntact());
    out.steady = steady.step;
    out.steadyBend = steady.bend;
    for (int n = 0; n < 3; ++n) {
        if (recall[n].step > out.recall) {
            out.recall = recall[n].step;
            out.recallAtMs = recall[n].at * 1000.0 / kSr;
            out.worst = n;
        }
        out.recallBend = fmaxf(out.recallBend, recall[n].bend);
    }
    out.storm = storm.step;
    out.peak = u.peak;
    out.bad = u.bad;
    if (wav)
        writeWav(wav, lr, "recalls at 2.0, 5.0 and 8.1 s, storm of turns from 11.2 s");
    return out;
}
struct ClickCase {
    std::string name;
    int16_t a[pCount], b[pCount];
    const char *wav;
};
static int clickFailures = 0;
// The bar. A recall is a cross-fade between two steady sounds A and B. Fading with a gain g
// gives a step of at most (1-g)*slopeA + g*slopeB + |B-A| * dg; the engine's 20 ms one-pole
// moves g by at most 1/960 per sample, and |B-A| is at most 10 V, so a click-free fade stays
// below max(slopeA, slopeB) + 0.011 V. Filters and the delay time move as well, so the larger
// of the two steady slopes is allowed twice. A hard switch inside the loop (the old Ping pong)
// lands 5 to 30 times above the steady slope and fails this bar clearly (see the control).
static float clickBar(float steadyA, float steadyB) {
    return 2.f * fmaxf(steadyA, steadyB) + .011f;
}
static void clickCase(const ClickCase &c, int delay, bool withStorm, bool judged = true) {
    ClickRun ab = clickRun(c.a, c.b, delay, false, delay == 0 ? c.wav : nullptr);
    ClickRun ba = clickRun(c.b, c.a, delay, false, nullptr);
    ClickRun handAb = clickRun(c.a, c.b, delay, true, nullptr);
    ClickRun handBa = clickRun(c.b, c.a, delay, true, nullptr);
    float bar = clickBar(ab.steady, ba.steady), steady = fmaxf(ab.steady, ba.steady);
    float recall = fmaxf(ab.recall, ba.recall), storm = fmaxf(ab.storm, ba.storm);
    float hand = fmaxf(handAb.recall, handBa.recall);
    const ClickRun &w = ab.recall >= ba.recall ? ab : ba;
    // The run that started in A recalls B, A, B; the one that started in B recalls A, B, A.
    bool toB = (&w == &ab) == (w.worst != 1);
    long bad = ab.bad + ba.bad + handAb.bad + handBa.bad;
    bool ok = recall <= bar && (!withStorm || storm <= bar) && bad == 0;
    std::printf("     %s%-36s d%d | steady A %.4f B %.4f | recall %.4f (x%5.2f, %s +%4.0f ms) | by "
                "hand %.4f (x%5.2f) | storm %.4f (x%5.2f) | bar %.4f | peak %.2f V | %s\n",
                judged ? "" : "REPORT T9b ", c.name.c_str(), delay, ab.steady, ba.steady, recall,
                recall / steady,
                toB ? "A>B" : "B>A", w.recallAtMs, hand, hand / steady, storm, storm / steady, bar,
                fmaxf(ab.peak, ba.peak), ok ? "ok" : (judged ? "CLICK" : "above the bar"));
    EXPECT(bad == 0);          // finite and within 5 V
    EXPECT(steady > .003f);    // there is a signal to judge
    if (judged) {
        EXPECT(recall <= bar);
        if (withStorm)
            EXPECT(storm <= bar);
    } else
        EXPECT(recall <= 1.25f * hand + .011f); // the recall is no worse than the jump by hand
    clickFailures += !ok;
}
static ClickCase makeCase(const char *name, const char *wav = nullptr) {
    ClickCase c;
    c.name = name;
    c.wav = wav;
    baseSound(c.a);
    baseSound(c.b);
    return c;
}
static void pingAloneTest(bool soak);
static void opposites(ClickCase &c, Rng &r, bool withDivision) {
    for (int i = 0; i < pCount; ++i)
        if (sound[i]) {
            bool up = r.next() & 1;
            if (i == pDivision && !withDivision)
                continue;
            c.a[i] = up ? parameters[i].max : parameters[i].min;
            c.b[i] = up ? parameters[i].min : parameters[i].max;
        }
}
static void clickTest(bool soak) {
    begin("T9a");
    std::printf("     columns: largest single-sample step in volts. steady = seconds 5-12 of an "
                "instance that started in that state; recall = worst of six recalls (A->B, B->A, "
                "three points of the loop each), 3 s after each, with the direction and the time of "
                "the worst step; by hand = the same six jumps written into v[] in one block, SOUND "
                "untouched; storm = SOUND turned every 1 ms / 10 ms / 120 ms. bar = 2 x the larger "
                "steady step + 0.011 V. d0 / d1 = host delay in blocks.\n");
    // ---- T9a: every recall that leaves the Delay division where it is --------------------------
    std::vector<ClickCase> cases;
    ClickCase c = makeCase("22 at min <-> max (division fixed)", "b9_recall_all_but_division");
    for (int i = 0; i < pCount; ++i)
        if (sound[i] && i != pDivision) {
            c.a[i] = parameters[i].min;
            c.b[i] = parameters[i].max;
        }
    cases.push_back(c);
    c.name = "20 at min <-> max, MIX / DUB at 100"; // the same, but the echoes stay audible
    c.wav = nullptr;
    c.a[pMix] = c.a[pDub] = 100;
    cases.push_back(c);
    c = makeCase("Soft fb110 ping on <-> BP fb0 off", "b9_recall_filter_feedback_ping");
    c.a[pFilterType] = 0, c.b[pFilterType] = 2; // Soft <-> BP
    c.a[pResonance] = c.b[pResonance] = 100;
    c.a[pFeedback] = 110, c.b[pFeedback] = 0;
    c.a[pPing] = 1, c.b[pPing] = 0;
    cases.push_back(c);
    c.name = "Soft fb0 ping on <-> BP fb110 off";
    c.wav = nullptr;
    c.a[pFeedback] = 0, c.b[pFeedback] = 110;
    cases.push_back(c);
    c = makeCase("Soft <-> BP, Resonance 100", "b9_recall_filter_type");
    c.a[pFilterType] = 0, c.b[pFilterType] = 2;
    c.a[pResonance] = c.b[pResonance] = 100;
    cases.push_back(c);
    c = makeCase("Feedback 110 <-> 0 (BP)");
    c.a[pFeedback] = 110, c.b[pFeedback] = 0;
    cases.push_back(c);
    c = makeCase("Feedback 110 <-> 0 (Soft)", "b9_recall_feedback");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pFeedback] = 110, c.b[pFeedback] = 0;
    cases.push_back(c);
    c = makeCase("Ping pong on <-> off (Soft)", "b9_recall_ping_pong");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pPing] = 1, c.b[pPing] = 0;
    cases.push_back(c);
    Rng r(900);
    for (int n = 0; n < 3; ++n) { // each sound parameter at a random extreme, the other slot opposite
        c = makeCase("");
        c.name = std::string("random extremes ") + (char)('1' + n) + " (division fixed)";
        opposites(c, r, false);
        cases.push_back(c);
    }
    size_t named = cases.size();
    // Each sound parameter alone, minimum <-> maximum, from the audible base. The rhythm controls
    // get slices to act on.
    for (int i = 0; i < pCount; ++i)
        if (sound[i] && i != pDivision) {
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
    clickFailures = 0;
    for (size_t k = 0; k < cases.size(); ++k) {
        if (!soak)
            cases[k].wav = nullptr; // listening files only in the long form
        clickCase(cases[k], 0, true);
        if (k < named && (soak || k < 4))
            clickCase(cases[k], 1, true);
    }
    pingAloneTest(soak);
    verdict(clickFailures ? "recalls with a step above the bar: see the CLICK lines"
                          : "recalls that keep the Delay division (all 22 other sound parameters, "
                            "alone and together, also in a storm of turns): no step above twice "
                            "the steady slope + 0.011 V; finite, within 5 V; Ping pong click-free");
    // ---- T9b: recalls that move the Delay division -------------------------------------------
    // Known behaviour of the delay since 0.1.1 (the delay time glides in 20 ms), unchanged in b9
    // and the same when the division is changed by hand. Measured and reported, not judged.
    begin("T9b");
    cases.clear();
    c = makeCase("division 1/16 <-> 1 bar (Soft, fb 70)", "b9_recall_division");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeCase("division 1/16 <-> 1 bar (Soft, fb 110)", "b9_recall_division_hold");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pFeedback] = c.b[pFeedback] = 110;
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeCase("division 1/16 <-> 1 bar (BP, fb 70)");
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    cases.push_back(c);
    c = makeCase("division 1/8 <-> 1/8 dotted (Soft)", "b9_recall_division_one_step");
    c.a[pFilterType] = c.b[pFilterType] = 0;
    c.a[pDivision] = 3, c.b[pDivision] = 4;
    cases.push_back(c);
    c = makeCase("all 23 at minimum <-> maximum", "b9_recall_all_min_max");
    for (int i = 0; i < pCount; ++i)
        if (sound[i]) {
            c.a[i] = parameters[i].min;
            c.b[i] = parameters[i].max;
        }
    cases.push_back(c);
    c = makeCase("1/16 Soft fb110 on <-> 1 bar BP fb0", "b9_recall_worst_pairs");
    c.a[pDivision] = 0, c.b[pDivision] = 9;
    c.a[pFilterType] = 0, c.b[pFilterType] = 2;
    c.a[pResonance] = c.b[pResonance] = 100;
    c.a[pFeedback] = 110, c.b[pFeedback] = 0;
    c.a[pPing] = 1, c.b[pPing] = 0;
    cases.push_back(c);
    c.name = "1/16 BP fb0 off <-> 1 bar Soft fb110";
    c.wav = nullptr;
    c.a[pFilterType] = 2, c.b[pFilterType] = 0;
    c.a[pFeedback] = 0, c.b[pFeedback] = 110;
    c.a[pPing] = 0, c.b[pPing] = 1;
    cases.push_back(c);
    Rng q(900);
    for (int n = 0; n < 3; ++n) {
        c = makeCase("");
        c.name = std::string("random extremes ") + (char)('1' + n) + " (all 23)";
        opposites(c, q, true);
        cases.push_back(c);
    }
    clickFailures = 0;
    for (size_t k = 0; k < cases.size(); ++k) {
        if (!soak)
            cases[k].wav = nullptr;
        clickCase(cases[k], 0, true, false);
        if (soak)
            clickCase(cases[k], 1, true, false);
    }
    std::printf("     REPORT T9b in short: the step comes from the delay time, not from the slot logic "
                "(by hand = recall; the same 23 values without the division: T9a, x1.00). The "
                "delay time follows its target with the 20 ms smoothing of DubDelay::process, so "
                "from 1/16 to 1 bar at 120 BPM (90,000 samples apart) the read position races "
                "through the line at up to 94 samples per sample for about 0.1 s. With Filter type "
                "Soft the raw tap is heard. Same in b8 and 0.1.1 when the division is changed by "
                "hand.\n");
    std::printf("     REPORT T9b verdict: %d of %zu lines above the bar. KNOWN and not judged in "
                "b9 (owner listens on the device; Tests/out/b9_recall_division*.wav, "
                "b9_recall_all_min_max.wav, b9_recall_worst_pairs.wav). Judged here: output finite "
                "and within 5 V, and the recall no worse than the same jump by hand.\n",
                clickFailures, soak ? 2 * cases.size() : cases.size());
    verdict("recalls that move the Delay division: finite, within 5 V, not worse than by hand "
            "(the burst of the delay-time glide is reported, not judged)");
}

// Ping pong alone, at the engine: b9 against the frozen b8 engine, which still switches hard.
// The left channel carries the chord, the right is silent, so the echoes alternate and a swap
// of the feedback paths is as audible as it gets.
template <class E> struct PingRig {
    std::vector<float> mem;
    E e;
    long n = 0;
    explicit PingRig(bool ping) : mem((size_t)(4 + 6) * kSr * 2 + 32, 0.f) {
        e.c.ping = ping;
        e.init(mem.data() + 16, 4u * kSr, 6u * kSr, (float)kSr);
        e.c.mix = 1;
        e.c.dub = .6f;
        e.c.feedback = .8f;
        e.c.repeat = e.c.chaos = e.c.drift = 0;
        e.c.division = 3; // 1/8 = 250 ms
    }
    Stereo step() {
        if (n % 24 == 0)
            e.prepare();
        Stereo y = e.process({chordL[(size_t)n % chordL.size()], 0.f});
        ++n;
        return y;
    }
};
template <class E> static void pingRun(float &steady, float &toggled, float &steadyBend,
                                       float &toggledBend, const char *wav) {
    steady = toggled = steadyBend = toggledBend = 0;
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
        if (wav && start)
            writeWav(wav, lr, "Ping pong toggled at 2.0 s and every 0.9 s after");
    }
}
static void pingAloneTest(bool soak) {
    float steady, toggled, steadyBend, toggledBend, steady8, toggled8, steadyBend8, toggledBend8;
    pingRun<dub::Engine>(steady, toggled, steadyBend, toggledBend,
                         soak ? "b9_ping_pong_alone_b9_smoothed" : nullptr);
    pingRun<refb8::Engine>(steady8, toggled8, steadyBend8, toggledBend8,
                           soak ? "b9_ping_pong_alone_b8_hard_switch_CONTROL" : nullptr);
    std::printf("     Ping pong alone (engine, chord left only, Feedback 80, 20 toggles): b9 step "
                "%.4f V (steady %.4f, x%.2f), bend %.5f V (steady %.5f). CONTROL, hard switch of "
                "b8: step %.4f V (steady %.4f, x%.2f), bend %.5f V (steady %.5f, x%.0f).\n",
                toggled, steady, toggled / steady, toggledBend, steadyBend, toggled8, steady8,
                toggled8 / steady8, toggledBend8, steadyBend8, toggledBend8 / steadyBend8);
    EXPECT(steady > .003f && steady == steady8); // the same sound while nothing moves
    EXPECT(toggled <= 1.5f * steady + .005f);     // the bar of the step 3 click test
    EXPECT(toggledBend <= 1.5f * steadyBend + .004f);
    EXPECT(toggled8 > clickBar(steady8, steady8)); // the control does click, and the bar sees it
    clickFailures += toggled > 1.5f * steady + .005f;
}

// 16-bit stereo WAV, 48 kHz, 0 dBFS = 5.18 V (as Tests/render_listening.cpp), with the usual
// measurements of the file.
static void writeWav(const char *name, const std::vector<float> &lr, const char *what) {
    std::string path = std::string("out/") + name + ".wav";
    size_t n = lr.size() / 2;
    double peak = 0, sum = 0, mean = 0, ll = 0, rr = 0, cross = 0, jump = 0;
    long bad = 0, subnormal = 0;
    for (size_t i = 0; i < n; ++i) {
        float l = lr[2 * i], r = lr[2 * i + 1];
        if (!std::isfinite(l) || !std::isfinite(r)) {
            ++bad;
            continue;
        }
        subnormal += (l != 0.f && std::fabs(l) < FLT_MIN) + (r != 0.f && std::fabs(r) < FLT_MIN);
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
                bad, subnormal, what);
    EXPECT(bad == 0 && subnormal == 0 && peak <= 5.0);
}

// =================================================================================================
// T10: soak. Random saves, recalls, turns of SOUND, hand edits and JSON round trips with audio
// running, checked against a model of the four slots.
struct ModelSlot {
    int count = 0;
    int16_t v[64] = {};
};
static void soakRun(int delay, int frames, int operations, uint32_t seed) {
    Unit u(delay, frames);
    Rng r(seed);
    ModelSlot model[4];
    u.v[pOutputMode] = 1;
    u.run(2);
    long latchUntil = 24000; // sample position from which a turn of SOUND recalls
    long done[6] = {}, stuck = 0, swallowed = 0, cutOff = 0;
    fake::Json j;
    std::vector<int> list;
    auto checkSlots = [&]() {
        for (int k = 0; k < 4; ++k)
            EXPECT(slotIs(u, k, model[k].v, model[k].count));
    };
    auto recalled = [&](int soundValue, const int16_t *before) {
        // What v[] must be after SOUND = soundValue was recalled over `before`.
        int slot = soundValue - kSoundUser1;
        for (int i = 0; i < pCount; ++i) {
            if (i == pSound)
                continue;
            if (!sound[i] || (soundValue != kSoundInit && model[slot].count == 0))
                EXPECT(u.v[i] == before[i]);
            else if (soundValue == kSoundInit)
                EXPECT(u.v[i] == parameters[i].def);
            else
                EXPECT(u.v[i] == wanted(model[slot].v, model[slot].count, i));
        }
    };
    auto clearOfLatch = [&]() -> bool { // step out of the two blocks around the end of the latch
        while (u.pos >= latchUntil - 2 * frames && u.pos < latchUntil + 2 * frames)
            u.block();
        return u.pos >= latchUntil;
    };
    for (int n = 0; n < operations && !stuck; ++n) {
        u.source = (Source)r.range(0, kSources - 1);
        size_t mark = u.host.calls.size();
        long savesBefore = u.saves;
        int expectPairs = 0;
        int16_t before[pCount];
        int op = r.range(0, 99);
        if (op < 30) { // a hand edit of any parameter but the two preset controls and the routing
            int i;
            do
                i = r.range(0, pCount - 1);
            while (i == pSound || i == pSaveTo || (i >= pInL && i <= pResetCv));
            u.v[i] = (int16_t)r.range(parameters[i].min, parameters[i].max);
            std::memcpy(before, u.v, sizeof before);
            u.run(r.range(1, 4));
            EXPECT(std::memcmp(before, u.v, sizeof before) == 0 && u.host.calls.size() == mark);
            ++done[0];
        } else if (op < 55) { // one turn of SOUND
            bool active = clearOfLatch();
            int value = r.range(kSoundInit, kSoundLast);
            bool change = value != u.v[pSound];
            std::memcpy(before, u.v, sizeof before);
            u.v[pSound] = (int16_t)value;
            if (u.settle() < 0)
                ++stuck;
            if (active && change)
                recalled(value, before);
            else {
                before[pSound] = (int16_t)value;
                EXPECT(std::memcmp(before, u.v, sizeof before) == 0 && u.host.calls.size() == mark);
                swallowed += change;
            }
            ++done[1];
        } else if (op < 65) { // several turns, one block apart (recalls interrupted)
            clearOfLatch();
            if (u.pos < latchUntil)
                u.run((int)((latchUntil - u.pos) / frames) + 3);
            std::memcpy(before, u.v, sizeof before);
            int turns = r.range(2, 4), value = u.v[pSound], effective = -1;
            for (int t = 0; t < turns; ++t) {
                int nextValue;
                do
                    nextValue = r.range(kSoundInit, kSoundLast);
                while (nextValue == value);
                value = nextValue;
                if (value == kSoundInit || model[value - kSoundUser1].count > 0)
                    effective = value; // an empty slot recalls nothing and cancels nothing
                u.v[pSound] = (int16_t)value;
                if (t + 1 < turns)
                    u.block();
            }
            if (u.settle() < 0)
                ++stuck;
            if (effective >= 0) {
                // The last turn that recalls anything wins completely.
                before[pSound] = (int16_t)value;
                recalled(effective, before);
            } else {
                before[pSound] = (int16_t)value;
                EXPECT(std::memcmp(before, u.v, sizeof before) == 0);
            }
            cutOff += value != effective;
            ++done[2];
        } else if (op < 75) { // a save
            int slot = r.range(1, 4);
            std::memcpy(before, u.v, sizeof before);
            before[pSaveTo] = (int16_t)slot;
            int fired = saveTo(u, slot);
            EXPECT(fired == (12000 + frames - 1) / frames);
            EXPECT(u.saves == savesBefore + 1);
            model[slot - 1].count = pCount;
            std::memcpy(model[slot - 1].v, before, sizeof before);
            before[pSaveTo] = 0;
            before[pSound] = (int16_t)(kSoundUser1 + slot - 1);
            EXPECT(std::memcmp(before, u.v, sizeof before) == 0);
            latchUntil = u.lastSavePos + 24000;
            expectPairs = 1;
            ++done[3];
        } else if (op < 80) { // "Save to" touched and taken back in time
            std::memcpy(before, u.v, sizeof before);
            u.v[pSaveTo] = (int16_t)r.range(1, 4);
            u.run(r.range(1, (12000 + frames - 1) / frames));
            u.v[pSaveTo] = 0;
            u.run(2);
            EXPECT(std::memcmp(before, u.v, sizeof before) == 0 && u.host.calls.size() == mark);
            ++done[4];
        } else { // the preset is written and read back, sometimes edited in between
            toJson(u, j);
            EXPECT(j.faults == 0);
            for (int k = 0; k < 4; ++k) {
                bool found = findArray(j, kSlotMember[k], list);
                EXPECT(found == (model[k].count > 0) && (int)list.size() == model[k].count);
                for (int i = 0; found && i < model[k].count && i < (int)list.size(); ++i)
                    EXPECT(list[(size_t)i] == model[k].v[i]);
            }
            int edit = r.range(0, 5);
            if (edit >= 3) { // build another document from an edited model
                int slot = r.range(0, 3);
                if (edit == 3)
                    model[slot].count = 0; // the member is missing
                else {
                    int count = r.range(0, 70);
                    model[slot].count = count < 64 ? count : 64;
                    list.clear();
                    for (int i = 0; i < count; ++i)
                        list.push_back(r.range(0, 9) ? r.range(-200, 200) : r.range(-40000, 40000));
                    for (int i = 0; i < model[slot].count; ++i)
                        model[slot].v[i] = (int16_t)(list[(size_t)i] > 32767
                                                         ? 32767
                                                         : (list[(size_t)i] < -32768 ? -32768 : list[(size_t)i]));
                }
                j.start();
                j.name("somethingElse");
                j.array(2);
                j.integer(1);
                j.integer(2);
                j.name("dubUv");
                j.integer(1);
                for (int k = 3; k >= 0; --k) { // any order
                    if (k == slot && edit != 3) {
                        j.name(kSlotMember[k]);
                        j.array((int)list.size());
                        for (int x : list)
                            j.integer(x);
                    } else if (model[k].count > 0 && !(k == slot && edit == 3))
                        addSlot(j, k, model[k].v, model[k].count);
                }
            }
            std::memcpy(before, u.v, sizeof before);
            EXPECT(fromJson(u, j));
            latchUntil = u.pos + 24000;
            u.run(r.range(1, 3));
            EXPECT(std::memcmp(before, u.v, sizeof before) == 0 && u.host.calls.size() == mark);
            ++done[5];
        }
        checkSlots();
        Audit q = audit(u, mark);
        EXPECT(q.other == 0 && q.wrongIndex == 0 && q.maxPerBlock <= 8 && q.savePairs == expectPairs);
        EXPECT(u.saves == savesBefore + expectPairs);
        EXPECT(u.bad == 0 && u.quiet());
        if (n % 256 == 0)
            EXPECT(u.guardsIntact() && cleanHost(u));
        if (u.host.calls.size() > 100000) // keep the log short; the block numbers go on
            u.host.calls.clear();
    }
    EXPECT(stuck == 0);
    // Nothing is left hanging: after a second of rest everything is idle, and a save and a recall
    // still work.
    u.source = kChord;
    u.run(u.blocksFor(1.0));
    EXPECT(u.quiet() && u.a->latch == 0 && u.v[pSaveTo] == 0 && u.a->saveArmed);
    int16_t last[pCount];
    std::memcpy(last, u.v, sizeof last);
    EXPECT(saveTo(u, 3) == (12000 + frames - 1) / frames);
    u.pastLatch();
    Rng q(seed + 1);
    randomValues(u.v, q, last);
    u.v[pSound] = kSoundInit;
    EXPECT(u.settle() > 0);
    u.v[pSound] = kSoundUser1 + 2;
    EXPECT(u.settle() > 0);
    for (int i = 0; i < pCount; ++i)
        if (sound[i])
            EXPECT(u.v[i] == last[i]);
    EXPECT(u.bad == 0 && u.guardsIntact() && cleanHost(u));
    std::printf("     host delay %d, %2d frames, %d operations over %.0f s of audio (chord, stabs, "
                "silence, noise at 10 V, DC, clicks): %ld edits, %ld turns of SOUND (%ld inside a "
                "latch), %ld bursts (%ld ending on an empty slot), %ld saves, %ld aborted saves, "
                "%ld JSON round trips; output peak %.2f V\n",
                delay, frames, operations, (double)u.pos / kSr, done[0], done[1], swallowed,
                done[2], cutOff, done[3], done[4], done[5], u.peak);
}
static void soakTest(bool soak) {
    begin("T10");
    int each = soak ? 2500 : 500;
    soakRun(0, 24, each, 1001);
    soakRun(1, 24, each, 1002);
    soakRun(0, 64, each, 1003);
    soakRun(1, 4, each, 1004);
    verdict(soak ? "10,000 random operations with audio: finite, within 5 V, slots and parameters "
                   "match the model, every recall terminates, nothing stuck"
                 : "2,000 random operations with audio (10,000 with --soak): finite, within 5 V, "
                   "slots and parameters match the model, every recall terminates");
}

// =================================================================================================
// T12: with Ping pong constant, b9 is b8 bit for bit.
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
// The b9 adapter against the b8 engine driven with the controls the adapter computed. This is
// what the owner hears after loading a preset: construct, then the values in v[] from the first
// block on.
static Exactness adapterExactRun(bool ping, int bpm, int division, int seconds) {
    Unit u(0);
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
    CHECK(u.peak > .1f && u.host.calls.empty());
    return x;
}
static void exactTest() {
    begin("T12");
    for (int sr : {44100, 48000, 96000})
        for (int ping = 1; ping >= 0; --ping) {
            Exactness x = exactRun(sr, ping, true, true, 30);
            EXPECT(x.worst == 0.f && x.differing == 0 && x.memoryEqual);
            std::printf("     engine b9 vs b8, Ping pong constantly %s (set before init), every "
                        "other control automated incl. filter types, hold and reverb, %d Hz, 30 s: "
                        "max difference %g V\n",
                        ping ? "on " : "off", sr, x.worst);
        }
    // Through the adapter: the first blocks after construct.
    Exactness on = adapterExactRun(true, 240, 0, 20);
    EXPECT(on.worst == 0.f && on.differing == 0);
    std::printf("     adapter b9 vs engine b8, Ping pong on, 240 BPM, 1/16: max difference %g V "
                "over 20 s\n",
                on.worst);
    struct Setting {
        int bpm, division;
        const char *name;
    };
    static const Setting settings[] = {{240, 0, "240 BPM, 1/16 (62 ms)"},
                                       {120, 0, "120 BPM, 1/16 (125 ms)"},
                                       {120, 4, "120 BPM, 1/8 dotted (375 ms, the defaults)"}};
    for (const Setting &s : settings) {
        Exactness off = adapterExactRun(false, s.bpm, s.division, 20);
        EXPECT(off.worst == 0.f && off.differing == 0);
        std::printf("     adapter b9 vs engine b8, Ping pong OFF from the first block, %s: max "
                    "difference %g V, %ld samples differ, first at %.1f ms, last at %.3f s\n",
                    s.name, off.worst, off.differing, off.first * 1000.0 / kSr,
                    (double)off.last / kSr);
    }
    // The same at the engine, in the order the adapter uses: init() first, then the control.
    Exactness late = exactRun(kSr, false, false, false, 20);
    EXPECT(late.worst == 0.f && late.differing == 0);
    std::printf("     engine b9 vs b8, Ping pong set to off AFTER init() (the adapter's order), "
                "240 BPM, 1/16, 20 s: max difference %g V, %ld samples differ\n",
                late.worst, late.differing);
    verdict("Ping pong constant: b9 equals b8 bit for bit (engine with all controls automated; "
            "adapter from the first block)");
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
static double timeAdapter(int turnEvery, double *sink) {
    Unit u(0);
    u.source = kChord;
    int16_t lo[pCount], hi[pCount];
    for (int i = 0; i < pCount; ++i) {
        lo[i] = hi[i] = parameters[i].def;
        if (sound[i] && i != pDivision && i != pLoop && i != pSeed)
            lo[i] = (int16_t)(parameters[i].def == parameters[i].min ? parameters[i].min + 1
                                                                      : parameters[i].def - 1);
    }
    fake::Json j;
    addSlot(j, 0, lo, pCount);
    addSlot(j, 1, hi, pCount);
    CHECK(fromJson(u, j));
    u.pastLatch();
    double s = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (long k = 0; k < 60L * kSr / 24; ++k) {
        if (turnEvery && k % turnEvery == 0)
            u.v[pSound] = (int16_t)(kSoundUser1 + ((k / turnEvery) & 1));
        u.block();
        s += u.outL[0];
    }
    auto t1 = std::chrono::steady_clock::now();
    *sink += s;
    u.host.calls.clear();
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}
static void cpuEstimate() {
    begin("CPU");
    std::vector<float> in((size_t)kSr * 60 * 2);
    for (size_t i = 0; i < (size_t)kSr * 60; ++i) {
        in[2 * i] = chordL[i % chordL.size()];
        in[2 * i + 1] = chordR[i % chordR.size()];
    }
    double sink = 0, b8 = 1e9, b9 = 1e9, b8rev = 1e9, b9rev = 1e9, idle = 1e9, busy = 1e9;
    for (int run = 0; run < 9; ++run) {
        b8 = std::fmin(b8, timeEngine<refb8::Engine>(in, 0, &sink));
        b9 = std::fmin(b9, timeEngine<dub::Engine>(in, 0, &sink));
        b8rev = std::fmin(b8rev, timeEngine<refb8::Engine>(in, .35f, &sink));
        b9rev = std::fmin(b9rev, timeEngine<dub::Engine>(in, .35f, &sink));
    }
    for (int run = 0; run < 5; ++run) {
        idle = std::fmin(idle, timeAdapter(0, &sink));
        busy = std::fmin(busy, timeAdapter(4, &sink)); // a full recall every 2 ms, for ever
    }
    // Scaling as in the step 3 estimate: host time ratio x what the owner read on the NT for b8
    // (slot 16 to 17 % with the reverb off, 22 % with SPACE 35; limit 35 %).
    double ratio = b9 / b8, ratioRev = b9rev / b8rev, ratioBusy = busy / idle;
    std::printf("     60 s of chord at 48 kHz, best of 9: engine b8 %.1f ms, b9 %.1f ms (x %.3f); "
                "with SPACE 35 b8 %.1f ms, b9 %.1f ms (x %.3f). Adapter step(), best of 5: idle "
                "%.1f ms, with a full recall every 2 ms %.1f ms (x %.3f). (checksum %g)\n",
                b8, b9, ratio, b8rev, b9rev, ratioRev, idle, busy, ratioBusy, sink);
    std::printf("     ESTIMATE for the NT (b8 reading x host ratio): reverb off %.1f %% -> %.1f %%, "
                "SPACE 35 %.1f %% -> %.1f %% (limit 35 %%). The smoother is one multiply-add per "
                "sample; the preset logic is two compares per block when idle. The host cannot "
                "time NT_setParameterFromAudio itself (at most 8 calls per block during the 3 "
                "blocks of a recall): device question.\n",
                17.0, 17.0 * ratio, 22.0, 22.0 * ratioRev);
    EXPECT(ratio <= 1.10 && ratioRev <= 1.10); // timing noise is a few percent
    EXPECT(22.0 * ratioRev <= 35.0);
    verdict("host estimate: b9 costs about what b8 costs (estimate, not a measurement)");
}
} // namespace ut

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool soak = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    ut::classify();
    ut::makeChord(30.0);
    if (argc > 2 && std::strcmp(argv[2], "--cpu") == 0) { // --soak --cpu: only the timing
        ut::cpuEstimate();
        return failures ? 1 : 0;
    }
    if (argc > 2 && std::strcmp(argv[2], "--clicks") == 0) { // --soak --clicks: only T9
        ut::clickTest(true);
        return failures ? 1 : 0;
    }
    ut::classTableTest();
    ut::roundTripTest();
    ut::emptySlotTest();
    ut::latchTest();
    ut::saveTest();
    ut::jsonTest(soak);
    ut::rationTest();
    ut::snapshotTest();
    ut::clickTest(soak);
    ut::soakTest(soak);
    ut::metadataTest();
    ut::exactTest();
    if (soak)
        ut::cpuEstimate();
    if (failures) {
        std::printf("FAILED user slots%s: %d of %ld expectations\n", soak ? " soak" : "", failures,
                    checks);
        return 1;
    }
    std::printf("ALL PASS user slots%s: %ld expectations\n", soak ? " soak" : "", checks);
    return 0;
}
