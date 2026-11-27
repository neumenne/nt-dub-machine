# NT Dub Machine – User Manual (version 1.0)

One simple chord in, an evolving dub chord out.
NT Dub Machine is a plug-in for the Expert Sleepers disting NT (firmware 1.19.0 or later).
It combines a tape looper, a dub delay with filters and saturation, a dark plate reverb,
slow "EVOLVE" modulation, grains made from the echoes, THROW and a ducker.

---

## 1. Quick start

1. Add **NT Dub Machine** to a slot. Route **Input L/R** to your chord source and
   **Output L/R** to your outputs.
2. Play a chord. You hear the dry signal and the echoes.
3. Turn the **left encoder** to pick a sound, for example **Fog**.
4. Shape it with the three pots: **TONE**, **FEEDBACK** and **SPACE**.
5. Hold **button 1** to throw a chord deep into the echo (THROW).
6. Press **button 2** to freeze what is in the loop (FREEZE).

---

## 2. Controls on the NT

These apply while the NT Dub Machine screen is shown.

| Control | Function |
|---|---|
| Left encoder, turn | **SOUND**: choose one of the eight sounds |
| Left encoder, press | reload the selected sound (back to its values) |
| Right encoder, turn | **MIX**: dry ↔ wet, 1 % per detent (shown large in the middle while you turn) |
| Left pot | **TONE**: dark ↔ bright (centre = neutral) |
| Centre pot | **FEEDBACK**: 0 to 110 % |
| Right pot | **SPACE**: reverb amount |
| Centre pot, press | **EVOLVE**: off → slow → fast → off |
| Button 1, hold | **THROW** |
| Button 2 | **FREEZE** on/off |

- **No jumps:** a pot only takes over once it passes the current value. After a sound change,
  the new values are the starting point.
- The right encoder press and buttons 3 and 4 stay with the NT, so the normal menus remain
  reachable.
- Every other control is in the parameter menu (section 5).

---

## 3. The display

```
Fog*          120 BPM EXT           FREEZE  0.3
 ▌  ▌ ▌   ▌    ▌     (echoes)                THROW
 ░░░░░░░░░░░ (reverb)  ~~~ EVOLVE ~~~        DUCK
TONE [==|  ]  FDBK [====:]  SPACE [==  ]  MIX [===  ]
```

- **Top line:** the sound name. A `*` means you changed something since it was loaded. Next to
  it: tempo and clock state – **EXT** (external clock locked), **EXT WAIT** (waiting for the first
  clock), **EXT LOST** (clock stopped; the echo keeps running at the last tempo). On the right:
  FREEZE, REC (recording), ARMED (waiting to record), STOP or LOOP, and the version.
- **Middle:** echoes appear as bars on the left and move to the right as they fade. The reverb
  shows as a mist behind them, EVOLVE as a slow line, grains as small sparkles (Shine pitched up:
  upper half, pitched down: lower half). In FREEZE the picture stands still.
- **Right column:** THROW, DUCK (ducker working), EVO S / EVO F (EVOLVE slow/fast),
  MIST / SHINE / PULSE (grains active), RANDOM (rhythm event), LIM (limiter working),
  SHORT (loop shortened to fit the memory).
- **Bottom:** TONE, FDBK (mark at 100 %), SPACE and MIX.

The NT shows its own hint line at the bottom for a few seconds after you turn a control; the
bars return afterwards.

---

## 4. The eight sounds (SOUND)

| Sound | Character |
|---|---|
| **Fog** | dark, endless – the main sound |
| **Deep Water** | wandering band-pass echo |
| **Tape Echo** | warm, wobbly, saturated, narrow |
| **Cloud** | pad with a long reverb and a grain cloud (Mist) |
| **Shimmer** | brighter and airy, with a sheen one octave up (Shine) |
| **Stutter** | rhythmic, chopped in time (Pulse), also without a loop |
| **Clean** | simple, clear echo |
| **Init** | the plug-in defaults |

- A sound sets 39 sound controls at once (echo, filter, saturation, wobble, reverb, Wash,
  EVOLVE, ducker, mix, rhythm and grains).
- **It does not change:** loop length, a running recording, tempo and clock, routing, THROW, Seed.
- When you scroll through several sounds, only the one you rest on (for 0.15 s) is loaded.
- Changes are smooth. When the echo length changes, the delay cross-fades like a tape head switch
  instead of gliding through every length in between.
- Loading an NT preset never loads a sound on its own; your saved values stay as they are.

---

## 5. All parameters

### Performance
| Parameter | Range (default) | Function |
|---|---|---|
| LOOP | 1/16 … 4 bars (1 bar) | length of the next loop recording |
| REPEAT | 0–100 % (20) | how often the loop repeats pieces (only with a loop) |
| DRIFT | 0–100 % (15) | tape wow and flutter |
| DUB DELAY | 0–100 % (30) | echo level |
| CHAOS | 0–100 % (10) | random jumps and reversed pieces in the loop (only with a loop) |
| MIX | 0–100 % (50) | dry ↔ wet |
| TONE | −100 … +100 (0) | dark ↔ bright; moves low-pass and high-pass together |
| SPACE | 0–100 % (0) | reverb amount |
| EVOLVE | 0–100 % (0) | depth of the slow changes |
| SOUND | Fog … Init (Init) | choose a sound |
| THROW | Off/On (Off) | send the signal harder into the echo |
| GRAIN | 0–100 % (0) | grain level (0 = off) |

