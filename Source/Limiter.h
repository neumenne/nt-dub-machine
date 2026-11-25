#pragma once
#include "Common.h"
namespace dub {
// Stereo-linked feed-forward peak limiter without lookahead (zero latency).
// Attack is instantaneous, then a hold and a one-pole release. The hold is re-armed while an
// over-level input sits close to the ceiling, so steady tones down to 20 Hz are not re-shaped every cycle.
// While the input peak stays at or below the ceiling the signal is returned untouched.
class Limiter {
    float gain = 1, release = .0001f;
    uint32_t hold = 0, holdSamples = 480;

  public:
    static constexpr float ceiling = 5.f; // volts

    void init(float sr) {
        holdSamples = (uint32_t)(sr * .025f);
        release = 1.f - expf(-1.f / (sr * .15f));
        gain = 1;
        hold = 0;
    }
    bool active() const {
        return gain < 1.f;
    }
    // For the display: only reductions worth showing (a rounding-sized one is not).
    bool working() const {
        return gain < .99f;
    }
    float currentGain() const {
        return gain;
    }
    Stereo process(Stereo x) {
        x = {safe(x.l), safe(x.r)}; // NaN/Inf never reach the gain computer or the output
        float l = fabsf(x.l), r = fabsf(x.r), peak = l > r ? l : r;
        if (peak * gain > ceiling) {
            gain = ceiling / peak;
            hold = holdSamples;
        } else if (peak > ceiling && peak * gain > .97f * ceiling) {
            // Still over and close to the ceiling: keep holding. Legal input never re-arms, so
            // after an over the gain always returns to exact unity.
            hold = holdSamples;
        } else if (hold) {
            --hold;
        } else if (gain < 1.f) {
            // Aim slightly above unity: a plain one-pole stalls just below 1 in float.
            gain += release * (1.001f - gain);
            if (gain > 1.f)
                gain = 1.f;
        }
        // Untouched only if nothing is over: in the sample where the release snaps back to unity
        // the input may already be above the ceiling again, so that case goes through the clamp.
        if (!(gain < 1.f) && !(peak > ceiling))
            return x;
        return {clamp(x.l * gain, -ceiling, ceiling), clamp(x.r * gain, -ceiling, ceiling)};
    }
};
} // namespace dub
