# Step 3 design: plate reverb with Wash

Design by the `dsp-architect` agent, 2026-11-25, condensed. Owner decisions of the same day:
dark only (half-rate tank) and four parameters first. Numbers marked [E] are estimates.

## Signal flow

```
looper -> wetGate -> tape "colored" --------------------------------.
      | x DUB DELAY (send)                                          |
      v                                                             |
     (+) <-- WASH: tank nodes x nW -> clamp +-5 V -> x gW <---.     |
      v                                                       |     |
   [DubDelay: write saturator, line, loop filter] -> echo x DUB DELAY -> (+) = wet
                                                              |      |
      m = (wet.l + wet.r) / 2 --------------------------------|------+ x dG(SPACE)
      5*sat(m/5) -> half-band down 2 -> HP 140 Hz -> LP -> x gIn     |
      6 allpass diffusers -> TANK (nodes a', b') -------------'      |
      6 taps per channel x 0.41 -> half-band up 2 -> x gR(SPACE) -> (+)
                                                                     v
                     M/S width -> 5*sat(x/5) -> MIX with dry -> limiter
```

- Reverb send: mono sum of the wet bus, before the width stage. Return: added before the width
  stage and the wet soft clip, so the mix stays at or below 5 V and width 0 is still mono.
- Mono in, stereo out, like a real plate. Echoes keep their ping-pong position.

## Algorithm

- Figure-8 plate tank after Griesinger/Dattorro ("Effect Design Part 1", JAES 1997). Own delay
  lengths and tap positions, no third-party code. Alternative considered: 8-line FDN; rejected,
  it needs 12-16 lines for a smooth pad at long decays (about 1.3-1.5x the cost [E]).
- The tank runs at half the sample rate. The target is dark (damping corner at most 8 kHz), so
  nothing audible is lost, and compute and memory halve. Resampling: 5th-order Butterworth
  half-band as two polyphase first-order allpasses, coefficients 0.105573 and 0.527864
  (-0.17 dB at 0.2 fs, -14 dB at 0.3 fs, -29 dB at 0.35 fs, -49 dB at 0.4 fs; checked).
- Reference lengths at 24 kHz internal rate, all prime; other rates use
  `n = (ref * fsI + 12000) / 24000` with `fsI = sampleRate / 2`.
  - Input diffusers: 71, 113, 163, 241, 311, 419 (g .70 .70 .70 .62 .62 .62).
  - Half A: AP1 653 (modulated, g .70), D1 4297, damping LP, AP2 1747 (g .50), D2 3607.
  - Half B: AP1 881, D1 4091, AP2 2579, D2 3067. Each half is about 0.436 s.
- Decay: one gain per half, `kd = expf(-6.9078 * 0.43588 / RT60)`, RT60 = 1.5 * 40^d seconds
  (1.5 / 4.5 / 13.7 / 60 s at 0 / 30 / 60 / 100 %). kd is at most 0.951.
  Input gain `gIn = sqrt(1 - kd^2)` keeps the level of a sustained chord when Decay moves.
- Damping: one-pole low-pass per half, corner 8000 * 10^(-d) Hz (8 k / 2 k / 800 Hz), at most
  0.4 x internal rate. Input low-pass at twice that. Fixed input high-pass at 140 Hz.
- Modulation: two sine LFOs (coupled form, no libm), 0.43 and 0.67 Hz, +-0.8 ms on the first
  allpass of each half, linear interpolation.
- Output: six taps per channel from the four plain delays, signs + + - + - - (sum zero, so DC
  cancels), gain 0.41 each.
- No Size, Pre-delay or Mod control in this step. Lengths are fixed while sounding.

## Bypass (keeps the 0.1.1 regression exact)

States Off, Clearing, On. Off takes exactly the old code path. On when SPACE or Wash is above 0.
Back to Clearing when both are 0 and the smoothed gains have landed on exactly 0; Clearing zeroes
the lines in `prepare()`, 512 floats per block, then Off. Construct starts in Clearing. The Clear
parameter forces the same fade and flush.

