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
    // Appended in Beta 0.2 b10 (inert), built-in sounds since b14 (step 6): SOUND 0..7 recalls
    // 30 sound parameters (see soundParams). The plug-in stores no presets of its own (owner's
    // decision, 2026-11-26; user slots were tried in b9 and removed).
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
    // Appended in Beta 0.3 b17 (grains). GRAIN 0 (the default) changes nothing.
    pGrain,
    pGrainMode,
    pGrainPitch,
    pGrainSize,
    pGrainSpray,
    pGrainDensity,
    pGrainReverse,
    pGrainFeed,
    pEvolveGrains,
    pCount
};
// SOUND value space, fixed for good: 0-6 are reserved for the built-in presets of plan step 6,
// 7 is Init. Step 6 only moves the minimum down to 0.
enum { kSoundFirst = 0, kSoundInit = 7 };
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
static const char *const grainModeNames[] = {"Mist", "Shine", "Pulse"};
static const char *const grainPitchNames[] = {"-12", "-7", "-5", "0", "+5", "+7", "+12"};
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
    {"SOUND", kSoundFirst, kSoundInit, kSoundInit, kNT_unitHasStrings, 0, nullptr},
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
        NT_PARAMETER_CV_INPUT("Freeze CV", 0, 0)
    {"GRAIN", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Grain mode", 0, 2, 0, kNT_unitEnum, 0, grainModeNames},
    {"Grain pitch", 0, 6, 3, kNT_unitEnum, 0, grainPitchNames},
    {"Grain size", 0, 100, 50, kNT_unitPercent, 0, nullptr},
    {"Grain spray", 0, 100, 30, kNT_unitPercent, 0, nullptr},
    {"Grain density", 0, 100, 50, kNT_unitPercent, 0, nullptr},
    {"Grain reverse", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Grain feed", 0, 100, 0, kNT_unitPercent, 0, nullptr},
    {"Evolve grains", 0, 1, 1, kNT_unitEnum, 0, offOn}};
static_assert(ARRAY_SIZE(parameters) == pCount, "One table row per parameter");
static const uint8_t performance[] = {pLoop, pRepeat, pDrift,  pDub,    pChaos, pMix,
                                      pTone, pSpace,  pEvolve, pSound, pThrow, pGrain};
// SPACE, EVOLVE, SOUND, THROW and GRAIN live on the Performance page; every parameter sits on exactly
// one page.
static const uint8_t duckPage[] = {pDuckDepth, pDuckRelease};
static const uint8_t evolvePage[] = {pEvolveRate,  pEvolveTone,  pEvolveFeedback,
                                     pEvolveSpace, pEvolveDrift, pEvolveWidth, pEvolveGrains};
static const uint8_t grainPage[] = {pGrainMode,    pGrainPitch,   pGrainSize, pGrainSpray,
                                    pGrainDensity, pGrainReverse, pGrainFeed};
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
    {"Grain", ARRAY_SIZE(grainPage), 0, {0, 0}, grainPage},
    {"Evolve", ARRAY_SIZE(evolvePage), 0, {0, 0}, evolvePage},
    {"Duck", ARRAY_SIZE(duckPage), 0, {0, 0}, duckPage},
    {"Rhythm", ARRAY_SIZE(randomPage), 0, {0, 0}, randomPage},
    {"Routing", ARRAY_SIZE(routing), 0, {0, 0}, routing}};
static const _NT_parameterPages parameterPages = {ARRAY_SIZE(pages), pages};
// New instances start with 16 s (8.4 MB DRAM at 48 kHz); 32 s stays selectable.
enum { kLoopSecondsMin = 8, kLoopSecondsMax = 32, kLoopSecondsDefault = 16 };
static const _NT_specification specs[] = {
    {"Loop seconds", kLoopSecondsMin, kLoopSecondsMax, kLoopSecondsDefault, kNT_typeSeconds}};
