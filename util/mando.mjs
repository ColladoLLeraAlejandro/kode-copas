// Maneja el Kode del emulador por su conexión web. Uso: import { Kode } from './mando.mjs'
import { writeFileSync, unlinkSync } from 'node:fs'; import { execFileSync } from 'node:child_process';
const W = 410, H = 502, B = { azul: 1, rojo: 2, izq: 4, der: 8, arriba: 16, abajo: 32 };
export const espera = (s) => new Promise((r) => setTimeout(r, s * 1000));
export class Kode {
  constructor(puerto = 8765) { this.p = puerto; this.px = new Uint16Array(W * H); this.log = ''; this.vibra = 0; this.leds = []; this.rect = 0; this.panel = null; }
  abre() { return new Promise((ok, mal) => { const ws = this.ws = new WebSocket(`ws://127.0.0.1:${this.p}/ws`); ws.binaryType = 'arraybuffer'; ws.onopen = ok; ws.onerror = () => mal(new Error('sin conexión'));
    ws.onmessage = (m) => { if (typeof m.data === 'string') { const j = JSON.parse(m.data); if (j.console) this.log += "\n" + j.console; if (j.state) this.estado = j.state; return; }
      const b = m.data, dv = new DataView(b); let i = 0;
      while (i + 7 <= b.byteLength) { const t = dv.getUint8(i + 2), n = dv.getUint32(i + 3, true), o = i + 7; i = o + n;
        if (t === 0x10) { this.rect++; const x = dv.getUint16(o, true), y = dv.getUint16(o + 2, true), w = dv.getUint16(o + 4, true), h = dv.getUint16(o + 6, true); const s = new Uint16Array(b.slice(o + 8, o + 8 + w * h * 2)); for (let r = 0; r < h; r++) this.px.set(s.subarray(r * w, r * w + w), (y + r) * W + x); }
        else if (t === 0x11) this.panel = [dv.getUint8(o), dv.getUint8(o + 1)]; else if (t === 0x20) this.leds.push([0, 1, 2].map((k) => dv.getUint8(o + k)).join(',')); else if (t === 0x21) this.vibra++; } }; }); }
  manda(t, p) { const o = new Uint8Array(7 + p.length); o.set([0x4b, 0x44, t]); new DataView(o.buffer).setUint32(3, p.length, true); o.set(p, 7); this.ws.send(o); }
  dedo(a, x, y) { const p = new Uint8Array(5), d = new DataView(p.buffer); p[0] = a; d.setUint16(1, x, true); d.setUint16(3, y, true); this.manda(0x80, p); }
  async toca(x, y, s = 0.4) { this.dedo(1, x, y); await espera(s); this.dedo(0, x, y); }
  async pulsa(n, s = 0.4) { this.manda(0x81, new Uint8Array([B[n]])); await espera(s); this.manda(0x81, new Uint8Array([0])); }
  /* Mantiene el dedo o el botón hasta que la app lo note: el emulador va más lento si el Mac está ocupado. */
  async _hasta(baja, sube, re, s) { const v = () => (this.log.match(re) || []).length, a = v(), f = Date.now() + s * 1000; baja(); while (v() <= a && Date.now() < f) await espera(0.05); sube(); if (v() <= a) throw new Error('no llegó ' + re); await espera(0.6); }
  tocaHasta(x, y, re, s = 40) { return this._hasta(() => this.dedo(1, x, y), () => this.dedo(0, x, y), re, s); }
  pulsaHasta(n, re, s = 40) { return this._hasta(() => this.manda(0x81, new Uint8Array([B[n]])), () => this.manda(0x81, new Uint8Array([0])), re, s); }
  async hasta(re, s = 60) { const f = Date.now() + s * 1000; while (Date.now() < f) { if (re.test(this.log)) return true; await espera(0.2); } throw new Error('no llegó ' + re + '\n' + this.log.slice(-1500)); }
  guardado() { const g = [...this.log.matchAll(/guardado: ([^\r\n]*)/g)].pop(); return g ? g[1].trim() : ''; }
  foto(ruta) { const o = Buffer.alloc(W * H * 3); for (let i = 0; i < W * H; i++) { const c = this.px[i]; o[i * 3] = (c >> 11) * 255 / 31; o[i * 3 + 1] = ((c >> 5) & 63) * 255 / 63; o[i * 3 + 2] = (c & 31) * 255 / 31; }
    const t = ruta + '.ppm'; writeFileSync(t, Buffer.concat([Buffer.from(`P6 ${W} ${H} 255\n`), o])); execFileSync('ffmpeg', ['-v', 'error', '-y', '-i', t, ruta]); unlinkSync(t); }
  cierra() { this.ws.close(); }
}
