#pragma once
#include "DubDelay.h"
namespace dub {
// Beta 0.3 grains (design docs/design/step9-grains.md). Short windowed pieces read from the
// DubDelay line, which already holds the send and its echoes (no memory of its own). Every
// grain samples its settings when it starts, so changing a setting never clicks.
//   Mist:  a scattered cloud, up to 4 voices, random distance, pan and slight detune.
//   Shine: two voices at half-grain hop (constant window sum): an even, pitched copy.
//   Pulse: tempo-synced slices started on the engine's 1/16 tick.
struct GrainSettings {
    int mode = 0;          // kMist, kShine, kPulse
    int pitch = 3;         // index into the ratio table (3 = unison)
    float size = .5f;      // 0..1
    float spray = .3f;     // 0..1
    float density = .5f;   // 0..1
    float reverse = 0;     // 0..1, chance of a reversed grain
};
class GrainCloud {
  public:
    enum Mode { kMist, kShine, kPulse };
    enum { kVoices = 4, kPitches = 7 };
    static float ratio(int pitch);
    void init(float sampleRate, int seed);
    void reseed(int seed);
    // Stop every grain at once (Clear empties the line at the same moment).
    void clear();
    // Once per block. beat: samples per quarter note.
    // maxVoices: 1..kVoices (Mist uses fewer while the reverb runs, to save CPU).
    void configure(const GrainSettings &s, float beat, int maxVoices = kVoices);
    // Every n-th sample (b19: the engine calls it every second sample, n = 2, to halve the
    // cost; the grains are dark, so 24 kHz is plenty). spawn: new grains may start (GRAIN above
    // 0); tick: the engine's 1/16 tick since the last call. Returns the sum of the voices
    // (before level, filter and saturation); everything advances by n samples.
    Stereo process(const DubDelay &line, bool spawn, bool tick, float n = 1.f);
    // b21: the engine takes one sample per call; the voices are rendered kChunk samples ahead in
    // one tight loop per voice (much cheaper than a call per sample). Reads stay at least
    // minDist > kChunk behind the write head, so the whole chunk reads written samples only.
    // tick: the engine's 1/16 tick at this sample (Pulse starts at the next chunk, at most
    // kChunk samples later: 0.33 ms at 48 kHz).
    enum { kChunk = 16 };
    Stereo nextSample(const DubDelay &line, bool spawn, bool tick) {
        tickPending = tickPending || tick;
        if (bufPos >= kChunk) {
            render(line, spawn);
            bufPos = 0;
        }
        const Stereo s(bufL[bufPos], bufR[bufPos]);
        ++bufPos;
        return s;
    }
    // Forget the rendered samples (the grain path went idle, or Clear).
    void flush() {
        bufPos = kChunk;
        tickPending = false;
    }
    bool idle() const {
        return active == 0;
    }
    int voices() const {
        return active;
    }

  private:
    // No member initialisers: an array of initialised structs is built by a memcpy call, which
    // the firmware does not export. clear() (from init()) switches every voice off; a voice's
    // other fields are only read after start() has set them.
    struct Voice {
        float dist0, step, len, invLen, age, gain, panL, panR;
        int offset; // b21: first sample of the current chunk (a grain starting inside a chunk)
        bool on, pulse, mono, fresh; // fresh: started in the chunk being rendered
    };
    Voice v[kVoices];
    int active = 0, maxVoices = kVoices;
    float sr = 48000, beat = 24000, minDist = 32;
    GrainSettings set;
    float mistLen = 19200, shineLen = 7200, pulseLen = 3000, overlap = 2, attack = 96;
    float untilNext = 0;
    bool shineFlip = false, tickPending = false;
    float bufL[kChunk], bufR[kChunk];
    int bufPos = kChunk;
    void render(const DubDelay &line, bool spawn);
    void renderVoice(Voice &g, const DubDelay &line);
    uint32_t rng = 0x2545f491u;
    uint32_t next() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    }
    float random() {
        return (next() >> 8) * (1.f / 16777216.f);
    }
    bool start(const DubDelay &line, float dist, float len, float speed, float gain, float pan,
               bool pulse, bool mono, int offset = 0);
};
} // namespace dub
