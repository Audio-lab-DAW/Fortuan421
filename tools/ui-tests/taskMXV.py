#!/usr/bin/env python3
# for: task GEM-66
# target: task MXV (15 Dec 2026, v1.522: Mixer output volume slides out from behind the tab; always-visible .mxvS speaker/level stub even under mxb2, CSS hover & active-drag drawer .dacv, wheel/input/poll sync, fixed-level/no-device states, body.fxmin no-slide, UI.mxvX=false kill switch)
"""Task MXV (Mixer output volume slide-out drawer behind the tab):
   - Run 1 — Desktop with DAC bridge (DAC.ok === true, default UI.mxvX on):
     * Presence: MXV_CSS, mxvCss, mxvSync, DAC, dacMount, dacPaint, dacPick,
       dacSend, openMixer are defined; DAC.ok === true; body lacks .mxvOff;
       #mxvCss is not injected before the Mixer opens.
     * Mount & idempotency: openMixer() injects #mxvCss, sets #mixWin>.fwh
       overflow: visible (beating wceCss overflow: clip), mounts .dacw as
       first child of #mixWin>.fwh with .dacv drawer and .mxvS stub
       (aria-hidden="true", speaker <svg> + <output>, min-width 52px, height 28px).
       Re-running dacMount() / renderMixer() does not duplicate .dacw or .mxvS.
     * Initial sync: dacPick() populates .mxvS output ('44%'), .dacv output ('44%'),
       .dacv input value ('44'), .dacv small ('iFi Gryphon'), clears .off on both
       .mxvS and .dacv, enables input, and sets .mxvS.title.
     * Resting drawer state: with pointer away from #mixWin>.fwh, .dacv is
       position: absolute, opacity ~0, pointer-events: none, translated
       (translateX(46px)), height 34px, input width 110px, small max-width 140px,
       with bounce transition (0.3s cubic-bezier(0.34, 1.56, 0.64, 1) / opacity 0.16s).
     * Hover reveal & active drag retention: hovering .mxvS reveals .dacv to the
       left of #mixWin>.fwh (opacity ~1, transform none, pointer-events auto,
       dacv.right <= fwh.left). Pressing the slider and dragging off the tab keeps
       .dacv open via :has(.dacv input:active); releasing hides it again.
     * Input, wheel & external poll sync: changing the slider updates .mxvS output,
       .dacv output, DAC.v, and calls audiolabDesktop.dac.set(); wheel up/down
       steps by +/-2%; external device change is picked up by the 200 ms poll
       (dac.get -> dacPaint -> mxvSync) and updates both outputs.
     * Always visible at narrow widths & under .mxb2: with a 2-track narrow Mixer
       and with #mixWin.mxb2 forced, .dacw stays display: flex (MXV beats mxb2)
       and .mxvS remains visible (>= 52px wide).
     * Fixed-volume USB device & no-device states: hasVolume=false shows 'fixed',
       adds .off to .mxvS and .dacv, disables input, and sets fixed-USB title;
       empty device list shows 'fixed', 'No device', and no-device title;
       restoring a volume-capable device recovers percentage and clears .off.
     * Lightest mode (body.fxmin): disables .dacv slide transition (transition: none).
   - Run 2 — 48 px left proximity hover strip (UI.wceX = false):
     * Without .wceOn, #mixWin>.fwh::after renders as a 48 px strip to the left
       of .fwh; hovering inside that strip (20 px left of .fwh) reveals .dacv,
       and moving away hides it.
   - Run 3 — Kill switch (UI.mxvX = false, DAC.ok === true):
     * Adds body.mxvOff; openMixer() does not inject #mxvCss or .mxvS; .dacv
       remains in-flow (position: static, opacity 1, pointer-events auto);
       #mixWin.mxb2 hides .dacw (display: none) as in the old bar.
   - Run 4 — Web mode (no audiolabDesktop.dac, DAC.ok === false):
     * openMixer() mounts neither .dacw nor .mxvS nor #mxvCss.
   - Clean teardown with zero console/page errors across all runs.
   python3 tools/ui-tests/taskMXV.py [index.html] [out dir]"""
