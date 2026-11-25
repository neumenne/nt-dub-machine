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
struct Stereo {
    float l = 0, r = 0;
    Stereo() = default;
    Stereo(float a, float b) : l(a), r(b) {}
};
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
