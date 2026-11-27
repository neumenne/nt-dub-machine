// Extra step 2 tests written by the independent host tester (dsp-tester) on commit b70dd1b.
// Included by test_step2.cpp; they run in the --soak build because of their length.
// ---- Suggested additions to Tests/test_step2.cpp (dsp-tester, 25.11.2026) ----------------------

// T7 (missing parts): Saturation and Feedback moves must not click. A 55 Hz sine has a tiny
// steady-state step (about 0.014 V), so a click or zipper step would stand out; the 997 Hz
// engine-output checks above cannot fail on peak because the limiter clamps at 5 V anyway.
static void slowSineMoveTest() {
    const int sr = 48000;
    for (int which = 0; which < 2; ++which) // 0 = Saturation, 1 = Feedback
        for (int type = 0; type < 4; ++type) {
            Rig<dub::Engine> r(sr);
            auto &c = r.e.c;
            c.mix = 1;
            c.dub = 1;
            c.drift = 0;
            c.feedback = .9f;
            c.filterType = type;
            c.resonance = type ? .5f : 0.f;
            const float lo = which ? .94f : 0.f, hi = which ? 1.10f : 1.f;
            float prev = 0, prev2 = 0, steady = 0, moving = 0, bendSteady = 0, bendMoving = 0;
            for (int i = 0; i < sr * 64; ++i) {
                int phase = i / (sr * 8); // 0,1 steady at lo/hi; 2..7 moving
                if (i % 24 == 0) {
                    int j = i % (sr * 8);
                    float v = lo;
                    if (phase == 1)
                        v = hi;
                    else if (phase == 2)
                        v = ((j / 24) & 1) ? hi : lo; // every block
                    else if (phase == 3)
                        v = ((j / 480) & 1) ? hi : lo; // every 10 ms
                    else if (phase == 4)
                        v = ((j / 12000) & 1) ? hi : lo; // every 250 ms
                    else if (phase == 5)
                        v = ((j / 12000) & 1) ? hi : 0.f; // full range every 250 ms
                    else if (phase >= 6)
                        v = hi * (float)(.5 - .5 * std::cos(2 * kPi * j / (sr * 2.0))); // 2 s sweep
                    (which ? c.feedback : c.saturation) = v;
                    r.e.prepare();
                }
                float x = 2.f * (float)std::sin(2 * kPi * 55 * (i % sr) / sr);
                auto y = r.e.process({x, x});
                CHECK(std::isfinite(y.l));
                // Step: first difference. Bend: second difference, which a click raises sharply
                // while a mere change of level does not.
                float step = fabsf(y.l - prev), bend = fabsf(y.l - 2.f * prev + prev2);
                prev2 = prev;
                prev = y.l;
                if (phase < 2 && i % (sr * 8) > sr * 5) {
                    steady = fmaxf(steady, step);
                    bendSteady = fmaxf(bendSteady, bend);
                }
                if (phase >= 2) {
                    moving = fmaxf(moving, step);
                    bendMoving = fmaxf(bendMoving, bend);
                }
            }
            std::printf("     moves on 55 Hz, %s, type %d: step %.4f V (steady %.4f), bend %.5f V "
                        "(steady %.5f)\n",
                        which ? "Feedback" : "Saturation", type, moving, steady, bendMoving,
                        bendSteady);
            CHECK(steady > .005f);
            // Saturation never raises the level, so the step itself is the criterion. Feedback
            // above 100 % holds and piles up a continuous tone, so the level (and with it the
            // step) legitimately rises up to the 5 V output clip (0.036 V per sample at 55 Hz);
            // there the click detector is the bend.
            if (which == 0)
                CHECK(moving <= 1.5f * steady);
            else
                CHECK(moving <= .045f);
            CHECK(bendMoving <= bendSteady + .004f); // a corner in the hold cross-fade gave 0.016
        }
    std::puts("PASS T7 Saturation and Feedback moves on a 55 Hz sine: no click");
}

