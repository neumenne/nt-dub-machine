# Design: user slots "User 1" to "User 4" (build b9)

**Withdrawn on 2026-11-26.** Built as b9, tried on the device, removed in b10: the owner does not
want the plug-in to store presets of its own (and on the device `kNT_unitConfirm` did not ask
for a confirmation: "Save to" saved at once). Kept as a record; the code is in commit 9c33c07.
Device facts learned: b9 loaded on firmware 1.19.0 (so `NT_setParameterFromAudio`,
`NT_algorithmIndex`, `NT_parameterOffset` and the JSON methods exist there), values written with
`NT_setParameterFromAudio` showed up in nt_helper, and an old preset loaded unchanged.

Design by the `dsp-architect` agent, 2026-11-25, condensed. Owner decisions of the same day:
store the slots in the NT preset now, save through a "Save to" parameter, LOOP is part of a slot.
Marks: [V] verified in an official header or example, [A] assumption that only the device can
settle.

## Can a plug-in write its own file on the SD card?

- Firmware 1.19.0 (API 14, official tag v1.19.0): no. The official headers (`api.h`,
  `serialisation.h`, `slot.h`, `wav.h`, `microtuning.h`) only read from the card (samples,
  wavetables, MIDI file folders, WAV streaming). [V]
- The official repository's main branch has a filesystem API (`include/distingnt/file.h`,
  `NT_callFileSystemCode`, `NT_fileOpen/Read/Write/Close`, `NT_mkdir`, example
  `fileApiDemo.cpp`) since 2026-10-21, after the v1.19.0 tag. No newer tag, and 1.19.0 is the
  newest firmware listed, so no released firmware has it. [V]
- Consequence: the slots travel in the NT preset (`serialise` / `deserialise`). Each NT preset
  has its own four slots, and a saved slot only survives if the NT preset is saved afterwards.
  The owner's wish "the same slots in every NT preset" needs a later firmware.
- Kept open: `Source/UserSlots.h` is storage-neutral. A file on the card becomes a second place
  for the same records (file wins when valid, the preset JSON stays as a mirror). That needs a
  new minimum firmware, the newer official headers, new imports and a separate build; file I/O
  only inside `NT_callFileSystemCode`, triggered from the UI side.

## Data model

- A slot is `{ uint8_t count; int16_t v[64]; }`: the value of every parameter by position.
  Positions are stable because parameters are only appended. `count` is the parameter count of
  the build that saved the slot; 0 means empty.
- Capture everything, apply only the sound class. Table `isSound[pCount]` in `main.cpp`, one
  entry per parameter, size checked at compile time.
  - Recalled (23): Performance (LOOP, REPEAT, DRIFT, DUB DELAY, CHAOS, MIX, TONE, SPACE),
    Dub Delay (Feedback, Lowpass, Highpass, Delay division, Ping pong, Stereo width,
    Filter type, Resonance, Saturation), Reverb (Reverb decay, Damping, Wash), Rhythm (Density,
    Complexity, Seed).
  - Not recalled (20): Looper (state of the running take), Transport (tempo and sync belong to
    the patch), Routing (wiring), SOUND and Save to.
- Recall of a parameter the slot does not know (saved by an older build): its default. Every
  value is clamped to the current range. Init recalls the defaults of the sound parameters.
- Later steps: EVOLVE and Ducker amounts are sound; THROW and new CV inputs are not.

## Parameters (appended)

| Idx | Name | Unit | Range | Default |
|---|---|---|---|---|
| 41 | `SOUND` | `kNT_unitHasStrings` | 7 Init, 8-11 User 1-4 (0-6 reserved for the built-ins of step 6) | 7 |
| 42 | `Save to` | `kNT_unitConfirm` | 0 "-", 1-4 User 1-4 | 0 |

SOUND sits on the Performance page, Save to on a new page "Presets".

## Behaviour (all in `step()`, once per block)

- Save: armed only after "Save to" was seen at "-"; fires when a slot value has rested 0.25 s.
  Stores all values, sets "Save to" back to "-" and SOUND to the slot (through
  `NT_setParameterFromAudio`), starts a 0.5 s latch, shows "SAVED U2 - SAVE PRESET".
- Latch (0.5 s after construction, after `deserialise`, after a save): SOUND is only followed.
  So loading an NT preset never recalls a slot over the values it was saved with, and our own
  write to SOUND does not trigger a recall.
- Recall when SOUND changes outside the latch: at most 8 host calls per block, each parameter
  at most once. The engine's 20 ms smoothing makes it a short cross-fade; Ping pong got its own
  smoother (it was the only sound control switching hard inside the feedback loop). A change of
  the delay division glides in pitch like a tape echo.
- Why a target parameter instead of "long press saves into the selected slot": selecting a slot
  with SOUND recalls it and destroys the tweak that was to be saved.

## Preset JSON

`"dubUv": 1`, then one flat integer array `"dubU1"` .. `"dubU4"` per used slot. Only the JSON
patterns of the official examples are used. `deserialise` reads every array element (API 14
cannot skip a value), keeps at most 64, skips unknown members, clears slots that are absent.

## Imports added (must exist in firmware 1.19.0)

`NT_setParameterFromAudio`, `NT_algorithmIndex`, `NT_parameterOffset`, four `_NT_jsonStream`
methods and five `_NT_jsonParse` methods; pinned in `Build/audit_object.py`.
`Vendor/distingnt/serialisation.h` is the unmodified official v1.19.0 file (sha-pinned).

## Open, device only [A]

- Whether b9 loads at all on 1.19.0 (all imports resolved).
- How the NT asks for the confirmation, and whether a value set through nt_helper needs it.
- When a value written with `NT_setParameterFromAudio` becomes visible in `v[]`, and whether
  the NT display follows.
- Order of construct / parameter values / `deserialise` at preset load (latch length).
- Where our members sit in the saved preset file; behaviour with a CV-mapped parameter
  (captured value: base or modulated); two instances in one preset; behaviour while bypassed.
- Saving a preset on the device needs the owner's explicit yes, and a NEW test preset.

## Cost

Two parameters. SRAM structure 1,560 bytes (b8: 1,000). No DRAM, DTC or ITC. Object about
3.9 KB larger. `step()` adds two compares per block when idle.
