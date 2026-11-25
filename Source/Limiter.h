#pragma once
#include "Common.h"
namespace dub {
// Stereo-linked feed-forward peak limiter without lookahead (zero latency).
// Attack is instantaneous, then a short hold and a one-pole release.
// While the input peak stays at or below the ceiling the signal is returned untouched.
class Limiter {
    float gain = 1, release = .0001f;
    uint32_t hold = 0, holdSamples = 480;

  public:
    static constexpr float ceiling = 5.f; // volts

    void init(float sr) {
        holdSamples = (uint32_t)(sr * .01f);
        release = 1.f - expf(-1.f / (sr * .15f));
        gain = 1;
        hold = 0;
    }
    bool active() const {
        return gain < 1.f;
    }
    float currentGain() const {
        return gain;
    }
    Stereo process(Stereo x) {
        float l = fabsf(x.l), r = fabsf(x.r), peak = l > r ? l : r;
        if (peak * gain > ceiling) {
            gain = ceiling / peak;
            hold = holdSamples;
        } else if (hold) {
            --hold;
        } else if (gain < 1.f) {
            // Aim slightly above unity: a plain one-pole stalls just below 1 in float.
            gain += release * (1.001f - gain);
            if (gain > 1.f)
                gain = 1.f;
        }
        if (!(gain < 1.f))
            return x;
        return {clamp(x.l * gain, -ceiling, ceiling), clamp(x.r * gain, -ceiling, ceiling)};
    }
};
} // namespace dub
