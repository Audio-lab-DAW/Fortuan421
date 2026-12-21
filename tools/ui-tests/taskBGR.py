#!/usr/bin/env python3
# for: task GEM-94
# target: task BGR (13-14 Dec 2026: background rules — behind 30 fps even steps, minimised no frames, no freeze while playing or with a controller, no App Nap while away)
"""Task BGR (Background rules):
   - Run 1 — Default mode (UI.bgr=true, UI.bgrCtl=true, UI.aoFreeze=true, UI.aoVisuals=false):
     * 1. API & initial state:
       - window.BGR_HOOKS exposes frames, play, st, behind, visible, ctl, info.
       - bgrOn()===true, bgrVisible()===true, bgrBehind()===false, BGR.on===false.
       - BGR_HOOKS.info() reports fg=true, lv=0, behind=false, gate=false, aolv=0.
     * 2. bgrVisible() edge matrix:
       - visibilityState==='hidden', AOS.gone=true, host.visible===false, host.minimized===true
         each return false; visible+unminimised (both with desktop host and web host=null) returns true.
     * 3. In front -> Behind another window (unfocused, still visible, stopped, UI.fpsCap=0):
       - BGR.on===true, bgrBehind()===true, AOS.lv===1, AO.gate===false, AO.lv===0, html.aobg set,
         BGR.n.behind increments, BGR.since>0.
       - pr3DynOn()===true even when UI.fpsCap===0 ("as fast as the screen").
       - aoSound(true) and aoPump(true) stay suppressed (AOS.snd===0, AOS.pump===0) while BGR.on===true.
       - Desktop host activity.set receives {playing:true, frozen:false, level:1} (no App Nap).
       - Page frames continue advancing (BGR_HOOKS.frames() increases; never 0 behind).
       - Past AOG.grace while idle behind: stays lv=1, BGR.on=true, AO.gate=false, AOS.susp=false.
     * 4. Deterministic 30 fps even-step pr3DynGate cadence (60 / 120 / 240 Hz) + PFZ behind integration:
       - Raw BGR pr3DynGate (UI.pfzBg=false, UI.omtBg=false) at 60 Hz (k=2), 120 Hz (k=4), 240 Hz (k=8)
         returns exact even-step patterns and caches repeated calls at the same timestamp (BGR.t===now).
       - Default PFZ behind gate (UI.pfzX=true, UI.pfzBg=true, zero cost) holds PFZ.bg.n===2 at 60 Hz.
     * 5. Behind -> Minimised while PLAYING:
       - BGR_HOOKS.play(true, true) starts looped playback (S.loop=true, loopRange 0..16).
       - Minimising clears BGR.on===false, sets AOS.lv===1, AO.gate===true, AO.lv===1, keeps html.aobg,
         activates the 30 Hz background sound timer (AOS.snd!==0), stops page frames (0 frames while gated),
         and keeps non-visual repeating timers ticking.
       - Direct aoLevel(2) guard (#16) while playing clamps to lv=1, keeps AOS.susp===false, and
         increments BGR.n.guard.
       - Desktop host activity.set keeps playing=true, frozen=false, level=1.
     * 6. Minimised, STOPPED, with a Controller connected (BMK_HOOKS.sim(true) simulated Push 1):
       - bgrCtlDev() returns the simulated Push; ifgSurfDev() still returns it when CTL.ifgT and AOS.bgT
         are backdated 10 minutes past the old 5-minute IFG 3 limit.
       - Past AOG.grace while minimised & stopped: stays AOS.lv===1, AOS.susp===false (no freeze ever),
         direct aoLevel(2) guard increments BGR.n.guard.
       - ctlOff (UI.ctlOff[d.name]=1 and UI.ctlStop=true) hides the controller from bgrCtlDev().
       - ctlScan() preserves bmkSimPush in CTL.devs.
       - Simulated Push pad presses (BMK_HOOKS.pad) produce echoed responses (BMK_HOOKS.pushRes()) in
         minimised, behind, and front states.
     * 7. Minimised, STOPPED, NO controller -> clean freeze (lv=2) + App Nap allowed:
       - Detaching Push (BMK_HOOKS.sim(false)) lets aoEval freeze to AOS.lv===2, AO.lv===2, AO.gate===true,
         AOS.susp===true, BGR.on===false, AOS.why==='frozen'.
       - Desktop host activity.set receives {playing:false, frozen:true, level:2}.
     * 8. Frozen (lv=2) -> Un-minimised BEHIND -> Back in FRONT:
       - Un-minimising unfocused wakes from freeze (AOS.n.wake++, AOS.susp===false, AO.lv===0,
         AO.gate===false, AO.ivOn() restores intervals, AO.flush() runs held timeout, BGR.on===true,
         AOS.lv===1, html.aobg kept, frames resume).
       - Returning to front clears BGR.on===false, AOS.fg===true, AOS.lv===0, AO.gate===false,
         removes html.aobg, restores pr3DynOn() to UI.fpsCap===-1, and notifies host {playing:false, frozen:false, level:0}.
     * Zero console/page errors.
   - Run 2 — Off-switches (UI.bgr=false legacy AO rules & UI.bgrCtl=false 5-minute ifgSurfDev limit):
     * With UI.bgr=false: bgrOn()===false, bgrBehind()===false; blurring while visible uses legacy AO rules
       (BGR.on===false, AO.gate===true, 0 frames, pr3DynOn() unchanged, idle host playing=false, freezes to lv=2).
     * With UI.bgr=true and UI.bgrCtl=false: ifgSurfDev() enforces the 5-minute IFG 3 limit (returns null
       after 10 minutes while bgrCtlDev() still sees the Push).
     * Zero console/page errors.
   python3 tools/ui-tests/taskBGR.py [index.html] [out dir]"""
