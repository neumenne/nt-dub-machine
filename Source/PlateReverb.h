#pragma once
#include "Common.h"
namespace dub {
// Dark stereo plate reverb: mono in, stereo out. A figure-8 tank of two halves (modulated
// allpass, delay, damping low-pass, allpass, delay) behind six input diffusers, after the
// published Griesinger/Dattorro topology, with own lengths and taps.
// The tank runs at half the sample rate behind a 5th-order Butterworth half-band filter, so it
// carries nothing above 0.2 x the sample rate. In front of the tank sits the "ceiling": a
// 4th-order low-pass set by Damping (5 kHz down to 600 Hz), which is what makes the reverb dark.
// Design: docs/design/step3-reverb.md.
// All memory comes from the host; nothing here allocates.
class PlateReverb {
  public:
    enum { kLines = 14, kTaps = 6, kStates = 16 };
    // Length in tank samples of a reference length given at 24 kHz tank rate.
    static uint32_t scaled(uint32_t reference, float sampleRate);
    static uint32_t floatsNeeded(float sampleRate);
    void init(float *memory, float sampleRate);
    // Tuning switch (not a parameter). false: the Wash return can never self-oscillate; the
    // owner chose this by ear on the device (2026-11-25). true: 5 to 8 dB stronger, but the
    // loop gain at single tank modes can exceed 1, so extreme settings may settle into a
    // standing drone (still bounded in level). Takes effect at the next configure().
    bool strongWash = false;
    // Control rate. decay and damping 0..1.
    void configure(float decay, float damping);
    // Zero the lines a piece at a time (control rate). restart() begins, clearStep() continues
    // and returns true once everything is zero.
    void restart();
    bool clearStep(uint32_t maxFloats);
    // Once per block: flush small filter states, heal smoothed values.
    void hygiene();
    bool healthy() const {
        return !broken && isfinite(outL) && isfinite(outR);
    }
    // One input sample at the full rate, one stereo output sample.
    Stereo process(float in);
    // Tank nodes for the Wash return, scaled so that the gain from the reverb input to here is
    // at most 1 at every frequency, and clamped to +-5 V. Valid after process().
    Stereo wash() const {
        return washOut;
    }
    // For tests and diagnostics.
    float decayGain() const {
        return kd;
    }
    float nodeMagnitude() const {
        float a = fabsf(nodeA), b = fabsf(nodeB);
        return a > b ? a : b;
    }
    const float *memoryBegin() const {
        return data;
    }
    uint32_t memoryFloats() const {
        return total;
    }
    float state(int n) const {
        // 10 and 11 are the two oscillators (they never rest); all others rest at silence.
        const float s[kStates] = {hp,   tone2B, dampA, dampB, dn0,   dn1,    upL0,   upL1,
                                  upR0, upR1,   lfoS1, lfoS2, dnOdd, tone1A, tone2A, tone1B};
        return s[n % kStates];
    }

  private:
    struct Line {
        float *d = nullptr;
        uint32_t n = 1, w = 0;
    };
    Line line[kLines];
    float *data = nullptr;
    uint32_t total = 0, clearPos = 0;
    uint32_t delayA = 1, delayB = 1; // nominal delay of the two modulated allpasses
    uint32_t tapL[kTaps] = {}, tapR[kTaps] = {};
    float fsI = 24000, cs = .001f, hpA = .03f, depth = 19.f;
    float kd = .5f, kdT = .5f, gIn = .8f, gInT = .8f, nW = .5f, nWT = .5f;
    float dampC = .4f, dampCT = .4f, toneG = .3f, toneGT = .3f;
    float hp = 0, dampA = 0, dampB = 0;
    // Ceiling low-pass: two state-variable sections (A, B), two states each.
    float tone1A = 0, tone2A = 0, tone1B = 0, tone2B = 0;
    float lfoS1 = 0, lfoC1 = 1, lfoS2 = 0, lfoC2 = 1, lfoE1 = 0, lfoE2 = 0;
    float nodeA = 0, nodeB = 0, outL = 0, outR = 0;
    float dn0 = 0, dn1 = 0, dnOdd = 0, upL0 = 0, upL1 = 0, upR0 = 0, upR1 = 0;
    Stereo washOut, washLast;
    bool odd = false;
    bool broken = false;
    // The sample written k tank samples ago (1 <= k < n).
    __attribute__((always_inline)) static float tap(const Line &q, uint32_t k) {
        return q.d[q.w >= k ? q.w - k : q.w + q.n - k];
    }
    __attribute__((always_inline)) void tick(float x);
    __attribute__((always_inline)) void half(Line *q, float in, float want, float &damp);
    void resetState();
};
} // namespace dub
