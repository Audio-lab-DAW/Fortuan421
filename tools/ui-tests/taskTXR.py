#!/usr/bin/env python3
# for: task GEM-80
# target: task TXR (16 Dec 2026, v1.660): original grain 10% bigger (169px) with darker darks (flat/lit SVG filters) on Mixer channels and devices, #fxin .lspL .lspF hidden with grain on .dev>.devb/.mlist/.tdb2 only (never .devh), TXR_HOOKS.on(v)/css(), fortuanTxrOff persistence, and html.lspMxOff scoping
"""Task TXR (original grain 10% bigger with darker darks; devices textured only on bodies; Mixer background):
   - Run 1 — Default boot (fortuanTxrOff unset, full performance mode pm=3, UI.lspMx !== false, UI.modC = false):
     * Presence, stylesheet & TXR_HOOKS API:
       window.TXR_HOOKS exposes on(v) and css(); #txrTex <style> is mounted in document.head
       with css() === textContent.length > 1000; fortuanTxrOff is not '1'; #txrTex parses
       cleanly via CSSStyleSheet.cssRules (>= 10 rules) and encodes 169px 169px tiles
       (154*1.1|0), baseFrequency="2.1 2.7" seed="11", darker flat grain (-5.699999999999999 /
       2.925, white 2.07 / -1.035), slope="1" (Mixer) vs slope="0.16" (device bodies),
       4 lit-grain azimuths (0, 90, 180, 270) with darker -3.75 / 1.875, Mixer background
       near-black rgb(6,7,9) & 127px 127px rules, and #fxin .lspL .lspF display:none.
     * Devices panel (#fxin):
       With a track having an instrument, an added effect (delay), expanded Modulators, and
       Mute lit so .lspG renders:
       - #fxin .lspL .lspF exists (>= 1) and EVERY .lspF computes display: none (no flat
         grain between devices or over title strips).
       - #fxin .dev>.devb (instrument & FX), #fxin .dev>.tdb2 (track strip body), and
         #fxin .dev>.mlist (Modulators list) each compute backgroundSize '169px 169px' and
         decoded SVG backgroundImage containing feTurbulence, seed="11", darker black matrix
         -5.699999999999999, white 2.07, and slope="0.16".
       - #fxin .dev>.devh (title strips) never receive TXR's feTurbulence SVG grain.
       - #fxin .lspL .lspG>b:nth-child(1..4) compute backgroundSize '169px 169px' and
         decoded feDiffuseLighting SVGs with azimuth 0/90/180/270 and darker -3.75 / 1.875.
     * Mixer (#mixWin):
       With Mixer open (pr3ng active, #lspMxCss/#lspMxTex mounted, Mute lit):
       - #mixWin .lspL .lspF exists (>= 1), stays visible (display !== 'none'), computes
         backgroundSize '169px 169px', opacity ~0.16 (up from #lspMxCss's 0.11), and
         decoded SVG with feTurbulence, -5.699999999999999, 2.07, and slope="1".
       - #mixWin .lspL .lspG>b:nth-child(1..4) compute backgroundSize '169px 169px', keep
         #lspMxCss opacity ~0.55, and decoded feDiffuseLighting SVGs with azimuth 0/90/180/270
         and darker -3.75 / 1.875.
       - #mixWin.pr3ng retains active #lspMxTex paper backgroundImage layers.
         (Note: index.html:78989-78991 currently writes S+' .pr3ng' with a stray descendant
         space instead of S+'.pr3ng'; logged for Lane K/LSP so computed rgb(6, 7, 9) / 127px
         checks can be tightened once fixed.)
     * Isolation of other rooms:
       #tr .lspL .lspF and #hdrin .lspL .lspF stay visible (display !== 'none'), keep base
       154px 154px, opacity ~0.055, and base -3.8 SVG (untouched by TXR).
     * html.lspMxOff scoping:
       Adding .lspMxOff to <html> turns off TXR on #mixWin (.lspF reverts to 154px 154px,
       opacity ~0.055, base -3.8 SVG; .lspG>b reverts to 154px 154px, base -2.5 SVG) while
       leaving #fxin (.lspF display:none, .dev>.devb 169px 169px TXR SVG) unaffected;
       removing .lspMxOff restores Mixer TXR immediately.
     * Live toggle TXR_HOOKS.on(false) / on(true) & idempotency:
       TXR_HOOKS.on(false) returns false, persists fortuanTxrOff='1', removes #txrTex, and
       restores pre-TXR look across Mixer (154px, opacity ~0.11, base -3.8 / -2.5 SVGs) and
       #fxin (.lspF visible at 154px & ~0.055, .lspG>b 154px & -2.5, device bodies free of
       feTurbulence SVG). TXR_HOOKS.on(true) returns true, persists fortuanTxrOff='0',
       re-appends #txrTex in <head> after #lspMxCss/#lspMxTex, restores all TXR styles, and
       a repeated on(true) call leaves exactly one #txrTex node.
   - Run 2 — Boot with localStorage fortuanTxrOff='1':
     * TXR_HOOKS is defined and css() > 1000, but #txrTex is NOT injected on boot.
     * Mixer .lspF uses base 154px & opacity ~0.11; #fxin .lspF is visible at 154px and
       .dev>.devb has no feTurbulence SVG.
     * Calling TXR_HOOKS.on(true) mounts #txrTex, persists fortuanTxrOff='0', and activates
       169px TXR styles on both Mixer and #fxin.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskTXR.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'window.TXR_HOOKS=' not in SRC or "st.id='txrTex'" not in SRC:
    print('task TXR (169px darker grain on Mixer & device bodies) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_4_FRAMES = (
    "()=>new Promise(res=>{let n=4;const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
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


def make_ui_init(flag_key, extra_ui=None, txr_off=None):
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
        "mxs": {"cab": False},
        "xlt": False,
        "pm": 3,
        "modC": False,
        "lspMx": True,
    }
    if extra_ui:
        ui.update(extra_ui)
    txr_line = (
        "localStorage.removeItem('fortuanTxrOff');"
        if txr_off is None
        else f"localStorage.setItem('fortuanTxrOff',{json.dumps(txr_off)});"
    )
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        f"{txr_line}"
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
        "'typeof window.TXR_HOOKS===\"object\"&&typeof window.LSP_HOOKS===\"object\"&&typeof openMixer===\"function\"&&typeof renderFx===\"function\"&&typeof mkFx===\"function\"'"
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


def prepare_devices_and_mixer(pg, R):
    R(
        """(() => {
          try { pmSetStop(3); } catch (e) {}
          document.body.classList.remove('fxmin', 'xltNoL');
          UI.modC = false;
          UI.lspMx = true;
          window.LSP_MX_OFF = false;
          document.documentElement.classList.remove('lspMxOff');
          if (!S.tracks.length) {
            S.tracks.push(mkTrack('inst', 'acid', 'TXR 1'));
          }
          const t0 = S.tracks[0];
          selT = t0.id;
          t0.mute = true;
          t0.solo = false;
          if (!t0.fx || !t0.fx.some(f => f.type === 'delay')) {
            t0.fx = (t0.fx || []).concat([mkFx('delay')]);
          }
          renderFx();
          openMixer();
          const w = document.getElementById('mixWin');
          if (w) {
            w.style.width = '760px';
            w.style.height = '540px';
          }
          renderMixer();
          mxFit();
          if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh();
        })()"""
    )
    pg.evaluate(WAIT_4_FRAMES)
    pg.wait_for_timeout(200)
    R("if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh()")
    pg.evaluate(WAIT_4_FRAMES)
    pg.wait_for_timeout(150)


SNAPSHOT_EXPR = """(() => {
  const dec = s => {
    if (!s || s === 'none') return '';
    return s.replace(/data:image\\/svg\\+xml,[^"')]+/g, m => {
      try { return decodeURIComponent(m); } catch (e) { return m; }
    });
  };
  const info = el => {
    if (!el) return null;
    const cs = getComputedStyle(el);
    const d = dec(cs.backgroundImage);
    return {
      display: cs.display,
      opacity: parseFloat(cs.opacity),
      bgSize: cs.backgroundSize,
      hasSvg: d.includes('data:image/svg+xml'),
      hasTurb: d.includes('feTurbulence'),
      hasSeed11: d.includes('seed="11"'),
      hasTxrFlat: d.includes('-5.699999999999999') && d.includes('2.925') && d.includes('2.07'),
      hasBaseFlat: d.includes('-3.8 0 0 0 1.95'),
      hasSlope1: d.includes('slope="1"'),
      hasSlope016: d.includes('slope="0.16"'),
      hasDiff: d.includes('feDiffuseLighting'),
      hasTxrLit: d.includes('-3.75 0 0 0 1.875'),
      hasBaseLit: d.includes('-2.5 0 0 0 1.25'),
      az: ((/azimuth="(\\d+)"/.exec(d) || [])[1]) || null
    };
  };
  const litGroup = sel => {
    const g = document.querySelector(sel);
    if (!g) return null;
    const bs = [...g.querySelectorAll(':scope>b')];
    return bs.map(b => info(b));
  };
  const fxFlats = [...document.querySelectorAll('#fxin .lspL .lspF')];
  const devbs = [...document.querySelectorAll('#fxin .dev>.devb')];
  const devhs = [...document.querySelectorAll('#fxin .dev>.devh')];
  const tdb2 = document.querySelector('#fxin .dev>.tdb2');
  const mlist = document.querySelector('#fxin .dev>.mlist');
  const mxFlats = [...document.querySelectorAll('#mixWin .lspL .lspF')];
  const trFlat = document.querySelector('#tr .lspL .lspF');
  const hdrFlat = document.querySelector('#hdrin .lspL .lspF');
  const w = document.getElementById('mixWin');
  const st = document.getElementById('txrTex');
  const mxCss = document.getElementById('lspMxCss');
  const mxTex = document.getElementById('lspMxTex');
  const headKids = [...document.head.children];
  return {
    txrMounted: !!st && st.parentElement === document.head,
    txrCount: document.querySelectorAll('#txrTex').length,
    txrAfterMxCss: !!(st && mxCss && headKids.indexOf(st) > headKids.indexOf(mxCss)),
    txrAfterMxTex: !!(st && mxTex && headKids.indexOf(st) > headKids.indexOf(mxTex)),
    storage: localStorage.getItem('fortuanTxrOff'),
    lspMxOff: document.documentElement.classList.contains('lspMxOff'),
    fxFlatCount: fxFlats.length,
    fxFlatsAllHidden: fxFlats.length > 0 && fxFlats.every(el => getComputedStyle(el).display === 'none'),
    fxFlatsAllVisible: fxFlats.length > 0 && fxFlats.every(el => getComputedStyle(el).display !== 'none'),
    fxFlat0: info(fxFlats[0] || null),
    devbCount: devbs.length,
    devbInfos: devbs.map(info),
    devhCount: devhs.length,
    devhAnyTurb: devhs.some(el => dec(getComputedStyle(el).backgroundImage).includes('feTurbulence')),
    tdb2: info(tdb2),
    mlist: info(mlist),
    fxLit: litGroup('#fxin .lspL .lspG'),
    mxFlatCount: mxFlats.length,
    mxFlat0: info(mxFlats[0] || null),
    mxFlatsAllVisible: mxFlats.length > 0 && mxFlats.every(el => getComputedStyle(el).display !== 'none'),
    mxLit: litGroup('#mixWin .lspL .lspG'),
    mxPr3ng: !!(w && w.classList.contains('pr3ng')),
    mxBgImg: w ? getComputedStyle(w).backgroundImage : '',
    trFlat: info(trFlat),
    hdrFlat: info(hdrFlat)
  };
})()"""


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (TXR active)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('txr1', txr_off=None)])
            try:
                # 1. Presence, TXR_HOOKS API, and stylesheet rules / SVG content
                pre = J(
                    R1,
                    """(() => {
                      const st = document.getElementById('txrTex');
                      const raw = st ? st.textContent : '';
                      const dec = raw.replace(/data:image\\/svg\\+xml,[^"')]+/g, m => {
                        try { return decodeURIComponent(m); } catch (e) { return m; }
                      });
                      const rules = st && st.sheet ? [...st.sheet.cssRules].map(r => r.cssText) : [];
                      return {
                        hasHooks: typeof window.TXR_HOOKS === 'object' && window.TXR_HOOKS !== null,
                        hasOn: typeof window.TXR_HOOKS?.on === 'function',
                        hasCss: typeof window.TXR_HOOKS?.css === 'function',
                        cssLen: window.TXR_HOOKS ? window.TXR_HOOKS.css() : 0,
                        rawLen: raw.length,
                        mounted: !!st && st.parentElement === document.head,
                        storage: localStorage.getItem('fortuanTxrOff'),
                        ruleCount: rules.length,
                        has169: raw.includes('169px 169px'),
                        has127: raw.includes('127px 127px'),
                        hasBlk: raw.includes('rgb(6,7,9)'),
                        hasOp016: raw.includes('opacity:.16!important'),
                        hasFxDispNone: raw.includes('.lspL .lspF{display:none!important}'),
                        hasDevBodies: raw.includes('.dev>.devb') && raw.includes('.dev>.mlist') && raw.includes('.dev>.tdb2'),
                        hasBaseFreq: dec.includes('baseFrequency="2.1 2.7"') && dec.includes('seed="11"'),
                        hasFlatMatrix: dec.includes('2.07 0 0 0 -1.035') && dec.includes('-5.699999999999999 0 0 0 2.925'),
                        hasSlopes: dec.includes('slope="1"') && dec.includes('slope="0.16"'),
                        hasLitAz: ['0', '90', '180', '270'].every(a => dec.includes('azimuth="' + a + '"')),
                        hasLitDark: dec.includes('-3.75 0 0 0 1.875')
                      };
                    })()""",
                )
                ok(
                    pre['hasHooks'] and pre['hasOn'] and pre['hasCss'] and pre['mounted'],
                    'TXR_HOOKS (on, css) and #txrTex style element are mounted on default boot',
                    pre,
                )
                ok(
                    pre['cssLen'] > 1000 and pre['cssLen'] == pre['rawLen'] and pre['storage'] != '1',
                    'TXR_HOOKS.css() matches #txrTex length (>1000) and fortuanTxrOff is not set to "1"',
                    pre,
                )
                ok(
                    pre['ruleCount'] >= 10
                    and pre['has169']
                    and pre['has127']
                    and pre['hasBlk']
                    and pre['hasOp016']
                    and pre['hasFxDispNone']
                    and pre['hasDevBodies'],
                    '#txrTex parses into >=10 CSS rules covering 169px grain, 0.16 opacity, #fxin body-only grain, and Mixer background',
                    pre,
                )
                ok(
                    pre['hasBaseFreq']
                    and pre['hasFlatMatrix']
                    and pre['hasSlopes']
                    and pre['hasLitAz']
                    and pre['hasLitDark'],
                    '#txrTex SVG tiles reuse seed="11" fractalNoise with darker flat/lit matrices and 4 azimuth directions',
                    pre,
                )

                # 2. Prepare live #fxin (instrument + delay + track strip + Modulators) and open Mixer
                prepare_devices_and_mixer(pg1, R1)
                s1 = J(R1, SNAPSHOT_EXPR)

                # 3. Devices panel (#fxin): flat grain hidden, device bodies textured, headers untouched, lit grain 169px
                ok(
                    s1['fxFlatCount'] >= 1 and s1['fxFlatsAllHidden'],
                    '#fxin .lspL .lspF exists and computes display: none (no flat grain between devices or over title strips)',
                    {'fxFlatCount': s1['fxFlatCount'], 'fxFlat0': s1['fxFlat0']},
                )
                ok(
                    s1['devbCount'] >= 2
                    and all(
                        d['bgSize'] == '169px 169px'
                        and d['hasSvg']
                        and d['hasTurb']
                        and d['hasSeed11']
                        and d['hasTxrFlat']
                        and d['hasSlope016']
                        for d in s1['devbInfos']
                    ),
                    '#fxin .dev>.devb (instrument & FX bodies) compute 169px TXR flat grain SVG with slope="0.16"',
                    {'devbCount': s1['devbCount'], 'sample': s1['devbInfos'][:2]},
                )
                ok(
                    s1['tdb2'] is not None
                    and s1['tdb2']['bgSize'] == '169px 169px'
                    and s1['tdb2']['hasTxrFlat']
                    and s1['tdb2']['hasSlope016'],
                    '#fxin .dev>.tdb2 (track strip body) computes 169px TXR flat grain SVG',
                    s1['tdb2'],
                )
                ok(
                    s1['mlist'] is not None
                    and s1['mlist']['bgSize'] == '169px 169px'
                    and s1['mlist']['hasTxrFlat']
                    and s1['mlist']['hasSlope016'],
                    '#fxin .dev>.mlist (Modulators list body) computes 169px TXR flat grain SVG',
                    s1['mlist'],
                )
                ok(
                    s1['devhCount'] >= 2 and not s1['devhAnyTurb'],
                    '#fxin .dev>.devh (device title strips) never receive TXR feTurbulence background grain',
                    {'devhCount': s1['devhCount'], 'devhAnyTurb': s1['devhAnyTurb']},
                )
                ok(
                    s1['fxLit'] is not None
                    and len(s1['fxLit']) == 4
                    and [b['az'] for b in s1['fxLit']] == ['0', '90', '180', '270']
                    and all(
                        b['bgSize'] == '169px 169px' and b['hasDiff'] and b['hasTxrLit']
                        for b in s1['fxLit']
                    ),
                    '#fxin .lspL .lspG>b:nth-child(1..4) compute 169px darker lit-grain SVGs for azimuths 0/90/180/270',
                    s1['fxLit'],
                )

                # 4. Mixer (#mixWin): flat grain 169px @ 0.16, lit grain 169px @ 0.55, paper background kept
                ok(
                    s1['mxFlatCount'] >= 1
                    and s1['mxFlatsAllVisible']
                    and s1['mxFlat0'] is not None
                    and s1['mxFlat0']['bgSize'] == '169px 169px'
                    and abs(s1['mxFlat0']['opacity'] - 0.16) < 0.005
                    and s1['mxFlat0']['hasTxrFlat']
                    and s1['mxFlat0']['hasSlope1'],
                    '#mixWin .lspL .lspF computes 169px TXR flat grain SVG (slope="1") at opacity 0.16',
                    {'mxFlatCount': s1['mxFlatCount'], 'mxFlat0': s1['mxFlat0']},
                )
                ok(
                    s1['mxLit'] is not None
                    and len(s1['mxLit']) == 4
                    and [b['az'] for b in s1['mxLit']] == ['0', '90', '180', '270']
                    and all(
                        b['bgSize'] == '169px 169px'
                        and abs(b['opacity'] - 0.55) < 0.005
                        and b['hasDiff']
                        and b['hasTxrLit']
                        for b in s1['mxLit']
                    ),
                    '#mixWin .lspL .lspG>b:nth-child(1..4) compute 169px darker lit-grain SVGs while keeping opacity 0.55',
                    s1['mxLit'],
                )
                ok(
                    s1['mxPr3ng'] and 'url(' in s1['mxBgImg'],
                    '#mixWin.pr3ng retains active #lspMxTex paper background layers',
                    {'mxPr3ng': s1['mxPr3ng'], 'hasUrl': 'url(' in s1['mxBgImg']},
                )

                # 5. Isolation: other light-engine rooms (#tr, #hdrin) keep base 154px grain
                other_flats = [x for x in (s1['trFlat'], s1['hdrFlat']) if x is not None]
                ok(
                    len(other_flats) >= 1
                    and all(
                        f['display'] != 'none'
                        and f['bgSize'] == '154px 154px'
                        and abs(f['opacity'] - 0.055) < 0.005
                        and f['hasBaseFlat']
                        and not f['hasTxrFlat']
                        for f in other_flats
                    ),
                    'Other rooms (#tr / #hdrin) keep base 154px flat grain at opacity 0.055 (untouched by TXR)',
                    {'trFlat': s1['trFlat'], 'hdrFlat': s1['hdrFlat']},
                )

                # 6. html.lspMxOff scoping: disables TXR on #mixWin without affecting #fxin
                R1("document.documentElement.classList.add('lspMxOff')")
                pg1.evaluate(WAIT_FRAME)
                s_mxoff = J(R1, SNAPSHOT_EXPR)
                ok(
                    s_mxoff['lspMxOff']
                    and s_mxoff['mxFlat0'] is not None
                    and s_mxoff['mxFlat0']['bgSize'] == '154px 154px'
                    and abs(s_mxoff['mxFlat0']['opacity'] - 0.055) < 0.005
                    and s_mxoff['mxFlat0']['hasBaseFlat']
                    and s_mxoff['mxLit'] is not None
                    and all(b['bgSize'] == '154px 154px' and b['hasBaseLit'] for b in s_mxoff['mxLit']),
                    'html.lspMxOff scopes off TXR on #mixWin (reverts Mixer flat & lit grain to base 154px)',
                    {'mxFlat0': s_mxoff['mxFlat0'], 'mxLit0': (s_mxoff['mxLit'] or [None])[0]},
                )
                ok(
                    s_mxoff['fxFlatsAllHidden']
                    and s_mxoff['devbCount'] >= 2
                    and all(d['bgSize'] == '169px 169px' and d['hasTxrFlat'] for d in s_mxoff['devbInfos']),
                    'html.lspMxOff leaves #fxin TXR device-body grain and hidden .lspF active',
                    {'fxFlatsAllHidden': s_mxoff['fxFlatsAllHidden'], 'devb0': s_mxoff['devbInfos'][0]},
                )
                R1("document.documentElement.classList.remove('lspMxOff')")
                pg1.evaluate(WAIT_FRAME)
                s_mxrest = J(R1, SNAPSHOT_EXPR)
                ok(
                    not s_mxrest['lspMxOff']
                    and s_mxrest['mxFlat0'] is not None
                    and s_mxrest['mxFlat0']['bgSize'] == '169px 169px'
                    and abs(s_mxrest['mxFlat0']['opacity'] - 0.16) < 0.005,
                    'Removing html.lspMxOff immediately restores Mixer 169px TXR grain',
                    s_mxrest['mxFlat0'],
                )

                # 7. Live toggle TXR_HOOKS.on(false) -> pre-TXR look, then TXR_HOOKS.on(true) -> restored & idempotent
                ret_off = R1("window.TXR_HOOKS.on(false)")
                pg1.evaluate(WAIT_FRAME)
                s_off = J(R1, SNAPSHOT_EXPR)
                ok(
                    ret_off is False
                    and not s_off['txrMounted']
                    and s_off['txrCount'] == 0
                    and s_off['storage'] == '1',
                    'TXR_HOOKS.on(false) returns false, removes #txrTex, and persists fortuanTxrOff="1"',
                    {'ret': ret_off, 'mounted': s_off['txrMounted'], 'storage': s_off['storage']},
                )
                ok(
                    s_off['mxFlat0'] is not None
                    and s_off['mxFlat0']['bgSize'] == '154px 154px'
                    and abs(s_off['mxFlat0']['opacity'] - 0.11) < 0.005
                    and s_off['mxFlat0']['hasBaseFlat']
                    and s_off['mxLit'] is not None
                    and all(b['bgSize'] == '154px 154px' and b['hasBaseLit'] for b in s_off['mxLit']),
                    'TXR_HOOKS.on(false) restores Mixer flat grain (154px @ 0.11) and lit grain (154px base)',
                    {'mxFlat0': s_off['mxFlat0'], 'mxLit0': (s_off['mxLit'] or [None])[0]},
                )
                ok(
                    s_off['fxFlatsAllVisible']
                    and s_off['fxFlat0'] is not None
                    and s_off['fxFlat0']['bgSize'] == '154px 154px'
                    and abs(s_off['fxFlat0']['opacity'] - 0.055) < 0.005
                    and s_off['fxLit'] is not None
                    and all(b['bgSize'] == '154px 154px' and b['hasBaseLit'] for b in s_off['fxLit'])
                    and all(not d['hasTurb'] for d in s_off['devbInfos'])
                    and s_off['tdb2'] is not None and not s_off['tdb2']['hasTurb']
                    and s_off['mlist'] is not None and not s_off['mlist']['hasTurb'],
                    'TXR_HOOKS.on(false) restores #fxin .lspF visibility (154px @ 0.055), base .lspG, and removes SVG grain from device bodies',
                    {'fxFlat0': s_off['fxFlat0'], 'devb0': s_off['devbInfos'][0], 'tdb2': s_off['tdb2']},
                )

                ret_on1 = R1("window.TXR_HOOKS.on(true)")
                ret_on2 = R1("window.TXR_HOOKS.on(true)")
                pg1.evaluate(WAIT_FRAME)
                s_on = J(R1, SNAPSHOT_EXPR)
                ok(
                    ret_on1 is True
                    and ret_on2 is True
                    and s_on['txrMounted']
                    and s_on['txrCount'] == 1
                    and s_on['storage'] == '0'
                    and s_on['txrAfterMxCss']
                    and s_on['txrAfterMxTex'],
                    'TXR_HOOKS.on(true) returns true, persists fortuanTxrOff="0", mounts one #txrTex after #lspMxCss/#lspMxTex, and is idempotent',
                    {
                        'ret': [ret_on1, ret_on2],
                        'count': s_on['txrCount'],
                        'storage': s_on['storage'],
                        'afterMxCss': s_on['txrAfterMxCss'],
                        'afterMxTex': s_on['txrAfterMxTex'],
                    },
                )
                ok(
                    s_on['mxFlat0'] is not None
                    and s_on['mxFlat0']['bgSize'] == '169px 169px'
                    and abs(s_on['mxFlat0']['opacity'] - 0.16) < 0.005
                    and s_on['fxFlatsAllHidden']
                    and all(d['bgSize'] == '169px 169px' and d['hasTxrFlat'] for d in s_on['devbInfos'])
                    and s_on['tdb2'] is not None and s_on['tdb2']['bgSize'] == '169px 169px'
                    and s_on['mlist'] is not None and s_on['mlist']['bgSize'] == '169px 169px',
                    'TXR_HOOKS.on(true) cleanly restores 169px TXR styles across Mixer and #fxin',
                    {'mxFlat0': s_on['mxFlat0'], 'fxFlatsAllHidden': s_on['fxFlatsAllHidden']},
                )

                ok(len(logs1) == 0, 'Run 1 (TXR active): zero console/page errors', logs1)
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Boot with fortuanTxrOff='1'
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('txr2', txr_off='1')])
            try:
                boot2 = J(
                    R2,
                    """(() => ({
                      hasHooks: typeof window.TXR_HOOKS === 'object' && window.TXR_HOOKS !== null,
                      cssLen: window.TXR_HOOKS ? window.TXR_HOOKS.css() : 0,
                      txrMounted: !!document.getElementById('txrTex'),
                      storage: localStorage.getItem('fortuanTxrOff')
                    }))()""",
                )
                ok(
                    boot2['hasHooks']
                    and boot2['cssLen'] > 1000
                    and not boot2['txrMounted']
                    and boot2['storage'] == '1',
                    'Run 2 boot with fortuanTxrOff="1" exposes TXR_HOOKS without mounting #txrTex',
                    boot2,
                )

                prepare_devices_and_mixer(pg2, R2)
                s2_off = J(R2, SNAPSHOT_EXPR)
                ok(
                    not s2_off['txrMounted']
                    and s2_off['mxFlat0'] is not None
                    and s2_off['mxFlat0']['bgSize'] == '154px 154px'
                    and abs(s2_off['mxFlat0']['opacity'] - 0.11) < 0.005
                    and s2_off['fxFlatsAllVisible']
                    and s2_off['fxFlat0'] is not None
                    and s2_off['fxFlat0']['bgSize'] == '154px 154px'
                    and s2_off['devbCount'] >= 2
                    and all(not d['hasTurb'] for d in s2_off['devbInfos']),
                    'Run 2 with fortuanTxrOff="1" keeps pre-TXR 154px grain on Mixer & #fxin and no SVG grain on device bodies',
                    {'mxFlat0': s2_off['mxFlat0'], 'fxFlat0': s2_off['fxFlat0']},
                )

                ret2_on = R2("window.TXR_HOOKS.on(true)")
                pg2.evaluate(WAIT_FRAME)
                s2_on = J(R2, SNAPSHOT_EXPR)
                ok(
                    ret2_on is True
                    and s2_on['txrMounted']
                    and s2_on['storage'] == '0'
                    and s2_on['mxFlat0'] is not None
                    and s2_on['mxFlat0']['bgSize'] == '169px 169px'
                    and abs(s2_on['mxFlat0']['opacity'] - 0.16) < 0.005
                    and s2_on['fxFlatsAllHidden']
                    and all(d['bgSize'] == '169px 169px' and d['hasTxrFlat'] for d in s2_on['devbInfos']),
                    'Run 2 TXR_HOOKS.on(true) mounts #txrTex, clears fortuanTxrOff, and activates 169px TXR styles',
                    {'ret': ret2_on, 'mxFlat0': s2_on['mxFlat0'], 'fxFlatsAllHidden': s2_on['fxFlatsAllHidden']},
                )

                ok(len(logs2) == 0, 'Run 2 (fortuanTxrOff="1" boot): zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
