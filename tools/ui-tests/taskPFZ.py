#!/usr/bin/env python3
# for: task GEM-99
# target: task PFZ (20 Dec 2026: benchmark B1 on 1.761 — minimised = no page frames from incidental jobs via selective AO.pump, behind = held even-step pr3DynGate refresh cadence)
"""Task PFZ (Minimised = no page frames, Behind = held even refresh steps):
   - Run 1 — Default PFZ enabled (UI.pfzX=true, UI.pfzPump=true, UI.pfzBg=true, UI.bgr=true, UI.aoFreeze=true, UI.aoVisuals=false):
     * 1. API, hooks, initial state & PFZ_HOOKS.vis():
       - window.PFZ_HOOKS exposes st, n, on, pumped, vis; PFZ_HOOKS.st === PFZ; pr3DynGate.name === 'pr3DynGate'.
       - PFZ_HOOKS.on() / on('Pump') / on('Bg') all return true by default.
       - PFZ.fr is a Map, PFZ.vis is a RegExp matching all 14 draw-loop names and rejecting non-visual / anonymous names,
         PFZ.ovf === false, PFZ.inCb === 0.
       - PFZ_HOOKS.vis(re) swaps the pattern, ignores non-RegExp values, and restores cleanly.
       - PFZ_HOOKS.n() and PFZ_HOOKS.pumped() return defensive copies.
     * 2. pfzUserJob() vs incidental jobs (AOS.off / AOS.net):
       - Clean state: pfzUserJob() === false, aoJob() === false.
       - Incidental jobs only (AOS.off > 0 or AOS.net > 0): aoJob() === true while pfzUserJob() === false.
       - Real user jobs (EXFZ, FRZBUSY, RB.act, BUSYN, VAI.busy, aoHold/AOS.jobs): each makes pfzUserJob() === true.
     * 3. Part 1 — Deterministic AO.pump() filtering, PFZ.fr marking, cancelAnimationFrame, PFZ.inCb re-queue parking,
          cross-cancellation, real-job pumpAll, overflow safety valve, aoFront() reset & B.tm front cleanup:
       - External anonymous and named non-visual rAF callbacks are marked in PFZ.fr and run by AO.pump()
         (PFZ.n.pumpRun++, PFZ_HOOKS.pumped() records the name).
       - Re-queued rAF from inside a pumped callback runs with PFZ.inCb > 0, so it is NOT marked in PFZ.fr and is
         parked on the next AO.pump() (PFZ.n.pumpPark++).
       - External timer-restarted visual loops matching PFZ.vis (e.g. frame, lfMvTick) are marked in PFZ.fr yet parked
         by PFZ.vis.test(nm) (PFZ.n.pumpPark++, never run while gated).
       - cancelAnimationFrame(id) deletes id from both AO.q and PFZ.fr.
       - Cross-cancellation inside AO.pump() skips the cancelled entry (if(!AO.q.delete(id))continue).
       - Real user job (aoHold) triggers pumpAll (PFZ.n.pumpAll++, clears PFZ.fr, drains parked loops too).
       - Overflow valve (PFZ.fr.size > 4000) clears PFZ.fr, latches PFZ.ovf = true, and falls back to pumpAll until
         aoFront() clears PFZ.fr and resets PFZ.ovf = false.
       - Front-mode B.tm cleanup: external rAF in front adds to PFZ.fr and deletes its id once the frame runs.
     * 4. Part 1 — Live Minimised + Playing + Incidental Job (AOS.off = 1):
       - Playing looped project + AOS.off = 1 + minimised enters AOS.lv === 1, AO.gate === true, BGR.on === false,
         AOS.pump !== 0, AOS.snd !== 0.
       - Over ~900 ms: BGR_HOOKS.frames() increases by 0 (zero page frames), PFZ.n.pumpAll increases by 0,
         an external timer-scheduled await-rAF step completes via AO.pump() (PFZ.n.pumpRun++), a timer-restarted
         visual loop named 'frame' stays parked (PFZ.n.pumpPark++, never fires while gated), and non-visual
         setInterval timers keep ticking.
       - Returning to front calls aoFront(), clears PFZ.fr / PFZ.ovf, re-opens AO.gate, and resumes page frames.
     * 5. Part 2 — Behind held even-step pr3DynGate math, hysteresis & jitter comparison:
       - 60 Hz low cost (c = 10 ms): holds G.n === 2 (30 fps even steps [T,F,T,F,...]), caches repeated same-now call,
         updates PFZ.n.bgRun / bgSkip.
       - 240 Hz low cost (c = 10 ms): holds G.n === 8 (every 8th refresh = 30 fps).
       - Step-UP hysteresis (240 Hz): 2 elevated refreshes (c = 38 ms, need = 11) do NOT step (transient resets G.up = 0);
         3 consecutive elevated refreshes step G.n from 8 -> 11 (PFZ.n.bgStep++, G.up = 0, G.dnT = 0) and hold evenly.
       - Step-DOWN hysteresis & dnMax tracking (240 Hz): dropping from G.n = 11 to c = 10 ms (need = 8) holds G.n = 11
         for < 1000 ms, tracks a mid-window bump to c = 32 ms (need = 9) in G.dnMax, and steps to dnMax = 9 (not 8)
         at >= 1000 ms (PFZ.n.bgStep++). A spike >= G.n resets G.dnT = 0 so a fresh 1000 ms window is required.
       - High-cost ceiling clamp: huge c = 2500 ms at 60 Hz clamps need to 60 (1 fps floor).
       - Backward timestamp guard (now < G.la) allows a frame instead of stalling.
       - Jitter stability comparison (240 Hz, oscillating c = 30..46 ms over 20 s): UI.pfzBg=true produces far fewer
         interval step changes than UI.pfzBg=false (OMT per-frame cost tracking).
       - Leaving behind (BGR.on = false) resets PFZ.bg.la = 0 and PFZ.bg.n = 0 and delegates below PFZ.
     * Zero console/page errors.
   - Run 2 — Kill switches (UI.pfzPump=false, UI.pfzBg=false, and master UI.pfzX=false):
     * UI.pfzPump=false (with UI.pfzX=true, UI.pfzBg=true): PFZ_HOOKS.on('Pump')===false, on('Bg')===true;
       AO.pump() takes legacy pumpAll path even with no user job, draining parked visual loops.
     * UI.pfzBg=false (with UI.pfzX=true, UI.pfzPump=true): PFZ_HOOKS.on('Bg')===false, on('Pump')===true;
       pr3DynGate resets PFZ.bg.la=0/n=0, does not increment PFZ.n.bgRun/bgSkip/bgStep, and delegates below PFZ.
     * UI.pfzX=false (master switch): PFZ_HOOKS.on() / on('Pump') / on('Bg') all return false; both AO.pump() and
       pr3DynGate() bypass task PFZ.
     * Zero console/page errors.
   python3 tools/ui-tests/taskPFZ.py [index.html] [out dir]"""
