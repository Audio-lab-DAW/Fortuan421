#!/usr/bin/env python3
# for: task GEM-54
# target: task WSH (13 Dec 2026, v1.358: Complex High stretching, attacks kept at speed 1, busy bass lines in time domain)
"""Task WSH (stretching engine stage 3 — Complex High via _wseRenderHigh / wse_high.h):
   - Presence & core WASM metadata:
     * #wseCore (<script type="text/plain">) embeds wse_high.h comment, WSEMod and _wseRenderHigh export.
     * WSE.rate.cxh exists (> WSE.rate.cx > WSE.rate.cxl); wseWk maps q='h' -> cheap=2 and wseCx
       dispatches cheap===2 && !sh to M._wseRenderHigh.
   - Pure helper contracts for Complex High:
     * wseMName('cx', 'h') -> 'Complex High', wseLabel() -> 'Complex High' / 'Auto: Complex High',
       wseRk('cx', 'h') -> 'cxh', wseKey() -> '|qh' (or '|qh|x' when UI.wseX = false).
     * wseCost('cx', 'h', dur) ALWAYS shows 3 heavy bars ('▮▮▮'), even if WSE.rate.cxh is lowered
       below 0.012, and includes duration text + 'nothing while it plays'.
   - Direct WASM worker path verification (_wseRenderHigh return codes & DSP paths):
     * Slowed-down busy psy-bass groove (145 BPM, 1.25x slowdown): _wseRenderHigh returns 2
       (400 Hz zero-phase LP + WSOLA bass splitter engaged), exact length, finite non-silent stereo.
     * Sped-up busy psy-bass groove (0.80x speedup): _wseRenderHigh returns 1 (bass splitter off
       on speedup, plain map kept), exact length, finite non-silent stereo.
     * Slowed-down high-frequency clicks (no bass rise < 400 Hz): _wseRenderHigh returns 1
       (transient-preserving bent map only), exact length, finite non-silent stereo.
     * Very short clip (< 1024 samples FFT window): _wseRenderHigh returns 1 safely with zero NaN/Inf.
     * wseCx(..., st=+7, fm=0, fk=true, cheap=2) falls back to _wseRender (Normal preset) when
       pitch/formant shift is active, shifting 440 Hz sine to ~659.3 Hz at exact same length.
   - Full end-to-end warp worker rendering (warpRun / WARPBUF / srcView / 421Thalamus):
     * Multi-marker stereo click train: Normal (|mcx) vs High (|mcx|qh) both render exact length,
       finite stereo audio preserving L/R balance (~3:1), all hits within 10 ms of mapped beats,
       and srcView(c).buf + nbScene() parity.
     * Slowed-down busy psy-bass groove (1.25x): Normal vs High both render exact length with
       finite non-silent audio, and High output differs measurably from Normal (RMS diff > 0.05),
       proving _wseRenderHigh ran end-to-end.
     * wseDone() updates WSE.rate.cxh independently of WSE.rate.cx / WSE.rate.cxl.
   - Menus (wseItems, wseMenu, clipMenu), toast, validation & undo:
     * wseItems() shows 3 Complex quality chips (Light, Normal, High) when Complex is active; High
       chip shows estimated time and tip mentioning 'heavy.', 'attack stays sharp', 'busy bass line'
       and 'Render ▮▮▮'; non-Complex modes omit the quality row.
     * Real clicks in wseMenu (#ctxm) switch Normal -> High (updating c.warp.q='h', wseLabel,
       and toast with 'Complex High' + 'heavy render' + 'Render ▮▮▮'), undo() reverts to Normal,
       clicking Normal deletes c.warp.q, and wseSetMode(c, 'cx', 'invalid') sanitizes invalid q.
     * clipMenu 'Warp markers and quantize' submenu exposes all 3 Complex quality chips including High.
   - Warp bar (#wzBar) integration (WQ on):
     * Entering warp view on a Complex High clip shows 'Mode: Complex High ▾' (and 'Complex High'
       in .wqs summary pill); clicking [data-wz="wse"] opens wseMenu with High active, and switching
       Normal <-> High updates #wzBar immediately via wseBar().
   - Off switch (UI.wseX = false) fallback:
     * Complex High clip gets '|qh|x' key, wseItems drops to 3 classic chips (no quality row),
       and warpRun renders finite non-silent audio via Smooth fallback.
   - Clean teardown & zero console/page errors.
   python3 tools/ui-tests/taskWSH.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'M._wseRenderHigh' not in SRC or "'|qh'" not in SRC:
    print('task WSH is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('wshi')) {
    sessionStorage.setItem('wshi', '1');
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
    pg.wait_for_function("()=>typeof wseItems==='function'&&!!document.getElementById('wseCore')", timeout=30000)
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
            # 1. Presence & core WASM metadata
            pres = J(R, r"""(() => {
              const el = document.getElementById('wseCore');
              const txt = el ? el.textContent : '';
              return {
                coreTag: el ? el.tagName : null,
                coreType: el ? el.getAttribute('type') : null,
                hasHighComment: txt.includes('wse_high.h') && txt.includes('Complex High'),
                hasMod: txt.includes('WSEMod'),
                hasExport: txt.includes('_wseRenderHigh'),
                rateCxh: WSE.rate.cxh,
                rateCx: WSE.rate.cx,
                rateCxl: WSE.rate.cxl,
                wkMapsHigh: wseWk.toString().includes("d.q==='h'?2:0"),
                cxCallsHigh: wseCx.toString().includes('M._wseRenderHigh')
              };
            })()""")
            ok(
                pres['coreTag'] == 'SCRIPT' and pres['coreType'] == 'text/plain'
                and pres['hasHighComment'] and pres['hasMod'] and pres['hasExport']
                and isinstance(pres['rateCxh'], (int, float))
                and pres['rateCxh'] > pres['rateCx'] > pres['rateCxl'] > 0
                and pres['wkMapsHigh'] and pres['cxCallsHigh'],
                'WSH core (#wseCore _wseRenderHigh), WSE.rate.cxh and worker High dispatch are wired',
                pres,
            )

            # 2. Pure helper contracts for Complex High (including always-heavy 3-bar override)
            hlp = J(R, r"""(() => {
              const prevX = UI.wseX;
              const prevCxh = WSE.rate.cxh;
              delete UI.wseX;
              const nameH = wseMName('cx', 'h');
              const lblMan = wseLabel({ warp: { mode: 'cx', q: 'h', mp: 1 } });
              const lblAu = wseLabel({ warp: { mode: 'cx', q: 'h', au: 1 } });
              const rkH = wseRk('cx', 'h');
              const keyOn = wseKey({ warp: { mode: 'cx', q: 'h' } });
              UI.wseX = false;
              const keyOff = wseKey({ warp: { mode: 'cx', q: 'h' } });
              if (prevX === undefined) delete UI.wseX; else UI.wseX = prevX;
              const costShort = wseCost('cx', 'h', 5);
              const costLong = wseCost('cx', 'h', 120);
              // High must always show 3 heavy bars even when measured rate is tiny
              WSE.rate.cxh = 0.001;
              const costTinyRate = wseCost('cx', 'h', 5);
              WSE.rate.cxh = prevCxh;
              return { nameH, lblMan, lblAu, rkH, keyOn, keyOff, costShort, costLong, costTinyRate };
            })()""")
            ok(
                hlp['nameH'] == 'Complex High'
                and hlp['lblMan'] == 'Complex High'
                and hlp['lblAu'] == 'Auto: Complex High'
                and hlp['rkH'] == 'cxh'
                and hlp['keyOn'] == '|qh'
                and hlp['keyOff'] == '|qh|x'
                and 'Render ▮▮▮' in hlp['costShort']
                and 'under a second' in hlp['costShort']
                and 'nothing while it plays' in hlp['costShort']
                and 'Render ▮▮▮' in hlp['costLong']
                and 'about ' in hlp['costLong']
                and 'Render ▮▮▮' in hlp['costTinyRate'],
                'wseMName, wseLabel, wseRk, wseKey and always-heavy 3-bar wseCost match WSH contracts',
                hlp,
            )

            # 3. Direct WASM worker verification (_wseRenderHigh return codes 1/2, edge cases & pitch fallback)
            wasm_res = R(r"""(async () => {
              const sr = 48000;
              const code = wseSrc() + '\n(' + wseWk.toString() + ')();\n' + wseCx.toString() +
                '\nonmessage = async e => {' +
                '  const d = e.data; const M = await stretchCore();' +
                '  if (d.t === "high") {' +
                '    const C = d.chs.length, N = d.chs[0].length;' +
                '    const outN = Math.max(1, Math.round(d.pts[d.pts.length - 1].t * d.sr));' +
                '    const pad = Math.ceil(d.sr * 2), stride = N + pad;' +
                '    const ip = M._wseAlloc(C * stride * 4), op = M._wseAlloc(C * outN * 4), mp = M._wseAlloc(d.pts.length * 16);' +
                '    for (let c = 0; c < C; c++) M.HEAPF32.set(d.chs[c], (ip >> 2) + c * stride);' +
                '    d.pts.forEach((p, i) => { M.HEAPF64[(mp >> 3) + 2 * i] = p.s * d.sr; M.HEAPF64[(mp >> 3) + 2 * i + 1] = p.t * d.sr; });' +
                '    const ret = M._wseRenderHigh(ip, C, N, stride, op, outN, mp, d.pts.length, d.sr);' +
                '    const out = [];' +
                '    for (let c = 0; c < C; c++) out.push(M.HEAPF32.slice((op >> 2) + c * outN, (op >> 2) + (c + 1) * outN));' +
                '    M._wseFree(ip); M._wseFree(op); M._wseFree(mp);' +
                '    postMessage({ id: d.id, ret, out }, out.map(a => a.buffer));' +
                '  } else if (d.t === "cxPitchHigh") {' +
                '    const out = wseCx(M, d.chs, d.sr, d.pts, d.st, d.fm, true, 2);' +
                '    postMessage({ id: d.id, ret: 0, out }, out.map(a => a.buffer));' +
                '  }' +
                '};';
              const url = URL.createObjectURL(new Blob([code], { type: 'text/javascript' }));
              const w = new Worker(url);
              const call = msg => new Promise((res, rej) => {
                const id = Math.random();
                const onm = e => { if (e.data.id === id) { w.removeEventListener('message', onm); res(e.data); } };
                w.addEventListener('message', onm);
                w.addEventListener('error', err => rej(err), { once: true });
                const chs = msg.chs.map(a => a.slice());
                w.postMessage(Object.assign({}, msg, { id, chs }), chs.map(a => a.buffer));
              });
              const stats = out => {
                const L = out[0], R = out[1] || out[0];
                let pk = 0, bad = 0;
                for (let i = 0; i < L.length; i++) {
                  if (!Number.isFinite(L[i]) || !Number.isFinite(R[i])) { bad++; break; }
                  const a = Math.max(Math.abs(L[i]), Math.abs(R[i]));
                  if (a > pk) pk = a;
                }
                return { len: L.length, ch: out.length, pk: +pk.toFixed(4), bad };
              };

              // Busy psy groove (4 s, 145 BPM: kick + 3 16th bass notes per beat)
              const bt = 60 / 145, n4 = sr * 4;
              const gL = new Float32Array(n4), gR = new Float32Array(n4);
              for (let b = 0; b * bt < 4; b++) {
                const i0 = Math.round(b * bt * sr);
                for (let i = 0; i < sr * 0.12 && i0 + i < n4; i++) {
                  const e = i / sr;
                  const v = 0.6 * Math.sin(2 * Math.PI * (50 * e + 4 * (1 - Math.exp(-30 * e)))) * Math.exp(-12 * e);
                  gL[i0 + i] += v; gR[i0 + i] += v;
                }
                for (let k = 1; k < 4; k++) {
                  const j0 = i0 + Math.round(k * bt / 4 * sr), L = Math.round(bt / 4 * sr * 0.8);
                  for (let i = 0; i < L && j0 + i < n4; i++) {
                    const e = i / sr;
                    const v = 0.35 * Math.tanh(3 * Math.sin(2 * Math.PI * 55 * e)) * Math.min(1, i / 48) * Math.min(1, (L - i) / 96);
                    gL[j0 + i] += v; gR[j0 + i] += v * 0.9;
                  }
                }
              }
              // High-frequency clicks (no bass rise < 400 Hz)
              const cL = new Float32Array(n4), cR = new Float32Array(n4);
              for (let k = 1; k <= 3; k++) {
                const i0 = k * sr;
                for (let j = 0; j < 400; j++) {
                  const v = Math.exp(-j / 50) * Math.sin(j * 0.7);
                  cL[i0 + j] = v * 0.9; cR[i0 + j] = v * 0.3;
                }
              }
              // Short clip (< 1024 samples)
              const sL = new Float32Array(512), sR = new Float32Array(512);
              for (let i = 0; i < 512; i++) {
                const v = 0.3 * Math.sin(2 * Math.PI * 440 * i / sr);
                sL[i] = v; sR[i] = v;
              }
              // 2 s 440 Hz sine for cheap=2 + pitch-shift fallback
              const n2 = sr * 2;
              const pL = new Float32Array(n2), pR = new Float32Array(n2);
              for (let i = 0; i < n2; i++) {
                const v = 0.3 * Math.sin(2 * Math.PI * 440 * i / sr);
                pL[i] = v; pR[i] = v;
              }

              const rSlow = await call({ t: 'high', chs: [gL, gR], sr, pts: [{ s: 0, t: 0 }, { s: 4, t: 5 }] });
              const rFast = await call({ t: 'high', chs: [gL, gR], sr, pts: [{ s: 0, t: 0 }, { s: 4, t: 3.2 }] });
              const rClk = await call({ t: 'high', chs: [cL, cR], sr, pts: [{ s: 0, t: 0 }, { s: 1.5, t: 2.0 }, { s: 4, t: 4.5 }] });
              const rShort = await call({ t: 'high', chs: [sL, sR], sr, pts: [{ s: 0, t: 0 }, { s: 512 / sr, t: 640 / sr }] });
              const rPitch = await call({ t: 'cxPitchHigh', chs: [pL, pR], sr, pts: [{ s: 0, t: 0 }, { s: 2, t: 2 }], st: 7, fm: 0 });
              w.terminate();
              URL.revokeObjectURL(url);

              let zc = 0;
              const pOut = rPitch.out[0];
              for (let i = Math.round(sr * 0.5); i < Math.round(sr * 1.5); i++) {
                if (pOut[i - 1] < 0 && pOut[i] >= 0) zc++;
              }
              return JSON.stringify({
                slow: Object.assign({ ret: rSlow.ret, want: Math.round(5 * sr) }, stats(rSlow.out)),
                fast: Object.assign({ ret: rFast.ret, want: Math.round(3.2 * sr) }, stats(rFast.out)),
                clk: Object.assign({ ret: rClk.ret, want: Math.round(4.5 * sr) }, stats(rClk.out)),
                short: Object.assign({ ret: rShort.ret, want: 640 }, stats(rShort.out)),
                pitch: Object.assign({ hz: zc, wantHz: +(440 * Math.pow(2, 7 / 12)).toFixed(1), wantLen: n2 }, stats(rPitch.out))
              });
            })()""")
            wr = json.loads(wasm_res)
            ok(
                wr['slow']['ret'] == 2 and wr['slow']['len'] == wr['slow']['want']
                and wr['slow']['ch'] == 2 and wr['slow']['bad'] == 0 and 0.1 < wr['slow']['pk'] < 2.0,
                '_wseRenderHigh engages 400 Hz WSOLA bass splitter (ret=2) on slowed-down busy bass groove',
                wr['slow'],
            )
            ok(
                wr['fast']['ret'] == 1 and wr['fast']['len'] == wr['fast']['want']
                and wr['fast']['ch'] == 2 and wr['fast']['bad'] == 0 and 0.1 < wr['fast']['pk'] < 2.0,
                '_wseRenderHigh keeps bass splitter off (ret=1) when busy bass groove is sped up',
                wr['fast'],
            )
            ok(
                wr['clk']['ret'] == 1 and wr['clk']['len'] == wr['clk']['want']
                and wr['clk']['ch'] == 2 and wr['clk']['bad'] == 0 and wr['clk']['pk'] > 0.3,
                '_wseRenderHigh uses bent-map Signalsmith only (ret=1) on non-bass transient clicks',
                wr['clk'],
            )
            ok(
                wr['short']['ret'] == 1 and wr['short']['len'] == wr['short']['want']
                and wr['short']['bad'] == 0 and wr['short']['pk'] > 0.05,
                '_wseRenderHigh handles clips shorter than the 1024-sample FFT window safely',
                wr['short'],
            )
            ok(
                wr['pitch']['len'] == wr['pitch']['wantLen'] and wr['pitch']['bad'] == 0
                and abs(wr['pitch']['hz'] - wr['pitch']['wantHz']) <= 15,
                'wseCx(cheap=2) with pitch shift falls back to _wseRender Normal and shifts 440 Hz -> ~659.3 Hz',
                wr['pitch'],
            )

            # 4. End-to-end warp worker rendering (clicks & psy groove: Normal vs High, srcView, nbScene, wseDone)
            e2e_res = R(r"""(async () => {
              const sl = ms => new Promise(r => setTimeout(r, ms));
              ensureCtx();
              window.__wshSaved = {
                bpm: S.bpm,
                rate: Object.assign({}, WSE.rate),
                err: WSE.err,
                tracks: S.tracks.length,
                bufIds: []
              };
              S.bpm = 120;
              const sr = 48000;
              const mkStereo = (fill, sec) => {
                const n = Math.round(sr * sec), ab = ctx.createBuffer(2, n, sr);
                fill(ab.getChannelData(0), ab.getChannelData(1), n);
                return ab;
              };
              const clicksBuf = mkStereo((L, R, n) => {
                for (let k = 1; k <= 3; k++) {
                  const i0 = k * sr;
                  for (let j = 0; j < 400; j++) {
                    const v = Math.exp(-j / 50) * Math.sin(j * 0.7);
                    L[i0 + j] = v * 0.9; R[i0 + j] = v * 0.3;
                  }
                }
              }, 4);
              const bt = 60 / 145;
              const grooveBuf = mkStereo((L, R, n) => {
                for (let b = 0; b * bt < 4; b++) {
                  const i0 = Math.round(b * bt * sr);
                  for (let i = 0; i < sr * 0.12 && i0 + i < n; i++) {
                    const e = i / sr;
                    const v = 0.6 * Math.sin(2 * Math.PI * (50 * e + 4 * (1 - Math.exp(-30 * e)))) * Math.exp(-12 * e);
                    L[i0 + i] += v; R[i0 + i] += v;
                  }
                  for (let k = 1; k < 4; k++) {
                    const j0 = i0 + Math.round(k * bt / 4 * sr), Ln = Math.round(bt / 4 * sr * 0.8);
                    for (let i = 0; i < Ln && j0 + i < n; i++) {
                      const e = i / sr;
                      const v = 0.35 * Math.tanh(3 * Math.sin(2 * Math.PI * 55 * e)) * Math.min(1, i / 48) * Math.min(1, (Ln - i) / 96);
                      L[j0 + i] += v; R[j0 + i] += v * 0.9;
                    }
                  }
                }
              }, 4);

              const t = mkTrack('audio', null, 'WSH Test', '#d07a4a');
              S.tracks.push(t);
              const addClip = (ab, name, start) => {
                const id = addBuf(ab);
                window.__wshSaved.bufIds.push(id);
                const c = mkClip({ start, len: 8, off: 0, name, buf: id, dur: ab.duration });
                t.clips.push(c);
                return c;
              };
              const cClicks = addClip(clicksBuf, 'WSH Clicks', 0);
              const cGroove = addClip(grooveBuf, 'WSH Groove', 12);
              window.__wsh = { tid: t.id, clicksId: cClicks.id, grooveId: cGroove.id };
              selT = t.id; selC = cGroove.id;
              layoutRows(); renderHeaders(); changed(false);

              const waitWarp = async c => {
                for (let i = 0; i < 400; i++) {
                  warpRun(c);
                  const W = WARPBUF.get(warpKey(c));
                  if (W) return W;
                  await sl(50);
                }
                return null;
              };

              // Clicks: Normal vs High on 3-marker map
              const cPts = [{ s: 0, b: 0 }, { s: 1.5, b: 4 }, { s: 4, b: 9 }];
              const runClicks = async q => {
                cClicks.warp = { on: true, mode: 'cx', mp: 1, pts: cPts.map(p => Object.assign({}, p)) };
                if (q) cClicks.warp.q = q;
                const key = warpKey(cClicks);
                const W = await waitWarp(cClicks);
                if (!W) return { ok: false, key };
                const L = W.buf.getChannelData(0), R = W.buf.getChannelData(1);
                let fin = true;
                for (let i = 0; i < L.length; i += 37) {
                  if (!Number.isFinite(L[i]) || !Number.isFinite(R[i])) { fin = false; break; }
                }
                const hits = [];
                for (let k = 1; k <= 3; k++) {
                  const b = warpMap(cPts, k), want = Math.round(b * 60 / S.bpm * sr);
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
                    ratio: pkR > 0 ? +(pkL / pkR).toFixed(2) : 0
                  });
                }
                const sv = srcView(cClicks);
                let nativeSame = null;
                if (typeof nbScene === 'function' && typeof nbKey === 'function') {
                  const sc = nbScene();
                  const nd = sc.scene.nodes.find(q2 => q2.aclips && q2.aclips.some(a => a.id === cClicks.id || a.key === nbKey(W.buf)));
                  nativeSame = !!(nd && sc.bufs.some(b2 => b2.key === nbKey(W.buf)));
                }
                return {
                  ok: true,
                  keyTail: key.slice(-8),
                  label: wseLabel(cClicks),
                  len: W.buf.length,
                  wantLen: Math.round(9 * 60 / S.bpm * sr),
                  ch: W.buf.numberOfChannels,
                  fin,
                  hits,
                  svSame: sv && sv.buf === W.buf,
                  nativeSame
                };
              };
              const clkN = await runClicks('');
              const clkH = await runClicks('h');

              // Groove slowed 1.25x (4 s -> 5 s = 10 beats at 120 BPM): Normal vs High
              const gPts = [{ s: 0, b: 0 }, { s: 4, b: 10 }];
              cGroove.warp = { on: true, mode: 'cx', mp: 1, pts: gPts.map(p => Object.assign({}, p)) };
              const gWN = await waitWarp(cGroove);
              const kGN = warpKey(cGroove);
              cGroove.warp = { on: true, mode: 'cx', q: 'h', mp: 1, pts: gPts.map(p => Object.assign({}, p)) };
              const gWH = await waitWarp(cGroove);
              const kGH = warpKey(cGroove);

              let gInfo = { ok: false };
              if (gWN && gWH) {
                const nL = gWN.buf.getChannelData(0), hL = gWH.buf.getChannelData(0);
                let pkN = 0, pkH = 0, badN = 0, badH = 0, dSq = 0;
                const len = Math.min(nL.length, hL.length);
                for (let i = 0; i < len; i++) {
                  if (!Number.isFinite(nL[i])) badN++;
                  if (!Number.isFinite(hL[i])) badH++;
                  const aN = Math.abs(nL[i]), aH = Math.abs(hL[i]);
                  if (aN > pkN) pkN = aN;
                  if (aH > pkH) pkH = aH;
                  const dd = nL[i] - hL[i];
                  dSq += dd * dd;
                }
                gInfo = {
                  ok: true,
                  lenN: gWN.buf.length,
                  lenH: gWH.buf.length,
                  wantLen: Math.round(5 * sr),
                  pkN: +pkN.toFixed(4),
                  pkH: +pkH.toFixed(4),
                  badN,
                  badH,
                  rmsDiff: +Math.sqrt(dSq / len).toFixed(4),
                  keysDistinct: kGN !== kGH && kGH.endsWith('|mcx|qh')
                };
              }

              // wseDone updates WSE.rate.cxh independently of cx / cxl
              const rBefore = { cx: WSE.rate.cx, cxl: WSE.rate.cxl, cxh: WSE.rate.cxh };
              wseDone({ ms: 800, out: [new Float32Array(sr * 2)], sr, mode: 'cx', q: 'h', err: '' });
              const rAfter = { cx: WSE.rate.cx, cxl: WSE.rate.cxl, cxh: WSE.rate.cxh };
              Object.assign(WSE.rate, window.__wshSaved.rate);

              return JSON.stringify({ clkN, clkH, gInfo, rBefore, rAfter });
            })()""")
            er = json.loads(e2e_res)
            for tag, exp_lbl, exp_tail, max_ms in [
                ('clkN', 'Complex', '|mcx', 5.0),
                ('clkH', 'Complex High', '|mcx|qh', 10.0),
            ]:
                d = er[tag]
                hits_ok = (
                    d['ok'] and len(d['hits']) == 3
                    and all(abs(h['errMs']) <= max_ms and h['pkL'] > 0.3 and 2.0 <= h['ratio'] <= 4.0 for h in d['hits'])
                )
                ok(
                    d['ok'] and d['label'] == exp_lbl and d['keyTail'].endswith(exp_tail)
                    and d['len'] == d['wantLen'] and d['ch'] == 2 and d['fin']
                    and hits_ok and d['svSame'] and (d['nativeSame'] is not False),
                    f'End-to-end {exp_lbl} multi-marker render: exact length, hit timing (<= {max_ms} ms), stereo balance & 421Thalamus parity',
                    d,
                )
            gi = er['gInfo']
            ok(
                gi['ok'] and gi['lenN'] == gi['wantLen'] and gi['lenH'] == gi['wantLen']
                and gi['badN'] == 0 and gi['badH'] == 0
                and 0.1 < gi['pkN'] < 2.0 and 0.1 < gi['pkH'] < 2.0
                and gi['rmsDiff'] > 0.05 and gi['keysDistinct'],
                'Slowed-down busy bass groove: Complex High renders finite audio measurably distinct from Normal (|mcx|qh)',
                gi,
            )
            ok(
                er['rAfter']['cxh'] != er['rBefore']['cxh']
                and er['rAfter']['cx'] == er['rBefore']['cx']
                and er['rAfter']['cxl'] == er['rBefore']['cxl'],
                'wseDone() updates WSE.rate.cxh independently of WSE.rate.cx and WSE.rate.cxl',
                {'before': er['rBefore'], 'after': er['rAfter']},
            )

            # 5. Menus (wseItems, wseMenu, clipMenu), toast, validation & undo
            items_r = J(R, r"""(() => {
              const c = findClip(window.__wsh.grooveId).c;
              c.warp = { on: true, mode: 'cx', q: 'h', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 10 }] };
              const itH = wseItems(c);
              c.warp = { on: true, mode: 'beats', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 10 }] };
              const itB = wseItems(c);
              return {
                hRows: itH.length,
                hHead: itH[1] && itH[1].head,
                qualChips: itH[2] && itH[2].chips.map(x => ({ label: x.label, on: x.on, tip: x.tip })),
                beatsRows: itB.length
              };
            })()""")
            qchips = items_r['qualChips'] or []
            high_chip = qchips[2] if len(qchips) == 3 else {}
            ok(
                items_r['hRows'] == 3 and 'Complex quality' in (items_r['hHead'] or '')
                and len(qchips) == 3
                and qchips[0]['label'].startswith('Light') and not qchips[0]['on']
                and qchips[1]['label'].startswith('Normal') and not qchips[1]['on']
                and high_chip.get('label', '').startswith('High · ') and high_chip.get('on') is True
                and 'heavy.' in high_chip.get('tip', '')
                and 'attack stays sharp' in high_chip.get('tip', '')
                and 'busy bass line' in high_chip.get('tip', '')
                and 'Render ▮▮▮' in high_chip.get('tip', '')
                and items_r['beatsRows'] == 1,
                'wseItems() exposes 3 Complex quality chips (Light, Normal, High) with High heavy tip & 3 bars',
                items_r,
            )

            # Real DOM click flow in wseMenu (#ctxm): Normal -> High -> Undo -> High -> Normal + invalid q guard
            R(r"""(() => {
              const c = findClip(window.__wsh.grooveId).c;
              c.warp = { on: true, mode: 'cx', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 10 }] };
              wseMenu(c, 320, 260);
            })()""")
            pg.wait_for_timeout(150)
            m0 = menu_info(R)
            ok(
                not m0['hidden'] and 'Warp mode' in m0['heads']
                and any('Complex quality' in h for h in m0['heads'])
                and len(m0['chips']) == 8
                and any(x['label'].startswith('Normal') and x['on'] for x in m0['chips'])
                and any(x['label'].startswith('High') and not x['on'] for x in m0['chips']),
                'wseMenu() opens #ctxm with 5 mode chips + 3 Complex quality chips (Light, Normal, High)',
                m0,
            )
            clk_h = click_menu_chip(pg, R, 'High')
            st_h = J(R, r"""(() => {
              const c = findClip(window.__wsh.grooveId).c;
              const lastLog = typeof OVN === 'object' && OVN && OVN.log && OVN.log.length
                ? OVN.log[OVN.log.length - 1].text : '';
              return {
                hidden: ctxm.hidden,
                mode: c.warp.mode,
                q: c.warp.q,
                mp: !!c.warp.mp,
                label: wseLabel(c),
                toast: lastLog
              };
            })()""")
            ok(
                clk_h is not None and st_h['hidden'] and st_h['mode'] == 'cx'
                and st_h['q'] == 'h' and st_h['mp'] and st_h['label'] == 'Complex High'
                and 'Complex High' in st_h['toast'] and 'heavy render' in st_h['toast']
                and 'Render ▮▮▮' in st_h['toast'],
                'Clicking High chip in wseMenu sets Complex High, closes menu and shows heavy-render toast',
                st_h,
            )
            R("undo()")
            pg.wait_for_timeout(150)
            st_u = J(R, r"""(() => {
              const c = findClip(window.__wsh.grooveId).c;
              return { mode: c.warp && c.warp.mode, hasQ: 'q' in (c.warp || {}), label: wseLabel(c) };
            })()""")
            ok(
                st_u == {'mode': 'cx', 'hasQ': False, 'label': 'Complex'},
                'undo() reverts Complex High selection back to Complex Normal',
                st_u,
            )

            # Re-select High, then Normal (deletes c.warp.q), and verify invalid q is sanitized
            R("(()=>{const c=findClip(window.__wsh.grooveId).c;wseMenu(c,320,260)})()")
            pg.wait_for_timeout(120)
            click_menu_chip(pg, R, 'High')
            R("(()=>{const c=findClip(window.__wsh.grooveId).c;wseMenu(c,320,260)})()")
            pg.wait_for_timeout(120)
            click_menu_chip(pg, R, 'Normal')
            san = J(R, r"""(() => {
              const c = findClip(window.__wsh.grooveId).c;
              const afterNormal = { mode: c.warp.mode, hasQ: 'q' in c.warp, label: wseLabel(c) };
              wseSetMode(c, 'cx', 'bogus');
              const afterBogus = { mode: c.warp.mode, hasQ: 'q' in c.warp, label: wseLabel(c) };
              return { afterNormal, afterBogus };
            })()""")
            ok(
                san['afterNormal'] == {'mode': 'cx', 'hasQ': False, 'label': 'Complex'}
                and san['afterBogus'] == {'mode': 'cx', 'hasQ': False, 'label': 'Complex'},
                'Switching back to Normal deletes c.warp.q and wseSetMode() sanitizes unknown quality values',
                san,
            )

            # clipMenu integration: 'Warp markers and quantize' contains all 3 Complex quality chips
            cm_r = J(R, r"""(() => {
              const f = findClip(window.__wsh.grooveId);
              f.c.warp = { on: true, mode: 'cx', q: 'h', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 10 }] };
              clipMenu(320, 260, f.t, f.c);
              const sub = MENU.find(x => x && x.label === 'Warp markers and quantize');
              const kids = sub && Array.isArray(sub.kids) ? sub.kids : [];
              const qh = kids.findIndex(x => x && x.head && x.head.includes('Complex quality'));
              const qChips = qh >= 0 && kids[qh + 1] && kids[qh + 1].chips
                ? kids[qh + 1].chips.map(x => ({ l: x.label, on: x.on })) : [];
              closeMenu();
              return { foundSub: !!sub, qh, qChips };
            })()""")
            ok(
                cm_r['foundSub'] and cm_r['qh'] >= 0 and len(cm_r['qChips']) == 3
                and cm_r['qChips'][2]['l'].startswith('High') and cm_r['qChips'][2]['on'],
                'clipMenu Warp markers and quantize submenu includes High quality chip with active state',
                cm_r,
            )

            # 6. Warp bar (#wzBar) integration (WQ on): Complex High label & live Normal <-> High switching
            R(r"""(() => {
              const f = findClip(window.__wsh.grooveId);
              f.c.warp = { on: true, mode: 'cx', q: 'h', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 10 }] };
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
                wz0['on'] and wz0['barVis'] and wz0['btnTxt'] == 'Mode: Complex High ▾'
                and (not wz0['isWq'] or ('Complex High' in (wz0['wqsTxt'] or ''))),
                'Warp bar (#wzBar) displays Mode: Complex High ▾ (and Complex High in WQ summary pill)',
                wz0,
            )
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
            click_menu_chip(pg, R, 'Normal')
            pg.evaluate(WAIT_FRAME)
            wz1 = J(R, r"""(() => {
              const bar = document.getElementById('wzBar');
              const btn = bar && bar.querySelector('[data-wz="wse"]');
              const wqs = bar && bar.querySelector('.wqs');
              const c = findClip(window.__wsh.grooveId).c;
              return {
                hasQ: 'q' in (c.warp || {}),
                btnTxt: btn ? btn.textContent.trim() : null,
                wqsTxt: wqs ? wqs.textContent.trim() : null
              };
            })()""")
            ok(
                not m_wz['hidden'] and any(x['label'].startswith('High') and x['on'] for x in m_wz['chips'])
                and not wz1['hasQ'] and wz1['btnTxt'] == 'Mode: Complex ▾'
                and (wz1['wqsTxt'] is None or ('Complex' in wz1['wqsTxt'] and 'High' not in wz1['wqsTxt'])),
                'Clicking [data-wz="wse"] in #wzBar shows High active and switching to Normal updates #wzBar immediately',
                {'m_wz_high': [x for x in m_wz['chips'] if x['label'].startswith('High')], 'wz1': wz1},
            )
            R("WZ_HOOKS.leave()")
            pg.wait_for_function("()=>!WZ_HOOKS.state().on && !WZ_HOOKS.state().a", timeout=10000)

            # 7. Off switch (UI.wseX = false) fallback for Complex High
            off_res = R(r"""(async () => {
              const sl = ms => new Promise(r => setTimeout(r, ms));
              const c = findClip(window.__wsh.grooveId).c;
              c.warp = { on: true, mode: 'cx', q: 'h', mp: 1, pts: [{ s: 0, b: 0 }, { s: 4, b: 10 }] };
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
              delete UI.wseX;
              return JSON.stringify({
                onFlag,
                kOnTail: kOn.slice(-7),
                kOffTail: kOff.slice(-9),
                kChanged: kOff !== kOn && kOff.endsWith('|qh|x'),
                menuRows: items.length,
                menuLabels: items[0].chips.map(x => x.label),
                rendered: !!W,
                len: W ? W.buf.length : 0,
                wantLen: Math.round(5 * 48000),
                fin,
                pk: +pk.toFixed(4),
                restoredOn: wseOn()
              });
            })()""")
            off_r = json.loads(off_res)
            ok(
                not off_r['onFlag'] and off_r['kChanged']
                and off_r['menuRows'] == 1 and off_r['menuLabels'] == ['Smooth', 'Beats', 'Re-Pitch']
                and off_r['rendered'] and off_r['len'] == off_r['wantLen']
                and off_r['fin'] and off_r['pk'] > 0.1 and off_r['restoredOn'],
                'Off switch (UI.wseX=false) gives Complex High |qh|x key, classic 3-chip menu & Smooth fallback render',
                off_r,
            )

            # 8. Clean teardown & zero console/page errors
            clean = J(R, r"""(() => {
              closeMenu();
              if (WZ_HOOKS.state().on) WZ_HOOKS.leave();
              delete UI.wseX;
              const sv = window.__wshSaved;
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
              if (window.__wsh) {
                for (const cid of [window.__wsh.clicksId, window.__wsh.grooveId]) {
                  WRPLAST.delete(cid);
                  if (typeof WZ === 'object' && WZ) { WZ.dft.delete(cid); WZ.org.delete(cid); }
                }
                S.tracks = S.tracks.filter(t => t.id !== window.__wsh.tid);
                delete window.__wsh;
              }
              delete window.__wshSaved;
              selC = null;
              layoutRows(); renderHeaders(); changed(false);
              return { tracks: S.tracks.length, on: wseOn(), wzOn: WZ_HOOKS.state().on };
            })()""")
            ok(clean['on'] and not clean['wzOn'], 'Clean state restoration after WSH tests', clean)
            ok(len(logs) == 0, 'Zero console/page errors during task WSH test run', logs[:5])
        finally:
            b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f" (FAILED: {FAIL})" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
