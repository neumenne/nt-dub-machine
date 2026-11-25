#include "PlateReverb.h"
#include <string.h>
namespace dub {
namespace {
// Reference lengths at 24 kHz tank rate, all prime. Order: six input diffusers, then for each
// tank half: modulated allpass, delay 1, allpass 2, delay 2.
const uint16_t kLength[PlateReverb::kLines] = {71,  113,  163,  241,  311,  419,  653,
                                               4297, 1747, 3607, 881, 4091, 2579, 3067};
enum { kAp1A = 6, kD1A, kAp2A, kD2A, kAp1B, kD1B, kAp2B, kD2B };
const float kDiffusion[6] = {.70f, .70f, .70f, .62f, .62f, .62f};
// Output taps: line and reference offset, signs + + - + - - (sum zero: DC cancels).
struct Tap {
    uint8_t line;
    uint16_t offset;
};
const Tap kTapL[PlateReverb::kTaps] = {{kD1B, 353},  {kD1B, 3323}, {kD2B, 1291},
                                       {kD2A, 2141}, {kD1A, 1783}, {kD1A, 3833}};
const Tap kTapR[PlateReverb::kTaps] = {{kD1A, 409},  {kD1A, 3089}, {kD2A, 1423},
                                       {kD2B, 1879}, {kD1B, 2053}, {kD1B, 3691}};
const float kTapGain = .41f;
// Half-band filter H(z) = (A0(z^2) + A1(z^2) / z) / 2, 5th-order Butterworth.
const float kHalf0 = .105573f, kHalf1 = .527864f;
// Room for the modulated read, reference +-1 ms at 24 kHz, plus interpolation.
const uint32_t kModRoom = 24;
const float kKeepAlive = 1e-18f;
// Values below about 1e-25 become exact zero, so no state lingers in the denormal range.
inline float flush(float v) {
    return (v + 1e-18f) - 1e-18f;
}
inline float tankRate(float sampleRate) {
    return .5f * clamp(finiteOr(sampleRate, 48000.f), 8000.f, 192000.f);
}
} // namespace

uint32_t PlateReverb::scaled(uint32_t reference, float sampleRate) {
    uint32_t n = (uint32_t)((reference * (double)tankRate(sampleRate) + 12000.) / 24000.);
    return n < 1 ? 1 : n;
}
uint32_t PlateReverb::floatsNeeded(float sampleRate) {
    uint32_t sum = 2 * (scaled(kModRoom, sampleRate) + 2);
    for (int i = 0; i < kLines; ++i)
        sum += scaled(kLength[i], sampleRate);
    return sum;
}
void PlateReverb::init(float *memory, float sampleRate) {
    data = memory;
    fsI = tankRate(sampleRate);
    total = floatsNeeded(sampleRate);
    float *p = memory;
    for (int i = 0; i < kLines; ++i) {
        line[i].d = p;
        line[i].n = scaled(kLength[i], sampleRate);
        if (i == kAp1A || i == kAp1B)
            line[i].n += scaled(kModRoom, sampleRate) + 2;
        line[i].w = 0;
        p += line[i].n;
    }
    delayA = scaled(kLength[kAp1A], sampleRate);
    delayB = scaled(kLength[kAp1B], sampleRate);
    for (int i = 0; i < kTaps; ++i) {
        uint32_t a = scaled(kTapL[i].offset, sampleRate), b = scaled(kTapR[i].offset, sampleRate);
        uint32_t na = line[kTapL[i].line].n, nb = line[kTapR[i].line].n;
        tapL[i] = a < na ? a : na - 1;
        tapR[i] = b < nb ? b : nb - 1;
        if (tapL[i] < 1)
            tapL[i] = 1;
        if (tapR[i] < 1)
            tapR[i] = 1;
    }
    cs = 1.f - expf(-1.f / (fsI * .05f));
    hpA = onePole(fsI, 140.f);
    depth = .0008f * fsI;
    float room = (float)scaled(kModRoom, sampleRate);
    if (depth > room)
        depth = room;
    lfoE1 = 6.2831853f * .43f / fsI;
    lfoE2 = 6.2831853f * .67f / fsI;
    configure(.6f, .6f);
    kd = kdT;
    gIn = gInT;
    nW = nWT;
    dampC = dampCT;
    inC = inCT;
    restart();
}
void PlateReverb::configure(float decay, float damping) {
    decay = clamp(finiteOr(decay, .6f), 0.f, 1.f);
    damping = clamp(finiteOr(damping, .6f), 0.f, 1.f);
    // RT60 = 1.5 * 40^decay seconds; one gain per tank half (0.43588 s).
    float rt60 = 1.5f * expf(3.6888795f * decay);
    kdT = clamp(expf(-6.9078f * .43588f / rt60), 0.f, .96f);
    // Constant level for a sustained input, whatever the decay.
    gInT = sqrtNewton(1.f - kdT * kdT, 1.f, 8);
    // Peak gain from the input to a tank node is sqrt((1 + kd) / (1 - kd)); this undoes it.
    nWT = sqrtNewton((1.f - kdT) / (1.f + kdT), 1.f, 8);
    if (strongWash)
        nWT = sqrtNewton(nWT, 1.f, 8);
    float corner = clamp(8000.f * expf(-2.3025851f * damping), 200.f, .4f * fsI);
    dampCT = onePole(fsI, corner);
    inCT = onePole(fsI, clamp(2.f * corner, 200.f, .45f * fsI));
}
void PlateReverb::resetState() {
    for (int i = 0; i < kLines; ++i)
        line[i].w = 0;
    hp = inLp = dampA = dampB = 0;
    lfoS1 = lfoS2 = 0;
    lfoC1 = lfoC2 = 1;
    nodeA = nodeB = outL = outR = 0;
    dn0 = dn1 = dnOdd = upL0 = upL1 = upR0 = upR1 = 0;
    washOut = washLast = {};
    odd = false;
    broken = false;
}
void PlateReverb::restart() {
    clearPos = 0;
    resetState();
}
bool PlateReverb::clearStep(uint32_t maxFloats) {
    if (!data)
        return true;
    if (clearPos < total) {
        uint32_t n = total - clearPos;
        if (n > maxFloats)
            n = maxFloats;
        memset(data + clearPos, 0, n * sizeof(float));
        clearPos += n;
    }
    return clearPos >= total;
}
void PlateReverb::hygiene() {
    dn0 = tidy(dn0);
    dn1 = tidy(dn1);
    dnOdd = tidy(dnOdd);
    upL0 = tidy(upL0);
    upL1 = tidy(upL1);
    upR0 = tidy(upR0);
    upR1 = tidy(upR1);
    kd = settle(kd, kdT, 1e-7f);
    gIn = settle(gIn, gInT, 1e-7f);
    nW = settle(nW, nWT, 1e-7f);
    dampC = settle(dampC, dampCT, 1e-7f);
    inC = settle(inC, inCT, 1e-7f);
    // The coupled-form oscillators keep their amplitude; restart them if they ever break.
    if (!(fabsf(lfoS1) <= 2.f) || !(fabsf(lfoC1) <= 2.f)) {
        lfoS1 = 0;
        lfoC1 = 1;
    }
    if (!(fabsf(lfoS2) <= 2.f) || !(fabsf(lfoC2) <= 2.f)) {
        lfoS2 = 0;
        lfoC2 = 1;
    }
}
// One tank sample. Results in outL/outR and nodeA/nodeB.
inline void PlateReverb::tick(float x) {
    kd += cs * (kdT - kd);
    gIn += cs * (gInT - gIn);
    nW += cs * (nWT - nW);
    dampC += cs * (dampCT - dampC);
    inC += cs * (inCT - inC);
    // Input: bounded to 5 V, low cut, high cut, level compensation for the decay.
    if (!(fabsf(x) <= 5.f))
        x = x > 5.f ? 5.f : (x < -5.f ? -5.f : 0.f); // NaN becomes 0
    hp = flush(hp + hpA * (x - hp));
    x -= hp;
    inLp = flush(inLp + inC * (x - inLp));
    // kKeepAlive: a constant far below anything audible keeps every line and filter behind
    // this point away from the denormal range (they settle near 1e-18 instead of decaying
    // through it). The output taps cancel it (their signs sum to zero), so it is added again
    // to the tap sums for the up-sampling filters.
    x = inLp * gIn + kKeepAlive;
    for (int i = 0; i < 6; ++i) {
        Line &q = line[i];
        float d = q.d[q.w], v = x - kDiffusion[i] * d;
        q.d[q.w] = v;
        x = d + kDiffusion[i] * v;
        if (++q.w == q.n)
            q.w = 0;
    }
    lfoS1 += lfoE1 * lfoC1;
    lfoC1 -= lfoE1 * lfoS1;
    lfoS2 += lfoE2 * lfoC2;
    lfoC2 -= lfoE2 * lfoS2;
    // What left the two halves one loop ago. The tank is linear with a loop gain below 1 and a
    // bounded input, so it cannot run away: a 5 V sine reaches about 32 V at the longest decay,
    // a 5 V square about 40 V. Only a non-finite or absurd value (damaged memory) marks the
    // tank as broken; the engine then flushes it at the next block.
    float a = line[kD2A].d[line[kD2A].w], b = line[kD2B].d[line[kD2B].w];
    if (!(fabsf(a) <= 1000.f) || !(fabsf(b) <= 1000.f)) {
        broken = true;
        a = b = 0.f;
    }
    half(&line[kAp1A], x + kd * b, delayA + depth * lfoS1, dampA);
    half(&line[kAp1B], x + kd * a, delayB + depth * lfoS2, dampB);
    nodeA = a;
    nodeB = b;
    // Output taps, signs + + - + - - (see kTapL / kTapR for the lines).
    const Line &a1 = line[kD1A], &a2 = line[kD2A], &b1 = line[kD1B], &b2 = line[kD2B];
    outL = kTapGain * (tap(b1, tapL[0]) + tap(b1, tapL[1]) - tap(b2, tapL[2]) + tap(a2, tapL[3]) -
                       tap(a1, tapL[4]) - tap(a1, tapL[5])) +
           kKeepAlive;
    outR = kTapGain * (tap(a1, tapR[0]) + tap(a1, tapR[1]) - tap(a2, tapR[2]) + tap(b2, tapR[3]) -
                       tap(b1, tapR[4]) - tap(b1, tapR[5])) +
           kKeepAlive;
}
// One tank half: modulated allpass, delay, damping low-pass, allpass, delay.
// q points at the four lines of the half; want is the delay of the first allpass in samples.
inline void PlateReverb::half(Line *q, float in, float want, float &damp) {
    // Allpass 1, read with a slowly moving, interpolated delay.
    Line &m = q[0];
    float pos = (float)m.w - want;
    if (pos < 0)
        pos += m.n;
    // A tiny negative pos rounds up to exactly n in float: wrap position and fraction together
    // (a NaN lands here too).
    if (!(pos < (float)m.n))
        pos = 0;
    uint32_t i = (uint32_t)pos;
    uint32_t j = i + 1 == m.n ? 0 : i + 1;
    float d = m.d[i] + (pos - i) * (m.d[j] - m.d[i]);
    float v = in + .7f * d;
    m.d[m.w] = v;
    float y = d - .7f * v;
    if (++m.w == m.n)
        m.w = 0;
    // Delay 1, then the damping low-pass.
    Line &d1 = q[1];
    float t = d1.d[d1.w];
    d1.d[d1.w] = y;
    if (++d1.w == d1.n)
        d1.w = 0;
    damp += dampC * (t - damp);
    // Allpass 2.
    Line &p = q[2];
    d = p.d[p.w];
    v = damp - .5f * d;
    p.d[p.w] = v;
    y = d + .5f * v;
    if (++p.w == p.n)
        p.w = 0;
    // Delay 2: its output was read by the caller before this write.
    Line &d2 = q[3];
    d2.d[d2.w] = y;
    if (++d2.w == d2.n)
        d2.w = 0;
}
Stereo PlateReverb::process(float in) {
    Stereo y;
    // The same keep-alive for the two half-band filters: their states rest near 1e-18 too.
    in += kKeepAlive;
    if (!odd) {
        // Even sample: finish the half-band decimation, run the tank, first output phase.
        float u = kHalf0 * in + dn0;
        dn0 = in - kHalf0 * u;
        tick(.5f * (u + dnOdd));
        y.l = kHalf0 * outL + upL0;
        upL0 = outL - kHalf0 * y.l;
        y.r = kHalf0 * outR + upR0;
        upR0 = outR - kHalf0 * y.r;
        // Wash nodes at the full rate: linear interpolation between tank samples.
        Stereo now = {clamp(nodeB * nW, -5.f, 5.f), clamp(nodeA * nW, -5.f, 5.f)};
        washOut = (washLast + now) * .5f;
        washLast = now;
    } else {
        float u = kHalf1 * in + dn1;
        dn1 = in - kHalf1 * u;
        dnOdd = u;
        y.l = kHalf1 * outL + upL1;
        upL1 = outL - kHalf1 * y.l;
        y.r = kHalf1 * outR + upR1;
        upR1 = outR - kHalf1 * y.r;
        washOut = washLast;
    }
    odd = !odd;
    return y;
}
} // namespace dub
