#!/usr/bin/env python3
# for: task GEM-96
# target: task MRN (16–17 Dec 2026: modulation rings on knobs and strips on sliders vb/cs/fd/tv/hb — base-value display & drag, outer ring arc/value dot/depth handle, slider external CSS anchor strip & inside .near fallback, depth handle drag / Shift fine drag / Cmd/Ctrl drag anywhere / floating % badge / double-click flip + Undo, MOD.map guard, multi-modulator sum & open-editor UI.mdEd priority, stepped-param drift guard, 600 ms stale expiry, VE_HOOKS.rep live sounding value, MRN_HOOKS, route/modulator cleanup via mrnClear, and UI.mrnOff kill switch)
"""Task MRN (Modulation Rings & Depth Handles on Controls):
   - Run 1 — Default task MRN enabled (UI.mrnOff unset/false, scale=100, xlt=false, pm=3):
     * API, Hooks & Stylesheet:
       - All MRN globals, constants (MRN, MRN_ANC, MRN_TR), helpers (mrnOff, mrnExt,
         mrnBuild, mrnPidOf, mrnGet, mrnRoute, mrnEnd, mrnArc, mrnDraw, mrnClear), and
         window.MRN_HOOKS ({stat, build}) are defined.
       - mrnOff() === false; MRN_TR covers vb, cs, fd, tv, hb; #mrnCss is mounted in <head>.
     * Pure Unit Logic:
       - mrnExt(): bipolar/unipolar lfo & rnd + amt scaling, unipolar/bipolar steps,
         inverted/non-inverted side, and env + amt scaling.
       - mrnArc(): empty below 0.4 deg, large-arc flag 0 for <=180 deg and 1 for >180 deg.
       - mrnRoute(): picks first route by default and prefers route whose modulator is open
         in UI.mdEd.
       - mrnEnd(): uses dominant extent x (x1=+1 for bipolar LFO, x0=-1 for inverted Sidechain),
         returns unclamped raw and clamped end in [0, 1].
     * mrnBuild(), Multi-Modulator Summing, Stepped Drift Guard & 600 ms Staleness:
       - Disabled modulators (m.off) and macro targets (x:*) are excluded from MRN.by.
       - Multiple active modulators targeting the same pid sum E.lo/E.hi and record both
         routes in E.rs with colour from the first modulator; MRN_HOOKS.stat() reports targets.
       - Stepped-parameter drift guard syncs r.last to quantized e.spec.n(e.get()).
       - 600 ms stale expiry: aging MRN.t past 600 ms causes mrnGet() to clear MRN.by and
         return null; MRN_HOOKS.build() rebuilds it.
     * Knob (kn) Base-Value Painting, Ring Geometry & VE_HOOKS.rep:
       - Deterministic triangle LFO (syn=false, hz=0, ph=0.375 -> modVal=+0.5) on filter freq
         with base b=0.50, depth d=0.40 yields distinct lo=0.10, b=0.50, v=0.70, hi=h=0.90.
       - paintCtl() adds .mrnOn and --mrnC, draws .mrnR/.mrnV/.mrnH inside SVG, keeps knob
         .kv/.ki/<output> on BASE 0.50 (not modulated 0.70), places .mrnV at 0.70 and .mrnH
         at 0.90, and restores C.get afterwards.
       - While play.on=true and VE_HOOKS.rep.get(pid) returns 0.25, .mrnV moves to 0.25 while
         the knob indicator stays on base 0.50.
     * Slider Kinds (vb, tv, hb):
       - Vertical sliders fx:og:inst (vb, track .vt) and fx:vol (tv, track .tvt) render
         .mrnO.v with --ma/--mb/--mv/--mh/--mi; when MRN_ANC is true they use external
         .out placement with .mrnAn on the track element, and main thumb/fill stay at base.
       - Horizontal bar fx:pan (hb, tr===el) uses inside .mrnO.h.in, toggles .near when
         |h - b| < 0.07 (d=0.02), and clears .near when |h - b| >= 0.07 (d=0.35).
     * Base Drag on Modulated Knob:
       - Dragging the knob centre up 32 px (+0.20 on 160 px span) starts from base 0.50
         (not modulated 0.70), landing r.b near 0.70 without activating MRN.dr.
     * Depth Handle Drag, Shift Fine, Cmd/Ctrl-Drag, MOD.map Guard, Slider Drag & Double-Click:
       - Dragging .mrnH up 32 px activates MRN.dr/.mrnDr, sets data-mrn-d badge, updates
         r.d by +0.20 without moving base r.b, pushes Undo once, and cleans up on pointerup.
       - Shift-dragging .mrnH up 32 px applies 0.25x fine scaling (+0.05).
       - With r.d=0, Ctrl-dragging .mrnOn up 40 px sets r.d to +0.25 without moving r.b.
       - While MOD.map is set, Ctrl-pointerdown on .mrnOn does NOT start MRN.dr.
       - Horizontal drag on fx:pan .mrnO>a adjusts r.d horizontally (vert=false).
       - Double-clicking .mrnH flips r.d -> -r.d with Undo; undo() restores +r.d.
     * Cleanup (mrnClear):
       - Disabling the modulator + modTick() + paintCtl() strips .mrnOn, .mrnR/.mrnV/.mrnH,
         .mrnO, and .mrnAn cleanly.
     * Zero console/page errors.
   - Run 2 — Kill switch (UI.mrnOff=true) & Live Toggle:
     * With UI.mrnOff=true, mrnOff()===true, modTick() keeps MRN.by empty, paintCtl() paints
       the live modulated value (old behaviour) with no .mrn* DOM elements.
     * Live toggle UI.mrnOff=false -> overlay mounts & base display resumes.
     * Live toggle UI.mrnOff=true -> mrnClear() strips .mrnOn & .mrn* nodes cleanly.
     * Zero console/page errors.
   python3 tools/ui-tests/taskMRN.py [index.html] [out dir]"""
