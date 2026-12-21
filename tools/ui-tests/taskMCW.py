#!/usr/bin/env python3
# for: task GEM-98
# target: task MCW / MFB / MCF (16 Dec 2026: Mixer per-channel width drag .mcwG + #mcwCss + MCW_HOOKS, MFB track icons .mfbi + continuous group boxes .mfbBox + folder tabs .mfbt + MFB5 group-edge proportional resize, MCF @container narrow-strip fit + .mcfW wide picture + mcfRef + mcfSnap + mcfSq + mcfScroll slide + mcfOld/mcfPut pixel keep + MCF_HOOKS, and kill switches UI.mcwX=false, UI.mfbOff=true, UI.mcfX=false)
"""Task MCW / MFB / MCF (Mixer Channel Widths, Group Folder Bridges & Channel Fit):
   - Run 1 — Default MCW, MFB and MCF enabled (scale=100, xlt=false, pm=3, mxCompact=false, mxs.view=1):
     * API, Hooks & Stylesheets:
       - MCW (min=56, max=260), MFBG, MCF, MCF_ROWS ([78, 52, 28, 0]), all MCW/MFB/MCF helpers,
         window.MCW_HOOKS ({state, set, sheet}), and window.MCF_HOOKS ({state}) are defined.
       - mcwOn() === true, mcfOn() === true, !UI.mfbOff, #mfbCss and #mcfCss mounted in <head>.
       - mcwW() accepts 56..260 (rounding decimals) and returns 0 for null/out-of-range/NaN.
     * Pure MCF geometry math:
       - mcfSnap(H, 80) snaps to S0+{78, 52, 28, 0} below S0+104 and passes through >= S0+104 or < S0.
       - mcfSq(W, H) keeps min(W, H) when rows fit (>=78 px), shrinks wide square to H-78 when >= MCF.msq,
         and falls back to min(W, H) when H-78 < MCF.msq.
     * Mixer open, MCW grips (.mcwG), MFB header icons (.mfbi) & MCF default state:
       - Opening Mixer mounts #mcwCss; every non-master channel gets exactly one .mcwG grip and one
         .mfbi icon (inst -> ICK, audio -> ICW) before .mxn>b; Master strip gets no .mcwG.
       - Re-running renderMixer() stays idempotent (still 1 .mcwG and 1 .mfbi per strip).
       - MCF_HOOKS.state().ref resolves to the first unresized normal track; wide is [].
     * MCW_HOOKS.set(), #mcwCss rules, MCF .mcfW wide picture, mcfRef() & @container narrow fit:
       - MCW_HOOKS.set(t0.id, 180) persists t0.mxw=180, writes #mcwCss rule, widens strip to 180 px,
         toggles .mcfW on strip 0, and makes mcfRef(ms) skip resized t0 to pick t1.
       - Clamping: MCW_HOOKS.set(t0.id, 999) -> 260; MCW_HOOKS.set(t0.id, 10) -> 56; unknown id -> false.
       - @container mcf narrow rules: at 56 px (<=61.5 px), .fsc is hidden, .fwrap width is 44 px, and
         .mxb buttons have min-width:0; at 66 px (61.5..71.5 px), .fsc is visible while .mxb stays tight.
       - MCW_HOOKS.set(t0.id, null) clears t0.mxw, removes its #mcwCss rule, drops .mcfW, and restores mcfRef.
     * MCW pointer drag, click isolation, undo, dblclick reset & compact mode:
       - Pointer drag (+64 px) sets MCW_HOOKS.state().drag=true, body.mcwDrag, g.on, inline width, and
         live .mcfW; release clears drag state/inline style, writes #mcwCss, saves t0.mxw, pushes 1 undo.
       - Click on .mcwG stops propagation before reaching .mx.
       - Double-click on .mcwG pushes 1 undo, deletes t0.mxw, removes #mcwCss rule, and drops .mcfW.
       - In compact mode (#mixWin.mxcmp), .mcwG is display:none and #mcwCss width rules do not apply.
     * MFB continuous group box (.mfbBox), folder tab (.mfbt), narrow group strip (.mfbN) & split groups:
       - Grouping Lead + Bass creates one .mfbBox as first child of .mxs (z-index behind strips) with
         group name/icon in bridge and geometry matching [G..child1] (L-5, R+5, T-26, H+31).
       - Group strip G gets .mfbN (~80 px), .mfbt folder tab, hidden .mxn .mfbi, and .mcwG.mfbNoG;
         middle child gets .mcwG.mfbNoG; rightmost child (.mxgr) gets .mcwG[data-mfbg=G.id].
       - mcfRef(ms) skips the .mfbN group strip.
       - Splitting the group with a loose track produces two .mfbBox elements: first .mfbD (with label),
         second .mfbC (continuation, no label).
     * MFB5 group-edge proportional drag & dblclick reset:
       - Dragging .mcwG[data-mfbg] scales G, Lead, and Bass proportionally by the same factor, updates
         .mfbBox width live via mfbPlace(), pushes 1 undo on release, saves t.mxw on all 3 tracks, drops
         .mfbN on G, and sets .mcfW on wide strips.
       - Double-clicking .mcwG[data-mfbg] pushes 1 undo and deletes t.mxw on all 3 tracks in the group.
     * MCF msqFit row snap, mcfOld/mcfPut pixel keep on mxcGeo & mcfScroll canvas slide:
       - --msqh on #mixWin matches Math.floor(mcfSnap(msqh, msq)) and MCF.msq === msq.
       - Re-running mxcGeo() preserves prior pixels via mcfOld/mcfPut (MCF.n.keep increments).
       - Scrolling overflowed .mxs slides painted marker pixels on MXC.cv without wiping (MCF.n.slide++).
     * Zero console/page errors.
   - Run 2 — Kill switches (UI.mcwX=false, UI.mfbOff=true, UI.mcfX=false):
     * mcwOn() === false, no .mcwG grips added, #mcwCss hides grips and ignores saved t.mxw=190.
     * body.mfbOff active, zero .mfbBox, zero .mfbt, zero .mfbN on grouped strips.
     * mcfOn() === false, body.mcfOff active, zero .mcfW, mcfRef()===null, mcfSnap/mcfSq pass-through,
       mcfScroll()===false, mcfOld()===null.
     * Zero console/page errors.
   python3 tools/ui-tests/taskMCW.py [index.html] [out dir]"""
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
    'const MCW=' not in SRC
    or 'function mcwSheet(' not in SRC
    or 'function mfbSync(' not in SRC
    or 'const MFBG=' not in SRC
    or 'const MCF=' not in SRC
    or 'function mcfSnap(' not in SRC
    or 'function mcfSq(' not in SRC
    or 'window.MCW_HOOKS=' not in SRC
    or 'window.MCF_HOOKS=' not in SRC
):
    print('task MCW / MFB / MCF is not in this index.html yet: nothing to test')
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
        "mxCompact": False,
        "mxCmpMan": False,
        "msqFull": True,
        "mxs": {"w": 96, "view": 1, "sc": 1, "btn": 1, "snd": 0, "cab": 0},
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
        "'typeof MCW===\"object\"&&typeof MFBG===\"object\"&&typeof MCF===\"object\"&&typeof openMixer===\"function\"&&typeof renderMixer===\"function\"&&typeof groupTracks===\"function\"'"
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
    print('\n=== Run 1: Default task MCW / MFB / MCF enabled ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('mcw_r1')])
    try:
        # ---- 1. API, Hooks, Stylesheets & mcwW() validation ----
        api = J(
            R,
            "(()=>{"
            "const fns=['mcwOn','mcwW','mcwSheet','mcwGrips','mcwDef','mcwSet','mcwRelayout',"
            "'mcwStart','mcwFrame','mcwEnd','mfbIcon','mfbPlace','mfbSync','mfbFh','mfbGrips',"
            "'mfbGroupStrips','mfbGFrame','mfbGEnd','mcfOn','mcfRef','mcfWide','mcfMark',"
            "'mcfAfter','mcfSnap','mcfScroll','mcfOld','mcfPut','mcfSettle','mcfSq'];"
            "const missing=fns.filter(k=>typeof eval(k)!=='function');"
            "const mfbCss=document.getElementById('mfbCss');"
            "const mcfCss=document.getElementById('mcfCss');"
            "return{"
            "  missing,"
            "  mcwBounds:[MCW.min,MCW.max],"
            "  mcfRows:MCF_ROWS,"
            "  mcwOn:mcwOn(),mcfOn:mcfOn(),mfbOff:!!UI.mfbOff,"
            "  mcwHooks:!!(window.MCW_HOOKS&&typeof MCW_HOOKS.state==='function'&&typeof MCW_HOOKS.set==='function'&&typeof MCW_HOOKS.sheet==='function'),"
            "  mcfHooks:!!(window.MCF_HOOKS&&typeof MCF_HOOKS.state==='function'),"
            "  mfbCssOk:!!mfbCss&&mfbCss.textContent.includes('.mfbBox')&&mfbCss.textContent.includes('.mfbt')&&mfbCss.textContent.includes('.mfbN'),"
            "  mcfCssOk:!!mcfCss&&mcfCss.textContent.includes('container:mcf/inline-size')&&mcfCss.textContent.includes('.mcfW'),"
            "  wTests:[mcwW(null),mcwW({}),mcwW({mxw:55}),mcwW({mxw:261}),mcwW({mxw:NaN}),mcwW({mxw:56}),mcwW({mxw:260}),mcwW({mxw:120.4})]"
            "};"
            "})()",
        )
        ok(
            len(api['missing']) == 0
            and api['mcwBounds'] == [56, 260]
            and api['mcfRows'] == [78, 52, 28, 0]
            and api['mcwHooks']
            and api['mcfHooks'],
            'API: all MCW/MFB/MCF helpers, bounds, MCF_ROWS, MCW_HOOKS, and MCF_HOOKS defined',
            api,
        )
        ok(
            api['mcwOn'] is True
            and api['mcfOn'] is True
            and api['mfbOff'] is False
            and api['mfbCssOk']
            and api['mcfCssOk']
            and api['wTests'] == [0, 0, 0, 0, 0, 56, 260, 120],
            'Defaults enabled, #mfbCss/#mcfCss mounted, and mcwW() validates/rounds 56..260',
            {
                'on': [api['mcwOn'], api['mcfOn'], api['mfbOff']],
                'css': [api['mfbCssOk'], api['mcfCssOk']],
                'wTests': api['wTests'],
            },
        )

        # ---- 2. Pure MCF geometry math (mcfSnap & mcfSq) ----
        math_res = J(
            R,
            "(()=>{"
            "const prevMsq=MCF.msq;"
            "MCF.msq=80;"
            "const out={"
            "  snap:[mcfSnap(184,80),mcfSnap(183,80),mcfSnap(158,80),mcfSnap(157,80),mcfSnap(131,80),mcfSnap(107,80),mcfSnap(70,80)],"
            "  sqFit:mcfSq(90,180),"
            "  sqWideShrink:mcfSq(200,170),"
            "  sqTooShort:mcfSq(140,130)"
            "};"
            "MCF.msq=prevMsq;"
            "return out;"
            "})()",
        )
        ok(
            math_res['snap'] == [184, 158, 158, 132, 108, 80, 70]
            and math_res['sqFit'] == 90
            and math_res['sqWideShrink'] == 92
            and math_res['sqTooShort'] == 130,
            'mcfSnap snaps stereo rows cleanly and mcfSq sizes wide-channel square while preserving rows',
            math_res,
        )

        # ---- 3. Clean 4-track song, open Mixer, verify grips, .mfbi icons, idempotency ----
        R(
            "(()=>{"
            "S.tracks=["
            "  mkTrack('inst','saw','Lead','#4cc9f0'),"
            "  mkTrack('inst','saw','Bass','#ff6b6b'),"
            "  mkTrack('audio',null,'Vox','#3ecf8e'),"
            "  mkTrack('inst','saw','Pad','#f7b731')"
            "];"
            "selT=S.tracks[0].id;"
            "changed(true);"
            "openMixer();"
            "const w=document.getElementById('mixWin');"
            "w.style.width='920px';w.style.height='560px';"
            "renderMixer();mxFit();"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)

        init_mx = J(
            R,
            "(()=>{"
            "const w=document.getElementById('mixWin'),ms=w.querySelector('.mxs');"
            "const strips=[...ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')];"
            "const master=ms.querySelector(':scope>.mx.master');"
            "const grips1=strips.map(m=>m.querySelectorAll(':scope>.mcwG').length);"
            "const icons1=strips.map(m=>m.querySelectorAll('.mxn>.mfbi').length);"
            "const iconBeforeB=strips.every(m=>{const i=m.querySelector('.mxn>.mfbi'),b=m.querySelector('.mxn>b');return !!i&&(!b||i.nextElementSibling===b)&&!!i.querySelector('svg')});"
            "const leadIco=strips[0].querySelector('.mxn>.mfbi').innerHTML;"
            "const voxIco=strips[2].querySelector('.mxn>.mfbi').innerHTML;"
            "renderMixer();"
            "const strips2=[...ms.querySelectorAll(':scope>.mx[data-id]:not(.master)')];"
            "const grips2=strips2.map(m=>m.querySelectorAll(':scope>.mcwG').length);"
            "const icons2=strips2.map(m=>m.querySelectorAll('.mxn>.mfbi').length);"
            "const st=document.getElementById('mcwCss');"
            "return{"
            "  nStrips:strips.length,"
            "  grips1,grips2,icons1,icons2,iconBeforeB,"
            "  masterGrips:master?master.querySelectorAll(':scope>.mcwG').length:-1,"
            "  iconKindDiff:leadIco!==voxIco&&leadIco.includes('<svg')&&voxIco.includes('<svg'),"
            "  hasMcwCss:!!st&&st.textContent.includes('#mixWin .mx>.mcwG'),"
            "  mcwState:MCW_HOOKS.state(),"
            "  mcfState:MCF_HOOKS.state(),"
            "  t0Id:S.tracks[0].id,"
            "  defW:mcwDef(),"
            "  w0:strips2[0].offsetWidth"
            "};"
            "})()",
        )
        ok(
            init_mx['nStrips'] == 4
            and init_mx['grips1'] == [1, 1, 1, 1]
            and init_mx['grips2'] == [1, 1, 1, 1]
            and init_mx['masterGrips'] == 0
            and init_mx['hasMcwCss']
            and init_mx['mcwState']['on'] is True
            and init_mx['mcwState']['drag'] is False
            and init_mx['mcwState']['widths'] == [],
            'openMixer/renderMixer mounts #mcwCss and idempotent .mcwG grips on non-master strips only',
            {
                'grips1': init_mx['grips1'],
                'grips2': init_mx['grips2'],
                'masterGrips': init_mx['masterGrips'],
                'mcwState': init_mx['mcwState'],
            },
        )
        ok(
            init_mx['icons1'] == [1, 1, 1, 1]
            and init_mx['icons2'] == [1, 1, 1, 1]
            and init_mx['iconBeforeB']
            and init_mx['iconKindDiff']
            and init_mx['mcfState']['on'] is True
            and init_mx['mcfState']['ref'] == init_mx['t0Id']
            and init_mx['mcfState']['wide'] == [],
            'MFB injects idempotent kind-specific .mfbi header icons; MCF picks first normal strip as ref',
            {
                'icons': [init_mx['icons1'], init_mx['icons2']],
                'iconBeforeB': init_mx['iconBeforeB'],
                'iconKindDiff': init_mx['iconKindDiff'],
                'mcfState': init_mx['mcfState'],
            },
        )

        # ---- 4. MCW_HOOKS.set(), clamping, MCF .mcfW, mcfRef() skip & @container narrow fit ----
        set_res = J(
            R,
            "(()=>{"
            "const t0=S.tracks[0],t1=S.tracks[1],ms=document.querySelector('#mixWin .mxs');"
            "const mx0=()=>ms.querySelector(':scope>.mx[data-id=\"'+t0.id+'\"]');"
            "const ok180=MCW_HOOKS.set(t0.id,180);"
            "const at180={"
            "  ok:ok180,mxw:t0.mxw,w:mx0().offsetWidth,"
            "  cssHas:document.getElementById('mcwCss').textContent.includes('width:180px!important'),"
            "  mcfW:mx0().classList.contains('mcfW'),"
            "  ref:MCF_HOOKS.state().ref,"
            "  wide:MCF_HOOKS.state().wide,"
            "  mcwWidths:MCW_HOOKS.state().widths"
            "};"
            "MCW_HOOKS.set(t0.id,999);"
            "const clampHi=t0.mxw;"
            "MCW_HOOKS.set(t0.id,10);"
            "const clampLo=t0.mxw;"
            "const fsc56=mx0().querySelector('.mxf .fsc');"
            "const fw56=mx0().querySelector('.mxf .fwrap');"
            "const btn56=mx0().querySelector('.mxb button');"
            "const narrow56={"
            "  w:mx0().offsetWidth,"
            "  mcfW:mx0().classList.contains('mcfW'),"
            "  fscDisp:fsc56?getComputedStyle(fsc56).display:'missing',"
            "  fwW:fw56?getComputedStyle(fw56).width:'missing',"
            "  btnMinW:btn56?getComputedStyle(btn56).minWidth:'missing'"
            "};"
            "MCW_HOOKS.set(t0.id,66);"
            "const narrow66={"
            "  w:mx0().offsetWidth,"
            "  fscDisp:fsc56?getComputedStyle(fsc56).display:'missing',"
            "  btnMinW:btn56?getComputedStyle(btn56).minWidth:'missing'"
            "};"
            "const badId=MCW_HOOKS.set('no_such_track_id',150);"
            "const okClr=MCW_HOOKS.set(t0.id,null);"
            "const cleared={"
            "  ok:okClr,hasMxw:'mxw' in t0,w:mx0().offsetWidth,defW:mcwDef(),"
            "  cssGone:!document.getElementById('mcwCss').textContent.includes(t0.id),"
            "  mcfW:mx0().classList.contains('mcfW'),"
            "  ref:MCF_HOOKS.state().ref"
            "};"
            "return{t0Id:t0.id,t1Id:t1.id,at180,clampHi,clampLo,narrow56,narrow66,badId,cleared};"
            "})()",
        )
        ok(
            set_res['at180']['ok'] is True
            and set_res['at180']['mxw'] == 180
            and abs(set_res['at180']['w'] - 180) <= 1
            and set_res['at180']['cssHas']
            and set_res['at180']['mcfW'] is True
            and set_res['at180']['ref'] == set_res['t1Id']
            and set_res['at180']['wide'] == [set_res['t0Id']]
            and set_res['at180']['mcwWidths'] == [[set_res['t0Id'], 180]]
            and set_res['clampHi'] == 260
            and set_res['clampLo'] == 56
            and set_res['badId'] is False,
            'MCW_HOOKS.set widens strip via #mcwCss, clamps 56..260, marks .mcfW, and mcfRef skips resized strip',
            {'at180': set_res['at180'], 'clamps': [set_res['clampLo'], set_res['clampHi']], 'badId': set_res['badId']},
        )
        ok(
            abs(set_res['narrow56']['w'] - 56) <= 1
            and set_res['narrow56']['mcfW'] is False
            and set_res['narrow56']['fscDisp'] == 'none'
            and set_res['narrow56']['fwW'] == '44px'
            and set_res['narrow56']['btnMinW'] == '0px'
            and abs(set_res['narrow66']['w'] - 66) <= 1
            and set_res['narrow66']['fscDisp'] != 'none'
            and set_res['narrow66']['btnMinW'] == '0px',
            'MCF @container narrow queries hide .fsc & shrink .fwrap at <=61.5 px and tighten .mxb buttons at <=71.5 px',
            {'narrow56': set_res['narrow56'], 'narrow66': set_res['narrow66']},
        )
        ok(
            set_res['cleared']['ok'] is True
            and set_res['cleared']['hasMxw'] is False
            and abs(set_res['cleared']['w'] - set_res['cleared']['defW']) <= 1
            and set_res['cleared']['cssGone']
            and set_res['cleared']['mcfW'] is False
            and set_res['cleared']['ref'] == set_res['t0Id'],
            'MCW_HOOKS.set(id, null) clears t.mxw, #mcwCss rule, .mcfW, and restores normal width & mcfRef',
            set_res['cleared'],
        )

        # ---- 5. MCW pointer drag, click isolation, undo, dblclick reset & compact mode ----
        drag_start = J(
            R,
            "(()=>{"
            "const t0=S.tracks[0],ms=document.querySelector('#mixWin .mxs');"
            "const mx=ms.querySelector(':scope>.mx[data-id=\"'+t0.id+'\"]');"
            "const g=mx.querySelector(':scope>.mcwG');"
            "const r=g.getBoundingClientRect();"
            "const w0=mx.offsetWidth,u0=UNDO.length,f0=MCW.n.frame;"
            "window.__mcwDrag={id:t0.id,w0,u0,f0,x0:r.left+3,y0:r.top+20};"
            "g.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,cancelable:true,button:0,pointerId:11,clientX:r.left+3,clientY:r.top+20}));"
            "document.dispatchEvent(new PointerEvent('pointermove',{bubbles:true,cancelable:true,pointerId:11,clientX:r.left+3+64,clientY:r.top+20}));"
            "return{dragInit:MCW_HOOKS.state().drag,bodyDrag:document.body.classList.contains('mcwDrag'),gOn:g.classList.contains('on')};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        drag_mid = J(
            R,
            "(()=>{"
            "const D=window.__mcwDrag,ms=document.querySelector('#mixWin .mxs');"
            "const mx=ms.querySelector(':scope>.mx[data-id=\"'+D.id+'\"]');"
            "const mid={"
            "  drag:MCW_HOOKS.state().drag,"
            "  inlineW:mx.style.width,"
            "  curW:mx.offsetWidth,"
            "  mcfW:mx.classList.contains('mcfW'),"
            "  frameDelta:MCW.n.frame-D.f0,"
            "  expectedW:D.w0+64"
            "};"
            "document.dispatchEvent(new PointerEvent('pointerup',{bubbles:true,cancelable:true,pointerId:11,clientX:D.x0+64,clientY:D.y0}));"
            "const t0=S.tracks[0];"
            "const afterUp={"
            "  drag:MCW_HOOKS.state().drag,"
            "  bodyDrag:document.body.classList.contains('mcwDrag'),"
            "  inlineCleared:mx.style.width==='',"
            "  mxw:t0.mxw,"
            "  w:mx.offsetWidth,"
            "  undoDelta:UNDO.length-D.u0,"
            "  cssHas:document.getElementById('mcwCss').textContent.includes('width:'+t0.mxw+'px!important')"
            "};"
            "let stripClicked=false;"
            "const onClk=()=>{stripClicked=true};"
            "mx.addEventListener('click',onClk);"
            "const g=mx.querySelector(':scope>.mcwG');"
            "g.dispatchEvent(new MouseEvent('click',{bubbles:true,cancelable:true}));"
            "mx.removeEventListener('click',onClk);"
            "const uBeforeDbl=UNDO.length;"
            "g.dispatchEvent(new MouseEvent('dblclick',{bubbles:true,cancelable:true}));"
            "const afterDbl={"
            "  hasMxw:'mxw' in t0,"
            "  w:mx.offsetWidth,"
            "  defW:mcwDef(),"
            "  mcfW:mx.classList.contains('mcfW'),"
            "  undoDelta:UNDO.length-uBeforeDbl"
            "};"
            "MCW_HOOKS.set(t0.id,170);"
            "const win=document.getElementById('mixWin');"
            "win.classList.add('mxcmp');"
            "const cmpGripDisp=getComputedStyle(g).display;"
            "const cmpW=mx.offsetWidth;"
            "win.classList.remove('mxcmp');"
            "MCW_HOOKS.set(t0.id,null);"
            "return{mid,afterUp,stripClicked,afterDbl,cmpGripDisp,cmpW};"
            "})()",
        )
        ok(
            drag_start['dragInit'] is True
            and drag_start['bodyDrag'] is True
            and drag_start['gOn'] is True
            and drag_mid['mid']['drag'] is True
            and drag_mid['mid']['inlineW'] == f"{drag_mid['mid']['expectedW']}px"
            and abs(drag_mid['mid']['curW'] - drag_mid['mid']['expectedW']) <= 1
            and drag_mid['mid']['mcfW'] is True
            and drag_mid['mid']['frameDelta'] >= 1,
            'Single-strip pointer drag updates inline width & .mcfW live in rAF',
            {'start': drag_start, 'mid': drag_mid['mid']},
        )
        ok(
            drag_mid['afterUp']['drag'] is False
            and drag_mid['afterUp']['bodyDrag'] is False
            and drag_mid['afterUp']['inlineCleared'] is True
            and abs(drag_mid['afterUp']['mxw'] - drag_mid['mid']['expectedW']) <= 1
            and abs(drag_mid['afterUp']['w'] - drag_mid['afterUp']['mxw']) <= 1
            and drag_mid['afterUp']['undoDelta'] == 1
            and drag_mid['afterUp']['cssHas'] is True
            and drag_mid['stripClicked'] is False,
            'Drag release commits t.mxw into #mcwCss with 1 undo step; .mcwG click does not bubble to strip',
            {'afterUp': drag_mid['afterUp'], 'stripClicked': drag_mid['stripClicked']},
        )
        ok(
            drag_mid['afterDbl']['hasMxw'] is False
            and abs(drag_mid['afterDbl']['w'] - drag_mid['afterDbl']['defW']) <= 1
            and drag_mid['afterDbl']['mcfW'] is False
            and drag_mid['afterDbl']['undoDelta'] == 1
            and drag_mid['cmpGripDisp'] == 'none'
            and drag_mid['cmpW'] < 120,
            'Double-click on .mcwG resets width + .mcfW with 1 undo; compact mode hides .mcwG and ignores #mcwCss',
            {
                'afterDbl': drag_mid['afterDbl'],
                'cmpGripDisp': drag_mid['cmpGripDisp'],
                'cmpW': drag_mid['cmpW'],
            },
        )

        # ---- 6. MFB groups: .mfbBox, .mfbt, .mfbN, mfbGrips, mfbPlace, mcfRef skip & split groups ----
        mfb_res = J(
            R,
            "(()=>{"
            "groupTracks([S.tracks[0],S.tracks[1]]);"
            "renderMixer();mxFit();"
            "const ms=document.querySelector('#mixWin .mxs');"
            "const G=S.tracks[0],C0=S.tracks[1],C1=S.tracks[2],L0=S.tracks[3];"
            "const mG=ms.querySelector(':scope>.mx[data-id=\"'+G.id+'\"]');"
            "const m0=ms.querySelector(':scope>.mx[data-id=\"'+C0.id+'\"]');"
            "const m1=ms.querySelector(':scope>.mx[data-id=\"'+C1.id+'\"]');"
            "const boxes=[...ms.querySelectorAll(':scope>.mfbBox')];"
            "const b0=boxes[0];"
            "const gTab=mG.querySelector(':scope>.mfbt');"
            "const gIco=mG.querySelector('.mxn>.mfbi');"
            "const gg=mG.querySelector(':scope>.mcwG');"
            "const g0=m0.querySelector(':scope>.mcwG');"
            "const g1=m1.querySelector(':scope>.mcwG');"
            "const expL=mG.offsetLeft-5;"
            "const expW=(m1.offsetLeft+m1.offsetWidth+5)-expL;"
            "const expT=mG.offsetTop-26;"
            "const expH=mG.offsetHeight+31;"
            "const contig={"
            "  gKind:G.kind,"
            "  nBoxes:boxes.length,"
            "  boxFirst:ms.firstElementChild===b0,"
            "  boxLabel:b0?b0.querySelector('b>span>em')?.textContent:'', "
            "  boxGc:b0?b0.style.getPropertyValue('--gc').trim():'',"
            "  gColor:G.color,"
            "  boxGeoOk:!!b0&&parseInt(b0.style.left)===expL&&parseInt(b0.style.width)===expW&&parseInt(b0.style.top)===expT&&parseInt(b0.style.height)===expH,"
            "  gMfbN:mG.classList.contains('mfbN'),"
            "  gNarrow:mG.offsetWidth<m0.offsetWidth&&Math.abs(mG.offsetWidth-80)<=2,"
            "  hasTab:!!gTab&&!!gTab.querySelector('svg'),"
            "  gIcoHidden:gIco?getComputedStyle(gIco).display==='none':false,"
            "  ggHidden:!!gg&&gg.classList.contains('mfbNoG')&&getComputedStyle(gg).display==='none'&&!gg.dataset.mfbg,"
            "  g0Hidden:!!g0&&g0.classList.contains('mfbNoG')&&!g0.dataset.mfbg,"
            "  g1Edge:!!g1&&!g1.classList.contains('mfbNoG')&&g1.dataset.mfbg===G.id,"
            "  mcfRefSkipsG:MCF_HOOKS.state().ref!==G.id&&MCF_HOOKS.state().ref!==null"
            "};"
            "const origOrder=S.tracks.slice();"
            "S.tracks=[G,C0,L0,C1,S.tracks[4]];"
            "renderMixer();mxFit();"
            "const sBoxes=[...ms.querySelectorAll(':scope>.mfbBox')];"
            "const split={"
            "  nBoxes:sBoxes.length,"
            "  b0Cls:sBoxes[0]?[sBoxes[0].classList.contains('mfbD'),sBoxes[0].classList.contains('mfbC'),!!sBoxes[0].querySelector('b>span')]:null,"
            "  b1Cls:sBoxes[1]?[sBoxes[1].classList.contains('mfbD'),sBoxes[1].classList.contains('mfbC'),!!sBoxes[1].querySelector('b>span')]:null"
            "};"
            "S.tracks=origOrder;"
            "renderMixer();mxFit();"
            "return{contig,split};"
            "})()",
        )
        ok(
            mfb_res['contig']['gKind'] == 'group'
            and mfb_res['contig']['nBoxes'] == 1
            and mfb_res['contig']['boxFirst'] is True
            and mfb_res['contig']['boxLabel'] == 'Group 1'
            and mfb_res['contig']['boxGc'] == mfb_res['contig']['gColor']
            and mfb_res['contig']['boxGeoOk'] is True
            and mfb_res['contig']['gMfbN'] is True
            and mfb_res['contig']['gNarrow'] is True
            and mfb_res['contig']['hasTab'] is True
            and mfb_res['contig']['gIcoHidden'] is True
            and mfb_res['contig']['mcfRefSkipsG'] is True,
            'MFB renders continuous .mfbBox behind strips, narrow .mfbN group channel with .mfbt tab, and mcfRef skips group',
            mfb_res['contig'],
        )
        ok(
            mfb_res['contig']['ggHidden'] is True
            and mfb_res['contig']['g0Hidden'] is True
            and mfb_res['contig']['g1Edge'] is True
            and mfb_res['split']['nBoxes'] == 2
            and mfb_res['split']['b0Cls'] == [True, False, True]
            and mfb_res['split']['b1Cls'] == [False, True, False],
            'MFB5 hides inner group grips & arms right-edge [data-mfbg]; split group produces mfbD (labeled) + mfbC (unlabeled)',
            {
                'grips': [mfb_res['contig']['ggHidden'], mfb_res['contig']['g0Hidden'], mfb_res['contig']['g1Edge']],
                'split': mfb_res['split'],
            },
        )

        # ---- 7. MFB5 group-edge proportional drag & dblclick reset ----
        grp_start = J(
            R,
            "(()=>{"
            "const ms=document.querySelector('#mixWin .mxs');"
            "const G=S.tracks[0],C0=S.tracks[1],C1=S.tracks[2];"
            "const mG=ms.querySelector(':scope>.mx[data-id=\"'+G.id+'\"]');"
            "const m0=ms.querySelector(':scope>.mx[data-id=\"'+C0.id+'\"]');"
            "const m1=ms.querySelector(':scope>.mx[data-id=\"'+C1.id+'\"]');"
            "const g1=m1.querySelector(':scope>.mcwG[data-mfbg]');"
            "const r=g1.getBoundingClientRect();"
            "const b0=ms.querySelector(':scope>.mfbBox');"
            "const w0s=[mG.offsetWidth,m0.offsetWidth,m1.offsetWidth];"
            "const T0=w0s[0]+w0s[1]+w0s[2];"
            "const dx=Math.round(T0*0.25);"
            "window.__mfbgD={ids:[G.id,C0.id,C1.id],w0s,T0,dx,boxW0:parseInt(b0.style.width),u0:UNDO.length,x0:r.left+3,y0:r.top+20};"
            "g1.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,cancelable:true,button:0,pointerId:22,clientX:r.left+3,clientY:r.top+20}));"
            "document.dispatchEvent(new PointerEvent('pointermove',{bubbles:true,cancelable:true,pointerId:22,clientX:r.left+3+dx,clientY:r.top+20}));"
            "return{active:!!MFBG.d,bodyDrag:document.body.classList.contains('mcwDrag'),nStrips:MFBG.d?MFBG.d.S.length:0};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)
        grp_end = J(
            R,
            "(()=>{"
            "const D=window.__mfbgD,ms=document.querySelector('#mixWin .mxs');"
            "const els=D.ids.map(id=>ms.querySelector(':scope>.mx[data-id=\"'+id+'\"]'));"
            "const f=(D.T0+D.dx)/D.T0;"
            "const expWs=D.w0s.map(w=>Math.round(Math.max(MCW.min,Math.min(MCW.max,w*f))));"
            "const b0=ms.querySelector(':scope>.mfbBox');"
            "const mid={"
            "  active:!!MFBG.d,"
            "  ws:els.map(m=>m.offsetWidth),"
            "  expWs,"
            "  boxW:parseInt(b0.style.width),"
            "  boxGrew:parseInt(b0.style.width)>D.boxW0+20"
            "};"
            "document.dispatchEvent(new PointerEvent('pointerup',{bubbles:true,cancelable:true,pointerId:22,clientX:D.x0+D.dx,clientY:D.y0}));"
            "const trks=D.ids.map(id=>trkById(id));"
            "const afterUp={"
            "  active:!!MFBG.d,"
            "  bodyDrag:document.body.classList.contains('mcwDrag'),"
            "  undoDelta:UNDO.length-D.u0,"
            "  mxws:trks.map(t=>t.mxw),"
            "  gDroppedMfbN:!els[0].classList.contains('mfbN'),"
            "  wideChildren:els[1].classList.contains('mcfW')&&els[2].classList.contains('mcfW'),"
            "  inlineCleared:els.every(m=>m.style.width===''&&m.style.flexBasis==='')"
            "};"
            "const g1=els[2].querySelector(':scope>.mcwG[data-mfbg]');"
            "const uBeforeDbl=UNDO.length;"
            "g1.dispatchEvent(new MouseEvent('dblclick',{bubbles:true,cancelable:true}));"
            "const afterDbl={"
            "  allMxwCleared:trks.every(t=>!('mxw' in t)),"
            "  undoDelta:UNDO.length-uBeforeDbl,"
            "  cssCleared:D.ids.every(id=>!document.getElementById('mcwCss').textContent.includes(id))"
            "};"
            "renderMixer();mxFit();"
            "return{mid,afterUp,afterDbl};"
            "})()",
        )
        ok(
            grp_start['active'] is True
            and grp_start['bodyDrag'] is True
            and grp_start['nStrips'] == 3
            and grp_end['mid']['active'] is True
            and all(abs(a - e) <= 1 for a, e in zip(grp_end['mid']['ws'], grp_end['mid']['expWs']))
            and grp_end['mid']['boxGrew'] is True,
            'MFB5 group-edge drag scales all 3 group strips proportionally and widens .mfbBox live',
            {'start': grp_start, 'mid': grp_end['mid']},
        )
        ok(
            grp_end['afterUp']['active'] is False
            and grp_end['afterUp']['bodyDrag'] is False
            and grp_end['afterUp']['undoDelta'] == 1
            and all(abs(a - e) <= 1 for a, e in zip(grp_end['afterUp']['mxws'], grp_end['mid']['expWs']))
            and grp_end['afterUp']['gDroppedMfbN'] is True
            and grp_end['afterUp']['wideChildren'] is True
            and grp_end['afterUp']['inlineCleared'] is True
            and grp_end['afterDbl']['allMxwCleared'] is True
            and grp_end['afterDbl']['undoDelta'] == 1
            and grp_end['afterDbl']['cssCleared'] is True,
            'MFB5 release saves group widths, drops .mfbN, sets .mcfW; dblclick resets all group widths with 1 undo',
            {'afterUp': grp_end['afterUp'], 'afterDbl': grp_end['afterDbl']},
        )

        # ---- 8. MCF msqFit snap, mcfOld/mcfPut pixel keep & mcfScroll canvas slide ----
        R(
            "(()=>{"
            "for(let i=0;i<4;i++)S.tracks.push(mkTrack('inst','saw','Extra '+i,'#7fd0ff'));"
            "const w=document.getElementById('mixWin');"
            "w.style.width='460px';w.style.height='560px';"
            "renderMixer();mxFit();"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)

        mcf_prep = J(
            R,
            "(()=>{"
            "const w=document.getElementById('mixWin'),ms=w.querySelector('.mxs');"
            "const msq=parseFloat(w.style.getPropertyValue('--msq'))||0;"
            "const msqh=parseFloat(w.style.getPropertyValue('--msqh'))||0;"
            "const keep0=MCF.n.keep|0;"
            "mxcGeo();"
            "return{msq,msqh,mcfMsq:MCF.msq||0,snapEq:msq>0&&msqh===Math.floor(mcfSnap(msqh,msq)),mxcOk:!!MXC.ok,keep0,canScroll:ms.scrollWidth>ms.clientWidth+30};"
            "})()",
        )
        pg.evaluate(WAIT_FRAMES)

        mcf_scroll = J(
            R,
            "(()=>{"
            "const ms=document.querySelector('#mixWin .mxs');"
            "const keep1=MCF.n.keep|0;"
            "let movedPx=false,slideOk=false,slideDelta=0;"
            "if(MXC.ok&&MXC.cv&&MXC.g&&ms.scrollWidth>ms.clientWidth+25){"
            "  const c=MXC.cv,g=MXC.g;"
            "  const markX=Math.max(30,Math.min(80,Math.floor(c.width*0.25))),markY=Math.min(Math.floor(c.height*0.5),80);"
            "  g.save();g.setTransform(1,0,0,1,0,0);g.fillStyle='rgba(0,255,128,1)';g.fillRect(markX,markY,12,12);g.restore();"
            "  const s0=MCF.n.slide|0;"
            "  ms.scrollLeft=20;"
            "  const dx=Math.round((MXC.sl-ms.scrollLeft)*MXC.ks);"
            "  slideOk=mcfScroll(ms);"
            "  slideDelta=(MCF.n.slide|0)-s0;"
            "  const px=g.getImageData(markX+dx+4,markY+4,1,1).data;"
            "  movedPx=px[1]>200&&px[3]>200;"
            "}"
            "return{keep1,slideOk,slideDelta,movedPx};"
            "})()",
        )
        ok(
            mcf_prep['snapEq'] is True
            and abs(mcf_prep['mcfMsq'] - mcf_prep['msq']) < 0.5
            and mcf_prep['mxcOk'] is True
            and mcf_scroll['keep1'] > mcf_prep['keep0'],
            'MCF snaps --msqh via msqFit and preserves MXC pixels across mxcGeo via mcfOld/mcfPut',
            {'prep': mcf_prep, 'keep1': mcf_scroll['keep1']},
        )
        ok(
            mcf_prep['canScroll'] is True
            and mcf_scroll['slideOk'] is True
            and mcf_scroll['slideDelta'] >= 1
            and mcf_scroll['movedPx'] is True,
            'mcfScroll slides painted pixels on MXC.cv across Mixer scroll without wiping',
            {'canScroll': mcf_prep['canScroll'], 'scroll': mcf_scroll},
        )

        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_kill_switches(b, root):
    print('\n=== Run 2: Kill switches UI.mcwX=false, UI.mfbOff=true, UI.mcfX=false ===', flush=True)
    ctx, pg, R, logs = open_ctx(
        b,
        root,
        [make_ui_init('mcw_r2', {'mcwX': False, 'mfbOff': True, 'mcfX': False})],
    )
    try:
        R(
            "(()=>{"
            "const t0=mkTrack('inst','saw','Lead','#4cc9f0');"
            "const t1=mkTrack('inst','saw','Bass','#ff6b6b');"
            "const t2=mkTrack('audio',null,'Vox','#3ecf8e');"
            "t2.mxw=190;"
            "S.tracks=[t0,t1,t2];"
            "selT=t0.id;"
            "groupTracks([t0,t1]);"
            "changed(true);"
            "openMixer();"
            "const w=document.getElementById('mixWin');"
            "w.style.width='820px';w.style.height='520px';"
            "renderMixer();mxFit();"
            "})()"
        )
        pg.evaluate(WAIT_FRAMES)

        ks = J(
            R,
            "(()=>{"
            "const ms=document.querySelector('#mixWin .mxs');"
            "const t2=S.tracks[S.tracks.length-1];"
            "const mx2=ms.querySelector(':scope>.mx[data-id=\"'+t2.id+'\"]');"
            "const mcwCss=document.getElementById('mcwCss')?.textContent||'';"
            "return{"
            "  mcwOn:mcwOn(),"
            "  mcwHookOn:MCW_HOOKS.state().on,"
            "  nGrips:ms.querySelectorAll(':scope>.mx>.mcwG').length,"
            "  mcwCssHides:mcwCss==='#mixWin .mx>.mcwG{display:none}',"
            "  savedMxwIgnored:mx2?Math.abs(mx2.offsetWidth-mcwDef())<=2:false,"
            "  bodyMfbOff:document.body.classList.contains('mfbOff'),"
            "  nBoxes:ms.querySelectorAll(':scope>.mfbBox').length,"
            "  nTabs:ms.querySelectorAll(':scope>.mx>.mfbt').length,"
            "  nMfbN:ms.querySelectorAll(':scope>.mx.mfbN').length,"
            "  mcfOn:mcfOn(),"
            "  mcfHookOn:MCF_HOOKS.state().on,"
            "  bodyMcfOff:document.body.classList.contains('mcfOff'),"
            "  nMcfW:ms.querySelectorAll(':scope>.mx.mcfW').length,"
            "  mcfRefNull:mcfRef(ms)===null,"
            "  snapPass:mcfSnap(140,80)===140,"
            "  sqPass:mcfSq(200,170)===170,"
            "  scrollFalse:mcfScroll(ms)===false,"
            "  oldNull:mcfOld()===null"
            "};"
            "})()",
        )
        ok(
            ks['mcwOn'] is False
            and ks['mcwHookOn'] is False
            and ks['nGrips'] == 0
            and ks['mcwCssHides'] is True
            and ks['savedMxwIgnored'] is True,
            'UI.mcwX=false disables MCW grips, emits hide-only #mcwCss, and ignores saved t.mxw',
            {k: ks[k] for k in ('mcwOn', 'mcwHookOn', 'nGrips', 'mcwCssHides', 'savedMxwIgnored')},
        )
        ok(
            ks['bodyMfbOff'] is True
            and ks['nBoxes'] == 0
            and ks['nTabs'] == 0
            and ks['nMfbN'] == 0,
            'UI.mfbOff=true sets body.mfbOff and skips .mfbBox, .mfbt, and .mfbN',
            {k: ks[k] for k in ('bodyMfbOff', 'nBoxes', 'nTabs', 'nMfbN')},
        )
        ok(
            ks['mcfOn'] is False
            and ks['mcfHookOn'] is False
            and ks['bodyMcfOff'] is True
            and ks['nMcfW'] == 0
            and ks['mcfRefNull'] is True
            and ks['snapPass'] is True
            and ks['sqPass'] is True
            and ks['scrollFalse'] is True
            and ks['oldNull'] is True,
            'UI.mcfX=false disables MCF body class, .mcfW, mcfRef, mcfSnap, mcfSq, mcfScroll, and mcfOld',
            {
                k: ks[k]
                for k in (
                    'mcfOn',
                    'mcfHookOn',
                    'bodyMcfOff',
                    'nMcfW',
                    'mcfRefNull',
                    'snapPass',
                    'sqPass',
                    'scrollFalse',
                    'oldNull',
                )
            },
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
            run_kill_switches(b, root)
        finally:
            b.close()
    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
