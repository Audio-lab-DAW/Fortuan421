// for: task API-41 (7 Dec 2026)
// Writes every effect knob's [min, max, default] from index.html's FXDEF as JSON (for api_fx_extremes.cpp), the way
// make_fx_defaults.js reads FXDEF (the page in Playwright).   node tools/native-lab/api_fx_ranges.js OUT.json
const path = require('path'), fs = require('fs');
const { chromium } = require('playwright');
(async () => {
  const root = path.resolve(__dirname, '../..');
  const b = await chromium.launch(); const pg = await b.newPage();
  await pg.addInitScript(require(path.join(root, 'tools/test-songs/alsong.js')).initScript());
  await pg.goto('file://' + path.join(root, 'index.html'));
  await pg.waitForFunction(() => window.AudioLab && window.AudioLab.run, null, { timeout: 60000 });
  await pg.waitForTimeout(1500);
  const d = await pg.evaluate(c => window.AudioLab.run(c), `(()=>{const o={};for(const k of Object.keys(FXDEF).sort()){const r={};
    for(const [kk,v] of Object.entries((FXDEF[k]&&FXDEF[k].p)||{}))if(Array.isArray(v)&&[0,1,2].every(i=>typeof v[i]==='number'&&isFinite(v[i])))r[kk]=[v[0],v[1],v[2]];
    if(Object.keys(r).length)o[k]=r}return o})()`);
  await b.close();
  fs.writeFileSync(process.argv[2] || '/tmp/api_fx_ranges.json', JSON.stringify(d));
  console.log('api_fx_ranges:', Object.keys(d).length, 'devices');
})().catch(e => { console.error(e); process.exit(1); });
