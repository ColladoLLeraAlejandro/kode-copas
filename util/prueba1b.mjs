// Segunda parte, seguida de prueba1: vino, agua, tope y pasarse. Deja la cuenta a medias para probar el reinicio.
import { Kode, espera as real } from './mando.mjs'; import assert from 'node:assert';
const espera = (s) => real(s * 2.4); // el emulador va más lento que un Kode
const k = new Kode(); await k.abre(); const F = (n) => k.foto(`capturas/${n}.png`);
const cuenta = () => { const c = { c: 0, b: 0, v: 0, a: 0 }; const p = k.guardado().split(' '); for (const m of (p[9] || '').matchAll(/([cbva])[0-9a-z]{3}/g)) c[m[1]]++; return { tope: +p[1], ...c }; };
const es = (o, que) => { assert.deepEqual(cuenta(), o, que + ' -> ' + k.guardado()); console.log('bien:', que, JSON.stringify(o), 'vibraciones', k.vibra); };
await k.pulsa('der'); await espera(0.45); F('04-sirviendo-vino'); await espera(2); es({ tope: 4, c: 1, b: 0, v: 1, a: 0 }, 'vino por botón');
await k.toca(280, 470); await espera(0.7); F('05-agua'); await espera(2); es({ tope: 4, c: 1, b: 0, v: 1, a: 1 }, 'agua');
await k.toca(110, 470); await espera(1.5); es({ tope: 4, c: 1, b: 0, v: 1, a: 0 }, 'deshacer por pantalla (el agua)');
await k.pulsa('arriba'); await espera(2.2); F('06-queda-una'); es({ tope: 4, c: 1, b: 1, v: 1, a: 0 }, 'cubata por botón; queda una');
await k.toca(341, 280); await espera(2.6); F('07-tope'); es({ tope: 4, c: 1, b: 1, v: 2, a: 0 }, 'llega al tope');
await k.toca(205, 280); await espera(1.7); F('08-saltan-los-plomos'); await espera(3); F('10-pasado'); es({ tope: 4, c: 1, b: 2, v: 2, a: 0 }, 'se pasa');
console.log('luces', [...new Set(k.leds)].join(' | ')); console.log(k.log.match(/\d+ cuadros\/s[^\r\n]*/g)); console.log('guardado:', k.guardado()); k.cierra();
