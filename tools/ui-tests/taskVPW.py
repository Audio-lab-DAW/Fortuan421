#!/usr/bin/env python3
# for: task GEM-97
# target: task VPW (17 Dec 2026: VST3 plug-in windows in the native app — one window per device with removal cleanup and same-slot swap position preservation across 6 s VPW.gone window, rail window button on browser preview track copies + loading toast capture guard, browser #ib no longer hides plug-in windows while other modals #set still do, VPW 2 zoom menu 50..300% + bottom footer bar + inset corner grip + saved sp.vpwZoom restore on reopen, VPW_HOOKS, and UI.vpwOff kill switch)
"""Task VPW (VST3 Plug-in Windows & Zoom in the Native App):
   - Run 1 — Default task VPW enabled (UI.vpwOff unset/false, scale=100, xlt=false, pm=3):
     * API, Hooks & Stylesheet:
       - VPW (gone Map, t, n), VPW_Z ([50, 75, 100, 125, 150, 200, 250, 300]), helpers
         (vpwOn, vpwSlots, vpwSlotOf, vpwSoon, vpwOpen, vpwCheck, vpwMac, vpwZSel,
         vpwZoom, vpwDress), and window.VPW_HOOKS ({check, slots, stat, zoom}) are defined.
       - vpwOn() === true; #vpwCss is mounted in <head> with .nbpf.vpw, .vpwft, .nbpfg,
         and .vpwz rules.
     * Slot Indexing (vpwSlots & vpwSlotOf):
       - Maps track instrument ('<tid>:i'), track effect ('<tid>:f<n>'), and master effect
         ('m:f<n>') keyed VST3 specs; skips key-less specs; vpwSlotOf() resolves keys and
         returns null for unknown keys.
     * VPW 2 Frame Dressing (vpwDress), Footer Bar (.vpwft), Corner Grip (.nbpfg) & Zoom Menu (.vpwz):
       - Opening a VST3 window via nbVstWin() sets f.slot, adds .vpw class, mounts .vpwft
         (11 px height) and re-appends .nbpfg after .vpwft (10x10 px at right:2px, bottom:-11px).
       - On Mac/non-Windows (vpwMac() === true), inserts <select class="vpwz"> into .nbpfh
         immediately before the plug-in name <span> with all 8 VPW_Z options (50..300 %)
         defaulting to '100', and stops pointerdown/mousedown/dblclick/keydown propagation
         so interacting with .vpwz does not drag or recenter the frame.
     * Zoom Selection, Custom vpwZSel, Error Revert & Saved sp.vpwZoom Restore:
       - Changing .vpwz to 150 sends editor {action:'zoom', zoom:1.5}, stores sp.vpwZoom=1.5,
         and resizes the frame to the engine's cssW x cssH.
       - vpwZSel(f, 1.33) inserts option[data-x] '133 %' and removes it when returning to a
         standard preset zoom.
       - Zoom errors revert .vpwz to saved sp.vpwZoom and toast either 'Zoom needs the next
         app build (421Thalamus).' (on /action is/) or '<name>: <error>.'.
       - Closing and reopening the same plug-in auto-reapplies saved sp.vpwZoom (1.5).
     * One Window Per Device — Swap Position Preservation, Removal & 6 s Expiry:
       - Direct swap: replacing Track 0's VST3 instrument and calling changed() closes the
         old frame (editor action:'close') and opens the replacement at the exact old (x, y).
       - Engine-closed swap: nbPfDrop(key, false) records f.slot & (x, y) in VPW.gone, and a
         subsequent replacement + VPW_HOOKS.check() opens the new plug-in at that position.
       - Removal without replacement closes the old frame cleanly and leaves no ghost frame.
       - 6000 ms expiry: aging VPW.gone[slot].at past 6000 ms drops the pending entry without
         reopening when a new plug-in enters that slot.
       - Explicit user close (nbPfDrop(key, true)) does NOT populate VPW.gone, so a later
         swap in that slot does not auto-open a window.
     * Rail Window Button (vrcHead) on Preview Track Copies & Loading-Toast Capture Guard:
       - For a cloned preview track not in S.tracks whose sp.key IS in the song, vrcHead()
         renders .vrchb > button.vrcw using the song track's id in data-vrcw.
       - For a keyed spec not yet in S.tracks, vrcHead() still renders button.vrcw (enabled
         when NBE.on=true, disabled when NBE.on=false), and clicking it triggers VPW's
         capture-phase toast 'This plug-in is still loading into 421Thalamus: try again in a moment.'
         without sending editor open.
     * Modal Stacking (nbZPlug & nbZSync):
       - Opening #ib (browser) alone does NOT send editor {action:'behind'} (NBZ.pb stays
         false) and keeps .nbpf's high z-index above #ib.
       - Opening #set (Settings) sends editor {action:'behind'} (NBZ.pb === true) and lowers
         .nbpf below #set's z-index; closing #set sends editor {action:'front'} and restores
         .nbpf's z-index.
     * Zero console/page errors.
   - Run 2 — Kill switch (UI.vpwOff = true):
     * vpwOn() === false.
     * nbPfShow() does not dress frames (no .vpw class, no .vpwft, no .vpwz).
     * Swapping a slot + VPW_HOOKS.check() leaves the old frame open and does not auto-open.
     * vrcHead() returns '' for a preview track copy not in S.tracks.
     * Clicking an unloaded [data-vrcw] button does not fire VPW's 'still loading' toast.
     * Zero console/page errors.
   python3 tools/ui-tests/taskVPW.py [index.html] [out dir]"""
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
    'const VPW=' not in SRC
    or 'function vpwOn(' not in SRC
    or 'function vpwSlots(' not in SRC
    or 'function vpwCheck(' not in SRC
    or 'function vpwDress(' not in SRC
    or 'function vpwZoom(' not in SRC
    or 'window.VPW_HOOKS=' not in SRC
):
    print('task VPW is not in this index.html yet: nothing to test')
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


