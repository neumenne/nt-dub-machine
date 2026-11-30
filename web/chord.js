// Built-in demo input: soft minor-ninth stabs, the kind of dry chord the plug-in is made for.
// Four bars at any tempo (8 s at the default 120 BPM), loops seamlessly. Returns [left, right]
// Float32Arrays in -1..1 (the page maps 1.0 to 5 V at the plug-in input).

const BPM = 120; // default tempo
const midi = (n) => 440 * Math.pow(2, (n - 69) / 12);
// Cm9, Cm9, Fm9, Abmaj9 (voicings around C3..D4)
const CHORDS = [
  [48, 51, 55, 58, 62],
  [48, 51, 55, 58, 62],
  [53, 56, 60, 63, 67],
  [44, 48, 51, 55, 58],
];
// Stabs on 16th steps: the off-beats, with a pushed one in bars 2 and 4.
const PATTERN = [
  [2, 6, 10, 14],
  [2, 6, 11, 14],
  [2, 6, 10, 14],
  [2, 7, 10, 13],
];

function polyBlep(t, dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1; }
  if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
  return 0;
}

export function demoChord(sampleRate, bars = 4, bpm = BPM) {
  bpm = Math.max(40, Math.min(240, Number(bpm) || BPM));
  const step = (60 / bpm) / 4; // one 16th note in seconds
  const length = Math.round(bars * 16 * step * sampleRate);
  const L = new Float32Array(length), R = new Float32Array(length);
  const stabLen = 0.45;
  const voice = (start, freq, pan, detune) => {
    const n = Math.min(length, Math.round(stabLen * sampleRate));
    const gl = Math.cos(pan * Math.PI / 2), gr = Math.sin(pan * Math.PI / 2);
    let p1 = (freq * 0.0137) % 1, p2 = (freq * 0.0291) % 1, lp1 = 0, lp2 = 0; // fixed phases: repeatable
    const f1 = freq * (1 + detune), f2 = freq * (1 - detune);
    for (let i = 0; i < n; ++i) {
      const t = i / sampleRate;
      const dt1 = f1 / sampleRate, dt2 = f2 / sampleRate;
      let s = (2 * p1 - 1 - polyBlep(p1, dt1)) + (2 * p2 - 1 - polyBlep(p2, dt2));
      p1 += dt1; if (p1 >= 1) p1 -= 1;
      p2 += dt2; if (p2 >= 1) p2 -= 1;
      // Filter envelope: opens to ~2.4 kHz, closes to ~500 Hz.
      const cutoff = 500 + 1900 * Math.exp(-t / 0.07);
      const g = 1 - Math.exp(-2 * Math.PI * cutoff / sampleRate);
      lp1 += g * (s - lp1);
      lp2 += g * (lp1 - lp2);
      const amp = Math.min(1, t / 0.004) * Math.exp(-t / 0.13) * (t > stabLen - 0.03 ? (stabLen - t) / 0.03 : 1);
      const y = lp2 * amp;
      const j = (start + i) % length; // wraps: the loop is seamless
      L[j] += y * gl;
      R[j] += y * gr;
    }
  };
  for (let bar = 0; bar < bars; ++bar) {
    const chord = CHORDS[bar % CHORDS.length];
    for (const s16 of PATTERN[bar % PATTERN.length]) {
      const start = Math.round((bar * 16 + s16) * step * sampleRate);
      chord.forEach((note, k) => voice(start, midi(note), 0.3 + 0.4 * (k / (chord.length - 1)), 0.003 + 0.001 * k));
    }
  }
  let peak = 0;
  for (let i = 0; i < length; ++i) peak = Math.max(peak, Math.abs(L[i]), Math.abs(R[i]));
  const gain = peak > 0 ? 0.5 / peak : 0; // peak at half scale (2.5 V at the plug-in)
  for (let i = 0; i < length; ++i) { L[i] *= gain; R[i] *= gain; }
  return [L, R];
}

export const DEMO_BPM = BPM;
