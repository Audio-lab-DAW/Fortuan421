#!/usr/bin/env python3
# for: task GEM-90
# target: task VSP (19 Dec 2026, v1.742: VST3 window button on loading/key-less specs; VST3 parameter panel layout, name/unit shortening and dial text-size classes; Mixer cable-lane 12 px grip gap; closed track-group frame in header column and no arrangement bar; VST3 quiet auto-scan, failed plug-in breakdown and Instruments tab effects hint; hidden Cortex tabs give and take no light)
"""Task VSP (Six reports in one block):
   - Run 1 — Default VSP enabled (UI.vspX unset/false, scale=100, xlt=false, pm=3):
     * API & CSS:
       - vspOn, vspName, vspVal, vspGroupBoxes, vspWhy, vspFails, vspFailHtml,
         vspAutoScan, vspIbHint, VSP_GAP (12), and window.VSP_HOOKS are defined.
       - vspOn() is true; VSP_HOOKS.stat() reports {scan, grip, autoScan, fail}.
       - <style id="vspCss"> is mounted with parameter-panel, group-frame, and
         #nbVst .vspf rules.
     * 1. Rail window button for loading / key-less VST3 specs (vrcHead):
       - vrcHead(t, keylessSp, 'inst') returns a .vrchb > button.vrcw[data-vrcwk=""]
         (disabled when !NBE.on, enabled when NBE.on=true).
       - Mounting a key-less VST3 instrument on the selected track and running renderFx()
         renders button.vrcw[data-vrcwk=""] visibly inside .dev.nbvdev > .devh.
       - Keyed VST3 specs still render data-vrcwk="<key>".
     * 2. VST3 parameter panel (vspName, vspVal, vrcUnitTxt, vrcCtl, paintCtl, layout):
       - vspName() keeps <=12-char names intact, abbreviates common DSP words (Filter->Flt,
         Frequency->Freq, Oscillator->Osc, Modulation->Mod, Envelope->Env, Release->Rel,
         Threshold->Thresh, Amount->Amt), shrinks middle words to initials while keeping
         first and last words ('Delay Time' vs 'Delay Time Ratio' -> 'Dly T. Ratio'), and
         truncates unshrinkable >12-char tokens to 11 chars + '…'.
       - vspVal() keeps <=7-char values intact, shortens verbose units (semitones->st,
         milliseconds->ms, seconds->s, percent->%, decibels->dB, hertz->Hz, octaves->oct,
         samples->smp, cents->ct), and condenses Left/Right + slashes when >9 chars.
       - Rendering a mocked keyed VST3 device with VRC.k populated renders .vrcs inside
         .dfs > .dfc > .vrcs:
         - .vrct has computed padding-left >= 56 px (58 px) and aligns on the same top row
           as .dfs > .dspr (when present).
         - Rendered dials show distinct 'Delay Time' and 'Dly T. Ratio' labels.
         - paintCtl() toggles vspL1 (8..10 chars), vspL2 (11..12 chars), and vspL3 (>12 chars)
           on .vrcs .kn[data-c^="fx:vrc:"], with monotonically smaller computed output font-size.
         - .vrcs .kn > output uses ellipsis/nowrap/overflow:hidden, and .krwMw is display:none.
     * 3. Mixer cable-lane grip gap (VSP_GAP = 12, cabGeo, cs2T, cabGrip):
       - Opening the Mixer with cables on sets VSP_HOOKS.stat().grip > 0.
       - .cabrz has height 7 px and (when G.over === 0) sits strictly below the channel
         bottoms and strictly above the cable jack circles (.cabsk).
       - Comparing UI.vspX=false vs UI.vspX=true without resizing confirms cabGeo().sy
         and cs2T() each increase by exactly VSP_GAP (12 px).
     * 4. Track groups closed frame in header column, no arrangement bar:
       - Grouping two tracks adds body.vspG and creates #hdrin > i.vspgb[aria-hidden="true"]
         enclosing the group header and all member rows (1 px solid border, 11 px radius,
         pointer-events:none), while suppressing border on legacy #hdrin > .tgbr.
       - tgCanvas() draws the 5% member tint (globalAlpha=0.05) and skips the arrangement
         vertical bar (no globalAlpha=0.9 stroke/fill).
       - Toggling UI.vspX=true + tgBrackets() removes .vspgb and body.vspG and restores
         the arrangement vertical bar in tgCanvas(); toggling back restores .vspgb + body.vspG.
     * 5. VST3 scan (vspWhy, vspFails, #nbVst .vspf, quiet nbVstScan, vspAutoScan, vspIbHint):
       - vspWhy() classifies Intel-only, slow, crash, and other errors; vspFails() strips .vst3.
       - nbVstOpen() inserts <details class="vspf"> after .nbvi naming Intel-only and Other
         failures with reasons, and strips 'Not opened: ...' from .nbvi on initial open.
       - Quiet nbVstScan() suppresses toasts when no new plug-ins are added, and toasts only
         newly added plug-ins when before.size > 0; manual nbVstScan() keeps normal toasts.
       - vspAutoScan() (via nbVbRefresh()) arms once (VSP.scan 0->1) with a 15000 ms timer
         and does not re-arm on a second refresh.
       - vspIbHint() updates #ibxHint in the Instruments browser when the VST3 plug-ins group
         is selected and VST3 effects exist, and restores the original hint on another group.
     * 6. Light engine: hidden Cortex tab controls give and take no light:
       - With Cortex loaded on the selected track, adding a lit button inside a hidden
         .phipg (visibility:hidden) produces zero extra light elements in #fxin > .lspL.
       - Switching Cortex to that tab (making it visibility:visible) causes the same lit
         button to emit light in #fxin > .lspL.
     * Zero console/page errors.
   - Run 2 — Off switch (UI.vspX = true):
     * vspOn() is false.
     * vrcHead() returns '' for key-less specs; vrcUnitTxt/vrcCtl skip vspVal/vspName.
     * Track groups create no .vspgb and do not set body.vspG; tgCanvas() draws the bar.
     * nbVstOpen() omits .vspf and keeps 'Not opened:' in .nbvi.
     * #ibxHint keeps its original text on the VST3 plug-ins group.
     * Zero console/page errors.
   python3 tools/ui-tests/taskVSP.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'window.VSP_HOOKS=' not in SRC
    or 'function vspOn(' not in SRC
    or 'function vspGroupBoxes(' not in SRC
    or 'function vspFailHtml(' not in SRC
    or 'function vspIbHint(' not in SRC
    or 'task VSP: every control, not only dial screens (Cortex tabs)' not in SRC
):
    print('task VSP is not in this index.html yet: nothing to test')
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
    "requestAnimationFrame(step)},30)})"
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
        "'typeof vspOn===\"function\"&&typeof vspGroupBoxes===\"function\"&&typeof vspFailHtml===\"function\"&&typeof window.VSP_HOOKS===\"object\"&&typeof renderFx===\"function\"'"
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
    for sc in init_scripts:
        pg.add_init_script(sc)
    attach_routes(pg, root)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)

    def R(code):
        return pg.evaluate("(c)=>AudioLab.run(c)", code)

    return ctx, pg, R, logs


def run_default(b, root):
    print('\n=== Run 1: Default task VSP enabled ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('vsp_r1')])
    try:
        # ---- API & CSS ----
        api = J(
            R,
            "(()=>{"
            "const st=document.getElementById('vspCss');"
            "const css=st?st.textContent:'';"
            "const stat=window.VSP_HOOKS&&window.VSP_HOOKS.stat();"
            "return{"
            "vspOn:vspOn(),"
            "gap:VSP_GAP,"
            "fns:['vspOn','vspName','vspVal','vspGroupBoxes','vspWhy','vspFails','vspFailHtml','vspAutoScan','vspIbHint'].every(k=>typeof eval(k)==='function'),"
            "hooks:!!(window.VSP_HOOKS&&typeof VSP_HOOKS.stat==='function'&&typeof VSP_HOOKS.name==='function'&&typeof VSP_HOOKS.val==='function'&&typeof VSP_HOOKS.boxes==='function'),"
            "stat,"
            "hasCss:!!st,"
            "cssRules:css.includes('.dfs:has(>.dfc>.vrcs)>.dspr')&&css.includes('padding-left:58px')&&css.includes('.vrcs .kn.vspL1>output')&&css.includes('body.vspG #hdrin>.tgbr')&&css.includes('#hdrin>.vspgb')&&css.includes('#nbVst .vspf')"
            "};"
            "})()",
        )
        ok(api['vspOn'] is True, 'VSP enabled by default (vspOn()===true)', api)
        ok(api['gap'] == 12, 'VSP_GAP is 12 px', api['gap'])
        ok(api['fns'] and api['hooks'], 'all VSP functions and VSP_HOOKS methods defined', api)
        ok(
            isinstance(api['stat'], dict)
            and all(k in api['stat'] for k in ('scan', 'grip', 'autoScan', 'fail')),
            'VSP_HOOKS.stat() exposes scan, grip, autoScan, fail',
            api['stat'],
        )
        ok(api['hasCss'] and api['cssRules'], '#vspCss mounted with all VSP layout/frame/scan rules')

        # ---- 1. Rail window button for loading / key-less VST3 specs ----
        p1 = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];"
            "const spNoKey={name:'LoadingSynth',vendor:'Acme',path:'/Library/Audio/Plug-Ins/VST3/LoadingSynth.vst3'};"
            "const spKey={name:'KeyedSynth',vendor:'Acme',path:'/Library/Audio/Plug-Ins/VST3/KeyedSynth.vst3',key:'vsp_k1'};"
            "const prevNbe=NBE.on;"
            "NBE.on=false;const hOff=vrcHead(t,spNoKey,'inst');"
            "NBE.on=true;const hOn=vrcHead(t,spNoKey,'inst');"
            "const hKey=vrcHead(t,spKey,'inst');"
            "UI.vspX=true;const hVspOff=vrcHead(t,spNoKey,'inst');UI.vspX=false;"
            "NBE.on=prevNbe;"
            "const origInst=JSON.parse(JSON.stringify(t.inst));"
            "selT=t.id;t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.vst3)),{preset:'vst3',gain:0,vst3:spNoKey});"
            "renderFx();"
            "const btn=document.querySelector('#fxin .dev.nbvdev .devh .vrchb button.vrcw[data-vrcwk=\"\"]');"
            "const rect=btn?btn.getBoundingClientRect():null;"
            "const title=btn?btn.title:'';"
            "const dis=btn?btn.disabled:null;"
            "t.inst=origInst;renderFx();"
            "return{hOff,hOn,hKey,hVspOff,hasBtn:!!btn,w:rect?rect.width:0,h:rect?rect.height:0,title,dis};"
            "})()",
        )
        ok(
            'class="vrcw"' in p1['hOff'] and 'data-vrcwk=""' in p1['hOff'] and ' disabled>' in p1['hOff'],
            'vrcHead renders disabled window button for key-less spec when 421Thalamus off',
            p1['hOff'],
        )
        ok(
            'class="vrcw"' in p1['hOn'] and 'data-vrcwk=""' in p1['hOn'] and ' disabled>' not in p1['hOn'],
            'vrcHead renders enabled window button for key-less spec when 421Thalamus on',
            p1['hOn'],
        )
        ok(
            'data-vrcwk="vsp_k1"' in p1['hKey'],
            'vrcHead keeps keyed data-vrcwk for loaded VST3 specs',
            p1['hKey'],
        )
        ok(p1['hVspOff'] == '', 'vrcHead returns empty for key-less spec when UI.vspX=true', p1['hVspOff'])
        ok(
            p1['hasBtn'] and p1['w'] > 0 and p1['h'] > 0 and p1['dis'] is True and 'window' in p1['title'].lower(),
            'key-less VST3 instrument renders visible .vrcw window button in .devh',
            p1,
        )

        # ---- 2. VST3 parameter panel: vspName, vspVal, layout, dial font-size classes ----
        p2_unit = J(
            R,
            "(()=>({"
            "short:vspName('Delay Time'),"
            "ratio:vspName('Delay Time Ratio'),"
            "fltFreq:vspName('Filter Frequency'),"
            "envRel:vspName('Envelope Release'),"
            "oscDet:vspName('Oscillator Detune'),"
            "thrAmt:vspName('Threshold Amount'),"
            "midShrink:vspName('Oscillator Pitch Modulation'),"
            "hardCut:vspName('Supercalifragilistic'),"
            "valShort:vspVal('120 Hz'),"
            "valSt:vspVal('24 semitones'),"
            "valMs:vspVal('120 milliseconds'),"
            "valSec:vspVal('3.5 seconds'),"
            "valPct:vspVal('100 percent'),"
            "valDb:vspVal('-6.0 decibels'),"
            "valHz:vspVal('440 hertz'),"
            "valOct:vspVal('2 octaves'),"
            "valSmp:vspVal('512 samples'),"
            "valCt:vspVal('+15 cents'),"
            "valStereo:vspVal('Left: 120 ms / Right: 240 ms')"
            "}))()",
        )
        ok(p2_unit['short'] == 'Delay Time', 'vspName keeps <=12-char name unchanged', p2_unit['short'])
        ok(
            p2_unit['ratio'] == 'Dly T. Ratio' and p2_unit['ratio'] != p2_unit['short'] and len(p2_unit['ratio']) <= 12,
            'vspName distinguishes Delay Time Ratio from Delay Time via abbreviation + middle-word initial',
            p2_unit['ratio'],
        )
        ok(
            p2_unit['fltFreq'] == 'Filter Freq'
            and p2_unit['envRel'] == 'Env Release'
            and p2_unit['oscDet'] == 'Osc Detune'
            and p2_unit['thrAmt'] == 'Thresh Amt',
            'vspName abbreviates standard DSP words and stops once length <= 12',
            {k: p2_unit[k] for k in ('fltFreq', 'envRel', 'oscDet', 'thrAmt')},
        )
        ok(
            p2_unit['midShrink'] == 'Osc P. Mod' and len(p2_unit['midShrink']) <= 12,
            'vspName shrinks middle words while keeping first and last words',
            p2_unit['midShrink'],
        )
        ok(
            len(p2_unit['hardCut']) == 12 and p2_unit['hardCut'].endswith('…'),
            'vspName truncates unshrinkable long single word to 11 chars + ellipsis',
            p2_unit['hardCut'],
        )
        ok(
            p2_unit['valShort'] == '120 Hz'
            and p2_unit['valSt'] == '24 st'
            and p2_unit['valMs'] == '120 ms'
            and p2_unit['valSec'] == '3.5 s'
            and p2_unit['valPct'] == '100 %'
            and p2_unit['valDb'] == '-6.0 dB'
            and p2_unit['valHz'] == '440 Hz'
            and p2_unit['valOct'] == '2 oct'
            and p2_unit['valSmp'] == '512 smp'
            and p2_unit['valCt'] == '+15 ct',
            'vspVal shortens verbose units cleanly',
            {k: p2_unit[k] for k in ('valSt', 'valMs', 'valSec', 'valPct', 'valDb', 'valHz', 'valOct', 'valSmp', 'valCt')},
        )
        ok(
            p2_unit['valStereo'] == 'L 120 ms R 240 ms',
            'vspVal condenses Left/Right and slashes for long stereo values',
            p2_unit['valStereo'],
        )

        # Render a real mocked VST3 device with parameter panel & check DOM/CSS/paintCtl
        R(
            "(()=>{"
            "window.__vspOrigDesk=window.audiolabDesktop;"
            "window.__vspOrigNbe={on:NBE.on,ready:NBE.ready,a:NBEP.a,w:NBEP.w};"
            "window.audiolabDesktop={nativeEngine:{"
            "  on:()=>()=>{},"
            "  start:async()=>({ok:true}),"
            "  stop:async()=>({ok:true}),"
            "  cmd:async(c)=>c==='plugvals'?({ok:true,same:true}):({ok:true})"
            "}};"
            "NBEP.a=null;NBEP.w=null;NBE.on=true;NBE.ready=false;"
            "const t=S.tracks[0];"
            "window.__vspOrigInst=JSON.parse(JSON.stringify(t.inst));"
            "selT=t.id;"
            "const key='vsp_panel_k1';"
            "const ps=["
            "  {id:1,n:'Delay Time',u:'',v:0.5,d:0.5,s:0,t:'50%'},"
            "  {id:2,n:'Delay Time Ratio',u:'',v:0.4,d:0.5,s:0,t:'-12.5 dB'},"
            "  {id:3,n:'Filter Frequency',u:'',v:0.6,d:0.5,s:0,t:'120.50 ms L'},"
            "  {id:4,n:'Oscillator Pitch Modulation',u:'',v:0.7,d:0.5,s:0,t:'Left: 120 ms / Right: 240 ms'}"
            "];"
            "const d={ps,pr:[{i:0,n:'Init'},{i:1,n:'Wide'}],by:new Map(ps.map(p=>[p.id,p])),v:new Map(ps.map(p=>[p.id,p.v])),t:new Map(ps.map(p=>[p.id,[p.v,p.t]]))};"
            "VRC.k.set(key,d);"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.vst3)),{preset:'vst3',gain:0,vst3:{name:'VspTestPlug',vendor:'Lab',path:'/Library/Audio/Plug-Ins/VST3/VspTestPlug.vst3',key}});"
            "renderFx();"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)
        p2_dom = J(
            R,
            "(()=>{"
            "const vrcs=document.querySelector('#fxin .vrcs[data-vrck=\"vsp_panel_k1\"]');"
            "if(!vrcs)return{present:false};"
            "const dfs=vrcs.closest('.dfs');"
            "const vrct=vrcs.querySelector(':scope>.vrct');"
            "const dspr=dfs&&dfs.querySelector(':scope>.dspr');"
            "const vrctCs=vrct?getComputedStyle(vrct):null;"
            "const dfsCs=dfs?getComputedStyle(dfs):null;"
            "const vrctR=vrct?vrct.getBoundingClientRect():null;"
            "const dsprR=dspr?dspr.getBoundingClientRect():null;"
            "const dials=[1,2,3,4].map(id=>{"
            "  const el=vrcs.querySelector('.kn[data-c=\"fx:vrc:vsp_panel_k1:'+id+'\"]');"
            "  if(!el)return{id,present:false};"
            "  const sp=el.querySelector(':scope>span');"
            "  const o=el.querySelector(':scope>output');"
            "  const ocs=o?getComputedStyle(o):null;"
            "  const mw=el.querySelector('.krwMw');"
            "  return{"
            "    id,present:true,"
            "    label:sp?sp.textContent:'',"
            "    out:o?o.textContent:'',"
            "    len:o?o.textContent.length:0,"
            "    l1:el.classList.contains('vspL1'),"
            "    l2:el.classList.contains('vspL2'),"
            "    l3:el.classList.contains('vspL3'),"
            "    fs:ocs?parseFloat(ocs.fontSize):0,"
            "    ellip:ocs?(ocs.textOverflow==='ellipsis'&&ocs.whiteSpace==='nowrap'&&ocs.overflowX==='hidden'):false,"
            "    mwHidden:!mw||getComputedStyle(mw).display==='none'"
            "  };"
            "});"
            "return{"
            "  present:true,hasDfs:!!dfs,dfsPos:dfsCs?dfsCs.position:'',"
            "  padL:vrctCs?parseFloat(vrctCs.paddingLeft):0,"
            "  hasDspr:!!dspr,"
            "  topDelta:vrctR&&dsprR?Math.abs(vrctR.top-dsprR.top):null,"
            "  dsprPos:dspr?getComputedStyle(dspr).position:'',"
            "  dials"
            "};"
            "})()",
        )
        ok(p2_dom.get('present') and p2_dom.get('hasDfs'), 'mocked VST3 device renders .dfs > .dfc > .vrcs panel', p2_dom)
        ok(
            p2_dom.get('dfsPos') == 'relative' and p2_dom.get('padL', 0) >= 56,
            'VST3 .dfs is position:relative and .vrct has 58 px left padding for .dspr',
            {'dfsPos': p2_dom.get('dfsPos'), 'padL': p2_dom.get('padL')},
        )
        if p2_dom.get('hasDspr'):
            ok(
                p2_dom['dsprPos'] == 'absolute' and p2_dom['topDelta'] is not None and p2_dom['topDelta'] <= 4,
                '.dspr sits inline on the same top row as .vrct',
                {'dsprPos': p2_dom['dsprPos'], 'topDelta': p2_dom['topDelta']},
            )
        dials = {d['id']: d for d in p2_dom.get('dials', [])}
        ok(
            all(dials.get(i, {}).get('present') for i in (1, 2, 3, 4)),
            'all 4 mocked VST3 parameter dials rendered',
            dials,
        )
        ok(
            dials[1]['label'] == 'Delay Time'
            and dials[2]['label'] == 'Dly T. Ratio'
            and dials[3]['label'] == 'Filter Freq'
            and dials[4]['label'] == 'Osc P. Mod',
            'vrcCtl applies vspName to rendered dial labels (distinct Delay Time vs Dly T. Ratio)',
            {i: dials[i]['label'] for i in (1, 2, 3, 4)},
        )
        ok(
            not (dials[1]['l1'] or dials[1]['l2'] or dials[1]['l3'])
            and (dials[2]['l1'] and not dials[2]['l2'] and not dials[2]['l3'])
            and (dials[3]['l2'] and not dials[3]['l1'] and not dials[3]['l3'])
            and (dials[4]['l3'] and not dials[4]['l1'] and not dials[4]['l2']),
            'paintCtl applies exact length classes (none / vspL1 / vspL2 / vspL3) on VST3 dials',
            {i: (dials[i]['out'], dials[i]['len'], dials[i]['l1'], dials[i]['l2'], dials[i]['l3']) for i in (1, 2, 3, 4)},
        )
        ok(
            dials[1]['fs'] > dials[2]['fs'] > dials[3]['fs'] > dials[4]['fs'] > 0,
            'dial output font-size shrinks monotonically across base -> vspL1 -> vspL2 -> vspL3',
            [dials[i]['fs'] for i in (1, 2, 3, 4)],
        )
        ok(
            all(dials[i]['ellip'] and dials[i]['mwHidden'] for i in (1, 2, 3, 4)),
            'VST3 dial outputs clip with ellipsis/nowrap and hide .krwMw',
            {i: (dials[i]['ellip'], dials[i]['mwHidden']) for i in (1, 2, 3, 4)},
        )
        # Restore track 0 instrument before Mixer / Groups tests
        R(
            "(()=>{"
            "VRC.k.delete('vsp_panel_k1');"
            "S.tracks[0].inst=window.__vspOrigInst;"
            "delete window.__vspOrigInst;"
            "if(window.__vspOrigDesk===undefined)delete window.audiolabDesktop;else window.audiolabDesktop=window.__vspOrigDesk;"
            "NBE.on=window.__vspOrigNbe.on;NBE.ready=window.__vspOrigNbe.ready;"
            "NBEP.a=window.__vspOrigNbe.a;NBEP.w=window.__vspOrigNbe.w;"
            "delete window.__vspOrigDesk;delete window.__vspOrigNbe;"
            "renderFx();"
            "})()"
        )

        # ---- 3. Mixer cable-lane grip gap (VSP_GAP = 12) ----
        R(
            "(()=>{"
            "openMixer();"
            "mxsSet('cab',true);"
            "cabDraw();"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)
        p3 = J(
            R,
            "(()=>{"
            "const w=document.getElementById('mixWin');"
            "if(!w||w.hidden)return{open:false};"
            "cabDraw();"
            "const gp=w.querySelector('.cabrz');"
            "const mxs=[...w.querySelectorAll('.mxs .mx[data-id]')];"
            "const sks=[...w.querySelectorAll('.mxs svg.cabs circle.cabsk')];"
            "const chBot=mxs.reduce((m,el)=>Math.max(m,el.getBoundingClientRect().bottom),-1e9);"
            "const gpR=gp?gp.getBoundingClientRect():null;"
            "const jackTop=sks.length?sks.reduce((m,el)=>Math.min(m,el.getBoundingClientRect().top),1e9):null;"
            "const gOn=cabGeo(),tOn=cs2T();"
            "UI.vspX=true;const gOff=cabGeo(),tOff=cs2T();UI.vspX=false;"
            "const over=CAB&&CAB.G?CAB.G.over:null;"
            "return{"
            "  open:true,gripStat:VSP_HOOKS.stat().grip,hasGp:!!gp,"
            "  gpH:gpR?gpR.height:0,gpTop:gpR?gpR.top:0,gpBot:gpR?gpR.bottom:0,"
            "  chBot,jackTop,over,"
            "  syDelta:gOn&&gOff?(gOn.sy-gOff.sy):null,"
            "  cs2Delta:tOn-tOff"
            "};"
            "})()",
        )
        ok(p3.get('open') and p3.get('hasGp') and p3.get('gripStat', 0) > 0, 'Mixer cable grip rendered and VSP grip counter incremented', p3)
        ok(
            p3.get('syDelta') == 12 and p3.get('cs2Delta') == 12,
            'cabGeo().sy and cs2T() each add VSP_GAP (12 px) when VSP is enabled',
            {'syDelta': p3.get('syDelta'), 'cs2Delta': p3.get('cs2Delta')},
        )
        if p3.get('over') == 0 and p3.get('jackTop') is not None:
            ok(
                abs(p3['gpH'] - 7.0) <= 1.5
                and p3['gpTop'] >= p3['chBot'] - 1.5
                and p3['gpBot'] <= p3['jackTop'] + 1.5,
                'cable-lane grip (7 px) sits inside the gap below channels and above cable jacks',
                {'gpH': p3['gpH'], 'chBot': p3['chBot'], 'gpTop': p3['gpTop'], 'gpBot': p3['gpBot'], 'jackTop': p3['jackTop']},
            )
        # Close Mixer cleanly
        R("(()=>{const w=document.getElementById('mixWin');if(w)w.hidden=true;mxsSet('cab',false)})()")

        # ---- 4. Track groups: closed frame in header column, no bar in arrangement ----
        R(
            "(()=>{"
            "while(S.tracks.length<2)S.tracks.push(mkTrack('inst','saw','Track '+(S.tracks.length+1)));"
            "groupTracks([S.tracks[0],S.tracks[1]]);"
            "renderHeaders();tgBrackets();"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)
        p4 = J(
            R,
            "(()=>{"
            "const g=S.tracks.find(t=>t.kind==='group');"
            "const mems=g?grpMembers(g,true):[];"
            "const boxes=[...hdrin.querySelectorAll(':scope>.vspgb')];"
            "const b0=boxes[0];"
            "const gh=g&&hdrin.querySelector('.hdr[data-id=\"'+g.id+'\"]');"
            "const lastM=mems.length&&hdrin.querySelector('.hdr[data-id=\"'+mems[mems.length-1].id+'\"]');"
            "const br=hdrin.querySelector(':scope>.tgbr');"
            "const hr=hdrin.getBoundingClientRect();"
            "const bR=b0?b0.getBoundingClientRect():null;"
            "const gR=gh?gh.getBoundingClientRect():null;"
            "const mR=lastM?lastM.getBoundingClientRect():null;"
            "const bCs=b0?getComputedStyle(b0):null;"
            "const brCs=br?getComputedStyle(br):null;"
            "const probeCanvas=()=>{"
            "  const alphas=[];"
            "  const ctx={globalAlpha:1,fillStyle:'',save(){},restore(){},beginPath(){},fill(){alphas.push(this.globalAlpha)},fillRect(){alphas.push(this.globalAlpha)},roundRect(){},rect(){}};"
            "  tgCanvas(ctx,1200,600);"
            "  return{tint:alphas.filter(a=>Math.abs(a-0.05)<1e-6).length,bars:alphas.filter(a=>Math.abs(a-0.9)<1e-6).length};"
            "};"
            "const cvOn=probeCanvas();"
            "const bodyOn=document.body.classList.contains('vspG');"
            "UI.vspX=true;tgBrackets();"
            "const boxesOff=hdrin.querySelectorAll(':scope>.vspgb').length;"
            "const bodyOff=document.body.classList.contains('vspG');"
            "const cvOff=probeCanvas();"
            "UI.vspX=false;tgBrackets();"
            "const boxesBack=hdrin.querySelectorAll(':scope>.vspgb').length;"
            "const bodyBack=document.body.classList.contains('vspG');"
            "if(g)ungroup(g);renderHeaders();tgBrackets();"
            "return{"
            "  hasGrp:!!g,boxCnt:boxes.length,bodyOn,aria:b0?b0.getAttribute('aria-hidden'):null,"
            "  topD:bR&&gR?Math.abs(bR.top-gR.top):null,"
            "  botD:bR&&mR?Math.abs(bR.bottom-mR.bottom):null,"
            "  leftD:bR&&gR?Math.abs(bR.left-gR.left):null,"
            "  rightD:bR?Math.abs(bR.right-hr.right):null,"
            "  borderW:bCs?bCs.borderTopWidth:'',radius:bCs?bCs.borderTopLeftRadius:'',pe:bCs?bCs.pointerEvents:'',"
            "  tgbrBorderW:brCs?brCs.borderTopWidth:null,"
            "  cvOn,cvOff,boxesOff,bodyOff,boxesBack,bodyBack"
            "};"
            "})()",
        )
        ok(
            p4['hasGrp'] and p4['boxCnt'] == 1 and p4['bodyOn'] is True and p4['aria'] == 'true',
            'track group adds body.vspG and creates one aria-hidden .vspgb frame in #hdrin',
            p4,
        )
        ok(
            p4['topD'] is not None and p4['topD'] <= 2.5
            and p4['botD'] is not None and p4['botD'] <= 2.5
            and p4['leftD'] is not None and p4['leftD'] <= 2.5
            and p4['rightD'] is not None and p4['rightD'] <= 3.5,
            '.vspgb frame encloses the group header and all member rows inside #hdrin',
            {k: p4[k] for k in ('topD', 'botD', 'leftD', 'rightD')},
        )
        ok(
            p4['borderW'] == '1px' and p4['radius'] == '11px' and p4['pe'] == 'none',
            '.vspgb uses 1 px border, 11 px radius, and pointer-events:none',
            {k: p4[k] for k in ('borderW', 'radius', 'pe')},
        )
        if p4['tgbrBorderW'] is not None:
            ok(p4['tgbrBorderW'] == '0px', 'legacy .tgbr border suppressed under body.vspG', p4['tgbrBorderW'])
        ok(
            p4['cvOn']['tint'] >= 1 and p4['cvOn']['bars'] == 0,
            'tgCanvas keeps 5% group tint and draws no vertical bar in arrangement when VSP is on',
            p4['cvOn'],
        )
        ok(
            p4['boxesOff'] == 0 and p4['bodyOff'] is False and p4['cvOff']['bars'] >= 1,
            'UI.vspX=true removes .vspgb and body.vspG and restores the arrangement bar in tgCanvas',
            {'boxesOff': p4['boxesOff'], 'bodyOff': p4['bodyOff'], 'cvOff': p4['cvOff']},
        )
        ok(
            p4['boxesBack'] == 1 and p4['bodyBack'] is True,
            're-enabling VSP restores .vspgb frame and body.vspG',
            {'boxesBack': p4['boxesBack'], 'bodyBack': p4['bodyBack']},
        )

        # ---- 5. VST3 scan: failure breakdown, quiet scan, auto-scan, IBX Instruments hint ----
        p5_fail = J(
            R,
            "(()=>{"
            "const prevList=NBV.list;"
            "const whys={"
            "  intel1:vspWhy('built for x86_64 only'),"
            "  intel2:vspWhy('not built for current architecture'),"
            "  slow:vspWhy('took longer than 15 s'),"
            "  crash:vspWhy('helper crashed'),"
            "  other:vspWhy('missing symbol')"
            "};"
            "NBV.list={"
            "  at:Date.now(),"
            "  plugins:[{name:'MockVstInst',vendor:'Lab',uid:'u1',path:'/p/MockVstInst.vst3',instrument:true,effect:false},"
            "           {name:'MockVstEq',vendor:'Lab',uid:'u2',path:'/p/MockVstEq.vst3',instrument:false,effect:true},"
            "           {name:'MockVstRev',vendor:'Lab',uid:'u3',path:'/p/MockVstRev.vst3',instrument:false,effect:true}],"
            "  bad:['OldIntel.vst3: built for x86_64 only','SlowPlug.vst3: took longer than 15 s','CrashPlug.vst3: process crashed']"
            "};"
            "const fails=vspFails();"
            "const failStat=VSP_HOOKS.stat().fail;"
            "nbVstOpen();"
            "const m=document.getElementById('nbVst');"
            "const nbvi=m&&m.querySelector('.nbvi');"
            "const det=m&&m.querySelector('details.vspf');"
            "const sum=det&&det.querySelector('summary');"
            "const out={"
            "  whys,fails,failStat,"
            "  hasDet:!!det,"
            "  afterInfo:!!(nbvi&&nbvi.nextElementSibling===det),"
            "  sumTxt:sum?sum.textContent:'',"
            "  detTxt:det?det.textContent:'',"
            "  nbviTxt:nbvi?nbvi.textContent:''"
            "};"
            "if(m)m.remove();"
            "NBV.list=prevList;"
            "return out;"
            "})()",
        )
        ok(
            p5_fail['whys'] == {'intel1': 'intel', 'intel2': 'intel', 'slow': 'slow', 'crash': 'crash', 'other': 'other'},
            'vspWhy classifies intel, slow, crash, and other scan failures',
            p5_fail['whys'],
        )
        ok(
            p5_fail['failStat'] == 3
            and [f['n'] for f in p5_fail['fails']] == ['OldIntel', 'SlowPlug', 'CrashPlug']
            and [f['why'] for f in p5_fail['fails']] == ['intel', 'slow', 'crash'],
            'vspFails strips .vst3 extension and maps each bundle reason',
            p5_fail['fails'],
        )
        ok(
            p5_fail['hasDet'] and p5_fail['afterInfo']
            and p5_fail['sumTxt'] == '3 plug-ins could not be opened'
            and 'Intel only (1)' in p5_fail['detTxt'] and 'OldIntel' in p5_fail['detTxt']
            and 'Other (2)' in p5_fail['detTxt']
            and 'SlowPlug' in p5_fail['detTxt'] and 'took too long to open' in p5_fail['detTxt']
            and 'CrashPlug' in p5_fail['detTxt'] and 'crashed while opening' in p5_fail['detTxt']
            and 'Not opened:' not in p5_fail['nbviTxt'],
            'nbVstOpen inserts .vspf breakdown after .nbvi and strips duplicate Not opened text',
            {'sum': p5_fail['sumTxt'], 'nbvi': p5_fail['nbviTxt']},
        )

        # Quiet scan vs manual scan + auto-scan one-shot gate
        p5_scan = pg.evaluate(
            """async()=>{return JSON.parse(await AudioLab.run(`(async()=>{
              const origDesk=window.audiolabDesktop,origNbe={on:NBE.on,ready:NBE.ready,a:NBEP.a,w:NBEP.w};
              const origList=NBV.list,origToast=toast,origScanFlag=VSP.scan,origST=window.setTimeout;
              let bundles=[
                {ok:true,path:'/p/A.vst3',plugins:[{name:'PlugA',vendor:'V',uid:'1',instrument:true,effect:false}]}
              ];
              window.audiolabDesktop={nativeEngine:{
                on:()=>()=>{},
                start:async()=>({ok:true}),
                stop:async()=>({ok:true}),
                cmd:async(c)=>c==='plugins'?({ok:true,bundles}):({ok:true})
              }};
              NBEP.a=null;NBEP.w=null;NBE.on=true;NBE.ready=true;
              NBV.list={at:Date.now(),plugins:[{name:'PlugA',vendor:'V',uid:'1',path:'/p/A.vst3',instrument:true,effect:false}],bad:[]};
              const toasts=[];
              toast=function(msg){toasts.push(String(msg))};
              const s0=VSP_HOOKS.stat().scan;
              VSP.quiet=true;await nbVstScan();VSP.quiet=false;
              const tSame=toasts.slice();const s1=VSP_HOOKS.stat().scan;
              toasts.length=0;
              bundles=[
                {ok:true,path:'/p/A.vst3',plugins:[{name:'PlugA',vendor:'V',uid:'1',instrument:true,effect:false}]},
                {ok:true,path:'/p/B.vst3',plugins:[{name:'BrandNewSynth',vendor:'V',uid:'2',instrument:true,effect:false}]}
              ];
              VSP.quiet=true;await nbVstScan();VSP.quiet=false;
              const tNew=toasts.slice();const s2=VSP_HOOKS.stat().scan;
              toasts.length=0;
              await nbVstScan();
              const tMan=toasts.slice();const s3=VSP_HOOKS.stat().scan;
              /* vspAutoScan one-shot gate via nbVbRefresh */
              const timers=[];
              window.setTimeout=function(fn,ms){timers.push(ms);return 0};
              VSP.scan=0;
              nbVbRefresh();
              const autoAfter1=VSP_HOOKS.stat().autoScan;
              const timersAfter1=timers.slice();
              nbVbRefresh();
              const timersAfter2=timers.slice();
              window.setTimeout=origST;
              toast=origToast;
              VSP.scan=origScanFlag;
              NBV.list=origList;try{nbVbSync()}catch(e){}
              if(origDesk===undefined)delete window.audiolabDesktop;else window.audiolabDesktop=origDesk;
              NBE.on=origNbe.on;NBE.ready=origNbe.ready;NBEP.a=origNbe.a;NBEP.w=origNbe.w;
              return JSON.stringify({s0,s1,s2,s3,tSame,tNew,tMan,autoAfter1,timersAfter1,timersAfter2});
            })()`))}"""
        )
        ok(
            p5_scan['tSame'] == [] and p5_scan['s1'] == p5_scan['s0'] + 1,
            'quiet nbVstScan emits zero toasts when no new VST3 plug-ins were added',
            {'tSame': p5_scan['tSame'], 's0': p5_scan['s0'], 's1': p5_scan['s1']},
        )
        ok(
            len(p5_scan['tNew']) == 1
            and '1 new VST3 plug-in found: BrandNewSynth.' == p5_scan['tNew'][0]
            and p5_scan['s2'] == p5_scan['s1'] + 1,
            'quiet nbVstScan toasts only newly added plug-ins when list grows',
            p5_scan['tNew'],
        )
        ok(
            len(p5_scan['tMan']) >= 2
            and any('Looking for VST3' in x for x in p5_scan['tMan'])
            and any('2 VST3 plug-ins found' in x for x in p5_scan['tMan'])
            and p5_scan['s3'] == p5_scan['s2'] + 1,
            'manual nbVstScan keeps normal progress and summary toasts',
            p5_scan['tMan'],
        )
        ok(
            p5_scan['autoAfter1'] == 1
            and 15000 in p5_scan['timersAfter1']
            and len(p5_scan['timersAfter2']) == len(p5_scan['timersAfter1']),
            'vspAutoScan schedules one 15 s quiet refresh per 421Thalamus start and does not re-arm',
            {k: p5_scan[k] for k in ('autoAfter1', 'timersAfter1', 'timersAfter2')},
        )

        # Instruments tab #ibxHint for VST3 effects
        p5_ib = J(
            R,
            "(()=>{"
            "const prevList=NBV.list;"
            "NBV.list={"
            "  at:Date.now(),"
            "  plugins:["
            "    {name:'MockVstInst',vendor:'Lab',uid:'u1',path:'/p/MockVstInst.vst3',instrument:true,effect:false},"
            "    {name:'MockVstEq',vendor:'Lab',uid:'u2',path:'/p/MockVstEq.vst3',instrument:false,effect:true},"
            "    {name:'MockVstRev',vendor:'Lab',uid:'u3',path:'/p/MockVstRev.vst3',instrument:false,effect:true}"
            "  ],bad:[]"
            "};"
            "nbVbSync();"
            "openBrowser();"
            "const h=document.getElementById('ibxHint');"
            "const gi=IBGR().findIndex(g=>g[0]===NBVB.grp);"
            "DSB.cat=gi;dsB1List();"
            "const onVst=h?h.textContent:'';"
            "DSB.cat=0;dsB1List();"
            "const onOther=h?h.textContent:'';"
            "const orig0=h?h._vsp0:'';"
            "$('#ib').hidden=true;"
            "NBV.list=prevList;nbVbSync();"
            "return{hasHint:!!h,gi,onVst,onOther,orig0};"
            "})()",
        )
        ok(
            p5_ib['hasHint'] and p5_ib['gi'] >= 0
            and p5_ib['onVst'] == 'VST3 effects (2, such as MockVstEq, MockVstRev) are in the Effects tab',
            'Instruments tab VST3 group shows #ibxHint pointing to VST3 effects in the Effects tab',
            p5_ib['onVst'],
        )
        ok(
            p5_ib['onOther'] == p5_ib['orig0'] and 'Effects tab' not in p5_ib['onOther'],
            'switching away from VST3 group restores original #ibxHint text',
            {'onOther': p5_ib['onOther'], 'orig0': p5_ib['orig0']},
        )

        # ---- 6. Light engine: hidden Cortex tab controls give and take no light ----
        R(
            "(()=>{"
            "const t=S.tracks[0];"
            "window.__vspOrigInst6=JSON.parse(JSON.stringify(t.inst));"
            "selT=t.id;"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.cortex)),{preset:'cortex'});"
            "renderFx();"
            "try{window.LSP_HOOKS&&LSP_HOOKS.refresh()}catch(e){}"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)
        p6_setup = J(
            R,
            "(()=>{"
            "const d=document.querySelector('#fxin .dev .phid');"
            "if(!d)return{hasPhid:false};"
            "const p0=d.querySelector('.phipg[data-phpg=\"0\"]');"
            "const p3=d.querySelector('.phipg[data-phpg=\"3\"]');"
            "const t3=d.querySelector('[data-phtab=\"3\"]');"
            "if(!p0||!p3||!t3)return{hasPhid:true,hasPages:false};"
            "const btn=document.createElement('button');"
            "btn.type='button';btn.id='vspTestLamp';btn.textContent='Lamp';"
            "btn.style.cssText='width:36px;height:24px;border-radius:6px;background:#4c8dff;border:0;flex:none';"
            "p3.prepend(btn);"
            "try{LSP_HOOKS.refresh()}catch(e){}"
            "return{hasPhid:true,hasPages:true,hiddenVis:p3.checkVisibility?p3.checkVisibility({visibilityProperty:true}):null};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        p6_off = J(
            R,
            "(()=>{"
            "const lay=document.querySelector('#fxin>.lspL');"
            "const snap=lay?[...lay.querySelectorAll('.lspG,.lspO')].map(el=>el.style.cssText):[];"
            "const btn=document.getElementById('vspTestLamp');"
            "if(btn){btn.classList.add('on');btn.setAttribute('aria-pressed','true');}"
            "try{LSP_HOOKS.refresh()}catch(e){}"
            "return{hasLay:!!lay,snap};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        p6_hidden_on = J(
            R,
            "(()=>{"
            "const lay=document.querySelector('#fxin>.lspL');"
            "const snap=lay?[...lay.querySelectorAll('.lspG,.lspO')].map(el=>el.style.cssText):[];"
            "const t3=document.querySelector('#fxin .dev .phid [data-phtab=\"3\"]');"
            "if(t3)t3.click();"
            "const p3=document.querySelector('#fxin .dev .phid .phipg[data-phpg=\"3\"]');"
            "try{LSP_HOOKS.refresh()}catch(e){}"
            "return{snap,shownVis:p3&&p3.checkVisibility?p3.checkVisibility({visibilityProperty:true}):null};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        p6_shown_on = J(
            R,
            "(()=>{"
            "const lay=document.querySelector('#fxin>.lspL');"
            "const snap=lay?[...lay.querySelectorAll('.lspG,.lspO')].map(el=>el.style.cssText):[];"
            "const btn=document.getElementById('vspTestLamp');"
            "if(btn){btn.classList.remove('on');btn.setAttribute('aria-pressed','false');}"
            "try{LSP_HOOKS.refresh()}catch(e){}"
            "return{snap};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        p6_shown_off = J(
            R,
            "(()=>{"
            "const lay=document.querySelector('#fxin>.lspL');"
            "const snap=lay?[...lay.querySelectorAll('.lspG,.lspO')].map(el=>el.style.cssText):[];"
            "const btn=document.getElementById('vspTestLamp');if(btn)btn.remove();"
            "S.tracks[0].inst=window.__vspOrigInst6;delete window.__vspOrigInst6;renderFx();"
            "try{LSP_HOOKS.refresh()}catch(e){}"
            "return{snap};"
            "})()",
        )
        ok(
            p6_setup.get('hasPhid') and p6_setup.get('hasPages')
            and p6_setup.get('hiddenVis') is False and p6_hidden_on.get('shownVis') is True,
            'Cortex inactive tab has visibility:hidden (checkVisibility=false) and becomes visible on tab click',
            {'setup': p6_setup, 'shownVis': p6_hidden_on.get('shownVis')},
        )
        ok(
            p6_off.get('hasLay') and p6_off['snap'] == p6_hidden_on['snap'],
            'lit control inside hidden Cortex tab emits zero light into #fxin > .lspL',
            {'offLen': len(p6_off['snap']), 'hiddenOnLen': len(p6_hidden_on['snap'])},
        )
        ok(
            p6_shown_on['snap'] != p6_shown_off['snap'] and len(p6_shown_on['snap']) > len(p6_shown_off['snap']),
            'same lit control emits light once its Cortex tab becomes active',
            {'shownOnLen': len(p6_shown_on['snap']), 'shownOffLen': len(p6_shown_off['snap'])},
        )

        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_vsp_off(b, root):
    print('\n=== Run 2: Off switch (UI.vspX = true) ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('vsp_r2', {'vspX': True})])
    try:
        res = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];"
            "const spNoKey={name:'LoadingSynth',path:'/p/LoadingSynth.vst3'};"
            "const headOff=vrcHead(t,spNoKey,'inst');"
            "const p={id:1,n:'Delay Time Ratio',u:'milliseconds',v:0.5,d:0.5,s:0,t:'120 milliseconds'};"
            "const d={ps:[p],pr:[],by:new Map([[1,p]]),v:new Map([[1,0.5]]),t:new Map([[1,[0.5,'120 milliseconds']]])};"
            "const unitOff=vrcUnitTxt(d,p,0.5);"
            "const ctlHtml=vrcCtl('vsp_off_k',d,p,'Delay Time Ratio');"
            "while(S.tracks.length<2)S.tracks.push(mkTrack('inst','saw','Track '+(S.tracks.length+1)));"
            "groupTracks([S.tracks[0],S.tracks[1]]);renderHeaders();tgBrackets();"
            "const grpBoxes=hdrin.querySelectorAll(':scope>.vspgb').length;"
            "const bodyG=document.body.classList.contains('vspG');"
            "const alphas=[];"
            "tgCanvas({globalAlpha:1,fillStyle:'',save(){},restore(){},beginPath(){},fill(){alphas.push(this.globalAlpha)},fillRect(){alphas.push(this.globalAlpha)},roundRect(){},rect(){}},1200,600);"
            "const barDraws=alphas.filter(a=>Math.abs(a-0.9)<1e-6).length;"
            "const g=S.tracks.find(x=>x.kind==='group');if(g)ungroup(g);renderHeaders();tgBrackets();"
            "const prevList=NBV.list;"
            "NBV.list={at:Date.now(),plugins:[{name:'MockVstInst',vendor:'Lab',uid:'u1',path:'/p/MockVstInst.vst3',instrument:true,effect:false},{name:'MockVstEq',vendor:'Lab',uid:'u2',path:'/p/MockVstEq.vst3',instrument:false,effect:true}],bad:['OldIntel.vst3: built for x86_64 only']};"
            "nbVstOpen();"
            "const m=document.getElementById('nbVst');"
            "const hasVspf=!!(m&&m.querySelector('.vspf'));"
            "const nbviTxt=m&&m.querySelector('.nbvi')?m.querySelector('.nbvi').textContent:'';"
            "if(m)m.remove();"
            "nbVbSync();openBrowser();"
            "const h=document.getElementById('ibxHint');"
            "DSB.cat=IBGR().findIndex(x=>x[0]===NBVB.grp);dsB1List();"
            "const hintTxt=h?h.textContent:'';"
            "const origHint=h?h._vsp0:'';"
            "$('#ib').hidden=true;NBV.list=prevList;nbVbSync();"
            "return{vspOn:vspOn(),headOff,unitOff,ctlHtml,grpBoxes,bodyG,barDraws,hasVspf,nbviTxt,hintTxt,origHint};"
            "})()",
        )
        ok(res['vspOn'] is False, 'Run 2: vspOn() is false when UI.vspX=true', res['vspOn'])
        ok(res['headOff'] == '', 'Run 2: vrcHead omits window button for key-less spec', res['headOff'])
        ok(
            res['unitOff'] == '120 milliseconds' and 'Dly T. Ratio' not in res['ctlHtml'],
            'Run 2: vrcUnitTxt and vrcCtl bypass vspVal and vspName when UI.vspX=true',
            {'unitOff': res['unitOff']},
        )
        ok(
            res['grpBoxes'] == 0 and res['bodyG'] is False and res['barDraws'] >= 1,
            'Run 2: track groups omit .vspgb and body.vspG and draw the arrangement bar',
            {'grpBoxes': res['grpBoxes'], 'bodyG': res['bodyG'], 'barDraws': res['barDraws']},
        )
        ok(
            res['hasVspf'] is False and 'Not opened:' in res['nbviTxt'],
            'Run 2: nbVstOpen omits .vspf and keeps base Not opened text',
            {'hasVspf': res['hasVspf'], 'nbviTxt': res['nbviTxt']},
        )
        ok(
            res['hintTxt'] == res['origHint'] and 'Effects tab' not in res['hintTxt'],
            'Run 2: #ibxHint keeps original text when UI.vspX=true',
            res['hintTxt'],
        )
        ok(len(logs) == 0, 'Run 2: zero console/page errors', logs)
    finally:
        ctx.close()


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            run_default(b, root)
            run_vsp_off(b, root)
        finally:
            b.close()
    print(f"\n=== task VSP: {N[0] - len(FAIL)}/{N[0]} passed ===", flush=True)
    if FAIL:
        print("FAILURES:", FAIL, flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