// Built-in sounds (step 6, design docs/design/step6-sounds.md). A sound sets these 30
// parameters; everything else (loop length, the running take, transport, routing, THROW,
// Seed, the CV inputs) stays as it is. Init (SOUND 7) sets the parameter defaults.
static const uint8_t soundParams[] = {
    pRepeat,     pDrift,       pDub,           pChaos,          pMix,        pFeedback,
    pLowpass,    pHighpass,    pDivision,      pPing,           pWidth,      pDensity,
    pComplexity, pTone,        pFilterType,    pResonance,      pSaturation, pSpace,
    pReverbDecay, pDamping,    pWash,          pEvolve,         pEvolveRate, pEvolveTone,
    pEvolveFeedback, pEvolveSpace, pEvolveDrift, pEvolveWidth,  pDuckDepth,  pDuckRelease,
    // b18 (Beta 0.3): the grain parameters. Old presets keep GRAIN 0 (a recall never runs
    // while a preset loads); Fog, Deep Water, Tape Echo and Clean set the grain defaults.
    pGrain, pGrainMode, pGrainPitch, pGrainSize, pGrainSpray, pGrainDensity, pGrainReverse,
    pGrainFeed, pEvolveGrains};
enum { kSoundParams = ARRAY_SIZE(soundParams), kBuiltIn = kSoundInit };
static_assert(kSoundParams == 39, "Thirty-nine sound parameters (30 + 9 grain, b18)");
static const char *const soundNames[] = {"Fog",     "Deep Water", "Tape Echo", "Cloud",
                                         "Shimmer", "Stutter",    "Clean",     "Init"};
static_assert(ARRAY_SIZE(soundNames) == kSoundInit + 1, "One name per SOUND value");
// One row per built-in sound, values in parameter units, in the order of soundParams.
static const int16_t sounds[kBuiltIn][kSoundParams] = {
    // REP DRF DUB CHA MIX  FB    LP   HP DIV PP WID DEN CPX TONE FLT RES SAT SPC DEC DMP WSH EVO RT  T  F  S  D  W DDP DREL
    // then GRAIN MODE PITCH SIZE SPRAY DENS REV FEED EVG (b18; Cloud FB 85->80, Shimmer FB 70->65;
    // b19 Stutter GRAIN 55->85, density 60->90, owner on the device)
    {0, 30, 60, 0, 45, 70, 4500, 100, 4, 1, 110, 1, 2, -35, 1, 10, 30, 45, 55, 60, 20, 50, 3, 1, 1, 1, 1, 1, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1},  // Fog
    {0, 15, 55, 5, 40, 65, 3000, 250, 6, 1, 100, 1, 2, -10, 2, 45, 25, 35, 40, 60, 15, 60, 2, 1, 0, 0, 0, 0, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1},  // Deep Water
    {0, 45, 50, 0, 40, 60, 4500, 120, 4, 0, 80, 1, 2, -20, 0, 0, 55, 20, 30, 70, 5, 0, 1, 1, 1, 1, 1, 1, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1},  // Tape Echo
    {0, 20, 60, 0, 60, 80, 4500, 80, 7, 1, 130, 1, 2, -25, 1, 0, 20, 60, 70, 70, 35, 50, 4, 1, 1, 1, 1, 1, 100, 200, 50, 0, 3, 75, 60, 70, 20, 15, 1},  // Cloud
    {0, 10, 50, 0, 50, 65, 6000, 300, 5, 1, 140, 1, 2, 15, 3, 20, 10, 50, 60, 40, 30, 40, 3, 1, 0, 1, 0, 1, 100, 80, 45, 1, 6, 60, 15, 50, 0, 35, 1},  // Shimmer
    {60, 5, 45, 40, 45, 40, 4500, 300, 0, 1, 120, 2, 3, 0, 2, 30, 20, 15, 30, 60, 0, 40, 1, 1, 0, 0, 0, 1, 100, 80, 85, 2, 3, 30, 50, 90, 30, 0, 1},  // Stutter
    {0, 5, 40, 0, 30, 35, 8000, 80, 3, 1, 100, 1, 2, 10, 0, 0, 0, 15, 30, 60, 0, 0, 1, 1, 1, 1, 1, 1, 100, 80, 0, 0, 3, 50, 30, 50, 0, 0, 1}};  // Clean
