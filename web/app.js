// NT Dub Machine Lab: page logic. The sound comes from worklet.js, which runs the plug-in's own
// code (dist/nt_dub_machine.wasm). The page only sets the plug-in's parameters, the way the NT
// does, and shows the plug-in's own 256 x 64 display.
import { demoChord, DEMO_BPM } from './chord.js';

const $ = (id) => document.getElementById(id);
const SAMPLE_RATE = 48000; // the NT's rate; browsers resample to the output device
const WASM_URL = 'dist/nt_dub_machine.wasm';
const SOUND_NAMES = ['Fog', 'Deep Water', 'Tape Echo', 'Cloud', 'Shimmer', 'Stutter', 'Clean', 'Init'];
const FIRST_SOUND = 0; // Fog, the main sound
// Knob -> plug-in parameter. Ranges are replaced by the plug-in's table once it is running.
const KNOBS = [
  { label: 'EVOLVE', param: 'EVOLVE', min: 0, max: 100, def: 0 },
  { label: 'TONE', param: 'TONE', min: -100, max: 100, def: 0, bipolar: true },
  { label: 'FEEDBACK', param: 'Feedback', min: 0, max: 110, def: 55 },
  { label: 'SPACE', param: 'SPACE', min: 0, max: 100, def: 0 },
  { label: 'MIX', param: 'MIX', min: 0, max: 100, def: 50 },
];

let ctx = null, node = null, wasmBytes = null, startPromise = null;
let latchUntil = 0;          // ctx time before which the plug-in only follows SOUND
let watch = [];              // parameter names in each frame's values array
let values = {};             // latest values of the watched parameters
let sourceBuffer = null, sourceIsDemo = true;
let player = null;           // the playing AudioBufferSourceNode
let playerGain = null;       // its GainNode (for click-free starts, stops and tempo changes)
let playStart = 0, playOffset = 0; // ctx time and buffer offset at which player started
let bpm = DEMO_BPM;          // tempo of the plug-in's internal clock (and of the demo chord)
let recording = null;        // {left: [], right: []} while recording
let throwHeld = false;
let paramNames = [];         // the plug-in's parameter table, by index (from 'ready')

// ---------- display ----------
const screen = $('screen');
const g = screen.getContext('2d');
const image = g.createImageData(256, 64);
const palette = Array.from({ length: 16 }, (_, l) => {
  const t = l / 15;
  return [Math.round(30 * t), Math.round(225 * Math.pow(t, 0.9)), Math.round(230 * Math.pow(t, 0.9))];
});
function showPixels(pixels) {
  const d = image.data;
  for (let i = 0, j = 0; i < pixels.length; ++i, j += 4) {
    const c = palette[pixels[i] & 15];
    d[j] = c[0]; d[j + 1] = c[1]; d[j + 2] = c[2]; d[j + 3] = 255;
  }
  g.putImageData(image, 0, 0);
}
function idleScreen() {
  g.fillStyle = '#000';
  g.fillRect(0, 0, 256, 64);
  g.fillStyle = `rgb(${palette[9].join(',')})`;
  g.font = '8px monospace';
  g.textAlign = 'center';
  g.fillText('PRESS PLAY', 128, 36);
}
idleScreen();

