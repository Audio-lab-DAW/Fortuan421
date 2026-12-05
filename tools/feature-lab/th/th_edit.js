// for: task TH (the user, 5 Dec 2026, 21:44 Brussels: "Let's also rename 421Brain to 421Thalamus.")
// Re-runnable: changes the engine's SHOWN name 421Brain -> 421Thalamus and nothing else. Run it on the fresh files after every
// git pull --rebase:   NODE_PATH=.deps/node_modules node tools/feature-lab/th/th_edit.js     (prints what it changed; 0 the second time)
// How: in index.html's scripts and in the JS files below, only inside string literals and template text (found with acorn, so
// comments, identifiers, hook names, storage keys and regexes are never touched; no storage key or id contains 421Brain);
// in the other files, a list of exact strings. Kept: alengine, albus, NB/nb names, bridge messages, keys, tags, feeds, old notes.
const fs = require('fs'), path = require('path');
const ROOT = path.resolve(__dirname, '..', '..', '..');
const acorn = (() => { for (const p of [path.join(ROOT, '.deps', 'node_modules', 'acorn'), path.join(ROOT, 'tools', 'release-gate', '.deps', 'node_modules', 'acorn'), 'acorn']) { try { return require(p); } catch (e) { /* next */ } } throw new Error('npm install --prefix .deps acorn@8.14.0'); })();
const OLD = '421Brain', NEW = '421Thalamus';
let total = 0; const report = [];

/* string literal and template-text ranges of one piece of JS (offsets into code) */
function strRanges(code, module) {
  const R = [];
  let ast; try { ast = acorn.parse(code, { ecmaVersion: 'latest', sourceType: module ? 'module' : 'script', allowReturnOutsideFunction: true, allowHashBang: true }); }
  catch (e) { if (!module) return strRanges(code, true); return null; }
  (function walk(n) {
    if (!n || typeof n.type !== 'string') return;
    if ((n.type === 'Literal' && typeof n.value === 'string') || n.type === 'TemplateElement') R.push([n.start, n.end]);
    for (const k in n) { const v = n[k]; if (Array.isArray(v)) v.forEach(walk); else if (v && typeof v.type === 'string') walk(v); }
  })(ast);
  return R;
}
function inRanges(code, R) {   /* replaces OLD inside the ranges only; returns [code, n] */
  let n = 0; const hits = []; let i = -1; while ((i = code.indexOf(OLD, i + 1)) >= 0) if (R.some(r => i >= r[0] && i < r[1])) hits.push(i);
  for (let k = hits.length - 1; k >= 0; k--) { code = code.slice(0, hits[k]) + NEW + code.slice(hits[k] + OLD.length); n++; }
  return [code, n];
}
function save(rel, before, after, n) { if (n && after !== before) { fs.writeFileSync(path.join(ROOT, rel), after); total += n; } report.push(rel + ': ' + n); }

