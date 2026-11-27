#pragma once
#include <math.h>
#include <stdint.h>
namespace dub {
inline float clamp(float x, float a, float b) {
    return x < a ? a : (x > b ? b : x);
}
inline float safe(float x) {
    return isfinite(x) ? clamp(x, -20.f, 20.f) : 0.f;
}
inline float sat(float x) {
    x = clamp(x, -3.f, 3.f);
    return x * (27.f + x * x) / (27.f + 9.f * x * x);
}
// Control-rate helpers shared by the delay and the reverb.
// Square root by Newton iteration from a seed at or above the root. Control rate only;
// avoids a sqrtf firmware import.
inline float sqrtNewton(float x, float seed, int iterations) {
    if (!(x > 0.f) || !(seed > 0.f))
        return 0.f;
    float y = seed;
    for (int i = 0; i < iterations; ++i)
        y = .5f * (y + x / y);
    return y;
}
// tan(x) for 0 <= x <= 0.4*pi (Pade 3/2, error below 1 %). Avoids a tanf firmware import.
inline float tanApprox(float x) {
    float x2 = x * x;
    return x * (15.f - x2) / (15.f - 6.f * x2);
}
inline float onePole(float sr, float hz) {
    return 1.f - expf(-6.2831853f * hz / sr);
}
inline float tidy(float x) {
    return (isfinite(x) && fabsf(x) >= 1e-15f) ? x : 0.f;
}
// clamp() that maps NaN to the lower bound (the plain one passes NaN through).
inline float clampFinite(float x, float a, float b) {
    return !(x >= a) ? a : (x > b ? b : x);
}
// A non-finite control value falls back to a harmless default instead of poisoning the filter.
inline float finiteOr(float x, float fallback) {
    return isfinite(x) ? x : fallback;
}
// Smoothed coefficient: heal if non-finite, land on the target once close enough (a one-pole
// towards 0 would otherwise sit in the denormal range for good).
inline float settle(float value, float target, float epsilon) {
    return (isfinite(value) && fabsf(target - value) >= epsilon) ? value : target;
}
struct Stereo {
    float l = 0, r = 0;
    Stereo() = default;
    Stereo(float a, float b) : l(a), r(b) {}
};
// b20: one interleaved stereo frame as a single 64-bit access (one VLDR/VSTR.64 on the NT instead
// of two 32-bit ones; the delay line lives in the slower external memory). The bits are moved
// unchanged, so the values are exactly the same. p must be 4-byte aligned (it always is: frames
// start at even float indices).
typedef double __attribute__((__may_alias__)) FrameBits;
inline Stereo loadFrame(const float *p) {
    union {
        double d;
        float f[2];
    } u;
    u.d = *reinterpret_cast<const FrameBits *>(p);
    return Stereo(u.f[0], u.f[1]);
}
inline void storeFrame(float *p, float l, float r) {
    union {
        double d;
        float f[2];
    } u;
    u.f[0] = l;
    u.f[1] = r;
    *reinterpret_cast<FrameBits *>(p) = u.d;
}
inline Stereo operator+(Stereo a, Stereo b) {
    return {a.l + b.l, a.r + b.r};
}
inline Stereo operator*(Stereo a, float b) {
    return {a.l * b, a.r * b};
}
inline Stereo mix(Stereo a, Stereo b, float t) {
    return a * (1 - t) + b * t;
}
inline float triangle(float p) {
    return 1.f - 4.f * fabsf(p - .5f);
}
struct Smooth {
    float value = 0;
    float tick(float target, float a) {
        value += a * (target - value);
        return value;
    }
    // Control rate: a value fading towards 0 would otherwise stay in the denormal range.
    void tidy() {
        if (!(fabsf(value) >= 1e-15f))
            value = 0;
    }
};
} // namespace dub