## Wash

- Source: tank nodes (b' left, a' right), scaled by `nW = sqrt((1-kd)/(1+kd))` and clamped to
  +-5 V. The peak gain of the tank from input to a node is `sqrt((1+kd)/(1-kd))`, so the wash
  path gain is at most 1 at every frequency.
- Injected into the input of `DubDelay::process`, i.e. before the write saturator.
- Gain: `gW = 0.5 * Wash * clamp((1 - Feedback) * 10, 0, 1)`. Feedback and Wash share the loop
  headroom: the feedback handed to the delay is `min(F, max(0.97, F) - gW)` below 100 %.
  (As built: the architect's `0.97 - gW` would have lowered a Feedback of 98 or 99 % as soon as
  the reverb is on; with `max(0.97, F)` the sum never exceeds what Feedback alone allows today.)
- At and above 100 % (hold) the Wash gain is 0 and hold behaves as before.
- Worst-case small-signal loop gain: `fb + gW <= max(0.97, F) < 1` below 100 % Feedback.
- Cost of the guarantee: at Wash 100 the wash in the line is about -11 / -19 / -27 dB relative
  to the reverb input at 3 / 13.7 / 60 s decay. A stronger law (exponent 0.25 instead of 0.5 in
  nW) gives +5 to +8 dB but a loop gain up to 1.7 at one tank mode: level-bounded, but it can
  settle into a standing drone. Owner decides by ear.

## Parameters (appended after Saturation)

| Idx | Name | Range | Default | Mapping |
|---|---|---|---|---|
| 37 | `SPACE` | 0-100 % | 0 (bypass) | return gR = 1.2 s sqrt(s); direct dG = 1 - 0.6 s^2 |
| 38 | `Reverb decay` | 0-100 % | 60 | RT60 = 1.5 * 40^d s |
| 39 | `Damping` | 0-100 % | 60 | corner 8000 * 10^(-d) Hz |
| 40 | `Wash` | 0-100 % | 0 | see above |

## Memory and CPU

- DRAM: 22,292 floats = 89,168 bytes at 48 kHz (59,448 at 32 kHz, 178,320 at 96 kHz; as built), placed
  after the delay line. SRAM: about +460 bytes [E]. No DTC/ITC.
- CPU [E]: nominal 2.8 %, realistic about 5 % (4-7 %) with the reverb on, 0 % when off.
  The same counting was low by 1.6-2x in step 2. Fallbacks if above 6.5 %: LFO and coefficient
  smoothing at control rate, 8 instead of 12 output taps, 4 diffusers.

## Risks

Denormals (as built): a keep-alive constant of 1e-18 V is added at the tank input, at the tap
sums and at the reverb input, so lines and filters rest near 1e-18..1e-16 V instead of decaying
through the denormal range; this replaced a flush on every line write (CPU). NaN: a non-finite
or absurd tank node (beyond 1000 V) triggers flush and restart. Runaway: see Wash. Clicks: all four
controls smoothed; on/off only through gain fades plus flush. Level bounds: reverb input 5 V,
tank nodes about 32 V for a 5 V sine and 40 V for a 5 V square at the longest decay (no clamp:
the tank is linear with loop gain below 1), wash injection 2.5 V, wet bus 5 V.

## Tests (dsp-tester, `Tests/test_step3.cpp`)

R1 bypass exact (T1 unchanged; SPACE 60 -> 0 returns to the reference). R2 parameter table.
R3 RT60 1.5 / 4.5 / 13.7 / 60 s +-15 %. R4 darkness and half-band rejection. R5 level across
Decay, L/R decorrelation, DC. R6 echo density. R7 bounds and R8 no self-oscillation over
Feedback 0-110 x Wash 100 x Decay 100 x filter types; hold identical with Wash 100 vs 0.
R9 zero tail, no denormals. R10 no clicks on control moves and on/off cycles. R11 32-96 kHz,
exact memory. R12 random-control stress. R13 host CPU on/off. R14 Clear, mono, L = -R.
R15 listening renders for the owner.
