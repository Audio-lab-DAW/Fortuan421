// for: task API-48 (7 Dec 2026)
// Writes every instrument preset of the page's device menus (IPRE: {instrument: [menu {key: name}, settings(key)]}, applied
// on PRESETS[instrument] as instApply does) as JSON for api_inst_presets_check.cpp.
//   node tools/native-lab/api_inst_presets_dump.js OUT.json
const path = require('path'), fs = require('fs');
const { chromium } = require('playwright');
(async () => {
  const root = path.resolve(__dirname, '../..');
  const b = await chromium.launch(); const pg = await b.newPage();
  await pg.addInitScript(require(path.join(root, 'tools/test-songs/alsong.js')).initScript());
  await pg.goto('file://' + path.join(root, 'index.html'));
  await pg.waitForFunction(() => window.AudioLab && window.AudioLab.run, null, { timeout: 60000 });
  await pg.waitForTimeout(2500);
  const d = await pg.evaluate(c => window.AudioLab.run(c), `(()=>{const J=o=>JSON.parse(JSON.stringify(o)),o={};
    for(const p of Object.keys(IPRE).sort()){if(!PRESETS[p]||!Array.isArray(IPRE[p]))continue;o[p]={};
      for(const k of Object.keys(IPRE[p][0]||{})){try{const I=Object.assign(J(PRESETS[p]),J(IPRE[p][1](k)),{ipk:k,preset:p});const m=IPRE[p][0][k];o[p][k]=[String(typeof m==='string'?m:(m&&(m.n||m.name||m.l||m[0]))||k),I]}catch(e){}}}
    return o})()`);
  await b.close();
  fs.writeFileSync(process.argv[2] || '/tmp/api_inst_presets.json', JSON.stringify(d));
  console.log('api_inst_presets_dump:', Object.keys(d).length, 'instruments,', Object.values(d).reduce((a, x) => a + Object.keys(x).length, 0), 'presets');
})().catch(e => { console.error(e); process.exit(1); });
