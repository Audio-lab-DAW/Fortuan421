#!/usr/bin/env python3
# for: task GEM-53
# target: task DCR (13 Dec 2026, v1.364-v1.366: double-click resets clip gain/fades, sliders, Settings, piano roll velocity, Audio Clip fade dots)
"""Task DCR (Double-click resets values back to default everywhere):
   - Shared helper (DCR / DCR_HOOKS):
     * window.DCR_HOOKS exposes reset(fn) and count(); DCR.fadeKeys is ['gain','fi','fo','fic','foc'].
     * DCR_HOOKS.reset(fn) pushes one undo step, runs fn, calls changed(false), increments count(),
       and undo() reverses fn cleanly.
   - Clip gain handle, dB readout, fade lengths & fade curves on arrangement (v1.364):
     * arrHit returns 'gain' on both the gain handle and the dB readout when c.gain !== 0, and
       returns 'move' on the readout area when c.gain === 0.
     * Double-click on the gain dB readout resets c.gain to 0 in one undo step; undo() restores
       the exact prior gain.
     * Jittery double-click on the gain handle (pointer nudge between clicks) rolls back the
       first-click drag and intermediate undo entries, resets c.gain to 0 in one undo step, and
       undo() restores the pre-first-click gain.
     * Double-click on fade-in curve (fic), fade-out curve (foc), jittery fade-in length (fi),
       and fade-out length (fo) each reset only their own property to 0 in one undo step and
       restore cleanly on undo().
     * Already-at-default guard (c.gain === 0 or c.fi === 0) pushes no undo step and does not
       increment DCR_HOOKS.count().
     * MIDI clip guard (c.notes present) does not trigger DCR clip reset.
   - Sliders: data-d, DCR.T families, DCR.sel, A2MD .a2r, #vxWin/#vaiWin, dB sliders (v1.364-v1.365):
     * Explicit data-d range slider resets on double-click, fires bubbling input + change events,
       increments count(), and is a no-op when already at default.
     * Inputs inside [data-c] and non-range inputs are ignored by DCR's document listener.
     * All 8 DCR.T slider families (pq, fs, cd, eg, r, mp, a, ag) resolve every key via DCR.of()
       and reset via real double-click.
     * DCR.sel selectors (#prQl input -> 0, .lfgs input -> 50, #wzHits input -> 50) reset.
     * Audio to MIDI (.a2r [data-k]) resolves numeric A2MD defaults only (skips string keys & outside .a2r).
     * Voice (#vxWin static defaultValue) and AI voice (#vaiWin [data-va][data-d]) resolve properly;
       [data-a="db"] inside .ftsl/.ft27/.ftvc/.v resets to 0.
   - Settings sliders (DCR.id & #setScale, v1.366):
     * All 16 real Settings range sliders exist in the DOM and DCR.of() resolves their defaults.
     * With Settings open on Glass & light / Interface, real double-click resets #setEdge -> 0,
       #setTrans -> 100, and #setScale -> lfAutoScale(), syncing UI state.
   - Piano roll velocity lane (v1.366):
     * Jittery double-click on a note in the velocity lane resets its velocity to 0.8 in one undo
       step without touching other notes; undo() restores the pre-first-click velocity.
     * On a stacked chord at the same beat, when some notes are selected, only the selected hit
       notes reset; when none are selected, all hit notes reset.
     * Already-at-0.8 note pushes no undo step; PR.lane !== 'vel' and UI.prvHide = true do not reset.
   - Audio Clip device picture (.cdvcv) fade dots (v1.366):
     * Jittery double-click on the fade-in dot resets c.fi to 0 (keeping c.fo) in one undo step;
       undo() restores pre-first-click c.fi.
     * Double-click on the fade-out dot resets c.fo to 0 (keeping c.fi) in one undo step; undo()
       restores c.fo.
     * Already-at-0 fade dot is a no-op; UI.cdvTab === 'spread' skips fade dot reset.
   - Zero console/page errors.
   python3 tools/ui-tests/taskDCR.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'window.DCR_HOOKS=' not in SRC or 'DCR.fadeKeys=' not in SRC:
    print('task DCR is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('dcri')) {
    sessionStorage.setItem('dcri', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false
    }));
  }
})();"""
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


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and '404' not in m.text
            and 'Failed to load resource' not in m.text
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'native' not in m.text.lower()
            and '421Thalamus' not in m.text
        ):
            logs.append(f"{m.type}: {m.text[:240]}")

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('PAGEERROR: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC)
            if rq.request.url.endswith('.html')
            else rq.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1500)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


