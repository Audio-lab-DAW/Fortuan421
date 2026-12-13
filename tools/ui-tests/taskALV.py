#!/usr/bin/env python3
# for: task GEM-45
# target: task ALV (13 Dec 2026, v1.302 & v1.307: live value line on every automation lane, faint hairline & playhead dot)
"""Task ALV (ALV 1 live value line on every automation lane; ALV 2 faint 1-screen-px hairline across the whole lane + dot on playhead):
   - Presence, DOM structure, CSS rules & ALV_HOOKS contract:
     * ALV, ALV_HOOKS (stat, val), alvOn, alvMake, alvClipVal, alvVal, alvLanes, alvHide, alvSync exist.
     * With no lanes open: ALV_HOOKS.stat().lanes === 0 and #alvW/#alvD stay absent or hidden.
     * With 3 lanes across 2 tracks (p:vol parameter lane, cut clip envelope lane, p:pan lane with an e: clip
       envelope, plus a '+' add-lane sentinel): ALV_HOOKS.stat() reports on=true and lanes=3 ('+' ignored).
     * #alvCss defines hairline (--alvH, opacity .26), dot (3px circle, opacity .55) and pointer-events:none.
     * #alvW and #alvD sit inside #arrPhW (PHL.w) with aria-hidden="true" and BEFORE #arrPhC (behind playhead).
     * #alvW sits at translate3d(X0px, 0, 0) with --alvH = 1px (at dpr=1, ZOOM=1); each strip spans the lane width.
   - Exact stopped value & pixel-Y mapping + DOM write caching:
     * At pos=2 and pos=4: ALV_HOOKS.val(t, k, pos, false) matches exact automation / clip-envelope values;
       each strip <i> and dot <b> uses the exact snapped Y coordinate and #alvD matches the playhead X.
     * Redrawing at unchanged pos=4 increments ALV.n.skip without incrementing ALV.n.set.
   - Past clip end, clip bypass (c.envOff), clip loop (c.envLoop) & muted parameter lane (S.pautoOff):
     * Past clip end (pos=10): p:vol stays visible, cut clip lane hides (val=null, display:none), and p:pan
       falls back cleanly from its e: clip envelope to S.pauto[id2].
     * Bypassing c1.envOff.cut hides the cut lane; clearing it restores the lane.
     * Bypassing c2.envOff['e:'+id2] makes p:pan fall back to S.pauto[id2]; clearing it restores the clip envelope.
     * Setting c1.envLoop.cut = 4 wraps beat 6 -> local beat 2 (0.5 instead of 0.6).
     * Muting S.pautoOff[id1] switches the p:vol strip & dot to muted grey (#8a8d96); unmuting restores lane colour.
   - Off-screen playhead (!inV) & DOM pool reuse:
     * Scrolling past the playhead hides #alvD (dots) while keeping #alvW (full-lane hairlines) visible.
     * Closing a lane shrinks ALV_HOOKS.stat().lanes to 2 and hides the pooled 3rd <i>/<b> without leaking DOM nodes.
   - Live playback (live=true), real knob reading, 30 Hz rate-gate & pxGlide dot gliding:
     * alvVal(t, 'p:'+id, b, true) reads live PAREG knob value even when it differs from S.pauto[id].
     * Playing advances strips (ALV.n.set grows), glides #alvD via pxGlide (ALV.G.starts >= 1), and
       enforces the 32 ms fast-path rate-gate while allowing full redraws (g truthy) through immediately.
     * Stopping cancels the glide (ALV_HOOKS.stat().gliding === false) and returns #alvD to static positioning.
   - Off-switches, Overview hiding, 90% interface scale, Light theme ('chart'), clean restore & zero errors:
     * UI.alv=false, Lightest mode (pmSetStop(0) / body.fxmin), and Live mode at Very strong (level 80+,
       via lvmchange listener) hide #alvW & #alvD; Live mode at Strong (level 79) keeps them on; restoring
       brings them back.
     * Overview mode (ovwEnter / ovwLeave) hides #alvW & #alvD while open and restores them after leaving.
     * 90% interface scale (UI.scale=90) sets --alvH to 1/dp (~1.111px = 1 screen pixel); Light theme ('chart')
       keeps lines & dots visible and intact.
   python3 tools/ui-tests/taskALV.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function alvSync(' not in SRC or 'window.ALV_HOOKS=' not in SRC:
    print('task ALV is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('alvi')) {
    sessionStorage.setItem('alvi', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false
    }));
  }
})();"""
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and '404' not in m.text
            and 'Failed to load resource' not in m.text
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'native' not in m.text.lower()
            and '421Thalamus' not in m.text
        ):
            logs.append(f"{m.type}: {m.text[:240]}")

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('PAGEERROR: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC)
            if rq.request.url.endswith('.html')
            else rq.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1500)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)

        # Save baseline UI state for clean restoration at the end
        BASE = J(R, r"""({
          alv: UI.alv,
          lvm: UI.lvm || 'off',
          lvmLv: UI.lvmLv != null ? UI.lvmLv : 50,
          pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
          liteMan: !!UI.liteMan,
          scale: UI.scale ?? 100,
          follow: !!UI.follow,
          countIn: !!UI.countIn,
          tracksRight: !!UI.tracksRight,
          tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
          tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null
        })""")

        # Build a clean 2-track song with no lanes open first
        pg.evaluate(
            'r => AudioLab.build(r)',
            {
                'bpm': 140,
                'tracks': [
                    {'name': 'Lead', 'preset': 'acid', 'clips': []},
                    {'name': 'Pad', 'preset': 'acid', 'clips': []},
                ],
            },
        )
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
          if (typeof lvmSetMode === 'function') lvmSetMode('off');
          if (typeof pmSetStop === 'function') pmSetStop(3);
          delete UI.alv;
          UI.follow = false;
          UI.countIn = false;
          if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
          S.loop = false;
          stop();
          S.tracks[0].lanes = [];
          S.tracks[1].lanes = [];
          V.x = 0; V.y = 0; V.ppb = 40; pos = 2;
          layoutRows();
          renderHeaders();
          pmScan(performance.now());
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, empty-lanes state, DOM structure, CSS & ALV_HOOKS
        # =====================================================================
        empty_chk = J(R, r"""(() => {
          const wEl = document.getElementById('alvW');
          const dEl = document.getElementById('alvD');
          return {
            hasFns: [
              typeof alvOn, typeof alvMake, typeof alvClipVal, typeof alvVal,
              typeof alvLanes, typeof alvHide, typeof alvSync
            ].every(t => t === 'function'),
            hasObj: typeof ALV === 'object' && ALV !== null,
            hasHooks: !!(window.ALV_HOOKS && typeof ALV_HOOKS.stat === 'function' && typeof ALV_HOOKS.val === 'function'),
            stat: window.ALV_HOOKS ? ALV_HOOKS.stat() : null,
            wHidden: !wEl || wEl.style.display === 'none',
            dHidden: !dEl || dEl.style.display === 'none'
          };
        })()""")
        ok(
            empty_chk['hasFns'] and empty_chk['hasObj'] and empty_chk['hasHooks']
            and empty_chk['stat']['on'] is True
            and empty_chk['stat']['lanes'] == 0
            and empty_chk['wHidden'] and empty_chk['dHidden'],
            'task ALV symbols & ALV_HOOKS exist; with 0 lanes open ALV stays hidden (lanes=0)',
            empty_chk,
        )

        # Open 3 automation lanes across 2 tracks + '+' add-lane sentinel:
        #   Lane 0: t1 'p:t:<id1>:vol' (S.pauto linear triangle 0.2 -> 0.8 -> 0.2 -> 0.8 over 0..12)
        #   Lane 1: t1 'cut' clip envelope on c1 (0..8: 0.1 -> 0.9 -> 0.3)
        #   Lane 2: t2 'p:t:<id2>:pan' (S.pauto flat 0.2 over 0..12, overridden on 0..8 by e: clip env 0.9 -> 0.1 -> 0.7)
        R(r"""(() => {
          const t1 = S.tracks[0], t2 = S.tracks[1];
          const id1 = 't:' + t1.id + ':vol';
          const id2 = 't:' + t2.id + ':pan';
          S.pauto = {
            [id1]: [{ b: 0, v: 0.2 }, { b: 4, v: 0.8 }, { b: 8, v: 0.2 }, { b: 12, v: 0.8 }],
            [id2]: [{ b: 0, v: 0.2 }, { b: 12, v: 0.2 }]
          };
          S.pautoOff = {};
          const c1 = aiPutClip(t1, 0, 8, 'LeadA', [{ p: 60, s: 0, l: 1, v: 100 }, { p: 64, s: 2, l: 1, v: 100 }]);
          c1.env.cut = [{ b: 0, v: 0.1 }, { b: 4, v: 0.9 }, { b: 8, v: 0.3 }];
          const c2 = aiPutClip(t2, 0, 8, 'PadA', [{ p: 48, s: 0, l: 2, v: 100 }]);
          const ek2 = 'e:' + id2;
          c2.envL = { [ek2]: [{ id: tlLid(), z: tlTopZ(), pts: [{ b: 0, v: 0.9 }, { b: 4, v: 0.1 }, { b: 8, v: 0.7 }] }] };
          tlDirty(c1, 'cut');
          tlDirty(c2, ek2);
          tlNormAll();
          t1.lanes = ['p:' + id1, 'cut', '+'];
          t2.lanes = ['p:' + id2];
          window.__alvIds = { id1, id2, ek2 };
          V.x = 0; V.y = 0; V.ppb = 40; pos = 2;
          layoutRows();
          renderHeaders();
          pmScan(performance.now());
          changed(false);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        dom_chk = J(R, r"""(() => {
          const phw = document.getElementById('arrPhW');
          const phc = document.getElementById('arrPhC');
          const wEl = document.getElementById('alvW');
          const dEl = document.getElementById('alvD');
          const css = document.getElementById('alvCss');
          const kids = phw ? [...phw.children].map(e => e.id) : [];
          const i0 = wEl ? wEl.querySelector('i') : null;
          const b0 = dEl ? dEl.querySelector('b') : null;
          const dp = (window.devicePixelRatio || 1) * ZOOM;
          const ww = arr.width / dp;
          const parse3d = s => {
            const m = /translate3d\(\s*([-\d.]+)px,\s*([-\d.]+)px/.exec(s || '');
            return m ? [+m[1], +m[2]] : null;
          };
          return {
            stat: ALV_HOOKS.stat(),
            cssOk: !!(css && css.textContent.includes('--alvH') && css.textContent.includes('opacity:.26') && css.textContent.includes('opacity:.55')),
            inPhw: !!(wEl && dEl && wEl.parentNode === phw && dEl.parentNode === phw),
            orderBeforePhc: kids.indexOf('alvW') >= 0 && kids.indexOf('alvD') >= 0 && kids.indexOf('alvW') < kids.indexOf('arrPhC') && kids.indexOf('alvD') < kids.indexOf('arrPhC'),
            ariaW: wEl ? wEl.getAttribute('aria-hidden') : null,
            ariaD: dEl ? dEl.getAttribute('aria-hidden') : null,
            peW: wEl ? getComputedStyle(wEl).pointerEvents : null,
            peD: dEl ? getComputedStyle(dEl).pointerEvents : null,
            alvH: wEl ? wEl.style.getPropertyValue('--alvH') : null,
            wTx: wEl ? parse3d(wEl.style.transform) : null,
            X0,
            stripCount: wEl ? wEl.querySelectorAll('i').length : 0,
            dotCount: dEl ? dEl.querySelectorAll('b').length : 0,
            stripW: i0 ? i0.style.width : null,
            expectedW: Math.ceil(ww - X0 + 2) + 'px',
            stripH: i0 ? parseFloat(getComputedStyle(i0).height) : null,
            stripOp: i0 ? parseFloat(getComputedStyle(i0).opacity) : null,
            dotW: b0 ? getComputedStyle(b0).width : null,
            dotH: b0 ? getComputedStyle(b0).height : null,
            dotR: b0 ? getComputedStyle(b0).borderRadius : null,
            dotOp: b0 ? parseFloat(getComputedStyle(b0).opacity) : null
          };
        })()""")
        ok(
            dom_chk['stat']['on'] is True
            and dom_chk['stat']['lanes'] == 3
            and dom_chk['cssOk']
            and dom_chk['inPhw']
            and dom_chk['orderBeforePhc']
            and dom_chk['ariaW'] == 'true' and dom_chk['ariaD'] == 'true'
            and dom_chk['peW'] == 'none' and dom_chk['peD'] == 'none'
            and dom_chk['stripCount'] == 3 and dom_chk['dotCount'] == 3,
            '3 lanes open (+ sentinel ignored): #alvW & #alvD mount behind #arrPhC with aria-hidden & pointer-events:none',
            {k: dom_chk[k] for k in ('stat', 'cssOk', 'inPhw', 'orderBeforePhc', 'stripCount', 'dotCount')},
        )
        ok(
            dom_chk['alvH'] == '1px'
            and dom_chk['wTx'] == [dom_chk['X0'], 0]
            and dom_chk['stripW'] == dom_chk['expectedW']
            and abs(dom_chk['stripH'] - 1.0) < 0.05
            and abs(dom_chk['stripOp'] - 0.26) < 0.02
            and dom_chk['dotW'] == '3px' and dom_chk['dotH'] == '3px'
            and dom_chk['dotR'] == '50%'
            and abs(dom_chk['dotOp'] - 0.55) < 0.02,
            'ALV 2 hairline spans full lane at 1px (--alvH, opacity 0.26) and playhead dot is 3px circle (opacity 0.55)',
            {k: dom_chk[k] for k in ('alvH', 'wTx', 'X0', 'stripW', 'expectedW', 'stripH', 'stripOp', 'dotW', 'dotH', 'dotR', 'dotOp')},
        )

        # =====================================================================
        # 2. Exact stopped value & pixel-Y mapping + DOM write caching
        # =====================================================================
        def probe_state():
            return J(R, r"""(() => {
              const parse3d = s => {
                const m = /translate3d\(\s*([-\d.]+)px,\s*([-\d.]+)px/.exec(s || '');
                return m ? [+m[1], +m[2]] : null;
              };
              const dp = (window.devicePixelRatio || 1) * ZOOM;
              const b = curDisp();
              const px = X0 + (b - V.x) * V.ppb - (SUBAP || 0);
              const dEl = document.getElementById('alvD');
              const wEl = document.getElementById('alvW');
              const strips = wEl ? [...wEl.querySelectorAll('i')] : [];
              const dots = dEl ? [...dEl.querySelectorAll('b')] : [];
              const lanes = ALV.L.map((q, n) => {
                const v = ALV_HOOKS.val(q.t, q.k, b, false);
                const expY = v == null ? null : Math.round((q.top + 3 + q.dd + (1 - Math.max(0, Math.min(1, v))) * (LH - 6 - q.dd)) * dp) / dp;
                const s = strips[n], o = dots[n];
                const st = s ? parse3d(s.style.transform) : null;
                const dt = o ? parse3d(o.style.transform) : null;
                return {
                  k: q.k,
                  dd: q.dd,
                  v,
                  expY,
                  vis: !!(s && s.style.display !== 'none' && o && o.style.display !== 'none'),
                  stripY: st ? st[1] : null,
                  dotY: dt ? dt[1] : null,
                  bg: s ? getComputedStyle(s).backgroundColor : null,
                  dotBg: o ? getComputedStyle(o).backgroundColor : null
                };
              });
              return {
                b,
                dp,
                wVis: !!(wEl && wEl.style.display !== 'none'),
                dVis: !!(dEl && dEl.style.display !== 'none'),
                dotX: dEl ? (parse3d(dEl.style.transform) || [null])[0] : null,
                expDotX: Math.round(px * dp) / dp,
                n: Object.assign({}, ALV.n),
                lanes
              };
            })()""")

        p2 = probe_state()
        ok(
            p2['wVis'] and p2['dVis']
            and abs(p2['dotX'] - p2['expDotX']) < 0.01
            and len(p2['lanes']) == 3
            and all(
                L['vis']
                and abs(L['v'] - 0.5) < 1e-6
                and abs(L['stripY'] - L['expY']) < 0.01
                and abs(L['dotY'] - L['expY']) < 0.01
                and L['bg'] == L['dotBg']
                for L in p2['lanes']
            )
            and p2['lanes'][0]['dd'] == 0 and p2['lanes'][1]['dd'] == 11 and p2['lanes'][2]['dd'] == 0,
            'Stopped at pos=2: all 3 lanes read v=0.5, strip & dot Y match exact snapped formula and dot X matches playhead',
            p2,
        )

        # Move playhead to pos=4 -> peaks/troughs (0.8, 0.9, 0.1)
        R("pos = 4; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        p4 = probe_state()
        exp4 = [0.8, 0.9, 0.1]
        ok(
            p4['wVis'] and p4['dVis']
            and abs(p4['dotX'] - p4['expDotX']) < 0.01
            and abs((p4['dotX'] - p2['dotX']) - 80.0) < 0.5
            and all(
                L['vis']
                and abs(L['v'] - ev) < 1e-6
                and abs(L['stripY'] - L['expY']) < 0.01
                and abs(L['dotY'] - L['expY']) < 0.01
                and L['stripY'] != p2['lanes'][i]['stripY']
                for i, (L, ev) in enumerate(zip(p4['lanes'], exp4))
            )
            and p4['n']['set'] >= p2['n']['set'] + 3,
            'Moving playhead to pos=4 updates all 3 strips & dots immediately (0.8, 0.9, 0.1) and shifts #alvD by 80px',
            {'dotDx': p4['dotX'] - p2['dotX'], 'vals': [L['v'] for L in p4['lanes']], 'n': p4['n']},
        )

        # Redraw at identical pos=4 -> ALV.n.skip rises, ALV.n.set stays unchanged
        cache_chk = J(R, r"""(() => {
          const before = Object.assign({}, ALV.n);
          const dp = (window.devicePixelRatio || 1) * ZOOM;
          alvSync(null, arr.width / dp, arr.height / dp);
          return { before, after: Object.assign({}, ALV.n) };
        })()""")
        ok(
            cache_chk['after']['set'] == cache_chk['before']['set']
            and cache_chk['after']['skip'] >= cache_chk['before']['skip'] + 3,
            'Unchanged playhead redraw caches transforms (ALV.n.set unchanged, ALV.n.skip += 3)',
            cache_chk,
        )

        # =====================================================================
        # 3. Past clip end, clip bypass, clip loop & muted parameter lane
        # =====================================================================
        R("pos = 10; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        p10 = probe_state()
        ok(
            p10['wVis'] and p10['dVis']
            and p10['lanes'][0]['vis'] is True and abs(p10['lanes'][0]['v'] - 0.5) < 1e-6
            and p10['lanes'][1]['vis'] is False and p10['lanes'][1]['v'] is None
            and p10['lanes'][2]['vis'] is True and abs(p10['lanes'][2]['v'] - 0.2) < 1e-6,
            'Past clip end (pos=10): p:vol stays visible (0.5), cut hides (null), p:pan falls back to S.pauto (0.2)',
            [{'k': L['k'], 'v': L['v'], 'vis': L['vis']} for L in p10['lanes']],
        )

        # Clip bypass (c.envOff) on both cut clip lane and e: envelope on p:pan lane
        R(r"""(() => {
          const { ek2 } = window.__alvIds;
          S.tracks[0].clips[0].envOff = { cut: true };
          S.tracks[1].clips[0].envOff = { [ek2]: true };
          pos = 4;
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        byp = probe_state()
        ok(
            byp['lanes'][0]['vis'] is True and abs(byp['lanes'][0]['v'] - 0.8) < 1e-6
            and byp['lanes'][1]['vis'] is False and byp['lanes'][1]['v'] is None
            and byp['lanes'][2]['vis'] is True and abs(byp['lanes'][2]['v'] - 0.2) < 1e-6,
            'Bypassed clip envelopes (c.envOff): cut lane hides and p:pan falls back from e: envelope to S.pauto (0.2)',
            [{'k': L['k'], 'v': L['v'], 'vis': L['vis']} for L in byp['lanes']],
        )

        # Clear bypass & test clip envelope loop (c1.envLoop.cut = 4 at pos = 6 -> wraps to lb = 2 -> 0.5 vs unlooped 0.6)
        loop_chk = J(R, r"""(() => {
          const c1 = S.tracks[0].clips[0];
          const c2 = S.tracks[1].clips[0];
          delete c1.envOff;
          delete c2.envOff;
          const unlooped = ALV_HOOKS.val(S.tracks[0], 'cut', 6, false);
          c1.envLoop = { cut: 4 };
          const looped = ALV_HOOKS.val(S.tracks[0], 'cut', 6, false);
          delete c1.envLoop;
          const restoredPan = ALV_HOOKS.val(S.tracks[1], 'p:' + window.__alvIds.id2, 4, false);
          return { unlooped, looped, restoredPan };
        })()""")
        ok(
            abs(loop_chk['unlooped'] - 0.6) < 1e-6
            and abs(loop_chk['looped'] - 0.5) < 1e-6
            and abs(loop_chk['restoredPan'] - 0.1) < 1e-6,
            'Clearing c.envOff restores clip envelope & c.envLoop wraps local beat modulo loop length (6 % 4 = 2 -> 0.5)',
            loop_chk,
        )

        # Muted parameter lane (S.pautoOff) -> muted grey #8a8d96 -> restored on unmute
        R("S.pautoOff = { [window.__alvIds.id1]: true }; pos = 4; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        muted_bg = J(R, r"""(() => {
          const s0 = document.querySelector('#alvW i');
          const d0 = document.querySelector('#alvD b');
          return {
            sBg: s0 ? getComputedStyle(s0).backgroundColor : null,
            dBg: d0 ? getComputedStyle(d0).backgroundColor : null,
            col: ALV.L[0] ? ALV.L[0].col : null
          };
        })()""")
        R("S.pautoOff = {}; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        unmuted_bg = J(R, r"""(() => {
          const s0 = document.querySelector('#alvW i');
          const d0 = document.querySelector('#alvD b');
          return {
            sBg: s0 ? getComputedStyle(s0).backgroundColor : null,
            dBg: d0 ? getComputedStyle(d0).backgroundColor : null,
            col: ALV.L[0] ? ALV.L[0].col : null,
            laneCol: laneInfo('p:' + window.__alvIds.id1).col
          };
        })()""")
        ok(
            muted_bg['col'] == '#8a8d96'
            and muted_bg['sBg'] == 'rgb(138, 141, 150)'
            and muted_bg['dBg'] == 'rgb(138, 141, 150)'
            and unmuted_bg['col'] == unmuted_bg['laneCol']
            and unmuted_bg['sBg'] != muted_bg['sBg']
            and unmuted_bg['sBg'] == unmuted_bg['dBg'],
            'Muted parameter lane (S.pautoOff) renders hairline & dot in #8a8d96 and restores lane colour on unmute',
            {'muted': muted_bg, 'unmuted': unmuted_bg},
        )

        # =====================================================================
        # 4. Off-screen playhead (!inV) & DOM pool reuse on lane removal
        # =====================================================================
        R("V.x = 20; pos = 4; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        offscr = J(R, r"""(() => {
          const wEl = document.getElementById('alvW');
          const dEl = document.getElementById('alvD');
          const s0 = wEl ? wEl.querySelector('i') : null;
          return {
            px: X0 + (curDisp() - V.x) * V.ppb - (SUBAP || 0),
            X0,
            wVis: !!(wEl && wEl.style.display !== 'none'),
            s0Vis: !!(s0 && s0.style.display !== 'none'),
            dHidden: !!(dEl && dEl.style.display === 'none'),
            gliding: ALV_HOOKS.stat().gliding
          };
        })()""")
        ok(
            offscr['px'] < offscr['X0'] - 1
            and offscr['wVis'] and offscr['s0Vis']
            and offscr['dHidden'] and offscr['gliding'] is False,
            'Off-screen playhead hides #alvD (dots) while keeping #alvW (full-lane hairlines) visible across the view',
            offscr,
        )

        # Scroll back & close one lane -> DOM pool hides extra node cleanly without leaking
        R(r"""(() => {
          V.x = 0; pos = 4;
          S.tracks[0].lanes = ['p:' + window.__alvIds.id1];
          layoutRows(); renderHeaders(); dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pool_chk = J(R, r"""(() => {
          const strips = [...document.querySelectorAll('#alvW i')];
          const dots = [...document.querySelectorAll('#alvD b')];
          return {
            lanes: ALV_HOOKS.stat().lanes,
            poolLen: ALV.ls.length,
            stripDisp: strips.map(e => e.style.display),
            dotDisp: dots.map(e => e.style.display),
            dVis: document.getElementById('alvD').style.display !== 'none'
          };
        })()""")
        ok(
            pool_chk['lanes'] == 2
            and pool_chk['poolLen'] == 3
            and pool_chk['stripDisp'] == ['', '', 'none']
            and pool_chk['dotDisp'] == ['', '', 'none']
            and pool_chk['dVis'] is True,
            'Closing a lane updates ALV_HOOKS.stat().lanes to 2 and hides the pooled 3rd strip/dot cleanly',
            pool_chk,
        )

        # Restore all 3 lanes
        R(r"""(() => {
          S.tracks[0].lanes = ['p:' + window.__alvIds.id1, 'cut', '+'];
          layoutRows(); renderHeaders(); dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 5. Live playback (live=true), real knob value, 30 Hz rate-gate & pxGlide
        # =====================================================================
        live_val = J(R, r"""(() => {
          const t1 = S.tracks[0], id1 = window.__alvIds.id1;
          const oldVol = t1.vol;
          pmScan(performance.now());
          t1.vol = SPEC_VOL.v(0.25);
          const stopped = ALV_HOOKS.val(t1, 'p:' + id1, 4, false);
          const playing = ALV_HOOKS.val(t1, 'p:' + id1, 4, true);
          t1.vol = oldVol;
          return { stopped, playing };
        })()""")
        ok(
            abs(live_val['stopped'] - 0.8) < 1e-6 and abs(live_val['playing'] - 0.25) < 0.02,
            'alvVal reads automation curve when stopped (0.8) and live PAREG knob value when playing (0.25)',
            live_val,
        )

        pre_play = J(R, "({ n: Object.assign({}, ALV.n), starts: ALV.G.starts })")
        R("pos = 0; UI.follow = false; UI.countIn = false; S.loop = false; toggle(); 0")
        pg.wait_for_function("()=>AudioLab.run('play.on && curDisp() > 0.8')", timeout=8000)
        pg.wait_for_timeout(350)

        # Check live updates, pxGlide, and deterministic 32 ms fast-path rate-gate while playing
        play_chk = J(R, r"""(() => {
          const dp = (window.devicePixelRatio || 1) * ZOOM;
          const ww = arr.width / dp, hh = arr.height / dp;
          const st = ALV_HOOKS.stat();
          const starts = ALV.G.starts;
          // Deterministic 32 ms rate-gate probe: first fast call runs, immediate second fast call skips, full draw bypasses gate
          ALV.t = 0;
          alvSync(null, ww, hh);
          const c1 = ALV.n.set + ALV.n.skip;
          alvSync(null, ww, hh);
          const c2 = ALV.n.set + ALV.n.skip;
          alvSync(arr.getContext('2d'), ww, hh);
          const c3 = ALV.n.set + ALV.n.skip;
          return {
            playing: play.on,
            beat: curDisp(),
            stat: st,
            starts,
            gateSkipped: c2 === c1,
            fullBypassed: c3 >= c2 + 3,
            c1, c2, c3
          };
        })()""")
        R("stop(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        after_stop = J(R, "ALV_HOOKS.stat()")
        ok(
            play_chk['playing'] is True
            and play_chk['beat'] > 0.8
            and play_chk['stat']['n']['set'] > pre_play['n']['set'] + 5
            and play_chk['starts'] > pre_play['starts']
            and play_chk['gateSkipped'] is True
            and play_chk['fullBypassed'] is True
            and after_stop['gliding'] is False,
            'During playback: strips advance, #alvD glides via pxGlide, 32 ms fast-path gate holds, full draw bypasses, stop cancels glide',
            {'pre': pre_play, 'play': play_chk, 'afterStop': after_stop},
        )

        # =====================================================================
        # 6. Off-switches (UI.alv, Lightest, Live mode), Overview, 90% scale & Light theme
        # =====================================================================
        # 6a. UI.alv = false
        R("UI.alv = false; pos = 4; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        off_ui = J(R, r"""({
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        R("delete UI.alv; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        on_ui = J(R, r"""({
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        ok(
            off_ui == {'on': False, 'wDisp': 'none', 'dDisp': 'none'}
            and on_ui == {'on': True, 'wDisp': '', 'dDisp': ''},
            'UI.alv=false disables ALV and hides #alvW & #alvD; removing it restores both',
            {'off': off_ui, 'on': on_ui},
        )

        # 6b. Lightest mode (pmSetStop(0) -> body.fxmin)
        R("pmSetStop(0); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        off_min = J(R, r"""({
          fxmin: document.body.classList.contains('fxmin'),
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        R("pmSetStop(3); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        on_min = J(R, r"""({
          fxmin: document.body.classList.contains('fxmin'),
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display
        })""")
        ok(
            off_min == {'fxmin': True, 'on': False, 'wDisp': 'none', 'dDisp': 'none'}
            and on_min == {'fxmin': False, 'on': True, 'wDisp': ''},
            'Lightest mode (body.fxmin) hides ALV; restoring performance stop brings it back',
            {'off': off_min, 'on': on_min},
        )

        # 6c. Live mode: Strong (79) keeps ALV on; Very strong (80) turns it off via lvmchange; Off restores via lvmchange
        R("lvmSetLevel(79); lvmSetMode('live'); 0")
        pg.evaluate(WAIT_FRAME)
        lvm79 = J(R, r"""({
          live: lvmLive(),
          lv: lvmLv(),
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display
        })""")
        R("lvmSetLevel(80); 0")
        pg.evaluate(WAIT_FRAME)
        lvm80 = J(R, r"""({
          live: lvmLive(),
          lv: lvmLv(),
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        R("lvmSetMode('off'); 0")
        pg.evaluate(WAIT_FRAME)
        lvm_off = J(R, r"""({
          live: lvmLive(),
          on: alvOn(),
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        ok(
            lvm79 == {'live': True, 'lv': 79, 'on': True, 'wDisp': ''}
            and lvm80 == {'live': True, 'lv': 80, 'on': False, 'wDisp': 'none', 'dDisp': 'none'}
            and lvm_off == {'live': False, 'on': True, 'wDisp': '', 'dDisp': ''},
            'Live mode keeps ALV on at Strong (79), hides at Very strong (80+) via lvmchange, and restores on Off',
            {'lvm79': lvm79, 'lvm80': lvm80, 'off': lvm_off},
        )

        # 6d. Overview mode hides ALV while open and restores after leaving
        R("ovwEnter(); 0")
        pg.wait_for_function("()=>AudioLab.run('OVW.on && !OVW.a')", timeout=5000)
        pg.evaluate(WAIT_FRAME)
        ovw_in = J(R, r"""({
          ovwOn: OVW.on,
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        R("ovwLeave(null); 0")
        pg.wait_for_function("()=>AudioLab.run('!OVW.on && !OVW.a')", timeout=5000)
        pg.evaluate(WAIT_FRAME)
        ovw_out = J(R, r"""({
          ovwOn: OVW.on,
          wDisp: document.getElementById('alvW').style.display,
          dDisp: document.getElementById('alvD').style.display
        })""")
        ok(
            ovw_in['ovwOn'] is True and ovw_in['wDisp'] == 'none' and ovw_in['dDisp'] == 'none'
            and ovw_out['ovwOn'] is False and ovw_out['wDisp'] == '' and ovw_out['dDisp'] == '',
            'Overview mode hides #alvW & #alvD while active and restores both when leaving Overview',
            {'in': ovw_in, 'out': ovw_out},
        )

        # 6e. 90% interface scale (--alvH = 1/dp = 1/0.9) & Light theme ('chart')
        R(r"""(() => {
          UI.scale = 90;
          applyScale();
          if (typeof lfTmPick === 'function' && typeof TM_THEMES === 'object'
              && TM_THEMES.chart && TM_THEMES.chart.sets && TM_THEMES.chart.sets.light) {
            lfTmPick('chart', 'light');
          } else if (typeof tmApply === 'function') {
            tmApply('chart');
          }
          dirty = true;
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        sl_chk = J(R, r"""(() => {
          const wEl = document.getElementById('alvW');
          const dEl = document.getElementById('alvD');
          const dp = (window.devicePixelRatio || 1) * ZOOM;
          const alvH = parseFloat(wEl ? wEl.style.getPropertyValue('--alvH') : '0');
          return {
            zoom: ZOOM,
            dp,
            alvH,
            expH: Math.max(0.5, 1 / dp),
            isLight: document.documentElement.classList.contains('tm-light') || document.body.classList.contains('th-light') || UI.theme === 'chart',
            wVis: !!(wEl && wEl.style.display !== 'none'),
            dVis: !!(dEl && dEl.style.display !== 'none'),
            lanes: ALV_HOOKS.stat().lanes
          };
        })()""")
        ok(
            abs(sl_chk['zoom'] - 0.9) < 0.02
            and abs(sl_chk['alvH'] - sl_chk['expH']) < 0.02
            and sl_chk['isLight'] is True
            and sl_chk['wVis'] and sl_chk['dVis']
            and sl_chk['lanes'] == 3,
            '90% scale updates --alvH to 1/dp (1 screen pixel) and Light theme (chart) keeps all 3 hairlines & dots visible',
            sl_chk,
        )

        # Clean state restoration
        R(f"""((B) => {{
          stop();
          if (B.alv === undefined) delete UI.alv; else UI.alv = B.alv;
          if (typeof lvmSetLevel === 'function') lvmSetLevel(B.lvmLv);
          if (typeof lvmSetMode === 'function') lvmSetMode(B.lvm);
          if (B.pm) UI.pm = B.pm;
          UI.liteMan = B.liteMan;
          if (typeof pmApply === 'function') pmApply();
          UI.scale = B.scale;
          applyScale();
          UI.follow = B.follow;
          UI.countIn = B.countIn;
          if (B.tracksRight !== !!UI.tracksRight) {{ UI.tracksRight = B.tracksRight; applyLayout(); }}
          if (B.tmId && typeof lfTmPick === 'function' && B.tmMode) lfTmPick(B.tmId, B.tmMode);
          else if (B.tmId && typeof tmApply === 'function') tmApply(B.tmId);
          delete window.__alvIds;
          dirty = true;
          return 0;
        }})({json.dumps(BASE)})""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors or page errors', logs[:5])
        b.close()

    print(f'taskALV: {N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
