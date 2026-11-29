# NT Dub Machine

**One simple chord in, an evolving dub chord out.**

NT Dub Machine is a dub-techno effect plug-in for the Expert Sleepers **disting NT**
(firmware 1.19.0 or later, plug-in API 14). It combines a tape looper, a dub delay with
filters, saturation and hold, a dark plate reverb, slow "EVOLVE" modulation, grains made from
the echoes, THROW and a ducker, with its own full-screen display and hands-on controls.

![NT Dub Machine on the disting NT](docs/screens/fog_x8.png)

- Version 1.0 · MIT license · GUID `NDb1`
- CPU on the NT at 48 kHz: about 19 % without reverb, up to 32 % with reverb and grains
- Memory: about 8.5 MB DRAM with the default 16 s of loop memory

Full manual: [docs/MANUAL.md](docs/MANUAL.md) (German: [docs/HANDBUCH.md](docs/HANDBUCH.md)).

- Try it in your browser: https://neumenne.com/ntdubmachine/lab/
- More: https://neumenne.com/ntdubmachine/

The browser demo **NT Dub Machine Lab** runs the same DSP code as WebAssembly; its source is in
[web/](web/) (build and run instructions in [web/README.md](web/README.md)).

---

## Download

- **Free:** [NT Gallery](https://nt-gallery.nosuch.dev/plugin/nt-dub-machine) (also in nt_helper) or the
  [GitHub Release](https://github.com/neumenne/nt-dub-machine/releases/tag/v1.0.0)
- **Support:** [Ko-fi – give what you want](https://ko-fi.com/s/fad9d80a41) (plug-in, PDF manual and screenshots in one
  package)

---

## Installation

- **NT Gallery:** install "NT Dub Machine" from the gallery in nt_helper.
- **nt_helper:** open the plug-in manager and install `NT_Dub_Machine.o` from the release.
- **Manually:** copy `NT_Dub_Machine.o` to `/programs/plug-ins/` on the disting NT's microSD card
  (replace any older copy; do not keep two). Rescan or restart the NT.

Then add **NT Dub Machine** to a slot. The NT asks for **Loop seconds** (8–32, default 16): the
loop memory. Check under `Misc > Plug-ins > View info…` that it reports API 14.

---

## Inputs & outputs

| Routing parameter | Default | Purpose |
|---|---|---|
| Input L / Input R | inputs 1 / 2 | audio in (your chord) |
| Output L / Output R | outputs 13 / 14 | audio out (Output mode: add or replace) |
| Clock | input 3 | external clock (with Clock source = External CV) |
| Reset CV | input 4 | back to the start of the bar |
| Throw CV | none | gate above 1 V = THROW |
| Duck CV | none | gate above 1 V (e.g. a kick) = ducker dips echoes and reverb |
| Freeze CV | none | gate above 1 V = freeze while high |

Gates switch on above 1 V and off below 0.2 V. Any parameter can also be mapped to a CV, MIDI
or i2c source with the NT's own mapping (EVOLVE on a slow LFO works well).

---

## Controls

While the NT Dub Machine screen is shown:

| Control | Function |
|---|---|
| Left encoder, turn | **SOUND** – choose one of the eight sounds |
| Left encoder, press | reload the selected sound |
| Right encoder, turn | **MIX** (1 % per detent; shown large while turning) |
| Left pot | **TONE** – dark ↔ bright |
| Centre pot | **FEEDBACK** – 0 to 110 % (above 100 % the echoes hold) |
| Right pot | **SPACE** – reverb |
| Centre pot, press | **EVOLVE** off → slow → fast → off |
| Button 1, hold | **THROW** |
| Button 2 | **FREEZE** on/off |

Pots pick up without jumps (soft takeover). The right encoder press and buttons 3 and 4 stay with
the NT, so its menus remain reachable.

---

## Presets (SOUND)

| Sound | Character |
|---|---|
| Fog | dark, endless – the main sound |
| Deep Water | wandering band-pass echo |
| Tape Echo | warm, wobbly, saturated, narrow |
| Cloud | pad with a long reverb and a grain cloud (Mist) |
| Shimmer | airy, with a sheen one octave up (Shine) |
| Stutter | rhythmic, chopped in time (Pulse), also without a loop |
| Clean | simple, clear echo |
| Init | the plug-in defaults |

A sound sets 39 sound parameters at once and leaves the loop, transport, routing, THROW and Seed
alone. Sound changes cross-fade; a change of echo length switches heads instead of gliding. Loading
an NT preset never triggers a sound recall, so saved values stay as they are.

---

## Parameters

| Page | Parameter | Range | Default |
|---|---|---|---|
| Performance | LOOP | 1/16, 1/8, 1/4, 1/2, 1 bar, 2 bars, 4 bars | 1 bar |
| | REPEAT | 0–100 % | 20 % |
| | DRIFT | 0–100 % | 15 % |
| | DUB DELAY | 0–100 % | 30 % |
| | CHAOS | 0–100 % | 10 % |
| | MIX | 0–100 % | 50 % |
| | TONE | −100 … +100 % | 0 |
| | SPACE | 0–100 % | 0 % |
| | EVOLVE | 0–100 % | 0 % |
| | SOUND | Fog … Init | Init |
| | THROW | Off / On | Off |
| | GRAIN | 0–100 % | 0 % |
| Looper | Record arm | Off / On | Off |
| | Freeze | Off / On | Off |
| | Reverse | Off / On | Off |
| | Overdub | Off / On | Off |
| | Speed | 25–200 % | 100 % |
| | Clear | Off / On | Off |
| Transport | BPM | 40–240 | 120 |
| | Clock source | Internal / External CV | Internal |
| | Clock PPQN | 1 / 4 / 24 | 4 |
| | Run | Off / On | On |
| | Reset | Off / On | Off |
| Dub Delay | Feedback | 0–110 % | 55 % |
| | Lowpass | 200–16000 Hz | 4500 Hz |
| | Highpass | 10–2000 Hz | 100 Hz |
| | Delay division | 1/16, 1/8T, 1/16D, 1/8, 1/8D, 1/4, 1/4D, 1/2, 1/2D, 1 bar | 1/8 dotted |
| | Ping pong | Off / On | On |
| | Stereo width | 0–150 % | 100 % |
| | Filter type | Soft, LP, BP, HP | Soft |
| | Resonance | 0–100 % | 0 % |
| | Saturation | 0–100 % | 0 % |
| Reverb | Reverb decay | 0–100 % | 40 % |
| | Damping | 0–100 % | 60 % |
| | Wash | 0–100 % | 0 % |
| Grain | Grain mode | Mist, Shine, Pulse | Mist |
| | Grain pitch | −12, −7, −5, 0, +5, +7, +12 semitones | 0 |
| | Grain size | 0–100 % | 50 % |
| | Grain spray | 0–100 % | 30 % |
| | Grain density | 0–100 % | 50 % |
| | Grain reverse | 0–100 % | 0 % |
| | Grain feed | 0–100 % | 0 % |
| Evolve | Evolve rate | 4, 8, 16, 32, 64 bars | 8 bars |
| | Evolve tone / feedback / space / drift / width / grains | Off / On | On |
| Duck | Duck depth | 0–100 % | 100 % |
| | Duck release | 80–300 ms | 80 ms |
| Rhythm | Density | Quarter, Eighth, Sixteenth | Eighth |
| | Complexity | 0–3 | 2 |
| | Seed | 1–32767 | 1 |
| Routing | Input L / R, Output L / R, Output mode, Clock, Reset CV, Throw CV, Duck CV, Freeze CV | buses | see above |

Every parameter is explained in the [manual](docs/MANUAL.md).

---

## Building from source

- Compiler: Arm GNU Toolchain (`arm-none-eabi-g++`), flags in `Build/Makefile`
  (`-std=c++11 -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb -Os -fPIC`).
- Build: `make -C Build CROSS=/path/to/arm-none-eabi-`
- Check the object: `python3 Build/audit_object.py /path/to/arm-none-eabi-`
- Host tests (clang, ASan/UBSan, soak runs): `sh Tests/run.sh`

---

## License

NT Dub Machine is released under the [MIT License](LICENSE).
It uses the disting NT plug-in API header, © Expert Sleepers Ltd, MIT License
([Vendor/LICENSE.distingNT_API](Vendor/LICENSE.distingNT_API)).
NT Dub Machine is an independent project and is not made or endorsed by Expert Sleepers.
