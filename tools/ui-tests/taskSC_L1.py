#!/usr/bin/env python3
# for: v0.907 (task GEM-11; API 7 Dec: no index.html commit names GEM-11, so the gate would skip this test; 17/17 headless)
# API 7 Dec: live wait until 20 gated blocks (slow runner meters silence first); playback stopped after the live check; after Reset a few silent blocks may already be in (hn <= 5)
# target: task SC-L1 (X15 settling read-out on Meter integrated loudness)
"""Task SC-L1 (lane G, science look: X15 settling read-out):
   - Meter's integrated loudness (msuBig via msuNums in Overview and Loudness
     views) shows a plus-minus uncertainty in LU next to 'LUFS', computed by
     scsPm(X) as the standard error of the gated 400 ms block energies
     (4.3429 * sd / (mean * sqrt(max(1, n/4))), gate = max(-70, I - 10)).
   - Guards: returns null when UI.scPm === false, X is missing, X.I <= -69,
     X.hn < 20, or fewer than 20 blocks pass the relative gate.
   - Behaviour: shrinks as 1/sqrt(n) as more song is measured; below 0.10 LU
     turns green (MSUC.on) and adds ' settled'; formats 2 decimals below 1 LU,
     1 decimal from 1 to <10 LU, and '±9+ LU' at >=10 LU; throttled to at most
     twice a second (500 ms cache).
   - Views: drawn in Overview ('over') and Loudness ('loud') views; omitted in
     Minimal ('mini') view; visibly paints pixels right of 'LUFS'.
   - Live Master Meter: adding a Meter device to Master (S.mfx) and playing
     audio produces a live plus-minus read-out; clicking Reset ([data-nact=reset])
     clears it until at least 20 gated blocks are measured again.
   - Settings > Appearance > Density and motion > "Settling plus-minus on
     loudness" (#scPmChk, UI.scPm, STX id 'scpm', XT_SAFE key 'scPm',
     XT_SET_NS 'appearance.scpm') toggles it off/on and persists to
     localStorage. Also checks Light performance mode (pmSetStop(1)) and Light
     theme compatibility.
   python3 tools/ui-tests/taskSC_L1.py [index.html] [out dir]"""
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

# Helper: spy on scsDraw and fillText during a single msuDraw call for the Master Meter.
SPY_MSU_FN = r"""(cfg) => {
  const norm = col => {
    const cv = document.createElement('canvas').getContext('2d');
    cv.fillStyle = col;
    return String(cv.fillStyle).toLowerCase();
  };
  const f = (S.mfx || []).find(q => q.id === cfg.fid);
  const X = f && MFXM.get(f.id);
  if (!f || !X) return { missing: true };
  if (cfg.view) f.p.view = cfg.view;
  const view = MSUW[f.p.view] ? f.p.view : 'over';
  const w = MSUW[view], h = cfg.h || 220;
  const cv = document.createElement('canvas');
  cv.width = w; cv.height = h;
  cv.style.width = w + 'px';
  const g = cv.getContext('2d');
  const texts = [];
  const scsCalls = [];
  const _ft = g.fillText;
  g.fillText = function(t, x, y) {
    texts.push({
      t: String(t),
      x: +x.toFixed(2),
      y: +y.toFixed(2),
      col: String(g.fillStyle).toLowerCase(),
      font: g.font
    });
    return _ft.apply(this, arguments);
  };
  const _origScs = scsDraw;
  scsDraw = function(gg, x, y, sz, tw, unit, P) {
    scsCalls.push({ x, y, sz, tw: +tw.toFixed(2), unit, pm: P ? +P.pm.toFixed(5) : null, ok: !!(P && P.ok) });
    return _origScs.apply(this, arguments);
  };
  try { msuDraw(g, w, h, f, X); }
  finally {
    scsDraw = _origScs;
    g.fillText = _ft;
  }
  const pmTexts = texts.filter(x => x.t.startsWith('±'));
  const lufsText = texts.find(x => x.t === 'LUFS') || null;
  const numText = texts.find(x => x.t === msuF(X.I) && Math.abs(x.y - (lufsText ? lufsText.y : -999)) < 1) || null;
  return {
    view,
    w,
    scsCalls,
    pmTexts,
    lufsText,
    numText,
    normOn: norm(MSUC.on),
    normDim: norm(MSUC.dim)
  };
}"""

