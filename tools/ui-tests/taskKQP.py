#!/usr/bin/env python3
# for: task GEM-89
# target: task KQP (19 Dec 2026, v1.736: QWERTY keyboard piano plays while IBX browser drawer is open; Arrows/Enter/Esc/Space/Tab stay the browser's; auto-focus on #dsbQ is released when keyboard piano is on unless clicked or Tabbed; #ibTry preview piano ignored in IBX; Push mode button hidden when no Push/pad controller is connected)
"""Task KQP (Keyboard piano plays while browser drawer is open; Push button only with a Push):
   - Run 1 — Default IBX boot (UI.ibxOn unset/true, scale=100, xlt=false, pm=3, no Push):
     * API & CSS:
       - kqpIbx, kqpPlays, kqpPass are defined; kqpIbx() is true (body.ibx).
       - #kbov .seg.kbm [data-km="push"][hidden]{display:none!important} is mounted.
     * Push mode button visibility:
       - With no Push/pad controller connected (!kbpHas()), #kbov .seg.kbm [data-km="push"]
         has hidden=true, computed display==='none', and width===0 while Piano/QWERTY/Pads
         remain visible.
       - Connecting a mock Push 1 in CTL.devs and running kbpAuto() unhides [data-km="push"]
         (display!=='none', width>0) and switches UI.kbMode to 'push'.
       - Disconnecting the mock Push and running kbpAuto() hides [data-km="push"] again
         (display==='none', width===0) and restores UI.kbMode to 'piano'.
     * kqpPass() contract:
       - Returns true for piano note keys (KeyZ, KeyS, KeyQ, Digit2, Comma, BracketRight)
         and false for browser/control keys (ArrowUp, ArrowDown, ArrowLeft, ArrowRight,
         Enter, Escape, Space, Tab) and unmapped keys (KeyA in piano mode).
     * IBX Instruments drawer open with keyboard piano on (Piano mode):
       - Automatic search-box focus on #dsbQ is released (activeElement.id !== 'dsbQ').
       - Holding KeyZ, KeyQ, and Comma triggers LIVE notes on the track (LIVE.has('c'+code),
         expected pitch, lit key in #kbov) with IBV.held.size === 0 (old hidden #ibTry
         preview piano does not steal keys), and keyup releases them cleanly.
       - Browser navigation keys stay the browser's: ArrowDown/ArrowUp move ib.sel without
         changing kbOct or adding LIVE notes; ArrowRight/ArrowLeft move horizontally without
         LIVE notes; Space adds no LIVE notes; Enter confirms/closes (#ib hidden) without
         LIVE notes; Escape closes (#ib hidden) cleanly.
     * IBX Effects drawer open with keyboard piano on:
       - #dsbQ auto-focus is released, KeyC plays LIVE note (IBV.held.size === 0) and
         releases on keyup; Escape closes cleanly.
     * IBX drawer open with keyboard piano in Pads mode (UI.kbMode='pads'):
       - kqpPass() passes pad keys including KeyA (not in KBC) and Digit1 while still
         rejecting arrows/Enter/Escape/Space/Tab.
       - KeyA and Digit1 trigger LIVE pad notes (12 + PADC.get(code)) with IBV.held.size === 0
         and release cleanly on keyup.
     * Search box #dsbQ user-requested focus & typing:
       - Clicking #dsbQ keeps focus (t - kqpPt < 400); typing 'saw' fills #dsbQ.value and
         filters #dsbRows without triggering LIVE or IBV.held notes.
       - Programmatic refocus while #dsbQ already has text (!g.value guard) keeps focus.
       - Escape once clears #dsbQ.value while keeping #ib open; Escape again closes #ib.
       - Pressing Tab then focusing #dsbQ within 400 ms keeps focus (t - kqpTab < 400) and
         typing 'sub' fills #dsbQ.value without playing notes.
     * Keyboard piano OFF (UI.kbOff=true) and closed (UI.kbPiano=false) in IBX:
       - kqpPlays() is false, kqpPass('KeyZ') is false, #dsbQ keeps its auto-focus, and
         blurring #dsbQ then pressing KeyZ produces neither LIVE nor IBV.held notes.
     * Zero console/page errors.
   - Run 2 — Legacy non-IBX mode (UI.ibxOn=false):
     * kqpIbx() is false, kqpPass('KeyZ') is false.
     * Push mode button [data-km="push"] still hides (display==='none', width===0) without
       a Push connected.
     * Opening the legacy browser with a selected instrument and pressing KeyZ (outside
       inputs) routes to the legacy #ibTry preview piano (IBV.held.size > 0, LIVE.size === 0)
       and releases on keyup.
     * Zero console/page errors.
   python3 tools/ui-tests/taskKQP.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'function kqpIbx(' not in SRC
    or 'function kqpPlays(' not in SRC
    or 'function kqpPass(' not in SRC
    or '#kbov .seg.kbm [data-km="push"][hidden]{display:none!important}' not in SRC
):
    print('task KQP is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAMES = (
    "()=>new Promise(res=>{setTimeout(()=>{let n=3;"
    "const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)},25)})"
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
        "'typeof kqpIbx===\"function\"&&typeof kqpPlays===\"function\"&&typeof kqpPass===\"function\"&&typeof kbSync===\"function\"&&typeof openBrowser===\"function\"'"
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


def elem_center(pg, selector):
    return pg.evaluate(
        """(sel)=>{
          const el=document.querySelector(sel);
          if(!el)return null;
          const r=el.getBoundingClientRect();
          if(r.width<=0||r.height<=0)return null;
          return{x:r.left+r.width/2,y:r.top+r.height/2,left:r.left,top:r.top,w:r.width,h:r.height};
        }""",
        selector,
    )


def push_btn_state(R):
    return J(
        R,
        "(()=>{"
        "const ov=$('#kbov');"
        "const pb=ov&&ov.querySelector('.seg.kbm [data-km=\"push\"]');"
        "const others=['piano','qwerty','pads'].map(k=>{"
        "const b=ov&&ov.querySelector('.seg.kbm [data-km=\"'+k+'\"]');"
        "if(!b)return{k,present:false};"
        "const r=b.getBoundingClientRect();"
        "return{k,present:true,hidden:b.hidden,display:getComputedStyle(b).display,w:r.width};"
        "});"
        "const pr=pb?pb.getBoundingClientRect():null;"
        "return{"
        "kbpHas:kbpHas(),kbMode:UI.kbMode||'piano',"
        "push:pb?{present:true,hidden:pb.hidden,display:getComputedStyle(pb).display,w:pr.width,h:pr.height}:{present:false},"
        "others"
        "};"
        "})()",
    )


def note_state(R, code=None):
    key_js = json.dumps('c' + code) if code else "''"
    return J(
        R,
        "(()=>{"
        f"const k={key_js};"
        "const L=k?LIVE.get(k):null;"
        "const lit=document.querySelectorAll('#kbov .on[data-o], #kbov .kbpad.on').length;"
        "return{"
        "liveSize:LIVE.size,hasKey:!!L,pitch:L?L.p:null,"
        "ibvHeld:IBV.held.size,kbOct,lit,"
        "ibOpen:!$('#ib').hidden,ibMode:ib?ib.mode:null,ibSel:ib?ib.sel:null,"
        "activeId:document.activeElement?document.activeElement.id:''"
        "};"
        "})()",
    )


def clear_all_notes(R):
    R(
        "(()=>{"
        "for(const k of[...LIVE.keys()])noteOff(k);"
        "for(const k of[...IBV.held.keys()])ibNoteOff(k);"
        "})()"
    )


def hold_and_release(pg, R, code):
    pg.keyboard.down(code)
    pg.evaluate(WAIT_FRAMES)
    held = note_state(R, code)
    pg.keyboard.up(code)
    pg.evaluate(WAIT_FRAMES)
    after = note_state(R, code)
    return held, after


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default IBX boot (UI.ibxOn unset/true, no Push connected)
            # ================================================================
            ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('kqp_run1')])
            try:
                api = J(
                    R,
                    "(()=>({"
                    "ibx:kqpIbx(),bodyIbx:document.body.classList.contains('ibx'),"
                    "fns:typeof kqpIbx==='function'&&typeof kqpPlays==='function'&&typeof kqpPass==='function',"
                    "css:[...document.head.querySelectorAll('style')].some(s=>s.textContent.includes('#kbov .seg.kbm [data-km=\"push\"][hidden]{display:none!important}'))"
                    "}))()",
                )
                ok(api['fns'] and api['ibx'] and api['bodyIbx'], 'Run 1 API: kqpIbx/kqpPlays/kqpPass defined and body.ibx active', api)
                ok(api['css'], 'Run 1 CSS: Push button [hidden] override rule mounted in <head>', api)

                # Create an instrument track and enable the keyboard piano
                tid = R(
                    "(()=>{"
                    "if(typeof devHide==='function')devHide(false);"
                    "const t=mkTrack('inst','saw','KQP Synth','#4c8dff');"
                    "S.tracks.push(t);selectTrack(t.id);"
                    "UI.kbPiano=true;UI.kbHidden=false;UI.kbOff=false;UI.kbMode='piano';"
                    "kbOct=3;kbSync();renderFx();"
                    "return String(t.id);"
                    "})()"
                )
                pg.evaluate(WAIT_FRAMES)
                setup_st = J(R, "({plays:kqpPlays(),kbOn:kbOn(),kbOff:!!UI.kbOff,liveN:liveTracks().length,ovOpen:!$('#kbov').hidden})")
                ok(
                    setup_st['plays'] and setup_st['kbOn'] and not setup_st['kbOff'] and setup_st['liveN'] >= 1 and setup_st['ovOpen'],
                    'Run 1 setup: keyboard piano open and active on instrument track',
                    setup_st,
                )

                # 1. Push button hidden when no Push/pad controller is connected
                pb0 = push_btn_state(R)
                ok(
                    not pb0['kbpHas']
                    and pb0['push']['present']
                    and pb0['push']['hidden']
                    and pb0['push']['display'] == 'none'
                    and pb0['push']['w'] == 0
                    and all(o['present'] and not o['hidden'] and o['display'] != 'none' and o['w'] > 0 for o in pb0['others']),
                    'Push button: hidden with display:none when no Push connected; Piano/QWERTY/Pads visible',
                    pb0,
                )

                # 2. Push button appears when a Push 1 is connected and hides again on disconnect
                R(
                    "(()=>{"
                    "CTL.devs.set('__kqp_push',{name:'Ableton Push',prof:{id:'push1',name:'Push 1',msg(){}},p1:{led:new Map(),btn:new Map()},out:null});"
                    "kbpAuto();"
                    "})()"
                )
                pg.evaluate(WAIT_FRAMES)
                pb1 = push_btn_state(R)
                ok(
                    pb1['kbpHas']
                    and pb1['push']['present']
                    and not pb1['push']['hidden']
                    and pb1['push']['display'] != 'none'
                    and pb1['push']['w'] > 0
                    and pb1['kbMode'] == 'push',
                    'Push button: shown when Push 1 connects and auto-selects push mode',
                    pb1,
                )

                R("CTL.devs.delete('__kqp_push');kbpAuto();")
                pg.evaluate(WAIT_FRAMES)
                pb2 = push_btn_state(R)
                ok(
                    not pb2['kbpHas']
                    and pb2['push']['hidden']
                    and pb2['push']['display'] == 'none'
                    and pb2['push']['w'] == 0
                    and pb2['kbMode'] == 'piano',
                    'Push button: hides again on Push disconnect and restores piano mode',
                    pb2,
                )

                # 3. kqpPass() helper contract in Piano mode
                kp = J(
                    R,
                    "(()=>{"
                    "const notes=['KeyZ','KeyS','KeyQ','Digit2','Comma','BracketRight'];"
                    "const stay=['ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Enter','Escape','Space','Tab','KeyA'];"
                    "return{"
                    "notes:Object.fromEntries(notes.map(c=>[c,kqpPass({code:c})])),"
                    "stay:Object.fromEntries(stay.map(c=>[c,kqpPass({code:c})]))"
                    "};"
                    "})()",
                )
                ok(
                    all(kp['notes'].values()) and not any(kp['stay'].values()),
                    'kqpPass (Piano): passes note keys, rejects arrows/Enter/Esc/Space/Tab and unmapped keys',
                    kp,
                )

                # 4. Open IBX Instruments drawer (no recent click/Tab > 450 ms) -> auto-blur #dsbQ & play note keys
                pg.wait_for_timeout(450)
                R(f"openBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                st_open = note_state(R)
                ok(
                    st_open['ibOpen'] and st_open['ibMode'] == 'inst' and st_open['activeId'] != 'dsbQ',
                    'IBX Instruments open: drawer opens and releases auto-focus on #dsbQ when keyboard piano is on',
                    st_open,
                )

                h_z, a_z = hold_and_release(pg, R, 'KeyZ')
                ok(
                    h_z['hasKey']
                    and h_z['pitch'] == h_z['kbOct'] * 12
                    and h_z['ibvHeld'] == 0
                    and h_z['lit'] >= 1
                    and not a_z['hasKey']
                    and a_z['liveSize'] == 0
                    and a_z['ibvHeld'] == 0,
                    'IBX Instruments: KeyZ plays live piano note (C3) without #ibTry hijack and releases on keyup',
                    {'held': h_z, 'after': a_z},
                )

                h_q, a_q = hold_and_release(pg, R, 'KeyQ')
                ok(
                    h_q['hasKey']
                    and h_q['pitch'] == h_q['kbOct'] * 12 + 12
                    and h_q['ibvHeld'] == 0
                    and not a_q['hasKey']
                    and a_q['liveSize'] == 0,
                    'IBX Instruments: upper-row KeyQ plays live note (C4) and releases cleanly',
                    {'held': h_q, 'after': a_q},
                )

                h_cm, a_cm = hold_and_release(pg, R, 'Comma')
                ok(
                    h_cm['hasKey']
                    and h_cm['pitch'] == h_cm['kbOct'] * 12 + 12
                    and h_cm['ibvHeld'] == 0
                    and not a_cm['hasKey']
                    and a_cm['liveSize'] == 0,
                    'IBX Instruments: punctuation note key Comma plays live note and releases cleanly',
                    {'held': h_cm, 'after': a_cm},
                )

                # 5. Browser navigation keys stay the browser's (never shift kbOct or play LIVE notes)
                nav_init = J(
                    R,
                    "(()=>{"
                    "const rows=[...document.querySelectorAll('#dsbRows .dsbr')];"
                    "if(rows.length){ib.sel=rows[0].dataset.k;dsB1PvSync(true)}"
                    "return{count:rows.length,sel0:ib.sel,kbOct};"
                    "})()",
                )
                pg.evaluate(WAIT_FRAMES)
                oct0 = nav_init['kbOct']
                sel0 = nav_init['sel0']

                pg.keyboard.press('ArrowDown')
                pg.evaluate(WAIT_FRAMES)
                st_ad = note_state(R)
                ok(
                    st_ad['ibOpen']
                    and st_ad['kbOct'] == oct0
                    and st_ad['liveSize'] == 0
                    and (nav_init['count'] < 2 or st_ad['ibSel'] != sel0),
                    'IBX open: ArrowDown steps browser grid without shifting kbOct or playing LIVE notes',
                    {'sel0': sel0, 'after': st_ad},
                )

                pg.keyboard.press('ArrowUp')
                pg.evaluate(WAIT_FRAMES)
                st_au = note_state(R)
                ok(
                    st_au['ibOpen'] and st_au['kbOct'] == oct0 and st_au['liveSize'] == 0 and st_au['ibSel'] == sel0,
                    'IBX open: ArrowUp returns to first row without shifting kbOct or playing LIVE notes',
                    {'sel0': sel0, 'after': st_au},
                )

                pg.keyboard.press('ArrowRight')
                pg.evaluate(WAIT_FRAMES)
                st_ar = note_state(R)
                pg.keyboard.press('ArrowLeft')
                pg.evaluate(WAIT_FRAMES)
                st_al = note_state(R)
                ok(
                    st_ar['ibSel'] != sel0 and st_al['ibSel'] == sel0 and st_ar['liveSize'] == 0 and st_al['liveSize'] == 0,
                    'IBX open: ArrowRight/ArrowLeft navigate browser grid without playing LIVE notes',
                    {'sel0': sel0, 'right': st_ar['ibSel'], 'left': st_al['ibSel']},
                )

                pg.keyboard.press('Space')
                pg.evaluate(WAIT_FRAMES)
                st_sp = note_state(R)
                ok(st_sp['ibOpen'] and st_sp['liveSize'] == 0 and st_sp['ibvHeld'] == 0, 'IBX open: Space does not trigger keyboard piano', st_sp)

                # Enter confirms/closes browser when blurred and ib.sel is set
                pg.keyboard.press('Enter')
                pg.evaluate(WAIT_FRAMES)
                st_en = note_state(R)
                ok(not st_en['ibOpen'] and st_en['liveSize'] == 0, 'IBX open: Enter confirms and closes browser drawer', st_en)

                # 6. IBX Effects drawer open -> auto-blur & note key plays
                pg.wait_for_timeout(450)
                R(f"openFxBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                st_fx = note_state(R)
                ok(
                    st_fx['ibOpen'] and st_fx['ibMode'] == 'fx' and st_fx['activeId'] != 'dsbQ',
                    'IBX Effects open: drawer opens and releases auto-focus on #dsbQ',
                    st_fx,
                )
                h_c, a_c = hold_and_release(pg, R, 'KeyC')
                ok(
                    h_c['hasKey']
                    and h_c['pitch'] == h_c['kbOct'] * 12 + 4
                    and h_c['ibvHeld'] == 0
                    and not a_c['hasKey']
                    and a_c['liveSize'] == 0,
                    'IBX Effects: KeyC plays live piano note (E3) without #ibTry hijack and releases cleanly',
                    {'held': h_c, 'after': a_c},
                )
                pg.keyboard.press('Escape')
                pg.evaluate(WAIT_FRAMES)
                ok(not note_state(R)['ibOpen'], 'IBX Effects: Escape closes browser drawer')

                # 7. Pads mode (UI.kbMode='pads') while IBX drawer is open
                R("UI.kbMode='pads';kbDraw();")
                pg.wait_for_timeout(450)
                R(f"openBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                kp_pad = J(
                    R,
                    "({a:kqpPass({code:'KeyA'}),d1:kqpPass({code:'Digit1'}),z:kqpPass({code:'KeyZ'}),"
                    "dn:kqpPass({code:'ArrowDown'}),ent:kqpPass({code:'Enter'}),esc:kqpPass({code:'Escape'}),"
                    "padA:PADC.get('KeyA'),pad1:PADC.get('Digit1'),activeId:document.activeElement?document.activeElement.id:''})",
                )
                ok(
                    kp_pad['a'] and kp_pad['d1'] and kp_pad['z']
                    and not kp_pad['dn'] and not kp_pad['ent'] and not kp_pad['esc']
                    and kp_pad['activeId'] != 'dsbQ',
                    'Pads mode + IBX: kqpPass passes pad keys (incl. KeyA, Digit1) and blurs #dsbQ',
                    kp_pad,
                )
                h_pa, a_pa = hold_and_release(pg, R, 'KeyA')
                ok(
                    h_pa['hasKey']
                    and h_pa['pitch'] == 12 + kp_pad['padA']
                    and h_pa['ibvHeld'] == 0
                    and not a_pa['hasKey']
                    and a_pa['liveSize'] == 0,
                    'Pads mode + IBX: KeyA (pad key outside KBC) plays live pad note and releases',
                    {'held': h_pa, 'after': a_pa},
                )
                h_p1, a_p1 = hold_and_release(pg, R, 'Digit1')
                ok(
                    h_p1['hasKey']
                    and h_p1['pitch'] == 12 + kp_pad['pad1']
                    and h_p1['ibvHeld'] == 0
                    and not a_p1['hasKey']
                    and a_p1['liveSize'] == 0,
                    'Pads mode + IBX: Digit1 plays live pad note and releases',
                    {'held': h_p1, 'after': a_p1},
                )
                R("UI.kbMode='piano';kbDraw();")
                pg.keyboard.press('Escape')
                pg.evaluate(WAIT_FRAMES)

                # 8. Clicking #dsbQ keeps focus and types instead of playing notes
                pg.wait_for_timeout(450)
                R(f"openBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                total_rows = R("document.querySelectorAll('#dsbRows .dsbr').length")
                q_pt = elem_center(pg, '#dsbQ')
                ok(q_pt is not None and note_state(R)['activeId'] != 'dsbQ', 'Search box: #dsbQ visible and initially blurred before click', q_pt)
                if q_pt:
                    pg.mouse.click(q_pt['x'], q_pt['y'])
                    pg.wait_for_timeout(120)
                    pg.evaluate(WAIT_FRAMES)
                    ok(note_state(R)['activeId'] == 'dsbQ', 'Search box: clicking #dsbQ keeps focus (t - kqpPt < 400)', note_state(R)['activeId'])

                    pg.keyboard.type('saw')
                    pg.evaluate(WAIT_FRAMES)
                    q_st = J(
                        R,
                        "({val:$('#dsbQ')?$('#dsbQ').value:'',liveSize:LIVE.size,ibvHeld:IBV.held.size,"
                        "rows:[...document.querySelectorAll('#dsbRows .dsbr')].map(r=>r.dataset.k)})",
                    )
                    ok(
                        q_st['val'] == 'saw'
                        and q_st['liveSize'] == 0
                        and q_st['ibvHeld'] == 0
                        and len(q_st['rows']) > 0
                        and len(q_st['rows']) <= total_rows
                        and 'saw' in q_st['rows'],
                        'Search box: typing "saw" fills #dsbQ and filters rows without triggering notes',
                        q_st,
                    )

                    # Programmatic refocus while #dsbQ already has text (!g.value guard) stays focused
                    R("$('#dsbQ').blur()")
                    pg.wait_for_timeout(450)
                    R("$('#dsbQ').focus()")
                    pg.wait_for_timeout(120)
                    ok(
                        note_state(R)['activeId'] == 'dsbQ',
                        'Search box: non-empty #dsbQ keeps focus even >400 ms after pointerdown (!g.value guard)',
                        note_state(R)['activeId'],
                    )

                    # Escape once clears search text while keeping drawer open; Escape again closes drawer
                    pg.keyboard.press('Escape')
                    pg.evaluate(WAIT_FRAMES)
                    esc1 = J(R, "({open:!$('#ib').hidden,val:$('#dsbQ')?$('#dsbQ').value:''})")
                    ok(esc1['open'] and esc1['val'] == '', 'Search box: first Escape clears #dsbQ while keeping drawer open', esc1)

                    pg.keyboard.press('Escape')
                    pg.evaluate(WAIT_FRAMES)
                    ok(not note_state(R)['ibOpen'], 'Search box: second Escape closes drawer')

                # 9. Tab-triggered focus on #dsbQ stays focused (t - kqpTab < 400)
                pg.wait_for_timeout(450)
                R(f"openBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                pg.keyboard.press('Tab')
                R("(()=>{const q=$('#dsbQ');if(q&&document.activeElement!==q)q.focus()})()")
                pg.wait_for_timeout(120)
                pg.evaluate(WAIT_FRAMES)
                tab_foc = note_state(R)['activeId'] == 'dsbQ'
                pg.keyboard.type('sub')
                pg.evaluate(WAIT_FRAMES)
                tab_st = J(R, "({val:$('#dsbQ')?$('#dsbQ').value:'',liveSize:LIVE.size,ibvHeld:IBV.held.size})")
                ok(
                    tab_foc and tab_st['val'] == 'sub' and tab_st['liveSize'] == 0 and tab_st['ibvHeld'] == 0,
                    'Search box: Tab-initiated focus keeps #dsbQ focused and types without playing notes',
                    {'tab_foc': tab_foc, **tab_st},
                )
                pg.keyboard.press('Escape')
                pg.keyboard.press('Escape')
                pg.evaluate(WAIT_FRAMES)

                # 10. Keyboard piano OFF (UI.kbOff=true) in IBX -> #dsbQ keeps auto-focus & KeyZ plays nothing
                R("UI.kbPiano=true;UI.kbOff=true;kbSync();")
                pg.wait_for_timeout(450)
                R(f"openBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                off_st = J(R, "({plays:kqpPlays(),passZ:kqpPass({code:'KeyZ'}),activeId:document.activeElement?document.activeElement.id:''})")
                ok(
                    not off_st['plays'] and not off_st['passZ'] and off_st['activeId'] == 'dsbQ',
                    'UI.kbOff=true + IBX: kqpPlays/kqpPass false and #dsbQ keeps automatic focus',
                    off_st,
                )
                R("document.activeElement&&document.activeElement.blur()")
                pg.evaluate(WAIT_FRAMES)
                h_off, _ = hold_and_release(pg, R, 'KeyZ')
                ok(
                    h_off['liveSize'] == 0 and h_off['ibvHeld'] == 0,
                    'UI.kbOff=true + IBX: KeyZ plays neither keyboard piano nor hidden #ibTry',
                    h_off,
                )
                pg.keyboard.press('Escape')
                pg.evaluate(WAIT_FRAMES)

                # 11. Keyboard piano closed (UI.kbPiano=false) in IBX -> #dsbQ keeps auto-focus & KeyZ plays nothing
                R("UI.kbPiano=false;UI.kbOff=false;kbSync();")
                pg.wait_for_timeout(450)
                R(f"openBrowser(S.tracks.find(t=>String(t.id)==={json.dumps(tid)}))")
                pg.wait_for_timeout(160)
                pg.evaluate(WAIT_FRAMES)
                cls_st = J(R, "({plays:kqpPlays(),passZ:kqpPass({code:'KeyZ'}),activeId:document.activeElement?document.activeElement.id:''})")
                ok(
                    not cls_st['plays'] and not cls_st['passZ'] and cls_st['activeId'] == 'dsbQ',
                    'UI.kbPiano=false + IBX: kqpPlays/kqpPass false and #dsbQ keeps automatic focus',
                    cls_st,
                )
                R("document.activeElement&&document.activeElement.blur()")
                pg.evaluate(WAIT_FRAMES)
                h_cls, _ = hold_and_release(pg, R, 'KeyZ')
                ok(
                    h_cls['liveSize'] == 0 and h_cls['ibvHeld'] == 0,
                    'UI.kbPiano=false + IBX: KeyZ plays neither keyboard piano nor hidden #ibTry',
                    h_cls,
                )
                pg.keyboard.press('Escape')
                pg.evaluate(WAIT_FRAMES)
                clear_all_notes(R)

                ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
            finally:
                ctx.close()

            # ================================================================
            # RUN 2: Legacy non-IBX mode (UI.ibxOn = false)
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('kqp_run2', {'ibxOn': False})])
            try:
                tid2 = R2(
                    "(()=>{"
                    "const t=mkTrack('inst','saw','KQP Legacy','#4c8dff');"
                    "S.tracks.push(t);selectTrack(t.id);"
                    "UI.kbPiano=true;UI.kbHidden=false;UI.kbOff=false;UI.kbMode='piano';"
                    "kbOct=3;kbSync();renderFx();"
                    "return String(t.id);"
                    "})()"
                )
                pg2.evaluate(WAIT_FRAMES)
                leg = J(R2, "({ibx:kqpIbx(),bodyIbx:document.body.classList.contains('ibx'),plays:kqpPlays(),passZ:kqpPass({code:'KeyZ'})})")
                ok(
                    not leg['ibx'] and not leg['bodyIbx'] and leg['plays'] and not leg['passZ'],
                    'Run 2 (UI.ibxOn=false): kqpIbx() and kqpPass() are false even with keyboard piano on',
                    leg,
                )

                # Push button still hidden without a Push in non-IBX mode
                pb_leg = push_btn_state(R2)
                ok(
                    not pb_leg['kbpHas']
                    and pb_leg['push']['present']
                    and pb_leg['push']['hidden']
                    and pb_leg['push']['display'] == 'none'
                    and pb_leg['push']['w'] == 0,
                    'Run 2 (UI.ibxOn=false): Push button remains hidden with display:none when no Push connected',
                    pb_leg,
                )

                # Legacy #ibTry preview piano still receives KeyZ when non-IBX browser is open
                R2(
                    f"(()=>{{const t=S.tracks.find(x=>String(x.id)==={json.dumps(tid2)});"
                    "openBrowser(t);ib.sel='saw';renderIBTry();"
                    "if(document.activeElement)document.activeElement.blur();})()"
                )
                pg2.wait_for_timeout(160)
                pg2.evaluate(WAIT_FRAMES)
                R2("if(document.activeElement&&document.activeElement.id==='dsbQ')document.activeElement.blur()")
                pg2.evaluate(WAIT_FRAMES)

                h_leg, a_leg = hold_and_release(pg2, R2, 'KeyZ')
                ok(
                    h_leg['ibOpen']
                    and h_leg['ibvHeld'] > 0
                    and h_leg['liveSize'] == 0
                    and a_leg['ibvHeld'] == 0
                    and a_leg['liveSize'] == 0,
                    'Run 2 (UI.ibxOn=false): legacy #ibTry preview piano still handles KeyZ and releases on keyup',
                    {'held': h_leg, 'after': a_leg},
                )

                pg2.keyboard.press('Escape')
                pg2.evaluate(WAIT_FRAMES)
                clear_all_notes(R2)
                ok(len(logs2) == 0, 'Run 2: zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f", {len(FAIL)} FAILED" if FAIL else ""))
    if FAIL:
        for f in FAIL:
            print('  FAIL:', f)
        sys.exit(1)


if __name__ == '__main__':
    main()
