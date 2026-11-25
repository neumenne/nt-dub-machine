#pragma once
#include "Common.h"
namespace ref011 {
struct RhythmEvent {
    bool active = false, reverse = false;
    float start = 0, fraction = 1;
};
class RhythmEngine {
    uint32_t state = 1, step = 0;
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    float random() {
        return (next() >> 8) * (1.f / 16777216.f);
    }

  public:
    void reset(uint32_t seed) {
        state = seed ? seed : 1;
        step = 0;
    }
    RhythmEvent tick(float repeat, float chaos, int density, int complexity);
    uint32_t rng() const {
        return state;
    }
};
} // namespace ref011
