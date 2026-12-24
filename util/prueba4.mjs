// Reposo: a mano, bloqueo de bolsillo, despertar, y solo. Uso: node util/prueba4.mjs [puerto] [cable|bateria] [auto]
import { Kode, espera } from './mando.mjs'; import assert from 'node:assert';
const [puerto = 8765, corriente = 'bateria', auto] = process.argv.slice(2); const k = new Kode(+puerto); await k.abre();
const n = () => { const p = k.guardado().split(' '); return (p[9] || '').length / 4; };
const F = (x) => k.foto(`sim/salida/r-${puerto}-${x}.png`), veces = (re) => (k.log.match(re) || []).length;
const otra = async (re, f, s = 90) => { const a = veces(re); await f(); const fin = Date.now() + s * 1000; while (veces(re) <= a) { if (Date.now() > fin) throw new Error('no llegó ' + re + '\n' + k.log.slice(-1500)); await espera(0.1); } };
const bien = (q) => console.log('bien:', q);
try {
  k.manda(0x83, new Uint8Array([80, corriente === 'cable' ? 1 : 0])); await espera(6);
  if (!k.guardado()) { await k.tocaHasta(205, 395, /guardado/g); await espera(3); }
  const n0 = n(); await k.tocaHasta(70, 280, /guardado/g); assert.equal(n(), n0 + 1); await espera(5);
  await k.pulsaHasta('azul', /a dormir/g); { const f = Date.now() + 60000; while (!/reposo de radio/.test(k.log) && Date.now() < f) await espera(0.2); } await espera(3); F('dormida'); assert.equal(n(), n0 + 1); bien('azul mantenido duerme y no suma agua');
  for (const b of ['izq', 'arriba', 'der', 'abajo', 'rojo']) { await k.pulsa(b, 2); await espera(1); } await k.toca(70, 280, 2); await k.toca(205, 280, 2); await espera(4);
  assert.equal(n(), n0 + 1); assert.equal(veces(/a la vista/g), 0); bien('en el bolsillo: cinco botones y dos toques, nada');
  const t = Date.now(); await k.pulsaHasta('azul', /a la vista/g); console.log('en verse, ms reales de emulador:', Date.now() - t); await espera(2.5); F('vista');
  await k.pulsa('izq', 1.5); await k.toca(70, 280, 1.5); await espera(1); assert.equal(n(), n0 + 1); bien('con un azul se ve la cuenta y no apunta');
  while (veces(/a dormir/g) < 2) await espera(0.2); bien('sin segundo azul vuelve a dormir'); await espera(8);
  await k.pulsaHasta('azul', /a la vista/g); await espera(1); await k.pulsaHasta('azul', /despierta/g); await espera(3); assert.equal(n(), n0 + 1);
  await k.tocaHasta(341, 280, /guardado/g); assert.equal(n(), n0 + 2); bien('dos azules y el siguiente toque suma'); await espera(2); F('activa');
  if (auto) { const t1 = Date.now(); await otra(/a dormir/g, async () => { await espera(55); F('aviso'); }, 240); bien('sola, a los ' + Math.round((Date.now() - t1) / 1000) + ' s reales'); }
} finally { console.log((k.log.match(/(reposo de|sleep_part|rest:)[^\r\n]*/g) || []).join('\n')); console.log('guardado:', k.guardado()); k.cierra(); }