def JA(pg, body):
    return json.loads(
        pg.evaluate(
            "async (c)=>JSON.stringify(await AudioLab.run(c))",
            "(async()=>{" + body + "})()",
        )
    )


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
        "'typeof VPW===\"object\"&&typeof vpwCheck===\"function\"&&typeof vpwDress===\"function\"&&typeof vpwZoom===\"function\"&&typeof nbPfShow===\"function\"&&typeof nbZSync===\"function\"'"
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


MOCK_ENGINE_JS = (
    "(()=>{"
    "window.__vpwCmds=[];"
    "window.__vpwToasts=[];"
    "window.__vpwZoomErr=null;"
    "if(!window.__vpwToastWrapped){"
    "  window.__vpwToastWrapped=true;"
    "  const _t=toast;"
    "  toast=function(m,go){window.__vpwToasts.push(String(m));return _t.apply(this,arguments)};"
    "}"
    "const eng={"
    "  live(o){},"
    "  project(){return Promise.resolve({ok:true})},"
    "  start(){return Promise.resolve({ok:true})},"
    "  stop(){return Promise.resolve({ok:true})},"
    "  on(cb){return ()=>{}},"
    "  cmd(c,o){"
    "    if(c==='editor'){"
    "      window.__vpwCmds.push(Object.assign({},o));"
    "      if(o.action==='open')return Promise.resolve({ok:true,inApp:true,cssW:480,cssH:320,resizable:true,zoom:1});"
    "      if(o.action==='zoom'){"
    "        if(window.__vpwZoomErr)return Promise.resolve(Object.assign({ok:false},window.__vpwZoomErr));"
    "        const z=+o.zoom||1;"
    "        return Promise.resolve({ok:true,zoom:z,cssW:Math.round(480*z),cssH:Math.round(320*z)});"
    "      }"
    "      if(o.action==='frame')return Promise.resolve({ok:true,resizable:true});"
    "      return Promise.resolve({ok:true});"
    "    }"
    "    if(c==='status')return Promise.resolve({ok:true,rate:48000,buffer:256,plugins:[]});"
    "    if(c==='plugstate')return Promise.resolve({ok:true,states:{}});"
    "    if(c==='plugparams')return Promise.resolve({ok:true,params:[],presets:[]});"
    "    if(c==='plugvals')return Promise.resolve({ok:true,same:true});"
    "    if(c==='plugins')return Promise.resolve({ok:true,list:[],fail:[]});"
    "    return Promise.resolve({ok:true});"
    "  }"
    "};"
    "window.audiolabDesktop=Object.assign(window.audiolabDesktop||{},{isDesktop:true,nativeEngine:eng});"
    "NBEP.a=null;NBEP.w=null;"
    "NBE.on=true;NBE.ready=true;"
    "return true;"
    "})()"
)


