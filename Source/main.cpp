// Native disting NT adapter. DSP owns no heap memory; the host supplies all buffers.
#include "Engine.h"
#include "ApiCompatibility.h"
#include "UserSlots.h"
#include "Version.h"
#include <distingnt/serialisation.h>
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
    // Appended in Beta 0.2 b9 (user slots).
    pSound,
    pSaveTo,
    pCount
};
// SOUND value space, fixed for good: 0-6 are reserved for the built-in presets of plan step 6,
// 7 is Init, 8-11 are User 1-4. Stored SOUND values and slots keep their meaning when the
// built-ins arrive (only the minimum moves down to 0).
enum { kSoundInit = 7, kSoundUser1 = 8, kSoundLast = kSoundUser1 + UserSlots::kSlots - 1 };
static const char *const loopNames[] = {"1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars"};
static const char *const delayNames[] = {"1/16",       "1/8 triplet", "1/16 dotted", "1/8",
                                         "1/8 dotted", "1/4",         "1/4 dotted",  "1/2",
                                         "1/2 dotted", "1 bar"};
static const char *const offOn[] = {"Off", "On"};
static const char *const clockNames[] = {"Internal", "External CV"};
static const char *const ppqnNames[] = {"1", "4", "24"};
static const char *const densityNames[] = {"Quarter", "Eighth", "Sixteenth"};
static const char *const filterNames[] = {"Soft", "LP", "BP", "HP"};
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
    // SOUND recalls a user slot (or the defaults, "Init"). "Save to" stores the current sound;
    // the host asks the user to confirm the change (kNT_unitConfirm), then the plug-in sets it
    // back to "-".
    {"SOUND", kSoundInit, kSoundLast, kSoundInit, kNT_unitHasStrings, 0, nullptr},
    {"Save to", 0, UserSlots::kSlots, 0, kNT_unitConfirm, 0, nullptr}};
static_assert(ARRAY_SIZE(parameters) == pCount, "One table row per parameter");
static_assert((int)pCount <= (int)UserSlots::kCapacity, "A user slot must hold every parameter");
// What a user slot recalls: the sound (pages Performance, Dub Delay, Reverb, Rhythm). Not the
// state of the running take (Looper), not tempo and sync (Transport), not the wiring (Routing),
// not the two preset controls. One entry per parameter, in the order of the Param enum: a new
// parameter does not compile until it is classified here.
static const bool isSound[] = {
    true,  true,  true,  true,  true,  true,         // LOOP REPEAT DRIFT DUB DELAY CHAOS MIX
    false, false, false, false, false, false,        // Record arm Freeze Reverse Overdub Speed Clear
    false, false, false, false, false,               // BPM Clock source Clock PPQN Run Reset
    true,  true,  true,  true,  true,  true,         // Feedback Lowpass Highpass Division Ping Width
    true,  true,  true,                              // Density Complexity Seed
    false, false, false, false, false, false, false, // Input L/R Output L/R Output mode Clock Reset CV
    true,  true,  true,  true,                       // TONE Filter type Resonance Saturation
    true,  true,  true,  true,                       // SPACE Reverb decay Damping Wash
    false, false};                                   // SOUND Save to
static_assert(ARRAY_SIZE(isSound) == pCount, "Classify every parameter for the user slots");
static const uint8_t performance[] = {pLoop, pRepeat, pDrift, pDub,  pChaos,
                                      pMix,  pTone,   pSpace, pSound};
// SPACE and SOUND live on the Performance page; every parameter sits on exactly one page.
static const uint8_t presetPage[] = {pSaveTo};
static const uint8_t reverbPage[] = {pReverbDecay, pDamping, pWash};
static const uint8_t looper[] = {pRecord, pFreeze, pReverse, pOverdub, pSpeed, pClear};
static const uint8_t transport[] = {pBpm, pClockSource, pPpqn, pRun, pReset};
static const uint8_t delayPage[] = {pFeedback,   pLowpass,   pHighpass,   pDivision, pPing,
                                    pWidth,      pFilterType, pResonance, pSaturation};