// ---------- knobs ----------
const knobs = {};
function makeKnob(spec) {
  const el = document.createElement('div');
  el.className = 'knob';
  el.tabIndex = 0;
  el.setAttribute('role', 'slider');
  el.setAttribute('aria-label', spec.label);
  el.innerHTML = `
    <svg viewBox="0 0 72 72" aria-hidden="true">
      <path class="track" d="" fill="none" stroke-width="4" stroke-linecap="round"/>
      <path class="arc" d="" fill="none" stroke-width="4" stroke-linecap="round"/>
      <circle class="cap" cx="36" cy="36" r="22" stroke-width="1.5"/>
      <line class="pointer" x1="36" y1="36" x2="36" y2="18" stroke-width="3" stroke-linecap="round"/>
    </svg>
    <span class="name">${spec.label}</span>
    <span class="value"></span>`;
  const k = { spec, el, value: spec.def, dragging: false };
  const polar = (a, r) => [36 + r * Math.sin(a), 36 - r * Math.cos(a)];
  const arcPath = (a0, a1, r) => {
    const [x0, y0] = polar(a0, r), [x1, y1] = polar(a1, r);
    const large = Math.abs(a1 - a0) > Math.PI ? 1 : 0, sweep = a1 > a0 ? 1 : 0;
    return `M${x0.toFixed(2)} ${y0.toFixed(2)} A${r} ${r} 0 ${large} ${sweep} ${x1.toFixed(2)} ${y1.toFixed(2)}`;
  };
  const A = (135 * Math.PI) / 180;
  el.querySelector('.track').setAttribute('d', arcPath(-A, A, 31));
  k.render = () => {
    const { min, max } = spec;
    const t = (k.value - min) / (max - min);
    const a = -A + 2 * A * t;
    const from = spec.bipolar ? 0 : -A;
    el.querySelector('.arc').setAttribute('d', Math.abs(a - from) < 0.01 ? '' : arcPath(Math.min(from, a), Math.max(from, a), 31));
    const [x, y] = polar(a, 18);
    const p = el.querySelector('.pointer');
    p.setAttribute('x2', x.toFixed(2)); p.setAttribute('y2', y.toFixed(2));
    const text = (spec.bipolar && k.value > 0 ? '+' : '') + k.value + (spec.bipolar ? '' : ' %');
    el.querySelector('.value').textContent = text;
    el.setAttribute('aria-valuemin', min); el.setAttribute('aria-valuemax', max);
    el.setAttribute('aria-valuenow', k.value); el.setAttribute('aria-valuetext', text);
  };
  k.set = (v, send = true) => {
    v = Math.max(spec.min, Math.min(spec.max, Math.round(v)));
    if (v === k.value) return;
    k.value = v;
    k.render();
    if (send) sendKnob(spec, v);
  };
  let startY = 0, startValue = 0;
  el.addEventListener('pointerdown', (e) => {
    el.setPointerCapture(e.pointerId);
    el.focus();
    k.dragging = true;
    startY = e.clientY; startValue = k.value;
    ensureAudio();
  });
  el.addEventListener('pointermove', (e) => {
    if (!k.dragging) return;
    const range = spec.max - spec.min;
    const pixels = e.shiftKey ? 600 : 160; // full range in pixels (Shift: fine)
    k.set(startValue + ((startY - e.clientY) / pixels) * range);
  });
  const end = () => { k.dragging = false; };
  el.addEventListener('pointerup', end);
  el.addEventListener('pointercancel', end);
  el.addEventListener('dblclick', () => k.set(spec.def));
  el.addEventListener('wheel', (e) => {
    e.preventDefault();
    k.set(k.value + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 1 : 2));
  }, { passive: false });
  el.addEventListener('keydown', (e) => {
    const step = e.shiftKey ? 10 : 1;
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') k.set(k.value + step);
    else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') k.set(k.value - step);
    else if (e.key === 'Home') k.set(spec.min);
    else if (e.key === 'End') k.set(spec.max);
    else return;
    e.preventDefault();
    e.stopPropagation();
  });
  k.render();
  knobs[spec.param] = k;
  return el;
}
KNOBS.forEach((s) => $('knobs').appendChild(makeKnob(s)));

function post(msg) { if (node) node.port.postMessage(msg); }
function sendKnob(spec, v) {
  if (!node) return;
  if (spec.param === 'MIX') post({ type: 'mix', value: v }); // via the right encoder: MIX shows large
  else post({ type: 'set', name: spec.param, value: v });
}

// ---------- SOUND ----------
const soundButtons = SOUND_NAMES.map((name, i) => {
  const b = document.createElement('button');
  b.textContent = name;
  b.setAttribute('aria-pressed', 'false');
  b.addEventListener('click', () => chooseSound(i));
  $('sounds').appendChild(b);
  return b;
});
function markSound(i) {
  soundButtons.forEach((b, k) => b.setAttribute('aria-pressed', String(k === i)));
}
async function chooseSound(i) {
  await ensureAudio();
  const wait = latchUntil - ctx.currentTime;
  const send = () => {
    // Pressing the selected sound again reloads it (the NT's left encoder press).
    if (values.SOUND === i) post({ type: 'reload' });
    else post({ type: 'set', name: 'SOUND', value: i });
  };
  if (wait > 0) setTimeout(send, wait * 1000 + 50); else send();
  markSound(i);
}

