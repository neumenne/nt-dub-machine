// Smoke test of the browser build (node, no browser needed):
//   node web/test/smoke.mjs            (after sh web/build.sh)
// Loads dist/nt_dub_machine.wasm through dsp-core.js, plays the demo chord through SOUND Fog
// (with GRAIN turned up) and Shimmer (grains on by the sound), and checks that the output is
// finite, not silent and within +-5 V, that the SOUND recall really wrote the sound's values
// (NT_setParameterFromAudio path), that FREEZE / THROW / the encoder reload work, and that
// draw() puts pixels on the 256 x 64 screen. Optional: SMOKE_PGM=<dir> writes the screens as
// .pgm images.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { DubCore, SOUND_NAMES } from '../dsp-core.js';
import { demoChord } from '../chord.js';

const here = dirname(fileURLToPath(import.meta.url));
const wasm = readFileSync(join(here, '..', 'dist', 'nt_dub_machine.wasm'));
const SR = 48000, VOLTS = 5;
let failures = 0;
const check = (ok, what) => {
  console.log((ok ? 'PASS ' : 'FAIL ') + what);
  if (!ok) ++failures;
};

const dsp = new DubCore(wasm, SR, 16);
console.log(`parameters: ${dsp.params.length}, sample rate: ${dsp.x.dm_sample_rate()}, DRAM ${dsp.x.dm_dram_bytes(16)} bytes`);
check(dsp.params.length === 64, 'parameter table has 64 entries');
check(dsp.get('SOUND') === 7 && dsp.text('SOUND', 0) === 'Fog' && dsp.text('Delay division', 4) === '1/8 dotted',
  'defaults and parameter texts');

const [chordL, chordR] = demoChord(SR, 4);
let pos = 0;
const block = 128;
const inL = new Float32Array(block), inR = new Float32Array(block);
const outL = new Float32Array(block), outR = new Float32Array(block);
function run(seconds, withChord, stats) {
  const blocks = Math.round(seconds * SR / block);
  for (let b = 0; b < blocks; ++b) {
    for (let i = 0; i < block; ++i) {
      inL[i] = withChord ? chordL[pos] * VOLTS : 0;
      inR[i] = withChord ? chordR[pos] * VOLTS : 0;
      pos = (pos + 1) % chordL.length;
    }
    dsp.process(inL, inR, outL, outR);
    if (stats) for (let i = 0; i < block; ++i) {
      for (const y of [outL[i], outR[i]]) {
        if (!Number.isFinite(y)) stats.nonFinite++;
        stats.peak = Math.max(stats.peak, Math.abs(y));
        stats.sum += y * y;
        stats.n++;
      }
    }
  }
}
const newStats = () => ({ nonFinite: 0, peak: 0, sum: 0, n: 0 });
function screenPixels(name) {
  const s = dsp.draw();
  let lit = 0;
  for (const p of s) lit += p > 0;
  if (process.env.SMOKE_PGM) {
    mkdirSync(process.env.SMOKE_PGM, { recursive: true });
    const header = Buffer.from(`P5\n256 64\n15\n`);
    writeFileSync(join(process.env.SMOKE_PGM, name + '.pgm'), Buffer.concat([header, Buffer.from(s)]));
  }
  return lit;
}
function soundTest(sound, extra) {
  dsp.set('SOUND', sound);
  run(0.4, true); // the plug-in waits 150 ms of rest, then writes 8 values per block
  const name = SOUND_NAMES[sound];
  // Fog: Feedback 70, Lowpass 4500; Shimmer: Feedback 65, GRAIN 45, Grain mode Shine
  const expected = { 0: { Feedback: 70, TONE: -35, SPACE: 45 }, 4: { Feedback: 65, GRAIN: 45, 'Grain mode': 1 } }[sound];
  check(Object.keys(expected).every((k) => dsp.get(k) === expected[k]),
    `${name}: SOUND recall wrote the sound's values (${Object.keys(expected).map((k) => k + '=' + dsp.get(k)).join(', ')})`);
  if (extra) extra();
  const st = newStats();
  run(4, true, st);
  const rms = Math.sqrt(st.sum / st.n);
  console.log(`  ${name}: peak ${st.peak.toFixed(3)} V, rms ${rms.toFixed(3)} V, GRAIN ${dsp.get('GRAIN')}`);
  check(st.nonFinite === 0, `${name}: output finite`);
  check(rms > 0.05, `${name}: output not silent`);
  check(st.peak <= 5.0001, `${name}: output within +-5 V`);
  const lit = screenPixels(name.replace(' ', '_'));
  console.log(`  ${name}: ${lit} lit pixels`);
  check(lit > 200, `${name}: draw() lights pixels`);
}

// The first 0.5 s the plug-in only follows SOUND (a loading NT preset is never overwritten).
run(0.6, false);
soundTest(0, () => dsp.set('GRAIN', 60));
soundTest(4);

// Tail without input: decays, stays finite.
{
  const st = newStats();
  run(3, false, st);
  check(st.nonFinite === 0 && st.peak <= 5.0001, 'tail after the chord stops: finite and within +-5 V');
}
// FREEZE and THROW as the page sets them, then the plug-in's own controls (customUi).
dsp.set('Freeze', 1);
run(1, true);
check(screenPixels('freeze') > 200, 'FREEZE: screen still drawn');
dsp.set('Freeze', 0);
dsp.set('THROW', 1);
{
  const st = newStats();
  run(1, true, st);
  check(st.nonFinite === 0 && st.peak <= 5.0001, 'THROW: finite and within +-5 V');
}
dsp.set('THROW', 0);
dsp.set('Feedback', 20);
dsp.reloadSound();
run(0.2, true);
check(dsp.get('Feedback') === 65, 'left encoder press (customUi) reloads Shimmer');
dsp.setMixByEncoder(77);
run(0.05, true);
check(dsp.get('MIX') === 77, 'MIX by encoder (customUi) lands on 77');
screenPixels('mix');

console.log(failures ? `${failures} FAILED` : 'all smoke tests passed');
process.exit(failures ? 1 : 0);
