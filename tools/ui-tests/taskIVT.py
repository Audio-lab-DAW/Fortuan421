#!/usr/bin/env python3
# for: task GEM-84
# target: task IVT (Ilja, 12 Dec 2026): one touch engine for every instrument picture (IVT, ivtOn, ivtReg, ivtKey, ivtAt, ivtCv, ivtHov, ivtMove, ivtPaint, ivtTag, ivtHz, ivtMs, ivtThumb, ivtMemo, ivtXEach, IVTQ, UI.ivtX), all 26 registered instrument picture keys across batches 1-6 (draggable + ro light/tag), and Proxima Centauri Element 115 radiation (ivtRadSig, ivtRad, UI.ivtRad)
"""Task IVT (one touch engine for every instrument picture + Element 115 radiation):
   - Run 1 — Default boot (UI.ivtX on, UI.ivtRad on, pm=3, scale=100, xlt=false):
     * Core API, defaults, formatting & registry completeness:
       - IVT ({reg, push, hov:null, drag:null, hold:null, t0:0}), IVTQ ([0, 150]), and helpers
         (ivtOn, ivtReg, ivtKey, ivtAt, ivtCv, ivtHov, ivtMove, ivtPaint, ivtTag, ivtHz, ivtMs,
         ivtThumb, ivtMemo, ivtXEach, ivtRadSig, ivtRad) exist with expected defaults.
       - ivtHz formats <1 kHz as Hz, 1..9.99 kHz to 2 decimals, >=10 kHz to 1 decimal; ivtMs
         formats <1 s as ms and >=1 s to 2 decimals.
       - ivtMemo(obj, key, fn) caches results per key and recomputes only when key changes.
       - All 26 picture keys are registered in IVT.reg across batches 1-6; IVT.push has
         sbs_main, psb_main, fm6_main, bbi_main; every registered PL2 drawer has _ivt === 1.
     * Batch 1 — Draggable handles & full pointer lifecycle (Acid + Basic synth):
       - Acid (canvas.ivz[data-k="acid"]): ivtKey === 'acid'; returns env & cut handles with
         expected tags; hovering cut within <13 px sets IVT.hov (id='cut') and cursor='grab';
         moving away clears IVT.hov and cursor=''; dragging cut right+up pushes 1 UNDO entry,
         sets IVT.drag & cursor='grabbing' mid-drag, increases I.cut and I.res, and ends cleanly
         with IVT.drag===null & cursor='grab'.
       - Pixel proof on Acid: drawIV() produces visibly different pixels with UI.ivtX=true vs
         UI.ivtX=false (handles painted through the drawIV2 wrapper).
       - Basic synth (Saw, canvas.ivz[data-k="du_basic"]): 4 handles (flt, a, d, r); dragging
         flt updates I.cutoff & I.res; dragging d updates I.d & I.s within clamped ranges.
     * Batches 1 & 4 — Read-only (ro:1) hover light & native drag passthrough:
       - Plant (pl_f, pl_e, pl_l, pl_a, pl_b): all handles have ro===1; hovering pl_f sets
         IVT.hov & cursor='grab'; pointerdown sets IVT.hold (IVT.drag stays null) AND allows
         Plant's own drag handler to change I.cut; pointerup clears IVT.hold.
       - Sampler (samp): classic mode returns s & e; grain mode returns p.
       - FX (sfx2): riser mode returns 6 handles (pc0..2, ac0..2); multi mode returns [].
       - Percussion (perc): returns m handle with Hit point & hardness tag; batch-4 drawIV
         wrapper paints hover glow cleanly.
     * Batches 2 & 3 — Full-width synths & drum designers (draggable + IBCTX guard):
       - Sub (sbass, sbs_main): handles h2, h3, cut, ph (hidden when I.rt===false), o.mx===xr;
         dragging cut left lowers I.cut and dragging right to x1 snaps to 20000 ('Low pass open');
         dragging h2 up raises I.h2; IVT.push.sbs_main is invoked; returns [] when IBCTX is set.
       - Psy Bass (psyb, psb_main): handles gt & cut; dragging cut right+up raises I.cut & I.res;
         returns [] when IBCTX is set.
       - Growl (growl, grw_main): handles b & a; dragging a right+up updates I.va & I.q.
       - FM6 (fm6, fm6_main): 6 operator handles l1..l6 at w>=400, [] at w<400 or IBCTX;
         dragging l1 right raises I.l1 within [0, 100].
       - Drum designers (zsnare, zclap, zhat, ztom on pz_main): returns expected decay & pitch
         handle ids per designer; dragging zsnare dec left decreases I.dec and dragging tune up
         increases I.tune within PZP.snare bounds.
     * Batch 5 — Bounce (draggable) & ro synths (Wavetable, Venom, Vector Grain, Vector FM, Emit):
       - Bounce (bball, bbi_main): handles grav & spr with o.mx; dragging grav down increases
         I.grav and dragging spr right increases I.spr; returns [] when IBCTX is set.
       - Wavetable (wt_main), Venom (vn_flt, vn_osc), Vector Grain (vg_main), Vector FM
         (vfm_main), Emit (em_main): return expected ro:1 handles & tags; vg_main/vfm_main/
         em_main guard IBCTX; em_main returns [] when active emitter is off.
     * Batch 6 — Cached canvases (Quasar, Resonant Matter, Filament) & signature invalidation:
       - Quasar (canvas.qsviz -> 'qsv'): mass & dout handles (plus bratio when qsvDb(I.bin));
         drawIV() sets cv._ivs and cv._qsk, skips repaint on an unchanged second drawIV() frame,
         invalidates cv._qsk on hover, and dragging mass/dout updates I.mass & I.dout in range.
       - Resonant Matter (canvas.phiviz[data-pho="rmat"] -> 'phi_rmat'): strike, pick, size;
         dragging each updates I.strike, I.pick, I.size within bounds and updates cv._ivs.
       - Filament (canvas.phiviz[data-pho="fila"] -> 'phi_fila'): pick, pwid, strike; dragging
         each updates I.pick, I.pwid, I.strike within bounds.
     * Proxima Centauri Element 115 radiation (ivtRadSig, ivtRad, UI.ivtRad):
       - ivtRadSig returns '' for e115<=3 or UI.ivtRad===false, 's<round>|' when still/calm,
         and 30 Hz / 15 Hz (lod) frame keys when live.
       - ivtRad draws 0 pixels when e115<=3, UI.ivtRad===false, or body.fxmin; draws
         deterministic speckles when still; draws more pixels and blue Cherenkov glow when
         critical (e115>100) + live; animates across t when live and holds still when calm.
     * Live kill switch (UI.ivtX = false):
       - Disables ivtOn() and ivtCv(); clears IVT.hov and cursor on pointermove; pointerdown +
         drag over Acid cut handle does not set IVT.drag or change I.cut.
   - Run 2 — Boot with UI.ivtX = false and UI.ivtRad = false persisted in audiolab-ui:
     * ivtOn() is false at boot, ivtRadSig returns '', Acid hover/drag does not engage IVT, and
       toggling UI.ivtX = true live re-enables hover and drag immediately.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskIVT.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const IVT={reg:{},push:{},hov:null,drag:null,hold:null,t0:0};' not in SRC
    or 'function ivtReg(' not in SRC
    or 'function ivtPaint(' not in SRC
    or 'function ivtRad(' not in SRC
):
    print('task IVT (instrument touch engine) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_4_FRAMES = (
    "()=>new Promise(res=>{let n=4;const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)})"
)
FAIL = []
N = [0]

EXPECTED_REG_KEYS = [
    "acid", "du_basic",
    "pl_f", "pl_e", "pl_l", "pl_a", "pl_b",
    "sbs_main", "psb_main", "grw_main",
    "fm6_main", "pz_main",
    "sfx2", "perc", "samp", "plant",
    "bbi_main", "wt_main", "vn_flt", "vn_osc", "vg_main", "vfm_main", "em_main",
    "qsv", "phi_rmat", "phi_fila",
]

EXPECTED_PL2_KEYS = [
    "du_basic",
    "pl_f", "pl_e", "pl_l", "pl_a", "pl_b",
    "sbs_main", "psb_main", "grw_main",
    "fm6_main", "pz_main",
    "bbi_main", "wt_main", "vn_flt", "vn_osc", "vg_main", "vfm_main", "em_main",
]

EXPECTED_PUSH_KEYS = ["sbs_main", "psb_main", "fm6_main", "bbi_main"]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def make_ui_init(flag_key, extra_ui=None):
    ui = {
        "order": ["arr", "fx", "tr", "map"],
        "splash": False,
        "lat3": 1,
        "glassChecked": 1,
        "wsShow": False,
        "p1pAuto": False,
        "scale": 100,
        "scaleAuto": False,
        "xlt": False,
        "pm": 3,
    }
    if extra_ui:
        ui.update(extra_ui)
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        "}"
        "})();"
    )


def attach_routes(pg, root):
    def app(r):
        u = r.request.url.split('?')[0].replace('https://app.test/', '')
        if u == 'index.html':
            return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
        f = os.path.join(root, u)
        if os.path.isfile(f):
            ct = 'image/png' if f.endswith('.png') else 'application/octet-stream'
            return r.fulfill(status=200, content_type=ct, body=open(f, 'rb').read())
        return r.fulfill(status=404, body=b'')

    pg.route('https://app.test/**', alsong(app))


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run("
        "'typeof IVT===\"object\"&&typeof ivtReg===\"function\"&&typeof ivtPaint===\"function\"&&typeof ivtRad===\"function\"&&typeof mkTrack===\"function\"&&typeof renderFx===\"function\"&&typeof drawIV===\"function\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts):
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and 'Failed to load resource' not in m.text
        ):
            logs.append('console: ' + m.text)

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)))
    attach_routes(pg, root)
    for sc in init_scripts:
        pg.add_init_script(sc)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return ctx, pg, R, logs


def mount_inst(pg, R, preset, patch=None, cv_sel='canvas.ivz'):
    """Select a fresh instrument track of `preset`, optionally patch I, renderFx + drawIV,
       scroll the target canvas into view, and return geometry + handle list."""
    patch_js = json.dumps(patch or {})
    R(
        f"""(() => {{
          try {{ pmSetStop(3); }} catch (e) {{}}
          document.body.classList.remove('fxmin');
          const t = mkTrack('inst', {json.dumps(preset)}, 'IVT ' + {json.dumps(preset)});
          Object.assign(t.inst, {patch_js});
          S.tracks = [t];
          selT = t.id;
          renderFx();
          const fx = document.getElementById('fxin');
          if (fx) fx.scrollLeft = 0;
          const cv = fx && fx.querySelector({json.dumps(cv_sel)});
          if (cv && cv.scrollIntoView) cv.scrollIntoView({{block:'center', inline:'center'}});
          drawIV();
        }})()"""
    )
    pg.evaluate(WAIT_4_FRAMES)
    return J(
        R,
        f"""(() => {{
          const fx = document.getElementById('fxin');
          const cv = fx && fx.querySelector({json.dumps(cv_sel)});
          if (!cv) return {{found: false}};
          const r = cv.getBoundingClientRect();
          const k = ivtKey(cv);
          const f = IVT.reg[k];
          const I = curT() && curT().inst;
          const w = r.width / ZOOM, h = r.height / ZOOM;
          const hs = f && I ? f(I, w, h, cv) : [];
          return {{
            found: true,
            k,
            rect: {{left: r.left, top: r.top, width: r.width, height: r.height}},
            w,
            h,
            mx: hs.mx ?? null,
            handles: hs.map(q => ({{
              id: q.id,
              ro: !!q.ro,
              x: q.x,
              y: q.y,
              cx: r.left + q.x * ZOOM,
              cy: r.top + q.y * ZOOM,
              tag: q.tag ? q.tag() : '',
              hasDraw: typeof q.draw === 'function',
              hasSet: typeof q.set === 'function'
            }}))
          }};
        }})()""",
    )


def drag_handle(pg, h, dx, dy, steps=6):
    """Real Playwright mouse drag starting at handle client coords (h['cx'], h['cy'])."""
    pg.mouse.move(h['cx'], h['cy'])
    pg.mouse.down()
    pg.mouse.move(h['cx'] + dx, h['cy'] + dy, steps=steps)
    pg.mouse.up()
    pg.evaluate(WAIT_4_FRAMES)


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (UI.ivtX on, UI.ivtRad on)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('ivt1')])
            try:
                # 1. Core API, defaults, formatters, ivtMemo, and registry completeness
                core = J(
                    R1,
                    f"""(() => {{
                      const expReg = {json.dumps(EXPECTED_REG_KEYS)};
                      const expPl2 = {json.dumps(EXPECTED_PL2_KEYS)};
                      const expPush = {json.dumps(EXPECTED_PUSH_KEYS)};
                      const missingReg = expReg.filter(k => typeof IVT.reg[k] !== 'function');
                      const missingPl2 = expPl2.filter(k => !(PL2[k] && PL2[k]._ivt === 1));
                      const missingPush = expPush.filter(k => typeof IVT.push[k] !== 'function');
                      const on0 = ivtOn();
                      UI.ivtX = false;
                      const onOff = ivtOn();
                      delete UI.ivtX;
                      const onRestored = ivtOn();
                      let mc = 0;
                      const mo = {{}};
                      const m1 = ivtMemo(mo, 'k1', () => ++mc);
                      const m2 = ivtMemo(mo, 'k1', () => ++mc);
                      const m3 = ivtMemo(mo, 'k2', () => ++mc);
                      return {{
                        ivtObj: typeof IVT === 'object' && !!IVT && IVT.hov === null && IVT.drag === null && IVT.hold === null && IVT.t0 === 0,
                        fns: ['ivtOn','ivtReg','ivtKey','ivtAt','ivtCv','ivtHov','ivtMove','ivtPaint','ivtTag','ivtHz','ivtMs','ivtThumb','ivtMemo','ivtXEach','ivtRadSig','ivtRad'].every(n => typeof eval(n) === 'function'),
                        ivtq: Array.isArray(IVTQ) ? IVTQ : null,
                        on0,
                        onOff,
                        onRestored,
                        hz: [ivtHz(440), ivtHz(1000), ivtHz(12500)],
                        ms: [ivtMs(0.05), ivtMs(1.25)],
                        memo: [m1, m2, m3, mc],
                        regCount: Object.keys(IVT.reg).length,
                        missingReg,
                        missingPl2,
                        missingPush
                      }};
                    }})()""",
                )
                ok(core['ivtObj'], 'IVT state object exists with clean null/0 defaults', core)
                ok(core['fns'], 'all 16 task IVT helpers exist as functions')
                ok(core['ivtq'] == [0, 150], 'IVTQ mass bounds equal [0, 150]', core['ivtq'])
                ok(core['on0'] is True and core['onOff'] is False and core['onRestored'] is True,
                   'ivtOn() tracks UI.ivtX !== false', (core['on0'], core['onOff'], core['onRestored']))
                ok(core['hz'] == ['440 Hz', '1.00 kHz', '12.5 kHz'],
                   'ivtHz formats Hz, kHz (2 dec) and >=10 kHz (1 dec)', core['hz'])
                ok(core['ms'] == ['50 ms', '1.25 s'],
                   'ivtMs formats sub-second ms and >=1 s', core['ms'])
                ok(core['memo'] == [1, 1, 2, 2],
                   'ivtMemo caches identical keys and recomputes on key change', core['memo'])
                ok(len(core['missingReg']) == 0 and core['regCount'] >= 26,
                   'all 26 instrument picture keys registered in IVT.reg',
                   (core['regCount'], core['missingReg']))
                ok(len(core['missingPl2']) == 0,
                   'all 18 PL2 drawers wrapped with _ivt === 1', core['missingPl2'])
                ok(len(core['missingPush']) == 0,
                   'IVT.push registers live-push callbacks for sbs/psb/fm6/bbi', core['missingPush'])

                # 2. Batch 1: Acid — hover, cursor, full drag lifecycle, undo, pixel proof
                acid = mount_inst(pg1, R1, 'acid', {'cut': 400, 'res': 6, 'env': 40})
                ok(acid['found'] and acid['k'] == 'acid', 'Acid canvas mounts with ivtKey === "acid"', acid)
                a_ids = [h['id'] for h in acid['handles']]
                ok(a_ids == ['env', 'cut'], 'Acid registers env and cut handles', a_ids)
                h_cut = next(h for h in acid['handles'] if h['id'] == 'cut')
                h_env = next(h for h in acid['handles'] if h['id'] == 'env')
                ok('Env mod 40%' in h_env['tag'] and '400 Hz' in h_cut['tag'] and 'reso 6.0' in h_cut['tag'],
                   'Acid handle tags format values cleanly', (h_env['tag'], h_cut['tag']))

                # Hover over cut handle
                pg1.mouse.move(h_cut['cx'], h_cut['cy'])
                pg1.evaluate(WAIT_4_FRAMES)
                hov1 = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.ivz[data-k="acid"]');
                      return {
                        hov: IVT.hov ? {k: IVT.hov.k, id: IVT.hov.id} : null,
                        cursor: cv ? cv.style.cursor : null,
                        t0: IVT.t0
                      };
                    })()""",
                )
                ok(hov1['hov'] == {'k': 'acid', 'id': 'cut'} and hov1['cursor'] == 'grab' and hov1['t0'] > 0,
                   'hovering Acid cut handle sets IVT.hov, t0, and cursor="grab"', hov1)

                # Move away from all handles (top-left corner of canvas)
                pg1.mouse.move(acid['rect']['left'] + 2, acid['rect']['top'] + 2)
                pg1.evaluate(WAIT_4_FRAMES)
                hov_off = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.ivz[data-k="acid"]');
                      return {hov: IVT.hov, cursor: cv ? cv.style.cursor : null};
                    })()""",
                )
                ok(hov_off['hov'] is None and hov_off['cursor'] == '',
                   'moving pointer away from handles clears IVT.hov and cursor', hov_off)

                # Drag Acid cut handle right (+45 px) and up (-20 px), inspecting mid-drag & post-drag
                undo0 = J(R1, "UNDO.length")
                pg1.mouse.move(h_cut['cx'], h_cut['cy'])
                pg1.mouse.down()
                pg1.mouse.move(h_cut['cx'] + 45, h_cut['cy'] - 20, steps=5)
                mid = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.ivz[data-k="acid"]');
                      return {
                        drag: IVT.drag ? {k: IVT.drag.k, id: IVT.drag.id} : null,
                        cursor: cv ? cv.style.cursor : null,
                        undoLen: UNDO.length
                      };
                    })()""",
                )
                pg1.mouse.up()
                pg1.evaluate(WAIT_4_FRAMES)
                after = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.ivz[data-k="acid"]');
                      const I = curT().inst;
                      return {
                        drag: IVT.drag,
                        cursor: cv ? cv.style.cursor : null,
                        cut: I.cut,
                        res: I.res
                      };
                    })()""",
                )
                ok(mid['drag'] == {'k': 'acid', 'id': 'cut'} and mid['cursor'] == 'grabbing',
                   'mid-drag Acid cut sets IVT.drag and cursor="grabbing"', mid)
                ok(mid['undoLen'] == undo0 + 1,
                   'Acid handle pointerdown pushes exactly 1 undo step', (undo0, mid['undoLen']))
                ok(after['drag'] is None and after['cursor'] == 'grab',
                   'pointerup clears IVT.drag and restores cursor="grab"', after)
                ok(after['cut'] > 600 and after['cut'] <= 8000 and after['res'] > 8 and after['res'] <= 30,
                   'dragging Acid cut handle right+up raises I.cut and I.res within clamp', after)

                # Pixel proof on Acid: UI.ivtX true vs false draws visibly different canvas pixels
                px_diff = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.ivz[data-k="acid"]');
                      const g = cv.getContext('2d');
                      delete UI.ivtX;
                      drawIV();
                      const a = g.getImageData(0, 0, cv.width, cv.height).data;
                      UI.ivtX = false;
                      drawIV();
                      const b = g.getImageData(0, 0, cv.width, cv.height).data;
                      delete UI.ivtX;
                      drawIV();
                      let diff = 0;
                      for (let i = 0; i < a.length; i += 4) {
                        if (Math.abs(a[i] - b[i]) + Math.abs(a[i + 1] - b[i + 1]) + Math.abs(a[i + 2] - b[i + 2]) > 20) diff++;
                      }
                      return diff;
                    })()""",
                )
                ok(px_diff >= 15, 'Acid drawIV2 wrapper paints visible handle pixels when UI.ivtX is on', px_diff)

                # Basic synth (du_basic on Saw)
                saw = mount_inst(pg1, R1, 'saw', {'cutoff': 1500, 'res': 3, 'a': 0.05, 'd': 0.25, 's': 0.5, 'r': 0.3})
                ok(saw['found'] and saw['k'] == 'du_basic', 'Saw mounts canvas.ivz[data-k="du_basic"]', saw)
                s_ids = [h['id'] for h in saw['handles']]
                ok(s_ids == ['flt', 'a', 'd', 'r'], 'du_basic returns flt, a, d, r handles', s_ids)
                drag_handle(pg1, next(h for h in saw['handles'] if h['id'] == 'flt'), 30, -15)
                saw1 = J(R1, "({cutoff: curT().inst.cutoff, res: curT().inst.res})")
                ok(saw1['cutoff'] > 1800 and saw1['cutoff'] <= 18000 and saw1['res'] > 4 and saw1['res'] <= 18,
                   'dragging du_basic flt handle right+up raises cutoff and res', saw1)
                saw_d = mount_inst(pg1, R1, 'saw', {'cutoff': 1500, 'res': 3, 'a': 0.05, 'd': 0.25, 's': 0.5, 'r': 0.3})
                drag_handle(pg1, next(h for h in saw_d['handles'] if h['id'] == 'd'), 20, -15)
                saw2 = J(R1, "({d: curT().inst.d, s: curT().inst.s})")
                ok(saw2['d'] > 0.28 and saw2['d'] <= 2 and saw2['s'] > 0.55 and saw2['s'] <= 1,
                   'dragging du_basic d handle right+up raises decay and sustain', saw2)

                # 3. Batches 1 & 4: Read-only (ro:1) light & native drag passthrough
                plant = mount_inst(pg1, R1, 'plant', {'cut': 1200, 'res': 2}, cv_sel='canvas.ivz[data-k="pl_f"]')
                ok(plant['found'] and len(plant['handles']) == 1 and plant['handles'][0]['ro'],
                   'Plant pl_f mounts 1 ro:1 handle', plant)
                pl_f = plant['handles'][0]
                pg1.mouse.move(pl_f['cx'], pl_f['cy'])
                pg1.mouse.down()
                pl_mid = J(
                    R1,
                    "({hold: IVT.hold ? {k: IVT.hold.k, id: IVT.hold.id} : null, drag: IVT.drag})",
                )
                pg1.mouse.move(pl_f['cx'] + 45, pl_f['cy'], steps=5)
                pg1.mouse.up()
                pg1.evaluate(WAIT_4_FRAMES)
                pl_end = J(R1, "({hold: IVT.hold, cut: curT().inst.cut})")
                ok(pl_mid['hold'] == {'k': 'pl_f', 'id': 'f'} and pl_mid['drag'] is None,
                   'ro pointerdown on Plant pl_f sets IVT.hold without setting IVT.drag', pl_mid)
                ok(pl_end['hold'] is None and pl_end['cut'] > 1600,
                   'ro pointerdown lets Plant native drag move I.cut and pointerup clears IVT.hold', pl_end)

                ro_batch4 = J(
                    R1,
                    """(() => {
                      const out = {};
                      const check = (preset, sel, patch) => {
                        const t = mkTrack('inst', preset, 'IVT ' + preset);
                        if (patch) Object.assign(t.inst, patch);
                        S.tracks = [t]; selT = t.id; renderFx(); drawIV();
                        const cv = fxin.querySelector(sel);
                        if (!cv) return null;
                        const k = ivtKey(cv), r = cv.getBoundingClientRect();
                        const hs = IVT.reg[k](t.inst, r.width / ZOOM || 240, r.height / ZOOM || 110, cv);
                        return {k, ids: hs.map(h => h.id), allRo: hs.every(h => !!h.ro), tags: hs.map(h => h.tag())};
                      };
                      out.pl_e = check('plant', 'canvas.ivz[data-k="pl_e"]');
                      out.pl_l = check('plant', 'canvas.ivz[data-k="pl_l"]');
                      out.pl_a = check('plant', 'canvas.ivz[data-k="pl_a"]');
                      out.pl_b = check('plant', 'canvas.ivz[data-k="pl_b"]');
                      out.samp_classic = check('sampler', 'canvas.ivz[data-k="samp"]', {mode: 'classic', start: 0.1, end: 0.8});
                      out.samp_grain = check('sampler', 'canvas.ivz[data-k="samp"]', {mode: 'grain', pos: 0.4});
                      out.sfx_riser = check('sfx', 'canvas.ivz[data-k="sfx2"]', {kind: 'riser'});
                      out.sfx_multi = check('sfx', 'canvas.ivz[data-k="sfx2"]', {kind: 'multi'});
                      out.perc = check('perc', 'canvas.ivz[data-k="perc"]', {pos: 0.35, stiff: 60});
                      // Batch 4 drawIV hover paint check on perc
                      const pcv = fxin.querySelector('canvas.ivz[data-k="perc"]');
                      IVT.hov = {cv: pcv, k: 'perc', id: 'm', I: curT().inst};
                      IVT.t0 = performance.now() - 90;
                      drawIV();
                      IVT.hov = null;
                      return out;
                    })()""",
                )
                ok(ro_batch4['pl_e'] and ro_batch4['pl_e']['ids'] == ['a', 'd', 'r'] and ro_batch4['pl_e']['allRo'],
                   'Plant pl_e registers 3 ro handles (a, d, r)', ro_batch4['pl_e'])
                ok(ro_batch4['pl_l'] and ro_batch4['pl_l']['ids'] == ['l']
                   and ro_batch4['pl_a'] and ro_batch4['pl_a']['ids'] == ['m']
                   and ro_batch4['pl_b'] and ro_batch4['pl_b']['ids'] == ['m'],
                   'Plant pl_l, pl_a, pl_b register their ro handles',
                   (ro_batch4['pl_l'], ro_batch4['pl_a'], ro_batch4['pl_b']))
                ok(ro_batch4['samp_classic'] and ro_batch4['samp_classic']['ids'] == ['s', 'e']
                   and ro_batch4['samp_grain'] and ro_batch4['samp_grain']['ids'] == ['p'],
                   'Sampler switches ro handles between classic (s, e) and grain (p)',
                   (ro_batch4['samp_classic'], ro_batch4['samp_grain']))
                ok(ro_batch4['sfx_riser'] and len(ro_batch4['sfx_riser']['ids']) == 6
                   and ro_batch4['sfx_multi'] and ro_batch4['sfx_multi']['ids'] == [],
                   'FX sfx2 returns 6 ro curve handles in riser mode and [] in multi mode',
                   (ro_batch4['sfx_riser'], ro_batch4['sfx_multi']))
                ok(ro_batch4['perc'] and ro_batch4['perc']['ids'] == ['m'] and ro_batch4['perc']['allRo']
                   and 'Hit point 35%' in ro_batch4['perc']['tags'][0],
                   'Percussion registers ro mallet handle with Hit point & hardness tag', ro_batch4['perc'])

                # 4. Batches 2 & 3: Sub, Psy Bass, Growl, FM6, Drum designers
                # Sub (sbs_main)
                sbs = mount_inst(pg1, R1, 'sbass', {'h2': 20, 'h3': 10, 'cut': 20000, 'rt': True, 'ph': 90})
                sbs_ids = [h['id'] for h in sbs['handles']]
                ok(sbs['found'] and sbs['k'] == 'sbs_main' and sbs_ids == ['h2', 'h3', 'cut', 'ph'] and sbs['mx'] is not None,
                   'Sub registers h2, h3, cut, ph with mx visual clip', (sbs_ids, sbs['mx']))
                R1("window.__ivtSbsPushes = 0; const _op = IVT.push.sbs_main; IVT.push.sbs_main = I => { window.__ivtSbsPushes++; return _op(I); }; window.__ivtSbsRestore = () => { IVT.push.sbs_main = _op; };")
                drag_handle(pg1, next(h for h in sbs['handles'] if h['id'] == 'cut'), -90, 0)
                sbs_after = J(
                    R1,
                    """(() => {
                      const cut1 = curT().inst.cut;
                      const pushes = window.__ivtSbsPushes;
                      if (window.__ivtSbsRestore) window.__ivtSbsRestore();
                      curT().inst.rt = false;
                      const cv = fxin.querySelector('canvas.ivz[data-k="sbs_main"]');
                      const r = cv.getBoundingClientRect();
                      const noRt = IVT.reg.sbs_main(curT().inst, r.width / ZOOM, r.height / ZOOM).map(h => h.id);
                      const was = IBCTX; IBCTX = curT();
                      const thumbLen = IVT.reg.sbs_main(curT().inst, 560, 150).length;
                      IBCTX = was;
                      return {cut1, pushes, noRt, thumbLen};
                    })()""",
                )
                ok(sbs_after['cut1'] < 5000 and sbs_after['cut1'] >= 40 and sbs_after['pushes'] >= 1,
                   'dragging Sub cut left lowers I.cut and fires IVT.push.sbs_main', sbs_after)
                ok('ph' not in sbs_after['noRt'] and sbs_after['thumbLen'] == 0,
                   'Sub hides ph handle when rt===false and returns [] under IBCTX', sbs_after)

                # Psy Bass (psb_main)
                psb = mount_inst(pg1, R1, 'psyb', {'cut': 420, 'res': 15, 'gt': 62})
                psb_ids = [h['id'] for h in psb['handles']]
                ok(psb['found'] and psb['k'] == 'psb_main' and 'cut' in psb_ids and 'gt' in psb_ids,
                   'Psy Bass registers gt and cut handles', psb_ids)
                drag_handle(pg1, next(h for h in psb['handles'] if h['id'] == 'cut'), 40, -18)
                psb_after = J(
                    R1,
                    """(() => {
                      const I = curT().inst;
                      const was = IBCTX; IBCTX = curT();
                      const thumbLen = IVT.reg.psb_main(I, 560, 150).length;
                      IBCTX = was;
                      return {cut: I.cut, res: I.res, thumbLen};
                    })()""",
                )
                ok(psb_after['cut'] > 550 and psb_after['res'] > 20 and psb_after['thumbLen'] == 0,
                   'dragging Psy Bass cut right+up raises I.cut & I.res and guards IBCTX', psb_after)

                # Growl (grw_main)
                grw = mount_inst(pg1, R1, 'growl', {'va': 30, 'vb': 80, 'q': 6})
                grw_ids = [h['id'] for h in grw['handles']]
                ok(grw['found'] and grw['k'] == 'grw_main' and grw_ids == ['b', 'a'],
                   'Growl registers b (To) and a (From) vowel handles', grw_ids)
                drag_handle(pg1, next(h for h in grw['handles'] if h['id'] == 'a'), 30, -25)
                grw_after = J(R1, "({va: curT().inst.va, q: curT().inst.q})")
                ok(grw_after['va'] > 38 and grw_after['q'] > 8,
                   'dragging Growl a handle right+up raises I.va and I.q', grw_after)

                # FM6 (fm6_main)
                fm6 = mount_inst(pg1, R1, 'fm6', {'l1': 50, 'l2': 40})
                fm6_ids = [h['id'] for h in fm6['handles']]
                ok(fm6['found'] and fm6['k'] == 'fm6_main' and fm6_ids == ['l1', 'l2', 'l3', 'l4', 'l5', 'l6'],
                   'FM6 registers all 6 operator level handles l1..l6', fm6_ids)
                drag_handle(pg1, next(h for h in fm6['handles'] if h['id'] == 'l1'), 20, 0)
                fm6_after = J(
                    R1,
                    """(() => {
                      const I = curT().inst;
                      const narrowLen = IVT.reg.fm6_main(I, 320, 150).length;
                      const was = IBCTX; IBCTX = curT();
                      const thumbLen = IVT.reg.fm6_main(I, 800, 150).length;
                      IBCTX = was;
                      return {l1: I.l1, narrowLen, thumbLen};
                    })()""",
                )
                ok(fm6_after['l1'] > 55 and fm6_after['l1'] <= 100
                   and fm6_after['narrowLen'] == 0 and fm6_after['thumbLen'] == 0,
                   'dragging FM6 l1 right raises I.l1 and guards w<400 / IBCTX', fm6_after)

                # Drum designers (pz_main)
                snare = mount_inst(pg1, R1, 'zsnare', {'dec': 0.35, 'tune': 190})
                ok(snare['found'] and snare['k'] == 'pz_main' and [h['id'] for h in snare['handles']] == ['dec', 'tune'],
                   'Snare Designer registers dec and tune handles on pz_main', snare['handles'])
                drag_handle(pg1, next(h for h in snare['handles'] if h['id'] == 'dec'), -45, 0)
                drag_handle(pg1, next(h for h in snare['handles'] if h['id'] == 'tune'), 0, -25)
                pz_after = J(
                    R1,
                    """(() => {
                      const sn = {dec: curT().inst.dec, tune: curT().inst.tune};
                      const ids = {};
                      for (const pk of ['zclap', 'zhat', 'ztom']) {
                        const t = mkTrack('inst', pk, pk);
                        ids[pk] = IVT.reg.pz_main(t.inst, 380, 170).map(h => h.id);
                      }
                      return {sn, ids};
                    })()""",
                )
                ok(pz_after['sn']['dec'] >= 0.06 and pz_after['sn']['dec'] < 0.28
                   and pz_after['sn']['tune'] > 220 and pz_after['sn']['tune'] <= 420,
                   'dragging Snare dec left and tune up updates I.dec & I.tune in bounds', pz_after['sn'])
                ok(pz_after['ids'] == {'zclap': ['tail', 'freq'], 'zhat': ['dec', 'pitch'], 'ztom': ['dec', 'tune']},
                   'Clap, Hat, and Tom Designers expose their respective decay & pitch handles', pz_after['ids'])

                # 5. Batch 5: Bounce (draggable) + Wavetable, Venom, Vector Grain, Vector FM, Emit (ro)
                bbi = mount_inst(pg1, R1, 'bball', {'grav': 1.0, 'spr': 30})
                ok(bbi['found'] and bbi['k'] == 'bbi_main' and [h['id'] for h in bbi['handles']] == ['grav', 'spr'],
                   'Bounce registers grav and spr handles on bbi_main', bbi['handles'])
                drag_handle(pg1, next(h for h in bbi['handles'] if h['id'] == 'grav'), 0, 22)
                drag_handle(pg1, next(h for h in bbi['handles'] if h['id'] == 'spr'), 30, 0)
                bbi_after = J(
                    R1,
                    """(() => {
                      const I = curT().inst;
                      const was = IBCTX; IBCTX = curT();
                      const thumbLen = IVT.reg.bbi_main(I, 560, 150).length;
                      IBCTX = was;
                      return {grav: I.grav, spr: I.spr, thumbLen};
                    })()""",
                )
                ok(bbi_after['grav'] > 1.25 and bbi_after['grav'] <= 4
                   and bbi_after['spr'] > 38 and bbi_after['spr'] <= 100
                   and bbi_after['thumbLen'] == 0,
                   'dragging Bounce grav & spr updates I.grav & I.spr and guards IBCTX', bbi_after)

                b5_ro = J(
                    R1,
                    """(() => {
                      const out = {};
                      const run = (preset, sel, patch) => {
                        const t = mkTrack('inst', preset, 'IVT ' + preset);
                        if (patch) Object.assign(t.inst, patch);
                        S.tracks = [t]; selT = t.id; renderFx(); drawIV();
                        const cv = fxin.querySelector(sel);
                        if (!cv) return null;
                        const k = ivtKey(cv), r = cv.getBoundingClientRect();
                        const hs = IVT.reg[k](t.inst, r.width / ZOOM || 440, r.height / ZOOM || 180, cv);
                        const was = IBCTX; IBCTX = t;
                        const th = IVT.reg[k](t.inst, 560, 150, cv).length;
                        IBCTX = was;
                        return {k, ids: hs.map(h => h.id), allRo: hs.every(h => !!h.ro), th};
                      };
                      out.wt = run('wtab', 'canvas.ivz[data-k="wt_main"]');
                      out.vn_flt = run('venom', 'canvas.ivz[data-k="vn_flt"]');
                      out.vn_osc = run('venom', 'canvas.ivz[data-k="vn_osc"]');
                      out.vg = run('vgrain', 'canvas.ivz[data-k="vg_main"]');
                      out.vfm = run('vfm', 'canvas.ivz[data-k="vfm_main"]');
                      out.em_on = run('emit', 'canvas.ivz[data-k="em_main"]', {etab: '1', on1: true});
                      out.em_off = run('emit', 'canvas.ivz[data-k="em_main"]', {etab: '1', on1: false});
                      return out;
                    })()""",
                )
                ok(b5_ro['wt'] and b5_ro['wt']['ids'] == ['p'] and b5_ro['wt']['allRo'],
                   'Wavetable wt_main registers ro p handle', b5_ro['wt'])
                ok(b5_ro['vn_flt'] and b5_ro['vn_flt']['ids'] == ['f'] and b5_ro['vn_flt']['allRo']
                   and b5_ro['vn_osc'] and b5_ro['vn_osc']['ids'] == ['a', 'b'] and b5_ro['vn_osc']['allRo'],
                   'Venom vn_flt (f) and vn_osc (a, b) register ro handles', (b5_ro['vn_flt'], b5_ro['vn_osc']))
                ok(b5_ro['vg'] and b5_ro['vg']['ids'] == ['x0', 'x1', 'y0', 'y1'] and b5_ro['vg']['th'] == 0
                   and b5_ro['vfm'] and b5_ro['vfm']['ids'] == ['x0', 'x1', 'y0', 'y1'] and b5_ro['vfm']['th'] == 0,
                   'Vector Grain and Vector FM register ro range handles and guard IBCTX',
                   (b5_ro['vg'], b5_ro['vfm']))
                ok(b5_ro['em_on'] and b5_ro['em_on']['ids'] == ['m', 's', 'a'] and b5_ro['em_on']['th'] == 0
                   and b5_ro['em_off'] and b5_ro['em_off']['ids'] == [],
                   'Emit registers ro (m, s, a) handles, guards IBCTX, and returns [] when emitter off',
                   (b5_ro['em_on'], b5_ro['em_off']))

                # 6. Batch 6: Cached canvases (Quasar, Resonant Matter, Filament)
                # Quasar (qsv)
                qs = mount_inst(pg1, R1, 'quasar', {'mass': 60, 'dout': 14, 'din': 3, 'bin': -90}, cv_sel='canvas.qsviz')
                ok(qs['found'] and qs['k'] == 'qsv' and [h['id'] for h in qs['handles']] == ['mass', 'dout'],
                   'Quasar canvas.qsviz maps to ivtKey "qsv" with mass & dout when binary off', qs)
                qs_cache = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.qsviz');
                      const sig1 = cv._ivs, k1 = cv._qsk;
                      const p0 = QSV.paints;
                      drawIV();
                      const p1 = QSV.paints, sig2 = cv._ivs, k2 = cv._qsk;
                      // Enable binary to check 3rd handle bratio
                      curT().inst.bin = -6;
                      curT().inst.bratio = 0.7;
                      const r = cv.getBoundingClientRect();
                      const idsBin = IVT.reg.qsv(curT().inst, r.width / ZOOM, r.height / ZOOM, cv).map(h => h.id);
                      curT().inst.bin = -90;
                      return {hasSig: !!sig1, hasKey: !!k1, sameSig: sig1 === sig2, sameKey: k1 === k2, extraPaints: p1 - p0, idsBin};
                    })()""",
                )
                ok(qs_cache['hasSig'] and qs_cache['hasKey'] and qs_cache['sameSig'] and qs_cache['extraPaints'] == 0,
                   'Quasar cached drawIV keeps _ivs/_qsk stable with 0 extra repaints when idle', qs_cache)
                ok(qs_cache['idsBin'] == ['mass', 'dout', 'bratio'],
                   'Quasar adds bratio handle when binary level is active', qs_cache['idsBin'])
                drag_handle(pg1, next(h for h in qs['handles'] if h['id'] == 'mass'), 15, 0)
                drag_handle(pg1, next(h for h in qs['handles'] if h['id'] == 'dout'), -18, 0)
                qs_after = J(R1, "({mass: curT().inst.mass, dout: curT().inst.dout})")
                ok(qs_after['mass'] > 75 and qs_after['mass'] <= 150
                   and qs_after['dout'] > 18 and qs_after['dout'] <= 40,
                   'dragging Quasar mass & dout handles updates I.mass & I.dout within bounds', qs_after)

                # Resonant Matter (phi_rmat)
                rm = mount_inst(pg1, R1, 'rmat', {'strike': 35, 'pick': 50, 'size': 1.0}, cv_sel='canvas.phiviz[data-pho="rmat"]')
                ok(rm['found'] and rm['k'] == 'phi_rmat' and [h['id'] for h in rm['handles']] == ['strike', 'pick', 'size'],
                   'Resonant Matter canvas.phiviz maps to phi_rmat with strike, pick, size', rm)
                rm_sig0 = J(R1, "fxin.querySelector('canvas.phiviz[data-pho=\"rmat\"]')._ivs")
                drag_handle(pg1, next(h for h in rm['handles'] if h['id'] == 'strike'), 45, 0)
                drag_handle(pg1, next(h for h in rm['handles'] if h['id'] == 'pick'), -40, 0)
                drag_handle(pg1, next(h for h in rm['handles'] if h['id'] == 'size'), 20, 0)
                rm_after = J(
                    R1,
                    """(() => {
                      const I = curT().inst;
                      const cv = fxin.querySelector('canvas.phiviz[data-pho="rmat"]');
                      return {strike: I.strike, pick: I.pick, size: I.size, sig: cv._ivs, phk: !!cv._phk};
                    })()""",
                )
                ok(rm_after['strike'] >= 43 and rm_after['pick'] <= 42 and rm_after['size'] > 1.2 and rm_after['size'] <= 4,
                   'dragging Resonant Matter strike, pick, and size updates params within bounds', rm_after)
                ok(rm_after['sig'] != rm_sig0 and rm_after['phk'],
                   'Resonant Matter drag updates _ivs signature and repaints cached canvas', (rm_sig0, rm_after))

                # Filament (phi_fila)
                fl = mount_inst(pg1, R1, 'fila', {'len': 'Real', 'strike': 25, 'pick': 50, 'pwid': 50}, cv_sel='canvas.phiviz[data-pho="fila"]')
                ok(fl['found'] and fl['k'] == 'phi_fila' and [h['id'] for h in fl['handles']] == ['pick', 'pwid', 'strike'],
                   'Filament canvas.phiviz maps to phi_fila with pick, pwid, strike', fl)
                drag_handle(pg1, next(h for h in fl['handles'] if h['id'] == 'strike'), 40, 0)
                drag_handle(pg1, next(h for h in fl['handles'] if h['id'] == 'pwid'), 20, 0)
                drag_handle(pg1, next(h for h in fl['handles'] if h['id'] == 'pick'), -35, 0)
                fl_after = J(R1, "({strike: curT().inst.strike, pick: curT().inst.pick, pwid: curT().inst.pwid})")
                ok(fl_after['strike'] >= 32 and fl_after['strike'] <= 100
                   and fl_after['pwid'] > 60 and fl_after['pwid'] <= 100
                   and fl_after['pick'] <= 44 and fl_after['pick'] >= 0,
                   'dragging Filament strike, pwid, and pick handles updates params within [0, 100]', fl_after)

                # 7. Proxima Centauri Element 115 radiation (ivtRadSig + ivtRad)
                rad = J(
                    R1,
                    """(() => {
                      delete UI.ivtRad;
                      document.body.classList.remove('fxmin');
                      const sigLow = ivtRadSig(3, 0.8, 1.0, false, false);
                      const sigStill = ivtRadSig(60, 0, 1.0, false, false);
                      const sigCalm = ivtRadSig(60, 0.8, 1.0, false, true);
                      const sigLive = ivtRadSig(60, 0.8, 1.0, false, false);
                      const sigLod = ivtRadSig(60, 0.8, 1.0, true, false);
                      UI.ivtRad = false;
                      const sigOff = ivtRadSig(120, 0.8, 1.0, false, false);
                      delete UI.ivtRad;

                      const measure = (e115, env, t, lod, calm, stab, opts) => {
                        const cv = document.createElement('canvas');
                        cv.width = 160; cv.height = 120;
                        const c = cv.getContext('2d');
                        const q = {x: 80, y: 100, r: 50};
                        const clip = (ctx, qq) => { ctx.beginPath(); ctx.arc(qq.x, qq.y, qq.r, Math.PI, 0); ctx.closePath(); };
                        if (opts && opts.off) UI.ivtRad = false;
                        if (opts && opts.fxmin) document.body.classList.add('fxmin');
                        try { ivtRad(c, q, e115, env, t, lod, calm, stab, clip); }
                        finally { delete UI.ivtRad; document.body.classList.remove('fxmin'); }
                        const d = c.getImageData(0, 0, 160, 120).data;
                        let lit = 0, blueSum = 0, hash = 0;
                        for (let i = 0; i < d.length; i += 4) {
                          if (d[i + 3] > 0) {
                            lit++;
                            blueSum += d[i + 2];
                            hash = ((hash * 31) + d[i] + d[i + 1] * 3 + d[i + 2] * 7 + d[i + 3] * 13) | 0;
                          }
                        }
                        return {lit, blueSum, hash};
                      };
                      const rLow = measure(2, 0.8, 1.0, false, false, 100);
                      const rOff = measure(140, 0.8, 1.0, false, false, 100, {off: true});
                      const rFxmin = measure(140, 0.8, 1.0, false, false, 100, {fxmin: true});
                      const rStill1 = measure(80, 0, 0.5, false, false, 100);
                      const rStill2 = measure(80, 0, 0.6, false, false, 100);
                      const rLive1 = measure(80, 0.8, 0.5, false, false, 100);
                      const rLive2 = measure(80, 0.8, 0.6, false, false, 100);
                      const rCalm1 = measure(80, 0.8, 0.5, false, true, 100);
                      const rCalm2 = measure(80, 0.8, 0.6, false, true, 100);
                      const rCrit = measure(140, 0.8, 0.5, false, false, 60);
                      return {sigLow, sigStill, sigCalm, sigLive, sigLod, sigOff, rLow, rOff, rFxmin, rStill1, rStill2, rLive1, rLive2, rCalm1, rCalm2, rCrit};
                    })()""",
                )
                ok(rad['sigLow'] == '' and rad['sigOff'] == ''
                   and rad['sigStill'] == 's60|' and rad['sigCalm'] == 's60|'
                   and rad['sigLive'] == '30|' and rad['sigLod'] == '15|',
                   'ivtRadSig returns empty when <=3/off, static key when still/calm, and 30/15 Hz key when live',
                   {k: rad[k] for k in ('sigLow', 'sigOff', 'sigStill', 'sigCalm', 'sigLive', 'sigLod')})
                ok(rad['rLow']['lit'] == 0 and rad['rOff']['lit'] == 0 and rad['rFxmin']['lit'] == 0,
                   'ivtRad draws 0 pixels for e115<=3, UI.ivtRad=false, and body.fxmin',
                   (rad['rLow'], rad['rOff'], rad['rFxmin']))
                ok(rad['rStill1']['lit'] > 0 and rad['rStill1']['hash'] == rad['rStill2']['hash'],
                   'ivtRad still sprinkle is non-empty and deterministic across time',
                   (rad['rStill1'], rad['rStill2']))
                ok(rad['rLive1']['lit'] > 0 and rad['rLive1']['hash'] != rad['rLive2']['hash']
                   and rad['rCalm1']['hash'] == rad['rCalm2']['hash'],
                   'ivtRad animates over time when live and stays still when calm',
                   (rad['rLive1'], rad['rLive2'], rad['rCalm1'], rad['rCalm2']))
                ok(rad['rCrit']['lit'] > rad['rLive1']['lit'] * 5 and rad['rCrit']['blueSum'] > rad['rLive1']['blueSum'] * 5,
                   'ivtRad critical e115>100 adds the blue Cherenkov glow radial gradient',
                   (rad['rLive1'], rad['rCrit']))

                # 8. Live kill switch UI.ivtX = false
                acid_off = mount_inst(pg1, R1, 'acid', {'cut': 500, 'res': 5, 'env': 30})
                h_cut_off = next(h for h in acid_off['handles'] if h['id'] == 'cut')
                pg1.mouse.move(h_cut_off['cx'], h_cut_off['cy'])
                pg1.evaluate(WAIT_4_FRAMES)
                R1("UI.ivtX = false")
                pg1.mouse.move(h_cut_off['cx'] + 1, h_cut_off['cy'])
                pg1.evaluate(WAIT_4_FRAMES)
                off_hov = J(
                    R1,
                    """(() => {
                      const cv = fxin.querySelector('canvas.ivz[data-k="acid"]');
                      return {on: ivtOn(), hov: IVT.hov, cursor: cv ? cv.style.cursor : null};
                    })()""",
                )
                ok(off_hov['on'] is False and off_hov['hov'] is None and off_hov['cursor'] == '',
                   'live UI.ivtX=false clears IVT.hov and cursor on next pointermove', off_hov)
                drag_handle(pg1, h_cut_off, 50, -25)
                off_drag = J(R1, "({drag: IVT.drag, cut: curT().inst.cut, res: curT().inst.res})")
                ok(off_drag['drag'] is None and abs(off_drag['cut'] - 500) < 1e-6 and abs(off_drag['res'] - 5) < 1e-6,
                   'live UI.ivtX=false prevents pointer drag from changing Acid params', off_drag)

                ok(len(logs1) == 0, 'Run 1 zero console/page errors', logs1)
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Boot with UI.ivtX = false and UI.ivtRad = false persisted
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(
                b, root, [make_ui_init('ivt2', {'ivtX': False, 'ivtRad': False})]
            )
            try:
                boot2 = J(
                    R2,
                    "({on: ivtOn(), ivtX: UI.ivtX, ivtRad: UI.ivtRad, sig: ivtRadSig(140, 0.8, 1.0, false, false)})",
                )
                ok(boot2['on'] is False and boot2['ivtX'] is False and boot2['ivtRad'] is False and boot2['sig'] == '',
                   'Run 2 boots cleanly with persisted UI.ivtX=false and UI.ivtRad=false', boot2)

                acid2 = mount_inst(pg2, R2, 'acid', {'cut': 500, 'res': 5, 'env': 30})
                h_cut2 = next(h for h in acid2['handles'] if h['id'] == 'cut')
                drag_handle(pg2, h_cut2, 50, -20)
                st2_off = J(R2, "({hov: IVT.hov, drag: IVT.drag, cut: curT().inst.cut})")
                ok(st2_off['hov'] is None and st2_off['drag'] is None and abs(st2_off['cut'] - 500) < 1e-6,
                   'Run 2 drag does nothing while UI.ivtX=false', st2_off)

                # Re-enable live
                R2("UI.ivtX = true")
                drag_handle(pg2, h_cut2, 50, -20)
                st2_on = J(R2, "({on: ivtOn(), cut: curT().inst.cut, res: curT().inst.res})")
                ok(st2_on['on'] is True and st2_on['cut'] > 700 and st2_on['res'] > 6,
                   'Run 2 setting UI.ivtX=true live restores Acid handle dragging immediately', st2_on)

                ok(len(logs2) == 0, 'Run 2 zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f"\nSummary: {N[0] - len(FAIL)}/{N[0]} passed" + (f", {len(FAIL)} failed: {FAIL}" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
