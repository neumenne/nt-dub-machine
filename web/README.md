# NT Dub Machine Lab (browser demo)

A single web page that runs the **unchanged** NT Dub Machine plug-in code in the browser:
`Source/Plugin.cpp` (the unity build with `main.cpp` and all DSP) is compiled to WebAssembly
together with a small stand-in for the disting NT firmware, and runs in an AudioWorklet.

Page: demo chord (Cm9 stabs, 120 BPM) or your own audio file, Play / Loop, the eight SOUNDs
(Fog, Deep Water, Tape Echo, Cloud, Shimmer, Stutter, Clean, Init), knobs EVOLVE / TONE /
FEEDBACK / SPACE / MIX, buttons FREEZE / THROW, the plug-in's own 256 x 64 display, live
recording and offline WAV render, and a download link for the plug-in.

## Files

| Path | Purpose |
|---|---|
| `src/nt_web_host.cpp` | NT firmware stand-in (parameters, buses, drawing) + exported `dm_*` functions; includes `../../Source/Plugin.cpp` |
| `src/nt_globals.c` | `NT_globals`, set at start-up to the page's sample rate |
| `src/nt_web_font.h` | small bitmap fonts for the display (imitations of the NT fonts) |
| `build.sh` | builds `dist/nt_dub_machine.wasm` |
| `dist/nt_dub_machine.wasm` | build output (standalone wasm, no imports, ~64 KB) — commit this |
| `dsp-core.js` | JS wrapper around the wasm (used by the worklet, the WAV render and the test) |
| `worklet.js` | AudioWorklet processor |
| `chord.js` | the built-in demo chord |
| `index.html`, `app.js`, `style.css` | the page |
| `test/smoke.mjs` | node smoke test |

`obj/` holds build intermediates and is ignored by git.

## Build

```sh
export EMSDK_PYTHON=$(~/.local/bin/uv python find 3.12)   # emsdk needs Python >= 3.10
. ~/emsdk/emsdk_env.sh
sh web/build.sh
```

## Test

```sh
~/emsdk/node/*/bin/node web/test/smoke.mjs
```

Plays the demo chord through Fog (with GRAIN 60) and Shimmer and checks: SOUND recall writes
the sound's values, output finite / not silent / within ±5 V, tail, FREEZE, THROW, encoder
reload and MIX through `customUi()`, and that `draw()` lights pixels. `SMOKE_PGM=<dir>` also
writes the screens as `.pgm` images.

## Run locally

The page must be served over HTTP (AudioWorklet and `fetch` do not work from `file://`):

```sh
python3 -m http.server 8000          # from the repo root
# open http://localhost:8000/web/
```

Serving from the repo root keeps the plug-in download link working (see below). Serving from
`web/` also works, except for that link.

## Plug-in download link

`index.html` links to the v1.0.0 release asset
(`https://github.com/neumenne/nt-dub-machine/releases/download/v1.0.0/NT_Dub_Machine.o`). The
link only works for visitors once the repository (and so its releases) is public.

## Publishing

The demo is hosted at https://neumenne.com/ntdubmachine/lab/ (no GitHub Pages). After a rebuild
of `web/`, the files in the website's `ntdubmachine/lab/` folder must be replaced as well.

## How the web host behaves (assumptions about the NT firmware)

- Sample rate: the page asks for a 48 kHz AudioContext (the browser resamples to the device).
  `NT_globals` is defined in `src/nt_globals.c` without `const` so it can be set once at start;
  its layout matches `_NT_globals` on wasm32.
- `step()` gets 32 frames per call (`maxFramesPerStep` = 32; the NT typically uses 24).
- Buses: 64 buses, cleared before every `step()`; input on buses 1/2, output read from 13/14
  (the default routing). Audio is 1.0 full scale = 5 V both ways.
- `NT_setParameterFromAudio` / `NT_setParameterFromUi` write the clamped value into `v[]` at
  once. `NT_parameterOffset()` is 0, `NT_algorithmIndex()` is 0.
- The screen is cleared before every `draw()`; text `y` is the baseline; shapes and text
  overwrite pixels. Fonts are imitations of the NT's tiny / normal / large fonts.
- The page starts with SOUND Fog, set 0.6 s after start (the plug-in ignores SOUND changes for
  its first 0.5 s, like a preset load). Pressing the selected sound again reloads it through the
  plug-in's own `customUi()` (left encoder press); MIX goes through the right encoder, so the
  display shows MIX large, as on the NT. TONE, FEEDBACK, SPACE, EVOLVE, FREEZE and THROW set the
  parameters directly.
- WAV render: a fresh copy of the plug-in in an OfflineAudioContext with all current parameter
  values (FREEZE, THROW, Record arm, Clear and Reset off), 32 s for a looped input, otherwise the
  file once plus 12 s.