import sys, os, json, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'window.BGR_HOOKS=' not in SRC
    or 'function bgrBehind(' not in SRC
    or 'function bgrVisible(' not in SRC
    or 'function bgrCtlDev(' not in SRC
    or 'task BGR' not in SRC
):
    print('task BGR is not in this index.html yet: nothing to test')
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


def make_init(flag_key, extra_ui=None):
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
        "aoFreeze": True,
        "aoVisuals": False,
        "keepAwake": False,
        "bgr": True,
        "bgrCtl": True,
        "fpsCap": 0,
        "pr3DynInit": 1,
    }
    if extra_ui:
        ui.update(extra_ui)
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        "}"
        "const L=new Set();"
        "let st={focused:true,visible:true,minimized:false},vis='visible';"
        "Object.defineProperty(Document.prototype,'visibilityState',{configurable:true,get(){return vis}});"
        "Object.defineProperty(Document.prototype,'hidden',{configurable:true,get(){return vis!=='visible'}});"
        "Document.prototype.hasFocus=function(){return !!st.focused&&vis==='visible'};"
        "window.__host={"
        "  get st(){return {...st}},"
        "  get vis(){return vis},"
        "  sent:[],"
        "  clearSent(){this.sent.length=0},"
        "  set(s,v){"
        "    if(typeof v==='string')vis=v;"
        "    st={...st,...s};"
        "    for(const f of L)try{f({...st})}catch(e){}"
        "  }"
        "};"
        "window.__go=function(kind){"
        "  if(kind==='front'){"
        "    window.__host.set({focused:true,visible:true,minimized:false},'visible');"
        "    document.dispatchEvent(new Event('visibilitychange'));"
        "    window.dispatchEvent(new Event('pageshow'));"
        "    window.dispatchEvent(new Event('focus'));"
        "  }else if(kind==='behind'){"
        "    window.__host.set({focused:false,visible:true,minimized:false},'visible');"
        "    window.dispatchEvent(new Event('blur'));"
        "    document.documentElement.dispatchEvent(new MouseEvent('mouseleave'));"
        "  }else if(kind==='min'){"
        "    window.__host.set({focused:false,visible:false,minimized:true},'hidden');"
        "    window.dispatchEvent(new Event('blur'));"
        "    document.dispatchEvent(new Event('visibilitychange'));"
        "  }"
        "};"
        "window.audiolabDesktop={"
        "  activity:{"
        "    on(f){L.add(f);return()=>L.delete(f)},"
        "    get:()=>Promise.resolve({...st}),"
        "    set(s){window.__host.sent.push({...s})}"
        "  },"
        "  bmk:{win:async(a)=>{return{ok:true,...st,full:false,ms:5}}}"
        "};"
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


