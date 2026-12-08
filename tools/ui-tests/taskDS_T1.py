#!/usr/bin/env python3
# for: task GEM-15
# target: task DS-T1 (lane A, clock and tempo picks TT3 TB3 TL1, v0.433 + live fixes v0.455 / UP1 v0.634)
"""Task DS-T1 (lane A, design round 2, TT3 TB3 TL1 — clock, tempo beat orbit, bays):
   - AudioLab look (body.dst1, DST1.on) when not compact (.tmc):
     * Mission clock (#tr .lcd.mdclk): grid layout with 't+' unit label, two-digit hour
       readout (#posTime: HH:MM:SS.mmm via stClk), and fixed-width 132 px countdown sub-line
       (#dsClkSub / .dst1sub, letter-spacing -0.4 px from UP1) showing lfT1Line(b)
       ('T− MM:SS · <next section> in N bar(s)' or plain 'T− MM:SS' past the last section),
       with title synced and --lft1 fade offset set by lfT1Fade.
     * BAR box (#tr .lcd:has(>#posBars)) stays visible beside T+ (live fix v0.455).
     * Tempo well (#tr .lcd.tempo): hides svg.c-tmp, shows 26x26 beat orbit canvas (#dsOrb,
       aria-hidden="true", title describing beat orbit) and beat length (#dsBeat,
       'beat X.X ms', AA colour #7e8b9e from UP1) under #bpm.
     * Hairline bay dividers on #tr .lcd.tempo::before and #tr .mgrp::before (1 px wide).
   - Beat orbit (#dsOrb): draws mdOrbDraw plus one tick per beat (once round per bar),
     highlighting the current beat tick in amber (#ffd23a) and past/future ticks in blue,
     adapting tick count to time signature (e.g. 4/4 -> 4, 3/4 -> 3, 6/8 -> 6), advancing
     cleanly during live playback, and skipping redraws when DST1.key is unchanged.
   - Tempo changes (setBpm) immediately update #dsBeat and recalculate the T− countdown.
   - Clicks (live fix v0.455 + lfFwd): clicking the BAR box opens 'Go to bar' (#dlg) and
     jumps the playhead; clicking the T+ clock opens Time Machine (#tmw) without opening
     'Go to bar'.
   - Light performance mode (pmSetStop(1), body.lite, UI.lite): orbit stands still at phase 0
     (DST1.key = '0|<len>|true') with identical canvas pixels across beats.
   - Compact transport (.tmc): hides #dsOrb, #dsBeat, #dsClkSub and the tempo hairline.
   - Other DAW look (UI.dawLook='fl') restores plain transport (no body.dst1, svg.c-tmp back,
     single-digit hour clock, no bay hairlines); returning to AudioLab look restores DS-T1.
   - Light theme compatibility and zero console or page errors.
   python3 tools/ui-tests/taskDS_T1.py [index.html] [out dir]"""
import sys, os, json, re
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'task DS-T1 (lane A' not in SRC:
    print('DS-T1 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))"
    "}"
)
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_FADE = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(()=>setTimeout(res,40))))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75)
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