// ---------- FREEZE / THROW ----------
function setThrow(on) {
  if (on === throwHeld) return;
  throwHeld = on;
  $('throw').setAttribute('aria-pressed', String(on));
  ensureAudio().then(() => post({ type: 'set', name: 'THROW', value: on ? 1 : 0 }));
}
function toggleFreeze() {
  ensureAudio().then(() => {
    const on = values.Freeze ? 0 : 1;
    post({ type: 'set', name: 'Freeze', value: on });
    values.Freeze = on;
    $('freeze').setAttribute('aria-pressed', String(!!on));
  });
}
const tb = $('throw');
tb.addEventListener('pointerdown', (e) => { tb.setPointerCapture(e.pointerId); setThrow(true); });
['pointerup', 'pointercancel', 'lostpointercapture'].forEach((t) => tb.addEventListener(t, () => setThrow(false)));
tb.addEventListener('keydown', (e) => { if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); setThrow(true); } });
tb.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); setThrow(false); } });
$('freeze').addEventListener('click', toggleFreeze);

// ---------- audio ----------
function status(text) { $('status').textContent = text; }
async function loadWasm() {
  if (!wasmBytes) {
    const r = await fetch(WASM_URL);
    if (!r.ok) throw new Error(`${WASM_URL}: HTTP ${r.status}`);
    wasmBytes = await r.arrayBuffer();
  }
  return wasmBytes;
}
function ensureAudio() {
  if (!startPromise) startPromise = startAudio().catch((e) => {
    status('Audio could not start: ' + e.message);
    startPromise = null;
    throw e;
  });
  return startPromise;
}
async function startAudio() {
  try {
    ctx = new AudioContext({ sampleRate: SAMPLE_RATE, latencyHint: 'interactive' });
  } catch (e) {
    ctx = new AudioContext(); // the plug-in also runs at other rates
  }
  const bytes = await loadWasm();
  await ctx.audioWorklet.addModule('worklet.js');
  node = new AudioWorkletNode(ctx, 'nt-dub-machine', {
    numberOfInputs: 1,
    numberOfOutputs: 1,
    outputChannelCount: [2],
    channelCount: 2,
    channelCountMode: 'explicit',
    channelInterpretation: 'speakers',
    processorOptions: { wasm: bytes.slice(0), loopSeconds: 16, live: true, initialSound: FIRST_SOUND },
  });
  await new Promise((resolve, reject) => {
    node.port.onmessage = (ev) => {
      const m = ev.data;
      if (m.type === 'ready') {
        watch = m.watch;
        paramNames = m.params.map((p) => p.name);
        for (const p of m.params) {
          const k = knobs[p.name];
          if (k) { k.spec.min = p.min; k.spec.max = p.max; k.spec.def = p.def; k.render(); }
        }
        node.port.onmessage = onWorkletMessage;
        resolve();
      } else if (m.type === 'error') reject(new Error(m.message));
    };
  });
  post({ type: 'set', name: 'BPM', value: bpm }); // the tempo chosen before audio started
  node.connect(ctx.destination);
  if (ctx.state !== 'running') await ctx.resume();
  latchUntil = ctx.currentTime + 0.75;
  markSound(FIRST_SOUND);
  status(`Running at ${ctx.sampleRate} Hz`);
}
function onWorkletMessage(ev) {
  const m = ev.data;
  if (m.type === 'frame') {
    showPixels(m.pixels);
    watch.forEach((name, i) => { values[name] = m.values[i]; });
    for (const name in knobs) {
      const k = knobs[name];
      if (!k.dragging && values[name] !== undefined && values[name] !== k.value) { k.value = values[name]; k.render(); }
    }
    if (ctx.currentTime > latchUntil) markSound(values.SOUND);
    $('freeze').setAttribute('aria-pressed', String(!!values.Freeze));
  } else if (m.type === 'audio' && recording) {
    recording.left.push(m.left); recording.right.push(m.right);
  } else if (m.type === 'recorded' && recording) {
    const r = recording;
    recording = null;
    saveWav(join(r.left), join(r.right), ctx.sampleRate, 'nt-dub-machine-recording.wav');
    status('Recording saved');
  } else if (m.type === 'snapshot' && snapshotWaiter) {
    snapshotWaiter(m.values);
    snapshotWaiter = null;
  }
}
let snapshotWaiter = null;
function snapshot() {
  return new Promise((resolve) => { snapshotWaiter = resolve; post({ type: 'snapshot' }); });
}

