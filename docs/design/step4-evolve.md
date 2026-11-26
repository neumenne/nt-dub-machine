# Step 4 design: EVOLVE (build b11)

Design by the `dsp-architect` agent, 2026-11-26, condensed. Owner decisions of the same day:
EVOLVE changes the sound only (not the looper); default rate 8 bars.

## Concept

A slow hand on the knobs. Every few bars the sound drifts somewhere new, never with a jump.
Targets: TONE with some resonance (leaning dark), Feedback against SPACE (opposite directions,
so the density stays constant), Drift, Stereo width. Never moved: delay time / division (pitch
"zip"), Saturation, Reverb decay, Damping, MIX, Wash, looper and rhythm.

## Modulator (`Source/Evolve.h/.cpp`, `dub::Evolver`)

- Four curves A-D, random points in [-1, 1] joined by smoothstep (3t^2 - 2t^3): no overshoot,
  so the bounds follow from the end points. Each new point is 0.5 to 1.5 away from the last
  (direction flipped to stay inside). Own xorshift32 per curve, seeded `seed*0x9E3779B1 + i`;
  RhythmEngine is untouched.
- Segments are counted in bars on the engine's 1/16 grid: a downbeat is a tick with
  (ticks - 1) % 16 == 0. Between downbeats the position advances by n / (4 * beatSamples) per
  block. A segment lasts R bars (R taken when it starts, so a rate change applies at the next
  point); curve i starts staggered by i*R/4 bars.
- Holds while the transport does not run (Run off, waiting for an external clock); continues on
  clock loss and Freeze. Reset (ticks back to 0): reseed, every curve starts a new segment from
  its current value (no jump).
- Depth d = EVOLVE / 100, smoothed per block (300 ms), snaps to exactly 0.

## Mapping (x = curve value, f = Feedback knob)

| Curve | Target | Effective value |
|---|---|---|
| A | TONE | tone + d*x*(x < 0 ? 0.30 : 0.15), clamp [-1, 1] |
| A | Resonance | resonance - 0.20*d*x, clamp [0, 1] |
| B | Feedback | f >= 1: f (hold untouched). Else down f - 0.08*d*max(-x,0)*clamp((1-f)*20,0,1), up min(f + 0.08*d*max(x,0), max(f, 0.95)) |
| B | SPACE | space * (1 - 0.35*d*x), clamp [0, 1] |
| C | Drift | drift * (1 + 0.6*d*x), clamp [0, 1] |
| D | Width | width * (1 + 0.3*d*x), clamp [0, 1.5] |

SPACE, Drift and Width are multiplied: a knob at 0 stays exactly 0 (no reverb wake-up, no wobble,
mono stays mono). The Wash headroom law runs on the effective feedback, so feedback + wash never
exceeds what the knob alone allows. Each target has its own on/off switch.

## Integration

`Engine::prepare()` builds the effective values `fx` once per block; they equal the knobs exactly
when the depth is 0. Every reader of tone, resonance, feedback, space, drift and width uses `fx`.
While only EVOLVE moves the filter, `delay.configure()` runs at most every 4th block.

## Parameters (appended)

| Idx | Name | Range | Default |
|---|---|---|---|
| 42 | `EVOLVE` | 0-100 % | 0 (off) |
| 43 | `Evolve rate` | 4 / 8 / 16 / 32 / 64 bars | 8 bars |
| 44-48 | `Evolve tone`, `Evolve feedback`, `Evolve space`, `Evolve drift`, `Evolve width` | Off/On | On |

EVOLVE on the Performance page, the rest on a new page "Evolve". No dedicated CV input (the NT
can map a CV to EVOLVE; to be checked on the device). Display: "EVO" right of the version line
while the depth is above 0, brightness following curve A.

## Cost (estimate)

About 0.1-0.2 % CPU, about 150 bytes SRAM, no DRAM. No new imports.