def spy_msu(R, cfg):
    return J(R, f"({SPY_MSU_FN})({json.dumps(cfg)})")

# Helper: populate X's loudness history deterministically and clear scsPm's 500 ms cache.
SET_HIST_FN = r"""(cfg) => {
  const X = MFXM.get(cfg.fid);
  if (!X) return false;
  X.I = cfg.I;
  X.S = cfg.S != null ? cfg.S : cfg.I;
  X.M = cfg.M != null ? cfg.M : cfg.I;
  const vals = cfg.vals || [];
  const n = Math.min(6000, vals.length);
  for (let i = 0; i < n; i++) {
    X.hM[i] = vals[i];
    X.hS[i] = vals[i];
  }
  X.hn = n;
  X.hi = n % 6000;
  X.n = (X.n || 0) + 1;
  X.t = performance.now();
  if (cfg.clearCache !== false) {
    X._pmT = 0;
    X._pm = null;
  }
  return true;
}"""

def set_hist(R, cfg):
    return J(R, f"({SET_HIST_FN})({json.dumps(cfg)})")

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. Registration, defaults, and Settings metadata
    reg = J(R, r"""(()=>{
      const row = typeof STX === 'object' && STX.get ? STX.get('scpm') : null;
      const chk = document.getElementById('scPmChk');
      const lfoChk = document.getElementById('scLfoChk');
      return {
        hasFns: typeof scsOn === 'function' && typeof scsPm === 'function' && typeof scsDraw === 'function',
        scsOn: typeof scsOn === 'function' ? scsOn() : null,
        uiVal: UI.scPm,
        safeHas: typeof XT_SAFE === 'object' && Array.isArray(XT_SAFE.K) && XT_SAFE.K.includes('scPm'),
        ns: typeof XT_SET_NS === 'object' ? XT_SET_NS.scpm : null,
        stx: row ? { id: row.id, k: row.k, c: row.c, b: row.b, ap: row.ap, d: row.d, l: row.l, h: row.h } : null,
        chkExists: !!chk,
        chkDefault: !!(chk && chk.checked),
        rowTitle: chk && chk.closest('.row') ? chk.closest('.row').title : '',
        afterLfo: !!(chk && lfoChk && lfoChk.closest('.row')
          && lfoChk.closest('.row').nextElementSibling === chk.closest('.row'))
      };
    })()""")
    ok(reg['hasFns'] and reg['scsOn'] is True and reg.get('uiVal') is not False
       and reg['safeHas'] and reg['ns'] == 'appearance.scpm'
       and reg['stx'] is not None
       and reg['stx']['id'] == 'scpm' and reg['stx']['k'] == 'UI.scPm'
       and reg['stx']['c'] == '#scPmChk' and reg['stx']['b'] == 'Density and motion'
       and reg['stx']['ap'] == 'appearance' and reg['stx']['d'] is True
       and reg['stx']['l'] == 'Settling plus-minus on loudness'
       and reg['chkExists'] and reg['chkDefault'] and reg['afterLfo']
       and reg['rowTitle'] == reg['stx']['h'],
       'scsOn/scsPm/scsDraw, STX row scpm, XT_SAFE key scPm, XT_SET_NS, and #scPmChk default on', reg)

    # 2. scsPm(X) guards, relative gate, exact formula, shrinking & settling threshold, and 500 ms cache
    math_res = J(R, r"""(()=>{
      const mkX = (I, arr, n) => {
        const hM = new Float32Array(6000);
        for (let i = 0; i < arr.length; i++) hM[i] = arr[i];
        return { I, hn: arr.length, hM, n: n || arr.length };
      };
      const alt = (n, a, b) => Array.from({ length: n }, (_, i) => (i & 1) ? b : a);

      // Guards
      const gNull = scsPm(null);
      const gSilent = scsPm(mkX(-70, alt(40, -14, -11)));
      const gBoundI = scsPm(mkX(-69, alt(40, -14, -11)));
      const gShort = scsPm(mkX(-12.5, alt(19, -14, -11)));
      // Relative gate: I = -14 => gate = -24; 19 blocks at -14 and 30 blocks at -24 (not > gate) => n = 19 < 20 => null
      const gRelFail = scsPm(mkX(-14, Array(19).fill(-14).concat(Array(30).fill(-24))));
      // Floor gate at -70 when I = -65 (I - 10 = -75, max(-70, -75) = -70)
      const gFloorPass = scsPm(mkX(-65, Array(20).fill(-68)));
      const gFloorFail = scsPm(mkX(-65, Array(20).fill(-70)));

      // Alternating -14 and -11 LUFS at n = 20, 80, 400, 1000
      const r20   = scsPm(mkX(-12.5, alt(20, -14, -11)));
      const r80   = scsPm(mkX(-12.5, alt(80, -14, -11)));
      const r400  = scsPm(mkX(-12.5, alt(400, -14, -11)));
      const r1000 = scsPm(mkX(-12.5, alt(1000, -14, -11)));

      // Steady constant signal => pm === 0, ok === true
      const rSteady = scsPm(mkX(-14, Array(20).fill(-14)));

      // High spread: 1 block at 0 LUFS + 19 blocks at -15 LUFS (I = -10, gate = -20) => pm > 1
      const rWide = scsPm(mkX(-10, [0].concat(Array(19).fill(-15))));

      // 500 ms cache throttle
      const xc = mkX(-12.5, alt(20, -14, -11), 20);
      const c1 = scsPm(xc);
      // Mutate hM to steady within 500 ms with X.n >= X._pmN: cache holds old value
      for (let i = 0; i < 20; i++) xc.hM[i] = -12.5;
      xc.n = 21;
      const c2 = scsPm(xc);
      // Backdate _pmT > 500 ms: recomputes to 0
      xc._pmT = performance.now() - 600;
      const c3 = scsPm(xc);

      // UI.scPm = false bypasses cache immediately
      const prev = UI.scPm;
      UI.scPm = false;
      const gOff = scsPm(xc);
      UI.scPm = prev;

      return {
        gNull, gSilent, gBoundI, gShort, gRelFail, gFloorPass, gFloorFail,
        r20, r80, r400, r1000, rSteady, rWide,
        c1, c2, c3, gOff
      };
    })()""")
    ok(math_res['gNull'] is None and math_res['gSilent'] is None and math_res['gBoundI'] is None
       and math_res['gShort'] is None and math_res['gRelFail'] is None
       and math_res['gFloorFail'] is None and math_res['gFloorPass'] is not None
       and math_res['gFloorPass']['pm'] < 1e-6 and math_res['gFloorPass']['ok'] is True
       and math_res['gOff'] is None,
       'scsPm enforces null, I <= -69, hn < 20, relative/floor gate (< 20 gated blocks), and UI.scPm=false guards',
       {k: math_res[k] for k in ('gNull', 'gSilent', 'gBoundI', 'gShort', 'gRelFail', 'gFloorPass', 'gFloorFail', 'gOff')})

    # Verify exact analytical standard-error formula and 1/sqrt(n) shrinking to settled (< 0.10)
    e1, e2 = 10 ** (-14 / 10), 10 ** (-11 / 10)
    mean_e = (e1 + e2) / 2.0
    sd_e = abs(e2 - e1) / 2.0
    exp20 = 4.3429 * sd_e / (mean_e * math.sqrt(20 / 4.0))
    exp80 = 4.3429 * sd_e / (mean_e * math.sqrt(80 / 4.0))
    exp400 = 4.3429 * sd_e / (mean_e * math.sqrt(400 / 4.0))
    exp1000 = 4.3429 * sd_e / (mean_e * math.sqrt(1000 / 4.0))
    r20, r80, r400, r1000 = math_res['r20'], math_res['r80'], math_res['r400'], math_res['r1000']
    ok(r20 and r80 and r400 and r1000
       and abs(r20['pm'] - exp20) < 1e-4 and r20['ok'] is False
       and abs(r80['pm'] - exp80) < 1e-4 and r80['ok'] is False
       and abs(r400['pm'] - exp400) < 1e-4 and r400['ok'] is False
       and abs(r1000['pm'] - exp1000) < 1e-4 and r1000['ok'] is True
       and r20['pm'] > r80['pm'] > r400['pm'] > r1000['pm']
       and math_res['rSteady']['pm'] < 1e-6 and math_res['rSteady']['ok'] is True
       and math_res['rWide']['pm'] > 1.0 and math_res['rWide']['ok'] is False,
       'scsPm matches exact 4.3429*sd/(mean*sqrt(n/4)) formula, shrinks with length, and marks ok below 0.10 LU',
       {'r20': r20, 'exp20': round(exp20, 4), 'r80': r80, 'r1000': r1000, 'exp1000': round(exp1000, 4), 'wide': math_res['rWide']})

    ok(math_res['c1'] is not None and math_res['c2'] is not None
       and abs(math_res['c2']['pm'] - math_res['c1']['pm']) < 1e-9
       and math_res['c3'] is not None and math_res['c3']['pm'] < 1e-6 and math_res['c3']['ok'] is True,
       'scsPm caches for 500 ms and recomputes once the 500 ms window expires',
       {'c1': math_res['c1'], 'c2': math_res['c2'], 'c3': math_res['c3']})

    # 3. scsDraw formatting bands, colours, and msuBig positioning geometry
    draw_res = J(R, r"""(()=>{
      const norm = col => {
        const cv = document.createElement('canvas').getContext('2d');
        cv.fillStyle = col;
        return String(cv.fillStyle).toLowerCase();
      };
      const runCase = P => {
        const cv = document.createElement('canvas');
        cv.width = 260; cv.height = 60;
        const g = cv.getContext('2d');
        const calls = [];
        const _ft = g.fillText;
        g.fillText = function(t, x, y) {
          calls.push({ t: String(t), x: +x.toFixed(2), y: +y.toFixed(2), col: String(g.fillStyle).toLowerCase(), font: g.font });
          return _ft.apply(this, arguments);
        };
        msuBig(g, 8, 18, 'INTEGRATED', -14.0, 'LUFS', MSUC.on, 28, P);
        g.fillText = _ft;
        g.font = '600 28px Inter,system-ui,sans-serif';
        const tw = g.measureText(msuF(-14.0)).width;
        g.font = '9px Inter,system-ui,sans-serif';
        const uw = g.measureText('LUFS').width;
        return { calls, expUx: +(8 + tw + 4 + uw + 6).toFixed(2), expY: 18 + 28 + 1 };
      };
      return {
        normOn: norm(MSUC.on),
        normDim: norm(MSUC.dim),
        unsettled: runCase({ pm: 0.423, ok: false }),
        settled:   runCase({ pm: 0.084, ok: true }),
        edgeLo:    runCase({ pm: 0.099, ok: true }),
        edgeHi:    runCase({ pm: 0.10,  ok: false }),
        oneDec:    runCase({ pm: 1.46,  ok: false }),
        cap10:     runCase({ pm: 10.0,  ok: false }),
        capBig:    runCase({ pm: 12.5,  ok: false }),
        none:      runCase(null)
      };
    })()""")
    def pm_call(case):
        cs = [c for c in case['calls'] if c['t'].startswith('±')]
        return cs[0] if len(cs) == 1 else None
    c_un = pm_call(draw_res['unsettled'])
    c_st = pm_call(draw_res['settled'])
    c_lo = pm_call(draw_res['edgeLo'])
    c_hi = pm_call(draw_res['edgeHi'])
    c_1d = pm_call(draw_res['oneDec'])
    c_10 = pm_call(draw_res['cap10'])
    c_bg = pm_call(draw_res['capBig'])
    ok(c_un is not None and c_un['t'] == '±0.42 LU' and c_un['col'] == draw_res['normDim']
       and 'monospace' in c_un['font'] and '9px' in c_un['font']
       and abs(c_un['x'] - draw_res['unsettled']['expUx']) < 0.2
       and abs(c_un['y'] - draw_res['unsettled']['expY']) < 0.1
       and c_st is not None and c_st['t'] == '±0.08 LU settled' and c_st['col'] == draw_res['normOn']
       and c_lo is not None and c_lo['t'] == '±0.10 LU settled' and c_lo['col'] == draw_res['normOn']
       and c_hi is not None and c_hi['t'] == '±0.10 LU' and c_hi['col'] == draw_res['normDim']
       and c_1d is not None and c_1d['t'] == '±1.5 LU' and c_1d['col'] == draw_res['normDim']
       and c_10 is not None and c_10['t'] == '±9+ LU' and c_10['col'] == draw_res['normDim']
       and c_bg is not None and c_bg['t'] == '±9+ LU' and c_bg['col'] == draw_res['normDim']
       and pm_call(draw_res['none']) is None,
       'scsDraw formats ±0.42 LU, ±0.08 LU settled (green), ±1.5 LU, ±9+ LU right of LUFS on the same baseline',
       {'un': c_un, 'st': c_st, '1d': c_1d, '10': c_10, 'expUx': draw_res['unsettled']['expUx']})

    # 4. Add a Meter device on Master, save state, and mount its DOM + audio worklet
    setup = J(R, r"""(()=>{
      window.__scl1Save = {
        tracks: S.tracks,
        mfx: (S.mfx || []).slice(),
        bpm: S.bpm,
        loop: S.loop,
        loopA: S.loopA,
        loopB: S.loopB,
        selT,
        scPm: UI.scPm,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan
      };
      ensureCtx();
      // Create a 10 s 440 Hz stereo audio buffer alternating -18 dBFS and -12 dBFS every 0.5 s
      const sr = ctx.sampleRate;
      const len = Math.floor(sr * 10);
      const ab = ctx.createBuffer(2, len, sr);
      const L = ab.getChannelData(0), R = ab.getChannelData(1);
      for (let i = 0; i < len; i++) {
        const sec = i / sr;
        const amp = (Math.floor(sec * 2) % 2 === 0) ? 0.125 : 0.25;
        const v = amp * Math.sin(2 * Math.PI * 440 * sec);
        L[i] = v; R[i] = v;
      }
      BUFS.set('scl1_buf', { buf: ab, peaks: peaks(ab) });
      const tr = mkTrack('audio', null, 'SC-L1 Tone', '#4cc9f0');
      tr.vol = 1;
      tr.clips = [{ id: 'scl1_c1', start: 0, len: 20, buf: 'scl1_buf', dur: ab.duration, off: 0, gain: 0, name: 'Tone' }];
      S.tracks = [tr];
      S.bpm = 120;
      S.loop = true;
      S.loopA = 0;
      S.loopB = 20;
      const mf = mkFx('measure');
      mf.p.view = 'over';
      mf.p.tgt = 'spot';
      S.mfx = (S.mfx || []).concat([mf]);
      syncMaster();
      syncGraph();
      selectTrack('__m');
      renderFx();
      window.__scl1Fid = mf.id;
      const dv = document.querySelector(`.dev[data-id="${mf.id}"]`);
      const cv = dv && dv.querySelector('canvas.viz[data-t="measure"]');
      const rst = dv && dv.querySelector('[data-nact="reset"]');
      const X = MFXM.get(mf.id);
      return {
        fid: mf.id,
        hasDev: !!dv,
        hasCv: !!cv,
        hasResetBtn: !!rst,
        hasNode: !!(X && X.w),
        vizMatches: vizInst(mf) === X
      };
    })()""")
    ok(setup['hasDev'] and setup['hasCv'] and setup['hasResetBtn'] and setup['hasNode'] and setup['vizMatches'],
       'Meter device mounts on Master with canvas, Reset button, and MFXM audio instance', setup)
    fid = setup['fid']

    # Wait for al-meter worklet to finish loading on ctx
    pg.wait_for_function(
        "fid => AudioLab.run(`(()=>{const X=MFXM.get('${fid}');return !!(ctx&&ctx._wl&&X&&X.w&&X.w.node)})()`)",
        arg=fid,
        timeout=15000,
    )

    # 5. Live Master Meter playback: play tone -> real al-meter fills hM -> ±... LU appears
    R("UI.scPm = true; stop(); pos = 0; start();")
    pg.wait_for_function(
        "fid => AudioLab.run(`(()=>{const X=MFXM.get('${fid}');if(X)X._pmT=0;return !!(X&&X.hn>=24&&X.I>-69&&scsPm(X))})()`)",
        arg=fid,
        timeout=60000,
    )
    live_pm = J(R, f"(()=>{{const X=MFXM.get({json.dumps(fid)});if(X)X._pmT=0;const P=scsPm(X);return {{hn:X?X.hn:0,I:X?+X.I.toFixed(2):null,P}}}} )()")
    live_draw = spy_msu(R, {'fid': fid, 'view': 'over'})
    R("stop();")
    ok(live_pm['hn'] >= 24 and live_pm['I'] is not None and live_pm['I'] > -69
       and live_pm['P'] is not None and live_pm['P']['pm'] >= 0
       and len(live_draw['scsCalls']) == 1 and len(live_draw['pmTexts']) == 1
       and live_draw['pmTexts'][0]['t'].startswith('±') and ' LU' in live_draw['pmTexts'][0]['t'],
       'live playback through Master Meter accumulates gated blocks and draws ±... LU next to INTEGRATED',
       {'live': live_pm, 'pmText': live_draw['pmTexts']})

    R("stop()")  # API 7 Dec: playback left running let the live meter overwrite the staged histories below
    pg.wait_for_timeout(600)
    # 6. Reset button clears the settling read-out until at least 20 blocks are measured again
    pg.locator(f'.dev[data-id="{fid}"] [data-nact="reset"]').click()
    pg.evaluate(WAIT_FRAME)
    after_rst = J(R, f"(()=>{{const X=MFXM.get({json.dumps(fid)});return {{hn:X.hn,I:X.I,pm:scsPm(X)}}}})()")
    rst_draw = spy_msu(R, {'fid': fid, 'view': 'over'})
    ok(after_rst['hn'] <= 5 and after_rst['I'] == -70 and after_rst['pm'] is None
       and len(rst_draw['scsCalls']) == 0 and len(rst_draw['pmTexts']) == 0,
       'clicking Meter Reset button clears integrated loudness and hides the plus-minus read-out',
       {'after_rst': after_rst, 'pmTexts': rst_draw['pmTexts']})

    # 19 blocks after reset: still hidden; 20th block: reappears unsettled
    vals_19 = [-14.0 if i % 2 == 0 else -11.0 for i in range(19)]
    vals_20 = [-14.0 if i % 2 == 0 else -11.0 for i in range(20)]
    vals_1000 = [-14.0 if i % 2 == 0 else -11.0 for i in range(1000)]

    set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_19})
    d19 = spy_msu(R, {'fid': fid, 'view': 'over'})
    set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_20})
    d20 = spy_msu(R, {'fid': fid, 'view': 'over'})
    set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_1000})
    d1000 = spy_msu(R, {'fid': fid, 'view': 'over'})
    ok(len(d19['pmTexts']) == 0
       and len(d20['pmTexts']) == 1 and d20['pmTexts'][0]['t'] == '±0.65 LU'
       and d20['pmTexts'][0]['col'] == d20['normDim']
       and len(d1000['pmTexts']) == 1 and d1000['pmTexts'][0]['t'] == '±0.09 LU settled'
       and d1000['pmTexts'][0]['col'] == d1000['normOn'],
       'after Reset: hidden at 19 blocks, shows dim ±0.65 LU at 20 blocks, shrinks to green ±0.09 LU settled at 1000 blocks',
       {'d19': d19['pmTexts'], 'd20': d20['pmTexts'], 'd1000': d1000['pmTexts']})

    # 7. Meter views: Overview ('over') and Loudness ('loud') draw it; Minimal ('mini') omits it
    d_loud = spy_msu(R, {'fid': fid, 'view': 'loud'})
    d_mini = spy_msu(R, {'fid': fid, 'view': 'mini'})
    ok(len(d_loud['scsCalls']) == 1 and len(d_loud['pmTexts']) == 1
       and d_loud['pmTexts'][0]['t'] == '±0.09 LU settled'
       and d_loud['pmTexts'][0]['col'] == d_loud['normOn']
       and d_loud['lufsText'] is not None and d_loud['pmTexts'][0]['x'] > d_loud['lufsText']['x']
       and abs(d_loud['pmTexts'][0]['y'] - d_loud['lufsText']['y']) < 0.5
       and len(d_mini['scsCalls']) == 0 and len(d_mini['pmTexts']) == 0,
       'Loudness view draws settling read-out right of LUFS; Minimal view omits it',
       {'loud': d_loud['pmTexts'], 'lufs': d_loud['lufsText'], 'miniCalls': len(d_mini['scsCalls'])})

    # Real canvas pixels: green settled text visibly paints pixels right of LUFS when UI.scPm=true vs false
    pix = J(R, f"""(()=>{{
      const f = (S.mfx || []).find(q => q.id === {json.dumps(fid)});
      const X = MFXM.get(f.id);
      f.p.view = 'loud';
      const render = on => {{
        UI.scPm = on;
        X._pmT = 0;
        const cv = document.createElement('canvas');
        cv.width = MSUW.loud; cv.height = 220;
        cv.style.width = MSUW.loud + 'px';
        const g = cv.getContext('2d');
        msuDraw(g, MSUW.loud, 220, f, X);
        // Strip right of 'LUFS' along the INTEGRATED baseline (x 80..240, y 24..58)
        return g.getImageData(80, 24, 160, 34).data;
      }};
      const a = render(true);
      const b = render(false);
      UI.scPm = true;
      let changed = 0, green = 0;
      for (let i = 0; i < a.length; i += 4) {{
        const diff = Math.abs(a[i] - b[i]) + Math.abs(a[i+1] - b[i+1]) + Math.abs(a[i+2] - b[i+2]);
        if (diff > 20) {{
          changed++;
          if (a[i+1] > a[i] + 25 && a[i+1] > 100) green++;
        }}
      }}
      return {{ changed, green }};
    }})()""")
    ok(pix['changed'] >= 25 and pix['green'] >= 15,
       'settled plus-minus visibly paints green pixels right of LUFS on the Meter canvas (UI.scPm on vs off)', pix)

    # 8. Settings > Appearance > Density and motion > "Settling plus-minus on loudness" (#scPmChk)
    R("openSettings('appearance')")
    pg.wait_for_selector('#scPmChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scPmChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : ''
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors')
       and 'Settling plus-minus on loudness' in chk_info['rowText'],
       'Settings > Appearance shows "Settling plus-minus on loudness" checked by default', chk_info)

    pg.locator('#scPmChk').scroll_into_view_if_needed()
    pg.locator('#scPmChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scPm===false",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    off_state = J(R, f"({{ui: UI.scPm, on: scsOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{{}}').scPm, pm: scsPm(MFXM.get({json.dumps(fid)}))}})")
    off_over = spy_msu(R, {'fid': fid, 'view': 'over'})
    off_loud = spy_msu(R, {'fid': fid, 'view': 'loud'})
    ok(off_state['ui'] is False and off_state['on'] is False and off_state['ls'] is False
       and off_state['pm'] is None
       and len(off_over['pmTexts']) == 0 and len(off_loud['pmTexts']) == 0,
       'unchecking #scPmChk saves UI.scPm=false and hides the settling read-out in Overview and Loudness',
       {'state': off_state, 'over': off_over['pmTexts'], 'loud': off_loud['pmTexts']})

    # Re-check via the real Settings checkbox
    R("openSettings('appearance')")
    pg.wait_for_selector('#scPmChk', state='visible', timeout=8000)
    pg.locator('#scPmChk').scroll_into_view_if_needed()
    pg.locator('#scPmChk').check()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scPm===true",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_1000})
    on_state = J(R, f"({{ui: UI.scPm, on: scsOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{{}}').scPm}})")
    on_loud = spy_msu(R, {'fid': fid, 'view': 'loud'})
    ok(on_state['ui'] is True and on_state['on'] is True and on_state['ls'] is True
       and len(on_loud['pmTexts']) == 1 and on_loud['pmTexts'][0]['t'] == '±0.09 LU settled',
       're-checking #scPmChk saves UI.scPm=true and restores the settling read-out',
       {'state': on_state, 'loud': on_loud['pmTexts']})

    # 9. Light performance mode (pmSetStop(1)) and Light theme compatibility
    R("if(typeof pmSetStop==='function')pmSetStop(1);")
    pg.evaluate(WAIT_FRAME)
    lite_on = J(R, "!!UI.lite")
    set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_1000})
    lite_loud = spy_msu(R, {'fid': fid, 'view': 'loud'})
    ok(lite_on and len(lite_loud['pmTexts']) == 1 and lite_loud['pmTexts'][0]['t'] == '±0.09 LU settled',
       'Light performance mode (pmSetStop(1)) keeps the settling read-out working',
       {'lite': lite_on, 'pmTexts': lite_loud['pmTexts']})
    R(r"""(()=>{
      const q = window.__scl1Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__scl1PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')")
        pg.evaluate(WAIT_FRAME)
        set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_20})
        ltm_un = spy_msu(R, {'fid': fid, 'view': 'loud'})
        set_hist(R, {'fid': fid, 'I': -12.5, 'vals': vals_1000})
        ltm_st = spy_msu(R, {'fid': fid, 'view': 'loud'})
        ok(len(ltm_un['pmTexts']) == 1 and ltm_un['pmTexts'][0]['t'] == '±0.65 LU'
           and ltm_un['pmTexts'][0]['col'] == ltm_un['normDim']
           and len(ltm_st['pmTexts']) == 1 and ltm_st['pmTexts'][0]['t'] == '±0.09 LU settled'
           and ltm_st['pmTexts'][0]['col'] == ltm_st['normOn'],
           'Light theme renders unsettled and settled plus-minus read-outs cleanly',
           {'un': ltm_un['pmTexts'], 'st': ltm_st['pmTexts']})
        R("if(window.__scl1PrevTm&&window.__scl1PrevTm.id)lfTmPick(window.__scl1PrevTm.id,window.__scl1PrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    # Restore saved song and UI state
    R(r"""(()=>{
      const q = window.__scl1Save;
      if (!q) return;
      stop();
      S.tracks = q.tracks;
      S.mfx = q.mfx;
      S.bpm = q.bpm;
      S.loop = q.loop;
      S.loopA = q.loopA;
      S.loopB = q.loopB;
      selT = q.selT;
      UI.scPm = q.scPm;
      BUFS.delete('scl1_buf');
      syncMaster();
      syncGraph();
      renderFx();
    })()""")

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
