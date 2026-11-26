// Native disting NT adapter. DSP owns no heap memory; the host supplies all buffers.
#include "Engine.h"
#include "ApiCompatibility.h"
#include "Version.h"
#include <new>
using namespace dub;
enum Param {
    pLoop,
    pRepeat,
    pDrift,
    pDub,
    pChaos,
    pMix,
    pRecord,
    pFreeze,
    pReverse,
    pOverdub,
    pSpeed,
    pClear,
    pBpm,
    pClockSource,
    pPpqn,
    pRun,
    pReset,
    pFeedback,
    pLowpass,
    pHighpass,
    pDivision,
    pPing,
    pWidth,
    pDensity,
    pComplexity,
    pSeed,
    pInL,
    pInR,
    pOutL,
    pOutR,
    pOutputMode,
    pClock,
    pResetCv,
    // Appended in Beta 0.2. Never reorder: presets store values by position.
    pTone,
    pFilterType,
    pResonance,
    pSaturation,
    // Appended in Beta 0.2 step 3 (reverb).
    pSpace,
    pReverbDecay,
    pDamping,
    pWash,
    // Appended in Beta 0.2 b10. For now SOUND has the single value "Init" and does nothing: it
    // holds the place of the built-in presets of plan step 6. The plug-in stores no presets of
    // its own (owner's decision, 2026-11-26; user slots were tried in b9 and removed).
    pSound,
    // Appended in Beta 0.2 b11 (step 4, EVOLVE). EVOLVE 0 (the default) changes nothing.
    pEvolve,
    pEvolveRate,
    pEvolveTone,
    pEvolveFeedback,
    pEvolveSpace,
    pEvolveDrift,
    pEvolveWidth,
    // Appended in Beta 0.2 b12 (step 5). THROW Off and no CV routed change nothing.
    pThrow,
    pDuckDepth,
    pDuckRelease,
    pThrowCv,
    pDuckCv,
    pFreezeCv,
    pCount
};
// SOUND value space, fixed for good: 0-6 are reserved for the built-in presets of plan step 6,
// 7 is Init. Step 6 only moves the minimum down to 0.
enum { kSoundInit = 7 };
static const char *const loopNames[] = {"1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars"};
static const char *const delayNames[] = {"1/16",       "1/8 triplet", "1/16 dotted", "1/8",
                                         "1/8 dotted", "1/4",         "1/4 dotted",  "1/2",
                                         "1/2 dotted", "1 bar"};
