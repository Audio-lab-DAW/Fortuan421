#!/usr/bin/env python3
# for: task GEM-81
# target: task OMT (14 Dec 2026): main-thread cost & background rules (UI.omtLsp one-room LSP_HOOKS.touch/clfFlash, UI.omtCap 1.5% fader-cap relight threshold & 400 ms rest pass, UI.omtUvp 20x uvPPaint backoff capped at 5 s, UI.omtIv 30 fps drawIV gate under PR4 load, UI.omtBg behind-window 30 fps from last frame & heavy-frame free refresh via MTC.cap.c, UI.omtGate AO.pcu.g drain when AO.gate is shut, and OMT_HOOKS API)
"""Task OMT (main-thread cost on older Macs and background frame-rate rules):
   - Run 1 — Default boot (all 6 OMT switches on by default, pm=3, xlt=false, fpsCap=-1):
     * Presence & API:
       window.OMT_HOOKS exposes live state st (OMT: la, t, v, cap Set, capT, n) and n()
       returning an isolated shallow copy of {capSkip, capLit, uvpWait, ivSkip, bgSkip,
       bgRun, gate}. omtOn(k) returns true for Lsp, Cap, Uvp, Iv, Bg, Gate.
       window.LSP_TOUCH_OLD === false, window.LSP_TOUCH_ALL === false, and
       window.omtCapSkip is bound for lspLight().
     * Piece 1 (UI.omtLsp — one-room relight on LSP_HOOKS.touch(el) & clfFlash()):
       With Mixer open and LSP rooms (#tr, #fxin, #hdrin, #ptabs, #mixWin .mxs) ready:
       - LSP_HOOKS.touch(#mBtn) marks ONLY #tr hot=true (leaving #fxin, #hdrin, #ptabs,
         #mixWin .mxs hot=false).
       - clfFlash() applies clfA/clfB + #clfHalo + dataset.lspBoost and marks ONLY #tr
         hot=true.
       - Dispatching animationend on #clfHalo clears clfA/clfB & dataset.lspBoost and
         marks ONLY #tr hot=true.
       - LSP_HOOKS.touch() (no arg) and LSP_HOOKS.touch(document.body) fall back to
         relighting all rooms.
       - UI.omtLsp = false sets window.LSP_TOUCH_ALL = true so LSP_HOOKS.touch(#mBtn)
         relights all rooms again.
     * Piece 2 (UI.omtCap — 1.5% fader-cap threshold & 400 ms rest pass):
       With UI.mxoCap = false to isolate OMT's own gate from MXO's 1 s Mixer throttle:
       - Direct omtCapSkip(cap, room) contract: initial call allows (false, capLit+1),
         moves < 1.5% skip (true, capSkip+1, queued in OMT.cap, baseline preserved),
         moves >= 1.5% allow (false, capLit+1, baseline updated), and style-template
         changes allow (false, capLit+1).
       - 400 ms rest pass (omtCapRest): after a skipped move, OMT.cap stays non-empty at
         100 ms; by 550 ms OMT.cap drains to 0, cap._omtCap resets to null, room.flatDirty
         is set, and LSP_HOOKS.touch(cap) fires for that cap's room only.
       - Real DOM MutationObserver integration through lspWatch: mutating a Mixer fader
         cap (.mx .fv>i) by < 1.5% increments capSkip and keeps #mixWin .mxs hot=false;
         after the 400 ms rest pass drains it, mutating by >= 1.5% increments capLit and
         marks #mixWin .mxs hot=true immediately.
       - UI.omtCap = false bypasses omtCapSkip (returns false without incrementing
         capSkip or capLit).
     * Piece 3 (UI.omtUvp — glass page copy 20x backoff capped at 5000 ms):
       With UI.mbkUvp = false to isolate OMT's own uvPPaint wrapper:
       - When 20 * ms <= UVP.dt, uvpWait does not increment and T.t is not pushed ahead.
       - When 20 * ms > UVP.dt, uvpWait increments by 1 and T.t advances into the future
         within the 5000 ms cap.
       - When play.on is true, OMT compares against UVP.dtPlay (not UVP.dt).
       - UI.omtUvp = false disables the backoff (uvpWait unchanged, T.t not pushed ahead).
     * Piece 4 (UI.omtIv — drawIV 30 fps rate gate under PR4 load):
       With UI.xlt = false and UI.pr4Lo = true:
       - While PR4.on is false, repeated drawIV() calls never increment ivSkip.
       - While PR4.on is true (PR4.e = 35 so pr4Loop keeps it active), 1st drawIV() runs,
         immediate 2nd & 3rd skip (ivSkip +2); after 45 ms (> 30 ms), next runs and
         immediate follow-up skips (ivSkip +1).
       - UI.omtIv = false stops drawIV() skipping even while PR4.on is true.
     * Piece 5 (UI.omtBg — behind-window 30 fps from last frame + heavy-frame free refresh):
       With UI.xlt = false:
       - When BGR.on is false, pr3DynGate delegates without touching bgRun/bgSkip.
       - When BGR.on is true at 60 Hz with light MTC.cap.c (10 ms): first call runs,
         same-timestamp call returns cached value without double-counting, +16.67 ms skips,
         +33.34 ms runs, and a late +40 ms frame resumes 30 fps from its own timestamp
         (never halving to 15 fps).
       - When MTC.cap.c = 30 ms (> per * 0.8 = 26.67 ms): +33.34 ms skips to leave a free
         refresh (c + vs = 46.67 ms), and +50 ms runs.
       - Extreme MTC.cap.c = 5000 ms is clamped to 1000 ms (+950 ms skips, +1000 ms runs).
       - At 120 Hz (per = 33.33 ms, vs = 8.33 ms): +8.33/+16.67/+25 ms skip, +33.34 ms runs.
       - UI.omtBg = false delegates to BGR without incrementing bgRun/bgSkip.
     * Piece 6 (UI.omtGate — AO.pcu.g drains cleanly while AO.gate is shut):
       - When AO.gate is false, AO.pcu.g does not increment gate.
       - When AO.gate is true and pr3DynGate would otherwise skip (BGR.on), AO.pcu.g
         returns false (let pcuFire drain into AO.q without re-requesting nraf) and
         increments gate by 1.
       - UI.omtGate = false falls through to the underlying gate (returns true, gate
         counter unchanged).
   - Run 2 — Boot with all 6 OMT switches disabled (omtLsp..omtGate = false):
     * OMT_HOOKS exists, omtOn(k) is false for all 6 keys, window.LSP_TOUCH_ALL is true,
       all counters start at 0, and every one of the 6 bypasses holds after boot.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskOMT.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'window.OMT_HOOKS=' not in SRC or 'function omtCapSkip(' not in SRC:
    print('task OMT (main-thread cost & background rules) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_4_FRAMES = (
    "()=>new Promise(res=>{let n=4;const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)})"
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


def J_async(pg, expr):
    return json.loads(pg.evaluate("async c => JSON.stringify(await AudioLab.run(c))", expr))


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
        "mxs": {"cab": False},
        "xlt": False,
        "pm": 3,
        "fpsCap": -1,
        "pr4Lo": True,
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
        "'typeof window.OMT_HOOKS===\"object\"&&typeof window.LSP_HOOKS===\"object\"&&typeof omtCapSkip===\"function\"&&typeof pr3DynGate===\"function\"&&typeof openMixer===\"function\"&&typeof clfFlash===\"function\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1000)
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


def prepare_workspace(pg, R):
    R(
        """(() => {
          try { pmSetStop(3); } catch (e) {}
          document.body.classList.remove('fxmin', 'xltNoL');
          UI.xlt = false;
          UI.fpsCap = -1;
          UI.pr4Lo = true;
          if (!S.tracks.length) {
            S.tracks.push(mkTrack('inst', 'acid', 'OMT 1'));
          }
          const t0 = S.tracks[0];
          selT = t0.id;
          renderFx();
          openMixer();
          const w = document.getElementById('mixWin');
          if (w) {
            w.style.width = '760px';
            w.style.height = '540px';
          }
          renderMixer();
          mxFit();
          if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh();
        })()"""
    )
    pg.evaluate(WAIT_4_FRAMES)
    pg.wait_for_timeout(150)
    R("if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh()")
    pg.evaluate(WAIT_4_FRAMES)
    pg.wait_for_timeout(120)


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (all 6 OMT switches enabled)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('omt1')])
            try:
                # 1. Presence, OMT_HOOKS API, and defaults
                api = J(
                    R1,
                    """(() => {
                      const H = window.OMT_HOOKS;
                      const snap1 = H ? H.n() : null;
                      if (snap1) snap1.capSkip = 999999;
                      const snap2 = H ? H.n() : null;
                      const keys = ['Lsp', 'Cap', 'Uvp', 'Iv', 'Bg', 'Gate'];
                      const onMap = {};
                      for (const k of keys) onMap[k] = omtOn(k);
                      return {
                        hasHooks: !!H && typeof H.n === 'function' && H.st === OMT,
                        capIsSet: !!(H && H.st && H.st.cap instanceof Set),
                        counterKeys: snap2 ? Object.keys(snap2).sort() : [],
                        copyIsolated: !!(snap2 && snap2.capSkip !== 999999),
                        onMap,
                        touchOld: window.LSP_TOUCH_OLD,
                        touchAll: window.LSP_TOUCH_ALL,
                        winCapSkip: typeof window.omtCapSkip === 'function'
                      };
                    })()""",
                )
                ok(
                    api['hasHooks']
                    and api['capIsSet']
                    and api['copyIsolated']
                    and api['counterKeys'] == ['bgRun', 'bgSkip', 'capLit', 'capSkip', 'gate', 'ivSkip', 'uvpWait'],
                    'OMT_HOOKS exposes live OMT state (cap Set) and isolated n() counter snapshot with all 7 counters',
                    api,
                )
                ok(
                    all(api['onMap'].values())
                    and api['touchOld'] is False
                    and api['touchAll'] is False
                    and api['winCapSkip'],
                    'All 6 OMT switches default ON, LSP_TOUCH_OLD/ALL are false, and window.omtCapSkip is bound',
                    api,
                )

                prepare_workspace(pg1, R1)

                # 2. Piece 1: UI.omtLsp (one-room relight via LSP_HOOKS.touch & clfFlash)
                lsp1 = J(
                    R1,
                    """(() => {
                      const sels = ['#tr', '#fxin', '#hdrin', '#ptabs', '#mixWin .mxs'];
                      const rooms = {};
                      for (const s of sels) rooms[s] = LSP_HOOKS.roomOf(s);
                      const clearHot = () => { for (const s of sels) if (rooms[s]) rooms[s].hot = false; };
                      const readHot = () => {
                        const o = {};
                        for (const s of sels) o[s] = !!(rooms[s] && rooms[s].hot);
                        return o;
                      };
                      const m = document.getElementById('mBtn');
                      const savedOmtLsp = UI.omtLsp;
                      try {
                        delete UI.omtLsp;
                        // (a) LSP_HOOKS.touch(mBtn) lights only #tr
                        clearHot();
                        LSP_HOOKS.touch(m);
                        const afterTouchBtn = readHot();

                        // (b) clfFlash() lights only #tr and sets clfA/clfB + #clfHalo + lspBoost
                        clearHot();
                        clfFlash();
                        const afterFlash = readHot();
                        const flashCls = !!(m && (m.classList.contains('clfA') || m.classList.contains('clfB')));
                        const halo = m ? m.querySelector('#clfHalo') : null;
                        const boostOn = !!(m && m.dataset.lspBoost);

                        // (c) animationend on #clfHalo clears flash classes and lights only #tr
                        clearHot();
                        if (halo) halo.dispatchEvent(new Event('animationend', { bubbles: true }));
                        const afterEnd = readHot();
                        const clearedCls = !!(m && !m.classList.contains('clfA') && !m.classList.contains('clfB'));
                        const clearedBoost = !!(m && !('lspBoost' in m.dataset));

                        // (d) touch() with no arg and touch(document.body) fall back to all rooms
                        clearHot();
                        LSP_HOOKS.touch();
                        const afterTouchAll = readHot();
                        clearHot();
                        LSP_HOOKS.touch(document.body);
                        const afterTouchBody = readHot();

                        // (e) UI.omtLsp = false sets LSP_TOUCH_ALL = true and relights all rooms
                        UI.omtLsp = false;
                        const touchAllFlag = window.LSP_TOUCH_ALL;
                        clearHot();
                        LSP_HOOKS.touch(m);
                        const afterOff = readHot();

                        return {
                          hasRooms: sels.every(s => !!rooms[s]),
                          afterTouchBtn,
                          afterFlash,
                          flashCls,
                          hasHalo: !!halo,
                          boostOn,
                          afterEnd,
                          clearedCls,
                          clearedBoost,
                          afterTouchAll,
                          afterTouchBody,
                          touchAllFlag,
                          afterOff
                        };
                      } finally {
                        if (savedOmtLsp === undefined) delete UI.omtLsp;
                        else UI.omtLsp = savedOmtLsp;
                      }
                    })()""",
                )
                ok(
                    lsp1['hasRooms']
                    and lsp1['afterTouchBtn']['#tr'] is True
                    and not lsp1['afterTouchBtn']['#fxin']
                    and not lsp1['afterTouchBtn']['#hdrin']
                    and not lsp1['afterTouchBtn']['#ptabs']
                    and not lsp1['afterTouchBtn']['#mixWin .mxs'],
                    'UI.omtLsp: LSP_HOOKS.touch(#mBtn) marks only #tr hot (leaves #fxin, #hdrin, #ptabs, Mixer untouched)',
                    lsp1['afterTouchBtn'],
                )
                ok(
                    lsp1['flashCls']
                    and lsp1['hasHalo']
                    and lsp1['boostOn']
                    and lsp1['afterFlash']['#tr'] is True
                    and not lsp1['afterFlash']['#fxin']
                    and not lsp1['afterFlash']['#hdrin']
                    and lsp1['clearedCls']
                    and lsp1['clearedBoost']
                    and lsp1['afterEnd']['#tr'] is True
                    and not lsp1['afterEnd']['#fxin']
                    and not lsp1['afterEnd']['#hdrin'],
                    'UI.omtLsp: clfFlash() and #clfHalo animationend both relight only #tr',
                    {'afterFlash': lsp1['afterFlash'], 'afterEnd': lsp1['afterEnd']},
                )
                ok(
                    all(lsp1['afterTouchAll'].values()) and all(lsp1['afterTouchBody'].values()),
                    'LSP_HOOKS.touch() with no element or outside-room element falls back to relighting all rooms',
                    {'noArg': lsp1['afterTouchAll'], 'body': lsp1['afterTouchBody']},
                )
                ok(
                    lsp1['touchAllFlag'] is True and all(lsp1['afterOff'].values()),
                    'UI.omtLsp = false sets LSP_TOUCH_ALL = true and restores all-room relight on LSP_HOOKS.touch(#mBtn)',
                    {'flag': lsp1['touchAllFlag'], 'afterOff': lsp1['afterOff']},
                )

                # 3. Piece 2: UI.omtCap (1.5% fader-cap threshold, 400 ms rest pass, lspWatch integration)
                cap_direct = J(
                    R1,
                    """(() => {
                      const savedMxo = UI.mxoCap, savedOmt = UI.omtCap;
                      const cap = document.querySelector('#mixWin .mxs .mx:not(.master) .fv > i');
                      const room = LSP_HOOKS.roomOf('#mixWin .mxs');
                      if (!cap || !room) return { ready: false };
                      const savedStyle = cap.getAttribute('style') || '';
                      try {
                        UI.mxoCap = false;
                        delete UI.omtCap;
                        clearTimeout(OMT.capT);
                        OMT.cap.clear();
                        cap._omtCap = null;
                        const n0 = OMT_HOOKS.n();

                        cap.setAttribute('style', 'height:50%');
                        const r0 = omtCapSkip(cap, room); // first call: allow
                        const base0 = cap._omtCap ? { s: cap._omtCap.s, v: cap._omtCap.v.slice() } : null;

                        cap.setAttribute('style', 'height:51.0%'); // delta 1.0 < 1.5 -> skip
                        const r1 = omtCapSkip(cap, room);
                        const base1 = cap._omtCap ? cap._omtCap.v.slice() : null;
                        const capSize1 = OMT.cap.size;

                        cap.setAttribute('style', 'height:51.4%'); // delta 1.4 from 50 < 1.5 -> skip
                        const r2 = omtCapSkip(cap, room);

                        cap.setAttribute('style', 'height:52.0%'); // delta 2.0 >= 1.5 -> allow
                        const r3 = omtCapSkip(cap, room);
                        const base3 = cap._omtCap ? cap._omtCap.v.slice() : null;

                        cap.setAttribute('style', 'height:52.1%;opacity:1'); // template change -> allow
                        const r4 = omtCapSkip(cap, room);

                        const nMid = OMT_HOOKS.n();

                        // Off switch: UI.omtCap = false
                        UI.omtCap = false;
                        cap.setAttribute('style', 'height:52.15%;opacity:1'); // tiny 0.05 move
                        const rOff = omtCapSkip(cap, room);
                        const nOff = OMT_HOOKS.n();

                        clearTimeout(OMT.capT);
                        OMT.cap.clear();
                        return {
                          ready: true,
                          r0, r1, r2, r3, r4, rOff,
                          base0, base1, base3, capSize1,
                          dSkip: nMid.capSkip - n0.capSkip,
                          dLit: nMid.capLit - n0.capLit,
                          offDeltaSkip: nOff.capSkip - nMid.capSkip,
                          offDeltaLit: nOff.capLit - nMid.capLit
                        };
                      } finally {
                        cap.setAttribute('style', savedStyle);
                        cap._omtCap = null;
                        if (savedMxo === undefined) delete UI.mxoCap; else UI.mxoCap = savedMxo;
                        if (savedOmt === undefined) delete UI.omtCap; else UI.omtCap = savedOmt;
                      }
                    })()""",
                )
                ok(
                    cap_direct['ready']
                    and cap_direct['r0'] is False
                    and cap_direct['r1'] is True
                    and cap_direct['r2'] is True
                    and cap_direct['r3'] is False
                    and cap_direct['r4'] is False
                    and cap_direct['base0'] is not None
                    and cap_direct['base0']['v'] == [50]
                    and cap_direct['base1'] == [50]
                    and cap_direct['base3'] == [52]
                    and cap_direct['capSize1'] >= 1
                    and cap_direct['dSkip'] == 2
                    and cap_direct['dLit'] == 3,
                    'UI.omtCap: omtCapSkip allows initial/large (>=1.5%)/structural moves and skips <1.5% moves while preserving baseline',
                    cap_direct,
                )
                ok(
                    cap_direct['rOff'] is False
                    and cap_direct['offDeltaSkip'] == 0
                    and cap_direct['offDeltaLit'] == 0,
                    'UI.omtCap = false bypasses omtCapSkip without incrementing capSkip or capLit',
                    {'rOff': cap_direct['rOff'], 'dSkip': cap_direct['offDeltaSkip'], 'dLit': cap_direct['offDeltaLit']},
                )

                # Piece 2b: 400 ms rest pass (omtCapRest) + real lspWatch MutationObserver integration
                R1(
                    """(() => {
                      window.__omtRestSpy = { calls: [], flatDirtyAtTouch: [], orig: LSP_HOOKS.touch };
                      LSP_HOOKS.touch = function(el) {
                        const r = LSP_HOOKS.roomOf('#mixWin .mxs');
                        window.__omtRestSpy.calls.push(el ? el.tagName + ':' + (el.parentElement ? el.parentElement.className : '') : 'none');
                        window.__omtRestSpy.flatDirtyAtTouch.push(!!(r && r.flatDirty));
                        return window.__omtRestSpy.orig.apply(this, arguments);
                      };
                      UI.mxoCap = false;
                      delete UI.omtCap;
                    })()"""
                )
                pg1.evaluate(WAIT_4_FRAMES)
                cap_obs1 = J_async(
                    pg1,
                    """(async () => {
                      const cap = document.querySelector('#mixWin .mxs .mx:not(.master) .fv > i');
                      const rMx = LSP_HOOKS.roomOf('#mixWin .mxs');
                      const rFx = LSP_HOOKS.roomOf('#fxin');
                      clearTimeout(OMT.capT);
                      OMT.cap.clear();
                      cap._omtCap = null;
                      window.__omtRestSpy.calls = [];
                      window.__omtRestSpy.flatDirtyAtTouch = [];
                      rMx.hot = false;
                      rFx.hot = false;
                      const n0 = OMT_HOOKS.n();

                      // First DOM mutation -> baseline established, lspWatch marks #mixWin .mxs hot
                      cap.style.height = '40%';
                      await Promise.resolve();
                      await Promise.resolve();
                      const hotAfterFirst = rMx.hot;
                      const n1 = OMT_HOOKS.n();

                      // Small DOM mutation (+0.8% < 1.5%) -> lspWatch skips relight, queues rest pass
                      rMx.hot = false;
                      rMx.flatDirty = false;
                      rFx.hot = false;
                      cap.style.height = '40.8%';
                      await Promise.resolve();
                      await Promise.resolve();
                      const hotAfterSmall = rMx.hot;
                      const n2 = OMT_HOOKS.n();
                      return {
                        hotAfterFirst,
                        dLit1: n1.capLit - n0.capLit,
                        hotAfterSmall,
                        dSkip2: n2.capSkip - n1.capSkip,
                        capSizeQueued: OMT.cap.size
                      };
                    })()""",
                )
                ok(
                    cap_obs1['hotAfterFirst'] is True
                    and cap_obs1['dLit1'] >= 1
                    and cap_obs1['hotAfterSmall'] is False
                    and cap_obs1['dSkip2'] >= 1
                    and cap_obs1['capSizeQueued'] >= 1,
                    'UI.omtCap + lspWatch: first fader mutation lights Mixer room, <1.5% mutation is suppressed and queued for rest',
                    cap_obs1,
                )

                # Still pending at 120 ms, drained & touched after 550 ms total
                pg1.wait_for_timeout(120)
                cap_mid = J(R1, "({ capSize: OMT.cap.size, spyCount: window.__omtRestSpy.calls.length })")
                pg1.wait_for_timeout(430)
                cap_after_rest = J_async(
                    pg1,
                    """(async () => {
                      const cap = document.querySelector('#mixWin .mxs .mx:not(.master) .fv > i');
                      const rMx = LSP_HOOKS.roomOf('#mixWin .mxs');
                      const capSizeAfter = OMT.cap.size;
                      const baselineCleared = cap._omtCap === null;
                      const spyCalls = window.__omtRestSpy.calls.slice();
                      const flatDirtyFlags = window.__omtRestSpy.flatDirtyAtTouch.slice();

                      // Large move after rest triggers immediate relight again
                      rMx.hot = false;
                      const nBefore = OMT_HOOKS.n();
                      cap.style.height = '48%';
                      await Promise.resolve();
                      await Promise.resolve();
                      const hotAfterLarge = rMx.hot;
                      const nAfter = OMT_HOOKS.n();

                      // Restore spy and switch
                      LSP_HOOKS.touch = window.__omtRestSpy.orig;
                      delete window.__omtRestSpy;
                      delete UI.mxoCap;
                      return {
                        capSizeAfter,
                        baselineCleared,
                        spyCalls,
                        flatDirtyFlags,
                        hotAfterLarge,
                        dLitLarge: nAfter.capLit - nBefore.capLit
                      };
                    })()""",
                )
                ok(
                    cap_mid['capSize'] >= 1
                    and cap_mid['spyCount'] == 0
                    and cap_after_rest['capSizeAfter'] == 0
                    and cap_after_rest['baselineCleared'] is True
                    and any('I:fv' in c for c in cap_after_rest['spyCalls'])
                    and any(cap_after_rest['flatDirtyFlags']),
                    'UI.omtCap: 400 ms rest pass waits past 120 ms, then drains OMT.cap, clears _omtCap, sets flatDirty, and calls LSP_HOOKS.touch(cap)',
                    {'mid': cap_mid, 'after': cap_after_rest},
                )
                ok(
                    cap_after_rest['hotAfterLarge'] is True and cap_after_rest['dLitLarge'] >= 1,
                    'UI.omtCap + lspWatch: post-rest fader move relights #mixWin .mxs immediately',
                    {'hotAfterLarge': cap_after_rest['hotAfterLarge'], 'dLitLarge': cap_after_rest['dLitLarge']},
                )

                # 4. Piece 3: UI.omtUvp (20x uvPPaint backoff capped at 5000 ms, dt vs dtPlay, off switch)
                uvp_res = J(
                    R1,
                    """(() => {
                      const savedDt = UVP.dt, savedDtPlay = UVP.dtPlay, savedPlay = play.on;
                      const savedMbk = UI.mbkUvp, savedOmt = UI.omtUvp;
                      const box = document.createElement('div');
                      box.id = 'omtUvpBox';
                      box.style.cssText = 'position:fixed;left:0;top:0;width:220px;height:60px;background:#223;color:#eee;opacity:0.05;pointer-events:none;z-index:1;overflow:hidden;font:11px sans-serif';
                      let html = '';
                      for (let i = 0; i < 200; i++) html += '<span>x</span>';
                      box.innerHTML = html;
                      document.body.appendChild(box);
                      try {
                        UI.mbkUvp = false;
                        delete UI.omtUvp;
                        const T = { k: 'omtTest', el: box, R: [0, 0, 220, 60] };

                        // (a) Fast paint relative to UVP.dt (10000 ms): no backoff
                        play.on = false;
                        UVP.dt = 10000;
                        const n0 = OMT_HOOKS.n().uvpWait;
                        uvPPaint(T);
                        const afterA = performance.now();
                        const nA = OMT_HOOKS.n().uvpWait;
                        const tA_le_now = T.t <= afterA + 2;

                        // (b) Slow paint relative to UVP.dt (0.01 ms): backoff pushes T.t ahead & increments uvpWait
                        UVP.dt = 0.01;
                        const beforeB = performance.now();
                        uvPPaint(T);
                        const afterB = performance.now();
                        const nB = OMT_HOOKS.n().uvpWait;
                        const tB_ahead = T.t > beforeB;
                        const tB_capped = T.t <= afterB + 5001;

                        // (c) play.on = true uses UVP.dtPlay (high dtPlay -> no backoff; low dtPlay -> backoff)
                        play.on = true;
                        UVP.dt = 0.01;
                        UVP.dtPlay = 10000;
                        uvPPaint(T);
                        const nC1 = OMT_HOOKS.n().uvpWait;
                        UVP.dtPlay = 0.01;
                        uvPPaint(T);
                        const nC2 = OMT_HOOKS.n().uvpWait;

                        // (d) Off switch: UI.omtUvp = false
                        play.on = false;
                        UVP.dt = 0.01;
                        UI.omtUvp = false;
                        uvPPaint(T);
                        const afterD = performance.now();
                        const nD = OMT_HOOKS.n().uvpWait;
                        const tD_le_now = T.t <= afterD + 2;

                        return {
                          hasCv: !!(T.cv && T.cv.width > 0 && T.cv.height > 0),
                          dA: nA - n0,
                          tA_le_now,
                          dB: nB - nA,
                          tB_ahead,
                          tB_capped,
                          dC1: nC1 - nB,
                          dC2: nC2 - nC1,
                          dD: nD - nC2,
                          tD_le_now
                        };
                      } finally {
                        box.remove();
                        UVP.dt = savedDt;
                        UVP.dtPlay = savedDtPlay;
                        play.on = savedPlay;
                        if (savedMbk === undefined) delete UI.mbkUvp; else UI.mbkUvp = savedMbk;
                        if (savedOmt === undefined) delete UI.omtUvp; else UI.omtUvp = savedOmt;
                      }
                    })()""",
                )
                ok(
                    uvp_res['hasCv']
                    and uvp_res['dA'] == 0
                    and uvp_res['tA_le_now']
                    and uvp_res['dB'] == 1
                    and uvp_res['tB_ahead']
                    and uvp_res['tB_capped'],
                    'UI.omtUvp: uvPPaint skips backoff when 20*ms <= UVP.dt and advances T.t (capped <= 5 s) when 20*ms > UVP.dt',
                    uvp_res,
                )
                ok(
                    uvp_res['dC1'] == 0
                    and uvp_res['dC2'] == 1
                    and uvp_res['dD'] == 0
                    and uvp_res['tD_le_now'],
                    'UI.omtUvp: uses UVP.dtPlay while playing and disables cleanly when UI.omtUvp = false',
                    uvp_res,
                )

                # 5. Piece 4: UI.omtIv (drawIV 30 fps gate under PR4 load)
                iv_fast = J(
                    R1,
                    """(() => {
                      const savedOn = PR4.on, savedE = PR4.e, savedLo = UI.pr4Lo, savedIv = UI.omtIv;
                      try {
                        UI.xlt = false;
                        UI.pr4Lo = true;
                        delete UI.omtIv;
                        PR4.on = false;
                        PR4.e = 14;
                        delete PR4.l.omtIv;
                        const n0 = OMT_HOOKS.n().ivSkip;
                        drawIV(); drawIV(); drawIV();
                        const nFast = OMT_HOOKS.n().ivSkip;

                        // Now simulate struggling page (PR4.e = 35 keeps PR4.on true across frames)
                        PR4.e = 35;
                        PR4.on = true;
                        delete PR4.l.omtIv;
                        drawIV(); // allowed (sets PR4.l.omtIv)
                        const n1 = OMT_HOOKS.n().ivSkip;
                        drawIV(); // skipped
                        drawIV(); // skipped
                        const n2 = OMT_HOOKS.n().ivSkip;
                        return {
                          dFast: nFast - n0,
                          dFirstSlow: n1 - nFast,
                          dBurstSlow: n2 - n1,
                          pr4Active: pr4S()
                        };
                      } finally {
                        // Keep PR4.on/PR4.e active for the 45 ms wait check right below
                        if (savedLo === undefined) delete UI.pr4Lo; else UI.pr4Lo = savedLo;
                        if (savedIv === undefined) delete UI.omtIv; else UI.omtIv = savedIv;
                      }
                    })()""",
                )
                pg1.wait_for_timeout(45)
                iv_after_wait = J(
                    R1,
                    """(() => {
                      try {
                        PR4.e = 35;
                        PR4.on = true;
                        const nBefore = OMT_HOOKS.n().ivSkip;
                        drawIV(); // > 30 ms elapsed -> allowed
                        const nAfterRun = OMT_HOOKS.n().ivSkip;
                        drawIV(); // immediate follow-up -> skipped
                        const nAfterSkip = OMT_HOOKS.n().ivSkip;

                        // Off switch: UI.omtIv = false
                        UI.omtIv = false;
                        drawIV(); drawIV(); drawIV();
                        const nOff = OMT_HOOKS.n().ivSkip;
                        return {
                          dAfterWaitRun: nAfterRun - nBefore,
                          dAfterWaitSkip: nAfterSkip - nAfterRun,
                          dOff: nOff - nAfterSkip
                        };
                      } finally {
                        PR4.on = false;
                        PR4.e = 16;
                        delete UI.omtIv;
                      }
                    })()""",
                )
                ok(
                    iv_fast['pr4Active'] is True
                    and iv_fast['dFast'] == 0
                    and iv_fast['dFirstSlow'] == 0
                    and iv_fast['dBurstSlow'] == 2,
                    'UI.omtIv: drawIV runs freely when PR4 is off, and caps bursts to 30 ms when PR4 is active',
                    iv_fast,
                )
                ok(
                    iv_after_wait['dAfterWaitRun'] == 0
                    and iv_after_wait['dAfterWaitSkip'] == 1
                    and iv_after_wait['dOff'] == 0,
                    'UI.omtIv: drawIV resumes after >30 ms, re-gates immediate repeats, and bypasses when UI.omtIv = false',
                    iv_after_wait,
                )

                # 6. Piece 5: UI.omtBg (behind-window 30 fps from last frame + heavy-frame free refresh)
                bg_res = J(
                    R1,
                    """(() => {
                      const savedBgr = BGR.on, savedReal = FPS.real, savedHz = FPS.hz;
                      const savedCapC = window.MTC && MTC.cap ? MTC.cap.c : 0;
                      const savedLa = OMT.la, savedT = OMT.t, savedV = OMT.v;
                      const savedBg = UI.omtBg, savedXlt = UI.xlt;
                      try {
                        UI.xlt = false;
                        delete UI.omtBg;

                        // (a) BGR.on = false: OMT bg gate stays inactive
                        BGR.on = false;
                        const n0 = OMT_HOOKS.n();
                        pr3DynGate(5000);
                        pr3DynGate(5016.67);
                        const nA = OMT_HOOKS.n();

                        // (b) BGR.on = true, 60 Hz, light frame (MTC.cap.c = 10 <= 26.67): 30 fps from last frame
                        BGR.on = true;
                        FPS.real = 60;
                        FPS.hz = 60;
                        if (window.MTC && MTC.cap) MTC.cap.c = 10;
                        OMT.la = 0; OMT.t = -1;
                        const nB0 = OMT_HOOKS.n();
                        const b1 = pr3DynGate(10000);     // true (first)
                        const b1dup = pr3DynGate(10000);  // cached true (no double count)
                        const b2 = pr3DynGate(10016.67);  // false (16.67 < 25)
                        const b3 = pr3DynGate(10033.34);  // true (33.34 >= 25)
                        const b4 = pr3DynGate(10073.34);  // late +40 ms -> true (la = 10073.34)
                        const b5 = pr3DynGate(10090.01);  // +16.67 ms -> false
                        const b6 = pr3DynGate(10106.68);  // +33.34 ms -> true (resumes 30 fps, never halves)
                        const nB1 = OMT_HOOKS.n();

                        // (c) Heavy frame (MTC.cap.c = 30 > 26.67 -> threshold c + vs = 46.67 ms) leaves a free refresh
                        if (window.MTC && MTC.cap) MTC.cap.c = 30;
                        OMT.la = 0; OMT.t = -1;
                        const h1 = pr3DynGate(20000);     // true
                        const h2 = pr3DynGate(20033.34);  // false (33.34 < 46.67)
                        const h3 = pr3DynGate(20050.0);   // true (50.0 >= 46.67)

                        // (d) Extreme MTC.cap.c = 5000 clamped at 1000 ms
                        if (window.MTC && MTC.cap) MTC.cap.c = 5000;
                        OMT.la = 0; OMT.t = -1;
                        const c1 = pr3DynGate(30000);     // true
                        const c2 = pr3DynGate(30950);     // false (< 1000)
                        const c3 = pr3DynGate(31000);     // true (>= 1000)

                        // (e) 120 Hz screen (vs = 8.33, per = 33.33, threshold = 29.17)
                        FPS.real = 120;
                        FPS.hz = 120;
                        if (window.MTC && MTC.cap) MTC.cap.c = 5;
                        OMT.la = 0; OMT.t = -1;
                        const r120 = [
                          pr3DynGate(40000),
                          pr3DynGate(40008.33),
                          pr3DynGate(40016.67),
                          pr3DynGate(40025.0),
                          pr3DynGate(40033.34)
                        ];

                        // (f) Off switch: UI.omtBg = false
                        UI.omtBg = false;
                        const nOff0 = OMT_HOOKS.n();
                        pr3DynGate(50000);
                        pr3DynGate(50016.67);
                        const nOff1 = OMT_HOOKS.n();

                        return {
                          hasMtcCap: !!(window.MTC && MTC.cap),
                          aDeltaRun: nA.bgRun - n0.bgRun,
                          aDeltaSkip: nA.bgSkip - n0.bgSkip,
                          seq60: [b1, b1dup, b2, b3, b4, b5, b6],
                          bDeltaRun: nB1.bgRun - nB0.bgRun,
                          bDeltaSkip: nB1.bgSkip - nB0.bgSkip,
                          seqHeavy: [h1, h2, h3],
                          seqClamp: [c1, c2, c3],
                          seq120: r120,
                          offDeltaRun: nOff1.bgRun - nOff0.bgRun,
                          offDeltaSkip: nOff1.bgSkip - nOff0.bgSkip
                        };
                      } finally {
                        BGR.on = savedBgr;
                        FPS.real = savedReal;
                        FPS.hz = savedHz;
                        if (window.MTC && MTC.cap) MTC.cap.c = savedCapC;
                        OMT.la = savedLa; OMT.t = savedT; OMT.v = savedV;
                        if (savedBg === undefined) delete UI.omtBg; else UI.omtBg = savedBg;
                        if (savedXlt === undefined) delete UI.xlt; else UI.xlt = savedXlt;
                      }
                    })()""",
                )
                ok(
                    bg_res['aDeltaRun'] == 0
                    and bg_res['aDeltaSkip'] == 0
                    and bg_res['seq60'] == [True, True, False, True, True, False, True]
                    and bg_res['bDeltaRun'] == 4
                    and bg_res['bDeltaSkip'] == 2,
                    'UI.omtBg: 60 Hz behind-window runs 30 fps from last frame, caches same-timestamp calls, and recovers cleanly after a late frame',
                    bg_res,
                )
                ok(
                    bg_res['hasMtcCap']
                    and bg_res['seqHeavy'] == [True, False, True]
                    and bg_res['seqClamp'] == [True, False, True]
                    and bg_res['seq120'] == [True, False, False, False, True],
                    'UI.omtBg: heavy MTC.cap.c (>80% of 30 fps period) leaves a free refresh, clamps at 1000 ms, and scales to 120 Hz',
                    {k: bg_res[k] for k in ('seqHeavy', 'seqClamp', 'seq120')},
                )
                ok(
                    bg_res['offDeltaRun'] == 0 and bg_res['offDeltaSkip'] == 0,
                    'UI.omtBg = false delegates to BGR without incrementing bgRun or bgSkip',
                    {'run': bg_res['offDeltaRun'], 'skip': bg_res['offDeltaSkip']},
                )

                # 7. Piece 6: UI.omtGate (AO.pcu.g returns false when AO.gate is shut)
                gate_res = J(
                    R1,
                    """(() => {
                      const savedGate = AO.gate, savedBgr = BGR.on, savedReal = FPS.real;
                      const savedLa = OMT.la, savedT = OMT.t, savedV = OMT.v;
                      const savedOmtGate = UI.omtGate, savedPcuDg = UI.pcuDg, savedCap = UI.fpsCap;
                      try {
                        UI.fpsCap = -1;
                        delete UI.pcuDg;
                        delete UI.omtGate;
                        BGR.on = true;
                        FPS.real = 60;
                        OMT.la = 60000;
                        OMT.t = -1;

                        // (a) AO.gate = false: OMT gate does not intercept; underlying gate skips (+16.67 ms -> returns true)
                        AO.gate = false;
                        const n0 = OMT_HOOKS.n().gate;
                        const openRet = AO.pcu.g(60016.67);
                        const n1 = OMT_HOOKS.n().gate;

                        // (b) AO.gate = true with UI.omtGate on: returns false (let pcuFire drain to AO.q) & increments gate
                        AO.gate = true;
                        const shutOnRet = AO.pcu.g(60018.0);
                        const n2 = OMT_HOOKS.n().gate;

                        // (c) AO.gate = true with UI.omtGate = false: falls through to underlying gate (returns true)
                        UI.omtGate = false;
                        const shutOffRet = AO.pcu.g(60019.0);
                        const n3 = OMT_HOOKS.n().gate;

                        return {
                          openRet,
                          dOpen: n1 - n0,
                          shutOnRet,
                          dShutOn: n2 - n1,
                          shutOffRet,
                          dShutOff: n3 - n2
                        };
                      } finally {
                        AO.gate = savedGate;
                        BGR.on = savedBgr;
                        FPS.real = savedReal;
                        OMT.la = savedLa; OMT.t = savedT; OMT.v = savedV;
                        if (savedOmtGate === undefined) delete UI.omtGate; else UI.omtGate = savedOmtGate;
                        if (savedPcuDg === undefined) delete UI.pcuDg; else UI.pcuDg = savedPcuDg;
                        UI.fpsCap = savedCap;
                      }
                    })()""",
                )
                ok(
                    gate_res['openRet'] is True
                    and gate_res['dOpen'] == 0
                    and gate_res['shutOnRet'] is False
                    and gate_res['dShutOn'] == 1
                    and gate_res['shutOffRet'] is True
                    and gate_res['dShutOff'] == 0,
                    'UI.omtGate: AO.pcu.g returns false & counts gate++ when AO.gate is shut, and falls through when open or UI.omtGate = false',
                    gate_res,
                )

                ok(len(logs1) == 0, 'Run 1 (OMT active): zero console/page errors', logs1)
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Boot with all 6 OMT switches disabled
            # ================================================================
            all_off = {
                "omtLsp": False,
                "omtCap": False,
                "omtUvp": False,
                "omtIv": False,
                "omtBg": False,
                "omtGate": False,
                "mxoCap": False,
                "mbkUvp": False,
            }
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('omt2', extra_ui=all_off)])
            try:
                boot2 = J(
                    R2,
                    """(() => {
                      const keys = ['Lsp', 'Cap', 'Uvp', 'Iv', 'Bg', 'Gate'];
                      const onMap = {};
                      for (const k of keys) onMap[k] = omtOn(k);
                      return {
                        hasHooks: !!window.OMT_HOOKS,
                        onMap,
                        touchAll: window.LSP_TOUCH_ALL,
                        counts: OMT_HOOKS.n()
                      };
                    })()""",
                )
                ok(
                    boot2['hasHooks']
                    and not any(boot2['onMap'].values())
                    and boot2['touchAll'] is True
                    and all(v == 0 for v in boot2['counts'].values()),
                    'Run 2 boot with all 6 OMT switches false: omtOn() all false, LSP_TOUCH_ALL true, all counters 0',
                    boot2,
                )

                prepare_workspace(pg2, R2)
                off_smoke = J(
                    R2,
                    """(() => {
                      const sels = ['#tr', '#fxin', '#hdrin', '#mixWin .mxs'];
                      const rooms = sels.map(s => LSP_HOOKS.roomOf(s));
                      for (const r of rooms) if (r) r.hot = false;
                      LSP_HOOKS.touch(document.getElementById('mBtn'));
                      const allRoomsHot = rooms.every(r => !!(r && r.hot));

                      const cap = document.querySelector('#mixWin .mxs .mx:not(.master) .fv > i');
                      const capRet = cap ? omtCapSkip(cap, rooms[3]) : null;

                      // uvPPaint with low UVP.dt should not count uvpWait
                      const savedDt = UVP.dt;
                      const box = document.createElement('div');
                      box.style.cssText = 'position:fixed;left:0;top:0;width:120px;height:40px;background:#223;opacity:0.05;pointer-events:none';
                      box.innerHTML = '<span>x</span>'.repeat(80);
                      document.body.appendChild(box);
                      try {
                        UVP.dt = 0.01;
                        uvPPaint({ k: 'omtOffTest', el: box, R: [0, 0, 120, 40] });
                      } finally {
                        box.remove();
                        UVP.dt = savedDt;
                      }

                      // drawIV with PR4 active should not skip
                      const savedOn = PR4.on, savedE = PR4.e;
                      PR4.e = 35; PR4.on = true;
                      drawIV(); drawIV();
                      PR4.on = savedOn; PR4.e = savedE;

                      // pr3DynGate with BGR active should not count
                      const savedBgr = BGR.on;
                      BGR.on = true;
                      pr3DynGate(70000);
                      pr3DynGate(70016.67);
                      BGR.on = savedBgr;

                      // AO.pcu.g with AO.gate shut should not count
                      const savedGate = AO.gate;
                      AO.gate = true;
                      AO.pcu.g(70020);
                      AO.gate = savedGate;

                      return {
                        allRoomsHot,
                        capRet,
                        counts: OMT_HOOKS.n()
                      };
                    })()""",
                )
                ok(
                    off_smoke['allRoomsHot'] is True
                    and off_smoke['capRet'] is False
                    and all(v == 0 for v in off_smoke['counts'].values()),
                    'Run 2: all OMT switches off leave every path bypassed and all OMT counters at 0',
                    off_smoke,
                )
                ok(len(logs2) == 0, 'Run 2 (all OMT switches off): zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
