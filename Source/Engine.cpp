#include "Engine.h"
namespace dub {
float Engine::loopBeats(int n) {
    static const float b[] = {.25f, .5f, 1, 2, 4, 8, 16};
    return b[(int)clamp(n, 0, 6)];
}
float Engine::delayBeats(int n) {
    static const float b[] = {.25f, 1.f / 3, .375f, .5f, .75f, 1, 1.5f, 2, 3, 4};
    return b[(int)clamp(n, 0, 9)];
}
void Engine::init(float *m, uint32_t lf, uint32_t df, float rate) {
    sr = rate;
    loopCapacity = lf;
    smooth = 1.f - expf(-1.f / (sr * .02f));
    loop.init(m, lf, sr);
    delay.init(m + lf * 2, df);
    limiter.init(sr);
    beatSamples = sr * .5f;
    rhythm.reset(c.seed);
    mixS.value = c.mix;
    driftS.value = c.drift;
    dubS.value = c.dub;
    widthS.value = c.width;
    speedS.value = c.speed;
    wetGate.value = 1;
    prepare();
}
void Engine::resetClock() {
    phase = 0;
    age = pulseAge = pulses = 0;
    seenClock = clockLocked = false;
    sinceTick = (uint32_t)beatSamples;
    ticks = 0;
    rhythm.reset(c.seed);
    loop.event(0, 1, false);
}
void Engine::prepare() {
    if (!c.external)
        beatSamples = sr * 60.f / clamp(c.bpm, 40.f, 240.f);
    if (c.seed != oldSeed) {
        rhythm.reset(c.seed);
        oldSeed = c.seed;
    }
    if (c.external != oldExternal || c.ppqn != oldPpqn) {
        resetClock();
        oldExternal = c.external;
        oldPpqn = c.ppqn;
    }
    if (c.reset && !oldReset)
        resetClock();
    oldReset = c.reset;
    if (c.run && !oldRun)
        resetClock();
    oldRun = c.run;
    if (c.clear && !oldClear) {
        loop.clear();
        delay.clear();
        tape.clear();
    }
    oldClear = c.clear;
    if (c.record && !oldRecord) {
        float n = loopBeats(c.loop) * beatSamples;
        limited = n > loopCapacity;
        recordedBeatSamples = beatSamples;
        loop.arm((uint32_t)clamp(n, 8.f, (float)loopCapacity));
    }
    oldRecord = c.record;
    if (lastLow != c.lowpass || lastHigh != c.highpass || lastTone != c.tone ||
        lastType != c.filterType || lastResonance != c.resonance ||
        lastSaturation != c.saturation) {
        delay.configure(sr, c.lowpass, c.highpass, c.tone, c.filterType, c.resonance,
                        c.saturation);
        lastSaturation = c.saturation;
        lastLow = c.lowpass;
        lastHigh = c.highpass;
        lastTone = c.tone;
        lastType = c.filterType;
        lastResonance = c.resonance;
    }
    delay.hygiene();
    mixS.tidy();
    driftS.tidy();
    dubS.tidy();
    widthS.tidy();
    speedS.tidy();
    wetGate.tidy();
    if (!c.external)
        beatSamples = sr * 60.f / clamp(c.bpm, 40.f, 240.f);
}
Stereo Engine::process(Stereo in, float clk, float rst) {
    in = {safe(in.l), safe(in.r)};
    bool resetEdge = !resetHigh && rst > 1.f;
    if (rst < .2f)
        resetHigh = false;
    else if (rst > 1.f)
        resetHigh = true;
    if (resetEdge)
        resetClock();
    bool edge = !clockHigh && clk > 1.f;
    if (clk < .2f)
        clockHigh = false;
    else if (clk > 1.f)
        clockHigh = true;
    bool tick = false;
    if (age < 0x7fffffff)
        ++age;
    if (pulseAge < 0x7fffffff)
        ++pulseAge;
    if (sinceTick < 0x7fffffff)
        ++sinceTick;
    if (c.external && edge && c.run) {
        if (seenClock) {
            float measured = (float)pulseAge * c.ppqn;
            if (measured >= sr * .25f && measured <= sr * 1.5f) {
                beatSamples = measured;
                clockLocked = true;
            }
        } else {
            seenClock = true;
            pulses = 0;
        }
        pulseAge = 0;
        if ((pulses++ % c.ppqn) == 0) {
            phase = 0;
            if (sinceTick > beatSamples * .125f)
                tick = true;
        }
    }
    bool running =
        c.run && (!c.external || (seenClock && pulseAge < (uint32_t)(beatSamples * 2.f)));
    if (c.external && !running)
        clockLocked = false;
    if (running) {
        if (!c.external && age == 1)
            tick = true;
        phase += 1.f / beatSamples;
        if (phase >= .25f) {
            phase -= .25f;
            if (sinceTick > beatSamples * .125f)
                tick = true;
        }
    }
    if (tick) {
        sinceTick = 0;
        ++ticks;
        loop.onGrid(c.freeze);
        RhythmEvent e = rhythm.tick(c.repeat, c.chaos, c.density, c.complexity);
        randomActive = e.active;
        if (e.active) {
            loop.event(e.start, e.fraction, e.reverse);
            eventHeld = true;
        } else if (eventHeld && (ticks % 4) == 0) {
            loop.event(0, 1, false);
            eventHeld = false;
        }
    }
    float d = driftS.tick(c.drift, smooth), mod = tape.modulation(sr, d);
    Stereo source = lastSource;
    if (running)
        source = loop.process(in, c.freeze, c.overdub, c.reverse,
                              speedS.tick(c.speed * recordedBeatSamples / beatSamples, smooth) *
                                  (1 + mod));
    lastSource = source;
    float gate = wetGate.tick(running ? 1.f : 0.f, smooth);
    source = source * gate;
    Stereo colored = tape.process(source, d, sr);
    float amount = dubS.tick(c.dub, smooth);
    Stereo echo = delay.process(colored * amount, beatSamples * delayBeats(c.division), c.feedback,
                                c.ping ? 1.f : 0.f, mod, smooth);
    Stereo wet = colored + echo * amount;
    float width = widthS.tick(c.width, smooth), mid = (wet.l + wet.r) * .5f,
          side = (wet.l - wet.r) * .5f * width;
    wet = {5.f * sat((mid + side) / 5.f), 5.f * sat((mid - side) / 5.f)};
    // Last stage: hold the mix at +-5 V. Transparent while the peak stays below the ceiling.
    return limiter.process(mix(in, wet, mixS.tick(c.mix, smooth)));
}
} // namespace dub