INSPECT_T1_JS = r"""(() => {
  const ck = document.querySelector('#tr .lcd.mdclk');
  const tm = document.querySelector('#tr .lcd.tempo');
  const pb = document.getElementById('posBars');
  const barBox = pb ? pb.closest('.lcd') : null;
  const pt = document.getElementById('posTime');
  const sub = document.getElementById('dsClkSub');
  const orb = document.getElementById('dsOrb');
  const beat = document.getElementById('dsBeat');
  const tmpSvg = tm ? tm.querySelector('svg.c-tmp') : null;
  const mgrp = document.querySelector('#tr .mgrp');
  const cs = el => el ? getComputedStyle(el) : null;
  const bef = el => el ? getComputedStyle(el, '::before') : null;
  const ckCs = cs(ck), tmCs = cs(tm), barCs = cs(barBox), subCs = cs(sub), orbCs = cs(orb), beatCs = cs(beat), svgCs = cs(tmpSvg);
  const tmBef = bef(tm), mgBef = bef(mgrp);
  const orbR = orb ? orb.getBoundingClientRect() : null;
  return {
    bodyDst1: document.body.classList.contains('dst1'),
    dst1On: !!(typeof DST1 === 'object' && DST1.on),
    dst1Key: typeof DST1 === 'object' ? DST1.key : null,
    dsAC3: typeof dsAC3 === 'function' ? !!dsAC3() : null,
    lite: !!UI.lite,
    ckTmc: !!(ck && ck.classList.contains('tmc')),
    tmTmc: !!(tm && tm.classList.contains('tmc')),
    ckDisplay: ckCs ? ckCs.display : null,
    ckMdu: ck && ck.querySelector('.mdu') ? ck.querySelector('.mdu').textContent : null,
    ckLft1: ck ? ck.style.getPropertyValue('--lft1').trim() : '',
    barDisplay: barCs ? barCs.display : null,
    barMdu: barBox && barBox.querySelector('.mdu') ? barBox.querySelector('.mdu').textContent : null,
    posBars: pb ? pb.textContent : null,
    posTime: pt ? pt.textContent : null,
    subDisplay: subCs ? subCs.display : null,
    subWidth: subCs ? subCs.width : null,
    subLS: subCs ? subCs.letterSpacing : null,
    subText: sub ? sub.textContent : null,
    subTitle: sub ? sub.title : null,
    orbTag: orb ? orb.tagName : null,
    orbFirst: !!(tm && orb && tm.firstChild === orb),
    orbAriaHidden: orb ? orb.getAttribute('aria-hidden') : null,
    orbTitle: orb ? orb.title : null,
    orbDisplay: orbCs ? orbCs.display : null,
    orbW: orb ? orb.width : 0,
    orbH: orb ? orb.height : 0,
    orbRectW: orbR ? Math.round(orbR.width / ZOOM) : 0,
    orbRectH: orbR ? Math.round(orbR.height / ZOOM) : 0,
    svgDisplay: svgCs ? svgCs.display : null,
    beatAriaHidden: beat ? beat.getAttribute('aria-hidden') : null,
    beatDisplay: beatCs ? beatCs.display : null,
    beatColor: beatCs ? beatCs.color : null,
    beatText: beat ? beat.textContent : null,
    tmBeforeContent: tmBef ? tmBef.content : null,
    tmBeforeWidth: tmBef ? tmBef.width : null,
    mgBeforeContent: mgBef ? mgBef.content : null,
    mgBeforeWidth: mgBef ? mgBef.width : null,
  };
})()"""

SAMPLE_ORB_JS = r"""(() => {
  const c = document.getElementById('dsOrb');
  if (!c || !c.width || !c.height) return {ok: false};
  const g = c.getContext('2d');
  const d = g.getImageData(0, 0, c.width, c.height).data;
  const r = fitRect(c);
  const lw = r.width / ZOOM, lh = r.height / ZOOM;
  const kx = c.width / lw, ky = c.height / lh;
  const cx = lw / 2, cy = lh / 2;
  let nonZero = 0, hash = 2166136261 >>> 0;
  for (let i = 0; i < d.length; i += 4) {
    if (d[i + 3] > 20) nonZero++;
    hash = Math.imul(hash ^ d[i] ^ (d[i + 1] << 8) ^ (d[i + 2] << 16) ^ (d[i + 3] << 24), 16777619) >>> 0;
  }
  const len = Math.max(1, Math.min(12, Math.round(barPos(Math.max(0, pos)).len * ((barPos(Math.max(0, pos)).sig && barPos(Math.max(0, pos)).sig.d) ? barPos(Math.max(0, pos)).sig.d / 4 : 1))));
  const ticks = [];
  for (let i = 0; i < len; i++) {
    const a = -Math.PI / 2 + (i / len) * Math.PI * 2;
    const tx = cx + Math.cos(a) * 12.2, ty = cy + Math.sin(a) * 12.2;
    const x0 = Math.max(0, Math.floor((tx - 0.6) * kx));
    const x1 = Math.min(c.width - 1, Math.ceil((tx + 0.6) * kx));
    const y0 = Math.max(0, Math.floor((ty - 0.6) * ky));
    const y1 = Math.min(c.height - 1, Math.ceil((ty + 0.6) * ky));
    let amber = 0, blue = 0, maxA = 0;
    for (let y = y0; y <= y1; y++) {
      for (let x = x0; x <= x1; x++) {
        const o = (y * c.width + x) * 4;
        const R = d[o], G = d[o + 1], B = d[o + 2], A = d[o + 3];
        if (A > maxA) maxA = A;
        if (A > 40 && R - B > 80 && G > 120) amber++;
        else if (A > 40 && B - R > 30) blue++;
      }
    }
    ticks.push({i, amber, blue, maxA});
  }
  return {ok: true, w: c.width, h: c.height, nonZero, hash, key: DST1.key, ticks};
})()"""