def run_default(b, root):
    print('\n=== Run 1: Default task VPW enabled ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('vpw_r1')])
    try:
        # ---- 1. API, Hooks & Stylesheet ----
        api = J(
            R,
            "(()=>{"
            "const fns=['vpwOn','vpwSlots','vpwSlotOf','vpwSoon','vpwOpen','vpwCheck','vpwMac','vpwZSel','vpwZoom','vpwDress'];"
            "const missing=fns.filter(k=>typeof eval(k)!=='function');"
            "const st=document.getElementById('vpwCss');"
            "const css=st?st.textContent:'';"
            "return{"
            "  missing,"
            "  hasVpw:typeof VPW==='object'&&VPW.gone instanceof Map,"
            "  z:VPW_Z,"
            "  on:vpwOn(),"
            "  isMac:vpwMac(),"
            "  hooks:!!(window.VPW_HOOKS&&typeof VPW_HOOKS.check==='function'&&typeof VPW_HOOKS.slots==='function'&&typeof VPW_HOOKS.stat==='function'&&typeof VPW_HOOKS.zoom==='function'),"
            "  stat:VPW_HOOKS.stat(),"
            "  cssOk:!!st&&css.includes('.nbpf.vpw')&&css.includes('.vpwft')&&css.includes('.nbpfg')&&css.includes('.vpwz')"
            "};"
            "})()",
        )
        ok(
            len(api['missing']) == 0
            and api['hasVpw']
            and api['hooks']
            and api['z'] == [50, 75, 100, 125, 150, 200, 250, 300],
            'API: all VPW helpers, VPW state, VPW_Z presets, and VPW_HOOKS defined',
            api,
        )
        ok(
            api['on'] is True
            and api['cssOk']
            and api['stat'] == {'opened': 0, 'waiting': 0, 'frames': 0},
            'VPW enabled by default, #vpwCss mounted, and initial VPW_HOOKS.stat() is zeroed',
            {'on': api['on'], 'cssOk': api['cssOk'], 'stat': api['stat']},
        )
        is_mac = api['isMac']

        # Install mock nativeEngine after clean boot
        R(MOCK_ENGINE_JS)

        # ---- 2. Slot indexing (vpwSlots & vpwSlotOf) ----
        slots = J(
            R,
            "(()=>{"
            "const t=S.tracks[0];selT=t.id;"
            "const spI1={path:'/plug/a.vst3',uid:'u_i1',name:'Synth A',key:'vpw_i1'};"
            "const spF1={path:'/plug/f1.vst3',uid:'u_f1',name:'Comp A',key:'vpw_f1'};"
            "const spNoKey={path:'/plug/nk.vst3',uid:'u_nk',name:'Loading FX'};"
            "const spM1={path:'/plug/m1.vst3',uid:'u_m1',name:'Master Lim',key:'vpw_m1'};"
            "t.inst={preset:'vst3',vst3:spI1};"
            "t.fx=[{id:'fx_v1',type:'vst3',on:true,p:spF1},{id:'fx_nk',type:'vst3',on:true,p:spNoKey}];"
            "S.mfx=[{id:'mfx_v1',type:'vst3',on:true,p:spM1}];"
            "const M=VPW_HOOKS.slots();"
            "window.__vpwT={tid:t.id,spI1,spF1,spM1};"
            "return{"
            "  keys:[...M.keys()].sort(),"
            "  iKey:M.get(t.id+':i')?.key||null,"
            "  fKey:M.get(t.id+':f0')?.key||null,"
            "  mKey:M.get('m:f0')?.key||null,"
            "  hasNoKey:M.has(t.id+':f1'),"
            "  ofI:vpwSlotOf('vpw_i1'),"
            "  ofF:vpwSlotOf('vpw_f1'),"
            "  ofM:vpwSlotOf('vpw_m1'),"
            "  ofMissing:vpwSlotOf('no_such_key'),"
            "  tid:t.id"
            "};"
            "})()",
        )
        tid = slots['tid']
        ok(
            slots['keys'] == sorted([f'{tid}:i', f'{tid}:f0', 'm:f0'])
            and slots['iKey'] == 'vpw_i1'
            and slots['fKey'] == 'vpw_f1'
            and slots['mKey'] == 'vpw_m1'
            and slots['hasNoKey'] is False
            and slots['ofI'] == f'{tid}:i'
            and slots['ofF'] == f'{tid}:f0'
            and slots['ofM'] == 'm:f0'
            and slots['ofMissing'] is None,
            'vpwSlots & vpwSlotOf index track inst, track fx, and master fx while skipping key-less specs',
            slots,
        )

        # ---- 3. VPW 2 frame dressing (.vpw, .vpwft, .nbpfg, .vpwz & event isolation) ----
        dress = JA(
            pg,
            "window.__vpwCmds.length=0;"
            "const T=window.__vpwT;"
            "await nbVstWin(T.spI1);"
            "const f=NBF.m.get('vpw_i1');"
            "const el=f&&f.el;"
            "const ft=el&&el.querySelector('.vpwft');"
            "const gp=el&&el.querySelector('.nbpfg');"
            "const tab=el&&el.querySelector('.nbpfh');"
            "const sel=el&&el.querySelector('.vpwz');"
            "const kids=el?[...el.children]:[];"
            "const ftIdx=kids.indexOf(ft),gpIdx=kids.indexOf(gp);"
            "const ftCs=ft?getComputedStyle(ft):null;"
            "const gpCs=gp?getComputedStyle(gp):null;"
            "const selBeforeName=!!(sel&&sel.nextElementSibling&&sel.nextElementSibling.tagName==='SPAN');"
            "const opts=sel?[...sel.options].map(o=>+o.value):[];"
            "let dragAfterSel=false,recentered=false,keyBubbled=false;"
            "if(sel){"
            "  const x0=f.x,y0=f.y;"
            "  f.x=210;f.y=135;nbVfPlace(f);"
            "  const onKey=()=>{keyBubbled=true};"
            "  el.addEventListener('keydown',onKey);"
            "  sel.dispatchEvent(new PointerEvent('pointerdown',{button:0,clientX:220,clientY:120,bubbles:true,cancelable:true}));"
            "  dragAfterSel=tab.classList.contains('drag');"
            "  sel.dispatchEvent(new MouseEvent('dblclick',{bubbles:true,cancelable:true}));"
            "  recentered=Math.abs(f.x-210)>1||Math.abs(f.y-135)>1;"
            "  sel.dispatchEvent(new KeyboardEvent('keydown',{key:' ',bubbles:true,cancelable:true}));"
            "  el.removeEventListener('keydown',onKey);"
            "  f.x=x0;f.y=y0;nbVfPlace(f);"
            "}"
            "return{"
            "  hasF:!!f,slot:f?f.slot:null,stat:VPW_HOOKS.stat(),"
            "  hasVpw:!!(el&&el.classList.contains('vpw')),"
            "  hasFt:!!ft,ftH:ftCs?ftCs.height:'',gpAfterFt:ftIdx>=0&&gpIdx>ftIdx,"
            "  gpW:gpCs?gpCs.width:'',gpH:gpCs?gpCs.height:'',gpB:gpCs?gpCs.bottom:'',gpR:gpCs?gpCs.right:'',"
            "  hasSel:!!sel,selBeforeName,selVal:sel?sel.value:null,opts,"
            "  dragAfterSel,recentered,keyBubbled"
            "};",
        )
        ok(
            dress['hasF']
            and dress['slot'] == f'{tid}:i'
            and dress['stat']['frames'] == 1
            and dress['hasVpw']
            and dress['hasFt']
            and dress['ftH'] == '11px'
            and dress['gpAfterFt']
            and dress['gpW'] == '10px'
            and dress['gpH'] == '10px'
            and dress['gpB'] == '-11px'
            and dress['gpR'] == '2px',
            'nbPfShow records f.slot and vpwDress mounts 11 px .vpwft footer with 10x10 px .nbpfg grip above it',
            dress,
        )
        if is_mac:
            ok(
                dress['hasSel']
                and dress['selBeforeName']
                and dress['selVal'] == '100'
                and dress['opts'] == [50, 75, 100, 125, 150, 200, 250, 300]
                and not dress['dragAfterSel']
                and not dress['recentered']
                and not dress['keyBubbled'],
                'Zoom <select class="vpwz"> mounts before name with 50..300% options and isolates pointer/dblclick/key events',
                {
                    'selBeforeName': dress['selBeforeName'],
                    'selVal': dress['selVal'],
                    'opts': dress['opts'],
                    'dragAfterSel': dress['dragAfterSel'],
                    'recentered': dress['recentered'],
                    'keyBubbled': dress['keyBubbled'],
                },
            )

        # ---- 4. Zoom change, custom vpwZSel, error revert & saved sp.vpwZoom restore on reopen ----
        zoom = JA(
            pg,
            "const T=window.__vpwT,f=NBF.m.get('vpw_i1');"
            "window.__vpwCmds.length=0;window.__vpwToasts.length=0;"
            "const sel=f.el.querySelector('.vpwz');"
            "if(sel){sel.value='150';sel.dispatchEvent(new Event('change',{bubbles:true}));}"
            "else{await VPW_HOOKS.zoom('vpw_i1',1.5);}"
            "await new Promise(r=>setTimeout(r,30));"
            "const zCmd=window.__vpwCmds.find(c=>c.action==='zoom'&&c.key==='vpw_i1')||null;"
            "const after150={vpwZoom:T.spI1.vpwZoom,w:f.w,h:f.h,selVal:sel?sel.value:null};"
            "vpwZSel(f,1.33);"
            "const xOpt=sel?sel.querySelector('option[data-x]'):null;"
            "const custom={val:sel?sel.value:null,xVal:xOpt?xOpt.value:null,xTxt:xOpt?xOpt.textContent:null};"
            "vpwZSel(f,1.5);"
            "const customCleared=sel?!sel.querySelector('option[data-x]')&&sel.value==='150':true;"
            "window.__vpwToasts.length=0;"
            "window.__vpwZoomErr={error:'action is unknown'};"
            "await VPW_HOOKS.zoom('vpw_i1',2);"
            "const errOld={selVal:sel?sel.value:null,spZ:T.spI1.vpwZoom,toast:window.__vpwToasts[window.__vpwToasts.length-1]||''};"
            "window.__vpwToasts.length=0;"
            "window.__vpwZoomErr={error:'not supported'};"
            "await VPW_HOOKS.zoom('vpw_i1',2);"
            "const errGen={selVal:sel?sel.value:null,spZ:T.spI1.vpwZoom,toast:window.__vpwToasts[window.__vpwToasts.length-1]||''};"
            "window.__vpwZoomErr=null;"
            "nbPfDrop('vpw_i1',true);"
            "window.__vpwCmds.length=0;"
            "await nbVstWin(T.spI1);"
            "await new Promise(r=>setTimeout(r,40));"
            "const f2=NBF.m.get('vpw_i1');"
            "const reopenZoomCmd=window.__vpwCmds.find(c=>c.action==='zoom'&&c.key==='vpw_i1')||null;"
            "const reopen={hasF:!!f2,w:f2?f2.w:0,h:f2?f2.h:0,selVal:f2&&f2.el.querySelector('.vpwz')?f2.el.querySelector('.vpwz').value:null};"
            "return{zCmd,after150,custom,customCleared,errOld,errGen,reopenZoomCmd,reopen};",
        )
        ok(
            zoom['zCmd'] is not None
            and abs(zoom['zCmd']['zoom'] - 1.5) < 1e-6
            and abs(zoom['after150']['vpwZoom'] - 1.5) < 1e-6
            and zoom['after150']['w'] == 720
            and zoom['after150']['h'] == 480
            and (not is_mac or zoom['after150']['selVal'] == '150'),
            'Selecting 150% sends zoom RPC, saves sp.vpwZoom=1.5, and resizes frame via nbPfSize (720x480)',
            {'zCmd': zoom['zCmd'], 'after150': zoom['after150']},
        )
        if is_mac:
            ok(
                zoom['custom'] == {'val': '133', 'xVal': '133', 'xTxt': '133 %'}
                and zoom['customCleared'] is True,
                'vpwZSel inserts temporary option[data-x] for non-preset zoom (133 %) and removes it on preset zoom',
                {'custom': zoom['custom'], 'customCleared': zoom['customCleared']},
            )
        ok(
            zoom['errOld']['toast'] == 'Zoom needs the next app build (421Thalamus).'
            and abs(zoom['errOld']['spZ'] - 1.5) < 1e-6
            and (not is_mac or zoom['errOld']['selVal'] == '150')
            and zoom['errGen']['toast'] == 'Synth A: not supported.'
            and abs(zoom['errGen']['spZ'] - 1.5) < 1e-6
            and (not is_mac or zoom['errGen']['selVal'] == '150'),
            'Failed zoom RPC reverts dropdown to saved sp.vpwZoom and shows appropriate error toast',
            {'errOld': zoom['errOld'], 'errGen': zoom['errGen']},
        )
        if is_mac:
            ok(
                zoom['reopenZoomCmd'] is not None
                and abs(zoom['reopenZoomCmd']['zoom'] - 1.5) < 1e-6
                and zoom['reopen']['hasF']
                and zoom['reopen']['w'] == 720
                and zoom['reopen']['h'] == 480
                and zoom['reopen']['selVal'] == '150',
                'Reopening a plug-in with saved sp.vpwZoom=1.5 automatically re-applies zoom and size',
                {'cmd': zoom['reopenZoomCmd'], 'reopen': zoom['reopen']},
            )

        # ---- 5. One window per device: direct swap via changed(), engine-closed swap, removal, 6 s expiry, manual close ----
        swap = JA(
            pg,
            "const T=window.__vpwT,t=S.tracks.find(q=>q.id===T.tid);"
            "const f1=NBF.m.get('vpw_i1');"
            "f1.x=220;f1.y=140;nbVfPlace(f1);"
            "window.__vpwCmds.length=0;"
            "const spI2={path:'/plug/b.vst3',uid:'u_i2',name:'Synth B',key:'vpw_i2'};"
            "t.inst={preset:'vst3',vst3:spI2};"
            "changed();"
            "await new Promise(r=>setTimeout(r,420));"
            "const f2=NBF.m.get('vpw_i2');"
            "const directSwap={"
            "  oldGone:!NBF.m.has('vpw_i1'),"
            "  closedCmd:window.__vpwCmds.some(c=>c.action==='close'&&c.key==='vpw_i1'),"
            "  newOpen:!!f2,"
            "  newSlot:f2?f2.slot:null,"
            "  x:f2?f2.x:null,y:f2?f2.y:null,"
            "  opened:VPW_HOOKS.stat().opened"
            "};"
            "f2.x=310;f2.y=175;nbVfPlace(f2);"
            "nbPfDrop('vpw_i2',false);"
            "const goneEntry=VPW.gone.get(t.id+':i')||null;"
            "const spI3={path:'/plug/c.vst3',uid:'u_i3',name:'Synth C',key:'vpw_i3'};"
            "t.inst={preset:'vst3',vst3:spI3};"
            "VPW_HOOKS.check();"
            "await new Promise(r=>setTimeout(r,80));"
            "const f3=NBF.m.get('vpw_i3');"
            "const engineSwap={"
            "  hadGone:!!goneEntry&&goneEntry.key==='vpw_i2'&&goneEntry.x===310&&goneEntry.y===175,"
            "  newOpen:!!f3,x:f3?f3.x:null,y:f3?f3.y:null,goneConsumed:!VPW.gone.has(t.id+':i')"
            "};"
            "t.inst=Object.assign(JSON.parse(JSON.stringify(PRESETS.saw)),{preset:'saw'});"
            "VPW_HOOKS.check();"
            "await new Promise(r=>setTimeout(r,40));"
            "const removed={i3Gone:!NBF.m.has('vpw_i3'),frames:NBF.m.size,waiting:VPW.gone.has(t.id+':i')};"
            "const gExp=VPW.gone.get(t.id+':i');"
            "if(gExp)gExp.at=performance.now()-6500;"
            "const spI4={path:'/plug/d.vst3',uid:'u_i4',name:'Synth D',key:'vpw_i4'};"
            "t.inst={preset:'vst3',vst3:spI4};"
            "VPW_HOOKS.check();"
            "await new Promise(r=>setTimeout(r,60));"
            "const expired={i4NotOpened:!NBF.m.has('vpw_i4'),goneDeleted:!VPW.gone.has(t.id+':i')};"
            "await nbVstWin(T.spF1);"
            "nbPfDrop('vpw_f1',true);"
            "const manualNoGone=!VPW.gone.has(t.id+':f0');"
            "const spF2={path:'/plug/f2.vst3',uid:'u_f2',name:'Comp B',key:'vpw_f2'};"
            "t.fx[0]={id:'fx_v2',type:'vst3',on:true,p:spF2};"
            "VPW_HOOKS.check();"
            "await new Promise(r=>setTimeout(r,60));"
            "const manualNoReopen=!NBF.m.has('vpw_f2');"
            "window.__vpwT.spI4=spI4;"
            "return{directSwap,engineSwap,removed,expired,manualNoGone,manualNoReopen};",
        )
        ok(
            swap['directSwap']['oldGone']
            and swap['directSwap']['closedCmd']
            and swap['directSwap']['newOpen']
            and swap['directSwap']['newSlot'] == f'{tid}:i'
            and swap['directSwap']['x'] == 220
            and swap['directSwap']['y'] == 140
            and swap['directSwap']['opened'] >= 1,
            'Swapping VST3 instrument + changed() closes old frame and opens replacement at exact old (220, 140)',
            swap['directSwap'],
        )
        ok(
            swap['engineSwap']['hadGone']
            and swap['engineSwap']['newOpen']
            and swap['engineSwap']['x'] == 310
            and swap['engineSwap']['y'] == 175
            and swap['engineSwap']['goneConsumed'],
            'Engine-closed nbPfDrop(key,false) saves slot position in VPW.gone and opens replacement at (310, 175)',
            swap['engineSwap'],
        )
        ok(
            swap['removed']['i3Gone']
            and swap['removed']['frames'] == 0
            and swap['removed']['waiting']
            and swap['expired']['i4NotOpened']
            and swap['expired']['goneDeleted'],
            'Removing VST3 closes its frame; aging VPW.gone past 6000 ms expires entry without reopening',
            {'removed': swap['removed'], 'expired': swap['expired']},
        )
        ok(
            swap['manualNoGone'] and swap['manualNoReopen'],
            'User-closed nbPfDrop(key,true) does not populate VPW.gone and later slot swap stays closed',
            {'manualNoGone': swap['manualNoGone'], 'manualNoReopen': swap['manualNoReopen']},
        )

        # ---- 6. Rail window button (vrcHead) on preview copies & loading-toast capture guard ----
        rail = J(
            R,
            "(()=>{"
            "const T=window.__vpwT,t=S.tracks.find(q=>q.id===T.tid);"
            "const previewT={id:'prev_copy_99',name:'Preview Copy',inst:{preset:'vst3',vst3:T.spI4},fx:[]};"
            "const hSong=vrcHead(previewT,T.spI4,'inst');"
            "const spUnloaded={path:'/plug/u.vst3',uid:'u_un',name:'Unloaded',key:'vpw_unloaded'};"
            "const hUnOn=vrcHead(previewT,spUnloaded,'inst');"
            "NBE.on=false;"
            "const hUnOff=vrcHead(previewT,spUnloaded,'inst');"
            "NBE.on=true;"
            "const host=document.createElement('div');host.innerHTML=hUnOn;document.body.appendChild(host);"
            "window.__vpwCmds.length=0;window.__vpwToasts.length=0;"
            "host.querySelector('[data-vrcw]').click();"
            "const loadToast=window.__vpwToasts[window.__vpwToasts.length-1]||'';"
            "const openSent=window.__vpwCmds.some(c=>c.action==='open');"
            "host.remove();"
            "return{"
            "  hSongHasRtId:hSong.includes('data-vrcw=\"'+t.id+'\"')&&hSong.includes('data-vrcwk=\"vpw_i4\"'),"
            "  hUnOnHasBtn:hUnOn.includes('data-vrcwk=\"vpw_unloaded\"')&&!hUnOn.includes(' disabled'),"
            "  hUnOffDisabled:hUnOff.includes('data-vrcwk=\"vpw_unloaded\"')&&hUnOff.includes(' disabled'),"
            "  loadToast,openSent"
            "};"
            "})()",
        )
        ok(
            rail['hSongHasRtId'] and rail['hUnOnHasBtn'] and rail['hUnOffDisabled'],
            'vrcHead renders rail window button for preview track copies (binding song track id when present) and unloaded keyed specs',
            {
                'hSongHasRtId': rail['hSongHasRtId'],
                'hUnOnHasBtn': rail['hUnOnHasBtn'],
                'hUnOffDisabled': rail['hUnOffDisabled'],
            },
        )
        ok(
            rail['loadToast'] == 'This plug-in is still loading into 421Thalamus: try again in a moment.'
            and rail['openSent'] is False,
            'Clicking an unloaded [data-vrcw] button triggers VPW loading toast without calling editor open',
            {'loadToast': rail['loadToast'], 'openSent': rail['openSent']},
        )

        # ---- 7. Modal stacking (nbZPlug & nbZSync): #ib keeps plug-in windows visible, #set hides them ----
        zstack = JA(
            pg,
            "const T=window.__vpwT;"
            "for(const m of document.querySelectorAll('.modal'))m.hidden=true;"
            "nbZSync();"
            "await nbVstWin(T.spI4);"
            "const f=NBF.m.get('vpw_i4');"
            "const z0=parseInt(getComputedStyle(f.el).zIndex)||0;"
            "window.__vpwCmds.length=0;"
            "const ib=document.getElementById('ib'),st=document.getElementById('set');"
            "ib.hidden=false;nbZSync();"
            "const zIb=parseInt(getComputedStyle(f.el).zIndex)||0;"
            "const ibRes={pb:!!NBZ.pb,zKept:zIb===z0,behindSent:window.__vpwCmds.some(c=>c.action==='behind')};"
            "ib.hidden=true;nbZSync();"
            "window.__vpwCmds.length=0;"
            "st.hidden=false;nbZSync();"
            "const zSetModal=parseInt(getComputedStyle(st).zIndex)||0;"
            "const zSetFrm=parseInt(getComputedStyle(f.el).zIndex)||0;"
            "const setRes={pb:!!NBZ.pb,zLowered:zSetFrm<zSetModal,behindSent:window.__vpwCmds.some(c=>c.action==='behind')};"
            "window.__vpwCmds.length=0;"
            "st.hidden=true;nbZSync();"
            "const zRest=parseInt(getComputedStyle(f.el).zIndex)||0;"
            "const closeRes={pb:!!NBZ.pb,zRestored:zRest===z0,frontSent:window.__vpwCmds.some(c=>c.action==='front')};"
            "nbPfDrop('vpw_i4',true);"
            "return{z0,zSetModal,zSetFrm,ibRes,setRes,closeRes};",
        )
        ok(
            zstack['ibRes']['pb'] is False
            and zstack['ibRes']['zKept'] is True
            and zstack['ibRes']['behindSent'] is False,
            'Opening #ib (browser) keeps NBZ.pb=false, sends no editor behind, and keeps .nbpf z-index intact',
            zstack['ibRes'],
        )
        ok(
            zstack['setRes']['pb'] is True
            and zstack['setRes']['zLowered'] is True
            and zstack['setRes']['behindSent'] is True
            and zstack['closeRes']['pb'] is False
            and zstack['closeRes']['zRestored'] is True
            and zstack['closeRes']['frontSent'] is True,
            'Opening #set sends editor behind and lowers .nbpf below modal; closing restores front and z-index',
            {'setRes': zstack['setRes'], 'closeRes': zstack['closeRes']},
        )

        ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
    finally:
        ctx.close()


def run_kill_switch(b, root):
    print('\n=== Run 2: Kill switch UI.vpwOff=true ===', flush=True)
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('vpw_r2', {'vpwOff': True})])
    try:
        R(MOCK_ENGINE_JS)
        ks = JA(
            pg,
            "const on0=vpwOn();"
            "const t=S.tracks[0];selT=t.id;"
            "const sp1={path:'/plug/k1.vst3',uid:'u_k1',name:'Kill A',key:'vpw_k1',vpwZoom:1.5};"
            "t.inst={preset:'vst3',vst3:sp1};"
            "window.__vpwCmds.length=0;window.__vpwToasts.length=0;"
            "await nbVstWin(sp1);"
            "await new Promise(r=>setTimeout(r,40));"
            "const f1=NBF.m.get('vpw_k1');"
            "const undressed=!!f1&&!f1.el.classList.contains('vpw')&&!f1.el.querySelector('.vpwft')&&!f1.el.querySelector('.vpwz');"
            "const noZoomCmd=!window.__vpwCmds.some(c=>c.action==='zoom');"
            "const sp2={path:'/plug/k2.vst3',uid:'u_k2',name:'Kill B',key:'vpw_k2'};"
            "t.inst={preset:'vst3',vst3:sp2};"
            "VPW_HOOKS.check();"
            "await new Promise(r=>setTimeout(r,60));"
            "const noSwap=NBF.m.has('vpw_k1')&&!NBF.m.has('vpw_k2')&&VPW_HOOKS.stat().opened===0;"
            "const previewT={id:'prev_ks',name:'Preview KS',inst:{preset:'vst3',vst3:sp2},fx:[]};"
            "const hPrev=vrcHead(previewT,sp2,'inst');"
            "const host=document.createElement('div');"
            "host.innerHTML='<button class=\"vrcw\" data-vrcw=\"prev_ks\" data-vrcf=\"inst\" data-vrcwk=\"vpw_ghost\"></button>';"
            "document.body.appendChild(host);"
            "host.querySelector('[data-vrcw]').click();"
            "host.remove();"
            "const noLoadToast=!window.__vpwToasts.some(s=>s.includes('still loading'));"
            "nbPfDrop('vpw_k1',true);"
            "return{on0,undressed,noZoomCmd,noSwap,hPrev,noLoadToast};",
        )
        ok(
            ks['on0'] is False
            and ks['undressed'] is True
            and ks['noZoomCmd'] is True
            and ks['noSwap'] is True
            and ks['hPrev'] == ''
            and ks['noLoadToast'] is True,
            'UI.vpwOff=true disables vpwDress/zoom restore, vpwCheck swap/cleanup, preview vrcHead, and loading toast',
            ks,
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
    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
