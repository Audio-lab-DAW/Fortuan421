#!/usr/bin/env python3
# for: task GEM-35
# target: task UV H28 parts 1 & 2 (lane O, notes/waveforms/automation, ruler, loop, Master lane & Map behind glass, v0.464 & v0.475)
"""Task UV H28 (lane O, parts 1 & 2 — glass shows what is behind it):
   - Presence & hooks:
     * UVX, UVR, UVXM, UVP, uvXQuick, uvXSig, uvXPoly, uvXLine, uvXClip, uvXBuild,
       uvXTop, uvRRect, uvRSig, uvRPaint, gsmStrip, UV_HOOKS.glassContent(),
       UV_HOOKS.glassRuler() and UV_HOOKS.paintStats() exist.
     * UVP.T includes the Map footer target ('mp', '#mapw', dtCv: 500).
     * Initial Fractals scene builds MIDI note rects into GLF.LL; UVR stays idle
       (UVR.cv === null, paint === 0) while no floating window covers the ruler.
   - Part 1 — scene units, per-clip cache (UVX.C), notes, audio waveforms,
     folded clip hairlines, open automation lanes & uvXQuick catch-up:
     * Scrolling (V.x, V.y) and zooming (V.ppb) never rebuild uvXBuild or GLE scene.
     * Editing one note on one clip rebuilds with 1 cache miss for that clip and
       cache hits for all untouched clips; muted notes emit alpha 0.4 vs 0.95.
     * Adding a note without changed() is caught by uvXQuick() once UVX.pt elapses.
     * Audio clips with peaks emit waveform bars (alpha 0.9, capped at UVX.wBars=160).
     * Folded clip automation (c.env & S.pauto) emits hairline rects (h=UVX.lw)
       inserted before the after-song-end dark rectangle; muting S.pauto removes them.
     * Open automation lanes add a lane backdrop ([0,0,0,.28]) before the below-tracks
       dark lane plus curve & fill rects (alpha 1/0.11 active, 0.35/0.04 muted).
   - Part 1 cause (a) — UVP.live holes only for currently live displays:
     * Moving Settings over #fxin paints 'p:fi' and populates UVP.live from GLF.disp.
     * A canvas carrying a stale _glfS not in UVP.live is painted into the copy
       instead of leaving a hole; when its key IS in UVP.live it is cleared transparent.
     * Collapsing and expanding a device under Settings updates cleanly without errors.
   - Part 2 — loop range, Master lane, ruler strip (UVR), Map footer ('p:mp'),
     display priority (gsmStrip) & lower-window flat stacking ('w:' after 'p:'):
     * Loop range emits tint + 2 boundary lines (mode:5) after the after-song-end rect
       (active alpha 0.035/0.55, inactive 0.015/0.2, removed when cleared).
     * Master lane emits backdrop + divider in GLF.LL.lanes and analysis columns in
       loud/color/outline views; changing UI.mapView updates gleSig and alphas;
       while playing, measured-cell updates do not churn uvXQuick().
     * Moving Settings over the ruler creates UVR.cv ('p:rul' flat, glassRuler().has),
       follows H33 full-width span under left headers, repaints on scroll/loop change,
       and frees UVR.cv after UVR.keep when uncovered.
     * Moving Settings over #mapw paints 'p:mp' and watches 'mp'.
     * GLF.disp sorts device displays (gsmStrip===0) strictly before #map & strip
       canvases (gsmStrip===1).
     * Overlapping Mixer (lv=0) and Settings (lv=1) over the ruler places every 'w:'
       flat AFTER every 'p:' flat in L[1].flats so the lower window hides the ruler copy.
   - Solid mode (lv='solid'), 90% scale (ZOOM=0.9), Light theme (tm-light) & zero errors:
     * In Solid mode GLE.on is false and neither uvXBuild nor uvRPaint runs.
     * At 90% scale and in Light theme, uvXBuild and uvRRect/uvRPaint work cleanly.
   python3 tools/ui-tests/taskUV_H28.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function uvXBuild(' not in SRC or 'function uvXTop(' not in SRC or 'function uvRPaint(' not in SRC:
    print('UV H28 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('uvh28i')) {
    sessionStorage.setItem('uvh28i', '1');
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
    R("if(typeof WS==='object'&&WS.on)wsClose();pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);if(UI.devPop)devPop(false);if(UI.fxHide)devHide(false);if(UI.tracksRight){UI.tracksRight=false;saveUI();}stop();UI.follow=false;0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R("pmSetOn(false);UI.trans=100;UI.gl=Object.assign({},UI.gl||{},{lv:'glass'});gleApply();applyTrans();V.th=76;V.ppb=16;V.x=0;V.y=0;layoutRows();renderHeaders();mapEstimate();dirty=true;0")
    pg.wait_for_timeout(600)
    pg.evaluate(WAIT_FRAME)
    return b, ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def wait_cond(pg, js_expr, timeout=5000):
    try:
        pg.wait_for_function("c=>Boolean(AudioLab.run(c))", arg=js_expr, timeout=timeout)
        return True
    except Exception:
        return False


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)

        # Save baseline state for clean restoration at the end
        R(r"""(() => {
          const midiIdx = S.tracks.findIndex(t => !HIDT.has(t) && t.clips.some(c => c.notes && c.notes.length));
          const devTrack = S.tracks.find(t => !HIDT.has(t) && ((t.fx && t.fx.length) || t.inst)) || S.tracks[0];
          window.__h28 = {
            midiIdx: midiIdx >= 0 ? midiIdx : 0,
            devTid: devTrack.id,
            save: {
              trans: UI.trans,
              gl: UI.gl ? Object.assign({}, UI.gl) : null,
              scale: UI.scale,
              mapView: UI.mapView,
              tracksRight: UI.tracksRight,
              loop: S.loop,
              loopRange: S.loopRange ? Object.assign({}, S.loopRange) : null,
              V: { x: V.x, y: V.y, th: V.th, ppb: V.ppb },
              pauto: JSON.stringify(S.pauto || {}),
              pautoOff: JSON.stringify(S.pautoOff || {})
            }
          };
          const tm = S.tracks[window.__h28.midiIdx];
          window.__h28.save.midiTrack = {
            lanes: tm.lanes ? tm.lanes.slice() : undefined,
            clips: JSON.stringify(tm.clips)
          };
          selT = devTrack.id;
          renderFx();
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, hooks, UVP Map target & initial Fractals glass scene
        # =====================================================================
        pres = J(R, r"""(() => {
          const mpT = UVP.T.find(T => T.k === 'mp');
          const gc = UV_HOOKS.glassContent();
          const gr = UV_HOOKS.glassRuler();
          const ps = UV_HOOKS.paintStats();
          return {
            fns: [
              typeof uvXQuick, typeof uvXSig, typeof uvXPoly, typeof uvXLine,
              typeof uvXClip, typeof uvXBuild, typeof uvXTop,
              typeof uvRRect, typeof uvRSig, typeof uvRPaint, typeof gsmStrip
            ].every(t => t === 'function'),
            objs: typeof UVX === 'object' && typeof UVR === 'object' && typeof UVXM === 'object' && typeof UVP === 'object',
            hooks: typeof UV_HOOKS.glassContent === 'function'
              && typeof UV_HOOKS.glassRuler === 'function'
              && typeof UV_HOOKS.paintStats === 'function',
            mpT: mpT ? { k: mpT.k, q: mpT.q, dtCv: mpT.dtCv } : null,
            gleOn: GLE.on,
            gleLv: GLE.lv,
            build: UVX.n.build,
            rects: UVX.n.rects,
            cached: UVX.C.size,
            gcRects: gc.rects,
            gcCached: gc.cached,
            llClips: GLF.LL ? GLF.LL.clips.length : 0,
            llLanes: GLF.LL ? GLF.LL.lanes.length : 0,
            uvrHas: gr.has,
            uvrPaint: gr.paint,
            psWatch: ps.watching
          };
        })()""")
        ok(
            pres['fns'] and pres['objs'] and pres['hooks']
            and pres['mpT'] == {'k': 'mp', 'q': '#mapw', 'dtCv': 500},
            'UV H28 functions, state tables, UVP Map target and UV_HOOKS exist',
            pres,
        )
        ok(
            pres['gleOn'] is True and pres['gleLv'] == 'glass'
            and pres['build'] >= 1 and pres['rects'] > 500
            and pres['cached'] > 0 and pres['gcRects'] == pres['rects']
            and pres['llClips'] > pres['rects'],
            'Glass engine builds Fractals MIDI note rectangles into GLF.LL with UVX cache populated',
            pres,
        )
        ok(
            pres['uvrHas'] is False and pres['uvrPaint'] == 0,
            'UVR ruler copy stays idle (no canvas, 0 paints) while no floating window is open',
            {'uvrHas': pres['uvrHas'], 'uvrPaint': pres['uvrPaint']},
        )

        # =====================================================================
        # 2. Scene units (scroll/zoom no rebuild), per-clip cache & uvXQuick
        # =====================================================================
        R("window.__h28B0 = { build: UVX.n.build, scene: GLE.n.scene, hit: UVX.n.hit, miss: UVX.n.miss, rects: UVX.n.rects }; 0")
        R("V.x += 12; V.y += 32; V.ppb = 20; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        R("V.x = 4; V.y = 0; V.ppb = 14; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        scroll_chk = J(R, "({ b0: window.__h28B0.build, b1: UVX.n.build, s0: window.__h28B0.scene, s1: GLE.n.scene, view: GLE.n.view })")
        ok(
            scroll_chk['b1'] == scroll_chk['b0'] and scroll_chk['s1'] == scroll_chk['s0'] and scroll_chk['view'] > 0,
            'scrolling (V.x, V.y) and zooming (V.ppb) never rebuild uvXBuild or the glass scene',
            scroll_chk,
        )

        # Edit one note on one clip -> 1 cache miss, hits for all other clips
        one_edit = J(R, r"""(() => {
          const t = S.tracks[window.__h28.midiIdx];
          const c = t.clips.find(q => q.notes && q.notes.length && q.len >= 2) || t.clips.find(q => q.notes && q.notes.length);
          const totalClips = S.tracks.reduce((a, tr) => a + (HIDT.has(tr) ? 0 : tr.clips.length), 0);
          const before = {
            build: UVX.n.build, hit: UVX.n.hit, miss: UVX.n.miss,
            rects: UVX.n.rects, clipRects: (UVX.C.get(c.id) || { r: [] }).r.length
          };
          c.notes.push({ p: 72, s: c.off + Math.min(0.25, c.len * 0.2), l: Math.min(0.5, c.len * 0.3), v: 0.85 });
          UVX.t = 0;
          changed(false);
          dirty = true;
          return { cid: c.id, totalClips, before };
        })()""")
        pg.evaluate(WAIT_FRAME)
        after_edit = J(R, r"""(() => {
          const t = S.tracks[window.__h28.midiIdx];
          const c = t.clips.find(q => q.id === """ + json.dumps(one_edit['cid']) + r""");
          const ent = UVX.C.get(c.id);
          return {
            build: UVX.n.build, hit: UVX.n.hit, miss: UVX.n.miss,
            rects: UVX.n.rects, clipRects: ent ? ent.r.length : 0
          };
        })()""")
        ok(
            after_edit['build'] >= one_edit['before']['build'] + 1
            and after_edit['rects'] == one_edit['before']['rects'] + 1
            and after_edit['clipRects'] == one_edit['before']['clipRects'] + 1
            and after_edit['miss'] == one_edit['before']['miss'] + 1
            and after_edit['hit'] >= one_edit['before']['hit'] + max(0, one_edit['totalClips'] - 1),
            'editing one note rebuilds only that clip (1 miss) while all untouched clips hit UVX.C',
            {'before': one_edit['before'], 'after': after_edit, 'totalClips': one_edit['totalClips']},
        )

        # Muted note emits alpha 0.4; uvXQuick catches a note added WITHOUT changed()
        quick_before = J(R, r"""(() => {
          const t = S.tracks[window.__h28.midiIdx];
          const c = t.clips.find(q => q.id === """ + json.dumps(one_edit['cid']) + r""");
          const b0 = UVX.n.build, r0 = UVX.n.rects;
          c.notes.push({ p: 76, s: c.off + 0.5, l: 0.5, v: 0.8, m: true });
          UVX.pt = 0;
          dirty = true;
          return { b0, r0 };
        })()""")
        pg.evaluate(WAIT_FRAME)
        quick_after = J(R, r"""(() => {
          const ent = UVX.C.get(""" + json.dumps(one_edit['cid']) + r""");
          const alphas = ent ? [...new Set(ent.r.map(q => q.alpha))] : [];
          return { b1: UVX.n.build, r1: UVX.n.rects, alphas };
        })()""")
        ok(
            quick_after['b1'] >= quick_before['b0'] + 1
            and quick_after['r1'] == quick_before['r0'] + 1
            and 0.4 in quick_after['alphas'] and 0.95 in quick_after['alphas'],
            'uvXQuick catches note edits without changed() and muted notes use alpha 0.4 (vs 0.95)',
            {'before': quick_before, 'after': quick_after},
        )

        # =====================================================================
        # 3. Audio waveforms, folded clip hairlines & open automation lanes
        # =====================================================================
        part1_geo = J(R, r"""(() => {
          const t = S.tracks[window.__h28.midiIdx];
          // 3a. Synthetic real AudioBuffer + peaks for audio waveform bars (short & >160-bar capped)
          const ab = new AudioBuffer({ length: 22050, numberOfChannels: 1, sampleRate: 22050 });
          const ch = ab.getChannelData(0);
          for (let i = 0; i < ch.length; i++) ch[i] = 0.7 * Math.sin(i * 0.05);
          const peaks = new Float32Array(512);
          for (let i = 0; i < 256; i++) { peaks[2 * i] = -0.65; peaks[2 * i + 1] = 0.72; }
          BUFS.set('__h28buf', { buf: ab, peaks });
          const acShort = mkClip({ start: 0, len: 8, name: 'H28 Wave 8', notes: null, buf: '__h28buf', dur: 12 * 60 / S.bpm, off: 0, gain: 0 });
          const acLong = mkClip({ start: 12, len: 40, name: 'H28 Wave 40', notes: null, buf: '__h28buf', dur: 44 * 60 / S.bpm, off: 0, gain: 0 });
          // 3b. Folded clip automation (c.env + S.pauto)
          const mc = t.clips.find(q => q.notes && q.notes.length);
          mc.env = { vol: [{ b: 0, v: 0.2 }, { b: mc.len * 0.5, v: 0.9 }, { b: mc.len, v: 0.3 }] };
          mc.envOff = {};
          const paId = 't:' + t.id + ':vol';
          S.pauto = S.pauto || {};
          S.pautoOff = S.pautoOff || {};
          S.pauto[paId] = [{ b: mc.start, v: 0.2 }, { b: mc.start + mc.len * 0.5, v: 0.85 }, { b: mc.start + mc.len, v: 0.3 }];
          delete S.pautoOff[paId];
          t.lanes = [];
          t.clips.push(acShort, acLong);
          window.__h28.acShortId = acShort.id;
          window.__h28.acLongId = acLong.id;
          window.__h28.mcId = mc.id;
          window.__h28.paId = paId;
          UVX.t = 0;
          changed(false);
          dirty = true;
          return { acShortId: acShort.id, acLongId: acLong.id, mcId: mc.id, paId };
        })()""")
        pg.evaluate(WAIT_FRAME)
        wave_hair = J(R, r"""(() => {
          const rS = (UVX.C.get(window.__h28.acShortId) || { r: [] }).r;
          const rL = (UVX.C.get(window.__h28.acLongId) || { r: [] }).r;
          const rM = (UVX.C.get(window.__h28.mcId) || { r: [] }).r;
          const wBarsS = rS.filter(q => q.alpha === 0.9).length;
          const wBarsL = rL.filter(q => q.alpha === 0.9).length;
          const hairM = rM.filter(q => q.alpha === 1 && Math.abs(q.h - UVX.lw) < 1e-4).length;
          // Verify clip contents sit BEFORE the after-song-end dark rectangle
          const endX = Math.max(songEnd(), loopEnd());
          const darkIdx = GLF.LL.clips.findIndex(q => q.x === endX && q.w >= 1e5 && q.alpha === 0.42);
          const beforeDark = darkIdx > 0 ? GLF.LL.clips.slice(0, darkIdx) : [];
          const hasHairInScene = beforeDark.some(q => q.alpha === 1 && Math.abs(q.h - UVX.lw) < 1e-4);
          return { wBarsS, wBarsL, hairM, darkIdx, hasHairInScene };
        })()""")
        ok(
            wave_hair['wBarsS'] == 64 and wave_hair['wBarsL'] == 160,
            'audio clips emit waveform bars (alpha 0.9, 8/beat up to UVX.wBars=160 cap)',
            {'wBarsS': wave_hair['wBarsS'], 'wBarsL': wave_hair['wBarsL']},
        )
        ok(
            wave_hair['hairM'] >= 10 and wave_hair['darkIdx'] > 0 and wave_hair['hasHairInScene'] is True,
            'folded clip automation emits hairline rects before the after-song-end dark overlay',
            wave_hair,
        )

        # Muting S.pauto removes folded pauto hairlines
        R("S.pautoOff[window.__h28.paId] = true; UVX.t = 0; changed(false); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        hair_muted_pa = J(R, "((UVX.C.get(window.__h28.mcId) || { r: [] }).r.filter(q => q.alpha === 1 && Math.abs(q.h - UVX.lw) < 1e-4).length)")
        ok(
            hair_muted_pa < wave_hair['hairM'],
            'muting track parameter automation removes its folded hairlines from the clip cache',
            {'before': wave_hair['hairM'], 'after': hair_muted_pa},
        )

        # Open automation lane ('vol' + take lane 'tk:0' safety) -> lane backdrop & curve + fill rects
        R(r"""(() => {
          delete S.pautoOff[window.__h28.paId];
          const t = S.tracks[window.__h28.midiIdx];
          t.lanes = ['vol', 'p:' + window.__h28.paId];
          layoutRows();
          UVX.t = 0;
          changed(false);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        open_lane = J(R, r"""(() => {
          const i = window.__h28.midiIdx;
          const top0 = TRY[i] + V.th;
          const top1 = top0 + LH;
          const darkLaneIdx = GLF.LL.lanes.findIndex(l => l.y === TOTH && l.h >= 1e5);
          const beforeDarkLanes = darkLaneIdx > 0 ? GLF.LL.lanes.slice(0, darkLaneIdx) : [];
          const hasLane0 = beforeDarkLanes.some(l => l.y === top0 && l.h === LH && l.color && Math.abs(l.color[3] - 0.28) < 1e-3);
          const hasLane1 = beforeDarkLanes.some(l => l.y === top1 && l.h === LH && l.color && Math.abs(l.color[3] - 0.28) < 1e-3);
          const curve0 = GLF.LL.clips.filter(q => q.y >= top0 && q.y <= top0 + LH && q.alpha === 1).length;
          const fill0 = GLF.LL.clips.filter(q => q.y >= top0 && q.y <= top0 + LH && Math.abs(q.alpha - 0.11) < 1e-3).length;
          const curve1 = GLF.LL.clips.filter(q => q.y >= top1 && q.y <= top1 + LH && q.alpha === 1).length;
          // Folded hairlines over clips should be gone when lanes are open (ov=false)
          const clipHair = (UVX.C.get(window.__h28.mcId) || { r: [] }).r.filter(q => q.alpha === 1 && Math.abs(q.h - UVX.lw) < 1e-4).length;
          return { darkLaneIdx, hasLane0, hasLane1, curve0, fill0, curve1, clipHair };
        })()""")
        ok(
            open_lane['darkLaneIdx'] > 0 and open_lane['hasLane0'] and open_lane['hasLane1']
            and open_lane['curve0'] >= 4 and open_lane['fill0'] >= 4 and open_lane['curve1'] >= 4
            and open_lane['clipHair'] == 0,
            'open automation lanes emit lane backdrops (before TOTH dark lane), curves & fills, and drop folded hairlines',
            open_lane,
        )

        # Muted open clip envelope drops curve alpha to 0.35 and fill to 0.04
        R(r"""(() => {
          const t = S.tracks[window.__h28.midiIdx];
          const mc = t.clips.find(q => q.id === window.__h28.mcId);
          mc.envOff = { vol: true };
          UVX.t = 0;
          changed(false);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        muted_lane = J(R, r"""(() => {
          const top0 = TRY[window.__h28.midiIdx] + V.th;
          const cMuted = GLF.LL.clips.filter(q => q.y >= top0 && q.y <= top0 + LH && Math.abs(q.alpha - 0.35) < 1e-3).length;
          const fMuted = GLF.LL.clips.filter(q => q.y >= top0 && q.y <= top0 + LH && Math.abs(q.alpha - 0.04) < 1e-3).length;
          return { cMuted, fMuted };
        })()""")
        ok(
            muted_lane['cMuted'] >= 4 and muted_lane['fMuted'] >= 4,
            'muted open automation lane dims curve (alpha 0.35) and fill (alpha 0.04)',
            muted_lane,
        )

        # Remove synthetic clips/lanes on midiIdx so subsequent checks stay clean
        R(r"""(() => {
          const t = S.tracks[window.__h28.midiIdx];
          t.lanes = window.__h28.save.midiTrack.lanes ? window.__h28.save.midiTrack.lanes.slice() : [];
          t.clips = JSON.parse(window.__h28.save.midiTrack.clips);
          BUFS.delete('__h28buf');
          S.pauto = JSON.parse(window.__h28.save.pauto);
          S.pautoOff = JSON.parse(window.__h28.save.pautoOff);
          layoutRows();
          UVX.t = 0;
          changed(false);
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 4. Part 1 cause (a): UVP.live holes only for live displays + device collapse
        # =====================================================================
        R(r"""(() => {
          openSettings('glass');
          const sh = document.querySelector('#set .sheet');
          const fr = document.getElementById('fxin').getBoundingClientRect();
          sh.style.position = 'fixed';
          sh.style.margin = '0';
          sh.style.left = Math.round(fr.left / ZOOM + 12) + 'px';
          sh.style.top = Math.round(Math.max(40, fr.top / ZOOM - 20)) + 'px';
          sh.style.width = '760px';
          sh.style.height = '320px';
          dirty = true;
          return 0;
        })()""")
        fi_ready = wait_cond(pg, "UVP.n.by.fi && UVP.n.by.fi.paint >= 1 && GLF.L[0] && GLF.L[0].flats.has('p:fi')", timeout=6000)
        live_hole = J(R, r"""(() => {
          const T = UVP.T.find(x => x.k === 'fi');
          const dispKeys = (GLF.disp || []).map(d => d.k).sort();
          const liveKeys = UVP.live ? [...UVP.live].sort() : [];
          const hasLiveFlat = !!(GLF.L[0] && [...GLF.L[0].flats.keys()].some(k => k.startsWith('s:')));
          // Synthetic canvas inside #fxin with a stale _glfS not in UVP.live -> must be painted, NOT a hole
          const fxin = document.getElementById('fxin');
          const prevScroll = fxin.scrollLeft, prevTop = fxin.scrollTop;
          fxin.scrollLeft = 0; fxin.scrollTop = 0;
          glfSlow(performance.now());
          const cv = document.createElement('canvas');
          cv.width = 40; cv.height = 30;
          cv.style.cssText = 'position:relative;flex:none;width:40px;height:30px;display:block;background:transparent';
          const cg = cv.getContext('2d');
          cg.fillStyle = '#ff00ff';
          cg.fillRect(0, 0, 40, 30);
          cv._glfS = 's:999999';
          fxin.prepend(cv);
          uvPPaint(T, null);
          const rc = cv.getBoundingClientRect();
          const z = ZOOM || 1, s = UVP.s;
          const px = Math.round(((rc.left + rc.width / 2) / z - T.R[0]) * s);
          const py = Math.round(((rc.top + rc.height / 2) / z - T.R[1]) * s);
          const paintedPx = [...T.g.getImageData(px, py, 1, 1).data];
          const inCvsWhenStale = !!(T.cvs && T.cvs.includes(cv));
          // Now mark 's:999999' as currently live in UVP.live -> must clear a transparent hole
          UVP.live.add('s:999999');
          uvPPaint(T, null);
          const holePx = [...T.g.getImageData(px, py, 1, 1).data];
          const inCvsWhenLive = !!(T.cvs && T.cvs.includes(cv));
          UVP.live.delete('s:999999');
          cv.remove();
          fxin.scrollLeft = prevScroll; fxin.scrollTop = prevTop;
          T.dirty = true;
          return { dispMatch: JSON.stringify(dispKeys) === JSON.stringify(liveKeys), hasLiveFlat, paintedPx, inCvsWhenStale, holePx, inCvsWhenLive };
        })()""")
        ok(
            fi_ready and live_hole['dispMatch'] and live_hole['hasLiveFlat'],
            'Settings over #fxin paints p:fi, passes live s:* flats and syncs UVP.live with GLF.disp',
            {'fi_ready': fi_ready, 'dispMatch': live_hole['dispMatch'], 'hasLiveFlat': live_hole['hasLiveFlat']},
        )
        ok(
            live_hole['paintedPx'][0] >= 220 and live_hole['paintedPx'][1] <= 30 and live_hole['paintedPx'][2] >= 220 and live_hole['paintedPx'][3] >= 220
            and live_hole['inCvsWhenStale'] is True
            and live_hole['holePx'][3] == 0
            and live_hole['inCvsWhenLive'] is False,
            'stale _glfS canvas is painted into UVP copy (no missing box); live _glfS leaves transparent hole',
            live_hole,
        )

        # Collapse & expand a device under Settings -> UVP.live updates cleanly without errors
        col_chk = J(R, r"""(() => {
          const btn = document.querySelector('#fxin .dev .dc, #fxin .dev [data-act="col"], #fxin .dev .dvEye');
          const dev = document.querySelector('#fxin .dev');
          if (!dev) return { found: false };
          const had = dev.classList.contains('collapsed');
          if (btn) btn.click(); else dev.classList.toggle('collapsed', !had);
          glfSlow(performance.now());
          const midDisp = (GLF.disp || []).length;
          if (btn) btn.click(); else dev.classList.toggle('collapsed', had);
          glfSlow(performance.now());
          const endDisp = (GLF.disp || []).length;
          return { found: true, midDisp, endDisp };
        })()""")
        ok(col_chk['found'] is True and col_chk['endDisp'] >= 1, 'collapsing and expanding a device under Settings updates live displays cleanly', col_chk)

        # =====================================================================
        # 5. Part 2: Loop range & Master lane in uvXTop(L)
        # =====================================================================
        R("S.loop = true; S.loopRange = { a: 16, b: 48 }; UI.mapView = 'loud'; mapEstimate(); UVX.t = 0; changed(false); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        top_on = J(R, r"""(() => {
          const endX = Math.max(songEnd(), loopEnd());
          const darkIdx = GLF.LL.clips.findIndex(q => q.x === endX && q.w >= 1e5 && q.alpha === 0.42);
          const after = darkIdx >= 0 ? GLF.LL.clips.slice(darkIdx + 1) : [];
          const tint = after.find(q => q.x === 16 && q.w === 32 && q.h >= 1e6);
          const lineA = after.find(q => q.x === 16 && q.w === 1 && q.mode === 5);
          const lineB = after.find(q => q.x === 48 && q.w === 1 && q.mode === 5);
          const my = TOTH + MSY0, mh = mshOf();
          const mBg = GLF.LL.lanes.some(l => l.y === my && l.h === mh);
          const mDiv = GLF.LL.lanes.some(l => l.y === my && l.h === 1);
          const mBars = after.filter(q => q.y >= my && q.y + q.h <= my + mh + 1).length;
          return {
            darkIdx,
            tintA: tint ? tint.alpha : null,
            lineAA: lineA ? lineA.alpha : null,
            lineBA: lineB ? lineB.alpha : null,
            mBg, mDiv, mBars, mapN: MAP.d ? MAP.d.N : 0
          };
        })()""")
        ok(
            top_on['darkIdx'] >= 0
            and abs((top_on['tintA'] or 0) - 0.035) < 1e-4
            and abs((top_on['lineAA'] or 0) - 0.55) < 1e-4
            and abs((top_on['lineBA'] or 0) - 0.55) < 1e-4,
            'active loop range emits tint (0.035) and two boundary lines (mode:5, 0.55) after the song-end overlay',
            top_on,
        )
        ok(
            top_on['mBg'] and top_on['mDiv'] and top_on['mapN'] > 0 and top_on['mBars'] >= 8,
            'Master lane emits backdrop, divider and loudness columns into GLF.LL',
            {'mBg': top_on['mBg'], 'mDiv': top_on['mDiv'], 'mBars': top_on['mBars'], 'mapN': top_on['mapN']},
        )

        # Inactive loop range (muted alphas), cleared loop range, & Master view modes ('color', 'outline') + playing stability
        R("S.loop = false; UI.mapView = 'outline'; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        top_off = J(R, r"""(() => {
          const endX = Math.max(songEnd(), loopEnd());
          const darkIdx = GLF.LL.clips.findIndex(q => q.x === endX && q.w >= 1e5 && q.alpha === 0.42);
          const after = darkIdx >= 0 ? GLF.LL.clips.slice(darkIdx + 1) : [];
          const tint = after.find(q => q.x === 16 && q.w === 32 && q.h >= 1e6);
          const lineA = after.find(q => q.x === 16 && q.w === 1 && q.mode === 5);
          const my = TOTH + MSY0, mh = mshOf();
          const outBars = after.filter(q => q.y >= my && q.y <= my + mh && Math.abs(q.alpha - 0.45) < 1e-3).length;
          // QA 25 / H28 part 2: while playing, measured-cell flips in MAP.d.st do not change uvXQuick()
          const prevPlay = play.on, prevMd = UVXM.md, prevSt0 = MAP.d.st[0];
          UVXM.md = MAP.d;
          play.on = true;
          const q1 = uvXQuick();
          MAP.d.st[0] = prevSt0 >= 2 ? 1 : 2;
          const q2 = uvXQuick();
          MAP.d.st[0] = prevSt0;
          play.on = prevPlay;
          UVXM.md = prevMd;
          return { tintA: tint ? tint.alpha : null, lineAA: lineA ? lineA.alpha : null, outBars, playStable: q1 === q2 };
        })()""")
        R("S.loopRange = null; UI.mapView = 'color'; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        top_clr = J(R, r"""(() => {
          const hasLoop = GLF.LL.clips.some(q => q.mode === 5 && q.h >= 1e6);
          const my = TOTH + MSY0, mh = mshOf();
          const colBars = GLF.LL.clips.filter(q => q.y >= my && q.y <= my + mh && Math.abs(q.alpha - 0.8) < 1e-3).length;
          return { hasLoop, colBars };
        })()""")
        ok(
            abs((top_off['tintA'] or 0) - 0.015) < 1e-4
            and abs((top_off['lineAA'] or 0) - 0.2) < 1e-4
            and top_off['outBars'] >= 8
            and top_off['playStable'] is True
            and top_clr['hasLoop'] is False
            and top_clr['colBars'] >= 8,
            'inactive/cleared loop, outline (0.45) & color (0.8) Master views, and playing uvXQuick stability work',
            {'off': top_off, 'clr': top_clr},
        )

        # =====================================================================
        # 6. Part 2: Ruler strip copy (UVR, 'p:rul', H33 span, repaint & keep)
        # =====================================================================
        R(r"""(() => {
          S.loop = true; S.loopRange = { a: 8, b: 24 };
          glfSlow(performance.now());
          const rr = UVR.R || [0, 48, 1200, 40];
          const sh = document.querySelector('#set .sheet');
          sh.style.left = Math.round(rr[0] + 40) + 'px';
          sh.style.top = Math.round(Math.max(4, rr[1])) + 'px';
          sh.style.width = '760px';
          sh.style.height = '240px';
          dirty = true;
          return 0;
        })()""")
        rul_ready = wait_cond(pg, "UVR.cv && UVR.n.paint >= 1 && GLF.L[0] && GLF.L[0].flats.has('p:rul')", timeout=6000)
        rul_st = J(R, r"""(() => {
          const gr = UV_HOOKS.glassRuler();
          return {
            gr,
            src0: UVR.src ? UVR.src[0] : -1,
            cvW: UVR.cv ? UVR.cv.width : 0,
            cvH: UVR.cv ? UVR.cv.height : 0,
            ver: UVR.ver,
            hasFlat: !!(GLF.L[0] && GLF.L[0].flats.has('p:rul'))
          };
        })()""")
        ok(
            rul_ready and rul_st['gr']['has'] is True and rul_st['gr']['paint'] >= 1
            and rul_st['cvW'] > 100 and rul_st['cvH'] >= 10
            and rul_st['src0'] == 0 and rul_st['hasFlat'] is True,
            'Settings over the ruler creates UVR.cv (H33 full width from x=0) and passes flat p:rul',
            rul_st,
        )

        # Scroll horizontally -> uvRSig changes -> ruler copy repaints & increments UVR.ver
        R("UVR.t = 0; V.x += 8; clampV(); dirty = true; 0")
        rul_repainted = wait_cond(pg, f"UVR.ver > {rul_st['ver']} && UVR.n.paint > {rul_st['gr']['paint']}", timeout=5000)
        ok(rul_repainted, 'scrolling horizontally repaints the ruler copy and increments UVR.ver')

        # Close Settings & expire UVR.keep -> UVR.cv freed cleanly
        R("document.getElementById('set').hidden = true; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        rul_freed = J(R, r"""(() => {
          UVR.hit = false;
          UVR.covT = performance.now() - UVR.keep - 100;
          uvPAfter(performance.now());
          return { has: UV_HOOKS.glassRuler().has, cvNull: UVR.cv === null };
        })()""")
        ok(
            rul_freed['has'] is False and rul_freed['cvNull'] is True,
            'uncovered ruler copy frees UVR.cv after UVR.keep elapses',
            rul_freed,
        )

        # =====================================================================
        # 7. Part 2: Map footer ('p:mp'), display priority (gsmStrip) &
        #    lower-window flat stacking ('w:' after 'p:')
        # =====================================================================
        R(r"""(() => {
          openSettings('glass');
          const sh = document.querySelector('#set .sheet');
          const mr = document.getElementById('mapw').getBoundingClientRect();
          sh.style.position = 'fixed';
          sh.style.margin = '0';
          sh.style.left = Math.round(mr.left / ZOOM + 20) + 'px';
          sh.style.top = Math.round(Math.max(40, mr.top / ZOOM - 40)) + 'px';
          sh.style.width = '720px';
          sh.style.height = '240px';
          dirty = true;
          return 0;
        })()""")
        mp_ready = wait_cond(pg, "UVP.n.by.mp && UVP.n.by.mp.paint >= 1 && GLF.L[0] && GLF.L[0].flats.has('p:mp')", timeout=6000)
        mp_st = J(R, r"""(() => {
          glfSlow(performance.now());
          const kinds = (GLF.disp || []).map(d => gsmStrip(d.cv));
          const lastDev = kinds.lastIndexOf(0);
          const firstStrip = kinds.indexOf(1);
          return {
            mpPaint: UVP.n.by.mp ? UVP.n.by.mp.paint : 0,
            watching: UV_HOOKS.paintStats().watching,
            kinds,
            lastDev,
            firstStrip,
            priorityOk: lastDev < 0 || firstStrip < 0 || lastDev < firstStrip
          };
        })()""")
        ok(
            mp_ready and mp_st['mpPaint'] >= 1 and 'mp' in mp_st['watching'],
            'Settings over #mapw paints Map footer copy (p:mp) and watches mp',
            mp_st,
        )
        ok(
            mp_st['priorityOk'] is True and len(mp_st['kinds']) >= 1,
            'GLF.disp sorts device displays (gsmStrip=0) strictly before Map and strip canvases (gsmStrip=1)',
            {'kinds': mp_st['kinds'], 'lastDev': mp_st['lastDev'], 'firstStrip': mp_st['firstStrip']},
        )

        # Lower-window stacking: Mixer (lv=0) + Settings (lv=1) both over the ruler -> 'w:' flats come AFTER 'p:' flats
        R(r"""(() => {
          openMixer();
          GLF.cand = null;
          glfSlow(performance.now());
          const rr = UVR.R || [0, 48, 1200, 40];
          const mw = document.getElementById('mixWin');
          mw.style.left = Math.round(rr[0] + 20) + 'px';
          mw.style.top = Math.round(Math.max(4, rr[1])) + 'px';
          mw.style.width = '640px';
          mw.style.height = '320px';
          const sh = document.querySelector('#set .sheet');
          sh.style.left = Math.round(rr[0] + 220) + 'px';
          sh.style.top = Math.round(Math.max(4, rr[1])) + 'px';
          sh.style.width = '640px';
          sh.style.height = '260px';
          UVR.t = 0;
          dirty = true;
          return 0;
        })()""")
        stack_ready = wait_cond(
            pg,
            "GLF.L[1] && GLF.L[1].vis && [...GLF.L[1].flats.keys()].some(k => k.startsWith('p:')) && [...GLF.L[1].flats.keys()].some(k => k.startsWith('w:'))",
            timeout=6000,
        )
        stack_st = J(R, r"""(() => {
          const keys = GLF.L[1] ? [...GLF.L[1].flats.keys()] : [];
          let maxP = -1, minW = 1e9;
          keys.forEach((k, i) => {
            if (k.startsWith('p:')) maxP = i;
            if (k.startsWith('w:') && i < minW) minW = i;
          });
          return { keys, maxP, minW, hasRul: keys.includes('p:rul') };
        })()""")
        ok(
            stack_ready and stack_st['maxP'] >= 0 and stack_st['minW'] < 1e9 and stack_st['maxP'] < stack_st['minW'],
            'overlapping Mixer (lv=0) + Settings (lv=1) places lower-window w:* flats after page p:* copies',
            stack_st,
        )

        # Close Mixer and Settings
        R("const mw = document.getElementById('mixWin'); if (mw) mw.hidden = true; document.getElementById('set').hidden = true; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 8. Solid mode (nothing runs), 90% scale (ZOOM=0.9) & Light theme
        # =====================================================================
        R(r"""(() => {
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'solid' });
          gleApply();
          window.__h28Sol0 = { build: UVX.n.build, rPaint: UVR.n.paint };
          openSettings('glass');
          const sh = document.querySelector('#set .sheet');
          sh.style.left = '240px'; sh.style.top = '10px'; sh.style.width = '700px'; sh.style.height = '220px';
          V.x += 4;
          UVX.t = 0;
          changed(false);
          dirty = true;
          return 0;
        })()""")
        pg.wait_for_timeout(250)
        pg.evaluate(WAIT_FRAME)
        sol_chk = J(R, "({ gleOn: GLE.on, glfAct: GLF.act, b0: window.__h28Sol0.build, b1: UVX.n.build, p0: window.__h28Sol0.rPaint, p1: UVR.n.paint })")
        ok(
            sol_chk['gleOn'] is False and sol_chk['glfAct'] is False
            and sol_chk['b1'] == sol_chk['b0'] and sol_chk['p1'] == sol_chk['p0'],
            'in Solid mode (glass off), neither uvXBuild nor uvRPaint runs',
            sol_chk,
        )

        # Re-enable Glass at 90% scale (ZOOM=0.9)
        R(r"""(() => {
          UI.scale = 90;
          applyScale();
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass' });
          gleApply();
          applyTrans();
          layoutRows();
          UVR.t = 0;
          dirty = true;
          return 0;
        })()""")
        z90_ready = wait_cond(pg, "GLE.on && UVR.R && UVR.cv && GLF.L[0] && GLF.L[0].flats.has('p:rul')", timeout=6000)
        z90_st = J(R, "({ z: ZOOM, uvrR: UVR.R, rects: UVX.n.rects })")
        ok(
            z90_ready and abs(z90_st['z'] - 0.9) < 0.02 and z90_st['uvrR'] and z90_st['uvrR'][2] > 200 and z90_st['rects'] > 500,
            'at 90% scale (ZOOM=0.9), uvXBuild and ruler copy p:rul work cleanly',
            z90_st,
        )

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R(r"""(() => {
              window.__h28PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() };
              window.__h28LtB0 = UVX.n.build;
              lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');
              UVX.t = 0;
              UVR.t = 0;
              dirty = true;
              return 0;
            })()""")
            lt_ready = wait_cond(pg, "document.documentElement.classList.contains('tm-light') && UVX.n.build > window.__h28LtB0", timeout=5000)
            lt_st = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), b0: window.__h28LtB0, b1: UVX.n.build, rects: UVX.n.rects, hasRul: !!(GLF.L[0] && GLF.L[0].flats.has('p:rul')) })")
            R("if (window.__h28PrevTm && window.__h28PrevTm.id) lfTmPick(window.__h28PrevTm.id, window.__h28PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(150)
            ok(
                lt_ready and lt_st['tmLight'] is True and lt_st['b1'] > lt_st['b0'] and lt_st['rects'] > 500 and lt_st['hasRul'] is True,
                'Light theme (tm-light) rebuilds glass scene content and keeps ruler flat p:rul cleanly',
                lt_st,
            )

        # =====================================================================
        # 9. Clean restoration & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const sv = window.__h28 && window.__h28.save;
          const sh = document.querySelector('#set .sheet');
          if (sh) {
            sh.style.position = ''; sh.style.left = ''; sh.style.top = '';
            sh.style.width = ''; sh.style.height = ''; sh.style.margin = '';
          }
          document.getElementById('set').hidden = true;
          const mw = document.getElementById('mixWin');
          if (mw) mw.hidden = true;
          if (sv) {
            UI.scale = sv.scale;
            UI.trans = sv.trans;
            UI.gl = sv.gl;
            UI.mapView = sv.mapView;
            UI.tracksRight = sv.tracksRight;
            S.loop = sv.loop;
            S.loopRange = sv.loopRange;
            Object.assign(V, sv.V);
            applyScale(); gleApply(); applyTrans(); clampV(); layoutRows(); renderHeaders(); dirty = true;
          }
          return 0;
        })()""")
        pg.wait_for_timeout(150)
        ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        ctx.close()
        b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
