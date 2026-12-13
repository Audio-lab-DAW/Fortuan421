#!/usr/bin/env python3
# for: task GEM-47
# target: task AOV (13 Dec 2026, v1.312: automation strip under the Map drawn from lane data, follows view, hides when thin)
"""Task AOV (Automation strip under the Map drawn from lane data, follows view & zoom, hides when thin):
   - Presence & empty state:
     * LFAU, LFAU_MIN (96), lfAuIds, lfAuLanes, lfAuSeg, lfAuPath, lfAuChk, lfAuFrame, lfAuSig,
       lfMvVis and #lfAu canvas inside #mapw .cv exist.
     * With no active parameter automation and no clip envelopes, lfAuIds() is empty, LFAU.on is
       false, #mapw lacks .lfauOn, and #lfAu is hidden (display:none, width:0).
   - Activation, lane collection & colours (lfAuIds, lfAuLanes):
     * Clip-only automation (S.pauto empty) activates LFAU.on at normal Map height (UI.mapH=140),
       sets #mapw.lfauOn, displays #lfAu (height 26px, non-zero canvas), and spans [c.start+B.s, c.start+B.e]
       with hold=false and lane colour dsAutoCol(k).
     * Parameter lanes (S.pauto[id]), clip envelopes (c.env[k]) and aliased clip envelopes
       (c.env['e:'+id]) are collected with exact ranges, hold flags and lane colours.
     * Bypassed clip envelopes (c.envOff[k]) and disabled parameter lanes (S.pautoOff[id] / aqoOff)
       are excluded from lfAuLanes(), change lfAuSig() and trigger a redraw; re-enabling restores them.
     * Custom clip envelope boxes (c.envBox[k]) clamp [a, z] to [c.start+max(0,B.s), c.start+min(c.len,B.e)].
   - Segment curve & shape math (lfAuSeg):
     * lfAuSeg(a, z, t) matches a.v + (z.v - a.v) * tlF(t, a) for linear, bent (c=0.6/-0.6) and
       shaped (sc, st, sn, pu) segments.
   - Canvas pixel fidelity (#lfAu):
     * Parameter lane (including bent curve c=0.6, vertical jump and post-last-dot hold=true)
       draws coloured stroke pixels whose centroid Y matches envAt(pts, bt, .5) within tolerance.
     * Clip envelope (hold=false) draws coloured stroke pixels strictly inside [Q.a, Q.z] and
       none outside the clip bounds.
     * Looping clip envelope (c.envLoop[k]=4 across a 12-beat clip) sets Q.loop=4 and repeats the
       wave pixels identically across passes 1, 2 and 3.
   - Follows view, zoom, playhead, data edits, late registration & zero-cost rest:
     * Scrolling V.x redraws, updates LFAU.vx and shifts the drawn curve to match envAt at the new X.
     * Zooming V.ppb redraws, updates LFAU.pp and rescales the curve accurately.
     * Moving playhead pos redraws and renders a 1px vertical white playhead line at the playhead X.
     * At rest (nothing moving), waiting produces zero additional draws (LFAU.draws unchanged).
     * Starting and stopping playback produces zero draws once playback stops (no post-pause drift).
     * Late parameter registration: S.pauto for an unregistered FX parameter is ignored until the FX
       registers in PAREG, at which point lfAuSig() changes and lfAuChk() automatically redraws the strip.
     * Direct dot value mutation without drawArr() is caught by lfAuChk() and triggers a redraw.
   - Thin Map bar hiding & recovery:
     * Shrinking Map height below LFAU_MIN (UI.mapH=70) hides the strip (LFAU.on=false, no .lfauOn,
       display:none), empties the canvas (width===0, height===0), and draws nothing on scroll/zoom/pos.
     * Expanding Map height back to 140 re-enables LFAU.on, restores #lfAu and redraws.
   - Clean state restoration & zero console/page errors.
   python3 tools/ui-tests/taskAOV.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function lfAuLanes(' not in SRC or 'const LFAU_MIN=' not in SRC:
    print('task AOV is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('aovi')) {
    sessionStorage.setItem('aovi', '1');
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


def wait_draw(pg, prev_draws, timeout=4000):
    try:
        pg.wait_for_function(
            "d => AudioLab.run('LFAU.draws') > d",
            arg=prev_draws,
            timeout=timeout,
        )
        pg.evaluate(WAIT_FRAME)
        return True
    except Exception:
        return False


def wait_on(pg, want_on, timeout=4000):
    try:
        pg.wait_for_function(
            "w => AudioLab.run('!!LFAU.on') === w",
            arg=bool(want_on),
            timeout=timeout,
        )
        pg.evaluate(WAIT_FRAME)
        return True
    except Exception:
        return False


def wait_sig_settled(pg, timeout=4000):
    try:
        pg.wait_for_function(
            "() => AudioLab.run('LFAU.sg === lfAuSig() && !LFAU.dirty')",
            timeout=timeout,
        )
        pg.evaluate(WAIT_FRAME)
        return True
    except Exception:
        return False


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

        BASE = J(R, r"""({
          mapH: UI.mapH ?? 110,
          scale: UI.scale ?? 100,
          tracksRight: !!UI.tracksRight,
          follow: !!UI.follow
        })""")

        # 1. Presence & empty state (no automation)
        pg.evaluate(
            'r => AudioLab.build(r)',
            {
                'bpm': 120,
                'tracks': [
                    {'name': 'Lead', 'preset': 'acid', 'clips': []},
                ],
            },
        )
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
          stop();
          UI.follow = false;
          if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
          if ((UI.scale ?? 100) !== 100) { UI.scale = 100; applyScale(); }
          S.pauto = {};
          S.pautoOff = {};
          S.tracks.forEach(t => { t.clips = []; t.lanes = []; });
          V.x = 0; V.y = 0; V.ppb = 40; pos = 0; UI.amf = false;  // task AMF: these checks use the arrangement window (old mode)
          UI.mapH = 140;
          applyMapH();
          layoutRows();
          renderHeaders();
          changed(false);
          dirty = true;
          lfMvInit();
          lfMvVis();
        })()""")
        pg.wait_for_timeout(450)
        R("lfMvVis()")
        pg.evaluate(WAIT_FRAME)

        pres = J(R, r"""(() => {
          const mw = document.getElementById('mapw');
          const cv = document.getElementById('lfAu');
          return {
            hasObj: typeof LFAU === 'object' && LFAU !== null,
            minH: typeof LFAU_MIN === 'number' ? LFAU_MIN : -1,
            fns: ['lfAuIds', 'lfAuLanes', 'lfAuSeg', 'lfAuPath', 'lfAuChk', 'lfAuFrame', 'lfAuSig', 'lfMvVis']
              .every(fn => typeof eval(fn) === 'function'),
            inMapCv: !!(cv && mw && cv.parentElement === mw.querySelector('.cv')),
            ids: lfAuIds(),
            lanes: lfAuLanes().length,
            on: !!LFAU.on,
            cls: !!(mw && mw.classList.contains('lfauOn')),
            disp: cv ? getComputedStyle(cv).display : null,
            cw: cv ? cv.width : -1,
            pmH: PM1BV.h
          };
        })()""")
        ok(pres['hasObj'] and pres['fns'] and pres['minH'] == 96, 'AOV globals, helpers and LFAU_MIN=96 exist', pres)
        ok(pres['inMapCv'], '#lfAu canvas lives inside #mapw .cv', pres)
        ok(
            pres['ids'] == [] and pres['lanes'] == 0 and (not pres['on']) and (not pres['cls'])
            and pres['disp'] == 'none' and pres['cw'] == 0,
            'empty song keeps strip off, no .lfauOn, display:none and zero-size canvas',
            pres,
        )

        # Install pixel-sampling helper on window.__aov
        R(r"""(() => {
          window.__aov = {
            colAt(beat) {
              const cv = document.getElementById('lfAu');
              const g = cv.getContext('2d');
              const W = cv.width, H = cv.height;
              const wb = Math.max(1e-6, arrW / V.ppb);
              const x = Math.max(1, Math.min(W - 2, Math.round(((beat - V.x) / wb) * W)));
              const d = g.getImageData(x, 0, 1, H).data;
              const ys = [];
              for (let y = 0; y < H; y++) {
                const r = d[y * 4], gr = d[y * 4 + 1], bl = d[y * 4 + 2], a = d[y * 4 + 3];
                const chroma = Math.max(r, gr, bl) - Math.min(r, gr, bl);
                if (a > 140 && chroma > 35) ys.push(y);
              }
              const dpr = (window.devicePixelRatio || 1) * ZOOM;
              const h = H / dpr;
              return { x, W, H, dpr, h, ys, yAvg: ys.length ? ys.reduce((a, b) => a + b, 0) / ys.length : null };
            },
            phCol(beat) {
              const cv = document.getElementById('lfAu');
              const g = cv.getContext('2d');
              const W = cv.width, H = cv.height;
              const wb = Math.max(1e-6, arrW / V.ppb);
              const dpr = (window.devicePixelRatio || 1) * ZOOM;
              const w = W / dpr;
              const lx = Math.round(((beat - V.x) / wb) * w);
              const px = Math.max(4, Math.min(W - 5, Math.round(lx * dpr)));
              const countWhite = col => {
                const d = g.getImageData(col, 0, 1, H).data;
                let n = 0;
                for (let y = 0; y < H; y++) {
                  const r = d[y * 4], gr = d[y * 4 + 1], bl = d[y * 4 + 2], a = d[y * 4 + 3];
                  if (r > 235 && gr > 235 && bl > 235 && a >= 105 && a <= 170) n++;
                }
                return n;
              };
              const at = Math.max(countWhite(px), countWhite(px - 1), countWhite(px + 1));
              return { px, H, at, left: countWhite(px - 4), right: countWhite(px + 4) };
            }
          };
        })()""")

        # 2. Clip-only automation activates strip + exact clip span & colour
        d0 = J(R, "LFAU.draws")
        R(r"""(() => {
          const t = S.tracks[0];
          const c = aiPutClip(t, 20, 12, 'ClipA', [{ p: 60, s: 0, l: 2, v: 100 }]);
          c.env = { cut: [{ b: 0, v: 0.1 }, { b: 6, v: 0.9 }, { b: 12, v: 0.2 }] };
          delete c.envL; delete c.envBox; delete c.envOff; delete c.envLoop;
          t.lanes = ['cut'];
          tlNormAll();
          renderHeaders();
          layoutRows();
          dirty = true;
          changed(false);
          lfMvVis();
        })()""")
        ok(wait_on(pg, True) and wait_draw(pg, d0), 'clip-only automation activates strip and draws')

        st_clip = J(R, r"""(() => {
          const mw = document.getElementById('mapw'), cv = document.getElementById('lfAu');
          const cs = getComputedStyle(cv);
          const L = lfAuLanes();
          return {
            on: LFAU.on,
            cls: mw.classList.contains('lfauOn'),
            disp: cs.display,
            cssH: parseFloat(cs.height),
            cw: cv.width,
            ch: cv.height,
            lanesN: LFAU.lanes,
            L: L.map(q => ({ n: q.pts.length, off: q.off, a: q.a, z: q.z, loop: q.loop, hold: q.hold, col: q.col })),
            cutCol: dsAutoCol('cut')
          };
        })()""")
        ok(
            st_clip['on'] and st_clip['cls'] and st_clip['disp'] == 'block'
            and abs(st_clip['cssH'] - 26) < 1 and st_clip['cw'] > 0 and st_clip['ch'] > 0,
            'strip visible at normal Map height with .lfauOn, 26px height and non-zero canvas',
            st_clip,
        )
        ok(
            st_clip['lanesN'] == 1 and len(st_clip['L']) == 1
            and st_clip['L'][0]['off'] == 20 and st_clip['L'][0]['a'] == 20 and st_clip['L'][0]['z'] == 32
            and st_clip['L'][0]['hold'] is False and st_clip['L'][0]['loop'] == 0
            and st_clip['L'][0]['col'] == st_clip['cutCol'],
            'clip-only lane entry has exact [start, start+len], hold=false, loop=0 and dsAutoCol("cut")',
            st_clip['L'],
        )

        # 3. Parameter lane + clip envelope + aliased e: envelope + bypass/disable + envBox
        d0 = J(R, "LFAU.draws")
        R(r"""(() => {
          const t = S.tracks[0];
          pmScan(performance.now());
          const pid = 't:' + t.id + ':vol';
          const panId = 't:' + t.id + ':pan';
          S.pauto = {
            [pid]: [
              { b: 0, v: 0.2 },
              { b: 4, v: 0.9, c: 0.6 },
              { b: 8, v: 0.3 },
              { b: 8, v: 0.8 },
              { b: 16, v: 0.1 }
            ]
          };
          S.pautoOff = {};
          const c = t.clips[0];
          delete c.envL; delete c.envBox; delete c.envOff; delete c.envLoop;
          c.env = {
            cut: [{ b: 0, v: 0.1 }, { b: 6, v: 0.9 }, { b: 12, v: 0.2 }],
            ['e:' + panId]: [{ b: 0, v: 0.4 }, { b: 12, v: 0.7 }]
          };
          t.lanes = ['p:' + pid, 'cut', 'p:' + panId];
          tlNormAll();
          renderHeaders();
          layoutRows();
          dirty = true;
          changed(false);
          lfMvVis();
        })()""")
        ok(wait_draw(pg, d0), 'adding parameter lane and aliased e: envelope triggers redraw')

        mix3 = J(R, r"""(() => {
          const t = S.tracks[0];
          const pid = 't:' + t.id + ':vol', panId = 't:' + t.id + ':pan';
          const L = lfAuLanes();
          return {
            lanes: LFAU.lanes,
            list: L.map(q => ({ n: q.pts.length, off: q.off, a: q.a, z: q.z, hold: q.hold, col: q.col })),
            expCols: [dsAutoCol('p:' + pid), dsAutoCol('cut'), dsAutoCol('p:' + panId)]
          };
        })()""")
        ok(
            mix3['lanes'] == 3 and len(mix3['list']) == 3
            and mix3['list'][0]['hold'] is True and mix3['list'][0]['off'] == 0
            and mix3['list'][0]['a'] == -1e9 and mix3['list'][0]['z'] == 1e9
            and mix3['list'][1]['hold'] is False and mix3['list'][2]['hold'] is False
            and [q['col'] for q in mix3['list']] == mix3['expCols'],
            'lfAuLanes collects p: lane, clip cut envelope and aliased e: envelope with exact lane colours',
            mix3,
        )

        # Bypassing clip envelope excludes it and redraws
        sig_before = J(R, "lfAuSig()")
        d0 = J(R, "LFAU.draws")
        R("(()=>{const c=S.tracks[0].clips[0];c.envOff={cut:true};dirty=true;drawArr()})()")
        ok(wait_draw(pg, d0), 'bypassing c.envOff.cut redraws strip')
        byp = J(R, "({sig:lfAuSig(), n:lfAuLanes().length, lanes:LFAU.lanes})")
        ok(byp['sig'] != sig_before and byp['n'] == 2 and byp['lanes'] == 2, 'c.envOff.cut excludes bypassed clip envelope', byp)

        # Restore clip bypass & disable parameter lane via S.pautoOff
        d0 = J(R, "LFAU.draws")
        R("(()=>{const t=S.tracks[0],c=t.clips[0];c.envOff={};S.pautoOff={['t:'+t.id+':vol']:true};dirty=true;drawArr()})()")
        ok(wait_draw(pg, d0), 'disabling S.pautoOff[pid] redraws strip')
        dis = J(R, "({n:lfAuLanes().length, lanes:LFAU.lanes, holdAny:lfAuLanes().some(q=>q.hold)})")
        ok(dis['n'] == 2 and dis['lanes'] == 2 and (not dis['holdAny']), 'aqoOff(id) excludes disabled parameter lane', dis)

        # Custom envBox clamping
        box_chk = J(R, r"""(() => {
          const t = S.tracks[0], c = t.clips[0];
          S.pautoOff = {};
          delete c.envL;
          c.env.cut = [{ b: 3, v: 0.2 }, { b: 7, v: 0.8 }];
          c.envBox = { cut: { s: 2, e: 8 } };
          const q1 = lfAuLanes().find(q => !q.hold && q.col === dsAutoCol('cut'));
          c.envBox = { cut: { s: -4, e: 20 } };
          const q2 = lfAuLanes().find(q => !q.hold && q.col === dsAutoCol('cut'));
          delete c.envBox;
          return {
            narrow: q1 ? [q1.a, q1.z] : null,
            clamped: q2 ? [q2.a, q2.z] : null,
            start: c.start,
            len: c.len
          };
        })()""")
        ok(
            box_chk['narrow'] == [22, 28] and box_chk['clamped'] == [20, 32],
            'clip envelope box narrows [a,z] inside clip and clamps overflow to [c.start, c.start+c.len]',
            box_chk,
        )

        # 4. Curve & shape math (lfAuSeg matches tlF)
        seg_chk = J(R, r"""(() => {
          const cases = [
            { a: { b: 0, v: 0.2 }, z: { b: 4, v: 0.8 }, ts: [0, 0.25, 0.5, 0.75, 1] },
            { a: { b: 0, v: 0.9, c: 0.6 }, z: { b: 4, v: 0.3 }, ts: [0.2, 0.5, 0.8] },
            { a: { b: 0, v: 0.1, c: -0.6 }, z: { b: 4, v: 0.9 }, ts: [0.2, 0.5, 0.8] },
            { a: { b: 0, v: 0.2, s: 'sc', c: 0.4 }, z: { b: 4, v: 0.8 }, ts: [0.25, 0.5, 0.75] },
            { a: { b: 0, v: 0.1, s: 'st', c: 0.2 }, z: { b: 4, v: 0.9 }, ts: [0.1, 0.4, 0.7] },
            { a: { b: 0, v: 0.2, s: 'sn', c: 0.3 }, z: { b: 4, v: 0.8 }, ts: [0.15, 0.5, 0.85] },
            { a: { b: 0, v: 0.1, s: 'pu', c: 0.2 }, z: { b: 4, v: 0.9 }, ts: [0.1, 0.5, 0.9] }
          ];
          let maxErr = 0, bentMid = 0, linMid = 0;
          for (const cs of cases) {
            for (const t of cs.ts) {
              const got = lfAuSeg(cs.a, cs.z, t);
              const exp = cs.a.v + (cs.z.v - cs.a.v) * tlF(t, cs.a);
              maxErr = Math.max(maxErr, Math.abs(got - exp));
            }
          }
          bentMid = lfAuSeg(cases[1].a, cases[1].z, 0.5);
          linMid = 0.6;
          return { maxErr, bentMid, bentDiffFromLin: Math.abs(bentMid - linMid) };
        })()""")
        ok(
            seg_chk['maxErr'] < 1e-12 and seg_chk['bentDiffFromLin'] > 0.05,
            'lfAuSeg matches tlF across linear, bent and shaped segments (sc/st/sn/pu)',
            seg_chk,
        )

        # 5. Canvas pixel fidelity: isolated parameter lane (linear, curved, jump, hold=true)
        d0 = J(R, "LFAU.draws")
        R(r"""(() => {
          const t = S.tracks[0];
          const pid = 't:' + t.id + ':vol';
          t.clips = [];
          S.pauto = {
            [pid]: [
              { b: 0, v: 0.2 },
              { b: 4, v: 0.9, c: 0.6 },
              { b: 8, v: 0.3 },
              { b: 8, v: 0.8 },
              { b: 16, v: 0.1 }
            ]
          };
          S.pautoOff = {};
          t.lanes = ['p:' + pid];
          V.x = 0; V.ppb = 40; pos = 0; UI.amf = false;
          dirty = true;
          drawArr();
        })()""")
        ok(wait_draw(pg, d0), 'isolated parameter lane redraws')

        px_param = J(R, r"""(() => {
          const t = S.tracks[0], pid = 't:' + t.id + ':vol', pts = S.pauto[pid];
          return [3, 6, 12, 22].map(bt => {
            const s = window.__aov.colAt(bt);
            const v = envAt(pts, bt, 0.5);
            const yExp = (3 + (1 - v) * (s.h - 6)) * s.dpr;
            return { bt, v, n: s.ys.length, yAvg: s.yAvg, yExp, tol: 3 * s.dpr };
          });
        })()""")
        for row in px_param:
            ok(
                row['n'] > 0 and row['yAvg'] is not None and abs(row['yAvg'] - row['yExp']) <= row['tol'],
                f"p: lane pixel height matches envAt at beat {row['bt']} (v={row['v']:.3f})",
                row,
            )

        # 5b. Canvas pixel fidelity: isolated clip envelope (hold=false: inside only, none outside)
        d0 = J(R, "LFAU.draws")
        R(r"""(() => {
          const t = S.tracks[0];
          S.pauto = {};
          t.clips = [];
          const c = aiPutClip(t, 8, 8, 'BoxClip', [{ p: 60, s: 0, l: 2, v: 100 }]);
          c.env = { cut: [{ b: 0, v: 0.2 }, { b: 8, v: 0.8 }] };
          delete c.envL; delete c.envBox; delete c.envOff; delete c.envLoop;
          t.lanes = ['cut'];
          tlNormAll();
          V.x = 0; V.ppb = 40; pos = 0; UI.amf = false;
          dirty = true;
          drawArr();
        })()""")
        ok(wait_draw(pg, d0), 'isolated clip envelope redraws')

        px_clip = J(R, r"""(() => {
          const c = S.tracks[0].clips[0], pts = c.env.cut;
          const outL = window.__aov.colAt(4);
          const in1 = window.__aov.colAt(10);
          const in2 = window.__aov.colAt(14);
          const outR = window.__aov.colAt(19);
          const expY = (bt, s) => (3 + (1 - envAt(pts, bt - c.start, 0.5)) * (s.h - 6)) * s.dpr;
          return {
            outL: outL.ys.length,
            outR: outR.ys.length,
            in1: { n: in1.ys.length, yAvg: in1.yAvg, yExp: expY(10, in1), tol: 3 * in1.dpr },
            in2: { n: in2.ys.length, yAvg: in2.yAvg, yExp: expY(14, in2), tol: 3 * in2.dpr }
          };
        })()""")
        ok(
            px_clip['outL'] == 0 and px_clip['outR'] == 0,
            'clip envelope (hold=false) draws zero coloured pixels outside [c.start, c.start+c.len]',
            px_clip,
        )
        ok(
            px_clip['in1']['n'] > 0 and abs(px_clip['in1']['yAvg'] - px_clip['in1']['yExp']) <= px_clip['in1']['tol']
            and px_clip['in2']['n'] > 0 and abs(px_clip['in2']['yAvg'] - px_clip['in2']['yExp']) <= px_clip['in2']['tol'],
            'clip envelope pixel heights match envAt inside clip bounds (beats 10 and 14)',
            px_clip,
        )

        # 5c. Looping clip envelope repeats identically across passes
        d0 = J(R, "LFAU.draws")
        R(r"""(() => {
          const t = S.tracks[0];
          t.clips = [];
          const c = aiPutClip(t, 4, 12, 'LoopClip', [{ p: 60, s: 0, l: 2, v: 100 }]);
          c.env = { cut: [{ b: 0, v: 0.15 }, { b: 2, v: 0.85 }, { b: 4, v: 0.15 }] };
          c.envLoop = { cut: 4 };
          delete c.envL; delete c.envBox; delete c.envOff;
          t.lanes = ['cut'];
          tlNormAll();
          V.x = 0; V.ppb = 40; pos = 0; UI.amf = false;
          dirty = true;
          drawArr();
        })()""")
        ok(wait_draw(pg, d0), 'looping clip envelope redraws')

        px_loop = J(R, r"""(() => {
          const L = lfAuLanes();
          const peaks = [6, 10, 14].map(bt => {
            const s = window.__aov.colAt(bt);
            const yExp = (3 + (1 - 0.85) * (s.h - 6)) * s.dpr;
            return { bt, n: s.ys.length, yAvg: s.yAvg, yExp, tol: 3 * s.dpr };
          });
          return { loop: L[0] ? L[0].loop : 0, peaks };
        })()""")
        ok(
            px_loop['loop'] == 4
            and all(q['n'] > 0 and abs(q['yAvg'] - q['yExp']) <= q['tol'] for q in px_loop['peaks']),
            'looping clip envelope (loop=4) repeats peak height across passes 1, 2 and 3 (beats 6, 10, 14)',
            px_loop,
        )

        # 6. Follows scroll (V.x), zoom (V.ppb), playhead (pos), zero-cost rest, and play/stop freeze
        d0 = J(R, "LFAU.draws")
        R(r"""(() => {
          const t = S.tracks[0], pid = 't:' + t.id + ':vol';
          t.clips = [];
          S.pauto = {
            [pid]: [
              { b: 0, v: 0.2 },
              { b: 4, v: 0.9, c: 0.6 },
              { b: 8, v: 0.3 },
              { b: 16, v: 0.1 }
            ]
          };
          S.pautoOff = {};
          t.lanes = ['p:' + pid];
          V.x = 0; V.ppb = 40; pos = 0; UI.amf = false;
          dirty = true;
          drawArr();
        })()""")
        wait_draw(pg, d0)

        # Scroll V.x
        d0 = J(R, "LFAU.draws")
        R("(()=>{V.x=4;dirty=true})()")
        ok(wait_draw(pg, d0), 'scrolling V.x redraws the automation strip')
        sc_res = J(R, r"""(() => {
          const pid = 't:' + S.tracks[0].id + ':vol', pts = S.pauto[pid];
          const s = window.__aov.colAt(6);
          const v = envAt(pts, 6, 0.5);
          return { vx: LFAU.vx, n: s.ys.length, yAvg: s.yAvg, yExp: (3 + (1 - v) * (s.h - 6)) * s.dpr, tol: 3 * s.dpr };
        })()""")
        ok(
            sc_res['vx'] == 4 and sc_res['n'] > 0 and abs(sc_res['yAvg'] - sc_res['yExp']) <= sc_res['tol'],
            'drawn curve shifts accurately after scrolling V.x=4',
            sc_res,
        )

        # Zoom V.ppb
        d0 = J(R, "LFAU.draws")
        R("(()=>{V.ppb=80;dirty=true})()")
        ok(wait_draw(pg, d0), 'zooming V.ppb redraws the automation strip')
        zm_res = J(R, r"""(() => {
          const pid = 't:' + S.tracks[0].id + ':vol', pts = S.pauto[pid];
          const s = window.__aov.colAt(6);
          const v = envAt(pts, 6, 0.5);
          return { pp: LFAU.pp, n: s.ys.length, yAvg: s.yAvg, yExp: (3 + (1 - v) * (s.h - 6)) * s.dpr, tol: 3 * s.dpr };
        })()""")
        ok(
            zm_res['pp'] == 80 and zm_res['n'] > 0 and abs(zm_res['yAvg'] - zm_res['yExp']) <= zm_res['tol'],
            'drawn curve rescales accurately after zooming V.ppb=80',
            zm_res,
        )

        # Playhead move & pixel check
        d0 = J(R, "LFAU.draws")
        R("(()=>{pos=10;dirty=true})()")
        ok(wait_draw(pg, d0), 'moving playhead pos redraws the automation strip')
        ph_res = J(R, "window.__aov.phCol(10)")
        ok(
            ph_res['at'] >= ph_res['H'] * 0.65 and ph_res['left'] <= 3 and ph_res['right'] <= 3,
            'playhead draws a crisp 1px vertical white line at pos=10',
            ph_res,
        )

        # Zero cost at rest
        pg.wait_for_timeout(350)
        rest0 = J(R, "LFAU.draws")
        pg.wait_for_timeout(800)
        rest1 = J(R, "LFAU.draws")
        ok(rest1 == rest0, f'zero cost at rest: no draws while idle ({rest0} -> {rest1})')

        # Play then stop: stops drawing immediately once stopped
        R("toggle()")
        pg.wait_for_timeout(600)
        R("if(play.on)toggle()")
        pg.wait_for_timeout(450)
        stop0 = J(R, "LFAU.draws")
        pg.wait_for_timeout(900)
        stop1 = J(R, "LFAU.draws")
        ok(stop1 == stop0, f'stops drawing completely when playback stops ({stop0} -> {stop1})')

        # 7. Late parameter registration & edit detection via lfAuChk (without manual drawArr)
        late_pre = J(R, r"""(() => {
          const t = S.tracks[0];
          const lid = 'f:' + t.id + ':aovfx1:mix';
          t.fx = (t.fx || []).filter(m => m.id !== 'aovfx1');
          pmScan(performance.now());
          S.pauto[lid] = [{ b: 0, v: 0.25 }, { b: 12, v: 0.75 }];
          return {
            lid,
            inReg: PAREG.has(lid),
            lanes: lfAuLanes().length,
            sig: lfAuSig(),
            draws: LFAU.draws
          };
        })()""")
        ok((not late_pre['inReg']) and late_pre['lanes'] == 1, 'unregistered FX parameter is excluded before registration', late_pre)

        # Wait for lfAuChk to settle on the unregistered entry, then add the FX and scan PAREG (no drawArr!)
        wait_sig_settled(pg)
        d_pre = J(R, "LFAU.draws")
        sig_pre = J(R, "lfAuSig()")
        R(r"""(() => {
          const t = S.tracks[0];
          t.fx = t.fx || [];
          t.fx.push({
            id: 'aovfx1',
            type: 'delay',
            on: true,
            p: { time: 0.25, feedback: 40, mix: 25, lowcut: 150, highcut: 7000 }
          });
          pmScan(performance.now());
        })()""")
        ok(wait_draw(pg, d_pre, timeout=4000), 'late parameter registration in PAREG triggers automatic strip redraw')
        late_post = J(R, r"""(() => {
          const t = S.tracks[0], lid = 'f:' + t.id + ':aovfx1:mix';
          return {
            inReg: PAREG.has(lid),
            sig: lfAuSig(),
            lanes: lfAuLanes().length,
            drawnLanes: LFAU.lanes
          };
        })()""")
        ok(
            late_post['inReg'] and late_post['sig'] != sig_pre
            and late_post['lanes'] == 2 and late_post['drawnLanes'] == 2,
            'late-registered FX parameter changes lfAuSig() and appears in lfAuLanes() / LFAU.lanes',
            late_post,
        )

        # Direct dot mutation without drawArr() caught by lfAuChk()
        wait_sig_settled(pg)
        d_mut = J(R, "LFAU.draws")
        sig_mut = J(R, "lfAuSig()")
        R("(()=>{const pid='t:'+S.tracks[0].id+':vol';S.pauto[pid][0].v=0.75})()")
        ok(wait_draw(pg, d_mut, timeout=4000), 'dot value mutation without drawArr() is caught by lfAuChk()')
        ok(J(R, "lfAuSig()") != sig_mut, 'dot value mutation changes lfAuSig()')

        # 8. Thin Map bar hides strip, empties canvas, and draws nothing; expanding restores it
        R("(()=>{UI.mapH=70;applyMapH()})()")
        ok(wait_on(pg, False, timeout=4000), 'thin Map bar (UI.mapH=70 < LFAU_MIN) turns LFAU.on off')

        thin_st = J(R, r"""(() => {
          const mw = document.getElementById('mapw'), cv = document.getElementById('lfAu');
          return {
            on: LFAU.on,
            pmH: PM1BV.h,
            cls: mw.classList.contains('lfauOn'),
            disp: getComputedStyle(cv).display,
            cw: cv.width,
            ch: cv.height,
            draws: LFAU.draws
          };
        })()""")
        ok(
            (not thin_st['on']) and thin_st['pmH'] < 96 and (not thin_st['cls'])
            and thin_st['disp'] == 'none' and thin_st['cw'] == 0 and thin_st['ch'] == 0,
            'thin Map bar hides #lfAu, removes .lfauOn and empties backing canvas',
            thin_st,
        )

        # Scroll, zoom and move playhead while hidden -> zero draws
        R("(()=>{V.x=9;V.ppb=55;pos=12;dirty=true})()")
        pg.wait_for_timeout(600)
        thin_after = J(R, "LFAU.draws")
        ok(
            thin_after == thin_st['draws'],
            f'hidden strip draws nothing while scrolling/zooming/moving playhead ({thin_st["draws"]} -> {thin_after})',
        )

        # Expand Map back to 140 -> restores and redraws
        d_exp = J(R, "LFAU.draws")
        R("(()=>{UI.mapH=140;applyMapH()})()")
        ok(wait_on(pg, True, timeout=4000) and wait_draw(pg, d_exp, timeout=4000), 'expanding Map bar back to 140 restores strip and redraws')
        exp_st = J(R, r"""(() => {
          const mw = document.getElementById('mapw'), cv = document.getElementById('lfAu');
          return { on: LFAU.on, cls: mw.classList.contains('lfauOn'), disp: getComputedStyle(cv).display, cw: cv.width, ch: cv.height };
        })()""")
        ok(
            exp_st['on'] and exp_st['cls'] and exp_st['disp'] == 'block' and exp_st['cw'] > 0 and exp_st['ch'] > 0,
            'restored strip has .lfauOn, display:block and non-zero canvas',
            exp_st,
        )

        # 9. Clean state restore & zero console/page errors
        R(
            f"""(() => {{
          stop();
          UI.mapH = {json.dumps(BASE['mapH'])};
          applyMapH();
          UI.follow = {json.dumps(BASE['follow'])};
          if (!!UI.tracksRight !== {json.dumps(BASE['tracksRight'])}) {{
            UI.tracksRight = {json.dumps(BASE['tracksRight'])};
            applyLayout();
          }}
          if ((UI.scale ?? 100) !== {json.dumps(BASE['scale'])}) {{
            UI.scale = {json.dumps(BASE['scale'])};
            applyScale();
          }}
          delete window.__aov;
          dirty = true;
        }})()"""
        )
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console/page errors', logs[:5] if logs else '')
        b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
