#!/usr/bin/env python3
# for: task GEM-74
# target: task GMC 1-4 (15 Dec 2026): Part 1 graphics/Skia/GPU report header (GMC, gmcAngle, gmcGlInfo, gmcLines, ltpSetup/bmkHead wrappers, GMC_HOOKS.lines/angle, UI.gmcRep=false); Part 2 Mixer level meters on one WebGL2 canvas (GMCM, gmcMxWant/Frame/Geo/Draw/Off/Take/Give, pr3Bar/pr3Pk/INM.veil wrappers, GMC_HOOKS.mx, UI.gmcMx=false); Part 3 track header level meters on one WebGL2 canvas (GMCH, gmcHdWant/Frame/Geo/Draw/Off/Take/Give, pr3Hb/pr3HPk wrappers, GMC_HOOKS.hd, UI.gmcHd=false); Part 4 Mixer strip layout containment (#gmcCt .mxs>.mx{contain:layout style}, UI.gmcCt=false)
"""Task GMC (parts 1-4: graphics report header, WebGL2 Mixer & header meters, Mixer strip containment):
   - Run 1 — Default boot (all 4 GMC pieces ON, UI.gmcRep/gmcMx/gmcHd/gmcCt enabled):
     * Presence, styles & hooks: GMC, GMC_HOOKS (lines, angle, mx, hd), gmcAngle,
       gmcGlInfo, gmcLines, GMCM, gmcMxWant, gmcCss, gmcLook, gmcChain, gmcGl,
       gmcArt, gmcAtlas, gmcGeo, gmcGive, gmcTake, gmcMxOff, gmcMxFrame, gmcMxDraw,
       gmcRgba, GMCH, GMCO (hb, hpk), gmcHTy, gmcHdWant, gmcHdGive, gmcHdTake,
       gmcHdOff, gmcHdLook, gmcHdGeo, gmcHdFrame, gmcHdDraw all exist; #gmcCss
       (.gmcH{visibility:hidden!important}) and #gmcCt (.mxs>.mx{contain:layout style})
       are mounted in <head>.
     * Part 1 — Graphics / Skia / GPU report header:
       gmcAngle() maps SwiftShader, ANGLE Metal, Direct3D11, Direct3D9, Vulkan,
       ANGLE OpenGL, raw OpenGL, unknown strings, and empty/null inputs.
       gmcGlInfo() returns and caches GMC.gl without leaking a DOM canvas.
       gmcLines(null) emits Graphics + Skia (needs the desktop app) lines.
       gmcLines(gi) handles Graphite + SkiaGraphite disable switch + sorted GPU
       features + lowPower/highPerf/system switches + GPU details (filtering
       gpuDevice* keys and capping at 14) + timeout/error/Ganesh/status-graphite
       fallbacks.
       ltpSetup() splices Graphics & Skia lines right after Screen: and caches
       GMC.line; UI.gmcRep=false omits them.
       bmkHead(txt) inserts GMC.line at line index 2 when BMK.run.cur is active,
       skips it when UI.gmcRep=false, and returns txt unchanged when BMK.run is null.
     * Part 3 — Track header WebGL2 level meters (GMCH):
       Takes over visible #hdrin .hdr .vm>i>b bars onto one <canvas class="gmcHd"
       aria-hidden="true"> inside #hdrclip; GMC_HOOKS.hd() reports on=true,
       taken===bars>0, looks>=1, draws>=1, fails===0, cw>0, ch>0.
       Taken bars carry _gmc=1 and .gmcH (computed visibility:hidden).
       pr3Hb(), pr3HPk(), and INM.veil() record _gh/_gp/_gov/_gv on taken bars and
       trigger a WebGL redraw without writing DOM mask-image/background/box-shadow,
       and at rest draws do not climb needlessly.
       Suspends cleanly and restores DOM bars under #hdrin.uvz (pinch), dynamic
       Level colour design (fd=9, hfdCss.dyn=true), old height mode (UI.pr3Hm=false),
       and live kill switch (UI.gmcHd=false, replaying GMCO.hb), then cleanly
       re-engages when restored.
     * Part 2 & Part 4 — Mixer WebGL2 level meters (GMCM) & strip containment (#gmcCt):
       Awake #mixWin .mxs>.mx strips compute contain: layout style.
       GMCM mounts <canvas class="gmcMx" aria-hidden="true"> immediately after .mxs,
       adds #mixWin.gmcOn, and takes over visible channel .fm>u bars (taken===bars>0,
       looks>=1, draws>=1, fails===0) while leaving .mx.master bars as plain DOM
       elements (!u._gmc, no .gmcH).
       gmcRgba(), gmcChain(), gmcLook(), and gmcHTy() unit contracts hold.
       pr3Bar(), pr3Pk(), and INM.veil() update _gc/_gb/_gv and trigger a redraw
       without writing DOM mask-image/box-shadow; draws stay steady at rest.
       mxFit(), mxsFit(), and renderMixer() mark GMCM.geoDirty=true.
       UI.pr3Mk=false, UI.gmcMx=false, and closing #mixWin cleanly shut GMCM off,
       detach canvas.gmcMx, remove #mixWin.gmcOn, and restore all .gmcH bars.
   - Run 2 — Boot with all 4 GMC kill switches OFF (gmcRep, gmcMx, gmcHd, gmcCt = false):
     * #gmcCt is absent and awake #mixWin .mxs>.mx strips do not have layout style
       containment.
     * gmcMxWant() and gmcHdWant() are false; ltpSetup() omits Graphics/Skia lines.
     * After opening the Mixer and waiting frames, GMCH.on and GMCM.on stay false,
       draws stay 0, and 0 canvas.gmcHd / canvas.gmcMx / .gmcH elements exist.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskGMC.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'var GMC={' not in SRC or 'window.GMC_HOOKS=' not in SRC:
    print('task GMC (graphics report, WebGL meters, mixer containment) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_6_FRAMES = (
    "()=>new Promise(res=>{let n=6;const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)})"
)
FAIL = []
N = [0]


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
        "mxCompact": False,
        "mxCmpMan": False,
        "mxs": {"cab": False, "fd": 1},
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
        "'typeof GMC===\"object\"&&typeof GMC_HOOKS===\"object\"&&typeof GMCM===\"object\"&&typeof GMCH===\"object\"&&typeof openMixer===\"function\"'"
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


def ensure_tracks(pg, R, count=8):
    R(
        f"""(() => {{
          while (S.tracks.length < {count}) {{
            const i = S.tracks.length + 1;
            S.tracks.push(mkTrack('inst', 'acid', 'GMC ' + i));
          }}
          selT = S.tracks[0].id;
          renderHeaders();
        }})()"""
    )
    pg.evaluate(WAIT_FRAME)


def open_mixer(pg, R):
    R(
        """(() => {
          UI.mxs = Object.assign({}, UI.mxs || {}, { cab: false, fd: 1 });
          UI.mxCompact = false;
          UI.mxCmpMan = false;
          openMixer();
          const w = document.getElementById('mixWin');
          if (w) {
            w.style.width = '980px';
            w.style.height = '540px';
          }
          renderMixer();
          mxFit();
        })()"""
    )
    pg.evaluate(WAIT_FRAME)


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (all 4 GMC pieces ON)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('gmc1')])
            try:
                ensure_tracks(pg1, R1, 8)

                # 1. Presence, styles, and hooks
                pre = J(
                    R1,
                    """(() => {
                      const css = document.getElementById('gmcCss');
                      const ct = document.getElementById('gmcCt');
                      return {
                        gmcObj: typeof GMC === 'object' && typeof GMCM === 'object' && typeof GMCH === 'object' && typeof GMCO === 'object',
                        hooks: typeof GMC_HOOKS === 'object'
                          && GMC_HOOKS.lines === gmcLines
                          && GMC_HOOKS.angle === gmcAngle
                          && typeof GMC_HOOKS.mx === 'function'
                          && typeof GMC_HOOKS.hd === 'function',
                        fns1: typeof gmcAngle === 'function'
                          && typeof gmcGlInfo === 'function'
                          && typeof gmcLines === 'function',
                        fns2: typeof gmcMxWant === 'function'
                          && typeof gmcCss === 'function'
                          && typeof gmcLook === 'function'
                          && typeof gmcChain === 'function'
                          && typeof gmcGl === 'function'
                          && typeof gmcArt === 'function'
                          && typeof gmcAtlas === 'function'
                          && typeof gmcGeo === 'function'
                          && typeof gmcGive === 'function'
                          && typeof gmcTake === 'function'
                          && typeof gmcMxOff === 'function'
                          && typeof gmcMxFrame === 'function'
                          && typeof gmcMxDraw === 'function'
                          && typeof gmcRgba === 'function',
                        fns3: typeof gmcHTy === 'function'
                          && typeof gmcHdWant === 'function'
                          && typeof gmcHdGive === 'function'
                          && typeof gmcHdTake === 'function'
                          && typeof gmcHdOff === 'function'
                          && typeof gmcHdLook === 'function'
                          && typeof gmcHdGeo === 'function'
                          && typeof gmcHdFrame === 'function'
                          && typeof gmcHdDraw === 'function'
                          && typeof GMCO.hb === 'function'
                          && typeof GMCO.hpk === 'function',
                        gmcCssOk: !!(css && css.textContent.includes('.gmcH{visibility:hidden!important}')),
                        gmcCtOk: !!(ct && ct.textContent.includes('.mxs>.mx{contain:layout style}')),
                        wantMx: gmcMxWant(),
                        wantHd: gmcHdWant(),
                      };
                    })()""",
                )
                ok(pre['gmcObj'], 'Run 1: GMC, GMCM, GMCH, GMCO objects defined', pre)
                ok(pre['hooks'], 'Run 1: GMC_HOOKS exposes lines, angle, mx, hd', pre)
                ok(pre['fns1'] and pre['fns2'] and pre['fns3'], 'Run 1: all GMC part 1-3 helpers defined', pre)
                ok(pre['gmcCssOk'], 'Run 1: #gmcCss defines .gmcH visibility:hidden!important', pre)
                ok(pre['gmcCtOk'], 'Run 1: #gmcCt defines .mxs>.mx contain:layout style (Part 4)', pre)
                ok(pre['wantMx'] and pre['wantHd'], 'Run 1: gmcMxWant() and gmcHdWant() true by default', pre)

                # 2. Part 1 — gmcAngle, gmcGlInfo, gmcLines, ltpSetup, bmkHead
                p1 = J(
                    R1,
                    """(() => {
                      const ang = {
                        swift: gmcAngle('ANGLE (Google, Vulkan 1.3.0 (SwiftShader Device (Subzero)), SwiftShader driver)'),
                        metal: gmcAngle('ANGLE (Apple, ANGLE Metal Renderer: Apple M2, Unspecified Version)'),
                        d3d11: gmcAngle('ANGLE (AMD, Direct3D11 vs_5_0 ps_5_0)'),
                        d3d9: gmcAngle('ANGLE (Intel, Direct3D9)'),
                        vk: gmcAngle('ANGLE (NVIDIA, Vulkan 1.3)'),
                        agl: gmcAngle('ANGLE (Intel, OpenGL 4.1)'),
                        gl: gmcAngle('Apple M2 OpenGL Engine'),
                        unk: gmcAngle('CustomGPU'),
                        empty: gmcAngle(''),
                        nil: gmcAngle(null),
                      };
                      const cvBefore = document.querySelectorAll('canvas').length;
                      const gl1 = gmcGlInfo();
                      const gl2 = gmcGlInfo();
                      const cvAfter = document.querySelectorAll('canvas').length;

                      const lNull = gmcLines(null);
                      const lFull = gmcLines({
                        status: { webgl2: 'enabled', skia_graphite: 'enabled' },
                        full: {
                          'auxAttributes.skiaBackendType': 'GraphiteDawnMetal',
                          'auxAttributes.angleDisplayType': 'metal',
                          'gpuDevice.0.vendorId': 4210,
                        },
                        sw: {
                          useAngle: 'metal',
                          lowPower: true,
                          disableFeatures: 'SkiaGraphite',
                          enableFeatures: 'TestFeat',
                          saved: { mode: 'older' },
                        },
                      });
                      const lTimeout = gmcLines({
                        status: {},
                        full: { timeout: true },
                        sw: { highPerf: true },
                      });
                      const lGanesh = gmcLines({
                        status: {},
                        full: { skiaBackend: 'GaneshGL' },
                        sw: {},
                      });
                      const lErr = gmcLines({
                        status: { skia_graphite: 'disabled_off' },
                        full: { error: 'boom' },
                      });
                      const many = {};
                      for (let i = 0; i < 20; i++) many['k' + i] = i;
                      many['gpuDevice.0.id'] = 99;
                      const lCap = gmcLines({ status: {}, full: many });
                      const capDetail = lCap.find(s => s.startsWith('GPU details: ')) || '';
                      const capCount = capDetail ? capDetail.replace('GPU details: ', '').split(' · ').length : 0;

                      return {
                        ang,
                        gl1,
                        glCached: gl1 === gl2 && GMC.gl === gl1 && gl1.length > 0,
                        noCanvasLeak: cvBefore === cvAfter,
                        lNull,
                        lFull,
                        lTimeout,
                        lGanesh,
                        lErr,
                        capDetail,
                        capCount,
                      };
                    })()""",
                )
                ok(
                    p1['ang'] == {
                        'swift': 'SwiftShader (software, no graphics card)',
                        'metal': 'ANGLE on Metal',
                        'd3d11': 'ANGLE on Direct3D 11',
                        'd3d9': 'ANGLE on Direct3D 9',
                        'vk': 'ANGLE on Vulkan',
                        'agl': 'ANGLE on OpenGL',
                        'gl': 'OpenGL',
                        'unk': 'unknown backend',
                        'empty': 'no WebGL',
                        'nil': 'no WebGL',
                    },
                    'Part 1: gmcAngle() classifies all backend strings and empty/null',
                    p1['ang'],
                )
                ok(
                    p1['glCached'] and p1['noCanvasLeak'],
                    'Part 1: gmcGlInfo() caches GMC.gl without leaking DOM canvases',
                    {'gl1': p1['gl1'], 'cached': p1['glCached'], 'noLeak': p1['noCanvasLeak']},
                )
                ok(
                    len(p1['lNull']) == 2
                    and p1['lNull'][0].startswith('Graphics: ')
                    and ' · WebGL renderer ' in p1['lNull'][0]
                    and p1['lNull'][1] == 'Skia renderer: not reported (needs the desktop app)',
                    'Part 1: gmcLines(null) emits Graphics + desktop-app Skia hint',
                    p1['lNull'],
                )
                ok(
                    len(p1['lFull']) == 5
                    and 'GraphiteDawnMetal (Graphite)' in p1['lFull'][1]
                    and 'Graphite switched off at start (View > Graphics Renderer: older)' in p1['lFull'][1]
                    and p1['lFull'][2] == 'GPU features: skia_graphite enabled · webgl2 enabled'
                    and 'Start switches: ANGLE metal · card built-in (low power)' in p1['lFull'][3]
                    and 'disable-features SkiaGraphite' in p1['lFull'][3]
                    and 'enable-features TestFeat' in p1['lFull'][3]
                    and 'saved {"mode":"older"}' in p1['lFull'][3]
                    and 'auxAttributes.skiaBackendType=GraphiteDawnMetal' in p1['lFull'][4]
                    and 'gpuDevice.0.vendorId' not in p1['lFull'][4],
                    'Part 1: gmcLines(gi) formats Graphite, sorted features, switches, and filtered GPU details',
                    p1['lFull'],
                )
                ok(
                    any('not reported by this Chromium' in s for s in p1['lTimeout'])
                    and any('ANGLE default · card fast (high performance)' in s for s in p1['lTimeout'])
                    and any(s == 'GPU details: no answer within 4 s' for s in p1['lTimeout']),
                    'Part 1: gmcLines(gi) formats timeout and highPerf switch',
                    p1['lTimeout'],
                )
                ok(
                    any('GaneshGL (Ganesh, the older one)' in s for s in p1['lGanesh'])
                    and any('card system choice' in s for s in p1['lGanesh'])
                    and any(s == 'Skia renderer: Graphite feature disabled_off' for s in p1['lErr'])
                    and any(s == 'GPU details: failed: boom' for s in p1['lErr']),
                    'Part 1: gmcLines(gi) handles Ganesh, system-choice card, status graphite fallback, and error',
                    {'ganesh': p1['lGanesh'], 'err': p1['lErr']},
                )
                ok(
                    p1['capCount'] == 14 and 'gpuDevice' not in p1['capDetail'],
                    'Part 1: GPU details excludes gpuDevice* keys and caps at 14 entries',
                    {'capCount': p1['capCount']},
                )

                # ltpSetup() + bmkHead() integration and UI.gmcRep=false
                p1_async = pg1.evaluate(
                    """async () => {
                      const prevRep = AudioLab.run('UI.gmcRep');
                      const prevLine = AudioLab.run('GMC.line');
                      const hasBmk = AudioLab.run('typeof BMK === "object" && typeof bmkHead === "function"');
                      try {
                        AudioLab.run('delete UI.gmcRep');
                        const oOn = await AudioLab.run('ltpSetup()');
                        const iScr = oOn.L.findIndex(l => /^Screen: /.test(l));
                        const iGfx = oOn.L.findIndex(l => /^Graphics: /.test(l));
                        const iSki = oOn.L.findIndex(l => /^Skia renderer: /.test(l));
                        const lineOn = AudioLab.run('GMC.line');

                        let bmkOn = null, bmkOff = null, bmkIdle = null;
                        if (hasBmk) {
                          bmkIdle = AudioLab.run(`(() => {
                            BMK.run = null;
                            return bmkHead('BODY');
                          })()`);
                          bmkOn = AudioLab.run(`(() => {
                            BMK.run = { cur: { size: BMK.SIZES[0][0], pass: BMK.PASSES[0][0], steps: [] }, mach: 'TestMac', o: { std: true } };
                            return bmkHead('BODY').split('\\n');
                          })()`);
                          bmkOff = AudioLab.run(`(() => {
                            UI.gmcRep = false;
                            return bmkHead('BODY').split('\\n');
                          })()`);
                        }

                        AudioLab.run('UI.gmcRep = false');
                        const oOff = await AudioLab.run('ltpSetup()');
                        const offHasGfx = oOff.L.some(l => /^Graphics: |^Skia renderer: /.test(l));

                        return {
                          iScr, iGfx, iSki, lineOn,
                          expectedLine: iGfx >= 0 && iSki >= 0 ? (oOn.L[iGfx] + ' · ' + oOn.L[iSki]) : '',
                          bmkIdle, bmkOn, bmkOff, offHasGfx,
                        };
                      } finally {
                        if (prevRep === undefined) AudioLab.run('delete UI.gmcRep');
                        else AudioLab.run('UI.gmcRep = ' + JSON.stringify(prevRep));
                        AudioLab.run('GMC.line = ' + JSON.stringify(prevLine));
                        if (hasBmk) AudioLab.run('BMK.run = null');
                      }
                    }"""
                )
                ok(
                    p1_async['iGfx'] >= 0
                    and p1_async['iSki'] == p1_async['iGfx'] + 1
                    and (p1_async['iScr'] < 0 or p1_async['iGfx'] == p1_async['iScr'] + 1)
                    and p1_async['lineOn'] == p1_async['expectedLine']
                    and len(p1_async['lineOn']) > 20,
                    'Part 1: ltpSetup() inserts Graphics + Skia lines after Screen: and caches GMC.line',
                    {k: p1_async[k] for k in ('iScr', 'iGfx', 'iSki', 'lineOn')},
                )
                ok(
                    not p1_async['offHasGfx'],
                    'Part 1: UI.gmcRep=false omits Graphics/Skia lines from ltpSetup()',
                    p1_async['offHasGfx'],
                )
                if p1_async['bmkOn'] is not None:
                    ok(
                        p1_async['bmkIdle'] == 'BODY'
                        and len(p1_async['bmkOn']) >= 4
                        and p1_async['bmkOn'][2] == p1_async['lineOn']
                        and p1_async['lineOn'] not in p1_async['bmkOff'],
                        'Part 1: bmkHead() inserts GMC.line at index 2 when active and skips when off or idle',
                        {'line2': p1_async['bmkOn'][2] if len(p1_async['bmkOn']) > 2 else None, 'idle': p1_async['bmkIdle']},
                    )

                # 3. Part 3 — Track header WebGL2 level meters (GMCH)
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.hd()');return !!(s&&s.on&&s.taken>0&&s.draws>0)}catch(e){return false}}",
                    timeout=15000,
                )
                hd1 = J(
                    R1,
                    """(() => {
                      const s = GMC_HOOKS.hd();
                      const hc = document.getElementById('hdrclip');
                      const cv = hc && hc.querySelector(':scope > canvas.gmcHd');
                      const bars = GMCH.bars.map(B => ({
                        gmc: B.b._gmc,
                        cls: B.b.classList.contains('gmcH'),
                        vis: getComputedStyle(B.b).visibility,
                      }));
                      return {
                        s,
                        cvOk: !!(cv && cv === GMCH.cv && cv.getAttribute('aria-hidden') === 'true'
                          && getComputedStyle(cv).pointerEvents === 'none'
                          && cv.width === s.cw && cv.height === s.ch),
                        allTaken: bars.length > 0 && bars.every(x => x.gmc === 1 && x.cls && x.vis === 'hidden'),
                        barCount: bars.length,
                      };
                    })()""",
                )
                ok(
                    hd1['s']['on']
                    and hd1['s']['bars'] > 0
                    and hd1['s']['taken'] == hd1['s']['bars']
                    and hd1['s']['looks'] >= 1
                    and hd1['s']['draws'] >= 1
                    and hd1['s']['fails'] == 0
                    and hd1['s']['err'] == ''
                    and hd1['s']['cw'] > 0
                    and hd1['s']['ch'] > 0,
                    'Part 3: GMCH active on header meters with valid atlas, dimensions, and zero fails',
                    hd1['s'],
                )
                ok(hd1['cvOk'], 'Part 3: canvas.gmcHd mounted inside #hdrclip (aria-hidden, pointer-events:none)', hd1['cvOk'])
                ok(hd1['allTaken'], 'Part 3: every taken header bar has _gmc=1 and .gmcH (visibility:hidden)', hd1['barCount'])

                # Part 3: pr3Hb, pr3HPk, INM.veil hooks + redraw + idle draw stability
                R1(
                    """(() => {
                      const B = GMCH.bars[0];
                      const b = B.b;
                      b.style.removeProperty('mask-image');
                      b.style.removeProperty('box-shadow');
                      mPk(b, -6);
                      window.__gmcHdBefore = GMCH.draws;
                      pr3Hb(b, '72.0%');
                      b._pv = -3;
                      pr3HPk(b._u, '80.0%', b);
                      window.__gmcHdGov1 = b._u._gov;
                      b._pv = 0.2;
                      pr3HPk(b._u, '82.0%', b);
                      window.__gmcHdGov2 = b._u._gov;
                      INM.veil(b, 12);
                    })()"""
                )
                pg1.evaluate(WAIT_FRAME)
                hd_val = J(
                    R1,
                    """(() => {
                      const b = GMCH.bars[0].b;
                      return {
                        gh: b._gh,
                        maskEmpty: !b.style.maskImage,
                        boxShadowEmpty: !b.style.boxShadow,
                        gv: b._gv,
                        gp: b._u && b._u._gp,
                        uCls: !!(b._u && b._u.classList.contains('gmcH') && b._u._gmH === 1),
                        gov1: window.__gmcHdGov1,
                        gov2: window.__gmcHdGov2,
                        drawsBefore: window.__gmcHdBefore,
                        drawsAfter: GMCH.draws,
                      };
                    })()""",
                )
                ok(
                    hd_val['gh'] == '72.0%'
                    and hd_val['maskEmpty']
                    and hd_val['boxShadowEmpty']
                    and hd_val['gv'] == 12
                    and hd_val['gp'] == '82.0%'
                    and hd_val['uCls']
                    and hd_val['gov1'] is False
                    and hd_val['gov2'] is True
                    and hd_val['drawsAfter'] > hd_val['drawsBefore'],
                    'Part 3: pr3Hb/pr3HPk/INM.veil update taken header bar without DOM writes and trigger draw',
                    hd_val,
                )

                # Reset geoT freshness then verify idle draw stability over 6 frames
                R1("GMCH.geoDirty = true")
                pg1.evaluate(WAIT_FRAME)
                hd_idle0 = J(R1, "({d: GMCH.draws, t: performance.now()})")
                pg1.evaluate(WAIT_6_FRAMES)
                hd_idle1 = J(R1, "({d: GMCH.draws, t: performance.now()})")
                hd_dt = hd_idle1['t'] - hd_idle0['t']
                hd_dd = hd_idle1['d'] - hd_idle0['d']
                ok(
                    (hd_dd == 0) if hd_dt < 900 else (hd_dd <= 2),
                    'Part 3: GMCH does not redraw needlessly at rest',
                    {'deltaDraws': hd_dd, 'elapsedMs': round(hd_dt, 1)},
                )

                # Part 3: pinch suspension (#hdrin.uvz)
                R1("document.getElementById('hdrin').classList.add('uvz')")
                pg1.evaluate(WAIT_FRAME)
                hd_uvz = J(
                    R1,
                    """({
                      on: GMCH.on,
                      cvInDom: !!(GMCH.cv && GMCH.cv.isConnected),
                      gmcHLeft: document.querySelectorAll('#hdrin .gmcH').length,
                    })""",
                )
                ok(
                    not hd_uvz['on'] and not hd_uvz['cvInDom'] and hd_uvz['gmcHLeft'] == 0,
                    'Part 3: #hdrin.uvz pinch suspends GMCH and releases header bars',
                    hd_uvz,
                )
                R1("document.getElementById('hdrin').classList.remove('uvz')")
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.hd()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )

                # Part 3: dynamic level-colour design (fd=9 -> hfdCss.dyn) suspends GMCH
                R1("mxsSet('fd', 9)")
                pg1.evaluate(WAIT_FRAME)
                hd_dyn = J(
                    R1,
                    """({
                      dyn: !!hfdCss.dyn,
                      want: gmcHdWant(),
                      on: GMCH.on,
                      gmcHLeft: document.querySelectorAll('#hdrin .gmcH').length,
                    })""",
                )
                ok(
                    hd_dyn['dyn'] and not hd_dyn['want'] and not hd_dyn['on'] and hd_dyn['gmcHLeft'] == 0,
                    'Part 3: dynamic Level colour design (fd=9) suspends GMCH',
                    hd_dyn,
                )
                R1("mxsSet('fd', 1)")
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.hd()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )

                # Part 3: UI.pr3Hm=false suspends GMCH
                R1("UI.pr3Hm = false")
                pg1.evaluate(WAIT_FRAME)
                hd_hm = J(
                    R1,
                    """({
                      want: gmcHdWant(),
                      on: GMCH.on,
                      gmcHLeft: document.querySelectorAll('#hdrin .gmcH').length,
                    })""",
                )
                ok(
                    not hd_hm['want'] and not hd_hm['on'] and hd_hm['gmcHLeft'] == 0,
                    'Part 3: UI.pr3Hm=false suspends GMCH and releases header bars',
                    hd_hm,
                )
                R1("delete UI.pr3Hm")
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.hd()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )

                # Part 3: live kill switch UI.gmcHd=false releases & replays GMCO.hb
                R1(
                    """(() => {
                      const b = GMCH.bars[0].b;
                      window.__gmcHdTestBar = b;
                      pr3Hb(b, '55.0%');
                      UI.gmcHd = false;
                    })()"""
                )
                pg1.evaluate(WAIT_FRAME)
                hd_off = J(
                    R1,
                    """(() => {
                      const b = window.__gmcHdTestBar;
                      return {
                        want: gmcHdWant(),
                        on: GMCH.on,
                        cvInDom: !!(GMCH.cv && GMCH.cv.isConnected),
                        gmcHLeft: document.querySelectorAll('#hdrin .gmcH').length,
                        barGmc: b._gmc,
                        replayedMask: String(b.style.maskImage || ''),
                      };
                    })()""",
                )
                ok(
                    not hd_off['want']
                    and not hd_off['on']
                    and not hd_off['cvInDom']
                    and hd_off['gmcHLeft'] == 0
                    and hd_off['barGmc'] == 0
                    and '55.0%' in hd_off['replayedMask'],
                    'Part 3: UI.gmcHd=false detaches canvas, clears .gmcH, and replays GMCO.hb',
                    hd_off,
                )
                R1("delete UI.gmcHd; delete window.__gmcHdTestBar")
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.hd()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )

                # 4. Part 2 & Part 4 — Mixer WebGL2 meters (GMCM) & strip containment
                open_mixer(pg1, R1)
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.mx()');return !!(s&&s.on&&s.taken>0&&s.draws>0)}catch(e){return false}}",
                    timeout=15000,
                )
                mx1 = J(
                    R1,
                    """(() => {
                      const s = GMC_HOOKS.mx();
                      const w = document.getElementById('mixWin');
                      const ms = w.querySelector('.mxs');
                      const cv = GMCM.cv;
                      const awakeStrips = [...ms.querySelectorAll(':scope > .mx:not(.mxoOff)')];
                      const containOk = awakeStrips.length > 0 && awakeStrips.every(el => {
                        const c = getComputedStyle(el).contain || '';
                        return c.includes('layout') && c.includes('style');
                      });
                      const masterBars = [...ms.querySelectorAll('.mx.master .fm > u')];
                      const masterUntaken = masterBars.length > 0 && masterBars.every(u => !u._gmc && !u.classList.contains('gmcH'));
                      const takenOk = GMCM.bars.length > 0 && GMCM.bars.every(B =>
                        B.u._gmc === 1
                        && B.u.classList.contains('gmcH')
                        && getComputedStyle(B.u).visibility === 'hidden'
                        && !B.u.style.getPropertyValue('mask-image')
                        && !B.u.closest('.mx.master')
                      );
                      return {
                        s,
                        containOk,
                        awakeCount: awakeStrips.length,
                        winCls: w.classList.contains('gmcOn'),
                        cvPlaced: !!(cv && cv.isConnected && cv.classList.contains('gmcMx')
                          && cv.getAttribute('aria-hidden') === 'true'
                          && cv.previousElementSibling === ms
                          && getComputedStyle(cv).pointerEvents === 'none'
                          && cv.width > 0 && cv.height > 0),
                        masterCount: masterBars.length,
                        masterUntaken,
                        takenOk,
                      };
                    })()""",
                )
                ok(
                    mx1['containOk'],
                    'Part 4: awake #mixWin .mxs>.mx strips compute contain: layout style',
                    {'awakeCount': mx1['awakeCount'], 'containOk': mx1['containOk']},
                )
                ok(
                    mx1['s']['on']
                    and mx1['s']['bars'] > 0
                    and mx1['s']['taken'] == mx1['s']['bars']
                    and mx1['s']['looks'] >= 1
                    and mx1['s']['draws'] >= 1
                    and mx1['s']['fails'] == 0
                    and mx1['s']['err'] == '',
                    'Part 2: GMCM active on Mixer meters with valid atlas, draws, and zero fails',
                    mx1['s'],
                )
                ok(
                    mx1['winCls'] and mx1['cvPlaced'],
                    'Part 2: #mixWin.gmcOn set and canvas.gmcMx placed right after .mxs',
                    {'winCls': mx1['winCls'], 'cvPlaced': mx1['cvPlaced']},
                )
                ok(
                    mx1['takenOk'],
                    'Part 2: taken channel bars have _gmc=1, .gmcH, no inline mask-image, none on master',
                    mx1['takenOk'],
                )
                ok(
                    mx1['masterUntaken'],
                    'Part 2: master strip .fm>u bars stay plain DOM elements (not taken by GMCM)',
                    {'masterCount': mx1['masterCount'], 'masterUntaken': mx1['masterUntaken']},
                )

                # Part 2: pr3Bar, pr3Pk, INM.veil hooks + redraw + idle draw stability
                R1(
                    """(() => {
                      const B = GMCM.bars[0];
                      const u = B.u;
                      if (!u._s) {
                        const s2 = u._s = document.createElement('s');
                        s2.style.left = '0';
                        u.parentElement.appendChild(s2);
                        s2.classList.add('gmcH');
                        B.s = s2;
                      }
                      u.style.removeProperty('mask-image');
                      u.style.removeProperty('box-shadow');
                      window.__gmcMxBefore = GMCM.draws;
                      pr3Bar(u, '35.0');
                      pr3Pk(u._s, '72.0%', u);
                      INM.veil(u, 14);
                    })()"""
                )
                pg1.evaluate(WAIT_FRAME)
                mx_val = J(
                    R1,
                    """(() => {
                      const u = GMCM.bars[0].u;
                      return {
                        gc: u._gc,
                        maskEmpty: !u.style.getPropertyValue('mask-image'),
                        boxShadowEmpty: !u.style.boxShadow,
                        gv: u._gv,
                        gb: u._s && u._s._gb,
                        drawsBefore: window.__gmcMxBefore,
                        drawsAfter: GMCM.draws,
                      };
                    })()""",
                )
                ok(
                    mx_val['gc'] == 35
                    and mx_val['maskEmpty']
                    and mx_val['boxShadowEmpty']
                    and mx_val['gv'] == 14
                    and mx_val['gb'] == '72.0%'
                    and mx_val['drawsAfter'] > mx_val['drawsBefore'],
                    'Part 2: pr3Bar/pr3Pk/INM.veil update taken Mixer bar without DOM writes and trigger draw',
                    mx_val,
                )

                # Reset geoT freshness then verify idle draw stability over 6 frames
                R1("GMCM.geoDirty = true")
                pg1.evaluate(WAIT_FRAME)
                mx_idle0 = J(R1, "({d: GMCM.draws, t: performance.now()})")
                pg1.evaluate(WAIT_6_FRAMES)
                mx_idle1 = J(R1, "({d: GMCM.draws, t: performance.now()})")
                mx_dt = mx_idle1['t'] - mx_idle0['t']
                mx_dd = mx_idle1['d'] - mx_idle0['d']
                ok(
                    (mx_dd == 0) if mx_dt < 1800 else (mx_dd <= 2),
                    'Part 2: GMCM does not redraw needlessly at rest',
                    {'deltaDraws': mx_dd, 'elapsedMs': round(mx_dt, 1)},
                )

                # Unit checks for gmcRgba, gmcChain, gmcLook, gmcHTy, and geoDirty wrappers
                helpers = J(
                    R1,
                    """(() => {
                      const c1 = gmcRgba('rgb(255, 128, 0)');
                      const c2 = gmcRgba('rgba(10, 20, 30, 0.5)');
                      const c3 = gmcRgba('invalid');

                      // gmcChain test on detached-free temporary host inside body
                      const host = document.createElement('div');
                      const mid = document.createElement('div');
                      const leaf = document.createElement('div');
                      mid.style.opacity = '0.5';
                      host.appendChild(mid);
                      mid.appendChild(leaf);
                      document.body.appendChild(host);
                      const chOp = gmcChain(leaf, host, new Map());
                      mid.style.filter = 'blur(2px)';
                      const chFilt = gmcChain(leaf, host, new Map());
                      mid.style.filter = '';
                      mid.style.transform = 'scale(1.1)';
                      const chTr = gmcChain(leaf, host, new Map());
                      mid.style.transform = '';
                      mid.style.mixBlendMode = 'screen';
                      const chBlend = gmcChain(leaf, host, new Map());
                      host.remove();

                      // gmcLook accepts plain bar and rejects mix-blend-mode:multiply via class rule
                      const u = GMCM.bars[0].u;
                      const lkOk = gmcLook(u);
                      const badSt = document.createElement('style');
                      badSt.textContent = '.gmcProbeBad{mix-blend-mode:multiply}';
                      document.head.appendChild(badSt);
                      const probe = document.createElement('div');
                      probe.className = 'gmcProbeBad';
                      document.body.appendChild(probe);
                      const lkBad = gmcLook(probe);
                      probe.remove();
                      badSt.remove();

                      // gmcHTy parses top + translate3d Y
                      const th = document.createElement('div');
                      th.style.top = '10px';
                      th.style.transform = 'translate3d(0px, -120.5px, 0px)';
                      const ty = gmcHTy(th);

                      // Geometry invalidation wrappers
                      GMCM.geoDirty = false; mxFit(); const dMxFit = GMCM.geoDirty;
                      GMCM.geoDirty = false; mxsFit(); const dMxsFit = GMCM.geoDirty;
                      GMCM.geoDirty = false; renderMixer(); const dRenderMx = GMCM.geoDirty;
                      GMCH.geoDirty = false; renderHeaders(); const dRenderHd = GMCH.geoDirty;

                      return {
                        c1, c2, c3,
                        chOp, chFilt, chTr, chBlend,
                        lkOk: !!(lkOk && typeof lkOk.css === 'string' && typeof lkOk.kids === 'string'),
                        lkBad,
                        ty,
                        dMxFit, dMxsFit, dRenderMx, dRenderHd,
                      };
                    })()""",
                )
                ok(
                    abs(helpers['c1'][0] - 1.0) < 1e-6
                    and abs(helpers['c1'][1] - 128 / 255) < 1e-6
                    and helpers['c1'][2] == 0
                    and helpers['c1'][3] == 1
                    and abs(helpers['c2'][3] - 0.5) < 1e-6
                    and helpers['c3'] == [1, 1, 1, 1],
                    'Part 2: gmcRgba() parses rgb/rgba and falls back to white',
                    {'c1': helpers['c1'], 'c2': helpers['c2'], 'c3': helpers['c3']},
                )
                ok(
                    abs(helpers['chOp'] - 0.5) < 1e-3
                    and helpers['chFilt'] == -1
                    and helpers['chTr'] == -1
                    and helpers['chBlend'] == -1,
                    'Part 2/3: gmcChain() multiplies opacity and rejects filter/transform/blend ancestors',
                    {k: helpers[k] for k in ('chOp', 'chFilt', 'chTr', 'chBlend')},
                )
                ok(
                    helpers['lkOk'] and helpers['lkBad'] is None and abs(helpers['ty'] - (-110.5)) < 1e-6,
                    'Part 2/3: gmcLook() rejects mix-blend-mode and gmcHTy() combines top + translate3d Y',
                    {'lkOk': helpers['lkOk'], 'lkBad': helpers['lkBad'], 'ty': helpers['ty']},
                )
                ok(
                    helpers['dMxFit'] and helpers['dMxsFit'] and helpers['dRenderMx'] and helpers['dRenderHd'],
                    'Part 2/3: mxFit/mxsFit/renderMixer/renderHeaders mark geoDirty=true',
                    {k: helpers[k] for k in ('dMxFit', 'dMxsFit', 'dRenderMx', 'dRenderHd')},
                )

                # Part 2: UI.pr3Mk=false suspends GMCM
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.mx()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )
                R1("UI.pr3Mk = false")
                pg1.evaluate(WAIT_FRAME)
                mx_mk = J(
                    R1,
                    """({
                      want: gmcMxWant(),
                      on: GMCM.on,
                      winCls: document.getElementById('mixWin').classList.contains('gmcOn'),
                      cvInDom: !!(GMCM.cv && GMCM.cv.isConnected),
                      gmcHLeft: document.querySelectorAll('#mixWin .gmcH').length,
                    })""",
                )
                ok(
                    not mx_mk['want'] and not mx_mk['on'] and not mx_mk['winCls']
                    and not mx_mk['cvInDom'] and mx_mk['gmcHLeft'] == 0,
                    'Part 2: UI.pr3Mk=false turns GMCM off and restores Mixer bars',
                    mx_mk,
                )
                R1("delete UI.pr3Mk")
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.mx()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )

                # Part 2: live kill switch UI.gmcMx=false turns GMCM off cleanly
                R1("UI.gmcMx = false")
                pg1.evaluate(WAIT_FRAME)
                mx_off = J(
                    R1,
                    """({
                      want: gmcMxWant(),
                      on: GMCM.on,
                      winCls: document.getElementById('mixWin').classList.contains('gmcOn'),
                      cvInDom: !!(GMCM.cv && GMCM.cv.isConnected),
                      gmcHLeft: document.querySelectorAll('#mixWin .gmcH').length,
                    })""",
                )
                ok(
                    not mx_off['want'] and not mx_off['on'] and not mx_off['winCls']
                    and not mx_off['cvInDom'] and mx_off['gmcHLeft'] == 0,
                    'Part 2: UI.gmcMx=false turns GMCM off, detaches canvas, and restores Mixer bars',
                    mx_off,
                )
                R1("delete UI.gmcMx")
                pg1.wait_for_function(
                    "()=>{try{const s=AudioLab.run('GMC_HOOKS.mx()');return !!(s&&s.on&&s.taken>0)}catch(e){return false}}",
                    timeout=10000,
                )

                # Part 2: hiding #mixWin shuts GMCM off
                R1("document.getElementById('mixWin').hidden = true")
                pg1.evaluate(WAIT_FRAME)
                mx_closed = J(
                    R1,
                    """({
                      on: GMCM.on,
                      cvInDom: !!(GMCM.cv && GMCM.cv.isConnected),
                      gmcHLeft: document.querySelectorAll('#mixWin .gmcH').length,
                    })""",
                )
                ok(
                    not mx_closed['on'] and not mx_closed['cvInDom'] and mx_closed['gmcHLeft'] == 0,
                    'Part 2: closing #mixWin shuts GMCM off and detaches canvas.gmcMx',
                    mx_closed,
                )

                ok(len(logs1) == 0, 'Run 1: zero console/page errors', logs1[:4])
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Boot with all 4 GMC kill switches OFF
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(
                b,
                root,
                [
                    make_ui_init(
                        'gmc2',
                        {
                            'gmcRep': False,
                            'gmcMx': False,
                            'gmcHd': False,
                            'gmcCt': False,
                        },
                    )
                ],
            )
            try:
                ensure_tracks(pg2, R2, 8)
                open_mixer(pg2, R2)
                pg2.evaluate(WAIT_6_FRAMES)

                off_state = J(
                    R2,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const awake = [...w.querySelectorAll('.mxs > .mx:not(.mxoOff)')];
                      const anyContain = awake.some(el => {
                        const c = getComputedStyle(el).contain || '';
                        return c.includes('layout') && c.includes('style');
                      });
                      return {
                        gmcCtEl: !!document.getElementById('gmcCt'),
                        awakeCount: awake.length,
                        anyContain,
                        wantMx: gmcMxWant(),
                        wantHd: gmcHdWant(),
                        mx: GMC_HOOKS.mx(),
                        hd: GMC_HOOKS.hd(),
                        gmcCanvases: document.querySelectorAll('canvas.gmcMx, canvas.gmcHd').length,
                        gmcHAll: document.querySelectorAll('.gmcH').length,
                      };
                    })()""",
                )
                rep_off = pg2.evaluate(
                    """async () => {
                      const o = await AudioLab.run('ltpSetup()');
                      return o.L.some(l => /^Graphics: |^Skia renderer: /.test(l));
                    }"""
                )
                ok(
                    not off_state['gmcCtEl'] and off_state['awakeCount'] > 0 and not off_state['anyContain'],
                    'Run 2: UI.gmcCt=false omits #gmcCt and leaves awake Mixer strips uncontained',
                    {k: off_state[k] for k in ('gmcCtEl', 'awakeCount', 'anyContain')},
                )
                ok(
                    not rep_off,
                    'Run 2: UI.gmcRep=false omits Graphics/Skia lines from ltpSetup()',
                    rep_off,
                )
                ok(
                    not off_state['wantMx']
                    and not off_state['wantHd']
                    and not off_state['mx']['on']
                    and not off_state['hd']['on']
                    and off_state['mx']['draws'] == 0
                    and off_state['hd']['draws'] == 0
                    and off_state['gmcCanvases'] == 0
                    and off_state['gmcHAll'] == 0,
                    'Run 2: UI.gmcMx=false and UI.gmcHd=false keep WebGL2 canvases off with zero draws',
                    off_state,
                )
                ok(len(logs2) == 0, 'Run 2: zero console/page errors', logs2[:4])
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
