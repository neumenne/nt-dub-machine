#pragma once
#include "Common.h"
namespace dub {
// EVOLVE: four slow random curves on the bar grid (design: docs/design/step4-evolve.md).
// Each curve moves from point to point along a smoothstep, so it never leaves the range of its
// two end points. Block rate only; no allocation.
class Evolver {
  public:
    enum { kCurves = 4 };
    // Curve values in [-1, 1]: A tone/resonance, B feedback/space, C drift, D width.
    float value(int i) const {
        return x[i & 3];
    }
    float depth() const {
        return d;
    }
    // Seed the generators (Seed change, first start); the curves continue where they are.
    void reseed(int seed);
    // Start a new segment for every curve from its current value at bar 0. The generators are
    // seeded from seed only when asked: a grid reset keeps them running, so a Reset that comes
    // every few bars does not make the movement repeat.
    void restart(int seed, int rateBars, bool seedGenerators = true);
    // Once per block of n samples.
    //   target    EVOLVE knob 0..1 (depth before smoothing)
    //   rateBars  segment length in bars for segments that start now
    //   running   the transport runs (false: the curves hold)
    //   ticks     the engine's 1/16 tick counter (a bar starts where (ticks - 1) % 16 == 0)
    //   beatSamples, sampleRate  tempo and rate for the position between downbeats
    void block(int n, float target, int rateBars, bool running, uint32_t ticks, float beatSamples,
               float sampleRate);

  private:
    // No member initialisers: an array of them would be copied from a constant table, which the
    // compiler does with memcpy (not an allowed import). restart() sets every field.
    struct Curve {
        uint32_t rng;
        float from, to;
        int32_t start, length; // segment start (bar index) and length in bars
    };
    Curve curve[kCurves] = {};
    float x[kCurves] = {};
    float d = 0;
    int32_t bar = 0;     // bar index since the last reset
    float barFrac = 0;   // position inside the bar, 0..1
    uint32_t lastTicks = 0;
    int seedValue = 1;
    static uint32_t next(uint32_t &s) {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    void newPoint(Curve &c, float now);
};
} // namespace dub
