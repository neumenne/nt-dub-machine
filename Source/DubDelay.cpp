#include "DubDelay.h"
namespace dub {
namespace {
// tan(x) for 0 <= x <= 0.4*pi (Pade 3/2, error below 1 %). Avoids a tanf firmware import.
inline float tanApprox(float x) {
    float x2 = x * x;
    return x * (15.f - x2) / (15.f - 6.f * x2);
}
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
} // namespace

void DubDelay::configure(float sr, float low, float high, float tone, int filterType,
                         float resonance, float saturation) {
    sr = clamp(finiteOr(sr, 48000.f), 8000.f, 192000.f);
    low = finiteOr(low, 4500.f);
    high = finiteOr(high, 100.f);
    tone = finiteOr(tone, 0.f);
    resonance = finiteOr(resonance, 0.f);
    saturation = clamp(finiteOr(saturation, 0.f), 0.f, 1.f);
    dcA = onePole(sr, 2.f);
    driveTarget = 1.f + 5.f * saturation * saturation;
    // Effective cutoffs. With tone == 0 these are exactly the 0.1.1 values.
    float lowHz = clamp(low, 200.f, sr * .4f), highHz = clamp(high, 10.f, 2000.f);
    tone = clamp(tone, -1.f, 1.f);
    if (tone < 0.f) {
        // Darker: low-pass down by up to four octaves, high-pass down by up to one.
        // TONE never pushes the low-pass closer than one octave above the high-pass.
        float h = highHz * expf(.69314718f * tone);
        float l = lowHz * expf(2.7725887f * tone);
        if (l < 2.f * h)
            l = 2.f * h;
        if (l < lowHz)
            lowHz = l;
        highHz = clamp(h, 10.f, 2000.f);
        lowHz = clamp(lowHz, 40.f, sr * .4f);
    } else if (tone > 0.f) {
        // Brighter: high-pass up by up to four octaves, low-pass up by up to 1.5.
        // The high-pass may leave its 2000 Hz parameter range here, up to half the low-pass.
        lowHz = clamp(lowHz * expf(1.0397208f * tone), 200.f, sr * .4f);
        float h = highHz * expf(2.7725887f * tone);
        if (h > .5f * lowHz)
            h = .5f * lowHz;
        if (h > highHz)
            highHz = h;
    }
    type = (int)clamp((float)filterType, 0.f, 3.f);
    float fc = lowHz; // SVF cutoff
    switch (type) {
    case kLowpass: // SVF low-pass at "low", one-pole high-pass stays, one-pole low-pass opened
        lpTarget = 1.f;
        hpTarget = onePole(sr, highHz);
        break;
    case kBandpass: { // SVF band-pass at the geometric mean, one-poles out of the way
        lpTarget = 1.f;
        hpTarget = onePole(sr, 10.f);
        fc = sqrtNewton(lowHz * highHz, .5f * (lowHz + highHz), 10);
        break;
    }
    case kHighpass: // SVF high-pass at "high", one-pole low-pass stays
        lpTarget = onePole(sr, lowHz);
        hpTarget = onePole(sr, 10.f);
        fc = highHz;
        break;
    default: // Soft: the 0.1.1 loop
        lpTarget = onePole(sr, lowHz);
        hpTarget = onePole(sr, highHz);
        break;
    }
    gTarget = tanApprox(3.14159265f * clamp(fc, 10.f, sr * .4f) / sr);
    // Resonance 0..1 -> Q 0.5..4 -> k = 1/Q = 2 * 8^-r.
    kTarget = 2.f * expf(-2.0794415f * clamp(resonance, 0.f, 1.f));
    // Peak gain of the 12 dB low/high-pass is 1 / (k * sqrt(1 - k*k/4)) once Q > 0.707.
    normTarget = kTarget < 1.4142135f
                     ? kTarget * sqrtNewton(1.f - .25f * kTarget * kTarget, 1.f, 6)
                     : 1.f;
}

void DubDelay::hygiene() {
    lp = {tidy(lp.l), tidy(lp.r)};
    hp = {tidy(hp.l), tidy(hp.r)};
    ic1 = {tidy(ic1.l), tidy(ic1.r)};
    ic2 = {tidy(ic2.l), tidy(ic2.r)};
    holdDc = {tidy(holdDc.l), tidy(holdDc.r)};
    lpA = settle(lpA, lpTarget, 1e-9f);
    hpA = settle(hpA, hpTarget, 1e-9f);
    g = settle(g, gTarget, 1e-9f);
    k = settle(k, kTarget, 1e-9f);
    norm = settle(norm, normTarget, 1e-9f);
    drive = settle(drive, driveTarget, 1e-9f);
    for (int n = 0; n < 4; ++n)
        w[n] = settle(w[n], n == type ? 1.f : 0.f, 1e-4f);
    fb = isfinite(fb) ? (fb < 1e-15f ? 0.f : fb) : 0.f;
    if (!isfinite(delay))
        delay = 1.f;
}

Stereo DubDelay::process(Stereo in, float samples, float feedback, float ping, float drift,
                         float smooth) {
    lpA += smooth * (lpTarget - lpA);
    hpA += smooth * (hpTarget - hpA);
    delay += smooth * (clampFinite(samples, 1.f, capacity - 2.f) - delay);
    fb += smooth * (clampFinite(feedback, 0.f, maxFeedback()) - fb);
    drive += smooth * (driveTarget - drive);
    if (fabsf(driveTarget - drive) < 1e-4f * driveTarget)
        drive = driveTarget; // the one-pole stalls just short; land exactly (1 = 0.1.1 path)
    float d = clampFinite(delay * (1.f + drift), 1.f, capacity - 2.f), q = write - d;
    if (q < 0)
        q += capacity;
    // A tiny negative q rounds up to exactly capacity in float: wrap again, or the read below
    // would go past the end of the buffer (present since 0.1.1).
    if (q >= capacity)
        q -= capacity;
    uint32_t i = (uint32_t)q, j = (i + 1 == capacity) ? 0 : i + 1;
    float t = q - i;
    // Unwritten buffer is logically zero: no large memset in the real-time clear path.
    auto get = [this](uint32_t n) {
        return (filled == capacity || n < filled) ? Stereo(data[2 * n], data[2 * n + 1]) : Stereo();
    };
    Stereo wet = mix(get(i), get(j), t);
    Stereo x = wet;
    // Silence from the line: flush decaying filter states now instead of waiting for the next
    // block, so they never pass through the denormal range.
    if (wet.l == 0.f && wet.r == 0.f)
        hygiene();
    if (type != kSoft && !svfOn) {
        // Start the filter silently: zero state, weight still fully on the dry path.
        svfOn = true;
        ic1 = ic2 = {};
        g = gTarget;
        k = kTarget;
        norm = normTarget;
    }
    if (svfOn) {
        g += smooth * (gTarget - g);
        k += smooth * (kTarget - k);
        norm += smooth * (normTarget - norm);
        for (int n = 0; n < 4; ++n)
            w[n] += smooth * ((n == type ? 1.f : 0.f) - w[n]);
        float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float v3 = wet.l - ic2.l, v1 = a1 * ic1.l + a2 * v3, v2 = ic2.l + a2 * ic1.l + a3 * v3;
        ic1.l = 2.f * v1 - ic1.l;
        ic2.l = 2.f * v2 - ic2.l;
        float wLow = w[kLowpass] * norm, wBand = w[kBandpass] * k, wHigh = w[kHighpass] * norm;
        x.l = w[kSoft] * wet.l + wLow * v2 + wBand * v1 + wHigh * (wet.l - k * v1 - v2);
        v3 = wet.r - ic2.r;
        v1 = a1 * ic1.r + a2 * v3;
        v2 = ic2.r + a2 * ic1.r + a3 * v3;
        ic1.r = 2.f * v1 - ic1.r;
        ic2.r = 2.f * v2 - ic2.r;
        x.r = w[kSoft] * wet.r + wLow * v2 + wBand * v1 + wHigh * (wet.r - k * v1 - v2);
        if (type == kSoft && w[kSoft] > .999f) {
            // Fully faded back to Soft: switch the filter off and return to the exact 0.1.1 path.
            svfOn = false;
            w[kSoft] = 1.f;
            w[kLowpass] = w[kBandpass] = w[kHighpass] = 0.f;
        }
    }
    lp = lp + (x + lp * (-1.f)) * lpA;
    hp = hp + (lp + hp * (-1.f)) * hpA;
    Stereo filtered = lp + hp * (-1.f);
    // LP/BP/HP are heard from the first echo on; Soft returns the raw tap as in 0.1.1.
    Stereo tap = svfOn ? mix(wet, filtered, 1.f - w[kSoft]) : wet;
    float loopGain = fb;
    // The DC tracker of the hold path always runs, so it is never stale when hold is entered
    // (a frozen value gave a subsonic thump on re-entry).
    holdDc = holdDc + (wet + holdDc * (-1.f)) * dcA;
    if (fb > 1.f) {
        // Hold: unity loop gain, cross-fading from the filtered loop to the raw line.
        loopGain = 1.f;
        // Smoothstep weight: no corner at 100 % when Feedback is moved quickly (no tick).
        float u = clamp((fb - 1.f) * 10.f, 0.f, 1.f);
        filtered = mix(filtered, wet + holdDc * (-1.f), u * u * (3.f - 2.f * u));
    }
    filtered = mix(filtered, {filtered.r, filtered.l}, ping);
    Stereo rec = in + filtered * loopGain;
    // tidy(): a dying tail is written as true zero, so the line never holds denormals.
    // Saturation: unity gain for small signals, ceiling 5/drive volts, odd-symmetric (no DC).
    // With drive == 1 this is exactly the 0.1.1 expression 5 * sat(x / 5).
    float ceilingV = drive > 1.f ? 5.f / drive : 5.f;
    data[2 * write] = ceilingV * sat(drive * tidy(safe(rec.l)) / 5.f);
    data[2 * write + 1] = ceilingV * sat(drive * tidy(safe(rec.r)) / 5.f);
    if (filled < capacity)
        ++filled;
    if (++write == capacity)
        write = 0;
    return tap;
}
} // namespace dub