def jitter_dblclick(pg, x, y, dx=0, dy=4):
    """Simulate a real human double-click whose first click nudges the pointer slightly."""
    pg.mouse.move(x, y)
    pg.mouse.down()
    pg.mouse.move(x + dx, y + dy)
    pg.mouse.up()
    pg.mouse.dblclick(x + dx, y + dy, delay=30)


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)
        try:
            # ==================================================================
            # 1. Presence & shared DCR_HOOKS helper
            # ==================================================================
            pres = J(R, """({
                hasHooks: !!(window.DCR_HOOKS && typeof DCR_HOOKS.reset === 'function' && typeof DCR_HOOKS.count === 'function'),
                hasDCR: typeof DCR === 'object' && typeof DCR.of === 'function' && typeof DCR.reset === 'function',
                fadeKeys: Array.isArray(DCR.fadeKeys) ? DCR.fadeKeys : null,
                count0: window.DCR_HOOKS ? DCR_HOOKS.count() : -1
            })""")
            ok(pres['hasHooks'] and pres['hasDCR'], 'DCR and DCR_HOOKS present', pres)
            ok(pres['fadeKeys'] == ['gain', 'fi', 'fo', 'fic', 'foc'], 'DCR.fadeKeys exact', pres['fadeKeys'])

            helper = J(R, """(() => {
                S.tracks.length = 0;
                V.x = 0; V.y = 0; V.ppb = 40; V.th = 96;
                UI.follow = false; UI.tracksRight = false;
                const t = mkTrack('audio', null, 'DCR Audio', '#4c8dff');
                S.tracks.push(t);
                const c = mkClip({start: 0, len: 16, name: 'TestWave'});
                c.gain = -9;
                t.clips.push(c);
                selT = t.id; selC = c.id;
                renderHeaders(); layoutRows(); dirty = true; changed(true);
                const u0 = UNDO.length, n0 = DCR_HOOKS.count();
                DCR_HOOKS.reset(() => { c.gain = 0; });
                const afterReset = { gain: c.gain, uLen: UNDO.length, n: DCR_HOOKS.count() };
                undo();
                const afterUndo = { gain: S.tracks[0].clips[0].gain, uLen: UNDO.length };
                return { u0, n0, afterReset, afterUndo };
            })()""")
            ok(
                helper['afterReset']['gain'] == 0
                and helper['afterReset']['uLen'] == helper['u0'] + 1
                and helper['afterReset']['n'] == helper['n0'] + 1
                and abs(helper['afterUndo']['gain'] - (-9)) < 1e-6,
                'DCR_HOOKS.reset pushes 1 undo step, increments count, and undoes cleanly',
                helper,
            )

            # ==================================================================
            # 2. Arrangement clip gain handle, dB readout, fade length & curve
            # ==================================================================
            R("""(() => {
                S.tracks.length = 0;
                V.x = 0; V.y = 0; V.ppb = 40; V.th = 96;
                UI.follow = false; UI.tracksRight = false;
                const t = mkTrack('audio', null, 'DCR Audio', '#4c8dff');
                S.tracks.push(t);
                const c = mkClip({start: 0, len: 16, name: 'TestWave'});
                c.gain = -15.2; c.fi = 2; c.fo = 2; c.fic = 0.4; c.foc = -0.3;
                t.clips.push(c);
                const tm = mkTrack('inst', Object.keys(PRESETS)[0], 'DCR MIDI', '#f5c84c');
                S.tracks.push(tm);
                const cm = mkClip({start: 0, len: 16, name: 'MidiClip', notes: [{p: 60, s: 0, l: 1, v: 0.5}]});
                cm.fi = 2; cm.fo = 2;
                tm.clips.push(cm);
                selT = t.id; selC = c.id;
                renderHeaders(); layoutRows(); dirty = true; changed(true);
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            geo = J(R, """(() => {
                const c = S.tracks[0].clips[0];
                const G = clipGeom(0, c);
                const r = arr.getBoundingClientRect();
                const z = ZOOM || 1;
                const gx = G.x + G.w / 2;
                const gy = gainY(G, c.gain || 0);
                const fiDot = chlDot(G, (c.fi || 0) * V.ppb, 1);
                const foDot = chlDot(G, (c.fo || 0) * V.ppb, -1);
                const bt2 = G.y + G.h, H2 = bt2 - G.by;
                const fiW = (c.fi || 0) * V.ppb, foW = (c.fo || 0) * V.ppb;
                const ficX = G.x + fiW * 0.5, ficY = bt2 - Math.pow(0.5, fadeK(c.fic)) * H2;
                const focX = G.x + G.w - foW * 0.5, focY = bt2 - Math.pow(0.5, fadeK(c.foc)) * H2;
                const cm = S.tracks[1].clips[0];
                const Gm = clipGeom(1, cm);
                const mFi = chlDot(Gm, (cm.fi || 0) * V.ppb, 1);
                return {
                    L: r.left, T: r.top, z,
                    gx, gy,
                    fiDot, foDot,
                    fic: {x: ficX, y: ficY}, foc: {x: focX, y: focY},
                    mFi,
                    hitHandle: arrHit(gx, gy).zone,
                    hitReadout: arrHit(gx + 30, gy).zone,
                    hitFic: arrHit(ficX, ficY).zone,
                    hitFoc: arrHit(focX, focY).zone,
                    hitFi: arrHit(fiDot.x, fiDot.y).zone,
                    hitFo: arrHit(foDot.x, foDot.y).zone,
                    hitMidiFi: arrHit(mFi.x, mFi.y).zone
                };
            })()""")
            ok(
                geo['hitHandle'] == 'gain' and geo['hitReadout'] == 'gain',
                'arrHit hits gain on both handle and dB readout',
                (geo['hitHandle'], geo['hitReadout']),
            )
            ok(
                geo['hitFic'] == 'fic' and geo['hitFoc'] == 'foc' and geo['hitFi'] == 'fi' and geo['hitFo'] == 'fo',
                'arrHit hits fic, foc, fi, fo zones accurately',
                (geo['hitFic'], geo['hitFoc'], geo['hitFi'], geo['hitFo']),
            )

            L, T, Z = geo['L'], geo['T'], geo['z']

            # 2a. Double-click on dB readout resets clip gain to 0 dB in 1 undo step
            u0, n0 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            pg.mouse.dblclick(L + (geo['gx'] + 30) * Z, T + geo['gy'] * Z, delay=30)
            pg.wait_for_timeout(150)
            st = J(R, """(() => {
                const c = S.tracks[0].clips[0], G = clipGeom(0, c);
                return {
                    gain: c.gain, fi: c.fi, fo: c.fo, fic: c.fic, foc: c.foc,
                    uLen: UNDO.length, n: DCR_HOOKS.count(),
                    zeroReadoutZone: arrHit(G.x + G.w / 2 + 30, gainY(G, 0)).zone
                };
            })()""")
            ok(
                st['gain'] == 0 and st['uLen'] == u0 + 1 and st['n'] == n0 + 1,
                'gain dB readout double-click resets to 0 dB in 1 undo step',
                st,
            )
            ok(
                st['fi'] == 2 and st['fo'] == 2 and abs(st['fic'] - 0.4) < 1e-6 and abs(st['foc'] - (-0.3)) < 1e-6,
                'gain reset leaves fade lengths and curves untouched',
                st,
            )
            ok(
                st['zeroReadoutZone'] == 'move',
                'readout area stops matching gain zone when c.gain === 0',
                st['zeroReadoutZone'],
            )

            # Already-at-default guard on gain handle (c.gain === 0)
            gy0 = J(R, "gainY(clipGeom(0, S.tracks[0].clips[0]), 0)")
            u_def, n_def = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            pg.mouse.dblclick(L + geo['gx'] * Z, T + gy0 * Z, delay=30)
            pg.wait_for_timeout(120)
            u_def2, n_def2 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            ok(
                u_def2 == u_def and n_def2 == n_def,
                'double-click on gain handle when already 0 dB pushes no undo and does not bump count',
                (u_def, u_def2, n_def, n_def2),
            )

            # Undo restores -15.2 dB
            R("undo()")
            pg.wait_for_timeout(120)
            ok(abs(J(R, "S.tracks[0].clips[0].gain") - (-15.2)) < 0.01, 'undo restores -15.2 dB after readout reset')

            # 2b. Jittery double-click on gain handle (nudge between clicks rolled back)
            u1, n1 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            jitter_dblclick(pg, L + geo['gx'] * Z, T + geo['gy'] * Z, dx=0, dy=4)
            pg.wait_for_timeout(150)
            st_jit = J(R, "({gain: S.tracks[0].clips[0].gain, uLen: UNDO.length, n: DCR_HOOKS.count()})")
            R("undo()")
            pg.wait_for_timeout(120)
            restored_gain = J(R, "S.tracks[0].clips[0].gain")
            ok(
                st_jit['gain'] == 0 and st_jit['uLen'] == u1 + 1 and st_jit['n'] == n1 + 1 and abs(restored_gain - (-15.2)) < 0.01,
                'jittery gain handle double-click rolls back nudge, resets to 0 in 1 undo step, undo restores -15.2',
                (st_jit, restored_gain),
            )

            # 2c. Fade-in curve (fic) double-click -> 0, undo -> 0.4
            u_fic = J(R, "UNDO.length")
            jitter_dblclick(pg, L + geo['fic']['x'] * Z, T + geo['fic']['y'] * Z, dx=0, dy=3)
            pg.wait_for_timeout(150)
            st_fic = J(R, "({fic: S.tracks[0].clips[0].fic, fi: S.tracks[0].clips[0].fi, uLen: UNDO.length})")
            R("undo()")
            pg.wait_for_timeout(100)
            fic_back = J(R, "S.tracks[0].clips[0].fic")
            ok(
                st_fic['fic'] == 0 and st_fic['fi'] == 2 and st_fic['uLen'] == u_fic + 1 and abs(fic_back - 0.4) < 0.01,
                'fade-in curve (fic) jittery double-click -> 0 in 1 undo step, undo -> 0.4',
                (st_fic, fic_back),
            )

            # 2d. Fade-out curve (foc) double-click -> 0, undo -> -0.3
            u_foc = J(R, "UNDO.length")
            pg.mouse.dblclick(L + geo['foc']['x'] * Z, T + geo['foc']['y'] * Z, delay=30)
            pg.wait_for_timeout(150)
            st_foc = J(R, "({foc: S.tracks[0].clips[0].foc, fo: S.tracks[0].clips[0].fo, uLen: UNDO.length})")
            R("undo()")
            pg.wait_for_timeout(100)
            foc_back = J(R, "S.tracks[0].clips[0].foc")
            ok(
                st_foc['foc'] == 0 and st_foc['fo'] == 2 and st_foc['uLen'] == u_foc + 1 and abs(foc_back - (-0.3)) < 0.01,
                'fade-out curve (foc) double-click -> 0 in 1 undo step, undo -> -0.3',
                (st_foc, foc_back),
            )

            # 2e. Fade-in length (fi) jittery double-click -> 0, already-0 no-op, undo -> 2
            u_fi = J(R, "UNDO.length")
            jitter_dblclick(pg, L + geo['fiDot']['x'] * Z, T + geo['fiDot']['y'] * Z, dx=4, dy=0)
            pg.wait_for_timeout(150)
            st_fi = J(R, "({fi: S.tracks[0].clips[0].fi, fo: S.tracks[0].clips[0].fo, uLen: UNDO.length})")
            ok(
                st_fi['fi'] == 0 and st_fi['fo'] == 2 and st_fi['uLen'] == u_fi + 1,
                'fade-in length (fi) jittery double-click -> 0 in 1 undo step',
                st_fi,
            )
            fi0_dot = J(R, "chlDot(clipGeom(0, S.tracks[0].clips[0]), 0, 1)")
            u_fi0, n_fi0 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            pg.mouse.dblclick(L + fi0_dot['x'] * Z, T + fi0_dot['y'] * Z, delay=30)
            pg.wait_for_timeout(120)
            u_fi0b, n_fi0b = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            ok(
                u_fi0b == u_fi0 and n_fi0b == n_fi0,
                'fade-in dot double-click when already 0 pushes no undo and does not bump count',
                (u_fi0, u_fi0b, n_fi0, n_fi0b),
            )
            R("undo()")
            pg.wait_for_timeout(100)
            ok(abs(J(R, "S.tracks[0].clips[0].fi") - 2) < 0.01, 'undo restores fade-in length to 2')

            # 2f. Fade-out length (fo) double-click -> 0, undo -> 2
            u_fo = J(R, "UNDO.length")
            pg.mouse.dblclick(L + geo['foDot']['x'] * Z, T + geo['foDot']['y'] * Z, delay=30)
            pg.wait_for_timeout(150)
            st_fo = J(R, "({fo: S.tracks[0].clips[0].fo, fi: S.tracks[0].clips[0].fi, uLen: UNDO.length})")
            R("undo()")
            pg.wait_for_timeout(100)
            fo_back = J(R, "S.tracks[0].clips[0].fo")
            ok(
                st_fo['fo'] == 0 and st_fo['fi'] == 2 and st_fo['uLen'] == u_fo + 1 and abs(fo_back - 2) < 0.01,
                'fade-out length (fo) double-click -> 0 in 1 undo step, undo -> 2',
                (st_fo, fo_back),
            )

            # 2g. MIDI clip guard: DCR skips clips with notes
            n_midi = J(R, "DCR_HOOKS.count()")
            pg.mouse.dblclick(L + geo['mFi']['x'] * Z, T + geo['mFi']['y'] * Z, delay=30)
            pg.wait_for_timeout(120)
            st_midi = J(R, "({fi: S.tracks[1].clips[0].fi, n: DCR_HOOKS.count()})")
            ok(
                st_midi['fi'] == 2 and st_midi['n'] == n_midi,
                'MIDI clip fade dot is skipped by DCR clip reset',
                st_midi,
            )

            # ==================================================================
            # 3. Sliders: data-d, guards, DCR.T families, DCR.sel, A2MD, Voice, dB
            # ==================================================================
            R("""(() => {
                const old = document.getElementById('dcrBox');
                if (old) old.remove();
                const box = document.createElement('div');
                box.id = 'dcrBox';
                box.style.cssText = 'position:fixed;left:8px;top:8px;z-index:999999;background:#111;padding:6px;display:flex;flex-direction:column;gap:4px';
                window.__dcrEv = {};
                const addSl = (id, attrs, wrapTag, wrapAttrs) => {
                    const w = document.createElement(wrapTag || 'div');
                    if (wrapAttrs) for (const [k, v] of Object.entries(wrapAttrs)) w.setAttribute(k, v);
                    const i = document.createElement('input');
                    i.type = attrs.type || 'range';
                    i.id = id;
                    i.style.cssText = 'width:180px;height:14px;display:block;margin:0';
                    for (const [k, v] of Object.entries(attrs)) if (k !== 'type') i.setAttribute(k, String(v));
                    window.__dcrEv[id] = {input: 0, change: 0};
                    i.addEventListener('input', () => window.__dcrEv[id].input++);
                    i.addEventListener('change', () => window.__dcrEv[id].change++);
                    w.appendChild(i);
                    box.appendChild(w);
                    return i;
                };
                addSl('dcr_d', {min: 0, max: 100, value: 80, 'data-d': 25});
                addSl('dcr_dc', {min: 0, max: 100, value: 80, 'data-d': 25, 'data-mp': 'hz'}, 'div', {'data-c': 'fx:test:g'});
                addSl('dcr_num', {type: 'number', min: 0, max: 100, value: 80, 'data-d': 25});
                addSl('dcr_pq', {min: 0, max: 100, value: 30, 'data-pq': 'str'});
                addSl('dcr_fs', {min: 0, max: 100, value: 40, 'data-fs': 'ht'});
                addSl('dcr_cd', {min: -80, max: -10, value: -20, 'data-cd': 'thr'});
                addSl('dcr_eg', {min: 0, max: 100, value: 15, 'data-eg': 'depth'});
                addSl('dcr_r', {min: 5, max: 200, value: 150, 'data-r': 'gate'});
                addSl('dcr_mp', {min: 0.1, max: 20, step: 0.1, value: 9, 'data-mp': 'hz'});
                addSl('dcr_a', {min: 0, max: 300, value: 200, 'data-a': 'minMs'});
                addSl('dcr_ag', {min: -100, max: 200, value: 35, 'data-ag': 't_bendw'});
                addSl('dcr_a2', {min: -80, max: 0, value: -15, 'data-k': 'thr'}, 'label', {class: 'a2r'});
                addSl('dcr_db', {min: -24, max: 24, value: 9, 'data-a': 'db'}, 'div', {class: 'ftsl'});
                addSl('dcr_lfgs', {min: 10, max: 100, value: 85}, 'div', {class: 'lfgs'});
                document.body.appendChild(box);
            })()""")
            pg.evaluate(WAIT_FRAME)

            def dbl_el(el_id, frac=0.8):
                rc = J(R, f"""(() => {{
                    const r = document.getElementById('{el_id}').getBoundingClientRect();
                    return {{x: r.left + r.width * {frac}, y: r.top + r.height / 2}};
                }})()""")
                pg.mouse.dblclick(rc['x'], rc['y'], delay=20)
                pg.wait_for_timeout(50)

            # 3a. data-d slider resets, fires input + change, second dblclick when already at default is no-op
            n_sl = J(R, "DCR_HOOKS.count()")
            dbl_el('dcr_d', 0.8)
            st_d = J(R, "({v: document.getElementById('dcr_d').value, ev: window.__dcrEv.dcr_d, n: DCR_HOOKS.count()})")
            ok(
                st_d['v'] == '25' and st_d['ev']['input'] >= 1 and st_d['ev']['change'] >= 1 and st_d['n'] == n_sl + 1,
                'data-d slider resets to 25 and fires input + change events',
                st_d,
            )
            n_sl2 = st_d['n']
            ev_before = dict(st_d['ev'])
            R("document.getElementById('dcr_d').dispatchEvent(new MouseEvent('dblclick', {bubbles: true, cancelable: true}));")
            pg.wait_for_timeout(50)
            st_d2 = J(R, "({v: document.getElementById('dcr_d').value, ev: window.__dcrEv.dcr_d, n: DCR_HOOKS.count()})")
            ok(
                st_d2['v'] == '25' and st_d2['n'] == n_sl2 and st_d2['ev']['change'] == ev_before['change'] and st_d2['ev']['input'] == ev_before['input'],
                'slider already at default is a no-op on double-click',
                st_d2,
            )

            # 3b. [data-c] exclusion & non-range exclusion
            n_g = J(R, "DCR_HOOKS.count()")
            dbl_el('dcr_dc', 0.8)
            dbl_el('dcr_num', 0.5)
            st_g = J(R, "({dc: document.getElementById('dcr_dc').value, num: document.getElementById('dcr_num').value, n: DCR_HOOKS.count()})")
            ok(
                st_g['n'] == n_g and st_g['num'] == '80',
                'inputs inside [data-c] and non-range inputs are skipped by DCR document listener',
                st_g,
            )

            # 3c. All 8 DCR.T families + A2MD + dB + .lfgs via real mouse double-clicks (click off-default so DCR must act)
            slider_expect = [
                ('dcr_pq', '100', 0.25, 'Quantize data-pq=str'),
                ('dcr_fs', '12', 0.8, 'Feel data-fs=ht'),
                ('dcr_cd', '-45', 0.85, 'Strip silence data-cd=thr'),
                ('dcr_eg', '60', 0.15, 'Envelope generator data-eg=depth'),
                ('dcr_r', '60', 0.8, 'Push arp data-r=gate'),
                ('dcr_mp', '1', 0.8, 'Modulator data-mp=hz'),
                ('dcr_a', '60', 0.8, 'Voice/mic data-a=minMs'),
                ('dcr_ag', '100', 0.2, 'Envelope editor data-ag=t_bendw'),
                ('dcr_a2', '-42', 0.85, 'Audio to MIDI .a2r data-k=thr'),
                ('dcr_db', '0', 0.85, 'dB slider .ftsl data-a=db'),
                ('dcr_lfgs', '50', 0.85, 'Ghost notes .lfgs input'),
            ]
            for eid, exp, frac, label in slider_expect:
                n_prev = J(R, "DCR_HOOKS.count()")
                dbl_el(eid, frac)
                got = J(R, f"({{v: document.getElementById('{eid}').value, n: DCR_HOOKS.count()}})")
                ok(got['v'] == exp and got['n'] == n_prev + 1, f'double-click resets {label} -> {exp}', (got, n_prev))

            # 3d. Exhaustive DCR.of() contract check across all DCR.T keys, DCR.sel, #vxWin/#vaiWin, A2MD guards, dB containers
            of_res = J(R, """(() => {
                const bad = [];
                for (const [fam, map] of Object.entries(DCR.T)) {
                    for (const [k, exp] of Object.entries(map)) {
                        const i = document.createElement('input');
                        i.type = 'range';
                        i.dataset[fam] = k;
                        const got = DCR.of(i);
                        if (got !== exp) bad.push(`T.${fam}.${k}: ${got} !== ${exp}`);
                    }
                }
                // #prQl and #wzHits selectors
                for (const [id, exp] of [['prQl', 0], ['wzHits', 50]]) {
                    const w = document.createElement('div'); w.id = id;
                    const i = document.createElement('input'); i.type = 'range';
                    w.appendChild(i);
                    const got = DCR.of(i);
                    if (got !== exp) bad.push(`sel #${id}: ${got} !== ${exp}`);
                }
                // #vxWin static defaultValue vs #vaiWin data-va guard
                {
                    const w = document.createElement('div'); w.id = 'vxWin';
                    const i = document.createElement('input'); i.type = 'range'; i.setAttribute('value', '42'); i.value = '90';
                    w.appendChild(i);
                    if (DCR.of(i) !== '42') bad.push('vxWin defaultValue: ' + DCR.of(i));
                    const w2 = document.createElement('div'); w2.id = 'vaiWin';
                    const i2 = document.createElement('input'); i2.type = 'range'; i2.setAttribute('value', '70'); i2.dataset.va = 'mix'; i2.dataset.d = '100';
                    w2.appendChild(i2);
                    if (DCR.of(i2) !== '100') bad.push('vaiWin data-d: ' + DCR.of(i2));
                    const i3 = document.createElement('input'); i3.type = 'range'; i3.setAttribute('value', '70'); i3.dataset.va = 'mix';
                    w2.appendChild(i3);
                    if (DCR.of(i3) !== null) bad.push('vaiWin data-va without data-d should be null: ' + DCR.of(i3));
                }
                // A2MD string key ignored, outside .a2r ignored
                {
                    const w = document.createElement('div'); w.className = 'a2r';
                    const s = document.createElement('input'); s.type = 'range'; s.dataset.k = 'mode'; w.appendChild(s);
                    if (DCR.of(s) !== null) bad.push('A2MD string key: ' + DCR.of(s));
                    const o = document.createElement('input'); o.type = 'range'; o.dataset.k = 'thr';
                    if (DCR.of(o) !== null) bad.push('data-k outside .a2r: ' + DCR.of(o));
                }
                // dB slider containers (.ftsl, .ft27, .ftvc, .v) vs unrelated container
                for (const cls of ['ftsl', 'ft27', 'ftvc', 'v']) {
                    const w = document.createElement('div'); w.className = cls;
                    const i = document.createElement('input'); i.type = 'range'; i.dataset.a = 'db'; w.appendChild(i);
                    if (DCR.of(i) !== 0) bad.push(`db .${cls}: ` + DCR.of(i));
                }
                {
                    const i = document.createElement('input'); i.type = 'range'; i.dataset.a = 'db';
                    if (DCR.of(i) !== null) bad.push('db outside containers: ' + DCR.of(i));
                }
                // data-mp inside [data-c] returns null
                {
                    const w = document.createElement('div'); w.setAttribute('data-c', 'x');
                    const i = document.createElement('input'); i.type = 'range'; i.dataset.mp = 'hz'; w.appendChild(i);
                    if (DCR.of(i) !== null) bad.push('mp inside [data-c]: ' + DCR.of(i));
                }
                const box = document.getElementById('dcrBox');
                if (box) box.remove();
                return { totalT: Object.values(DCR.T).reduce((a, m) => a + Object.keys(m).length, 0), bad };
            })()""")
            ok(len(of_res['bad']) == 0 and of_res['totalT'] >= 40, 'DCR.of() passes all 40+ family keys and guards', of_res)

            # ==================================================================
            # 4. Settings sliders (DCR.id & #setScale, v1.366)
            # ==================================================================
            set_check = J(R, """(() => {
                const miss = [], bad = [];
                const autoSc = lfAutoScale();
                const scEl = document.getElementById('setScale');
                if (!scEl) miss.push('setScale');
                else if (DCR.of(scEl) !== autoSc) bad.push(`setScale: ${DCR.of(scEl)} !== ${autoSc}`);
                for (const [id, exp] of Object.entries(DCR.id)) {
                    const el = document.getElementById(id);
                    if (!el) miss.push(id);
                    else if (DCR.of(el) !== exp) bad.push(`${id}: ${DCR.of(el)} !== ${exp}`);
                }
                return { count: Object.keys(DCR.id).length + 1, miss, bad, autoSc };
            })()""")
            ok(
                len(set_check['miss']) == 0 and len(set_check['bad']) == 0,
                'all 16 Settings sliders exist in DOM and resolve via DCR.of()',
                set_check,
            )

            # Real Playwright double-clicks on Settings sliders inside open Settings window
            R("""(() => {
                window.__dcrSavedUI = { edge: UI.edge, trans: UI.trans, scale: UI.scale };
                openSettings('glass');
                const se = document.getElementById('setEdge');
                const st = document.getElementById('setTrans');
                se.value = 75; se.dispatchEvent(new Event('input', {bubbles: true}));
                st.value = 40; st.dispatchEvent(new Event('input', {bubbles: true}));
                se.scrollIntoView({block: 'center'});
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            for sid, exp, frac, ui_key in [('setEdge', '0', 0.75, 'edge'), ('setTrans', '100', 0.35, 'trans')]:
                rc = J(R, f"""(() => {{
                    const el = document.getElementById('{sid}');
                    el.scrollIntoView({{block: 'center'}});
                    const r = el.getBoundingClientRect();
                    return {{x: r.left + r.width * {frac}, y: r.top + r.height / 2, w: r.width, h: r.height}};
                }})()""")
                n_prev = J(R, "DCR_HOOKS.count()")
                pg.mouse.dblclick(rc['x'], rc['y'], delay=30)
                pg.wait_for_timeout(100)
                got = J(R, f"({{val: document.getElementById('{sid}').value, ui: UI.{ui_key}, n: DCR_HOOKS.count()}})")
                ok(
                    got['val'] == exp and str(got['ui']) == exp and got['n'] == n_prev + 1,
                    f'Settings #{sid} real double-click resets slider & UI.{ui_key} -> {exp}',
                    (rc, got, n_prev),
                )

            # #setScale resets to lfAutoScale()
            R("""(() => {
                openSettings('layout');
                const sc = document.getElementById('setScale');
                const target = lfAutoScale() === 125 ? 150 : 125;
                sc.value = target;
                sc.dispatchEvent(new Event('input', {bubbles: true}));
                sc.scrollIntoView({block: 'center'});
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(120)
            rc_sc = J(R, """(() => {
                const el = document.getElementById('setScale');
                const r = el.getBoundingClientRect();
                const auto = lfAutoScale();
                const frac = auto > 135 ? 0.15 : 0.85;
                return {x: r.left + r.width * frac, y: r.top + r.height / 2, auto};
            })()""")
            n_sc0 = J(R, "DCR_HOOKS.count()")
            pg.mouse.dblclick(rc_sc['x'], rc_sc['y'], delay=30)
            pg.wait_for_timeout(120)
            got_sc = J(R, "({val: document.getElementById('setScale').value, auto: String(lfAutoScale()), n: DCR_HOOKS.count()})")
            ok(
                got_sc['val'] == got_sc['auto'] and got_sc['n'] == n_sc0 + 1,
                'Settings #setScale real double-click resets to lfAutoScale()',
                (got_sc, n_sc0),
            )
            R("""(() => {
                if (typeof ST5 === 'object' && ST5.close) ST5.close();
                else { const s = document.getElementById('set'); if (s) s.hidden = true; }
                const sv = window.__dcrSavedUI;
                if (sv) {
                    UI.edge = sv.edge; UI.trans = sv.trans; UI.scale = sv.scale;
                    if (typeof applyScale === 'function') applyScale();
                }
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            # ==================================================================
            # 5. Piano roll velocity lane double-click reset (v1.366)
            # ==================================================================
            R("""(() => {
                S.tracks.length = 0;
                const t = mkTrack('inst', Object.keys(PRESETS)[0], 'PR Track', '#4c8dff');
                S.tracks.push(t);
                const c = mkClip({
                    start: 0, len: 8, name: 'VelClip',
                    notes: [
                        {p: 60, s: 1, l: 0.75, v: 0.30, sel: false},
                        {p: 64, s: 2, l: 0.75, v: 0.80, sel: false},
                        {p: 60, s: 3, l: 0.75, v: 0.25, sel: true},
                        {p: 67, s: 3, l: 0.75, v: 0.40, sel: false},
                        {p: 72, s: 4, l: 0.75, v: 0.50, sel: false}
                    ]
                });
                t.clips.push(c);
                UI.prvHide = false; PR.lane = 'vel';
                renderHeaders(); layoutRows();
                openPR(t, c);
            })()""")
            pg.wait_for_timeout(450)
            R("PR.x = 0; PR.ppb = 80; PR.lane = 'vel'; UI.prvHide = false; dirty = true;")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            pr_geo = J(R, """(() => {
                const r = prc.getBoundingClientRect(), z = ZOOM || 1, h = r.height / z;
                const xOf = b => r.left + (KEYW + (b - PR.x) * PR.ppb) * z;
                const yMid = r.top + (h - VELH * 0.5) * z;
                const yHigh = r.top + (h - VELH * 0.8) * z;
                return { x1: xOf(1), x2: xOf(2), x3: xOf(3), x4: xOf(4), yMid, yHigh, velh: VELH };
            })()""")

            # 5a. Jittery double-click on note at s=1 -> resets to 0.8 in 1 undo step, undo restores 0.30
            u_pr0, n_pr0 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            jitter_dblclick(pg, pr_geo['x1'], pr_geo['yHigh'], dx=0, dy=12)
            pg.wait_for_timeout(150)
            pr_st1 = J(R, "({v: S.tracks[0].clips[0].notes.map(n => n.v), uLen: UNDO.length, n: DCR_HOOKS.count()})")
            R("undo()")
            pg.wait_for_timeout(120)
            pr_undo1 = J(R, "S.tracks[0].clips[0].notes[0].v")
            ok(
                abs(pr_st1['v'][0] - 0.8) < 1e-6
                and abs(pr_st1['v'][4] - 0.5) < 1e-6
                and pr_st1['uLen'] == u_pr0 + 1
                and pr_st1['n'] == n_pr0 + 1
                and abs(pr_undo1 - 0.30) < 1e-6,
                'velocity lane jittery double-click -> 0.8 in 1 undo step, undo restores 0.30',
                (pr_st1, pr_undo1),
            )

            # 5b. Stacked chord at s=3 with only note[2] selected -> resets ONLY selected note[2], leaves note[3] at 0.40
            pg.mouse.dblclick(pr_geo['x3'], pr_geo['yMid'], delay=30)
            pg.wait_for_timeout(150)
            pr_ch1 = J(R, "S.tracks[0].clips[0].notes.slice(2, 4).map(n => n.v)")
            ok(
                abs(pr_ch1[0] - 0.8) < 1e-6 and abs(pr_ch1[1] - 0.40) < 1e-6,
                'velocity lane double-click on stacked chord resets only selected note when one is selected',
                pr_ch1,
            )

            # Deselect note[2] and double-click s=3 again -> now unselected note[3] resets to 0.8
            R("S.tracks[0].clips[0].notes[2].sel = false; dirty = true;")
            pg.mouse.dblclick(pr_geo['x3'], pr_geo['yMid'], delay=30)
            pg.wait_for_timeout(150)
            pr_ch2 = J(R, "S.tracks[0].clips[0].notes[3].v")
            ok(abs(pr_ch2 - 0.8) < 1e-6, 'velocity lane double-click resets remaining chord note when unselected', pr_ch2)

            # 5c. Already-at-0.8 note pushes no undo and does not bump count
            u_pr2, n_pr2 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            pg.mouse.dblclick(pr_geo['x2'], pr_geo['yMid'], delay=30)
            pg.wait_for_timeout(120)
            u_pr2b, n_pr2b = J(R, "[UNDO.length, DCR_HOOKS.count()]")
            ok(
                u_pr2b == u_pr2 and n_pr2b == n_pr2,
                'velocity lane double-click on note already at 0.8 pushes no undo',
                (u_pr2, u_pr2b, n_pr2, n_pr2b),
            )

            # 5d. Non-velocity lane (PR.lane = 'cc1') does not reset note velocity
            R("PR.lane = 'cc1'; dirty = true;")
            pg.evaluate(WAIT_FRAME)
            pg.mouse.dblclick(pr_geo['x4'], pr_geo['yMid'], delay=30)
            pg.wait_for_timeout(120)
            v_cc = J(R, "S.tracks[0].clips[0].notes[4].v")
            ok(abs(v_cc - 0.50) < 1e-6, 'non-velocity PR.lane skips velocity double-click reset', v_cc)

            # 5e. Hidden velocity lane (UI.prvHide = true) does not reset note velocity
            R("PR.lane = 'vel'; UI.prvHide = true; dirty = true;")
            pg.evaluate(WAIT_FRAME)
            pg.mouse.dblclick(pr_geo['x4'], pr_geo['yMid'], delay=30)
            pg.wait_for_timeout(120)
            v_hid = J(R, "S.tracks[0].clips[0].notes[4].v")
            ok(abs(v_hid - 0.50) < 1e-6, 'hidden velocity lane (UI.prvHide) skips velocity double-click reset', v_hid)

            # Restore PR state and close piano roll
            R("UI.prvHide = false; PR.lane = 'vel'; if (typeof closePR === 'function') closePR();")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            # ==================================================================
            # 6. Audio Clip device picture (.cdvcv) fade dots (v1.366)
            # ==================================================================
            R("""(() => {
                S.tracks.length = 0;
                V.x = 0; V.y = 0; V.ppb = 40;
                const t = mkTrack('audio', null, 'ClipDev Track', '#4c8dff');
                S.tracks.push(t);
                const c = mkClip({start: 0, len: 16, name: 'FadeClip'});
                c.fi = 2.5; c.fo = 3.0; c.gain = -6;
                t.clips.push(c);
                selT = t.id; selC = c.id;
                UI.cdvDock = 'clip'; UI.cdvTab = 'basic';
                renderHeaders(); layoutRows(); renderFx(); cdvPaint();
                const cv = fxin.querySelector('.cdvcv');
                if (cv) cv.scrollIntoView({block: 'center', inline: 'center'});
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(200)

            cdv_geo = J(R, """(() => {
                const cv = fxin.querySelector('.cdvcv');
                if (!cv || !CDV.shown) return null;
                const c = findClip(CDV.shown).c;
                const r = cv.getBoundingClientRect(), z = ZOOM || 1;
                const P = CDVP, ww = cv.clientWidth - P.l - P.r;
                const fx = P.l + (c.fi || 0) / c.len * ww;
                const fox = P.l + ww - (c.fo || 0) / c.len * ww;
                return {
                    shown: CDV.shown,
                    fiX: r.left + fx * z, fiY: r.top + P.t * z,
                    foX: r.left + fox * z, foY: r.top + P.t * z,
                    fi0X: r.left + P.l * z
                };
            })()""")
            ok(cdv_geo is not None, 'Audio Clip device canvas (.cdvcv) open and measurable', cdv_geo)

            if cdv_geo:
                # 6a. Jittery double-click on fade-in dot -> c.fi = 0 in 1 undo step, undo -> 2.5
                u_c0, n_c0 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
                jitter_dblclick(pg, cdv_geo['fiX'], cdv_geo['fiY'], dx=4, dy=0)
                pg.wait_for_timeout(150)
                c_st1 = J(R, "({fi: S.tracks[0].clips[0].fi, fo: S.tracks[0].clips[0].fo, uLen: UNDO.length, n: DCR_HOOKS.count()})")
                ok(
                    c_st1['fi'] == 0 and abs(c_st1['fo'] - 3.0) < 1e-6 and c_st1['uLen'] == u_c0 + 1 and c_st1['n'] == n_c0 + 1,
                    'Audio Clip device fade-in dot jittery double-click -> 0 in 1 undo step (keeps fo)',
                    c_st1,
                )

                # Already-at-0 fade-in dot is a no-op
                u_c0z, n_c0z = J(R, "[UNDO.length, DCR_HOOKS.count()]")
                pg.mouse.dblclick(cdv_geo['fi0X'], cdv_geo['fiY'], delay=30)
                pg.wait_for_timeout(120)
                u_c0z2, n_c0z2 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
                ok(
                    u_c0z2 == u_c0z and n_c0z2 == n_c0z,
                    'Audio Clip device fade-in dot already at 0 is a no-op',
                    (u_c0z, u_c0z2, n_c0z, n_c0z2),
                )

                # Undo restores c.fi = 2.5
                R("undo(); renderFx(); cdvPaint();")
                pg.wait_for_timeout(120)
                ok(abs(J(R, "S.tracks[0].clips[0].fi") - 2.5) < 0.01, 'undo restores Audio Clip fade-in to 2.5')

                # 6b. Double-click on fade-out dot -> c.fo = 0 in 1 undo step, undo -> 3.0
                u_c1, n_c1 = J(R, "[UNDO.length, DCR_HOOKS.count()]")
                pg.mouse.dblclick(cdv_geo['foX'], cdv_geo['foY'], delay=30)
                pg.wait_for_timeout(150)
                c_st2 = J(R, "({fi: S.tracks[0].clips[0].fi, fo: S.tracks[0].clips[0].fo, uLen: UNDO.length, n: DCR_HOOKS.count()})")
                R("undo(); renderFx(); cdvPaint();")
                pg.wait_for_timeout(120)
                fo_rest = J(R, "S.tracks[0].clips[0].fo")
                ok(
                    c_st2['fo'] == 0 and abs(c_st2['fi'] - 2.5) < 1e-6 and c_st2['uLen'] == u_c1 + 1 and c_st2['n'] == n_c1 + 1 and abs(fo_rest - 3.0) < 0.01,
                    'Audio Clip device fade-out dot double-click -> 0 in 1 undo step, undo -> 3.0',
                    (c_st2, fo_rest),
                )

                # 6c. Spread tab guard: UI.cdvTab === 'spread' skips fade-dot double-click reset
                R("UI.cdvTab = 'spread'; renderFx(); cdvPaint();")
                pg.evaluate(WAIT_FRAME)
                n_sp = J(R, "DCR_HOOKS.count()")
                pg.mouse.dblclick(cdv_geo['fiX'], cdv_geo['fiY'], delay=30)
                pg.wait_for_timeout(120)
                sp_st = J(R, "({fi: S.tracks[0].clips[0].fi, n: DCR_HOOKS.count()})")
                R("UI.cdvTab = 'basic'; renderFx(); cdvPaint();")
                ok(
                    abs(sp_st['fi'] - 2.5) < 1e-6 and sp_st['n'] == n_sp,
                    'Audio Clip device Spread tab skips fade-dot double-click reset',
                    sp_st,
                )

            # ==================================================================
            # 7. Zero console/page errors
            # ==================================================================
            ok(len(logs) == 0, 'zero console/page errors', logs)
        finally:
            b.close()

    print(f"\nRESULT: {N[0] - len(FAIL)}/{N[0]} passed" + (f"  FAILED: {FAIL}" if FAIL else ""))
    sys.exit(0 if not FAIL else 1)


if __name__ == '__main__':
    main()