def boot(p, flag_key, extra_ui=None):
    root = os.path.dirname(os.path.abspath(F))
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    ctx.add_init_script(make_init(flag_key, extra_ui))
    pg = ctx.new_page()
    errs = []
    pg.on('pageerror', lambda e: errs.append('pageerror: ' + str(e)[:300]))
    pg.on(
        'console',
        lambda m: errs.append('console: ' + m.text[:300])
        if m.type == 'error' and '404' not in m.text and 'fetching the script' not in m.text
        else None,
    )
    attach_routes(pg, root)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=90000)
    pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version&&window.BGR_HOOKS&&window.BMK_HOOKS', timeout=90000)
    pg.evaluate(WAIT_FRAMES)
    R = lambda c: pg.evaluate("c=>window.AudioLab.run(c)", c)
    # Fast deterministic AO timings & ensure no track is armed/monitored and audio ctx is ready
    R(
        "(()=>{"
        "const c=document.getElementById('liteNote');if(c)c.remove();"
        "AOG.boot=0;AOG.db=30;AOG.grace=200;AOG.ring=200;AOG.midi=400;"
        "UI.aoFreeze=true;UI.aoVisuals=false;UI.keepAwake=false;UI.fpsCap=0;"
        "for(const t of S.tracks){t.arm=false;t.rec=false;t.mon=false}"
        "try{ensureCtx()}catch(e){}"
        "aoEval('init');"
        "return 1})()"
    )
    pg.wait_for_timeout(120)
    return b, pg, errs, R


def wait_cond(pg, R, expr, timeout_s=5.0, step_ms=40):
    t0 = time.time()
    while time.time() - t0 < timeout_s:
        if R("!!(" + expr + ")"):
            return True
        pg.wait_for_timeout(step_ms)
    return False


