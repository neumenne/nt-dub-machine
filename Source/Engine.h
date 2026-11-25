#pragma once
#include "DubDelay.h"
#include "Limiter.h"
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
    bool freeze = false, reverse = false, overdub = false, record = false, clear = false,
         run = true, reset = false, external = false, ping = true;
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
    float recordedBeatSamples = 24000;
    bool eventHeld = false;
    uint32_t loopCapacity = 0;
    // Clock-loss fallback (external clock only). noClock counts samples since the last clock
    // edge and is NOT cleared by Reset or Run, so those restart at once during a fallback.
    // measured: beatSamples holds a tempo measured from the external clock.
    uint32_t noClock = 0, lostAfter = 96000;
    bool measured = false;
    void resetClock();

  public:
    Controls c;
    TapeLooper loop;
    DubDelay delay;
    RhythmEngine rhythm;
    TapeCharacter tape;
    Limiter limiter;
    bool clockLocked = false, randomActive = false, limited = false;
    // True while the source is external and no clock edge arrived for 2 s: the engine then
    // free-runs at the last measured tempo, or at the BPM parameter if none was ever measured.
    bool clockLost = false;
    uint32_t ticks = 0;
    void init(float *memory, uint32_t loopFrames, uint32_t delayFrames, float sampleRate);
    void prepare();
    Stereo process(Stereo in, float clock = 0, float reset = 0);
    float tempo() const {
        return 60.f * sr / beatSamples;
    }
    static float loopBeats(int n);
    static float delayBeats(int n);
};
} // namespace dub
