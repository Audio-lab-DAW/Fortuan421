#!/usr/bin/env python3
# for: v0.905 (task GEM-10; API 7 Dec: no index.html commit names GEM-10, so the gate would skip this test; 21/21 headless)
# target: task SC-K2 (X7 LFO orbit, X5 stereo phase dot & correlation angle)
"""Task SC-K2 (lane G, science look: X7 LFO orbit, X5 stereo phase dot):
   - X7: Each LFO modulator card in #fxin .modcol draws a small phase orbit in
     the top-right corner of its canvas.mscope (circle in LOOK.tick at hairline
     width, 4 quarter ticks, amber dot in LOOK.unit at counter-clockwise phase
     angle), and when w >= 110 draws the real rate in Hz (f < 10 -> 3 decimals
     + ' Hz'; f >= 10 -> INS.hz(f)) and phase in degrees (e.g. '0.604 Hz  224°'
     for 1 bar at 145 BPM). Non-LFO cards are untouched; compact .mgrid2 cards
     (70 <= w < 110) keep the orbit and omit the label; w < 70 or h < 26 draws
     nothing. Playback advances MOD.st.get(id).ph once per cycle.
   - X5: Stereo field (ANZD.stereo -> scpDot) draws one amber dot (r=2.2,
     LOOK.unit) at the newest sample (L[len-1], R[len-1]) rotated 45 degrees
     and clamped to r; silent input (< 1e-4), rest (!st.active), and micro size
     (st.micro) draw no dot.
   - Correlation bar (ANZD.corr -> scpTxt) formats with real Unicode minus
     (INS.MIN, U+2212) and adds the phase angle in degrees when w >= 190
     (e.g. '−0.50  120°', '+1.00  0°', '0.00  90°', '−1.00  180°').
   - Settings > Appearance > Density and motion > "LFO orbit and stereo phase
     dot" (#scLfoChk, UI.scLfo, STX id 'sclfo', XT_SAFE key 'scLfo') switches
     X7 and X5's dot off/on and persists to localStorage. Also checks Light
     performance mode (pmSetStop(1)) and Light theme compatibility.
   python3 tools/ui-tests/taskSC_K2.py [index.html] [out dir]"""
import sys, os, json, math
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))"
    "}"
)
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]

def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)

def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []
    def con(m):
        if (
            m.type == 'error'
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'Failed to load resource' not in m.text
        ) or (
            m.type == 'warning'
            and 'nominal range' not in m.text
            and 'GPU stall' not in m.text
            and 'willReadFrequently' not in m.text
        ):
            logs.append(m.type + ': ' + m.text[:200])
    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
               if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R

J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

# Synchronous helper: optionally set st.ph on named modulators, spy on sclPaint
# via modPaint(), and capture every arc, tick segment, and text per .mcard.
SPY_SCL_FN = r"""(phases) => {
  const norm = col => {
    const cv = document.createElement('canvas').getContext('2d');
    cv.fillStyle = col;
    return String(cv.fillStyle).toLowerCase();
  };
  if (phases && typeof phases === 'object') {
    for (const [mid, ph] of Object.entries(phases)) {
      const prev = MOD.st.get(mid) || { v: 0, ph: 0, env: 0, gate: false, ns: -1, rnd: 0, rnd2: 0, k: -1 };
      prev.ph = ph;
      MOD.st.set(mid, prev);
    }
  }
  const _orig = sclPaint;
  let called = 0;
  const perCard = {};
  sclPaint = function() {
    called++;
    const col = document.querySelector('#fxin .modcol');
    const restores = [];
    if (col) {
      for (const cv of col.querySelectorAll('.mcard canvas.mscope')) {
        const card = cv.closest('.mcard');
        const mid = card ? card.dataset.mid : '?';
        const g = cv.getContext('2d');
        const r = fitRect(cv);
        const w = r.width / ZOOM, h = r.height / ZOOM;
        const rec = {
          mid,
          w: +w.toFixed(2),
          h: +h.toFixed(2),
          arcs: [],
          segs: [],
          texts: [],
          strokes: [],
          fills: []
        };
        perCard[mid] = rec;
        const _arc = g.arc, _mt = g.moveTo, _lt = g.lineTo, _st = g.stroke, _fl = g.fill, _ft = g.fillText;
        let lastM = null, curArcs = [];
        g.arc = function(x, y, rad, a0, a1) {
          const item = { x: +x.toFixed(3), y: +y.toFixed(3), r: +rad.toFixed(3), a0: +a0.toFixed(4), a1: +a1.toFixed(4) };
          curArcs.push(item);
          return _arc.apply(this, arguments);
        };
        g.moveTo = function(x, y) {
          lastM = [+x.toFixed(3), +y.toFixed(3)];
          return _mt.apply(this, arguments);
        };
        g.lineTo = function(x, y) {
          if (lastM) rec.segs.push([lastM[0], lastM[1], +x.toFixed(3), +y.toFixed(3)]);
          lastM = [+x.toFixed(3), +y.toFixed(3)];
          return _lt.apply(this, arguments);
        };
        g.stroke = function() {
          const colS = String(g.strokeStyle).toLowerCase();
          rec.strokes.push({ col: colS, lw: +g.lineWidth.toFixed(4), arcs: curArcs.length });
          for (const a of curArcs) rec.arcs.push(Object.assign({ op: 'stroke', col: colS, lw: +g.lineWidth.toFixed(4) }, a));
          curArcs = [];
          return _st.apply(this, arguments);
        };
        g.fill = function() {
          const colF = String(g.fillStyle).toLowerCase();
          rec.fills.push({ col: colF, arcs: curArcs.length });
          for (const a of curArcs) rec.arcs.push(Object.assign({ op: 'fill', col: colF }, a));
          curArcs = [];
          return _fl.apply(this, arguments);
        };
        g.fillText = function(txt, x, y) {
          rec.texts.push({
            t: String(txt),
            x: +x.toFixed(2),
            y: +y.toFixed(2),
            col: String(g.fillStyle).toLowerCase(),
            align: g.textAlign
          });
          return _ft.apply(this, arguments);
        };
        restores.push(() => {
          g.arc = _arc; g.moveTo = _mt; g.lineTo = _lt; g.stroke = _st; g.fill = _fl; g.fillText = _ft;
        });
      }
    }
    try { return _orig.apply(this, arguments); }
    finally { for (const fn of restores) fn(); }
  };
  try { modPaint(); }
  finally { sclPaint = _orig; }
  return {
    called,
    cards: perCard,
    normUnit: norm(LOOK.unit),
    normTick: norm(LOOK.tick),
    hair: +LOOK.hair(window.devicePixelRatio || 1).toFixed(4)
  };
}"""

