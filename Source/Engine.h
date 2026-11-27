#pragma once
#include "DubDelay.h"
#include "Evolve.h"
#include "GrainCloud.h"
#include "Limiter.h"
#include "PlateReverb.h"
#include "RhythmEngine.h"
#include "TapeCharacter.h"
#include "TapeLooper.h"
namespace dub {
struct Controls {
    int loop = 4, division = 4, density = 1, complexity = 2, seed = 1, ppqn = 4;
    float repeat = .2f, drift = .15f, dub = .3f, chaos = .1f, mix = .5f, bpm = 120, feedback = .55f,
          lowpass = 4500, highpass = 100, speed = 1, width = 1;
    // Appended in Beta 0.2. The defaults reproduce Beta 0.1.1 exactly.
    int filterType = 0; // DubDelay::Type
    float tone = 0, resonance = 0, saturation = 0;
    // Appended in Beta 0.2 step 3. space == 0 and wash == 0 switch the reverb off entirely.
    float space = 0, reverbDecay = .4f, damping = .6f, wash = 0;
    bool freeze = false, reverse = false, overdub = false, record = false, clear = false,
         run = true, reset = false, external = false, ping = true;
    // Appended in Beta 0.2 step 4. evolve == 0 leaves every control exactly as set.
    float evolve = 0;
    int evolveRate = 8; // bars per new point
    bool evolveTone = true, evolveFeedback = true, evolveSpace = true, evolveDrift = true,
         evolveWidth = true;
    // Appended in Beta 0.2 step 5. throwOn false and no CV at the inputs change nothing.
    bool throwOn = false;
    // Appended in Beta 0.2 step 6. Set by the adapter for a short time after a SOUND change:
    // a Delay division change then switches heads instead of gliding (no pitch "zip").
    bool divisionJump = false;
    float duckDepth = 1.f, duckRelease = .08f; // 0..1, seconds (owner's choice, b13)
    // Appended in Beta 0.3 (grains). grain == 0 (the default) leaves the engine exactly as it
    // was: nothing of the grain path runs.
    float grain = 0, grainSize = .5f, grainSpray = .3f, grainDensity = .5f, grainReverse = 0,
          grainFeed = 0;
    int grainMode = 0, grainPitch = 3; // GrainCloud::Mode, index into GrainCloud::ratio
    bool evolveGrains = true;
};
// The controls EVOLVE may move, as the engine uses them (equal to Controls at depth 0).
struct Effective {
    float tone = 0, resonance = 0, feedback = .55f, space = 0, drift = .15f, width = 1;
};
class Engine {
    float sr = 48000, smooth = .001f, phase = 0, beatSamples = 24000;
    uint32_t age = 0, pulseAge = 0, pulses = 0, sinceTick = 0;
    bool clockHigh = false, resetHigh = false, seenClock = false, oldRecord = false,
         oldClear = false, oldReset = false, oldRun = true, oldExternal = false;
    int oldSeed = 1, oldPpqn = 4;
    float lastLow = -1, lastHigh = -1, lastTone = 0, lastResonance = 0, lastSaturation = 0;
    int lastType = 0;
    Stereo lastSource;
    Smooth mixS, driftS, dubS, widthS, speedS, wetGate;
    // Ping pong cross-fades (a user slot may switch it while echoes run). It starts on its
    // target, so a constant setting is exactly the old hard switch.
    Smooth pingS;
    bool pingSet = false;
    float recordedBeatSamples = 24000;
    bool eventHeld = false;
    uint32_t loopCapacity = 0;
    // Clock-loss fallback (external clock only). noClock counts samples since the last clock
    // edge and is NOT cleared by Reset or Run, so those restart at once during a fallback.
    // measured: beatSamples holds a tempo measured from the external clock.
    uint32_t noClock = 0, lostAfter = 96000;
    bool measured = false;
    // Reverb. Off is exactly the path without a reverb. Clearing zeroes the lines a piece per
    // block; the reverb only ever starts from silent lines, so no stale tail can return.
    enum { kReverbOff, kReverbClearing, kReverbOn };
    int reverbState = kReverbOff;
    bool reverbPresent = false, flushWanted = false;
    Smooth revS, dirS, washS, revInS;
    float revTarget = 0, dirTarget = 1, washTarget = 0, delayFeedback = 0;
    float lastDecay = -1, lastDamping = -1, lastSpace = -1, spaceRoot = 0;
    // EVOLVE: the curves, the effective controls, and whether the transport ran in the last
    // block (prepare() runs before process()). evolveBlocks paces filter recomputation.
    Evolver evolver;
    Effective fx;
    bool lastRunning = false;
    uint32_t evolveBlocks = 0, samplesSincePrepare = 0;
    float knobTone = 0, knobResonance = 0, toneCurve = 0;
    bool evolveStarted = false;
    void prepareEvolve();
    int lastDivision = -1;
    // Step 5. THROW: gate (parameter or Throw CV through a Schmitt trigger), envelope g, target
    // send level. Ducker: key from Duck CV with peak hold, envelope, depth. Freeze CV: Schmitt
    // trigger with a lock-out after each change.
    bool throwHigh = false, freezeHigh = false, freezeGate = false;
    uint32_t freezeLock = 0, freezeLockN = 48, freezeLowFor = 0, freezeReleaseN = 144,
             duckHold = 0, duckHoldN = 720;
    float throwG = 0, throwAtk = .007f, throwRel = .0003f, throwFade = 1;
    Smooth throwFadeS, duckDepthS;
    float duckHeld = 0, duckEnv = 0, duckAtk = .01f, duckRel = .0001f, lastDuckRelease = -1;
    void prepareReverb();
    void resetClock();
    // Beta 0.3 grains. grainWork: anything of the grain path must run this block (level or
    // feed not yet at 0, or grains still sounding); otherwise the path is skipped entirely.
    Smooth grainS, feedS;
    float grainTarget = 0, feedTarget = 0, grainA = .3f, lastGrainLow = -1;
    // Clear: the grain bus fades from its last value to 0 over 5 ms instead of jumping.
    Stereo grainLp, grainLast;
    // b19: the voices run every second sample (CPU); grainPrev/grainCur hold the last two
    // results, the sample in between is their mean. tickLatched keeps a 1/16 tick that fell on
    // a skipped sample for the next call.
    Stereo grainPrev, grainCur;
    bool grainOdd = false, tickLatched = false;
    // Half rate only for grains at unison or pitched down: pitched up, the read runs faster than
    // the line and half rate would fold high partials down (a faint metallic layer, review b19).
    bool grainHalf = true;
    uint32_t clearLeft = 0, clearLen = 240;
    float invClear = 1.f / 240.f;
    bool grainWork = false;
    void prepareGrains();

