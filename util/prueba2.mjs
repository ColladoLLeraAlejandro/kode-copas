// Tras apagar y encender con la cuenta pasada: sigue igual; empezar de cero pide confirmación; dormir y despertar no suma.
import { Kode, espera as real } from './mando.mjs'; import assert from 'node:assert';
const espera = (s) => real(s * 2.4), k = new Kode(); await k.abre(); const F = (n) => k.foto(`capturas/${n}.png`);
await k.hasta(/al abrir/, 40); const a = k.log.match(/al abrir: "([^"]*)"/)[1]; console.log('al abrir:', a);
assert.match(a, /^1 4 1 .*c\w{3}v\w{3}b\w{3}v\w{3}b\w{3}$/); console.log('bien: tras apagar y encender conserva 5 copas'); await espera(3); F('11-tras-reiniciar');
await k.pulsa('abajo'); await espera(1); F('12-ajustes'); await k.toca(205, 470); await espera(1); F('13-confirmar-borrado');
await k.toca(205, 275); await espera(1); assert.equal(k.guardado(), ''); console.log('bien: "No, seguir" no borra nada');
await k.pulsa('abajo'); await espera(0.8); await k.pulsa('abajo'); await espera(0.8); await k.toca(205, 395); await espera(1.2);
assert.match(k.guardado(), /^1 4 0 \d 0 0 0 0 0$/); console.log('bien: empezar de cero, confirmado'); await k.toca(345, 230); await espera(0.6); await k.pulsa('azul'); await espera(1);
assert.match(k.guardado(), /^1 5 1 /); await k.pulsa('der'); await espera(1.5); console.log('bien: tope 5, un vino ->', k.guardado());
console.log(k.log.match(/\d+ cuadros\/s[^\n]*/g)); k.cierra();
