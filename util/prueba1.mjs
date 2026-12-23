// Prueba en el emulador: sumar, deshacer, tope, pasarse. Deja la cuenta a medias para probar el reinicio.
import { Kode, espera as real } from './mando.mjs'; import assert from 'node:assert';
const espera = (s) => real(s * 2.4); // el emulador va más lento que un Kode
const k = new Kode(); await k.abre(); const F = (n) => k.foto(`capturas/${n}.png`);
const cuenta = () => { const c = { c: 0, b: 0, v: 0, a: 0 }; const p = k.guardado().split(' '); for (const m of (p[9] || '').matchAll(/([cbva])[0-9a-z]{3}/g)) c[m[1]]++; return { tope: +p[1], ...c }; };
const es = (o, que) => { assert.deepEqual(cuenta(), o, que + ' -> ' + k.guardado()); console.log('bien:', que, JSON.stringify(o), 'vibraciones', k.vibra); };
await k.hasta(/al abrir/, 40); await espera(2); F('01-elegir-tope');
await k.toca(345, 230); await espera(0.6); await k.toca(65, 230); await espera(0.6); await k.toca(205, 395); await espera(1.5);
es({ tope: 4, c: 0, b: 0, v: 0, a: 0 }, 'tope elegido con + y -'); F('02-mesa-vacia');
await k.toca(70, 280); await espera(0.45); F('03-sirviendo-cerveza'); await espera(2); es({ tope: 4, c: 1, b: 0, v: 0, a: 0 }, 'cerveza por pantalla');
await k.toca(70, 280, 0.15); await real(0.15); await k.toca(70, 280, 0.15); await espera(2); es({ tope: 4, c: 2, b: 0, v: 0, a: 0 }, 'doble toque cuenta una');
await k.toca(70, 280); await espera(0.3); await k.pulsa('rojo'); await espera(1); es({ tope: 4, c: 2, b: 0, v: 0, a: 0 }, 'deshacer nada más sumar');
await k.pulsa('rojo'); await espera(0.6); F('09-deshacer'); await espera(1.2); es({ tope: 4, c: 1, b: 0, v: 0, a: 0 }, 'deshacer con el rojo');
await k.pulsa('rojo', 5); await espera(1); es({ tope: 4, c: 1, b: 0, v: 0, a: 0 }, 'rojo mantenido no deshace');
console.log('luces', [...new Set(k.leds)].join(' | ')); console.log(k.log.match(/\d+ cuadros\/s[^\r\n]*/g)); console.log('guardado:', k.guardado()); k.cierra();
