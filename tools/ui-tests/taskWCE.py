#!/usr/bin/env python3
# for: task GEM-85
# target: task WCE (14-15 Dec 2026: window tab engine stages 1 & 2, WCE 1c/1e/1f/1g, WCE 2b/2c/2d/2f — notch/band/spine tabs, gear settings & WCE.wasOpen guard, right-click menu & Keep on the tab, Pin + amber dot, LSP room.ext & relief, Push scaled tab, empty-spot window & Assistant drag, UI.wceX / UI.wceGrab switches)
"""Task WCE (window tab engine — Mixer stage 1, general fwin windows stage 2, empty-spot drag):
   - Run 1 — Default boot (UI.wceX on, UI.wceGrab on, scale=100, xlt=false, pm=3, web mode):
     * API, hooks & 24-window registry completeness:
       - WCE, WCE_HOOKS (win, apply, mix, menu, pin, settings), wceOn, wceCss, wceBtns,
         wceStarred, wceStars, wceSetPin, wceApply, wceZoom, wceMix, wceSettings, wceMixItems,
         wceMenu, wcePushItems, WCE_HIT, wceGrabArm, wceGrabMove, wceAiMove, wceAiPlace exist.
       - WCE.ids matches ['p1mxB','mxVw','mxDev','mxCmp','mxCab','mxSetB'], WCE.names covers
         every id, WCE.gear holds the 8-tooth SVG, and all 24 windows are registered in WCE.win.
     * Stage 1 — Mixer (#mixWin) notch tab, geometry, wells, default stars & idempotency:
       - openMixer() injects #wceCss, adds .wceOn (not .wceBand/.wceSpine), builds .wceT0
         (hidden), .wceN ('Mixer'), .wceGear (role='button', tabIndex=0, aria-label, SVG),
         .wceXi inside .fwc, :scope>.wceRim, and #mixWin>:scope>.wceDot.
       - .fwt.title is 'Drag to move · right-click for the Mixer menu'.
       - Re-running wceMix() / wceApply(mixWin) is idempotent (no duplicate children).
       - Geometry & CSS: #mixWin border-top-right-radius 12px; .fwh position absolute at
         top 0 / right 0, height 30px, border-bottom-left-radius 13px, overflow clip;
         .fwt and .fwc height 22px, .fwc width 22px; tab hugs top-right corner of #mixWin.
       - Default stars: #mxVw has .wceS (display grid), while #mxCmp/#mxCab/#mxSetB lack .wceS
         (display none).
     * Light engine (WCE 1f):
       - LSP_HOOKS.roomOf('#mixWin>.fwh') is registered with lit='#mixWin>.fwh .wceNoLamp' and
         ext='#mixWin .mxs'.
       - LSP_HOOKS.map() registers .wceRim (+2.5) and .fwt/.fwc (-1.5) relief entries.
     * Local hover highlight (.wceHot):
       - Hovering .fwt (.wceN) adds .wceHot to .fwt only; hovering .wceGear adds .wceHot to
         both .wceGear and .fwt; hovering .fwc adds .wceHot to .fwc only; leaving .fwh clears all.
     * Gear click, WCE.wasOpen capture guard & keyboard activation:
       - Clicking #mixWin .wceGear opens #mxsPop within the viewport near the gear.
       - Clicking #mixWin .wceGear again while #mxsPop is open closes it without reopening.
       - Keyboard Enter opens #mxsPop and Space closes it when .wceGear has focus.
     * Right-click context menu (wceMenu), switches & Keep on the tab:
       - Right-clicking #mixWin>.fwh opens #ctxm with head 'Mixer' and rows for Mixer settings,
         Channels show, Compact channels, Cables, Spectrum overlay, Keep on the tab, Pin, Close.
       - Clicking 'Compact channels' toggles UI.mxCompact & #mxCmp.on while keeping #ctxm open.
       - Drilling into 'Keep on the tab' and toggling 'Compact channels' sets
         UI.wceStar.mixWin.mxCmp=true, adds .wceS, and reveals #mxCmp on the tab; toggling again
         hides it and restores default stars.
     * Pinning (.wcePinned, .wceDot) & body.fxmin:
       - Pinning via menu adds .wcePinned, persists UI.wcePin.mixWin=true, shows amber 6x6 .wceDot,
         and hides .fwh (opacity 0) when pointer is away.
       - Hovering #mixWin>.fwh reveals .fwh (opacity 1) and hides .wceDot (opacity 0).
       - Unpinning clears .wcePinned, persists UI.wcePin.mixWin=false, restores .fwh opacity 1.
       - body.fxmin disables transitions on .wceOn>.fwh, .wceDot, and .wceGear svg.
     * Stage 2 — General fwin windows across all fit modes (notch+row, acts/tab, zoom, band, spine):
       - ftsnWin (notch + row '.ftsn1'): .wceOn, .wceN='Snapshots', no gear, .ftsn1[data-wcerow]
         with --wceTW padding-right clearance; menu head 'Mix snapshots' & Close hides window.
       - niMono (notch + row '.nmt' + acts + tab): .wceOn, .wceN='Mono loss', [data-wcerow],
         [data-wcek='again'] button in .fwx; menu lists 'Hear in mono' & 'Measure again' acts plus
         'Measure again' in Keep on the tab; starring 'again' reveals it on the tab.
       - p1pWin (notch + zoom + rowK + settings + menu): .wceOn, .wceN='Push', .wceGear present,
         .p1pTop[data-wcerow], --wceZ set in [0.6, 0.86], [data-a=more] & auto checkbox hidden;
         resizing + p1pFit updates --wceZ; menu lists 'Push settings…', 'Open by itself', 'Screen only'.
       - asmWin (fit:'band', keepTitle:1, keep:['b0','b1']): .wceOn.wceBand, .fwh position relative,
         keeps original .fwt title without .wceN, undo/redo buttons stay .wceS and visible.
       - devWin (fit:'spine', row:'.wrap', keep:['b0'], covers:['b1'], menu): .wceOn.wceSpine,
         vertical .fwh (flex-direction column, width 30px), .fwt writing-mode vertical-rl,
         .fwc order -1, .wrap[data-wcerow], .fwdock starred (.wceS), .dvdock hidden; menu has
         'Back to panel' and omits covered b1 duplicate.
       - vizWin (row:'.vzh', menu): floating Visualizer gets .wceOn, .wceN='Visualizer',
         .vzh[data-wcerow], hides .vzh>b/.vzx/.vzdock, menu has 'Where it sits' submenu.
     * Stage 2d — Empty-spot window drag & Assistant (#aip) drag:
       - ftsnWin: <4px drag on empty .ftsl does not move window; >=4px drag adds .wceGrabbing,
         moves window by delta, and clears .wceGrabbing on pointerup; dragging button[data-a='sv']
         (WCE_HIT) does not move window; UI.wceGrab=false disables empty-spot drag.
       - mixWin (grab:false): dragging empty .fwb does not arm WCE.g or move #mixWin.
       - Assistant (#aip): dragging empty .aim moves #aip (left/top set, right/bottom 'auto',
         .wceGrabbing mid-drag) and persists UI.wceAiPos; dragging [data-aiclr] button does not
         move #aip; aiOpen(false) + aiOpen(true) restores saved UI.wceAiPos via wceAiPlace.
   - Run 2 — Kill switch (UI.wceX = false persisted at boot) & live re-enable:
     * wceOn() is false; openMixer() and ftsnOpen() open without .wceOn/.wceBand/.wceSpine/
       .wcePinned; #mixWin>.fwh is non-absolute full-width chrome with .wceGear/.wceXi/.wceRim/
       .wceDot display:none and #mxCmp/#mxCab/#mxSetB visible; right-clicking #mixWin>.fwh does
       not open wceMenu; empty-spot drag on #ftsnWin does not move it; toggling UI.wceX=true +
       wceMix()/wceApply() live activates .wceOn cleanly.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskWCE.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const WCE={' not in SRC
    or 'function wceApply(' not in SRC
    or 'function wceMenu(' not in SRC
    or 'function wceGrabArm(' not in SRC
    or 'window.WCE_HOOKS=' not in SRC
):
    print('task WCE (window tab engine) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAMES = (
    "()=>new Promise(res=>{let n=3;const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)})"
)
FAIL = []
N = [0]

EXPECTED_WIN_IDS = [
    "mixWin",
    "cmbWin",
    "fhWin",
    "ftcoWin",
    "ft27Win",
    "ftsnWin",
    "niMap",
    "niMono",
    "niJour",
    "niHp",
    "niGain",
    "xtWs",
    "bncWin",
    "audWin",
    "asmLib",
    "p1pWin",
    "asmWin",
    "devWin",
    "ftphWin",
    "wtuWin",
    "gridWin",
    "vnWin",
    "cdmWin",
    "vizWin",
]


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
        "'typeof WCE===\"object\"&&typeof wceApply===\"function\"&&typeof wceMenu===\"function\"&&typeof openMixer===\"function\"&&typeof fwin===\"function\"'"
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


def main():
    root = os.path.dirname(os.path.abspath(F)) or '.'
    with sync_playwright() as pw:
        b = pw.chromium.launch(headless=True, args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (UI.wceX on, UI.wceGrab on)
            # ================================================================
            ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('wce_run1')])
            try:
                # 1. API, hooks & 24-window registry completeness
                api = J(
                    R,
                    "(()=>({"
                    "on:wceOn(),"
                    "ids:WCE.ids,"
                    "namesOk:WCE.ids.every(k=>typeof WCE.names[k]==='string'&&WCE.names[k].length>0),"
                    "gearSvg:typeof WCE.gear==='string'&&WCE.gear.includes('<svg'),"
                    "hitStr:typeof WCE_HIT==='string'&&WCE_HIT.includes('button')&&WCE_HIT.includes('.fwh'),"
                    "hooks:Object.keys(window.WCE_HOOKS||{}).sort(),"
                    "fns:['wceOn','wceCss','wceBtns','wceStarred','wceStars','wceSetPin','wceApply',"
                    "'wceZoom','wceMix','wceSettings','wceMixItems','wceMenu','wcePushItems',"
                    "'wceGrabArm','wceGrabMove','wceAiMove','wceAiPlace']"
                    ".every(k=>typeof eval(k)==='function'),"
                    "winKeys:Object.keys(WCE.win),"
                    "mixMeta:{name:WCE.win.mixWin.name,keep:WCE.win.mixWin.keep,grab:WCE.win.mixWin.grab,"
                    "ext:WCE.win.mixWin.ext,hasSet:typeof WCE.win.mixWin.settings==='function',"
                    "hasMenu:typeof WCE.win.mixWin.menu==='function'},"
                    "asmFit:WCE.win.asmWin.fit,asmKeepTitle:!!WCE.win.asmWin.keepTitle,"
                    "devFit:WCE.win.devWin.fit,devCovers:WCE.win.devWin.covers,"
                    "p1pHasZoom:typeof WCE.win.p1pWin.zoom==='function'&&typeof WCE.win.p1pWin.rowK==='function'"
                    "}))()",
                )
                missing_wins = [k for k in EXPECTED_WIN_IDS if k not in api['winKeys']]
                ok(
                    api['on'] is True
                    and api['ids'] == ['p1mxB', 'mxVw', 'mxDev', 'mxCmp', 'mxCab', 'mxSetB']
                    and api['namesOk']
                    and api['gearSvg']
                    and api['hitStr']
                    and api['fns']
                    and api['hooks'] == ['apply', 'menu', 'mix', 'pin', 'settings', 'win']
                    and not missing_wins
                    and api['mixMeta']['name'] == 'Mixer'
                    and api['mixMeta']['keep'] == ['mxVw']
                    and api['mixMeta']['grab'] is False
                    and api['mixMeta']['ext'] == '#mixWin .mxs'
                    and api['mixMeta']['hasSet']
                    and api['mixMeta']['hasMenu']
                    and api['asmFit'] == 'band'
                    and api['asmKeepTitle']
                    and api['devFit'] == 'spine'
                    and api['devCovers'] == ['b1']
                    and api['p1pHasZoom'],
                    'WCE API, WCE_HOOKS, helpers, and all 24 WCE.win entries are registered',
                    {'missingWins': missing_wins, 'hooks': api['hooks'], 'winCount': len(api['winKeys'])},
                )

                # 2. Stage 1 — Mixer (#mixWin) notch tab, geometry, wells, default stars & idempotency
                R("openMixer()")
                pg.evaluate(WAIT_FRAMES)
                R("wceMix();wceApply(document.getElementById('mixWin'))")
                pg.evaluate(WAIT_FRAMES)

                mix = J(
                    R,
                    "(()=>{const w=document.getElementById('mixWin'),h=w.querySelector(':scope>.fwh'),"
                    "t=h.querySelector('.fwt'),x=h.querySelector('.fwc'),g=h.querySelector('.wceGear'),"
                    "wr=w.getBoundingClientRect(),hr=h.getBoundingClientRect(),"
                    "ws=getComputedStyle(w),hs=getComputedStyle(h),ts=getComputedStyle(t),xs=getComputedStyle(x),"
                    "t0=t.querySelector('.wceT0'),n=t.querySelector('.wceN'),"
                    "vw=w.querySelector('#mxVw'),cmp=w.querySelector('#mxCmp'),cab=w.querySelector('#mxCab'),sb=w.querySelector('#mxSetB');"
                    "return {"
                    "hasCss:!!document.getElementById('wceCss'),"
                    "wceOn:w.classList.contains('wceOn'),"
                    "band:w.classList.contains('wceBand'),"
                    "spine:w.classList.contains('wceSpine'),"
                    "pinned:w.classList.contains('wcePinned'),"
                    "nCount:t.querySelectorAll('.wceN').length,"
                    "t0Count:t.querySelectorAll('.wceT0').length,"
                    "gearCount:t.querySelectorAll('.wceGear').length,"
                    "xiCount:x.querySelectorAll('.wceXi').length,"
                    "rimCount:h.querySelectorAll(':scope>.wceRim').length,"
                    "dotCount:w.querySelectorAll(':scope>.wceDot').length,"
                    "t0Disp:t0?getComputedStyle(t0).display:null,"
                    "nText:n?n.textContent:null,"
                    "fwtTitle:t.title,"
                    "gearRole:g?g.getAttribute('role'):null,"
                    "gearTabIdx:g?g.tabIndex:null,"
                    "gearLabel:g?g.getAttribute('aria-label'):null,"
                    "gearSvg:!!(g&&g.querySelector('svg')),"
                    "wRadiusTR:parseFloat(ws.borderTopRightRadius),"
                    "hPos:hs.position,hTop:parseFloat(hs.top),hRight:parseFloat(hs.right),"
                    "hHeight:parseFloat(hs.height),hRadiusBL:parseFloat(hs.borderBottomLeftRadius),"
                    "hOverflow:hs.overflowX,"
                    "tHeight:parseFloat(ts.height),xHeight:parseFloat(xs.height),xWidth:parseFloat(xs.width),"
                    "cornerDx:Math.abs(hr.right-wr.right),cornerDy:Math.abs(hr.top-wr.top),"
                    "vwStar:!!(vw&&vw.classList.contains('wceS')),"
                    "vwDisp:vw?getComputedStyle(vw).display:null,"
                    "cmpStar:!!(cmp&&cmp.classList.contains('wceS')),"
                    "cmpDisp:cmp?getComputedStyle(cmp).display:null,"
                    "cabStar:!!(cab&&cab.classList.contains('wceS')),"
                    "cabDisp:cab?getComputedStyle(cab).display:null,"
                    "sbStar:!!(sb&&sb.classList.contains('wceS')),"
                    "sbDisp:sb?getComputedStyle(sb).display:null"
                    "}})()",
                )
                ok(
                    mix['hasCss']
                    and mix['wceOn']
                    and not mix['band']
                    and not mix['spine']
                    and not mix['pinned']
                    and mix['nCount'] == 1
                    and mix['t0Count'] == 1
                    and mix['gearCount'] == 1
                    and mix['xiCount'] == 1
                    and mix['rimCount'] == 1
                    and mix['dotCount'] == 1
                    and mix['t0Disp'] == 'none'
                    and mix['nText'] == 'Mixer'
                    and mix['fwtTitle'] == 'Drag to move · right-click for the Mixer menu'
                    and mix['gearRole'] == 'button'
                    and mix['gearTabIdx'] == 0
                    and mix['gearLabel'] == 'Mixer settings'
                    and mix['gearSvg'],
                    'openMixer() builds idempotent WCE notch tab DOM (name well, gear role=button, X icon, rim, dot)',
                    mix,
                )
                ok(
                    abs(mix['wRadiusTR'] - 12) <= 0.5
                    and mix['hPos'] == 'absolute'
                    and abs(mix['hTop']) <= 0.5
                    and abs(mix['hRight']) <= 0.5
                    and abs(mix['hHeight'] - 30) <= 0.5
                    and abs(mix['hRadiusBL'] - 13) <= 0.5
                    and mix['hOverflow'] == 'clip'
                    and abs(mix['tHeight'] - 22) <= 0.5
                    and abs(mix['xHeight'] - 22) <= 0.5
                    and abs(mix['xWidth'] - 22) <= 0.5
                    and mix['cornerDx'] <= 3.0
                    and mix['cornerDy'] <= 3.0
                    and mix['vwStar']
                    and mix['vwDisp'] == 'grid'
                    and not mix['cmpStar']
                    and mix['cmpDisp'] == 'none'
                    and not mix['cabStar']
                    and mix['cabDisp'] == 'none'
                    and not mix['sbStar']
                    and mix['sbDisp'] == 'none',
                    'Mixer notch tab geometry (30px absolute top-right, 22px wells, overflow clip) and default stars (#mxVw only)',
                    {
                        'hPos': mix['hPos'],
                        'hHeight': mix['hHeight'],
                        'hOverflow': mix['hOverflow'],
                        'cornerDx': mix['cornerDx'],
                        'cornerDy': mix['cornerDy'],
                        'vwDisp': mix['vwDisp'],
                        'cmpDisp': mix['cmpDisp'],
                    },
                )

                # 3. Light engine registration (WCE 1f: room.ext + relief)
                lsp = J(
                    R,
                    "(()=>{const rm=window.LSP_HOOKS&&LSP_HOOKS.roomOf('#mixWin>.fwh');"
                    "const mp=window.LSP_HOOKS&&LSP_HOOKS.map?LSP_HOOKS.map():[];"
                    "return {"
                    "hasRoom:!!rm,"
                    "lit:rm&&rm.lit,"
                    "ext:rm&&rm.ext,"
                    "rimRel:mp.find(m=>m[0]===':is(#mixWin,.fwin).wceOn>.fwh>.wceRim')||null,"
                    "wellRel:mp.find(m=>m[0]===':is(#mixWin,.fwin).wceOn>.fwh .fwt,:is(#mixWin,.fwin).wceOn>.fwh .fwc')||null"
                    "}})()",
                )
                ok(
                    lsp['hasRoom']
                    and lsp['lit'] == '#mixWin>.fwh .wceNoLamp'
                    and lsp['ext'] == '#mixWin .mxs'
                    and lsp['rimRel'] is not None
                    and abs(lsp['rimRel'][1] - 2.5) < 1e-6
                    and lsp['wellRel'] is not None
                    and abs(lsp['wellRel'][1] - (-1.5)) < 1e-6,
                    'WCE 1f registers #mixWin>.fwh LSP room with ext="#mixWin .mxs" and +2.5/-1.5 relief map entries',
                    lsp,
                )

                # 4. Local hover highlight (.wceHot)
                pts = J(
                    R,
                    "(()=>{const h=document.querySelector('#mixWin>.fwh');"
                    "const c=el=>{const r=el.getBoundingClientRect();return {x:r.left+r.width/2,y:r.top+r.height/2}};"
                    "const nr=h.querySelector('.fwt').getBoundingClientRect();"
                    "return {name:{x:nr.left+14,y:nr.top+nr.height/2},gear:c(h.querySelector('.wceGear')),close:c(h.querySelector('.fwc'))}})()",
                )
                pg.mouse.move(pts['name']['x'], pts['name']['y'])
                pg.evaluate(WAIT_FRAMES)
                hot_name = J(
                    R,
                    "(()=>{const h=document.querySelector('#mixWin>.fwh');"
                    "return {fwt:h.querySelector('.fwt').classList.contains('wceHot'),"
                    "gear:h.querySelector('.wceGear').classList.contains('wceHot'),"
                    "fwc:h.querySelector('.fwc').classList.contains('wceHot')}})()",
                )
                pg.mouse.move(pts['gear']['x'], pts['gear']['y'])
                pg.evaluate(WAIT_FRAMES)
                hot_gear = J(
                    R,
                    "(()=>{const h=document.querySelector('#mixWin>.fwh');"
                    "return {fwt:h.querySelector('.fwt').classList.contains('wceHot'),"
                    "gear:h.querySelector('.wceGear').classList.contains('wceHot'),"
                    "fwc:h.querySelector('.fwc').classList.contains('wceHot')}})()",
                )
                pg.mouse.move(pts['close']['x'], pts['close']['y'])
                pg.evaluate(WAIT_FRAMES)
                hot_close = J(
                    R,
                    "(()=>{const h=document.querySelector('#mixWin>.fwh');"
                    "return {fwt:h.querySelector('.fwt').classList.contains('wceHot'),"
                    "gear:h.querySelector('.wceGear').classList.contains('wceHot'),"
                    "fwc:h.querySelector('.fwc').classList.contains('wceHot')}})()",
                )
                pg.mouse.move(20, 20)
                pg.evaluate(WAIT_FRAMES)
                hot_out = J(
                    R,
                    "document.querySelectorAll('#mixWin>.fwh .wceHot').length",
                )
                ok(
                    hot_name == {'fwt': True, 'gear': False, 'fwc': False}
                    and hot_gear == {'fwt': True, 'gear': True, 'fwc': False}
                    and hot_close == {'fwt': False, 'gear': False, 'fwc': True}
                    and hot_out == 0,
                    'pointerover/pointerleave updates local .wceHot classes across name well, gear, close well, and clear on leave',
                    {'name': hot_name, 'gear': hot_gear, 'close': hot_close, 'out': hot_out},
                )

                # 5. Gear click, WCE.wasOpen toggle guard & keyboard Enter/Space
                pg.mouse.click(pts['gear']['x'], pts['gear']['y'])
                pg.evaluate(WAIT_FRAMES)
                pop_open = J(
                    R,
                    "(()=>{const p=document.getElementById('mxsPop');if(!p)return {open:false};"
                    "const r=p.getBoundingClientRect();"
                    "return {open:!p.hidden,inView:r.left>=0&&r.top>=0&&r.right<=innerWidth+2&&r.bottom<=innerHeight+2,w:r.width,h:r.height}})()",
                )
                pg.mouse.click(pts['gear']['x'], pts['gear']['y'])
                pg.evaluate(WAIT_FRAMES)
                pop_closed = J(
                    R,
                    "(()=>{const p=document.getElementById('mxsPop');return !p||p.hidden})()",
                )
                # Keyboard Enter to open, Space to close
                R("document.querySelector('#mixWin .wceGear').focus()")
                pg.keyboard.press('Enter')
                pg.evaluate(WAIT_FRAMES)
                pop_kbd_open = J(
                    R,
                    "(()=>{const p=document.getElementById('mxsPop');return !!p&&!p.hidden})()",
                )
                pg.keyboard.press('Space')
                pg.evaluate(WAIT_FRAMES)
                pop_kbd_closed = J(
                    R,
                    "(()=>{const p=document.getElementById('mxsPop');return !p||p.hidden})()",
                )
                ok(
                    pop_open['open']
                    and pop_open['inView']
                    and pop_open['w'] > 100
                    and pop_closed
                    and pop_kbd_open
                    and pop_kbd_closed,
                    'Mixer .wceGear opens #mxsPop in viewport, toggles cleanly on second click (WCE.wasOpen), and responds to Enter/Space',
                    {
                        'open': pop_open,
                        'closed': pop_closed,
                        'kbdOpen': pop_kbd_open,
                        'kbdClosed': pop_kbd_closed,
                    },
                )

                # 6. Right-click context menu (wceMenu), switches & Keep on the tab
                pg.mouse.click(pts['name']['x'], pts['name']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                menu_info = J(
                    R,
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const head=m.querySelector('.mh')?m.querySelector('.mh').textContent.trim():'';"
                    "const labels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "return {open:!m.hidden,head,labels}})()",
                )
                req_labels = [
                    'Mixer settings…',
                    'Channels show',
                    'Compact channels',
                    'Cables',
                    'Spectrum overlay',
                    'Keep on the tab',
                    'Pin',
                    'Close',
                ]
                ok(
                    menu_info['open']
                    and menu_info['head'] == 'Mixer'
                    and all(lbl in menu_info['labels'] for lbl in req_labels),
                    'Right-clicking Mixer tab opens wceMenu with Mixer head and all expected rows',
                    menu_info,
                )

                # Toggle 'Compact channels' switch from the menu (menu stays open)
                cmp0 = J(R, "!!UI.mxCompact")
                R(
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const b=[...m.querySelectorAll('button[data-i]')].find(x=>x.textContent.includes('Compact channels'));"
                    "if(b)b.click()})()"
                )
                pg.evaluate(WAIT_FRAMES)
                cmp1 = J(
                    R,
                    "({compact:!!UI.mxCompact,btnOn:document.getElementById('mxCmp').classList.contains('on'),menuStillOpen:!document.getElementById('ctxm').hidden})",
                )
                # Restore Compact channels
                R(
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const b=[...m.querySelectorAll('button[data-i]')].find(x=>x.textContent.includes('Compact channels'));"
                    "if(b)b.click()})()"
                )
                pg.evaluate(WAIT_FRAMES)
                cmp2 = J(R, "!!UI.mxCompact")
                ok(
                    cmp1['compact'] is (not cmp0)
                    and cmp1['btnOn'] is (not cmp0)
                    and cmp1['menuStillOpen']
                    and cmp2 is cmp0,
                    'Mixer menu Compact channels switch toggles UI.mxCompact and #mxCmp.on in place without closing menu',
                    {'before': cmp0, 'after': cmp1, 'restored': cmp2},
                )

                # Drill into 'Keep on the tab' and star/unstar Compact channels (#mxCmp)
                R(
                    "(()=>{const idx=MENU.findIndex(it=>it&&it.label==='Keep on the tab');if(idx>=0)ovMSub(idx)})()"
                )
                pg.evaluate(WAIT_FRAMES)
                R(
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const b=[...m.querySelectorAll('button[data-i]')].find(x=>x.textContent.includes('Compact channels'));"
                    "if(b)b.click()})()"
                )
                pg.evaluate(WAIT_FRAMES)
                star_on = J(
                    R,
                    "(()=>{const el=document.getElementById('mxCmp');"
                    "return {saved:!!(UI.wceStar&&UI.wceStar.mixWin&&UI.wceStar.mixWin.mxCmp),"
                    "cls:el.classList.contains('wceS'),disp:getComputedStyle(el).display,w:el.offsetWidth}})()",
                )
                # Unstar Compact channels and close menu
                R(
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const b=[...m.querySelectorAll('button[data-i]')].find(x=>x.textContent.includes('Compact channels'));"
                    "if(b)b.click();closeMenu()})()"
                )
                pg.evaluate(WAIT_FRAMES)
                star_off = J(
                    R,
                    "(()=>{const el=document.getElementById('mxCmp');"
                    "return {saved:!!(UI.wceStar&&UI.wceStar.mixWin&&UI.wceStar.mixWin.mxCmp),"
                    "cls:el.classList.contains('wceS'),disp:getComputedStyle(el).display}})()",
                )
                ok(
                    star_on['saved']
                    and star_on['cls']
                    and star_on['disp'] == 'grid'
                    and star_on['w'] >= 20
                    and not star_off['saved']
                    and not star_off['cls']
                    and star_off['disp'] == 'none',
                    'Keep on the tab submenu stars #mxCmp onto the tab (UI.wceStar + .wceS + visible) and unstarring hides it',
                    {'on': star_on, 'off': star_off},
                )

                # 7. Pinning (.wcePinned, .wceDot, hover reveal) & body.fxmin
                pg.mouse.click(pts['name']['x'], pts['name']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                R(
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const b=[...m.querySelectorAll('button[data-i]')].find(x=>x.textContent.trim().startsWith('Pin'));"
                    "if(b)b.click();closeMenu()})()"
                )
                # Move mouse far away and wait past the 0.3s transition delay + 0.12s duration
                pg.mouse.move(10, 10)
                pg.wait_for_timeout(550)
                pin_rest = J(
                    R,
                    "(()=>{const w=document.getElementById('mixWin'),h=w.querySelector(':scope>.fwh'),d=w.querySelector(':scope>.wceDot');"
                    "const hs=getComputedStyle(h),ds=getComputedStyle(d);"
                    "return {cls:w.classList.contains('wcePinned'),saved:!!(UI.wcePin&&UI.wcePin.mixWin),"
                    "hOp:parseFloat(hs.opacity),dDisp:ds.display,dOp:parseFloat(ds.opacity),"
                    "dW:parseFloat(ds.width),dH:parseFloat(ds.height),dBg:ds.backgroundColor}})()",
                )
                # Hover the pinned tab corner -> tab fades in, dot fades out
                pg.mouse.move(pts['name']['x'], pts['name']['y'])
                pg.wait_for_timeout(250)
                pin_hov = J(
                    R,
                    "(()=>{const w=document.getElementById('mixWin'),h=w.querySelector(':scope>.fwh'),d=w.querySelector(':scope>.wceDot');"
                    "return {hOp:parseFloat(getComputedStyle(h).opacity),dOp:parseFloat(getComputedStyle(d).opacity)}})()",
                )
                # Unpin via WCE_HOOKS.pin
                R("WCE_HOOKS.pin(document.getElementById('mixWin'),false)")
                pg.mouse.move(10, 10)
                pg.wait_for_timeout(250)
                unpin_st = J(
                    R,
                    "(()=>{const w=document.getElementById('mixWin'),h=w.querySelector(':scope>.fwh'),d=w.querySelector(':scope>.wceDot');"
                    "return {cls:w.classList.contains('wcePinned'),saved:!!(UI.wcePin&&UI.wcePin.mixWin),"
                    "hOp:parseFloat(getComputedStyle(h).opacity),dDisp:getComputedStyle(d).display}})()",
                )
                ok(
                    pin_rest['cls']
                    and pin_rest['saved']
                    and pin_rest['hOp'] <= 0.05
                    and pin_rest['dDisp'] == 'block'
                    and pin_rest['dOp'] >= 0.95
                    and abs(pin_rest['dW'] - 6) <= 0.5
                    and abs(pin_rest['dH'] - 6) <= 0.5
                    and pin_rest['dBg'] == 'rgb(255, 176, 84)'
                    and pin_hov['hOp'] >= 0.95
                    and pin_hov['dOp'] <= 0.05
                    and not unpin_st['cls']
                    and not unpin_st['saved']
                    and unpin_st['hOp'] >= 0.95
                    and unpin_st['dDisp'] == 'none',
                    'Pin tucks Mixer tab to opacity 0 with 6x6 amber .wceDot, reveals on hover, and unpin restores default',
                    {'rest': pin_rest, 'hov': pin_hov, 'unpin': unpin_st},
                )

                # body.fxmin disables transitions on .wceOn>.fwh, .wceDot, .wceGear svg
                fxmin_st = J(
                    R,
                    "(()=>{document.body.classList.add('fxmin');"
                    "const w=document.getElementById('mixWin');"
                    "const res={h:getComputedStyle(w.querySelector(':scope>.fwh')).transitionProperty,"
                    "d:getComputedStyle(w.querySelector(':scope>.wceDot')).transitionProperty,"
                    "g:getComputedStyle(w.querySelector('.wceGear svg')).transitionProperty};"
                    "document.body.classList.remove('fxmin');return res})()",
                )
                ok(
                    fxmin_st['h'] == 'none' and fxmin_st['d'] == 'none' and fxmin_st['g'] == 'none',
                    'body.fxmin disables CSS transitions on .wceOn>.fwh, .wceDot, and .wceGear svg',
                    fxmin_st,
                )

                # 8. Stage 2 — General fwin windows across fit modes
                # 8a. ftsnWin (notch + row '.ftsn1' clearance + menu Close)
                R("ftsnOpen()")
                pg.evaluate(WAIT_FRAMES)
                ftsn = J(
                    R,
                    "(()=>{const w=document.getElementById('ftsnWin'),h=w.querySelector(':scope>.fwh'),r=w.querySelector('.ftsn1');"
                    "return {wceOn:w.classList.contains('wceOn'),band:w.classList.contains('wceBand'),"
                    "spine:w.classList.contains('wceSpine'),"
                    "name:h.querySelector('.wceN')&&h.querySelector('.wceN').textContent,"
                    "t0:h.querySelector('.wceT0')&&h.querySelector('.wceT0').textContent,"
                    "hasGear:!!h.querySelector('.wceGear'),"
                    "hasRowAttr:!!(r&&r.hasAttribute('data-wcerow')),"
                    "wceTW:parseFloat(w.style.getPropertyValue('--wceTW'))||0,"
                    "rowPadR:r?parseFloat(getComputedStyle(r).paddingRight):0,"
                    "tabPt:{x:h.getBoundingClientRect().left+20,y:h.getBoundingClientRect().top+14}}})()",
                )
                pg.mouse.click(ftsn['tabPt']['x'], ftsn['tabPt']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                ftsn_menu = J(
                    R,
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const head=m.querySelector('.mh')?m.querySelector('.mh').textContent.trim():'';"
                    "const labels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "const cl=[...m.querySelectorAll('button[data-i]')].find(b=>b.textContent.trim()==='Close');"
                    "if(cl)cl.click();"
                    "return {open:!m.hidden,head,labels,closedAfter:document.getElementById('ftsnWin').hidden}})()",
                )
                ok(
                    ftsn['wceOn']
                    and not ftsn['band']
                    and not ftsn['spine']
                    and ftsn['name'] == 'Snapshots'
                    and ftsn['t0'] == 'Mix snapshots'
                    and not ftsn['hasGear']
                    and ftsn['hasRowAttr']
                    and ftsn['wceTW'] >= 60
                    and ftsn['rowPadR'] >= ftsn['wceTW']
                    and ftsn_menu['head'] == 'Mix snapshots'
                    and 'Pin' in ftsn_menu['labels']
                    and 'Close' in ftsn_menu['labels']
                    and ftsn_menu['closedAfter'],
                    'Stage 2 notch+row window (ftsnWin): short name, full menu head, --wceTW row padding-right clearance, and menu Close',
                    {'ftsn': ftsn, 'menu': ftsn_menu},
                )

                # 8b. niMono (notch + row '.nmt' + c.acts + c.tab button 'again')
                R("NI_mlOpen()")
                pg.evaluate(WAIT_FRAMES)
                ni = J(
                    R,
                    "(()=>{const w=document.getElementById('niMono'),h=w.querySelector(':scope>.fwh'),"
                    "r=w.querySelector('.nmt'),ab=h.querySelector('.fwx [data-wcek=\"again\"]');"
                    "const hr=h.getBoundingClientRect();"
                    "return {wceOn:w.classList.contains('wceOn'),"
                    "name:h.querySelector('.wceN')&&h.querySelector('.wceN').textContent,"
                    "rowAttr:!!(r&&r.hasAttribute('data-wcerow')),"
                    "hasTabBtn:!!ab,tabGlyph:ab&&ab.textContent,tabTitle:ab&&ab.title,"
                    "tabDispInit:ab?getComputedStyle(ab).display:null,"
                    "pt:{x:hr.left+20,y:hr.top+14}}})()",
                )
                pg.mouse.click(ni['pt']['x'], ni['pt']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                ni_menu = J(
                    R,
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const labels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "const idx=MENU.findIndex(it=>it&&it.label==='Keep on the tab');"
                    "let keepLabels=[];if(idx>=0){ovMSub(idx);keepLabels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "const b=[...m.querySelectorAll('button[data-i]')].find(x=>x.textContent.includes('Measure again'));if(b)b.click()}"
                    "closeMenu();"
                    "const ab=document.querySelector('#niMono .fwx [data-wcek=\"again\"]');"
                    "const starred=!!(ab&&ab.classList.contains('wceS'))&&getComputedStyle(ab).display==='grid';"
                    "document.querySelector('#niMono .fwc').click();"
                    "return {labels,keepLabels,starred,closed:document.getElementById('niMono').hidden}})()",
                )
                ok(
                    ni['wceOn']
                    and ni['name'] == 'Mono loss'
                    and ni['rowAttr']
                    and ni['hasTabBtn']
                    and ni['tabGlyph'] == '↻'
                    and ni['tabTitle'] == 'Measure again'
                    and ni['tabDispInit'] == 'none'
                    and 'Hear in mono' in ni_menu['labels']
                    and 'Measure again' in ni_menu['labels']
                    and 'Measure again' in ni_menu['keepLabels']
                    and ni_menu['starred']
                    and ni_menu['closed'],
                    'Stage 2 acts+tab window (niMono): c.acts populate menu, c.tab creates [data-wcek="again"] starable onto tab',
                    {'ni': ni, 'menu': ni_menu},
                )

                # 8c. p1pWin (notch + zoom + rowK + settings gear + wcePushItems)
                R("p1pOpen()")
                pg.evaluate(WAIT_FRAMES)
                p1p = J(
                    R,
                    "(()=>{const w=document.getElementById('p1pWin'),h=w.querySelector(':scope>.fwh'),"
                    "top=w.querySelector('.p1pTop'),more=top&&top.querySelector('[data-a=more]'),"
                    "autoLb=top&&top.querySelector('label:has([data-a=auto])'),g=h.querySelector('.wceGear');"
                    "const z0=parseFloat(w.style.getPropertyValue('--wceZ'))||0;"
                    "w.style.width='500px';p1pFit(w);"
                    "const z1=parseFloat(w.style.getPropertyValue('--wceZ'))||0;"
                    "const hr=h.getBoundingClientRect();"
                    "return {wceOn:w.classList.contains('wceOn'),"
                    "name:h.querySelector('.wceN')&&h.querySelector('.wceN').textContent,"
                    "gearTip:g&&g.title,rowAttr:!!(top&&top.hasAttribute('data-wcerow')),"
                    "moreDisp:more?getComputedStyle(more).display:null,"
                    "autoDisp:autoLb?getComputedStyle(autoLb).display:null,"
                    "z0,z1,pt:{x:hr.left+16,y:hr.top+12}}})()",
                )
                pg.mouse.click(p1p['pt']['x'], p1p['pt']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                p1p_menu = J(
                    R,
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const labels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "closeMenu();document.querySelector('#p1pWin .fwc').click();"
                    "return {labels,closed:document.getElementById('p1pWin').hidden}})()",
                )
                ok(
                    p1p['wceOn']
                    and p1p['name'] == 'Push'
                    and p1p['gearTip'] == 'Push settings'
                    and p1p['rowAttr']
                    and p1p['moreDisp'] == 'none'
                    and p1p['autoDisp'] == 'none'
                    and 0.59 <= p1p['z0'] <= 0.87
                    and 0.59 <= p1p['z1'] <= 0.87
                    and p1p['z1'] <= p1p['z0'] + 1e-6
                    and 'Push settings…' in p1p_menu['labels']
                    and 'Open by itself' in p1p_menu['labels']
                    and 'Screen only' in p1p_menu['labels']
                    and p1p_menu['closed'],
                    'Stage 2 Push window (p1pWin): --wceZ tab scaling with p1pFit, gear settings, hidden inline controls, and wcePushItems menu',
                    {'p1p': p1p, 'menu': p1p_menu},
                )

                # 8d. asmWin (fit: 'band', keepTitle: 1, keep: ['b0', 'b1'])
                R(
                    "(()=>{const t=S.tracks[0];const id=t.id+':vol';"
                    "S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.4},{b:4,v:.8}];"
                    "asmOpen(t,id,240,140)})()"
                )
                pg.evaluate(WAIT_FRAMES)
                asm = J(
                    R,
                    "(()=>{const w=document.getElementById('asmWin'),h=w.querySelector(':scope>.fwh'),"
                    "t=h.querySelector('.fwt'),u=h.querySelector('[data-ah=\"u\"]'),r=h.querySelector('[data-ah=\"r\"]');"
                    "const res={wceOn:w.classList.contains('wceOn'),band:w.classList.contains('wceBand'),"
                    "spine:w.classList.contains('wceSpine'),"
                    "hPos:getComputedStyle(h).position,"
                    "hasWceN:!!t.querySelector('.wceN'),hasWceT0:!!t.querySelector('.wceT0'),"
                    "uStar:!!(u&&u.classList.contains('wceS')),uDisp:u?getComputedStyle(u).display:null,"
                    "rStar:!!(r&&r.classList.contains('wceS')),rDisp:r?getComputedStyle(r).display:null};"
                    "w.querySelector('.fwc').click();res.closed=w.hidden;return res})()",
                )
                ok(
                    asm['wceOn']
                    and asm['band']
                    and not asm['spine']
                    and asm['hPos'] == 'relative'
                    and not asm['hasWceN']
                    and not asm['hasWceT0']
                    and asm['uStar']
                    and asm['uDisp'] == 'grid'
                    and asm['rStar']
                    and asm['rDisp'] == 'grid'
                    and asm['closed'],
                    'Stage 2 band fit (asmWin): .wceBand relative full-width bar, keepTitle preserves .fwt, Undo/Redo buttons starred',
                    asm,
                )

                # 8e. devWin (fit: 'spine', row: '.wrap', keep: ['b0'], covers: ['b1'], menu)
                R("devPop(true)")
                pg.wait_for_timeout(120)
                pg.evaluate(WAIT_FRAMES)
                dev = J(
                    R,
                    "(()=>{const w=document.getElementById('devWin'),h=w.querySelector(':scope>.fwh'),"
                    "t=h.querySelector('.fwt'),x=h.querySelector('.fwc'),"
                    "fd=h.querySelector('.fwx>.fwdock'),dd=h.querySelector('.fwx>.dvdock'),"
                    "wrap=w.querySelector('.wrap'),hr=h.getBoundingClientRect();"
                    "const hs=getComputedStyle(h),ts=getComputedStyle(t),xs=getComputedStyle(x);"
                    "return {wceOn:w.classList.contains('wceOn'),spine:w.classList.contains('wceSpine'),"
                    "band:w.classList.contains('wceBand'),"
                    "flexDir:hs.flexDirection,hW:parseFloat(hs.width),"
                    "writingMode:ts.writingMode,fwcOrder:xs.order,"
                    "wrapRow:!!(wrap&&wrap.hasAttribute('data-wcerow')),"
                    "fdStar:!!(fd&&fd.classList.contains('wceS')),"
                    "ddDisp:dd?getComputedStyle(dd).display:null,"
                    "pt:{x:hr.left+hr.width/2,y:hr.top+40}}})()",
                )
                pg.mouse.click(dev['pt']['x'], dev['pt']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                dev_menu = J(
                    R,
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const labels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "closeMenu();devPop(false);"
                    "return {labels,docked:!document.getElementById('fx').classList.contains('popped')}})()",
                )
                ok(
                    dev['wceOn']
                    and dev['spine']
                    and not dev['band']
                    and dev['flexDir'] == 'column'
                    and abs(dev['hW'] - 30) <= 0.5
                    and dev['writingMode'] == 'vertical-rl'
                    and dev['fwcOrder'] == '-1'
                    and dev['wrapRow']
                    and dev['fdStar']
                    and dev['ddDisp'] == 'none'
                    and 'Back to panel' in dev_menu['labels']
                    and 'Put the devices back in their panel' not in dev_menu['labels']
                    and dev_menu['docked'],
                    'Stage 2 spine fit (devWin): vertical 30px spine, vertical-rl title, order -1 close, .fwdock starred, .dvdock hidden & covered in menu',
                    {'dev': dev, 'menu': dev_menu},
                )

                # 8f. vizWin (floating Visualizer: row '.vzh', hidden .vzh>b/.vzx/.vzdock, 'Where it sits' menu)
                R("UI.viz=true;UI.vizDock='float';vizApply()")
                pg.evaluate(WAIT_FRAMES)
                viz = J(
                    R,
                    "(()=>{const w=document.getElementById('vizWin'),h=w&&w.querySelector(':scope>.fwh'),"
                    "vzh=w&&w.querySelector('.vzh'),vb=w&&w.querySelector('.vzh>b'),"
                    "vx=w&&w.querySelector('.vzx'),vd=w&&w.querySelector('.vzdock');"
                    "const hr=h?h.getBoundingClientRect():{left:0,top:0};"
                    "return {hasW:!!w,wceOn:!!(w&&w.classList.contains('wceOn')),"
                    "name:h&&h.querySelector('.wceN')&&h.querySelector('.wceN').textContent,"
                    "rowAttr:!!(vzh&&vzh.hasAttribute('data-wcerow')),"
                    "vbDisp:vb?getComputedStyle(vb).display:null,"
                    "vxDisp:vx?getComputedStyle(vx).display:null,"
                    "vdDisp:vd?getComputedStyle(vd).display:null,"
                    "pt:{x:hr.left+20,y:hr.top+14}}})()",
                )
                pg.mouse.click(viz['pt']['x'], viz['pt']['y'], button='right')
                pg.evaluate(WAIT_FRAMES)
                viz_menu = J(
                    R,
                    "(()=>{const m=document.getElementById('ctxm');"
                    "const labels=[...m.querySelectorAll('button[data-i]')].map(b=>{const l=b.querySelector('.mlab');return((l&&l.firstChild?l.firstChild.textContent:b.textContent)||'').trim()});"
                    "closeMenu();UI.viz=false;UI.vizDock='bottom';vizApply();"
                    "return {labels}})()",
                )
                ok(
                    viz['hasW']
                    and viz['wceOn']
                    and viz['name'] == 'Visualizer'
                    and viz['rowAttr']
                    and viz['vbDisp'] == 'none'
                    and viz['vxDisp'] == 'none'
                    and viz['vdDisp'] == 'none'
                    and 'Where it sits' in viz_menu['labels'],
                    'Stage 2 floating Visualizer (vizWin): .wceOn, .vzh[data-wcerow], hides own header controls, menu has Where it sits',
                    {'viz': viz, 'menu': viz_menu},
                )

                # 9. Stage 2d — Empty-spot window drag (ftsnWin + WCE_HIT + UI.wceGrab=false + mixWin grab:false + #aip)
                R("ftsnOpen()")
                pg.evaluate(WAIT_FRAMES)
                ft_geo = J(
                    R,
                    "(()=>{const w=document.getElementById('ftsnWin');"
                    "w.style.left='300px';w.style.top='180px';"
                    "const l=w.querySelector('.ftsl'),lr=l.getBoundingClientRect(),"
                    "sv=w.querySelector('button[data-a=\"sv\"]'),sr=sv.getBoundingClientRect();"
                    "return {l0:w.offsetLeft,t0:w.offsetTop,"
                    "empty:{x:lr.left+lr.width/2,y:lr.top+Math.max(20,lr.height/2)},"
                    "btn:{x:sr.left+sr.width/2,y:sr.top+sr.height/2}}})()",
                )
                # 9a. < 4px movement does NOT drag
                pg.mouse.move(ft_geo['empty']['x'], ft_geo['empty']['y'])
                pg.mouse.down()
                pg.mouse.move(ft_geo['empty']['x'] + 2, ft_geo['empty']['y'] + 1)
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                ft_small = J(
                    R,
                    "(()=>{const w=document.getElementById('ftsnWin');return {l:w.offsetLeft,t:w.offsetTop,grab:w.classList.contains('wceGrabbing')}})()",
                )
                # 9b. >= 4px drag moves window & sets/clears .wceGrabbing
                pg.mouse.move(ft_geo['empty']['x'], ft_geo['empty']['y'])
                pg.mouse.down()
                pg.mouse.move(ft_geo['empty']['x'] + 70, ft_geo['empty']['y'] + 45, steps=5)
                pg.evaluate(WAIT_FRAMES)
                ft_mid_grab = J(R, "document.getElementById('ftsnWin').classList.contains('wceGrabbing')")
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                ft_after = J(
                    R,
                    "(()=>{const w=document.getElementById('ftsnWin');"
                    "const sv=w.querySelector('button[data-a=\"sv\"]'),sr=sv.getBoundingClientRect(),"
                    "l=w.querySelector('.ftsl'),lr=l.getBoundingClientRect();"
                    "return {l:w.offsetLeft,t:w.offsetTop,grab:w.classList.contains('wceGrabbing'),"
                    "btn:{x:sr.left+sr.width/2,y:sr.top+sr.height/2},"
                    "empty:{x:lr.left+lr.width/2,y:lr.top+Math.max(20,lr.height/2)}}})()",
                )
                # 9c. Dragging a WCE_HIT control (Save button) does NOT move window
                pg.mouse.move(ft_after['btn']['x'], ft_after['btn']['y'])
                pg.mouse.down()
                pg.mouse.move(ft_after['btn']['x'] + 50, ft_after['btn']['y'] + 30, steps=4)
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                ft_btn_after = J(
                    R,
                    "(()=>{const w=document.getElementById('ftsnWin');return {l:w.offsetLeft,t:w.offsetTop}})()",
                )
                # 9d. UI.wceGrab=false disables empty-spot drag
                R("UI.wceGrab=false")
                pg.mouse.move(ft_after['empty']['x'], ft_after['empty']['y'])
                pg.mouse.down()
                pg.mouse.move(ft_after['empty']['x'] + 60, ft_after['empty']['y'] + 40, steps=4)
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                ft_off_after = J(
                    R,
                    "(()=>{const w=document.getElementById('ftsnWin');UI.wceGrab=true;w.hidden=true;return {l:w.offsetLeft,t:w.offsetTop}})()",
                )
                ok(
                    abs(ft_small['l'] - ft_geo['l0']) <= 1
                    and abs(ft_small['t'] - ft_geo['t0']) <= 1
                    and not ft_small['grab']
                    and ft_mid_grab
                    and abs((ft_after['l'] - ft_geo['l0']) - 70) <= 6
                    and abs((ft_after['t'] - ft_geo['t0']) - 45) <= 6
                    and not ft_after['grab']
                    and abs(ft_btn_after['l'] - ft_after['l']) <= 1
                    and abs(ft_btn_after['t'] - ft_after['t']) <= 1
                    and abs(ft_off_after['l'] - ft_after['l']) <= 1
                    and abs(ft_off_after['t'] - ft_after['t']) <= 1,
                    'WCE 2d empty-spot drag moves ftsnWin past 4px threshold, ignores <4px / WCE_HIT controls / UI.wceGrab=false',
                    {
                        'init': {'l': ft_geo['l0'], 't': ft_geo['t0']},
                        'small': ft_small,
                        'midGrab': ft_mid_grab,
                        'after': {'l': ft_after['l'], 't': ft_after['t'], 'grab': ft_after['grab']},
                        'btn': ft_btn_after,
                        'grabOff': ft_off_after,
                    },
                )

                # 9e. Mixer (grab: false) never arms empty-spot drag
                mx_geo = J(
                    R,
                    "(()=>{const w=document.getElementById('mixWin'),b=w.querySelector(':scope>.fwb'),r=b.getBoundingClientRect();"
                    "return {l0:w.offsetLeft,t0:w.offsetTop,x:r.left+r.width/2,y:r.bottom-12}})()",
                )
                pg.mouse.move(mx_geo['x'], mx_geo['y'])
                pg.mouse.down()
                pg.mouse.move(mx_geo['x'] + 60, mx_geo['y'] + 40, steps=4)
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                mx_after = J(
                    R,
                    "(()=>{const w=document.getElementById('mixWin');return {l:w.offsetLeft,t:w.offsetTop}})()",
                )
                ok(
                    abs(mx_after['l'] - mx_geo['l0']) <= 1 and abs(mx_after['t'] - mx_geo['t0']) <= 1,
                    'Mixer (grab:false) does not move on empty-spot drag inside .fwb',
                    {'before': mx_geo, 'after': mx_after},
                )

                # 9f. Assistant (#aip) empty-spot drag + UI.wceAiPos persistence & reopen restore
                R("delete UI.wceAiPos;aiOpen(true)")
                pg.evaluate(WAIT_FRAMES)
                ai_geo = J(
                    R,
                    "(()=>{const w=document.getElementById('aip'),sp=w.querySelector('.aih .ibsp'),"
                    "clr=w.querySelector('[data-aiclr]');"
                    "const sr=sp.getBoundingClientRect(),cr=clr.getBoundingClientRect();"
                    "return {l0:w.offsetLeft,t0:w.offsetTop,"
                    "spot:{x:sr.left+sr.width/2,y:sr.top+sr.height/2},"
                    "btn:{x:cr.left+cr.width/2,y:cr.top+cr.height/2}}})()",
                )
                # Dragging Clear button does NOT move #aip
                pg.mouse.move(ai_geo['btn']['x'], ai_geo['btn']['y'])
                pg.mouse.down()
                pg.mouse.move(ai_geo['btn']['x'] - 50, ai_geo['btn']['y'] + 40, steps=4)
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                ai_btn = J(
                    R,
                    "(()=>{const w=document.getElementById('aip');return {l:w.offsetLeft,t:w.offsetTop}})()",
                )
                # Dragging empty header spacer (.ibsp) moves #aip and saves UI.wceAiPos
                pg.mouse.move(ai_geo['spot']['x'], ai_geo['spot']['y'])
                pg.mouse.down()
                pg.mouse.move(ai_geo['spot']['x'] - 90, ai_geo['spot']['y'] + 60, steps=5)
                pg.evaluate(WAIT_FRAMES)
                ai_mid_grab = J(R, "document.getElementById('aip').classList.contains('wceGrabbing')")
                pg.mouse.up()
                pg.evaluate(WAIT_FRAMES)
                ai_after = J(
                    R,
                    "(()=>{const w=document.getElementById('aip');"
                    "return {l:w.offsetLeft,t:w.offsetTop,right:w.style.right,bottom:w.style.bottom,"
                    "grab:w.classList.contains('wceGrabbing'),saved:UI.wceAiPos||null}})()",
                )
                # Close, reset inline left/top, reopen via aiOpen(true) -> wceAiPlace restores UI.wceAiPos
                R(
                    "aiOpen(false);"
                    "(()=>{const w=document.getElementById('aip');w.style.left='12px';w.style.top='12px'})();"
                    "aiOpen(true)"
                )
                pg.evaluate(WAIT_FRAMES)
                ai_reopen = J(
                    R,
                    "(()=>{const w=document.getElementById('aip');const res={l:w.offsetLeft,t:w.offsetTop};aiOpen(false);return res})()",
                )
                ok(
                    abs(ai_btn['l'] - ai_geo['l0']) <= 1
                    and abs(ai_btn['t'] - ai_geo['t0']) <= 1
                    and ai_mid_grab
                    and not ai_after['grab']
                    and ai_after['right'] == 'auto'
                    and ai_after['bottom'] == 'auto'
                    and abs((ai_after['l'] - ai_geo['l0']) - (-90)) <= 6
                    and abs((ai_after['t'] - ai_geo['t0']) - 60) <= 6
                    and ai_after['saved'] is not None
                    and abs(ai_after['saved']['l'] - ai_after['l']) <= 2
                    and abs(ai_after['saved']['t'] - ai_after['t']) <= 2
                    and abs(ai_reopen['l'] - ai_after['l']) <= 2
                    and abs(ai_reopen['t'] - ai_after['t']) <= 2,
                    'Assistant (#aip) empty-spot drag ignores buttons, moves panel, persists UI.wceAiPos, and restores on aiOpen()',
                    {
                        'init': {'l': ai_geo['l0'], 't': ai_geo['t0']},
                        'btn': ai_btn,
                        'midGrab': ai_mid_grab,
                        'after': ai_after,
                        'reopen': ai_reopen,
                    },
                )

                ok(len(logs) == 0, 'zero console/page errors in Run 1 (WCE default on)', logs[:5])
            finally:
                ctx.close()

            # ================================================================
            # RUN 2: Kill switch (UI.wceX = false persisted at boot) + live re-enable
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(
                b,
                root,
                [make_ui_init('wce_run2', {'wceX': False})],
            )
            try:
                R2("openMixer();ftsnOpen()")
                pg2.evaluate(WAIT_FRAMES)
                off_st = J(
                    R2,
                    "(()=>{const mw=document.getElementById('mixWin'),mh=mw.querySelector(':scope>.fwh'),"
                    "fw=document.getElementById('ftsnWin'),"
                    "g=mh.querySelector('.wceGear'),xi=mh.querySelector('.wceXi'),"
                    "rm=mh.querySelector(':scope>.wceRim'),dt=mw.querySelector(':scope>.wceDot'),"
                    "cmp=mw.querySelector('#mxCmp'),cab=mw.querySelector('#mxCab'),sb=mw.querySelector('#mxSetB');"
                    "const mhr=mh.getBoundingClientRect(),mwr=mw.getBoundingClientRect();"
                    "return {on:wceOn(),"
                    "mWceOn:mw.classList.contains('wceOn'),fWceOn:fw.classList.contains('wceOn'),"
                    "mPinned:mw.classList.contains('wcePinned'),"
                    "hPos:getComputedStyle(mh).position,"
                    "hFullW:mhr.width>=mwr.width-40,"
                    "gearDisp:g?getComputedStyle(g).display:'none',"
                    "xiDisp:xi?getComputedStyle(xi).display:'none',"
                    "rimDisp:rm?getComputedStyle(rm).display:'none',"
                    "dotDisp:dt?getComputedStyle(dt).display:'none',"
                    "cmpVis:cmp?getComputedStyle(cmp).display!=='none':false,"
                    "cabVis:cab?getComputedStyle(cab).display!=='none':false,"
                    "sbVis:sb?getComputedStyle(sb).display!=='none':false,"
                    "fRowAttr:!!fw.querySelector('[data-wcerow]'),"
                    "mTabPt:{x:mhr.left+30,y:mhr.top+14},"
                    "fL0:fw.offsetLeft,fT0:fw.offsetTop,"
                    "fEmpty:{x:fw.querySelector('.ftsl').getBoundingClientRect().left+40,"
                    "y:fw.querySelector('.ftsl').getBoundingClientRect().top+30}}})()",
                )
                # Right-click on Mixer .fwh does NOT open wceMenu when UI.wceX=false
                pg2.mouse.click(off_st['mTabPt']['x'], off_st['mTabPt']['y'], button='right')
                pg2.evaluate(WAIT_FRAMES)
                off_menu_hidden = J(R2, "document.getElementById('ctxm').hidden")

                # Empty-spot drag on ftsnWin does NOT move it when UI.wceX=false
                pg2.mouse.move(off_st['fEmpty']['x'], off_st['fEmpty']['y'])
                pg2.mouse.down()
                pg2.mouse.move(off_st['fEmpty']['x'] + 60, off_st['fEmpty']['y'] + 40, steps=4)
                pg2.mouse.up()
                pg2.evaluate(WAIT_FRAMES)
                off_drag = J(
                    R2,
                    "(()=>{const fw=document.getElementById('ftsnWin');return {l:fw.offsetLeft,t:fw.offsetTop}})()",
                )
                ok(
                    off_st['on'] is False
                    and not off_st['mWceOn']
                    and not off_st['fWceOn']
                    and not off_st['mPinned']
                    and off_st['hPos'] != 'absolute'
                    and off_st['hFullW']
                    and off_st['gearDisp'] == 'none'
                    and off_st['xiDisp'] == 'none'
                    and off_st['rimDisp'] == 'none'
                    and off_st['dotDisp'] == 'none'
                    and off_st['cmpVis']
                    and off_st['cabVis']
                    and off_st['sbVis']
                    and not off_st['fRowAttr']
                    and off_menu_hidden
                    and abs(off_drag['l'] - off_st['fL0']) <= 1
                    and abs(off_drag['t'] - off_st['fT0']) <= 1,
                    'Kill switch UI.wceX=false restores full-width Mixer bar, hides WCE pieces, skips wceMenu and empty-spot drag',
                    {'off': off_st, 'menuHidden': off_menu_hidden, 'drag': off_drag},
                )

                # Live re-enable activates .wceOn cleanly on both windows
                R2("UI.wceX=true;wceMix();wceApply(document.getElementById('ftsnWin'))")
                pg2.evaluate(WAIT_FRAMES)
                re_on = J(
                    R2,
                    "(()=>{const mw=document.getElementById('mixWin'),fw=document.getElementById('ftsnWin');"
                    "return {on:wceOn(),mWceOn:mw.classList.contains('wceOn'),"
                    "fWceOn:fw.classList.contains('wceOn'),"
                    "mPos:getComputedStyle(mw.querySelector(':scope>.fwh')).position,"
                    "fRowAttr:!!fw.querySelector('.ftsn1[data-wcerow]')}})()",
                )
                ok(
                    re_on['on'] is True
                    and re_on['mWceOn']
                    and re_on['fWceOn']
                    and re_on['mPos'] == 'absolute'
                    and re_on['fRowAttr'],
                    'Live re-enable (UI.wceX=true + wceMix/wceApply) restores WCE notch chrome and [data-wcerow]',
                    re_on,
                )
                ok(len(logs2) == 0, 'zero console/page errors in Run 2 (UI.wceX=false kill switch)', logs2[:5])
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f"\nSummary: {N[0] - len(FAIL)}/{N[0]} passed" + (f" ({len(FAIL)} failed)" if FAIL else ""), flush=True)
    if FAIL:
        sys.exit(1)


if __name__ == '__main__':
    main()