// ---------- source ----------
function demoLabel() { return `Demo chord (Cm9 stabs, ${bpm} BPM)`; }
function demoBuffer(rate) {
  const [l, r] = demoChord(rate, 4, bpm);
  const b = new AudioBuffer({ numberOfChannels: 2, length: l.length, sampleRate: rate });
  b.copyToChannel(l, 0); b.copyToChannel(r, 1);
  return b;
}
function currentBuffer() {
  if (!sourceBuffer || sourceBuffer.sampleRate !== ctx.sampleRate) {
    sourceBuffer = demoBuffer(ctx.sampleRate);
    sourceIsDemo = true;
  }
  return sourceBuffer;
}
// The input goes source -> gain -> plug-in. Short gain ramps keep starts, stops and the demo's
// tempo changes free of clicks.
function startPlayer(offset = 0, fade = 0) {
  const g = new GainNode(ctx, { gain: fade ? 0 : 1 });
  const src = new AudioBufferSourceNode(ctx, { buffer: currentBuffer(), loop: $('loop').checked });
  src.connect(g);
  g.connect(node);
  const t = ctx.currentTime;
  if (fade) { g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(1, t + fade); }
  src.onended = () => {
    if (player !== src) return;
    player = null; playerGain = null;
    $('play').textContent = 'Play';
  };
  src.start(t, offset);
  player = src; playerGain = g; playStart = t; playOffset = offset;
  $('play').textContent = 'Stop';
}
function fadeOut(src, g, fade) {
  src.onended = null;
  const t = ctx.currentTime;
  g.gain.cancelScheduledValues(t);
  g.gain.setValueAtTime(g.gain.value, t);
  g.gain.linearRampToValueAtTime(0, t + fade);
  try { src.stop(t + fade + 0.01); } catch (e) {}
  setTimeout(() => { try { src.disconnect(); g.disconnect(); } catch (e) {} }, (fade + 0.2) * 1000);
}
function stopPlayer() {
  if (player) { fadeOut(player, playerGain, 0.015); player = null; playerGain = null; }
  $('play').textContent = 'Play';
}
async function togglePlay() {
  await ensureAudio();
  if (ctx.state !== 'running') await ctx.resume();
  if (player) { stopPlayer(); return; }
  startPlayer(0);
}
$('play').addEventListener('click', togglePlay);
$('loop').addEventListener('change', () => { if (player) player.loop = $('loop').checked; });

async function loadFile(file) {
  if (!file) return;
  try {
    await ensureAudio();
    status('Decoding ' + file.name + '…');
    const data = await file.arrayBuffer();
    const buffer = await ctx.decodeAudioData(data);
    stopPlayer();
    sourceBuffer = buffer;
    sourceIsDemo = false;
    $('sourceName').textContent = `${file.name} (${buffer.duration.toFixed(1)} s)`;
    status('Loaded. Press Play.');
  } catch (e) {
    status('Could not read this file: ' + (e.message || e));
  }
}
$('file').addEventListener('change', (e) => loadFile(e.target.files[0]));
$('demo').addEventListener('click', async () => {
  await ensureAudio();
  stopPlayer();
  sourceBuffer = demoBuffer(ctx.sampleRate);
  sourceIsDemo = true;
  $('sourceName').textContent = demoLabel();
});