import sys
import os
import json
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'const PFZ=' not in SRC
    or 'function pfzOn(' not in SRC
    or 'function pfzUserJob(' not in SRC
    or 'window.PFZ_HOOKS=' not in SRC
    or 'task PFZ (' not in SRC
):
    print('task PFZ is not in this index.html yet: nothing to test')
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
        "pfzX": True,
        "pfzPump": True,
        "pfzBg": True,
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
        "  }"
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
    pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version&&window.PFZ_HOOKS&&window.BGR_HOOKS', timeout=90000)
    pg.evaluate(WAIT_FRAMES)
    R = lambda c: pg.evaluate("c=>window.AudioLab.run(c)", c)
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
    # RUN 1 — Default PFZ on (UI.pfzX=true, UI.pfzPump=true, UI.pfzBg=true)
    # =========================================================================
    b, pg, errs, R = boot(p, 'pfz_run1')
    try:
        # 1. API, hooks, initial state & PFZ_HOOKS.vis()
        api = J(
            R,
            "(()=>{"
            "const H=window.PFZ_HOOKS;"
            "const visNames=['lfTk','pfbTick','lspPass','lspFadTick','lfMvTick','sseFrame',"
            "'vizFrame','frame','glfTick','gleFeed','uvPRun','pr3FrLoop','pr4Loop','mtrPv'];"
            "const origVis=H.vis();"
            "const allVisMatch=visNames.every(nm=>origVis.test(nm));"
            "const nonVisReject=['','myJobStep','renderDone','frameExtra','aframe'].every(nm=>!origVis.test(nm));"
            "const customRe=/^(customVisLoop)$/;"
            "const setOk=H.vis(customRe)===customRe&&PFZ.vis===customRe&&PFZ.vis.test('customVisLoop')&&!PFZ.vis.test('frame');"
            "const badIgnored=H.vis('not-a-regex')===customRe&&PFZ.vis===customRe;"
            "H.vis(origVis);"
            "const restored=PFZ.vis===origVis;"
            "const nCopy=H.n();nCopy.pumpRun=999999;"
            "const pCopy=H.pumped();pCopy.__mut=123;"
            "return{"
            "  hasHooks:!!H,"
            "  keys:H?Object.keys(H).sort():[],"
            "  sameSt:H.st===PFZ,"
            "  onAll:H.on(),onPump:H.on('Pump'),onBg:H.on('Bg'),"
            "  frIsMap:PFZ.fr instanceof Map,"
            "  visIsRe:PFZ.vis instanceof RegExp,"
            "  ovf:PFZ.ovf,inCb:PFZ.inCb,"
            "  gateName:pr3DynGate.name,"
            "  allVisMatch,nonVisReject,setOk,badIgnored,restored,"
            "  nDefensive:PFZ.n.pumpRun!==999999,"
            "  pDefensive:PFZ.pn.__mut===undefined"
            "}"
            "})()",
        )
        ok(
            api['hasHooks'] and api['keys'] == ['n', 'on', 'pumped', 'st', 'vis'] and api['sameSt'],
            'Run 1: PFZ_HOOKS exposes {n, on, pumped, st, vis} with st === PFZ',
            api,
        )
        ok(
            api['onAll'] and api['onPump'] and api['onBg'] and api['frIsMap'] and api['visIsRe']
            and api['ovf'] is False and api['inCb'] == 0 and api['gateName'] == 'pr3DynGate',
            'Run 1: PFZ initial state active (on=true, fr Map, ovf=false, inCb=0, pr3DynGate named)',
            api,
        )
        ok(
            api['allVisMatch'] and api['nonVisReject'] and api['setOk'] and api['badIgnored'] and api['restored'],
            'Run 1: PFZ.vis matches all 14 draw-loop names, rejects non-visual names, and PFZ_HOOKS.vis() validates RegExp',
            api,
        )
        ok(
            api['nDefensive'] and api['pDefensive'],
            'Run 1: PFZ_HOOKS.n() and PFZ_HOOKS.pumped() return defensive copies',
            api,
        )

        # 2. pfzUserJob() vs incidental jobs (AOS.off / AOS.net)
        jobs = J(
            R,
            "(()=>{"
            "const s={off:AOS.off,net:AOS.net,ex:EXFZ,frz:FRZBUSY,rb:RB.act,bn:BUSYN,vb:VAI.busy,jobs:[...AOS.jobs]};"
            "try{"
            "  AOS.off=0;AOS.net=0;EXFZ=false;FRZBUSY=false;RB.act=0;BUSYN=0;VAI.busy=null;AOS.jobs.clear();"
            "  const base={u:pfzUserJob(),a:aoJob()};"
            "  AOS.off=1;const off={u:pfzUserJob(),a:aoJob()};AOS.off=0;"
            "  AOS.net=1;const net={u:pfzUserJob(),a:aoJob()};AOS.net=0;"
            "  EXFZ=true;const ex=pfzUserJob();EXFZ=false;"
            "  FRZBUSY=true;const frz=pfzUserJob();FRZBUSY=false;"
            "  RB.act=1;const rb=pfzUserJob();RB.act=0;"
            "  BUSYN=1;const bn=pfzUserJob();BUSYN=0;"
            "  VAI.busy='split';const vb=pfzUserJob();VAI.busy=null;"
            "  aoHold('pfzTestJob');const hold=pfzUserJob();aoRelease('pfzTestJob');"
            "  const afterRelease=pfzUserJob();"
            "  return{base,off,net,ex,frz,rb,bn,vb,hold,afterRelease}"
            "}finally{"
            "  AOS.off=s.off;AOS.net=s.net;EXFZ=s.ex;FRZBUSY=s.frz;RB.act=s.rb;BUSYN=s.bn;VAI.busy=s.vb;"
            "  AOS.jobs.clear();for(const k of s.jobs)AOS.jobs.add(k);"
            "}"
            "})()",
        )
        ok(
            jobs['base'] == {'u': False, 'a': False},
            'Run 1: clean state reports pfzUserJob()=false and aoJob()=false',
            jobs['base'],
        )
        ok(
            jobs['off'] == {'u': False, 'a': True} and jobs['net'] == {'u': False, 'a': True},
            'Run 1: incidental jobs (AOS.off / AOS.net) keep aoJob()=true while pfzUserJob()=false',
            {'off': jobs['off'], 'net': jobs['net']},
        )
        ok(
            jobs['ex'] and jobs['frz'] and jobs['rb'] and jobs['bn'] and jobs['vb'] and jobs['hold'] and not jobs['afterRelease'],
            'Run 1: real user jobs (EXFZ, FRZBUSY, RB.act, BUSYN, VAI.busy, aoHold) all trigger pfzUserJob()=true',
            jobs,
        )

        # 3. Part 1 — Deterministic AO.pump() filtering, PFZ.fr, cancelAnimationFrame, inCb, pumpAll, overflow & aoFront
        pump = J(
            R,
            "(()=>{"
            "const g0=AO.gate,q0=[...AO.q],fr0=[...PFZ.fr],ovf0=PFZ.ovf,in0=PFZ.inCb;"
            "const jobs0=[...AOS.jobs],off0=AOS.off,net0=AOS.net;"
            "const ex0=EXFZ,fz0=FRZBUSY,rb0=RB.act,bn0=BUSYN,vb0=VAI.busy;"
            "try{"
            "  AOS.off=0;AOS.net=0;EXFZ=false;FRZBUSY=false;RB.act=0;BUSYN=0;VAI.busy=null;AOS.jobs.clear();"
            "  AO.gate=true;AO.q.clear();PFZ.fr.clear();PFZ.ovf=false;PFZ.inCb=0;"
            "  const n0=PFZ_HOOKS.n(),pn0=PFZ_HOOKS.pumped();"
            "  let anonRan=0,namedRan=0,childRan=0,childInCb=-1,visFrameRan=0,visMvRan=0,cancRan=0,xCancRan=0;"
            "  let childId=0,xTargetId=0;"
            "  const idAnon=requestAnimationFrame(()=>{anonRan++});"
            "  function pfzJobWake(){namedRan++;childInCb=PFZ.inCb;childId=requestAnimationFrame(function pfzChildLoop(){childRan++})}"
            "  const idNamed=requestAnimationFrame(pfzJobWake);"
            "  function frame(){visFrameRan++}"
            "  function lfMvTick(){visMvRan++}"
            "  const idVis1=requestAnimationFrame(frame);"
            "  const idVis2=requestAnimationFrame(lfMvTick);"
            "  const idCanc=requestAnimationFrame(function pfzCancelled(){cancRan++});"
            "  const idXCancA=requestAnimationFrame(function pfzCancelPeer(){cancelAnimationFrame(xTargetId)});"
            "  xTargetId=requestAnimationFrame(function pfzPeerTarget(){xCancRan++});"
            "  const markedBefore={"
            "    anon:PFZ.fr.get(idAnon),named:PFZ.fr.get(idNamed),vis1:PFZ.fr.get(idVis1),vis2:PFZ.fr.get(idVis2),"
            "    cancHad:PFZ.fr.has(idCanc)"
            "  };"
            "  cancelAnimationFrame(idCanc);"
            "  const cancCleared=!PFZ.fr.has(idCanc)&&!AO.q.has(idCanc);"
            "  AO.pump();"
            "  const after1={"
            "    anonRan,namedRan,childRan,childInCb,visFrameRan,visMvRan,cancRan,xCancRan,"
            "    childInQ:AO.q.has(childId),childMarked:PFZ.fr.has(childId),"
            "    vis1InQ:AO.q.has(idVis1),vis2InQ:AO.q.has(idVis2),"
            "    anonInQ:AO.q.has(idAnon),namedInQ:AO.q.has(idNamed),xTargetInQ:AO.q.has(xTargetId),"
            "    dRun:PFZ.n.pumpRun-n0.pumpRun,dPark:PFZ.n.pumpPark-n0.pumpPark,dAll:PFZ.n.pumpAll-n0.pumpAll,"
            "    pnWake:(PFZ_HOOKS.pumped().pfzJobWake||0)-(pn0.pfzJobWake||0),"
            "    pnAnon:(PFZ_HOOKS.pumped()['']||0)-(pn0['']||0),"
            "    inCbAfter:PFZ.inCb"
            "  };"
            "  const park1=PFZ.n.pumpPark,run1=PFZ.n.pumpRun;"
            "  AO.pump();"
            "  const after2={"
            "    childRan,visFrameRan,visMvRan,"
            "    dPark2:PFZ.n.pumpPark-park1,dRun2:PFZ.n.pumpRun-run1"
            "  };"
            "  /* Real user job triggers pumpAll and drains parked draw loops */"
            "  const all1=PFZ.n.pumpAll;"
            "  aoHold('pfzRealJob');"
            "  AO.pump();"
            "  aoRelease('pfzRealJob');"
            "  const afterJob={"
            "    dAll:PFZ.n.pumpAll-all1,childRan,visFrameRan,visMvRan,"
            "    qSize:AO.q.size,frSize:PFZ.fr.size"
            "  };"
            "  /* Overflow safety valve (>4000 entries in PFZ.fr) falls back to pumpAll until aoFront() */"
            "  for(let i=0;i<4001;i++)PFZ.fr.set(900000+i,'x');"
            "  let ovfVisRan=0;"
            "  const idOvf=requestAnimationFrame(function frame(){ovfVisRan++});"
            "  const ovfLatched=PFZ.ovf&&PFZ.fr.size===1&&PFZ.fr.has(idOvf);"
            "  const all2=PFZ.n.pumpAll;"
            "  AO.pump();"
            "  const afterOvf={dAll:PFZ.n.pumpAll-all2,ovfVisRan,frSize:PFZ.fr.size,ovfStill:PFZ.ovf};"
            "  return{markedBefore,cancCleared,after1,after2,afterJob,ovfLatched,afterOvf}"
            "}finally{"
            "  AO.q.clear();for(const[k,v]of q0)AO.q.set(k,v);"
            "  PFZ.fr.clear();for(const[k,v]of fr0)PFZ.fr.set(k,v);"
            "  AO.gate=g0;PFZ.ovf=ovf0;PFZ.inCb=in0;"
            "  AOS.off=off0;AOS.net=net0;EXFZ=ex0;FRZBUSY=fz0;RB.act=rb0;BUSYN=bn0;VAI.busy=vb0;"
            "  AOS.jobs.clear();for(const k of jobs0)AOS.jobs.add(k);"
            "}"
            "})()",
        )
        ok(
            pump['markedBefore'] == {'anon': '', 'named': 'pfzJobWake', 'vis1': 'frame', 'vis2': 'lfMvTick', 'cancHad': True}
            and pump['cancCleared'],
            'Run 1: external rAF marks PFZ.fr with callback name ("" for anonymous) and cancelAnimationFrame clears both AO.q and PFZ.fr',
            {'markedBefore': pump['markedBefore'], 'cancCleared': pump['cancCleared']},
        )
        a1 = pump['after1']
        ok(
            a1['anonRan'] == 1 and a1['namedRan'] == 1 and a1['childRan'] == 0 and a1['childInCb'] == 1
            and a1['visFrameRan'] == 0 and a1['visMvRan'] == 0 and a1['cancRan'] == 0 and a1['xCancRan'] == 0
            and a1['childInQ'] and not a1['childMarked'] and a1['vis1InQ'] and a1['vis2InQ']
            and not a1['anonInQ'] and not a1['namedInQ'] and not a1['xTargetInQ']
            and a1['dRun'] == 3 and a1['dPark'] == 3 and a1['dAll'] == 0
            and a1['pnWake'] == 1 and a1['pnAnon'] == 1 and a1['inCbAfter'] == 0,
            'Run 1: AO.pump() runs external non-visual callbacks, skips cross-cancelled peers, parks PFZ.vis loops, and leaves in-callback re-queues unmarked',
            a1,
        )
        a2 = pump['after2']
        ok(
            a2['childRan'] == 0 and a2['visFrameRan'] == 0 and a2['visMvRan'] == 0
            and a2['dPark2'] == 3 and a2['dRun2'] == 0,
            'Run 1: second AO.pump() keeps in-callback child and PFZ.vis loops parked (3 parked, 0 run)',
            a2,
        )
        aj = pump['afterJob']
        ok(
            aj['dAll'] == 1 and aj['childRan'] == 1 and aj['visFrameRan'] == 1 and aj['visMvRan'] == 1
            and aj['qSize'] == 0 and aj['frSize'] == 0,
            'Run 1: real user job (aoHold) falls back to pumpAll, clears PFZ.fr, and drains parked loops',
            aj,
        )
        ok(
            pump['ovfLatched'] and pump['afterOvf'] == {'dAll': 1, 'ovfVisRan': 1, 'frSize': 0, 'ovfStill': True},
            'Run 1: PFZ.fr overflow (>4000) latches PFZ.ovf=true and falls back to pumpAll',
            {'ovfLatched': pump['ovfLatched'], 'afterOvf': pump['afterOvf']},
        )

        # Front-mode B.tm cleanup + aoFront() reset of PFZ.fr & PFZ.ovf
        front_clean = pg.evaluate(
            "()=>new Promise(res=>{"
            "window.AudioLab.run('(()=>{PFZ.fr.set(888881,\"stale\");PFZ.ovf=true;aoFront();window.__pfzAfterFront={frSize:PFZ.fr.size,ovf:PFZ.ovf}})()');"
            "let ran=0,id=0,inCb=0,hadBefore=false;"
            "id=requestAnimationFrame(function pfzFrontProbe(){ran++;inCb=window.PFZ_HOOKS.st.inCb});"
            "hadBefore=window.PFZ_HOOKS.st.fr.has(id);"
            "setTimeout(()=>res({"
            "  afterFront:window.__pfzAfterFront,"
            "  hadBefore,ran,inCb,"
            "  hasAfter:window.PFZ_HOOKS.st.fr.has(id),"
            "  inCbNow:window.PFZ_HOOKS.st.inCb"
            "}),120);"
            "})"
        )
        ok(
            front_clean['afterFront'] == {'frSize': 0, 'ovf': False},
            'Run 1: aoFront() clears PFZ.fr and resets PFZ.ovf = false',
            front_clean['afterFront'],
        )
        ok(
            front_clean['hadBefore'] and front_clean['ran'] == 1 and front_clean['inCb'] >= 1
            and not front_clean['hasAfter'] and front_clean['inCbNow'] == 0,
            'Run 1: front-mode B.tm increments PFZ.inCb during execution and deletes id from PFZ.fr afterward',
            front_clean,
        )

        # 4. Part 1 — Live Minimised + Playing + Incidental Job (AOS.off = 1)
        R(
            "(()=>{"
            "BGR_HOOKS.play(true,true);"
            "AOS.off=1;"
            "window.__go('min');"
            "return 1})()"
        )
        min_ready = wait_cond(
            pg,
            R,
            "AOS.lv===1&&AO.gate===true&&!BGR.on&&AOS.pump!==0&&AOS.snd!==0",
            timeout_s=5.0,
        )
        ok(
            min_ready,
            'Run 1: playing + AOS.off=1 + minimised enters lv=1 with AO.gate=true, AOS.pump active & AOS.snd active',
            J(R, "{lv:AOS.lv,gate:AO.gate,behind:BGR.on,pump:!!AOS.pump,snd:!!AOS.snd,off:AOS.off}"),
        )

        # Measure over ~900 ms while minimised: 0 page frames, external await-rAF completes, timer-restarted visual loop stays parked
        R(
            "(()=>{"
            "window.__pfzLive={f0:BGR_HOOKS.frames(),n0:PFZ_HOOKS.n(),extDone:0,visRan:0,visId:0,ivTicks:0,active:true};"
            "window.__pfzLive.iv=setInterval(()=>{window.__pfzLive.ivTicks++},80);"
            "setTimeout(()=>{requestAnimationFrame(function pfzLiveJobStep(){window.__pfzLive.extDone++})},60);"
            "setTimeout(()=>{window.__pfzLive.visId=requestAnimationFrame(function frame(){if(window.__pfzLive.active)window.__pfzLive.visRan++})},60);"
            "return 1})()"
        )
        pg.wait_for_timeout(900)
        live = J(
            R,
            "(()=>{"
            "const L=window.__pfzLive;L.active=false;"
            "clearInterval(L.iv);"
            "if(L.visId)cancelAnimationFrame(L.visId);"
            "const n1=PFZ_HOOKS.n();"
            "return{"
            "  dFrames:BGR_HOOKS.frames()-L.f0,"
            "  dPumpAll:n1.pumpAll-L.n0.pumpAll,"
            "  dPumpRun:n1.pumpRun-L.n0.pumpRun,"
            "  dPumpPark:n1.pumpPark-L.n0.pumpPark,"
            "  extDone:L.extDone,"
            "  visRan:L.visRan,"
            "  ivTicks:L.ivTicks,"
            "  pumpedStep:PFZ_HOOKS.pumped().pfzLiveJobStep||0,"
            "  gate:AO.gate,lv:AOS.lv,pump:!!AOS.pump"
            "}"
            "})()",
        )
        ok(
            live['dFrames'] == 0 and live['dPumpAll'] == 0 and live['gate'] and live['lv'] == 1 and live['pump'],
            'Run 1: live minimised with playing + incidental AOS.off draws 0 page frames and never triggers pumpAll',
            live,
        )
        ok(
            live['extDone'] == 1 and live['dPumpRun'] >= 1 and live['pumpedStep'] >= 1
            and live['visRan'] == 0 and live['dPumpPark'] >= 1 and live['ivTicks'] >= 3,
            'Run 1: live minimised pump completes external rAF job step, parks visual loop "frame", and keeps non-visual timers ticking',
            live,
        )

        # Return to front & stop playback
        R("(()=>{AOS.off=0;BGR_HOOKS.play(false);window.__go('front');return 1})()")
        front_back = wait_cond(pg, R, "AOS.fg===true&&AOS.lv===0&&AO.gate===false&&!AOS.pump", timeout_s=5.0)
        f_before = R("BGR_HOOKS.frames()")
        pg.wait_for_timeout(200)
        f_after = R("BGR_HOOKS.frames()")
        ok(
            front_back and f_after > f_before and R("PFZ.ovf===false"),
            'Run 1: returning to front restores AO.gate=false, clears AOS.pump, and resumes page frames',
            {'front_back': front_back, 'dFrames': f_after - f_before},
        )

        # 5. Part 2 — Behind held even-step pr3DynGate math, hysteresis & jitter comparison
        bg = J(
            R,
            "(()=>{"
            "const b0=BGR.on,r0=FPS.real,h0=FPS.hz,c0=MTC.cap.c,p0=UI.pfzBg,px0=UI.pfzX,om0=UI.omtBg;"
            "const bg0={...PFZ.bg},omtLa0=OMT_HOOKS?OMT_HOOKS.st.la:0,omtT0=OMT_HOOKS?OMT_HOOKS.st.t:-1;"
            "const resetBg=()=>{Object.assign(PFZ.bg,{t:-1,v:true,la:0,n:0,up:0,dnT:0,dnMax:0})};"
            "try{"
            "  UI.pfzX=true;UI.pfzBg=true;UI.omtBg=true;BGR.on=true;"
            "  /* A. 60 Hz low cost -> k=2 (30 fps even steps) + same-timestamp cache */"
            "  FPS.real=60;FPS.hz=60;MTC.cap.c=10;resetBg();"
            "  const nA0=PFZ_HOOKS.n(),r60=[];"
            "  for(let i=0;i<8;i++)r60.push(pr3DynGate(10000+i*(1000/60)));"
            "  const sameT=pr3DynGate(10000+7*(1000/60));"
            "  const nA1=PFZ_HOOKS.n();"
            "  const res60={r60,n:PFZ.bg.n,sameT,dRun:nA1.bgRun-nA0.bgRun,dSkip:nA1.bgSkip-nA0.bgSkip};"
            "  /* B. 240 Hz low cost -> k=8 (30 fps even steps) */"
            "  FPS.real=240;FPS.hz=240;MTC.cap.c=10;resetBg();"
            "  const vs240=1000/240,runs240=[];"
            "  for(let i=0;i<32;i++)if(pr3DynGate(20000+i*vs240))runs240.push(i);"
            "  const res240={runs240,n:PFZ.bg.n};"
            "  /* C. Step-UP 3-refresh hysteresis at 240 Hz: c=38 -> need=11 */"
            "  resetBg();MTC.cap.c=10;let t=30000;"
            "  pr3DynGate(t);const nStart=PFZ.bg.n;"
            "  MTC.cap.c=38;"
            "  t+=vs240;pr3DynGate(t);const up1={n:PFZ.bg.n,up:PFZ.bg.up};"
            "  t+=vs240;pr3DynGate(t);const up2={n:PFZ.bg.n,up:PFZ.bg.up};"
            "  /* transient drop resets G.up to 0 without stepping */"
            "  MTC.cap.c=10;t+=vs240;pr3DynGate(t);const afterDrop={n:PFZ.bg.n,up:PFZ.bg.up};"
            "  /* 3 consecutive high-cost refreshes step 8 -> 11 */"
            "  const st0=PFZ.n.bgStep;MTC.cap.c=38;"
            "  t+=vs240;pr3DynGate(t);const c1=PFZ.bg.n;"
            "  t+=vs240;pr3DynGate(t);const c2=PFZ.bg.n;"
            "  t+=vs240;pr3DynGate(t);const c3={n:PFZ.bg.n,up:PFZ.bg.up,dnT:PFZ.bg.dnT,dStep:PFZ.n.bgStep-st0};"
            "  /* Verify even 11-refresh spacing after step-up */"
            "  const heldIv=[];let lastRun=0;"
            "  for(let i=1;i<=55;i++){t+=vs240;if(pr3DynGate(t)){if(lastRun)heldIv.push(Math.round((t-lastRun)/vs240));lastRun=t}}"
            "  /* D. Step-DOWN 1-second hold & dnMax tracking (from n=11 -> 9 via mid-window bump) */"
            "  const st1=PFZ.n.bgStep;MTC.cap.c=10;"
            "  t+=vs240;const dnStart=t;pr3DynGate(t);const dInit={n:PFZ.bg.n,dnT:PFZ.bg.dnT===dnStart,dnMax:PFZ.bg.dnMax};"
            "  t=dnStart+500;pr3DynGate(t);const d500={n:PFZ.bg.n,dnMax:PFZ.bg.dnMax};"
            "  MTC.cap.c=32;/* need = ceil((32+4.1667)/4.1667 - 0.05) = 9 */"
            "  t=dnStart+600;pr3DynGate(t);const dBump={n:PFZ.bg.n,dnMax:PFZ.bg.dnMax};"
            "  MTC.cap.c=10;"
            "  t=dnStart+990;pr3DynGate(t);const d990={n:PFZ.bg.n,dnMax:PFZ.bg.dnMax};"
            "  t=dnStart+1000;pr3DynGate(t);const d1000={n:PFZ.bg.n,dnT:PFZ.bg.dnT,dStep:PFZ.n.bgStep-st1};"
            "  /* Interrupting a down-window resets dnT=0 */"
            "  t=dnStart+1100;pr3DynGate(t);const iStart=PFZ.bg.dnT;"
            "  t=dnStart+1600;MTC.cap.c=35;/* need=10 >= 9 */pr3DynGate(t);const iReset=PFZ.bg.dnT;"
            "  t=dnStart+1700;MTC.cap.c=10;pr3DynGate(t);const iNew=PFZ.bg.dnT;"
            "  t=dnStart+2300;pr3DynGate(t);const iStillHeld=PFZ.bg.n;"
            "  t=dnStart+2700;pr3DynGate(t);const iStepped=PFZ.bg.n;"
            "  /* E. Ceiling clamp at 60 Hz (c=2500 -> need=60) + backward timestamp guard (now < G.la) */"
            "  FPS.real=60;FPS.hz=60;MTC.cap.c=2500;resetBg();"
            "  const ceilRun=pr3DynGate(50000),ceilN=PFZ.bg.n;"
            "  const backRun=pr3DynGate(49000),backLa=PFZ.bg.la;"
            "  /* F. Jittery heavy load (30..46 ms at 240 Hz, 20 s): PFZ vs legacy OMT */"
            "  const sim=(on)=>{"
            "    UI.pfzBg=on;FPS.real=240;FPS.hz=240;resetBg();"
            "    if(OMT_HOOKS){OMT_HOOKS.st.la=0;OMT_HOOKS.st.t=-1}"
            "    let seed=7;const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;"
            "    let c=38,last=0;const iv=[];"
            "    for(let i=1;i<240*20;i++){const now=1e6+i*vs240;MTC.cap.c=c;if(pr3DynGate(now)){if(last)iv.push(now-last);last=now;c=c*.9+(30+16*rnd())*.1}}"
            "    let ch=0;for(let i=1;i<iv.length;i++)if(Math.abs(iv[i]-iv[i-1])>1)ch++;"
            "    return{frames:iv.length,stepChanges:ch}"
            "  };"
            "  const jitOld=sim(false),jitNew=sim(true);"
            "  /* G. Leaving behind (BGR.on=false) resets PFZ.bg.la=0 and PFZ.bg.n=0 */"
            "  BGR.on=false;pr3DynGate(2e6);"
            "  const afterLeave={la:PFZ.bg.la,n:PFZ.bg.n};"
            "  return{res60,res240,nStart,up1,up2,afterDrop,c1,c2,c3,heldIv,dInit,d500,dBump,d990,d1000,"
            "    iStart,iReset,iNew,iStillHeld,iStepped,ceilRun,ceilN,backRun,backLa,jitOld,jitNew,afterLeave}"
            "}finally{"
            "  BGR.on=b0;FPS.real=r0;FPS.hz=h0;MTC.cap.c=c0;UI.pfzBg=p0;UI.pfzX=px0;UI.omtBg=om0;"
            "  Object.assign(PFZ.bg,bg0);if(OMT_HOOKS){OMT_HOOKS.st.la=omtLa0;OMT_HOOKS.st.t=omtT0}"
            "}"
            "})()",
        )
        ok(
            bg['res60']['r60'] == [True, False, True, False, True, False, True, False]
            and bg['res60']['n'] == 2
            and bg['res60']['sameT'] is False
            and bg['res60']['dRun'] == 4 and bg['res60']['dSkip'] == 4,
            'Run 1: behind 60 Hz low cost holds n=2 (30 fps even steps), caches same-timestamp call & counts bgRun/bgSkip',
            bg['res60'],
        )
        ok(
            bg['res240']['n'] == 8 and bg['res240']['runs240'] == [0, 8, 16, 24],
            'Run 1: behind 240 Hz low cost holds n=8 (exact every-8th-refresh 30 fps cadence)',
            bg['res240'],
        )
        ok(
            bg['nStart'] == 8 and bg['up1'] == {'n': 8, 'up': 1} and bg['up2'] == {'n': 8, 'up': 2}
            and bg['afterDrop'] == {'n': 8, 'up': 0}
            and bg['c1'] == 8 and bg['c2'] == 8
            and bg['c3'] == {'n': 11, 'up': 0, 'dnT': 0, 'dStep': 1}
            and len(bg['heldIv']) >= 3 and all(x == 11 for x in bg['heldIv']),
            'Run 1: behind step-UP requires 3 consecutive high-cost refreshes (transient resets up=0) and holds even 11-refresh spacing',
            {'up1': bg['up1'], 'up2': bg['up2'], 'afterDrop': bg['afterDrop'], 'c3': bg['c3'], 'heldIv': bg['heldIv']},
        )
        ok(
            bg['dInit'] == {'n': 11, 'dnT': True, 'dnMax': 8}
            and bg['d500'] == {'n': 11, 'dnMax': 8}
            and bg['dBump'] == {'n': 11, 'dnMax': 9}
            and bg['d990'] == {'n': 11, 'dnMax': 9}
            and bg['d1000'] == {'n': 9, 'dnT': 0, 'dStep': 1},
            'Run 1: behind step-DOWN holds for 1000 ms and steps to worst need seen (dnMax=9) across the window',
            {'dInit': bg['dInit'], 'dBump': bg['dBump'], 'd990': bg['d990'], 'd1000': bg['d1000']},
        )
        ok(
            bg['iStart'] > 0 and bg['iReset'] == 0 and bg['iNew'] > 0
            and bg['iStillHeld'] == 9 and bg['iStepped'] == 8,
            'Run 1: behind step-DOWN resets dnT=0 on a >=G.n spike and requires a fresh full 1000 ms before stepping down',
            {'iStart': bg['iStart'], 'iReset': bg['iReset'], 'iNew': bg['iNew'], 'iStillHeld': bg['iStillHeld'], 'iStepped': bg['iStepped']},
        )
        ok(
            bg['ceilRun'] is True and bg['ceilN'] == 60 and bg['backRun'] is True and bg['backLa'] == 49000,
            'Run 1: behind high-cost need clamps at 1 fps ceiling (n=60 at 60 Hz) and backward timestamp (now < la) never stalls',
            {'ceilRun': bg['ceilRun'], 'ceilN': bg['ceilN'], 'backRun': bg['backRun'], 'backLa': bg['backLa']},
        )
        ok(
            bg['jitNew']['frames'] > 200 and bg['jitOld']['stepChanges'] > 20
            and bg['jitNew']['stepChanges'] < bg['jitOld']['stepChanges'] / 4,
            'Run 1: jittery heavy load (30..46 ms at 240 Hz) has far fewer step changes with PFZ than legacy OMT',
            {'jitOld': bg['jitOld'], 'jitNew': bg['jitNew']},
        )
        ok(
            bg['afterLeave'] == {'la': 0, 'n': 0},
            'Run 1: leaving behind (BGR.on=false) resets PFZ.bg.la=0 and PFZ.bg.n=0',
            bg['afterLeave'],
        )

        ok(len(errs) == 0, 'Run 1: zero console/page errors', errs)
    finally:
        b.close()

    # =========================================================================
    # RUN 2 — Kill switches (UI.pfzPump=false, UI.pfzBg=false, UI.pfzX=false)
    # =========================================================================
    b2, pg2, errs2, R2 = boot(p, 'pfz_run2', extra_ui={'pfzX': True, 'pfzPump': False, 'pfzBg': True})
    try:
        sw = J(
            R2,
            "(()=>{"
            "const g0=AO.gate,q0=[...AO.q],fr0=[...PFZ.fr],ovf0=PFZ.ovf,in0=PFZ.inCb;"
            "const b0=BGR.on,r0=FPS.real,h0=FPS.hz,c0=MTC.cap.c,bg0={...PFZ.bg};"
            "const p0=UI.pfzPump,bgSw0=UI.pfzBg,x0=UI.pfzX;"
            "const jobs0=[...AOS.jobs],off0=AOS.off,net0=AOS.net;"
            "const ex0=EXFZ,fz0=FRZBUSY,rb0=RB.act,bn0=BUSYN,vb0=VAI.busy;"
            "try{"
            "  AOS.off=0;AOS.net=0;EXFZ=false;FRZBUSY=false;RB.act=0;BUSYN=0;VAI.busy=null;AOS.jobs.clear();"
            "  /* A. UI.pfzPump=false: AO.pump() takes legacy pumpAll path even with no user job */"
            "  const onA={all:PFZ_HOOKS.on(),pump:PFZ_HOOKS.on('Pump'),bg:PFZ_HOOKS.on('Bg')};"
            "  AO.gate=true;AO.q.clear();PFZ.fr.clear();PFZ.ovf=false;PFZ.inCb=0;"
            "  let visRanA=0,intRanA=0;"
            "  requestAnimationFrame(function frame(){visRanA++});"
            "  PFZ.inCb=1;requestAnimationFrame(function internalLoop(){intRanA++});PFZ.inCb=0;"
            "  const nA0=PFZ_HOOKS.n();"
            "  AO.pump();"
            "  const resPumpOff={dAll:PFZ.n.pumpAll-nA0.pumpAll,dPark:PFZ.n.pumpPark-nA0.pumpPark,visRanA,intRanA,qSize:AO.q.size,frSize:PFZ.fr.size};"
            "  /* B. UI.pfzBg=false: pr3DynGate resets PFZ.bg.la=0/n=0 and delegates below PFZ */"
            "  UI.pfzPump=true;UI.pfzBg=false;"
            "  const onB={all:PFZ_HOOKS.on(),pump:PFZ_HOOKS.on('Pump'),bg:PFZ_HOOKS.on('Bg')};"
            "  BGR.on=true;FPS.real=60;FPS.hz=60;MTC.cap.c=10;"
            "  PFZ.bg.la=1234;PFZ.bg.n=5;"
            "  const nB0=PFZ_HOOKS.n();"
            "  const g1=pr3DynGate(70000),g2=pr3DynGate(70000+1000/60);"
            "  const resBgOff={"
            "    la:PFZ.bg.la,n:PFZ.bg.n,"
            "    dRun:PFZ.n.bgRun-nB0.bgRun,dSkip:PFZ.n.bgSkip-nB0.bgSkip,dStep:PFZ.n.bgStep-nB0.bgStep,"
            "    g1,g2"
            "  };"
            "  /* C. Master UI.pfzX=false disables both Pump and Bg even when sub-flags are true */"
            "  UI.pfzX=false;UI.pfzPump=true;UI.pfzBg=true;"
            "  const onC={all:PFZ_HOOKS.on(),pump:PFZ_HOOKS.on('Pump'),bg:PFZ_HOOKS.on('Bg')};"
            "  AO.q.clear();PFZ.fr.clear();"
            "  let visRanC=0;requestAnimationFrame(function frame(){visRanC++});"
            "  const nC0=PFZ_HOOKS.n();"
            "  AO.pump();"
            "  PFZ.bg.la=5678;PFZ.bg.n=9;"
            "  pr3DynGate(80000);"
            "  const resMasterOff={"
            "    dAll:PFZ.n.pumpAll-nC0.pumpAll,dPark:PFZ.n.pumpPark-nC0.pumpPark,visRanC,"
            "    bgLa:PFZ.bg.la,bgN:PFZ.bg.n,dBgRun:PFZ.n.bgRun-nC0.bgRun,dBgSkip:PFZ.n.bgSkip-nC0.bgSkip"
            "  };"
            "  return{onA,resPumpOff,onB,resBgOff,onC,resMasterOff}"
            "}finally{"
            "  AO.q.clear();for(const[k,v]of q0)AO.q.set(k,v);"
            "  PFZ.fr.clear();for(const[k,v]of fr0)PFZ.fr.set(k,v);"
            "  AO.gate=g0;PFZ.ovf=ovf0;PFZ.inCb=in0;"
            "  BGR.on=b0;FPS.real=r0;FPS.hz=h0;MTC.cap.c=c0;Object.assign(PFZ.bg,bg0);"
            "  UI.pfzPump=p0;UI.pfzBg=bgSw0;UI.pfzX=x0;"
            "  AOS.off=off0;AOS.net=net0;EXFZ=ex0;FRZBUSY=fz0;RB.act=rb0;BUSYN=bn0;VAI.busy=vb0;"
            "  AOS.jobs.clear();for(const k of jobs0)AOS.jobs.add(k);"
            "}"
            "})()",
        )
        ok(
            sw['onA'] == {'all': True, 'pump': False, 'bg': True}
            and sw['resPumpOff'] == {'dAll': 1, 'dPark': 0, 'visRanA': 1, 'intRanA': 1, 'qSize': 0, 'frSize': 0},
            'Run 2: UI.pfzPump=false disables selective pump (falls back to pumpAll, drains visual & internal loops)',
            {'onA': sw['onA'], 'resPumpOff': sw['resPumpOff']},
        )
        ok(
            sw['onB'] == {'all': True, 'pump': True, 'bg': False}
            and sw['resBgOff']['la'] == 0 and sw['resBgOff']['n'] == 0
            and sw['resBgOff']['dRun'] == 0 and sw['resBgOff']['dSkip'] == 0 and sw['resBgOff']['dStep'] == 0
            and isinstance(sw['resBgOff']['g1'], bool) and isinstance(sw['resBgOff']['g2'], bool),
            'Run 2: UI.pfzBg=false bypasses PFZ behind gate (resets la/n, 0 PFZ bg counters, delegates below PFZ)',
            {'onB': sw['onB'], 'resBgOff': sw['resBgOff']},
        )
        ok(
            sw['onC'] == {'all': False, 'pump': False, 'bg': False}
            and sw['resMasterOff'] == {'dAll': 1, 'dPark': 0, 'visRanC': 1, 'bgLa': 0, 'bgN': 0, 'dBgRun': 0, 'dBgSkip': 0},
            'Run 2: master UI.pfzX=false disables both Pump and Bg even when sub-flags are true',
            {'onC': sw['onC'], 'resMasterOff': sw['resMasterOff']},
        )
        ok(len(errs2) == 0, 'Run 2: zero console/page errors', errs2)
    finally:
        b2.close()

print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
sys.exit(1 if FAIL else 0)
