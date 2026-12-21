// Task NUI stage 2 (T5): writes native/model/params.json, the effect knob table of the native song model's parameter
// registry (native/model/params.h): {"fx": {type: {"name", "p": {key: [min, max, default, unit, log]}}}}.
// FXDEF is built in index.html by one object literal plus a few later additions (FXDEF.x={...}, FXDEF['x']={...},
// Object.assign(FXDEF,{...})). Each literal is cut out and evaluated on its own in an empty sandbox (no browser);
// an addition that needs other page code is reported and left out.
//   node tools/native-lab/model_params_dump.js [index.html] [native/model/params.json]
'use strict';
const fs = require('fs'), path = require('path'), vm = require('vm');
const root = path.resolve(__dirname, '../..');
const src = fs.readFileSync(process.argv[2] || path.join(root, 'index.html'), 'utf8');
// the balanced {...} starting at src[i] === '{'
function literal(i) {
  let depth = 0, q = null;
  for (let j = i; j < src.length; j++) {
    const c = src[j];
    if (q) { if (c === '\\') j++; else if (c === q) q = null; continue; }
    if (c === "'" || c === '"' || c === '`') q = c;
    else if (c === '{') depth++;
    else if (c === '}' && --depth === 0) return src.slice(i, j + 1);
  }
  throw new Error('unbalanced literal at ' + i);
}
const ctx = vm.createContext({});
const at = src.indexOf('const FXDEF={');
if (at < 0) throw new Error('FXDEF not found');
ctx.FXDEF = vm.runInContext('(' + literal(src.indexOf('{', at)) + ')', ctx, { timeout: 2000 });
const skipped = [];
for (const m of src.matchAll(/FXDEF(?:\.(\w+)|\[\s*['"](\w+)['"]\s*\])\s*=(?!=)\s*\{|Object\.assign\(FXDEF,\s*\{/g)) {
  const i = m.index + m[0].length - 1;
  try {
    const v = vm.runInContext('(' + literal(i) + ')', ctx, { timeout: 2000 });
    if (m[1] || m[2]) ctx.FXDEF[m[1] || m[2]] = v; else Object.assign(ctx.FXDEF, v);
  } catch (e) { skipped.push((m[1] || m[2] || 'Object.assign') + ': ' + String(e.message).slice(0, 60)); }
}
const fx = {};
for (const type of Object.keys(ctx.FXDEF).sort()) {
  const d = ctx.FXDEF[type] || {}, p = {};
  for (const [k, v] of Object.entries(d.p || {}))
    if (Array.isArray(v) && [0, 1, 2].every(n => typeof v[n] === 'number' && isFinite(v[n]))) p[k] = [v[0], v[1], v[2], typeof v[3] === 'string' ? v[3] : '', v[4] ? 1 : 0];
  fx[type] = { name: typeof d.name === 'string' ? d.name : type, p };
}
const out = process.argv[3] || path.join(root, 'native/model/params.json');
fs.writeFileSync(out, JSON.stringify({ note: 'made by tools/native-lab/model_params_dump.js from index.html FXDEF; do not edit', fx }) + '\n');
console.log('model_params_dump:', Object.keys(fx).length, 'effects,', Object.values(fx).reduce((a, d) => a + Object.keys(d.p).length, 0), 'knobs ->', path.relative(root, out));
if (skipped.length) console.log('left out (needs page code):', skipped.join('; '));