def spy_scl(R, phases=None):
    arg = json.dumps(phases) if phases is not None else "null"
    return J(R, f"({SPY_SCL_FN})({arg})")

# Synchronous helper: run ANZD.stereo with synthetic L/R samples and spy on scpDot.
SPY_STEREO_FN = r"""(cfg) => {
  const norm = col => {
    const cv = document.createElement('canvas').getContext('2d');
    cv.fillStyle = col;
    return String(cv.fillStyle).toLowerCase();
  };
  const w = cfg.w || 220, h = cfg.h || 220;
  const cv = document.createElement('canvas');
  cv.width = w; cv.height = h;
  const g = cv.getContext('2d');
  const len = cfg.len || 256;
  const mkAn = (fillVal, lastVal) => ({
    fftSize: len,
    getFloatTimeDomainData(out) {
      out.fill(fillVal || 0);
      out[out.length - 1] = lastVal;
    }
  });
  const pair = [mkAn(cfg.bgL || 0, cfg.l), mkAn(cfg.bgR || 0, cfg.r)];
  const st = {
    now: performance.now() + Math.random() * 1000,
    dt: 0.016,
    active: cfg.active !== false,
    sig: cfg.active !== false,
    cm: 'heat',
    col: '#4cc9f0',
    k: 'master',
    pair,
    solid: false,
    micro: !!cfg.micro,
    noGrid: !!cfg.noGrid
  };
  const _origDot = scpDot;
  let dotCalls = 0;
  const dotArcs = [];
  scpDot = function(gg, L, R, n, cx, cy, rad, k) {
    dotCalls++;
    const _arc = gg.arc, _fl = gg.fill;
    let pending = [];
    gg.arc = function(x, y, rr, a0, a1) {
      pending.push({ x: +x.toFixed(3), y: +y.toFixed(3), r: +rr.toFixed(3), a0: +a0.toFixed(4), a1: +a1.toFixed(4) });
      return _arc.apply(this, arguments);
    };
    gg.fill = function() {
      const col = String(gg.fillStyle).toLowerCase();
      for (const a of pending) dotArcs.push(Object.assign({ col, cx, cy, rad, k }, a));
      pending = [];
      return _fl.apply(this, arguments);
    };
    try { return _origDot.apply(this, arguments); }
    finally { gg.arc = _arc; gg.fill = _fl; }
  };
  try { ANZD.stereo({ src: ['master'], col: 'heat', rng: 72 }, {}, g, w, h, st); }
  finally { scpDot = _origDot; }
  return {
    dotCalls,
    dotArcs,
    normUnit: norm(LOOK.unit)
  };
}"""

def spy_stereo(R, cfg):
    return J(R, f"({SPY_STEREO_FN})({json.dumps(cfg)})")

