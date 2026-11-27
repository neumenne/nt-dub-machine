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
void Engine::init(float *m, uint32_t lf, uint32_t df, float rate, float *reverbMemory) {
    sr = rate;
    loopCapacity = lf;
    smooth = 1.f - expf(-1.f / (sr * .02f));
    lostAfter = (uint32_t)(sr * 2.f);
    loop.init(m, lf, sr);
    delay.init(m + lf * 2, df);
    delay.setFadeLength((uint32_t)(sr * .06f));
    limiter.init(sr);
    beatSamples = sr * .5f;
    rhythm.reset(c.seed);
    grains.init(sr, c.seed);
    clearLen = (uint32_t)(sr * .005f);
    invClear = 1.f / (float)clearLen;
    mixS.value = c.mix;
    driftS.value = c.drift;
    dubS.value = c.dub;
    widthS.value = c.width;
    speedS.value = c.speed;
    wetGate.value = 1;
    revS.value = washS.value = revInS.value = 0;
    dirS.value = dirTarget = 1;
    throwAtk = 1.f - expf(-1.f / (sr * .003f));
    throwRel = 1.f - expf(-1.f / (sr * .060f));
    duckAtk = 1.f - expf(-1.f / (sr * .002f));
    duckHoldN = (uint32_t)(sr * .015f);
    freezeLockN = (uint32_t)(sr * .001f);
    freezeReleaseN = (uint32_t)(sr * .003f);
    throwFadeS.value = throwFade = 1.f;
    duckDepthS.value = c.duckDepth;
    reverbPresent = reverbMemory != nullptr;
    reverbState = kReverbOff;
    if (reverbPresent) {
        // Host memory is not known to be zero: clear it before the reverb may start.
        reverb.init(reverbMemory, rate);
        reverbState = kReverbClearing;
    }
    lastDivision = c.division; // this prepare() runs on default controls: leave the head alone
    prepare();
    // The first prepare() with the real controls decides where Ping pong starts and where
    // EVOLVE begins (rate and seed of the loading preset).
    pingSet = false;
    evolveStarted = false;
    lastDivision = -1; // the first prepare() with the real controls places the delay head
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
        grains.reseed(c.seed);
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
        // The cleared head sits at 1 sample: place it on the division below instead of letting
        // it glide up through fresh input (a short pitched "zip" after every Clear before b16).
        lastDivision = -1;
        tape.clear();
        grains.clear(); // the line they read is empty now
        grainLp = grainPrev = grainCur = {};
        grainOdd = tickLatched = false;
        if (grainWork) // the last grain sound fades out over 5 ms (no click)
            clearLeft = clearLen;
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
    if (c.division != lastDivision) {
        // A new Delay division: a head switch after a SOUND change (or always, if chosen);
        // otherwise the delay time glides as it always has. At the start (empty line) the head
        // is simply placed on its target: nothing to cross-fade, and no glide from 1 sample.
        if (lastDivision < 0 && crossfadeAllDivisionChanges)
            delay.placeAt(beatSamples * delayBeats(c.division));
        else if (lastDivision >= 0 && (c.divisionJump || crossfadeAllDivisionChanges))
            delay.jumpTo(beatSamples * delayBeats(c.division));
        else
            delay.cancelPending(); // a target from the closed window must not follow afterwards
        lastDivision = c.division;
    }
    {
        // THROW: the extra send fades out between 90 and 100 % effective feedback (smoothstep),
        // so a throw near or in hold adds at most the normal full send.
        float t = clamp((1.f - finiteOr(fx.feedback, 0.f)) * 10.f, 0.f, 1.f);
        throwFade = t * t * (3.f - 2.f * t);
        throwFadeS.tidy();
        duckDepthS.tidy();
        const float release = clamp(finiteOr(c.duckRelease, .15f), .01f, 2.f);
        if (release != lastDuckRelease) {
            duckRel = 1.f - expf(-1.f / (sr * release));
            lastDuckRelease = release;
        }
    }
    {
        // Land exactly on 0 or 1 (a one-pole stalls just short of its target).
        const float ping = c.ping ? 1.f : 0.f;
        if (!pingSet || fabsf(ping - pingS.value) < 2.5e-4f || !isfinite(pingS.value))
            pingS.value = ping;
        pingSet = true;
    }
    if (reverbPresent)
        prepareReverb();
    prepareGrains();
}
// Beta 0.3 grains, once per block after the reverb (it shares the loop headroom with Wash).
void Engine::prepareGrains() {
    float level = clamp(finiteOr(c.grain, 0.f), 0.f, 1.f);
    GrainSettings g;
    g.mode = c.grainMode;
    g.pitch = c.grainPitch;
    g.size = c.grainSize;
    g.spray = c.grainSpray;
    g.density = c.grainDensity;
    g.reverse = c.grainReverse;
    const float d = evolver.depth();
    if (d > 0.f && c.evolveGrains && level > 0.f) {
        // Multiplied: GRAIN 0 stays 0, EVOLVE never wakes the grains.
        level *= 1.f - .30f * d * evolver.value(1);
        g.spray = finiteOr(g.spray, 0.f) * (1.f + .5f * d * evolver.value(3));
        g.size = finiteOr(g.size, 0.f) * (1.f + .4f * d * evolver.value(2));
    }
    grainTarget = clamp(finiteOr(level, 0.f), 0.f, 1.3f);
    grainS.value = settle(grainS.value, grainTarget, 1e-5f);
    // Feed into the echo: fades out between 90 and 100 % effective feedback, off in hold.
    const float f = clamp(finiteOr(fx.feedback, 0.f), 0.f, DubDelay::maxFeedback());
    feedTarget = grainTarget > 0.f
                     ? .5f * clamp(finiteOr(c.grainFeed, 0.f), 0.f, 1.f) * clamp((1.f - f) * 10.f, 0.f, 1.f)
                     : 0.f;
    feedS.value = settle(feedS.value, feedTarget, 1e-5f);
    grainWork = grainTarget > 0.f || grainS.value > 0.f || feedS.value > 0.f || !grains.idle() ||
                clearLeft > 0;
    if (!grainWork) {
        grainLp = grainLast = grainPrev = grainCur = {};
        grainOdd = tickLatched = false;
        return;
    }
    // CPU: while the reverb runs Mist and Pulse use two voices (Pulse three without it), so the
    // worst case (Cloud: Mist with SPACE 60) stays under budget. Pulse slices of 1/16 (Stutter)
    // need only one.
    int voices = GrainCloud::kVoices;
    if (g.mode == GrainCloud::kPulse)
        voices = reverbState == kReverbOn ? 2 : 3;
    else if (g.mode == GrainCloud::kMist && reverbState == kReverbOn)
        voices = 2;
    grains.configure(g, beatSamples, voices);
    grainHalf = c.grainPitch <= 3; // unison or pitched down (see Engine.h)
    // The grain bus is darkened like the loop: a one-pole at the loop low-pass, moved by TONE.
    {
        float low = clamp(finiteOr(c.lowpass, 4500.f), 200.f, sr * .4f);
        const float t = clamp(finiteOr(fx.tone, 0.f), -1.f, 1.f);
        low *= t < 0.f ? expf(2.7725887f * t) : expf(1.0397208f * t);
        low = clamp(low, 40.f, sr * .4f);
        if (low != lastGrainLow) {
            grainA = onePole(sr, low);
            lastGrainLow = low;
        }
    }
    grainLp = {tidy(grainLp.l), tidy(grainLp.r)};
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
Stereo Engine::process(Stereo in, float clk, float rst, float throwCv, float duckCv,
                       float freezeCv) {
    in = {safe(in.l), safe(in.r)};
    // Step 5 gates: Schmitt triggers like clock and reset (high above 1 V, low below 0.2 V).
    if (throwCv > 1.f)
        throwHigh = true;
    else if (!(throwCv >= .2f))
        throwHigh = false;
    {
        // Freeze CV: on at once (after a 1 ms lock-out), off only after the gate has stayed low
        // for 3 ms, so a short drop-out of a held gate cannot un-freeze the loop (which could
        // start an armed recording or let overdub write).
        bool want = freezeHigh;
        if (freezeCv > 1.f)
            want = true;
        else if (!(freezeCv >= .2f))
            want = false;
        if (freezeLock)
            --freezeLock;
        if (freezeHigh) {
            if (want)
                freezeLowFor = 0;
            else if (++freezeLowFor >= freezeReleaseN) {
                freezeHigh = freezeGate = false;
                freezeLowFor = 0;
                freezeLock = freezeLockN;
            }
        } else if (want && !freezeLock) {
            freezeHigh = freezeGate = true;
            freezeLowFor = 0;
            freezeLock = freezeLockN;
        }
    }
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
        loop.onGrid(c.freeze || freezeGate);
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
        source = loop.process(in, c.freeze || freezeGate, c.overdub, c.reverse,
                              speedS.tick(c.speed * recordedBeatSamples / beatSamples, smooth) *
                                  (1 + mod));
    lastSource = source;
    float gate = wetGate.tick(running ? 1.f : 0.f, smooth);
    source = source * gate;
    Stereo colored = tape.process(source, d, sr);
    float amount = dubS.tick(c.dub, smooth);
    Stereo send = colored * amount;
    const bool throwing = c.throwOn || throwHigh;
    if (!throwing && throwG == 0.f) {
        // Idle: nothing to do (the fade waits on its target for the next throw).
        throwFadeS.value = throwFade;
    } else {
        // THROW: the send rises from amount towards T = clamp(throwScale amount, throwMin, throwMax) while held.
        throwG += ((throwing ? 1.f : 0.f) - throwG) * (throwing ? throwAtk : throwRel);
        if (!throwing && throwG < 1e-5f)
            throwG = 0.f;
        const float fade = throwFadeS.tick(throwFade, smooth);
        if (throwG > 0.f) {
            float target = clamp(throwScale * amount, throwMin, throwMax);
            target = 1.f + (target - 1.f) * fade;
            if (target < amount)
                target = amount;
            // No boost while DUB DELAY is (almost) 0: nothing would be heard now, and the thrown
            // material would come back later when DUB DELAY is raised.
            const float boost = (target - amount) * clamp(amount * 10.f, 0.f, 1.f);
            send = colored * (amount + throwG * boost);
        }
    }
    float feedback = fx.feedback, washUsed = 0.f;
    if (reverbState == kReverbOn) {
        feedback = delayFeedback;
        float gain = washS.tick(washTarget, smooth);
        // Guard for moving controls: never more than the headroom the loop has right now.
        float top = (fx.feedback < 1.f && fx.feedback > .97f) ? fx.feedback : .97f;
        float room = top - delay.currentFeedback();
        if (!(gain <= room))
            gain = room;
        if (gain > 0.f) {
            send = send + reverb.wash() * gain;
            washUsed = gain;
        }
    }
    Stereo grainTail;
    if (grainWork) {
        // Beta 0.3: grains read the line before this sample is written (always behind the head).
        const float level = grainS.tick(grainTarget, smooth);
        Stereo raw;
        if (!grainHalf) {
            raw = grains.process(delay, grainTarget > 0.f, tick || tickLatched, 1.f);
            grainPrev = grainCur = raw;
            grainOdd = tickLatched = false;
        } else if ((grainOdd = !grainOdd)) {
            grainPrev = grainCur;
            grainCur = grains.process(delay, grainTarget > 0.f, tick || tickLatched, 2.f);
            tickLatched = false;
            raw = (grainPrev + grainCur) * .5f;
        } else {
            tickLatched = tickLatched || tick;
            raw = grainCur;
        }
        grainLp = grainLp + (raw + grainLp * (-1.f)) * grainA;
        Stereo bus = grainLp * level;
        if (clearLeft) {
            // Clear: fade from the last value (the line and the grains are empty now).
            bus = grainLast * ((float)--clearLeft * invClear);
        } else {
            grainLast = bus;
        }
        float fg = feedS.tick(feedTarget, smooth);
        if (fg > 0.f && !clearLeft) { // no feed during the Clear fade (the line is fresh)
            // The feed yields to the loop, the Feedback knob never does: the grains (at most
            // about twice the line, times the level, up to 1.3 with EVOLVE) fed back stay
            // inside the headroom left after the echo feedback and Wash, max(0.97, Feedback).
            const float top = (fx.feedback < 1.f && fx.feedback > .97f) ? fx.feedback : .97f;
            const float room = (top - delay.currentFeedback() - washUsed) /
                               (2.f * (level > 1.f ? level : 1.f));
            if (!(fg <= room))
                fg = room > 0.f ? room : 0.f;
            send = send + bus * fg;
        }
        grainTail = bus * (1.5f * amount);
        const float a = fabsf(grainTail.l), b = fabsf(grainTail.r), m = a > b ? a : b;
        if (m > grainPeak)
            grainPeak = m;
    }
    Stereo echo = delay.process(send, beatSamples * delayBeats(c.division), feedback,
                                pingS.tick(c.ping ? 1.f : 0.f, smooth), mod, smooth);
    // Ducker: key from the Duck CV (a trigger or the kick itself), 15 ms peak hold, 2 ms attack,
    // release from the parameter. Gain exactly 1 when nothing ducks.
    float duck = 1.f;
    float key = fabsf(finiteOr(duckCv, 0.f));
    if (key < .005f)
        key = 0.f; // below 5 mV (an open input's noise) counts as no key
    if (key == 0.f && duckHeld == 0.f && duckEnv == 0.f) {
        // Idle: nothing to do (the depth waits on its target for the next duck).
        duckDepthS.value = finiteOr(c.duckDepth, 0.f);
    } else {
        if (key > 1.f)
            key = 1.f;
        if (key >= duckHeld) {
            duckHeld = key;
            duckHold = duckHoldN;
        } else if (duckHold) {
            --duckHold;
        } else {
            duckHeld = key;
        }
        duckEnv += (duckHeld - duckEnv) * (duckHeld > duckEnv ? duckAtk : duckRel);
        if (duckEnv < 1e-6f && duckHeld == 0.f)
            duckEnv = 0.f;
        if (duckHeld == 0.f && duckHold)
            duckHold = 0;
        const float depth = clamp(duckDepthS.tick(finiteOr(c.duckDepth, 0.f), smooth), 0.f, 1.f);
        if (duckEnv > 0.f)
            duck = 1.f - depth * duckEnv;
    }
    {
        // Display meter (step 7): the echoes as heard, before the ducker.
        const float a = fabsf(echo.l * amount), b = fabsf(echo.r * amount);
        const float m = a > b ? a : b;
        if (m > echoPeak)
            echoPeak = m;
    }
    Stereo wet;
    if (duck == 1.f) {
        // Exactly the path without a ducker.
        wet = colored + echo * amount;
        if (grainWork)
            wet = wet + grainTail;
        if (reverbState != kReverbOff) {
            // The reverb hears the full wet signal; SPACE only lowers what is heard directly.
            float mono = (wet.l + wet.r) * .5f;
            wet = wet * dirS.tick(dirTarget, smooth);
            if (reverbState == kReverbOn) {
                const Stereo r = reverb.process(mono * revInS.tick(1.f, smooth));
                const Stereo heard = r * revS.tick(revTarget, smooth);
                wet = wet + heard;
                meterReverb(heard);
            }
        }
    } else {
        // Only the tail is ducked (echoes and the reverb return); the reverb still hears the
        // full wet signal and the feedback loop is untouched, so the tail pumps, it does not
        // get holes.
        Stereo tail = echo * amount;
        if (grainWork)
            tail = tail + grainTail;
        wet = colored + tail;
        if (reverbState != kReverbOff) {
            float mono = (wet.l + wet.r) * .5f;
            const float dir = dirS.tick(dirTarget, smooth);
            Stereo late = tail * dir;
            if (reverbState == kReverbOn) {
                const Stereo r = reverb.process(mono * revInS.tick(1.f, smooth));
                const Stereo heard = r * revS.tick(revTarget, smooth);
                late = late + heard;
                meterReverb(heard);
            }
            wet = colored * dir + late * duck;
        } else {
            wet = colored + tail * duck;
        }
    }
    float width = widthS.tick(fx.width, smooth), mid = (wet.l + wet.r) * .5f,
          side = (wet.l - wet.r) * .5f * width;
    wet = {5.f * sat((mid + side) / 5.f), 5.f * sat((mid - side) / 5.f)};
    // Last stage: hold the mix at +-5 V. Transparent while the peak stays below the ceiling.
    return limiter.process(mix(in, wet, mixS.tick(c.mix, smooth)));
}
} // namespace dub
