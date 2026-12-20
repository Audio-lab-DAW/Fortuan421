#!/usr/bin/env python3
# for: task GEM-92
# target: task TME (12 Dec 2026: one theme pass for the light themes — Chart paper, Blueprint whiteprint, Patent drawing) & task TEN (12 Dec 2026: theme engine — style pass, canvas pass, token bridge, scale & hand-over)
"""Task TME + TEN (Light-theme style pass & theme engine):
   - Run 1 — Start in Orbit night (dark), full lifecycle:
     * 1. Dark theme baseline (zero overhead):
       - window.TME and window.TEN exist; html has no .tm-light; #tmeCss and #tenTok are
         absent; #tenCss is mounted.
       - TME.info() reports on=false, rules=0; TEN.info() reports light=false, canvas=false,
         theme='orbit', mode='dark', size=100; TEN.pat is null (2D canvas unpatched).
     * 2. TME unit checks (hex, sel, map, val):
       - TME.hex() parses 3-, 4-, 6-, and 8-digit hex strings accurately.
       - TME.sel() prefixes comma-separated selectors with html.tm-light, rewrites leading
         html/:root to html.tm-light, and does not split commas inside :is(...) or [...].
       - TME.map() maps dark neutrals near paper P, light neutral text near ink I, keeps
         dark text (L<0.16) untouched, softens near-black shadows/veils without inverting,
         turns translucent white hairlines into ink, deepens bright coloured text (L>0.52),
         leaves mid-dark saturated fills untouched, and returns null for alpha=0.
       - TME.val() rewrites rgb/rgba/CSS4-rgb/hex/white/black, skips invalid 5-digit hex,
         and returns null when no colour changes.
     * 3. Switching to Chart paper (TM_HOOKS.apply('chart')) — style pass + CSSOM rules:
       - html gets .tm-light; #tmeCss and #tenTok mount in <head>; TME.info().on===true
         with rules>100 and sheets>=1; TEN.info() reports light=true, canvas=true,
         theme='chart', mode='light'; TH.wave==='dark'.
       - #tmeCss includes TME.EXTRA (color-scheme:light, --lf-mxdark:.1, .lcd --lc) and
         skips TME.SKIP selectors (#splash, .tmcard, .wk, .bk, .clip, .lspL).
       - #tenTok sets Chart paper tokens (--bg, --ten-paper, --ten-ink, --tm-display,
         --lsp-flc).
       - Probe stylesheet verifies live computed styles:
         - fixed dark surface + light text flip to light paper bg + dark ink text;
         - state rule (.on) is restated whole so its accent fill still beats the restated
           resting rule;
         - r,g,b custom property (--tme-p-rgb) is restated on the light ramp with !important;
         - var()-bearing shorthand (border: var(--tme-p-bw,1px) solid #14161c) is restated
           via TME.SH;
         - TME.SKIP selector (.wk) keeps its dark background;
         - @media-nested dark rule is restated inside @media.
     * 4. Dynamic stylesheet MutationObserver:
       - Appending a new <style> to <head> while a light theme is active triggers
         TME.soon(400), restates the new rule into #tmeCss, moves #tmeCss to the end of
         <head>, and flips the probe element's computed background to light paper.
     * 5. Canvas pass (task TEN) in Chart paper:
       - TEN.col() maps #000 -> paper P, #fff -> ink I, dark translucent veil -> paper,
         white translucent hairline -> ink (1.25x alpha), bright hsl -> deepened hue, and
         keeps alpha=0 untouched.
       - TEN.veil() turns dark translucent rgba(<40, a<1) into paper veil and leaves opaque
         or bright colours untouched.
       - Canvas inside #fx (TEN.is===1): fillRect('#000000') paints Chart paper P pixels,
         fillRect('#ffffff') paints Chart ink I pixels, and a linear gradient from #000000
         to #ffffff renders paper on the left and ink on the right.
       - Canvas #arr (TEN.is===2, beating #main in TEN.CVX): translucent dark rgba() turns
         into paper veil while opaque '#121216' is unchanged.
       - Canvas inside #main (not #arr, TEN.is===0 via TEN.CVX): fillRect('#000000') stays
         pure black (0, 0, 0).
       - Detached canvas: TEN.is===0 outside scopes, 1 inside TEN.sc(), 2 inside TEN.sv(),
         and delegates to cv.pmOwn when set.
     * 6. Switching across all three light themes, dark half, scale & hand-over:
       - TEN.set({theme:'patent', mode:'light'}) updates P=[255,255,255], I=[24,25,27],
         increments TEN.gen, changes mapKey(), updates #tenTok, and fires TEN.H hand-over.
       - TEN.set({theme:'blueprint', mode:'light'}) updates P=[251,252,254], I=[18,41,92].
       - TEN.set({theme:'blueprint', mode:'dark'}) tears down .tm-light, #tmeCss, #tenTok,
         and canvas patch.
       - TEN.size() clamps [75, 200], updates UI.scale and --ten-z, and fires TEN.settle().
     * 7. Returning to Orbit night (dark):
       - #tmeCss and #tenTok removed; TME.info().on===false, rules===0; TEN.info().light
         and canvas are false; TEN.pat===null; TH.wave reset; #fx canvas draws pure black
         again; probe element reverts to original dark #14161c.
     * 8. Live kill-switches (UI.tmeX=false & UI.tenX=false):
       - In Chart paper, UI.tmeX=false + TME.build() removes #tmeCss while TEN stays on;
         re-enabling rebuilds #tmeCss.
       - UI.tenX=false + TEN.sync() unpatches canvas and removes #tenTok while #tmeCss
         stays active; re-enabling restores TEN.
     * Zero console/page errors.
   - Run 2 — Fresh boot directly in Chart paper (tmTheme='chart'):
     * Boots straight into light mode with html.tm-light, #tmeCss (rules>100), #tenTok,
       TEN.info().light===true, canvas===true, TH.wave==='dark', and canvas ramp active
       without any manual theme switch.
     * Zero console/page errors.
   python3 tools/ui-tests/taskTME.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'window.TME=TME' not in SRC
    or 'window.TEN=TEN' not in SRC
    or "TME.el.id='tmeCss'" not in SRC
    or "TEN.el.id='tenTok'" not in SRC
):
    print('task TME / TEN is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAMES = (
    "()=>new Promise(res=>{setTimeout(()=>{let n=4;"
    "const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)},40)})"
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
        "fxHide": False,
        "xlt": False,
        "pm": 3,
        "dawLook": "audiolab",
        "tmTheme": "orbit",
        "tmFollow": False,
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
        "'typeof window.TME===\"object\"&&typeof window.TEN===\"object\"&&typeof window.TM_HOOKS===\"object\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1400)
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
    for sc in init_scripts:
        pg.add_init_script(sc)
    attach_routes(pg, root)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)

    def R(code):
        return pg.evaluate("(c)=>AudioLab.run(c)", code)

    return ctx, pg, R, logs


def run_dark_to_light_lifecycle(b, root):
    print('\n=== Run 1: Dark baseline -> Light themes (TME + TEN) -> Dark -> Kill-switches ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('tme_r1')])
    try:
        # ---- 1. Dark baseline (zero overhead) ----
        base = J(
            R,
            "(()=>({"
            "hasTme:typeof window.TME==='object',"
            "hasTen:typeof window.TEN==='object',"
            "tmLight:document.documentElement.classList.contains('tm-light'),"
            "tmeCss:!!document.getElementById('tmeCss'),"
            "tenTok:!!document.getElementById('tenTok'),"
            "tenCss:!!document.getElementById('tenCss'),"
            "patNull:TEN.pat===null,"
            "tmeInfo:TME.info(),"
            "tenInfo:TEN.info()"
            "}))()",
        )
        ok(
            base['hasTme'] and base['hasTen'] and not base['tmLight']
            and not base['tmeCss'] and not base['tenTok'] and base['tenCss']
            and base['patNull']
            and base['tmeInfo']['on'] is False and base['tmeInfo']['rules'] == 0
            and base['tenInfo']['light'] is False and base['tenInfo']['canvas'] is False
            and base['tenInfo']['theme'] == 'orbit' and base['tenInfo']['mode'] == 'dark'
            and base['tenInfo']['size'] == 100,
            'Dark baseline (orbit): no #tmeCss, no #tenTok, unpatched canvas, zero restated rules',
            base,
        )

        # ---- 2. TME unit checks (hex, sel, map, val) ----
        unit = J(
            R,
            "(()=>{"
            "const prevP=TME.P,prevI=TME.I;"
            "TME.P=[250,246,238,1];TME.I=[27,35,64,1];"
            "const out={"
            "  hex3:TME.hex('#abc'),"
            "  hex4:TME.hex('#abcd'),"
            "  hex6:TME.hex('#123456'),"
            "  hex8:TME.hex('#12345680'),"
            "  sel:TME.sel('.foo, :root, html.bar, .a:is(.b, .c), [data-x=\"a,b\"]'),"
            "  mapA0:TME.map(20,20,20,0,'b'),"
            "  mapDarkBg:TME.map(18,18,22,1,'b'),"
            "  mapLightTx:TME.map(236,236,241,1,'t'),"
            "  mapDarkTx:TME.map(10,12,15,1,'t'),"
            "  mapBlkSh:TME.map(0,0,0,0.5,'s'),"
            "  mapBlkBg:TME.map(0,0,0,0.5,'b'),"
            "  mapWhtLine:TME.map(255,255,255,0.2,'b'),"
            "  mapBrightColTx:TME.map(255,180,70,1,'t'),"
            "  mapMidAccentBg:TME.map(42,98,240,1,'b'),"
            "  valHex:TME.val('#14161c','b'),"
            "  valWhite:TME.val('white','t'),"
            "  valBlack:TME.val('0 2px 6px black','s'),"
            "  valCss4:TME.val('rgb(20 22 26 / 50%)','b'),"
            "  valBadHex:TME.val('#12345','b'),"
            "  valNoop:TME.val('#2a62f0','b')"
            "};"
            "TME.P=prevP;TME.I=prevI;"
            "return out;"
            "})()",
        )
        ok(
            unit['hex3'] == [170, 187, 204, 1]
            and unit['hex6'] == [18, 52, 86, 1]
            and abs(unit['hex4'][3] - 221 / 255) < 1e-4
            and abs(unit['hex8'][3] - 128 / 255) < 1e-4,
            'TME.hex() parses 3-, 4-, 6-, and 8-digit hex strings',
            {k: unit[k] for k in ('hex3', 'hex4', 'hex6', 'hex8')},
        )
        ok(
            unit['sel'] == 'html.tm-light .foo,html.tm-light,html.tm-light.bar,html.tm-light .a:is(.b, .c),html.tm-light [data-x="a,b"]',
            'TME.sel() prefixes selector list cleanly without splitting inside () or []',
            unit['sel'],
        )
        ok(
            unit['mapA0'] is None
            and sum(unit['mapDarkBg'][:3]) / 3 > 220
            and sum(unit['mapLightTx'][:3]) / 3 < 60
            and unit['mapDarkTx'] is None
            and unit['mapBlkSh'] == [0, 0, 0, 0.15]
            and unit['mapBlkBg'] == [0, 0, 0, 0.11]
            and unit['mapWhtLine'][:3] == [27, 35, 64] and abs(unit['mapWhtLine'][3] - 0.3) < 1e-4
            and unit['mapBrightColTx'] is not None
            and max(unit['mapBrightColTx'][:3]) < 180
            and unit['mapBrightColTx'][0] > unit['mapBrightColTx'][1] > unit['mapBrightColTx'][2]
            and unit['mapMidAccentBg'] is None,
            'TME.map() maps neutrals, shadows, white hairlines, and bright coloured text while preserving dark text & accents',
            {k: unit[k] for k in ('mapDarkBg', 'mapLightTx', 'mapBlkSh', 'mapBlkBg', 'mapWhtLine', 'mapBrightColTx', 'mapMidAccentBg')},
        )
        ok(
            unit['valHex'] is not None and unit['valHex'].startswith('rgb(')
            and unit['valWhite'] == 'rgb(27,35,64)'
            and unit['valBlack'] == '0 2px 6px rgba(0,0,0,0.3)'
            and unit['valCss4'] is not None and unit['valCss4'].startswith('rgba(')
            and unit['valBadHex'] is None
            and unit['valNoop'] is None,
            'TME.val() rewrites hex, keywords, and CSS4 rgb() while skipping invalid hex and unchanged colours',
            {k: unit[k] for k in ('valHex', 'valWhite', 'valBlack', 'valCss4', 'valBadHex', 'valNoop')},
        )

        # ---- 3. Inject probe rules/elements & switch to Chart paper ----
        R(
            "(()=>{"
            "const st=document.createElement('style');st.id='tmeProbeStyle';"
            "st.textContent="
            "'.tme-p-box{background-color:#14161c;color:#ececf1;border:1px solid rgba(255,255,255,0.2);--tme-p-rgb:18,20,24}'+"
            "'.tme-p-btn{background-color:#1c1e24;color:#ececf1}'+"
            "'.tme-p-btn.on{background-color:#2a62f0;color:#ffffff}'+"
            "'.tme-p-sh{border:var(--tme-p-bw,1px) solid #14161c}'+"
            "'.tme-p-skip .wk{background-color:#14161c;color:#ececf1}'+"
            "'@media (min-width:1px){.tme-p-med{background-color:#16181e}}';"
            "document.head.appendChild(st);"
            "const host=document.createElement('div');host.id='tmeProbeHost';"
            "host.style.cssText='position:fixed;left:-9999px;top:0';"
            "host.innerHTML='<div class=\"tme-p-box\">box</div><button class=\"tme-p-btn on\">on</button><div class=\"tme-p-sh\">sh</div><div class=\"tme-p-skip\"><span class=\"wk\">wk</span></div><div class=\"tme-p-med\">med</div>';"
            "document.body.appendChild(host);"
            "TM_HOOKS.apply('chart');"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)
        pg.wait_for_timeout(120)

        chart = J(
            R,
            "(()=>{"
            "const tmeEl=document.getElementById('tmeCss');"
            "const tenEl=document.getElementById('tenTok');"
            "const css=tmeEl?tmeEl.textContent:'';"
            "const tokCss=tenEl?tenEl.textContent:'';"
            "const rgb=s=>{const m=/rgba?\\((\\d+),\\s*(\\d+),\\s*(\\d+)/.exec(s||'');return m?[+m[1],+m[2],+m[3]]:null};"
            "const box=document.querySelector('#tmeProbeHost .tme-p-box');"
            "const btn=document.querySelector('#tmeProbeHost .tme-p-btn.on');"
            "const sh=document.querySelector('#tmeProbeHost .tme-p-sh');"
            "const wk=document.querySelector('#tmeProbeHost .tme-p-skip .wk');"
            "const med=document.querySelector('#tmeProbeHost .tme-p-med');"
            "const bCs=getComputedStyle(box),btnCs=getComputedStyle(btn),shCs=getComputedStyle(sh),wkCs=getComputedStyle(wk),medCs=getComputedStyle(med),rootCs=getComputedStyle(document.documentElement);"
            "return{"
            "  tmLight:document.documentElement.classList.contains('tm-light'),"
            "  hasTmeCss:!!tmeEl,hasTenTok:!!tenEl,"
            "  tmeInfo:TME.info(),tenInfo:TEN.info(),"
            "  wave:TH.wave,"
            "  hasExtra:css.includes('html.tm-light .lcd{--lc:var(--tm-ink)!important}')&&css.includes('color-scheme:light'),"
            "  noSkipLeaks:!/html\\.tm-light[^{}]*#splash\\b/.test(css)&&!/html\\.tm-light[^{}]*\\.tmcard\\b/.test(css)&&!/html\\.tm-light[^{}]*\\.wk\\b/.test(css),"
            "  tokOk:tokCss.includes('--bg:#E2D9C6!important')&&tokCss.includes('--ten-paper:#FAF6EE')&&tokCss.includes('--ten-ink:#1B2340')&&tokCss.includes('--tm-display:#FAF6EE!important'),"
            "  colorScheme:rootCs.colorScheme,"
            "  lfMxdark:rootCs.getPropertyValue('--lf-mxdark').trim(),"
            "  boxBg:rgb(bCs.backgroundColor),boxFg:rgb(bCs.color),boxBr:rgb(bCs.borderTopColor),"
            "  boxRgbVar:bCs.getPropertyValue('--tme-p-rgb').trim(),"
            "  btnBg:rgb(btnCs.backgroundColor),"
            "  shBr:rgb(shCs.borderTopColor),"
            "  wkBg:rgb(wkCs.backgroundColor),"
            "  medBg:rgb(medCs.backgroundColor)"
            "};"
            "})()",
        )
        ok(
            chart['tmLight'] and chart['hasTmeCss'] and chart['hasTenTok']
            and chart['tmeInfo']['on'] is True and chart['tmeInfo']['rules'] > 100 and chart['tmeInfo']['sheets'] >= 1
            and chart['tenInfo']['light'] is True and chart['tenInfo']['canvas'] is True
            and chart['tenInfo']['theme'] == 'chart' and chart['tenInfo']['mode'] == 'light'
            and chart['wave'] == 'dark',
            'Chart paper activates html.tm-light, #tmeCss (>100 rules), #tenTok, canvas patch, and TH.wave="dark"',
            {'tme': chart['tmeInfo'], 'ten': chart['tenInfo'], 'wave': chart['wave']},
        )
        ok(
            chart['hasExtra'] and chart['noSkipLeaks'] and chart['tokOk']
            and chart['colorScheme'] == 'light' and float(chart['lfMxdark']) == 0.1,
            '#tmeCss includes TME.EXTRA, skips TME.SKIP selectors, and #tenTok bridges Chart paper tokens',
            {k: chart[k] for k in ('hasExtra', 'noSkipLeaks', 'tokOk', 'colorScheme', 'lfMxdark')},
        )
        ok(
            chart['boxBg'] is not None and sum(chart['boxBg']) / 3 > 210
            and chart['boxFg'] is not None and sum(chart['boxFg']) / 3 < 60
            and chart['boxBr'] == [27, 35, 64],
            'Probe dark surface flips to light paper bg, dark ink text, and ink border',
            {'bg': chart['boxBg'], 'fg': chart['boxFg'], 'br': chart['boxBr']},
        )
        rgb_parts = [int(x.strip()) for x in chart['boxRgbVar'].split(',')] if ',' in chart['boxRgbVar'] else []
        ok(
            len(rgb_parts) == 3 and sum(rgb_parts) / 3 > 210,
            'r,g,b custom property (--tme-p-rgb) restated onto light paper ramp',
            chart['boxRgbVar'],
        )
        ok(
            chart['btnBg'] == [42, 98, 240],
            'State rule (.tme-p-btn.on) restated whole so accent fill beats restated base rule',
            chart['btnBg'],
        )
        ok(
            chart['shBr'] is not None and sum(chart['shBr']) / 3 > 210,
            'var()-bearing shorthand (border) restated via TME.SH',
            chart['shBr'],
        )
        ok(
            chart['wkBg'] == [20, 22, 28],
            'TME.SKIP selector (.wk) left untouched with original dark background',
            chart['wkBg'],
        )
        ok(
            chart['medBg'] is not None and sum(chart['medBg']) / 3 > 210,
            '@media-nested dark rule restated inside @media block',
            chart['medBg'],
        )

        # ---- 4. Dynamic stylesheet MutationObserver ----
        R(
            "(()=>{"
            "const st=document.createElement('style');st.id='tmeDynStyle';"
            "st.textContent='.tme-p-dyn{background-color:#12141a;color:#f0f0f4}';"
            "document.head.appendChild(st);"
            "const el=document.createElement('div');el.className='tme-p-dyn';el.textContent='dyn';"
            "document.getElementById('tmeProbeHost').appendChild(el);"
            "})()"
        )
        pg.wait_for_timeout(650)
        dyn = J(
            R,
            "(()=>{"
            "const el=document.querySelector('#tmeProbeHost .tme-p-dyn');"
            "const tmeEl=document.getElementById('tmeCss');"
            "const dynEl=document.getElementById('tmeDynStyle');"
            "const cs=getComputedStyle(el);"
            "const m=/rgba?\\((\\d+),\\s*(\\d+),\\s*(\\d+)/.exec(cs.backgroundColor||'');"
            "const fg=/rgba?\\((\\d+),\\s*(\\d+),\\s*(\\d+)/.exec(cs.color||'');"
            "return{"
            "  bg:m?[+m[1],+m[2],+m[3]]:null,"
            "  fg:fg?[+fg[1],+fg[2],+fg[3]]:null,"
            "  tmeAfterDyn:!!(tmeEl&&dynEl&&(dynEl.compareDocumentPosition(tmeEl)&Node.DOCUMENT_POSITION_FOLLOWING)),"
            "  hasRule:!!(tmeEl&&tmeEl.textContent.includes('.tme-p-dyn'))"
            "};"
            "})()",
        )
        ok(
            dyn['hasRule'] and dyn['tmeAfterDyn']
            and dyn['bg'] is not None and sum(dyn['bg']) / 3 > 210
            and dyn['fg'] is not None and sum(dyn['fg']) / 3 < 60,
            'MutationObserver picks up late-added <style>, moves #tmeCss after it, and flips computed colours',
            dyn,
        )

        # ---- 5. Canvas pass (task TEN) in Chart paper ----
        cv = J(
            R,
            "(()=>{"
            "const unit={"
            "  colBlk:TEN.col('#000000'),"
            "  colWht:TEN.col('#ffffff'),"
            "  colVeil:TEN.col('rgba(10,12,15,0.5)'),"
            "  colHair:TEN.col('rgba(255,255,255,0.4)'),"
            "  colHsl:TEN.col('hsl(210, 90%, 70%)'),"
            "  colA0:TEN.col('rgba(0,0,0,0)'),"
            "  veilDark:TEN.veil('rgba(8,10,14,0.4)'),"
            "  veilBright:TEN.veil('rgba(200,100,50,0.4)'),"
            "  veilOpaque:TEN.veil('rgba(8,10,14,1)')"
            "};"
            "/* #fx canvas (TEN.CV -> k=1) */"
            "const cFx=document.createElement('canvas');cFx.width=20;cFx.height=4;"
            "document.getElementById('fx').appendChild(cFx);"
            "const gFx=cFx.getContext('2d');"
            "const isFx=TEN.is(cFx);"
            "gFx.fillStyle='#000000';gFx.fillRect(0,0,10,4);"
            "gFx.fillStyle='#ffffff';gFx.fillRect(10,0,10,4);"
            "const pxBlk=[...gFx.getImageData(5,2,1,1).data];"
            "const pxWht=[...gFx.getImageData(15,2,1,1).data];"
            "const gr=gFx.createLinearGradient(0,0,20,0);"
            "gr.addColorStop(0,'#000000');gr.addColorStop(1,'#ffffff');"
            "gFx.fillStyle=gr;gFx.fillRect(0,0,20,4);"
            "const grL=[...gFx.getImageData(0,2,1,1).data];"
            "const grR=[...gFx.getImageData(19,2,1,1).data];"
            "/* #arr canvas (TEN.ARR -> k=2, beats #main in TEN.CVX) */"
            "const gArr=arr.getContext('2d');"
            "const isArr=TEN.is(arr);"
            "gArr.save();"
            "gArr.fillStyle='rgba(8,10,14,0.5)';const arrVeil=gArr.fillStyle;"
            "gArr.fillStyle='#121216';const arrOpaque=gArr.fillStyle;"
            "gArr.restore();"
            "/* #main canvas (TEN.CVX -> k=0) */"
            "const cMain=document.createElement('canvas');cMain.width=4;cMain.height=4;"
            "document.getElementById('main').appendChild(cMain);"
            "const isMain=TEN.is(cMain);"
            "const gMain=cMain.getContext('2d');gMain.fillStyle='#000000';gMain.fillRect(0,0,4,4);"
            "const pxMain=[...gMain.getImageData(2,2,1,1).data];"
            "/* detached canvas scopes & pmOwn delegation */"
            "const cDet=document.createElement('canvas');"
            "const isDet0=TEN.is(cDet);"
            "const isDetSc=TEN.sc(()=>TEN.is(cDet))();"
            "const isDetSv=TEN.sv(()=>TEN.is(cDet))();"
            "cDet.pmOwn=cFx;"
            "const isDetOwn=TEN.is(cDet);"
            "cFx.remove();cMain.remove();"
            "return{unit,isFx,pxBlk,pxWht,grL,grR,isArr,arrVeil,arrOpaque,isMain,pxMain,isDet0,isDetSc,isDetSv,isDetOwn};"
            "})()",
        )
        ok(
            cv['unit']['colBlk'] == 'rgb(250,246,238)'
            and cv['unit']['colWht'] == 'rgb(27,35,64)'
            and cv['unit']['colVeil'] == 'rgba(250,246,238,0.5)'
            and cv['unit']['colHair'] == 'rgba(27,35,64,0.5)'
            and cv['unit']['colHsl'].startswith('rgb(') and cv['unit']['colHsl'] != 'hsl(210, 90%, 70%)'
            and cv['unit']['colA0'] == 'rgba(0,0,0,0)',
            'TEN.col() translates black, white, dark veils, white hairlines, and bright HSL onto Chart paper ramp',
            cv['unit'],
        )
        ok(
            cv['unit']['veilDark'] == 'rgba(250,246,238,0.4)'
            and cv['unit']['veilBright'] == 'rgba(200,100,50,0.4)'
            and cv['unit']['veilOpaque'] == 'rgba(8,10,14,1)',
            'TEN.veil() rewrites only dark translucent veils to paper colour',
            {k: cv['unit'][k] for k in ('veilDark', 'veilBright', 'veilOpaque')},
        )
        ok(
            cv['isFx'] == 1
            and cv['pxBlk'][:3] == [250, 246, 238]
            and cv['pxWht'][:3] == [27, 35, 64]
            and max(abs(cv['grL'][i] - [250, 246, 238][i]) for i in range(3)) <= 12
            and max(abs(cv['grR'][i] - [27, 35, 64][i]) for i in range(3)) <= 12,
            '#fx canvas (TEN.is===1): fills and linear gradient stops render on Chart paper/ink ramp',
            {'isFx': cv['isFx'], 'pxBlk': cv['pxBlk'], 'pxWht': cv['pxWht'], 'grL': cv['grL'], 'grR': cv['grR']},
        )
        ok(
            cv['isArr'] == 2
            and '250' in cv['arrVeil'] and '246' in cv['arrVeil'] and '238' in cv['arrVeil']
            and cv['arrOpaque'] == '#121216',
            '#arr canvas (TEN.is===2): dark translucent veil becomes paper while opaque fill stays untouched',
            {'isArr': cv['isArr'], 'arrVeil': cv['arrVeil'], 'arrOpaque': cv['arrOpaque']},
        )
        ok(
            cv['isMain'] == 0 and cv['pxMain'][:3] == [0, 0, 0],
            'excluded #main canvas (TEN.CVX -> TEN.is===0) renders pure black untouched',
            {'isMain': cv['isMain'], 'pxMain': cv['pxMain']},
        )
        ok(
            cv['isDet0'] == 0 and cv['isDetSc'] == 1 and cv['isDetSv'] == 2 and cv['isDetOwn'] == 1,
            'detached canvas honours TEN.sc (1), TEN.sv (2), and pmOwn delegation',
            {k: cv[k] for k in ('isDet0', 'isDetSc', 'isDetSv', 'isDetOwn')},
        )

        # ---- 6. All three light themes, dark half, scale & hand-over ----
        R("(()=>{window.__tenSpyN=0;window.__tenSpyFn=()=>{window.__tenSpyN++};TEN.H.push(window.__tenSpyFn)})()")
        sw1 = J(
            R,
            "(()=>{"
            "const g0=TEN.gen,mk0=mapKey(),h0=TEN.info().handovers;"
            "const info=TEN.set({theme:'patent',mode:'light'});"
            "return{g0,g1:TEN.gen,mk0,mk1:mapKey(),h0,P:TEN.P,I:TEN.I,info,tok:document.getElementById('tenTok')?.textContent||''};"
            "})()",
        )
        pg.wait_for_timeout(100)
        sw1_after = J(R, "({h:TEN.info().handovers,spy:window.__tenSpyN})")
        ok(
            sw1['g1'] > sw1['g0'] and sw1['mk1'] != sw1['mk0']
            and sw1['P'] == [255, 255, 255] and sw1['I'] == [24, 25, 27]
            and sw1['info']['light'] is True and sw1['info']['theme'] == 'patent' and sw1['info']['mode'] == 'light'
            and '--ten-paper:#FFFFFF' in sw1['tok']
            and sw1_after['h'] > sw1['h0'] and sw1_after['spy'] >= 1,
            'TEN.set(patent light) updates P/I, increments gen & mapKey, updates #tenTok, and fires TEN.H hand-over',
            {'g': (sw1['g0'], sw1['g1']), 'P': sw1['P'], 'I': sw1['I'], 'after': sw1_after},
        )

        sw2 = J(
            R,
            "(()=>{"
            "const infoL=TEN.set({theme:'blueprint',mode:'light'});"
            "const pL=TEN.P.slice(),iL=TEN.I.slice();"
            "const infoD=TEN.set({theme:'blueprint',mode:'dark'});"
            "return{"
            "  infoL,pL,iL,infoD,"
            "  tmLightD:document.documentElement.classList.contains('tm-light'),"
            "  tmeCssD:!!document.getElementById('tmeCss'),"
            "  tenTokD:!!document.getElementById('tenTok'),"
            "  patNullD:TEN.pat===null"
            "};"
            "})()",
        )
        ok(
            sw2['infoL']['light'] is True and sw2['infoL']['mode'] == 'light'
            and sw2['pL'] == [251, 252, 254] and sw2['iL'] == [18, 41, 92],
            'TEN.set(blueprint light) activates Blueprint whiteprint ramp [251,252,254] / [18,41,92]',
            {'pL': sw2['pL'], 'iL': sw2['iL'], 'infoL': sw2['infoL']},
        )
        ok(
            sw2['infoD']['light'] is False and sw2['infoD']['mode'] == 'dark'
            and not sw2['tmLightD'] and not sw2['tmeCssD'] and not sw2['tenTokD'] and sw2['patNullD'],
            'TEN.set(blueprint dark) tears down .tm-light, #tmeCss, #tenTok, and canvas patch',
            sw2['infoD'],
        )

        # Scale clamping & hand-over
        pg.wait_for_timeout(80)
        sz = J(
            R,
            "(()=>{"
            "const h0=TEN.info().handovers,s0=window.__tenSpyN;"
            "const lo=TEN.size(40),hi=TEN.size(300),mid=TEN.size(125);"
            "const zMid=document.documentElement.style.getPropertyValue('--ten-z');"
            "const cur=TEN.size();"
            "return{h0,s0,lo,hi,mid,cur,zMid};"
            "})()",
        )
        pg.wait_for_timeout(100)
        sz_after = J(
            R,
            "(()=>{"
            "const h1=TEN.info().handovers,s1=window.__tenSpyN;"
            "TEN.size(100);"
            "const idx=TEN.H.indexOf(window.__tenSpyFn);if(idx>=0)TEN.H.splice(idx,1);delete window.__tenSpyFn;"
            "return{h1,s1,z100:document.documentElement.style.getPropertyValue('--ten-z')};"
            "})()",
        )
        ok(
            sz['lo'] == 75 and sz['hi'] == 200 and sz['mid'] == 125 and sz['cur'] == 125
            and abs(float(sz['zMid']) - 1.25) < 1e-4
            and sz_after['h1'] > sz['h0'] and sz_after['s1'] > sz['s0']
            and abs(float(sz_after['z100']) - 1.0) < 1e-4,
            'TEN.size() clamps [75,200], updates --ten-z, and fires TEN.settle() hand-over',
            {'sz': sz, 'after': sz_after},
        )

        # ---- 7. Returning to Orbit night (dark) restores unpatched canvas & original dark CSS ----
        pg.wait_for_timeout(80)
        back = J(
            R,
            "(()=>{"
            "TM_HOOKS.apply('orbit');"
            "const box=document.querySelector('#tmeProbeHost .tme-p-box');"
            "const m=/rgba?\\((\\d+),\\s*(\\d+),\\s*(\\d+)/.exec(getComputedStyle(box).backgroundColor||'');"
            "const cFx=document.createElement('canvas');cFx.width=4;cFx.height=4;"
            "document.getElementById('fx').appendChild(cFx);"
            "const gFx=cFx.getContext('2d');gFx.fillStyle='#000000';gFx.fillRect(0,0,4,4);"
            "const pxBlk=[...gFx.getImageData(2,2,1,1).data];"
            "cFx.remove();"
            "return{"
            "  tmeCss:!!document.getElementById('tmeCss'),"
            "  tenTok:!!document.getElementById('tenTok'),"
            "  tmeInfo:TME.info(),tenInfo:TEN.info(),"
            "  patNull:TEN.pat===null,"
            "  wave:TH.wave||null,"
            "  boxBg:m?[+m[1],+m[2],+m[3]]:null,"
            "  pxBlk"
            "};"
            "})()",
        )
        ok(
            not back['tmeCss'] and not back['tenTok'] and back['patNull']
            and back['tmeInfo']['on'] is False and back['tmeInfo']['rules'] == 0
            and back['tenInfo']['light'] is False and back['tenInfo']['canvas'] is False
            and back['wave'] != 'dark'
            and back['boxBg'] == [20, 22, 28]
            and back['pxBlk'][:3] == [0, 0, 0],
            'Switching back to Orbit night removes #tmeCss/#tenTok, unpatches canvas, resets TH.wave, and restores dark styles',
            back,
        )

        # ---- 8. Live kill-switches (UI.tmeX=false & UI.tenX=false) ----
        ks = J(
            R,
            "(()=>{"
            "TM_HOOKS.apply('chart');"
            "UI.tmeX=false;TME.build();"
            "const tmeOff={tmeCss:!!document.getElementById('tmeCss'),tmeInfo:TME.info(),tenLight:TEN.info().light,tenCv:TEN.info().canvas};"
            "UI.tmeX=true;TME.build();"
            "const tmeBack={tmeCss:!!document.getElementById('tmeCss'),rules:TME.info().rules};"
            "UI.tenX=false;TEN.sync();"
            "const tenOff={tenTok:!!document.getElementById('tenTok'),patNull:TEN.pat===null,tenLight:TEN.info().light,tmeCss:!!document.getElementById('tmeCss')};"
            "UI.tenX=true;TEN.sync();"
            "const tenBack={tenTok:!!document.getElementById('tenTok'),tenLight:TEN.info().light,tenCv:TEN.info().canvas};"
            "/* clean up probes */"
            "for(const id of['tmeProbeStyle','tmeDynStyle','tmeProbeHost']){const n=document.getElementById(id);if(n)n.remove()}"
            "TM_HOOKS.apply('orbit');"
            "return{tmeOff,tmeBack,tenOff,tenBack};"
            "})()",
        )
        ok(
            not ks['tmeOff']['tmeCss'] and ks['tmeOff']['tmeInfo']['on'] is False
            and ks['tmeOff']['tmeInfo']['rules'] == 0
            and ks['tmeOff']['tenLight'] is True and ks['tmeOff']['tenCv'] is True
            and ks['tmeBack']['tmeCss'] and ks['tmeBack']['rules'] > 100,
            'UI.tmeX=false disables style pass cleanly while TEN stays active; re-enabling rebuilds #tmeCss',
            {'off': ks['tmeOff'], 'back': ks['tmeBack']},
        )
        ok(
            not ks['tenOff']['tenTok'] and ks['tenOff']['patNull'] and ks['tenOff']['tenLight'] is False
            and ks['tenOff']['tmeCss'] is True
            and ks['tenBack']['tenTok'] and ks['tenBack']['tenLight'] is True and ks['tenBack']['tenCv'] is True,
            'UI.tenX=false disables canvas pass & #tenTok cleanly; re-enabling restores them',
            {'off': ks['tenOff'], 'back': ks['tenBack']},
        )

        pg.evaluate(WAIT_FRAMES)
        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_boot_light_theme(b, root):
    print('\n=== Run 2: Fresh boot directly in Chart paper (light theme) ===', flush=True)
    ctx, pg, R, logs = open_ctx(
        b,
        root,
        [make_ui_init('tme_r2', {'tmTheme': 'chart', 'dawLook': 'audiolab'})],
    )
    try:
        boot = J(
            R,
            "(()=>{"
            "const cFx=document.createElement('canvas');cFx.width=6;cFx.height=4;"
            "document.getElementById('fx').appendChild(cFx);"
            "const g=cFx.getContext('2d');g.fillStyle='#000000';g.fillRect(0,0,6,4);"
            "const px=[...g.getImageData(3,2,1,1).data];"
            "cFx.remove();"
            "return{"
            "  tmLight:document.documentElement.classList.contains('tm-light'),"
            "  tmeCss:!!document.getElementById('tmeCss'),"
            "  tenTok:!!document.getElementById('tenTok'),"
            "  tmeInfo:TME.info(),tenInfo:TEN.info(),"
            "  wave:TH.wave,"
            "  px"
            "};"
            "})()",
        )
        ok(
            boot['tmLight'] and boot['tmeCss'] and boot['tenTok']
            and boot['tmeInfo']['on'] is True and boot['tmeInfo']['rules'] > 100
            and boot['tenInfo']['light'] is True and boot['tenInfo']['canvas'] is True
            and boot['tenInfo']['theme'] == 'chart' and boot['tenInfo']['mode'] == 'light'
            and boot['wave'] == 'dark'
            and boot['px'][:3] == [250, 246, 238],
            'Fresh boot in Chart paper mounts #tmeCss + #tenTok and translates #fx canvas without manual theme switch',
            boot,
        )
        ok(len(logs) == 0, 'Run 2: zero console/page errors', logs)
    finally:
        ctx.close()


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            run_dark_to_light_lifecycle(b, root)
            run_boot_light_theme(b, root)
        finally:
            b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f", {len(FAIL)} FAILED" if FAIL else ""))
    if FAIL:
        for f in FAIL:
            print('  FAIL:', f)
        sys.exit(1)


if __name__ == '__main__':
    main()
