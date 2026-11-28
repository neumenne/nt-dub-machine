// Thin JavaScript wrapper around dist/nt_dub_machine.wasm (the unchanged plug-in plus the web
// host in src/nt_web_host.cpp). Used by the AudioWorklet (worklet.js), by the offline WAV
// render and by test/smoke.mjs. Synchronous on purpose: an AudioWorklet cannot await in its
// constructor, so it receives the wasm bytes or a compiled WebAssembly.Module from the page.

// _NT_controls bits used by the page (Vendor/distingnt/api.h).
export const Controls = {
  button1: 1 << 0,
  button2: 1 << 1,
  potButtonC: 1 << 5,
  encoderButtonL: 1 << 7,
};

export const SOUND_NAMES = ['Fog', 'Deep Water', 'Tape Echo', 'Cloud', 'Shimmer', 'Stutter', 'Clean', 'Init'];

export class DubCore {
  // module: WebAssembly.Module, or the .wasm bytes (ArrayBuffer / typed array).
  constructor(module, sampleRate, loopSeconds = 16) {
    if (!(module instanceof WebAssembly.Module)) module = new WebAssembly.Module(module);
    const instance = new WebAssembly.Instance(module, {});
    this.x = instance.exports;
    if (this.x._initialize) this.x._initialize(); // static constructors
    const n = this.x.dm_init(sampleRate | 0, loopSeconds | 0);
    if (n <= 0) throw new Error('dm_init failed: ' + n);
    this.sampleRate = sampleRate;
    this.ioFrames = this.x.dm_io_frames();
    this.params = [];
    for (let p = 0; p < n; ++p) {
      this.params.push({
        index: p,
        name: this.cstr(this.x.dm_param_name(p)),
        min: this.x.dm_param_min(p),
        max: this.x.dm_param_max(p),
        def: this.x.dm_param_def(p),
        unit: this.x.dm_param_unit(p),
      });
    }
    this.byName = {};
    for (const q of this.params) this.byName[q.name] = q.index;
  }
  cstr(ptr) {
    const bytes = new Uint8Array(this.x.memory.buffer, ptr);
    let end = 0;
    while (bytes[end]) ++end;
    let s = '';
    for (let i = 0; i < end; ++i) s += String.fromCharCode(bytes[i]);
    return s;
  }
  io(channel, frames) {
    return new Float32Array(this.x.memory.buffer, this.x.dm_io(channel), frames);
  }
  index(nameOrIndex) {
    if (typeof nameOrIndex === 'number') return nameOrIndex;
    const i = this.byName[nameOrIndex];
    if (i === undefined) throw new Error('unknown parameter ' + nameOrIndex);
    return i;
  }
  get(p) { return this.x.dm_get(this.index(p)); }
  set(p, value) { this.x.dm_set(this.index(p), Math.round(value)); }
  text(p, value) { return this.cstr(this.x.dm_param_text(this.index(p), value)); }
  values() {
    const v = new Int16Array(this.params.length);
    for (let p = 0; p < v.length; ++p) v[p] = this.x.dm_get(p);
    return v;
  }
  setValues(v) {
    for (let p = 0; p < v.length && p < this.params.length; ++p) this.x.dm_set(p, v[p]);
  }
  // The plug-in's customUi() (see dm_ui in src/nt_web_host.cpp).
  ui(controls, lastButtons = 0, enc0 = 0, enc1 = 0, pots = [0, 0, 0]) {
    this.x.dm_ui(controls, lastButtons, enc0, enc1, pots[0], pots[1], pots[2]);
  }
  // Left encoder press: reload the selected SOUND, as on the NT.
  reloadSound() {
    this.ui(Controls.encoderButtonL, 0);
    this.ui(0, Controls.encoderButtonL);
  }
  // MIX through the right encoder, so the plug-in shows MIX large on its display, as on the NT.
  setMixByEncoder(target) {
    const p = this.index('MIX');
    target = Math.max(0, Math.min(100, Math.round(target)));
    const step = target > 0 ? 1 : -1;
    this.x.dm_set(p, target - step);
    this.ui(0, 0, 0, step);
  }
  // Process volts: inL/inR -> outL/outR (Float32Arrays of equal length, any length). Steps of
  // up to dm_io_frames(); a length that is not a multiple of 4 is zero-padded inside.
  process(inL, inR, outL, outR) {
    for (let at = 0; at < inL.length; at += this.ioFrames)
      this.processBlock(inL, inR, outL, outR, at, Math.min(this.ioFrames, inL.length - at));
  }
  processBlock(inL, inR, outL, outR, offset, n) {
    const n4 = (n + 3) & ~3;
    const a = this.io(0, n4), b = this.io(1, n4);
    a.set(inL.subarray(offset, offset + n)); b.set(inR.subarray(offset, offset + n));
    if (n4 > n) { a.fill(0, n); b.fill(0, n); }
    this.x.dm_process(n4);
    outL.set(this.io(2, n), offset);
    outR.set(this.io(3, n), offset);
  }
  // The display: 256 x 64 bytes, 0..15 per pixel (a view into wasm memory: copy before posting).
  draw() {
    return new Uint8Array(this.x.memory.buffer, this.x.dm_draw(), 256 * 64);
  }
}
