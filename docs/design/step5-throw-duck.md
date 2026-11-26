# Step 5 design: THROW, Ducker, CV inputs (build b12)

Design by the `dsp-architect` agent, 2026-11-26, condensed. Owner decisions of the same day:
THROW only sends louder (no feedback boost); the ducker ducks echoes and reverb only; Freeze CV
holds the freeze while the gate is high (OR with the Freeze parameter).

## Facts checked

- API 14 has no momentary parameter unit: THROW is an Off/On enum; the hold gesture comes with
  the custom UI in step 7.
- A CV input parameter at 0 (None) reads exactly 0 in `step()`: inert.
- The delay hears `send = colored * amount` (`colored` = looper output after the tape character:
  the live input, or the loop once recorded; 0 while Run is off). Echoes return as
  `echo * amount`.
- Dedicated inputs instead of NT CV mapping: the ducker must hear the kick per sample; THROW and
  Freeze would work with mapping, but a routing row with a fixed Schmitt trigger is simpler for
  the owner and sample-exact. EVOLVE stays on NT mapping (continuous).

## THROW

- Gate: `c.throwOn || throwGate`; Throw CV through a Schmitt trigger (high > 1.0 V, low < 0.2 V).
- Envelope g: one-pole, 3 ms attack, 60 ms release, snaps to exactly 0 below 1e-5.
- Target send T = clamp(2*amount, 1, 2) (+10.5 dB at DUB DELAY 30, +6 dB at 50 and 100), smoothed
  20 ms, faded to 1.0 between effective feedback 0.90 and 1.00 (smoothstep). Send =
  colored * (amount + g*(T - amount)); the return stays echo * amount. The extra drive goes into
  the existing write saturator. Feedback is never changed.
- g == 0: the branch is skipped, bit-exact to b11.

## Ducker

- Key from the Duck CV input: min(|x| / 1 V, 1), 15 ms peak hold (a 1 ms trigger still ducks
  fully; kick audio gives one duck per hit), envelope attack 2 ms, release 80-300 ms (parameter),
  snaps to 0 below 1e-6. Gain = 1 - depth*env (depth smoothed 20 ms).
- Only the tail is ducked: echoes and reverb return, before width and MIX. Not the dry signal,
  not `colored`, not the reverb input or the delay feedback (the tank keeps ringing, the tail
  pumps). Gain exactly 1 runs the unchanged b11 expression.
- Defaults depth 60 %, release 150 ms: works as soon as a kick is patched; inert without cable.

## Freeze CV

- frozen = c.freeze || freezeGate; Schmitt trigger plus a 1 ms lock-out after each change.
  Used for `loop.process()` and `loop.onGrid()`; the display shows the effective freeze.

## Parameters (appended)

| Idx | Name | Range | Default | Page |
|---|---|---|---|---|
| 49 | `THROW` | Off/On | Off | Performance |
| 50 | `Duck depth` | 0-100 % | 60 | Duck |
| 51 | `Duck release` | 80-300 ms | 150 | Duck |
| 52-54 | `Throw CV`, `Duck CV`, `Freeze CV` | CV input | None | Routing |

## Display

"THROW" at (160, 60) while g > 0; "DUCK" at (226, 60) glowing with the envelope; "FREEZE" from the
effective freeze.

## Cost (estimate)

+0.2 % CPU idle, at most +0.6 % active; about 64 bytes SRAM; no DRAM; no new imports.
