#!/usr/bin/env python3
# for: task GEM-38
# target: task UV H19 (lane O, clips and the grid behind the glass track headers: clear backdrop option, mode-5 grid lines, gleSig caching, uvGridClip, v0.437)
"""Task UV H19 (lane O, clips and the grid behind the glass track headers):
   - Presence & hooks:
     * UVG ({clr: 0.72, gk: 2.2, minPx: 22}), uvGridClip, uvHgClr, uvGlStep,
       uvGlLines, gleSig, gleBuild, gleFeed, gleSync, gleApply and
       UV_HOOKS.hgClear === uvHgClr exist.
     * Glass engine runs in WebGL2 mode with #glassCv and panel 'hglass', and
       #hglass does not carry .glsol at Glass level.
   - Grid step & mode-5 scene lines (uvGlStep, uvGlLines, gleBuild):
     * uvGlStep() picks bar-step multiples (lb = 1, 2, 4, 16) so lb*4*ppb >= 22
       and enables beat lines when V.ppb >= UVG.minPx (22).
     * uvGlLines() emits mode-5 vertical lines (w: 1, y: -1e6, h: 2e6, alpha: 1)
       with phrase > bar > beat alpha hierarchy (when UI.bars4 !== false),
       respects UI.bars4 === false, scales with UI.gridB (0 -> no lines),
       follows non-flat time signatures (S.sigs / barStart), and gleBuild()
       prepends them ahead of clip bodies in L.clips.
   - Scene signature caching (gleSig):
     * Scrolling (V.x, V.y) and zooming within one uvGlStep() bucket keep
       gleSig() and GLE.n.scene unchanged while GLE.n.view advances.
     * Crossing a uvGlStep() threshold (bars <-> beats, 1-bar <-> 2-bar),
       changing UI.bars4 / UI.gridB, or editing time signatures changes gleSig()
       and triggers a scene rebuild.
   - Header glass clear option (uvHgClr) & transparency progression:
     * Respects GF_K (task GF 4 defaults to 0 at every Frosting); with GF_K
       restored ({light:1, regular:0.4, heavy:0}), uvHgClr() scales linearly
       with UI.trans (0.72 -> 0.36 -> 0), follows Frosting (light / regular /
       heavy), and returns 0 when fxLevel() === 'zero'.
     * Live #hglass CSS tint follows --ga across UI.trans 100 / 50 / 0
       (~0.15 -> ~0.525 -> ~0.90), unselected track headers stay near-clear
       while .hdr.sel uses neutral 30% black (no blue-grey fill), Light level
       keeps GLE.on with 'hglass', and Solid / Lightest disables GLE and sets
       #hglass.glsol.
   - Direct WebGL2 AudioLabGlass shader verification (H19 clear + mode-5):
     * Standalone 320x160 WebGL2 engine proves panel `clear` (0 < 0.36 < 0.72
       < 1.0) monotonically sharpens a clip edge via P.sharp in BOTH single-level
       Gaussian (`look=1, blur='light'`, L.t3) and multi-level pyramid (`look=0,
       blur='heavy'`, L[0].t).
     * Mode-5 line (w: 1) renders as a thin screen-px line placed in beats:
       stays narrow when zoom doubles (unlike a mode-0 clip of w: 1) and tracks
       scrollX cleanly.
   - Ruler & section clipping (uvGridClip) and headers on right vs left:
     * With UI.tracksRight = true, uvGridClip clips strictly to [0, 0, arrW, h],
       gleEdges('hglass') === 'l', and live drawArr() pixels show ruler & section
       content in the grid with zero bleed into the right header column.
     * With UI.tracksRight = false, gleEdges('hglass') === 'r', live fix H33
       continues ruler/sections under the left header column for #lfhrb glass.
   - 90% scale (ZOOM=0.9), Light theme (tm-light), clean restoration & zero errors.
   python3 tools/ui-tests/taskUV_H19.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function uvHgClr(' not in SRC or 'function uvGlLines(' not in SRC or 'function uvGridClip(' not in SRC:
    print('UV H19 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('uvh19i')) {
    sessionStorage.setItem('uvh19i', '1');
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
    R("if(typeof WS==='object'&&WS.on)wsClose();pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);if(UI.devPop)devPop(false);if(UI.fxHide)devHide(false);if(UI.tracksRight){UI.tracksRight=false;applyLayout();}stop();UI.follow=false;0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R("pmSetOn(false);UI.trans=100;UI.gl=Object.assign({},UI.gl||{},{lv:'glass',blur:'light'});gleApply();applyTrans();V.th=76;V.ppb=16;V.x=0;V.y=0;layoutRows();renderHeaders();dirty=true;0")
    pg.wait_for_timeout(500)
    pg.evaluate(WAIT_FRAME)
    return b, ctx, pg, R, logs


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)

        # Snapshot baseline state for clean restoration at the end
        R(r"""(() => {
          window.__h19Save = {
            trans: UI.trans,
            gl: UI.gl ? Object.assign({}, UI.gl) : null,
            gridB: UI.gridB,
            bars4: UI.bars4,
            tracksRight: UI.tracksRight,
            scale: UI.scale,
            V: { x: V.x, y: V.y, th: V.th, ppb: V.ppb },
            sigs: S.sigs ? JSON.parse(JSON.stringify(S.sigs)) : undefined,
            sigN: S.sigN,
            sigD: S.sigD,
            sections: S.sections ? JSON.parse(JSON.stringify(S.sections)) : [],
            loopRange: S.loopRange ? Object.assign({}, S.loopRange) : null,
            pos,
            tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
            tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null,
            pmOn: typeof PM === 'object' ? PM.on : false,
            pmStop: typeof PM === 'object' ? PM.stop : 3
          };
          return 0;
        })()""")

        # =====================================================================
        # 1. Presence, constants, hooks & active glass header panel
        # =====================================================================
        pres = J(R, r"""(() => {
          const hg = document.getElementById('hglass');
          const cv = document.getElementById('glassCv');
          return {
            uvgOk: typeof UVG === 'object' && UVG.clr === 0.72 && UVG.gk === 2.2 && UVG.minPx === 22,
            fnsOk: [
              typeof uvGridClip, typeof uvHgClr, typeof uvGlStep, typeof uvGlLines,
              typeof gleSig, typeof gleBuild, typeof gleFeed, typeof gleSync, typeof gleApply
            ].every(t => t === 'function'),
            hookOk: typeof UV_HOOKS === 'object' && UV_HOOKS.hgClear === uvHgClr,
            gleOn: GLE.on === true,
            gleLv: GLE.lv,
            gleMode: GLE.g ? GLE.g.mode : null,
            hasHglass: !!(GLE.g && GLE.g.hasPanel('hglass')),
            hasCv: !!(cv && cv.isConnected),
            notSol: !!(hg && !hg.classList.contains('glsol')),
            thxOff: !document.body.classList.contains('thx')
          };
        })()""")
        ok(
            pres['uvgOk'] and pres['fnsOk'] and pres['hookOk'],
            'UV H19 constants (UVG), functions and UV_HOOKS.hgClear exist',
            pres,
        )
        ok(
            pres['gleOn'] and pres['gleLv'] == 'glass' and pres['gleMode'] == 'gl'
            and pres['hasHglass'] and pres['hasCv'] and pres['notSol'],
            'Glass engine runs in WebGL2 with #glassCv and active hglass panel',
            pres,
        )

        # =====================================================================
        # 2. uvGlStep(), uvGlLines() (flat & non-flat time signatures) & gleBuild()
        # =====================================================================
        grid_chk = J(R, r"""(() => {
          const oPpb = V.ppb, oGB = UI.gridB, oB4 = UI.bars4;
          const oSigs = S.sigs, oN = S.sigN, oD = S.sigD;
          try {
            S.sigs = []; S.sigN = 4; S.sigD = 4; S.sigV = (S.sigV || 0) + 1;
            const steps = [24, 16, 5, 2, 0.5].map(p => { V.ppb = p; return uvGlStep(); });

            // Flat 4/4, ppb=16 (1-bar, no beats), bars4 on
            V.ppb = 16; UI.gridB = 30; UI.bars4 = true;
            const l16 = uvGlLines();
            const fmtOk = l16.length > 50 && l16.every(r =>
              r.mode === 5 && r.w === 1 && r.y === -1e6 && r.h === 2e6 && r.alpha === 1
              && Array.isArray(r.color) && r.color.length === 4 && r.color[3] > 0 && r.color[3] <= 1
            );
            const allBar4 = l16.every(r => Math.abs(r.x % 4) < 1e-6);
            const b0 = l16.find(r => r.x === 0), b4 = l16.find(r => r.x === 4), b16 = l16.find(r => r.x === 16);
            const phraseGtBar = !!(b0 && b4 && b16 && b0.color[3] > b4.color[3] + 1e-4 && Math.abs(b0.color[3] - b16.color[3]) < 1e-6);
            const minX = l16[0] ? l16[0].x : null;
            const maxX = l16[l16.length - 1] ? l16[l16.length - 1].x : null;

            // bars4 off -> phrase & regular bar equal alpha
            UI.bars4 = false;
            const lNoB4 = uvGlLines();
            const nb0 = lNoB4.find(r => r.x === 0), nb4 = lNoB4.find(r => r.x === 4);
            const bars4OffEq = !!(nb0 && nb4 && Math.abs(nb0.color[3] - nb4.color[3]) < 1e-6);

            // ppb=24 -> beat lines present for bar >= 0, absent for bar < 0, beat < bar < phrase
            UI.bars4 = true; V.ppb = 24;
            const l24 = uvGlLines();
            const beat1 = l24.find(r => r.x === 1), bar4 = l24.find(r => r.x === 4), phr0 = l24.find(r => r.x === 0);
            const negBeat = l24.some(r => r.x < 0 && Math.abs(r.x % 4) > 1e-6);
            const beatHier = !!(beat1 && bar4 && phr0 && beat1.color[3] < bar4.color[3] && bar4.color[3] < phr0.color[3] && !negBeat);

            // ppb=5 -> lb=2, every 8 beats
            V.ppb = 5;
            const l5 = uvGlLines();
            const allBar8 = l5.length > 20 && l5.every(r => Math.abs(r.x % 8) < 1e-6);

            // gridB scaling (0 -> empty, 60 > 20)
            V.ppb = 16;
            UI.gridB = 0; const nGrid0 = uvGlLines().length;
            UI.gridB = 20; const a20 = (uvGlLines().find(r => r.x === 4) || { color: [0,0,0,0] }).color[3];
            UI.gridB = 60; const a60 = (uvGlLines().find(r => r.x === 4) || { color: [0,0,0,0] }).color[3];
            UI.gridB = 30;

            // gleBuild() prepends uvGlLines() at the start of L.clips
            const built = gleBuild();
            const nLines = uvGlLines().length;
            const prepended = !!(built && Array.isArray(built.clips) && built.clips.length > nLines
              && built.clips.slice(0, nLines).every(r => r.mode === 5)
              && built.clips.slice(nLines).some(r => !r.mode));

            // Non-flat time signature (3/4 at beat 16 -> bars at 0,4,8,12,16,19,22,25)
            S.sigs = [{ b: 16, n: 3, d: 4 }]; S.sigV = (S.sigV || 0) + 1;
            const flatNow = sigFlat();
            V.ppb = 16;
            const lSig16 = uvGlLines().map(r => r.x).slice(0, 8);
            V.ppb = 24;
            const lSig24 = uvGlLines();
            const has34Beats = [17, 18, 20, 21].every(bx => lSig24.some(r => Math.abs(r.x - bx) < 1e-6));
            const bar19Stronger = (() => {
              const r19 = lSig24.find(r => Math.abs(r.x - 19) < 1e-6);
              const r17 = lSig24.find(r => Math.abs(r.x - 17) < 1e-6);
              return !!(r19 && r17 && r19.color[3] > r17.color[3] + 1e-4);
            })();

            return {
              steps, fmtOk, allBar4, phraseGtBar, minX, maxX,
              bars4OffEq, beatHier, allBar8, nGrid0, a20, a60,
              prepended, flatNow, lSig16, has34Beats, bar19Stronger
            };
          } finally {
            V.ppb = oPpb; UI.gridB = oGB; UI.bars4 = oB4;
            S.sigs = oSigs; S.sigN = oN; S.sigD = oD; S.sigV = (S.sigV || 0) + 1;
          }
        })()""")
        ok(
            grid_chk['steps'] == [
                {'lb': 1, 'beats': True},
                {'lb': 1, 'beats': False},
                {'lb': 2, 'beats': False},
                {'lb': 4, 'beats': False},
                {'lb': 16, 'beats': False},
            ],
            'uvGlStep() chooses exact bar steps (1, 2, 4, 16) and beat threshold (ppb >= 22)',
            grid_chk['steps'],
        )
        ok(
            grid_chk['fmtOk'] and grid_chk['allBar4'] and grid_chk['phraseGtBar']
            and grid_chk['minX'] == -64 and grid_chk['maxX'] >= 256
            and grid_chk['bars4OffEq'] and grid_chk['beatHier'] and grid_chk['allBar8']
            and grid_chk['nGrid0'] == 0 and grid_chk['a60'] > grid_chk['a20'] > 0
            and grid_chk['prepended'],
            'uvGlLines() emits mode-5 lines with phrase > bar > beat hierarchy, gridB/bars4 rules & gleBuild() prepend',
            {k: grid_chk[k] for k in ('fmtOk', 'allBar4', 'phraseGtBar', 'bars4OffEq', 'beatHier', 'allBar8', 'nGrid0', 'a20', 'a60', 'prepended')},
        )
        ok(
            grid_chk['flatNow'] is False
            and grid_chk['lSig16'] == [0, 4, 8, 12, 16, 19, 22, 25]
            and grid_chk['has34Beats'] and grid_chk['bar19Stronger'],
            'uvGlLines() follows non-flat time signatures (3/4 bar & beat positions)',
            {'flatNow': grid_chk['flatNow'], 'lSig16': grid_chk['lSig16'], 'has34Beats': grid_chk['has34Beats'], 'bar19Stronger': grid_chk['bar19Stronger']},
        )

        # =====================================================================
        # 3. gleSig() caching: scroll/in-bucket zoom no rebuild; step/setting change rebuilds
        # =====================================================================
        R("V.ppb = 16; V.x = 0; V.y = 0; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        R("window.__h19Sig0 = { sig: gleSig(), scene: GLE.n.scene, view: GLE.n.view }; 0")
        # Scroll + zoom inside same uvGlStep bucket (12 and 20 both give {lb:1, beats:false})
        R("V.x = 24; V.y = 36; V.ppb = 12; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        R("V.x = 48; V.y = 0; V.ppb = 20; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        same_bkt = J(R, "({ sig0: window.__h19Sig0.sig, sig1: gleSig(), s0: window.__h19Sig0.scene, s1: GLE.n.scene, v0: window.__h19Sig0.view, v1: GLE.n.view })")
        ok(
            same_bkt['sig1'] == same_bkt['sig0']
            and same_bkt['s1'] == same_bkt['s0']
            and same_bkt['v1'] > same_bkt['v0'],
            'scrolling and zooming inside one uvGlStep bucket never changes gleSig() or rebuilds GLE scene',
            same_bkt,
        )

        # Cross into beats (ppb=24), then 2-bar step (ppb=5), plus bars4/gridB/sigs signature changes
        R("V.ppb = 24; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        s_beats = J(R, "({ sig: gleSig(), scene: GLE.n.scene })")
        R("V.ppb = 5; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        s_2bar = J(R, "({ sig: gleSig(), scene: GLE.n.scene })")
        sig_opts = J(R, r"""(() => {
          const oPpb = V.ppb, oGB = UI.gridB, oB4 = UI.bars4, oSigs = S.sigs;
          try {
            V.ppb = 16; UI.gridB = 30; UI.bars4 = true; S.sigs = []; S.sigV = (S.sigV || 0) + 1;
            const a = gleSig();
            UI.bars4 = false; const b = gleSig();
            UI.bars4 = true; UI.gridB = 50; const c = gleSig();
            UI.gridB = 30; S.sigs = [{ b: 16, n: 3, d: 4 }]; S.sigV = (S.sigV || 0) + 1; const d = gleSig();
            return { a, b, c, d };
          } finally {
            V.ppb = oPpb; UI.gridB = oGB; UI.bars4 = oB4; S.sigs = oSigs; S.sigV = (S.sigV || 0) + 1;
          }
        })()""")
        ok(
            s_beats['sig'] != same_bkt['sig0'] and s_beats['scene'] == same_bkt['s0'] + 1
            and s_2bar['sig'] != s_beats['sig'] and s_2bar['scene'] == s_beats['scene'] + 1
            and len({sig_opts['a'], sig_opts['b'], sig_opts['c'], sig_opts['d']}) == 4,
            'crossing uvGlStep thresholds rebuilds GLE scene once; bars4, gridB & time signatures invalidate gleSig()',
            {'s0': same_bkt['s0'], 'beats': s_beats, 'twoBar': s_2bar, 'opts': sig_opts},
        )

        # =====================================================================
        # 4. uvHgClr(), #hglass transparency (100/50/0%), .hdr/.hdr.sel & Glass/Light/Solid
        # =====================================================================
        clr_chk = J(R, r"""(() => {
          const oTrans = UI.trans, oGl = UI.gl ? Object.assign({}, UI.gl) : null;
          const oGF = typeof GF_K === 'object' ? Object.assign({}, GF_K) : null;
          const oPmOn = PM.on, oPmStop = PM.stop;
          try {
            // Default GF 4: GF_K all 0 -> uvHgClr() stays 0
            pmSetOn(false); UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply();
            const defVals = [100, 50, 0].map(t => { UI.trans = t; return uvHgClr(); });

            // Restore H19/GF non-zero factors to verify uvHgClr scaling & fxLevel()==='zero' guard
            if (typeof GF_K === 'object') { GF_K.light = 1; GF_K.regular = 0.4; GF_K.heavy = 0; }
            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply();
            UI.trans = 100; const l100 = uvHgClr();
            UI.trans = 50;  const l50  = uvHgClr();
            UI.trans = 0;   const l0   = uvHgClr();

            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'regular' }); gleApply();
            UI.trans = 100; const r100 = uvHgClr();

            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'heavy' }); gleApply();
            UI.trans = 100; const h100 = uvHgClr();

            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' });
            pmSetStop(0); gleApply();
            UI.trans = 100; const z100 = uvHgClr();

            return { defVals, l100, l50, l0, r100, h100, z100 };
          } finally {
            if (oGF) Object.assign(GF_K, oGF);
            UI.trans = oTrans;
            UI.gl = oGl;
            if (oPmOn) pmSetStop(oPmStop); else pmSetOn(false);
            gleApply(); applyTrans();
          }
        })()""")
        ok(
            clr_chk['defVals'] == [0, 0, 0]
            and abs(clr_chk['l100'] - 0.72) < 1e-6
            and abs(clr_chk['l50'] - 0.36) < 1e-6
            and clr_chk['l0'] == 0
            and abs(clr_chk['r100'] - 0.288) < 1e-6
            and clr_chk['h100'] == 0
            and clr_chk['z100'] == 0,
            'uvHgClr() obeys GF_K (0 under GF 4), scales 0.72->0.36->0 with UI.trans & returns 0 at fxLevel zero',
            clr_chk,
        )

        # Live #hglass alpha at 100 / 50 / 0 %, .hdr vs .hdr.sel tint, and Glass -> Light -> Solid -> Glass
        dom_trans = J(R, r"""(() => {
          const rgbaA = s => {
            const m = /rgba?\(([^)]+)\)/.exec(s || '');
            if (!m) return null;
            const p = m[1].split(/[ ,/]+/).filter(Boolean).map(parseFloat);
            return { r: p[0], g: p[1], b: p[2], a: p.length > 3 ? p[3] : 1 };
          };
          const hg = document.getElementById('hglass');
          const readT = t => {
            UI.trans = t; applyTrans();
            return {
              gad: document.documentElement.style.getPropertyValue('--gad').trim(),
              bg: rgbaA(getComputedStyle(hg).backgroundColor)
            };
          };
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply();
          const t100 = readT(100), t50 = readT(50), t0 = readT(0);
          UI.trans = 100; applyTrans();

          // Unselected non-group header vs selected header
          const selEl = document.querySelector('#hdrin .hdr.sel');
          const unselEl = document.querySelector('#hdrin .hdr:not(.sel):not(.kgrp):not(.msel)');
          const selBg = selEl ? rgbaA(getComputedStyle(selEl).backgroundColor) : null;
          const selImg = selEl ? getComputedStyle(selEl).backgroundImage : null;
          const unselBg = unselEl ? rgbaA(getComputedStyle(unselEl).backgroundColor) : null;

          // Glass -> Light -> Solid -> Lightest (pmSetStop(0)) -> Glass
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'light' }); gleApply();
          const lvLight = { on: GLE.on, lv: GLE.lv, hasPanel: !!(GLE.g && GLE.g.hasPanel('hglass')), sol: hg.classList.contains('glsol') };

          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'solid' }); gleApply();
          const lvSolid = { on: GLE.on, lv: GLE.lv, cv: !!document.getElementById('glassCv'), sol: hg.classList.contains('glsol') };

          pmSetStop(0); gleApply();
          const lvLightest = { on: GLE.on, lv: GLE.lv, cv: !!document.getElementById('glassCv'), sol: hg.classList.contains('glsol') };

          pmSetOn(false);
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply(); applyTrans();
          const lvBack = { on: GLE.on, lv: GLE.lv, cv: !!document.getElementById('glassCv'), sol: hg.classList.contains('glsol') };

          return { t100, t50, t0, selBg, selImg, unselBg, lvLight, lvSolid, lvLightest, lvBack };
        })()""")
        ok(
            dom_trans['t100']['gad'] == '0.000' and abs(dom_trans['t100']['bg']['a'] - 0.15) < 0.03
            and dom_trans['t50']['gad'] == '0.500' and abs(dom_trans['t50']['bg']['a'] - 0.525) < 0.03
            and dom_trans['t0']['gad'] == '1.000' and abs(dom_trans['t0']['bg']['a'] - 0.90) < 0.03
            and dom_trans['selBg'] is not None and dom_trans['selBg']['r'] == 0 and dom_trans['selBg']['g'] == 0 and dom_trans['selBg']['b'] == 0
            and abs(dom_trans['selBg']['a'] - 0.30) < 0.03 and dom_trans['selImg'] == 'none'
            and dom_trans['unselBg'] is not None and dom_trans['unselBg']['a'] < 0.05,
            'live #hglass darkens smoothly across UI.trans 100/50/0%; unselected rows clear & .hdr.sel neutral 30% black',
            {'t100': dom_trans['t100'], 't50': dom_trans['t50'], 't0': dom_trans['t0'], 'sel': dom_trans['selBg'], 'unsel': dom_trans['unselBg']},
        )
        ok(
            dom_trans['lvLight'] == {'on': True, 'lv': 'light', 'hasPanel': True, 'sol': False}
            and dom_trans['lvSolid'] == {'on': False, 'lv': 'solid', 'cv': False, 'sol': True}
            and dom_trans['lvLightest'] == {'on': False, 'lv': 'solid', 'cv': False, 'sol': True}
            and dom_trans['lvBack'] == {'on': True, 'lv': 'glass', 'cv': True, 'sol': False},
            'Glass, Light, Solid and Lightest modes toggle GLE, #glassCv and #hglass.glsol cleanly',
            {k: dom_trans[k] for k in ('lvLight', 'lvSolid', 'lvLightest', 'lvBack')},
        )

        # =====================================================================
        # 5. Direct WebGL2 AudioLabGlass shader checks: panel `clear` + mode-5 lines
        # =====================================================================
        shader_chk = J(R, r"""(() => {
          const cv = document.createElement('canvas');
          const g = AudioLabGlass.create(cv, {
            autoResize: false, dpr: 1, level: 'glass', blur: 'light', lens: 'off',
            allowSoftware: true,
            backdropColor: [0, 0, 0],
            face: { sat: 1, mul: 1, add: 0 },
            rim: { width: 0, base: 0, lit: 0 },
            kinds: { docked: { shadow: 0, tint: 0, fixed: true, edges: 'none' } }
          });
          if (!g || g.mode !== 'gl') {
            try { if (g) g.destroy(); } catch (_) {}
            return { mode: g ? g.mode : 'none', reason: g ? g.reason : 'create failed' };
          }
          try {
            g.resize(320, 160, 1);
            const readRow = () => {
              const px = new Uint8Array(320 * 4);
              g.gl.readPixels(0, 80, 320, 1, g.gl.RGBA, g.gl.UNSIGNED_BYTE, px);
              return px;
            };
            let tNow = 100;
            const measureEdge = (lookVal, blurVal) => {
              g.setLook(lookVal);
              g.setBlurPreset(blurVal);
              g.setScene({
                lanes: [],
                clips: [{ x: 4, y: 0, w: 8, h: 160, color: [1, 1, 1, 1], alpha: 1, titleH: 0 }],
                bg: [0, 0, 0, 1], titleH: 0, bodyAlpha: 1,
                scrollX: 0, scrollY: 0, zoom: 20, originX: 0, rect: [0, 0, 320, 160]
              });
              g.addPanel({ id: 'p', rect: [0, 0, 320, 160], kind: 'docked', tintAmount: 0, lens: false, edges: 'none', clear: 0 });
              const jumps = [];
              for (const cl of [0, 0.36, 0.72, 1.0]) {
                g.updatePanel('p', { clear: cl });
                g.render(tNow); tNow += 50;
                const px = readRow();
                // Clip edge sits at x = 4 * 20 = 80 px; compare R(84) - R(76)
                jumps.push(px[84 * 4] - px[76 * 4]);
              }
              return jumps;
            };

            const gaussJumps = measureEdge(1, 'light');
            const pyrJumps = measureEdge(0, 'heavy');

            // Mode-5 vertical line (1 px wide, placed in beats) vs mode-0 clip (w=1 beat)
            g.setLook(1);
            g.setBlurPreset('light');
            g.updatePanel('p', { clear: 1.0 });
            const lineStats = (mode, scrollX, zoom, expectX, tNow) => {
              g.setScene({
                lanes: [],
                clips: [{ x: 8, y: 0, w: 1, h: 160, color: [1, 1, 1, 1], alpha: 1, titleH: 0, mode }],
                bg: [0, 0, 0, 1], titleH: 0, bodyAlpha: 1,
                scrollX, scrollY: 0, zoom, originX: 0, rect: [0, 0, 320, 160]
              });
              g.render(tNow);
              const px = readRow();
              let peak = 0, peakX = -1, lit8 = 0, hi180 = 0;
              for (let x = Math.max(0, expectX - 30); x <= Math.min(319, expectX + 50); x++) {
                const v = px[x * 4];
                if (v > peak) { peak = v; peakX = x; }
                if (v > 8) lit8++;
                if (v > 180) hi180++;
              }
              const farL = px[Math.max(0, expectX - 40) * 4];
              const farR = px[Math.min(319, expectX + 60) * 4];
              return { peak, peakX, lit8, hi180, farL, farR };
            };
            const m5z20 = lineStats(5, 0, 20, 160, tNow += 50);
            const m5z40 = lineStats(5, 4, 40, 160, tNow += 50);
            const m5scr = lineStats(5, 6, 40, 80, tNow += 50);
            const m5old = (() => {
              const px = readRow();
              let mx = 0;
              for (let x = 152; x <= 168; x++) mx = Math.max(mx, px[x * 4]);
              return mx;
            })();
            const m0z40 = lineStats(0, 4, 40, 160, tNow += 50);

            return { mode: 'gl', gaussJumps, pyrJumps, m5z20, m5z40, m5scr, m5old, m0z40 };
          } finally {
            g.destroy();
          }
        })()""")
        ok(
            shader_chk.get('mode') == 'gl'
            and shader_chk['gaussJumps'][0] < shader_chk['gaussJumps'][1] < shader_chk['gaussJumps'][2] < shader_chk['gaussJumps'][3]
            and shader_chk['gaussJumps'][2] - shader_chk['gaussJumps'][0] >= 40
            and shader_chk['pyrJumps'][0] < shader_chk['pyrJumps'][1] < shader_chk['pyrJumps'][2] < shader_chk['pyrJumps'][3]
            and shader_chk['pyrJumps'][2] - shader_chk['pyrJumps'][0] >= 60,
            'WebGL2 panel `clear` sharpens clip edges via P.sharp in both single-level Gaussian (L.t3) and multi-level pyramid',
            {'gauss': shader_chk.get('gaussJumps'), 'pyr': shader_chk.get('pyrJumps')},
        )
        ok(
            shader_chk.get('mode') == 'gl'
            and shader_chk['m5z20']['peak'] > 20 and abs(shader_chk['m5z20']['peakX'] - 160) <= 6
            and shader_chk['m5z20']['farL'] <= 2 and shader_chk['m5z20']['farR'] <= 2
            and shader_chk['m5z20']['lit8'] <= 18
            and shader_chk['m5z40']['peak'] > 20 and abs(shader_chk['m5z40']['peakX'] - 160) <= 6
            and shader_chk['m5z40']['lit8'] <= 18
            and shader_chk['m0z40']['hi180'] >= 30
            and shader_chk['m5scr']['peak'] > 20 and abs(shader_chk['m5scr']['peakX'] - 80) <= 6
            and shader_chk['m5old'] <= 2,
            'WebGL2 mode-5 lines stay thin (screen-px width) across zoom 20->40 and track scrollX (unlike mode-0 clip)',
            {k: shader_chk.get(k) for k in ('m5z20', 'm5z40', 'm5scr', 'm5old', 'm0z40')},
        )

        # =====================================================================
        # 6. uvGridClip() unit check & live ruler/section clipping (headers right vs left)
        # =====================================================================
        R(r"""(() => {
          S.sections = [{ start: 0, len: 240, name: 'H19-CLIP-TEST', color: '#ff2222' }];
          S.loopRange = null;
          pos = 0;
          UI.tracksRight = true;
          applyLayout();
          V.x = 16; V.ppb = 16; V.y = 0;
          clampV(); layoutRows(); renderHeaders();
          UVT.force = 1; dirty = true; drawArr();
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        right_chk = J(R, r"""(() => {
          // Direct 2D canvas unit check of uvGridClip with UI.tracksRight=true
          const c = document.createElement('canvas');
          const W = Math.round(arrW + HDRW), H = 40;
          c.width = W; c.height = H;
          const cg = c.getContext('2d');
          cg.save(); uvGridClip(cg, W, H); cg.fillStyle = '#00ff00'; cg.fillRect(0, 0, W, H); cg.restore();
          const pIn = cg.getImageData(Math.max(4, Math.floor(arrW - 8)), 20, 1, 1).data[3];
          const pOut = cg.getImageData(Math.min(W - 2, Math.ceil(arrW + 8)), 20, 1, 1).data[3];

          // Live arr canvas check: red section & ruler ink inside grid, ZERO bleed under right headers
          const ag = arr.getContext('2d');
          const dpx = DPX || 1;
          const secY = Math.round((TY + RUL + SECH * 0.5) * dpx);
          const rulY = Math.round((TY + RUL * 0.45) * dpx);
          const gridX0 = Math.round(16 * dpx), gridX1 = Math.round((arrW - 16) * dpx);
          const hdrX0 = Math.round((arrW + 8) * dpx), hdrX1 = Math.min(arr.width - 4, Math.round((arrW + HDRW - 8) * dpx));

          const scanRed = (y, x0, x1) => {
            const w = Math.max(1, x1 - x0);
            const d = ag.getImageData(x0, y, w, 1).data;
            let maxRB = -255, cnt = 0;
            for (let i = 0; i < d.length; i += 4) {
              const rb = d[i] - d[i + 2];
              if (rb > maxRB) maxRB = rb;
              if (rb > 25) cnt++;
            }
            return { maxRB, cnt };
          };
          const scanSpread = (y0, hh, x0, x1) => {
            const w = Math.max(1, x1 - x0);
            const d = ag.getImageData(x0, y0, w, hh).data;
            let mn = 255, mx = 0;
            for (let i = 0; i < d.length; i += 4) {
              const lum = (d[i] + d[i + 1] + d[i + 2]) / 3;
              if (lum < mn) mn = lum;
              if (lum > mx) mx = lum;
            }
            return +(mx - mn).toFixed(1);
          };

          const secIn = scanRed(secY, gridX0, gridX1);
          const secRight = scanRed(secY, hdrX0, hdrX1);
          const rulInSpread = scanSpread(Math.round((TY + 2) * dpx), Math.max(4, Math.round((RUL - 4) * dpx)), gridX0, gridX1);
          const rulRightSpread = scanSpread(Math.round((TY + 2) * dpx), Math.max(4, Math.round((RUL - 4) * dpx)), hdrX0, hdrX1);

          return {
            pIn, pOut,
            edgeFn: gleEdges('hglass'),
            panelEdges: GLE.g && GLE.g.panelInfo('hglass') ? GLE.g.panelInfo('hglass').edges : null,
            secIn, secRight, rulInSpread, rulRightSpread
          };
        })()""")
        ok(
            right_chk['pIn'] == 255 and right_chk['pOut'] == 0
            and right_chk['edgeFn'] == 'l' and right_chk['panelEdges'] == 'l'
            and right_chk['secIn']['cnt'] > 50 and right_chk['secRight']['cnt'] == 0 and right_chk['secRight']['maxRB'] < 15
            and right_chk['rulInSpread'] > 15 and right_chk['rulRightSpread'] <= 6,
            'headers on right: uvGridClip stops ruler & section bar at grid edge and hglass bends left edge only',
            right_chk,
        )

        # Headers back on left: hglass bends right edge & H33 ruler continuation + #lfhrb active
        R(r"""(() => {
          UI.tracksRight = false;
          applyLayout();
          V.x = 16; V.ppb = 16; V.y = 0;
          clampV(); layoutRows(); renderHeaders();
          UVT.force = 1; dirty = true; drawArr();
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        left_chk = J(R, r"""(() => {
          const c = document.createElement('canvas');
          const W = Math.round(arrW + HDRW), H = 40;
          c.width = W; c.height = H;
          const cg = c.getContext('2d');
          cg.save(); uvGridClip(cg, W, H); cg.fillStyle = '#00ff00'; cg.fillRect(0, 0, W, H); cg.restore();
          const pLeft = cg.getImageData(10, 20, 1, 1).data[3];
          const pGrid = cg.getImageData(Math.min(W - 2, Math.round(HDRW + 10)), 20, 1, 1).data[3];
          const lfhrb = document.getElementById('lfhrb');
          return {
            pLeft, pGrid,
            edgeFn: gleEdges('hglass'),
            panelEdges: GLE.g && GLE.g.panelInfo('hglass') ? GLE.g.panelInfo('hglass').edges : null,
            lfhrClass: document.body.classList.contains('lfhr'),
            hasLfhrb: !!(lfhrb && lfhrb.isConnected && lfhrb.width > 0)
          };
        })()""")
        ok(
            left_chk['pLeft'] == 255 and left_chk['pGrid'] == 255
            and left_chk['edgeFn'] == 'r' and left_chk['panelEdges'] == 'r'
            and left_chk['lfhrClass'] and left_chk['hasLfhrb'],
            'headers on left: hglass bends right edge and H33 ruler continuation (#lfhrb) stays active',
            left_chk,
        )

        # =====================================================================
        # 7. 90% scale (ZOOM=0.9), Light theme (tm-light), clean restore & 0 errors
        # =====================================================================
        R("UI.scale = 90; applyScale(); UVT.force = 1; dirty = true; 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        scale_chk = J(R, r"""({
          zoom: ZOOM,
          gleOn: GLE.on,
          hasHglass: !!(GLE.g && GLE.g.hasPanel('hglass')),
          nLines: uvGlLines().length
        })""")
        ok(
            abs(scale_chk['zoom'] - 0.9) < 0.01 and scale_chk['gleOn'] is True
            and scale_chk['hasHglass'] is True and scale_chk['nLines'] > 50,
            '90% UI scale keeps GLE hglass and mode-5 grid lines active cleanly',
            scale_chk,
        )

        # Light theme updates TH.gr -> invalidates gleSig() and updates uvGlLines() RGB
        light_id = J(R, r"""(() => {
          if (typeof TM_HOOKS !== 'object' || typeof lfTmPick !== 'function') return null;
          const lt = TM_HOOKS.list().find(x => x.modes.includes('light'));
          return lt ? lt.id : null;
        })()""")
        if light_id:
            dark_sig = J(R, "({ sig: gleSig(), rgb: uvGlLines()[0].color.slice(0, 3) })")
            R(f"lfTmPick({json.dumps(light_id)}, 'light'); UVT.force = 1; dirty = true; 0")
            pg.evaluate(WAIT_FRAME)
            light_sig = J(R, "({ light: document.documentElement.classList.contains('tm-light'), sig: gleSig(), rgb: uvGlLines()[0].color.slice(0, 3), gleOn: GLE.on })")
            ok(
                light_sig['light'] is True and light_sig['gleOn'] is True
                and light_sig['sig'] != dark_sig['sig']
                and light_sig['rgb'] != dark_sig['rgb'],
                'Light theme (tm-light) updates grid line colours and invalidates gleSig()',
                {'dark': dark_sig, 'light': light_sig},
            )

        # Restore all saved state
        R(r"""(() => {
          const sv = window.__h19Save;
          if (!sv) return 0;
          if (sv.tmId && typeof lfTmPick === 'function') lfTmPick(sv.tmId, sv.tmMode || 'dark');
          UI.scale = sv.scale; applyScale();
          UI.trans = sv.trans;
          UI.gl = sv.gl;
          UI.gridB = sv.gridB;
          UI.bars4 = sv.bars4;
          UI.tracksRight = sv.tracksRight;
          applyLayout();
          S.sigs = sv.sigs; S.sigN = sv.sigN; S.sigD = sv.sigD; S.sigV = (S.sigV || 0) + 1;
          S.sections = sv.sections;
          S.loopRange = sv.loopRange;
          pos = sv.pos;
          V.x = sv.V.x; V.y = sv.V.y; V.th = sv.V.th; V.ppb = sv.V.ppb;
          if (sv.pmOn) pmSetStop(sv.pmStop); else pmSetOn(false);
          gleApply(); applyTrans();
          layoutRows(); renderHeaders();
          UVT.force = 1; dirty = true;
          delete window.__h19Save;
          delete window.__h19Sig0;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors or page errors', logs[:5])
        b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + ('' if not FAIL else f" ({len(FAIL)} FAILED)"))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
