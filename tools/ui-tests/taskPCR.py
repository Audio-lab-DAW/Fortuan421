#!/usr/bin/env python3
# for: task GEM-44
# target: task PCR (12 Dec 2026, v1.240: 3D sunk dials and Proxima Centauri 3D cockpit)
"""Task PCR (PCR 1 sunk dial screens; PCR 2 Proxima Centauri 3D cockpit, lighting, hover tag, compact layout & detail gates):
   - PCR 1 (every .kn dial is a round screen sunk into its panel):
     * LSP_HOOKS.map() registers ['.kn>svg', -2.5] (sunk relief so the light engine lights the far wall).
     * On live device knobs (Acid / Proxima Centauri panel .kn>svg): default dark mode applies
       box-sizing: content-box, padding: 2px, border-radius: 50%, radial-gradient background,
       multi-layer outer + inset box-shadow, and .kb stroke #2b2f3b.
     * Off switch body.pcrDialOff removes the sunk dial screen (background-image none, box-shadow none,
       border-radius 0px, padding 0px, .kb stroke reverts to #3a3b44) and removing it restores the screen.
     * Lightest mode (pmSetStop(0) -> body.fxmin) disables the sunk dial screen; restoring the stop restores it.
   - PCR 2 layout & geometry:
     * Docked ACX cockpit (#fxin .acxd .acxL .as4ck) uses aspect-ratio 640 / 232 and mounts in compact mode
       (compact === 1, 4 canvases, 15 zones = 14 live zones + beams layer, .as-tag hidden with aria-hidden="true").
     * Standalone .as4cd .as4ck CSS uses 640 / 300 and #devWin .as4cd .as4ck uses 900 / 420.
     * Standalone asCockpit at 640x300 runs compact (compact === 1); at 900x420 runs full (compact === 0);
       WCAG contrast() passes words >= 4.5 and sections >= 3.0.
   - PCR 2 3D layers & self-reacting light (deterministic 640x300 cockpit, dpr=1, reduced=false, auto=false):
     * Layer 0 (cv[0]): still 3D scene has non-uniform pixels across hull ribs, landing-pad deck, pedestal,
       floating emitter plate, glass dome, and all three sunk bay wells.
     * Layer 1 (cv[1]): 3D crystals, sunk dials, domed mode caps, Abduct cap, and 3D Element 115 fuel rod;
       raising e115 from 50% to 140% (critical) visibly changes pixels inside the reactor dome.
     * Layer 2 (cv[2], asBeams light layer): transparent when silent; active voice lights the reactor floor pool
       in blue (B > R at e115=50%), crystal faces, bay rims, beams, and focal star flare above g.fp;
       raising e115 to 140% shifts the reactor pool to warm amber (R > B).
     * Layer 3 (cv[3], asZones): active voice with charge & abduction lights reactor plasma threads,
       double-stroke hologram, and abduction cone rings/dust; abd=0 clears the cone zone.
   - PCR 2 detail gates (extras rest in AS_PCR_FX=false, Lightest fxmin, Live mode lvmL/lvm3, and lod >= 1):
     * Focal star flare above g.fp disappears and 20 Hz spark/plasma-thread redraws stop (0 draws over 5 time steps)
       under each of: window.AS_PCR_FX=false, body.fxmin (Lightest), lvmSetMode('live') (Live mode), and ck.setLod(1).
     * Hologram glow alpha is strictly higher at full detail (asLo=0) than low detail (asLo=1); abduction cone dust
       changes cone pixels between AS_PCR_FX=true and false.
     * Live docked cockpit (AS4_HOOKS.feed + AS4_HOOKS.tick) moves on active reports and draws 0 frames once
       reports stop (idle > 600 ms).
   - PCR 2 hover lighting, .as-tag value tag, cursors, drag update & dismiss:
     * Hovering Charge crystal sets cursor ns-resize, shows 1-line .as-tag ("Charge  ..."), and updates cv[1] pixels.
     * Hovering reactor dome sets cursor move, shows 2-line .as-tag ("Half-life  ...\nCharge  ..."), and lights dome rim.
     * Hovering top-edge Level knob flips .as-tag below the knob (translate(-50%, 0)) and clamps left <= W - 34.
     * Hovering Mode 0 button sets cursor pointer, highlights the domed cap on cv[1], and keeps .as-tag hidden.
     * Dragging Charge crystal upward updates the value AND .as-tag text live; pointerup hides .as-tag and clears hover.
     * pointerleave clears cursor and hides .as-tag; touch pointermove ignores hover; window.AS_PCR_TAG=false suppresses tag.
   - Boot off-switches (fresh context with localStorage UI.pcrDial=false & UI.pcrFx=false),
     90% interface scale (UI.scale=90, applyScale()), Light theme ('chart'), clean restore, and zero errors.
   python3 tools/ui-tests/taskPCR.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if '/* task PCR 1 dials >>> */' not in SRC or '/* task PCR 2 applied */' not in SRC:
    print('task PCR is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('pcri')) {
    sessionStorage.setItem('pcri', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false
    }));
  }
})();"""
INIT_OFF = r"""(() => {
  if (!sessionStorage.getItem('pcri_off')) {
    sessionStorage.setItem('pcri_off', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false,
      pcrDial: false,
      pcrFx: false
    }));
  }
})();"""
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
STUB = """const PCRAPI={live(){},cmd(){return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=PCRAPI;NBE.on=true;NBE.ready=true;"""
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def make_rep(k, voices=1):
    w = [round(math.sin(2 * math.pi * i / 48 + k * 0.25) * 0.75, 4) for i in range(48)]
    return [1, voices, 0.01, 0.0, 500, 1500, 0.85, 0.75, 0.75, 2, 3, 0.85, -1, -1] + w


