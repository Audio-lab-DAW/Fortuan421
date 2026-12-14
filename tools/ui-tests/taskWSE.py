#!/usr/bin/env python3
# for: task GEM-50
# target: task WSE (13 Dec 2026, v1.328 stage 1 stretching engine + v1.332 DC blocker)
"""Task WSE (stretching engine stage 1 — Auto, Complex Light/Normal via Signalsmith Stretch WASM, stretchPitch + DC blocker):
   - Presence & core metadata:
     * #wseCore (<script type="text/plain">) exists, embeds Signalsmith Stretch (MIT) & WSEMod.
     * WSE, wseOn, wseSrc, wseKey, wseMName, wseLabel, wseRk, wseCost, wseAuto, wseSetMode,
       wseBar, wseItems, wseMenu, wseDone, wseWk, wseCx and cdvWse exist with expected defaults.
   - Pure helper contracts:
     * wseMName, wseLabel (Auto: prefix gated by au && !mp), wseKey (Normal/Light/off-switch
       suffixes), wseRk and wseCost (bar meters, short vs long duration, zero playback cost text).
   - Auto mode selection (wseAuto + worker drum score WRPDR):
     * Drum clip (high drum score >= 6) auto-picks 'beats' (au=1, !mp, label 'Auto: Beats')
       and renders exact stretched length with finite non-silent audio.
     * Smooth chord pad (low drum score < 6) auto-picks 'cx' (au=1, !mp, label 'Auto: Complex')
       and renders exact stretched length with finite non-silent audio.
     * Manual mode override (mp=1) is never overwritten by wseAuto.
   - Complex Normal & Light rendering:
     * Non-uniform 3-marker stereo click train renders exact length for both Normal and Light,
       distinct warpKey (|ql for Light), finite stereo audio preserving L/R balance, and all
       hits land within 5 ms of their mapped beat positions.
     * srcView(c).buf matches WARPBUF cache and 421Thalamus nbScene() uses the same buffer key.
     * wseDone smooths WSE.rate and latches WSE.err on worker error payloads.
   - Worker stretchPitch + v1.332 DC blocker + Audio Clip device (cdvWse):
     * Pure 440 Hz stereo sine shifted +7 st lands near 659.3 Hz at exact same length.
     * 440 Hz sine + +0.4 DC offset shifted +7 st still lands near 659.3 Hz with DC removed
       (|mean| < 0.05), verifying the v1.332 10 Hz high-pass DC blocker.
     * Formant shift (+4 st, semis=0) keeps 440 Hz pitch at exact same length.
     * Audio Clip device cdvWse() & cdvKey reflect WSE pitch engine and CDV_HOOKS.pitchEngine().
   - Mode menu (wseItems, wseMenu), clip menu & undo:
     * wseItems returns 5 mode chips + Complex quality section when Complex is active (and
       omits quality section for Beats/Smooth/Re-Pitch).
     * Real clicks in wseMenu (#ctxm) switch Complex -> Light -> Auto; undo() reverts mode edits.
     * clipMenu exposes 'Warp markers and quantize' submenu containing WSE mode chips.
   - Warp bar (#wzBar) integration (WQ on):
     * Entering warp view displays Complex mode in #wzBar .wqs summary pill; clicking .wqs opens
       .wqm with [data-wz="wse"]; clicking [data-wz="wse"] opens wseMenu and updates the bar.
   - Off switch (UI.wseX = false) & Smooth fallback:
     * wseOn() === false, wseItems drops back to Smooth / Beats / Re-Pitch, Complex clips get a
       '|x' key and render via Smooth fallback, and #wzBar (with WQ off) shows classic mode buttons.
   - Clean teardown & zero console/page errors.
   python3 tools/ui-tests/taskWSE.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'id="wseCore"' not in SRC or 'function wseAuto(' not in SRC:
    print('task WSE is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('wsei')) {
    sessionStorage.setItem('wsei', '1');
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


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function("()=>typeof wseAuto==='function'&&!!document.getElementById('wseCore')", timeout=30000)
    pg.wait_for_timeout(1500)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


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
    wait_ready(pg)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


def menu_info(R):
    return J(R, r"""(() => ({
      hidden: ctxm.hidden,
      heads: [...ctxm.querySelectorAll('.mh')].map(el => el.textContent.trim()),
      chips: [...ctxm.querySelectorAll('button[data-ci]')].map(b => ({
        ci: b.dataset.ci,
        label: b.textContent.trim(),
        on: b.classList.contains('on'),
        tip: b.getAttribute('title') || '',
        dis: b.disabled
      }))
    }))()""")


def click_menu_chip(pg, R, prefix):
    info = J(R, f"""(() => {{
      const bs = [...ctxm.querySelectorAll('button[data-ci]')];
      const b = bs.find(el => el.textContent.trim().startsWith({json.dumps(prefix)}));
      if (!b) return null;
      const r = b.getBoundingClientRect();
      return {{ label: b.textContent.trim(), x: r.left + r.width / 2, y: r.top + r.height / 2, w: r.width, h: r.height }};
    }})()""")
    if info and info['w'] > 0 and info['h'] > 0:
        pg.mouse.click(info['x'], info['y'])
        pg.wait_for_timeout(150)
    return info


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)
        try:
            # 1. Presence & core metadata
            pres = J(R, r"""(() => {
              const el = document.getElementById('wseCore');
              const txt = el ? el.textContent : '';
              return {
                hasWSE: typeof WSE === 'object' && WSE !== null,
                fns: ['wseOn','wseSrc','wseKey','wseMName','wseLabel','wseRk','wseCost',
                      'wseAuto','wseSetMode','wseBar','wseItems','wseMenu','wseDone',
                      'wseWk','wseCx','cdvWse'].every(k => typeof eval(k) === 'function'),
                coreTag: el ? el.tagName : null,
                coreType: el ? el.getAttribute('type') : null,
                coreLen: txt.length,
                coreHasMit: txt.includes('Signalsmith Stretch') && txt.includes('MIT'),
                coreHasMod: txt.includes('WSEMod'),
                srcMatches: wseSrc() === txt && txt.length > 50000,
                onDef: wseOn(),
                errDef: WSE.err,
                ratesOk: ['cx','cxl','beats','','pitch'].every(k => typeof WSE.rate[k] === 'number' && WSE.rate[k] > 0),
                cdvWse: cdvWse()
              };
            })()""")
            ok(
                pres['hasWSE'] and pres['fns'] and pres['coreTag'] == 'SCRIPT'
                and pres['coreType'] == 'text/plain' and pres['coreHasMit']
                and pres['coreHasMod'] and pres['srcMatches'] and pres['onDef']
                and pres['errDef'] == 0 and pres['ratesOk'] and pres['cdvWse'],
                'WSE core (#wseCore MIT Signalsmith Stretch WASM), functions, defaults and cdvWse() are wired',
                pres,
            )

            # 2. Pure helper contracts
            hlp = J(R, r"""(() => {
              const prevX = UI.wseX;
              delete UI.wseX;
              const names = {
                beats: wseMName('beats'),
                pitch: wseMName('pitch'),
                cx: wseMName('cx', ''),
                cxl: wseMName('cx', 'l'),
                smooth: wseMName('')
              };
              const labels = {
                auBeats: wseLabel({ warp: { mode: 'beats', au: 1 } }),
                auCx: wseLabel({ warp: { mode: 'cx', au: 1 } }),
                manCx: wseLabel({ warp: { mode: 'cx', au: 1, mp: 1 } }),
                manCxl: wseLabel({ warp: { mode: 'cx', q: 'l', mp: 1 } }),
                manSmooth: wseLabel({ warp: { mode: '', mp: 1 } })
              };
              const keysOn = {
                beats: wseKey({ warp: { mode: 'beats' } }),
                cx: wseKey({ warp: { mode: 'cx' } }),
                cxl: wseKey({ warp: { mode: 'cx', q: 'l' } })
              };
              UI.wseX = false;
              const keysOff = {
                beats: wseKey({ warp: { mode: 'beats' } }),
                cx: wseKey({ warp: { mode: 'cx' } }),
                cxl: wseKey({ warp: { mode: 'cx', q: 'l' } })
              };
              if (prevX === undefined) delete UI.wseX; else UI.wseX = prevX;
              const rk = { cx: wseRk('cx', ''), cxl: wseRk('cx', 'l'), beats: wseRk('beats'), pitch: wseRk('pitch'), sm: wseRk('') };
              const costShort = wseCost('cx', '', 5);
              const costLong = wseCost('cx', '', 120);
              const costBeats = wseCost('beats', '', 10);
              return { names, labels, keysOn, keysOff, rk, costShort, costLong, costBeats };
            })()""")
            ok(
                hlp['names'] == {'beats': 'Beats', 'pitch': 'Re-Pitch', 'cx': 'Complex', 'cxl': 'Complex Light', 'smooth': 'Smooth'}
                and hlp['labels'] == {
                    'auBeats': 'Auto: Beats',
                    'auCx': 'Auto: Complex',
                    'manCx': 'Complex',
                    'manCxl': 'Complex Light',
                    'manSmooth': 'Smooth',
                }
                and hlp['keysOn'] == {'beats': '', 'cx': '', 'cxl': '|ql'}
                and hlp['keysOff'] == {'beats': '', 'cx': '|x', 'cxl': '|ql|x'}
                and hlp['rk'] == {'cx': 'cx', 'cxl': 'cxl', 'beats': 'beats', 'pitch': 'pitch', 'sm': ''}
                and hlp['costShort'].startswith('Render ')
                and 'under a second' in hlp['costShort']
                and 'nothing while it plays' in hlp['costShort']
                and 'about ' in hlp['costLong']
                and '▮▯▯' in hlp['costBeats'],
                'wseMName, wseLabel, wseKey, wseRk and wseCost follow their exact contracts',
                hlp,
            )

            # 3. Auto mode selection (Drums -> Beats, Pad -> Complex) & manual override lock
            setup_res = R(r"""(async () => {
              const sl = ms => new Promise(r => setTimeout(r, ms));
              ensureCtx();
              window.__wseSaved = {
                bpm: S.bpm,
                rate: Object.assign({}, WSE.rate),
                err: WSE.err,
                tracks: S.tracks.length,
                bufIds: []
              };
              S.bpm = 120;
              const sr = 44100;
              const mkStereo = (fill, sec) => {
                const n = Math.round(sr * sec), ab = ctx.createBuffer(2, n, sr);
                fill(ab.getChannelData(0), ab.getChannelData(1), n);
                return ab;
              };
              let seed = 3;
              const rnd = () => { seed = (seed * 16807) % 2147483647; return seed / 2147483647; };
              const drumsBuf = mkStereo((L, R, n) => {
                for (let k = 0; k < 16; k++) {
                  const i0 = Math.round(k * 0.25 * sr);
                  for (let i = 0; i < sr * 0.18 && i0 + i < n; i++) {
                    const v = (k % 4 === 0 ? Math.sin(2 * Math.PI * 60 * i / sr) * 0.9 : (rnd() * 2 - 1) * 0.5) * Math.exp(-i / (sr * 0.03));
                    L[i0 + i] += v; R[i0 + i] += v;
                  }
                }
              }, 4);
              const padBuf = mkStereo((L, R, n) => {
                for (let i = 0; i < n; i++) {
                  const t = i / sr, ch = Math.floor(t / 2), env = Math.min(1, (t % 2) / 0.3);
                  const v = env * 0.2 * (Math.sin(2 * Math.PI * (220 + ch * 20) * t) + Math.sin(2 * Math.PI * (277 + ch * 20) * t) + Math.sin(2 * Math.PI * (330 + ch * 20) * t));
                  L[i] = v; R[i] = v;
                }
              }, 4);
              const clicksBuf = mkStereo((L, R, n) => {
                for (let k = 1; k <= 3; k++) {
                  const i0 = k * sr;
                  for (let j = 0; j < 400; j++) {
                    const v = Math.exp(-j / 50) * Math.sin(j * 0.7);
                    L[i0 + j] = v * 0.9;
                    R[i0 + j] = v * 0.3;
                  }
                }
              }, 4);
              const t = mkTrack('audio', null, 'WSE Test', '#5a8ad0');
              S.tracks.push(t);
              const addClip = (ab, name, start) => {
                const id = addBuf(ab);
                window.__wseSaved.bufIds.push(id);
                const c = mkClip({ start, len: 8, off: 0, name, buf: id, dur: ab.duration });
                t.clips.push(c);
                return c;
              };
              const cDrums = addClip(drumsBuf, 'WSE Drums', 0);
              const cPad = addClip(padBuf, 'WSE Pad', 12);
              const cClicks = addClip(clicksBuf, 'WSE Clicks', 24);
              window.__wse = { tid: t.id, drumsId: cDrums.id, padId: cPad.id, clicksId: cClicks.id };
              selT = t.id; selC = cClicks.id;
              layoutRows(); renderHeaders(); changed(false);

              const stats = ab => {
                const L = ab.getChannelData(0);
                let pk = 0, fin = true;
                for (let i = 0; i < L.length; i++) {
                  const v = L[i];
                  if (!Number.isFinite(v)) { fin = false; break; }
                  const a = Math.abs(v); if (a > pk) pk = a;
                }
                return { len: ab.length, ch: ab.numberOfChannels, pk: +pk.toFixed(4), fin };
              };
              const waitWarp = async c => {
                for (let i = 0; i < 300; i++) {
                  warpRun(c);
                  if (c.warp && c.warp.mode) {
                    const W = WARPBUF.get(warpKey(c));
                    if (W) return W;
                  }
                  await sl(50);
                }
                return WARPBUF.get(warpKey(c)) || null;
              };

              warpToggle(cDrums);
              cDrums.warp.pts = [{ s: 0, b: 0 }, { s: 4, b: 10 }];
              const wD = await waitWarp(cDrums);

              warpToggle(cPad);
              cPad.warp.pts = [{ s: 0, b: 0 }, { s: 4, b: 10 }];
              const wP = await waitWarp(cPad);

              const drD = WRPDR.get(cDrums.buf), drP = WRPDR.get(cPad.buf);
              const out = {
                drums: {
                  score: drD != null ? +drD.toFixed(2) : null,
                  mode: cDrums.warp.mode,
                  au: cDrums.warp.au,
                  mp: !!cDrums.warp.mp,
                  label: wseLabel(cDrums),
                  st: wD ? stats(wD.buf) : null,
                  wantLen: Math.round(10 * 60 / S.bpm * sr)
                },
                pad: {
                  score: drP != null ? +drP.toFixed(2) : null,
                  mode: cPad.warp.mode,
                  au: cPad.warp.au,
                  mp: !!cPad.warp.mp,
                  label: wseLabel(cPad),
                  st: wP ? stats(wP.buf) : null,
                  wantLen: Math.round(10 * 60 / S.bpm * sr)
                }
              };
              // Manual override must not be overwritten by wseAuto
              wseSetMode(cPad, '');
              const autoAfterManual = wseAuto(cPad);
              out.manualLock = {
                ret: autoAfterManual,
                mode: cPad.warp.mode || '',
                mp: !!cPad.warp.mp,
                au: !!cPad.warp.au,
                label: wseLabel(cPad)
              };
              return JSON.stringify(out);
            })()""")
            auto_r = json.loads(setup_res)
            ok(
                auto_r['drums']['score'] is not None and auto_r['drums']['score'] >= 6
                and auto_r['drums']['mode'] == 'beats' and auto_r['drums']['au'] == 1
                and not auto_r['drums']['mp'] and auto_r['drums']['label'] == 'Auto: Beats'
                and auto_r['drums']['st'] is not None
                and abs(auto_r['drums']['st']['len'] - auto_r['drums']['wantLen']) <= 1
                and auto_r['drums']['st']['fin'] and auto_r['drums']['st']['pk'] > 0.1,
                'Auto picks Beats for drums (score >= 6) and renders stretched stereo audio',
                auto_r['drums'],
            )
            ok(
                auto_r['pad']['score'] is not None and auto_r['pad']['score'] < 6
                and auto_r['pad']['mode'] == 'cx' and auto_r['pad']['au'] == 1
                and not auto_r['pad']['mp'] and auto_r['pad']['label'] == 'Auto: Complex'
                and auto_r['pad']['st'] is not None
                and abs(auto_r['pad']['st']['len'] - auto_r['pad']['wantLen']) <= 1
                and auto_r['pad']['st']['fin'] and auto_r['pad']['st']['pk'] > 0.05,
                'Auto picks Complex for tonal pad (score < 6) and renders stretched stereo audio',
                auto_r['pad'],
            )
            ok(
                auto_r['manualLock'] == {'ret': True, 'mode': '', 'mp': True, 'au': False, 'label': 'Smooth'},
                'Manual mode override (mp=1) clears Auto and is preserved by wseAuto()',
                auto_r['manualLock'],
            )

            # 4. Complex Normal & Light rendering: multi-marker timing, stereo balance, native parity, wseDone
            cx_res = R(r"""(async () => {
              const sl = ms => new Promise(r => setTimeout(r, ms));
              const sr = 44100;
              const c = findClip(window.__wse.clicksId).c;
              const pts = [{ s: 0, b: 0 }, { s: 1.5, b: 4 }, { s: 4, b: 9 }];
              const waitWarp = async () => {
                for (let i = 0; i < 300; i++) {
                  warpRun(c);
                  const W = WARPBUF.get(warpKey(c));
                  if (W) return W;
                  await sl(50);
                }
                return null;
              };
              const measure = async q => {
                c.warp = { on: true, mode: 'cx', mp: 1, pts: pts.map(p => Object.assign({}, p)) };
                if (q) c.warp.q = q;
                const key = warpKey(c);
                const W = await waitWarp();
                if (!W) return { ok: false, key };
                const L = W.buf.getChannelData(0), R = W.buf.getChannelData(1);
                let fin = true;
                for (let i = 0; i < L.length; i += 37) {
                  if (!Number.isFinite(L[i]) || !Number.isFinite(R[i])) { fin = false; break; }
                }
                const hits = [];
                for (let k = 1; k <= 3; k++) {
                  const b = warpMap(pts, k), want = Math.round(b * 60 / S.bpm * sr);
                  let pkL = 0, pkR = 0, first = -1;
                  for (let i = Math.max(0, want - 2000); i < Math.min(L.length, want + 2000); i++) {
                    const aL = Math.abs(L[i]), aR = Math.abs(R[i]);
                    if (aL > pkL) pkL = aL;
                    if (aR > pkR) pkR = aR;
                  }
                  for (let i = Math.max(0, want - 2000); i < Math.min(L.length, want + 2000); i++) {
                    if (Math.abs(L[i]) > pkL * 0.3) { first = i; break; }
                  }
                  hits.push({
                    k,
                    errMs: first >= 0 ? +((first - want) / sr * 1000).toFixed(2) : 999,
                    pkL: +pkL.toFixed(3),
                    pkR: +pkR.toFixed(3),
                    ratio: pkR > 0 ? +(pkL / pkR).toFixed(2) : 0
                  });
                }
                const sv = srcView(c);
                let nativeSame = null;
                if (typeof nbScene === 'function' && typeof nbKey === 'function') {
                  const sc = nbScene();
                  const nd = sc.scene.nodes.find(q2 => q2.aclips && q2.aclips.some(a => a.id === c.id || a.key === nbKey(W.buf)));
                  nativeSame = !!(nd && sc.bufs.some(b2 => b2.key === nbKey(W.buf)));
                }
                return {
                  ok: true,
                  keyTail: key.slice(-8),
                  label: wseLabel(c),
                  len: W.buf.length,
                  wantLen: Math.round(9 * 60 / S.bpm * sr),
                  ch: W.buf.numberOfChannels,
                  fin,
                  hits,
                  svSame: sv && sv.buf === W.buf,
                  nativeSame
                };
              };
              const norm = await measure('');
              const light = await measure('l');
              // wseDone rate learning & error latching
              const rateBefore = WSE.rate.cx;
              wseDone({ ms: 500, out: [new Float32Array(sr * 2)], sr, mode: 'cx', q: '', err: '' });
              const rateAfter = WSE.rate.cx;
              const errBefore = WSE.err;
              wseDone({ ms: 50, out: [new Float32Array(sr * 2)], sr, mode: '', q: '', err: 'synthetic test error' });
              const errAfter = WSE.err;
              WSE.err = errBefore;
              Object.assign(WSE.rate, window.__wseSaved.rate);
              return JSON.stringify({ norm, light, rateBefore, rateAfter, errBefore, errAfter });
            })()""")
            cx_r = json.loads(cx_res)
            for tag, exp_lbl, exp_tail in [('norm', 'Complex', '|mcx'), ('light', 'Complex Light', '|mcx|ql')]:
                d = cx_r[tag]
                hits_ok = (
                    d['ok'] and len(d['hits']) == 3
                    and all(abs(h['errMs']) <= 5.0 and h['pkL'] > 0.3 and 2.0 <= h['ratio'] <= 4.0 for h in d['hits'])
                )
                ok(
                    d['ok'] and d['label'] == exp_lbl and d['keyTail'].endswith(exp_tail)
                    and d['len'] == d['wantLen'] and d['ch'] == 2 and d['fin']
                    and hits_ok and d['svSame'] and (d['nativeSame'] is not False),
                    f'Complex {exp_lbl}: exact length, multi-marker hit timing (<= 5 ms), stereo L/R balance & 421Thalamus buffer parity',
                    d,
                )
            ok(
                cx_r['rateAfter'] > 0 and cx_r['rateAfter'] != cx_r['rateBefore']
                and cx_r['errBefore'] == 0 and cx_r['errAfter'] == 1,
                'wseDone() smooths per-mode render rate and latches WSE.err on worker fallback errors',
                {k: cx_r[k] for k in ('rateBefore', 'rateAfter', 'errBefore', 'errAfter')},
            )

            # 5. Worker stretchPitch + v1.332 DC blocker + Audio Clip device cdvWse integration
            pitch_res = R(r"""(async () => {
              const sr = 44100, n = sr * 2;
              const pureL = new Float32Array(n), pureR = new Float32Array(n);
              const dcL = new Float32Array(n), dcR = new Float32Array(n);
              for (let i = 0; i < n; i++) {
                const v = 0.3 * Math.sin(2 * Math.PI * 440 * i / sr);
                pureL[i] = v; pureR[i] = v;
                dcL[i] = 0.4 + v; dcR[i] = 0.4 + v;
              }
              const code = wseSrc() + '\n(' + wseWk.toString() + ')();\n' + wseCx.toString() +
                '\nonmessage = async e => { const d = e.data; const o = await stretchPitch(d.chs, d.sr, d.st, d.fm, d.keep); postMessage({ id: d.id, out: o }, o.map(a => a.buffer)); };';
              const url = URL.createObjectURL(new Blob([code], { type: 'text/javascript' }));
              const w = new Worker(url);
              const run = (chs, st, fm, keep) => new Promise((res, rej) => {
                const id = Math.random();
                const onm = e => { if (e.data.id === id) { w.removeEventListener('message', onm); res(e.data.out); } };
                w.addEventListener('message', onm);
                w.addEventListener('error', err => rej(err), { once: true });
                const copy = chs.map(a => a.slice());
                w.postMessage({ id, chs: copy, sr, st, fm, keep }, copy.map(a => a.buffer));
              });
              const zc = a => { let z = 0; for (let i = Math.round(sr * 0.5); i < Math.round(sr * 1.5); i++) if (a[i - 1] < 0 && a[i] >= 0) z++; return z; };
              const mean = a => { let s = 0, a0 = Math.round(sr * 0.5), a1 = Math.round(sr * 1.5); for (let i = a0; i < a1; i++) s += a[i]; return s / (a1 - a0); };
              const fin = a => { for (let i = 0; i < a.length; i += 29) if (!Number.isFinite(a[i])) return false; return true; };

              const oPure = await run([pureL, pureR], 7, 0, true);
              const oDc = await run([dcL, dcR], 7, 0, true);
              const oFm = await run([pureL, pureR], 0, 4, true);
              w.terminate();
              URL.revokeObjectURL(url);

              // Audio Clip device cdvWse / cdvKey check
              const c = findClip(window.__wse.clicksId).c;
              const B = cdvBase(c);
              c.cd = { st: 7, fm: 2 };
              const kOn = cdvKey(c, B), onFlag = cdvWse();
              CDV_HOOKS.pitchEngine(false);
              const kOff = cdvKey(c, B), offFlag = cdvWse();
              CDV_HOOKS.pitchEngine(true);
              c.cd = {};

              return JSON.stringify({
                pure: { len: oPure[0].length, fin: fin(oPure[0]), hz: zc(oPure[0]), want: +(440 * Math.pow(2, 7 / 12)).toFixed(1) },
                dc: { len: oDc[0].length, fin: fin(oDc[0]), hz: zc(oDc[0]), mean: +mean(oDc[0]).toFixed(5) },
                fm: { len: oFm[0].length, fin: fin(oFm[0]), hz: zc(oFm[0]) },
                cdv: { onFlag, offFlag, hasWOn: kOn.includes('2w'), hasWOff: kOff.includes('w'), keysDiff: kOn !== kOff }
              });
            })()""")
            pr = json.loads(pitch_res)
            ok(
                pr['pure']['len'] == 88200 and pr['pure']['fin'] and abs(pr['pure']['hz'] - pr['pure']['want']) <= 15,
                'worker stretchPitch(+7 st) shifts 440 Hz stereo sine to ~659.3 Hz at exact same length',
                pr['pure'],
            )
            ok(
                pr['dc']['len'] == 88200 and pr['dc']['fin']
                and abs(pr['dc']['hz'] - pr['pure']['want']) <= 15
                and abs(pr['dc']['mean']) < 0.05,
                'v1.332 DC blocker: +0.4 DC offset does not throw off +7 st pitch shift and DC is removed',
                pr['dc'],
            )
            ok(
                pr['fm']['len'] == 88200 and pr['fm']['fin'] and abs(pr['fm']['hz'] - 440) <= 15,
                'worker stretchPitch(semis=0, formant=+4) preserves 440 Hz pitch at exact same length',
                pr['fm'],
            )
            ok(
                pr['cdv']['onFlag'] and not pr['cdv']['offFlag']
                and pr['cdv']['hasWOn'] and not pr['cdv']['hasWOff'] and pr['cdv']['keysDiff'],
                'Audio Clip device cdvWse() & cdvKey switch cleanly via CDV_HOOKS.pitchEngine()',
                pr['cdv'],
            )

            # 6. Mode menu (wseItems, wseMenu), real clicks, undo & clipMenu integration
            items_r = J(R, r"""(() => {
              const c = findClip(window.__wse.clicksId).c;
              c.warp = { on: true, mode: 'cx', au: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 8 }] };
              const itAutoCx = wseItems(c);
              c.warp = { on: true, mode: 'beats', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 8 }] };
              const itBeats = wseItems(c);
              c.warp = { on: true, mode: 'cx', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 8 }] };
              const itManCx = wseItems(c);
              return {
                autoCxRows: itAutoCx.length,
                autoCxChips: itAutoCx[0].chips.map(x => ({ l: x.label, on: x.on, tipOk: x.tip.includes(x.label.startsWith('Auto') ? 'Auto:' : 'Render ') })),
                autoCxQualHead: itAutoCx[1] && itAutoCx[1].head,
                autoCxQual: itAutoCx[2] && itAutoCx[2].chips.map(x => ({ l: x.label, on: x.on })),
                beatsRows: itBeats.length,
                beatsActive: itBeats[0].chips.filter(x => x.on).map(x => x.label),
                manCxActive: itManCx[0].chips.filter(x => x.on).map(x => x.label)
              };
            })()""")
            ok(
                items_r['autoCxRows'] == 3
                and len(items_r['autoCxChips']) == 5
                and items_r['autoCxChips'][0]['l'] == 'Auto: Complex' and items_r['autoCxChips'][0]['on']
                and all(x['tipOk'] for x in items_r['autoCxChips'])
                and 'Complex quality' in (items_r['autoCxQualHead'] or '')
                and len(items_r['autoCxQual']) in (2, 3)
                and items_r['autoCxQual'][1]['l'].startswith('Normal') and items_r['autoCxQual'][1]['on']
                and items_r['beatsRows'] == 1 and items_r['beatsActive'] == ['Beats']
                and items_r['manCxActive'] == ['Complex'],
                'wseItems() returns 5 mode chips + Complex quality row only when Complex is active',
                items_r,
            )

            # Open wseMenu in real DOM & click Light -> Undo -> Auto
            R("(()=>{const c=findClip(window.__wse.clicksId).c;wseMenu(c,320,260)})()")
            pg.wait_for_timeout(150)
            m0 = menu_info(R)
            ok(
                not m0['hidden'] and 'Warp mode' in m0['heads']
                and any('Complex quality' in h for h in m0['heads'])
                and len(m0['chips']) in (7, 8)
                and any(x['label'] == 'Complex' and x['on'] for x in m0['chips']),
                'wseMenu() opens #ctxm with Warp mode header, 5 mode chips and Complex quality chips',
                m0,
            )
            clk_l = click_menu_chip(pg, R, 'Light')
            st_l = J(R, r"""(() => {
              const c = findClip(window.__wse.clicksId).c;
              return { hidden: ctxm.hidden, mode: c.warp.mode, q: c.warp.q, mp: !!c.warp.mp, label: wseLabel(c) };
            })()""")
            ok(
                clk_l is not None and st_l == {'hidden': True, 'mode': 'cx', 'q': 'l', 'mp': True, 'label': 'Complex Light'},
                'Clicking Light chip in wseMenu switches clip to Complex Light and closes menu',
                st_l,
            )
            R("undo()")
            pg.wait_for_timeout(150)
            st_u = J(R, r"""(() => {
              const c = findClip(window.__wse.clicksId).c;
              return { mode: c.warp && c.warp.mode, q: c.warp && c.warp.q || '', mp: !!(c.warp && c.warp.mp), label: wseLabel(c) };
            })()""")
            ok(
                st_u == {'mode': 'cx', 'q': '', 'mp': True, 'label': 'Complex'},
                'undo() reverts wseSetMode() quality change back to Complex Normal',
                st_u,
            )

            # Click Auto chip in wseMenu
            R("(()=>{const c=findClip(window.__wse.clicksId).c;wseMenu(c,320,260)})()")
            pg.wait_for_timeout(150)
            clk_a = click_menu_chip(pg, R, 'Auto')
            st_a = J(R, r"""(() => {
              const c = findClip(window.__wse.clicksId).c;
              return { hidden: ctxm.hidden, hasMode: 'mode' in c.warp, mp: !!c.warp.mp, au: !!c.warp.au };
            })()""")
            ok(
                clk_a is not None and st_a['hidden'] and not st_a['mp'],
                'Clicking Auto chip in wseMenu clears manual lock (mp) so Auto re-picks for the clip',
                st_a,
            )

            # Verify clipMenu exposes WSE items inside 'Warp markers and quantize'
            cm_r = J(R, r"""(() => {
              const f = findClip(window.__wse.clicksId);
              f.c.warp = { on: true, mode: 'cx', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 8 }] };
              clipMenu(320, 260, f.t, f.c);
              const sub = MENU.find(x => x && x.label === 'Warp markers and quantize');
              const kids = sub && Array.isArray(sub.kids) ? sub.kids : [];
              const modeHead = kids.findIndex(x => x && x.head === 'Warp mode');
              const modeChips = modeHead >= 0 && kids[modeHead + 1] && kids[modeHead + 1].chips
                ? kids[modeHead + 1].chips.map(x => x.label) : [];
              const hasQual = kids.some(x => x && x.head && x.head.includes('Complex quality'));
              closeMenu();
              return { foundSub: !!sub, modeHead, modeChips, hasQual };
            })()""")
            ok(
                cm_r['foundSub'] and cm_r['modeHead'] >= 0
                and cm_r['modeChips'] == ['Auto', 'Beats', 'Complex', 'Re-Pitch', 'Smooth']
                and cm_r['hasQual'],
                'clipMenu includes WSE mode chips and Complex quality inside Warp markers and quantize',
                cm_r,
            )

            # 7. Warp bar (#wzBar) integration (with default WQ on)
            R(r"""(() => {
              const f = findClip(window.__wse.clicksId);
              f.c.warp = { on: true, mode: 'cx', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 8 }] };
              WZ_HOOKS.enter(f.c);
            })()""")
            pg.wait_for_function(
                "()=>!WZ_HOOKS.state().a && document.getElementById('wzBar') && !document.getElementById('wzBar').hidden",
                timeout=10000,
            )
            pg.evaluate(WAIT_FRAME)
            wz0 = J(R, r"""(() => {
              const bar = document.getElementById('wzBar');
              const wqs = bar && bar.querySelector('.wqs');
              const btn = bar && bar.querySelector('[data-wz="wse"]');
              const r = wqs ? wqs.getBoundingClientRect() : null;
              return {
                on: WZ_HOOKS.state().on,
                barVis: !!(bar && !bar.hidden),
                isWq: !!(bar && bar.classList.contains('wq')),
                wqsTxt: wqs ? wqs.textContent.trim() : null,
                wqsBox: r ? { x: r.left + r.width / 2, y: r.top + r.height / 2, w: r.width, h: r.height } : null,
                btnTxt: btn ? btn.textContent.trim() : null
              };
            })()""")
            ok(
                wz0['on'] and wz0['barVis'] and wz0['btnTxt'] == 'Mode: Complex ▾'
                and (not wz0['isWq'] or ('Complex' in (wz0['wqsTxt'] or ''))),
                'Warp bar (#wzBar) shows WSE Mode: Complex chip (and Complex in WQ summary pill)',
                wz0,
            )
            # Open WQ bar pill (if WQ active) and click [data-wz="wse"] to open wseMenu, then pick Light
            if wz0['isWq'] and wz0['wqsBox'] and wz0['wqsBox']['w'] > 0:
                pg.mouse.click(wz0['wqsBox']['x'], wz0['wqsBox']['y'])
                pg.wait_for_timeout(150)
            wse_btn = J(R, r"""(() => {
              const btn = document.querySelector('#wzBar [data-wz="wse"]');
              if (!btn) return null;
              const r = btn.getBoundingClientRect();
              return { x: r.left + r.width / 2, y: r.top + r.height / 2, w: r.width, h: r.height };
            })()""")
            if wse_btn and wse_btn['w'] > 0 and wse_btn['h'] > 0:
                pg.mouse.click(wse_btn['x'], wse_btn['y'])
                pg.wait_for_timeout(150)
            m_wz = menu_info(R)
            ok(
                wse_btn is not None and wse_btn['w'] > 0
                and not m_wz['hidden'] and 'Warp mode' in m_wz['heads']
                and any('Complex quality' in h for h in m_wz['heads']),
                'Clicking [data-wz="wse"] in #wzBar opens wseMenu with Warp mode and Complex quality',
                m_wz,
            )
            click_menu_chip(pg, R, 'Light')
            pg.evaluate(WAIT_FRAME)
            wz1 = J(R, r"""(() => {
              const bar = document.getElementById('wzBar');
              const btn = bar && bar.querySelector('[data-wz="wse"]');
              const wqs = bar && bar.querySelector('.wqs');
              const c = findClip(window.__wse.clicksId).c;
              return {
                q: c.warp && c.warp.q,
                btnTxt: btn ? btn.textContent.trim() : null,
                wqsTxt: wqs ? wqs.textContent.trim() : null
              };
            })()""")
            ok(
                wz1['q'] == 'l' and wz1['btnTxt'] == 'Mode: Complex Light ▾'
                and (wz1['wqsTxt'] is None or 'Complex Light' in wz1['wqsTxt']),
                'Selecting Complex Light from #wzBar mode menu updates wseBar() label immediately',
                wz1,
            )
            R("WZ_HOOKS.leave()")
            pg.wait_for_function("()=>!WZ_HOOKS.state().on && !WZ_HOOKS.state().a", timeout=10000)

            # 8. Off switch (UI.wseX = false): classic 3-chip menu, Smooth fallback render & classic #wzBar
            off_res = R(r"""(async () => {
              const sl = ms => new Promise(r => setTimeout(r, ms));
              const c = findClip(window.__wse.clicksId).c;
              c.warp = { on: true, mode: 'cx', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 9 }] };
              const kOn = warpKey(c);
              UI.wseX = false;
              const onFlag = wseOn();
              const kOff = warpKey(c);
              const items = wseItems(c);
              for (let i = 0; i < 300; i++) {
                warpRun(c);
                if (WARPBUF.has(kOff)) break;
                await sl(50);
              }
              const W = WARPBUF.get(kOff);
              let pk = 0, fin = true;
              if (W) {
                const L = W.buf.getChannelData(0);
                for (let i = 0; i < L.length; i++) {
                  if (!Number.isFinite(L[i])) { fin = false; break; }
                  const a = Math.abs(L[i]); if (a > pk) pk = a;
                }
              }
              UI.wqX = false;
              WZ_HOOKS.enter(c);
              for (let i = 0; i < 80 && (WZ_HOOKS.state().a || !document.getElementById('wzBar') || document.getElementById('wzBar').hidden); i++) await sl(50);
              const bar = document.getElementById('wzBar');
              const classicBtns = bar ? [...bar.querySelectorAll('button[data-wz]')].map(el => el.dataset.wz) : [];
              WZ_HOOKS.leave();
              for (let i = 0; i < 80 && WZ_HOOKS.state().a; i++) await sl(50);
              delete UI.wqX;
              delete UI.wseX;
              return JSON.stringify({
                onFlag,
                kChanged: kOff !== kOn && kOff.endsWith('|x'),
                menuLabels: items[0].chips.map(x => x.label),
                menuRows: items.length,
                rendered: !!W,
                len: W ? W.buf.length : 0,
                wantLen: Math.round(9 * 60 / S.bpm * 44100),
                fin,
                pk: +pk.toFixed(4),
                classicHasWse: classicBtns.includes('wse'),
                classicHasModes: ['m:beats', 'm:', 'm:pitch'].every(x => classicBtns.includes(x)),
                restoredOn: wseOn()
              });
            })()""")
            off_r = json.loads(off_res)
            ok(
                not off_r['onFlag'] and off_r['kChanged']
                and off_r['menuRows'] == 1 and off_r['menuLabels'] == ['Smooth', 'Beats', 'Re-Pitch']
                and off_r['rendered'] and off_r['len'] == off_r['wantLen']
                and off_r['fin'] and off_r['pk'] > 0.1
                and not off_r['classicHasWse'] and off_r['classicHasModes']
                and off_r['restoredOn'],
                'Off switch (UI.wseX=false) falls back cleanly to Smooth render, 3-chip menu and classic #wzBar',
                off_r,
            )

            # 9. Clean teardown & zero console/page errors
            clean = J(R, r"""(() => {
              closeMenu();
              if (WZ_HOOKS.state().on) WZ_HOOKS.leave();
              delete UI.wseX;
              delete UI.wqX;
              const sv = window.__wseSaved;
              if (sv) {
                S.bpm = sv.bpm;
                Object.assign(WSE.rate, sv.rate);
                WSE.err = sv.err;
                for (const id of sv.bufIds) {
                  for (const k of [...WARPBUF.keys()]) if (k.startsWith(id + '|')) WARPBUF.delete(k);
                  WRPON.delete(id);
                  WRPDR.delete(id);
                  BUFS.delete(id);
                }
              }
              if (window.__wse) {
                for (const cid of [window.__wse.drumsId, window.__wse.padId, window.__wse.clicksId]) {
                  WRPLAST.delete(cid);
                  if (typeof WZ === 'object' && WZ) { WZ.dft.delete(cid); WZ.org.delete(cid); }
                }
                S.tracks = S.tracks.filter(t => t.id !== window.__wse.tid);
                delete window.__wse;
              }
              delete window.__wseSaved;
              selC = null;
              layoutRows(); renderHeaders(); changed(false);
              return { tracks: S.tracks.length, on: wseOn(), wzOn: WZ_HOOKS.state().on };
            })()""")
            ok(clean['on'] and not clean['wzOn'], 'Clean state restoration after WSE tests', clean)
            ok(len(logs) == 0, 'Zero console/page errors during task WSE test run', logs[:5])
        finally:
            b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f" (FAILED: {FAIL})" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