### Looper
| Parameter | Function |
|---|---|
| Record arm | Off → On: recording starts on the next grid step and lasts LOOP; then the loop plays |
| Freeze | holds the loop; also ends a running recording early (with a cross-fade) |
| Reverse | loop plays backwards |
| Overdub | new chords are layered into the running loop |
| Speed | 25–200 % (100): tape speed of the loop |
| Clear | erases loop and echoes |

### Transport
| Parameter | Function |
|---|---|
| BPM | 40–240 (120): tempo with the internal clock |
| Clock source | Internal or External CV |
| Clock PPQN | 1, 4 or 24 pulses per quarter note (4) |
| Run | transport on/off |
| Reset | back to the start of the bar |

Without a clock signal the echo keeps running at the last tempo after 2 seconds ("EXT LOST").

### Dub Delay
| Parameter | Range (default) | Function |
|---|---|---|
| Feedback | 0–110 % (55) | echo length; above 100 % echoes are held, not louder |
| Lowpass | 200–16000 Hz (4500) | upper limit of the echoes |
| Highpass | 10–2000 Hz (100) | lower limit of the echoes |
| Delay division | 1/16 … 1 bar (1/8 dotted) | echo length in note values; every change cross-fades cleanly |
| Ping pong | Off/On (On) | echoes bounce left/right |
| Stereo width | 0–150 % (100) | stereo width |
| Filter type | Soft, LP, BP, HP (Soft) | filter in the echo loop |
| Resonance | 0–100 % (0) | filter edge rings (LP/BP/HP only) |
| Saturation | 0–100 % (0) | tape saturation; every repeat gets warmer and denser |

### Reverb
| Parameter | Range (default) | Function |
|---|---|---|
| Reverb decay | 0–100 % (40) | reverb length |
| Damping | 0–100 % (60) | darker reverb (0 bright, 100 very dark) |
| Wash | 0–100 % (0) | part of the reverb fed back into the echo; a gentle smear |

### Grain
Grains are short pieces taken from the echoes and remixed. They sound as dark as the echoes and
keep running in FREEZE. With DUB DELAY at 0 there are no grains.

| Parameter | Range (default) | Function |
|---|---|---|
| Grain mode | Mist, Shine, Pulse (Mist) | Mist: scattered cloud. Shine: an even copy at another pitch. Pulse: slices in time |
| Grain pitch | −12, −7, −5, 0, +5, +7, +12 (0) | pitch in semitones |
| Grain size | 0–100 % (50) | length of the pieces (Pulse: 1/32, 1/16, 1/8, 1/4 note) |
| Grain spray | 0–100 % (30) | how far back the pieces reach and how wide they spread |
| Grain density | 0–100 % (50) | how dense the pieces are (Pulse: chance per 1/16) |
| Grain reverse | 0–100 % (0) | share of reversed pieces |
| Grain feed | 0–100 % (0) | how much goes back into the echo; with Shine +12 the sheen rises |

### Evolve
| Parameter | Function |
|---|---|
| Evolve rate | 4, 8, 16, 32 or 64 bars (8) per change |
| Evolve tone / feedback / space / drift / width | which parts EVOLVE moves (all on) |
| Evolve grains | whether EVOLVE also moves the grains (on) |

EVOLVE changes the sound only, never the loop. Holding above 100 % feedback is kept.

### Duck
| Parameter | Range (default) | Function |
|---|---|---|
| Duck depth | 0–100 % (100) | how far echoes and reverb dip on a duck signal |
| Duck release | 80–300 ms (80) | how fast they return |

The ducker only lowers echoes and reverb, never the dry signal.

### Rhythm
| Parameter | Function |
|---|---|
| Density | Quarter, Eighth, Sixteenth (Eighth): grid of the rhythm events |
| Complexity | 0–3 (2): how short the repeated pieces can get (higher = shorter) |
| Seed | 1–32767: a different random pattern; the same number gives the same pattern |

### Routing
| Parameter | Function |
|---|---|
| Input L / Input R | audio inputs (default: inputs 1 and 2) |
| Output L / Output R, Output mode | outputs (default: 13 and 14) |
| Clock, Reset CV | clock and reset inputs (default: inputs 3 and 4) |
| Throw CV | gate above 1 V = THROW on |
| Duck CV | gate above 1 V (e.g. a kick) = ducker dips |
| Freeze CV | gate above 1 V = Freeze while high |

When you add the plug-in, the NT asks for **Loop seconds** (8–32, default 16): the loop memory.
16 seconds use about 8.4 MB. A longer loop (e.g. 4 bars below 60 BPM) is shortened and the display
shows SHORT.

---

## 6. Tips

- **A dub pad that stands still:** Feedback 105–110 %. The echo keeps its level instead of
  fading. Filter type BP holds most reliably.
- **Reverb amount:** SPACE 35 with Reverb decay 40 suits Feedback 55.
- **Duck the echoes with the kick:** kick gate into Duck CV, Duck depth 100, Duck release 80 ms.
- **Throw:** hold button 1 briefly while a chord sounds, then let go.
- **Sheen:** Grain mode Shine, Grain pitch +12, GRAIN 45, Grain feed 35 (as in Shimmer).

---

## 7. Good to know

- CPU on the NT (measured at 48 kHz): about 19 % without reverb, up to about 27 % with reverb and
  up to 32 % with reverb and grains (Shimmer, Cloud).
- An output limiter keeps everything within ±5 V.
- Older presets keep loading; parameters they do not contain get their defaults.
- The loop audio is not stored; it is gone after power-off.

---

NT Dub Machine is an independent plug-in. It is not made or endorsed by Expert Sleepers.
It is built with the disting NT plug-in API, © Expert Sleepers Ltd, MIT License.