def boot(p, init_js=INIT):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and '404' not in m.text
            and 'native' not in m.text.lower()
            and '421Thalamus' not in m.text
        ):
            logs.append(m.text)

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('PAGEERROR: ' + str(e)))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC)
            if rq.request.url.endswith('.html')
            else rq.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(init_js)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1500)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}"
    )
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


with sync_playwright() as p:
    b, ctx, pg, logs, R = boot(p, INIT)

    # Save baseline state for clean restoration at the end
    BASE = J(R, """({
      pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
      liteMan: !!UI.liteMan,
      scale: UI.scale ?? 100,
      theme: UI.theme || null,
      as4View: UI.as4View || null,
      acxTab: UI.acxTab || null,
      ivtRad: UI.ivtRad
    })""")

    pg.evaluate(
        'r => AudioLab.build(r)',
        {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]},
    )
    pg.wait_for_timeout(400)
    R("if(typeof lvmSetMode==='function')lvmSetMode('off');if(typeof pmSetStop==='function')pmSetStop(3);document.body.classList.remove('pcrDialOff');delete window.AS_PCR_FX;delete window.AS_PCR_TAG;renderFx()")
    pg.evaluate(WAIT_FRAME)

    # =========================================================================
    # 1. PCR 1: sunk dial screens (.kn>svg) & off switches
    # =========================================================================
    lsp_dial = J(R, """(()=>{
      const m = window.LSP_HOOKS && LSP_HOOKS.map ? LSP_HOOKS.map() : [];
      const hit = m.find(x => x[0] === '.kn>svg');
      return { hasHooks: !!window.LSP_HOOKS, entry: hit || null };
    })()""")
    ok(
        lsp_dial['hasHooks'] and lsp_dial['entry'] == ['.kn>svg', -2.5],
        'PCR 1: LSP_MAP registers [.kn>svg, -2.5] sunk relief',
        lsp_dial,
    )

    dial_def = J(R, """(()=>{
      const svg = document.querySelector('#fxin .kn>svg');
      if (!svg) return null;
      const cs = getComputedStyle(svg);
      const kb = svg.querySelector('.kb');
      const ks = kb ? getComputedStyle(kb) : null;
      return {
        boxSizing: cs.boxSizing,
        padding: cs.paddingTop,
        radius: cs.borderRadius,
        bgImg: cs.backgroundImage,
        shadow: cs.boxShadow,
        kbStroke: ks ? ks.stroke : null,
        pcrDialOff: document.body.classList.contains('pcrDialOff'),
        fxmin: document.body.classList.contains('fxmin')
      };
    })()""")
    ok(
        dial_def
        and not dial_def['pcrDialOff']
        and not dial_def['fxmin']
        and dial_def['boxSizing'] == 'content-box'
        and dial_def['padding'] == '2px'
        and dial_def['radius'] == '50%'
        and 'radial-gradient' in dial_def['bgImg']
        and 'inset' in dial_def['shadow']
        and dial_def['kbStroke'] == 'rgb(43, 47, 59)',
        'PCR 1: default .kn>svg renders as round sunk screen with radial gradient, inset shadows and #2b2f3b track',
        dial_def,
    )

    dial_off = J(R, """(()=>{
      document.body.classList.add('pcrDialOff');
      const svg = document.querySelector('#fxin .kn>svg');
      const cs = getComputedStyle(svg);
      const kb = svg.querySelector('.kb');
      const off = {
        bgImg: cs.backgroundImage,
        shadow: cs.boxShadow,
        radius: cs.borderRadius,
        padding: cs.paddingTop,
        kbStroke: kb ? getComputedStyle(kb).stroke : null
      };
      document.body.classList.remove('pcrDialOff');
      const cs2 = getComputedStyle(svg);
      return { off, restoredBg: cs2.backgroundImage, restoredKb: kb ? getComputedStyle(kb).stroke : null };
    })()""")
    ok(
        dial_off['off']['bgImg'] == 'none'
        and dial_off['off']['shadow'] == 'none'
        and dial_off['off']['radius'] == '0px'
        and dial_off['off']['padding'] == '0px'
        and dial_off['off']['kbStroke'] == 'rgb(58, 59, 68)'
        and 'radial-gradient' in dial_off['restoredBg']
        and dial_off['restoredKb'] == 'rgb(43, 47, 59)',
        'PCR 1: body.pcrDialOff disables sunk dial screen and reverts .kb to #3a3b44, removing restores it',
        dial_off,
    )

    dial_min = J(R, """(()=>{
      pmSetStop(0);
      const svg = document.querySelector('#fxin .kn>svg');
      const cs = getComputedStyle(svg);
      const kb = svg.querySelector('.kb');
      const min = {
        fxmin: document.body.classList.contains('fxmin'),
        bgImg: cs.backgroundImage,
        shadow: cs.boxShadow,
        kbStroke: kb ? getComputedStyle(kb).stroke : null
      };
      pmSetStop(3);
      const cs2 = getComputedStyle(svg);
      return { min, fxminAfter: document.body.classList.contains('fxmin'), restoredBg: cs2.backgroundImage };
    })()""")
    ok(
        dial_min['min']['fxmin']
        and dial_min['min']['bgImg'] == 'none'
        and dial_min['min']['shadow'] == 'none'
        and dial_min['min']['kbStroke'] == 'rgb(58, 59, 68)'
        and not dial_min['fxminAfter']
        and 'radial-gradient' in dial_min['restoredBg'],
        'PCR 1: Lightest mode (body.fxmin) turns off sunk dial screen and leaving Lightest restores it',
        dial_min,
    )

    # =========================================================================
    # 2. PCR 2: Proxima Centauri compact/full layout, aspect ratios & DOM
    # =========================================================================
    R(STUB + "delete UI.as4View;runCommand('inst.acen.add');renderFx()")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(300)

    ck_live = J(R, """(()=>{
      const h = fxin.querySelector('.acxd .acxL .as4ck');
      const ck = window.AS4_HOOKS && AS4_HOOKS.ck ? AS4_HOOKS.ck() : null;
      if (!h || !ck) return null;
      const r = h.getBoundingClientRect();
      const cs = getComputedStyle(h);
      const tag = h.querySelector('.as-tag');
      const cvs = h.querySelectorAll('canvas');
      const acxDial = fxin.querySelector('.acxd .acxK .kn>svg');
      return {
        ar: cs.aspectRatio,
        w: r.width,
        h: r.height,
        ratio: r.height > 0 ? +(r.width / r.height).toFixed(3) : 0,
        stats: ck.stats(),
        contrast: ck.contrast(),
        cvCount: cvs.length,
        hasTag: !!tag,
        tagAria: tag ? tag.getAttribute('aria-hidden') : null,
        tagDisp: tag ? getComputedStyle(tag).display : null,
        acxDialBg: acxDial ? getComputedStyle(acxDial).backgroundImage : null
      };
    })()""")
    ok(
        ck_live
        and ck_live['cvCount'] == 4
        and ck_live['hasTag']
        and ck_live['tagAria'] == 'true'
        and ck_live['tagDisp'] == 'none'
        and ck_live['stats']['compact'] == 1
        and ck_live['stats']['zones'] == 15
        and '640' in ck_live['ar'] and '232' in ck_live['ar']
        and abs(ck_live['ratio'] - (640 / 232)) < 0.15
        and ck_live['acxDialBg'] and 'radial-gradient' in ck_live['acxDialBg'],
        'PCR 2: docked ACX cockpit mounts at 640/232 compact aspect ratio with 4 canvases, 15 zones, hidden .as-tag and sunk ACX dials',
        ck_live,
    )
    ok(
        ck_live
        and ck_live['contrast']['words'] >= 4.5
        and ck_live['contrast']['sections'] >= 3.0
        and ck_live['contrast']['fontPx'] > 0,
        'PCR 2: cockpit label contrast meets WCAG AA (words >= 4.5, sections >= 3.0)',
        ck_live and ck_live['contrast'],
    )

    css_ar = J(R, """(()=>{
      const txt = [...document.querySelectorAll('style')].map(s => s.textContent).join('\\n');
      return {
        acx640: txt.includes('aspect-ratio:640/232'),
        cock640: txt.includes('aspect-ratio:640/300'),
        pop900: txt.includes('aspect-ratio:900/420'),
        tagCss: txt.includes('.as-cock .as-tag{')
      };
    })()""")
    ok(
        all(css_ar.values()),
        'PCR 2: stylesheet carries 640/232 docked, 640/300 compact, 900/420 popped aspect ratios and .as-tag styling',
        css_ar,
    )

    # Full-width (900x420) vs compact (640x300) layout switch
    modes_sz = J(R, """(()=>{
      const h = document.createElement('div');
      h.style.cssText = 'position:fixed;left:8px;top:8px;width:900px;height:420px;z-index:99999';
      document.body.appendChild(h);
      const ck = asCockpit(h, {}, {}, { width: 900, height: 420, dpr: 1, reduced: false, auto: false });
      const s900 = ck.stats();
      ck.resize(640, 300);
      const s640 = ck.stats();
      ck.destroy();
      h.remove();
      return { s900, s640 };
    })()""")
    ok(
        modes_sz['s900']['compact'] == 0 and modes_sz['s900']['width'] == 900 and modes_sz['s900']['height'] == 420
        and modes_sz['s640']['compact'] == 1 and modes_sz['s640']['width'] == 640 and modes_sz['s640']['height'] == 300,
        'PCR 2: asCockpit switches cleanly between full (900x420, compact=0) and compact (640x300, compact=1)',
        modes_sz,
    )

    # =========================================================================
    # 3. PCR 2: 3D layers & self-reacting light (deterministic 640x300 cockpit)
    # =========================================================================
    R("""(()=>{
      if (window._pcrHost) { try { window._pcrCk.destroy(); } catch(e) {} window._pcrHost.remove(); }
      const h = document.createElement('div');
      h.id = 'pcrTestHost';
      h.style.cssText = 'position:fixed;left:20px;top:20px;width:640px;height:300px;z-index:99999;background:#05060a';
      document.body.appendChild(h);
      const wave = new Float32Array(256);
      for (let i = 0; i < 256; i++) wave[i] = Math.sin(i / 256 * Math.PI * 2);
      const flags = new Uint8Array(8); flags[0] = 1; flags[1] = 1;
      const amp = new Float32Array([0, 0, 0]);
      window._pcrS = { mode: 'Pulse', charge: 1, half: 100, stab: 100, e115: 50, fus: 0, abwob: 60, abdir: 'Up', level: -6, a1: 0, a2: 0, a3: 0 };
      window._pcrR = { wave, flags, amp, nf: 2, ferr: 0.01, abd: 0, f1: 500, f2: 1500, voices: 0, env: 0, benv: 0.8 };
      window._pcrReads = [];
      window._pcrHost = h;
      window._pcrCk = asCockpit(h, window._pcrS, window._pcrR, {
        width: 640, height: 300, dpr: 1, reduced: false, auto: false,
        readout: x => window._pcrReads.push(x)
      });
      window._pcrSum = (ci, x, y, w, h2) => {
        const cv = window._pcrHost.querySelectorAll('canvas')[ci];
        const d = cv.getContext('2d').getImageData(x, y, w, h2).data;
        let a = 0, r = 0, g = 0, bl = 0, nonz = 0;
        for (let i = 0; i < d.length; i += 4) {
          r += d[i]; g += d[i+1]; bl += d[i+2]; a += d[i+3];
          if (d[i+3] > 0) nonz++;
        }
        return { a, r, g, b: bl, nonz };
      };
      window._pcrHash = (ci, x, y, w, h2) => {
        const cv = window._pcrHost.querySelectorAll('canvas')[ci];
        const d = cv.getContext('2d').getImageData(x, y, w, h2).data;
        let hsh = 2166136261 >>> 0;
        for (let i = 0; i < d.length; i++) hsh = Math.imul(hsh ^ d[i], 16777619) >>> 0;
        return hsh;
      };
      window._pcrCk.draw(0.1);
    })()""")

    l0_l1 = J(R, """(()=>{
      const hull = _pcrSum(0, 80, 10, 120, 40);
      const deck = _pcrSum(0, 180, 160, 100, 50);
      const ped  = _pcrSum(0, 276, 155, 88, 25);
      const bay0 = _pcrSum(0, 36, 146, 60, 60);
      const dome = _pcrSum(0, 284, 124, 72, 42);
      const cry0 = _pcrSum(1, 200, 150, 36, 56);
      const kn0  = _pcrSum(1, 588, 10, 32, 32);
      const md0  = _pcrSum(1, 12, 5, 30, 30);
      const domeBefore = _pcrHash(1, 284, 122, 72, 46);
      _pcrS.e115 = 140;
      _pcrCk.changed('e115');
      _pcrCk.draw(0.2);
      const domeCrit = _pcrHash(1, 284, 122, 72, 46);
      _pcrS.e115 = 50;
      _pcrCk.changed('e115');
      _pcrCk.draw(0.25);
      const domeRest = _pcrHash(1, 284, 122, 72, 46);
      const silentL2 = _pcrSum(2, 0, 0, 640, 300);
      return { hull: hull.b, deck: deck.b, ped: ped.b, bay0: bay0.b, dome: dome.b,
               cry0: cry0.nonz, kn0: kn0.nonz, md0: md0.nonz,
               domeChanged: domeBefore !== domeCrit, domeRestored: domeBefore === domeRest,
               silentL2Alpha: silentL2.a };
    })()""")
    ok(
        l0_l1['hull'] > 0 and l0_l1['deck'] > 0 and l0_l1['ped'] > 0
        and l0_l1['bay0'] > 0 and l0_l1['dome'] > 0
        and l0_l1['cry0'] > 200 and l0_l1['kn0'] > 200 and l0_l1['md0'] > 200
        and l0_l1['domeChanged'] and l0_l1['domeRestored']
        and l0_l1['silentL2Alpha'] == 0,
        'PCR 2: 3D still scene (cv[0]), 3D controls + critical fuel rod (cv[1]) draw cleanly and cv[2] stays clear when silent',
        l0_l1,
    )

    # Layer 2 reactor light colour shift (blue -> amber at critical e115 > 100%) + focal star flare
    l2_light = J(R, """(()=>{
      _pcrR.voices = 1; _pcrR.env = 0.9; _pcrR.amp.set([0.9, 0.85, 0.85]); _pcrR.ferr = 0.01; _pcrR.abd = 0;
      _pcrS.e115 = 50; _pcrS.stab = 100; _pcrCk.changed('e115'); _pcrCk.changed('stab');
      _pcrCk.draw(1.0);
      const poolBlue = _pcrSum(2, 245, 154, 40, 22);
      const flareOn  = _pcrSum(2, 315, 8, 10, 20);
      const bayRim   = _pcrSum(2, 88, 158, 14, 34);
      _pcrS.e115 = 140; _pcrCk.changed('e115');
      _pcrCk.draw(1.1);
      const poolAmb  = _pcrSum(2, 245, 154, 40, 22);
      _pcrS.e115 = 50; _pcrCk.changed('e115');
      _pcrCk.draw(1.15);
      return { poolBlue, poolAmb, flareOn: flareOn.a, bayRim: bayRim.a };
    })()""")
    ok(
        l2_light['poolBlue']['a'] > 500
        and l2_light['poolBlue']['b'] > l2_light['poolBlue']['r']
        and l2_light['poolAmb']['a'] > 500
        and l2_light['poolAmb']['r'] > l2_light['poolAmb']['b']
        and l2_light['flareOn'] > 500
        and l2_light['bayRim'] > 50,
        'PCR 2: light layer lights deck pool (blue at 50% -> amber at 140% critical), bay rims and focal star above g.fp',
        l2_light,
    )

    # Layer 3 zones: hologram, reactor plasma threads, abduction cone on/off + dust
    l3_zones = J(R, """(()=>{
      _pcrR.voices = 1; _pcrR.env = 0.9; _pcrR.amp.set([0.9, 0.85, 0.85]); _pcrR.ferr = 0.01;
      _pcrS.charge = 8; _pcrS.e115 = 50; _pcrCk.changed('charge'); _pcrCk.changed('e115');
      _pcrR.abd = 0.85;
      _pcrCk.draw(2.0);
      const holoHi = _pcrSum(3, 234, 2, 172, 64);
      const coneOn = _pcrSum(3, 485, 2, 74, 70);
      const coneHashHi = _pcrHash(3, 485, 2, 74, 70);
      const reacOn = _pcrSum(3, 284, 124, 72, 44);
      // Toggle AS_PCR_FX=false at identical t=2.0 (force redraw via changed)
      window.AS_PCR_FX = false;
      _pcrCk.changed('charge');
      _pcrCk.draw(2.0);
      const holoLo = _pcrSum(3, 234, 2, 172, 64);
      const coneHashLo = _pcrHash(3, 485, 2, 74, 70);
      delete window.AS_PCR_FX;
      _pcrR.abd = 0;
      _pcrCk.changed('charge');
      _pcrCk.draw(2.1);
      const coneOff = _pcrSum(3, 485, 2, 74, 70);
      return {
        holoHiA: holoHi.a, holoLoA: holoLo.a,
        reacOnA: reacOn.a,
        coneOnA: coneOn.a, coneOffA: coneOff.a,
        coneDustDiff: coneHashHi !== coneHashLo
      };
    })()""")
    ok(
        l3_zones['reacOnA'] > 500
        and l3_zones['holoHiA'] > l3_zones['holoLoA'] > 200
        and l3_zones['coneOnA'] > 500
        and l3_zones['coneOffA'] == 0
        and l3_zones['coneDustDiff'],
        'PCR 2: live zones draw reactor, double-stroke hologram (brighter at full detail), and abduction cone with dust (clears at abd=0)',
        l3_zones,
    )

    # =========================================================================
    # 4. PCR 2: extras rest under AS_PCR_FX=false, Lightest (fxmin), Live mode (lvmL/lvm3), and lod=1
    # =========================================================================
    gates = J(R, """(()=>{
      // Set e115=0 so ivtRadSig returns '' and only PCR sparks + plasma threads tick at 20 Hz;
      // amp[1]=0 and abd=0 and fus=0 so Lattice twinkle, cone and fusion don't tick.
      const prevIvt = UI.ivtRad;
      UI.ivtRad = false;
      _pcrS.e115 = 0; _pcrS.stab = 10; _pcrS.fus = 0;
      _pcrR.voices = 1; _pcrR.env = 0.95; _pcrR.amp.set([0.9, 0, 0.85]); _pcrR.ferr = 0.01; _pcrR.abd = 0;
      _pcrCk.changed('e115'); _pcrCk.changed('stab'); _pcrCk.changed('fus');

      function probe(setup, cleanup) {
        setup();
        _pcrCk.changed('stab'); // force redraw on first frame
        _pcrCk.draw(10.0);
        const flareA = _pcrSum(2, 315, 8, 10, 20).a;
        const d0 = _pcrCk.stats().draws;
        for (let i = 1; i <= 5; i++) _pcrCk.draw(10.0 + i * 0.06);
        const delta = _pcrCk.stats().draws - d0;
        cleanup();
        return { flareA, delta };
      }

      const full = probe(() => {}, () => {});
      const fxOff = probe(() => { window.AS_PCR_FX = false; }, () => { delete window.AS_PCR_FX; });
      const lightest = probe(() => { document.body.classList.add('fxmin'); }, () => { document.body.classList.remove('fxmin'); });
      const liveMode = probe(() => { lvmSetMode('live'); }, () => { lvmSetMode('off'); });
      const lod1 = probe(() => { _pcrCk.setLod(1); }, () => { _pcrCk.setLod(0); });
      const restored = probe(() => {}, () => {});

      UI.ivtRad = prevIvt;
      _pcrS.e115 = 50; _pcrS.stab = 100; _pcrCk.changed('e115'); _pcrCk.changed('stab');
      return { full, fxOff, lightest, liveMode, lod1, restored };
    })()""")
    ok(
        gates['full']['flareA'] > 500 and gates['full']['delta'] >= 8
        and gates['fxOff']['flareA'] == 0 and gates['fxOff']['delta'] == 0
        and gates['lightest']['flareA'] == 0 and gates['lightest']['delta'] == 0
        and gates['liveMode']['flareA'] == 0 and gates['liveMode']['delta'] == 0
        and gates['lod1']['flareA'] == 0 and gates['lod1']['delta'] == 0
        and gates['restored']['flareA'] > 500 and gates['restored']['delta'] >= 8,
        'PCR 2: focal star, sparks & plasma threads rest in AS_PCR_FX=false, Lightest, Live mode and lod=1, then resume cleanly',
        gates,
    )

    # Live docked cockpit: active reports draw; stopped reports rest completely
    tid = J(R, "String(S.tracks[1].id)")
    R("AS4_HOOKS.reset()")
    for i in range(12):
        R("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(tid), json.dumps(make_rep(i, 1))))
    fed_stat = J(R, "AS4_HOOKS.stat()")
    R("AS4_HOOKS.feed(%s,%s);AS4_HOOKS.tick()" % (json.dumps(tid), json.dumps([1, 0, 0, 0, 500, 1500, 0, 0, 0, 1, 0, 0, -1, -1] + [0] * 48)))
    pg.wait_for_timeout(750)
    R("AS4_HOOKS.tick();AS4_HOOKS.tick()")
    rest_stat = J(R, """(()=>{
      const d0 = AS4_HOOKS.stat().draws;
      for (let i = 0; i < 30; i++) AS4_HOOKS.tick();
      return { busy: as4cBusy(performance.now()), d0, d1: AS4_HOOKS.stat().draws };
    })()""")
    ok(
        fed_stat['draws'] >= 10 and not rest_stat['busy'] and rest_stat['d0'] == rest_stat['d1'],
        'PCR 2: live docked cockpit moves with reports and draws nothing when reports stop',
        {'fedDraws': fed_stat['draws'], 'rest': rest_stat},
    )

    # =========================================================================
    # 5. PCR 2: hover lighting, .as-tag value tag, cursors, drag update & dismiss
    # =========================================================================
    hover_res = J(R, """(()=>{
      const h = _pcrHost;
      const tag = h.querySelector('.as-tag');
      const td = () => getComputedStyle(tag).display;
      const rc = h.getBoundingClientRect();
      const pt = (gx, gy, type, extra) => {
        h.dispatchEvent(new PointerEvent(type, Object.assign({
          bubbles: true, cancelable: true, pointerId: 1, pointerType: 'mouse',
          clientX: rc.left + gx, clientY: rc.top + gy
        }, extra || {})));
        _pcrCk.draw(20.0);
      };

      // Reset pointer to empty space first
      pt(10, 140, 'pointerenter');
      pt(10, 140, 'pointermove');
      const idle = { cursor: h.style.cursor, tagDisp: td() };

      // 1) Hover Charge crystal (x=218, y=200, w=18, h=44 -> center 218, 178)
      const cryBefore = _pcrHash(1, 200, 150, 36, 56);
      const ctl0 = _pcrCk.stats().controls;
      pt(218, 178, 'pointermove');
      const cryAfter = _pcrHash(1, 200, 150, 36, 56);
      const hovCry = {
        cursor: h.style.cursor,
        tagDisp: td(),
        tagText: tag.textContent,
        tagTf: tag.style.transform,
        pixelsChanged: cryBefore !== cryAfter,
        ctlBumped: _pcrCk.stats().controls > ctl0
      };

      // Move to empty space to clear asHv before dome
      pt(10, 140, 'pointermove');

      // 2) Hover reactor dome (q={x:320, y:160, r:36} -> hit at 320, 145)
      const domeBefore = _pcrHash(1, 282, 122, 76, 46);
      pt(320, 145, 'pointermove');
      const domeAfter = _pcrHash(1, 282, 122, 76, 46);
      const hovDome = {
        cursor: h.style.cursor,
        tagDisp: td(),
        tagText: tag.textContent,
        lines: tag.textContent.split('\\n').length,
        pixelsChanged: domeBefore !== domeAfter
      };

      // 3) Hover top-edge Level knob (x=604, y=26, kr=10 -> flips below and clamps left)
      pt(604, 26, 'pointermove');
      const hovTop = {
        cursor: h.style.cursor,
        tagDisp: td(),
        tagText: tag.textContent,
        tagTf: tag.style.transform,
        tagLeft: parseFloat(tag.style.left),
        tagTop: parseFloat(tag.style.top)
      };

      // 4) Hover Mode 0 button (x=27, y=20, r=12 -> cursor pointer, cap highlighted, tag hidden)
      pt(10, 140, 'pointermove');
      const mdBefore = _pcrHash(1, 10, 4, 34, 34);
      pt(27, 20, 'pointermove');
      const mdAfter = _pcrHash(1, 10, 4, 34, 34);
      const hovMode = {
        cursor: h.style.cursor,
        tagDisp: td(),
        pixelsChanged: mdBefore !== mdAfter
      };

      // 5) Drag Charge crystal upward: .as-tag follows value live; pointerup hides .as-tag
      pt(10, 140, 'pointermove');
      const charge0 = _pcrS.charge;
      pt(218, 178, 'pointerdown', { button: 0, buttons: 1 });
      const dragStartTag = tag.textContent;
      pt(218, 118, 'pointermove', { buttons: 1 });
      const dragMid = {
        tagDisp: td(),
        tagText: tag.textContent,
        charge1: _pcrS.charge
      };
      pt(218, 118, 'pointerup', { button: 0, buttons: 0 });
      const afterUp = { tagDisp: td() };

      // 6) pointerleave clears cursor & tag
      pt(218, 178, 'pointermove');
      const beforeLeave = { cursor: h.style.cursor, tagDisp: td() };
      pt(218, 178, 'pointerleave');
      const afterLeave = { cursor: h.style.cursor, tagDisp: td() };

      // 7) Touch pointermove does not trigger hover
      pt(218, 178, 'pointermove', { pointerType: 'touch' });
      const afterTouch = { cursor: h.style.cursor, tagDisp: td() };

      // 8) AS_PCR_TAG=false suppresses tag while keeping cursor & highlight
      window.AS_PCR_TAG = false;
      pt(218, 178, 'pointermove');
      const tagOff = { cursor: h.style.cursor, tagDisp: td() };
      delete window.AS_PCR_TAG;
      pt(218, 178, 'pointerleave');

      return { idle, hovCry, hovDome, hovTop, hovMode, charge0, dragStartTag, dragMid, afterUp, beforeLeave, afterLeave, afterTouch, tagOff };
    })()""")
    ok(
        hover_res['idle']['cursor'] == '' and hover_res['idle']['tagDisp'] == 'none'
        and hover_res['hovCry']['cursor'] == 'ns-resize'
        and hover_res['hovCry']['tagDisp'] == 'block'
        and hover_res['hovCry']['tagText'].startswith('Charge')
        and hover_res['hovCry']['pixelsChanged']
        and hover_res['hovCry']['ctlBumped'],
        'PCR 2: hovering Charge crystal sets ns-resize cursor, shows .as-tag with value and lights up crystal on cv[1]',
        hover_res['hovCry'],
    )
    ok(
        hover_res['hovDome']['cursor'] == 'move'
        and hover_res['hovDome']['tagDisp'] == 'block'
        and hover_res['hovDome']['lines'] == 2
        and 'Half-life' in hover_res['hovDome']['tagText']
        and 'Charge' in hover_res['hovDome']['tagText']
        and hover_res['hovDome']['pixelsChanged'],
        'PCR 2: hovering reactor dome sets move cursor, shows 2-line Half-life + Charge tag and lights dome rim',
        hover_res['hovDome'],
    )
    ok(
        hover_res['hovTop']['cursor'] == 'ns-resize'
        and hover_res['hovTop']['tagDisp'] == 'block'
        and hover_res['hovTop']['tagText'].startswith('Level')
        and ('0)' in hover_res['hovTop']['tagTf'] or '0px)' in hover_res['hovTop']['tagTf']),
        'PCR 2: top-edge Level knob flips .as-tag below control (translate(-50%, 0))',
        hover_res['hovTop'],
    )
    ok(
        34 <= hover_res['hovTop']['tagLeft'] <= 606 and hover_res['hovTop']['tagTop'] > 30,
        'PCR 2: top-edge .as-tag stays clamped inside cockpit width [34..606] and below knob',
        hover_res['hovTop'],
    )
    ok(
        hover_res['hovMode']['cursor'] == 'pointer'
        and hover_res['hovMode']['tagDisp'] == 'none'
        and hover_res['hovMode']['pixelsChanged'],
        'PCR 2: hovering Mode 0 button sets pointer cursor, lights domed cap on cv[1] and keeps .as-tag hidden',
        hover_res['hovMode'],
    )
    ok(
        hover_res['dragMid']['tagDisp'] == 'block'
        and hover_res['dragMid']['charge1'] > hover_res['charge0']
        and hover_res['dragMid']['tagText'] != hover_res['dragStartTag']
        and hover_res['afterUp']['tagDisp'] == 'none',
        'PCR 2: dragging Charge crystal updates value and .as-tag text live, pointerup hides .as-tag',
        {'c0': hover_res['charge0'], 'start': hover_res['dragStartTag'], 'mid': hover_res['dragMid'], 'up': hover_res['afterUp']},
    )
    ok(
        hover_res['beforeLeave']['tagDisp'] == 'block'
        and hover_res['afterLeave']['cursor'] == ''
        and hover_res['afterLeave']['tagDisp'] == 'none'
        and hover_res['afterTouch']['cursor'] == ''
        and hover_res['afterTouch']['tagDisp'] == 'none'
        and hover_res['tagOff']['cursor'] == 'ns-resize'
        and hover_res['tagOff']['tagDisp'] == 'none',
        'PCR 2: pointerleave clears hover, touch pointermove skips hover, AS_PCR_TAG=false hides tag only',
        {'leave': hover_res['afterLeave'], 'touch': hover_res['afterTouch'], 'tagOff': hover_res['tagOff']},
    )

    # Clean up standalone test cockpit
    R("if(window._pcrCk){_pcrCk.destroy();_pcrCk=null}if(window._pcrHost){_pcrHost.remove();_pcrHost=null}")

    # =========================================================================
    # 6. 90% interface scale, Light theme ('chart'), boot off-switches & clean restore
    # =========================================================================
    R("UI.scale=90;applyScale()")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(300)

    scale90 = J(R, """(()=>{
      const h = fxin.querySelector('.acxd .acxL .as4ck');
      const ck = AS4_HOOKS.ck();
      const tag = h && h.querySelector('.as-tag');
      if (!h || !ck || !tag) return null;
      const st = ck.stats();
      const gw = st.compact ? 640 : 900;
      const gh = st.compact ? 232 : 350;
      const gx = st.compact ? 218 : 330;
      const gy = st.compact ? 178 : 237;
      const rc = h.getBoundingClientRect();
      const zm = h.offsetWidth > 0 ? rc.width / h.offsetWidth : 1;
      const k = Math.min(h.clientWidth / gw, h.clientHeight / gh);
      const ox = (h.clientWidth - gw * k) / 2;
      const oy = (h.clientHeight - gh * k) / 2;
      const cx = rc.left + (ox + gx * k) * zm;
      const cy = rc.top + (oy + gy * k) * zm;
      h.dispatchEvent(new PointerEvent('pointerenter', { bubbles: true, pointerType: 'mouse', clientX: cx, clientY: cy }));
      h.dispatchEvent(new PointerEvent('pointermove', { bubbles: true, pointerType: 'mouse', clientX: cx, clientY: cy }));
      const res = {
        zoom: ZOOM,
        zm: +zm.toFixed(3),
        compact: st.compact,
        cursor: h.style.cursor,
        tagDisp: getComputedStyle(tag).display,
        tagText: tag.textContent
      };
      h.dispatchEvent(new PointerEvent('pointerleave', { bubbles: true, pointerType: 'mouse', clientX: cx, clientY: cy }));
      return res;
    })()""")
    ok(
        scale90
        and abs(scale90['zoom'] - 0.9) < 0.01
        and scale90['cursor'] == 'ns-resize'
        and scale90['tagDisp'] == 'block'
        and scale90['tagText'].startswith('Charge'),
        'PCR 2 at 90% interface scale: hovering Charge crystal in docked cockpit hits cleanly and shows .as-tag',
        scale90,
    )

    R("UI.scale=100;applyScale();if(typeof tmApply==='function')tmApply('chart');renderFx()")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(200)
    light_res = J(R, """(()=>{
      const svg = fxin.querySelector('.acxd .acxK .kn>svg');
      const ck = AS4_HOOKS.ck();
      return {
        isLight: document.body.classList.contains('th-light') || UI.theme === 'chart',
        dialBg: svg ? getComputedStyle(svg).backgroundImage : null,
        ckOk: !!(ck && ck.stats().compact === 1)
      };
    })()""")
    ok(
        light_res['isLight'] and light_res['dialBg'] and 'radial-gradient' in light_res['dialBg'] and light_res['ckOk'],
        'PCR 1 & 2 on Light theme (chart): sunk dial screen and compact 3D cockpit stay intact',
        light_res,
    )

    # Restore state cleanly
    R("""((B)=>{
      UI.scale = B.scale; applyScale();
      if (B.theme && typeof tmApply === 'function') tmApply(B.theme);
      if (B.pm) UI.pm = B.pm;
      UI.liteMan = B.liteMan;
      if (typeof pmApply === 'function') pmApply();
      if (typeof lvmSetMode === 'function') lvmSetMode('off');
      if (B.as4View === null) delete UI.as4View; else UI.as4View = B.as4View;
      if (B.acxTab === null) delete UI.acxTab; else UI.acxTab = B.acxTab;
      if (B.ivtRad === undefined) delete UI.ivtRad; else UI.ivtRad = B.ivtRad;
      document.body.classList.remove('pcrDialOff');
      delete window.AS_PCR_FX;
      delete window.AS_PCR_TAG;
      renderFx();
    })(%s)""" % json.dumps(BASE))
    pg.evaluate(WAIT_FRAME)

    # Boot off-switches test in a fresh browser context (UI.pcrDial=false, UI.pcrFx=false)
    b2, ctx2, pg2, logs2, R2 = boot(p, INIT_OFF)
    pg2.evaluate(
        'r => AudioLab.build(r)',
        {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]},
    )
    pg2.wait_for_timeout(300)
    boot_off = J(R2, """(()=>{
      const svg = document.querySelector('#fxin .kn>svg');
      const cs = svg ? getComputedStyle(svg) : null;
      return {
        pcrFx: window.AS_PCR_FX,
        pcrDialOff: document.body.classList.contains('pcrDialOff'),
        uiPcrFx: UI.pcrFx,
        uiPcrDial: UI.pcrDial,
        dialBg: cs ? cs.backgroundImage : null,
        dialShadow: cs ? cs.boxShadow : null
      };
    })()""")
    ok(
        boot_off['uiPcrFx'] is False
        and boot_off['uiPcrDial'] is False
        and boot_off['pcrFx'] is False
        and boot_off['pcrDialOff'] is True
        and boot_off['dialBg'] == 'none'
        and boot_off['dialShadow'] == 'none',
        'PCR boot off-switches: UI.pcrFx=false sets AS_PCR_FX=false and UI.pcrDial=false adds body.pcrDialOff (plain arc dials)',
        boot_off,
    )
    ok(not logs and not logs2, 'zero console/page errors across both sessions', (logs[:3], logs2[:3]))

    b2.close()
    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
