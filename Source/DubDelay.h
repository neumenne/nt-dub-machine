#pragma once
#include "Common.h"
namespace dub {
// Stereo feedback delay. The loop filter has four types:
//   Soft: one-pole low-pass then one-pole high-pass, exactly the Beta 0.1.1 loop.
//   LP / BP / HP: a trapezoidal (TPT) state-variable filter with resonance, placed before the
//   two one-pole filters. Its outputs are peak-normalised, so the linear loop gain never
//   exceeds min(feedback, 1) at any frequency.
class DubDelay {
  public:
    enum Type { kSoft, kLowpass, kBandpass, kHighpass };
    // Feedback 0..1 is the loop gain. Above 1 the gain stays at exactly 1 ("hold") and the
    // recirculated signal cross-fades from the filtered loop to the raw line, reaching the raw
    // line alone at 1.10. A held chord is then no longer re-filtered on every pass, so it stays a
    // chord instead of collapsing to the filter's favourite frequency. (It still darkens slowly:
    // the interpolated read is a gentle low-pass on every pass, and a 2 Hz DC blocker stays.) Nothing in the loop has
    // gain above 1, and every sample written passes the write saturator, so the line content is
    // bounded by the saturator ceiling at the time of writing (5/drive, at most 5 V).
    static float maxFeedback() {
        return 1.10f;
    }

  private:
    float *data = nullptr;
    uint32_t capacity = 0, write = 0, filled = 0;
    float delay = 1, fb = 0, lpA = .3f, hpA = .001f, lpTarget = .3f, hpTarget = .001f;
    Stereo lp, hp;
    // State-variable filter. w[] are the output weights dry/low/band/high; they always sum to 1.
    Stereo ic1, ic2;
    // Hold path (feedback above 1): a 2 Hz DC blocker is the only filter left in the loop.
    Stereo holdDc;
    float dcA = .00026f;
    float g = .3f, k = 2, norm = 1, gTarget = .3f, kTarget = 2, normTarget = 1;
    float w[4] = {1, 0, 0, 0};
    int type = kSoft;
    bool svfOn = false;
    // Write saturator drive D >= 1: y = (5/D) * sat(D * x / 5). D = 1 is the 0.1.1 soft clip.
    float drive = 1, driveTarget = 1;
    // Head switch (jumpTo): while fadeLeft > 0 the old read position (oldDelay) is cross-faded
    // into the new one (jumpDelay) instead of gliding the delay time through every length in
    // between (the gliding read is what makes the loud pitch "zip"). A newer target that arrives
    // during a fade is kept in pending and starts when the fade ends (newest wins).
    float oldDelay = 1, jumpDelay = 1, pending = 0, invFade = 1.f / 2880.f;
    uint32_t fadeLeft = 0, fadeLen = 2880;
    bool hasPending = false;

  public:
    void init(float *memory, uint32_t frames) {
        data = memory;
        capacity = frames;
        clear();
    }
    // Length of a head switch in samples (60 ms is set by the engine).
    void setFadeLength(uint32_t samples) {
        fadeLen = samples < 1 ? 1 : samples;
        invFade = 1.f / (float)fadeLen;
    }
    // Change the delay time by cross-fading two read heads instead of gliding. Control rate.
    void jumpTo(float samples);
    bool switching() const {
        return fadeLeft > 0;
    }
    // Put the read head straight onto a delay time (start-up, the line is empty): no fade.
    void placeAt(float samples) {
        delay = clampFinite(samples, 1.f, capacity - 2.f);
        fadeLeft = 0;
        hasPending = false;
    }
    // Forget a waiting target (only used when Engine::crossfadeAllDivisionChanges is false:
    // a newer change by hand then glides instead).
    void cancelPending() {
        hasPending = false;
    }
    void clear() {
        write = filled = 0;
        delay = 1;
        fb = 0;
        lp = hp = {};
        ic1 = ic2 = {};
        holdDc = {};
        fadeLeft = 0;
        hasPending = false;
    }
    // Control rate. low/high in Hz, tone -1..1 (0 = neutral), resonance and saturation 0..1.
    void configure(float sr, float low, float high, float tone, int filterType, float resonance,
                   float saturation);
    void filters(float sr, float low, float high) {
        configure(sr, low, high, 0, kSoft, 0, 0);
    }
    // Once per block: flush denormal-range states and heal non-finite ones.
    void hygiene();
    Stereo process(Stereo in, float samples, float feedback, float ping, float drift, float smooth);
    // The smoothed loop gain, for the Wash return (it shares the loop headroom).
    float currentFeedback() const {
        return fb;
    }
    uint32_t valid() const {
        return filled;
    }
    uint32_t size() const {
        return capacity;
    }
    // b21, for the grains' chunk rendering: the raw line and the index written next.
    const float *frames() const {
        return data;
    }
    uint32_t writeIndex() const {
        return write;
    }
    // Beta 0.3 grains: read the line 'distance' samples behind the write head (fractional,
    // linear interpolation), with the same rule as the echo tap: unwritten samples are zero.
    // Const: the echo path is untouched. distance is clamped to 1 .. capacity - 2.
    Stereo readBack(float distance) const {
        float d = clampFinite(distance, 1.f, capacity - 2.f), q = write - d;
        if (q < 0)
            q += capacity;
        if (q >= capacity)
            q -= capacity;
        uint32_t i = (uint32_t)q, j = (i + 1 == capacity) ? 0 : i + 1;
        const float t = q - i;
        const bool all = filled == capacity;
        const Stereo a = (all || i < filled) ? Stereo(data[2 * i], data[2 * i + 1]) : Stereo();
        const Stereo b = (all || j < filled) ? Stereo(data[2 * j], data[2 * j + 1]) : Stereo();
        return mix(a, b, t);
    }
    // The same read for a distance already known to lie inside the written part of the line
    // (GrainCloud::start checks the whole grain): no written-part test per tap.
    Stereo readWritten(float distance) const {
        float d = clampFinite(distance, 1.f, capacity - 2.f), q = write - d;
        if (q < 0)
            q += capacity;
        if (q >= capacity)
            q -= capacity;
        const uint32_t i = (uint32_t)q, j = (i + 1 == capacity) ? 0 : i + 1;
        const float t = q - i, a = 1.f - t;
        return Stereo(data[2 * i] * a + data[2 * j] * t, data[2 * i + 1] * a + data[2 * j + 1] * t);
    }
    // For tests and diagnostics.
    bool filterActive() const {
        return svfOn;
    }
    float weight(int n) const {
        return w[n & 3];
    }
    float currentDrive() const {
        return drive;
    }
    float stateMagnitude(int n) const {
        const float s[8] = {lp.l, lp.r, hp.l, hp.r, ic1.l, ic1.r, ic2.l, ic2.r};
        return fabsf(s[n & 7]);
    }
};
} // namespace dub