import sys
import os
import json

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const MRN=' not in SRC
    or 'function mrnOff(' not in SRC
    or 'function mrnExt(' not in SRC
    or 'function mrnBuild(' not in SRC
    or 'function mrnDraw(' not in SRC
    or 'window.MRN_HOOKS=' not in SRC
):
    print('task MRN is not in this index.html yet: nothing to test')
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
        "'typeof MRN===\"object\"&&typeof mrnBuild===\"function\"&&typeof mrnDraw===\"function\"&&typeof paintCtl===\"function\"&&typeof modTick===\"function\"&&typeof renderFx===\"function\"'"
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


def elem_box(pg, selector):
    return pg.evaluate(
        """(sel)=>{
          const el=document.querySelector(sel);
          if(!el)return null;
          el.scrollIntoView({block:'nearest',inline:'nearest'});
          const r=el.getBoundingClientRect();
          if(r.width<=0||r.height<=0)return null;
          return{x:r.left+r.width/2,y:r.top+r.height/2,l:r.left,t:r.top,w:r.width,h:r.height};
        }""",
        selector,
    )


def run_default(b, root):
    print('\n=== Run 1: Default task MRN enabled ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('mrn_r1')])
    try:
        # ---- 1. API, constants, hooks & stylesheet ----
        api = J(
            R,
            "(()=>{"
            "const fns=['mrnOff','mrnExt','mrnBuild','mrnPidOf','mrnGet','mrnRoute','mrnEnd','mrnArc','mrnDraw','mrnClear'];"
            "const missing=fns.filter(k=>typeof eval(k)!=='function');"
            "const st=document.getElementById('mrnCss');"
            "const css=st?st.textContent:'';"
            "return{"
            "  missing,"
            "  hasMrn:typeof MRN==='object'&&MRN.by instanceof Map&&MRN.pid instanceof Map,"
            "  hasAnc:typeof MRN_ANC==='boolean',"
            "  trKeys:Object.keys(MRN_TR).sort(),"
            "  trVal:MRN_TR,"
            "  off:mrnOff(),"
            "  hooks:!!(window.MRN_HOOKS&&typeof MRN_HOOKS.stat==='function'&&typeof MRN_HOOKS.build==='function'),"
            "  cssOk:!!st&&css.includes('.mrnR')&&css.includes('.mrnV')&&css.includes('.mrnH')&&css.includes('.mrnO')&&css.includes('.mrnAn')&&css.includes('[data-mrn-d]::after')"
            "};"
            "})()",
        )
        ok(
            len(api['missing']) == 0 and api['hasMrn'] and api['hasAnc'] and api['hooks'],
            'API: all MRN helpers, MRN state maps, MRN_ANC, and MRN_HOOKS defined',
            api,
        )
        ok(
            api['off'] is False
            and api['trKeys'] == ['cs', 'fd', 'hb', 'tv', 'vb']
            and api['trVal']['vb'] == ['.vt', 3, 1]
            and api['trVal']['hb'] == [None, 0, 0]
            and api['cssOk'],
            'MRN enabled by default, MRN_TR maps all 5 slider kinds, and #mrnCss mounted',
            {'off': api['off'], 'trKeys': api['trKeys'], 'cssOk': api['cssOk']},
        )

        # ---- 2. Pure unit logic: mrnExt, mrnArc, mrnRoute, mrnEnd ----
        unit = J(
            R,
            "(()=>{"
            "const ext={"
            "  lfoBi:mrnExt({type:'lfo',p:{uni:false}}),"
            "  lfoUni:mrnExt({type:'lfo',p:{uni:true}}),"
            "  lfoAmt:mrnExt({type:'lfo',p:{uni:false,amt:0.5}}),"
            "  rndBi:mrnExt({type:'rnd',p:{uni:false}}),"
            "  rndUni:mrnExt({type:'rnd',p:{uni:true}}),"
            "  stepsUni:mrnExt({type:'steps',p:{bi:false}}),"
            "  stepsBi:mrnExt({type:'steps',p:{bi:true}}),"
            "  sideInv:mrnExt({type:'side',p:{inv:true}}),"
            "  sidePos:mrnExt({type:'side',p:{inv:false}}),"
            "  envAmt:mrnExt({type:'env',p:{amt:0.6}})"
            "};"
            "const arcTiny=mrnArc(10,10.2,16.6);"
            "const arcSmall=mrnArc(-45,45,16.6);"
            "const arcWide=mrnArc(-120,120,16.6);"
            "const prevMdEd=UI.mdEd;"
            "const E={rs:[{m:{id:'m_a'},r:{d:0.3},x0:-1,x1:1},{m:{id:'m_b'},r:{d:-0.4},x0:-1,x1:0}]};"
            "UI.mdEd={};"
            "const rtDef=mrnRoute(E).m.id;"
            "UI.mdEd={dev1:'m_b'};"
            "const rtOpen=mrnRoute(E).m.id;"
            "const endSide=mrnEnd(E,0.6);"
            "UI.mdEd={};"
            "const endLfo=mrnEnd(E,0.5);"
            "const endClamp=mrnEnd({rs:[{m:{id:'m_c'},r:{d:0.8},x0:-1,x1:1}]},0.6);"
            "UI.mdEd=prevMdEd;"
            "return{ext,arcTiny,arcSmall,arcWide,rtDef,rtOpen,endSide,endLfo,endClamp};"
            "})()",
        )
        ok(
            unit['ext'] == {
                'lfoBi': [-1, 1],
                'lfoUni': [0, 1],
                'lfoAmt': [-0.5, 0.5],
                'rndBi': [-1, 1],
                'rndUni': [0, 1],
                'stepsUni': [0, 1],
                'stepsBi': [-1, 1],
                'sideInv': [-1, 0],
                'sidePos': [0, 1],
                'envAmt': [0, 0.6],
            },
            'mrnExt computes accurate signed/unipolar/amt bounds for lfo, rnd, steps, side, env',
            unit['ext'],
        )
        ok(
            unit['arcTiny'] == ''
            and ' 0 1 ' in unit['arcSmall']
            and ' 1 1 ' in unit['arcWide'],
            'mrnArc returns empty below 0.4 deg and sets large-arc flag 0 (<=180) vs 1 (>180)',
            {'tiny': unit['arcTiny'], 'small': unit['arcSmall'], 'wide': unit['arcWide']},
        )
        ok(
            unit['rtDef'] == 'm_a'
            and unit['rtOpen'] == 'm_b'
            and unit['endLfo']['x'] == 1
            and abs(unit['endLfo']['end'] - 0.8) < 1e-6
            and unit['endSide']['x'] == -1
            and abs(unit['endSide']['end'] - 1.0) < 1e-6
            and abs(unit['endClamp']['raw'] - 1.4) < 1e-6
            and unit['endClamp']['end'] == 1,
            'mrnRoute prefers open UI.mdEd modulator and mrnEnd computes dominant x, raw, and clamped end',
            {
                'rtDef': unit['rtDef'],
                'rtOpen': unit['rtOpen'],
                'endLfo': unit['endLfo'],
                'endSide': unit['endSide'],
                'endClamp': unit['endClamp'],
            },
        )

        # ---- 3. Setup Track 0 with a real Filter (kn), Gain (vb), Volume (tv), Pan (hb) ----
        setup = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];"
            "selT=t.id;"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.saw)),{preset:'saw',og:0});"
            "t.fx=t.fx||[];"
            "const fx=mkFx('filter');fx.kOpen=true;"
            "t.fx.push(fx);"
            "t.vol=SPEC_VOL.v(0.5);t.pan=0;"
            "renderFx();"
            "paScan(performance.now());"
            "const fid=fx.id;"
            "const cidKn='fx:'+fid+':freq';"
            "const cidVb='fx:og:inst';"
            "const cidTv='fx:vol';"
            "const cidHb='fx:pan';"
            "const pidKn=ct2pa(cidKn,t);"
            "const pidVb=ct2pa(cidVb,t);"
            "const pidTv=ct2pa(cidTv,t);"
            "const pidHb=ct2pa(cidHb,t);"
            "window.__mrnT={tid:t.id,fid,cidKn,cidVb,cidTv,cidHb,pidKn,pidVb,pidTv,pidHb};"
            "return{"
            "  tid:t.id,fid,"
            "  kinds:[cidKn,cidVb,cidTv,cidHb].map(c=>CT.get(c)?.kind||null),"
            "  inReg:[pidKn,pidVb,pidTv,pidHb].map(p=>PAREG.has(p)),"
            "  dom:[cidKn,cidVb,cidTv,cidHb].map(c=>!!document.querySelector('#fxin [data-c=\"'+c+'\"]'))"
            "};"
            "})()",
        )
        ok(
            setup['kinds'] == ['kn', 'vb', 'tv', 'hb']
            and setup['inReg'] == [True, True, True, True]
            and setup['dom'] == [True, True, True, True],
            'Track 0 exposes real PAREG-backed kn, vb, tv, and hb controls in #fxin',
            setup,
        )

        # ---- 4. mrnBuild aggregation, exclusions, stepped drift guard & 600 ms staleness ----
        bld = J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "const eKn=PAREG.get(T.pidKn);"
            "eKn.set(eKn.spec.v(0.5));"
            "const m1={id:'mrn_lfo1',type:'lfo',p:{sh:1,sync:4,hz:0,syn:false,ph:0.375,uni:false},routes:[{pid:T.pidKn,d:0.4,b:0.5,last:0.5},{pid:'x:'+t.id+':m1',d:0.5}]};"
            "const m2={id:'mrn_env1',type:'env',p:{a:10,d:200,s:0.6,r:300,amt:0.5},routes:[{pid:T.pidKn,d:0.2,b:0.5}]};"
            "const mOff={id:'mrn_off1',type:'lfo',off:true,p:{sh:0,sync:4,hz:0,syn:false,ph:0,uni:false},routes:[{pid:T.pidKn,d:0.5,b:0.5}]};"
            "t.mods=[m1,m2,mOff];"
            "mrnBuild();"
            "const E=MRN.by.get(T.pidKn);"
            "const st=MRN_HOOKS.stat();"
            "const hasMacro=MRN.by.has('x:'+t.id+':m1');"
            "const fakePid='f:step_test:1';"
            "let stepVal=2;"
            "PAREG.set(fakePid,{id:fakePid,spec:{n:v=>v/4,v:n=>Math.round(n*4)},get:()=>stepVal,set:v=>{stepVal=v}});"
            "const rStep={pid:fakePid,d:0.25,b:0.5,last:0.63};"
            "t.mods.push({id:'mrn_step1',type:'lfo',p:{uni:false},routes:[rStep]});"
            "mrnBuild();"
            "const syncedLast=rStep.last;"
            "PAREG.delete(fakePid);"
            "t.mods=[m1,m2,mOff];"
            "mrnBuild();"
            "const knEl=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');"
            "const fresh=!!mrnGet(knEl);"
            "MRN.t=performance.now()-700;"
            "const stale=mrnGet(knEl);"
            "const sizeAfterStale=MRN.by.size;"
            "MRN_HOOKS.build();"
            "const rebuilt=!!mrnGet(knEl);"
            "return{"
            "  lo:E?E.lo:null,hi:E?E.hi:null,rsLen:E?E.rs.length:0,col:E?E.c:null,"
            "  hasMacro,st,syncedLast,fresh,stale:!!stale,sizeAfterStale,rebuilt"
            "};"
            "})()",
        )
        ok(
            abs(bld['lo'] - (-0.4)) < 1e-6
            and abs(bld['hi'] - 0.5) < 1e-6
            and bld['rsLen'] == 2
            and bld['col'] == '#4cc9f0'
            and bld['hasMacro'] is False
            and bld['st']['targets'] == 1,
            'mrnBuild sums multi-modulator lo/hi, skips m.off and x:* macros, and updates MRN_HOOKS.stat()',
            bld,
        )
        ok(
            abs(bld['syncedLast'] - 0.5) < 1e-6
            and bld['fresh'] is True
            and bld['stale'] is False
            and bld['sizeAfterStale'] == 0
            and bld['rebuilt'] is True,
            'mrnBuild syncs stepped r.last to quantized get() and mrnGet enforces 600 ms staleness expiry',
            {
                'syncedLast': bld['syncedLast'],
                'fresh': bld['fresh'],
                'stale': bld['stale'],
                'sizeAfterStale': bld['sizeAfterStale'],
                'rebuilt': bld['rebuilt'],
            },
        )

        # ---- 5. Knob (kn) base-value painting, ring geometry & VE_HOOKS.rep ----
        kn_res = J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "const eKn=PAREG.get(T.pidKn);"
            "eKn.set(eKn.spec.v(0.5));"
            "const m={id:'mrn_lfo_kn',type:'lfo',p:{sh:1,sync:4,hz:0,syn:false,ph:0.375,uni:false},routes:[{pid:T.pidKn,d:0.4,b:0.5,last:0.5}]};"
            "t.mods=[m];"
            "modTick(performance.now());"
            "const el=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');"
            "const C=CT.get(T.cidKn);"
            "const origGet=C.get;"
            "paintCtl(el);"
            "const getRestored=C.get===origGet;"
            "const realN=C.spec.n(C.get());"
            "const expOut=C.spec.f(C.spec.v(0.5));"
            "const domOut=el.querySelector('output')?.textContent||'';"
            "const ki=el.querySelector('.ki');"
            "const[exB,eyB]=kp(-135+270*0.5,9.5);"
            "const[exV,eyV]=kp(-135+270*0.7,16.6);"
            "const[exH,eyH]=kp(-135+270*0.9,16.6);"
            "const rEl=el.querySelector('svg .mrnR');"
            "const vEl=el.querySelector('svg .mrnV');"
            "const hEl=el.querySelector('svg .mrnH');"
            "const baseMatch=Math.abs(+ki.getAttribute('x2')-exB)<0.15&&Math.abs(+ki.getAttribute('y2')-eyB)<0.15;"
            "const dotMatch=vEl&&Math.abs(+vEl.getAttribute('cx')-exV)<0.2&&Math.abs(+vEl.getAttribute('cy')-eyV)<0.2;"
            "const hndMatch=hEl&&Math.abs(+hEl.getAttribute('cx')-exH)<0.2&&Math.abs(+hEl.getAttribute('cy')-eyH)<0.2;"
            "const arcD=rEl?rEl.getAttribute('d')||'':'';"
            "const cls=el.classList.contains('mrnOn');"
            "const mrnC=el.style.getPropertyValue('--mrnC').trim();"
            "const prevPlay=play.on;"
            "const prevRep=window.VE_HOOKS&&VE_HOOKS.rep;"
            "play.on=true;"
            "if(window.VE_HOOKS)VE_HOOKS.rep={get:p=>p===T.pidKn?0.25:null};"
            "else window.VE_HOOKS={rep:{get:p=>p===T.pidKn?0.25:null}};"
            "paintCtl(el);"
            "const[exRep,eyRep]=kp(-135+270*0.25,16.6);"
            "const repMatch=vEl&&Math.abs(+vEl.getAttribute('cx')-exRep)<0.2&&Math.abs(+vEl.getAttribute('cy')-eyRep)<0.2;"
            "const baseStillMatch=Math.abs(+ki.getAttribute('x2')-exB)<0.15&&Math.abs(+ki.getAttribute('y2')-eyB)<0.15;"
            "play.on=prevPlay;"
            "if(prevRep!==undefined)VE_HOOKS.rep=prevRep;else delete VE_HOOKS.rep;"
            "paintCtl(el);"
            "return{getRestored,realN,expOut,domOut,baseMatch,dotMatch,hndMatch,arcOk:arcD.startsWith('M')&&arcD.includes('A16.6 16.6'),cls,mrnC,repMatch,baseStillMatch};"
            "})()",
        )
        ok(
            kn_res['getRestored']
            and abs(kn_res['realN'] - 0.7) < 0.01
            and kn_res['domOut'] == kn_res['expOut']
            and kn_res['baseMatch'],
            'Knob displays BASE value (0.50) in .ki and <output> while audio param holds modulated 0.70',
            kn_res,
        )
        ok(
            kn_res['cls']
            and kn_res['mrnC'] == '#4cc9f0'
            and kn_res['arcOk']
            and kn_res['dotMatch']
            and kn_res['hndMatch'],
            'Knob draws .mrnOn, --mrnC, outer .mrnR arc (r=16.6), .mrnV dot (0.70), and .mrnH handle (0.90)',
            kn_res,
        )
        ok(
            kn_res['repMatch'] and kn_res['baseStillMatch'],
            'With play.on=true, .mrnV follows VE_HOOKS.rep.get(pid) (0.25) while base stays at 0.50',
            {'repMatch': kn_res['repMatch'], 'baseStillMatch': kn_res['baseStillMatch']},
        )

        # ---- 6. Slider kinds: vb (fx:og:inst), tv (fx:vol), hb (fx:pan) + .near ----
        sld = J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "const m=t.mods[0];"
            "for(const p of[T.pidVb,T.pidTv,T.pidHb]){const e=PAREG.get(p);e.set(e.spec.v(0.5))}"
            "m.routes=["
            "  {pid:T.pidKn,d:0.4,b:0.5,last:0.5},"
            "  {pid:T.pidVb,d:0.3,b:0.5,last:0.5},"
            "  {pid:T.pidTv,d:0.3,b:0.5,last:0.5},"
            "  {pid:T.pidHb,d:0.02,b:0.5,last:0.5}"
            "];"
            "modTick(performance.now());"
            "const vb=document.querySelector('#fxin [data-c=\"'+T.cidVb+'\"]');"
            "const tv=document.querySelector('#fxin [data-c=\"'+T.cidTv+'\"]');"
            "const hb=document.querySelector('#fxin [data-c=\"'+T.cidHb+'\"]');"
            "paintCtl(vb);paintCtl(tv);paintCtl(hb);"
            "const read=el=>{"
            "  const o=el.querySelector('.mrnO');"
            "  return{"
            "    on:el.classList.contains('mrnOn'),"
            "    hasO:!!o,"
            "    v:o?o.classList.contains('v'):false,"
            "    h:o?o.classList.contains('h'):false,"
            "    out:o?o.classList.contains('out'):false,"
            "    inC:o?o.classList.contains('in'):false,"
            "    near:o?o.classList.contains('near'):false,"
            "    an:!!el.querySelector('.mrnAn'),"
            "    parts:o?!!(o.querySelector('s')&&o.querySelector('b')&&o.querySelector('a')):false,"
            "    ma:o?+o.style.getPropertyValue('--ma'):null,"
            "    mb:o?+o.style.getPropertyValue('--mb'):null,"
            "    mv:o?+o.style.getPropertyValue('--mv'):null,"
            "    mh:o?+o.style.getPropertyValue('--mh'):null,"
            "    mi:o?o.style.getPropertyValue('--mi').trim():''"
            "  };"
            "};"
            "const rVb=read(vb),rTv=read(tv),rHbNear=read(hb);"
            "const vbBaseBottom=vb.querySelector('.vk')?.style.bottom||'';"
            "m.routes[3].d=0.35;modTick(performance.now());paintCtl(hb);"
            "const rHbFar=read(hb);"
            "return{anc:MRN_ANC,rVb,rTv,rHbNear,rHbFar,vbBaseBottom};"
            "})()",
        )
        anc = sld['anc']
        ok(
            sld['rVb']['on']
            and sld['rVb']['v']
            and sld['rVb']['parts']
            and sld['rVb']['out'] == anc
            and sld['rVb']['an'] == anc
            and sld['rVb']['mi'] == '3px'
            and abs(sld['rVb']['ma'] - 0.2) < 0.01
            and abs(sld['rVb']['mb'] - 0.8) < 0.01
            and abs(sld['rVb']['mv'] - 0.65) < 0.01
            and abs(sld['rVb']['mh'] - 0.8) < 0.01
            and '0.5' in sld['vbBaseBottom'],
            'Vertical slider vb (fx:og:inst) renders .mrnO.v with exact --ma/--mb/--mv/--mh & base thumb at 0.5',
            {'anc': anc, 'rVb': sld['rVb'], 'vbBaseBottom': sld['vbBaseBottom']},
        )
        ok(
            sld['rTv']['on']
            and sld['rTv']['v']
            and sld['rTv']['parts']
            and sld['rTv']['out'] == anc
            and sld['rTv']['an'] == anc
            and sld['rTv']['mi'] == '0px',
            'Track volume slider tv (fx:vol) renders .mrnO.v with track anchor & --mi:0px',
            sld['rTv'],
        )
        ok(
            sld['rHbNear']['on']
            and sld['rHbNear']['h']
            and sld['rHbNear']['inC'] is True
            and sld['rHbNear']['an'] is False
            and sld['rHbNear']['near'] is True
            and sld['rHbFar']['near'] is False
            and abs(sld['rHbFar']['ma'] - 0.15) < 0.01
            and abs(sld['rHbFar']['mb'] - 0.85) < 0.01,
            'Horizontal bar hb (fx:pan) renders inside .mrnO.h.in and toggles .near at |h-b|<0.07',
            {'near': sld['rHbNear'], 'far': sld['rHbFar']},
        )

        # ---- 7. Dragging modulated knob starts from BASE (0.50), NOT modulated (0.70) ----
        pg.evaluate(WAIT_FRAMES)
        kn_sel = R("'#fxin [data-c=\"'+window.__mrnT.cidKn+'\"] svg'")
        kn_box = elem_box(pg, kn_sel)
        ok(kn_box is not None, 'Modulated filter knob SVG is visible for pointer drag', kn_box)
        if kn_box:
            # Drag center of knob SVG (well away from outer .mrnH circle at r=16.6) up 32 px (+0.20)
            pg.mouse.move(kn_box['x'], kn_box['y'])
            pg.mouse.down()
            pg.mouse.move(kn_box['x'], kn_box['y'] - 32, steps=4)
            pg.wait_for_timeout(180)
            mid_drag = J(
                R,
                "(()=>{"
                "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
                "return{hasCd:!!cd,n0:cd?cd.n0:null,ln:cd?cd.ln:null,mrnDr:!!MRN.dr,rb:t.mods[0].routes[0].b};"
                "})()",
            )
            pg.mouse.up()
            pg.evaluate(WAIT_FRAMES)
            after_drag = J(
                R,
                "(()=>{"
                "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
                "modTick(performance.now());"
                "const el=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');"
                "paintCtl(el);"
                "return{rb:t.mods[0].routes[0].b,rd:t.mods[0].routes[0].d,cdNull:!cd};"
                "})()",
            )
            ok(
                mid_drag['hasCd']
                and not mid_drag['mrnDr']
                and abs(mid_drag['n0'] - 0.5) < 0.02
                and abs(after_drag['rb'] - 0.7) < 0.04
                and abs(after_drag['rd'] - 0.4) < 1e-6
                and after_drag['cdNull'],
                'Dragging modulated knob starts from base 0.50 (not 0.70) and lands r.b near 0.70',
                {'mid': mid_drag, 'after': after_drag},
            )

        # ---- 8. Depth handle (.mrnH) drag, floating % badge, Shift fine, Cmd/Ctrl-drag, MOD.map guard ----
        # Reset knob base to 0.50 and depth to 0.30 for exact math
        J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "const r=t.mods[0].routes[0];r.b=0.5;r.d=0.3;r.last=0.5;"
            "PAREG.get(T.pidKn).set(PAREG.get(T.pidKn).spec.v(0.5));"
            "modTick(performance.now());"
            "paintCtl(document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]'));"
            "return true;"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        hnd_sel = R("'#fxin [data-c=\"'+window.__mrnT.cidKn+'\"] svg .mrnH'")
        hnd_box = elem_box(pg, hnd_sel)
        ok(hnd_box is not None, 'Knob depth handle .mrnH is visible and hit-testable', hnd_box)
        if hnd_box:
            undo0 = R("UNDO.length")
            pg.mouse.move(hnd_box['x'], hnd_box['y'])
            pg.mouse.down()
            pg.mouse.move(hnd_box['x'], hnd_box['y'] - 32, steps=4)
            during_h = J(
                R,
                "(()=>{"
                "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
                "const el=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');"
                "return{"
                "  dr:!!MRN.dr,cdNull:!cd,"
                "  clsDr:el.classList.contains('mrnDr'),"
                "  badge:el.dataset.mrnD||'',"
                "  rd:t.mods[0].routes[0].d,"
                "  rb:t.mods[0].routes[0].b,"
                "  undoLen:UNDO.length"
                "};"
                "})()",
            )
            pg.mouse.up()
            pg.evaluate(WAIT_FRAMES)
            after_h = J(
                R,
                "(()=>{"
                "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
                "const el=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');"
                "return{"
                "  drNull:!MRN.dr,"
                "  clsDr:el.classList.contains('mrnDr'),"
                "  hasBadge:'mrnD' in el.dataset,"
                "  rd:t.mods[0].routes[0].d,"
                "  rb:t.mods[0].routes[0].b"
                "};"
                "})()",
            )
            ok(
                during_h['dr']
                and during_h['cdNull']
                and during_h['clsDr']
                and during_h['badge'] == '50%'
                and abs(during_h['rd'] - 0.5) < 0.02
                and abs(during_h['rb'] - 0.5) < 0.01
                and during_h['undoLen'] == undo0 + 1,
                'Dragging .mrnH up 32 px updates r.d 0.30->0.50, shows 50% badge, keeps r.b=0.50, pushes Undo',
                {'undo0': undo0, 'during': during_h},
            )
            ok(
                after_h['drNull']
                and not after_h['clsDr']
                and not after_h['hasBadge']
                and abs(after_h['rd'] - 0.5) < 0.02,
                'pointerup ends MRN.dr, removes .mrnDr and data-mrn-d badge, and preserves r.d',
                after_h,
            )

        # Shift fine drag (+0.25x), Ctrl-drag anywhere at d=0, MOD.map guard, and horizontal hb slider drag
        drag_extra = J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "const r=t.mods[0].routes[0];r.b=0.5;r.d=0.3;modTick(performance.now());"
            "const el=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');paintCtl(el);"
            "const h=el.querySelector('svg .mrnH');"
            "h.dispatchEvent(new PointerEvent('pointerdown',{button:0,clientX:100,clientY:200,bubbles:true,cancelable:true}));"
            "window.dispatchEvent(new PointerEvent('pointermove',{button:0,clientX:100,clientY:168,shiftKey:true,bubbles:true,cancelable:true}));"
            "const dShift=r.d;"
            "window.dispatchEvent(new PointerEvent('pointerup',{button:0,clientX:100,clientY:168,bubbles:true,cancelable:true}));"
            "r.d=0;modTick(performance.now());"
            "const el2=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');paintCtl(el2);"
            "el2.dispatchEvent(new PointerEvent('pointerdown',{button:0,ctrlKey:true,clientX:100,clientY:200,bubbles:true,cancelable:true}));"
            "window.dispatchEvent(new PointerEvent('pointermove',{button:0,ctrlKey:true,clientX:100,clientY:160,bubbles:true,cancelable:true}));"
            "const dCtrl=r.d,rbCtrl=r.b;"
            "window.dispatchEvent(new PointerEvent('pointerup',{button:0,ctrlKey:true,clientX:100,clientY:160,bubbles:true,cancelable:true}));"
            "const prevMap=MOD.map;MOD.map=t.mods[0].id;"
            "const el3=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');paintCtl(el3);"
            "el3.dispatchEvent(new PointerEvent('pointerdown',{button:0,ctrlKey:true,clientX:100,clientY:200,bubbles:true,cancelable:true}));"
            "const blockedByMap=!MRN.dr;"
            "MOD.map=prevMap;"
            "const rHb=t.mods[0].routes[3];rHb.b=0.5;rHb.d=0.2;modTick(performance.now());"
            "const hb=document.querySelector('#fxin [data-c=\"'+T.cidHb+'\"]');paintCtl(hb);"
            "const ha=hb.querySelector('.mrnO>a');"
            "const hbSpan=Math.max(20,hb.clientWidth);"
            "ha.dispatchEvent(new PointerEvent('pointerdown',{button:0,clientX:100,clientY:100,bubbles:true,cancelable:true}));"
            "const hbVert=MRN.dr?MRN.dr.vert:null;"
            "window.dispatchEvent(new PointerEvent('pointermove',{button:0,clientX:100+hbSpan*0.25,clientY:100,bubbles:true,cancelable:true}));"
            "const dHb=rHb.d;"
            "window.dispatchEvent(new PointerEvent('pointerup',{button:0,clientX:100+hbSpan*0.25,clientY:100,bubbles:true,cancelable:true}));"
            "return{dShift,dCtrl,rbCtrl,blockedByMap,hbVert,dHb};"
            "})()",
        )
        ok(
            abs(drag_extra['dShift'] - 0.35) < 0.01
            and abs(drag_extra['dCtrl'] - 0.25) < 0.01
            and abs(drag_extra['rbCtrl'] - 0.5) < 0.01
            and drag_extra['blockedByMap'] is True
            and drag_extra['hbVert'] is False
            and abs(drag_extra['dHb'] - 0.45) < 0.02,
            'Shift fine drag (0.25x), Ctrl-drag at d=0, MOD.map guard, and horizontal .mrnO>a drag all work',
            drag_extra,
        )

        # ---- 9. Double-click depth handle flips sign + Undo restores ----
        dbl = J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "const r=t.mods[0].routes[0];r.d=0.4;modTick(performance.now());"
            "const el=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');paintCtl(el);"
            "const u0=UNDO.length;"
            "el.querySelector('svg .mrnH').dispatchEvent(new MouseEvent('dblclick',{bubbles:true,cancelable:true}));"
            "const afterFlip=t.mods[0].routes[0].d;"
            "const u1=UNDO.length;"
            "undo();"
            "const tAfter=S.tracks.find(q=>q.id===T.tid);"
            "const afterUndo=tAfter&&tAfter.mods&&tAfter.mods[0]&&tAfter.mods[0].routes[0]?tAfter.mods[0].routes[0].d:null;"
            "return{afterFlip,u0,u1,afterUndo};"
            "})()",
        )
        ok(
            abs(dbl['afterFlip'] - (-0.4)) < 1e-6
            and dbl['u1'] == dbl['u0'] + 1
            and abs(dbl['afterUndo'] - 0.4) < 1e-6,
            'Double-click on .mrnH flips depth (+0.4 -> -0.4) with Undo and undo() restores +0.4',
            dbl,
        )

        # ---- 10. Cleanup (mrnClear) when modulator is disabled ----
        clr = J(
            R,
            "(()=>{"
            "const T=window.__mrnT,t=S.tracks.find(q=>q.id===T.tid);"
            "t.mods[0].off=true;"
            "modTick(performance.now());"
            "const kn=document.querySelector('#fxin [data-c=\"'+T.cidKn+'\"]');"
            "const vb=document.querySelector('#fxin [data-c=\"'+T.cidVb+'\"]');"
            "const hb=document.querySelector('#fxin [data-c=\"'+T.cidHb+'\"]');"
            "paintCtl(kn);paintCtl(vb);paintCtl(hb);"
            "return{"
            "  bySize:MRN.by.size,"
            "  knClean:!kn._mrnO&&!kn.classList.contains('mrnOn')&&!kn.querySelector('.mrnR,.mrnV,.mrnH'),"
            "  vbClean:!vb._mrnO&&!vb.classList.contains('mrnOn')&&!vb.querySelector('.mrnO')&&!vb.querySelector('.mrnAn'),"
            "  hbClean:!hb._mrnO&&!hb.classList.contains('mrnOn')&&!hb.querySelector('.mrnO')"
            "};"
            "})()",
        )
        ok(
            clr['bySize'] == 0 and clr['knClean'] and clr['vbClean'] and clr['hbClean'],
            'Disabling modulator clears MRN.by and mrnClear removes .mrnOn, SVG nodes, .mrnO, and .mrnAn',
            clr,
        )

        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_kill_switch(b, root):
    print('\n=== Run 2: Kill switch UI.mrnOff=true & live toggle ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('mrn_r2', {'mrnOff': True})])
    try:
        ks = J(
            R,
            "(()=>{"
            "const off0=mrnOff();"
            "const t=S.tracks[0];selT=t.id;"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.saw)),{preset:'saw',og:0});"
            "t.fx=t.fx||[];const fx=mkFx('filter');fx.kOpen=true;t.fx.push(fx);"
            "renderFx();paScan(performance.now());"
            "const cidKn='fx:'+fx.id+':freq',pidKn=ct2pa(cidKn,t);"
            "const eKn=PAREG.get(pidKn);eKn.set(eKn.spec.v(0.5));"
            "t.mods=[{id:'mrn_ks',type:'lfo',p:{sh:1,sync:4,hz:0,syn:false,ph:0.375,uni:false},routes:[{pid:pidKn,d:0.4,b:0.5,last:0.5}]}];"
            "modTick(performance.now());"
            "const el=document.querySelector('#fxin [data-c=\"'+cidKn+'\"]');"
            "const C=CT.get(cidKn);"
            "paintCtl(el);"
            "const offState={"
            "  bySize:MRN.by.size,"
            "  getNull:mrnGet(el)===null,"
            "  hasCls:el.classList.contains('mrnOn'),"
            "  hasDom:!!el.querySelector('.mrnR,.mrnV,.mrnH'),"
            "  outMod:el.querySelector('output')?.textContent===C.spec.f(C.spec.v(0.7))"
            "};"
            "UI.mrnOff=false;"
            "modTick(performance.now());"
            "paintCtl(el);"
            "const onState={"
            "  off:mrnOff(),"
            "  bySize:MRN.by.size,"
            "  hasCls:el.classList.contains('mrnOn'),"
            "  hasDom:!!(el.querySelector('.mrnR')&&el.querySelector('.mrnV')&&el.querySelector('.mrnH')),"
            "  outBase:el.querySelector('output')?.textContent===C.spec.f(C.spec.v(0.5))"
            "};"
            "UI.mrnOff=true;"
            "paintCtl(el);"
            "const clearedState={"
            "  off:mrnOff(),"
            "  hasCls:el.classList.contains('mrnOn'),"
            "  hasDom:!!el.querySelector('.mrnR,.mrnV,.mrnH'),"
            "  outModAgain:el.querySelector('output')?.textContent===C.spec.f(C.spec.v(0.7))"
            "};"
            "return{off0,offState,onState,clearedState};"
            "})()",
        )
        ok(
            ks['off0'] is True
            and ks['offState']['bySize'] == 0
            and ks['offState']['getNull'] is True
            and ks['offState']['hasCls'] is False
            and ks['offState']['hasDom'] is False
            and ks['offState']['outMod'] is True,
            'UI.mrnOff=true disables MRN, keeps MRN.by empty, and paints live modulated value (0.70)',
            ks['offState'],
        )
        ok(
            ks['onState']['off'] is False
            and ks['onState']['bySize'] == 1
            and ks['onState']['hasCls'] is True
            and ks['onState']['hasDom'] is True
            and ks['onState']['outBase'] is True,
            'Live re-enable UI.mrnOff=false restores ring overlay and base display (0.50)',
            ks['onState'],
        )
        ok(
            ks['clearedState']['off'] is True
            and ks['clearedState']['hasCls'] is False
            and ks['clearedState']['hasDom'] is False
            and ks['clearedState']['outModAgain'] is True,
            'Live toggle back to UI.mrnOff=true strips overlay via mrnClear and restores live display',
            ks['clearedState'],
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
            run_kill_switch(b, root)
        finally:
            b.close()

    print(f'\nResult: {N[0] - len(FAIL)}/{N[0]} passed', flush=True)
    if FAIL:
        print('FAILED:', FAIL, flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