/* 1. index.html: every inline script's string literals and template text; static HTML text between tags */
{
  const rel = 'index.html', src = fs.readFileSync(path.join(ROOT, rel), 'utf8'); let out = '', last = 0, n = 0, bad = 0;
  const re = /<script\b([^>]*)>([\s\S]*?)<\/script>/gi; let m;
  const htmlText = (s) => s.replace(/(<style\b[\s\S]*?<\/style>)|>([^<]*)</g, (all, st, tx) => { if (st || tx == null || !tx.includes(OLD)) return all; const c = tx.split(OLD).length - 1; n += c; return '>' + tx.split(OLD).join(NEW) + '<'; });
  while ((m = re.exec(src))) {
    const bodyAt = m.index + m[0].indexOf('>') + 1, code = m[2];
    out += htmlText(src.slice(last, bodyAt));
    if (/\bsrc=/.test(m[1]) || !code.includes(OLD)) out += code;
    else { const R = strRanges(code, /\btype=["']?module/i.test(m[1])); if (!R) { bad++; out += code; } else { const [c, k] = inRanges(code, R); out += c; n += k; } }
    last = bodyAt + code.length;
  }
  out += htmlText(src.slice(last));
  if (bad) console.error('index.html: ' + bad + ' script(s) did not parse; left as they are');
  save(rel, src, out, n);
}

/* 2. JS files whose shown strings carry the name: the bridge block that nb_page_insert.py puts into index.html, the desktop shell's
   menus and update window, the native feed notes, and the lanes' block files that are re-inserted into index.html (same text) */
const JS = ['native/bridge/page-nb.js', 'native/bridge/nb_tempo_block.js', 'desktop/main.js', 'desktop/native-update.js', 'desktop/native-engine.js', 'tools/native-lab/native_manifest.js'];
for (const dir of ['tools/feature-lab', 'tools/perf/pw']) {
  const walk = (d) => { for (const f of fs.readdirSync(path.join(ROOT, d), { withFileTypes: true })) { const p = d + '/' + f.name; if (f.isDirectory()) { if (f.name !== 'th') walk(p); } else if (/_block\.js$/.test(f.name)) JS.push(p); } };
  if (fs.existsSync(path.join(ROOT, dir))) walk(dir);
}
for (const rel of JS) {
  const f = path.join(ROOT, rel); if (!fs.existsSync(f)) continue; const src = fs.readFileSync(f, 'utf8'); if (!src.includes(OLD)) continue;
  const R = strRanges(src, false); if (!R) { report.push(rel + ': does not parse alone, left as it is'); continue; }
  const [c, k] = inRanges(src, R); save(rel, src, c, k);
}

/* 3. exact strings: native error text the page shows, the release notes of the native app build, the tests that read the text */
const EXACT = {
  'native/engine/engine_main.cpp': [['is switched off, so 421Brain plays nowhere', 'is switched off, so 421Thalamus plays nowhere']],
  '.github/workflows/native-app.yml': [['build %s: the app with 421Brain, the native engine, inside.', 'build %s: the app with 421Thalamus, the native engine, inside.'], ['a normal installer with 421Brain inside;', 'a normal installer with 421Thalamus inside;']],
  'tools/engine-tests/updater/native_feed_test.js': [['/^FULL UPDATE: new 421Brain engine 0\\.22/', '/^FULL UPDATE: new 421Thalamus engine 0\\.22/'], ["'Engine (421Brain)', 'App shell'", "'Engine (421Thalamus)', 'App shell'"]],
  'tools/engine-tests/updater/nu_window_check.sh': [["'Engine (421Brain) 0.21, protocol 1'", "'Engine (421Thalamus) 0.21, protocol 1'"], ['Engine 421Brain 0.21.*App shell', 'Engine 421Thalamus 0.21.*App shell'], ["'FULL UPDATE: new 421Brain engine 0.22'", "'FULL UPDATE: new 421Thalamus engine 0.22'"]],
  'tools/native-lab/nb_electron_check.js': [['/^421Brain could not start \\(test: no engine\\)', '/^421Thalamus could not start \\(test: no engine\\)'], ['/only through 421Brain/.test(x.desc)', '/only through 421Thalamus/.test(x.desc)'], ["y.ok.t === 'Plays in 421Brain.'", "y.ok.t === 'Plays in 421Thalamus.'"]],
  'tools/ui-tests/taskNB_dawproject.py': [["ok('VST3 plug-ins loaded for 421Brain: Big", "ok('VST3 plug-ins loaded for 421Thalamus: Big"]],
  'tools/ui-tests/taskFT_F37.py': [["nat['src'] == '421Brain'", "nat['src'] == '421Thalamus'"]],
  'tools/ui-tests/taskNP_9.py': [["o['src'] == '421Brain'", "o['src'] == '421Thalamus'"], ["and '421Brain' not in l]", "and '421Brain' not in l and '421Thalamus' not in l]"]],
  'tools/ui-tests/taskNP_13.py': [["and '421Brain' not in l]", "and '421Brain' not in l and '421Thalamus' not in l]"]],
  'tools/ui-tests/taskNP_13b.py': [["and '421Brain' not in l and 'microphone'", "and '421Brain' not in l and '421Thalamus' not in l and 'microphone'"]],
  'tools/ui-tests/taskNP_8.py': [["and '421Brain' not in l]", "and '421Brain' not in l and '421Thalamus' not in l]"]],
  'tools/ui-tests/taskUF_1.py': [["ok('421Brain 0.48' in R(", "ok('421Thalamus 0.48' in R("], ["ok('421Brain 0.48 (native)' in t", "ok('421Thalamus 0.48 (native)' in t"], ["and '421Brain overload' in t", "and '421Thalamus overload' in t"]],
  'tools/perf/frame_budget.py': [["· 421Brain %s' % (st['gpu']", "· 421Thalamus %s' % (st['gpu']"], ["live while 421Brain plays' % (name", "live while 421Thalamus plays' % (name"]],
  'tools/perf/frame_budget_electron.js': [["', 421Brain plays' : ', web engine'", "', 421Thalamus plays' : ', web engine'"]],
};
for (const [rel, pairs] of Object.entries(EXACT)) {
  const f = path.join(ROOT, rel); if (!fs.existsSync(f)) { report.push(rel + ': missing'); continue; }
  const src = fs.readFileSync(f, 'utf8'); let s = src, n = 0;
  for (const [a, b] of pairs) { if (s.includes(b)) continue;   /* already done (re-run) */ const c = s.split(a).length - 1; if (!c) { report.push(rel + ': not found: ' + a); continue; } s = s.split(a).join(b); n += c; }
  save(rel, src, s, n);
}
console.log(report.filter(l => !/: 0$/.test(l)).join('\n') || '(nothing to change)'); console.log('task TH: ' + total + ' changed');
