# Step 7: own controls and display (build b16)

Owner's request (2026-11-27): "Bitte baue alles fertig. Wir übertragen es später alles auf den
Disting NT." Built from `docs/PLAN_v0.2.md` section 2 without a separate plan round; the
choices below that the plan left open are marked **(choice)** and are checked by ear on the
device.

## Controls (`hasCustomUi`, `customUi`, `setupUi`)

The host hands these controls to the plug-in while its display is shown:

| Control | Action |
|---|---|
| Left encoder turn | SOUND ±1 (0..7, clamped) |
| Right encoder turn | MIX ±1 per detent **(choice)** |
| Left pot | TONE: pot 0..1 → −100..+100 |
| Centre pot | FEEDBACK: pot 0..1 → 0..110 % |
| Right pot | SPACE: pot 0..1 → 0..100 |
| Centre pot press | EVOLVE: Off → Slow (EVOLVE 50, rate 32 bars) → Fast (EVOLVE 100, rate 8 bars) → Off **(choice)** |
| Button 1 | THROW on while held (press sets THROW 1, release sets 0) |
| Button 2 | Freeze on/off (toggles the Freeze parameter) |
| Left encoder press | Reload the selected sound at once (no 150 ms rest) |

Not taken: right encoder press, left/right pot presses, buttons 3 and 4: the host keeps them
(menu navigation).

- Every change goes through `NT_setParameterFromUi` (safe from anywhere, API 14), clamped to the
  parameter range, with `NT_parameterOffset()`.
- **Soft takeover:** `setupUi` reports TONE, FEEDBACK and SPACE as pot positions. The host only
  reports a pot as changed after it has picked the value up. `synced[]` holds what the pots
  know (set in `setupUi` and on our own pot writes); `draw()` compares with the values of the
  previous frame (`seen[]`). A value that changed to something not in `synced[]` (a sound
  recall, CV, MIDI, the menu) makes `draw()` call `NT_requestSetupUi()` once, so the pots
  re-sync. Our own pot write never triggers it: after it, that pot is ignored for 8 frames
  (`ownWrite[]`), so a turning pot whose writes the host applies late cannot restart the
  takeover (test U8).
- **THROW by button:** `throwByButton` remembers that button 1 switched THROW on. THROW goes
  off on release, on any later `customUi` call without button 1 held, and in `setupUi` (our
  screen returns), so a release on another screen cannot leave THROW stuck (review b16).
- **Reload:** `customUi` only sets `reloadWanted`; `sounds_step()` (audio thread) starts the
  recall. A press during the 0.5 s start-up latch is dropped (a loading preset stays intact).
- EVOLVE mode as seen by the press: EVOLVE 0 = Off; else rate ≥ 32 bars = Slow; else Fast.

## Display (`draw` returns true: the whole 256 × 64 screen)

```
Fog*                      120 BPM EXT              FREEZE  0.2 b16
|  ▌ ▌  ▌   ▌    ▌          (echo bars, newest at the left)   THROW
|░░░░░░░░░░░░░░░░ (reverb mist)  ~~~ EVOLVE line ~~~          DUCK
|                                                             EVO S
TONE [==|  ]   FDBK [====:]   SPACE [==   ]   MIX [===  ]
```

- Line 1 (y 8): sound name + `*` (as in b14), tempo, clock state (EXT / EXT WAIT / EXT LOST,
  tiny), state (FREEZE, REC, ARMED, STOP, LOOP), build number tiny and dim at the top right.
- Middle (x 0..215, y 12..50): 54 columns of 4 px, one per 1/32 note of the current tempo
  (at 120 BPM 62.5 ms, 3.4 s across). Each column: the loudest echo (after DUB DELAY, before
  the ducker) as a bar around y 31, height and brightness from a square-root scale (5 V = 15);
  the reverb return as a dim block behind it; a column during THROW is drawn full bright.
  New columns enter at the left, so echoes run to the right and fade. While frozen no columns
  are added: the picture stands still. EVOLVE on: the tone curve as a line.
- Tags (tiny, x 222): THROW, DUCK (glows), EVO S / EVO F (glows with the curve), RANDOM, LIM,
  SHORT (loop length limited by memory).
- Bottom (y 56..62): TONE (bipolar), FDBK (mark at 100 %), SPACE, MIX.

Meters: `Engine::echoPeak` and `Engine::reverbPeak` only observe the audio (bit-exact paths).
`history_step()` runs once per block after the audio. No allocation, no system calls.

## Also in b16

- **No zip after Clear:** Clear sets `lastDivision = -1`, so the same `prepare()` places the head
  on the division (`placeAt`) instead of letting it glide up from 1 sample. Frozen comparisons
  with `crossfadeAllDivisionChanges = false` keep the old glide.

## Device checks (later, with the owner)

1. Display layout readable; echoes move left to right; FREEZE stops the picture.
2. Every control as in the table; pots pick up without jumps; after a SOUND change the pots
   take over from the new values.
3. Host navigation still works (right encoder press, buttons 3/4) and the parameter menu is
   reachable.
4. Choices: MIX step size, EVOLVE Slow/Fast values.
5. CPU and SRAM against b15.