# Synchronous helper: run ANZD.corr with cosine pairs of exact phase shift thetaDeg
# (correlation = cos(thetaDeg)) and capture all fillText calls.
SPY_CORR_FN = r"""(cfg) => {
  const w = cfg.w || 240, h = cfg.h || 60;
  const cv = document.createElement('canvas');
  cv.width = w; cv.height = h;
  const g = cv.getContext('2d');
  const len = 256;
  const rad = (cfg.thetaDeg || 0) * Math.PI / 180;
  const anL = {
    fftSize: len,
    getFloatTimeDomainData(out) {
      for (let i = 0; i < out.length; i++) out[i] = 0.5 * Math.cos(2 * Math.PI * i / 32);
    }
  };
  const anR = {
    fftSize: len,
    getFloatTimeDomainData(out) {
      for (let i = 0; i < out.length; i++) out[i] = 0.5 * Math.cos(2 * Math.PI * i / 32 + rad);
    }
  };
  const st = {
    now: performance.now() + Math.random() * 1000,
    dt: 0.016,
    active: cfg.active !== false,
    sig: cfg.active !== false,
    cm: 'heat',
    col: '#4cc9f0',
    k: 'master',
    pair: [anL, anR],
    solid: false
  };
  const texts = [];
  const _ft = g.fillText;
  g.fillText = function(txt, x, y) {
    texts.push({ t: String(txt), x: +x.toFixed(2), y: +y.toFixed(2) });
    return _ft.apply(this, arguments);
  };
  const M = {};
  try { ANZD.corr({ src: ['master'], col: 'heat' }, M, g, w, h, st); }
  finally { g.fillText = _ft; }
  return {
    v: M.v == null ? null : +M.v.toFixed(4),
    texts: texts.map(x => x.t)
  };
}"""