static const char *const offOn[] = {"Off", "On"};
static const char *const clockNames[] = {"Internal", "External CV"};
static const char *const ppqnNames[] = {"1", "4", "24"};
static const char *const densityNames[] = {"Quarter", "Eighth", "Sixteenth"};
static const char *const filterNames[] = {"Soft", "LP", "BP", "HP"};
static const char *const evolveRateNames[] = {"4 bars", "8 bars", "16 bars", "32 bars", "64 bars"};
static const int evolveRateBars[] = {4, 8, 16, 32, 64};
// Feedback maximum in percent (was 94 in Beta 0.1.1). 0..94 keep their meaning; above 100 the
// echoes are held: 110 holds what is in the delay, without filtering it again on every pass.
enum { kFeedbackMaxPercent = 110 };
static const _NT_parameter parameters[] = {
    {"LOOP", 0, 6, 4, kNT_unitEnum, 0, loopNames},
    {"REPEAT", 0, 100, 20, kNT_unitPercent, 0, nullptr},
    {"DRIFT", 0, 100, 15, kNT_unitPercent, 0, nullptr},
    {"DUB DELAY", 0, 100, 30, kNT_unitPercent, 0, nullptr},
    {"CHAOS", 0, 100, 10, kNT_unitPercent, 0, nullptr},
    {"MIX", 0, 100, 50, kNT_unitPercent, 0, nullptr},
    {"Record arm", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"Freeze", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"Reverse", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"Overdub", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"Speed", 25, 200, 100, kNT_unitPercent, 0, nullptr},
    {"Clear", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"BPM", 40, 240, 120, kNT_unitBPM, 0, nullptr},
    {"Clock source", 0, 1, 0, kNT_unitEnum, 0, clockNames},
    {"Clock PPQN", 0, 2, 1, kNT_unitEnum, 0, ppqnNames},
    {"Run", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"Reset", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"Feedback", 0, kFeedbackMaxPercent, 55, kNT_unitPercent, 0, nullptr},
    {"Lowpass", 200, 16000, 4500, kNT_unitHz, 0, nullptr},
    {"Highpass", 10, 2000, 100, kNT_unitHz, 0, nullptr},
    {"Delay division", 0, 9, 4, kNT_unitEnum, 0, delayNames},
    {"Ping pong", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"Stereo width", 0, 150, 100, kNT_unitPercent, 0, nullptr},
    {"Density", 0, 2, 1, kNT_unitEnum, 0, densityNames},
    {"Complexity", 0, 3, 2, kNT_unitNone, 0, nullptr},
    {"Seed", 1, 32767, 1, kNT_unitNone, 0, nullptr},
    NT_PARAMETER_AUDIO_INPUT("Input L", 0, 1) NT_PARAMETER_AUDIO_INPUT("Input R", 0, 2)
        NT_PARAMETER_AUDIO_OUTPUT("Output L", 0, 13) NT_PARAMETER_AUDIO_OUTPUT("Output R", 0, 14)
            NT_PARAMETER_OUTPUT_MODE("Output mode") NT_PARAMETER_CV_INPUT("Clock", 0, 3)
                NT_PARAMETER_CV_INPUT("Reset CV", 0, 4)
    {"TONE", -100, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Filter type", 0, 3, 0, kNT_unitEnum, 0, filterNames},
    {"Resonance", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Saturation", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    // SPACE 0 and Wash 0 (the defaults) switch the reverb off: old presets sound as before.
    {"SPACE", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Reverb decay", 0, 100, 40, kNT_unitPercent, 0, nullptr},
    {"Damping", 0, 100, 60, kNT_unitPercent, 0, nullptr},
    {"Wash", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"SOUND", kSoundInit, kSoundInit, kSoundInit, kNT_unitHasStrings, 0, nullptr},
    {"EVOLVE", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Evolve rate", 0, 4, 1, kNT_unitEnum, 0, evolveRateNames},
    {"Evolve tone", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"Evolve feedback", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"Evolve space", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"Evolve drift", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"Evolve width", 0, 1, 1, kNT_unitEnum, 0, offOn},
    {"THROW", 0, 1, 0, kNT_unitEnum, 0, offOn},
    {"Duck depth", 0, 100, 100, kNT_unitPercent, 0, nullptr},
    {"Duck release", 80, 300, 80, kNT_unitMs, 0, nullptr},
    NT_PARAMETER_CV_INPUT("Throw CV", 0, 0) NT_PARAMETER_CV_INPUT("Duck CV", 0, 0)
        NT_PARAMETER_CV_INPUT("Freeze CV", 0, 0)};
static_assert(ARRAY_SIZE(parameters) == pCount, "One table row per parameter");
static const uint8_t performance[] = {pLoop, pRepeat, pDrift,  pDub,    pChaos, pMix,
                                      pTone, pSpace,  pEvolve, pSound, pThrow};
// SPACE, EVOLVE, SOUND and THROW live on the Performance page; every parameter sits on exactly
// one page.
static const uint8_t duckPage[] = {pDuckDepth, pDuckRelease};
static const uint8_t evolvePage[] = {pEvolveRate,  pEvolveTone,  pEvolveFeedback,
                                     pEvolveSpace, pEvolveDrift, pEvolveWidth};
static const uint8_t reverbPage[] = {pReverbDecay, pDamping, pWash};
static const uint8_t looper[] = {pRecord, pFreeze, pReverse, pOverdub, pSpeed, pClear};
static const uint8_t transport[] = {pBpm, pClockSource, pPpqn, pRun, pReset};
static const uint8_t delayPage[] = {pFeedback,   pLowpass,   pHighpass,   pDivision, pPing,
                                    pWidth,      pFilterType, pResonance, pSaturation};
static const uint8_t randomPage[] = {pDensity, pComplexity, pSeed};
static const uint8_t routing[] = {pInL,   pInR,     pOutL,   pOutR,    pOutputMode,
                                  pClock, pResetCv, pThrowCv, pDuckCv, pFreezeCv};
#define PAGE(name, a) {.name = name, .numParams = ARRAY_SIZE(a), .params = a}
static const _NT_parameterPage pages[] = {
    {"Performance", ARRAY_SIZE(performance), 0, {0, 0}, performance},
    {"Looper", ARRAY_SIZE(looper), 0, {0, 0}, looper},
    {"Transport", ARRAY_SIZE(transport), 0, {0, 0}, transport},
    {"Dub Delay", ARRAY_SIZE(delayPage), 0, {0, 0}, delayPage},
    {"Reverb", ARRAY_SIZE(reverbPage), 0, {0, 0}, reverbPage},
    {"Evolve", ARRAY_SIZE(evolvePage), 0, {0, 0}, evolvePage},
    {"Duck", ARRAY_SIZE(duckPage), 0, {0, 0}, duckPage},
    {"Rhythm", ARRAY_SIZE(randomPage), 0, {0, 0}, randomPage},
    {"Routing", ARRAY_SIZE(routing), 0, {0, 0}, routing}};
static const _NT_parameterPages parameterPages = {ARRAY_SIZE(pages), pages};
// New instances start with 16 s (8.4 MB DRAM at 48 kHz); 32 s stays selectable.
enum { kLoopSecondsMin = 8, kLoopSecondsMax = 32, kLoopSecondsDefault = 16 };
static const _NT_specification specs[] = {
    {"Loop seconds", kLoopSecondsMin, kLoopSecondsMax, kLoopSecondsDefault, kNT_typeSeconds}};
struct Algorithm : _NT_algorithm {
    Engine engine;
};
static uint32_t frames(const int32_t *s) {
    const int32_t seconds = s ? s[0] : (int32_t)kLoopSecondsDefault;
    return NT_globals.sampleRate * (uint32_t)clamp(seconds, kLoopSecondsMin, kLoopSecondsMax);
}
static void requirements(_NT_algorithmRequirements &r, const int32_t *s) {
    r.numParameters = pCount;
    r.sram = sizeof(Algorithm);
    // Loop, delay line (6 s), then the reverb lines (89,168 bytes at 48 kHz).
    r.dram = 2 * sizeof(float) * (frames(s) + NT_globals.sampleRate * 6) +
             sizeof(float) * PlateReverb::floatsNeeded(NT_globals.sampleRate);
    r.dtc = r.itc = 0;
}
static _NT_algorithm *construct(const _NT_algorithmMemoryPtrs &p, const _NT_algorithmRequirements &,
                                const int32_t *s) {
    auto *a = new (p.sram) Algorithm();
    a->parameters = parameters;
    a->parameterPages = &parameterPages;
    float *memory = (float *)p.dram;
    a->engine.init(memory, frames(s), NT_globals.sampleRate * 6, NT_globals.sampleRate,
                   memory + 2 * (frames(s) + NT_globals.sampleRate * 6));
    return a;
}
static int limitInt(int x, int a, int b) {
    return x < a ? a : (x > b ? b : x);
}
static void step(_NT_algorithm *self, float *buses, int by4) {
    auto &a = *static_cast<Algorithm *>(self);
    auto &c = a.engine.c;
    const int16_t *v = a.v;
    c.loop = v[pLoop];
    c.repeat = v[pRepeat] * .01f;
    c.drift = v[pDrift] * .01f;
    c.dub = v[pDub] * .01f;
    c.chaos = v[pChaos] * .01f;
    c.mix = v[pMix] * .01f;
    c.record = v[pRecord];
    c.freeze = v[pFreeze];
    c.reverse = v[pReverse];
    c.overdub = v[pOverdub];
    c.speed = v[pSpeed] * .01f;
    c.clear = v[pClear];
    c.bpm = v[pBpm];
    c.external = v[pClockSource];
    static const int ppqn[] = {1, 4, 24};
    c.ppqn = ppqn[(int)clamp(v[pPpqn], 0, 2)];
    c.run = v[pRun];
    c.reset = v[pReset];
    c.feedback = v[pFeedback] * .01f;
    c.lowpass = v[pLowpass];
    c.highpass = v[pHighpass];
    c.division = v[pDivision];
    c.ping = v[pPing];
    c.width = v[pWidth] * .01f;
    c.density = v[pDensity];
    c.complexity = v[pComplexity];
    c.seed = v[pSeed];
    c.tone = v[pTone] * .01f;
    c.filterType = v[pFilterType];
    c.resonance = v[pResonance] * .01f;
    c.saturation = v[pSaturation] * .01f;
    c.space = v[pSpace] * .01f;
    c.reverbDecay = v[pReverbDecay] * .01f;
    c.damping = v[pDamping] * .01f;
    c.wash = v[pWash] * .01f;
    c.evolve = v[pEvolve] * .01f;
    c.evolveRate = evolveRateBars[limitInt(v[pEvolveRate], 0, 4)];
    c.evolveTone = v[pEvolveTone];
    c.evolveFeedback = v[pEvolveFeedback];
    c.evolveSpace = v[pEvolveSpace];
    c.evolveDrift = v[pEvolveDrift];
    c.evolveWidth = v[pEvolveWidth];
    c.throwOn = v[pThrow];
    c.duckDepth = v[pDuckDepth] * .01f;
    c.duckRelease = v[pDuckRelease] * .001f;
    a.engine.prepare();
    int n = by4 * 4;
    auto read = [&](int route, int i) {
        int b = v[route];
        return b > 0 && b <= kNT_lastBus ? buses[(b - 1) * n + i] : 0.f;
    };
    // Read ALL inputs for the sample before either output write: safe in-place/cross routing.
    for (int i = 0; i < n; ++i) {
        Stereo in = {read(pInL, i), read(pInR, i)};
        float clk = read(pClock, i), rst = read(pResetCv, i);
        Stereo y = a.engine.process(in, clk, rst, read(pThrowCv, i), read(pDuckCv, i),
                                    read(pFreezeCv, i));
        int l = v[pOutL], r = v[pOutR];
        bool replace = v[pOutputMode];
        if (l == r && l > 0 && l <= kNT_lastBus) {
            float z = .5f * (y.l + y.r);
            if (replace)
                buses[(l - 1) * n + i] = z;
            else
                buses[(l - 1) * n + i] += z;
        } else {
            if (l > 0 && l <= kNT_lastBus) {
                if (replace)
                    buses[(l - 1) * n + i] = y.l;
                else
                    buses[(l - 1) * n + i] += y.l;
            }
            if (r > 0 && r <= kNT_lastBus) {
                if (replace)
                    buses[(r - 1) * n + i] = y.r;
                else
                    buses[(r - 1) * n + i] += y.r;
            }
        }
    }
}
static bool draw(_NT_algorithm *self) {
    auto &e = static_cast<Algorithm *>(self)->engine;
    char text[24];
    NT_drawText(4, 24, DUB_BUILD_LABEL);
    if (e.evolveDepth() > 0.f) // glows brighter and dimmer with the tone curve
        NT_drawText(200, 24, "EVO", 5 + limitInt((int)(5.f * (e.evolveCurve(0) + 1.f) + .5f), 0, 10));
    NT_drawText(4, 36,
                e.loop.isRecording()
                    ? "REC"
                    : (e.loop.isArmed() ? "ARMED" : (e.loop.size() ? "LOOP" : "LIVE")));
    NT_intToString(text, (int)(e.tempo() + .5f));
    NT_drawText(82, 36, text);
    NT_drawText(115, 36, "BPM");
    NT_drawText(160, 36, e.frozen() ? "FREEZE" : "");
    NT_drawText(226, 36, e.reverbOn() ? "REV" : "");
    NT_drawText(4, 48,
                e.c.external
                    ? (e.clockLost ? "EXT LOST" : (e.clockLocked ? "EXT LOCK" : "EXT WAIT"))
                    : "INTERNAL");
    NT_drawText(105, 48, e.randomActive ? "RANDOM" : "");
    NT_drawText(180, 48, e.c.dub > 0 ? "DELAY" : "");
    NT_drawText(226, 48, e.limiter.working() ? "LIM" : "");
    NT_drawText(4, 60, e.limited ? "LOOP LENGTH LIMITED" : (e.c.run ? "RUN" : "STOP / TAILS"));
    if (e.throwLevel() > 0.f)
        NT_drawText(160, 60, "THROW");
    if (e.duckLevel() > .01f) // glows with the ducking
        NT_drawText(226, 60, "DUCK", 5 + limitInt((int)(10.f * e.duckLevel() + .5f), 0, 10));
    return false;
}
// Text for SOUND (the host calls this for kNT_unitHasStrings).
static int parameterString(_NT_algorithm *, int p, int v, char *buff) {
    if (p != pSound || v != kSoundInit)
        return 0; // the host shows the number
    const char *word = "Init";
    int n = 0;
    while (word[n] && n < kNT_parameterStringSize - 1) {
        buff[n] = word[n];
        ++n;
    }
    buff[n] = 0;
    return n;
}
static const _NT_factory factory = {.guid = NT_MULTICHAR('N', 'D', 'b', '1'),
                                    .name = "NT Dub Machine",
                                    .description = "Stereo tape loop + generative dub delay",
                                    .numSpecifications = ARRAY_SIZE(specs),
                                    .specifications = specs,
                                    .calculateRequirements = requirements,
                                    .construct = construct,
                                    .step = step,
                                    .draw = draw,
                                    .tags = kNT_tagEffect | kNT_tagDelay,
                                    .parameterString = parameterString};
// Deliberately kept in ordinary .text, as proven on the device; _NT_DRAM_SECTION is optional.
uintptr_t pluginEntry(_NT_selector s, uint32_t data) {
    switch (s) {
    case kNT_selector_version:
        return kNT_apiVersionCurrent;
    case kNT_selector_numFactories:
        return 1;
    case kNT_selector_factoryInfo:
        return data == 0 ? (uintptr_t)&factory : 0;
    }
    return 0;
}