// ---------- BPM ----------
// Sets the plug-in's BPM (internal clock), so DUB DELAY, EVOLVE and LOOP follow the tempo. With
// the demo chord the chord is rebuilt at the new tempo and cross-faded in at the same place in
// the bar; with your own audio only the plug-in's tempo changes.
const DEMO_FADE = 0.06; // seconds
const bpmRange = $('bpmRange'), bpmField = $('bpm');
let regenTimer = 0;
function showBpm(field = document.activeElement !== bpmField) {
  bpmRange.value = bpm;
  if (field) bpmField.value = bpm; // not while someone is typing in the field
  bpmRange.setAttribute('aria-valuetext', `${bpm} BPM`);
}
function setBpm(v) {
  v = Math.round(Number(v));
  if (!Number.isFinite(v)) { showBpm(); return; }
  v = Math.max(40, Math.min(240, v));
  if (v === bpm) { showBpm(); return; }
  bpm = v;
  showBpm();
  post({ type: 'set', name: 'BPM', value: bpm });
  if (sourceIsDemo) {
    $('sourceName').textContent = demoLabel();
    clearTimeout(regenTimer);
    regenTimer = setTimeout(rebuildDemo, 150); // wait until the slider rests
  }
}
function rebuildDemo() {
  if (!sourceIsDemo) return;
  if (!ctx) { sourceBuffer = null; return; } // built at the new tempo on Play
  const old = sourceBuffer;
  const fresh = demoBuffer(ctx.sampleRate);
  if (player && old) {
    const pos = playOffset + (ctx.currentTime - playStart);
    const frac = player.loop ? (pos % old.duration) / old.duration : Math.min(pos / old.duration, 0.999);
    const oldSrc = player, oldGain = playerGain;
    sourceBuffer = fresh;
    startPlayer(frac * fresh.duration, DEMO_FADE);
    fadeOut(oldSrc, oldGain, DEMO_FADE);
  } else {
    sourceBuffer = fresh;
  }
}
bpmRange.addEventListener('input', () => setBpm(bpmRange.value));
function commitField() { setBpm(bpmField.value); showBpm(true); }
bpmField.addEventListener('change', commitField);
bpmField.addEventListener('keydown', (e) => { if (e.key === 'Enter') { e.preventDefault(); commitField(); bpmField.select(); } });
bpmField.addEventListener('blur', () => showBpm(true));
// Tap tempo: the average of the last taps; a pause of more than 2 s starts over.
let taps = [];
function tap() {
  const now = performance.now();
  if (taps.length && now - taps[taps.length - 1] > 2000) taps = [];
  taps.push(now);
  if (taps.length > 6) taps.shift();
  if (taps.length >= 2) setBpm(60000 / ((taps[taps.length - 1] - taps[0]) / (taps.length - 1)));
  const b = $('tap');
  b.classList.add('hit');
  setTimeout(() => b.classList.remove('hit'), 90);
}
$('tap').addEventListener('pointerdown', (e) => { if (e.button === 0) tap(); });
$('tap').addEventListener('keydown', (e) => {
  if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); tap(); }
});
showBpm();
document.addEventListener('dragover', (e) => { e.preventDefault(); document.body.classList.add('dragging'); });
document.addEventListener('dragleave', (e) => { if (!e.relatedTarget) document.body.classList.remove('dragging'); });
document.addEventListener('drop', (e) => {
  e.preventDefault();
  document.body.classList.remove('dragging');
  loadFile(e.dataTransfer.files[0]);
});