def spy_corr(R, cfg):
    return J(R, f"({SPY_CORR_FN})({json.dumps(cfg)})")

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. Registration, defaults, and Settings metadata
    reg = J(R, r"""(()=>{
      const row = typeof STX === 'object' && STX.get ? STX.get('sclfo') : null;
      const chk = document.getElementById('scLfoChk');
      const barsChk = document.getElementById('scBarsChk');
      return {
        hasFns: typeof sclOn === 'function' && typeof sclHz === 'function'
          && typeof sclPaint === 'function' && typeof scpDot === 'function'
          && typeof scpTxt === 'function',
        sclOn: typeof sclOn === 'function' ? sclOn() : null,
        uiVal: UI.scLfo,
        safeHas: typeof XT_SAFE === 'object' && Array.isArray(XT_SAFE.K) && XT_SAFE.K.includes('scLfo'),
        stx: row ? { id: row.id, k: row.k, c: row.c, b: row.b, ap: row.ap, d: row.d, l: row.l } : null,
        chkExists: !!chk,
        chkDefault: !!(chk && chk.checked),
        afterBars: !!(chk && barsChk && barsChk.closest('.row')
          && barsChk.closest('.row').nextElementSibling === chk.closest('.row'))
      };
    })()""")
    ok(reg['hasFns'] and reg['sclOn'] is True and reg.get('uiVal') is not False
       and reg['safeHas'] and reg['stx'] is not None
       and reg['stx']['id'] == 'sclfo' and reg['stx']['k'] == 'UI.scLfo'
       and reg['stx']['c'] == '#scLfoChk' and reg['stx']['b'] == 'Density and motion'
       and reg['stx']['d'] is True
       and reg['chkExists'] and reg['chkDefault'] and reg['afterBars'],
       'sclOn/sclHz/sclPaint/scpDot/scpTxt, STX row sclfo, XT_SAFE key scLfo, and #scLfoChk default on', reg)

    # Save current song/UI state and set up a synthetic instrument track with one LFO modulator
    setup = J(R, r"""(()=>{
      window.__sck2Save = {
        tracks: S.tracks,
        bpm: S.bpm,
        loop: S.loop,
        loopA: S.loopA,
        loopB: S.loopB,
        selT,
        modC: UI.modC,
        scLfo: UI.scLfo,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan
      };
      const pKey = Object.keys(PRESETS)[0];
      const t = mkTrack('inst', pKey, 'SC-K2 Synth', '#4cc9f0');
      t.id = 'sck2_t_main';
      t.clips = [{ id: 'sck2_c1', name: 'Loop', start: 0, len: 16, notes: [{ s: 0, l: 4, p: 60, v: 0.7 }] }];
      const lfo = modNew('lfo');
      lfo.id = 'sck2_lfo1';
      lfo.p.syn = true;
      lfo.p.sync = 4; // 1 bar (4 beats)
      lfo.p.ph = 0;
      t.mods = [lfo];
      S.tracks = [t];
      S.bpm = 145;
      S.loop = true;
      S.loopA = 0;
      S.loopB = 16;
      selT = t.id;
      UI.modC = false;
      UI.scLfo = true;
      renderFx();
      return {
        tid: t.id,
        mid: lfo.id,
        syncLabel: MODSY[lfo.p.sync][0],
        hz: +sclHz(lfo).toFixed(6)
      };
    })()""")
    pg.evaluate(WAIT_FRAME)
    dims = J(R, r"""(()=>{
      const cv = document.querySelector('#fxin .modcol .mcard[data-mid="sck2_lfo1"] canvas.mscope');
      if (!cv) return null;
      const r = fitRect(cv);
      return { w: +(r.width / ZOOM).toFixed(2), h: +(r.height / ZOOM).toFixed(2) };
    })()""")
    ok(dims is not None and dims['w'] >= 110 and dims['h'] >= 26
       and setup['syncLabel'] == '1 bar' and abs(setup['hz'] - (145.0 / 60.0 / 4.0)) < 1e-5,
       'LFO modulator card rendered in #fxin .modcol (w>=110, h>=26) with 1 bar at 145 BPM = 0.604167 Hz',
       {'setup': setup, 'dims': dims})

    # 2. X7: LFO orbit geometry, colours, quarter marks, and '0.604 Hz  224°' label
    ph_224 = 224.0 / 360.0
    spy1 = spy_scl(R, {'sck2_lfo1': ph_224})
    c1 = spy1['cards'].get('sck2_lfo1')
    w1, h1 = c1['w'], c1['h']
    r1 = min(9.0, h1 / 2.0 - 4.0)
    cx1, cy1 = w1 - r1 - 5.0, r1 + 4.0
    ang1 = ph_224 * 6.2832
    exp_dx1 = cx1 + math.cos(ang1) * r1
    exp_dy1 = cy1 - math.sin(ang1) * r1
    stroke_arcs = [a for a in c1['arcs'] if a['op'] == 'stroke']
    fill_arcs = [a for a in c1['arcs'] if a['op'] == 'fill']
    orbit_ok = (len(stroke_arcs) == 1
                and abs(stroke_arcs[0]['x'] - cx1) < 0.05
                and abs(stroke_arcs[0]['y'] - cy1) < 0.05
                and abs(stroke_arcs[0]['r'] - r1) < 0.05
                and stroke_arcs[0]['col'] == spy1['normTick']
                and abs(stroke_arcs[0]['lw'] - spy1['hair']) < 0.01)
    ticks_ok = len(c1['segs']) == 4
    dot_ok = (len(fill_arcs) == 1
              and abs(fill_arcs[0]['x'] - exp_dx1) < 0.05
              and abs(fill_arcs[0]['y'] - exp_dy1) < 0.05
              and abs(fill_arcs[0]['r'] - 2.0) < 0.01
              and fill_arcs[0]['col'] == spy1['normUnit'])
    lbl_ok = (len(c1['texts']) == 1
              and c1['texts'][0]['t'] == '0.604 Hz  224°'
              and c1['texts'][0]['col'] == spy1['normUnit']
              and c1['texts'][0]['align'] == 'right')
    ok(spy1['called'] == 1 and orbit_ok and ticks_ok and dot_ok and lbl_ok,
       'LFO orbit draws LOOK.tick ring + 4 quarter marks, LOOK.unit phase dot, and "0.604 Hz  224°"',
       {'orbitOk': orbit_ok, 'ticks': len(c1['segs']), 'dot': fill_arcs, 'texts': c1['texts']})

    # 3. X7: Real canvas pixels on .mscope visibly change between UI.scLfo on vs off
    lfo_pix = J(R, r"""(()=>{
      const cv = document.querySelector('#fxin .modcol .mcard[data-mid="sck2_lfo1"] canvas.mscope');
      const g = cv.getContext('2d');
      const st = MOD.st.get('sck2_lfo1') || { v: 0, ph: 0, env: 0, gate: false, ns: -1, rnd: 0, rnd2: 0, k: -1 };
      st.ph = 224 / 360;
      MOD.st.set('sck2_lfo1', st);
      UI.scLfo = true;
      modPaint();
      const a = new Uint8ClampedArray(g.getImageData(0, 0, cv.width, cv.height).data);
      st.ph = 224 / 360;
      UI.scLfo = false;
      modPaint();
      const b = new Uint8ClampedArray(g.getImageData(0, 0, cv.width, cv.height).data);
      UI.scLfo = true;
      st.ph = 224 / 360;
      modPaint();
      let changed = 0;
      for (let i = 0; i < a.length; i += 4) {
        if (Math.abs(a[i] - b[i]) + Math.abs(a[i+1] - b[i+1]) + Math.abs(a[i+2] - b[i+2]) + Math.abs(a[i+3] - b[i+3]) > 12) changed++;
      }
      return { changed, w: cv.width, h: cv.height };
    })()""")
    ok(lfo_pix['changed'] >= 25,
       'LFO orbit and label visibly paint real pixels on canvas.mscope (UI.scLfo on vs off)', lfo_pix)

    # 4. X7: Counter-clockwise phase around all 4 quadrants + rate modes (1/4 sync, free Hz <10 and >=10)
    quad_res = []
    for ph_val, exp_deg, sign_x, sign_y in [
        (0.00, '0°',   +1,  0),
        (0.25, '90°',   0, -1),
        (0.50, '180°', -1,  0),
        (0.75, '270°',  0, +1),
    ]:
        sp = spy_scl(R, {'sck2_lfo1': ph_val})
        cc = sp['cards']['sck2_lfo1']
        rr = min(9.0, cc['h'] / 2.0 - 4.0)
        ccx, ccy = cc['w'] - rr - 5.0, rr + 4.0
        fa = [a for a in cc['arcs'] if a['op'] == 'fill'][0]
        exp_x = ccx + sign_x * rr
        exp_y = ccy + sign_y * rr
        txt = cc['texts'][0]['t'] if cc['texts'] else ''
        quad_res.append({
            'ph': ph_val,
            'dx': round(fa['x'] - exp_x, 3),
            'dy': round(fa['y'] - exp_y, 3),
            'txt': txt,
            'ok': abs(fa['x'] - exp_x) < 0.05 and abs(fa['y'] - exp_y) < 0.05 and txt.endswith('  ' + exp_deg)
        })
    ok(all(x['ok'] for x in quad_res),
       'LFO dot moves counter-clockwise from right (0° right, 90° top, 180° left, 270° bottom)', quad_res)

    rates = J(R, r"""(()=>{
      const m = S.tracks[0].mods[0];
      const spy = """ + SPY_SCL_FN + r""";
      const runCase = (syn, sync, hz, ph) => {
        m.p.syn = syn; m.p.sync = sync; m.p.hz = hz;
        const r = spy({ sck2_lfo1: ph });
        const c = r.cards.sck2_lfo1;
        return { hz: +sclHz(m).toFixed(4), t: c.texts[0] ? c.texts[0].t : null };
      };
      const q14 = runCase(true, 2, 1, 0.5);       // 1/4 at 145 BPM = 2.417 Hz
      const freeLo = runCase(false, 4, 2.5, 0.25); // 2.500 Hz
      const freeHi = runCase(false, 4, 12.5, 0.25); // INS.hz(12.5) = "12.5 Hz"
      m.p.syn = true; m.p.sync = 4; m.p.hz = 1;
      return { q14, freeLo, freeHi, expHi: INS.hz(12.5) + '  90°' };
    })()""")
    ok(rates['q14']['t'] == '2.417 Hz  180°'
       and rates['freeLo']['t'] == '2.500 Hz  90°'
       and rates['freeHi']['t'] == rates['expHi'] and '12.5' in rates['freeHi']['t'],
       'LFO rate label switches cleanly between synced 1/4 (2.417 Hz), free <10 Hz (2.500 Hz), and >=10 Hz (INS.hz)',
       rates)

    # 5. X7: Live playback advances phase once per cycle (modVal + real start/stop)
    R(r"""(()=>{
      const m = S.tracks[0].mods[0];
      S.bpm = 120;
      m.p.syn = true; m.p.sync = 2; m.p.ph = 0; // 1/4 = 1 beat = 2 Hz at 120 BPM
      pos = 0;
      ensureCtx();
      if (ctx && ctx.state === 'suspended') ctx.resume();
      start();
      modTick(performance.now());
      const st0 = MOD.st.get('sck2_lfo1');
      window.__sck2Ph0 = st0 && st0.ph != null ? st0.ph : 0;
    })()""")
    try:
        pg.wait_for_function(
            "()=>window.AudioLab.run("
            "'(()=>{const st=MOD.st.get(\"sck2_lfo1\");if(!st||st.ph==null)return false;"
            "const d=Math.abs(st.ph-(window.__sck2Ph0||0));return curDisp()>0.08&&Math.min(d,1-d)>0.05})()')",
            timeout=5000,
        )
    except Exception:
        pass
    play_res = J(R, r"""(()=>{
      modTick(performance.now());
      const bNow = curDisp();
      const st = MOD.st.get('sck2_lfo1');
      const phNow = st && st.ph != null ? st.ph : null;
      const ph0 = window.__sck2Ph0 || 0;
      const d = phNow == null ? 0 : Math.abs(phNow - ph0);
      const moved = Math.min(d, 1 - d);
      const exp = bNow - Math.floor(bNow); // per = 1 beat (1/4)
      const err = phNow == null ? null : Math.min(Math.abs(phNow - exp), 1 - Math.abs(phNow - exp));
      stop();
      return {
        bNow: +bNow.toFixed(4),
        ph0: +ph0.toFixed(4),
        phNow: phNow == null ? null : +phNow.toFixed(4),
        inRange: phNow != null && phNow >= 0 && phNow < 1,
        moved: +moved.toFixed(4),
        err: err == null ? null : +err.toFixed(4)
      };
    })()""")
    ok(play_res['inRange'] and play_res['bNow'] > 0.08 and play_res['moved'] > 0.05
       and play_res['err'] is not None and play_res['err'] < 0.02,
       'pressing Play advances LFO phase smoothly around [0, 1) locked to beat/period', play_res)

    # Restore 145 BPM, 1 bar sync
    R("S.bpm=145;S.tracks[0].mods[0].p.syn=true;S.tracks[0].mods[0].p.sync=4;S.tracks[0].mods[0].p.ph=0;")

    # 6. X7: Compact .mgrid2 (70 <= w < 110) omits text but keeps orbit; non-LFO card skipped; narrow guard (<70)
    R(r"""(()=>{
      const env = modNew('env');
      env.id = 'sck2_env1';
      S.tracks[0].mods.push(env);
      renderFx();
    })()""")
    pg.evaluate(WAIT_FRAME)
    grid_spy = spy_scl(R, {'sck2_lfo1': 0.25, 'sck2_env1': 0.5})
    is_grid2 = J(R, "!!document.querySelector('#fxin .modcol .mlist.mgrid2')")
    glfo = grid_spy['cards'].get('sck2_lfo1')
    genv = grid_spy['cards'].get('sck2_env1')
    ok(is_grid2 and glfo is not None and 70 <= glfo['w'] < 110
       and len(glfo['arcs']) == 2 and len(glfo['segs']) == 4 and len(glfo['texts']) == 0
       and genv is not None and len(genv['arcs']) == 0 and len(genv['segs']) == 0 and len(genv['texts']) == 0,
       'compact .mgrid2 LFO (70<=w<110) keeps orbit/dot without text; Envelope card gets no orbit',
       {'grid2': is_grid2, 'lfo': glfo, 'env': genv})

    # Narrow canvas guard (w < 70 draws nothing)
    narrow_res = J(R, r"""(()=>{
      const cv = document.querySelector('#fxin .modcol .mcard[data-mid="sck2_lfo1"] canvas.mscope');
      const prevW = cv.style.width;
      cv.style.width = '60px';
      if (typeof FITC === 'object' && FITC.delete) FITC.delete(cv);
      const spy = (""" + SPY_SCL_FN + r""")({ sck2_lfo1: 0.25 });
      cv.style.width = prevW;
      if (typeof FITC === 'object' && FITC.delete) FITC.delete(cv);
      return spy.cards.sck2_lfo1;
    })()""")
    ok(narrow_res is not None and narrow_res['w'] < 70
       and len(narrow_res['arcs']) == 0 and len(narrow_res['texts']) == 0,
       'narrow LFO scope (w < 70) draws nothing', narrow_res)

    # Remove envelope modulator so single-card layout (w >= 110) returns
    R("S.tracks[0].mods = S.tracks[0].mods.filter(m => m.id === 'sck2_lfo1'); renderFx();")
    pg.evaluate(WAIT_FRAME)

    # 7. X5: Stereo field newest-point dot (ANZD.stereo -> scpDot)
    st_rest = spy_stereo(R, {'active': False, 'l': 0.5, 'r': 0.5})
    st_micro = spy_stereo(R, {'active': True, 'micro': True, 'l': 0.5, 'r': 0.5})
    st_silent = spy_stereo(R, {'active': True, 'l': 0.0, 'r': 0.0})
    ok(st_rest['dotCalls'] == 0 and len(st_rest['dotArcs']) == 0
       and st_micro['dotCalls'] == 0 and len(st_micro['dotArcs']) == 0
       and st_silent['dotCalls'] == 1 and len(st_silent['dotArcs']) == 0,
       'stereo phase dot draws nothing at rest (!active), at micro size, or on silence (<1e-4)',
       {'rest': st_rest, 'micro': st_micro, 'silent': st_silent})

    # Exact 45-degree rotated positions + clamping for newest sample
    stereo_cases = []
    for name, lv, rv in [
        ('mono_pos',  0.5,  0.5),
        ('hard_right', 0.0, 0.5),
        ('hard_left',  0.5, 0.0),
        ('anti_phase', 0.5, -0.5),
        ('clamped',   2.0,  2.0),
    ]:
        res = spy_stereo(R, {'active': True, 'l': lv, 'r': rv, 'w': 220, 'h': 220})
        arc = res['dotArcs'][0] if res['dotArcs'] else None
        s_val = (rv - lv) * 0.7071
        m_val = (lv + rv) * 0.7071
        if arc:
            cx, cy, rad, k = arc['cx'], arc['cy'], arc['rad'], arc['k']
            exp_x = cx + max(-rad, min(rad, s_val * k))
            exp_y = cy - max(-rad, min(rad, m_val * k))
            pos_ok = (abs(arc['x'] - exp_x) < 0.05 and abs(arc['y'] - exp_y) < 0.05
                      and abs(arc['r'] - 2.2) < 0.01 and arc['col'] == res['normUnit'])
        else:
            pos_ok = False
        stereo_cases.append({'name': name, 'ok': pos_ok, 'arc': arc})
    ok(all(x['ok'] for x in stereo_cases),
       'stereo field draws LOOK.unit dot (r=2.2) at exact rotated/clamped newest sample across all quadrants',
       stereo_cases)

    # Real stereo canvas pixels: newest-point amber dot paints pixels when UI.scLfo=true, none when false
    st_pix = J(R, r"""(()=>{
      const render = on => {
        UI.scLfo = on;
        const cv = document.createElement('canvas');
        cv.width = 220; cv.height = 220;
        const g = cv.getContext('2d');
        const mk = v => ({ fftSize: 64, getFloatTimeDomainData(o) { o.fill(0); o[o.length - 1] = v; } });
        const st = {
          now: performance.now() + Math.random() * 1000, dt: 0.016,
          active: true, sig: true, cm: 'heat', col: '#4cc9f0', k: 'master',
          pair: [mk(0.5), mk(0.5)], solid: false, noGrid: true
        };
        ANZD.stereo({ src: ['master'], col: 'heat', rng: 72 }, {}, g, 220, 220, st);
        return g.getImageData(0, 0, 220, 220).data;
      };
      const a = render(true);
      const b = render(false);
      UI.scLfo = true;
      let changed = 0;
      for (let i = 0; i < a.length; i += 4) {
        if (Math.abs(a[i] - b[i]) + Math.abs(a[i+1] - b[i+1]) + Math.abs(a[i+2] - b[i+2]) + Math.abs(a[i+3] - b[i+3]) > 12) changed++;
      }
      return { changed };
    })()""")
    ok(st_pix['changed'] >= 10,
       'stereo phase dot visibly paints pixels on the stereo field canvas (UI.scLfo on vs off)', st_pix)

    # Live analyser window smoke check (spoOpen with stereo + corr modules)
    ov_info = J(R, r"""(()=>{
      const ov = spoOpen('master', { id: 'sck2_ov', mods: [['stereo', 1], ['corr', 1]], w: 480, h: 220 });
      return { id: ov && ov.id };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ov_dom = J(R, r"""(()=>{
      const ov = SPO.list.find(o => o.id === 'sck2_ov');
      if (!ov) return null;
      const stCv = ov.el.querySelector('[data-m="stereo"] canvas');
      const crCv = ov.el.querySelector('[data-m="corr"] canvas');
      const sr = stCv ? stCv.getBoundingClientRect() : null;
      const cr = crCv ? crCv.getBoundingClientRect() : null;
      spoClose(ov);
      return {
        hasStereo: !!(sr && sr.width > 40 && sr.height > 40),
        hasCorr: !!(cr && cr.width > 40 && cr.height > 20)
      };
    })()""")
    ok(ov_info['id'] == 'sck2_ov' and ov_dom is not None and ov_dom['hasStereo'] and ov_dom['hasCorr'],
       'live analyser overlay mounts stereo field and correlation canvases cleanly', {'ov': ov_info, 'dom': ov_dom})

    # 8. X5: Correlation bar real Unicode minus and phase angle (scpTxt + ANZD.corr)
    MIN = '\u2212'  # real Unicode minus (INS.MIN)
    txt_direct = J(R, r"""({
      m05_wide:   scpTxt(-0.5, 240),
      p10_wide:   scpTxt(1.0, 240),
      z00_wide:   scpTxt(0.0, 240),
      m10_wide:   scpTxt(-1.0, 240),
      p05_wide:   scpTxt(0.5, 240),
      m05_narrow: scpTxt(-0.5, 189),
      m05_edge:   scpTxt(-0.5, 190)
    })""")
    ok(txt_direct['m05_wide'] == f'{MIN}0.50  120°'
       and txt_direct['p10_wide'] == '+1.00  0°'
       and txt_direct['z00_wide'] == '0.00  90°'
       and txt_direct['m10_wide'] == f'{MIN}1.00  180°'
       and txt_direct['p05_wide'] == '+0.50  60°'
       and txt_direct['m05_narrow'] == f'{MIN}0.50'
       and txt_direct['m05_edge'] == f'{MIN}0.50  120°'
       and '-' not in txt_direct['m05_wide'],
       'scpTxt formats real Unicode minus and adds phase angle at w >= 190', txt_direct)

    corr_120 = spy_corr(R, {'thetaDeg': 120, 'w': 240, 'h': 60})
    corr_0   = spy_corr(R, {'thetaDeg': 0,   'w': 240, 'h': 60})
    corr_90  = spy_corr(R, {'thetaDeg': 90,  'w': 240, 'h': 60})
    corr_180 = spy_corr(R, {'thetaDeg': 180, 'w': 240, 'h': 60})
    corr_med = spy_corr(R, {'thetaDeg': 120, 'w': 170, 'h': 60})
    corr_nar = spy_corr(R, {'thetaDeg': 120, 'w': 140, 'h': 60})
    corr_ver = spy_corr(R, {'thetaDeg': 120, 'w': 60,  'h': 180})
    corr_off = spy_corr(R, {'thetaDeg': 120, 'w': 240, 'h': 60, 'active': False})
    ok(f'{MIN}0.50  120°' in corr_120['texts']
       and '+1.00  0°' in corr_0['texts']
       and '0.00  90°' in corr_90['texts']
       and f'{MIN}1.00  180°' in corr_180['texts']
       and f'{MIN}0.50' in corr_med['texts'] and not any('°' in t for t in corr_med['texts'])
       and corr_nar['texts'] == ['-1', '0', '+1']
       and f'{MIN}0.50' in corr_ver['texts']
       and corr_off['v'] is None and corr_off['texts'] == ['-1', '0', '+1'],
       'ANZD.corr draws real minus + angle on wide horizontal bar, minus-only on medium/vertical, and none when narrow or at rest',
       {'120': corr_120, '0': corr_0, '90': corr_90, '180': corr_180,
        'med': corr_med, 'nar': corr_nar, 'ver': corr_ver, 'off': corr_off})

    # 9. Settings > Appearance > Density and motion > "LFO orbit and stereo phase dot" (#scLfoChk)
    R("openSettings('appearance')")
    pg.wait_for_selector('#scLfoChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scLfoChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : ''
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors')
       and 'LFO orbit and stereo phase dot' in chk_info['rowText'],
       'Settings > Appearance shows "LFO orbit and stereo phase dot" checked by default', chk_info)

    pg.locator('#scLfoChk').scroll_into_view_if_needed()
    pg.locator('#scLfoChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scLfo===false",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    off_state = J(R, "({ui: UI.scLfo, on: sclOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scLfo})")
    off_lfo = spy_scl(R, {'sck2_lfo1': ph_224})
    off_st = spy_stereo(R, {'active': True, 'l': 0.5, 'r': 0.5})
    off_card = off_lfo['cards'].get('sck2_lfo1')
    ok(off_state['ui'] is False and off_state['on'] is False and off_state['ls'] is False
       and off_card is not None and len(off_card['arcs']) == 0 and len(off_card['texts']) == 0
       and len(off_st['dotArcs']) == 0,
       'unchecking #scLfoChk saves UI.scLfo=false and hides both LFO orbit and stereo phase dot',
       {'state': off_state, 'lfoArcs': len(off_card['arcs']) if off_card else None, 'stDots': len(off_st['dotArcs'])})

    # Re-check via the real Settings checkbox
    R("openSettings('appearance')")
    pg.wait_for_selector('#scLfoChk', state='visible', timeout=8000)
    pg.locator('#scLfoChk').scroll_into_view_if_needed()
    pg.locator('#scLfoChk').check()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scLfo===true",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    on_state = J(R, "({ui: UI.scLfo, on: sclOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scLfo})")
    on_lfo = spy_scl(R, {'sck2_lfo1': ph_224})
    on_st = spy_stereo(R, {'active': True, 'l': 0.5, 'r': 0.5})
    on_card = on_lfo['cards'].get('sck2_lfo1')
    ok(on_state['ui'] is True and on_state['on'] is True and on_state['ls'] is True
       and on_card is not None and len(on_card['arcs']) == 2
       and on_card['texts'] and on_card['texts'][0]['t'] == '0.604 Hz  224°'
       and len(on_st['dotArcs']) == 1,
       're-checking #scLfoChk saves UI.scLfo=true and restores both LFO orbit and stereo phase dot',
       {'state': on_state, 'lfoTexts': on_card['texts'] if on_card else None, 'stDots': len(on_st['dotArcs'])})

    # 10. Light performance mode (pmSetStop(1)) and Light theme compatibility
    R("if(typeof pmSetStop==='function')pmSetStop(1);")
    pg.evaluate(WAIT_FRAME)
    lite_on = J(R, "!!UI.lite")
    lite_lfo = spy_scl(R, {'sck2_lfo1': ph_224})
    lite_st = spy_stereo(R, {'active': True, 'l': 0.5, 'r': 0.5})
    lite_card = lite_lfo['cards'].get('sck2_lfo1')
    ok(lite_on and lite_card is not None and len(lite_card['arcs']) == 2
       and lite_card['texts'] and lite_card['texts'][0]['t'] == '0.604 Hz  224°'
       and len(lite_st['dotArcs']) == 1,
       'Light performance mode (pmSetStop(1)) keeps LFO orbit and stereo phase dot working',
       {'lite': lite_on, 'lfoTexts': lite_card['texts'] if lite_card else None, 'stDots': len(lite_st['dotArcs'])})
    R(r"""(()=>{
      const q = window.__sck2Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__sck2PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')")
        pg.evaluate(WAIT_FRAME)
        ltm_lfo = spy_scl(R, {'sck2_lfo1': ph_224})
        ltm_st = spy_stereo(R, {'active': True, 'l': 0.5, 'r': 0.5})
        ltm_card = ltm_lfo['cards'].get('sck2_lfo1')
        ltm_stroke = [a for a in ltm_card['arcs'] if a['op'] == 'stroke'] if ltm_card else []
        ltm_fill = [a for a in ltm_card['arcs'] if a['op'] == 'fill'] if ltm_card else []
        ok(len(ltm_stroke) == 1 and ltm_stroke[0]['col'] == ltm_lfo['normTick']
           and len(ltm_fill) == 1 and ltm_fill[0]['col'] == ltm_lfo['normUnit']
           and len(ltm_st['dotArcs']) == 1 and ltm_st['dotArcs'][0]['col'] == ltm_st['normUnit'],
           'Light theme draws LFO orbit and stereo phase dot using theme LOOK.tick and LOOK.unit',
           {'tick': ltm_lfo['normTick'], 'unit': ltm_lfo['normUnit'],
            'lfoArcs': ltm_card['arcs'] if ltm_card else None, 'stDot': ltm_st['dotArcs']})
        R("if(window.__sck2PrevTm&&window.__sck2PrevTm.id)lfTmPick(window.__sck2PrevTm.id,window.__sck2PrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    # Restore saved song and UI state
    R(r"""(()=>{
      const q = window.__sck2Save;
      if (!q) return;
      stop();
      S.tracks = q.tracks;
      S.bpm = q.bpm;
      S.loop = q.loop;
      S.loopA = q.loopA;
      S.loopB = q.loopB;
      selT = q.selT;
      UI.modC = q.modC;
      UI.scLfo = q.scLfo;
      MOD.st.delete('sck2_lfo1');
      MOD.st.delete('sck2_env1');
      MOD.hist.delete('sck2_lfo1');
      MOD.hist.delete('sck2_env1');
      renderFx();
    })()""")

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