with sync_playwright() as p:
    # =========================================================================
    # RUN 1 — Default BGR on (UI.bgr=true, UI.bgrCtl=true)
    # =========================================================================
    b, pg, errs, R = boot(p, 'bgr_run1')
    try:
        # 1. API surface & initial front state
        api = J(
            R,
            "(()=>({"
            "hooks:Object.keys(window.BGR_HOOKS).sort(),"
            "bgrOn:bgrOn(),vis:bgrVisible(),beh:bgrBehind(),on:BGR.on,"
            "info:BGR_HOOKS.info(),fpsCap:UI.fpsCap,dynOn:pr3DynOn(),"
            "hasHa:!!(AOS.ha&&AOS.ha.set)"
            "}))()",
        )
        ok(
            api['hooks'] == ['behind', 'ctl', 'frames', 'info', 'play', 'st', 'visible'],
            'Run 1: BGR_HOOKS exposes exact API surface',
            api['hooks'],
        )
        ok(
            api['bgrOn'] and api['vis'] and not api['beh'] and not api['on'] and api['hasHa'],
            'Run 1: initial front state has bgrOn=true, visible=true, behind=false, BGR.on=false, desktop activity bound',
            api,
        )
        inf = api['info']
        ok(
            inf['fg'] is True and inf['lv'] == 0 and inf['behind'] is False and inf['gate'] is False and inf['aolv'] == 0,
            'Run 1: BGR_HOOKS.info() reports clean front state',
            inf,
        )
        ok(
            api['fpsCap'] == 0 and api['dynOn'] is False,
            'Run 1: pr3DynOn() is false in front when UI.fpsCap=0',
            api,
        )

        # 2. bgrVisible() edge matrix
        vm = J(
            R,
            "(()=>{"
            "const h0=AOS.host,g0=AOS.gone,v0=window.__host.vis,s0=window.__host.st;"
            "const out={};"
            "window.__host.set({focused:false,visible:true,minimized:false},'visible');AOS.gone=false;out.visHost=bgrVisible();"
            "AOS.host=null;out.visWeb=bgrVisible();"
            "window.__host.set({focused:false,visible:true,minimized:false},'hidden');AOS.host={focused:false,visible:true,minimized:false};out.docHidden=bgrVisible();"
            "window.__host.set({focused:false,visible:true,minimized:false},'visible');AOS.gone=true;out.gone=bgrVisible();"
            "AOS.gone=false;AOS.host={focused:false,visible:false,minimized:false};out.hostHidden=bgrVisible();"
            "AOS.host={focused:false,visible:true,minimized:true};out.hostMin=bgrVisible();"
            "AOS.host=h0;AOS.gone=g0;window.__host.set(s0,v0);aoEval('restore');"
            "return out})()",
        )
        ok(
            vm == {
                'visHost': True,
                'visWeb': True,
                'docHidden': False,
                'gone': False,
                'hostHidden': False,
                'hostMin': False,
            },
            'Run 1: bgrVisible() matches all visibility / gone / host combinations',
            vm,
        )

        # 3. Front -> Behind another window (stopped, UI.fpsCap=0)
        pg.evaluate("()=>{window.__host.clearSent();window.__go('behind')}")
        ok(wait_cond(pg, R, "!AOS.fg&&BGR.on"), 'Run 1: behind transition activates BGR.on after debounce')
        beh_st = J(
            R,
            "(()=>({"
            "info:BGR_HOOKS.info(),"
            "behFn:bgrBehind(),"
            "aobg:document.documentElement.classList.contains('aobg'),"
            "nBehind:BGR.n.behind,"
            "since:BGR.since,"
            "dynOn:pr3DynOn(),"
            "sndBefore:AOS.snd,"
            "pumpBefore:AOS.pump,"
            "sent:window.__host.sent"
            "}))()",
        )
        ok(
            beh_st['info']['behind'] is True
            and beh_st['behFn'] is True
            and beh_st['info']['lv'] == 1
            and beh_st['info']['gate'] is False
            and beh_st['info']['aolv'] == 0
            and beh_st['aobg'] is True
            and beh_st['nBehind'] >= 1
            and beh_st['since'] > 0,
            'Run 1: behind keeps AO.gate=false, AO.lv=0, AOS.lv=1, html.aobg set, and tracks BGR.n.behind/since',
            beh_st,
        )
        ok(
            beh_st['dynOn'] is True,
            'Run 1: pr3DynOn() turns true behind even when UI.fpsCap=0',
            beh_st['dynOn'],
        )
        # Verify aoSound(true) and aoPump(true) are suppressed while BGR.on is true
        sup = J(
            R,
            "(()=>{aoSound(true);aoPump(true);return{snd:AOS.snd,pump:AOS.pump}})()",
        )
        ok(
            sup['snd'] == 0 and sup['pump'] == 0,
            'Run 1: aoSound(true) and aoPump(true) stay suppressed while BGR.on=true',
            sup,
        )
        ok(
            any(s.get('playing') is True and s.get('frozen') is False and s.get('level') == 1 for s in beh_st['sent']),
            'Run 1: desktop host told keep-awake {playing:true, frozen:false, level:1} while behind',
            beh_st['sent'],
        )
        # Verify page frames KEEP advancing while behind (unlike old task AO)
        fr0 = R("BGR_HOOKS.frames()")
        pg.wait_for_timeout(600)
        fr1 = R("BGR_HOOKS.frames()")
        ok(
            fr1 > fr0,
            f'Run 1: behind keeps drawing page frames ({fr1 - fr0} frames in 600 ms)',
            {'fr0': fr0, 'fr1': fr1},
        )
        # Verify staying idle behind past AOG.grace never freezes
        idle_beh = J(
            R,
            "(()=>{"
            "AOS.bgT=performance.now()-60000;AOS.busyT=-1e9;AOS.midiT=-1e9;AOS.wk=-1e9;"
            "aoEval('beat');"
            "return{lv:AOS.lv,on:BGR.on,gate:AO.gate,susp:AOS.susp}"
            "})()",
        )
        ok(
            idle_beh == {'lv': 1, 'on': True, 'gate': False, 'susp': False},
            'Run 1: idle behind past grace never freezes or shuts AO.gate',
            idle_beh,
        )

        # 4. Deterministic 30 fps even-step pr3DynGate cadence (60 / 120 / 240 Hz) + PFZ behind integration
        cad = J(
            R,
            "(()=>{"
            "const f0=FPS.real,h0=FPS.hz,p0=UI.pfzBg,o0=UI.omtBg;"
            "const runRaw=(hz,n)=>{"
            "  FPS.real=hz;FPS.hz=hz;BGR.base=0;BGR.t=-1;BGR.v=true;"
            "  const vs=1000/hz,a=[];"
            "  for(let i=0;i<n;i++)a.push(pr3DynGate(1000+i*vs));"
            "  return a;"
            "};"
            "UI.pfzBg=false;UI.omtBg=false;"
            "const r60=runRaw(60,8),sameT=pr3DynGate(1000+7*(1000/60)),r120=runRaw(120,12),r240=runRaw(240,16);"
            "UI.pfzBg=true;UI.omtBg=true;"
            "let pfz60=null,pfzN=null;"
            "if(typeof PFZ==='object'&&PFZ&&PFZ.bg){"
            "  FPS.real=60;FPS.hz=60;const c0=window.MTC&&MTC.cap?MTC.cap.c:0;"
            "  if(window.MTC&&MTC.cap)MTC.cap.c=0;"
            "  PFZ.bg.t=-1;PFZ.bg.la=0;PFZ.bg.n=0;PFZ.bg.up=0;PFZ.bg.dnT=0;"
            "  pfz60=[];for(let i=0;i<8;i++)pfz60.push(pr3DynGate(2000+i*(1000/60)));"
            "  pfzN=PFZ.bg.n;"
            "  if(window.MTC&&MTC.cap)MTC.cap.c=c0;"
            "}"
            "FPS.real=f0;FPS.hz=h0;UI.pfzBg=p0;UI.omtBg=o0;"
            "return{r60,sameT,r120,r240,pfz60,pfzN}"
            "})()",
        )
        ok(
            cad['r60'] == [True, False, True, False, True, False, True, False] and cad['sameT'] is False,
            'Run 1: raw BGR pr3DynGate at 60 Hz steps every 2nd refresh and caches same timestamp',
            {'r60': cad['r60'], 'sameT': cad['sameT']},
        )
        ok(
            cad['r120'] == [i % 4 == 0 for i in range(12)]
            and cad['r240'] == [i % 8 == 0 for i in range(16)],
            'Run 1: raw BGR pr3DynGate steps every 4th refresh at 120 Hz and every 8th at 240 Hz',
            {'r120': cad['r120'], 'r240': cad['r240']},
        )
        if cad['pfz60'] is not None:
            ok(
                cad['pfzN'] == 2 and cad['pfz60'] == [True, False, True, False, True, False, True, False],
                'Run 1: PFZ behind gate holds n=2 (30 fps even step) at 60 Hz with low frame cost',
                {'pfzN': cad['pfzN'], 'pfz60': cad['pfz60']},
            )

        # 5. Behind -> Minimised while PLAYING
        pl = J(
            R,
            "(()=>{"
            "const p=BGR_HOOKS.play(true,true);"
            "window.__bgrTk=0;"
            "if(window.__bgrIv)clearInterval(window.__bgrIv);"
            "window.__bgrIv=setInterval(()=>{window.__bgrTk++},50);"
            "return{p,loop:!!S.loop,lr:S.loopRange}"
            "})()",
        )
        ok(
            pl['p'] is True and pl['loop'] is True and pl['lr'] == {'a': 0, 'b': 16},
            'Run 1: BGR_HOOKS.play(true, true) starts looped playback (0..16)',
            pl,
        )
        pg.evaluate("()=>{window.__host.clearSent();window.__go('min')}")
        ok(
            wait_cond(pg, R, "!BGR.on&&AO.gate&&AOS.lv===1"),
            'Run 1: minimising while playing clears BGR.on and shuts AO.gate at lv=1',
        )
        # Wait 150 ms so any single in-flight pcuFire drains into AO.q, then measure frames & timer ticks
        pg.wait_for_timeout(150)
        m0 = J(R, "({fr:BGR_HOOKS.frames(),tk:window.__bgrTk,snd:AOS.snd,info:BGR_HOOKS.info(),aobg:document.documentElement.classList.contains('aobg')})")
        pg.wait_for_timeout(600)
        m1 = J(R, "({fr:BGR_HOOKS.frames(),tk:window.__bgrTk,sent:window.__host.sent})")
        ok(
            m0['info']['playing'] is True
            and m0['info']['behind'] is False
            and m0['info']['gate'] is True
            and m0['info']['lv'] == 1
            and m0['info']['aolv'] == 1
            and m0['aobg'] is True
            and m0['snd'] != 0,
            'Run 1: minimised while playing shuts gate, sets aolv=1, keeps html.aobg, and starts 30 Hz aoSound timer',
            m0,
        )
        ok(
            m1['fr'] == m0['fr'] and (m1['tk'] - m0['tk']) >= 4,
            f"Run 1: minimised while playing draws 0 page frames ({m1['fr']-m0['fr']}) while timers keep ticking ({m1['tk']-m0['tk']} ticks in 600 ms)",
            {'dFr': m1['fr'] - m0['fr'], 'dTk': m1['tk'] - m0['tk']},
        )
        # Guard #16 while playing: direct aoLevel(2) is clamped to lv=1 and increments BGR.n.guard
        g_pl = J(
            R,
            "(()=>{const g0=BGR.n.guard;aoLevel(2);return{g0,g1:BGR.n.guard,lv:AOS.lv,susp:AOS.susp}})()",
        )
        ok(
            g_pl['g1'] == g_pl['g0'] + 1 and g_pl['lv'] == 1 and g_pl['susp'] is False,
            'Run 1: aoLevel(2) while playing clamps to lv=1 and increments BGR.n.guard (#16)',
            g_pl,
        )
        R("(()=>{if(window.__bgrIv){clearInterval(window.__bgrIv);window.__bgrIv=0}return 1})()")

        # 6. Minimised, STOPPED, with a Controller connected (simulated Push 1)
        ctl_res = J(
            R,
            "(()=>{"
            "const p=BGR_HOOKS.play(false);"
            "const d=BMK_HOOKS.sim(true);"
            "const c1=bgrCtlDev();"
            "const old=performance.now()-600000;"
            "CTL.ifgT=old;AOS.bgT=old;AOS.busyT=old;AOS.midiT=old;AOS.wk=old;"
            "if(typeof LHIT!=='undefined')LHIT=-1e9;"
            "const surf=ifgSurfDev();"
            "aoEval('beat');"
            "const lvAfter=AOS.lv,suspAfter=AOS.susp,gateAfter=AO.gate;"
            "const g0=BGR.n.guard;aoLevel(2);const g1=BGR.n.guard,lvGuard=AOS.lv;"
            "UI.ctlOff=UI.ctlOff||{};UI.ctlOff[d.name]=1;const offByName=bgrCtlDev();delete UI.ctlOff[d.name];"
            "const st0=UI.ctlStop;UI.ctlStop=true;const offByStop=bgrCtlDev();UI.ctlStop=st0;"
            "if(typeof ctlScan==='function')ctlScan(false);const keptAfterScan=CTL.devs.has('bmkSimPush');"
            "return{p,simOk:!!(d&&d.bmkSim),sameCtl:c1===d,sameSurf:surf===d,lvAfter,suspAfter,gateAfter,g0,g1,lvGuard,offByName:offByName===null,offByStop:offByStop===null,keptAfterScan}"
            "})()",
        )
        ok(
            ctl_res['p'] is False
            and ctl_res['simOk']
            and ctl_res['sameCtl']
            and ctl_res['sameSurf']
            and ctl_res['lvAfter'] == 1
            and ctl_res['suspAfter'] is False
            and ctl_res['gateAfter'] is True,
            'Run 1: minimised & stopped with Push 1 connected 10 min past IFG limit stays lv=1 (no freeze)',
            ctl_res,
        )
        ok(
            ctl_res['g1'] == ctl_res['g0'] + 1 and ctl_res['lvGuard'] == 1,
            'Run 1: aoLevel(2) with controller connected clamps to lv=1 and increments BGR.n.guard',
            ctl_res,
        )
        ok(
            ctl_res['offByName'] and ctl_res['offByStop'] and ctl_res['keptAfterScan'],
            'Run 1: bgrCtlDev() respects UI.ctlOff/UI.ctlStop and ctlScan preserves bmkSimPush',
            ctl_res,
        )
        # Simulated Push pad echoes in minimised, behind, and front states
        pad_out = pg.evaluate(
            """async()=>{
              const d=BMK_HOOKS.sim(true),P=BMK_HOOKS.pushRes,out={};
              const run=async k=>{
                const n0=P().length;
                for(let i=0;i<3;i++){
                  BMK_HOOKS.pad(d,36+i,k);
                  await new Promise(r=>setTimeout(r,150));
                }
                out[k]=P().slice(n0).map(x=>Math.round(x.ms*10)/10);
              };
              await run('min');
              window.__go('behind');
              await new Promise(r=>setTimeout(r,120));
              await run('behind');
              window.__go('front');
              await new Promise(r=>setTimeout(r,120));
              await run('front');
              return out;
            }"""
        )
        for st_name in ('min', 'behind', 'front'):
            vals = pad_out.get(st_name) or []
            ok(
                len(vals) >= 3,
                f'Run 1: simulated Push 1 answers pads immediately in {st_name} ({vals} ms)',
                pad_out,
            )

        # 7. Minimised, STOPPED, NO controller -> clean freeze (lv=2) + App Nap allowed
        R("(()=>{BMK_HOOKS.sim(false);return 1})()")
        pg.evaluate("()=>{window.__host.clearSent();window.__go('min')}")
        ok(wait_cond(pg, R, "!AOS.fg&&AO.gate"), 'Run 1: re-minimised without controller shuts AO.gate')
        R(
            "(()=>{"
            "const old=performance.now()-600000;"
            "AOS.bgT=old;AOS.busyT=old;AOS.midiT=old;AOS.wk=old;"
            "if(typeof LHIT!=='undefined')LHIT=-1e9;"
            "aoEval('beat');"
            "return 1})()"
        )
        pg.wait_for_timeout(120)
        frz = J(
            R,
            "(()=>({"
            "ctl:bgrCtlDev(),"
            "info:BGR_HOOKS.info(),"
            "susp:AOS.susp,"
            "ivOff:[...AO.iv.values()].filter(r=>r.off).length,"
            "ivTot:AO.iv.size,"
            "sent:window.__host.sent"
            "}))()",
        )
        ok(
            frz['ctl'] is None
            and frz['info']['lv'] == 2
            and frz['info']['aolv'] == 2
            and frz['info']['gate'] is True
            and frz['info']['behind'] is False
            and frz['info']['why'] == 'frozen'
            and frz['susp'] is True
            and frz['ivTot'] > 0
            and frz['ivOff'] == frz['ivTot'],
            'Run 1: minimised & stopped without controller freezes to lv=2, suspends audio, and pauses all intervals',
            frz,
        )
        ok(
            any(s.get('playing') is False and s.get('frozen') is True and s.get('level') == 2 for s in frz['sent']),
            'Run 1: desktop host told {playing:false, frozen:true, level:2} when genuinely frozen',
            frz['sent'],
        )

        # 8. Frozen (lv=2) -> Un-minimised BEHIND -> Back in FRONT
        wake0 = J(
            R,
            "(()=>{"
            "window.__bgrHeld=0;"
            "AO.held.set('bgr_sentinel',[()=>{window.__bgrHeld++},[]]);"
            "return{wake:AOS.n.wake}"
            "})()",
        )
        pg.evaluate("()=>{window.__host.clearSent();window.__go('behind')}")
        pg.wait_for_timeout(120)
        wf0 = R("BGR_HOOKS.frames()")
        pg.wait_for_timeout(450)
        wf1 = R("BGR_HOOKS.frames()")
        unmin = J(
            R,
            "(()=>({"
            "wake:AOS.n.wake,"
            "held:window.__bgrHeld,"
            "info:BGR_HOOKS.info(),"
            "susp:AOS.susp,"
            "ivOff:[...AO.iv.values()].filter(r=>r.off).length,"
            "aobg:document.documentElement.classList.contains('aobg'),"
            "sent:window.__host.sent"
            "}))()",
        )
        ok(
            unmin['wake'] == wake0['wake'] + 1
            and unmin['held'] == 1
            and unmin['info']['behind'] is True
            and unmin['info']['lv'] == 1
            and unmin['info']['aolv'] == 0
            and unmin['info']['gate'] is False
            and unmin['susp'] is False
            and unmin['ivOff'] == 0
            and unmin['aobg'] is True
            and wf1 > wf0,
            'Run 1: frozen -> un-minimised behind wakes audio, flushes held timeouts, restores intervals, opens gate, and resumes frames',
            {'unmin': unmin, 'dFr': wf1 - wf0},
        )
        # Back in front
        pg.evaluate("()=>{window.__host.clearSent();window.__go('front')}")
        pg.wait_for_timeout(120)
        front_st = J(
            R,
            "(()=>({"
            "info:BGR_HOOKS.info(),"
            "aobg:document.documentElement.classList.contains('aobg'),"
            "snd:AOS.snd,pump:AOS.pump,dynOn:pr3DynOn(),"
            "sent:window.__host.sent"
            "}))()",
        )
        ok(
            front_st['info']['fg'] is True
            and front_st['info']['lv'] == 0
            and front_st['info']['behind'] is False
            and front_st['info']['gate'] is False
            and front_st['aobg'] is False
            and front_st['snd'] == 0
            and front_st['pump'] == 0
            and front_st['dynOn'] is False,
            'Run 1: returning to front clears BGR.on, html.aobg, timers, and restores pr3DynOn()=false (fpsCap=0)',
            front_st,
        )
        ok(
            any(s.get('playing') is False and s.get('frozen') is False and s.get('level') == 0 for s in front_st['sent']),
            'Run 1: desktop host notified {playing:false, frozen:false, level:0} on return to front',
            front_st['sent'],
        )

        # 9. Zero console/page errors
        ok(not errs, 'Run 1: zero console/page errors', errs)
    finally:
        b.close()

    # =========================================================================
    # RUN 2 — Off-switches: UI.bgr=false (legacy AO rules) & UI.bgrCtl=false
    # =========================================================================
    b2, pg2, errs2, R2 = boot(p, 'bgr_run2', extra_ui={"bgr": False, "bgrCtl": True})
    try:
        r2_init = J(
            R2,
            "(()=>({bgrOn:bgrOn(),beh:bgrBehind(),on:BGR.on,dynOn:pr3DynOn()}))()",
        )
        ok(
            r2_init == {'bgrOn': False, 'beh': False, 'on': False, 'dynOn': False},
            'Run 2: UI.bgr=false turns off bgrOn() and bgrBehind()',
            r2_init,
        )
        # Go behind (visible, unfocused): legacy AO shuts AO.gate immediately and freezes after grace
        pg2.evaluate("()=>{window.__host.clearSent();window.__go('behind')}")
        ok(wait_cond(pg2, R2, "!AOS.fg&&AO.gate"), 'Run 2: UI.bgr=false blur shuts AO.gate immediately (legacy AO)')
        pg2.wait_for_timeout(150)
        lf0 = R2("BGR_HOOKS.frames()")
        pg2.wait_for_timeout(450)
        lf1 = R2("BGR_HOOKS.frames()")
        leg_lv1 = J(
            R2,
            "(()=>({info:BGR_HOOKS.info(),dynOn:pr3DynOn(),sent:window.__host.sent}))()",
        )
        ok(
            leg_lv1['info']['behind'] is False
            and leg_lv1['info']['gate'] is True
            and leg_lv1['dynOn'] is False
            and lf1 == lf0,
            'Run 2: UI.bgr=false keeps BGR.on=false, pr3DynOn()=false, and draws 0 frames behind',
            {'leg_lv1': leg_lv1, 'dFr': lf1 - lf0},
        )
        ok(
            any(s.get('playing') is False and s.get('level') == 1 for s in leg_lv1['sent']),
            'Run 2: UI.bgr=false aoHost sends playing=false at idle lv=1 without controller',
            leg_lv1['sent'],
        )
        # Past grace -> legacy AO freezes to lv=2 even while window is still visible behind
        R2(
            "(()=>{"
            "const old=performance.now()-600000;"
            "AOS.bgT=old;AOS.busyT=old;AOS.midiT=old;AOS.wk=old;"
            "if(typeof LHIT!=='undefined')LHIT=-1e9;"
            "aoEval('beat');"
            "return 1})()"
        )
        pg2.wait_for_timeout(120)
        leg_frz = J(R2, "({lv:AOS.lv,susp:AOS.susp,on:BGR.on,gate:AO.gate})")
        ok(
            leg_frz == {'lv': 2, 'susp': True, 'on': False, 'gate': True},
            'Run 2: UI.bgr=false freezes to lv=2 even while visible behind another window',
            leg_frz,
        )
        pg2.evaluate("()=>{window.__go('front')}")
        pg2.wait_for_timeout(120)

        # UI.bgrCtl=false restores the 5-minute IFG 3 limit in ifgSurfDev()
        ctl_lim = J(
            R2,
            "(()=>{"
            "UI.bgr=true;UI.bgrCtl=true;"
            "const d=BMK_HOOKS.sim(true);"
            "const lv0=AOS.lv,bg0=AOS.bgT,it0=CTL.ifgT;"
            "AOS.lv=1;const old=performance.now()-600000;AOS.bgT=old;CTL.ifgT=old;"
            "const withBgrCtl=ifgSurfDev()===d;"
            "UI.bgrCtl=false;"
            "const withoutBgrCtl=ifgSurfDev()===null;"
            "const ctlStill=bgrCtlDev()===d;"
            "AOS.lv=lv0;AOS.bgT=bg0;CTL.ifgT=it0;UI.bgrCtl=true;"
            "BMK_HOOKS.sim(false);"
            "return{withBgrCtl,withoutBgrCtl,ctlStill}"
            "})()",
        )
        ok(
            ctl_lim == {'withBgrCtl': True, 'withoutBgrCtl': True, 'ctlStill': True},
            'Run 2: UI.bgrCtl=false delegates ifgSurfDev() to IFG 3 5-minute limit (null after 10 min)',
            ctl_lim,
        )
        ok(not errs2, 'Run 2: zero console/page errors', errs2)
    finally:
        b2.close()

print(f'\nSummary: {N[0] - len(FAIL)}/{N[0]} passed')
sys.exit(1 if FAIL else 0)
