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
    if (minDist < kChunk + 4.f) // chunk rendering reads up to kChunk samples ahead
        minDist = kChunk + 4.f;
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
    flush();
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
                       float pan, bool pulse, bool mono, int offset) {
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
    g.offset = offset;
    g.fresh = true;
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
// b21: kChunk samples at once. The voices already sounding are rendered first (a voice that
// ends inside this chunk frees its slot for an onset in the same chunk, as per-sample code
// did); then the onsets of this chunk are scheduled (on their exact sample, offset) and only
// the new voices are rendered. Pulse onsets start at the chunk after their tick.
void GrainCloud::render(const DubDelay &line, bool spawn) {
    for (int m = 0; m < kChunk; ++m)
        bufL[m] = bufR[m] = 0.f;
    for (int i = 0; i < kVoices; ++i)
        if (v[i].on)
            renderVoice(v[i], line);
    if (spawn) {
        const float r = ratio(set.pitch);
        if (set.mode == kPulse) {
            if (tickPending && random() < set.density) {
                const int k = 1 + (int)(random() * set.spray * 15.99f);
                const float s = random() < set.reverse ? -r : r;
                start(line, k * beat * .25f, pulseLen, s, 1.f, 0.f, true, false);
            }
        } else {
            // untilNext: samples from the start of this chunk to the next onset.
            float t = untilNext;
            while (t < (float)kChunk) {
                const int off = t > 0.f ? (int)t : 0;
                float interval;
                if (set.mode == kMist) {
                    const float len = mistLen, hop = len / overlap;
                    interval = hop * (.7f + .6f * random());
                    const float dist = sr * (.05f + 3.f * set.spray * random());
                    const float pan = (2.f * random() - 1.f) * set.spray;
                    const float detune = 1.f + .0035f * (2.f * random() - 1.f); // about 6 cents
                    const float s = (random() < set.reverse ? -r : r) * detune;
                    const float gain = overlap > 2.f ? 2.f / overlap : 1.f;
                    start(line, dist, len, s, gain, pan, false, true, off);
                } else {
                    const float len = shineLen;
                    interval = .5f * len;
                    const float s = random() < set.reverse ? -r : r;
                    const float pan = (shineFlip ? .3f : -.3f) * set.spray;
                    shineFlip = !shineFlip;
                    start(line, minDist, len, s, 1.f, pan, false, false, off);
                }
                t += interval > 1.f ? interval : 1.f;
            }
            untilNext = t - (float)kChunk;
        }
    } else {
        // When GRAIN comes back, the first grain waits 20 ms (a SOUND recall lands first).
        untilNext = .02f * sr;
    }
    tickPending = false;
    for (int i = 0; i < kVoices; ++i)
        if (v[i].on && v[i].fresh) // started in this chunk (also in a slot freed above)
            renderVoice(v[i], line);
}
// One voice over the rest of the chunk, from its offset, in one tight loop.
void GrainCloud::renderVoice(Voice &g, const DubDelay &line) {
    const float *d = line.frames();
    const uint32_t cap = line.size();
    const float capf = (float)cap, base = (float)line.writeIndex();
    const float gl = g.gain * g.panL, gr = g.gain * g.panR;
    for (int m = g.offset; m < kChunk; ++m) {
        const float u = g.age * g.invLen;
        float w;
        if (g.pulse) {
            const float a = g.age < attack ? g.age / attack : 1.f, e = 1.f - u;
            w = a * a * (3.f - 2.f * a) * e * e;
        } else {
            const float x = 2.f * u - 1.f, x2 = x * x, h = (1.f - x2) * (1.f - .234f * x2);
            w = h * h;
        }
        // The sample this output belongs to is written at base + m; the grain reads
        // dist0 + step * age behind it (>= minDist > kChunk: already written).
        float q = base + (float)m - (g.dist0 + g.step * g.age);
        if (q < 0.f)
            q += capf;
        if (q >= capf)
            q -= capf;
        const uint32_t a = (uint32_t)q, b = (a + 1 == cap) ? 0 : a + 1;
        const float t = q - (float)a, o = 1.f - t;
        const float sl = d[2 * a] * o + d[2 * b] * t, sr2 = d[2 * a + 1] * o + d[2 * b + 1] * t;
        if (g.mono) {
            const float mm = (sl + sr2) * .5f * w;
            bufL[m] += mm * gl;
            bufR[m] += mm * gr;
        } else {
            bufL[m] += sl * w * gl;
            bufR[m] += sr2 * w * gr;
        }
        g.age += 1.f;
        if (g.age >= g.len) {
            g.on = false;
            --active;
            break;
        }
    }
    g.offset = 0;
    g.fresh = false;
}
} // namespace dub