enum { kColumns = 54 }; // 54 columns x 4 pixels = the left 216 pixels of the display
struct Algorithm : _NT_algorithm {
    Engine engine;
    // SOUND recall, all in step(), once per block. latch: samples from the first step() during
    // which SOUND is only followed (a loading NT preset keeps its own values). A new SOUND value
    // must rest for kSoundRest before it is applied (scrolling past sounds applies only the
    // last). recall: the SOUND being written (-1 none), cursor: next entry of soundParams.
    // jumpWindow: samples during which a Delay division change switches heads (no "zip").
    uint32_t latch = 0, rested = 0, jumpWindow = 0;
    int16_t lastSound = kSoundInit, seenSound = kSoundInit;
    int8_t recall = -1;
    uint8_t cursor = 0;
    bool started = false;
    // Step 7 (own controls, design docs/design/step7-ui.md). reloadWanted: set by customUi()
    // (left encoder press), taken by step(). synced: TONE, FEEDBACK, SPACE as the pots last
    // knew them (setupUi or our own pot writes); draw() asks the host to re-sync the pots when
    // a value moved by other means (a sound recall, CV, MIDI, the menu). throwByButton: THROW
    // was switched on by button 1 and must be switched off again even if the release is missed.
    volatile bool reloadWanted = false;
    int16_t synced[3] = {0, 55, 0}, seen[3] = {0, 55, 0};
    // Frames during which draw() ignores a pot after our own write to it (the host may apply a
    // write late, and a turning pot writes every frame).
    uint8_t ownWrite[3] = {};
    bool throwByButton = false;
    // b19: samples during which draw() shows MIX large in the middle (the NT's own hint line
    // covers the bottom bars for a few seconds after an encoder turn). Set by customUi(),
    // counted down by step().
    volatile uint32_t mixShow = 0;
    // Display history (written by step(), read by draw()): one column per 1/32 note, newest at
    // index head, older ones to the right. Levels 0..15; throwMark: THROW was active.
    uint8_t echoCol[kColumns] = {}, reverbCol[kColumns] = {}, grainCol[kColumns] = {};
    int8_t evolveCol[kColumns] = {};
    bool throwMark[kColumns] = {};
    uint8_t head = 0;
    uint32_t colSamples = 0;
    float colEcho = 0, colReverb = 0, colGrain = 0;
    bool colThrow = false;
};
static int16_t soundValue(int sound, int k) {
    const int p = soundParams[k];
    const _NT_parameter &q = parameters[p];
    int value = (sound >= 0 && sound < kBuiltIn) ? sounds[sound][k] : q.def;
    return (int16_t)(value < q.min ? q.min : (value > q.max ? q.max : value));
}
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
// SOUND, once per block of n samples: wait for SOUND to rest, then write the sound's values
// into the real NT parameters, at most kWritesPerBlock per block (the engine smooths every
// control, so the recall is a short cross-fade; a Delay division change switches heads).
enum { kWritesPerBlock = 8 };
static void sounds_step(Algorithm &a, int n) {
    const uint32_t sr = NT_globals.sampleRate, block = (uint32_t)n;
    const int sound = a.v[pSound];
    if (!a.started) {
        a.started = true;
        a.latch = sr / 2; // 0.5 s from the first block: a loading preset is never overwritten
    }
    a.jumpWindow = a.jumpWindow > block ? a.jumpWindow - block : 0;
    if (a.latch) {
        a.latch = a.latch > block ? a.latch - block : 0;
        a.lastSound = a.seenSound = (int16_t)sound;
        a.reloadWanted = false; // a press while a preset loads is ignored
        return;
    }
    if (a.reloadWanted) {
        // Left encoder press: load the selected sound again, at once (no rest needed).
        a.reloadWanted = false;
        a.seenSound = a.lastSound = (int16_t)sound;
        if (sound >= kSoundFirst && sound <= kSoundInit) {
            a.recall = (int8_t)sound;
            a.cursor = 0;
            a.jumpWindow = sr / 2;
        }
    } else if (sound != a.seenSound) {
        a.seenSound = (int16_t)sound;
        a.rested = 0;
    } else if (sound != a.lastSound) {
        a.rested += block;
        if (a.rested >= sr * 3 / 20) { // 150 ms
            a.lastSound = (int16_t)sound;
            if (sound >= kSoundFirst && sound <= kSoundInit) {
                a.recall = (int8_t)sound;
                a.cursor = 0;
                a.jumpWindow = sr / 2;
            }
        }
    }
    if (a.recall < 0)
        return;
    const int32_t index = NT_algorithmIndex(&a);
    if (index < 0) {
        a.recall = -1;
        return;
    }
    int writes = 0;
    while (a.cursor < kSoundParams && writes < kWritesPerBlock) {
        const int k = a.cursor++;
        const int16_t target = soundValue(a.recall, k);
        if (a.v[soundParams[k]] != target) {
            NT_setParameterFromAudio((uint32_t)index, soundParams[k] + NT_parameterOffset(),
                                     target);
            ++writes;
        }
    }
    if (a.cursor >= kSoundParams)
        a.recall = -1;
}
// Display history, once per block after the audio: the loudest echo and reverb level of the
// current 1/32 note; a finished column moves in at the left. Frozen: the picture stands still.
static uint8_t level15(float volts) {
    // 0..15 on a square-root scale: level k from 5 V * (k/15)^2 (5 V = 15, 0.55 V = 5,
    // 22 mV = 1). No library call (sqrtf could be one).
    if (!(volts > 0.f))
        return 0;
    int k = 15;
    while (k > 0 && volts < 5.f * (k * k) / 225.f)
        --k;
    return (uint8_t)k;
}
static void history_step(Algorithm &a, int n) {
    auto &e = a.engine;
    a.colEcho = fmaxf(a.colEcho, finiteOr(e.echoPeak, 0.f));
    a.colReverb = fmaxf(a.colReverb, finiteOr(e.reverbPeak, 0.f));
    a.colGrain = fmaxf(a.colGrain, finiteOr(e.grainPeak, 0.f));
    e.echoPeak = e.reverbPeak = e.grainPeak = 0.f;
    a.colThrow = a.colThrow || e.throwLevel() > .05f;
    a.colSamples += (uint32_t)n;
    {
        const uint32_t left = a.mixShow; // one read: customUi() may set it meanwhile
        a.mixShow = left > (uint32_t)n ? left - (uint32_t)n : 0;
    }
    const float bpm = clampFinite(e.tempo(), 20.f, 400.f);
    const uint32_t every = (uint32_t)(NT_globals.sampleRate * 60.f / bpm / 8.f); // 1/32 note
    if (a.colSamples < every)
        return;
    // Keep the remainder, so columns follow the 1/32 note exactly on average; after a tempo
    // jump (a large remainder) start afresh.
    a.colSamples = a.colSamples - every < every ? a.colSamples - every : 0;
    if (!e.frozen()) {
        a.head = (uint8_t)(a.head ? a.head - 1 : kColumns - 1);
        a.echoCol[a.head] = level15(a.colEcho);
        a.reverbCol[a.head] = level15(a.colReverb);
        a.grainCol[a.head] = level15(a.colGrain);
        const float curve = e.evolveDepth() > 0.f ? finiteOr(e.evolveCurve(0), 0.f) : 0.f;
        a.evolveCol[a.head] = (int8_t)limitInt((int)(curve * 100.f), -100, 100);
        a.throwMark[a.head] = a.colThrow;
    }
    a.colEcho = a.colReverb = a.colGrain = 0.f;
    a.colThrow = false;
}
static void step(_NT_algorithm *self, float *buses, int by4) {
    auto &a = *static_cast<Algorithm *>(self);
    auto &c = a.engine.c;
    const int16_t *v = a.v;
    sounds_step(a, by4 * 4);
    c.divisionJump = a.jumpWindow > 0;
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
    c.grain = v[pGrain] * .01f;
    c.grainMode = v[pGrainMode];
    c.grainPitch = v[pGrainPitch];
    c.grainSize = v[pGrainSize] * .01f;
    c.grainSpray = v[pGrainSpray] * .01f;
    c.grainDensity = v[pGrainDensity] * .01f;
    c.grainReverse = v[pGrainReverse] * .01f;
    c.grainFeed = v[pGrainFeed] * .01f;
    c.evolveGrains = v[pEvolveGrains];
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
    history_step(a, n);
}
// EVOLVE as the centre pot press sees it: Off (EVOLVE 0), Slow (32 bars or slower), Fast.
enum { kEvolveOff, kEvolveSlow, kEvolveFast };
static int evolveMode(const int16_t *v) {
    if (v[pEvolve] <= 0)
        return kEvolveOff;
    return v[pEvolveRate] >= 3 ? kEvolveSlow : kEvolveFast; // 3 = 32 bars
}
// One value bar of the bottom row: 36 x 6 pixels at x. Bipolar bars fill from the middle.
static void valueBar(int x, const char *name, float amount, bool bipolar, float mark = -1.f) {
    NT_drawText(x, 62, name, 8, kNT_textLeft, kNT_textTiny);
    const int x0 = x + 24, x1 = x0 + 36, y0 = 56, y1 = 62;
    NT_drawShapeI(kNT_box, x0, y0, x1, y1, 4);
    amount = clamp(finiteOr(amount, 0.f), bipolar ? -1.f : 0.f, 1.f);
    const int mid = bipolar ? (x0 + x1) / 2 : x0;
    const int end = bipolar ? mid + (int)(amount * 17.f)
                            : (amount > 0.f ? x0 + 1 + (int)(amount * 34.f) : mid);
    if (end != mid)
        NT_drawShapeI(kNT_rectangle, end > mid ? mid + (bipolar ? 0 : 1) : end, y0 + 2,
                      end > mid ? end : mid, y1 - 2, 12);
    if (mark >= 0.f) {
        const int xm = x0 + 1 + (int)(mark * 34.f);
        NT_drawShapeI(kNT_line, xm, y0 - 1, xm, y1 + 1, 7);
    }
}
// The whole screen (step 7). Line 1: sound, tempo, clock, state, build number. Middle: the
// echoes as bars running from left to right and fading, the reverb as mist behind them, the
// EVOLVE curve as a slow line; tags on the right. Bottom: TONE, FDBK, SPACE, MIX.
static bool draw(_NT_algorithm *self) {
    Algorithm &a = *static_cast<Algorithm *>(self);
    auto &e = a.engine;
    const int16_t *v = a.v;
    {
        // A value that changed since the last frame to something the pots do not know (not our
        // own pot write, even one that lands late) moved under the pots: the host calls
        // setupUi() again, so the soft takeover starts from the new value.
        const int16_t now[3] = {v[pTone], v[pFeedback], v[pSpace]};
        bool moved = false;
        for (int i = 0; i < 3; ++i) {
            if (a.ownWrite[i])
                --a.ownWrite[i]; // our pot is moving it: the pot knows
            else
                moved = moved || (now[i] != a.seen[i] && now[i] != a.synced[i]);
            a.seen[i] = now[i];
        }
        if (moved) {
            for (int i = 0; i < 3; ++i)
                a.synced[i] = now[i];
            NT_requestSetupUi();
        }
    }
    const int head = limitInt(a.head, 0, kColumns - 1); // one copy: step() may move it
    char text[24];
    {
        // The sound's name, with "*" once a sound parameter differs from it (not while
        // resting, recalling or just after a recall, while the last writes land).
        const int sound = limitInt(v[pSound], kSoundFirst, kSoundInit);
        bool edited = false;
        if (a.recall < 0 && a.seenSound == a.lastSound &&
            a.jumpWindow < NT_globals.sampleRate * 9 / 20)
            for (int k = 0; k < kSoundParams && !edited; ++k)
                edited = v[soundParams[k]] != soundValue(sound, k);
        int t = 0;
        for (const char *q = soundNames[sound]; *q && t < 20; ++q)
            text[t++] = *q;
        if (edited)
            text[t++] = '*';
        text[t] = 0;
        NT_drawText(0, 8, text, 15);
    }
    NT_intToString(text, (int)(e.tempo() + .5f));
    NT_drawText(118, 8, text, 10, kNT_textRight);
    NT_drawText(121, 8, "BPM", 6);
    if (e.c.external)
        NT_drawText(142, 7, e.clockLost ? "EXT LOST" : (e.clockLocked ? "EXT" : "EXT WAIT"),
                    e.clockLost ? 15 : 8, kNT_textLeft, kNT_textTiny);
    const char *state = e.frozen()
                            ? "FREEZE"
                            : (e.loop.isRecording()
                                   ? "REC"
                                   : (e.loop.isArmed() ? "ARMED"
                                                       : (!e.c.run ? "STOP"
                                                                   : (e.loop.size() ? "LOOP" : ""))));
    NT_drawText(222, 8, state, e.frozen() || e.loop.isRecording() ? 15 : 9, kNT_textRight);
    {
        // The build number, dim, at the top right (e.g. "0.2 b16").
        static const char kPrefix[] = "NT DUB MACHINE ";
        const char *label = DUB_BUILD_LABEL;
        bool prefixed = true;
        for (int i = 0; kPrefix[i]; ++i)
            prefixed = prefixed && label[i] == kPrefix[i];
        NT_drawText(255, 7, prefixed ? label + sizeof kPrefix - 1 : label, 4, kNT_textRight,
                    kNT_textTiny);
    }
    // Middle: x 0..215, y 12..50, centre line y 31. Column k (0 = newest) sits at x 4k.
    const int top = 12, bottom = 50, centre = 31;
    for (int k = 0; k < kColumns; ++k) {
        const int i = (head + k) % kColumns, x = 4 * k;
        if (a.reverbCol[i]) // mist: a dim block, brighter for a louder reverb
            NT_drawShapeI(kNT_rectangle, x, top, x + 3, bottom, 1 + a.reverbCol[i] / 4);
        const int level = a.echoCol[i];
        if (level || a.throwMark[i]) {
            const int h = 1 + level * 18 / 15;
            const int colour = a.throwMark[i] ? 15 : limitInt(level + 2, 3, 15);
            NT_drawShapeI(kNT_rectangle, x, centre - h, x + 2, centre + h, colour);
        }
    }
    {
        // Grains (b18): one or two sparkle pixels per column at fixed pseudo-random heights;
        // Shine pitched up sparkles in the upper half, pitched down in the lower half.
        const bool shine = v[pGrainMode] == GrainCloud::kShine;
        const int pitch = v[pGrainPitch] - 3;
        const int lo = shine && pitch > 0 ? top + 1 : (shine && pitch < 0 ? centre + 1 : top + 1);
        const int span = shine && pitch != 0 ? centre - top - 2 : bottom - top - 2;
        for (int k = 0; k < kColumns; ++k) {
            const int i = (head + k) % kColumns, level = a.grainCol[i];
            if (!level)
                continue;
            const int x = 4 * k + 1, colour = limitInt(level + 2, 3, 15);
            const int y = lo + (i * 37 + 11) % span;
            NT_drawShapeI(kNT_line, x, y, x, y, colour);
            if (level > 7) {
                const int y2 = lo + (i * 53 + 29) % span;
                NT_drawShapeI(kNT_line, x + 1, y2, x + 1, y2, colour);
            }
        }
    }
    if (e.evolveDepth() > 0.f) {
        int lastY = centre - a.evolveCol[head] * 16 / 100;
        for (int k = 1; k < kColumns; ++k) {
            const int i = (head + k) % kColumns;
            const int y = centre - a.evolveCol[i] * 16 / 100;
            NT_drawShapeI(kNT_line, 4 * (k - 1) + 1, lastY, 4 * k + 1, y, 9);
            lastY = y;
        }
    }
    if (a.mixShow) {
        // MIX large in the middle while the right encoder turns (the NT's hint line covers the
        // bottom bars then). The value shown is the parameter, so a late write shows up too.
        char m[12] = "MIX ";
        NT_intToString(m + 4, v[pMix]);
        int t = 4;
        while (m[t] && t < 9)
            ++t;
        m[t++] = '%';
        m[t] = 0;
        NT_drawShapeI(kNT_rectangle, 56, 16, 160, 46, 0);
        NT_drawShapeI(kNT_box, 56, 16, 160, 46, 8);
        NT_drawText(108, 38, m, 15, kNT_textCentre, kNT_textLarge);
    }
    // Tags, tiny, on the right of the middle.
    int ty = 18;
    auto tag = [&](const char *word, int colour) {
        if (ty > 50) // five tags fit above the bottom row; the rest wait their turn
            return;
        NT_drawText(222, ty, word, colour, kNT_textLeft, kNT_textTiny);
        ty += 8;
    };
    if (e.throwLevel() > 0.f)
        tag("THROW", 15);
    if (e.duckLevel() > .01f) // glows with the ducking
        tag("DUCK", 5 + limitInt((int)(10.f * e.duckLevel() + .5f), 0, 10));
    {
        const int mode = evolveMode(v);
        if (mode != kEvolveOff) // glows brighter and dimmer with the tone curve
            tag(mode == kEvolveSlow ? "EVO S" : "EVO F",
                5 + limitInt((int)(5.f * (e.evolveCurve(0) + 1.f) + .5f), 0, 10));
    }
    if (e.grainLevel() > 0.f) { // the grain mode, glowing with the grain level
        static const char *const words[] = {"MIST", "SHINE", "PULSE"};
        tag(words[limitInt(v[pGrainMode], 0, 2)],
            5 + limitInt((int)(10.f * e.grainLevel() + .5f), 0, 10));
    }
    if (e.randomActive)
        tag("RANDOM", 8);
    if (e.limiter.working())
        tag("LIM", 12);
    if (e.limited)
        tag("SHORT", 12); // the loop length is limited by the memory
    // Bottom: the four main values.
    valueBar(0, "TONE", v[pTone] * .01f, true);
    valueBar(64, "FDBK", v[pFeedback] / (float)kFeedbackMaxPercent, false,
             100.f / kFeedbackMaxPercent);
    valueBar(128, "SPACE", v[pSpace] * .01f, false);
    valueBar(192, "MIX", v[pMix] * .01f, false);
    return true; // the whole screen is ours
}
// Own controls (step 7). The host gives us these controls while our display is shown.
static const uint32_t kOurControls = kNT_encoderL | kNT_encoderR | kNT_encoderButtonL |
                                     kNT_potL | kNT_potC | kNT_potR | kNT_potButtonC |
                                     kNT_button1 | kNT_button2;
