// AudioWorklet processor: runs the plug-in (dist/nt_dub_machine.wasm via dsp-core.js) on the
// audio thread. Used live by the page and inside an OfflineAudioContext for the WAV render.
//
// processorOptions:
//   wasm         the .wasm bytes (ArrayBuffer) or a compiled WebAssembly.Module
//   loopSeconds  NT specification "Loop seconds" (default 16)
//   values       optional Int16Array/array of all parameter values to start from
//   initialSound optional SOUND to select 0.6 s after the start (the plug-in ignores SOUND
//                changes for its first 0.5 s, like a preset load on the NT)
//   live         true: post display frames (~30/s) and accept recording
//
// Messages from the page: {type:'set', name, value}, {type:'mix', value}, {type:'reload'},
// {type:'snapshot'}, {type:'record', on}. Messages to the page: {type:'ready', params},
// {type:'frame', pixels, values}, {type:'snapshot', values}, {type:'audio', left, right},
// {type:'recorded'} (recording finished),
// {type:'error', message}.
import { DubCore } from './dsp-core.js';

const VOLTS = 5; // 1.0 full scale = 5 V at the plug-in's input and output
const WATCH = ['SOUND', 'EVOLVE', 'TONE', 'Feedback', 'SPACE', 'MIX', 'Freeze', 'THROW', 'GRAIN'];
const RECORD_CHUNK = 8192;

class DubMachineProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const o = (options && options.processorOptions) || {};
    this.live = !!o.live;
    this.alive = true;
    try {
      this.dsp = new DubCore(o.wasm, sampleRate, o.loopSeconds || 16);
    } catch (e) {
      this.dsp = null;
      this.port.postMessage({ type: 'error', message: String(e && e.message || e) });
      return;
    }
    if (o.values) this.dsp.setValues(o.values);
    this.initialSound = typeof o.initialSound === 'number' ? o.initialSound : -1;
    this.frames = 0;
    this.drawPeriod = Math.round(sampleRate / 30);
    this.drawCount = 0;
    this.inL = new Float32Array(128);
    this.inR = new Float32Array(128);
    this.outL = new Float32Array(128);
    this.outR = new Float32Array(128);
    this.watch = WATCH.map((n) => this.dsp.index(n));
    this.recording = false;
    this.recL = new Float32Array(RECORD_CHUNK);
    this.recR = new Float32Array(RECORD_CHUNK);
    this.recFill = 0;
    this.port.onmessage = (ev) => this.onMessage(ev.data);
    this.port.postMessage({
      type: 'ready',
      params: this.dsp.params,
      soundNames: Array.from({ length: 8 }, (_, i) => this.dsp.text('SOUND', i)),
      watch: WATCH,
    });
  }
  onMessage(m) {
    const d = this.dsp;
    if (!d) return;
    switch (m.type) {
      case 'set': d.set(m.name, m.value); break;
      case 'mix': d.setMixByEncoder(m.value); break;
      case 'reload': d.reloadSound(); break;
      case 'snapshot': this.port.postMessage({ type: 'snapshot', values: d.values() }); break;
      case 'record':
        if (!m.on && this.recording) this.flushRecording();
        this.recording = !!m.on;
        this.recFill = 0;
        if (!m.on) this.port.postMessage({ type: 'recorded' }); // after the last 'audio' chunk
        break;
      case 'stop': this.alive = false; break;
    }
  }
  flushRecording() {
    if (!this.recFill) return;
    this.port.postMessage({ type: 'audio', left: this.recL.slice(0, this.recFill), right: this.recR.slice(0, this.recFill) });
    this.recFill = 0;
  }
  process(inputs, outputs) {
    const out = outputs[0];
    if (!this.dsp || !out || !out.length) return this.alive;
    const n = out[0].length;
    if (this.inL.length !== n) {
      this.inL = new Float32Array(n); this.inR = new Float32Array(n);
      this.outL = new Float32Array(n); this.outR = new Float32Array(n);
    }
    const input = inputs[0] || [];
    const a = input[0], b = input[1] || input[0];
    for (let i = 0; i < n; ++i) {
      this.inL[i] = a ? a[i] * VOLTS : 0;
      this.inR[i] = b ? b[i] * VOLTS : 0;
    }
    this.dsp.process(this.inL, this.inR, this.outL, this.outR);
    const l = out[0], r = out[1] || out[0];
    for (let i = 0; i < n; ++i) {
      l[i] = this.outL[i] / VOLTS;
      if (r !== l) r[i] = this.outR[i] / VOLTS;
    }
    this.frames += n;
    if (this.initialSound >= 0 && this.frames > sampleRate * 0.6) {
      this.dsp.set('SOUND', this.initialSound);
      this.initialSound = -1;
    }
    if (this.live) {
      if (this.recording) {
        for (let i = 0; i < n; ++i) {
          this.recL[this.recFill] = l[i];
          this.recR[this.recFill] = r[i];
          if (++this.recFill === RECORD_CHUNK) this.flushRecording();
        }
      }
      this.drawCount += n;
      if (this.drawCount >= this.drawPeriod) {
        this.drawCount -= this.drawPeriod;
        const pixels = this.dsp.draw().slice();
        const values = this.watch.map((p) => this.dsp.get(p));
        this.port.postMessage({ type: 'frame', pixels, values }, [pixels.buffer]);
      }
    }
    return this.alive;
  }
}

registerProcessor('nt-dub-machine', DubMachineProcessor);
