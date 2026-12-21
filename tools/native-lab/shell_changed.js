#!/usr/bin/env node
// task ASU (Ilja, 13 Dec 2026): does a push to main need a new native build (app shell, 421Thalamus engine or installer)?
// Reads GitHub's compare answer (GET repos/{o}/{r}/compare/{a}...{b}) on stdin and prints the files that need a build, one per
// line; prints nothing when none does. Page-only changes (index.html and the rest) reach users through the release branch and the
// in-app page update, so they never start a build. Files that change with every page release are ignored too:
// desktop/app-version.json (the release gate), desktop/app-version-dev.json, desktop/update-notes.txt, and desktop/package.json
// when only its "version" line changed. Docs (*.md) never count. Used by .github/workflows/native-app.yml (job 'gate').
'use strict';
const SKIP = new Set(['desktop/app-version.json', 'desktop/app-version-dev.json', 'desktop/update-notes.txt']);
function needs(f) {
  const n = String(f.filename || '');
  if (/\.md$/i.test(n) || SKIP.has(n)) return false;
  if (n.startsWith('native/app/')) return false;  // task NUI stage 3: the C++ app preview (native-ui.yml), not in the Electron app
  if (n === 'desktop/package.json') {
    // only the version line changed (every page release bumps it): no build. No patch (too big, binary): count it.
    if (typeof f.patch !== 'string') return true;
    const ch = f.patch.split('\n').filter((l) => /^[+-]/.test(l) && !/^(\+\+\+|---)/.test(l));
    return ch.some((l) => !/^[+-]\s*"version"\s*:/.test(l));
  }
  if (n.startsWith('desktop/') || n.startsWith('native/')) return true;
  return n === 'tools/native-lab/make_native_test_pkg.js' || n === '.github/workflows/native-app.yml';
}
function pick(cmp) {
  const files = (cmp && Array.isArray(cmp.files)) ? cmp.files : [];
  const out = [];
  for (const f of files) {
    if (needs(f)) out.push(f.filename);
    // a rename moves a file out of (or into) the shell: the old name counts too
    else if (f.previous_filename && needs({ filename: f.previous_filename, patch: f.patch })) out.push(f.previous_filename);
  }
  // GitHub lists at most 300 files: a bigger push is treated as needing a build
  if (files.length >= 300 && !out.length) out.push('(more than 300 files changed)');
  return out;
}
module.exports = { needs, pick };
if (require.main === module) {
  let s = ''; process.stdin.on('data', (d) => { s += d; }).on('end', () => {
    let j = null; try { j = JSON.parse(s); } catch (e) { console.log('(compare answer unreadable)'); return; }
    for (const n of pick(j)) console.log(n);
  });
}
