#!/usr/bin/env python3
# for: task GEM-51
# target: task CDD (13 Dec 2026, v1.350 Audio Clip device look + v1.352 Clip out tile)
"""Task CDD (Audio Clip device look from Ilja's picks + Clip out tile):
   - Presence & core API:
     * CDVP geometry {l:18, r:8, t:22, b:24}, CDV_HOOKS.clipOut(), CDV.outs (including 'clipfx'),
       cdvPaint(), cdvRender(), cdvSpread(), cdvBusy() exist.
   - Dock header (#fxTitle) & Audio Clip device layout (.cdvdev):
     * #fxTitle shows .cdvsw (Clip active with amber #f5c84c, Track inactive) and tinted .cdvtn pill.
     * .cdvdev has dark #0a0c13 canvas (.cdvcv), preset menu, 4 tabs with cyan #63ccff active tab,
       ONLY 3 knobs in Clip tab .fxk (Transpose, Fine, Formant — NO Gain knob),
       44 px right-hand vertical Gain fader (.dug.cdvdug > .vb[data-c="fx:cdv:g"]),
       'Direction and channels' caption (.cdvcap), 4 toggles (rev/pol/mono/swap) & Normalize.
   - Gain vertical fader & 0 dB ghost waveform:
     * Real pointer drag down on [data-c="fx:cdv:g"] lowers c.gain, updates <output>, repaints
       .cdvcv with faint white 0 dB ghost waveform and top-right gain badge.
     * Double-click on [data-c="fx:cdv:g"] resets c.gain to 0 dB and clears the ghost/badge.
   - Dark picture visual indicators & toggle styling:
     * Real clicks on rev/pol/mono/swap toggles apply .on styling (#17130a ink); undo() reverts.
     * Pitched clip (st=+7) moves pitch ladder dot up on left rail (x=8) in cyan #63ccff vs
       neutral grey at st=0.
     * Reversed clip turns bottom direction chevrons coral #ff8f6b vs faint white when forward.
     * Top-right badge strip paints coral (REVERSED), cyan (+7 st) and lavender (MONO/L⇄R/Ø)
       badges when active, and pure #0a0c13 when default; CDV.pv caches idle repaints.
   - Fades tab: per-side shape presets (data-cdvfi, data-cdvfo), No fades & canvas dot dragging:
     * 4 fade knobs (fi/fic/fo/foc), 'In' and 'Out' 3-shape SVG button rows, 'No fades' button.
     * Real clicks set c.fic / c.foc, highlight .on, update .cdvcv fade curves, and undo() reverts.
     * Real pointer drag on .cdvcv fade-in and fade-out corner dots adjusts c.fi / c.fo with
       clamping (fi + fo <= c.len); 'No fades' clears both to 0.
   - Spread tab: multi-clip dot rows on .cdvcv & Ramp/Reset:
     * Selecting 2 audio clips enables Random / Ramp up / Ramp down, applies gain+pitch ramp,
       and paints Gain + Pitch dot rows on .cdvcv; Reset clears both clips; single clip disables
       multi-clip buttons and returns .cdvcv to waveform view.
   - Clip out tile (.cdvout), CDV_HOOKS.clipOut & v1.352 Clip FX migration:
     * 176 px .cdvout tile at end of #fxin with header (.cdvoh), Rendered/Rendering light (.cdvrl),
       CDV_HOOKS.clipOut custom row registration/in-place update/wire(t,c,tile) delivery.
     * Clip FX panel ([data-d="cdf"]) has no Chain/Tail/Commit tabs (only Add effect + Clear),
       while .cdvout .cdfout holds Tail knob, Ring out, Commit/Uncommit, Copy/Paste/To N selected.
     * Real clicks on Ring out, Copy chain, Commit -> Uncommit, and '→ Track devices' switch
       (and back via #fxTitle [data-cdvd="clip"]) all work cleanly.
   - Light theme (chart) render check, clean teardown & zero console/page errors.
   python3 tools/ui-tests/taskCDD.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const CDVP=' not in SRC or 'clipOut(' not in SRC or 'cdvdug' not in SRC or 'cdvout' not in SRC:
    print('task CDD is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('cddi')) {
    sessionStorage.setItem('cddi', '1');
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
    pg.wait_for_function("()=>typeof cdvPaint==='function'&&typeof CDVP==='object'&&typeof CDV_HOOKS==='object'", timeout=30000)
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


def scroll_box(pg, R, selector):
    R(f"""(() => {{
      const el = document.querySelector({json.dumps(selector)});
      if (el) el.scrollIntoView({{ inline: 'center', block: 'nearest' }});
    }})()""")
    pg.evaluate(WAIT_FRAME)
    return J(R, f"""(() => {{
      const el = document.querySelector({json.dumps(selector)});
      if (!el) return null;
      const r = el.getBoundingClientRect();
      return {{ x: r.left + r.width / 2, y: r.top + r.height / 2, l: r.left, t: r.top, w: r.width, h: r.height, dis: !!el.disabled }};
    }})()""")


def click_sel(pg, R, selector):
    box = scroll_box(pg, R, selector)
    if box and box['w'] > 0 and box['h'] > 0 and not box['dis']:
        pg.mouse.click(box['x'], box['y'])
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
    return box


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)
        try:
            # 1. Presence & core API
            pres = J(R, r"""(() => ({
              cdvp: typeof CDVP === 'object' ? Object.assign({}, CDVP) : null,
              hasClipOut: typeof CDV_HOOKS === 'object' && typeof CDV_HOOKS.clipOut === 'function',
              outs: Array.isArray(CDV.outs) ? CDV.outs.map(d => d.id) : null,
              fns: ['cdvRender', 'cdvPaint', 'cdvSpread', 'cdvBusy', 'cdvPreName', 'cdvSelClips']
                .every(k => typeof eval(k) === 'function'),
              hasCdfOut: typeof cdfOutHtml === 'function'
            }))()""")
            ok(
                pres['cdvp'] == {'l': 18, 'r': 8, 't': 22, 'b': 24}
                and pres['hasClipOut']
                and pres['outs'] is not None and 'clipfx' in pres['outs']
                and pres['fns'] and pres['hasCdfOut'],
                'CDVP geometry, CDV_HOOKS.clipOut, CDV.outs (clipfx) and CDD helpers are wired',
                pres,
            )

            # 2. Setup deterministic stereo audio track + 2 clips and open Clip dock
            layout = J(R, r"""(() => {
              ensureCtx();
              window.__cddSaved = {
                bpm: S.bpm,
                tracks: S.tracks.length,
                selT: typeof selT !== 'undefined' ? selT : null,
                selC: typeof selC !== 'undefined' ? selC : null,
                cdvTab: UI.cdvTab,
                cdvDock: UI.cdvDock,
                cdvSp: UI.cdvSp ? Object.assign({}, UI.cdvSp) : null,
                fxHide: !!UI.fxHide,
                theme: UI.theme,
                cdxClip: typeof CDX !== 'undefined' ? CDX.clip : null,
                bufIds: []
              };
              if (UI.fxHide && typeof devHide === 'function') devHide(false);
              S.bpm = 120;
              const sr = 44100, n = sr * 2;
              const mkTone = (hzL, hzR) => {
                const ab = ctx.createBuffer(2, n, sr);
                const L = ab.getChannelData(0), R = ab.getChannelData(1);
                for (let i = 0; i < n; i++) {
                  L[i] = 0.65 * Math.sin(2 * Math.PI * hzL * i / sr);
                  R[i] = 0.55 * Math.sin(2 * Math.PI * hzR * i / sr);
                }
                return ab;
              };
              const idA = addBuf(mkTone(440, 330));
              const idB = addBuf(mkTone(550, 275));
              window.__cddSaved.bufIds.push(idA, idB);
              const t = mkTrack('audio', null, 'CDD Test', '#5a8ad0');
              t.fx.push(mkFx('eq'));
              S.tracks.push(t);
              const cA = mkClip({ start: 0, len: 4, off: 0, name: 'Tone A', buf: idA, dur: 2 });
              const cB = mkClip({ start: 6, len: 4, off: 0, name: 'Tone B', buf: idB, dur: 2 });
              t.clips.push(cA, cB);
              window.__cdd = { tid: t.id, aId: cA.id, bId: cB.id };
              if (typeof SELCS !== 'undefined' && SELCS && SELCS.clear) SELCS.clear();
              selT = t.id; selC = cA.id;
              UI.cdvDock = 'clip'; UI.cdvTab = 'clip';
              layoutRows(); renderHeaders(); renderFx();

              const T = document.getElementById('fxTitle');
              const swClip = T && T.querySelector('.cdvsw [data-cdvd="clip"]');
              const swTrk = T && T.querySelector('.cdvsw [data-cdvd="track"]');
              const pill = T && T.querySelector('.cdvtn');
              const dev = fxin.querySelector('.cdvdev');
              const cv = dev && dev.querySelector('.cdvcv');
              const dug = dev && dev.querySelector('.dug.cdvdug');
              const vb = dug && dug.querySelector('[data-c="fx:cdv:g"].vb');
              const fxkIds = dev ? [...dev.querySelectorAll('.cdvpane .fxk [data-c]')].map(e => e.dataset.c) : [];
              const tabOn = dev && dev.querySelector('.cdvtabs .acxT.on');
              const tgs = dev ? [...dev.querySelectorAll('[data-cdvt]')].map(e => e.dataset.cdvt) : [];
              const cap = dev && dev.querySelector('.cdvcap');
              const norm = dev && dev.querySelector('[data-cdva="norm"]');
              return {
                swClipOn: !!(swClip && swClip.classList.contains('on')),
                swClipBg: swClip ? getComputedStyle(swClip).backgroundColor : null,
                swTrkOn: !!(swTrk && swTrk.classList.contains('on')),
                pillText: pill ? pill.textContent.trim() : null,
                cvBg: cv ? getComputedStyle(cv).backgroundColor : null,
                cvW: cv ? cv.clientWidth : 0,
                cvH: cv ? cv.clientHeight : 0,
                fxkIds,
                dugW: dug ? Math.round(dug.getBoundingClientRect().width) : 0,
                hasVb: !!vb,
                vbOut: vb && vb.querySelector('output') ? vb.querySelector('output').textContent.trim() : null,
                tabOnTxt: tabOn ? tabOn.textContent.trim() : null,
                tabOnBg: tabOn ? getComputedStyle(tabOn).backgroundColor : null,
                capTxt: cap ? cap.textContent.trim() : null,
                tgs,
                hasNorm: !!norm
              };
            })()""")
            ok(
                layout['swClipOn'] and not layout['swTrkOn']
                and layout['swClipBg'] == 'rgb(245, 200, 76)'
                and layout['pillText'] == 'Tone A on CDD Test',
                '#fxTitle shows amber Clip|Track switcher pill and tinted clip/track pill',
                {k: layout[k] for k in ('swClipOn', 'swClipBg', 'swTrkOn', 'pillText')},
            )
            ok(
                layout['cvBg'] == 'rgb(10, 12, 19)'
                and layout['cvW'] >= 280 and layout['cvH'] >= 120
                and layout['fxkIds'] == ['fx:cdv:st', 'fx:cdv:ct', 'fx:cdv:fm']
                and layout['dugW'] == 44 and layout['hasVb']
                and layout['tabOnTxt'] == 'Clip' and layout['tabOnBg'] == 'rgb(99, 204, 255)'
                and layout['capTxt'] == 'Direction and channels'
                and layout['tgs'] == ['rev', 'pol', 'mono', 'swap']
                and layout['hasNorm'],
                'Audio Clip device uses dark #0a0c13 picture, 3 pitch knobs (no Gain knob), 44 px Gain fader, cyan active tab and Direction/channels row',
                layout,
            )

            # 3. Gain vertical fader drag + 0 dB ghost waveform + double-click reset
            def sample_canvas():
                return J(R, r"""(() => {
                  const cv = fxin.querySelector('.cdvcv');
                  const W = cv.clientWidth, H = cv.clientHeight, dpr = cv.width / W;
                  const g = cv.getContext('2d');
                  const P = CDVP, x0 = P.l, ww = W - P.l - P.r, y0 = P.t, hh = H - P.t - P.b, mid = y0 + hh / 2;
                  const boxStats = (rx, ry, rw, rh) => {
                    const ix = Math.max(0, Math.round(rx * dpr)), iy = Math.max(0, Math.round(ry * dpr));
                    const iw = Math.max(1, Math.min(cv.width - ix, Math.round(rw * dpr)));
                    const ih = Math.max(1, Math.min(cv.height - iy, Math.round(rh * dpr)));
                    const d = g.getImageData(ix, iy, iw, ih).data;
                    let cyan = 0, coral = 0, lav = 0, blue = 0, ghost = 0, bright = 0;
                    for (let i = 0; i < d.length; i += 4) {
                      const r = d[i], gr = d[i + 1], b = d[i + 2];
                      if (r > 110 && r - b > 40 && r > gr) coral++;
                      if (b > 210 && gr > 165 && r < 140) cyan++;
                      if (r > 165 && gr > 150 && b > 210 && b - gr > 20) lav++;
                      if (b > 140 && b - r > 45 && r >= 55 && r <= 135) blue++;
                      if (Math.abs(r - gr) <= 12 && Math.abs(gr - b) <= 12 && r >= 26 && r <= 85) ghost++;
                      if (r > 40 || gr > 40 || b > 40) bright++;
                    }
                    return { cyan, coral, lav, blue, ghost, bright, total: iw * ih };
                  };
                  const px = (cx, cy) => {
                    const d = g.getImageData(Math.round(cx * dpr), Math.round(cy * dpr), 1, 1).data;
                    return [d[0], d[1], d[2]];
                  };
                    const A = hh / 2 - 2;
                    return {
                    W, H, pv: CDV.pv,
                    corner: px(2, H - 2),
                    pitchZero: boxStats(4, mid - 4, 9, 9),
                    pitchUp7: boxStats(4, mid - 7 * hh / 26 - 4, 9, 9),
                    chevrons: boxStats(x0, H - P.b + 4, ww, P.b - 5),
                    badges: boxStats(W - P.r - 170, y0 + 4, 168, 17),
                    upperWave: boxStats(x0 + 20, mid - 0.55 * A, Math.max(20, Math.round(ww * 0.45)), Math.max(8, Math.round(0.33 * A))),
                    midWave: boxStats(x0 + 20, mid - 6, ww - 40, 12),
                    fadeInZone: boxStats(x0 + 1, y0 + 1, Math.round(ww * 0.25), Math.round(hh * 0.5)),
                    fadeOutZone: boxStats(x0 + Math.round(ww * 0.75), y0 + 1, Math.round(ww * 0.25) - 1, Math.round(hh * 0.5))
                  };
                })()""")

            cv0 = sample_canvas()
            ok(
                cv0['corner'] == [10, 12, 19]
                and cv0['midWave']['blue'] > 40
                and cv0['badges']['coral'] == 0 and cv0['badges']['cyan'] == 0 and cv0['badges']['lav'] == 0
                and cv0['chevrons']['coral'] == 0
                and cv0['pitchZero']['cyan'] == 0 and cv0['pitchZero']['bright'] > 4,
                'Default .cdvcv renders dark #0a0c13 background, blue wave, neutral pitch dot, neutral chevrons and zero badges',
                {'corner': cv0['corner'], 'midBlue': cv0['midWave']['blue'], 'badges': cv0['badges'], 'pitchZero': cv0['pitchZero']},
            )

            # Real pointer drag down on vertical Gain fader (.cdvdug [data-c="fx:cdv:g"])
            vb_box = scroll_box(pg, R, '.cdvdug [data-c="fx:cdv:g"]')
            pg.mouse.move(vb_box['x'], vb_box['y'])
            pg.mouse.down()
            pg.mouse.move(vb_box['x'], vb_box['y'] + vb_box['h'] * 0.30, steps=6)
            pg.mouse.up()
            pg.wait_for_timeout(140)
            pg.evaluate(WAIT_FRAME)
            gain_drag = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              const out = fxin.querySelector('.cdvdug [data-c="fx:cdv:g"] output');
              return { gain: +(c.gain || 0).toFixed(2), out: out ? out.textContent.trim() : null };
            })()""")
            # Set exact -14 dB so the 0 dB ghost waveform extends clearly above the scaled wave
            R("(()=>{const c=findClip(window.__cdd.aId).c;CT.get('fx:cdv:g').set(-14);paintAll(fxin)})()")
            pg.evaluate(WAIT_FRAME)
            cv_gain = sample_canvas()
            ok(
                gain_drag['gain'] < -4.0 and gain_drag['out'] is not None
                and cv_gain['upperWave']['ghost'] > 20
                and cv_gain['upperWave']['blue'] < cv0['upperWave']['blue']
                and cv_gain['badges']['blue'] > 30,
                'Dragging .cdvdug Gain fader lowers clip gain, paints 0 dB ghost waveform and shows track-colour dB badge',
                {'drag': gain_drag, 'upperGhost': cv_gain['upperWave']['ghost'], 'upperBlue0': cv0['upperWave']['blue'], 'upperBlue14': cv_gain['upperWave']['blue'], 'badgeBlue': cv_gain['badges']['blue']},
            )

            # Double-click resets Gain fader to 0 dB
            vb_box = scroll_box(pg, R, '.cdvdug [data-c="fx:cdv:g"]')
            pg.mouse.dblclick(vb_box['x'], vb_box['y'])
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            gain_rst = J(R, "({gain: findClip(window.__cdd.aId).c.gain || 0})")
            ok(
                abs(gain_rst['gain']) < 1e-6,
                'Double-clicking .cdvdug Gain fader resets clip gain to 0 dB',
                gain_rst,
            )

            # 4. Dark picture visual indicators: pitch dot, direction chevrons, badges, toggle styling & cache
            click_sel(pg, R, '.cdvdev [data-cdvt="rev"]')
            click_sel(pg, R, '.cdvdev [data-cdvt="mono"]')
            click_sel(pg, R, '.cdvdev [data-cdvt="pol"]')
            click_sel(pg, R, '.cdvdev [data-cdvt="swap"]')
            tog_st = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              const revBtn = fxin.querySelector('.cdvdev [data-cdvt="rev"]');
              return {
                cd: { rev: !!c.cd.rev, mono: !!c.cd.mono, pol: !!c.cd.pol, swap: !!c.cd.swap },
                revOn: !!(revBtn && revBtn.classList.contains('on')),
                revColor: revBtn ? getComputedStyle(revBtn).color : null
              };
            })()""")
            # Undo reverts last toggle (swap), then re-enable swap and set st=+7 for full badge/rail check
            R("undo()")
            pg.wait_for_timeout(100)
            undo_swap = J(R, "({swap: !!findClip(window.__cdd.aId).c.cd.swap})")
            R("(()=>{const c=findClip(window.__cdd.aId).c;c.cd.swap=true;c.cd.st=7;changed(false);renderFx()})()")
            pg.evaluate(WAIT_FRAME)
            cv_fx = sample_canvas()
            pv_before = cv_fx['pv']
            pv_after = J(R, "(()=>{cdvPaint();return CDV.pv})()")
            ok(
                all(tog_st['cd'].values()) and tog_st['revOn'] and tog_st['revColor'] == 'rgb(23, 19, 10)'
                and not undo_swap['swap'],
                'Direction/channels toggles apply .on dark-ink styling and support undo()',
                {'tog': tog_st, 'undoSwap': undo_swap},
            )
            ok(
                cv_fx['pitchUp7']['cyan'] > 6
                and cv_fx['chevrons']['coral'] > 10
                and cv_fx['badges']['coral'] > 25
                and cv_fx['badges']['cyan'] > 25
                and cv_fx['badges']['lav'] > 25
                and pv_before == pv_after,
                'Dark picture draws cyan +7 st pitch dot on left rail, coral reversed chevrons, all badges, and caches CDV.pv',
                {'pitchUp7': cv_fx['pitchUp7'], 'chevrons': cv_fx['chevrons'], 'badges': cv_fx['badges'], 'cached': pv_before == pv_after},
            )
            # Reset clip settings back to clean
            R("(()=>{const c=findClip(window.__cdd.aId).c;c.cd={};changed(false);renderFx()})()")
            pg.evaluate(WAIT_FRAME)

            # 5. Fades tab: per-side shape presets (data-cdvfi, data-cdvfo), canvas fade dot drag & No fades
            click_sel(pg, R, '.cdvdev [data-cdvtab="fades"]')
            fades_dom = J(R, r"""(() => {
              const dev = fxin.querySelector('.cdvdev');
              return {
                tab: UI.cdvTab,
                knobs: [...dev.querySelectorAll('.cdvpane .fxk [data-c]')].map(e => e.dataset.c),
                caps: [...dev.querySelectorAll('.cdvpane .cdvcap')].map(e => e.textContent.trim()),
                fiBtns: [...dev.querySelectorAll('[data-cdvfi]')].map(e => ({ v: e.dataset.cdvfi, on: e.classList.contains('on'), hasSvg: !!e.querySelector('svg path') })),
                foBtns: [...dev.querySelectorAll('[data-cdvfo]')].map(e => ({ v: e.dataset.cdvfo, on: e.classList.contains('on'), hasSvg: !!e.querySelector('svg path') })),
                hasNoFade: !!dev.querySelector('[data-cdva="nofade"]')
              };
            })()""")
            ok(
                fades_dom['tab'] == 'fades'
                and fades_dom['knobs'] == ['fx:cdv:fi', 'fx:cdv:fic', 'fx:cdv:fo', 'fx:cdv:foc']
                and fades_dom['caps'] == ['In', 'Out']
                and [x['v'] for x in fades_dom['fiBtns']] == ['0', '0.5', '-0.5']
                and [x['v'] for x in fades_dom['foBtns']] == ['0', '0.5', '-0.5']
                and all(x['hasSvg'] for x in fades_dom['fiBtns'] + fades_dom['foBtns'])
                and fades_dom['fiBtns'][0]['on'] and fades_dom['foBtns'][0]['on']
                and fades_dom['hasNoFade'],
                'Fades tab renders 4 fade knobs, per-side In/Out 3-shape SVG preset buttons and No fades',
                fades_dom,
            )

            # Set non-zero fades so curve presets visibly change .cdvcv, then click In=0.5 and Out=-0.5
            R("(()=>{const c=findClip(window.__cdd.aId).c;c.fi=1.2;c.fo=1.2;c.fic=0;c.foc=0;changed(false);renderFx()})()")
            pg.evaluate(WAIT_FRAME)
            cv_f0 = J(R, "fxin.querySelector('.cdvcv').toDataURL()")
            click_sel(pg, R, '.cdvdev [data-cdvfi="0.5"]')
            click_sel(pg, R, '.cdvdev [data-cdvfo="-0.5"]')
            fades_set = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              return {
                fic: c.fic,
                foc: c.foc,
                fiOn: fxin.querySelector('.cdvdev [data-cdvfi="0.5"]').classList.contains('on'),
                foOn: fxin.querySelector('.cdvdev [data-cdvfo="-0.5"]').classList.contains('on'),
                dataUrl: fxin.querySelector('.cdvcv').toDataURL()
              };
            })()""")
            R("undo()")
            pg.wait_for_timeout(100)
            fades_undo = J(R, "({fic: findClip(window.__cdd.aId).c.fic, foc: findClip(window.__cdd.aId).c.foc || 0})")
            ok(
                fades_set['fic'] == 0.5 and fades_set['foc'] == -0.5
                and fades_set['fiOn'] and fades_set['foOn']
                and fades_set['dataUrl'] != cv_f0
                and fades_undo['fic'] == 0.5 and fades_undo['foc'] == 0,
                'Clicking In/Out fade shape buttons updates c.fic/c.foc independently, repaints canvas and supports undo()',
                {'fic': fades_set['fic'], 'foc': fades_set['foc'], 'fiOn': fades_set['fiOn'], 'foOn': fades_set['foOn'], 'changedPx': fades_set['dataUrl'] != cv_f0, 'undo': fades_undo},
            )

            # Drag fade-in and fade-out dots directly on .cdvcv
            R("(()=>{const c=findClip(window.__cdd.aId).c;c.fi=0;c.fo=0;changed(false);renderFx()})()")
            pg.evaluate(WAIT_FRAME)
            cv_box = scroll_box(pg, R, '.cdvdev .cdvcv')
            ww = cv_box['w'] - 18 - 8
            # Drag fade-in dot from left corner (P.l, P.t) right by 25% of ww (~1 beat of 4)
            fi_x0 = cv_box['l'] + 18
            fi_y0 = cv_box['t'] + 22
            pg.mouse.move(fi_x0, fi_y0)
            pg.mouse.down()
            pg.mouse.move(fi_x0 + ww * 0.25, fi_y0, steps=6)
            pg.mouse.up()
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            # Drag fade-out dot from right corner (P.l + ww, P.t) left by 30% of ww (~1.2 beats)
            fo_x0 = cv_box['l'] + 18 + ww
            pg.mouse.move(fo_x0, fi_y0)
            pg.mouse.down()
            pg.mouse.move(fo_x0 - ww * 0.30, fi_y0, steps=6)
            pg.mouse.up()
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            drag_fades = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              return { fi: +(c.fi || 0).toFixed(3), fo: +(c.fo || 0).toFixed(3), len: c.len };
            })()""")
            click_sel(pg, R, '.cdvdev [data-cdva="nofade"]')
            no_fades = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              return { fi: c.fi || 0, fo: c.fo || 0 };
            })()""")
            ok(
                0.7 <= drag_fades['fi'] <= 1.3
                and 0.9 <= drag_fades['fo'] <= 1.5
                and drag_fades['fi'] + drag_fades['fo'] <= drag_fades['len']
                and no_fades == {'fi': 0, 'fo': 0},
                'Dragging top-corner fade dots on .cdvcv adjusts c.fi/c.fo and No fades resets both to 0',
                {'drag': drag_fades, 'noFade': no_fades},
            )

            # 6. Spread tab: multi-clip dot rows on .cdvcv & Ramp up / Reset / single-clip fallback
            R("(()=>{SELCS.clear();SELCS.add(window.__cdd.aId);SELCS.add(window.__cdd.bId);UI.cdvSp={g:6,st:4,ct:0}})()")
            click_sel(pg, R, '.cdvdev [data-cdvtab="spread"]')
            click_sel(pg, R, '.cdvdev [data-cdvs="up"]')
            spr_res = J(R, r"""(() => {
              const cA = findClip(window.__cdd.aId).c, cB = findClip(window.__cdd.bId).c;
              const cv = fxin.querySelector('.cdvcv');
              const W = cv.clientWidth, H = cv.clientHeight, dpr = cv.width / W;
              const g = cv.getContext('2d');
              const hasBlueNear = (cx, cy) => {
                const ix = Math.max(0, Math.round((cx - 6) * dpr)), iy = Math.max(0, Math.round((cy - 6) * dpr));
                const d = g.getImageData(ix, iy, Math.round(12 * dpr), Math.round(12 * dpr)).data;
                let n = 0;
                for (let i = 0; i < d.length; i += 4) if (d[i + 2] > 140 && d[i + 2] - d[i] > 45) n++;
                return n;
              };
              const yG = H * 0.42, yP = H * 0.76;
              const xGA = W / 2 + (cA.gain / 24) * (W / 2 - 22);
              const xGB = W / 2 + (cB.gain / 24) * (W / 2 - 22);
              const xPA = W / 2 + (cA.cd.st / 12) * (W / 2 - 22);
              const xPB = W / 2 + (cB.cd.st / 12) * (W / 2 - 22);
              const note = fxin.querySelector('.cdvdev .cdvnote');
              return {
                note: note ? note.textContent.trim() : '',
                a: { g: cA.gain, st: cA.cd.st },
                b: { g: cB.gain, st: cB.cd.st },
                dots: {
                  gA: hasBlueNear(xGA, yG),
                  gB: hasBlueNear(xGB, yG),
                  pA: hasBlueNear(xPA, yP),
                  pB: hasBlueNear(xPB, yP)
                },
                btnsEnabled: ['rnd', 'up', 'down'].every(k => !fxin.querySelector(`.cdvdev [data-cdvs="${k}"]`).disabled)
              };
            })()""")
            click_sel(pg, R, '.cdvdev [data-cdvs="reset"]')
            spr_rst = J(R, r"""(() => {
              const cA = findClip(window.__cdd.aId).c, cB = findClip(window.__cdd.bId).c;
              SELCS.clear();
              renderFx();
              return {
                a: { g: cA.gain || 0, st: (cA.cd && cA.cd.st) || 0 },
                b: { g: cB.gain || 0, st: (cB.cd && cB.cd.st) || 0 },
                singleDisabled: ['rnd', 'up', 'down'].every(k => fxin.querySelector(`.cdvdev [data-cdvs="${k}"]`).disabled)
              };
            })()""")
            ok(
                spr_res['note'].startswith('2 audio clips selected')
                and spr_res['btnsEnabled']
                and spr_res['a'] == {'g': -6, 'st': -4} and spr_res['b'] == {'g': 6, 'st': 4}
                and all(v > 10 for v in spr_res['dots'].values())
                and spr_rst['a'] == {'g': 0, 'st': 0} and spr_rst['b'] == {'g': 0, 'st': 0}
                and spr_rst['singleDisabled'],
                'Spread tab paints Gain & Pitch dot rows for 2 selected clips, ramps/resets cleanly and disables with 1 clip',
                {'ramp': spr_res, 'reset': spr_rst},
            )
            click_sel(pg, R, '.cdvdev [data-cdvtab="clip"]')

            # 7. Clip out tile (.cdvout), CDV_HOOKS.clipOut & v1.352 Clip FX migration
            out_info = J(R, r"""(() => {
              const out = fxin.querySelector('.cdvout[data-d="cdvout"]');
              const last = fxin.lastElementChild;
              const cdf = fxin.querySelector('.dev[data-d="cdf"]');
              const outCdf = out && out.querySelector('.cdfout');
              return {
                isLast: out === last,
                w: out ? Math.round(out.getBoundingClientRect().width) : 0,
                head: out && out.querySelector('.cdvoh') ? out.querySelector('.cdvoh').textContent.trim() : null,
                rlText: out && out.querySelector('.cdvrl span') ? out.querySelector('.cdvrl span').textContent.trim() : null,
                rlBusy: !!(out && out.querySelector('.cdvrl.bz')),
                trkText: out && out.querySelector('.cdvtrk') ? out.querySelector('.cdvtrk').textContent.trim() : null,
                cdfTabsCount: cdf ? cdf.querySelectorAll('[data-cdxtab^="cdf:"]').length : -1,
                cdfButtons: cdf ? [...cdf.querySelectorAll('.cdvpane [data-cdf]')].map(e => e.dataset.cdf) : [],
                outHasTail: !!(outCdf && outCdf.querySelector('[data-c="fx:cdf:tail"]')),
                outBtns: outCdf ? [...outCdf.querySelectorAll('[data-cdf]')].map(e => ({ k: e.dataset.cdf, dis: e.disabled })) : []
              };
            })()""")
            ok(
                out_info['isLast'] and out_info['w'] == 176
                and out_info['head'] == 'Clip out'
                and out_info['rlText'] == 'Rendered' and not out_info['rlBusy']
                and out_info['trkText'] == '→ Track devices · 1'
                and out_info['cdfTabsCount'] == 0
                and out_info['cdfButtons'] == ['add', 'clear']
                and out_info['outHasTail']
                and [x['k'] for x in out_info['outBtns']] == ['ring', 'commit', 'copy', 'paste', 'toSel'],
                '176 px Clip out tile sits at chain end with Rendered light, Track devices count and v1.352 Clip FX controls (removed from Clip FX panel)',
                out_info,
            )

            # Custom CDV_HOOKS.clipOut registration, wire(t, c, tile) delivery & in-place update
            hook_res = J(R, r"""(() => {
              let wiredTile = null, calls = 0;
              CDV_HOOKS.clipOut('cddTest', {
                html: () => '<button class="tdbtn" data-cdd-custom="v1">Row v1</button>',
                wire: (t, c, tile) => { calls++; wiredTile = tile && tile.classList.contains('cdvout'); }
              });
              renderFx();
              const v1 = fxin.querySelector('.cdvout [data-cdd-custom="v1"]');
              const count1 = CDV.outs.filter(d => d.id === 'cddTest').length;
              CDV_HOOKS.clipOut('cddTest', {
                html: () => '<button class="tdbtn" data-cdd-custom="v2">Row v2</button>',
                wire: (t, c, tile) => { calls++; wiredTile = tile && tile.classList.contains('cdvout'); }
              });
              renderFx();
              const v2 = fxin.querySelector('.cdvout [data-cdd-custom="v2"]');
              const count2 = CDV.outs.filter(d => d.id === 'cddTest').length;
              CDV.outs = CDV.outs.filter(d => d.id !== 'cddTest');
              renderFx();
              const afterClean = fxin.querySelector('.cdvout [data-cdd-custom]');
              return { hasV1: !!v1, count1, hasV2: !!v2, count2, calls, wiredTile, cleaned: !afterClean };
            })()""")
            ok(
                hook_res == {'hasV1': True, 'count1': 1, 'hasV2': True, 'count2': 1, 'calls': 2, 'wiredTile': True, 'cleaned': True},
                'CDV_HOOKS.clipOut() renders rows inside .cdvout, passes tile to wire(), and replaces matching id in place',
                hook_res,
            )

            # Live Ring out, Copy chain, Commit -> Uncommit on Clip out tile + Rendered light update
            R(r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              c.cd = { st: 5, fx: [mkFx('drive')], tail: 2 };
              changed(false);
              renderFx();
            })()""")
            pg.evaluate(WAIT_FRAME)
            # Test Ring out toggle (grows clip by +2 beats and back)
            click_sel(pg, R, '.cdvout [data-cdf="ring"]')
            ring_on = J(R, "(()=>{const c=findClip(window.__cdd.aId).c;return {len:c.len,ring:c.cd.ring,on:fxin.querySelector('.cdvout [data-cdf=\"ring\"]').classList.contains('on')}})()")
            click_sel(pg, R, '.cdvout [data-cdf="ring"]')
            ring_off = J(R, "(()=>{const c=findClip(window.__cdd.aId).c;return {len:c.len,ring:c.cd.ring||0,on:fxin.querySelector('.cdvout [data-cdf=\"ring\"]').classList.contains('on')}})()")
            # Test Copy chain button on Clip out tile
            click_sel(pg, R, '.cdvout [data-cdf="copy"]')
            copy_st = J(R, "({hasClip: !!CDX.clip, pasteEnabled: !fxin.querySelector('.cdvout [data-cdf=\"paste\"]').disabled})")
            # Test Commit -> Uncommit on Clip out tile
            click_sel(pg, R, '.cdvout [data-cdf="commit"]')
            pg.wait_for_function("()=>!!findClip(window.__cdd.aId).c.cdu && !!fxin.querySelector('.cdvout [data-cdf=\"uncommit\"]')", timeout=30000)
            pg.evaluate(WAIT_FRAME)
            commit_st = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              const u = fxin.querySelector('.cdvout [data-cdf="uncommit"]');
              const rl = fxin.querySelector('.cdvout .cdvrl');
              return {
                hasCdu: !!c.cdu,
                cdCleared: !c.cd.st && !(c.cd.fx && c.cd.fx.length),
                uncommitOn: !!(u && u.classList.contains('on')),
                rlText: rl && rl.lastElementChild ? rl.lastElementChild.textContent.trim() : null,
                rlBusy: !!(rl && rl.classList.contains('bz'))
              };
            })()""")
            click_sel(pg, R, '.cdvout [data-cdf="uncommit"]')
            uncommit_st = J(R, r"""(() => {
              const c = findClip(window.__cdd.aId).c;
              return {
                hasCdu: !!c.cdu,
                stRestored: c.cd && c.cd.st,
                fxRestored: c.cd && c.cd.fx ? c.cd.fx.length : 0,
                hasCommitBtn: !!fxin.querySelector('.cdvout [data-cdf="commit"]')
              };
            })()""")
            ok(
                ring_on == {'len': 6, 'ring': 2, 'on': True}
                and ring_off == {'len': 4, 'ring': 0, 'on': False}
                and copy_st == {'hasClip': True, 'pasteEnabled': True}
                and commit_st == {'hasCdu': True, 'cdCleared': True, 'uncommitOn': True, 'rlText': 'Rendered', 'rlBusy': False}
                and uncommit_st == {'hasCdu': False, 'stRestored': 5, 'fxRestored': 1, 'hasCommitBtn': True},
                'Clip out tile Ring out, Copy chain, Commit -> Uncommit and Rendered light work end-to-end',
                {'ringOn': ring_on, 'ringOff': ring_off, 'copy': copy_st, 'commit': commit_st, 'uncommit': uncommit_st},
            )

            # Test '→ Track devices' button on Clip out tile and switching back via #fxTitle Clip button
            click_sel(pg, R, '.cdvout .cdvtrk')
            trk_sw = J(R, r"""(() => ({
              dock: UI.cdvDock,
              hasCdv: !!fxin.querySelector('.cdvdev'),
              hasOut: !!fxin.querySelector('.cdvout'),
              hasSw: !!document.querySelector('#fxTitle .cdvsw'),
              trkOn: !!document.querySelector('#fxTitle .cdvsw [data-cdvd="track"].on')
            }))()""")
            click_sel(pg, R, '#fxTitle [data-cdvd="clip"]')
            back_sw = J(R, r"""(() => ({
              dock: UI.cdvDock,
              hasCdv: !!fxin.querySelector('.cdvdev'),
              hasOut: !!fxin.querySelector('.cdvout')
            }))()""")
            ok(
                trk_sw == {'dock': 'track', 'hasCdv': False, 'hasOut': False, 'hasSw': True, 'trkOn': True}
                and back_sw == {'dock': 'clip', 'hasCdv': True, 'hasOut': True},
                'Clicking → Track devices on Clip out tile switches to Track dock and #fxTitle Clip button returns',
                {'toTrack': trk_sw, 'backToClip': back_sw},
            )

            # 8. Light theme (chart) smoke check & clean restore
            light_ok = J(R, r"""(() => {
              if (typeof tmApply === 'function') tmApply('chart');
              renderFx();
              const cv = fxin.querySelector('.cdvcv');
              const out = fxin.querySelector('.cdvout');
              const res = {
                cvBg: cv ? getComputedStyle(cv).backgroundColor : null,
                outW: out ? Math.round(out.getBoundingClientRect().width) : 0
              };
              const sv = window.__cddSaved;
              if (typeof tmApply === 'function' && sv.theme) tmApply(sv.theme);
              S.tracks = S.tracks.filter(x => x.id !== window.__cdd.tid);
              for (const id of sv.bufIds) BUFS.delete(id);
              S.bpm = sv.bpm;
              if (typeof SELCS !== 'undefined' && SELCS && SELCS.clear) SELCS.clear();
              selT = sv.selT; selC = sv.selC;
              UI.cdvTab = sv.cdvTab; UI.cdvDock = sv.cdvDock;
              if (sv.cdvSp) UI.cdvSp = sv.cdvSp; else delete UI.cdvSp;
              if (typeof CDX !== 'undefined') CDX.clip = sv.cdxClip;
              if (sv.fxHide && typeof devHide === 'function') devHide(true);
              delete window.__cdd; delete window.__cddSaved;
              layoutRows(); renderHeaders(); renderFx();
              return res;
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                light_ok['cvBg'] == 'rgb(10, 12, 19)' and light_ok['outW'] == 176,
                'Audio Clip dark picture (#0a0c13) and Clip out tile (176 px) hold in Light theme (chart)',
                light_ok,
            )

            ok(len(logs) == 0, 'zero console/page errors', logs[:5])
        finally:
            b.close()

    print(f'taskCDD: {N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(0 if not FAIL else 1)


if __name__ == '__main__':
    main()
