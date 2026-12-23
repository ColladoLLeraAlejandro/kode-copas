// La pantalla se duerme sola a los 45 s y el toque que la despierta no suma.
import { Kode, espera } from './mando.mjs'; import assert from 'node:assert';
const k = new Kode(); await k.abre(); await k.hasta(/al abrir/, 40); await espera(3); await k.pulsa('azul'); await espera(3); await k.pulsa('izq'); await espera(4); const g = k.guardado(); console.log('panel', k.panel, g);
const f = Date.now(); while (k.panel?.[0] && Date.now() - f < 240000) await espera(1);
console.log('dormida a los', (Date.now() - f) / 1000, 's reales', k.panel); assert.equal(k.panel[0], 0);
await k.toca(70, 280); await espera(4); assert.equal(k.panel[0], 1); assert.equal(k.guardado(), g); console.log('bien: despierta sin sumar');
await k.toca(70, 280); await espera(4); assert.notEqual(k.guardado(), g); console.log('bien: el siguiente toque sí suma', k.guardado()); k.cierra();