import sys, os, json, re
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MXV_CSS=' not in SRC or 'function mxvSync(' not in SRC:
    print('task MXV (Mixer output volume drawer) is not in this index.html yet: nothing to test')
    sys.exit(0)

M_VER = re.search(r"const VERSION='([^']+)'", SRC)
VER = M_VER.group(1) if M_VER else '1.522'

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def make_desktop_dac_init(ver):
    return (
        "window.__dacMock={"
        "devices:[{uid:'dac-gryphon',name:'iFi Gryphon',hasVolume:true,volume:0.44,default:true}],"
        "sets:[],gets:0"
        "};"
        "window.audiolabDesktop={"
        "isDesktop:true,platform:'darwin',"
        f"version:async()=>'{ver}.0',"
        f"updateCheck:async()=>({{status:'current',installed:'{ver}',latest:'{ver}',at:Date.now()}}),"
        "applyUpdate:async()=>true,"
        "checkForUpdates:async()=>{},"
        "dac:{"
        "list:async()=>({devices:window.__dacMock.devices.map(d=>Object.assign({},d))}),"
        "get:async(uid)=>{window.__dacMock.gets++;const d=window.__dacMock.devices.find(x=>x.uid===uid);return{volume:d&&d.hasVolume?d.volume:-1};},"
        "set:async(uid,v)=>{const nv=Math.max(0,Math.min(1,Number(v)));window.__dacMock.sets.push({uid,v:nv});const d=window.__dacMock.devices.find(x=>x.uid===uid);if(d&&d.hasVolume)d.volume=nv;return{volume:d&&d.hasVolume?d.volume:-1};},"
        "info:async()=>({devices:[]}),"
        "rate:async()=>({ok:true})"
        "}"
        "};"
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
        "mxCompact": False,
        "mxCmpMan": False,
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
        "()=>{try{return AudioLab.run('typeof MXV_CSS===\"string\"&&typeof mxvSync===\"function\"&&typeof openMixer===\"function\"&&typeof dacMount===\"function\"')}catch(e){return false}}",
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


def drawer_metrics(R):
    return J(
        R,
        """(() => {
          const w = document.getElementById('mixWin');
          const hd = w && w.querySelector(':scope > .fwh');
          const dw = hd && hd.querySelector('.dacw');
          const dv = dw && dw.querySelector('.dacv');
          const st = dw && dw.querySelector('.mxvS');
          const inp = dv && dv.querySelector('input');
          const sm = dv && dv.querySelector('small');
          const cs = el => el ? getComputedStyle(el) : null;
          const rb = el => {
            if (!el) return null;
            const r = el.getBoundingClientRect();
            return { x: r.left, y: r.top, r: r.right, b: r.bottom, w: r.width, h: r.height, cx: r.left + r.width / 2, cy: r.top + r.height / 2 };
          };
          const dcs = cs(dv), scs = cs(st), hcs = cs(hd), wcs = cs(dw);
          return {
            hasStyle: !!document.getElementById('mxvCss'),
            mxvOff: document.body.classList.contains('mxvOff'),
            wceOn: !!(w && w.classList.contains('wceOn')),
            mxb1: !!(w && w.classList.contains('mxb1')),
            mxb2: !!(w && w.classList.contains('mxb2')),
            dacwCount: hd ? hd.querySelectorAll('.dacw').length : 0,
            dacvCount: hd ? hd.querySelectorAll('.dacv').length : 0,
            stubCount: hd ? hd.querySelectorAll('.mxvS').length : 0,
            dacwFirst: !!(hd && dw && hd.firstElementChild === dw),
            hdOverflow: hcs ? hcs.overflow : '',
            dacwDisplay: wcs ? wcs.display : '',
            dacwPos: wcs ? wcs.position : '',
            dacwOverflow: wcs ? wcs.overflow : '',
            stubAria: st ? st.getAttribute('aria-hidden') : null,
            stubSvg: !!(st && st.querySelector('svg')),
            stubText: st && st.querySelector('output') ? st.querySelector('output').textContent : null,
            stubOff: !!(st && st.classList.contains('off')),
            stubTitle: st ? st.title : '',
            stubMinW: scs ? scs.minWidth : '',
            stubH: scs ? scs.height : '',
            dvPos: dcs ? dcs.position : '',
            dvOp: dcs ? parseFloat(dcs.opacity) : -1,
            dvPe: dcs ? dcs.pointerEvents : '',
            dvTf: dcs ? dcs.transform : '',
            dvH: dcs ? dcs.height : '',
            dvTrans: dcs ? dcs.transition : '',
            dvTransProp: dcs ? dcs.transitionProperty : '',
            dvTransDur: dcs ? dcs.transitionDuration : '',
            dvOff: !!(dv && dv.classList.contains('off')),
            dvOut: dv && dv.querySelector('output') ? dv.querySelector('output').textContent : null,
            dvSmall: sm ? sm.textContent : null,
            dvSmallMaxW: sm ? cs(sm).maxWidth : '',
            inpVal: inp ? inp.value : null,
            inpDis: inp ? inp.disabled : null,
            inpW: inp ? cs(inp).width : '',
            hdRect: rb(hd),
            stubRect: rb(st),
            dvRect: rb(dv),
            inpRect: rb(inp),
          };
        })()""",
    )


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Desktop with DAC bridge (default UI.mxvX on, wceOn)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(
                b,
                root,
                [make_desktop_dac_init(VER), make_ui_init('mxv1')],
            )
            try:
                pre = J(
                    R1,
                    """({
                      css: typeof MXV_CSS === 'string' && MXV_CSS.includes('.mxvS'),
                      fnCss: typeof mxvCss === 'function',
                      fnSync: typeof mxvSync === 'function',
                      dacOk: typeof DAC === 'object' && DAC.ok === true,
                      fnMount: typeof dacMount === 'function',
                      fnPaint: typeof dacPaint === 'function',
                      fnPick: typeof dacPick === 'function',
                      fnSend: typeof dacSend === 'function',
                      mxvOff: document.body.classList.contains('mxvOff'),
                      styleBefore: !!document.getElementById('mxvCss')
                    })""",
                )
                ok(
                    pre['css']
                    and pre['fnCss']
                    and pre['fnSync']
                    and pre['dacOk']
                    and pre['fnMount']
                    and pre['fnPaint']
                    and pre['fnPick']
                    and pre['fnSend']
                    and not pre['mxvOff']
                    and not pre['styleBefore'],
                    'task MXV helpers and DAC desktop bridge present; #mxvCss deferred until Mixer opens',
                    pre,
                )

                # Open Mixer -> dacMount() mounts .dacw/.dacv/.mxvS + #mxvCss and dacPick() fetches mock DAC
                pg1.mouse.move(10, 10)
                R1("openMixer()")
                pg1.evaluate(WAIT_FRAME)
                pg1.wait_for_function(
                    "()=>{const o=document.querySelector('#mixWin .dacw .mxvS output');return !!o&&o.textContent==='44%'}",
                    timeout=10000,
                )
                pg1.wait_for_timeout(420)

                # Re-invoke dacMount() & renderMixer() to verify idempotency
                R1("dacMount();renderMixer();")
                pg1.evaluate(WAIT_FRAME)
                pg1.wait_for_timeout(120)

                m0 = drawer_metrics(R1)
                ok(
                    m0['hasStyle']
                    and m0['dacwCount'] == 1
                    and m0['dacvCount'] == 1
                    and m0['stubCount'] == 1
                    and m0['dacwFirst']
                    and m0['hdOverflow'] == 'visible'
                    and m0['dacwDisplay'] == 'flex'
                    and m0['dacwPos'] == 'static'
                    and m0['dacwOverflow'] == 'visible',
                    'openMixer mounts single .dacw/.dacv/.mxvS first in #mixWin>.fwh with overflow:visible and idempotent remount',
                    {k: m0[k] for k in ('hasStyle', 'dacwCount', 'dacvCount', 'stubCount', 'dacwFirst', 'hdOverflow', 'dacwDisplay', 'dacwPos', 'dacwOverflow')},
                )
                ok(
                    m0['stubAria'] == 'true'
                    and m0['stubSvg']
                    and m0['stubText'] == '44%'
                    and not m0['stubOff']
                    and m0['stubTitle'] == 'Output volume of iFi Gryphon: move the mouse here to change it'
                    and m0['stubMinW'] == '52px'
                    and m0['stubH'] == '28px'
                    and m0['stubRect'] is not None
                    and m0['stubRect']['w'] >= 51.5
                    and m0['dvOut'] == '44%'
                    and m0['inpVal'] == '44'
                    and m0['inpDis'] is False
                    and not m0['dvOff']
                    and m0['dvSmall'] == 'iFi Gryphon',
                    'initial dacPick syncs stub (.mxvS) and drawer (.dacv) to 44% iFi Gryphon with expected title and geometry',
                    {k: m0[k] for k in ('stubText', 'stubOff', 'stubTitle', 'stubRect', 'dvOut', 'inpVal', 'inpDis', 'dvSmall')},
                )

                # Resting (hidden) drawer CSS checks
                ok(
                    m0['dvPos'] == 'absolute'
                    and m0['dvOp'] < 0.05
                    and m0['dvPe'] == 'none'
                    and m0['dvTf'] != 'none'
                    and m0['dvH'] == '34px'
                    and m0['inpW'] == '110px'
                    and m0['dvSmallMaxW'] == '140px'
                    and '0.3s' in m0['dvTrans']
                    and '0.34, 1.56, 0.64, 1' in m0['dvTrans']
                    and '0.16s' in m0['dvTrans'],
                    'at rest, .dacv drawer is hidden behind the tab with bounce ease, 34px height, 110px slider and 140px label cap',
                    {k: m0[k] for k in ('dvPos', 'dvOp', 'dvPe', 'dvTf', 'dvH', 'inpW', 'dvSmallMaxW', 'dvTrans')},
                )

                # Hover .mxvS -> .dacv slides out to the left of #mixWin>.fwh
                pg1.mouse.move(m0['stubRect']['cx'], m0['stubRect']['cy'])
                pg1.wait_for_timeout(420)
                m_hov = drawer_metrics(R1)
                ok(
                    m_hov['dvOp'] > 0.95
                    and m_hov['dvPe'] == 'auto'
                    and m_hov['dvTf'] == 'none'
                    and m_hov['dvRect'] is not None
                    and m_hov['hdRect'] is not None
                    and m_hov['dvRect']['r'] <= m_hov['hdRect']['x'] + 1.5
                    and m_hov['dvRect']['h'] >= 33,
                    'hovering the speaker stub slides .dacv out to the left of the tab (opacity 1, transform none, pointer-events auto)',
                    {'dvOp': m_hov['dvOp'], 'dvPe': m_hov['dvPe'], 'dvTf': m_hov['dvTf'], 'dvRect': m_hov['dvRect'], 'hdX': m_hov['hdRect']['x']},
                )

                # Active slider drag keeps .dacv open even when pointer moves off the tab
                ir = m_hov['inpRect']
                pg1.mouse.move(ir['cx'], ir['cy'])
                pg1.mouse.down()
                pg1.mouse.move(ir['cx'] + 18, ir['cy'] + 140)
                pg1.wait_for_timeout(420)
                m_drag = drawer_metrics(R1)
                pg1.mouse.up()
                pg1.mouse.move(10, 10)
                pg1.wait_for_timeout(420)
                m_after = drawer_metrics(R1)
                ok(
                    m_drag['dvOp'] > 0.95
                    and m_drag['dvPe'] == 'auto'
                    and m_after['dvOp'] < 0.05
                    and m_after['dvPe'] == 'none',
                    'active slider drag keeps .dacv open while pointer leaves the tab, and hides it after release',
                    {'dragOp': m_drag['dvOp'], 'dragPe': m_drag['dvPe'], 'afterOp': m_after['dvOp'], 'afterPe': m_after['dvPe']},
                )

                # Input event & wheel up/down sync both .mxvS and .dacv and call dac.set()
                R1("window.__dacMock.sets.length = 0;")
                inp_res = J(
                    R1,
                    """(() => {
                      const inp = document.querySelector('#mixWin .dacw .dacv input');
                      inp.value = '72';
                      inp.dispatchEvent(new Event('input', { bubbles: true }));
                      const afterIn = {
                        stub: document.querySelector('#mixWin .dacw .mxvS output').textContent,
                        dv: document.querySelector('#mixWin .dacw .dacv output').textContent,
                        v: DAC.v
                      };
                      inp.dispatchEvent(new WheelEvent('wheel', { deltaY: -120, bubbles: true, cancelable: true }));
                      const afterUp = {
                        stub: document.querySelector('#mixWin .dacw .mxvS output').textContent,
                        dv: document.querySelector('#mixWin .dacw .dacv output').textContent,
                        val: inp.value
                      };
                      inp.dispatchEvent(new WheelEvent('wheel', { deltaY: 120, bubbles: true, cancelable: true }));
                      const afterDn = {
                        stub: document.querySelector('#mixWin .dacw .mxvS output').textContent,
                        dv: document.querySelector('#mixWin .dacw .dacv output').textContent,
                        val: inp.value
                      };
                      return { afterIn, afterUp, afterDn };
                    })()""",
                )
                pg1.wait_for_timeout(120)
                sets_now = J(R1, "window.__dacMock.sets")
                ok(
                    inp_res['afterIn']['stub'] == '72%'
                    and inp_res['afterIn']['dv'] == '72%'
                    and abs(inp_res['afterIn']['v'] - 0.72) < 0.01
                    and inp_res['afterUp']['stub'] == '74%'
                    and inp_res['afterUp']['dv'] == '74%'
                    and inp_res['afterUp']['val'] == '74'
                    and inp_res['afterDn']['stub'] == '72%'
                    and inp_res['afterDn']['dv'] == '72%'
                    and inp_res['afterDn']['val'] == '72'
                    and len(sets_now) >= 1
                    and sets_now[-1]['uid'] == 'dac-gryphon'
                    and abs(sets_now[-1]['v'] - 0.72) < 0.01,
                    'slider input and wheel +/-2% keep .mxvS and .dacv outputs in sync and send to audiolabDesktop.dac.set',
                    {'inp_res': inp_res, 'lastSet': sets_now[-1] if sets_now else None},
                )

                # External DAC change picked up by 200 ms poll -> dacPaint() -> mxvSync()
                R1(
                    """if (document.activeElement && document.activeElement.blur) document.activeElement.blur();
                       window.__dacMock.devices[0].volume = 0.61;"""
                )
                pg1.wait_for_function(
                    "()=>{const o=document.querySelector('#mixWin .dacw .mxvS output');return !!o&&o.textContent==='61%'}",
                    timeout=5000,
                )
                m_poll = drawer_metrics(R1)
                ok(
                    m_poll['stubText'] == '61%'
                    and m_poll['dvOut'] == '61%'
                    and m_poll['inpVal'] == '61',
                    'external DAC volume change updates both .mxvS stub and .dacv drawer via 200 ms poll',
                    {'stub': m_poll['stubText'], 'dvOut': m_poll['dvOut'], 'inpVal': m_poll['inpVal']},
                )

                # Always visible under narrow 2-track width and forced .mxb2
                R1(
                    """(() => {
                      S.tracks = S.tracks.slice(0, 2);
                      if (typeof render === 'function') render();
                      renderMixer();
                      delete UI.mxCapW;
                      MXR.bk = '';
                      mxAutoW();
                    })()"""
                )
                pg1.evaluate(WAIT_FRAME)
                R1("document.getElementById('mixWin').classList.add('mxb2');")
                m_mxb2 = drawer_metrics(R1)
                ok(
                    m_mxb2['mxb2']
                    and m_mxb2['dacwDisplay'] == 'flex'
                    and m_mxb2['stubRect'] is not None
                    and m_mxb2['stubRect']['w'] >= 51.5
                    and m_mxb2['stubRect']['h'] >= 26,
                    'speaker stub stays visible (display:flex) even at narrow 2-track width with #mixWin.mxb2 active',
                    {'mxb2': m_mxb2['mxb2'], 'dacwDisplay': m_mxb2['dacwDisplay'], 'stubRect': m_mxb2['stubRect']},
                )
                R1("document.getElementById('mixWin').classList.remove('mxb2');")

                # Fixed-volume USB device (hasVolume: false)
                R1(
                    """window.__dacMock.devices = [{ uid: 'dac-qutest', name: 'Chord Qutest', hasVolume: false, volume: 0, default: true }];
                       dacPick();"""
                )
                pg1.wait_for_function(
                    "()=>{const o=document.querySelector('#mixWin .dacw .mxvS output');return !!o&&o.textContent==='fixed'}",
                    timeout=5000,
                )
                m_fix = drawer_metrics(R1)
                ok(
                    m_fix['stubText'] == 'fixed'
                    and m_fix['stubOff']
                    and m_fix['stubTitle'] == 'Output volume: Chord Qutest has a fixed level over USB'
                    and m_fix['dvOff']
                    and m_fix['dvOut'] == 'fixed'
                    and m_fix['inpDis'] is True
                    and m_fix['dvSmall'] == 'Chord Qutest',
                    'fixed-volume USB device shows "fixed", adds .off to .mxvS/.dacv, disables slider and sets USB-fixed title',
                    {k: m_fix[k] for k in ('stubText', 'stubOff', 'stubTitle', 'dvOff', 'dvOut', 'inpDis', 'dvSmall')},
                )

                # No output device found
                R1("window.__dacMock.devices = []; dacPick();")
                pg1.wait_for_function(
                    "()=>{const sm=document.querySelector('#mixWin .dacw .dacv small');return !!sm&&sm.textContent==='No device'}",
                    timeout=5000,
                )
                m_none = drawer_metrics(R1)
                ok(
                    m_none['stubText'] == 'fixed'
                    and m_none['stubOff']
                    and m_none['stubTitle'] == 'Output volume: no output device found'
                    and m_none['dvOff']
                    and m_none['inpDis'] is True
                    and m_none['dvSmall'] == 'No device',
                    'missing output device shows "fixed", "No device", disabled slider and no-device title',
                    {k: m_none[k] for k in ('stubText', 'stubOff', 'stubTitle', 'dvOff', 'inpDis', 'dvSmall')},
                )

                # Restore Gryphon & check Lightest mode (body.fxmin -> transition: none)
                R1(
                    """window.__dacMock.devices = [{ uid: 'dac-gryphon', name: 'iFi Gryphon', hasVolume: true, volume: 0.44, default: true }];
                       dacPick();
                       document.body.classList.add('fxmin');"""
                )
                pg1.wait_for_function(
                    "()=>{const o=document.querySelector('#mixWin .dacw .mxvS output');return !!o&&o.textContent==='44%'}",
                    timeout=5000,
                )
                m_min = drawer_metrics(R1)
                ok(
                    m_min['stubText'] == '44%'
                    and not m_min['stubOff']
                    and (m_min['dvTransProp'] == 'none' or m_min['dvTransDur'] == '0s'),
                    'restoring a volume-capable device clears .off, and body.fxmin disables .dacv slide transition',
                    {'stub': m_min['stubText'], 'stubOff': m_min['stubOff'], 'transProp': m_min['dvTransProp'], 'transDur': m_min['dvTransDur']},
                )
                R1("document.body.classList.remove('fxmin');")

                ok(len(logs1) == 0, 'zero console/page errors in Run 1 (default desktop MXV)', logs1[:5])
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: 48 px proximity hover strip (::after) with UI.wceX = false
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(
                b,
                root,
                [make_desktop_dac_init(VER), make_ui_init('mxv2', {'wceX': False})],
            )
            try:
                pg2.mouse.move(10, 10)
                R2("openMixer()")
                pg2.evaluate(WAIT_FRAME)
                pg2.wait_for_function(
                    "()=>{const o=document.querySelector('#mixWin .dacw .mxvS output');return !!o&&o.textContent==='44%'}",
                    timeout=10000,
                )
                pg2.wait_for_timeout(420)
                after_info = J(
                    R2,
                    """(() => {
                      const w = document.getElementById('mixWin');
                      const hd = w && w.querySelector(':scope > .fwh');
                      const af = hd ? getComputedStyle(hd, '::after') : null;
                      const hr = hd ? hd.getBoundingClientRect() : null;
                      return {
                        wceOn: !!(w && w.classList.contains('wceOn')),
                        display: af ? af.display : '',
                        width: af ? af.width : '',
                        pos: af ? af.position : '',
                        hr: hr ? { x: hr.left, y: hr.top, w: hr.width, h: hr.height } : null
                      };
                    })()""",
                )
                ok(
                    not after_info['wceOn']
                    and after_info['display'] != 'none'
                    and after_info['width'] == '48px'
                    and after_info['pos'] == 'absolute'
                    and after_info['hr'] is not None
                    and after_info['hr']['x'] > 60,
                    'without .wceOn, #mixWin>.fwh::after renders a 48px hover proximity strip left of the tab',
                    after_info,
                )

                # Move mouse 20 px to the left of .fwh (inside the 48 px ::after strip)
                hr = after_info['hr']
                pg2.mouse.move(hr['x'] - 20, hr['y'] + hr['h'] / 2)
                pg2.wait_for_timeout(420)
                m_prox = drawer_metrics(R2)
                pg2.mouse.move(10, 10)
                pg2.wait_for_timeout(420)
                m_prox_out = drawer_metrics(R2)
                ok(
                    m_prox['dvOp'] > 0.95
                    and m_prox['dvPe'] == 'auto'
                    and m_prox['dvTf'] == 'none'
                    and m_prox_out['dvOp'] < 0.05
                    and m_prox_out['dvPe'] == 'none',
                    'hovering 20px left of #mixWin>.fwh (inside the 48px proximity strip) reveals .dacv and leaving hides it',
                    {'proxOp': m_prox['dvOp'], 'proxPe': m_prox['dvPe'], 'outOp': m_prox_out['dvOp']},
                )
                ok(len(logs2) == 0, 'zero console/page errors in Run 2 (proximity strip)', logs2[:5])
            finally:
                ctx2.close()

            # ================================================================
            # RUN 3: Kill switch (UI.mxvX = false, DAC.ok === true)
            # ================================================================
            ctx3, pg3, R3, logs3 = open_ctx(
                b,
                root,
                [make_desktop_dac_init(VER), make_ui_init('mxv3', {'mxvX': False})],
            )
            try:
                pg3.mouse.move(10, 10)
                R3("openMixer()")
                pg3.evaluate(WAIT_FRAME)
                pg3.wait_for_function(
                    "()=>{const o=document.querySelector('#mixWin .dacw .dacv output');return !!o&&o.textContent==='44%'}",
                    timeout=10000,
                )
                m_off = drawer_metrics(R3)
                R3("document.getElementById('mixWin').classList.add('mxb2');")
                pg3.evaluate(WAIT_FRAME)
                mxb2_disp = R3("getComputedStyle(document.querySelector('#mixWin>.fwh .dacw')).display")
                ok(
                    m_off['mxvOff']
                    and not m_off['hasStyle']
                    and m_off['dacwCount'] == 1
                    and m_off['dacvCount'] == 1
                    and m_off['stubCount'] == 0
                    and m_off['dvPos'] == 'static'
                    and m_off['dvOp'] > 0.95
                    and m_off['dvPe'] == 'auto'
                    and m_off['dvOut'] == '44%'
                    and mxb2_disp == 'none',
                    'kill switch UI.mxvX=false adds body.mxvOff, skips #mxvCss/.mxvS, keeps in-flow .dacv and restores mxb2 hide',
                    {
                        'mxvOff': m_off['mxvOff'],
                        'hasStyle': m_off['hasStyle'],
                        'stubCount': m_off['stubCount'],
                        'dvPos': m_off['dvPos'],
                        'dvOp': m_off['dvOp'],
                        'mxb2_disp': mxb2_disp,
                    },
                )
                ok(len(logs3) == 0, 'zero console/page errors in Run 3 (UI.mxvX=false kill switch)', logs3[:5])
            finally:
                ctx3.close()

            # ================================================================
            # RUN 4: Web mode (no audiolabDesktop.dac -> DAC.ok === false)
            # ================================================================
            ctx4, pg4, R4, logs4 = open_ctx(
                b,
                root,
                [make_ui_init('mxv4')],
            )
            try:
                R4("openMixer()")
                pg4.evaluate(WAIT_FRAME)
                m_web = drawer_metrics(R4)
                dac_ok_web = R4("DAC.ok")
                ok(
                    dac_ok_web is False
                    and not m_web['hasStyle']
                    and m_web['dacwCount'] == 0
                    and m_web['dacvCount'] == 0
                    and m_web['stubCount'] == 0,
                    'web mode (DAC.ok===false) leaves Mixer tab untouched with no .dacw, .mxvS or #mxvCss',
                    {'dacOk': dac_ok_web, 'hasStyle': m_web['hasStyle'], 'dacwCount': m_web['dacwCount'], 'stubCount': m_web['stubCount']},
                )
                ok(len(logs4) == 0, 'zero console/page errors in Run 4 (web mode)', logs4[:5])
            finally:
                ctx4.close()
        finally:
            b.close()

    print(f"\nSummary: {N[0] - len(FAIL)}/{N[0]} passed" + (f" ({len(FAIL)} failed)" if FAIL else ""), flush=True)
    if FAIL:
        sys.exit(1)


if __name__ == '__main__':
    main()
