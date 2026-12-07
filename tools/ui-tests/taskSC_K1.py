#!/usr/bin/env python3
# for: v0.904 (task GEM-9; API 7 Dec: no index.html commit names GEM-9, so the gate skipped this test)
# target: task SC-K1 (X11 scale bars on waveforms)
"""Task SC-K1 (lane G, science look: X11 scale bars on waveforms):
   - On a selected (selC / SELCS) or hovered (hovC) audio clip with loaded audio
     (srcView(c)), tall enough (G.bh >= 44) and wide enough (G.w >= 150), draws
     a time scale bar in 1-2-5 round steps (40..110 px, formatted ms / s / min)
     and a 6 dB vertical level bar (vl = 10^(gain/20) * hch / 4, shown when
     7 <= vl <= 0.45 * G.bh) in the bottom-right corner using TH.ruler backdrop
     (alpha 0.78) and LOOK.unit foreground (alpha 0.92).
   - Both bars follow zoom (V.ppb), the song's tempo map at c.start (secOf),
     track height (V.th), mono vs stereo channel height, and clip gain (c.gain).
   - Nothing is drawn at rest, on note clips, on clips without loaded audio,
     or on narrow / short clips.
   - Settings > Appearance > Density and motion > "Scale bars on waveforms"
     (#scBarsChk, UI.scBars, STX id 'scbars') switches them off/on and persists
     to localStorage. Also checks Light performance mode (pmSetStop(1)) and
     Light theme compatibility.
   python3 tools/ui-tests/taskSC_K1.py [index.html] [out dir]"""
import sys, os, json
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

SPY_SCB_JS = r"""(()=>{
  const _orig = scbBar;
  const calls = [];
  const norm = col => {
    const cv = document.createElement('canvas').getContext('2d');
    cv.fillStyle = col;
    return String(cv.fillStyle).toLowerCase();
  };
  const normUnit = norm(LOOK.unit);
  const normRuler = norm(TH.ruler);
  scbBar = function(g, t, c, G, w) {
    const texts = [], rects = [];
    const _ft = g.fillText, _fr = g.fillRect;
    g.fillText = function(txt, x, y) {
      texts.push({
        t: String(txt),
        x: +x.toFixed(2),
        y: +y.toFixed(2),
        fill: String(g.fillStyle).toLowerCase(),
        alpha: +g.globalAlpha.toFixed(3)
      });
      return _ft.apply(this, arguments);
    };
    g.fillRect = function(x, y, rw, rh) {
      rects.push({
        x: +x.toFixed(2),
        y: +y.toFixed(2),
        w: +rw.toFixed(2),
        h: +rh.toFixed(2),
        fill: String(g.fillStyle).toLowerCase(),
        alpha: +g.globalAlpha.toFixed(3)
      });
      return _fr.apply(this, arguments);
    };
    try { return _orig.apply(this, arguments); }
    finally {
      g.fillText = _ft;
      g.fillRect = _fr;
      calls.push({
        cid: c.id,
        notes: !!c.notes,
        w: +G.w.toFixed(2),
        bh: +G.bh.toFixed(2),
        texts,
        rects
      });
    }
  };
  try { CLC.clear(); UVT.force = 1; drawArr(); }
  finally { scbBar = _orig; }
  return {
    calls,
    drawn: calls.filter(x => x.texts.length || x.rects.length),
    normUnit,
    normRuler,
    dpx: DPX,
    ppb: V.ppb,
    th: V.th,
    bpm: S.bpm
  };
})()"""

def find_call(spy, cid):
    for item in spy['calls']:
        if item['cid'] == cid:
            return item
    return None