  public:
    Controls c;
    TapeLooper loop;
    DubDelay delay;
    RhythmEngine rhythm;
    TapeCharacter tape;
    Limiter limiter;
    PlateReverb reverb;
    GrainCloud grains;
    // Tuning value (not a parameter): how far the direct wet signal steps back at SPACE 100
    // (0.6 = down to 0.4, 0 = echoes stay as loud). The owner chose 0.6 by ear (2026-11-25).
    float directDip = .6f;
    // Tuning switch (not a parameter): head switch also for Delay division changes by hand.
    // The owner chose it by ear on the device (2026-11-27, b15): no gliding "zip" any more.
    bool crossfadeAllDivisionChanges = true;
    // Tuning values (not parameters): THROW raises the send towards
    // clamp(throwScale * DUB DELAY, throwMin, throwMax). b12..b18: 2 / 1 / 2 (owner on the device,
    // b18: "very slight, minimal"); b19: 4 / 1.5 / 3, about twice as strong again.
    float throwScale = 4.f, throwMin = 1.5f, throwMax = 3.f;
    bool clockLocked = false, randomActive = false, limited = false;
    // True while the source is external and no clock edge arrived for 2 s: the engine then
    // free-runs at the last measured tempo, or at the BPM parameter if none was ever measured.
    bool clockLost = false;
    uint32_t ticks = 0;
    // Display meters (step 7, b16): the largest echo and reverb level (volts) since the adapter
    // last reset them. They only observe the audio; nothing reads them inside the engine.
    float echoPeak = 0, reverbPeak = 0, grainPeak = 0;
    // Beta 0.3, for the display: the grain level after smoothing (0 = off).
    float grainLevel() const {
        return grainS.value;
    }
    void meterReverb(Stereo r) {
        const float a = fabsf(r.l), b = fabsf(r.r), m = a > b ? a : b;
        if (m > reverbPeak)
            reverbPeak = m;
    }
    // reverbMemory: PlateReverb::floatsNeeded(sampleRate) floats, or null for no reverb.
    void init(float *memory, uint32_t loopFrames, uint32_t delayFrames, float sampleRate,
              float *reverbMemory = nullptr);
    bool reverbOn() const {
        return reverbState == kReverbOn;
    }
    // Depth of EVOLVE after smoothing (0 = off) and the curves (0 = A ... 3 = D), for the display.
    float evolveDepth() const {
        return evolver.depth();
    }
    float evolveCurve(int i) const {
        return evolver.value(i);
    }
    const Effective &effective() const {
        return fx;
    }
    // Step 5, for the display: freeze from the parameter or the gate; throw and duck activity.
    bool frozen() const {
        return c.freeze || freezeGate;
    }
    float throwLevel() const {
        return throwG;
    }
    float duckLevel() const {
        return duckEnv;
    }
    void prepare();
    // throwCv, duckCv, freezeCv: the step-5 inputs in volts (0 when not routed).
    Stereo process(Stereo in, float clock = 0, float reset = 0, float throwCv = 0,
                   float duckCv = 0, float freezeCv = 0);
    float tempo() const {
        return 60.f * sr / beatSamples;
    }
    static float loopBeats(int n);
    static float delayBeats(int n);
};
} // namespace dub
