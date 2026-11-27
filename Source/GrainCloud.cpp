#include "GrainCloud.h"
namespace dub {
float GrainCloud::ratio(int pitch) {
    // -12, -7, -5, 0, +5, +7, +12 semitones as read speeds (no powf).
    static const float r[kPitches] = {.5f, .66741993f, .74915354f, 1.f,
                                      1.33483985f, 1.49830708f, 2.f};
    return r[(int)clamp((float)pitch, 0.f, (float)(kPitches - 1))];
}
void GrainCloud::init(float sampleRate, int seed) {
    sr = clamp(finiteOr(sampleRate, 48000.f), 8000.f, 192000.f);
    minDist = 32.f * sr / 48000.f;
    attack = sr * .002f;
    reseed(seed);
    clear();
    configure(set, sr * .5f);
}
void GrainCloud::reseed(int seed) {
    // Its own generator (another constant than the rhythm and EVOLVE): their patterns stay put.
    rng = 0x6c8e9cf5u ^ ((uint32_t)seed * 2654435761u);
    if (!rng)
        rng = 0x2545f491u;
}
void GrainCloud::clear() {
    for (int i = 0; i < kVoices; ++i)
        v[i].on = false;
    active = 0;
    untilNext = 0;
}
void GrainCloud::configure(const GrainSettings &s, float b, int voices) {
    maxVoices = voices < 1 ? 1 : (voices > kVoices ? kVoices : voices);
    // Field by field (a struct copy may become a memcpy call, which the firmware does not offer).
    set.pitch = (int)clamp((float)s.pitch, 0.f, (float)(kPitches - 1));
    set.mode = (int)clamp((float)s.mode, 0.f, 2.f);
    set.size = clamp(finiteOr(s.size, .5f), 0.f, 1.f);
    set.spray = clamp(finiteOr(s.spray, .3f), 0.f, 1.f);
    set.density = clamp(finiteOr(s.density, .5f), 0.f, 1.f);
    set.reverse = clamp(finiteOr(s.reverse, 0.f), 0.f, 1.f);
    beat = clamp(finiteOr(b, sr * .5f), sr * .1f, sr * 2.f);
    // Mist 40..800 ms (exponential), Shine 60..250 ms, Pulse 1/32, 1/16, 1/8 or 1/4 note.
    mistLen = sr * .04f * expf(2.9957323f * set.size);
    shineLen = sr * (.06f + .19f * set.size);
    static const float notes[] = {.125f, .25f, .5f, 1.f};
    pulseLen = beat * notes[(int)clamp(set.size * 4.f, 0.f, 3.f)];
    overlap = 1.f + 3.f * set.density;
}
bool GrainCloud::start(const DubDelay &line, float dist, float len, float speed, float gain,
                       float pan, bool pulse, bool mono) {
    int free = -1;
    for (int i = 0; i < maxVoices && free < 0; ++i)
        if (!v[i].on)
            free = i;
    if (free < 0 || !(len >= 16.f))
        return false;
    // The distance behind the write head moves by (1 - speed) per sample. The whole grain must
    // stay inside the written part of the line and at least minDist behind the write head.
    const float step = 1.f - speed, travel = step * len;
    const float lo = travel < 0.f ? travel : 0.f, hi = travel > 0.f ? travel : 0.f;
    if (dist + lo < minDist)
        dist = minDist - lo;
    const float written = (float)(line.valid() < line.size() ? line.valid() : line.size());
    if (!(dist + hi <= written - 4.f) || !(dist + hi <= line.size() - 4.f))
        return false;
    Voice &g = v[free];
    g.dist0 = dist;
    g.step = step;
    g.len = len;
    g.invLen = 1.f / len;
    g.age = 0;
    g.gain = gain;
    pan = clamp(pan, -1.f, 1.f);
    g.panL = pan > 0.f ? 1.f - pan : 1.f;
    g.panR = pan < 0.f ? 1.f + pan : 1.f;
    g.pulse = pulse;
    g.mono = mono;
    g.on = true;
    ++active;
    return true;
}
Stereo GrainCloud::process(const DubDelay &line, bool spawn, bool tick, float n) {
    if (spawn) {
        const float r = ratio(set.pitch);
        if (set.mode == kPulse) {
            if (tick && random() < set.density) {
                const int k = 1 + (int)(random() * set.spray * 15.99f);
                const float s = random() < set.reverse ? -r : r;
                start(line, k * beat * .25f, pulseLen, s, 1.f, 0.f, true, false);
            }
        } else if ((untilNext -= n) <= 0.f) {
            if (set.mode == kMist) {
                const float len = mistLen, hop = len / overlap;
                untilNext = hop * (.7f + .6f * random());
                const float dist = sr * (.05f + 3.f * set.spray * random());
                const float pan = (2.f * random() - 1.f) * set.spray;
                const float detune = 1.f + .0035f * (2.f * random() - 1.f); // about 6 cents
                const float s = (random() < set.reverse ? -r : r) * detune;
                const float gain = overlap > 2.f ? 2.f / overlap : 1.f;
                start(line, dist, len, s, gain, pan, false, true);
            } else {
                const float len = shineLen;
                untilNext = .5f * len;
                const float s = random() < set.reverse ? -r : r;
                // Both voices read at the same distance (a jitter between the two cross-fading
                // voices made the level ripple by up to 29 dB); spray only widens the pan.
                const float pan = (shineFlip ? .3f : -.3f) * set.spray;
                shineFlip = !shineFlip;
                start(line, minDist, len, s, 1.f, pan, false, false);
            }
        }
    } else {
        // When GRAIN comes back, the first grain waits 20 ms: a SOUND recall writes its values
        // over a few blocks, and the first grain should already use the new mode and pitch.
        untilNext = .02f * sr;
    }
    Stereo out;
    if (!active)
        return out;
    for (int i = 0; i < kVoices; ++i) {
        Voice &g = v[i];
        if (!g.on)
            continue;
        const float u = g.age * g.invLen;
        float w;
        if (g.pulse) {
            // 2 ms smoothstep attack, then a (1 - u)^2 decay to zero at the end.
            const float a = g.age < attack ? g.age / attack : 1.f, d = 1.f - u;
            w = a * a * (3.f - 2.f * a) * d * d;
        } else {
            // Close to a Hann window (within 0.2 %), without cos.
            const float x = 2.f * u - 1.f, x2 = x * x, t = (1.f - x2) * (1.f - .234f * x2);
            w = t * t;
        }
        // Distance from the start, not summed per sample (a float sum drifted by up to 480
        // samples and lost the detune). start() keeps the whole grain inside the written line.
        const Stereo s = line.readWritten(g.dist0 + g.step * g.age);
        w *= g.gain;
        if (g.mono) {
            const float m = (s.l + s.r) * .5f * w;
            out = out + Stereo(m * g.panL, m * g.panR);
        } else {
            out = out + Stereo(s.l * w * g.panL, s.r * w * g.panR);
        }
        g.age += n;
        if (g.age >= g.len) {
            g.on = false;
            --active;
        }
    }
    return out;
}
} // namespace dub
