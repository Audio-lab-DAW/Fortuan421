#!/usr/bin/env python3
# for: task GEM-86
# target: task SFB & task SF2 (12 Dec 2026: rebuilt fixed-size Settings window — 10 tabs, sub-pages, Removed drawer with bring-back, folded ? hints, Monitoring & Protection consolidation, side-rail-only glass & LSP room/relief, ST5.show/ST5.go/#st5Strip doors, #setX close; SF2 interactive Mixer picture + hover + slider sizing + fader design sync, Shortcuts keyboard map + modifier layers + semantic pages + search, Performance 3-way In the background control + Removed drawer toggle, and UI.sf2X / UI.sfbX kill switches)
"""Task SFB & Task SF2 (rebuilt Settings window + second-round Mixer/Shortcuts/Performance UI):
   - Run 1 — Default boot (UI.sfbX on, UI.sf2X on, scale=100, xlt=false, pm=3, web mode):
     * API, stylesheets & registries:
       - SFB and SF2 globals expose their full helpers; #sfbCss and #sf2Css are mounted.
       - SFB.on() and SF2.on() are true; SFB.keys === SF2.keys.
       - SFB.T holds all 10 tabs in order (general, look, perf, keys, arrange, mixer, audio,
         record, project, export), each with an SVG path in SFB.I.
       - SF2.KP holds all 10 semantic Shortcuts categories; SF2.pageOf() routes representative
         SCA actions into each category; SFB.R contains SF2's perfBg and lookGlLv entries.
     * Lazy build on openSettings(), chrome, layout & engine hooks:
       - Before first openSettings(), SFB.done is false; after openSettings(), SFB.done is true,
         #set.hidden is false, #set has .sfb, and .setw inline width/height are cleared.
       - Fixed-size CSS grid layout: .setw display:grid, resize:none, width <= 1180, height <= 760.
       - Chrome: #sfbRail[role=tablist] (10 .sfbN tabs), #sfbHead (#sfbT, #sfbSub, #sfbHr with
         #st7Pg Reset this page, moved .scTop), #sfbRm (#sfbRmB, #sfbRmN, #sfbRmL[hidden]),
         #sfbPlate, #genReset in #setNav, #st5Strip above #sfbHead, and visible #setX close button
         while .setw>.sh>b stays hidden.
       - Audio Monitoring & Protection consolidation: #sfbMon lives in section[data-page=audio]
         with data-sfb-s='audio.devices' and contains #ifdMonG (#balR, #monoChk, #swapChk).
       - Glass engine hook: glfCands() swaps #set.sfb>.sheet to #setNav (side rail only).
       - Light engine hook: LSP_HOOKS.roomOf('#set.sfb .setw') is registered (own, matte) and
         LSP_HOOKS.map() registers #setBody (0), cards/wells (-2), and rail/sub tabs (+2.5).
       - Re-opening Settings (closeSet() + openSettings()) is idempotent (no duplicate chrome).
     * Tabs, sub-pages, remembered sub-page, folded ? hints & old doors:
       - Clicking every rail tab updates SFB.tab, #set[data-sfb-tab], #sfbT, --sfc, aria-selected,
         and #sfbSub (chips when >1 sub-page, empty when 1 sub-page like perf/export).
       - Switching sub-pages on multi-page tabs (Look, Arrange, Mixer, Audio, Project) updates
         #set[data-sfb-sub], SFB.sub[tab], aria-selected, and toggles .sfbOff on sibling cards.
       - Returning to a tab remembers its last selected sub-page.
       - Folded ? hints: .sfbQ buttons exist on cards with p.hint/.glnote and toggle .sfbHintOn.
       - Legacy doors keep working: ST5.go('glass') -> look.glass, ST5.go('mixer','#mtrSet') ->
         mixer.meters, ST5.go('dac') -> audio.dac, ST5.go('files') -> project.file, plus
         #st5Strip [data-st5r=cpu] -> perf and [data-st5r=glass] -> look.glass.
     * Removed drawer (#sfbRm) & UI.sfbBack bring-back:
       - Hidden on keys (0 removed items); visible with exact count on tabs with removed items.
       - Clicking #sfbRmB toggles #sfbRmL, aria-expanded, and #sfbRm.open.
       - On Mixer, #st5Mx starts .sfbGone; clicking [data-sfbk=mxDoor] sets UI.sfbBack.mxDoor=1,
         updates button to 'Back in the tab' (aria-pressed=true, .sfbRi.back), and clears .sfbGone;
         clicking again removes UI.sfbBack.mxDoor and re-applies .sfbGone.
       - On Look > Glass, [data-pr=gl_lv] toggles .sfbGone via [data-sfbk=lookGlLv].
     * Task SF2 Part 1 — Mixer interactive picture (#sf2Mx):
       - Opening Mixer > Mixer mounts #sf2Mx inside #mxsSet.sf2On with 2 channel strips (Kick,
         Bass), Master strip (.sf2s.ms), cables (.p.cab), and 3 .sf2fd[data-fdsel=1] previews.
       - Clicking parts (.p[data-k=fx], .p[data-k=mTp], .p[data-k=cab]) flips matching checkboxes,
         updates UI.mxs, and toggles .off on the picture; direct checkbox flips sync back.
       - Moving [data-mxs=w], [data-mxs=mw], [data-mxs=fh] range sliders updates --sw/--mw/--fh.
       - Hovering (mouseover) checkbox/range labels and picture parts syncs .sf2hl and data-hl.
       - Calling fdqPick(9) updates #sf2Mx[data-fd=9] and .fdp.fd9 previews (then restores).
     * Task SF2 Part 2 — Shortcuts keyboard map (#sf2Kb), semantic pages & search:
       - Opening Shortcuts shows .scTop in #sfbHead, mounts #sf2Kb before #scBody, and builds
         #sfbSub chips starting with Keyboard followed by non-empty semantic pages whose counts
         sum to all .scr rows.
       - Keyboard view (SFB.kg=0): #sf2Kb visible, #scBody.sfbOff, .sf2L modifier layer tabs,
         6 .sf2R rows (.fn first), bound .sf2k.has keys, and .sf2G list below.
       - Switching modifier layers (e.g. Plain keys) updates SF2.kl, aria-selected, and .sf2k.held.
       - Hovering a .sf2k.has key adds .hl to both the key and its .sf2g row.
       - Clicking a .sf2k.has key calls SF2.goRow(): switches to that command's semantic page,
         hides #sf2Kb, reveals #scBody, and flashes .scr[data-id=...].sf2Fl.
       - Typing in #scQ hides #sf2Kb, clears #sfbSub, sets #scBody.sfbAll, and shows matches;
         clearing #scQ restores category chips cleanly.
     * Task SF2 Part 3 — Performance In the background 3-way control (#sf2Bg):
       - Opening Performance mounts #sf2Bg (radiogroup: rest / pics / awake), renames
         [data-pr=bgf] b.pmq to 'Freeze idle instruments', and hides [data-pr=aoF]/[data-pr=aoV].
       - Clicking pics / awake / rest syncs #aoFrz, #aoVis, UI.aoFreeze, UI.aoVisuals, and
         aria-checked across all three states.
       - Bringing back perfBg in the Removed drawer hides #sf2Bg and shows [data-pr=aoF]/[data-pr=aoV];
         toggling it back restores #sf2Bg.
     * Closing via #setX hides #set cleanly.
   - Run 2 — Kill switch UI.sf2X = false (SFB on, SF2 off):
     * SFB.on() is true, SF2.on() is false; SFB.R omits perfBg/lookGlLv.
     * Mixer has no #sf2Mx/.sf2On; Shortcuts has no #sf2Kb and uses SFB's <=32-row group chips
       (.sfbK without .sf2K); Performance has no #sf2Bg, keeps [data-pr=aoF]/[data-pr=aoV] visible,
       and preserves 'Background freeze' text.
   - Run 3 — Kill switch UI.sfbX = false (both SFB and SF2 off):
     * SFB.on() and SF2.on() are false; openSettings() keeps legacy ST5 chrome (SFB.done=false,
       no #set.sfb, no #sfbRail/#sfbHead/#sfbRm/#sfbPlate/#sf2Mx/#sf2Kb/#sf2Bg, #st5Head visible,
       and glfCands leaves #set>.sheet untouched).
   - Zero console/page errors across all three runs.
   python3 tools/ui-tests/taskSFB.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const SFB={' not in SRC
    or 'window.SFB=SFB' not in SRC
    or 'const SF2={' not in SRC
    or 'window.SF2=SF2' not in SRC
):
    print('task SFB / task SF2 is not in this index.html yet: nothing to test')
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

EXPECTED_TABS = [
    "general",
    "look",
    "perf",
    "keys",
    "arrange",
    "mixer",
    "audio",
    "record",
    "project",
    "export",
]
EXPECTED_SF2_KP = [
    "transport",
    "project",
    "edit",
    "clips",
    "notes",
    "sound",
    "view",
    "insight",
    "make",
    "help",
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
        "'typeof SFB===\"object\"&&typeof SF2===\"object\"&&typeof ST5===\"object\"&&typeof openSettings===\"function\"&&typeof closeSet===\"function\"'"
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


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (UI.sfbX on, UI.sf2X on)
            # ================================================================
            ctx, pg, R, logs = open_ctx(
                b,
                root,
                [make_ui_init('sfb_run1')],
            )
            try:
                # 1. API, stylesheets & registries (before opening Settings)
                api = J(
                    R,
                    "(()=>({"
                    "sfb:typeof SFB==='object'&&SFB!==null,"
                    "sf2:typeof SF2==='object'&&SF2!==null,"
                    "sfbMethods:['on','open','go','back','sec','find','tabOf','where','build','assign','hints','gone','drawer','paint','keys','show','lit'].every(k=>typeof SFB[k]==='function'),"
                    "sf2Methods:['on','A','pageOf','layers','kbHost','kb','goRow','pages','keys','mx','fdUp','mxSync','perf'].every(k=>typeof SF2[k]==='function'),"
                    "sfbCss:!!document.getElementById('sfbCss'),"
                    "sf2Css:!!document.getElementById('sf2Css'),"
                    "sfbOn:SFB.on(),"
                    "sf2On:SF2.on(),"
                    "doneBefore:SFB.done,"
                    "keysWired:SFB.keys===SF2.keys,"
                    "tabs:SFB.T.map(t=>t[0]),"
                    "iconsOk:SFB.T.every(t=>typeof SFB.I[t[0]]==='string'&&SFB.I[t[0]].length>10),"
                    "kp:SF2.KP.map(x=>x[0]),"
                    "rKeys:SFB.R.map(r=>r[0]),"
                    "rows:SF2.ROWS.length,"
                    "catRoutes:{"
                    "tr:SF2.pageOf({id:'play',g:'transport'})[0],"
                    "pr:SF2.pageOf({id:'save',g:'project'})[0],"
                    "ed:SF2.pageOf({id:'undo',g:'edit'})[0],"
                    "cl:SF2.pageOf({id:'clip.split',g:'edit'})[0],"
                    "nt:SF2.pageOf({id:'note.quant',g:'edit'})[0],"
                    "sn:SF2.pageOf({id:'track.mute',g:'edit'})[0],"
                    "vw:SF2.pageOf({id:'mix.open',g:'view'})[0],"
                    "in:SF2.pageOf({id:'ni.map',g:'view'})[0],"
                    "mk:SF2.pageOf({id:'theme.next',g:'view'})[0],"
                    "hl:SF2.pageOf({id:'help.guide',g:'help'})[0]}"
                    "}))()",
                )
                ok(
                    api['sfb']
                    and api['sf2']
                    and api['sfbMethods']
                    and api['sf2Methods']
                    and api['sfbCss']
                    and api['sf2Css']
                    and api['sfbOn'] is True
                    and api['sf2On'] is True
                    and api['doneBefore'] is False
                    and api['keysWired'] is True
                    and api['tabs'] == EXPECTED_TABS
                    and api['iconsOk']
                    and api['kp'] == EXPECTED_SF2_KP
                    and 'perfBg' in api['rKeys']
                    and 'lookGlLv' in api['rKeys']
                    and 'mxDoor' in api['rKeys']
                    and api['rows'] == 6
                    and api['catRoutes'] == {
                        'tr': 'transport',
                        'pr': 'project',
                        'ed': 'edit',
                        'cl': 'clips',
                        'nt': 'notes',
                        'sn': 'sound',
                        'vw': 'view',
                        'in': 'insight',
                        'mk': 'make',
                        'hl': 'help',
                    },
                    'SFB & SF2 APIs, stylesheets, 10 tabs, 10 shortcut categories and Removed registry are wired',
                    api,
                )

                # 2. Open Settings -> SFB lazy build, fixed-size layout, chrome, Monitoring/Protection, Glass & LSP hooks
                R("openSettings()")
                pg.evaluate(WAIT_FRAMES)
                built = J(
                    R,
                    "(()=>{const set=document.getElementById('set'),sh=set.querySelector('.setw'),"
                    "nav=document.getElementById('setNav'),rail=document.getElementById('sfbRail'),"
                    "head=document.getElementById('sfbHead'),rm=document.getElementById('sfbRm'),"
                    "pl=document.getElementById('sfbPlate'),mon=document.getElementById('sfbMon'),"
                    "x=document.getElementById('setX'),shb=set.querySelector('.setw>.sh>b'),"
                    "strip=document.getElementById('st5Strip'),rst=document.getElementById('genReset'),"
                    "pgRst=document.getElementById('st7Pg'),scTop=head&&head.querySelector('.scTop');"
                    "const shCs=getComputedStyle(sh),shR=sh.getBoundingClientRect(),"
                    "xCs=x?getComputedStyle(x):null,shbCs=shb?getComputedStyle(shb):null,"
                    "stCs=strip?getComputedStyle(strip):null;"
                    "const gl=typeof glfCands==='function'?glfCands(performance.now()+500):[];"
                    "const glHasNav=gl.some(c=>c[0]===nav),glHasSheet=gl.some(c=>c[0]===set.querySelector('.sheet'));"
                    "const lspRoom=window.LSP_HOOKS&&LSP_HOOKS.roomOf?LSP_HOOKS.roomOf('#set.sfb .setw'):null;"
                    "const lspMap=window.LSP_HOOKS&&LSP_HOOKS.map?LSP_HOOKS.map():[];"
                    "const mBody=lspMap.find(e=>e[0]==='#set.sfb #setBody');"
                    "const mBox=lspMap.find(e=>e[0]==='#set.sfb .sbox,#set.sfb #st5Strip,#set.sfb .setsrch');"
                    "const mTab=lspMap.find(e=>e[0]==='#set.sfb .sfbN,#set.sfb .sfbS');"
                    "return {done:SFB.done,open:!set.hidden,hasSfb:set.classList.contains('sfb'),"
                    "inlineW:sh.style.width,inlineH:sh.style.height,"
                    "disp:shCs.display,resize:shCs.resize,w:Math.round(shR.width),h:Math.round(shR.height),"
                    "railTabs:rail?[...rail.querySelectorAll('.sfbN')].map(b=>b.dataset.sfb):[],"
                    "railRole:rail?rail.getAttribute('role'):'',"
                    "headOk:!!(head&&document.getElementById('sfbT')&&document.getElementById('sfbSub')&&document.getElementById('sfbHr')),"
                    "pgRstInHead:!!(pgRst&&head&&head.contains(pgRst)),"
                    "scTopInHead:!!scTop,"
                    "rmOk:!!(rm&&document.getElementById('sfbRmB')&&document.getElementById('sfbRmN')&&document.getElementById('sfbRmL')&&document.getElementById('sfbRmL').hidden),"
                    "plateInSheet:!!(pl&&pl.parentNode===sh),"
                    "rstInNav:!!(rst&&rst.parentNode===nav),"
                    "xVis:!!(xCs&&xCs.display!=='none'&&x.getBoundingClientRect().width>=24),"
                    "shbHidden:!!(shbCs&&shbCs.display==='none'),"
                    "stripVis:!!(stCs&&stCs.display!=='none'&&strip.querySelectorAll('button[data-st5r]').length>=6),"
                    "monInAudio:!!(mon&&mon.closest('section[data-page=audio]')),"
                    "monSub:mon?mon.dataset.sfbS:'',"
                    "monHasG:!!(mon&&mon.querySelector('#ifdMonG')&&mon.querySelector('#balR')&&mon.querySelector('#monoChk')&&mon.querySelector('#swapChk')),"
                    "glHasNav,glHasSheet,"
                    "lspRoomOk:!!(lspRoom&&lspRoom.own&&lspRoom.matte),"
                    "lspBodyH:mBody?mBody[1]:null,lspBoxH:mBox?mBox[1]:null,lspTabH:mTab?mTab[1]:null}})()",
                )
                ok(
                    built['done'] is True
                    and built['open']
                    and built['hasSfb']
                    and built['inlineW'] == ''
                    and built['inlineH'] == ''
                    and built['disp'] == 'grid'
                    and built['resize'] == 'none'
                    and 800 <= built['w'] <= 1185
                    and 500 <= built['h'] <= 765
                    and built['railTabs'] == EXPECTED_TABS
                    and built['railRole'] == 'tablist'
                    and built['headOk']
                    and built['pgRstInHead']
                    and built['scTopInHead']
                    and built['rmOk']
                    and built['plateInSheet']
                    and built['rstInNav']
                    and built['xVis']
                    and built['shbHidden']
                    and built['stripVis'],
                    'openSettings() builds SFB fixed-size grid chrome, 10-tab rail, head, Removed drawer, live strip and #setX',
                    built,
                )
                ok(
                    built['monInAudio']
                    and built['monSub'] == 'audio.devices'
                    and built['monHasG'],
                    'Monitoring and protection card (#sfbMon) consolidates #ifdMonG onto Audio > Devices',
                    {k: built[k] for k in ('monInAudio', 'monSub', 'monHasG')},
                )
                ok(
                    built['glHasNav']
                    and not built['glHasSheet']
                    and built['lspRoomOk']
                    and built['lspBodyH'] == 0
                    and built['lspBoxH'] == -2
                    and built['lspTabH'] == 2.5,
                    'Glass hook frosts only #setNav (not .sheet) and LSP registers matte room + 0 / -2 / +2.5 relief',
                    {
                        k: built[k]
                        for k in ('glHasNav', 'glHasSheet', 'lspRoomOk', 'lspBodyH', 'lspBoxH', 'lspTabH')
                    },
                )

                # Idempotency across close + reopen
                R("closeSet();openSettings()")
                pg.evaluate(WAIT_FRAMES)
                idem = J(
                    R,
                    "(()=>({"
                    "open:!document.getElementById('set').hidden,"
                    "rail:document.querySelectorAll('#sfbRail').length,"
                    "head:document.querySelectorAll('#sfbHead').length,"
                    "rm:document.querySelectorAll('#sfbRm').length,"
                    "plate:document.querySelectorAll('#sfbPlate').length,"
                    "mon:document.querySelectorAll('#sfbMon').length,"
                    "tabs:document.querySelectorAll('#sfbRail .sfbN').length}))()",
                )
                ok(
                    idem['open']
                    and idem['rail'] == 1
                    and idem['head'] == 1
                    and idem['rm'] == 1
                    and idem['plate'] == 1
                    and idem['mon'] == 1
                    and idem['tabs'] == 10,
                    'closeSet() + openSettings() is idempotent with no duplicate SFB chrome',
                    idem,
                )

                # 3. Walk all 10 tabs + sub-page switching + remembered sub-page + folded ? hints
                tab_walk = J(
                    R,
                    "(()=>{const out=[];for(const t of SFB.T){"
                    "const btn=document.querySelector('#sfbRail .sfbN[data-sfb=\"'+t[0]+'\"]');btn.click();"
                    "const set=document.getElementById('set'),subBtns=[...document.querySelectorAll('#sfbSub .sfbS')];"
                    "const selCount=document.querySelectorAll('#sfbRail .sfbN[aria-selected=\"true\"]').length;"
                    "const rCnt=SFB.R.filter(r=>r[1]===t[0]).length,rm=document.getElementById('sfbRm');"
                    "out.push({id:t[0],tab:SFB.tab,dsTab:set.dataset.sfbTab,title:document.getElementById('sfbT').textContent,"
                    "wantTitle:t[1],col:set.style.getPropertyValue('--sfc').trim(),wantCol:t[2],selCount,"
                    "onOk:btn.classList.contains('on')&&btn.getAttribute('aria-selected')==='true',"
                    "subCnt:subBtns.length,wantSub:t[0]==='keys'?-1:(t[3].length>1?t[3].length:0),"
                    "rmHidden:rm.hidden,rmText:document.getElementById('sfbRmN').textContent,wantRm:rCnt})}return out})()",
                )
                tabs_ok = all(
                    x['tab'] == x['id']
                    and x['dsTab'] == x['id']
                    and x['title'] == x['wantTitle']
                    and x['col'] == x['wantCol']
                    and x['selCount'] == 1
                    and x['onOk']
                    and (x['wantSub'] == -1 or x['subCnt'] == x['wantSub'])
                    and (x['rmHidden'] == (x['wantRm'] == 0))
                    and (x['rmText'] == (str(x['wantRm']) if x['wantRm'] else ''))
                    for x in tab_walk
                )
                ok(
                    tabs_ok and len(tab_walk) == 10,
                    'Clicking all 10 rail tabs updates title, accent --sfc, aria-selected, sub-page tabs and Removed count',
                    [x for x in tab_walk if not (x['tab'] == x['id'] and x['onOk'] and x['rmHidden'] == (x['wantRm'] == 0))][:3]
                    or {'tabs': len(tab_walk)},
                )

                # Sub-page switching, card filtering (.sfbOff), and remembered sub-page
                sub_chk = J(
                    R,
                    "(()=>{const res=[];"
                    "const checks=[['look',['theme','glass','layout','colours']],['arrange',['zoom','playhead','editing']],['mixer',['mixer','meters']],['audio',['devices','engine','dac']],['project',['file','song']]];"
                    "for(const[tab,subs]of checks){document.querySelector('#sfbRail .sfbN[data-sfb=\"'+tab+'\"]').click();"
                    "for(const sub of subs){const b=document.querySelector('#sfbSub .sfbS[data-sfbs=\"'+sub+'\"]');b.click();"
                    "const t=SFB.tabOf(tab),sDef=t[3].find(x=>x[0]===sub),sec=SFB.sec(sDef[2]);"
                    "const kids=[...sec.children],key=tab+'.'+sub;"
                    "const bad=kids.filter(c=>c.dataset.sfbS&&(c.dataset.sfbS!==key)!==c.classList.contains('sfbOff')).length;"
                    "const vis=kids.filter(c=>!c.classList.contains('sfbOff')&&!c.classList.contains('sfbGone')).length;"
                    "res.push({tab,sub,dsSub:document.getElementById('set').dataset.sfbSub,on:b.classList.contains('on')&&b.getAttribute('aria-selected')==='true',bad,vis})}}"
                    "/* Switch away from look (currently colours) to export and back -> remembers colours */"
                    "document.querySelector('#sfbRail .sfbN[data-sfb=\"look\"]').click();"
                    "document.querySelector('#sfbSub .sfbS[data-sfbs=\"layout\"]').click();"
                    "document.querySelector('#sfbRail .sfbN[data-sfb=\"export\"]').click();"
                    "document.querySelector('#sfbRail .sfbN[data-sfb=\"look\"]').click();"
                    "return {res,remembered:SFB.tab==='look'&&SFB.sub.look==='layout'&&document.getElementById('set').dataset.sfbSub==='layout'}})()",
                )
                ok(
                    all(x['dsSub'] == x['sub'] and x['on'] and x['bad'] == 0 and x['vis'] > 0 for x in sub_chk['res'])
                    and sub_chk['remembered'],
                    'Multi-page tabs filter cards via .sfbOff per sub-page and remember the last sub-page on return',
                    [x for x in sub_chk['res'] if x['bad'] != 0 or x['vis'] <= 0 or not x['on']][:3]
                    or {'checked': len(sub_chk['res']), 'remembered': sub_chk['remembered']},
                )

                # Folded ? explanations (.sfbQ -> .sfbHintOn)
                hint_chk = J(
                    R,
                    "(()=>{SFB.show('general','start');"
                    "const q=document.querySelector('#setBody section[data-page=\"general\"] .sfbQ');"
                    "if(!q)return {found:false};const card=q.parentNode;"
                    "const b0=card.classList.contains('sfbHintOn');q.click();"
                    "const b1=card.classList.contains('sfbHintOn');q.click();"
                    "const b2=card.classList.contains('sfbHintOn');"
                    "return {found:true,txt:q.textContent,aria:q.getAttribute('aria-label'),b0,b1,b2}})()",
                )
                ok(
                    hint_chk['found']
                    and hint_chk['txt'] == '?'
                    and hint_chk['aria'] == 'Explanation'
                    and hint_chk['b0'] is False
                    and hint_chk['b1'] is True
                    and hint_chk['b2'] is False,
                    'Folded ? explanation button (.sfbQ) toggles .sfbHintOn on its card',
                    hint_chk,
                )

                # Legacy doors: ST5.go() & #st5Strip buttons land on exact SFB tab + sub-page
                doors = J(
                    R,
                    "(()=>{const set=document.getElementById('set'),snap=()=>[SFB.tab,SFB.sub[SFB.tab],set.dataset.sfbTab,set.dataset.sfbSub];"
                    "ST5.go('glass');const g=snap();"
                    "ST5.go('mixer','#mtrSet');const m=snap();"
                    "ST5.go('dac');const d=snap();"
                    "ST5.go('files');const f=snap();"
                    "document.querySelector('#st5Strip [data-st5r=\"cpu\"]').click();const c=snap();"
                    "document.querySelector('#st5Strip [data-st5r=\"glass\"]').click();const sg=snap();"
                    "return {g,m,d,f,c,sg}})()",
                )
                ok(
                    doors['g'] == ['look', 'glass', 'look', 'glass']
                    and doors['m'] == ['mixer', 'meters', 'mixer', 'meters']
                    and doors['d'] == ['audio', 'dac', 'audio', 'dac']
                    and doors['f'] == ['project', 'file', 'project', 'file']
                    and doors['c'] == ['perf', 'perf', 'perf', 'perf']
                    and doors['sg'] == ['look', 'glass', 'look', 'glass'],
                    'Old doors (ST5.go and #st5Strip live read-outs) route to the exact SFB tab and sub-page',
                    doors,
                )

                # 4. Removed drawer (#sfbRm): open/close + bring back mxDoor and lookGlLv + restore
                rm_chk = J(
                    R,
                    "(()=>{SFB.show('mixer','mixer');"
                    "const dr=document.getElementById('sfbRm'),btn=document.getElementById('sfbRmB'),"
                    "list=document.getElementById('sfbRmL'),mx=document.getElementById('st5Mx');"
                    "const h0=list.hidden,mx0=mx.classList.contains('sfbGone');"
                    "btn.click();"
                    "const open1=!list.hidden&&btn.getAttribute('aria-expanded')==='true'&&dr.classList.contains('open');"
                    "const bkBtn=()=>list.querySelector('[data-sfbk=\"mxDoor\"]');"
                    "const txt0=bkBtn().textContent,pr0=bkBtn().getAttribute('aria-pressed');"
                    "bkBtn().click();"
                    "const afterBring={ui:!!(UI.sfbBack&&UI.sfbBack.mxDoor),mxGone:mx.classList.contains('sfbGone'),"
                    "txt:bkBtn().textContent,pr:bkBtn().getAttribute('aria-pressed'),rowBack:bkBtn().closest('.sfbRi').classList.contains('back')};"
                    "bkBtn().click();"
                    "const afterUndo={ui:!!(UI.sfbBack&&UI.sfbBack.mxDoor),mxGone:mx.classList.contains('sfbGone'),"
                    "txt:bkBtn().textContent,pr:bkBtn().getAttribute('aria-pressed'),rowBack:bkBtn().closest('.sfbRi').classList.contains('back')};"
                    "/* Also test SF2 lookGlLv on Look > Glass */"
                    "SFB.show('look','glass');"
                    "const gl=document.querySelector('#setBody section[data-page=\"appearance\"] [data-pr=\"gl_lv\"]');"
                    "const gl0=gl?gl.classList.contains('sfbGone'):null;"
                    "const glBtn=()=>list.querySelector('[data-sfbk=\"lookGlLv\"]');"
                    "glBtn().click();const gl1=gl?gl.classList.contains('sfbGone'):null;"
                    "glBtn().click();const gl2=gl?gl.classList.contains('sfbGone'):null;"
                    "btn.click();const closed=list.hidden&&btn.getAttribute('aria-expanded')==='false'&&!dr.classList.contains('open');"
                    "return {h0,mx0,open1,txt0,pr0,afterBring,afterUndo,gl0,gl1,gl2,closed}})()",
                )
                ok(
                    rm_chk['h0'] is True
                    and rm_chk['mx0'] is True
                    and rm_chk['open1'] is True
                    and rm_chk['txt0'] == 'Bring back'
                    and rm_chk['pr0'] == 'false'
                    and rm_chk['afterBring'] == {
                        'ui': True,
                        'mxGone': False,
                        'txt': 'Back in the tab',
                        'pr': 'true',
                        'rowBack': True,
                    }
                    and rm_chk['afterUndo'] == {
                        'ui': False,
                        'mxGone': True,
                        'txt': 'Bring back',
                        'pr': 'false',
                        'rowBack': False,
                    }
                    and rm_chk['gl0'] is True
                    and rm_chk['gl1'] is False
                    and rm_chk['gl2'] is True
                    and rm_chk['closed'] is True,
                    'Removed drawer expands/collapses and toggles UI.sfbBack + .sfbGone for mxDoor and lookGlLv',
                    rm_chk,
                )

                # 5. Task SF2 Part 1 — Mixer interactive picture (#sf2Mx)
                R("SFB.show('mixer','mixer')")
                pg.evaluate(WAIT_FRAMES)
                mx_chk = J(
                    R,
                    "(()=>{const set=document.getElementById('mxsSet'),pic=document.getElementById('sf2Mx');"
                    "if(!set||!pic)return {ok:false};"
                    "const strips=pic.querySelectorAll('.sf2s:not(.ms)').length,ms=pic.querySelectorAll('.sf2s.ms').length,"
                    "fds=pic.querySelectorAll('.sf2fd[data-fdsel=\"1\"]').length,cab=!!pic.querySelector('.p.cab');"
                    "/* Click parts on picture -> flip checkboxes + UI.mxs + .off class */"
                    "const flipPart=k=>{const cb=set.querySelector('input[type=checkbox][data-mxs=\"'+k+'\"]');"
                    "const p=pic.querySelector('.p[data-k=\"'+k+'\"]');if(!cb||!p)return null;"
                    "const c0=cb.checked,o0=p.classList.contains('off');"
                    "p.click();const c1=cb.checked,o1=p.classList.contains('off');"
                    "p.click();const c2=cb.checked,o2=p.classList.contains('off');"
                    "return {c0,o0,c1,o1,c2,o2,allSynced:[...pic.querySelectorAll('.p[data-k=\"'+k+'\"]')].every(x=>x.classList.contains('off')===!cb.checked)}};"
                    "const fFx=flipPart('fx'),fTp=flipPart('mTp'),fCab=flipPart('cab');"
                    "/* Flip checkbox directly -> picture updates .off */"
                    "const panCb=set.querySelector('input[type=checkbox][data-mxs=\"pan\"]'),panP=pic.querySelector('.p[data-k=\"pan\"]');"
                    "const pan0=panCb.checked;panCb.click();const pan1Off=panP.classList.contains('off')===!panCb.checked;"
                    "panCb.click();const pan2Off=panP.classList.contains('off')===!panCb.checked&&panCb.checked===pan0;"
                    "/* Range sliders resize --sw, --mw, --fh */"
                    "const testRange=(k,prop)=>{const r=set.querySelector('input[type=range][data-mxs=\"'+k+'\"]');"
                    "const orig=r.value;r.value=r.min;r.dispatchEvent(new Event('input',{bubbles:true}));const vMin=parseFloat(pic.style.getPropertyValue(prop));"
                    "r.value=r.max;r.dispatchEvent(new Event('input',{bubbles:true}));const vMax=parseFloat(pic.style.getPropertyValue(prop));"
                    "r.value=orig;r.dispatchEvent(new Event('input',{bubbles:true}));return {vMin,vMax}};"
                    "const rW=testRange('w','--sw'),rMw=testRange('mw','--mw'),rFh=testRange('fh','--fh');"
                    "/* Hover sync between labels and picture parts */"
                    "const sndLbl=set.querySelector('input[data-mxs=\"snd\"]').closest('label');"
                    "sndLbl.dispatchEvent(new MouseEvent('mouseover',{bubbles:true}));"
                    "const hlLbl=sndLbl.classList.contains('sf2hl')&&pic.querySelector('.p[data-k=\"snd\"]').classList.contains('sf2hl')&&!pic.dataset.hl;"
                    "const wLbl=set.querySelector('input[data-mxs=\"w\"]').closest('label');"
                    "wLbl.dispatchEvent(new MouseEvent('mouseover',{bubbles:true}));"
                    "const hlW=pic.dataset.hl==='w'&&wLbl.classList.contains('sf2hl');"
                    "const mLuP=pic.querySelector('.p[data-k=\"mLu\"]');"
                    "mLuP.dispatchEvent(new MouseEvent('mouseover',{bubbles:true}));"
                    "const hlPic=mLuP.classList.contains('sf2hl')&&set.querySelector('input[data-mxs=\"mLu\"]').closest('label').classList.contains('sf2hl')&&!pic.dataset.hl;"
                    "/* Fader design sync via fdqPick */"
                    "const fd0=mxsO().fd;fdqPick(9);"
                    "const fd9=pic.dataset.fd==='9'&&!!pic.querySelector('.sf2fd .fdp.fd9');"
                    "fdqPick(fd0);const fdRest=pic.dataset.fd===String(fd0);"
                    "return {ok:true,sf2On:set.classList.contains('sf2On'),strips,ms,fds,cab,"
                    "fFx,fTp,fCab,pan1Off,pan2Off,rW,rMw,rFh,hlLbl,hlW,hlPic,fd9,fdRest}})()",
                )
                ok(
                    mx_chk['ok']
                    and mx_chk['sf2On']
                    and mx_chk['strips'] == 2
                    and mx_chk['ms'] == 1
                    and mx_chk['fds'] == 3
                    and mx_chk['cab']
                    and all(
                        f is not None
                        and f['c1'] == (not f['c0'])
                        and f['o1'] == (not f['c1'])
                        and f['c2'] == f['c0']
                        and f['o2'] == f['o0']
                        and f['allSynced']
                        for f in (mx_chk['fFx'], mx_chk['fTp'], mx_chk['fCab'])
                    )
                    and mx_chk['pan1Off']
                    and mx_chk['pan2Off']
                    and mx_chk['rW']['vMax'] > mx_chk['rW']['vMin'] + 10
                    and mx_chk['rMw']['vMax'] > mx_chk['rMw']['vMin'] + 15
                    and mx_chk['rFh']['vMax'] > mx_chk['rFh']['vMin'] + 25
                    and mx_chk['hlLbl']
                    and mx_chk['hlW']
                    and mx_chk['hlPic']
                    and mx_chk['fd9']
                    and mx_chk['fdRest'],
                    'SF2 Mixer picture syncs part clicks, checkbox toggles, width/fader sliders, hover highlights and fader designs',
                    mx_chk,
                )

                # 6. Task SF2 Part 2 — Shortcuts keyboard map, layers, hover, goRow & search
                R("SFB.show('keys','keys')")
                pg.evaluate(WAIT_FRAMES)
                kb_chk = J(
                    R,
                    "(()=>{const h=document.getElementById('sf2Kb'),box=document.getElementById('scBody'),"
                    "sub=document.getElementById('sfbSub'),head=document.getElementById('sfbHead'),"
                    "scTop=head.querySelector('.scTop');"
                    "const chips=[...sub.querySelectorAll('.sf2K')];"
                    "const chipIds=chips.map(c=>c.querySelector('span').textContent);"
                    "const sumCnt=chips.slice(1).reduce((s,c)=>s+(+c.querySelector('em').textContent||0),0);"
                    "const totalScr=box.querySelectorAll('.scr').length;"
                    "const rows=h.querySelectorAll('.sf2R').length,fnFirst=h.querySelector('.sf2R').classList.contains('fn');"
                    "const hasKeys=h.querySelectorAll('.sf2k.has').length,gItems=h.querySelectorAll('.sf2g').length;"
                    "const layers=[...h.querySelectorAll('.sf2Lb')].map(b=>b.dataset.sf2l);"
                    "const kl0=SF2.kl,held0=h.querySelectorAll('.sf2k.held').length;"
                    "/* Switch to Plain keys layer ('') */"
                    "const plainBtn=h.querySelector('.sf2Lb[data-sf2l=\"\"]');"
                    "if(plainBtn)plainBtn.click();"
                    "const klPlain=SF2.kl,heldPlain=h.querySelectorAll('.sf2k.held').length,"
                    "plainOn=!!(plainBtn&&h.querySelector('.sf2Lb[data-sf2l=\"\"].on'));"
                    "/* Hover a bound key -> lights both key and list row */"
                    "const kBtn=h.querySelector('.sf2k.has[data-sf2a]');const kid=kBtn?kBtn.dataset.sf2a:'';"
                    "if(kBtn)kBtn.dispatchEvent(new MouseEvent('mouseover',{bubbles:true}));"
                    "const hlBoth=!!(kid&&h.querySelector('.sf2k.hl[data-sf2a=\"'+CSS.escape(kid)+'\"]')&&h.querySelector('.sf2g.hl[data-sf2a=\"'+CSS.escape(kid)+'\"]'));"
                    "/* Click bound key -> SF2.goRow() switches to its semantic category page and flashes .scr */"
                    "if(kBtn)kBtn.click();"
                    "const rowEl=kid?document.querySelector('#scBody .scr[data-id=\"'+CSS.escape(kid)+'\"]'):null;"
                    "const afterGo={kg:SFB.kg,kbHidden:h.hidden,boxOff:box.classList.contains('sfbOff'),"
                    "rowVis:!!(rowEl&&!rowEl.classList.contains('sfbOff')),rowFlash:!!(rowEl&&rowEl.classList.contains('sf2Fl'))};"
                    "/* Search in #scQ -> hides keyboard, clears #sfbSub, shows matching rows across groups */"
                    "const q=document.getElementById('scQ');q.value='undo';q.dispatchEvent(new Event('input',{bubbles:true}));"
                    "const srchOn={kbHidden:h.hidden,all:box.classList.contains('sfbAll'),boxOff:box.classList.contains('sfbOff'),"
                    "subEmpty:sub.innerHTML==='',visRows:box.querySelectorAll('.scr:not(.sfbOff)').length};"
                    "q.value='';q.dispatchEvent(new Event('input',{bubbles:true}));"
                    "const srchOff={all:box.classList.contains('sfbAll'),subRestored:sub.querySelectorAll('.sf2K').length>2};"
                    "/* Return to Keyboard chip */"
                    "sub.querySelector('[data-sfbkg=\"0\"]').click();"
                    "const backKb=!h.hidden&&box.classList.contains('sfbOff');"
                    "return {topVis:getComputedStyle(scTop).display!=='none',kbVis0:true,chip0:chipIds[0],"
                    "chipCnt:chips.length,sumCnt,totalScr,rows,fnFirst,hasKeys,gItems,layersCount:layers.length,"
                    "kl0,held0,klPlain,heldPlain,plainOn,hlBoth,afterGo,srchOn,srchOff,backKb}})()",
                )
                ok(
                    kb_chk['topVis']
                    and kb_chk['chip0'] == 'Keyboard'
                    and kb_chk['chipCnt'] >= 5
                    and kb_chk['sumCnt'] == kb_chk['totalScr']
                    and kb_chk['totalScr'] > 20
                    and kb_chk['rows'] == 6
                    and kb_chk['fnFirst']
                    and kb_chk['hasKeys'] > 5
                    and kb_chk['gItems'] >= kb_chk['hasKeys']
                    and kb_chk['layersCount'] >= 2
                    and (kb_chk['kl0'] == '' or kb_chk['held0'] >= 1)
                    and kb_chk['klPlain'] == ''
                    and kb_chk['heldPlain'] == 0
                    and kb_chk['plainOn']
                    and kb_chk['hlBoth']
                    and kb_chk['afterGo']['kg'] > 0
                    and kb_chk['afterGo']['kbHidden'] is True
                    and kb_chk['afterGo']['boxOff'] is False
                    and kb_chk['afterGo']['rowVis'] is True
                    and kb_chk['afterGo']['rowFlash'] is True
                    and kb_chk['srchOn']['kbHidden'] is True
                    and kb_chk['srchOn']['all'] is True
                    and kb_chk['srchOn']['boxOff'] is False
                    and kb_chk['srchOn']['subEmpty'] is True
                    and kb_chk['srchOn']['visRows'] >= 1
                    and kb_chk['srchOff']['all'] is False
                    and kb_chk['srchOff']['subRestored'] is True
                    and kb_chk['backKb'] is True,
                    'SF2 Shortcuts keyboard map, modifier layers, hover sync, goRow jump, semantic pages and search work',
                    kb_chk,
                )

                # 7. Task SF2 Part 3 — Performance 3-way In the background control (#sf2Bg)
                R("SFB.show('perf','perf')")
                pg.evaluate(WAIT_FRAMES)
                perf_chk = J(
                    R,
                    "(()=>{const sec=SFB.sec('perf'),r=document.getElementById('sf2Bg'),"
                    "f=sec.querySelector('#aoFrz'),v=sec.querySelector('#aoVis'),"
                    "aoF=sec.querySelector('[data-pr=aoF]'),aoV=sec.querySelector('[data-pr=aoV]'),"
                    "bgf=sec.querySelector('[data-pr=bgf] b.pmq');"
                    "const snap=()=>({frz:f.checked,vis:v.checked,uiFrz:UI.aoFreeze,uiVis:UI.aoVisuals,"
                    "on:[...r.querySelectorAll('[data-v]')].filter(b=>b.classList.contains('on')).map(b=>b.dataset.v),"
                    "ac:[...r.querySelectorAll('[data-v]')].filter(b=>b.getAttribute('aria-checked')==='true').map(b=>b.dataset.v)});"
                    "const clickV=k=>{r.querySelector('[data-v=\"'+k+'\"]').click();return snap()};"
                    "const sPics=clickV('pics'),sAwake=clickV('awake'),sRest=clickV('rest');"
                    "/* Bring back perfBg via Removed drawer -> hides #sf2Bg, shows aoF & aoV */"
                    "const rmB=document.getElementById('sfbRmB'),rmL=document.getElementById('sfbRmL');"
                    "if(rmL.hidden)rmB.click();"
                    "const pb=()=>rmL.querySelector('[data-sfbk=\"perfBg\"]');"
                    "pb().click();"
                    "const brought={bgHidden:r.hidden,aoFGone:aoF.classList.contains('sfbGone'),aoVGone:aoV.classList.contains('sfbGone')};"
                    "pb().click();"
                    "const putBack={bgHidden:r.hidden,aoFGone:aoF.classList.contains('sfbGone'),aoVGone:aoV.classList.contains('sfbGone')};"
                    "rmB.click();"
                    "return {exists:!!r,hidden0:r.hidden,bgfTxt:bgf?bgf.textContent:'',"
                    "sPics,sAwake,sRest,brought,putBack}})()",
                )
                ok(
                    perf_chk['exists']
                    and perf_chk['hidden0'] is False
                    and perf_chk['bgfTxt'] == 'Freeze idle instruments'
                    and perf_chk['sPics']['frz'] is True
                    and perf_chk['sPics']['vis'] is True
                    and perf_chk['sPics']['on'] == ['pics']
                    and perf_chk['sPics']['ac'] == ['pics']
                    and perf_chk['sAwake']['frz'] is False
                    and perf_chk['sAwake']['on'] == ['awake']
                    and perf_chk['sAwake']['ac'] == ['awake']
                    and perf_chk['sRest']['frz'] is True
                    and perf_chk['sRest']['vis'] is False
                    and perf_chk['sRest']['on'] == ['rest']
                    and perf_chk['sRest']['ac'] == ['rest']
                    and perf_chk['brought'] == {'bgHidden': True, 'aoFGone': False, 'aoVGone': False}
                    and perf_chk['putBack'] == {'bgHidden': False, 'aoFGone': True, 'aoVGone': True},
                    'SF2 Performance 3-way In the background control syncs aoFrz/aoVis, renames bgf and swaps with Removed drawer',
                    perf_chk,
                )

                # 8. Closing via #setX
                R("document.getElementById('setX').click()")
                pg.evaluate(WAIT_FRAMES)
                closed_x = J(R, "document.getElementById('set').hidden")
                ok(closed_x is True, 'Clicking #setX closes the rebuilt Settings window', {'hidden': closed_x})

                ok(len(logs) == 0, 'zero console/page errors in Run 1 (SFB + SF2 active)', logs[:5])
            finally:
                ctx.close()

            # ================================================================
            # RUN 2: Kill switch UI.sf2X = false (SFB on, SF2 off)
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(
                b,
                root,
                [make_ui_init('sfb_run2', {'sf2X': False})],
            )
            try:
                R2("openSettings()")
                pg2.evaluate(WAIT_FRAMES)
                sf2_off = J(
                    R2,
                    "(()=>{const rKeys=SFB.R.map(r=>r[0]);"
                    "SFB.show('mixer','mixer');"
                    "const mxPic=!!document.getElementById('sf2Mx'),mxCls=document.getElementById('mxsSet').classList.contains('sf2On');"
                    "SFB.show('keys','keys');"
                    "const kbEl=!!document.getElementById('sf2Kb'),subChips=[...document.querySelectorAll('#sfbSub .sfbK')];"
                    "const anySf2Chip=subChips.some(c=>c.classList.contains('sf2K'));"
                    "const maxPage=Math.max(0,...subChips.map(c=>+c.querySelector('em').textContent||0));"
                    "if(subChips.length>1)subChips[1].click();"
                    "const vis1=document.querySelectorAll('#scBody .scg:not(.sfbOff) .scr:not(.sfbOff)').length;"
                    "const kg1=SFB.kg===1&&vis1>0&&vis1<=32;"
                    "SFB.show('perf','perf');"
                    "const sec=SFB.sec('perf'),bgEl=!!document.getElementById('sf2Bg'),"
                    "aoFGone=sec.querySelector('[data-pr=aoF]').classList.contains('sfbGone'),"
                    "aoVGone=sec.querySelector('[data-pr=aoV]').classList.contains('sfbGone'),"
                    "bgfTxt=sec.querySelector('[data-pr=bgf] b.pmq').textContent;"
                    "return {sfbOn:SFB.on(),sf2On:SF2.on(),sfbDone:SFB.done,hasSfb:document.getElementById('set').classList.contains('sfb'),"
                    "noPerfBg:!rKeys.includes('perfBg'),noGlLv:!rKeys.includes('lookGlLv'),"
                    "mxPic,mxCls,kbEl,chipCnt:subChips.length,anySf2Chip,maxPage,kg1,bgEl,aoFGone,aoVGone,bgfTxt}})()",
                )
                ok(
                    sf2_off['sfbOn'] is True
                    and sf2_off['sf2On'] is False
                    and sf2_off['sfbDone'] is True
                    and sf2_off['hasSfb'] is True
                    and sf2_off['noPerfBg']
                    and sf2_off['noGlLv']
                    and sf2_off['mxPic'] is False
                    and sf2_off['mxCls'] is False
                    and sf2_off['kbEl'] is False
                    and sf2_off['chipCnt'] >= 3
                    and sf2_off['anySf2Chip'] is False
                    and 0 < sf2_off['maxPage'] <= 32
                    and sf2_off['kg1'] is True
                    and sf2_off['bgEl'] is False
                    and sf2_off['aoFGone'] is False
                    and sf2_off['aoVGone'] is False
                    and sf2_off['bgfTxt'] == 'Background freeze',
                    'Kill switch UI.sf2X=false keeps SFB active while disabling SF2 Mixer picture, keyboard map and 3-way perf control',
                    sf2_off,
                )
                ok(len(logs2) == 0, 'zero console/page errors in Run 2 (UI.sf2X=false)', logs2[:5])
            finally:
                ctx2.close()

            # ================================================================
            # RUN 3: Kill switch UI.sfbX = false (both SFB and SF2 off)
            # ================================================================
            ctx3, pg3, R3, logs3 = open_ctx(
                b,
                root,
                [make_ui_init('sfb_run3', {'sfbX': False})],
            )
            try:
                R3("openSettings()")
                pg3.evaluate(WAIT_FRAMES)
                sfb_off = J(
                    R3,
                    "(()=>{const set=document.getElementById('set'),nav=document.getElementById('setNav'),"
                    "st5H=document.getElementById('st5Head'),oldTabs=nav.querySelectorAll('button[data-tab]');"
                    "const gl=typeof glfCands==='function'?glfCands(performance.now()+500):[];"
                    "return {sfbOn:SFB.on(),sf2On:SF2.on(),done:SFB.done,open:!set.hidden,"
                    "hasSfb:set.classList.contains('sfb'),"
                    "noRail:!document.getElementById('sfbRail'),"
                    "noHead:!document.getElementById('sfbHead'),"
                    "noRm:!document.getElementById('sfbRm'),"
                    "noPlate:!document.getElementById('sfbPlate'),"
                    "noSf2:!document.getElementById('sf2Mx')&&!document.getElementById('sf2Kb')&&!document.getElementById('sf2Bg'),"
                    "st5HeadVis:!!(st5H&&getComputedStyle(st5H).display!=='none'),"
                    "oldTabsVis:oldTabs.length>=8&&getComputedStyle(oldTabs[0]).display!=='none',"
                    "glNotSwapped:!gl.some(c=>c[0]===nav)}})()",
                )
                ok(
                    sfb_off['sfbOn'] is False
                    and sfb_off['sf2On'] is False
                    and sfb_off['done'] is False
                    and sfb_off['open'] is True
                    and sfb_off['hasSfb'] is False
                    and sfb_off['noRail']
                    and sfb_off['noHead']
                    and sfb_off['noRm']
                    and sfb_off['noPlate']
                    and sfb_off['noSf2']
                    and sfb_off['st5HeadVis']
                    and sfb_off['oldTabsVis']
                    and sfb_off['glNotSwapped'],
                    'Kill switch UI.sfbX=false disables both SFB and SF2 and preserves legacy ST5 Settings chrome',
                    sfb_off,
                )
                ok(len(logs3) == 0, 'zero console/page errors in Run 3 (UI.sfbX=false)', logs3[:5])
            finally:
                ctx3.close()
        finally:
            b.close()

    print(f"\nSummary: {N[0] - len(FAIL)}/{N[0]} passed" + (f" ({len(FAIL)} failed)" if FAIL else ""), flush=True)
    if FAIL:
        sys.exit(1)


if __name__ == '__main__':
    main()
