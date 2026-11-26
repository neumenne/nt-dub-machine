#include "Evolve.h"
namespace dub {
// A new target 0.5 to 1.5 away from where the curve is now, in a random direction, turned back
// if it would leave [-1, 1]: every point is a real change, never a stall.
void Evolver::newPoint(Curve &c, float now) {
    uint32_t r = next(c.rng);
    float distance = .5f + (float)((r >> 9) & 0xffff) * (1.f / 65536.f);
    float sign = (r & 1u) ? 1.f : -1.f;
    float to = now + sign * distance;
    if (to > 1.f || to < -1.f)
        to = now - sign * distance;
    c.from = now;
    c.to = clamp(to, -1.f, 1.f);
}
void Evolver::reseed(int seed) {
    seedValue = seed;
    for (int i = 0; i < kCurves; ++i) {
        uint32_t s = (uint32_t)seed * 0x9E3779B1u + (uint32_t)i;
        curve[i].rng = s ? s : 1u;
        next(curve[i].rng); // spread neighbouring seeds
    }
}
void Evolver::restart(int seed, int rateBars, bool seedGenerators) {
    if (seedGenerators)
        reseed(seed);
    int r = rateBars < 1 ? 1 : (rateBars > 1024 ? 1024 : rateBars);
    bar = 0;
    barFrac = 0;
    for (int i = 0; i < kCurves; ++i) {
        // Every curve starts a new segment where it is now (no jump). The first segments are
        // shortened by a quarter each, so the curves turn at different bars from then on.
        Curve &c = curve[i];
        c.start = bar;
        c.length = r - (i * r) / 4;
        if (c.length < 1)
            c.length = 1;
        newPoint(c, x[i]);
    }
}
void Evolver::block(int n, float target, int rateBars, bool running, uint32_t ticks,
                    float beatSamples, float sampleRate) {
    // Depth: 300 ms one-pole at block rate, landing exactly on its target.
    target = clamp(finiteOr(target, 0.f), 0.f, 1.f);
    float a = 1.f - expf(-(float)n / (sampleRate * .3f));
    d += a * (target - d);
    if (!isfinite(d) || fabsf(target - d) < 1e-4f)
        d = target;
    int r = rateBars < 1 ? 1 : (rateBars > 1024 ? 1024 : rateBars);
    if (ticks < lastTicks) {
        // The grid was reset (Reset, Run, clock source): start over from where we are.
        lastTicks = ticks;
        restart(seedValue, r, false);
    }
    bool downbeat = false;
    if (ticks != lastTicks) {
        lastTicks = ticks;
        if (ticks >= 1 && ((ticks - 1) % 16u) == 0) {
            downbeat = true;
            bar = (int32_t)((ticks - 1) / 16u);
            barFrac = 0;
            for (int i = 0; i < kCurves; ++i) {
                Curve &c = curve[i];
                if (bar - c.start >= c.length) {
                    newPoint(c, c.to);
                    c.start = bar;
                    c.length = r;
                }
            }
        }
    }
    if (!downbeat && running && beatSamples > 0.f) {
        barFrac += (float)n / (4.f * beatSamples);
        if (barFrac > .999f)
            barFrac = .999f; // the next downbeat moves it on
    }
    for (int i = 0; i < kCurves; ++i) {
        const Curve &c = curve[i];
        float t = ((float)(bar - c.start) + barFrac) / (float)c.length;
        t = clamp(t, 0.f, 1.f);
        float s = t * t * (3.f - 2.f * t);
        x[i] = clamp(c.from + (c.to - c.from) * s, -1.f, 1.f);
    }
}
} // namespace dub