static const uint8_t randomPage[] = {pDensity, pComplexity, pSeed};
static const uint8_t routing[] = {pInL, pInR, pOutL, pOutR, pOutputMode, pClock, pResetCv};
#define PAGE(name, a) {.name = name, .numParams = ARRAY_SIZE(a), .params = a}
static const _NT_parameterPage pages[] = {
    {"Performance", ARRAY_SIZE(performance), 0, {0, 0}, performance},
    {"Looper", ARRAY_SIZE(looper), 0, {0, 0}, looper},
    {"Transport", ARRAY_SIZE(transport), 0, {0, 0}, transport},
    {"Dub Delay", ARRAY_SIZE(delayPage), 0, {0, 0}, delayPage},
    {"Reverb", ARRAY_SIZE(reverbPage), 0, {0, 0}, reverbPage},
    {"Rhythm", ARRAY_SIZE(randomPage), 0, {0, 0}, randomPage},
    {"Presets", ARRAY_SIZE(presetPage), 0, {0, 0}, presetPage},
    {"Routing", ARRAY_SIZE(routing), 0, {0, 0}, routing}};
static const _NT_parameterPages parameterPages = {ARRAY_SIZE(pages), pages};
// New instances start with 16 s (8.4 MB DRAM at 48 kHz); 32 s stays selectable.
enum { kLoopSecondsMin = 8, kLoopSecondsMax = 32, kLoopSecondsDefault = 16 };
static const _NT_specification specs[] = {
    {"Loop seconds", kLoopSecondsMin, kLoopSecondsMax, kLoopSecondsDefault, kNT_typeSeconds}};
