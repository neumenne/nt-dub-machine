#pragma once
#include "../../Source/Common.h"
namespace refb13 {
using namespace dub;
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

  public:
    void init(float *memory, uint32_t frames) {
        data = memory;
        capacity = frames;
        clear();
    }
    void clear() {
        write = filled = 0;
        delay = 1;
        fb = 0;
        lp = hp = {};
        ic1 = ic2 = {};
        holdDc = {};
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
} // namespace refb13
