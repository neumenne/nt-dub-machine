#include "Engine.h"
namespace refb11 {
float Engine::loopBeats(int n) {
    static const float b[] = {.25f, .5f, 1, 2, 4, 8, 16};
    return b[(int)clamp(n, 0, 6)];
}
float Engine::delayBeats(int n) {
    static const float b[] = {.25f, 1.f / 3, .375f, .5f, .75f, 1, 1.5f, 2, 3, 4};
    return b[(int)clamp(n, 0, 9)];
}
void Engine::init(float *m, uint32_t lf, uint32_t df, float rate, float *reverbMemory) {
    sr = rate;
    loopCapacity = lf;
    smooth = 1.f - expf(-1.f / (sr * .02f));
    lostAfter = (uint32_t)(sr * 2.f);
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
    revS.value = washS.value = revInS.value = 0;
    dirS.value = dirTarget = 1;
    reverbPresent = reverbMemory != nullptr;
    reverbState = kReverbOff;
    if (reverbPresent) {
        // Host memory is not known to be zero: clear it before the reverb may start.
        reverb.init(reverbMemory, rate);
        reverbState = kReverbClearing;
    }
    prepare();
    // The first prepare() with the real controls decides where Ping pong starts and where
    // EVOLVE begins (rate and seed of the loading preset).
    pingSet = false;
    evolveStarted = false;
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
    if (!c.external || (clockLost && !measured))
        beatSamples = sr * 60.f / clamp(c.bpm, 40.f, 240.f);
    if (c.seed != oldSeed) {
        rhythm.reset(c.seed);
        evolver.reseed(c.seed); // continues from where the curves are
        oldSeed = c.seed;
    }
    if (c.external != oldExternal) {
        // A new source starts from scratch: wait 2 s for a clock before falling back.
        noClock = 0;
        measured = clockLost = false;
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
        // The reverb fades out, is flushed and comes back empty.
        flushWanted = reverbState != kReverbOff;
    }
    oldClear = c.clear;
    if (c.record && !oldRecord) {
        float n = loopBeats(c.loop) * beatSamples;
        limited = n > loopCapacity;
        recordedBeatSamples = beatSamples;
        loop.arm((uint32_t)clamp(n, 8.f, (float)loopCapacity));
    }
    oldRecord = c.record;
    prepareEvolve();
    {
        // A knob change applies at once; a change made only by EVOLVE at most every 4th block
        // (the delay smooths its coefficients, and the recomputation costs a few expf).
        bool knobs = lastLow != c.lowpass || lastHigh != c.highpass || lastType != c.filterType ||
                     lastSaturation != c.saturation || knobTone != c.tone ||
                     knobResonance != c.resonance;
        bool moved = lastTone != fx.tone || lastResonance != fx.resonance;
        ++evolveBlocks;
        if (knobs || (moved && (evolver.depth() == 0.f || (evolveBlocks & 3u) == 0))) {
            delay.configure(sr, c.lowpass, c.highpass, fx.tone, c.filterType, fx.resonance,
                            c.saturation);
            lastSaturation = c.saturation;
            lastLow = c.lowpass;
            lastHigh = c.highpass;
            lastTone = fx.tone;
            lastType = c.filterType;
            lastResonance = fx.resonance;
            knobTone = c.tone;
            knobResonance = c.resonance;
        }
    }
    delay.hygiene();
    tape.hygiene();
    mixS.tidy();
    driftS.tidy();
    dubS.tidy();
    widthS.tidy();
    speedS.tidy();
    wetGate.tidy();
    if (!c.external || (clockLost && !measured))
        beatSamples = sr * 60.f / clamp(c.bpm, 40.f, 240.f);
    delayFeedback = fx.feedback;
    {
        // Land exactly on 0 or 1 (a one-pole stalls just short of its target).
        const float ping = c.ping ? 1.f : 0.f;
        if (!pingSet || fabsf(ping - pingS.value) < 2.5e-4f || !isfinite(pingS.value))
            pingS.value = ping;
        pingSet = true;
    }
    if (reverbPresent)
        prepareReverb();
}
// EVOLVE, once per block: the curves move on the bar grid, the effective controls follow.
// At depth 0 the effective controls are exactly the knobs (the modulation is skipped).
void Engine::prepareEvolve() {
    // The samples processed since the last prepare(), i.e. the size of the last block.
    const int n = samplesSincePrepare ? (int)samplesSincePrepare : 24;
    samplesSincePrepare = 0;
    if (!evolveStarted) {
        evolver.restart(c.seed, c.evolveRate);
        evolveStarted = true;
    }
    evolver.block(n, finiteOr(c.evolve, 0.f), c.evolveRate, lastRunning, ticks, beatSamples, sr);
    fx.tone = c.tone;
    fx.resonance = c.resonance;
    fx.feedback = c.feedback;
    fx.space = c.space;
    fx.drift = c.drift;
    fx.width = c.width;
    // The tone curve as used: it follows curve A, but stands still in hold (Feedback 100 % and
    // above; a moving filter would drain the held echoes) and catches up afterwards at no more
    // than a full swing per bar. Curve A itself never moves faster than that, so outside hold
    // the two are the same. Depth still scales it, so EVOLVE 0 lands exactly on the knobs.
    {
        const bool hold = finiteOr(c.feedback, 0.f) >= 1.f;
        if (!hold) {
            const float target = evolver.value(0);
            const float step = 2.f * (float)n / (4.f * (beatSamples > 1.f ? beatSamples : 1.f));
            float delta = target - toneCurve;
            if (delta > step)
                delta = step;
            else if (delta < -step)
                delta = -step;
            toneCurve = clamp(toneCurve + delta, -1.f, 1.f);
        }
    }
    const float d = evolver.depth();
    if (d == 0.f)
        return;
    const float a = toneCurve, b = evolver.value(1), dr = evolver.value(2), w = evolver.value(3);
    if (c.evolveTone) {
        fx.tone = clamp(finiteOr(c.tone, 0.f) + d * a * (a < 0.f ? .30f : .15f), -1.f, 1.f);
        fx.resonance = clamp(finiteOr(c.resonance, 0.f) - .20f * d * a, 0.f, 1.f);
    }
    if (c.evolveFeedback) {
        // Hold (100 % and above) is left alone. Below it EVOLVE never goes above 95 % (or above
        // the knob, once the knob is higher), and its downward range fades out from 95 to 100 %.
        const float f = finiteOr(c.feedback, 0.f);
        if (f < 1.f) {
            if (b < 0.f)
                fx.feedback = f + .08f * d * b * clamp((1.f - f) * 20.f, 0.f, 1.f);
            else {
                float top = f > .95f ? f : .95f, up = f + .08f * d * b;
                fx.feedback = up < top ? up : top;
            }
            if (fx.feedback < 0.f)
                fx.feedback = 0.f;
        }
    }
    if (c.evolveSpace) // multiplied: SPACE 0 stays 0, the reverb is never woken
        fx.space = clamp(finiteOr(c.space, 0.f) * (1.f - .35f * d * b), 0.f, 1.f);
    if (c.evolveDrift)
        fx.drift = clamp(finiteOr(c.drift, 0.f) * (1.f + .6f * d * dr), 0.f, 1.f);
    if (c.evolveWidth)
        fx.width = clamp(finiteOr(c.width, 0.f) * (1.f + .3f * d * w), 0.f, 1.5f);
}
// A 20 ms one-pole stalls in float just short of 1 (by up to 1.1e-4 at 192 kHz). Snap from
// further out than that, or the direct gain would never land on exactly 1 and the reverb would
// never switch off. The step is 0.002 dB.
static const float kDirectSnap = 2.5e-4f;
void Engine::prepareReverb() {
    float s = clamp(finiteOr(fx.space, 0.f), 0.f, 1.f), w = clamp(finiteOr(c.wash, 0.f), 0.f, 1.f);
    float f = clamp(finiteOr(fx.feedback, 0.f), 0.f, DubDelay::maxFeedback());
    bool wanted = s > 0.f || w > 0.f, active = wanted && !flushWanted;
    if (reverbState == kReverbOff && wanted) {
        reverbState = kReverbOn; // the lines are silent
        revInS.value = 0.f;      // and the input fades in, so the tank does not start on an edge
    }
    if (reverbState == kReverbOn) {
        if (c.reverbDecay != lastDecay || c.damping != lastDamping) {
            reverb.configure(c.reverbDecay, c.damping);
            lastDecay = c.reverbDecay;
            lastDamping = c.damping;
        }
        // SPACE: reverb return up to 1.2, and the direct wet steps back to 0.4 so that mostly
        // the surface remains at 100 %.
        if (s != lastSpace) {
            spaceRoot = sqrtNewton(s, 1.f, 8);
            lastSpace = s;
        }
        revTarget = active ? 1.2f * s * spaceRoot : 0.f;
        dirTarget = wanted ? 1.f - directDip * s * s : 1.f;
        // Wash: fades out between 90 and 100 % Feedback, off in hold. Feedback and Wash share
        // the loop headroom: their sum never exceeds max(0.97, Feedback).
        washTarget = active ? .5f * w * clamp((1.f - f) * 10.f, 0.f, 1.f) : 0.f;
        if (washTarget > 0.f && f < 1.f) {
            float top = f > .97f ? f : .97f;
            if (delayFeedback > top - washTarget)
                delayFeedback = top - washTarget;
        }
        reverb.hygiene();
        revS.value = settle(revS.value, revTarget, 1e-5f);
        dirS.value = settle(dirS.value, dirTarget, kDirectSnap);
        washS.value = settle(washS.value, washTarget, 1e-5f);
        bool silent = revS.value == 0.f && washS.value == 0.f;
        if (!reverb.healthy()) {
            // Should never happen; if it does, drop the tail and start again from silence.
            revS.value = washS.value = 0.f;
            silent = true;
            flushWanted = true;
        }
        if ((flushWanted || !wanted) && silent && (flushWanted || dirS.value == 1.f)) {
            reverb.restart();
            reverbState = kReverbClearing;
        }
    }
    if (reverbState == kReverbClearing) {
        revS.value = washS.value = 0.f;
        revTarget = washTarget = 0.f;
        dirTarget = wanted ? 1.f - directDip * s * s : 1.f;
        dirS.value = settle(dirS.value, dirTarget, kDirectSnap);
        if (reverb.clearStep(512)) {
            flushWanted = false;
            // Straight back on if still wanted; off only once the direct gain is exactly 1.
            if (wanted) {
                reverbState = kReverbOn;
                revInS.value = 0.f;
            } else if (dirS.value == 1.f)
                reverbState = kReverbOff;
        }
    }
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
    if (c.external) {
        if (edge)
            noClock = 0;
        else if (noClock < 0x7fffffff)
            ++noClock;
    }
    bool lost = c.external && noClock >= lostAfter;
    if (lost && !clockLost) {
        // Clock lost. After a lock the grid simply keeps running. If no pulse was ever seen
        // the engine was waiting: start the grid now (age == 1 gives the first tick below).
        clockLocked = false;
        if (!seenClock) {
            phase = 0;
            age = 1;
        }
    } else if (!lost && clockLost) {
        // Clock is back: this edge counts as a first pulse (new downbeat, no tempo from the gap).
        seenClock = false;
    }
    clockLost = lost;
    if (c.external && edge && c.run) {
        if (seenClock) {
            float period = (float)pulseAge * c.ppqn;
            if (period >= sr * .25f && period <= sr * 1.5f) {
                beatSamples = period;
                clockLocked = measured = true;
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
    // External: run from the first pulse on and keep running when pulses stop (the grid
    // free-runs at beatSamples); with no pulse at all, wait until the fallback sets in.
    bool running = c.run && (!c.external || seenClock || clockLost);
    lastRunning = running;
    if (samplesSincePrepare < 0x7fffffff)
        ++samplesSincePrepare;
    if (c.external && !running)
        clockLocked = false;
    if (running) {
        if ((!c.external || clockLost) && age == 1)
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
    float d = driftS.tick(fx.drift, smooth), mod = tape.modulation(sr, d);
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
    Stereo send = colored * amount;
    float feedback = fx.feedback;
    if (reverbState == kReverbOn) {
        feedback = delayFeedback;
        float gain = washS.tick(washTarget, smooth);
        // Guard for moving controls: never more than the headroom the loop has right now.
        float top = (fx.feedback < 1.f && fx.feedback > .97f) ? fx.feedback : .97f;
        float room = top - delay.currentFeedback();
        if (!(gain <= room))
            gain = room;
        if (gain > 0.f)
            send = send + reverb.wash() * gain;
    }
    Stereo echo = delay.process(send, beatSamples * delayBeats(c.division), feedback,
                                pingS.tick(c.ping ? 1.f : 0.f, smooth), mod, smooth);
    Stereo wet = colored + echo * amount;
    if (reverbState != kReverbOff) {
        // The reverb hears the full wet signal; SPACE only lowers what is heard directly.
        float mono = (wet.l + wet.r) * .5f;
        wet = wet * dirS.tick(dirTarget, smooth);
        if (reverbState == kReverbOn)
            wet = wet + reverb.process(mono * revInS.tick(1.f, smooth)) * revS.tick(revTarget, smooth);
    }
    float width = widthS.tick(fx.width, smooth), mid = (wet.l + wet.r) * .5f,
          side = (wet.l - wet.r) * .5f * width;
    wet = {5.f * sat((mid + side) / 5.f), 5.f * sat((mid - side) / 5.f)};
    // Last stage: hold the mix at +-5 V. Transparent while the peak stays below the ceiling.
    return limiter.process(mix(in, wet, mixS.tick(c.mix, smooth)));
}
} // namespace refb11
