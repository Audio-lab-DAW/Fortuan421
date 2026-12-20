#!/usr/bin/env python3
# for: task GEM-88
# target: task PWB (19 Dec 2026, v1.758: preset wheel mouse only browses, Up/Down keys load live, Left/Right change group without loading, click row loads & keeps wheel open, middle row / Enter / Space loads & closes, X / click outside keeps playing preset while flushing pending key load, Escape reverts to original preset, playing dot .on marks active preset, UI.pwbOff fallback)
"""Task PWB (Preset wheel: mouse only browses, Up/Down keys load live):
   - Run 1 — Default boot (UI.pwbOff unset/false, scale=100, xlt=false, pm=3, web mode):
     * API, CSS & tooltip:
       - DSM, dsmMark, dsmDraw, dsmCur, dsmApply, dsmMove, dsmClose, dsmOut,
         dsmRevert, dsmKey, dsmOpen are all defined; UI.pwbOff is falsy.
       - #dsmCss is mounted and styles .dsmV .dsmw.on::before as a 6px circular
         accent dot (border-radius:50%, background:var(--acc)).
       - Hovering a preset <select> attaches the updated PWB tooltip explaining
         mouse browse vs Up/Down live load, Left/Right group change, click to load.
     * Multi-group instrument (Psy Bass, select[data-s="ipre"]) AND multi-group
       effect (Timeless delay, select[data-x="pre"]):
       - Mousedown on the preset <select> opens #dsmenu (not .one, >=2 groups) with
         updated ✕ tooltip and playing dot .dsmV .dsmw.mid.on on the active preset.
       - Mouse wheel down/up over .dsmV moves the highlight (DSM.pi) and moves/hides
         the .on dot without changing select.value or firing change.
       - ▼ / ▲ buttons browse without loading; ▶ / ◀ group arrows and clicking a
         side group label (.dsmH .dsmw[data-rel="1"]) switch group without loading
         and clear .on while viewing another group.
       - Shift+wheel and horizontal trackpad wheel (deltaX) switch group without
         loading.
       - Keyboard ArrowDown / ArrowUp load live (updating select.value and moving
         .dsmV .dsmw.mid.on onto the newly loaded preset); ArrowRight / ArrowLeft
         change group without loading.
       - Mouse browsing followed by clicking ✕ or clicking outside (#dsmenu closes)
         keeps the playing preset rather than loading the mouse-browsed highlight.
       - Quick keyboard ArrowDown (setting pending 60 ms DSM.pend) followed by mouse
         browsing and immediate close via outside click / dsmClose('keep') still
         lands the pending keyboard preset (not the later mouse-browsed row).
       - Clicking a non-middle preset row (.dsmV .dsmw[data-rel="1"]) loads it
         immediately, keeps #dsmenu open, and moves .on onto the middle row.
       - Mouse browsing to another preset and clicking the middle row (.dsmV .dsmw.mid)
         loads the highlighted preset and closes #dsmenu.
       - Mouse browsing and pressing Enter or Space loads the highlighted preset and
         closes #dsmenu.
       - Pressing Escape after a live ArrowDown load reverts select.value back to
         DSM.orig and closes #dsmenu.
     * Single-group instrument (Plant, select[data-s="ipre"]):
       - Opens with #dsmenu.one (DSM.G.length === 1), group arrows hidden,
         ArrowRight/ArrowLeft no-op cleanly, mouse wheel browses only, ArrowDown
         loads live, Escape reverts cleanly.
     * Keyboard opener & IBX integration:
       - Focusing a preset <select> and pressing ArrowDown opens #dsmenu; Escape closes.
   - Run 2 — Off switch UI.pwbOff = true (legacy live-browse fallback):
     * Mouse wheel, ▼ button, ▶ group arrow, ArrowRight, side-row click, and
       mouse browse + ✕ close all load presets live as before task PWB.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskPWB.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'function dsmMark(' not in SRC
    or 'UI.pwbOff' not in SRC
    or 'DSM.pend' not in SRC
    or '.dsmV .dsmw.on::before' not in SRC
):
    print('task PWB is not in this index.html yet: nothing to test')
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
        "'typeof DSM===\"object\"&&typeof dsmOpen===\"function\"&&typeof dsmMark===\"function\"&&typeof renderFx===\"function\"'"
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


def select_val(pg, sel_css):
    return pg.evaluate("(s)=>{const e=document.querySelector(s);return e?e.value:null}", sel_css)


def open_wheel(pg, sel_css):
    pg.evaluate(
        "(s)=>{const e=document.querySelector(s);if(e)e.scrollIntoView({block:'center',inline:'center'})}",
        sel_css,
    )
    pg.evaluate(WAIT_FRAMES)
    pt = elem_center(pg, sel_css)
    if not pt:
        return False
    pg.mouse.move(pt['x'], pt['y'])
    pg.mouse.down()
    pg.mouse.up()
    pg.evaluate(WAIT_FRAMES)
    return bool(pg.evaluate("()=>!!document.getElementById('dsmenu')"))


def wheel_state(R):
    return J(
        R,
        "(()=>{"
        "const m=document.getElementById('dsmenu');"
        "if(!m)return{open:false};"
        "const midV=m.querySelector('.dsmV .dsmw.mid');"
        "const midH=m.querySelector('.dsmH .dsmw.mid');"
        "const onRows=[...m.querySelectorAll('.dsmV .dsmw.on')].map(e=>({rel:+e.dataset.rel,txt:e.textContent}));"
        "const xBtn=m.querySelector('.dsmx');"
        "return{"
        "open:true,one:m.classList.contains('one'),role:m.getAttribute('role'),"
        "gi:DSM.gi,pi:DSM.pi,orig:DSM.orig,pend:!!DSM.pend,"
        "gCount:DSM.G?DSM.G.length:0,pCount:DSM.G&&DSM.G[DSM.gi]?DSM.G[DSM.gi].o.length:0,"
        "midV:midV?midV.textContent:null,midVOn:!!(midV&&midV.classList.contains('on')),"
        "midH:midH?midH.textContent:null,"
        "onRows,xTitle:xBtn?xBtn.title:''"
        "};"
        "})()",
    )


def setup_pwb_tracks(pg, R):
    """Create a Psy Bass track (with Timeless delay FX) and a Plant track, and select Psy Bass."""
    info = J(
        R,
        "(()=>{"
        "if(typeof devHide==='function')devHide(false);"
        "const tPsb=mkTrack('inst','psyb','PWB PsyBass','#4c8dff');"
        "const td=mkFx('tdelay');"
        "if(FXPRE.tdelay&&FXPRE.tdelay.tape2){Object.assign(td.p,JSON.parse(JSON.stringify(FXPRE.tdelay.tape2[1])));td.p.pre='tape2'}"
        "tPsb.fx.push(td);"
        "S.tracks.push(tPsb);"
        "const tPlt=mkTrack('inst','plant','PWB Plant','#3ecf8e');"
        "S.tracks.push(tPlt);"
        "selectTrack(tPsb.id);"
        "renderFx();"
        "return{psbTid:String(tPsb.id),pltTid:String(tPlt.id),tdId:String(td.id)};"
        "})()",
    )
    pg.evaluate(WAIT_FRAMES)
    return info


def run_multigroup_suite(pg, R, label, sel_css):
    """Run the full task PWB browse/key/click/close/cancel suite on a multi-group preset <select>."""
    v0 = select_val(pg, sel_css)
    ok(v0 is not None, f'{label}: preset select present', {'sel': sel_css, 'v0': v0})
    if v0 is None:
        return

    # 1. Hover tooltip updated by task PWB
    pg.evaluate(
        "(s)=>{const e=document.querySelector(s);if(e)e.scrollIntoView({block:'center',inline:'center'})}",
        sel_css,
    )
    pg.evaluate(WAIT_FRAMES)
    pt0 = elem_center(pg, sel_css)
    if pt0:
        pg.mouse.move(pt0['x'], pt0['y'])
        pg.evaluate(WAIT_FRAMES)
    tip = pg.evaluate("(s)=>{const e=document.querySelector(s);return e?e.title:''}", sel_css)
    ok(
        'without changing the sound' in tip and 'Up/Down' in tip and 'Left/Right' in tip,
        f'{label}: hover tooltip describes mouse browse vs Up/Down live load',
        tip,
    )

    # 2. Open wheel -> dialog, multi-group, playing dot on middle row, updated X tooltip
    opened = open_wheel(pg, sel_css)
    st0 = wheel_state(R)
    ok(
        opened
        and st0.get('open')
        and st0.get('role') == 'dialog'
        and not st0.get('one')
        and st0.get('gCount', 0) >= 2
        and st0.get('pCount', 0) >= 3
        and st0.get('midVOn')
        and len(st0.get('onRows', [])) == 1
        and st0.get('orig') == v0
        and 'keeps the preset that is playing' in st0.get('xTitle', ''),
        f'{label}: wheel opens multi-group with playing dot on middle row and updated X tooltip',
        st0,
    )
    if not opened:
        return

    h0 = st0['midV']
    g0 = st0['midH']
    pi0 = st0['pi']
    gi0 = st0['gi']

    # 3. Mouse wheel down/up browses highlight only (never changes select.value)
    v_box = elem_center(pg, '#dsmenu .dsmV')
    pg.mouse.move(v_box['x'], v_box['y'])
    for _ in range(2):
        pg.mouse.wheel(0, 45)
        pg.wait_for_timeout(40)
    pg.wait_for_timeout(160)
    st_mw = wheel_state(R)
    ok(
        st_mw['midV'] != h0
        and st_mw['pi'] != pi0
        and not st_mw['midVOn']
        and select_val(pg, sel_css) == v0,
        f'{label}: mouse wheel down moves highlight & dot off middle without loading',
        {'h0': h0, 'now': st_mw['midV'], 'onRows': st_mw['onRows'], 'val': select_val(pg, sel_css), 'v0': v0},
    )
    # Playing dot should sit on rel == -2 (or be among visible rows matching v0)
    if st_mw['pCount'] >= 5:
        ok(
            any(r['rel'] == -2 for r in st_mw['onRows']),
            f'{label}: playing dot tracks original preset at rel=-2 after 2 wheel steps',
            st_mw['onRows'],
        )
    pg.mouse.wheel(0, -45)
    pg.wait_for_timeout(160)
    st_mw_up = wheel_state(R)
    ok(
        st_mw_up['pi'] != st_mw['pi'] and select_val(pg, sel_css) == v0,
        f'{label}: mouse wheel up browses without loading',
        {'piBefore': st_mw['pi'], 'piAfter': st_mw_up['pi'], 'val': select_val(pg, sel_css)},
    )

    # 4. ▼ and ▲ arrow buttons browse only
    dn_pt = elem_center(pg, '#dsmenu .dsmd')
    up_pt = elem_center(pg, '#dsmenu .dsmu')
    pi_before = st_mw_up['pi']
    pg.mouse.click(dn_pt['x'], dn_pt['y'])
    pg.wait_for_timeout(140)
    st_dn = wheel_state(R)
    pg.mouse.click(up_pt['x'], up_pt['y'])
    pg.wait_for_timeout(140)
    st_up = wheel_state(R)
    ok(
        st_dn['pi'] != pi_before and st_up['pi'] == pi_before and select_val(pg, sel_css) == v0,
        f'{label}: ▼ and ▲ arrow buttons browse without loading',
        {'piBefore': pi_before, 'afterDn': st_dn['pi'], 'afterUp': st_up['pi'], 'val': select_val(pg, sel_css)},
    )

    # 5. ▶ and ◀ group arrows browse groups only; playing dot disappears in another group
    rt_pt = elem_center(pg, '#dsmenu .dsmrow .dsma[data-a="right"]')
    lt_pt = elem_center(pg, '#dsmenu .dsmrow .dsma[data-a="left"]')
    pg.mouse.click(rt_pt['x'], rt_pt['y'])
    pg.wait_for_timeout(160)
    st_gr = wheel_state(R)
    ok(
        st_gr['gi'] != gi0
        and st_gr['midH'] != g0
        and st_gr['pi'] == 0
        and len(st_gr['onRows']) == 0
        and select_val(pg, sel_css) == v0,
        f'{label}: ▶ group arrow switches group without loading and clears dot in other group',
        {'g0': g0, 'now': st_gr['midH'], 'onRows': st_gr['onRows'], 'val': select_val(pg, sel_css)},
    )
    pg.mouse.click(lt_pt['x'], lt_pt['y'])
    pg.wait_for_timeout(160)
    st_gl = wheel_state(R)
    ok(
        st_gl['gi'] == gi0 and select_val(pg, sel_css) == v0 and len(st_gl['onRows']) == 1,
        f'{label}: ◀ group arrow returns to original group without loading and restores dot',
        {'gi': st_gl['gi'], 'onRows': st_gl['onRows'], 'val': select_val(pg, sel_css)},
    )

    # 6. Clicking a side group label (.dsmH .dsmw[data-rel="1"]) switches group without loading
    side_g = elem_center(pg, '#dsmenu .dsmH .dsmw[data-rel="1"]')
    if side_g:
        pg.mouse.click(side_g['x'], side_g['y'])
        pg.wait_for_timeout(160)
        st_sg = wheel_state(R)
        ok(
            st_sg['gi'] != gi0 and select_val(pg, sel_css) == v0,
            f'{label}: clicking side group label switches group without loading',
            {'gi': st_sg['gi'], 'gi0': gi0, 'val': select_val(pg, sel_css)},
        )

    # 7. Shift+wheel and horizontal wheel (deltaX) switch group without loading
    gi_sw0 = wheel_state(R)['gi']
    pg.mouse.move(v_box['x'], v_box['y'])
    pg.keyboard.down('Shift')
    pg.mouse.wheel(0, 45)
    pg.keyboard.up('Shift')
    pg.wait_for_timeout(160)
    st_sw = wheel_state(R)
    ok(
        st_sw['gi'] != gi_sw0 and select_val(pg, sel_css) == v0,
        f'{label}: Shift+wheel switches group without loading',
        {'before': gi_sw0, 'after': st_sw['gi'], 'val': select_val(pg, sel_css)},
    )
    gi_hw0 = st_sw['gi']
    pg.mouse.wheel(45, 0)
    pg.wait_for_timeout(160)
    st_hw = wheel_state(R)
    ok(
        st_hw['gi'] != gi_hw0 and select_val(pg, sel_css) == v0,
        f'{label}: horizontal wheel (deltaX) switches group without loading',
        {'before': gi_hw0, 'after': st_hw['gi'], 'val': select_val(pg, sel_css)},
    )

    # Return to the original >=3-preset group (gi0) without loading
    R(f"DSM.gi={gi0};DSM.pi=0;dsmDraw(0,'X')")
    pg.evaluate(WAIT_FRAMES)

    # 8. Keyboard ArrowDown loads live; ArrowRight/ArrowLeft change group without loading; ArrowUp loads live
    pg.keyboard.press('ArrowDown')
    pg.wait_for_timeout(180)
    v1 = select_val(pg, sel_css)
    st_kd = wheel_state(R)
    ok(
        v1 != v0 and st_kd['midVOn'],
        f'{label}: ArrowDown loads preset live and marks middle row with dot',
        {'v0': v0, 'v1': v1, 'midVOn': st_kd['midVOn']},
    )

    g_before_ar = st_kd['gi']
    pg.keyboard.press('ArrowRight')
    pg.wait_for_timeout(180)
    st_kr = wheel_state(R)
    ok(
        st_kr['gi'] != g_before_ar and select_val(pg, sel_css) == v1 and len(st_kr['onRows']) == 0,
        f'{label}: ArrowRight changes group without loading',
        {'before': g_before_ar, 'after': st_kr['gi'], 'val': select_val(pg, sel_css), 'v1': v1},
    )

    pg.keyboard.press('ArrowLeft')
    pg.wait_for_timeout(180)
    st_kl = wheel_state(R)
    ok(
        st_kl['gi'] == g_before_ar and select_val(pg, sel_css) == v1,
        f'{label}: ArrowLeft returns group without loading',
        {'gi': st_kl['gi'], 'val': select_val(pg, sel_css), 'v1': v1},
    )

    pg.keyboard.press('ArrowUp')
    pg.wait_for_timeout(180)
    v2 = select_val(pg, sel_css)
    st_ku = wheel_state(R)
    ok(
        v2 != v1 and st_ku['midVOn'],
        f'{label}: ArrowUp loads preset live and marks middle row with dot',
        {'v1': v1, 'v2': v2, 'midVOn': st_ku['midVOn']},
    )

    # 9. Mouse browse then click ✕ keeps the playing preset (v2)
    pg.mouse.move(v_box['x'], v_box['y'])
    for _ in range(2):
        pg.mouse.wheel(0, 45)
        pg.wait_for_timeout(35)
    pg.wait_for_timeout(120)
    browsed_mid = wheel_state(R)['midV']
    x_pt = elem_center(pg, '#dsmenu .dsmx')
    pg.mouse.click(x_pt['x'], x_pt['y'])
    pg.wait_for_timeout(160)
    ok(
        not wheel_state(R)['open'] and select_val(pg, sel_css) == v2,
        f'{label}: clicking ✕ after mouse browsing closes and keeps playing preset',
        {'browsed': browsed_mid, 'val': select_val(pg, sel_css), 'v2': v2},
    )

    # 10. Mouse browse then click outside keeps the playing preset (v2)
    open_wheel(pg, sel_css)
    v_box = elem_center(pg, '#dsmenu .dsmV')
    pg.mouse.move(v_box['x'], v_box['y'])
    for _ in range(2):
        pg.mouse.wheel(0, 45)
        pg.wait_for_timeout(35)
    pg.wait_for_timeout(120)
    out_pt = pg.evaluate(
        "()=>{const r=document.getElementById('dsmenu').getBoundingClientRect();"
        "return{x:r.left>60?r.left-30:r.right+30,y:Math.max(120,r.top-20)};}"
    )
    pg.mouse.click(out_pt['x'], out_pt['y'])
    pg.wait_for_timeout(160)
    ok(
        not wheel_state(R)['open'] and select_val(pg, sel_css) == v2,
        f'{label}: clicking outside after mouse browsing closes and keeps playing preset',
        {'val': select_val(pg, sel_css), 'v2': v2},
    )

    # 11. Pending key load (within 60 ms DSM.pend window) still lands even after mouse browse + close
    open_wheel(pg, sel_css)
    pend_res = J(
        R,
        "(()=>{"
        "const s0=dsmCur().value;"
        "dsmMove(1,'Y','key');"
        "const keyTarget=DSM.G[DSM.gi].o[DSM.pi].value;"
        "const hadPend=typeof DSM.pend==='function';"
        "dsmMove(2,'Y');"  # mouse browse away while DSM.pend is still waiting
        "const mouseTarget=DSM.G[DSM.gi].o[DSM.pi].value;"
        "dsmClose('keep');"  # X or click outside
        "return{s0,keyTarget,mouseTarget,hadPend,after:document.querySelector("
        + json.dumps(sel_css)
        + ").value,closed:!DSM.el,pendCleared:DSM.pend===null};"
        "})()",
    )
    pg.evaluate(WAIT_FRAMES)
    v3 = select_val(pg, sel_css)
    ok(
        pend_res['hadPend']
        and pend_res['closed']
        and pend_res['pendCleared']
        and pend_res['keyTarget'] != pend_res['s0']
        and pend_res['mouseTarget'] != pend_res['keyTarget']
        and v3 == pend_res['keyTarget'],
        f'{label}: quick key load + mouse browse + close flushes pending key preset (not browsed row)',
        pend_res,
    )

    # 12. Click on a non-middle preset row loads immediately, keeps wheel open, updates dot
    open_wheel(pg, sel_css)
    row1 = elem_center(pg, '#dsmenu .dsmV .dsmw[data-rel="1"]')
    ok(row1 is not None, f'{label}: side preset row [data-rel="1"] visible', row1)
    v4 = v3
    if row1:
        pg.mouse.click(row1['x'], row1['y'])
        pg.wait_for_timeout(140)
        v4 = select_val(pg, sel_css)
        st_r1 = wheel_state(R)
        ok(
            v4 != v3 and st_r1['open'] and st_r1['midVOn'],
            f'{label}: clicking side preset row loads immediately, keeps wheel open, marks middle with dot',
            {'v3': v3, 'v4': v4, 'open': st_r1['open'], 'midVOn': st_r1['midVOn']},
        )

    # 13. Mouse browse to another row, then click the middle row -> loads highlighted row and closes
    v_box = elem_center(pg, '#dsmenu .dsmV')
    pg.mouse.move(v_box['x'], v_box['y'])
    pg.mouse.wheel(0, 45)
    pg.wait_for_timeout(120)
    expected_mid = R("DSM.G[DSM.gi].o[DSM.pi].value")
    mid_pt = elem_center(pg, '#dsmenu .dsmV .dsmw.mid')
    pg.mouse.click(mid_pt['x'], mid_pt['y'])
    pg.wait_for_timeout(160)
    v5 = select_val(pg, sel_css)
    ok(
        not wheel_state(R)['open'] and v5 == expected_mid and v5 != v4,
        f'{label}: clicking middle row loads browsed preset and closes wheel',
        {'v4': v4, 'expected': expected_mid, 'v5': v5},
    )

    # 14. Mouse browse + Enter loads highlighted preset and closes; same for Space
    open_wheel(pg, sel_css)
    v_box = elem_center(pg, '#dsmenu .dsmV')
    pg.mouse.move(v_box['x'], v_box['y'])
    pg.mouse.wheel(0, 45)
    pg.wait_for_timeout(120)
    exp_ent = R("DSM.G[DSM.gi].o[DSM.pi].value")
    ok(select_val(pg, sel_css) == v5, f'{label}: pre-Enter mouse wheel did not load', {'val': select_val(pg, sel_css), 'v5': v5})
    pg.keyboard.press('Enter')
    pg.wait_for_timeout(160)
    v6 = select_val(pg, sel_css)
    ok(
        not wheel_state(R)['open'] and v6 == exp_ent and v6 != v5,
        f'{label}: Enter loads browsed preset and closes wheel',
        {'expected': exp_ent, 'v6': v6},
    )

    open_wheel(pg, sel_css)
    v_box = elem_center(pg, '#dsmenu .dsmV')
    pg.mouse.move(v_box['x'], v_box['y'])
    pg.mouse.wheel(0, 45)
    pg.wait_for_timeout(120)
    exp_spc = R("DSM.G[DSM.gi].o[DSM.pi].value")
    pg.keyboard.press(' ')
    pg.wait_for_timeout(160)
    v7 = select_val(pg, sel_css)
    ok(
        not wheel_state(R)['open'] and v7 == exp_spc and v7 != v6,
        f'{label}: Space loads browsed preset and closes wheel',
        {'expected': exp_spc, 'v7': v7},
    )

    # 15. Escape after live key load reverts to DSM.orig (v7)
    open_wheel(pg, sel_css)
    pg.keyboard.press('ArrowDown')
    pg.wait_for_timeout(180)
    v_tmp = select_val(pg, sel_css)
    pg.keyboard.press('Escape')
    pg.wait_for_timeout(180)
    v_esc = select_val(pg, sel_css)
    ok(
        not wheel_state(R)['open'] and v_tmp != v7 and v_esc == v7,
        f'{label}: Escape reverts live key load back to DSM.orig',
        {'orig': v7, 'afterKey': v_tmp, 'afterEsc': v_esc},
    )


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(headless=True, args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (UI.pwbOff unset/false)
            # ================================================================
            ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('pwb_run1')])
            try:
                api = J(
                    R,
                    "(()=>({"
                    "pwbOff:!!UI.pwbOff,"
                    "fns:typeof DSM==='object'&&typeof dsmMark==='function'&&typeof dsmDraw==='function'"
                    "&&typeof dsmCur==='function'&&typeof dsmApply==='function'&&typeof dsmMove==='function'"
                    "&&typeof dsmClose==='function'&&typeof dsmOut==='function'&&typeof dsmRevert==='function'"
                    "&&typeof dsmKey==='function'&&typeof dsmOpen==='function',"
                    "css:(()=>{const s=document.getElementById('dsmCss');return s?{"
                    "has:true,dot:s.textContent.includes('.dsmV .dsmw.on::before')&&s.textContent.includes('border-radius:50%')&&s.textContent.includes('var(--acc)')}:null})()"
                    "}))()",
                )
                ok(not api['pwbOff'] and api['fns'], 'Run 1 API: UI.pwbOff falsy and all DSM/PWB functions present', api)
                ok(api['css'] and api['css']['dot'], 'Run 1 CSS: #dsmCss defines 6px circular accent playing dot', api['css'])

                ids = setup_pwb_tracks(pg, R)
                inst_sel = '#fxin .dev[data-d="inst"] select[data-s="ipre"]'
                fx_sel = f'#fxin .dev[data-d="fx"][data-id="{ids["tdId"]}"] select[data-x="pre"]'

                run_multigroup_suite(pg, R, 'Psy Bass (inst)', inst_sel)
                run_multigroup_suite(pg, R, 'Timeless delay (fx)', fx_sel)

                # Single-group instrument (Plant -> #dsmenu.one)
                R(f"selectTrack({json.dumps(ids['pltTid'])});renderFx()")
                pg.evaluate(WAIT_FRAMES)
                pv0 = select_val(pg, inst_sel)
                opened_plt = open_wheel(pg, inst_sel)
                st_plt = wheel_state(R)
                arrow_vis = pg.evaluate(
                    "()=>{const a=document.querySelector('#dsmenu .dsmrow .dsma');return a?getComputedStyle(a).visibility:''}"
                )
                ok(
                    opened_plt and st_plt.get('one') and st_plt.get('gCount') == 1 and arrow_vis == 'hidden' and st_plt.get('midVOn'),
                    'Plant (single-group): opens with #dsmenu.one, hidden group arrows, and playing dot on middle row',
                    {**st_plt, 'arrowVis': arrow_vis},
                )
                if opened_plt:
                    vbox_p = elem_center(pg, '#dsmenu .dsmV')
                    pg.mouse.move(vbox_p['x'], vbox_p['y'])
                    pg.mouse.wheel(0, 45)
                    pg.wait_for_timeout(160)
                    ok(
                        wheel_state(R)['pi'] != st_plt['pi'] and select_val(pg, inst_sel) == pv0,
                        'Plant (single-group): mouse wheel browses without loading',
                        {'val': select_val(pg, inst_sel), 'pv0': pv0},
                    )
                    pg.keyboard.press('ArrowRight')
                    pg.keyboard.press('ArrowLeft')
                    pg.wait_for_timeout(120)
                    ok(select_val(pg, inst_sel) == pv0, 'Plant (single-group): ArrowRight/Left harmless no-op')
                    pg.keyboard.press('ArrowDown')
                    pg.wait_for_timeout(180)
                    pv1 = select_val(pg, inst_sel)
                    ok(pv1 != pv0 and wheel_state(R)['midVOn'], 'Plant (single-group): ArrowDown loads live', {'pv0': pv0, 'pv1': pv1})
                    pg.keyboard.press('Escape')
                    pg.wait_for_timeout(160)
                    ok(
                        not wheel_state(R)['open'] and select_val(pg, inst_sel) == pv0,
                        'Plant (single-group): Escape reverts to original preset',
                        {'val': select_val(pg, inst_sel), 'pv0': pv0},
                    )

                # Keyboard opener: focusing select and pressing ArrowDown opens #dsmenu
                pg.evaluate("(s)=>{const e=document.querySelector(s);if(e)e.focus()}", inst_sel)
                pg.evaluate(WAIT_FRAMES)
                pg.keyboard.press('ArrowDown')
                pg.evaluate(WAIT_FRAMES)
                kb_opened = wheel_state(R)['open']
                pg.keyboard.press('Escape')
                pg.evaluate(WAIT_FRAMES)
                ok(kb_opened and not wheel_state(R)['open'], 'Keyboard opener: ArrowDown on focused preset select opens #dsmenu and Escape closes')

                ok(len(logs) == 0, 'Run 1: zero console/page errors', logs)
            finally:
                ctx.close()

            # ================================================================
            # RUN 2: Off switch UI.pwbOff = true (legacy live-browse behaviour)
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('pwb_run2', {'pwbOff': True})])
            try:
                ok(bool(R2("UI.pwbOff")), 'Run 2 setup: UI.pwbOff is true')
                setup_pwb_tracks(pg2, R2)
                inst_sel2 = '#fxin .dev[data-d="inst"] select[data-s="ipre"]'

                v0 = select_val(pg2, inst_sel2)
                opened2 = open_wheel(pg2, inst_sel2)
                ok(opened2, 'Run 2 (UI.pwbOff=true): wheel opens on Psy Bass')
                if opened2:
                    vb2 = elem_center(pg2, '#dsmenu .dsmV')
                    pg2.mouse.move(vb2['x'], vb2['y'])
                    pg2.mouse.wheel(0, 45)
                    pg2.wait_for_timeout(180)
                    v1 = select_val(pg2, inst_sel2)
                    ok(v1 != v0, 'Run 2 (UI.pwbOff=true): mouse wheel loads preset live', {'v0': v0, 'v1': v1})

                    dn2 = elem_center(pg2, '#dsmenu .dsmd')
                    pg2.mouse.click(dn2['x'], dn2['y'])
                    pg2.wait_for_timeout(180)
                    v2 = select_val(pg2, inst_sel2)
                    ok(v2 != v1, 'Run 2 (UI.pwbOff=true): ▼ button loads preset live', {'v1': v1, 'v2': v2})

                    rt2 = elem_center(pg2, '#dsmenu .dsmrow .dsma[data-a="right"]')
                    pg2.mouse.click(rt2['x'], rt2['y'])
                    pg2.wait_for_timeout(180)
                    v3 = select_val(pg2, inst_sel2)
                    ok(v3 != v2, 'Run 2 (UI.pwbOff=true): ▶ group arrow loads new group preset live', {'v2': v2, 'v3': v3})

                    pg2.keyboard.press('ArrowRight')
                    pg2.wait_for_timeout(180)
                    v4 = select_val(pg2, inst_sel2)
                    ok(v4 != v3, 'Run 2 (UI.pwbOff=true): ArrowRight loads new group preset live', {'v3': v3, 'v4': v4})

                    # Return to Full-on (7 presets) for side-row click and immediate X-close apply check
                    R2("DSM.gi=0;DSM.pi=0;dsmDraw(0,'X');dsmApply(true)")
                    pg2.evaluate(WAIT_FRAMES)
                    v5 = select_val(pg2, inst_sel2)
                    r1_2 = elem_center(pg2, '#dsmenu .dsmV .dsmw[data-rel="1"]')
                    if r1_2:
                        pg2.mouse.click(r1_2['x'], r1_2['y'])
                        pg2.wait_for_timeout(180)
                    v6 = select_val(pg2, inst_sel2)
                    ok(v6 != v5 and wheel_state(R2)['open'], 'Run 2 (UI.pwbOff=true): side-row click loads live and keeps wheel open', {'v5': v5, 'v6': v6})

                    # Immediate browse + ✕ applies highlighted preset synchronously under UI.pwbOff
                    x_res = J(
                        R2,
                        "(()=>{"
                        "dsmMove(1,'Y');"
                        "const target=DSM.G[DSM.gi].o[DSM.pi].value;"
                        "dsmClose('keep');"
                        "return{target,after:document.querySelector("
                        + json.dumps(inst_sel2)
                        + ").value,closed:!DSM.el};"
                        "})()",
                    )
                    ok(
                        x_res['closed'] and x_res['after'] == x_res['target'] and x_res['after'] != v6,
                        'Run 2 (UI.pwbOff=true): dsmClose("keep") applies highlighted preset',
                        x_res,
                    )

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
