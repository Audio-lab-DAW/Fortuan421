/* Task PX (performance lead): the in-page half of tools/perf/frame_budget.py and frame_budget_electron.js.
   Evaluated with AudioLab.run(source) in the app's own scope (it reads the app's own performance recorder, LTP, 'task LT H14/H15').
   window.__PX: setup(o) -> state, bench() -> ms, play(beat), stop(), now(), collect(t0,t1) -> numbers, report(t0,t1) -> the app's own text report.
   Nothing here changes the app: it only reads, and sets the same switches a user can set (zoom, mixer, devices, performance mode). */
(function () {
  const $id = (i) => document.getElementById(i);
  const avg = (a) => (a.length ? a.reduce((x, y) => x + y, 0) / a.length : 0);
  const q = (a, p) => { if (!a.length) return 0; const s = Float64Array.from(a).sort(); return s[Math.min(s.length - 1, Math.max(0, Math.floor(p * (s.length - 1))))]; };
  const r3 = (v) => Math.round(v * 1000) / 1000;
  const PX = {};
  /* o: {zoom: 1.5, full: true (performance mode off, the full look), mixer: true, devices: true, settings: false (true or a tab name opens the Settings window)} */
  PX.setup = async function (o) {
    const w = (ms) => new Promise((r) => setTimeout(r, ms));
    const n = $id('liteNote'); if (n) n.remove();
    for (const m of document.querySelectorAll('.modal,#ws,#wsStart')) if (!m.hidden) m.hidden = true;
    try { if (o.full && typeof pmSetOn === 'function') pmSetOn(false); } catch (e) {}
    try { if (o.glass) { UI.gl = Object.assign({}, UI.gl || {}, { lv: o.glass }); gleApply(); applyTrans(); } } catch (e) {}
    try { if (o.zoom) { UI.scale = Math.round(o.zoom * 100); applyScale(); } } catch (e) {}
    await w(300);
    try { const mw = $id('mixWin'); if (o.mixer && (!mw || mw.hidden)) openMixer(); if (!o.mixer && mw && !mw.hidden) mw.hidden = true; } catch (e) {}
    try { if (o.settings && $id('set') && $id('set').hidden) openSettings(typeof o.settings === 'string' ? o.settings : undefined); } catch (e) {}
    try { const b = $id('fxHide'); if (b && (b.getAttribute('aria-expanded') === 'true') !== !!o.devices) b.click(); } catch (e) {}
    /* a track with devices in the panel: the one with the most */
    try { const t = S.tracks.filter((t) => t.kind !== 'group').sort((a, b) => (b.fx || []).length - (a.fx || []).length)[0]; if (t && o.devices && typeof selTrack === 'function') selTrack(t.id); } catch (e) {}
    /* the arrangement zoomed in so the view follows the playhead (the costly case): o.bars bars across; 0 leaves the view as it is */
    try { if (o.bars > 0 && arrW > 0) { const f = arrW / (o.bars * 4) / V.ppb; if (Math.abs(f - 1) > .01) zoomAround(f, 1, o.beat || 0, 0); clampV(); } } catch (e) {}
    await w(1200); dirty = true;
    return PX.state();
  };
  PX.state = function () {
    let settings = ''; try { settings = ltpSet(); } catch (e) {}
    let gl = ''; try { const c = document.createElement('canvas'), g = c.getContext('webgl'); const x = g && g.getExtension('WEBGL_debug_renderer_info'); gl = g ? String(g.getParameter(x ? x.UNMASKED_RENDERER_WEBGL : g.RENDERER)) : 'no webgl'; } catch (e) { gl = 'error'; }
    let notes = 0, clips = 0; try { for (const t of S.tracks) for (const k of t.clips || []) { clips++; if (k.notes) notes += k.notes.length; } } catch (e) {}
    const mw = $id('mixWin'), fb = $id('fxHide');
    return { version: typeof VERSION !== 'undefined' ? VERSION : '?', ua: navigator.userAgent, win: [innerWidth, innerHeight], dpr: devicePixelRatio, zoom: typeof ZOOM !== 'undefined' ? ZOOM : 1,
      drawnMP: r3(innerWidth * innerHeight * devicePixelRatio * devicePixelRatio / 1e6), tracks: S.tracks.length, clips, notes, mixer: !!(mw && !mw.hidden), settingsOpen: !!($id('set') && !$id('set').hidden), devices: !!(fb && fb.getAttribute('aria-expanded') === 'true'),
      barsAcross: (typeof arrW !== 'undefined' && V.ppb) ? r3(arrW / V.ppb / 4) : 0, follow: UI.follow ? (UI.followMode || 'on') : 'off', devicesShown: (typeof fxin !== 'undefined' && fxin) ? fxin.querySelectorAll(':scope>.dev').length : 0, settings, gpu: gl, brain: !!(typeof NBE !== 'undefined' && NBE.on), hz: (typeof FPS !== 'undefined' && (FPS.real || FPS.hz)) || 0, cores: navigator.hardwareConcurrency };
  };
  /* a fixed piece of work (script and 2D canvas) to compare machines: ms, lower is faster */
  PX.bench = function () {
    const one = () => { const t = performance.now(); let s = 0; const a = new Float64Array(4096);
      for (let k = 0; k < 300; k++) for (let i = 0; i < 4096; i++) { a[i] = Math.sin(i * .001 + k) * Math.sqrt(i + 1); s += a[i] > 0 ? a[i] : -a[i]; }
      const c = document.createElement('canvas'); c.width = 1024; c.height = 512; const g = c.getContext('2d');
      for (let k = 0; k < 4000; k++) { g.fillStyle = k & 1 ? '#345' : '#9ab'; g.fillRect((k * 37) % 1000, (k * 91) % 500, 24, 12); if (!(k % 8)) { g.beginPath(); g.moveTo(0, k % 512); g.lineTo(1024, (k * 7) % 512); g.stroke(); } }
      g.font = '11px sans-serif'; for (let k = 0; k < 300; k++) g.fillText('Fortuan ' + k, (k * 53) % 900, (k * 29) % 500);
      s += g.getImageData(5, 5, 1, 1).data[0]; return performance.now() - t + (s ? 0 : 0); };
    const r = []; for (let i = 0; i < 7; i++) r.push(one()); r.sort((x, y) => x - y); return r3(r[2]);
  };
  PX.play = async function (beat) { try { ensureCtx(); await ctx.resume(); } catch (e) {} try { if (play.on) stop(); pos = beat || 0; if (typeof start === 'function') start(); else toggle(); } catch (e) { return String(e); } return play.on ? 'playing' : 'not playing'; };
  PX.stop = function () { try { if (play.on) stop(); } catch (e) {} return !play.on; };
  PX.now = () => performance.now();
  PX.collect = function (t0, t1) {
    const K = ltpFrames(t0, t1), n = K.length, o = { frames: n, secs: r3((t1 - t0) / 1000) };
    if (n < 3) { o.error = 'too few frames'; return o; }
    const iv = K.map((k) => LTP.I[k]).filter((x) => x < 2000), js = K.map((k) => LTP.J[k]), rn = K.map((k) => LTP.R[k]), ev = K.map((k) => LTP.O[k]);
    o.fps = r3(n / ((t1 - t0) / 1000)); o.interval = { median: r3(q(iv, .5)), p99: r3(q(iv, .99)), worst: r3(Math.max(...iv)) };
    o.scripts = { avg: r3(avg(js)), median: r3(q(js, .5)), p99: r3(q(js, .99)) }; o.stylePaint = { avg: r3(avg(rn)), median: r3(q(rn, .5)), p99: r3(q(rn, .99)) };
    o.eventDrawing = r3(avg(ev)); o.pageWork = r3(o.scripts.avg + o.stylePaint.avg + o.eventDrawing); o.unseen = r3(Math.max(0, avg(iv) - o.pageWork));
    /* per second of wall time: does not depend on how many frames the machine reached */
    o.pageWorkPerSec = r3((js.reduce((a, b) => a + b, 0) + rn.reduce((a, b) => a + b, 0) + ev.reduce((a, b) => a + b, 0)) / ((t1 - t0) / 1000));
    const sums = new Float64Array(9); for (const k of K) for (let c = 0; c < 9; c++) sums[c] += LTP.P[k * 9 + c];
    o.areas = {}; LTP_C.forEach((nm, c) => { o.areas[nm] = r3(sums[c] / n); });
    o.areasPerSec = {}; LTP_C.forEach((nm, c) => { o.areasPerSec[nm] = r3(sums[c] / ((t1 - t0) / 1000)); });
    const m = new Map(); for (const b of LTP.o8) if (b.t >= t0 - 1000 && b.t <= t1) for (const [k, v] of b.m) m.set(k, (m.get(k) || 0) + v);
    o.other = {}; [...m].sort((a, b) => b[1] - a[1]).slice(0, 14).forEach(([k, v]) => { o.other[k] = r3(v / n); });
    const lim = 25; o.longFrames = K.filter((k) => LTP.I[k] > lim).length;
    const all = document.getElementsByTagName('*'), cv = [...document.getElementsByTagName('canvas')]; let mp = 0, vis = 0, vmp = 0;
    for (const c of cv) { const a = c.width * c.height; mp += a; if (c.isConnected && c.getClientRects().length) { vis++; vmp += a; } }
    o.elements = all.length; o.canvases = cv.length; o.canvasesShown = vis; o.canvasMP = r3(mp / 1e6); o.canvasShownMP = r3(vmp / 1e6);
    try { const A = LTP.aud.filter((a) => a.at >= t0 - 250 && a.at <= t1 + 250), aa = A.map((a) => a.a).filter((v) => v != null), pp = A.map((a) => a.p).filter((v) => v != null);
      o.webEngine = { state: typeof ctx !== 'undefined' && ctx ? ctx.state : 'none', loadAvg: aa.length ? r3(avg(aa)) : null, loadPeak: pp.length ? r3(Math.max(...pp)) : null };
      const P = LTP.snd.filter((s) => s.at >= t0 && s.at <= t1 + 600), ids = new Set(); let tot = 0; for (const s of P) for (const id in s.t) { ids.add(id); tot += s.t[id]; }
      o.webEngine.processors = ids.size; o.webEngine.processorsPct = P.length ? r3(tot / ((P[P.length - 1].at - (P[0].at - 500)) / 1000) / 10) : null; } catch (e) { o.webEngine = { error: String(e) }; }
    try { const m2 = performance.memory; if (m2) o.heapMB = Math.round(m2.usedJSHeapSize / 1048576); } catch (e) {}
    o.playing = !!play.on; o.brain = !!(typeof NBE !== 'undefined' && NBE.on);
    return o;
  };
  PX.report = async function (t0, t1) { try { return await ltpReport({ t0, t1, log: [] }); } catch (e) { return 'report failed: ' + e; } };
  window.__PX = PX;
})();