// ---------- WAV ----------
function join(chunks) {
  const n = chunks.reduce((s, c) => s + c.length, 0);
  const out = new Float32Array(n);
  let at = 0;
  for (const c of chunks) { out.set(c, at); at += c.length; }
  return out;
}
function encodeWav(left, right, rate) {
  const n = left.length, bytes = 44 + n * 4;
  const v = new DataView(new ArrayBuffer(bytes));
  const str = (o, s) => { for (let i = 0; i < s.length; ++i) v.setUint8(o + i, s.charCodeAt(i)); };
  str(0, 'RIFF'); v.setUint32(4, bytes - 8, true); str(8, 'WAVE');
  str(12, 'fmt '); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, 2, true);
  v.setUint32(24, rate, true); v.setUint32(28, rate * 4, true); v.setUint16(32, 4, true); v.setUint16(34, 16, true);
  str(36, 'data'); v.setUint32(40, n * 4, true);
  for (let i = 0, o = 44; i < n; ++i, o += 4) {
    v.setInt16(o, Math.max(-1, Math.min(1, left[i])) * 32767, true);
    v.setInt16(o + 2, Math.max(-1, Math.min(1, right[i])) * 32767, true);
  }
  return new Blob([v.buffer], { type: 'audio/wav' });
}
function saveWav(left, right, rate, name) {
  const url = URL.createObjectURL(encodeWav(left, right, rate));
  const a = document.createElement('a');
  a.href = url; a.download = name;
  document.body.appendChild(a); a.click(); a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 10000);
}
$('record').addEventListener('click', async () => {
  await ensureAudio();
  const b = $('record');
  if (!recording) {
    recording = { left: [], right: [] };
    post({ type: 'record', on: true });
    b.setAttribute('aria-pressed', 'true'); b.textContent = 'Stop recording';
    status('Recording what you hear…');
  } else {
    post({ type: 'record', on: false }); // the worklet answers 'recorded' after the last chunk
    b.setAttribute('aria-pressed', 'false'); b.textContent = 'Record';
  }
});
// Offline render: a fresh copy of the plug-in with the current settings, the current input
// (looped for 32 s, or the file once plus a 12 s tail), as fast as the computer allows.
$('render').addEventListener('click', async () => {
  const b = $('render');
  try {
    await ensureAudio();
    b.disabled = true;
    status('Rendering…');
    const v = Int16Array.from(await snapshot());
    // A render starts clean: no freeze, no throw, no pending loop actions.
    const off = ['Freeze', 'THROW', 'Record arm', 'Clear', 'Reset'];
    const names = paramNames;
    off.forEach((n) => { const i = names.indexOf(n); if (i >= 0) v[i] = 0; });
    const rate = SAMPLE_RATE;
    const input = sourceIsDemo || !sourceBuffer ? demoBuffer(rate) : sourceBuffer;
    const loop = $('loop').checked || sourceIsDemo;
    const seconds = loop ? 32 : Math.min(180, input.duration + 12);
    const offline = new OfflineAudioContext({ numberOfChannels: 2, length: Math.round(seconds * rate), sampleRate: rate });
    await offline.audioWorklet.addModule('worklet.js');
    const n = new AudioWorkletNode(offline, 'nt-dub-machine', {
      numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2],
      channelCount: 2, channelCountMode: 'explicit',
      processorOptions: { wasm: (await loadWasm()).slice(0), loopSeconds: 16, values: v, live: false },
    });
    const src = new AudioBufferSourceNode(offline, { buffer: input, loop });
    src.connect(n); n.connect(offline.destination);
    src.start();
    const out = await offline.startRendering();
    const sound = SOUND_NAMES[v[names.indexOf('SOUND')]] || 'render';
    saveWav(out.getChannelData(0), out.getChannelData(1), rate, `nt-dub-machine-${sound.toLowerCase().replace(/\s+/g, '-')}.wav`);
    status(`Rendered ${seconds.toFixed(0)} s`);
  } catch (e) {
    status('Render failed: ' + (e.message || e));
  } finally {
    b.disabled = false;
  }
});

// ---------- keys ----------
document.addEventListener('keydown', (e) => {
  if (e.target instanceof HTMLInputElement || e.metaKey || e.ctrlKey || e.altKey) return;
  if (e.target.closest && e.target.closest('button') && (e.key === ' ' || e.key === 'Enter')) return;
  if (e.key === ' ') { e.preventDefault(); togglePlay(); }
  else if ((e.key === 't' || e.key === 'T') && !e.repeat) setThrow(true);
  else if ((e.key === 'f' || e.key === 'F') && !e.repeat) toggleFreeze();
  else if (e.key >= '1' && e.key <= '8') chooseSound(Number(e.key) - 1);
});
document.addEventListener('keyup', (e) => { if (e.key === 't' || e.key === 'T') setThrow(false); });
window.addEventListener('blur', () => setThrow(false));