def set_pos_and_tick(pg, R, beat_val, wait_fade=False):
    R(f"pos = {beat_val}; dirty = true;")
    pg.evaluate(WAIT_FADE if wait_fade else WAIT_FRAME)


with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # Save baseline state and ensure AudioLab look, Full effects (not lite), default clock format, non-compact transport
    R(r"""(() => {
      if (play.on) stop();
      window.__dst1Save = {
        pos,
        bpm: S.bpm,
        sigN: S.sigN,
        sigD: S.sigD,
        sigs: S.sigs ? JSON.parse(JSON.stringify(S.sigs)) : undefined,
        sections: S.sections ? JSON.parse(JSON.stringify(S.sections)) : undefined,
        clkF: UI.clkF,
        dawLook: UI.dawLook,
        trCompact: UI.trCompact ? JSON.parse(JSON.stringify(UI.trCompact)) : undefined,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan,
        loop: S.loop,
      };
      delete UI.dawLook;
      delete UI.clkF;
      UI.trCompact = {};
      if (typeof trApply === 'function') trApply();
      if (typeof pmSetOn === 'function') pmSetOn(false);
      if (typeof applyTheme === 'function') applyTheme();
      pos = 0;
      dirty = true;
    })()""")
    pg.evaluate(WAIT_FADE)

    # 1. Symbols & DOM initialization
    syms = J(R, "({DST1:typeof DST1,dsT1Init:typeof dsT1Init,dsT1Tick:typeof dsT1Tick,lfT1Line:typeof lfT1Line,lfT1Fade:typeof lfT1Fade,mdOrbDraw:typeof mdOrbDraw,dsAC3:typeof dsAC3})")
    ok(syms['DST1'] == 'object' and all(syms[k] == 'function' for k in syms if k != 'DST1'),
       'DS-T1 symbols (DST1, dsT1Init, dsT1Tick, lfT1Line, lfT1Fade, mdOrbDraw, dsAC3) exist',
       syms)

    t0 = J(R, INSPECT_T1_JS)
    ok(t0['bodyDst1'] and t0['dst1On'] and t0['dsAC3'] and not t0['lite'] and not t0['ckTmc'] and not t0['tmTmc'],
       'AudioLab look enables body.dst1 and DST1.on in non-compact transport',
       {k: t0[k] for k in ('bodyDst1', 'dst1On', 'dsAC3', 'lite', 'ckTmc', 'tmTmc')})

    ok(t0['ckDisplay'] == 'grid' and t0['ckMdu'] == 't+' and t0['barDisplay'] == 'flex' and t0['barMdu'] == 'bar',
       'T+ clock uses grid layout with t+ unit label and BAR box stays visible beside it (v0.455 live fix)',
       {k: t0[k] for k in ('ckDisplay', 'ckMdu', 'barDisplay', 'barMdu')})

    ok(t0['orbTag'] == 'CANVAS' and t0['orbFirst'] and t0['orbAriaHidden'] == 'true'
       and 'orbit' in (t0['orbTitle'] or '').lower() and t0['orbDisplay'] == 'block'
       and 24 <= t0['orbRectW'] <= 28 and 24 <= t0['orbRectH'] <= 28
       and t0['orbW'] > 0 and t0['orbH'] > 0 and t0['svgDisplay'] == 'none',
       'tempo well inserts 26x26 #dsOrb canvas first, hides svg.c-tmp, sets aria-hidden and tooltip',
       {k: t0[k] for k in ('orbTag', 'orbFirst', 'orbAriaHidden', 'orbDisplay', 'orbRectW', 'orbRectH', 'orbW', 'orbH', 'svgDisplay')})

    ok(t0['beatDisplay'] == 'block' and t0['beatAriaHidden'] == 'true'
       and t0['beatColor'] == 'rgb(126, 139, 158)',
       '#dsBeat is visible, aria-hidden, and uses UP1 AA colour #7e8b9e',
       {k: t0[k] for k in ('beatDisplay', 'beatAriaHidden', 'beatColor', 'beatText')})

    sub_w = float((t0['subWidth'] or '0').replace('px', ''))
    sub_ls = float((t0['subLS'] or '0').replace('px', '')) if (t0['subLS'] or '').endswith('px') else 0.0
    ok(t0['subDisplay'] == 'block' and abs(sub_w - 132.0) < 0.5 and abs(sub_ls - (-0.4)) < 0.05
       and t0['subText'] == t0['subTitle'] and (t0['subText'] or '').startswith('T\u2212 '),
       '#dsClkSub has fixed 132px width, UP1 -0.4px letter-spacing, synced title, and T− text',
       {k: t0[k] for k in ('subDisplay', 'subWidth', 'subLS', 'subText', 'subTitle')})

    lft1_m = re.match(r'^(\d+(?:\.\d+)?)px$', t0['ckLft1'] or '')
    ok(bool(lft1_m) and float(lft1_m.group(1)) > 10.0,
       'lfT1Fade sets --lft1 pixel offset on .lcd.mdclk after the T− text',
       t0['ckLft1'])

    ok(t0['tmBeforeContent'] == '""' and t0['tmBeforeWidth'] == '1px'
       and t0['mgBeforeContent'] == '""' and t0['mgBeforeWidth'] == '1px',
       '1px bay divider hairlines appear before .lcd.tempo and .mgrp in AudioLab look',
       {k: t0[k] for k in ('tmBeforeContent', 'tmBeforeWidth', 'mgBeforeContent', 'mgBeforeWidth')})

    # 2. Mission clock two-digit hour format & lfT1Line section countdowns (singular, plural, none)
    ok(bool(re.match(r'^\d{2}:\d{2}:\d{2}\.\d{3}$', t0['posTime'] or '')) and t0['posTime'] == '00:00:00.000',
       'at pos 0, #posTime shows two-digit mission hours 00:00:00.000',
       t0['posTime'])

    R(r"""(() => {
      S.sections = [
        {name: 'Intro', start: 0, len: 16},
        {name: 'Drop', start: 16, len: 16},
      ];
      pos = 0;
      dirty = true;
    })()""")
    pg.evaluate(WAIT_FADE)
    sec_plural = J(R, "({sub:$('#dsClkSub').textContent,exp:lfT1Line(0),pt:$('#posTime').textContent})")
    ok(sec_plural['sub'] == sec_plural['exp'] and '· Drop in 4 bars' in sec_plural['sub'],
       'lfT1Line shows plural bar countdown to next section (Drop in 4 bars)',
       sec_plural)

    set_pos_and_tick(pg, R, 12, wait_fade=True)  # 4 beats = 1 bar before Drop at beat 16
    sec_sing = J(R, "({sub:$('#dsClkSub').textContent,exp:lfT1Line(12),pt:$('#posTime').textContent,expPt:stClk(secOf(12))})")
    ok(sec_sing['sub'] == sec_sing['exp'] and sec_sing['sub'].endswith('· Drop in 1 bar')
       and sec_sing['pt'] == sec_sing['expPt'] and bool(re.match(r'^00:\d{2}:\d{2}\.\d{3}$', sec_sing['pt'])),
       'lfT1Line uses singular "in 1 bar" and #posTime tracks stClk with two-digit hours',
       sec_sing)

    set_pos_and_tick(pg, R, 20, wait_fade=True)  # past last section start (16)
    sec_none = J(R, "({sub:$('#dsClkSub').textContent,exp:lfT1Line(20)})")
    ok(sec_none['sub'] == sec_none['exp'] and sec_none['sub'].startswith('T\u2212 ') and '·' not in sec_none['sub'],
       'past the last section start, #dsClkSub shows plain T− countdown without section suffix',
       sec_none)

    # Restore original sections & reset pos=0
    R("S.sections = window.__dst1Save.sections ? JSON.parse(JSON.stringify(window.__dst1Save.sections)) : []; pos = 0; dirty = true;")
    pg.evaluate(WAIT_FADE)

    # 3. Tempo beat length (#dsBeat) & BPM changes
    bpm0 = J(R, "({bpm:bpmAt(0),beat:$('#dsBeat').textContent,sub:$('#dsClkSub').textContent})")
    exp_beat0 = f"beat {60000.0 / bpm0['bpm']:.1f} ms"
    ok(bpm0['beat'] == exp_beat0,
       'initial #dsBeat matches 60000 / bpmAt(0) to 0.1 ms',
       {'got': bpm0['beat'], 'exp': exp_beat0, 'bpm': bpm0['bpm']})

    R("setBpm(120); dirty = true;")
    pg.evaluate(WAIT_FADE)
    bpm120 = J(R, "({bpm:S.bpm,beat:$('#dsBeat').textContent,sub:$('#dsClkSub').textContent,expSub:lfT1Line(0)})")
    ok(bpm120['bpm'] == 120 and bpm120['beat'] == 'beat 500.0 ms' and bpm120['sub'] == bpm120['expSub'],
       'setBpm(120) updates #dsBeat to "beat 500.0 ms" and recalculates T− countdown',
       bpm120)

    R("setBpm(150); dirty = true;")
    pg.evaluate(WAIT_FRAME)
    bpm150 = J(R, "({bpm:S.bpm,beat:$('#dsBeat').textContent})")
    ok(bpm150['beat'] == 'beat 400.0 ms',
       'setBpm(150) updates #dsBeat to "beat 400.0 ms"',
       bpm150)

    R("setBpm(90); dirty = true;")
    pg.evaluate(WAIT_FRAME)
    bpm90 = J(R, "({bpm:S.bpm,beat:$('#dsBeat').textContent})")
    ok(bpm90['beat'] == 'beat 666.7 ms',
       'setBpm(90) updates #dsBeat to "beat 666.7 ms"',
       bpm90)

    R("setBpm(window.__dst1Save.bpm); dirty = true;")
    pg.evaluate(WAIT_FRAME)

    # 4. Beat orbit drawing across all 4 beats of a 4/4 bar (phase key, pixel change, amber current beat tick)
    R("S.sigN = 4; S.sigD = 4; S.sigs = []; S.sigV = (S.sigV || 0) + 1; pos = 0; dirty = true;")
    pg.evaluate(WAIT_FRAME)
    beat_samples = []
    for bt_i in range(4):
        set_pos_and_tick(pg, R, bt_i)
        beat_samples.append(J(R, SAMPLE_ORB_JS))

    keys_4 = [s['key'] for s in beat_samples]
    hashes_4 = [s['hash'] for s in beat_samples]
    ok(keys_4 == ['0|4|false', '24|4|false', '48|4|false', '72|4|false']
       and all(s['ok'] and s['nonZero'] > 40 for s in beat_samples)
       and len(set(hashes_4)) == 4,
       'beat orbit advances through 4 distinct 1/96-bar keys and canvas frames across beats 1..4',
       {'keys': keys_4, 'uniqueHashes': len(set(hashes_4)), 'nonZero': [s['nonZero'] for s in beat_samples]})

    amber_ok = True
    amber_diag = []
    for bt_i, s in enumerate(beat_samples):
        cur_t = s['ticks'][bt_i]
        others = [t for j, t in enumerate(s['ticks']) if j != bt_i]
        step_ok = (cur_t['amber'] > 0 and all(t['amber'] == 0 and t['blue'] > 0 for t in others))
        if not step_ok:
            amber_ok = False
        amber_diag.append({'beat': bt_i, 'ticks': s['ticks']})
    ok(amber_ok,
       'current beat tick is drawn in amber (#ffd23a) while the other 3 beat ticks are blue',
       amber_diag if not amber_ok else '4/4 beats matched')

    # Time signature adaptation: 3/4 (3 ticks) and 6/8 (6 ticks)
    R("S.sigN = 3; S.sigD = 4; S.sigV = (S.sigV || 0) + 1; pos = 1.5; dirty = true;")
    pg.evaluate(WAIT_FRAME)
    s34 = J(R, SAMPLE_ORB_JS)
    ok(s34['key'] == '48|3|false' and len(s34['ticks']) == 3 and s34['ticks'][1]['amber'] > 0,
       '3/4 time signature switches beat orbit to 3 ticks (beat 2 amber at pos 1.5)',
       {'key': s34['key'], 'ticks': s34['ticks']})

    R("S.sigN = 6; S.sigD = 8; S.sigV = (S.sigV || 0) + 1; pos = 0; dirty = true;")
    pg.evaluate(WAIT_FRAME)
    s68 = J(R, SAMPLE_ORB_JS)
    ok(s68['key'] == '0|6|false' and len(s68['ticks']) == 6 and s68['ticks'][0]['amber'] > 0,
       '6/8 time signature switches beat orbit to 6 ticks',
       {'key': s68['key'], 'len': len(s68['ticks'])})

    # Restore 4/4 (or original signature)
    R(r"""(() => {
      const q = window.__dst1Save;
      S.sigN = q.sigN;
      S.sigD = q.sigD;
      S.sigs = q.sigs ? JSON.parse(JSON.stringify(q.sigs)) : undefined;
      S.sigV = (S.sigV || 0) + 1;
      pos = 0;
      dirty = true;
    })()""")
    pg.evaluate(WAIT_FRAME)

    # Idle cache check: unchanged DST1.key skips mdOrbDraw completely
    R(r"""(() => {
      window.__dst1Draws = 0;
      const orig = mdOrbDraw;
      window.__dst1OrigOrb = orig;
      mdOrbDraw = function() { window.__dst1Draws++; return orig.apply(this, arguments); };
      dsT1Tick(0);
      dsT1Tick(0);
      dsT1Tick(0.001);
      mdOrbDraw = orig;
    })()""")
    idle_draws = J(R, "window.__dst1Draws")
    ok(idle_draws == 0,
       'dsT1Tick skips canvas redraw when phase stays in the same 1/96-bar bucket',
       idle_draws)

    # 5. Live playback advances T+ mission clock, T− sub-line, and beat orbit
    R("pos = 0; S.loop = false; dirty = true; window.__dst1PlayKey0 = DST1.key; if (!play.on) toggle();")
    pg.wait_for_function("() => AudioLab.run('curDisp()') > 0.35", timeout=15000)
    pg.evaluate(WAIT_FRAME)
    play_snap = J(R, "({b:curDisp(),pt:$('#posTime').textContent,sub:$('#dsClkSub').textContent,key:DST1.key,key0:window.__dst1PlayKey0})")
    R("if (play.on) toggle(); pos = 0; S.loop = window.__dst1Save.loop; dirty = true;")
    pg.evaluate(WAIT_FRAME)
    ok(play_snap['b'] > 0.35 and play_snap['pt'] != '00:00:00.000'
       and bool(re.match(r'^\d{2}:\d{2}:\d{2}\.\d{3}$', play_snap['pt']))
       and play_snap['sub'].startswith('T\u2212 ') and play_snap['key'] != play_snap['key0'],
       'live playback advances T+ clock (HH:MM:SS.mmm), keeps T− sub-line, and rotates beat orbit',
       play_snap)

    # 6. Click behaviour: BAR box opens 'Go to bar' and jumps playhead; T+ clock opens Time Machine only (lfFwd live fix)
    pg.locator('#tr .lcd:has(>#posBars)').click()
    pg.evaluate(WAIT_FRAME)
    bar_click = J(R, "({dlgHidden:$('#dlg').hidden,dlgTitle:$('#dlgT').textContent,tmOpen:!!document.getElementById('tmw')})")
    ok(not bar_click['dlgHidden'] and bar_click['dlgTitle'] == 'Go to bar' and not bar_click['tmOpen'],
       'clicking the BAR box opens "Go to bar" dialog and not Time Machine',
       bar_click)

    pg.locator('#dlgI').fill('5')
    pg.locator('#dlgI').press('Enter')
    pg.evaluate(WAIT_FADE)
    bar_jump = J(R, "({dlgHidden:$('#dlg').hidden,pos,bars:$('#posBars').textContent.trim(),pt:$('#posTime').textContent,expPt:stClk(secOf(pos))})")
    ok(bar_jump['dlgHidden'] and abs(bar_jump['pos'] - 16) < 1e-6
       and bar_jump['bars'].startswith('5.') and bar_jump['pt'] == bar_jump['expPt'],
       'submitting "5" in Go to bar jumps to beat 16 (bar 5) and updates #posBars and #posTime',
       bar_jump)

    pg.locator('#tr .lcd.mdclk').click()
    pg.evaluate(WAIT_FRAME)
    clk_click = J(R, "({tmOpen:!!document.getElementById('tmw'),dlgHidden:$('#dlg').hidden})")
    R("if (typeof tmClose === 'function') tmClose(); if (!$('#dlg').hidden && typeof dlgClose === 'function') dlgClose(null);")
    pg.evaluate(WAIT_FRAME)
    ok(clk_click['tmOpen'] and clk_click['dlgHidden'],
       'clicking T+ clock opens Time Machine without opening "Go to bar" (lfFwd live fix)',
       clk_click)

    # 7. Light performance mode (pmSetStop(1), body.lite): beat orbit stands still at phase 0
    R("if (typeof pmSetStop === 'function') pmSetStop(1); pos = 1; dirty = true;")
    pg.evaluate(WAIT_FRAME)
    lite_b1 = J(R, SAMPLE_ORB_JS)
    set_pos_and_tick(pg, R, 3)
    lite_b3 = J(R, SAMPLE_ORB_JS)
    lite_flags = J(R, "({lite:!!UI.lite,bodyLite:document.body.classList.contains('lite')})")
    ok(lite_flags['lite'] and lite_flags['bodyLite']
       and lite_b1['key'] == '0|4|true' and lite_b3['key'] == '0|4|true'
       and lite_b1['hash'] == lite_b3['hash']
       and all(t['amber'] == 0 for t in lite_b1['ticks']),
       'Light performance mode pins beat orbit still at phase 0 with identical pixels across beats',
       {'flags': lite_flags, 'k1': lite_b1['key'], 'k3': lite_b3['key'], 'sameHash': lite_b1['hash'] == lite_b3['hash']})

    # Turning Light mode off resumes orbit movement at pos = 3
    R("if (typeof pmSetOn === 'function') pmSetOn(false); dirty = true;")
    pg.evaluate(WAIT_FRAME)
    back_b3 = J(R, SAMPLE_ORB_JS)
    ok(back_b3['key'] == '72|4|false' and back_b3['hash'] != lite_b3['hash'] and back_b3['ticks'][3]['amber'] > 0,
       'leaving Light performance mode resumes beat orbit movement at current beat',
       {'key': back_b3['key'], 'tick3': back_b3['ticks'][3]})

    # 8. Compact transport (.tmc) hides DS-T1 extras and tempo hairline
    R("UI.trCompact = {time: true, tempo: true}; if (typeof trApply === 'function') trApply(); dirty = true;")
    pg.evaluate(WAIT_FRAME)
    t_cmp = J(R, INSPECT_T1_JS)
    ok(t_cmp['ckTmc'] and t_cmp['tmTmc']
       and t_cmp['orbDisplay'] == 'none' and t_cmp['beatDisplay'] == 'none'
       and t_cmp['subDisplay'] == 'none' and t_cmp['ckDisplay'] != 'grid'
       and t_cmp['tmBeforeContent'] == 'none',
       'compact transport (.tmc) hides #dsOrb, #dsBeat, #dsClkSub, grid clock, and tempo hairline',
       {k: t_cmp[k] for k in ('ckTmc', 'tmTmc', 'orbDisplay', 'beatDisplay', 'subDisplay', 'ckDisplay', 'tmBeforeContent')})

    R("UI.trCompact = {}; if (typeof trApply === 'function') trApply(); pos = 0; dirty = true;")
    pg.evaluate(WAIT_FRAME)
    t_uncmp = J(R, INSPECT_T1_JS)
    ok(not t_uncmp['ckTmc'] and not t_uncmp['tmTmc']
       and t_uncmp['orbDisplay'] == 'block' and t_uncmp['beatDisplay'] == 'block'
       and t_uncmp['subDisplay'] == 'block',
       'leaving compact transport restores #dsOrb, #dsBeat, and #dsClkSub',
       {k: t_uncmp[k] for k in ('orbDisplay', 'beatDisplay', 'subDisplay')})

    # 9. Other DAW look (FL) disables DS-T1 cleanly; switching back restores it
    R("UI.dawLook = 'fl'; applyTheme(); dirty = true;")
    pg.evaluate(WAIT_FRAME)
    # Trigger a second frame refresh so stClk picks up DST1.on === false (see frame0 call order)
    R("dirty = true;")
    pg.evaluate(WAIT_FRAME)
    t_fl = J(R, INSPECT_T1_JS)
    ok(not t_fl['dsAC3'] and not t_fl['dst1On'] and not t_fl['bodyDst1']
       and t_fl['orbDisplay'] == 'none' and t_fl['beatDisplay'] == 'none'
       and t_fl['subDisplay'] == 'none' and t_fl['svgDisplay'] != 'none'
       and t_fl['tmBeforeContent'] == 'none' and t_fl['mgBeforeContent'] == 'none'
       and bool(re.match(r'^\d:\d{2}:\d{2}\.\d{3}$', t_fl['posTime'] or '')),
       'FL look turns off body.dst1, hides DS-T1 elements/hairlines, restores svg.c-tmp and 1-digit hour clock',
       {k: t_fl[k] for k in ('dsAC3', 'dst1On', 'bodyDst1', 'orbDisplay', 'beatDisplay', 'subDisplay', 'svgDisplay', 'tmBeforeContent', 'mgBeforeContent', 'posTime')})

    R("delete UI.dawLook; applyTheme(); dirty = true;")
    pg.evaluate(WAIT_FRAME)
    R("dirty = true;")
    pg.evaluate(WAIT_FADE)
    t_back = J(R, INSPECT_T1_JS)
    ok(t_back['dsAC3'] and t_back['dst1On'] and t_back['bodyDst1']
       and t_back['orbDisplay'] == 'block' and t_back['beatDisplay'] == 'block'
       and t_back['subDisplay'] == 'block' and t_back['svgDisplay'] == 'none'
       and t_back['tmBeforeContent'] == '""' and t_back['mgBeforeContent'] == '""'
       and bool(re.match(r'^\d{2}:\d{2}:\d{2}\.\d{3}$', t_back['posTime'] or '')),
       'switching back to AudioLab look restores DS-T1 clock, orbit, beat length, and bay hairlines',
       {k: t_back[k] for k in ('dsAC3', 'dst1On', 'bodyDst1', 'orbDisplay', 'beatDisplay', 'subDisplay', 'posTime')})

    # 10. Light theme compatibility
    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__dst1PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light');pos=1;dirty=true;")
        pg.evaluate(WAIT_FADE)
        t_ltm = J(R, INSPECT_T1_JS)
        o_ltm = J(R, SAMPLE_ORB_JS)
        R("if(window.__dst1PrevTm&&window.__dst1PrevTm.id)lfTmPick(window.__dst1PrevTm.id,window.__dst1PrevTm.mode||'dark');dirty=true;")
        pg.evaluate(WAIT_FRAME)
        ok(t_ltm['bodyDst1'] and t_ltm['orbDisplay'] == 'block' and t_ltm['beatDisplay'] == 'block'
           and t_ltm['subDisplay'] == 'block' and t_ltm['barDisplay'] == 'flex'
           and o_ltm['ok'] and o_ltm['nonZero'] > 40,
           'Light theme keeps DS-T1 clock, BAR box, beat length, and drawn beat orbit visible',
           {'dst1': t_ltm['bodyDst1'], 'nonZero': o_ltm.get('nonZero'), 'sub': t_ltm['subText']})

    # 11. Cleanup & zero console/page errors
    R(r"""(() => {
      if (play.on) stop();
      const q = window.__dst1Save;
      if (q) {
        S.bpm = q.bpm;
        $('#bpm').value = q.bpm;
        S.sigN = q.sigN;
        S.sigD = q.sigD;
        S.sigs = q.sigs ? JSON.parse(JSON.stringify(q.sigs)) : undefined;
        S.sigV = (S.sigV || 0) + 1;
        S.sections = q.sections ? JSON.parse(JSON.stringify(q.sections)) : undefined;
        S.loop = q.loop;
        if (q.clkF === undefined) delete UI.clkF; else UI.clkF = q.clkF;
        if (q.dawLook === undefined) delete UI.dawLook; else UI.dawLook = q.dawLook;
        if (q.trCompact === undefined) delete UI.trCompact; else UI.trCompact = JSON.parse(JSON.stringify(q.trCompact));
        if (q.pm && typeof pmApply === 'function') {
          UI.pm = JSON.parse(JSON.stringify(q.pm));
          UI.liteMan = q.liteMan;
          pmApply();
        }
        if (typeof trApply === 'function') trApply();
        if (typeof applyTheme === 'function') applyTheme();
        pos = q.pos;
        dirty = true;
      }
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:5])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
