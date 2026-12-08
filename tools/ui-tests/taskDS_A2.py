#!/usr/bin/env python3
# for: task GEM-23
# target: task DS-A2 (lane A, pick AP2 — playhead time flag in tab strip, v0.451 + live fix v0.455 + PX 3a / PR3)
"""Task DS-A2 (lane A, pick AP2 — playhead time flag in the tab strip):
   - Presence, DOM & CSS geometry:
     * dsA2Txt, tmFlag, tmClip, tmRects, tmFlagPaint, phCfg, phSet, pxFlMove exist.
     * #phFlag sits inside #ptabs with <span class="phl"><i></i><b>...</b></span><s>:</s><u>...</u>,
       aria-label="Time Machine", registered in TIPS['#phFlag'], computed width 112 px (live fix
       v0.455), display: grid, pointer-events: none on the outer button and pointer-events: auto on
       its children, with the colon <s> centred inside #phFlag.
   - dsA2Txt(b) formatting contracts:
     * Flat 120 BPM: 0 -> '0 00', negative -> '0 00', 5.5 s -> '0 05', 60 s -> '1 00',
       123 s -> '2 03', 3600 s -> '1:00 00', 3662.5 s -> '1:01 02'.
     * Follows tempo map (secOf) across tempo changes and non-4/4 time signatures cleanly.
   - Alignment & ruler interaction:
     * With the playhead in an open gap of #ptabs (clear of project tabs, #pAdd, #dsStat and
       right-side buttons), #phFlag is visible and unclipped, <b>:<u> matches dsA2Txt(curDisp()),
       and the horizontal centre of <s> aligns with the playhead x within 2 px.
     * Dragging the playhead handle in the ruler moves pos and drags #phFlag with it (colon stays
       aligned on the playhead and time updates).
     * Double-clicking the ruler seeks pos and updates #phFlag immediately.
   - Live playback:
     * Pressing Play advances the playhead across a clear stretch; #phFlag stays visible, rolls
       over to the next second matching dsA2Txt(curDisp()), and tracks the visual playhead x
       (including under the PX 3a compositor Web Animation); Stop ends PXFL.a cleanly and keeps
       #phFlag aligned within 2 px.
   - Off-screen hiding:
     * Scrolling so playhead x < X0 or x > w sets #phFlag.hidden = true; scrolling back restores it.
   - Tab-bar collision hiding & clipping (tmClip):
     * Positioning playhead behind an obstacle in tmRects() hides #phFlag (visibility: hidden).
     * Positioning playhead near an obstacle edge so half of the 112 px flag overlaps it sets
       clipPath: inset(0 ...px 0 ...px) while keeping visibility unhidden.
     * Moving back into the clear gap clears visibility and clipPath.
   - Settings toggle (Settings > Zoom and playhead > "Show the time above the playhead"):
     * Unchecking #phT sets UI.ph.t = false, phCfg().t = false, and hides #phFlag;
       re-checking #phT restores #phFlag immediately.
   - Click opens Time Machine & status dots (tmFlagPaint):
     * Real mouse click on #phFlag > s opens Time Machine (#tmw, TM.open === true); Escape closes it.
     * tmFlagPaint() toggles .pend (TM.pending) and .bad (TM.err) classes and title text.
   - Zoom (0.9), Light performance mode (pmSetStop(1)), Light theme (tm-light), and zero
     console/page errors.
   python3 tools/ui-tests/taskDS_A2.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function dsA2Txt(' not in SRC or 'function tmFlag(' not in SRC:
    print('DS-A2 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsa2i')){"
    "sessionStorage.setItem('dsa2i','1');"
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
            and 'AudioContext' not in m.text
        ):
            logs.append(f"{m.type}: {m.text[:240]}")

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
            if r.request.url.endswith('.html')
            else r.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000)
    pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    return b, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


# Compute the widest clear interval [lo, hi] inside [X0, w] from tmRects() and list real obstacles
FIND_GAPS_JS = r"""(() => {
  try { dsT2Stat(); } catch (e) {}
  TMRC = null;
  const R = tmRects().slice().sort((a, b) => a[0] - b[0]);
  const w = arr.width / ((window.devicePixelRatio || 1) * ZOOM);
  const loBound = X0, hiBound = w;
  const merged = [];
  for (const [a0, b0] of R) {
    const a = Math.max(loBound, a0), b = Math.min(hiBound, b0);
    if (b <= a) continue;
    if (merged.length && a <= merged[merged.length - 1][1]) {
      merged[merged.length - 1][1] = Math.max(merged[merged.length - 1][1], b);
    } else {
      merged.push([a, b]);
    }
  }
  const gaps = [];
  let cur = loBound;
  for (const [a, b] of merged) {
    if (a > cur) gaps.push([cur, a, a - cur]);
    cur = Math.max(cur, b);
  }
  if (hiBound > cur) gaps.push([cur, hiBound, hiBound - cur]);
  gaps.sort((a, b) => b[2] - a[2]);
  return { X0, w, ZOOM, V: { x: V.x, ppb: V.ppb }, TY, RUL, bestGap: gaps[0] || null, gaps, obstacles: merged };
})()"""


SNAP_FLAG_JS = r"""(() => {
  const f = document.getElementById('phFlag');
  const bEl = f ? f.querySelector('b') : null;
  const sEl = f ? f.querySelector('s') : null;
  const uEl = f ? f.querySelector('u') : null;
  const cs = f ? getComputedStyle(f) : null;
  const scs = sEl ? getComputedStyle(sEl) : null;
  const ar = arr.getBoundingClientRect();
  const fr = f ? f.getBoundingClientRect() : null;
  const sr = sEl ? sEl.getBoundingClientRect() : null;
  const beat = curDisp();
  const phCssX = X0 + (beat - V.x) * V.ppb + phCfg().w / 2;
  const phScreenX = ar.left + phCssX * ZOOM;
  const colonScreenX = sr ? sr.left + sr.width / 2 : 0;
  const flagCenterX = fr ? fr.left + fr.width / 2 : 0;
  return {
    exists: !!f,
    inPtabs: !!(f && f.parentElement && f.parentElement.id === 'ptabs'),
    hidden: f ? f.hidden : true,
    aria: f ? f.getAttribute('aria-label') : '',
    bTxt: bEl ? bEl.textContent : '',
    sTxt: sEl ? sEl.textContent : '',
    uTxt: uEl ? uEl.textContent : '',
    expected: dsA2Txt(beat),
    beat: Math.round(beat * 1000) / 1000,
    sec: Math.round(secOf(beat) * 1000) / 1000,
    styleVis: f ? f.style.visibility : '',
    styleClip: f ? f.style.clipPath : '',
    styleLeft: f ? f.style.left : '',
    pend: f ? f.classList.contains('pend') : false,
    bad: f ? f.classList.contains('bad') : false,
    title: f ? f.title : '',
    display: cs ? cs.display : '',
    widthCss: cs ? parseFloat(cs.width) : 0,
    peOuter: cs ? cs.pointerEvents : '',
    peColon: scs ? scs.pointerEvents : '',
    flagW: fr ? Math.round(fr.width * 10) / 10 : 0,
    flagH: fr ? Math.round(fr.height * 10) / 10 : 0,
    phCssX: Math.round(phCssX * 10) / 10,
    phScreenX: Math.round(phScreenX * 10) / 10,
    colonScreenX: Math.round(colonScreenX * 10) / 10,
    flagCenterX: Math.round(flagCenterX * 10) / 10,
    colonErr: Math.round((colonScreenX - phScreenX) * 10) / 10,
    colonInFlagErr: Math.round((colonScreenX - flagCenterX) * 10) / 10,
    pxflActive: !!(typeof PXFL === 'object' && PXFL && PXFL.a),
    zoom: ZOOM,
  };
})()"""


def place_at_css_x(R, pg, target_x, target_beat=None):
    """Set pos (and V.x if target_beat is specified) so the playhead centre lands at target_x."""
    if target_beat is None:
        R(f"(() => {{ pos = Math.max(0, V.x + ({target_x} - X0 - phCfg().w / 2) / V.ppb); TMFX = -1e9; dirty = true; return 0; }})()")
    else:
        R(f"(() => {{ pos = {target_beat}; V.x = pos - ({target_x} - X0 - phCfg().w / 2) / V.ppb; clampV(); TMFX = -1e9; dirty = true; return 0; }})()")
    pg.evaluate(WAIT_FRAME)


with sync_playwright() as p:
    b, pg, R, logs = boot(p)
    try:
        print('version', R("VERSION"))

        # Save baseline UI / song state to restore cleanly at end
        R(r"""(() => {
          window.__dsa2Save = {
            ph: UI.ph ? Object.assign({}, UI.ph) : undefined,
            follow: UI.follow,
            followMode: UI.followMode,
            countIn: UI.countIn,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
            loop: S.loop,
            loopRange: S.loopRange ? Object.assign({}, S.loopRange) : null,
            bpm: S.bpm,
            tempo: S.tempo ? JSON.parse(JSON.stringify(S.tempo)) : null,
            tempoRamp0: S.tempoRamp0,
            sigs: S.sigs ? JSON.parse(JSON.stringify(S.sigs)) : null,
            vx: V.x,
            ppb: V.ppb,
            pos: pos,
          };
          UI.countIn = false;
          UI.ph = Object.assign({}, UI.ph || {}, { t: true });
          saveUI();
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, DOM structure & CSS geometry
        # =====================================================================
        meta = J(R, r"""({
          fns: [
            typeof dsA2Txt,
            typeof tmFlag,
            typeof tmClip,
            typeof tmRects,
            typeof tmFlagPaint,
            typeof phCfg,
            typeof phSet,
            typeof pxFlMove,
          ],
          hasTip: typeof TIPS === 'object' && typeof TIPS['#phFlag'] === 'string' && TIPS['#phFlag'].includes('Time Machine'),
        })""")
        ok(all(x == 'function' for x in meta['fns']) and meta['hasTip'],
           'DS-A2 helpers (dsA2Txt, tmFlag, tmClip, tmRects, tmFlagPaint, phCfg, phSet, pxFlMove) and #phFlag tooltip exist',
           meta)

        gaps_info = J(R, FIND_GAPS_JS)
        ok(gaps_info['bestGap'] is not None and gaps_info['bestGap'][2] >= 140,
           '#ptabs has an open gap >= 140 px wide for an unclipped playhead flag',
           {'bestGap': gaps_info['bestGap'], 'obstacles': gaps_info['obstacles']})

        gap_lo, gap_hi, gap_w = gaps_info['bestGap']
        gap_mid = (gap_lo + gap_hi) / 2.0

        # Place playhead at a clear positive time (29.5 s) right in the middle of the open gap
        R("(() => { V.ppb = 24; return 0; })()")
        beat_29 = J(R, "beatOf(29.5)")
        place_at_css_x(R, pg, gap_mid, beat_29)
        s0 = J(R, SNAP_FLAG_JS)
        ok(s0['exists'] and s0['inPtabs'] and not s0['hidden'] and s0['aria'] == 'Time Machine'
           and s0['display'] == 'grid' and abs(s0['widthCss'] - 112) <= 1
           and s0['peOuter'] == 'none' and s0['peColon'] == 'auto'
           and s0['sTxt'] == ':' and abs(s0['colonInFlagErr']) <= 1.5,
           '#phFlag is in #ptabs, 112 px grid, pointer-events passthrough on shell / auto on children, colon centred',
           {k: s0[k] for k in ('inPtabs', 'hidden', 'aria', 'display', 'widthCss', 'peOuter', 'peColon', 'sTxt', 'colonInFlagErr')})

        ok(s0['styleVis'] == '' and s0['styleClip'] == ''
           and f"{s0['bTxt']} {s0['uTxt']}" == s0['expected']
           and s0['bTxt'] == '0' and s0['uTxt'] == '29'
           and abs(s0['colonErr']) <= 2.0,
           'in clear gap, #phFlag is unclipped, displays exact minutes:seconds ("0:29"), and colon aligns with playhead',
           {k: s0[k] for k in ('bTxt', 'sTxt', 'uTxt', 'expected', 'colonErr', 'styleVis', 'styleClip')})

        # =====================================================================
        # 2. dsA2Txt(b) unit contracts (flat tempo, hours, tempo map, time sigs)
        # =====================================================================
        fmt_res = J(R, r"""(() => {
          const svBpm = S.bpm, svT = S.tempo, svR = S.tempoRamp0, svV = S.tempoV || 0;
          const svS = S.sigs, svSV = S.sigV || 0;
          S.bpm = 120; S.tempo = null; S.tempoRamp0 = false; S.tempoV = svV + 1;
          S.sigs = null; S.sigV = svSV + 1;
          const flat = {
            zero: dsA2Txt(0),
            neg: dsA2Txt(-4),
            s5: dsA2Txt(11),
            m1: dsA2Txt(120),
            m2s3: dsA2Txt(246),
            h1: dsA2Txt(7200),
            h1m1s2: dsA2Txt(7325),
          };
          // Tempo map: 0..8 at 120 BPM (4 s), 8.. at 60 BPM (1 s/beat)
          S.tempo = [{ b: 8, bpm: 60, ramp: false }];
          S.tempoV = svV + 2;
          const tmap = {
            b8: dsA2Txt(8),
            b16: dsA2Txt(16),
            b76: dsA2Txt(76),
          };
          // Non-4/4 time signature (3/4): still formats cleanly using secOf
          S.sigs = [{ b: 0, n: 3, d: 4 }];
          S.sigV = svSV + 2;
          const sig34 = dsA2Txt(16);
          // Restore
          S.bpm = svBpm; S.tempo = svT; S.tempoRamp0 = svR; S.tempoV = svV + 3;
          S.sigs = svS; S.sigV = svSV + 3;
          return { flat, tmap, sig34 };
        })()""")
        ok(fmt_res['flat'] == {
            'zero': '0 00', 'neg': '0 00', 's5': '0 05', 'm1': '1 00',
            'm2s3': '2 03', 'h1': '1:00 00', 'h1m1s2': '1:01 02',
        },
           'dsA2Txt formats 0, negative clamping, seconds, minutes, and hours (h:mm ss) accurately at 120 BPM',
           fmt_res['flat'])
        ok(fmt_res['tmap'] == {'b8': '0 04', 'b16': '0 12', 'b76': '1 12'} and fmt_res['sig34'] == '0 12',
           'dsA2Txt follows tempo map changes (secOf) and handles non-4/4 time signatures cleanly',
           {'tmap': fmt_res['tmap'], 'sig34': fmt_res['sig34']})

        # =====================================================================
        # 3. Ruler interactions: playhead drag & double-click seek
        # =====================================================================
        # Disable loopRange temporarily so playhead drag hits onPh directly
        R("S.loopRange = null; S.loop = false; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        drag_start_x = gap_lo + 64
        drag_end_x = min(gap_hi - 64, drag_start_x + 90)
        if drag_end_x - drag_start_x < 30:
            drag_start_x = gap_lo + 58
            drag_end_x = gap_hi - 58
        beat_drag0 = J(R, "beatOf(24.0)")
        place_at_css_x(R, pg, drag_start_x, beat_drag0)
        s_d0 = J(R, SNAP_FLAG_JS)

        rul_geo = J(R, r"""(() => {
          const r = arr.getBoundingClientRect();
          const phx = X0 + (curDisp() - V.x) * V.ppb;
          return {
            x0: r.left + phx * ZOOM,
            y: r.top + (TY + RUL / 2) * ZOOM,
            x1: r.left + %s * ZOOM,
          };
        })()""" % json.dumps(drag_end_x))

        pg.mouse.move(rul_geo['x0'], rul_geo['y'])
        pg.mouse.down()
        pg.mouse.move(rul_geo['x1'], rul_geo['y'], steps=8)
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        s_d1 = J(R, SNAP_FLAG_JS)
        ok(not s_d1['hidden'] and s_d1['beat'] > s_d0['beat'] + 1.0
           and s_d1['colonScreenX'] > s_d0['colonScreenX'] + 20
           and f"{s_d1['bTxt']} {s_d1['uTxt']}" == s_d1['expected']
           and abs(s_d1['colonErr']) <= 2.5,
           'dragging the playhead in the ruler moves #phFlag along with it and updates time + colon alignment',
           {'b0': s_d0['beat'], 'b1': s_d1['beat'], 'cx0': s_d0['colonScreenX'], 'cx1': s_d1['colonScreenX'],
            'txt': f"{s_d1['bTxt']}:{s_d1['uTxt']}", 'exp': s_d1['expected'], 'err': s_d1['colonErr']})

        # Double-click the ruler back near drag_start_x -> seeks and starts playback (then stop)
        dbl_x = J(R, f"arr.getBoundingClientRect().left + ({drag_start_x}) * ZOOM")
        pg.mouse.dblclick(dbl_x, rul_geo['y'])
        pg.evaluate(WAIT_FRAME)
        R("if (play.on) stop(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        s_dbl = J(R, SNAP_FLAG_JS)
        ok(not s_dbl['hidden'] and s_dbl['beat'] < s_d1['beat'] - 0.5
           and f"{s_dbl['bTxt']} {s_dbl['uTxt']}" == s_dbl['expected']
           and abs(s_dbl['colonErr']) <= 2.5,
           'double-clicking the ruler seeks playhead and updates #phFlag text and position',
           {'b_prev': s_d1['beat'], 'b_now': s_dbl['beat'], 'txt': f"{s_dbl['bTxt']}:{s_dbl['uTxt']}", 'err': s_dbl['colonErr']})

        # =====================================================================
        # 4. Live playback: seconds tick up & colon tracks moving playhead
        # =====================================================================
        R("setFollow(false); S.loop = false; 0")
        beat_play0 = J(R, "beatOf(20.6)")
        play_start_x = gap_lo + 64
        place_at_css_x(R, pg, play_start_x, beat_play0)
        s_p0 = J(R, SNAP_FLAG_JS)
        R("try { ensureCtx(); } catch (e) {} start(); 0")
        pg.wait_for_function("() => AudioLab.run('secOf(curDisp()) >= 21.25')", timeout=15000)
        pg.evaluate(WAIT_FRAME)
        s_p1 = J(R, SNAP_FLAG_JS)
        R("stop(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.evaluate(WAIT_FRAME)
        s_p2 = J(R, SNAP_FLAG_JS)

        ok(not s_p1['hidden'] and s_p1['sec'] >= 21.2
           and f"{s_p0['bTxt']}:{s_p0['uTxt']}" == '0:20'
           and f"{s_p1['bTxt']} {s_p1['uTxt']}" == s_p1['expected']
           and f"{s_p1['bTxt']}:{s_p1['uTxt']}" != '0:20'
           and s_p1['colonScreenX'] > s_p0['colonScreenX'] + 4
           and abs(s_p1['colonErr']) <= 25.0,
           'while playing, #phFlag time rolls over (0:20 -> 0:21+) and colon tracks the moving playhead',
           {'p0': (s_p0['bTxt'], s_p0['uTxt'], s_p0['colonScreenX']),
            'p1': (s_p1['bTxt'], s_p1['uTxt'], s_p1['colonScreenX'], s_p1['colonErr'], s_p1['pxflActive'])})
        ok(not s_p2['hidden'] and not s_p2['pxflActive'] and abs(s_p2['colonErr']) <= 2.5,
           'Stop ends PXFL compositor animation and keeps #phFlag aligned within 2.5 px',
           {'pxflActive': s_p2['pxflActive'], 'colonErr': s_p2['colonErr'], 'txt': f"{s_p2['bTxt']}:{s_p2['uTxt']}"})

        # =====================================================================
        # 5. Off-screen hiding (playhead left of X0 or right of w)
        # =====================================================================
        R("pos = 20; V.x = 60; TMFX = -1e9; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        hid_left = J(R, "({ hidden: document.getElementById('phFlag').hidden, px: X0 + (curDisp() - V.x) * V.ppb })")

        R("pos = 200; V.x = 0; V.ppb = 24; TMFX = -1e9; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        hid_right = J(R, "({ hidden: document.getElementById('phFlag').hidden, px: X0 + (curDisp() - V.x) * V.ppb, w: arr.width / ((window.devicePixelRatio || 1) * ZOOM) })")

        place_at_css_x(R, pg, gap_mid, beat_29)
        shown_back = J(R, "document.getElementById('phFlag').hidden")
        ok(hid_left['hidden'] is True and hid_right['hidden'] is True and shown_back is False,
           '#phFlag hides when playhead scrolls left of X0 or right of canvas width, and reappears in view',
           {'left': hid_left, 'right': hid_right, 'backHidden': shown_back})

        # =====================================================================
        # 6. Tab-bar collision hiding & partial clipping (tmClip)
        # =====================================================================
        # Pick a real obstacle in [X0, w] from tmRects()
        obs_info = J(R, FIND_GAPS_JS)
        obstacles = obs_info['obstacles']
        obs = obstacles[0] if obstacles else None
        ok(obs is not None and obs[1] - obs[0] >= 8,
           'at least one #ptabs obstacle exists inside [X0, w] for tmClip testing',
           obstacles)

        if obs is not None:
            obs_mid = (obs[0] + obs[1]) / 2.0
            place_at_css_x(R, pg, obs_mid, beat_29)
            s_behind = J(R, SNAP_FLAG_JS)
            ok(not s_behind['hidden'] and s_behind['styleVis'] == 'hidden',
               'playhead positioned behind a tab/button in #ptabs hides #phFlag via visibility: hidden',
               {'obs': obs, 'vis': s_behind['styleVis'], 'clip': s_behind['styleClip']})

        # Partial clip: place playhead 20 px inside the open gap next to a bounding obstacle
        clip_target = None
        if gap_lo > obs_info['X0'] + 1 and gap_w >= 120:
            clip_target = ('left', gap_lo + 20.0)
        elif gap_hi < obs_info['w'] - 1 and gap_w >= 120:
            clip_target = ('right', gap_hi - 20.0)
        if clip_target is not None:
            side, cx = clip_target
            place_at_css_x(R, pg, cx, beat_29)
            s_clip = J(R, SNAP_FLAG_JS)
            ok(not s_clip['hidden'] and s_clip['styleVis'] == ''
               and s_clip['styleClip'].startswith('inset(') and '36.' in s_clip['styleClip'],
               f'playhead 20 px from {side} #ptabs obstacle clips #phFlag cleanly (inset ~36 px) without hiding it',
               {'side': side, 'x': cx, 'vis': s_clip['styleVis'], 'clip': s_clip['styleClip']})

        # Move back to open gap midpoint -> visibility & clipPath both clear
        place_at_css_x(R, pg, gap_mid, beat_29)
        s_clear = J(R, SNAP_FLAG_JS)
        ok(not s_clear['hidden'] and s_clear['styleVis'] == '' and s_clear['styleClip'] == '',
           'returning playhead to open gap clears visibility and clipPath on #phFlag',
           {'vis': s_clear['styleVis'], 'clip': s_clear['styleClip']})

        # =====================================================================
        # 7. Settings toggle: "Show the time above the playhead" (#phT)
        # =====================================================================
        R("openSettings('nav'); 0")
        pg.evaluate(WAIT_FRAME)
        chk = pg.locator('#phT')
        chk.scroll_into_view_if_needed()
        pg.evaluate(WAIT_FRAME)
        st_before = J(R, "({ checked: document.getElementById('phT').checked, cfg: phCfg().t, hidden: document.getElementById('phFlag').hidden })")

        chk.click()
        pg.evaluate(WAIT_FRAME)
        st_off = J(R, "({ checked: document.getElementById('phT').checked, uiT: UI.ph && UI.ph.t, cfg: phCfg().t, hidden: document.getElementById('phFlag').hidden })")

        chk.click()
        pg.evaluate(WAIT_FRAME)
        st_on = J(R, "({ checked: document.getElementById('phT').checked, uiT: UI.ph && UI.ph.t, cfg: phCfg().t, hidden: document.getElementById('phFlag').hidden })")
        R("closeSet(); 0")
        pg.evaluate(WAIT_FRAME)

        ok(st_before['checked'] is True and st_before['cfg'] is True and st_before['hidden'] is False
           and st_off['checked'] is False and st_off['uiT'] is False and st_off['cfg'] is False and st_off['hidden'] is True
           and st_on['checked'] is True and st_on['uiT'] is True and st_on['cfg'] is True and st_on['hidden'] is False,
           'Settings > Zoom and playhead > #phT toggles UI.ph.t and hides/shows #phFlag immediately',
           {'before': st_before, 'off': st_off, 'on': st_on})

        # =====================================================================
        # 8. Real click on #phFlag opens Time Machine + tmFlagPaint status dots
        # =====================================================================
        place_at_css_x(R, pg, gap_mid, beat_29)
        click_pt = J(R, r"""(() => {
          const s = document.querySelector('#phFlag s');
          const r = s.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        pg.mouse.click(click_pt['x'], click_pt['y'])
        pg.evaluate(WAIT_FRAME)
        tm_opened = J(R, "({ open: !!TM.open, hasDom: !!document.getElementById('tmw') })")
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        tm_closed = J(R, "({ open: !!TM.open, hasDom: !!document.getElementById('tmw') })")
        ok(tm_opened['open'] and tm_opened['hasDom'] and not tm_closed['open'] and not tm_closed['hasDom'],
           'clicking #phFlag opens Time Machine (#tmw) and Escape closes it',
           {'pt': click_pt, 'opened': tm_opened, 'closed': tm_closed})

        paint_res = J(R, r"""(() => {
          const svP = TM.pending, svE = TM.err;
          TM.pending = false; TM.err = null; tmFlagPaint();
          const okSt = { pend: document.getElementById('phFlag').classList.contains('pend'), bad: document.getElementById('phFlag').classList.contains('bad'), t: document.getElementById('phFlag').title };
          TM.pending = true; TM.err = null; tmFlagPaint();
          const pendSt = { pend: document.getElementById('phFlag').classList.contains('pend'), bad: document.getElementById('phFlag').classList.contains('bad'), t: document.getElementById('phFlag').title };
          TM.pending = true; TM.err = 'disk full'; tmFlagPaint();
          const badSt = { pend: document.getElementById('phFlag').classList.contains('pend'), bad: document.getElementById('phFlag').classList.contains('bad'), t: document.getElementById('phFlag').title };
          TM.pending = svP; TM.err = svE; tmFlagPaint();
          return { okSt, pendSt, badSt };
        })()""")
        ok(not paint_res['okSt']['pend'] and not paint_res['okSt']['bad']
           and paint_res['pendSt']['pend'] and not paint_res['pendSt']['bad']
           and not paint_res['badSt']['pend'] and paint_res['badSt']['bad'] and 'disk full' in paint_res['badSt']['t'],
           'tmFlagPaint toggles .pend (pending) and .bad (error) classes and updates title',
           paint_res)

        # =====================================================================
        # 9. Zoom 0.9, Light performance mode & Light theme
        # =====================================================================
        R("UI.scale = 90; applyScale(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        z_gaps = J(R, FIND_GAPS_JS)
        z_mid = (z_gaps['bestGap'][0] + z_gaps['bestGap'][1]) / 2.0
        place_at_css_x(R, pg, z_mid, beat_29)
        s_zoom = J(R, SNAP_FLAG_JS)
        ok(not s_zoom['hidden'] and abs(s_zoom['zoom'] - 0.9) < 1e-3
           and s_zoom['styleVis'] == '' and abs(s_zoom['colonErr']) <= 2.5,
           'at 90% interface scale (ZOOM=0.9), #phFlag stays visible and colon aligns with playhead',
           {'zoom': s_zoom['zoom'], 'colonErr': s_zoom['colonErr'], 'vis': s_zoom['styleVis']})
        R("UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        # Light performance mode
        R("pmSetStop(1); 0")
        pg.evaluate(WAIT_FRAME)
        place_at_css_x(R, pg, gap_mid, beat_29)
        s_lite = J(R, SNAP_FLAG_JS)
        is_lite = J(R, "document.body.classList.contains('lite')")
        ok(is_lite and not s_lite['hidden'] and s_lite['styleVis'] == '' and abs(s_lite['colonErr']) <= 2.5,
           'Light performance mode (pmSetStop(1)) keeps #phFlag visible and aligned',
           {'lite': is_lite, 'colonErr': s_lite['colonErr'], 'vis': s_lite['styleVis']})
        R("pmSetOn(false); 0")
        pg.evaluate(WAIT_FRAME)

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsa2PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            place_at_css_x(R, pg, gap_mid, beat_29)
            s_lt = J(R, SNAP_FLAG_JS)
            is_lt = J(R, "document.documentElement.classList.contains('tm-light')")
            R("if (window.__dsa2PrevTm && window.__dsa2PrevTm.id) lfTmPick(window.__dsa2PrevTm.id, window.__dsa2PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(200)
            ok(is_lt and not s_lt['hidden'] and s_lt['flagW'] > 80 and s_lt['flagH'] >= 14
               and abs(s_lt['colonErr']) <= 2.5,
               'Light theme (tm-light) keeps #phFlag visible, sized and aligned',
               {'isLight': is_lt, 'w': s_lt['flagW'], 'h': s_lt['flagH'], 'colonErr': s_lt['colonErr']})

        # Restore state & assert zero console/page errors
        R(r"""(() => {
          if (play.on) stop();
          if (typeof TM === 'object' && TM.open && typeof tmClose === 'function') tmClose();
          if (document.getElementById('set') && !document.getElementById('set').hidden) closeSet();
          const sv = window.__dsa2Save;
          if (sv) {
            if (sv.ph === undefined) delete UI.ph; else UI.ph = sv.ph;
            UI.follow = sv.follow;
            UI.followMode = sv.followMode;
            UI.countIn = sv.countIn;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            S.loop = sv.loop;
            S.loopRange = sv.loopRange;
            S.bpm = sv.bpm;
            S.tempo = sv.tempo;
            S.tempoRamp0 = sv.tempoRamp0;
            S.sigs = sv.sigs;
            V.x = sv.vx;
            V.ppb = sv.ppb;
            pos = sv.pos;
            applyScale();
            saveUI();
            dirty = true;
            delete window.__dsa2Save;
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors/warnings and zero page errors', logs[:5])
    finally:
        b.close()

print(f"{N[0]} checks, {len(FAIL)} failed", flush=True)
sys.exit(1 if FAIL else 0)
