# Step 6 design: built-in sounds (build b14)

Design by the `dsp-architect` agent, 2026-11-27, condensed. Owner decisions of the same day: the
head switch for Delay division changes applies only on a SOUND change for now (by hand the old
glide stays; to be compared by ear); sounds include the ducker (100 / 80 ms, Cloud 200 ms); one
NEW test preset "DubSoundTst" may be saved on the device to verify the load latch.

## Recall

- SOUND 0..7: Fog, Deep Water, Tape Echo, Cloud, Shimmer, Stutter, Clean, Init (= parameter
  defaults; old presets have 7 and load unchanged).
- A sound sets 30 parameters (`soundParams` in `Source/main.cpp`): REPEAT, DRIFT, DUB DELAY, CHAOS,
  MIX, Feedback, Lowpass, Highpass, Delay division, Ping pong, Stereo width, Density, Complexity,
  TONE, Filter type, Resonance, Saturation, SPACE, Reverb decay, Damping, Wash, EVOLVE, Evolve
  rate, the five Evolve targets, Duck depth, Duck release. Not: LOOP, the looper state, transport,
  Seed (a change would restart the rhythm and re-seed EVOLVE), routing, THROW, the CV inputs.
- In `step()`, once per block: 0.5 s latch from the first `step()` (a loading NT preset is never
  overwritten); a new SOUND must rest 150 ms (scrolling applies only the last sound); at most 8
  `NT_setParameterFromAudio` writes per block, only differing values. Knobs stay free afterwards.
- A 0.5 s window after a recall tells the engine (`Controls::divisionJump`) to switch heads when
  Delay division changes.

## Head switch (`DubDelay::jumpTo`)

The pitch "zip" came from the read position gliding through every length between two delay
times. A head switch reads the old and the new position for 60 ms and cross-fades them
(smoothstep, weights sum to 1: loop gain at most the larger tap, bounded by the write saturator;
also in hold). During the switch the new head does not glide; a newer target waits and starts when
the switch ends (newest wins). `fadeLeft == 0` is exactly the old code. Tuning switch
`Engine::crossfadeAllDivisionChanges` (false) would apply it to changes by hand too.

## The sounds (values in parameter units)

| Param | Fog | Deep Water | Tape Echo | Cloud | Shimmer | Stutter | Clean |
|---|---|---|---|---|---|---|---|
| REPEAT | 0 | 0 | 0 | 0 | 0 | 60 | 0 |
| DRIFT | 30 | 15 | 45 | 20 | 10 | 5 | 5 |
| DUB DELAY | 60 | 55 | 50 | 60 | 50 | 45 | 40 |
| CHAOS | 0 | 5 | 0 | 0 | 0 | 40 | 0 |
| MIX | 45 | 40 | 40 | 60 | 50 | 45 | 30 |
| Feedback | 70 | 65 | 60 | 85 | 70 | 40 | 35 |
| Lowpass Hz | 4500 | 3000 | 4500 | 4500 | 6000 | 4500 | 8000 |
| Highpass Hz | 100 | 250 | 120 | 80 | 300 | 300 | 80 |
| Delay division | 1/8 dotted | 1/4 dotted | 1/8 dotted | 1/2 | 1/4 | 1/16 | 1/8 |
| Ping pong | On | On | Off | On | On | On | On |
| Stereo width | 110 | 100 | 80 | 130 | 140 | 120 | 100 |
| Density / Complexity | 1 / 2 | 1 / 2 | 1 / 2 | 1 / 2 | 1 / 2 | 2 / 3 | 1 / 2 |
| TONE | -35 | -10 | -20 | -25 | +15 | 0 | +10 |
| Filter type / Resonance | LP / 10 | BP / 45 | Soft / 0 | LP / 0 | HP / 20 | BP / 30 | Soft / 0 |
| Saturation | 30 | 25 | 55 | 20 | 10 | 20 | 0 |
| SPACE / Reverb decay / Damping / Wash | 45/55/60/20 | 35/40/60/15 | 20/30/70/5 | 60/70/70/35 | 50/60/40/30 | 15/30/60/0 | 15/30/60/0 |
| EVOLVE / rate | 50 / 32 bars | 60 / 16 | 0 | 50 / 64 | 40 / 32 | 40 / 8 | 0 |
| Evolve targets T/F/S/D/W | all | tone | all | all | T, S, W | T, W | all |
| Duck depth / release | 100/80 | 100/80 | 100/80 | 100/200 | 100/80 | 100/80 | 100/80 |

Shimmer, Cloud and Stutter are only partial until the grain part (0.3); REPEAT/CHAOS in Stutter act
once a loop is recorded.

## Display

First line: the sound name, with `*` once a sound parameter differs from it; the build number
dim at the right ("0.2 b14").

## Known limits

- A SOUND value written into a running slot (for example by nt_helper restoring a slot parameter
  by parameter, more than 0.5 s after the slot was created) recalls that sound after 150 ms and
  overwrites the values written before it. An NT preset load is expected to construct a fresh
  instance (latch); to be verified on the device.
- The same sound cannot be re-applied after editing without turning to another sound first (the
  encoder press of step 7 will reload).

## Owner's corrections (step 8)

To be filled in after the listening test, one row per sound.

| Sound | Owner (2026-11-27) |
|---|---|
| Fog | clean change, fits as is |
| Deep Water | clean change (incl. the division change), fits as is |
| Tape Echo | clean change, fits as is |
| Cloud | clean change (1/8 dotted to 1/2), fits as is; slot 27 %, total 29 % |
| Shimmer | clean change, fits as is |
| Stutter | clean change, the 1/16 echoes fit (heard without a loop; REPEAT/CHAOS with a loop not yet judged) |
| Clean | clean change, fits as is |
| Init | clean change |

Owner decision 2026-11-27 after the hand comparison: the head switch for every Delay division change, also by hand (`crossfadeAllDivisionChanges = true`, next build).