enum { kOwnWriteFrames = 8 }; // about a quarter of a second of frames
static uint32_t hasCustomUi(_NT_algorithm *) {
    return kOurControls;
}
static float potTone(int16_t tone) {
    return (tone + 100) * .005f;
}
static void customUi(_NT_algorithm *self, const _NT_uiData &d) {
    Algorithm &a = *static_cast<Algorithm *>(self);
    const int32_t index = NT_algorithmIndex(self);
    if (index < 0)
        return;
    const uint32_t offset = NT_parameterOffset();
    auto set = [&](int p, int value) {
        const _NT_parameter &q = parameters[p];
        NT_setParameterFromUi((uint32_t)index, (uint32_t)p + offset,
                              (int16_t)limitInt(value, q.min, q.max));
    };
    auto pressed = [&](uint32_t b) { return (d.controls & b) && !(d.lastButtons & b); };
    auto released = [&](uint32_t b) { return !(d.controls & b) && (d.lastButtons & b); };
    if (d.encoders[0])
        set(pSound, a.v[pSound] + d.encoders[0]);
    if (d.encoders[1]) {
        set(pMix, a.v[pMix] + d.encoders[1]);
        a.mixShow = NT_globals.sampleRate * 2; // two seconds
    }
    auto pot = [&](int i) { return clamp(finiteOr(d.pots[i], 0.f), 0.f, 1.f); };
    if (d.controls & kNT_potL) {
        a.synced[0] = (int16_t)limitInt((int)(pot(0) * 200.f + .5f) - 100, -100, 100);
        set(pTone, a.synced[0]);
        a.ownWrite[0] = kOwnWriteFrames;
    }
    if (d.controls & kNT_potC) {
        a.synced[1] = (int16_t)limitInt((int)(pot(1) * kFeedbackMaxPercent + .5f), 0,
                                        kFeedbackMaxPercent);
        set(pFeedback, a.synced[1]);
        a.ownWrite[1] = kOwnWriteFrames;
    }
    if (d.controls & kNT_potR) {
        a.synced[2] = (int16_t)limitInt((int)(pot(2) * 100.f + .5f), 0, 100);
        set(pSpace, a.synced[2]);
        a.ownWrite[2] = kOwnWriteFrames;
    }
    if (pressed(kNT_potButtonC)) {
        // EVOLVE: Off -> Slow (50, 32 bars) -> Fast (100, 8 bars) -> Off.
        switch (evolveMode(a.v)) {
        case kEvolveOff:
            set(pEvolve, 50), set(pEvolveRate, 3);
            break;
        case kEvolveSlow:
            set(pEvolve, 100), set(pEvolveRate, 1);
            break;
        default:
            set(pEvolve, 0);
            break;
        }
    }
    if (pressed(kNT_button1)) { // THROW while the button is held
        set(pThrow, 1);
        a.throwByButton = true;
    } else if (a.throwByButton && (released(kNT_button1) || !(d.controls & kNT_button1))) {
        set(pThrow, 0); // also when the release happened on another screen
        a.throwByButton = false;
    }
    if (pressed(kNT_button2))
        set(pFreeze, a.v[pFreeze] ? 0 : 1);
    if (pressed(kNT_encoderButtonL))
        a.reloadWanted = true;
}
static void setupUi(_NT_algorithm *self, _NT_float3 &pots) {
    Algorithm &a = *static_cast<Algorithm *>(self);
    const int16_t *v = self->v;
    if (a.throwByButton) {
        // Our screen comes back: a THROW held by button 1 ends (the button cannot be held
        // through the screen change in a way we would see).
        const int32_t index = NT_algorithmIndex(self);
        if (index >= 0)
            NT_setParameterFromUi((uint32_t)index, pThrow + NT_parameterOffset(), 0);
        a.throwByButton = false;
    }
    a.synced[0] = v[pTone], a.synced[1] = v[pFeedback], a.synced[2] = v[pSpace];
    pots[0] = potTone(v[pTone]);
    pots[1] = v[pFeedback] / (float)kFeedbackMaxPercent;
    pots[2] = v[pSpace] * .01f;
}
// Text for SOUND (the host calls this for kNT_unitHasStrings).
static int parameterString(_NT_algorithm *, int p, int v, char *buff) {
    if (p != pSound || v < kSoundFirst || v > kSoundInit)
        return 0; // the host shows the number
    const char *word = soundNames[v];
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
                                    .hasCustomUi = hasCustomUi,
                                    .customUi = customUi,
                                    .setupUi = setupUi,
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
