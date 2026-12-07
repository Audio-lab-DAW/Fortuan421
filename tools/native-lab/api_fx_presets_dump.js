// for: task API-47 (7 Dec 2026)
// Writes every effect preset of the page's preset menus (FXPRE after fxLib: {type: {key: [name, settings]}}) as JSON for
// api_fx_presets_check.cpp.   node tools/native-lab/api_fx_presets_dump.js OUT.json
const path = require('path'), fs = require('fs');
const { chromium } = require('playwright');
(async () => {
  const root = path.resolve(__dirname, '../..');
  const b = await chromium.launch(); const pg = await b.newPage();
  await pg.addInitScript(require(path.join(root, 'tools/test-songs/alsong.js')).initScript());
  await pg.goto('file://' + path.join(root, 'index.html'));
  await pg.waitForFunction(() => window.AudioLab && window.AudioLab.run, null, { timeout: 60000 });
  await pg.waitForTimeout(1500);
  const d = await pg.evaluate(c => window.AudioLab.run(c), `(()=>{const o={};for(const t of Object.keys(FXPRE).sort()){if(!FXDEF[t])continue;o[t]={};
    for(const [k,v] of Object.entries(FXPRE[t]))if(Array.isArray(v)&&v[1]&&typeof v[1]==='object')o[t][k]=[String(v[0]),JSON.parse(JSON.stringify(v[1]))]}return o})()`);
  await b.close();
  fs.writeFileSync(process.argv[2] || '/tmp/api_fx_presets.json', JSON.stringify(d));
  console.log('api_fx_presets_dump:', Object.keys(d).length, 'devices,', Object.values(d).reduce((a, x) => a + Object.keys(x).length, 0), 'presets');
})().catch(e => { console.error(e); process.exit(1); });