enum Message { kNoMessage, kSavedMessage, kEmptyMessage, kLoadedMessage, kInitMessage };
struct Algorithm : _NT_algorithm {
    Engine engine;
    UserSlots slots;
    // Preset logic. It runs in step(), once per block (see presets()); construct and
    // deserialise only set the guards, draw only reads the message.
    uint32_t latch = 0;       // samples during which SOUND is only followed, never recalled
    uint32_t loadGuard = 0;   // samples after a preset load during which "Save to" cannot arm
    uint32_t messageLeft = 0; // samples the display message stays
    uint32_t saveHeld = 0;    // samples "Save to" has rested on its value
    int16_t lastSound = kSoundInit, saveValue = 0;
    int8_t recall = -1;       // SOUND value being recalled, or -1
    uint8_t cursor = 0;       // next parameter of the running recall
    uint8_t message = kNoMessage, messageSlot = 0;
    bool saveArmed = false;   // true once "Save to" was seen on "-"
};
static int limit(int x, int a, int b) {
    return x < a ? a : (x > b ? b : x);
}
static uint32_t seconds(float s) {
    return (uint32_t)(NT_globals.sampleRate * s);
}
static void show(Algorithm &a, Message m, int slot) {
    a.message = (uint8_t)m;
    a.messageSlot = (uint8_t)slot;
    a.messageLeft = seconds(2.f);
}
// What parameter i becomes when SOUND value "sound" is recalled: the stored value, or the
// default for Init and for parameters the slot is too old to know. Always inside the range.
static int16_t recallTarget(const Algorithm &a, int sound, int i) {
    const _NT_parameter &q = parameters[i];
    int value = q.def;
    if (sound >= kSoundUser1 && sound <= kSoundLast && i < a.slots.count(sound - kSoundUser1))
        value = a.slots.value(sound - kSoundUser1, i);
    return (int16_t)limit(value, q.min, q.max);
}
// User slots, once per block of n samples. Saving copies the parameter values; recalling writes
// stored values back into the real NT parameters (so the NT display, the NT preset and later
// hand edits stay coherent), at most kRecallPerBlock per block. The engine smooths every
// control, which makes the recall a short cross-fade.
enum { kRecallPerBlock = 8 };
static void presets(Algorithm &a, int n) {
    const int16_t *v = a.v;
    const int sound = v[pSound], save = v[pSaveTo];
    const uint32_t block = (uint32_t)n;
    a.messageLeft = a.messageLeft > block ? a.messageLeft - block : 0;
    a.loadGuard = a.loadGuard > block ? a.loadGuard - block : 0;
    if (a.slots.busy()) {
        // A preset load was interrupted in the middle of writing a slot: touch nothing now.
        a.lastSound = (int16_t)sound;
        return;
    }
    // Save: only after "-" was seen outside the load guard (a preset loaded with a stuck value
    // never saves, even if its values arrive a few blocks after construction), after the value
    // rested for a quarter second (a value merely passed while scrolling never saves, should a
    // host path skip the confirmation), and not in the middle of a recall (it would store a mix).
    if (save != a.saveValue) {
        a.saveValue = (int16_t)save;
        a.saveHeld = 0;
    } else if (a.saveHeld < seconds(.25f)) {
        a.saveHeld += block;
    }
    if (save == 0) {
        if (!a.loadGuard)
            a.saveArmed = true;
    } else if (a.saveArmed && a.recall < 0 && a.saveHeld >= seconds(.25f) && save >= 1 &&
               save <= UserSlots::kSlots) {
        a.saveArmed = false;
        a.slots.store(save - 1, v, pCount);
        int32_t index = NT_algorithmIndex(&a);
        if (index >= 0) {
            NT_setParameterFromAudio((uint32_t)index, pSaveTo + NT_parameterOffset(), 0);
            NT_setParameterFromAudio((uint32_t)index, pSound + NT_parameterOffset(),
                                     (int16_t)(kSoundUser1 + save - 1));
        }
        a.recall = -1;
        a.latch = seconds(.5f); // our own SOUND write must not start a recall
        show(a, kSavedMessage, save);
    }
    if (a.latch) {
        // After construction, after a preset load and after a save SOUND is only followed:
        // loading an NT preset must not overwrite the values it was saved with.
        a.latch = a.latch > block ? a.latch - block : 0;
        a.lastSound = (int16_t)sound;
    } else if (sound != a.lastSound) {
        a.lastSound = (int16_t)sound;
        // An empty slot or a reserved value changes nothing; a recall that is still running
        // then finishes, so the sound never stops half way between two slots.
        if (sound == kSoundInit) {
            a.recall = (int8_t)sound;
            a.cursor = 0;
            show(a, kInitMessage, 0);
        } else if (sound >= kSoundUser1 && sound <= kSoundLast) {
            int slot = sound - kSoundUser1;
            if (a.slots.empty(slot)) {
                show(a, kEmptyMessage, slot + 1);
            } else if (NT_algorithmIndex(&a) >= 0) {
                a.recall = (int8_t)sound;
                a.cursor = 0;
                show(a, kLoadedMessage, slot + 1);
            }
        }
    }
    if (a.recall >= 0) {
        int32_t index = NT_algorithmIndex(&a);
        if (index < 0) {
            a.recall = -1;
            return;
        }
        int writes = 0;
        while (a.cursor < pCount && writes < kRecallPerBlock) {
            int i = a.cursor++;
            if (!isSound[i])
                continue;
            int16_t target = recallTarget(a, a.recall, i);
            if (v[i] != target) {
                NT_setParameterFromAudio((uint32_t)index, (uint32_t)i + NT_parameterOffset(),
                                         target);
                ++writes;
            }
        }
        if (a.cursor >= pCount)
            a.recall = -1;
    }
}
static uint32_t frames(const int32_t *s) {
    const int32_t seconds = s ? s[0] : (int32_t)kLoopSecondsDefault;
    return NT_globals.sampleRate * (uint32_t)clamp(seconds, kLoopSecondsMin, kLoopSecondsMax);
}
static void requirements(_NT_algorithmRequirements &r, const int32_t *s) {
    r.numParameters = pCount;
    r.sram = sizeof(Algorithm); // includes the four user slots (UserSlots)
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
    // The values of a loading preset arrive: follow SOUND, no recall, no save.
    a->latch = a->loadGuard = seconds(.5f);
    return a;
}
static void step(_NT_algorithm *self, float *buses, int by4) {
    auto &a = *static_cast<Algorithm *>(self);
    auto &c = a.engine.c;
    const int16_t *v = a.v;
    presets(a, by4 * 4);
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
        Stereo y = a.engine.process(in, clk, rst);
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
    NT_drawText(4, 36,
                e.loop.isRecording()
                    ? "REC"
                    : (e.loop.isArmed() ? "ARMED" : (e.loop.size() ? "LOOP" : "LIVE")));
    NT_intToString(text, (int)(e.tempo() + .5f));
    NT_drawText(82, 36, text);
    NT_drawText(115, 36, "BPM");
    NT_drawText(160, 36, e.c.freeze ? "FREEZE" : "");
    NT_drawText(226, 36, e.reverbOn() ? "REV" : "");
    NT_drawText(4, 48,
                e.c.external
                    ? (e.clockLost ? "EXT LOST" : (e.clockLocked ? "EXT LOCK" : "EXT WAIT"))
                    : "INTERNAL");
    NT_drawText(105, 48, e.randomActive ? "RANDOM" : "");
    NT_drawText(180, 48, e.c.dub > 0 ? "DELAY" : "");
    NT_drawText(226, 48, e.limiter.working() ? "LIM" : "");
    const Algorithm &a = *static_cast<Algorithm *>(self);
    if (a.messageLeft && a.message != kNoMessage) {
        // A short note about the user slots replaces the bottom line for two seconds.
        const char digit = (char)('0' + limit(a.messageSlot, 0, 9));
        char *t = text;
        auto put = [&](const char *q) {
            while (*q && t < text + sizeof text - 1)
                *t++ = *q++;
        };
        const char number[2] = {digit, 0};
        switch (a.message) {
        case kSavedMessage:
            put("SAVED U");
            put(number);
            put(" - SAVE PRESET");
            break;
        case kEmptyMessage:
            put("U");
            put(number);
            put(" EMPTY");
            break;
        case kLoadedMessage:
            put("LOADED U");
            put(number);
            break;
        default:
            put("SOUND INIT");
        }
        *t = 0;
        NT_drawText(4, 60, text);
    } else {
        NT_drawText(4, 60,
                    e.limited ? "LOOP LENGTH LIMITED" : (e.c.run ? "RUN" : "STOP / TAILS"));
    }
    return false;
}
// Text for SOUND and "Save to" (the host calls this for kNT_unitHasStrings / kNT_unitConfirm).
static int parameterString(_NT_algorithm *, int p, int v, char *buff) {
    const char *word = nullptr;
    int user = 0;
    if (p == pSound) {
        if (v == kSoundInit)
            word = "Init";
        else if (v >= kSoundUser1 && v <= kSoundLast)
            user = v - kSoundUser1 + 1;
    } else if (p == pSaveTo) {
        if (v == 0)
            word = "-";
        else if (v >= 1 && v <= UserSlots::kSlots)
            user = v;
    }
    if (user)
        word = "User ";
    if (!word)
        return 0; // the host shows the number
    int n = 0;
    while (word[n] && n < kNT_parameterStringSize - 2) {
        buff[n] = word[n];
        ++n;
    }
    if (user)
        buff[n++] = (char)('0' + user);
    buff[n] = 0;
    return n;
}
// The user slots travel in the NT preset: a version number and one flat array of integers per
// used slot (the value of every parameter, by position). Only the JSON patterns of the official
// examples are used.
static const char *const slotNames[UserSlots::kSlots] = {"dubU1", "dubU2", "dubU3", "dubU4"};
static void serialise(_NT_algorithm *self, _NT_jsonStream &stream) {
    const Algorithm &a = *static_cast<Algorithm *>(self);
    stream.addMemberName("dubUv");
    stream.addNumber(1);
    for (int k = 0; k < UserSlots::kSlots; ++k) {
        UserSlots::Record r;
        a.slots.snapshot(k, r);
        if (!r.count)
            continue;
        stream.addMemberName(slotNames[k]);
        stream.openArray();
        for (int i = 0; i < r.count; ++i)
            stream.addNumber((int)r.v[i]);
        stream.closeArray();
    }
}
static bool deserialise(_NT_algorithm *self, _NT_jsonParse &parse) {
    Algorithm &a = *static_cast<Algorithm *>(self);
    // A preset is loading: follow SOUND, no recall, no save. The guards are set first and the
    // running recall is stopped last, so nothing can restart in between; they are set again
    // when the parse ends (guard()), so the half second counts from there.
    auto guard = [&](bool result) {
        a.latch = a.loadGuard = seconds(.5f);
        a.saveArmed = false;
        a.recall = -1;
        return result;
    };
    guard(true);
    int members = 0, version = 1;
    if (!parse.numberOfObjectMembers(members))
        return guard(false);
    bool seen[UserSlots::kSlots] = {};
    for (int m = 0; m < members; ++m) {
        int slot = -1;
        for (int k = 0; k < UserSlots::kSlots && slot < 0; ++k)
            if (parse.matchName(slotNames[k]))
                slot = k;
        if (slot >= 0) {
            int n = 0;
            if (!parse.numberOfArrayElements(n))
                return guard(false);
            // Read every element (API 14 cannot skip a value); keep what fits.
            int16_t values[UserSlots::kCapacity];
            int kept = 0;
            for (int i = 0; i < n; ++i) {
                int x = 0;
                if (!parse.number(x))
                    return guard(false);
                if (kept < UserSlots::kCapacity)
                    values[kept++] = (int16_t)limit(x, -32768, 32767);
            }
            // A layout this build does not know (version above 1) is read and left out.
            if (version == 1) {
                a.slots.store(slot, values, kept);
                seen[slot] = true;
            }
        } else if (parse.matchName("dubUv")) {
            if (!parse.number(version))
                return guard(false);
        } else if (!parse.skipMember()) {
            return guard(false);
        }
    }
    for (int k = 0; k < UserSlots::kSlots; ++k)
        if (!seen[k])
            a.slots.clear(k);
    return guard(true);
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
                                    .serialise = serialise,
                                    .deserialise = deserialise,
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
