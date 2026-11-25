#include "DubDelay.h"
namespace ref011 {
Stereo DubDelay::process(Stereo in, float samples, float feedback, float ping, float drift,
                         float smooth) {
    lpA += smooth * (lpTarget - lpA);
    hpA += smooth * (hpTarget - hpA);
    delay += smooth * (clamp(samples, 1.f, capacity - 2.f) - delay);
    fb += smooth * (clamp(feedback, 0.f, .94f) - fb);
    float d = clamp(delay * (1.f + drift), 1.f, capacity - 2.f), q = write - d;
    if (q < 0)
        q += capacity;
    if (q >= capacity) // NOT in 0.1.1: see README.md in this folder
        q -= capacity;
    uint32_t i = (uint32_t)q, j = (i + 1 == capacity) ? 0 : i + 1;
    float t = q - i;
    // Unwritten buffer is logically zero: no large memset in the real-time clear path.
    auto get = [this](uint32_t n) {
        return (filled == capacity || n < filled) ? Stereo(data[2 * n], data[2 * n + 1]) : Stereo();
    };
    Stereo wet = mix(get(i), get(j), t);
    lp = lp + (wet + lp * (-1.f)) * lpA;
    hp = hp + (lp + hp * (-1.f)) * hpA;
    Stereo filtered = lp + hp * (-1.f);
    filtered = mix(filtered, {filtered.r, filtered.l}, ping);
    Stereo rec = in + filtered * fb;
    data[2 * write] = 5.f * sat(safe(rec.l) / 5.f);
    data[2 * write + 1] = 5.f * sat(safe(rec.r) / 5.f);
    if (filled < capacity)
        ++filled;
    if (++write == capacity)
        write = 0;
    return wet;
}
} // namespace ref011