def parse_bars(item):
    """Split a spied scbBar call's rects/texts into backdrop, time bar, and 6 dB bar."""
    if not item:
        return None
    texts = item['texts']
    rects = item['rects']
    bg = rects[0] if rects else None
    fg = rects[1:]
    time_txt = next((x for x in texts if x['t'] != '6 dB'), None)
    db_txt = next((x for x in texts if x['t'] == '6 dB'), None)
    # Time bar draws 3 rects: horizontal bar (w=bw, h=hp) + 2 vertical end caps (w=hp, h=6).
    # 6 dB bar draws 3 rects: vertical bar (w=hp, h=vl) + 2 horizontal end caps (w=5, h=hp).
    time_rects = fg[:3]
    db_rects = fg[3:6]
    return {
        'bg': bg,
        'fg': fg,
        'time_txt': time_txt,
        'db_txt': db_txt,
        'time_w': time_rects[0]['w'] if len(time_rects) >= 1 else None,
        'time_caps': [r['h'] for r in time_rects[1:3]],
        'db_h': db_rects[0]['h'] if len(db_rects) >= 1 else None,
        'db_caps': [r['w'] for r in db_rects[1:3]],
        'texts': [x['t'] for x in texts],
        'rect_count': len(rects),
    }

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. Registration, defaults, and Settings metadata
    reg = J(R, r"""(()=>{
      const row = typeof STX === 'object' && STX.get ? STX.get('scbars') : null;
      const chk = document.getElementById('scBarsChk');
      const gridChk = document.getElementById('scGridChk');
      return {
        hasFn: typeof scbOn === 'function' && typeof scbBar === 'function',
        scbOn: typeof scbOn === 'function' ? scbOn() : null,
        uiVal: UI.scBars,
        safeHas: typeof XT_SAFE === 'object' && Array.isArray(XT_SAFE.K) && XT_SAFE.K.includes('scBars'),
        stx: row ? { id: row.id, k: row.k, c: row.c, b: row.b, ap: row.ap, l: row.l } : null,
        chkExists: !!chk,
        chkDefault: !!(chk && chk.checked),
        afterGrid: !!(chk && gridChk && gridChk.closest('.row') && gridChk.closest('.row').nextElementSibling === chk.closest('.row'))
      };
    })()""")
    ok(reg['hasFn'] and reg['scbOn'] is True and reg['safeHas']
       and reg['stx'] is not None and reg['stx']['k'] == 'UI.scBars'
       and reg['stx']['c'] == '#scBarsChk' and reg['stx']['b'] == 'Density and motion'
       and reg['chkExists'] and reg['chkDefault'] and reg['afterGrid'],
       'scbOn/scbBar, STX row scbars, XT_SAFE key scBars, and #scBarsChk default on', reg)

    # Save current song/view/UI state and build synthetic mono/stereo audio + note fixtures
    setup = J(R, r"""(()=>{
      window.__sck1Save = {
        tracks: S.tracks,
        bpm: S.bpm,
        tempo: JSON.parse(JSON.stringify(S.tempo || [])),
        tempoRamp0: S.tempoRamp0,
        vx: V.x, vy: V.y, ppb: V.ppb, th: V.th,
        selT, selC,
        selcs: [...SELCS],
        hovC,
        tracksRight: UI.tracksRight,
        tempoLane: UI.tempoLane,
        bootf: BOOTF,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan,
        scBars: UI.scBars
      };
      ensureCtx();
      const sr = ctx.sampleRate || 48000;
      const len = Math.round(sr * 2);
      const bMono = ctx.createBuffer(1, len, sr);
      const ch0 = bMono.getChannelData(0);
      for (let i = 0; i < len; i++) ch0[i] = 0.7 * Math.sin(2 * Math.PI * 220 * i / sr);
      const idMono = 'sck1_buf_mono';
      BUFS.set(idMono, { buf: bMono, peaks: peaks(bMono) });

      const bStereo = ctx.createBuffer(2, len, sr);
      const l = bStereo.getChannelData(0), r = bStereo.getChannelData(1);
      for (let i = 0; i < len; i++) {
        l[i] = 0.7 * Math.sin(2 * Math.PI * 220 * i / sr);
        r[i] = 0.5 * Math.cos(2 * Math.PI * 330 * i / sr);
      }
      const idStereo = 'sck1_buf_stereo';
      BUFS.set(idStereo, { buf: bStereo, peaks: peaks(bStereo) });

      const tAud = mkTrack('audio', null, 'SC-K1 Audio', '#3b82f6');
      tAud.id = 'sck1_t_aud';
      const cMono = { id: 'sck1_c_mono', name: 'Mono Wave', start: 0, len: 8, off: 0, gain: 0, fi: 0, fo: 0, buf: idMono };
      const cStereo = { id: 'sck1_c_stereo', name: 'Stereo Wave', start: 10, len: 8, off: 0, gain: 0, fi: 0, fo: 0, buf: idStereo };
      tAud.clips = [cMono, cStereo];

      const pKey = Object.keys(PRESETS)[0];
      const tNote = mkTrack('inst', pKey, 'SC-K1 Notes', '#a855f7');
      tNote.id = 'sck1_t_note';
      const cNote = { id: 'sck1_c_note', name: 'MIDI Clip', start: 0, len: 8, notes: [{ s: 0, l: 4, p: 60, v: 0.8 }] };
      const cMissing = { id: 'sck1_c_missing', name: 'Missing Audio', start: 10, len: 8, off: 0, gain: 0, fi: 0, fo: 0, buf: 'sck1_no_such_buf' };
      tNote.clips = [cNote, cMissing];

      S.tracks = [tAud, tNote];
      S.bpm = 120;
      S.tempo = [];
      S.tempoRamp0 = false;
      S.tempoV = (S.tempoV || 0) + 1;
      UI.tracksRight = false;
      UI.tempoLane = false;
      UI.scBars = true;
      BOOTF = null;
      V.x = 0; V.y = 0; V.ppb = 50; V.th = 80;
      selT = tAud.id;
      selC = null;
      SELCS.clear();
      hovC = null;
      CLC.clear();
      UVT.force = 1;
      renderHeaders();
      dirty = true;
      drawArr();
      const gMono = clipGeom(0, cMono);
      const gStereo = clipGeom(0, cStereo);
      const gNote = clipGeom(1, cNote);
      return {
        monoPeakCh: BUFS.get(idMono).peaks.ch.length,
        stereoPeakCh: BUFS.get(idStereo).peaks.ch.length,
        gMono: { x: gMono.x, y: gMono.y, w: gMono.w, h: gMono.h, bh: gMono.bh },
        gStereo: { x: gStereo.x, w: gStereo.w, bh: gStereo.bh },
        gNote: { x: gNote.x, w: gNote.w, bh: gNote.bh }
      };
    })()""")
    ok(setup['monoPeakCh'] == 1 and setup['stereoPeakCh'] == 2
       and setup['gMono']['w'] >= 150 and setup['gMono']['bh'] >= 44,
       'synthetic mono/stereo audio and note clip fixtures ready (G.w>=150, G.bh>=44)', setup)

    # 2. Rest state: nothing drawn when neither selected nor hovered
    rest = J(R, SPY_SCB_JS)
    ok(len(rest['calls']) >= 4 and len(rest['drawn']) == 0,
       'nothing is drawn at rest (no selected or hovered clip)',
       {'calls': len(rest['calls']), 'drawn': len(rest['drawn'])})

    # 3. Selected mono audio clip at 120 BPM, V.ppb=50, V.th=80 -> "500 ms" + "6 dB"
    R("selC='sck1_c_mono';SELCS.clear();hovC=null;")
    sel_spy = J(R, SPY_SCB_JS)
    sel_item = find_call(sel_spy, 'sck1_c_mono')
    sel_bars = parse_bars(sel_item)
    exp_vl_mono = (setup['gMono']['bh'] - 4) / 4.0
    ok(len(sel_spy['drawn']) == 1 and sel_bars is not None
       and sel_bars['time_txt'] is not None and sel_bars['time_txt']['t'] == '500 ms'
       and sel_bars['time_w'] == 50
       and sel_bars['time_caps'] == [6, 6]
       and sel_bars['db_txt'] is not None and sel_bars['db_txt']['t'] == '6 dB'
       and abs(sel_bars['db_h'] - exp_vl_mono) < 0.05
       and sel_bars['db_caps'] == [5, 5],
       'selected mono audio clip at 120 BPM / 50 ppb draws "500 ms" (50 px) and "6 dB" bars with end caps',
       {'bars': sel_bars, 'expVl': round(exp_vl_mono, 3)})

    # Colours and alphas: TH.ruler backdrop at 0.78, LOOK.unit foreground at 0.92
    fg_fills_ok = all(r['fill'] == sel_spy['normUnit'] and abs(r['alpha'] - 0.92) < 0.01 for r in sel_bars['fg'])
    txt_fills_ok = all(t['fill'] == sel_spy['normUnit'] and abs(t['alpha'] - 0.92) < 0.01 for t in sel_item['texts'])
    bg_ok = (sel_bars['bg'] is not None
             and sel_bars['bg']['fill'] == sel_spy['normRuler']
             and abs(sel_bars['bg']['alpha'] - 0.78) < 0.01)
    ok(bg_ok and fg_fills_ok and txt_fills_ok,
       'backdrop uses TH.ruler (alpha 0.78) and bars/labels use LOOK.unit (alpha 0.92)',
       {'bg': sel_bars['bg'], 'unit': sel_spy['normUnit'], 'ruler': sel_spy['normRuler'],
        'fgOk': fg_fills_ok, 'txtOk': txt_fills_ok})

    # Real arrangement canvas pixels in clip's bottom-right differ between scBars on vs off
    pix_diff = J(R, r"""(()=>{
      const c = S.tracks[0].clips[0];
      const G = clipGeom(0, c);
      selC = c.id; SELCS.clear(); hovC = null;
      const sample = () => {
        CLC.clear(); UVT.force = 1; drawArr();
        const g = arr.getContext('2d');
        const sx = Math.max(0, Math.floor((G.x + G.w - 150) * DPX));
        const sy = Math.max(0, Math.floor((G.y + G.h - 32) * DPX));
        const sw = Math.max(4, Math.min(arr.width - sx, Math.ceil(150 * DPX)));
        const sh = Math.max(4, Math.min(arr.height - sy, Math.ceil(32 * DPX)));
        return g.getImageData(sx, sy, sw, sh).data;
      };
      UI.scBars = true;
      const a = sample();
      UI.scBars = false;
      const b = sample();
      UI.scBars = true;
      CLC.clear(); UVT.force = 1; drawArr();
      let changed = 0;
      for (let i = 0; i < a.length; i += 4) {
        if (Math.abs(a[i] - b[i]) + Math.abs(a[i+1] - b[i+1]) + Math.abs(a[i+2] - b[i+2]) > 8) changed++;
      }
      return { changed, total: a.length / 4 };
    })()""")
    ok(pix_diff['changed'] >= 40,
       'scale bars visibly paint pixels in the selected audio clip bottom-right on the arrangement canvas',
       pix_diff)

    # 4. Multi-selection via SELCS (with selC=null) also draws bars
    R("selC=null;SELCS.clear();SELCS.add('sck1_c_mono');hovC=null;")
    multi_spy = J(R, SPY_SCB_JS)
    multi_bars = parse_bars(find_call(multi_spy, 'sck1_c_mono'))
    ok(multi_bars is not None and multi_bars['texts'] == ['500 ms', '6 dB'],
       'audio clip selected via SELCS (multi-select) also shows both scale bars',
       multi_bars['texts'] if multi_bars else None)

    # 5. Real pointer hover shows bars; moving away clears them
    R("selC=null;SELCS.clear();hovC=null;CLC.clear();UVT.force=1;drawArr();")
    pg.evaluate(WAIT_FRAME)
    pts = J(R, r"""(()=>{
      const c = S.tracks[0].clips[0];
      const G = clipGeom(0, c);
      const r = arr.getBoundingClientRect();
      return {
        clipX: r.left + (G.x + G.w * 0.5) * ZOOM,
        clipY: r.top + (G.by + G.bh * 0.5) * ZOOM,
        awayX: r.left + (G.x + G.w + 20) * ZOOM,
        awayY: r.top + (G.by + G.bh * 0.5) * ZOOM
      };
    })()""")
    pg.mouse.move(pts['clipX'], pts['clipY'])
    pg.evaluate(WAIT_FRAME)
    hov_id = J(R, "hovC")
    hov_spy = J(R, SPY_SCB_JS)
    hov_bars = parse_bars(find_call(hov_spy, 'sck1_c_mono'))
    ok(hov_id == 'sck1_c_mono' and hov_bars is not None and hov_bars['texts'] == ['500 ms', '6 dB'],
       'real pointer hover over unselected audio clip sets hovC and draws scale bars',
       {'hovC': hov_id, 'texts': hov_bars['texts'] if hov_bars else None})

    pg.mouse.move(pts['awayX'], pts['awayY'])
    pg.evaluate(WAIT_FRAME)
    away_id = J(R, "hovC")
    away_spy = J(R, SPY_SCB_JS)
    ok(away_id is None and len(away_spy['drawn']) == 0,
       'moving pointer away from unselected clip clears hovC and removes scale bars',
       {'hovC': away_id, 'drawn': len(away_spy['drawn'])})

    # 6. Zoom levels: 1-2-5 round steps in [40, 110] px (ms, s, min)
    zoom_cases = [
        (250.0, 8,   '100 ms', 50),
        (100.0, 8,   '200 ms', 40),
        (50.0,  8,   '500 ms', 50),
        (25.0,  16,  '1 s',    50),
        (12.5,  24,  '2 s',    50),
        (5.0,   60,  '5 s',    50),
        (0.5,   500, '1 min',  60),
    ]
    zoom_res = []
    for ppb, clen, exp_lbl, exp_bw in zoom_cases:
        R(f"V.x=0;V.ppb={ppb};S.tracks[0].clips[0].len={clen};selC='sck1_c_mono';SELCS.clear();hovC=null;")
        z_spy = J(R, SPY_SCB_JS)
        z_bars = parse_bars(find_call(z_spy, 'sck1_c_mono'))
        got_lbl = z_bars['time_txt']['t'] if (z_bars and z_bars['time_txt']) else None
        got_bw = z_bars['time_w'] if z_bars else None
        zoom_res.append({
            'ppb': ppb, 'got': got_lbl, 'exp': exp_lbl, 'bw': got_bw, 'expBw': exp_bw,
            'ok': got_lbl == exp_lbl and got_bw == exp_bw and 40 <= (got_bw or 0) <= 110
        })
    ok(all(x['ok'] for x in zoom_res),
       'zooming across ms, s, and min scales picks exact 1-2-5 round steps in 40..110 px',
       zoom_res)

    # Restore cMono len=8, V.ppb=50
    R("V.x=0;V.ppb=50;S.tracks[0].clips[0].len=8;")

    # 7. Tempo and tempo map sensitivity (secOf(c.start + 1) - secOf(c.start))
    R("S.bpm=60;S.tempo=[];S.tempoV=(S.tempoV||0)+1;selC='sck1_c_mono';")
    t60_bars = parse_bars(find_call(J(R, SPY_SCB_JS), 'sck1_c_mono'))
    ok(t60_bars is not None and t60_bars['time_txt']['t'] == '1 s' and t60_bars['time_w'] == 50,
       'halving tempo to 60 BPM doubles beat duration so time scale bar updates from "500 ms" to "1 s"',
       t60_bars['time_txt'] if t60_bars else None)

    R("S.bpm=120;S.tempo=[{b:0,bpm:120,ramp:false},{b:8,bpm:240,ramp:false}];S.tempoV=(S.tempoV||0)+1;selC=null;SELCS.clear();SELCS.add('sck1_c_mono');SELCS.add('sck1_c_stereo');")
    tmap_spy = J(R, SPY_SCB_JS)
    tm_b0 = parse_bars(find_call(tmap_spy, 'sck1_c_mono'))
    tm_b10 = parse_bars(find_call(tmap_spy, 'sck1_c_stereo'))
    ok(tm_b0 is not None and tm_b0['time_txt']['t'] == '500 ms' and tm_b0['time_w'] == 50
       and tm_b10 is not None and tm_b10['time_txt']['t'] == '200 ms' and tm_b10['time_w'] == 40,
       'tempo map read at each clip start: beat 0 (120 BPM) shows "500 ms" while beat 10 (240 BPM) shows "200 ms"',
       {'beat0': tm_b0['time_txt'] if tm_b0 else None, 'beat10': tm_b10['time_txt'] if tm_b10 else None})
    R("S.bpm=120;S.tempo=[];S.tempoV=(S.tempoV||0)+1;")

    # 8. 6 dB level bar: stereo vs mono height and clip gain scaling/bounds
    R("V.th=80;S.tracks[0].clips[0].gain=0;S.tracks[0].clips[1].gain=0;selC=null;SELCS.clear();SELCS.add('sck1_c_mono');SELCS.add('sck1_c_stereo');")
    ms_spy = J(R, SPY_SCB_JS)
    b_mono = parse_bars(find_call(ms_spy, 'sck1_c_mono'))
    b_stereo = parse_bars(find_call(ms_spy, 'sck1_c_stereo'))
    ok(b_mono['db_h'] is not None and b_stereo['db_h'] is not None
       and abs(b_mono['db_h'] / b_stereo['db_h'] - 2.0) < 0.02,
       'stereo clip 6 dB level bar is half the height of mono clip (one channel half-height)',
       {'monoVl': b_mono['db_h'], 'stereoVl': b_stereo['db_h']})

    R("selC='sck1_c_mono';SELCS.clear();S.tracks[0].clips[0].gain=3;")
    b_g3 = parse_bars(find_call(J(R, SPY_SCB_JS), 'sck1_c_mono'))
    exp_g3 = exp_vl_mono * (10 ** (3 / 20))
    ok(b_g3['db_txt'] is not None and abs(b_g3['db_h'] - exp_g3) < 0.05,
       'increasing clip gain (+3 dB) scales the 6 dB vertical bar by 10^(gain/20)',
       {'gotVl': b_g3['db_h'], 'expVl': round(exp_g3, 3)})

    R("S.tracks[0].clips[0].gain=6;")
    b_g6 = parse_bars(find_call(J(R, SPY_SCB_JS), 'sck1_c_mono'))
    R("S.tracks[0].clips[0].gain=-12;")
    b_gm12 = parse_bars(find_call(J(R, SPY_SCB_JS), 'sck1_c_mono'))
    R("S.tracks[0].clips[0].gain=0;")
    ok(b_g6['time_txt'] is not None and b_g6['db_txt'] is None and b_g6['rect_count'] == 4
       and b_gm12['time_txt'] is not None and b_gm12['db_txt'] is None and b_gm12['rect_count'] == 4,
       '6 dB bar hides cleanly when vl > 0.45*G.bh (+6 dB) or vl < 7 px (-12 dB) while time bar stays',
       {'plus6': b_g6['texts'], 'minus12': b_gm12['texts']})

    # 9. Guards: note clips, missing audio buffer, narrow clip (<150 px), short track (bh < 44)
    R("selC=null;SELCS.clear();SELCS.add('sck1_c_note');SELCS.add('sck1_c_missing');hovC=null;")
    guard_nm = J(R, SPY_SCB_JS)
    ok(len(guard_nm['drawn']) == 0,
       'note clips and audio clips without loaded audio draw no scale bars even when selected',
       {'drawn': guard_nm['drawn']})

    R("selC='sck1_c_mono';SELCS.clear();S.tracks[0].clips[0].len=2;V.ppb=50;")
    guard_narrow = J(R, SPY_SCB_JS)
    R("S.tracks[0].clips[0].len=8;")
    ok(len(guard_narrow['drawn']) == 0,
       'narrow audio clip (G.w = 100 < 150 px) draws no scale bars',
       {'w': find_call(guard_narrow, 'sck1_c_mono')['w'], 'drawn': len(guard_narrow['drawn'])})

    # Track height boundary: V.th=59 -> bh=43.5 (<44, hidden), V.th=60 -> bh=44.5 (>=44, shown)
    R("V.th=59;selC='sck1_c_mono';")
    th59 = J(R, SPY_SCB_JS)
    R("V.th=60;selC='sck1_c_mono';")
    th60 = J(R, SPY_SCB_JS)
    R("V.th=80;")
    c59 = find_call(th59, 'sck1_c_mono')
    c60 = find_call(th60, 'sck1_c_mono')
    ok(c59 is not None and c59['bh'] < 44 and len(th59['drawn']) == 0
       and c60 is not None and c60['bh'] >= 44 and len(th60['drawn']) == 1,
       'track height threshold enforces G.bh >= 44 (V.th=59 hidden, V.th=60 shown)',
       {'th59': {'bh': c59['bh'], 'drawn': len(th59['drawn'])},
        'th60': {'bh': c60['bh'], 'drawn': len(th60['drawn'])}})

    # 10. Settings > Appearance > Density and motion > "Scale bars on waveforms" (#scBarsChk)
    R("openSettings('appearance')")
    pg.wait_for_selector('#scBarsChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scBarsChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : ''
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors')
       and 'Scale bars on waveforms' in chk_info['rowText'],
       'Settings > Appearance shows "Scale bars on waveforms" checked by default', chk_info)

    pg.locator('#scBarsChk').scroll_into_view_if_needed()
    pg.locator('#scBarsChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scBars===false",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    off_state = J(R, "({ui: UI.scBars, on: scbOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scBars})")
    R("selC='sck1_c_mono';SELCS.clear();")
    off_spy = J(R, SPY_SCB_JS)
    ok(off_state['ui'] is False and off_state['on'] is False and off_state['ls'] is False
       and len(off_spy['drawn']) == 0,
       'unchecking #scBarsChk sets UI.scBars=false, saves to localStorage, and hides scale bars',
       {'state': off_state, 'drawn': len(off_spy['drawn'])})

    # Re-check via the real Settings checkbox
    R("openSettings('appearance')")
    pg.wait_for_selector('#scBarsChk', state='visible', timeout=8000)
    pg.locator('#scBarsChk').scroll_into_view_if_needed()
    pg.locator('#scBarsChk').check()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scBars===true",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    on_state = J(R, "({ui: UI.scBars, on: scbOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scBars})")
    on_spy = J(R, SPY_SCB_JS)
    on_bars = parse_bars(find_call(on_spy, 'sck1_c_mono'))
    ok(on_state['ui'] is True and on_state['on'] is True and on_state['ls'] is True
       and on_bars is not None and on_bars['texts'] == ['500 ms', '6 dB'],
       're-checking #scBarsChk sets UI.scBars=true, saves to localStorage, and restores scale bars',
       {'state': on_state, 'texts': on_bars['texts'] if on_bars else None})

    # 11. Light performance mode (pmSetStop(1)) and Light theme compatibility
    R("if(typeof pmSetStop==='function')pmSetStop(1);selC='sck1_c_mono';SELCS.clear();SELCS.add('sck1_c_note');")
    pg.evaluate(WAIT_FRAME)
    lite_on = J(R, "!!UI.lite")
    lite_spy = J(R, SPY_SCB_JS)
    lite_aud = parse_bars(find_call(lite_spy, 'sck1_c_mono'))
    lite_note = find_call(lite_spy, 'sck1_c_note')
    ok(lite_on and lite_aud is not None and lite_aud['texts'] == ['500 ms', '6 dB']
       and lite_note is not None and len(lite_note['texts']) == 0 and len(lite_note['rects']) == 0,
       'Light performance mode (pmSetStop(1)) keeps audio scale bars working and note clips untouched',
       {'lite': lite_on, 'aud': lite_aud['texts'] if lite_aud else None,
        'noteDrawn': len(lite_note['texts']) + len(lite_note['rects']) if lite_note else None})
    R(r"""(()=>{
      const q = window.__sck1Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__sck1PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')")
        pg.evaluate(WAIT_FRAME)
        ltm_spy = J(R, SPY_SCB_JS)
        ltm_aud = parse_bars(find_call(ltm_spy, 'sck1_c_mono'))
        ltm_note = find_call(ltm_spy, 'sck1_c_note')
        ltm_ok = (ltm_aud is not None
                  and ltm_aud['texts'] == ['500 ms', '6 dB']
                  and ltm_aud['bg']['fill'] == ltm_spy['normRuler']
                  and all(r['fill'] == ltm_spy['normUnit'] for r in ltm_aud['fg'])
                  and ltm_note is not None and len(ltm_note['texts']) == 0 and len(ltm_note['rects']) == 0)
        ok(ltm_ok,
           'Light theme draws audio scale bars with theme TH.ruler/LOOK.unit and leaves note clips unchanged',
           {'unit': ltm_spy['normUnit'], 'ruler': ltm_spy['normRuler'],
            'aud': ltm_aud['texts'] if ltm_aud else None})
        R("if(window.__sck1PrevTm&&window.__sck1PrevTm.id)lfTmPick(window.__sck1PrevTm.id,window.__sck1PrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    # Restore saved song, buffers, and UI state
    R(r"""(()=>{
      const q = window.__sck1Save;
      if (!q) return;
      S.tracks = q.tracks;
      S.bpm = q.bpm;
      S.tempo = q.tempo;
      S.tempoRamp0 = q.tempoRamp0;
      S.tempoV = (S.tempoV || 0) + 1;
      V.x = q.vx; V.y = q.vy; V.ppb = q.ppb; V.th = q.th;
      selT = q.selT; selC = q.selC;
      SELCS.clear(); for (const id of q.selcs) SELCS.add(id);
      hovC = q.hovC;
      UI.tracksRight = q.tracksRight;
      UI.tempoLane = q.tempoLane;
      UI.scBars = q.scBars;
      BOOTF = q.bootf;
      BUFS.delete('sck1_buf_mono');
      BUFS.delete('sck1_buf_stereo');
      CLC.clear();
      UVT.force = 1;
      renderHeaders();
      dirty = true;
    })()""")

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
