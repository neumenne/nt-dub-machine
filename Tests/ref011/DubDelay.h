#pragma once
#include "Common.h"
namespace ref011 {
class DubDelay {
    float *data = nullptr;
    uint32_t capacity = 0, write = 0, filled = 0;
    float delay = 1, fb = 0, lpA = .3f, hpA = .001f, lpTarget = .3f, hpTarget = .001f;
    Stereo lp, hp;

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
    }
    void filters(float sr, float low, float high) {
        lpTarget = 1.f - expf(-6.2831853f * clamp(low, 200.f, sr * .4f) / sr);
        hpTarget = 1.f - expf(-6.2831853f * clamp(high, 10.f, 2000.f) / sr);
    }
    Stereo process(Stereo in, float samples, float feedback, float ping, float drift, float smooth);
    uint32_t valid() const {
        return filled;
    }
};
} // namespace ref011
