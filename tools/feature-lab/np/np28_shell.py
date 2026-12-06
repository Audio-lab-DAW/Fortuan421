#!/usr/bin/env python3
"""Task NP 28 (lane V): the shell's fast MIDI notes go straight to 421Thalamus. desktop/lt-midi.js (lane J's listening window gains
   a second, separate list of pages: the tracks 421Thalamus plays live notes for) and desktop/preload.js (the page's new port,
   'al:np-port'). Anchored, re-runnable on fresh files.   python3 tools/feature-lab/np/np28_shell.py [desktop dir]"""
import sys, os
D = sys.argv[1] if len(sys.argv) > 1 else 'desktop'
LT, PRE = os.path.join(D, 'lt-midi.js'), os.path.join(D, 'preload.js')
s = open(LT, encoding='utf-8').read()
if 'task NP 28' in s: sys.exit('already applied')

def rep(s, a, b):
    assert s.count(a) == 1, a
    return s.replace(a, b, 1)

# 1. the listening window: the pages' engine lists and what is sent to the engine
s = rep(s, "  const TEST = (process.argv || []).includes('--al-lt-test');\n",
"""  const TEST = (process.argv || []).includes('--al-lt-test');
  /* task NP 28 (lane V): notes for the tracks 421Thalamus plays live notes for go from here straight to the shell's main process
     ('al:native-live', the same fire-and-forget message the page sends), so they never wait for the app page's main thread.
     Each page names its tracks, ports, learned notes and learn mode on its own port ('al:np-port'); the page skips the notes sent
     here (it still shows and records them). The sustain pedal holds the key-ups here as the page does (SUSQ); the pedal itself
     still goes from the page (ccLive). Lane J's pages above are not changed. */
  const npPages = new Map();           // sender id -> { port, cfg, held: Map midi -> [track ids], sus, sq: Set, n }
  let npPend = [];
  const npLive = (o) => { try { ipcRenderer.send('al:native-live', o); } catch (e) { /* ignore */ } };
  const npAck = (p) => { try { p.port.postMessage({ ack: p.cfg ? p.cfg.v : 0, ins: ins() }); } catch (e) { /* ignore */ } };
  const npOff = (p, k) => { const ns = p.held.get(k); p.held.delete(k); if (ns) for (const n of ns) npLive({ n, t: 'off', p: Math.max(0, Math.min(127, k - 24)) }); };
  const npSend = (name, data) => {
    const s = data[0] & 0xf0, k = data[1] & 127;
    for (const p of npPages.values()) {
      const c = p.cfg;
      if (!c || (name && !c.ports.has(name))) continue;
      if (s === 0x90 && data[2] > 0) {
        if (!c.tracks.length || c.learn || c.blk.has(k)) continue;
        if (p.held.has(k)) npOff(p, k);
        p.sq.delete(k);
        const ns = c.tracks.slice(), v = Math.max(0.01, Math.min(1, data[2] / 127));
        for (const n of ns) npLive({ n, t: 'on', p: Math.max(0, Math.min(127, k - 24)), v });
        p.held.set(k, ns); p.n++;
        try { p.port.postMessage({ np: [data[0], k, data[2]], n: p.n }); } catch (e) { /* ignore */ }
      } else if (s === 0x80 || s === 0x90) {
        if (!p.held.has(k)) continue;
        if (p.sus) p.sq.add(k); else npOff(p, k);
      } else if (s === 0xB0 && data[1] === 64) {
        const dn = (data[2] || 0) >= 64;
        if (p.sus && !dn) { p.sus = false; for (const q of [...p.sq]) { p.sq.delete(q); npOff(p, q); } } else p.sus = dn;
      }
    }
  };
""")
s = rep(s, "    if (!(s === 0x90 || s === 0x80 || (s === 0xB0 && data[1] === 64))) return;   // notes and the sustain pedal only\n",
"    if (!(s === 0x90 || s === 0x80 || (s === 0xB0 && data[1] === 64))) return;   // notes and the sustain pedal only\n"
"    if (npPages.size) npSend(name, data);   // task NP 28\n")
s = rep(s, "    const done = () => { const w = pend; pend = []; for (const [p, v] of w) pong(p, v); };\n",
"    const done = () => { const w = pend; pend = []; for (const [p, v] of w) pong(p, v); const q = npPend; npPend = []; for (const p of q) npAck(p); };   // task NP 28: the engine pages too\n")
s = rep(s, "      a.onstatechange = () => { bind(); for (const p of pages.values()) pong(p, 0); };",
"      a.onstatechange = () => { bind(); for (const p of pages.values()) pong(p, 0); for (const p of npPages.values()) npAck(p); };")
s = rep(s, "  ipcRenderer.on('al:lt-gone', (e, id) => { const p = pages.get(id); if (p) { try { p.port.close(); } catch (x) { /* ignore */ } pages.delete(id); } });\n",
"""  ipcRenderer.on('al:lt-gone', (e, id) => { const p = pages.get(id); if (p) { try { p.port.close(); } catch (x) { /* ignore */ } pages.delete(id); }
    const q = npPages.get(id); if (q) { try { q.port.close(); } catch (x) { /* ignore */ } npPages.delete(id); } });   // task NP 28: the page's engine port too
  // task NP 28: a page's engine port; {cfg:{ports, blk, learn, tracks, v}} names what is sent to the engine, {ping} asks for the inputs
  ipcRenderer.on('al:np-port', (e, id) => {
    const port = e.ports && e.ports[0];
    if (!port) return;
    const old = npPages.get(id);
    if (old) { for (const k of [...old.held.keys()]) npOff(old, k); try { old.port.close(); } catch (x) { /* ignore */ } }
    const p = { port, cfg: null, held: new Map(), sus: false, sq: new Set(), n: 0 };
    npPages.set(id, p);
    port.onmessage = (ev) => {
      const d = ev.data || {};
      if (d.cfg && typeof d.cfg === 'object') {
        const c = d.cfg;
        p.cfg = { ports: new Set((Array.isArray(c.ports) ? c.ports : []).map(String)), blk: new Set((Array.isArray(c.blk) ? c.blk : []).map(Number)),
          learn: !!c.learn, tracks: (Array.isArray(c.tracks) ? c.tracks : []).map((x) => String(x).slice(0, 47)).slice(0, 64), v: +c.v || 0 };
        start(); bind();
      }
      if (d.cfg || d.ping) { if (acc || !asked) npAck(p); else npPend.push(p); }
    };
    port.start();
  });
""")
# 2. the shell's main process: the page's engine port goes to the same listening window
s = rep(s, """    ipcMain.on('al:lt-port', (e) => {
      const port = e.ports && e.ports[0], id = e.sender.id;
      if (!port) return;
      make(deps);
      ready(() => { if (win) win.webContents.postMessage('al:lt-port', id, [port]); });
""", """    const take = (chan) => (e) => {   // task NP 28: lane J's 'al:lt-port' and the engine pages' 'al:np-port' take the same way
      const port = e.ports && e.ports[0], id = e.sender.id;
      if (!port) return;
      make(deps);
      ready(() => { if (win) win.webContents.postMessage(chan, id, [port]); });
""")
s = rep(s, """          else { try { win.destroy(); } catch (x) { /* ignore */ } win = null; made = false; waiting = []; }
        });
      }
    });
""", """          else { try { win.destroy(); } catch (x) { /* ignore */ } win = null; made = false; waiting = []; }
        });
      }
    };
    ipcMain.on('al:lt-port', take('al:lt-port'));
    ipcMain.on('al:np-port', take('al:np-port'));   // task NP 28
""")
open(LT, 'w', encoding='utf-8').write(s)

p = open(PRE, encoding='utf-8').read()
p = rep(p, "contextBridge.exposeInMainWorld('audiolabLtMidi', true);\n",
"""contextBridge.exposeInMainWorld('audiolabLtMidi', true);
// task NP 28: the same listening window sends the notes for 421Thalamus's tracks straight to the engine; the page names them on its own port
contextBridge.exposeInMainWorld('audiolabNpMidi', true);
window.addEventListener('message', (e) => {
  if (e.data && e.data.npMidiPort === true && e.ports && e.ports[0]) ipcRenderer.postMessage('al:np-port', null, [e.ports[0]]);
});
""")
open(PRE, 'w', encoding='utf-8').write(p)
print('ok')
