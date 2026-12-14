// Task RN (5 Dec 2026): the one app "Fortuan 4:2:1 Alpha" (the user, 03:46 to 03:55 Brussels: "rename all ... completely change that").
// The native app (421Brain always on, the former "AudioLab Pro Native Test") becomes THE app:
//   - its name in the Dock and the menu bar is "Fortuan 4:2:1 Alpha" (no number); the window title and About read "Fortuan 4:2:1 (VERSION) Alpha"
//     with the running page's VERSION; file names use the file-safe "Fortuan 4-2-1 Alpha" (a ':' is a path separator in Finder);
//   - its settings live in '<appData>/Fortuan 4-2-1 Alpha'. On its first start everything from the old settings folder
//     '<appData>/AudioLab Studio' (AudioLab Pro and its Native Test app shared it: the projects list, presets, themes, MIDI and Push
//     settings, track controls, the Assistant's settings, localStorage and IndexedDB) is COPIED there, once; nothing is moved or deleted.
//     Caches, locks, the old downloaded page and recorded takes (which stay readable where they are) are not copied.
// Node built-ins only, so the tests run it without Electron (tools/ui-tests/taskRN_settings_electron.js).
'use strict';
const fs = require('fs'), path = require('path');

const NAME = 'Fortuan';                       // the Dock, the menu bar, the installer's display names (Ilja, 14 Dec: just "Fortuan"; the file-safe FILE below stays)
const FILE = 'Fortuan 4-2-1 Alpha';          // the .app, the .exe, the shortcuts, the settings folder
const BUNDLE_ID = 'com.fortuan.421';
const OLD_DIR = 'AudioLab Studio';
const MARK = 'rn-settings-copied.json';
const NOTE = 'Your settings from AudioLab Pro were copied';

const isNewApp = (name) => /^fortuan$|fortuan 4[-:]2[-:]1 alpha/i.test(String(name || '').trim());
// the 421Brain-always app: the new one, or an installed "Native Test" build from before task RN
const isNativeApp = (name) => isNewApp(name) || /native test/i.test(String(name || ''));
const title = (v) => 'Fortuan 4:2:1 (' + String(v || '').replace(/^(\d+\.\d+)\.0$/, '$1') + ') Alpha';

// not copied: Chromium's caches and locks, crash reports, the old app's downloaded page (this app checks its own), recorded takes
const SKIP_TOP = new Set(['Cache', 'Code Cache', 'GPUCache', 'DawnCache', 'DawnGraphiteCache', 'DawnWebGPUCache', 'ShaderCache', 'GrShaderCache',
  'GraphiteDawnCache', 'Crashpad', 'Crash Reports', 'blob_storage', 'app-update', 'Recordings', 'SingletonLock', 'SingletonSocket', 'SingletonCookie',
  'lockfile', 'logs', MARK]);

function readMark(dir) { try { return JSON.parse(fs.readFileSync(path.join(dir, MARK), 'utf8')); } catch (e) { return null; } }
function writeMark(dir, m) { try { fs.mkdirSync(dir, { recursive: true }); fs.writeFileSync(path.join(dir, MARK), JSON.stringify(m, null, 1)); } catch (e) { /* ignore */ } }

/* Copy once. Returns { copied: true, files, bytes } the first time there is an old folder, { copied: false, why } otherwise.
   An existing file in the new folder is never overwritten; nothing in the old folder is changed. */
function copyOld(appData, newDir) {
  const oldDir = path.join(appData, OLD_DIR);
  if (path.resolve(oldDir) === path.resolve(newDir)) return { copied: false, why: 'same folder' };
  const m = readMark(newDir);
  if (m) return { copied: false, why: 'done before', mark: m };
  let st = null; try { st = fs.statSync(oldDir); } catch (e) { st = null; }
  if (!st || !st.isDirectory()) { writeMark(newDir, { v: 1, copied: false, at: new Date().toISOString(), why: 'no old folder' }); return { copied: false, why: 'no old folder' }; }
  let files = 0, bytes = 0, errors = 0;
  const walk = (rel) => {
    const src = path.join(oldDir, rel), dst = path.join(newDir, rel);
    let ents; try { ents = fs.readdirSync(src, { withFileTypes: true }); } catch (e) { errors++; return; }
    fs.mkdirSync(dst, { recursive: true });
    for (const e of ents) {
      const r = rel ? path.join(rel, e.name) : e.name;
      if (!rel && SKIP_TOP.has(e.name)) continue;
      if (e.isDirectory()) walk(r);
      else if (e.isFile()) {
        const d = path.join(newDir, r);
        if (fs.existsSync(d)) continue;   // never overwrite what the new app has
        try { fs.copyFileSync(path.join(oldDir, r), d, fs.constants.COPYFILE_EXCL); files++; bytes += fs.statSync(d).size; } catch (x) { errors++; }
      }   // links and sockets are left alone
    }
  };
  walk('');
  const mark = { v: 1, copied: true, from: oldDir, at: new Date().toISOString(), files, bytes, errors, noteShown: false };
  writeMark(newDir, mark);
  return { copied: true, files, bytes, errors };
}

// the note "Your settings from AudioLab Pro were copied" is shown once: true while it still has to be shown
function noteDue(newDir) { const m = readMark(newDir); return !!(m && m.copied && !m.noteShown); }
function noteDone(newDir) { const m = readMark(newDir); if (m) { m.noteShown = true; writeMark(newDir, m); } }

module.exports = { NAME, FILE, BUNDLE_ID, OLD_DIR, MARK, NOTE, isNewApp, isNativeApp, title, copyOld, noteDue, noteDone, SKIP_TOP };
