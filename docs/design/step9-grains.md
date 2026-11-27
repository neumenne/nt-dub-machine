# Beta 0.3: grains (builds b17 onward)

Design by the `dsp-architect` agent (2026-11-27), condensed; plan approved by the owner the same
day. Owner decisions: grains are made from the echoes (no extra memory); GRAIN only in the menu
(right encoder stays MIX); Fog and Deep Water get no grains; grains keep running during FREEZE.
Taken as recommended: names Mist / Shine / Pulse, Shimmer an octave up only, EVOLVE moves the
grains gently (Evolve grains On).

## Source and place in the signal path

`GrainCloud` reads the DubDelay line (6 s, write-saturated, already darkened by the loop filter,
holds the chord in hold) through the const `DubDelay::readBack(distance)`; unwritten samples
read as zero, as for the echo tap. No DRAM of its own. Per sample, before `delay.process()`:

```
raw = grains.process(line, GRAIN > 0, tick)      (sum of the voices)
bus = 5 sat(LP(raw) / 5) * level                 LP: one-pole at the loop low-pass, moved by TONE
send += bus * feed                               (feed: see headroom)
tail += bus * 1.5 * DUB DELAY                    (ducked; the reverb hears it)
```

GRAIN 0 with nothing sounding skips the whole path (`grainWork` false): bit-identical to b16.

## Voices and modes

Four fixed voices (SRAM). A grain samples its settings at onset; the distance behind the write
head moves by (1 - speed) per sample and the whole grain must lie between 32 samples (at 48 kHz)
and the written part of the line, otherwise it does not start.

| Mode | Size | Spray | Density | Notes |
|---|---|---|---|---|
| Mist | 40-800 ms (exp.) | distance 50 ms + up to 3 s, pan +-spray | overlap 1-4, onset L/overlap +-30 % | mono source, +-6 cent detune, gain 2/overlap |
| Shine | 60-250 ms | pan +-0.3 spray (both voices at the same distance) | fixed hop L/2 | constant window sum |
| Pulse | 1/32, 1/16, 1/8, 1/4 note | distance k x 1/16 note, k = 1..1+15 spray | chance per 1/16 tick | onsets only on the engine tick, 2 ms attack, (1-u)^2 decay |

Window (Mist, Shine): ((1-x^2)(1-0.234x^2))^2, x = 2u-1 (Hann within 0.2 %, no cos). Pitch: read
speed from a table (-12, -7, -5, 0, +5, +7, +12 semitones), no powf; the position is dist0 + step x age
(no summing). Reverse: chance per grain. Own xorshift seeded from Seed (rhythm and EVOLVE patterns stay).
Clear stops every grain at once (the line is empty at the same moment); the grain bus fades from
its last value to 0 over 5 ms. When GRAIN comes back from 0 the first Mist/Shine grain waits 20 ms
(a SOUND recall lands over a few blocks). CPU: Mist uses 2 voices while the reverb runs, Pulse 3
(2 with the reverb); voices already running finish (the device worst case is 4 voices + reverb
for up to one grain). Pulse grains that do not fit the line (Size 100, reverse, +12 below about
60 BPM) are skipped.

## Headroom (feed)

feed = 0.5 x Grain feed, faded out between 90 and 100 % effective feedback, 0 in hold and at
GRAIN 0. The feed yields to the loop; the Feedback knob is never lowered. The grains are at most
about twice the line times the level (up to 1.3 with EVOLVE), so per sample the feed is limited to
(max(0.97, Feedback) - echo feedback - Wash) / (2 x max(1, level)). No feed during the 5 ms
Clear fade. The write saturator stays the last guard.

## EVOLVE (Evolve grains, default On)

level x (1 - 0.30 d B), spray x (1 + 0.5 d D), size x (1 + 0.4 d C) (curves B, C, D of the
Evolver; size and spray at onsets). GRAIN 0 stays 0.

## Parameters (appended, indices 55-63, 64 in all)

GRAIN 0-100 (0, Performance), Grain mode Mist/Shine/Pulse (Mist), Grain pitch -12..+12 (0),
Grain size 50, Grain spray 30, Grain density 50, Grain reverse 0, Grain feed 0 (page Grain),
Evolve grains Off/On (On, page Evolve).

## Builds

- b17: GrainCloud with all three modes, feed, EVOLVE, the nine parameters and the Grain page.
  (The plan had Mist alone in b17 and Shine/Pulse/feed in b18/b19; built as one module because
  the modes share the voices and the scheduler.)
- b18: sounds Shimmer, Cloud, Stutter with grains (recall list 30 -> 39; Cloud Feedback 85 -> 80,
  Shimmer 70 -> 65), display tag and sparkles. Old presets saved with Cloud/Shimmer/Stutter show
  `*` (their values differ from the new rows; the sound is as saved).
- Later: values by ear with the owner.