// Peak of the engine output per repeat (dotted eighth at 120 BPM = 18000 samples).
struct WashRig {
    Rig<dub::Engine> r;
    long i = 0;
    explicit WashRig(int type) : r(48000) {
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 1;
        c.drift = 0;
        c.feedback = 1.10f;
        c.filterType = type;
        c.resonance = type ? .3f : 0.f;
    }
    float repeatPeak() {
        float peak = 0;
        for (int n = 0; n < 18000; ++n, ++i) {
            if (i % 24 == 0)
                r.e.prepare();
            float x = i < 96000 ? chordSteady((int)i, 48000) : 0.f;
            auto y = r.e.process({x, x});
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            peak = fmaxf(peak, fmaxf(fabsf(y.l), fabsf(y.r)));
        }
        return peak;
    }
    float run(int repeats) {
        float last = 0;
        for (int k = 0; k < repeats; ++k)
            last = repeatPeak();
        return last;
    }
};
// Design 2.3 "no make-up gain": lowering Saturation on a running 110 % wash must not burst, the
// level may only climb at the loop rate; raising it must never lift the level.
static void saturationReleaseTest() {
    for (int type = 0; type < 4; ++type) {
        WashRig w(type);
        w.r.e.c.saturation = 1;
        float before = w.run(240); // 90 s: settled wash at Saturation 100
        CHECK(before > .02f && before < .9f); // a held wash at Saturation 100
        w.r.e.c.saturation = 0;
        float prev = before;
        for (int k = 0; k < 160; ++k) {
            float p = w.repeatPeak();
            CHECK(p <= prev * 1.05f); // hold has unity loop gain: no rise when Saturation is lowered
            prev = p;
        }
        std::printf("     Saturation 100 -> 0 on a held wash, type %d: %.4f V before, %.4f V after 60 s\n", type,
                    before, prev);
        // Peak, not level: with the tap behind a filter the peak drifts as the partials' phases
        // move (measured up to 1.26 x). That the level never rises is checked by RMS in
        // holdKeepsChordTest and by T3.
        CHECK(prev > .003f && prev <= before * 1.5f);
        w.r.e.c.saturation = 1;
        float high = prev, worst = 0;
        for (int k = 0; k < 160; ++k) {
            float p = w.repeatPeak();
            worst = fmaxf(worst, p / high);
            // The peak may wobble a little while the wave shape changes (new odd harmonics pass
            // the tap filter with shifted phase); the level itself must not go up.
            CHECK(p <= high * 1.5f);
        }
        std::printf("     Saturation 0 -> 100 on a held wash, type %d: peak at most %.3f x before\n", type,
                    worst);
    }
    std::puts("PASS Saturation moved on a 110 % wash: no burst when lowered, no rise when raised");
}
// Pulling FEEDBACK from 110 to 90 lets the wash die: -20 dB within 12 s for every type.
static void feedbackReleaseTest() {
    for (int type = 0; type < 4; ++type)
        for (float res : {0.f, 1.f}) {
            WashRig w(type);
            w.r.e.c.resonance = type ? res : 0.f;
            float before = w.run(240);
            CHECK(before > .02f);
            w.r.e.c.feedback = .90f;
            float after = w.run(32); // 12 s; measured -20 dB after 6.4 to 7.9 s
            CHECK(after < .1f * before);
            CHECK(w.run(100) < 1e-3f * before);
        }
    std::puts("PASS Feedback 110 -> 90: the wash falls by 20 dB within 12 s for every type");
}
// Hot dry input at the owner's test setting (MIX 40 %): the limiter is the only difference from
// 0.1.1, it holds 5.000 V, and its gain reduction stays at the expected size.
static void hotDryRegressionTest() {
    const int sr = 48000;
    float chordPeak = 0;
    for (int i = 0; i < sr * 2; ++i)
        chordPeak = fmaxf(chordPeak, fabsf(chordSteady(i, sr)));
    for (float volts : {5.f, 7.f, 10.f}) {
        Rig<ref011::Engine> a(sr);
        Rig<dub::Engine> b(sr);
        // Owner decision b15: hand division changes head-switch by default; off here so the frozen comparison proves everything else is bit-identical (the head switch is tested in test_step6).
        b.e.crossfadeAllDivisionChanges = false;
        a.e.c.mix = b.e.c.mix = .4f;
        float minGain = 1, peak = 0, diff = 0;
        for (int i = 0; i < sr * 16; ++i) {
            if (i % 24 == 0) {
                a.e.prepare();
                b.e.prepare();
            }
            float x = (i % (sr * 8)) < sr * 2 ? chordSteady(i, sr) * volts / chordPeak : 0.f;
            auto ya = a.e.process(ref011::Stereo(x, x));
            auto yb = b.e.process(dub::Stereo(x, x));
            float g = b.e.limiter.currentGain();
            minGain = fminf(minGain, g);
            peak = fmaxf(peak, fmaxf(fabsf(yb.l), fabsf(yb.r)));
            diff = fmaxf(diff, fabsf(ya.l - yb.l));
            // The new output is the old output times the limiter gain, nothing else.
            CHECK(fabsf(yb.l - dub::clamp(ya.l * g, -5.f, 5.f)) <= 2e-6f);
        }
        CHECK(peak <= 5.f);
        if (volts <= 5.f)
            CHECK(diff == 0.f && minGain == 1.f);
        else
            CHECK(minGain < 1.f && minGain > (volts < 8.f ? .80f : .58f)); // 7 V: > -1.9 dB, 10 V: > -4.7 dB
        std::printf("     dry chord %.0f V, MIX 40 %%: largest gain reduction %.2f dB\n", volts,
                    20.f * log10f(minGain));
    }
    std::puts("PASS hot dry input: limiter gain is the only change against 0.1.1");
}
// T2 companion: every new control random in every block. The engine output cannot show a
// problem (limiter), so the line content and the filter states are checked directly.
static void randomControlsTest() {
    for (int sr : {32000, 48000, 96000}) {
        Rig<dub::Engine> r(sr, 2);
        auto &c = r.e.c;
        c.mix = 1;
        c.dub = 1;
        rngState = 1000 + sr;
        const float *line = r.mem.data() + 16 + 2 * 2 * sr;
        for (int i = 0; i < sr * 60; ++i) {
            if (i % 24 == 0) {
                c.feedback = (rnd() >> 8) % 4 ? 1.10f : .94f + ((rnd() >> 8) % 17) * .01f;
                c.tone = ((rnd() >> 8) % 201) * .01f - 1.f;
                c.resonance = ((rnd() >> 8) & 1) ? 1.f : ((rnd() >> 8) % 101) * .01f;
                c.saturation = ((rnd() >> 8) & 1) ? 0.f : ((rnd() >> 8) % 101) * .01f;
                c.lowpass = 200 + (rnd() >> 8) % 15801;
                c.highpass = 10 + (rnd() >> 8) % 1991;
                c.drift = ((rnd() >> 8) % 101) * .01f;
                if ((rnd() >> 8) % 50 == 0)
                    c.filterType = (rnd() >> 8) % 4;
                if ((rnd() >> 8) % 100 == 0) {
                    c.division = (rnd() >> 8) % 10;
                    c.bpm = 40 + (rnd() >> 8) % 201;
                    c.ping = (rnd() >> 8) & 1;
                }
                r.e.prepare();
            }
            float x = i < sr * 40 ? noise() * 20.f : 0.f;
            auto y = r.e.process({x, -x});
            CHECK(std::isfinite(y.l) && std::isfinite(y.r));
            for (int n = 0; n < 8; ++n)
                CHECK(r.e.delay.stateMagnitude(n) <= 60.f); // measured: at most 6.5 here, 48 worst case
            if (i % sr == sr - 1)
                for (int k = 0; k < 6 * sr * 2; ++k)
                    CHECK(fabsf(line[k]) <= 5.f);
        }
    }
    std::puts("PASS random controls every block at 32/48/96 kHz: line <= 5 V, filter states bounded");
}
// Not a pass/fail test: where FEEDBACK 110 sustains and where the tail still dies.
static void sustainReport() {
    for (int type = 0; type < 4; ++type)
        for (float tone : {-1.f, -.5f, 0.f, .5f, 1.f}) {
            WashRig w(type);
            w.r.e.c.tone = tone;
            float level = w.run(320); // 120 s
            std::printf("     110 %% feedback, type %d, TONE %+4.0f: %s (%.3f V)\n", type, tone * 100,
                        level > .01f ? "sustains" : "dies", level);
            CHECK(level > .01f); // hold: 110 % sustains in every type and at every TONE
        }
}
