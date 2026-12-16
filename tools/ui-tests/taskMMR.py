#!/usr/bin/env python3
# for: task GEM-79
# target: task MMR (15 Dec 2026, v1.550): 421Thalamus Dual buffer never stays off when that is worse + automatic frame cap climbs back when frames are cheap — (1) UI.mmrGate / UI.mmrMin (<4 overloads at 256 does not turn Dual buffer off), (2) UI.mmrBack (mmrTick overload rate on vs off; rate > max(1, 3*onRate) over >=5 s restores Dual buffer at Stop and pins it for the session), (3) UI.mmrCap (MMRC frame0 script-time ring + mmrCheap relaxes pr3DynGate calm threshold from 0.06 to 0.15 when median < 0.3*vs*(D.n-1)); master switch UI.mmrX=false & MMR_HOOKS.n()/state
"""Task MMR (421Thalamus Dual buffer guard + cheap-frame automatic cap recovery):
   - Run 1 — Default boot (all MMR pieces ON):
     * Presence, hooks & switches: MMR, MMRC (Float32Array(64)), mmrOn, mmrRate, mmrTick,
       mmrCheap, window.MMR_HOOKS (state===MMR, n() returning a defensive shallow copy with
       backs/bad/capCalm/gated/offRate/onRate/pin/pinned), frame0.name==='frame0'.
       mmrOn('Gate'/'Back'/'Cap') defaults to true, obeys each per-piece flag independently,
       and returns false for all keys when master switch UI.mmrX=false.
       mmrRate handles s=0 safely and computes o/s accurately.
     * Piece 1 — Overload-count gate before turning Dual buffer off (ltTwoStep, UI.mmrGate, UI.mmrMin):
       128 -> 256 step-up is NOT gated even with runsLast=1.
       At 256 (!LT2.heavyA, LT2.up=true): runsLast=0 and runsLast=3 (< default 4) are gated
       (LT2.heavyA stays false, LT2.up cleared, MMR.n.gated increments, no turn-off toast).
       Custom UI.mmrMin=6 gates runsLast=5 and allows runsLast=6.
       Default boundary runsLast=4 turns Dual buffer off (LT2.heavyA=true) and resets
       MMR.off to {s:0, o:0}.
       UI.mmrGate=false and UI.mmrX=false bypass the gate even for runsLast=1.
       play.on=true or !ltPbAuto() (manual UI.ltPlayBuf=256) makes ltTwoStep a no-op;
       NBE.on=false delegates to the web ltTwoStep without incrementing MMR.n.gated.
     * Piece 2 — Overload-rate comparison, Dual buffer bounce-back & session pin
       (nbTwoTick -> mmrTick, ltTwoStep, UI.mmrBack):
       nbTwoTick() invokes mmrTick(); first tick establishes MMR.last baseline without
       adding a second; 10 ticks with +5 overloads while Dual buffer is on set MMR.on={s:10,o:5}
       and MMR_HOOKS.n().onRate=0.5; counter drop re-baselines cleanly; stopped resets
       MMR.last=-1; manual off (!LT2.heavyA, s.on=false) is ignored.
       With LT2.heavyA=true & NBT.on=false: <5 s never sets MMR.bad even at 10/s;
       >=5 s at <= max(1, 3*onRate) (including exact 1.5 boundary for onRate=0.5, and exact
       1.0 boundary for onRate=0) keeps MMR.bad=false; exceeding max(1, 3*onRate) sets
       MMR.bad=true and updates MMR_HOOKS.n().offRate.
       At Stop (ltTwoStep): UI.mmrBack=false leaves LT2.heavyA=true; UI.mmrBack=true
       restores LT2.heavyA=false, clears bad/up/down/clean/MMR.off, sets MMR.pin=true,
       increments MMR.n.backs, and shows the 'Dual buffer is on again' toast.
       Once pinned, future heavy overloads (runsLast=20 at 256) are blocked with
       MMR.n.pinned++ (not gated); UI.mmrBack=false unblocks the pin.
     * Piece 3 — Automatic frame cap recovery when frames are cheap (MMRC, frame0, mmrCheap,
       pr3DynGate, UI.mmrCap):
       Live animation frames fill MMRC.d ring buffer (MMRC.k>=16, MMRC.i===(MMRC.k&63),
       finite non-negative durations); UI.mmrX=false pauses MMRC collection.
       mmrCheap(D, vs) unit boundaries: D.n<=1 -> false; MMRC.k<16 -> false;
       median < 0.3*vs*(D.n-1) (resistant to a single 50 ms outlier) -> true & MMRC.ups++;
       median >= 0.3*vs*(D.n-1) -> false; ring wrap (MMRC.k>64) reads all 64 slots;
       larger step D.n=3 scales budget to 0.3*vs*2; UI.mmrCap=false & UI.mmrX=false -> false.
       End-to-end pr3DynGate(now) at 120 Hz (D.n=2, nMax>=2, sh=0.10 between 0.06 and 0.15):
       cheap median climbs D.n 2 -> 1 (both with UI.mtcCap=false and with default MTC.cap
       fitting); UI.mmrCap=false stays at D.n=2; expensive median stays at D.n=2;
       sh=0.16 (>0.15) stays at D.n=2 even when frames are cheap.
   - Run 2 — Boot with UI.mmrX=false:
     * mmrOn('Gate'/'Back'/'Cap') all false; MMRC.k stays 0 across live frames;
       MMR_HOOKS.n() stays all-zero; mmrTick() is a no-op; ltTwoStep() does not gate
       runsLast=1 at 256.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskMMR.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MMR=' not in SRC or 'window.MMR_HOOKS=' not in SRC:
    print('task MMR (421Thalamus Dual buffer guard + cheap-frame cap recovery) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
NUDGE_4_FRAMES = """() => new Promise(res => {
    let n = 4;
    const step = () => {
        AudioLab.run('dirty=true;if(typeof culWake==="function")culWake()');
        if (--n <= 0) res(); else requestAnimationFrame(step);
    };
    requestAnimationFrame(step);
})"""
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
        "fpsCap": -1,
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
        "()=>{try{return AudioLab.run('typeof MMR===\"object\"&&typeof MMRC===\"object\"&&typeof MMR_HOOKS===\"object\"&&typeof mmrOn===\"function\"&&typeof mmrRate===\"function\"&&typeof mmrTick===\"function\"&&typeof mmrCheap===\"function\"&&typeof nbTwoTick===\"function\"&&typeof ltTwoStep===\"function\"&&typeof pr3DynGate===\"function\"')}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts):
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000})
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
    return ctx, pg, logs, R


root = os.path.dirname(os.path.abspath(F))

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS)

    # =========================================================================
    # Run 1: Default boot (all MMR pieces ON)
    # =========================================================================
    print('=== Run 1: Default boot (all MMR pieces ON) ===', flush=True)
    ctx1, pg1, logs1, R1 = open_ctx(b, root, [make_ui_init('mmr_r1')])

    # --- 1. Presence, hooks, switches & mmrRate ---
    pres = J(R1, """(() => {
        const snap = MMR_HOOKS.n();
        snap.gated = -999;
        const fresh = MMR_HOOKS.n();
        const saved = {x: UI.mmrX, g: UI.mmrGate, b: UI.mmrBack, c: UI.mmrCap};
        try {
            delete UI.mmrX; delete UI.mmrGate; delete UI.mmrBack; delete UI.mmrCap;
            const def = [mmrOn('Gate'), mmrOn('Back'), mmrOn('Cap')];
            UI.mmrGate = false;
            const noGate = [mmrOn('Gate'), mmrOn('Back'), mmrOn('Cap')];
            UI.mmrGate = true; UI.mmrBack = false;
            const noBack = [mmrOn('Gate'), mmrOn('Back'), mmrOn('Cap')];
            UI.mmrBack = true; UI.mmrCap = false;
            const noCap = [mmrOn('Gate'), mmrOn('Back'), mmrOn('Cap')];
            UI.mmrCap = true; UI.mmrX = false;
            const allOff = [mmrOn('Gate'), mmrOn('Back'), mmrOn('Cap')];
            return {
                hasMMR: typeof MMR === 'object' && typeof MMR.n === 'object',
                ringOk: MMRC.d instanceof Float32Array && MMRC.d.length === 64,
                stateRef: window.MMR_HOOKS.state === MMR,
                keys: Object.keys(fresh).sort(),
                copySafe: fresh.gated !== -999 && MMR.n.gated === fresh.gated,
                frame0Name: frame0.name,
                rateZero: mmrRate({s: 0, o: 5}),
                rateCalc: mmrRate({s: 4, o: 10}),
                def, noGate, noBack, noCap, allOff,
            };
        } finally {
            for (const [a, k] of [['mmrX','x'],['mmrGate','g'],['mmrBack','b'],['mmrCap','c']]) {
                if (saved[k] === undefined) delete UI[a]; else UI[a] = saved[k];
            }
        }
    })()""")
    ok(pres['hasMMR'] and pres['ringOk'], 'MMR state and 64-slot Float32Array MMRC ring exist', pres)
    ok(pres['stateRef'], 'MMR_HOOKS.state references MMR')
    ok(
        pres['keys'] == ['backs', 'bad', 'capCalm', 'gated', 'offRate', 'onRate', 'pin', 'pinned'],
        'MMR_HOOKS.n() returns the eight expected keys',
        pres['keys'],
    )
    ok(pres['copySafe'], 'MMR_HOOKS.n() returns a defensive shallow copy')
    ok(pres['frame0Name'] == 'frame0', 'frame0 wrapper preserves function name', pres['frame0Name'])
    ok(pres['rateZero'] == 0 and pres['rateCalc'] == 2.5, 'mmrRate handles s=0 and computes o/s', pres)
    ok(pres['def'] == [True, True, True], 'mmrOn defaults to true for Gate/Back/Cap', pres['def'])
    ok(pres['noGate'] == [False, True, True], 'UI.mmrGate=false disables only Gate', pres['noGate'])
    ok(pres['noBack'] == [True, False, True], 'UI.mmrBack=false disables only Back', pres['noBack'])
    ok(pres['noCap'] == [True, True, False], 'UI.mmrCap=false disables only Cap', pres['noCap'])
    ok(pres['allOff'] == [False, False, False], 'UI.mmrX=false disables all three pieces', pres['allOff'])

    # --- 2. Piece 1: Overload-count gate before turning Dual buffer off ---
    gate_res = J(R1, """(() => {
        const sv = {
            nbeOn: NBE.on, nbeReady: NBE.ready, nbeSt: NBE.st,
            nbtOn: NBT.on, playOn: play.on, ltPlayBuf: UI.ltPlayBuf,
            ltHeavy: LT.heavy,
            lt2: {pbA: LT2.pbA, heavyA: LT2.heavyA, up: LT2.up, down: LT2.down, clean: LT2.clean, runs: LT2.runs, runsLast: LT2.runsLast},
            mmr: {on: {...MMR.on}, off: {...MMR.off}, last: MMR.last, bad: MMR.bad, pin: MMR.pin, n: {...MMR.n}},
            ui: {mmrX: UI.mmrX, mmrGate: UI.mmrGate, mmrBack: UI.mmrBack, mmrMin: UI.mmrMin},
        };
        const origToast = toast, origSoon = ltSoon;
        const toasts = [];
        toast = m => toasts.push(String(m));
        ltSoon = () => {};
        const resetMmr = () => {
            MMR.on = {s: 0, o: 0}; MMR.off = {s: 0, o: 0};
            MMR.last = -1; MMR.bad = false; MMR.pin = false;
            MMR.n = {gated: 0, backs: 0, pinned: 0};
        };
        const resetUi = () => {
            delete UI.mmrX; delete UI.mmrGate; delete UI.mmrBack; delete UI.mmrMin;
            UI.ltPlayBuf = -1;
        };
        try {
            NBE.on = true; NBE.ready = true; play.on = false;
            resetUi(); resetMmr();

            // 2a. 128 -> 256 is NOT gated even with runsLast=1
            toasts.length = 0;
            Object.assign(LT2, {pbA: 128, heavyA: false, up: true, down: false, clean: 5000, runsLast: 1});
            ltTwoStep();
            const step128 = {pbA: LT2.pbA, heavyA: LT2.heavyA, up: LT2.up, gated: MMR.n.gated, toasts: toasts.slice()};

            // 2b. At 256: runsLast=3 (<4) is gated
            toasts.length = 0;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, down: false, clean: 0, runsLast: 3});
            ltTwoStep();
            const gate3 = {heavyA: LT2.heavyA, up: LT2.up, gated: MMR.n.gated, toasts: toasts.slice()};

            // 2c. At 256: runsLast=0 is also gated
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 0});
            ltTwoStep();
            const gate0 = {heavyA: LT2.heavyA, up: LT2.up, gated: MMR.n.gated};

            // 2d. Custom UI.mmrMin=6: 5 is gated, 6 passes through
            UI.mmrMin = 6;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 5});
            ltTwoStep();
            const custom5 = {heavyA: LT2.heavyA, up: LT2.up, gated: MMR.n.gated};
            MMR.off = {s: 7, o: 77};
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 6});
            ltTwoStep();
            const custom6 = {heavyA: LT2.heavyA, up: LT2.up, gated: MMR.n.gated, off: {...MMR.off}};

            // 2e. Default UI.mmrMin (4): exact boundary runsLast=4 passes through & resets MMR.off
            delete UI.mmrMin;
            MMR.off = {s: 9, o: 99};
            toasts.length = 0;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 4});
            ltTwoStep();
            const exact4 = {heavyA: LT2.heavyA, up: LT2.up, gated: MMR.n.gated, off: {...MMR.off}, toasts: toasts.slice()};

            // 2f. UI.mmrGate=false bypasses gate even for runsLast=1
            UI.mmrGate = false;
            const gBeforeOff = MMR.n.gated;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 1});
            ltTwoStep();
            const gateOff = {heavyA: LT2.heavyA, dGated: MMR.n.gated - gBeforeOff};

            // 2g. UI.mmrX=false bypasses gate even for runsLast=1
            delete UI.mmrGate; UI.mmrX = false;
            const gBeforeX = MMR.n.gated;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 1});
            ltTwoStep();
            const masterOff = {heavyA: LT2.heavyA, dGated: MMR.n.gated - gBeforeX};

            // 2h. play.on=true or manual UI.ltPlayBuf=256 is a no-op
            delete UI.mmrX;
            const gBeforeNoop = MMR.n.gated;
            play.on = true;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 1});
            ltTwoStep();
            const whilePlaying = {heavyA: LT2.heavyA, up: LT2.up, dGated: MMR.n.gated - gBeforeNoop};
            play.on = false; UI.ltPlayBuf = 256;
            ltTwoStep();
            const manualBuf = {heavyA: LT2.heavyA, up: LT2.up, dGated: MMR.n.gated - gBeforeNoop};

            // 2i. Native engine off (NBE.on=false): delegates to web ltTwoStep without MMR gating
            UI.ltPlayBuf = -1; NBE.on = false;
            const gBeforeWeb = MMR.n.gated;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 1});
            ltTwoStep();
            const webFallback = {heavyA: LT2.heavyA, dGated: MMR.n.gated - gBeforeWeb};

            return {step128, gate3, gate0, custom5, custom6, exact4, gateOff, masterOff, whilePlaying, manualBuf, webFallback};
        } finally {
            toast = origToast; ltSoon = origSoon;
            NBE.on = sv.nbeOn; NBE.ready = sv.nbeReady; NBE.st = sv.nbeSt;
            NBT.on = sv.nbtOn; play.on = sv.playOn; LT.heavy = sv.ltHeavy;
            if (sv.ltPlayBuf === undefined) delete UI.ltPlayBuf; else UI.ltPlayBuf = sv.ltPlayBuf;
            Object.assign(LT2, sv.lt2);
            MMR.on = sv.mmr.on; MMR.off = sv.mmr.off; MMR.last = sv.mmr.last;
            MMR.bad = sv.mmr.bad; MMR.pin = sv.mmr.pin; MMR.n = sv.mmr.n;
            for (const [k, v] of Object.entries(sv.ui)) {
                if (v === undefined) delete UI[k]; else UI[k] = v;
            }
        }
    })()""")
    ok(
        gate_res['step128']['pbA'] == 256
        and not gate_res['step128']['heavyA']
        and not gate_res['step128']['up']
        and gate_res['step128']['gated'] == 0,
        '128 -> 256 Auto step-up is not gated even with runsLast=1',
        gate_res['step128'],
    )
    ok(
        not gate_res['gate3']['heavyA']
        and not gate_res['gate3']['up']
        and gate_res['gate3']['gated'] == 1
        and len(gate_res['gate3']['toasts']) == 0,
        'at 256, runsLast=3 (<4) is gated: Dual buffer stays on and MMR.n.gated increments',
        gate_res['gate3'],
    )
    ok(
        not gate_res['gate0']['heavyA'] and gate_res['gate0']['gated'] == 2,
        'at 256, runsLast=0 is also gated cleanly',
        gate_res['gate0'],
    )
    ok(
        not gate_res['custom5']['heavyA']
        and gate_res['custom5']['gated'] == 3
        and gate_res['custom6']['heavyA']
        and gate_res['custom6']['off'] == {'s': 0, 'o': 0},
        'custom UI.mmrMin=6 gates runsLast=5 and allows runsLast=6 while resetting MMR.off',
        {'c5': gate_res['custom5'], 'c6': gate_res['custom6']},
    )
    ok(
        gate_res['exact4']['heavyA']
        and not gate_res['exact4']['up']
        and gate_res['exact4']['gated'] == 3
        and gate_res['exact4']['off'] == {'s': 0, 'o': 0}
        and any('Dual buffer is off for now' in t for t in gate_res['exact4']['toasts']),
        'default boundary runsLast=4 allows Dual buffer off and resets MMR.off',
        gate_res['exact4'],
    )
    ok(
        gate_res['gateOff']['heavyA'] and gate_res['gateOff']['dGated'] == 0,
        'UI.mmrGate=false bypasses the runsLast<4 gate',
        gate_res['gateOff'],
    )
    ok(
        gate_res['masterOff']['heavyA'] and gate_res['masterOff']['dGated'] == 0,
        'UI.mmrX=false bypasses the runsLast<4 gate',
        gate_res['masterOff'],
    )
    ok(
        not gate_res['whilePlaying']['heavyA']
        and gate_res['whilePlaying']['up']
        and gate_res['whilePlaying']['dGated'] == 0
        and not gate_res['manualBuf']['heavyA']
        and gate_res['manualBuf']['up']
        and gate_res['manualBuf']['dGated'] == 0,
        'ltTwoStep does nothing while playing or when Live buffer is manual (non-Auto)',
        {'play': gate_res['whilePlaying'], 'manual': gate_res['manualBuf']},
    )
    ok(
        gate_res['webFallback']['heavyA'] and gate_res['webFallback']['dGated'] == 0,
        'when 421Thalamus is off (NBE.on=false), ltTwoStep delegates to web path without gating',
        gate_res['webFallback'],
    )

    # --- 3. Piece 2: Overload-rate measurement, Dual buffer recovery & session pin ---
    back_res = J(R1, """(() => {
        const sv = {
            nbeOn: NBE.on, nbeReady: NBE.ready, nbeSt: NBE.st,
            nbtOn: NBT.on, nbta: {runs: NBTA.runs, was: NBTA.was},
            playOn: play.on, ltPlayBuf: UI.ltPlayBuf,
            lt2: {pbA: LT2.pbA, heavyA: LT2.heavyA, up: LT2.up, down: LT2.down, clean: LT2.clean, runs: LT2.runs, runsLast: LT2.runsLast},
            mmr: {on: {...MMR.on}, off: {...MMR.off}, last: MMR.last, bad: MMR.bad, pin: MMR.pin, n: {...MMR.n}},
            ui: {mmrX: UI.mmrX, mmrGate: UI.mmrGate, mmrBack: UI.mmrBack, mmrMin: UI.mmrMin},
        };
        const origToast = toast;
        const toasts = [];
        toast = m => toasts.push(String(m));
        try {
            delete UI.mmrX; delete UI.mmrGate; delete UI.mmrBack; delete UI.mmrMin;
            UI.ltPlayBuf = -1;
            MMR.on = {s: 0, o: 0}; MMR.off = {s: 0, o: 0};
            MMR.last = -1; MMR.bad = false; MMR.pin = false;
            MMR.n = {gated: 0, backs: 0, pinned: 0};

            // 3a. Measure Dual buffer ON rate through nbTwoTick() wrapper
            NBE.on = true; NBE.ready = true; play.on = true;
            LT2.pbA = 256; LT2.heavyA = false; NBT.on = true;
            NBTA.was = false; NBTA.runs = -1;
            NBE.st = {twoBuf: {on: true, state: 'run', liveRuns: 100}};
            nbTwoTick(); // baseline tick
            const afterBase = {last: MMR.last, on: {...MMR.on}};
            for (let i = 1; i <= 10; i++) {
                if (i % 2 === 0) NBE.st.twoBuf.liveRuns += 1; // +5 overloads over 10 s -> 0.5/s
                nbTwoTick();
            }
            const afterOn = {on: {...MMR.on}, onRate: MMR_HOOKS.n().onRate};

            // Counter reset/drop re-baselines without negative delta
            NBE.st.twoBuf.liveRuns = 2;
            nbTwoTick();
            const afterDrop = {last: MMR.last, on: {...MMR.on}};

            // Stopping resets MMR.last = -1
            play.on = false;
            nbTwoTick();
            const afterStop = {last: MMR.last};

            // Manual off (!LT2.heavyA, s.on=false) is ignored by mmrTick
            play.on = true;
            NBE.st = {twoBuf: {on: false, state: 'off', liveRuns: 10}};
            LT2.heavyA = false; NBT.on = false;
            nbTwoTick();
            NBE.st.twoBuf.liveRuns = 50;
            nbTwoTick();
            const manualOff = {on: {...MMR.on}, off: {...MMR.off}, bad: MMR.bad};

            // 3b. Dual buffer OFF (LT2.heavyA=true, NBT.on=false): <5 s never sets bad
            LT2.heavyA = true; NBT.on = false; MMR.last = -1;
            NBE.st = {twoBuf: {on: false, state: 'off', liveRuns: 10}};
            nbTwoTick(); // baseline
            for (let i = 0; i < 4; i++) {
                NBE.st.twoBuf.liveRuns += 10; // 10/s, but only 4 s
                nbTwoTick();
            }
            const shortOff = {s: MMR.off.s, o: MMR.off.o, bad: MMR.bad};

            // 3c. Boundary against 3*onRate = 1.5/s: <=1.5 stays false, >1.5 sets bad=true
            MMR.off = {s: 0, o: 0}; MMR.bad = false; MMR.last = -1;
            NBE.st.twoBuf.liveRuns = 10;
            nbTwoTick(); // baseline
            for (const d of [1, 2, 1, 2, 1]) { // 5 s, 7 overloads -> 1.4/s <= 1.5
                NBE.st.twoBuf.liveRuns += d;
                nbTwoTick();
            }
            const rate14 = {off: {...MMR.off}, bad: MMR.bad};
            NBE.st.twoBuf.liveRuns += 2; // 6 s, 9 overloads -> exact 1.5/s (not > 1.5)
            nbTwoTick();
            const rate15 = {off: {...MMR.off}, bad: MMR.bad};
            NBE.st.twoBuf.liveRuns += 3; // 7 s, 12 overloads -> 1.714/s > 1.5 -> bad!
            nbTwoTick();
            const rate17 = {off: {...MMR.off}, bad: MMR.bad, offRate: MMR_HOOKS.n().offRate};

            // 3d. Floor of 1/s when onRate === 0: exact 1.0 stays false, >1.0 sets bad=true
            const savedOn = {...MMR.on};
            MMR.on = {s: 10, o: 0}; MMR.off = {s: 0, o: 0}; MMR.bad = false; MMR.last = -1;
            NBE.st.twoBuf.liveRuns = 100;
            nbTwoTick(); // baseline
            for (let i = 0; i < 5; i++) {
                NBE.st.twoBuf.liveRuns += 1; // 5 s, 5 overloads -> exact 1.0/s (not > 1)
                nbTwoTick();
            }
            const floorEq = {off: {...MMR.off}, bad: MMR.bad};
            NBE.st.twoBuf.liveRuns += 2; // 6 s, 7 overloads -> 1.167/s > 1 -> bad!
            nbTwoTick();
            const floorOver = {off: {...MMR.off}, bad: MMR.bad};
            MMR.on = savedOn;

            // 3e. Recovery at Stop (ltTwoStep): UI.mmrBack=false blocks bounce-back
            play.on = false;
            LT2.heavyA = true; LT2.up = true; LT2.down = true; LT2.clean = 30000;
            MMR.bad = true; MMR.pin = false;
            UI.mmrBack = false;
            toasts.length = 0;
            ltTwoStep();
            const backDisabled = {heavyA: LT2.heavyA, pin: MMR.pin, backs: MMR.n.backs, bad: MMR.bad};

            // Re-enable UI.mmrBack=true -> restores Dual buffer & pins for session
            delete UI.mmrBack;
            LT2.heavyA = true; LT2.up = true; LT2.down = true; LT2.clean = 30000;
            MMR.bad = true; MMR.off = {s: 7, o: 12};
            toasts.length = 0;
            ltTwoStep();
            const bounced = {
                heavyA: LT2.heavyA, bad: MMR.bad, pin: MMR.pin,
                backs: MMR.n.backs, up: LT2.up, down: LT2.down, clean: LT2.clean,
                off: {...MMR.off}, toasts: toasts.slice(),
                hook: MMR_HOOKS.n(),
            };

            // 3f. Pinned session blocks future heavy overloads (runsLast=20 at 256)
            const gBeforePin = MMR.n.gated;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 20});
            ltTwoStep();
            const blockedByPin = {
                heavyA: LT2.heavyA, up: LT2.up,
                pinned: MMR.n.pinned, dGated: MMR.n.gated - gBeforePin,
            };

            // 3g. UI.mmrBack=false unblocks the pin
            UI.mmrBack = false;
            const pBeforeOff = MMR.n.pinned;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 20});
            ltTwoStep();
            const pinDisabled = {heavyA: LT2.heavyA, dPinned: MMR.n.pinned - pBeforeOff};

            return {
                afterBase, afterOn, afterDrop, afterStop, manualOff,
                shortOff, rate14, rate15, rate17, floorEq, floorOver,
                backDisabled, bounced, blockedByPin, pinDisabled,
            };
        } finally {
            toast = origToast;
            NBE.on = sv.nbeOn; NBE.ready = sv.nbeReady; NBE.st = sv.nbeSt;
            NBT.on = sv.nbtOn; NBTA.runs = sv.nbta.runs; NBTA.was = sv.nbta.was;
            play.on = sv.playOn;
            if (sv.ltPlayBuf === undefined) delete UI.ltPlayBuf; else UI.ltPlayBuf = sv.ltPlayBuf;
            Object.assign(LT2, sv.lt2);
            MMR.on = sv.mmr.on; MMR.off = sv.mmr.off; MMR.last = sv.mmr.last;
            MMR.bad = sv.mmr.bad; MMR.pin = sv.mmr.pin; MMR.n = sv.mmr.n;
            for (const [k, v] of Object.entries(sv.ui)) {
                if (v === undefined) delete UI[k]; else UI[k] = v;
            }
        }
    })()""")
    ok(
        back_res['afterBase'] == {'last': 100, 'on': {'s': 0, 'o': 0}},
        'first nbTwoTick() establishes MMR.last baseline without counting a second',
        back_res['afterBase'],
    )
    ok(
        back_res['afterOn']['on'] == {'s': 10, 'o': 5} and back_res['afterOn']['onRate'] == 0.5,
        'nbTwoTick() wrapper accumulates Dual-buffer-ON overload rate into MMR.on (0.5/s)',
        back_res['afterOn'],
    )
    ok(
        back_res['afterDrop'] == {'last': 2, 'on': {'s': 10, 'o': 5}}
        and back_res['afterStop']['last'] == -1,
        'mmrTick re-baselines on counter drop and resets MMR.last=-1 when stopped',
        {'drop': back_res['afterDrop'], 'stop': back_res['afterStop']},
    )
    ok(
        back_res['manualOff']['on'] == {'s': 10, 'o': 5}
        and back_res['manualOff']['off'] == {'s': 0, 'o': 0}
        and not back_res['manualOff']['bad'],
        'manual Dual-buffer-off (!LT2.heavyA, s.on=false) is ignored by mmrTick',
        back_res['manualOff'],
    )
    ok(
        back_res['shortOff'] == {'s': 4, 'o': 40, 'bad': False},
        'fewer than 5 s with Dual buffer off never triggers MMR.bad even at 10 overloads/s',
        back_res['shortOff'],
    )
    ok(
        not back_res['rate14']['bad']
        and not back_res['rate15']['bad']
        and back_res['rate17']['bad']
        and back_res['rate17']['offRate'] == 1.714,
        'MMR.bad uses strict > 3*onRate (1.4 & 1.5 stay false, 1.714 sets bad=true)',
        {'r14': back_res['rate14'], 'r15': back_res['rate15'], 'r17': back_res['rate17']},
    )
    ok(
        not back_res['floorEq']['bad'] and back_res['floorOver']['bad'],
        'when onRate=0, MMR.bad uses strict > 1/s floor (1.0 stays false, 1.167 sets bad=true)',
        {'eq': back_res['floorEq'], 'over': back_res['floorOver']},
    )
    ok(
        back_res['backDisabled']['heavyA']
        and not back_res['backDisabled']['pin']
        and back_res['backDisabled']['backs'] == 0,
        'UI.mmrBack=false prevents Dual buffer bounce-back at Stop',
        back_res['backDisabled'],
    )
    ok(
        not back_res['bounced']['heavyA']
        and not back_res['bounced']['bad']
        and back_res['bounced']['pin']
        and back_res['bounced']['backs'] == 1
        and not back_res['bounced']['up']
        and not back_res['bounced']['down']
        and back_res['bounced']['clean'] == 0
        and back_res['bounced']['off'] == {'s': 0, 'o': 0}
        and any('Dual buffer is on again' in t for t in back_res['bounced']['toasts'])
        and back_res['bounced']['hook']['pin'] is True
        and back_res['bounced']['hook']['backs'] == 1,
        'at Stop, MMR.bad restores Dual buffer, pins session, clears state, and toasts',
        back_res['bounced'],
    )
    ok(
        not back_res['blockedByPin']['heavyA']
        and not back_res['blockedByPin']['up']
        and back_res['blockedByPin']['pinned'] == 1
        and back_res['blockedByPin']['dGated'] == 0,
        'pinned session blocks future Dual-buffer turn-off even with runsLast=20 (MMR.n.pinned++)',
        back_res['blockedByPin'],
    )
    ok(
        back_res['pinDisabled']['heavyA'] and back_res['pinDisabled']['dPinned'] == 0,
        'UI.mmrBack=false disables the session pin',
        back_res['pinDisabled'],
    )

    # --- 4. Piece 3: Automatic frame cap recovery (MMRC, frame0, mmrCheap, pr3DynGate) ---
    pg1.evaluate(
        """() => new Promise(res => {
            const deadline = performance.now() + 12000;
            const tick = () => {
                const k = AudioLab.run('dirty=true;if(typeof culWake==="function")culWake();MMRC.k');
                if (k >= 16 || performance.now() >= deadline) res();
                else requestAnimationFrame(tick);
            };
            requestAnimationFrame(tick);
        })"""
    )
    ring_live = J(R1, """(() => {
        const k0 = MMRC.k, i0 = MMRC.i;
        const n = Math.min(64, k0);
        const vals = Array.from(MMRC.d.subarray(0, n));
        const allFiniteNonNeg = vals.length >= 16 && vals.every(v => Number.isFinite(v) && v >= 0);
        return {k0, i0, idxMatch: i0 === (k0 & 63), allFiniteNonNeg};
    })()""")
    ok(
        ring_live['k0'] >= 16 and ring_live['idxMatch'] and ring_live['allFiniteNonNeg'],
        'live frame0 draws populate MMRC.d ring buffer (>=16 finite non-negative samples)',
        ring_live,
    )

    # Verify UI.mmrX=false stops frame0 from incrementing MMRC.k (even while frames actively draw)
    R1("UI.mmrX = false")
    k_paused0 = J(R1, "MMRC.k")
    frn_paused0 = J(R1, "FRN")
    pg1.evaluate(NUDGE_4_FRAMES)
    k_paused1 = J(R1, "MMRC.k")
    frn_paused1 = J(R1, "FRN")
    R1("delete UI.mmrX")
    pg1.evaluate(NUDGE_4_FRAMES)
    k_resumed = J(R1, "MMRC.k")
    ok(
        frn_paused1 > frn_paused0 and k_paused1 == k_paused0 and k_resumed > k_paused1,
        'UI.mmrX=false pauses MMRC frame0 timing collection while frames draw, and deleting it resumes',
        {'frn0': frn_paused0, 'frn1': frn_paused1, 'paused0': k_paused0, 'paused1': k_paused1, 'resumed': k_resumed},
    )

    # Direct mmrCheap() unit boundaries + end-to-end pr3DynGate() integration
    cap_res = J(R1, """(() => {
        const sv = {
            mmrc: {d: new Float32Array(MMRC.d), i: MMRC.i, k: MMRC.k, ups: MMRC.ups},
            pr3d: {...PR3D},
            fps: {real: FPS.real, hz: FPS.hz},
            mtc: window.MTC && MTC.cap ? {...MTC.cap} : null,
            ui: {fpsCap: UI.fpsCap, mmrX: UI.mmrX, mmrCap: UI.mmrCap, mtcCap: UI.mtcCap},
        };
        const fillRing = (val, count, outlier) => {
            MMRC.d.fill(99);
            const n = Math.min(64, count);
            for (let i = 0; i < n; i++) MMRC.d[i] = val;
            if (outlier != null && n > 0) MMRC.d[n - 1] = outlier;
            MMRC.k = count;
            MMRC.i = count & 63;
        };
        try {
            delete UI.mmrX; delete UI.mmrCap;
            MMRC.ups = 0;
            const vs60 = 1000 / 60; // 16.667 ms; 0.3 * vs60 * (2-1) = 5.0 ms

            // 4a. Direct mmrCheap unit boundaries
            fillRing(2.0, 16, 50.0);
            const n1False = mmrCheap({n: 1}, vs60);
            fillRing(2.0, 15, null);
            const k15False = mmrCheap({n: 2}, vs60);
            const upsBefore = MMRC.ups;

            // Median 2.0 < 5.0 despite a single 50 ms outlier -> true & ups++
            fillRing(2.0, 16, 50.0);
            const cheapWithOutlier = mmrCheap({n: 2}, vs60);
            const upsAfterCheap = MMRC.ups;

            // Median 5.1 >= 5.0 -> false & ups unchanged
            fillRing(5.1, 16, null);
            const costlyFalse = mmrCheap({n: 2}, vs60);
            const upsAfterCostly = MMRC.ups;

            // Ring wrap (k=80 > 64) reads all 64 slots
            fillRing(2.0, 80, 90.0);
            const wrapTrue = mmrCheap({n: 2}, vs60);

            // Larger step D.n=3 -> faster step is 2*vs60 (33.33 ms), 30% = 10.0 ms -> median 8.0 is cheap
            fillRing(8.0, 32, null);
            const n3Cheap = mmrCheap({n: 3}, vs60);
            const n2At8False = mmrCheap({n: 2}, vs60);

            // Switch offs
            fillRing(1.0, 32, null);
            UI.mmrCap = false;
            const capOffFalse = mmrCheap({n: 2}, vs60);
            delete UI.mmrCap; UI.mmrX = false;
            const xOffFalse = mmrCheap({n: 2}, vs60);
            delete UI.mmrX;

            // 4b. End-to-end pr3DynGate(now) at 120 Hz (nMax>=2, vs=8.333ms, 30% faster step=2.5ms)
            UI.fpsCap = -1;
            FPS.real = 120; FPS.hz = 120;
            const runGate = ({medianMs, cntPrev, latePrev, mmrCapOn, mtcCapOn, mtcCost}) => {
                if (mmrCapOn) delete UI.mmrCap; else UI.mmrCap = false;
                if (mtcCapOn) delete UI.mtcCap; else UI.mtcCap = false;
                if (window.MTC && MTC.cap) {
                    MTC.cap.c = mtcCost;
                    MTC.cap.n = 2;
                    MTC.cap.fail = 0;
                    MTC.cap.upT = 0;
                }
                fillRing(medianMs, 32, null);
                const ups0 = MMRC.ups;
                Object.assign(PR3D, {
                    n: 2, last: 15000 - 16.67, gt: -1, gv: true,
                    w0: 10000, cnt: cntPrev, late: latePrev,
                    okT: 10000, upT: 0, back: 4000, steps: 0, fps: 60,
                });
                const rv = pr3DynGate(15000);
                return {
                    rv, n: PR3D.n, steps: PR3D.steps, okT: PR3D.okT,
                    dUps: MMRC.ups - ups0, capCalm: MMR_HOOKS.n().capCalm,
                };
            };

            // sh = 2 / 20 = 0.10 (between 0.06 and 0.15)
            const gateClimb = runGate({medianMs: 1.5, cntPrev: 19, latePrev: 2, mmrCapOn: true, mtcCapOn: false, mtcCost: 2.0});
            const gateCapOff = runGate({medianMs: 1.5, cntPrev: 19, latePrev: 2, mmrCapOn: false, mtcCapOn: false, mtcCost: 2.0});
            const gateExpensive = runGate({medianMs: 3.0, cntPrev: 19, latePrev: 2, mmrCapOn: true, mtcCapOn: false, mtcCost: 2.0});
            // sh = 4 / 25 = 0.16 (> 0.15, <= 0.20)
            const gateTooLate = runGate({medianMs: 1.5, cntPrev: 24, latePrev: 4, mmrCapOn: true, mtcCapOn: false, mtcCost: 2.0});
            // Default combined MTC.cap (fitting 2.0 ms < 0.95*8.333 ms) + MMR
            const gateWithMtc = runGate({medianMs: 1.5, cntPrev: 19, latePrev: 2, mmrCapOn: true, mtcCapOn: true, mtcCost: 2.0});

            return {
                n1False, k15False, upsBefore,
                cheapWithOutlier, upsAfterCheap,
                costlyFalse, upsAfterCostly,
                wrapTrue, n3Cheap, n2At8False, capOffFalse, xOffFalse,
                gateClimb, gateCapOff, gateExpensive, gateTooLate, gateWithMtc,
            };
        } finally {
            MMRC.d.set(sv.mmrc.d); MMRC.i = sv.mmrc.i; MMRC.k = sv.mmrc.k; MMRC.ups = sv.mmrc.ups;
            Object.assign(PR3D, sv.pr3d);
            FPS.real = sv.fps.real; FPS.hz = sv.fps.hz;
            if (sv.mtc && window.MTC && MTC.cap) Object.assign(MTC.cap, sv.mtc);
            for (const [k, v] of Object.entries(sv.ui)) {
                if (v === undefined) delete UI[k]; else UI[k] = v;
            }
        }
    })()""")
    ok(
        not cap_res['n1False'] and not cap_res['k15False'] and cap_res['upsBefore'] == 0,
        'mmrCheap returns false when D.n<=1 or MMRC.k<16 without incrementing MMRC.ups',
        {'n1': cap_res['n1False'], 'k15': cap_res['k15False'], 'ups': cap_res['upsBefore']},
    )
    ok(
        cap_res['cheapWithOutlier']
        and cap_res['upsAfterCheap'] == 1
        and not cap_res['costlyFalse']
        and cap_res['upsAfterCostly'] == 1,
        'mmrCheap uses median (< 0.3*vs*(D.n-1)), ignores a single 50 ms outlier, and rejects 5.1 ms',
        {
            'cheap': cap_res['cheapWithOutlier'],
            'ups1': cap_res['upsAfterCheap'],
            'costly': cap_res['costlyFalse'],
            'ups2': cap_res['upsAfterCostly'],
        },
    )
    ok(
        cap_res['wrapTrue'] and cap_res['n3Cheap'] and not cap_res['n2At8False'],
        'mmrCheap handles ring wrap (k>64) and scales budget with D.n-1 (8 ms cheap at n=3, not n=2)',
        {'wrap': cap_res['wrapTrue'], 'n3': cap_res['n3Cheap'], 'n2': cap_res['n2At8False']},
    )
    ok(
        not cap_res['capOffFalse'] and not cap_res['xOffFalse'],
        'UI.mmrCap=false and UI.mmrX=false disable mmrCheap',
        {'capOff': cap_res['capOffFalse'], 'xOff': cap_res['xOffFalse']},
    )
    ok(
        cap_res['gateClimb']['n'] == 1
        and cap_res['gateClimb']['steps'] == 1
        and cap_res['gateClimb']['dUps'] == 1,
        'pr3DynGate climbs D.n 2 -> 1 at 10% late frames when median script time is cheap',
        cap_res['gateClimb'],
    )
    ok(
        cap_res['gateCapOff']['n'] == 2
        and cap_res['gateCapOff']['okT'] == 15000
        and cap_res['gateCapOff']['dUps'] == 0,
        'UI.mmrCap=false keeps the 6% calm limit (10% late resets okT and stays at D.n=2)',
        cap_res['gateCapOff'],
    )
    ok(
        cap_res['gateExpensive']['n'] == 2
        and cap_res['gateExpensive']['okT'] == 15000
        and cap_res['gateExpensive']['dUps'] == 0,
        'pr3DynGate keeps 6% limit when median script time >= 30% of faster step (stays at D.n=2)',
        cap_res['gateExpensive'],
    )
    ok(
        cap_res['gateTooLate']['n'] == 2
        and cap_res['gateTooLate']['okT'] == 15000
        and cap_res['gateTooLate']['dUps'] == 1,
        'even when frames are cheap, 16% late (>15%) resets okT and does not step up',
        cap_res['gateTooLate'],
    )
    ok(
        cap_res['gateWithMtc']['n'] == 1 and cap_res['gateWithMtc']['steps'] == 1,
        'pr3DynGate climbs D.n 2 -> 1 at 10% late frames through combined default MTC.cap + MMR',
        cap_res['gateWithMtc'],
    )

    ok(len(logs1) == 0, 'Run 1 zero console/page errors', logs1)
    ctx1.close()

    # =========================================================================
    # Run 2: Boot with UI.mmrX=false (master kill switch)
    # =========================================================================
    print('=== Run 2: Boot with UI.mmrX=false ===', flush=True)
    ctx2, pg2, logs2, R2 = open_ctx(
        b,
        root,
        [make_ui_init('mmr_r2', {"mmrX": False})],
    )
    pg2.evaluate(NUDGE_4_FRAMES)
    r2 = J(R2, """(() => {
        const sv = {
            nbeOn: NBE.on, nbeReady: NBE.ready, nbeSt: NBE.st,
            nbtOn: NBT.on, playOn: play.on, ltPlayBuf: UI.ltPlayBuf,
            lt2: {pbA: LT2.pbA, heavyA: LT2.heavyA, up: LT2.up, down: LT2.down, clean: LT2.clean, runsLast: LT2.runsLast},
        };
        const origToast = toast;
        toast = () => {};
        try {
            const onFlags = [mmrOn('Gate'), mmrOn('Back'), mmrOn('Cap')];
            const frn = FRN, k0 = MMRC.k, ups0 = MMRC.ups;
            const hookBefore = MMR_HOOKS.n();

            // mmrTick is a no-op with UI.mmrX=false
            NBE.on = true; NBE.ready = true; play.on = true;
            LT2.heavyA = false; NBT.on = true;
            NBE.st = {twoBuf: {on: true, state: 'run', liveRuns: 10}};
            mmrTick();
            NBE.st.twoBuf.liveRuns = 25;
            mmrTick();

            // ltTwoStep does not gate runsLast=1 at 256
            play.on = false; UI.ltPlayBuf = -1;
            Object.assign(LT2, {pbA: 256, heavyA: false, up: true, runsLast: 1});
            ltTwoStep();
            const ungatedHeavy = LT2.heavyA;
            const hookAfter = MMR_HOOKS.n();
            return {onFlags, frn, k0, ups0, hookBefore, hookAfter, ungatedHeavy};
        } finally {
            toast = origToast;
            NBE.on = sv.nbeOn; NBE.ready = sv.nbeReady; NBE.st = sv.nbeSt;
            NBT.on = sv.nbtOn; play.on = sv.playOn;
            if (sv.ltPlayBuf === undefined) delete UI.ltPlayBuf; else UI.ltPlayBuf = sv.ltPlayBuf;
            Object.assign(LT2, sv.lt2);
        }
    })()""")
    ok(r2['onFlags'] == [False, False, False], 'Run 2: mmrOn returns false for all pieces', r2['onFlags'])
    ok(r2['frn'] > 0 and r2['k0'] == 0 and r2['ups0'] == 0, 'Run 2: MMRC collects zero frame samples across live frames with UI.mmrX=false', r2)
    expected_zero = {
        'pin': False, 'bad': False, 'onRate': 0, 'offRate': 0,
        'gated': 0, 'backs': 0, 'pinned': 0, 'capCalm': 0,
    }
    ok(
        r2['hookBefore'] == expected_zero and r2['hookAfter'] == expected_zero,
        'Run 2: MMR_HOOKS.n() stays all-zero even after mmrTick and ltTwoStep calls',
        {'before': r2['hookBefore'], 'after': r2['hookAfter']},
    )
    ok(
        r2['ungatedHeavy'],
        'Run 2: ltTwoStep runs un-gated with UI.mmrX=false (runsLast=1 sets heavyA=true)',
        r2['ungatedHeavy'],
    )
    ok(len(logs2) == 0, 'Run 2 zero console/page errors', logs2)
    ctx2.close()
    b.close()

print(f"\nRESULT: {N[0] - len(FAIL)}/{N[0]} passed, {len(FAIL)} failed", flush=True)
if FAIL:
    print("FAILED:", FAIL)
    sys.exit(1)
