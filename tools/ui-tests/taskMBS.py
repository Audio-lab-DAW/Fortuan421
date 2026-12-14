#!/usr/bin/env python3
# for: task GEM-56
# target: task MBS (14 Dec 2026, v1.418/v1.420/v1.422: Mixer button as a sunk-in live screen, inner wall lighting, softer 150 ms clip flash) + task MBH (14 Dec 2026, v1.441: hover slide from levels to MIXER with snappy bounce)
"""Task MBS + Task MBH (Mixer button sunk-in live screen & hover slide):
   - Presence, init state & DOM wiring:
     * MBS object (on === true, window.MBS_ON === true), mbsInit/mbsTab/mbsLv/mbsDraw/mbhInit defined.
     * #mbsCss and #mbhCss <style> sheets in document.head; idempotent re-init.
     * #mBtn has .mbs, .lcd, .mbh, data-lsp-live="mix", data-lsp-pow=".5"; parent .mgrp has .mbsG.
     * .mgrp.mbsG is frameless (transparent border/background, no box-shadow, padding 0, overflow visible).
     * #mBtn is a 92x28 px sunk-in screen (border-radius 6 px, overflow hidden), #mtr is inside #mBtn
       (70x13 px, pointer-events none), #mBtnV is hidden (display none).
     * #mBtn::before is hidden; #mBtn::after renders the 3-gradient inner-wall lighting + shared inset
       well box-shadow; #cpu.cpb::after also gets inner-wall gradient lighting from #mbsCss.
   - Light engine (#tr > .lspL) live lamp & mbsTab() / mbsLv():
     * #tr > .lspL contains baked live-lamp light elements wired to --lv-mixC and --lv-mixA.
     * mbsTab() returns 13 steps (i = 0..12) with monotonically increasing alpha 0.10..1.00
       matching (0.1 + 0.9 * (i/12)^1.4).toFixed(2), clamped at -3 dB (red reserved for clip flash).
     * mbsLv(dl, dr) writes --lv-mixA/--lv-mixC on #tr>.lspL and --mbsA/--mbsC on #mBtn across
       silence (-90), mid (-12), loud (-3), and >0 dB without clip class, caching by step key MBS.k.
     * Changing meter colour scheme (UI.mtr.col -> 'blue' / 'mint' -> 'classic') invalidates mbsTab()
       cache (MBS.tk) and updates --lv-mixC / --mbsC.
   - Master meter canvas drawing (mbsDraw — transparent background, continuous vs segmented bars):
     * Silence frame leaves middle gap transparent (alpha === 0, not opaque #050608) while painting
       faint upper/lower stereo tracks.
     * Non-segmented fader design (fd=7, fd=1, fd=8): MBS.seg === false, window.MBS_K === 'b',
       asymmetric L/R bars + peak-hold white ticks drawn continuously without 2 px vertical gaps.
     * Segmented fader design (fd=2, fd=11, fd=18): MBS.seg === true, window.MBS_K === 's',
       2 px vertical segment gaps cleared at x = 4, 10, 16, ... with lit segments between them.
     * Map level view active (body.lfmv): #mtr stays display:block inside #mBtn.mbs (overrides SPB).
   - Task MBH hover slide animation (levels <-> MIXER):
     * Closed at rest: #mtr transform is none (centred inside #mBtn); .mbi and .mbl are display:block
       with translateY(26px) below the clipped screen, muted ink rgba(206, 212, 226, 0.78), and
       0.22s cubic-bezier(0.2, 1.5, 0.32, 1) transform transition.
     * Real pointer hover over #mBtn: #mtr slides up to translateY(-26px) above #mBtn; .mbi and .mbl
       slide up to transform:none inside #mBtn (uppercase MIXER); hover keeps muted colour (does not
       turn #f4f7ff white, does not add .on, does not alter --mbsA/--mbsC or --lv-mixA/--lv-mixC).
     * Pointer leave: #mtr bounces back to transform:none, .mbi/.mbl return to translateY(26px).
   - Mixer Open / Close state (.on + .mxon):
     * Clicking #mBtn opens #mixWin, sets #mBtn.on (aria-pressed="true") and .mgrp.mxon (still
       frameless); .mbi/.mbl stay centred and light up white rgb(244, 247, 255); #mtr stays
       display:block at translateY(-26px); mbsLv() sets MBS.k='open', --lv-mixA/.75 & rgb(240,244,255).
     * Clicking #mBtn again closes #mixWin, clears .on/.mxon, slides levels back in, and restores
       level-driven wall/room light.
   - Clip flash (MBS 2 & MBS 3 — short 150 ms softer red light):
     * clfFlash() sets clfA/clfB, creates visible #clfHalo (mbsClf 0.15s, 1px border, 6px radius),
       and reduces dataset.lspBoost to '1' (vs '8' without MBS).
     * mbsLv() during clfA/clfB overrides level and open states with MBS.k='clip', alpha '.45',
       colour 'rgb(255,40,50)'.
     * After the 150 ms animation ends, clfA/clfB and dataset.lspBoost clear and mbsLv() resumes normal.
   - Compact / tight transport bar layouts (.tmc & #tr.trs4):
     * .tmc.mgrp.mbsG: #mBtn 68px wide, #mtr 50px wide, .mbi 12x12, .mbl 8px.
     * #tr.trs4: #mBtn 40px wide, #mtr 26px wide, .mbl display:none (icon only).
   - Reduced-motion modes & Light theme:
     * Lightest (pmSetStop(0) -> body.fxmin): #mBtn.mbs.mbh>* transition disabled (instant hover switch).
     * Live mode (lvmSetMode('live') -> body.lvmL): #mBtn.mbs.mbh>* transition disabled.
     * System prefers-reduced-motion: reduce: #mBtn.mbs.mbh>* transition disabled.
     * Light theme (tm-light): geometry, hover slide, and open white MIXER state stay intact.
   - Off switches across reloads:
     * UI.mbhX = false (MBS on): #mbsCss & .mbs active, no #mbhCss or .mbh; closed hides .mbi/.mbl
       and shows static #mtr (hover does not slide); open hides #mtr and shows white .mbi/.mbl.
     * UI.mbsX = false: MBS.on === false, window.MBS_ON === false, neither #mbsCss nor #mbhCss,
       no .mbs/.mbh/.mbsG/data-lsp-live, clfFlash() restores classic lspBoost='8' & clfa/clfb 1s.
   - Zero console or page errors.
   python3 tools/ui-tests/taskMBS.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MBS=' not in SRC or 'function mbsInit' not in SRC:
    print('task MBS is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('mbsi')) {
    sessionStorage.setItem('mbsi', '1');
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


def wait_ready(pg, wait_mbs=True, wait_mbh=True):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    if wait_mbs:
        pg.wait_for_function(
            "()=>typeof window.MBS_ON==='boolean'&&!!document.getElementById('mbsCss')",
            timeout=30000,
        )
    else:
        pg.wait_for_function("()=>typeof window.MBS_ON==='boolean'", timeout=30000)
    if wait_mbh:
        pg.wait_for_function(
            "()=>!!document.getElementById('mbhCss')&&document.getElementById('mBtn').classList.contains('mbh')",
            timeout=30000,
        )
    pg.wait_for_timeout(1200)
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
        ):
            logs.append(m.type + ': ' + m.text[:240])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
            if r.request.url.endswith('.html')
            else r.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
    wait_ready(pg, wait_mbs=True, wait_mbh=True)
    R = lambda code: pg.evaluate("c=>AudioLab.run(c)", code)
    return b, pg, logs, R


def ty_of(transform_str):
    """Extract translateY in px from a computed CSS transform string ('none' -> 0.0)."""
    if not transform_str or transform_str == 'none':
        return 0.0
    if transform_str.startswith('matrix(') and transform_str.endswith(')'):
        parts = [float(x.strip()) for x in transform_str[7:-1].split(',')]
        if len(parts) == 6:
            return parts[5]
    return None


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # Make sure mouse starts away from #mBtn and Mixer starts closed
            pg.mouse.move(10, 10)
            R(r"""(() => {
              const w = document.getElementById('mixWin');
              if (w && !w.hidden) w.hidden = true;
              window.__mbsSave = {
                mtr: UI.mtr ? Object.assign({}, UI.mtr) : null,
                mxs: UI.mxs ? Object.assign({}, UI.mxs) : null,
                pm: UI.pm ? Object.assign({}, UI.pm) : null,
                lvm: UI.lvm,
              };
              if (window.LSP_HOOKS) LSP_HOOKS.refresh();
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            # =================================================================
            # 1. Presence, init state, DOM wiring & sunk-in screen geometry
            # =================================================================
            st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const grp = btn && btn.closest('.mgrp');
              const mtr = document.getElementById('mtr');
              const mbi = btn && btn.querySelector('.mbi');
              const mbl = btn && btn.querySelector('.mbl');
              const mv = document.getElementById('mBtnV');
              const cpu = document.getElementById('cpu');
              const bcs = btn && getComputedStyle(btn);
              const gcs = grp && getComputedStyle(grp);
              const mcs = mtr && getComputedStyle(mtr);
              const vcs = mv && getComputedStyle(mv);
              const bef = btn && getComputedStyle(btn, '::before');
              const aft = btn && getComputedStyle(btn, '::after');
              const cpuAft = cpu && getComputedStyle(cpu, '::after');
              const br = btn && btn.getBoundingClientRect();
              const mr = mtr && mtr.getBoundingClientRect();
              return {
                mbsOn: MBS.on,
                winMbsOn: window.MBS_ON,
                hasFns: typeof mbsInit === 'function' && typeof mbsTab === 'function'
                  && typeof mbsLv === 'function' && typeof mbsDraw === 'function'
                  && typeof mbhInit === 'function',
                hasMbsCss: !!document.getElementById('mbsCss'),
                hasMbhCss: !!document.getElementById('mbhCss'),
                btnCls: btn ? [...btn.classList] : [],
                grpCls: grp ? [...grp.classList] : [],
                lspLive: btn ? btn.dataset.lspLive : null,
                lspPow: btn ? btn.dataset.lspPow : null,
                mtrInBtn: !!(mtr && mtr.parentElement === btn),
                hasMbiMbl: !!(mbi && mbl),
                btnW: br ? Math.round(br.width) : 0,
                btnH: br ? Math.round(br.height) : 0,
                btnRad: bcs ? bcs.borderTopLeftRadius : '',
                btnOvf: bcs ? bcs.overflow : '',
                grpBg: gcs ? gcs.backgroundImage : '',
                grpBs: gcs ? gcs.boxShadow : '',
                grpPad: gcs ? gcs.paddingTop : '',
                grpOvf: gcs ? gcs.overflow : '',
                mtrW: mr ? Math.round(mr.width) : 0,
                mtrH: mr ? Math.round(mr.height) : 0,
                mtrDisp: mcs ? mcs.display : '',
                mtrPe: mcs ? mcs.pointerEvents : '',
                mvDisp: vcs ? vcs.display : '',
                befDisp: bef ? bef.display : '',
                aftDisp: aft ? aft.display : '',
                aftBg: aft ? aft.backgroundImage : '',
                aftBs: aft ? aft.boxShadow : '',
                cpuHasCpb: !!(cpu && cpu.classList.contains('cpb')),
                cpuAftBg: cpuAft ? cpuAft.backgroundImage : '',
              };
            })()""")
            ok(
                st['mbsOn'] is True and st['winMbsOn'] is True and st['hasFns']
                and st['hasMbsCss'] and st['hasMbhCss'],
                'MBS & MBH initialized by default with styles and functions in place',
                st,
            )
            ok(
                'mbs' in st['btnCls'] and 'lcd' in st['btnCls'] and 'mbh' in st['btnCls']
                and 'mbsG' in st['grpCls']
                and st['lspLive'] == 'mix' and st['lspPow'] == '.5'
                and st['mtrInBtn'] and st['hasMbiMbl'],
                '#mBtn carries .mbs/.lcd/.mbh + data-lsp-live="mix" data-lsp-pow=".5", .mgrp has .mbsG, #mtr is inside #mBtn',
                {k: st[k] for k in ('btnCls', 'grpCls', 'lspLive', 'lspPow', 'mtrInBtn')},
            )
            ok(
                88 <= st['btnW'] <= 96 and 26 <= st['btnH'] <= 30
                and st['btnRad'] == '6px' and st['btnOvf'] == 'hidden'
                and st['grpBg'] == 'none' and st['grpBs'] == 'none'
                and st['grpPad'] == '0px' and st['grpOvf'] == 'visible'
                and 66 <= st['mtrW'] <= 74 and 11 <= st['mtrH'] <= 15
                and st['mtrDisp'] == 'block' and st['mtrPe'] == 'none'
                and st['mvDisp'] == 'none',
                'Sunk-in Mixer screen geometry (92x28 px, 6px radius, 70x13 px #mtr, hidden #mBtnV, frameless .mbsG)',
                {k: st[k] for k in ('btnW', 'btnH', 'btnRad', 'btnOvf', 'mtrW', 'mtrH', 'mvDisp', 'grpBs')},
            )
            ok(
                st['befDisp'] == 'none' and st['aftDisp'] == 'block'
                and st['aftBg'].count('linear-gradient') >= 3
                and 'inset' in st['aftBs'],
                '#mBtn::before hidden and #mBtn::after carries 3-wall linear-gradient lighting + shared inset well shadow',
                {'bef': st['befDisp'], 'aft': st['aftDisp'], 'gradN': st['aftBg'].count('linear-gradient')},
            )
            if st['cpuHasCpb']:
                ok(
                    st['cpuAftBg'].count('linear-gradient') >= 3,
                    '#cpu.cpb::after also receives 3-wall inner-wall lighting from #mbsCss',
                    {'gradN': st['cpuAftBg'].count('linear-gradient')},
                )

            # Idempotent re-init check
            idem = J(R, r"""(() => {
              const r1 = mbsInit();
              mbhInit();
              return {
                r1,
                mbsCount: document.querySelectorAll('#mbsCss').length,
                mbhCount: document.querySelectorAll('#mbhCss').length,
              };
            })()""")
            ok(
                idem['r1'] is True and idem['mbsCount'] == 1 and idem['mbhCount'] == 1,
                'mbsInit() and mbhInit() are idempotent (single #mbsCss and #mbhCss)',
                idem,
            )

            # =================================================================
            # 2. Light engine (#tr > .lspL) live lamp & mbsTab() / mbsLv()
            # =================================================================
            lsp_st = J(R, r"""(() => {
              const lay = document.querySelector('#tr > .lspL');
              const html = lay ? lay.innerHTML : '';
              return {
                hasLay: !!lay,
                childCount: lay ? lay.childElementCount : 0,
                hasMixC: html.includes('--lv-mixC'),
                hasMixA: html.includes('--lv-mixA'),
              };
            })()""")
            ok(
                lsp_st['hasLay'] and lsp_st['childCount'] > 0
                and lsp_st['hasMixC'] and lsp_st['hasMixA'],
                'Transport bar light layer (#tr > .lspL) bakes live lamp references to --lv-mixC and --lv-mixA',
                lsp_st,
            )

            # mbsTab() contract: 13 steps, monotonic 0.10..1.00, top clamped to -3 dB (no clip red)
            tab_st = J(R, r"""(() => {
              UI.mtr = Object.assign({}, UI.mtr || {}, { col: 'classic' });
              MBS.tab = null; MBS.tk = '';
              const T = mbsTab();
              const expA = [];
              for (let i = 0; i <= 12; i++) expA.push((0.1 + 0.9 * Math.pow(i / 12, 1.4)).toFixed(2));
              const gotA = T.map(x => x[0]);
              const gotC = T.map(x => x[1]);
              const mono = gotA.every((v, i) => i === 0 || parseFloat(v) > parseFloat(gotA[i - 1]));
              const exactA = gotA.every((v, i) => v === expA[i]);
              return {
                len: T.length,
                a0: gotA[0],
                a12: gotA[12],
                mono,
                exactA,
                c0: gotC[0],
                c9: gotC[9],
                c11: gotC[11],
                c12: gotC[12],
                hasRed: gotC.some(c => c === '#ff3b3b' || c === '#ff2020'),
                tk: MBS.tk,
              };
            })()""")
            ok(
                tab_st['len'] == 13 and tab_st['a0'] == '0.10' and tab_st['a12'] == '1.00'
                and tab_st['mono'] and tab_st['exactA']
                and tab_st['c0'] == '#12804f' and tab_st['c9'] == '#3ecf8e'
                and tab_st['c12'] == '#ff9838' and not tab_st['hasRed'],
                'mbsTab() builds 13 monotonic steps (0.10..1.00) using classic meter colours capped at -3 dB orange',
                tab_st,
            )

            # mbsLv() synchronous check across levels, cache hit, and colour scheme change
            lv_st = J(R, r"""(() => {
              const b = document.getElementById('mBtn');
              const lay = document.querySelector('#tr > .lspL');
              b.classList.remove('on', 'clfA', 'clfB');
              UI.mtr = Object.assign({}, UI.mtr || {}, { col: 'classic' });
              const snap = (dl, dr) => {
                mbsLv(dl, dr);
                return {
                  k: MBS.k,
                  lA: lay.style.getPropertyValue('--lv-mixA').trim(),
                  lC: lay.style.getPropertyValue('--lv-mixC').trim(),
                  bA: b.style.getPropertyValue('--mbsA').trim(),
                  bC: b.style.getPropertyValue('--mbsC').trim(),
                };
              };
              const sSil = snap(-90, -90);
              const sMid = snap(-12, -24);
              // Cache no-op test: corrupt inline property, call same step (-12, -30 -> max -12, same i=9)
              lay.style.setProperty('--lv-mixA', '0.99');
              mbsLv(-12, -30);
              const skippedWrite = lay.style.getPropertyValue('--lv-mixA').trim() === '0.99';
              const sLoud = snap(-3, -6);
              const sHot = snap(3, -10);
              // Switch meter colour scheme to 'blue' and verify cache invalidation
              UI.mtr = Object.assign({}, UI.mtr || {}, { col: 'blue' });
              const sBlue = snap(-12, -12);
              UI.mtr = Object.assign({}, UI.mtr || {}, { col: 'classic' });
              const sBack = snap(-90, -90);
              return { sSil, sMid, skippedWrite, sLoud, sHot, sBlue, sBack };
            })()""")
            ok(
                lv_st['sSil']['lA'] == '0.10' and lv_st['sSil']['lC'] == '#12804f'
                and lv_st['sSil']['bA'] == '0.10' and lv_st['sSil']['bC'] == '#12804f'
                and lv_st['sMid']['k'] == '9classic' and lv_st['sMid']['lC'] == '#3ecf8e'
                and lv_st['sLoud']['k'] == '11classic' and lv_st['sLoud']['lA'] == '0.90'
                and lv_st['sLoud']['lC'] == '#f5c84c'
                and lv_st['sHot']['k'] == '12classic' and lv_st['sHot']['lA'] == '1.00'
                and lv_st['sHot']['lC'] == '#ff9838'
                and lv_st['skippedWrite'],
                'mbsLv() writes --lv-mixA/C & --mbsA/C per level step (uses max(dl,dr)) and skips redundant writes on same step',
                lv_st,
            )
            ok(
                lv_st['sBlue']['k'] == '9blue'
                and lv_st['sBlue']['lC'] != lv_st['sMid']['lC']
                and lv_st['sBlue']['lC'] == lv_st['sBlue']['bC']
                and lv_st['sBack']['k'] == '0classic'
                and lv_st['sBack']['lC'] == '#12804f',
                'Changing UI.mtr.col invalidates mbsTab() and updates both --lv-mixC and --mbsC',
                {'mid': lv_st['sMid'], 'blue': lv_st['sBlue'], 'back': lv_st['sBack']},
            )

            # =================================================================
            # 3. Master meter canvas drawing (mbsDraw: transparent bg, solid vs segmented)
            # =================================================================
            draw_st = J(R, r"""(() => {
              const mc = document.getElementById('mtr');
              const prevFd = mxsO().fd;
              const prevMT2 = Object.assign({}, MT2);
              const pxAt = (g, w, h, lx, ly) => {
                const sx = mc.width / w, sy = mc.height / h;
                const x = Math.max(0, Math.min(mc.width - 1, Math.floor(lx * sx)));
                const y = Math.max(0, Math.min(mc.height - 1, Math.floor(ly * sy)));
                return [...g.getImageData(x, y, 1, 1).data];
              };
              const runDraw = (fd, dl, dr, hl, hr) => {
                UI.mxs = Object.assign({}, UI.mxs || {}, { fd });
                const { g, w, h } = fit(mc);
                g.clearRect(0, 0, w, h);
                const sx = d => clamp((d + 60) / 66, 0, 1) * w;
                const bh = (h - 5) / 2;
                const gr = g.createLinearGradient(0, 0, w, 0);
                for (const [d, c] of lvStops()) gr.addColorStop(clamp(sx(d) / w, 0, 1), c);
                MT2.l = dl; MT2.r = dr; MT2.hl = hl; MT2.hr = hr;
                const bar = (d, y, an) => INS.mbar(g, 0, y, w, bh, sx(d) / w, 0, gr, true);
                mbsDraw(g, w, h, sx, bar, bh);
                const topY = 1 + bh / 2;
                const midY = h / 2;
                const botY = h - 1 - bh / 2;
                const segGaps = [4.5, 10.5, 16.5, 22.5].map(x => pxAt(g, w, h, x, topY)[3]);
                const segBars = [1.5, 7.5, 13.5, 19.5].map(x => pxAt(g, w, h, x, topY)[3]);
                const topFar = pxAt(g, w, h, sx(-10), topY);
                const botFar = pxAt(g, w, h, sx(-10), botY);
                const topMid = pxAt(g, w, h, sx(-24), topY);
                const botMid = pxAt(g, w, h, sx(-24), botY);
                const peakPx = hl > -59 ? pxAt(g, w, h, Math.max(0, sx(hl) - 0.5), topY) : [0,0,0,0];
                const gapPx = pxAt(g, w, h, w / 2, midY);
                return {
                  w: Math.round(w), h: Math.round(h),
                  seg: MBS.seg, mbsK: window.MBS_K,
                  gapAlpha: gapPx[3],
                  segGaps, segBars,
                  topMidA: topMid[3], botMidA: botMid[3],
                  topFarA: topFar[3], botFarA: botFar[3],
                  peakPx,
                };
              };
              const sil = runDraw(7, -90, -90, -90, -90);
              const solid = runDraw(7, -6, -18, -2, -10);
              const seg2 = runDraw(2, -6, -18, -2, -10);
              const seg11 = runDraw(11, -6, -18, -2, -10);
              const seg18 = runDraw(18, -6, -18, -2, -10);
              const nonSeg1 = runDraw(1, -6, -18, -2, -10);
              const nonSeg8 = runDraw(8, -6, -18, -2, -10);
              // Restore
              Object.assign(MT2, prevMT2);
              UI.mxs = Object.assign({}, UI.mxs || {}, { fd: prevFd });
              meters.k = '';
              return { sil, solid, seg2, seg11, seg18, nonSeg1, nonSeg8 };
            })()""")
            ok(
                draw_st['sil']['gapAlpha'] == 0
                and 30 <= draw_st['sil']['topMidA'] <= 90
                and 30 <= draw_st['sil']['botMidA'] <= 90,
                'mbsDraw() keeps transparent middle gap (alpha=0) and paints faint stereo tracks in silence',
                draw_st['sil'],
            )
            ok(
                draw_st['solid']['seg'] is False and draw_st['solid']['mbsK'] == 'b'
                and draw_st['solid']['gapAlpha'] == 0
                and all(a > 180 for a in draw_st['solid']['segGaps'])
                and all(a > 180 for a in draw_st['solid']['segBars'])
                and draw_st['solid']['topFarA'] > 180 and draw_st['solid']['botFarA'] < 100
                and draw_st['solid']['peakPx'][0] > 180 and draw_st['solid']['peakPx'][1] > 180
                and draw_st['solid']['peakPx'][2] > 180,
                'Non-segmented fader design (fd=7) draws continuous stereo bars (L > R) + white peak hold',
                draw_st['solid'],
            )
            ok(
                draw_st['seg2']['seg'] is True and draw_st['seg2']['mbsK'] == 's'
                and all(a == 0 for a in draw_st['seg2']['segGaps'])
                and all(a > 180 for a in draw_st['seg2']['segBars'])
                and draw_st['seg11']['seg'] is True and draw_st['seg18']['seg'] is True
                and draw_st['nonSeg1']['seg'] is False and draw_st['nonSeg8']['seg'] is False,
                'Segmented fader designs (fd=2/11/18) clear 2 px vertical segment gaps; non-segmented (fd=1/7/8) stay continuous',
                {
                    'seg2Gaps': draw_st['seg2']['segGaps'],
                    'seg2Bars': draw_st['seg2']['segBars'],
                    'flags': [draw_st['seg2']['seg'], draw_st['seg11']['seg'], draw_st['seg18']['seg'],
                              draw_st['nonSeg1']['seg'], draw_st['nonSeg8']['seg']],
                },
            )

            # Map level view (body.lfmv) must NOT hide #mtr inside #mBtn.mbs (overrides task SPB)
            lfmv_st = J(R, r"""(() => {
              const had = document.body.classList.contains('lfmv');
              document.body.classList.add('lfmv');
              const disp = getComputedStyle(document.getElementById('mtr')).display;
              if (!had) document.body.classList.remove('lfmv');
              return { disp };
            })()""")
            ok(
                lfmv_st['disp'] == 'block',
                'Map level view (body.lfmv) does not hide #mtr inside #mBtn.mbs (overrides task SPB)',
                lfmv_st,
            )

            # =================================================================
            # 4. Task MBH: Hover slide animation (levels <-> MIXER)
            # =================================================================
            pg.mouse.move(10, 10)
            pg.wait_for_timeout(320)
            rest_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const mtr = document.getElementById('mtr');
              const mbi = btn.querySelector('.mbi');
              const mbl = btn.querySelector('.mbl');
              const lay = document.querySelector('#tr > .lspL');
              const br = btn.getBoundingClientRect();
              const mr = mtr.getBoundingClientRect();
              const ir = mbi.getBoundingClientRect();
              const lr = mbl.getBoundingClientRect();
              const mcs = getComputedStyle(mtr);
              const ics = getComputedStyle(mbi);
              const lcs = getComputedStyle(mbl);
              return {
                cx: br.left + br.width / 2,
                cy: br.top + br.height / 2,
                on: btn.classList.contains('on'),
                mtrPos: mcs.position,
                mtrTf: mcs.transform,
                mbiTf: ics.transform,
                mblTf: lcs.transform,
                mbiDisp: ics.display,
                mblDisp: lcs.display,
                mbiCol: ics.color,
                mblCol: lcs.color,
                mblTt: lcs.textTransform,
                mblTxt: mbl.textContent.trim(),
                mtrTr: mcs.transitionProperty + '|' + mcs.transitionDuration + '|' + mcs.transitionTimingFunction,
                mblTr: lcs.transitionProperty + '|' + lcs.transitionDuration + '|' + lcs.transitionTimingFunction,
                mtrInside: mr.top >= br.top - 1 && mr.bottom <= br.bottom + 1,
                mblBelow: lr.top >= br.bottom - 2,
                mbiBelow: ir.top >= br.bottom - 2,
                mbsA: btn.style.getPropertyValue('--mbsA').trim(),
                mbsC: btn.style.getPropertyValue('--mbsC').trim(),
                layCount: lay ? lay.childElementCount : 0,
              };
            })()""")
            ok(
                not rest_st['on']
                and rest_st['mtrPos'] == 'absolute'
                and ty_of(rest_st['mtrTf']) == 0.0 and rest_st['mtrInside']
                and abs(ty_of(rest_st['mbiTf']) - 26.0) < 0.5
                and abs(ty_of(rest_st['mblTf']) - 26.0) < 0.5
                and rest_st['mbiBelow'] and rest_st['mblBelow']
                and rest_st['mbiDisp'] == 'block' and rest_st['mblDisp'] == 'block'
                and rest_st['mbiCol'] == 'rgba(206, 212, 226, 0.78)'
                and rest_st['mblCol'] == 'rgba(206, 212, 226, 0.78)'
                and 'transform|0.22s|cubic-bezier(0.2, 1.5, 0.32, 1)' in rest_st['mtrTr'],
                'MBH at rest: #mtr centred (0px), icon + MIXER parked at +26px below screen in muted ink with 0.22s bounce transition',
                rest_st,
            )

            # Hover #mBtn
            pg.mouse.move(rest_st['cx'], rest_st['cy'])
            pg.wait_for_timeout(340)
            hov_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const mtr = document.getElementById('mtr');
              const mbi = btn.querySelector('.mbi');
              const mbl = btn.querySelector('.mbl');
              const br = btn.getBoundingClientRect();
              const mr = mtr.getBoundingClientRect();
              const ir = mbi.getBoundingClientRect();
              const lr = mbl.getBoundingClientRect();
              const mcs = getComputedStyle(mtr);
              const ics = getComputedStyle(mbi);
              const lcs = getComputedStyle(mbl);
              return {
                hovered: btn.matches(':hover'),
                on: btn.classList.contains('on'),
                mtrTf: mcs.transform,
                mbiTf: ics.transform,
                mblTf: lcs.transform,
                mbiCol: ics.color,
                mblCol: lcs.color,
                mtrAbove: mr.bottom <= br.top + 2,
                mbiInside: ir.top >= br.top - 1 && ir.bottom <= br.bottom + 1,
                mblInside: lr.top >= br.top - 1 && lr.bottom <= br.bottom + 1,
                iconLeftOfLabel: ir.right <= lr.left + 1,
                mbsA: btn.style.getPropertyValue('--mbsA').trim(),
                mbsC: btn.style.getPropertyValue('--mbsC').trim(),
              };
            })()""")
            ok(
                hov_st['hovered'] and not hov_st['on']
                and abs(ty_of(hov_st['mtrTf']) - (-26.0)) < 0.5 and hov_st['mtrAbove']
                and abs(ty_of(hov_st['mbiTf'])) < 0.5 and hov_st['mbiInside']
                and abs(ty_of(hov_st['mblTf'])) < 0.5 and hov_st['mblInside']
                and hov_st['iconLeftOfLabel']
                and hov_st['mbiCol'] == 'rgba(206, 212, 226, 0.78)'
                and hov_st['mblCol'] == 'rgba(206, 212, 226, 0.78)'
                and hov_st['mbsA'] == rest_st['mbsA'] and hov_st['mbsC'] == rest_st['mbsC'],
                'MBH on hover: #mtr slides to -26px, icon + MIXER slide to 0px inside screen, stays muted (not white) & walls unchanged',
                hov_st,
            )

            # Leave #mBtn -> bounces back to levels
            pg.mouse.move(10, 10)
            pg.wait_for_timeout(340)
            leave_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              return {
                hovered: btn.matches(':hover'),
                mtrTf: getComputedStyle(document.getElementById('mtr')).transform,
                mbiTf: getComputedStyle(btn.querySelector('.mbi')).transform,
                mblTf: getComputedStyle(btn.querySelector('.mbl')).transform,
              };
            })()""")
            ok(
                not leave_st['hovered']
                and abs(ty_of(leave_st['mtrTf'])) < 0.5
                and abs(ty_of(leave_st['mbiTf']) - 26.0) < 0.5
                and abs(ty_of(leave_st['mblTf']) - 26.0) < 0.5,
                'MBH on mouse leave: #mtr returns to 0px and icon + MIXER return to +26px',
                leave_st,
            )

            # =================================================================
            # 5. Mixer Open / Close state (.on + .mxon + white wall light)
            # =================================================================
            pg.locator('#mBtn').click()
            pg.mouse.move(10, 10)
            pg.wait_for_timeout(340)
            open_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const grp = btn.closest('.mgrp');
              const mtr = document.getElementById('mtr');
              const mbi = btn.querySelector('.mbi');
              const mbl = btn.querySelector('.mbl');
              const w = document.getElementById('mixWin');
              const lay = document.querySelector('#tr > .lspL');
              mbsLv(-90, -90);
              const gcs = getComputedStyle(grp);
              const bcs = getComputedStyle(btn);
              const mcs = getComputedStyle(mtr);
              const ics = getComputedStyle(mbi);
              const lcs = getComputedStyle(mbl);
              return {
                mixOpen: !!(w && !w.hidden),
                on: btn.classList.contains('on'),
                ariaPressed: btn.getAttribute('aria-pressed'),
                mxon: grp.classList.contains('mxon'),
                grpBs: gcs.boxShadow,
                btnBc: bcs.borderTopColor,
                mtrDisp: mcs.display,
                mtrTf: mcs.transform,
                mbiTf: ics.transform,
                mblTf: lcs.transform,
                mbiCol: ics.color,
                mblCol: lcs.color,
                k: MBS.k,
                lA: lay.style.getPropertyValue('--lv-mixA').trim(),
                lC: lay.style.getPropertyValue('--lv-mixC').trim(),
                bA: btn.style.getPropertyValue('--mbsA').trim(),
                bC: btn.style.getPropertyValue('--mbsC').trim(),
              };
            })()""")
            ok(
                open_st['mixOpen'] and open_st['on'] and open_st['ariaPressed'] == 'true'
                and open_st['mxon'] and open_st['grpBs'] == 'none'
                and open_st['mtrDisp'] == 'block' and abs(ty_of(open_st['mtrTf']) - (-26.0)) < 0.5
                and abs(ty_of(open_st['mbiTf'])) < 0.5 and abs(ty_of(open_st['mblTf'])) < 0.5
                and open_st['mbiCol'] == 'rgb(244, 247, 255)'
                and open_st['mblCol'] == 'rgb(244, 247, 255)'
                and open_st['k'] == 'open'
                and open_st['lA'] == '.75' and open_st['lC'] == 'rgb(240,244,255)'
                and open_st['bA'] == '.75' and open_st['bC'] == 'rgb(240,244,255)',
                'Mixer open: .on/.mxon active, icon + MIXER lit white (#f4f7ff), #mtr kept alive at -26px, walls/room lit white (.75)',
                open_st,
            )

            # Click #mBtn again to close Mixer
            pg.locator('#mBtn').click()
            pg.mouse.move(10, 10)
            pg.wait_for_timeout(340)
            close_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const grp = btn.closest('.mgrp');
              const w = document.getElementById('mixWin');
              const lay = document.querySelector('#tr > .lspL');
              mbsLv(-90, -90);
              return {
                mixClosed: !w || w.hidden,
                on: btn.classList.contains('on'),
                ariaPressed: btn.getAttribute('aria-pressed'),
                mxon: grp.classList.contains('mxon'),
                mtrTf: getComputedStyle(document.getElementById('mtr')).transform,
                mblCol: getComputedStyle(btn.querySelector('.mbl')).color,
                k: MBS.k,
                lA: lay.style.getPropertyValue('--lv-mixA').trim(),
                lC: lay.style.getPropertyValue('--lv-mixC').trim(),
              };
            })()""")
            ok(
                close_st['mixClosed'] and not close_st['on'] and close_st['ariaPressed'] == 'false'
                and not close_st['mxon']
                and abs(ty_of(close_st['mtrTf'])) < 0.5
                and close_st['mblCol'] == 'rgba(206, 212, 226, 0.78)'
                and close_st['k'] == '0classic'
                and close_st['lA'] == '0.10' and close_st['lC'] == '#12804f',
                'Mixer close: clears .on/.mxon, slides levels back to 0px, restores level-driven wall/room light',
                close_st,
            )

            # =================================================================
            # 6. Clip flash (MBS 2 & MBS 3: 150 ms softer red light)
            # =================================================================
            clip_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const lay = document.querySelector('#tr > .lspL');
              clfFlash();
              mbsLv(-12, -12);
              const halo = document.getElementById('clfHalo');
              const hcs = halo && getComputedStyle(halo);
              return {
                hasClf: btn.classList.contains('clfA') || btn.classList.contains('clfB'),
                lspBoost: btn.dataset.lspBoost,
                haloDisp: hcs ? hcs.display : '',
                animName: hcs ? hcs.animationName : '',
                animDur: hcs ? hcs.animationDuration : '',
                bw: hcs ? hcs.borderTopWidth : '',
                br: hcs ? hcs.borderTopLeftRadius : '',
                k: MBS.k,
                lA: lay.style.getPropertyValue('--lv-mixA').trim(),
                lC: lay.style.getPropertyValue('--lv-mixC').trim(),
                bA: btn.style.getPropertyValue('--mbsA').trim(),
                bC: btn.style.getPropertyValue('--mbsC').trim(),
              };
            })()""")
            ok(
                clip_st['hasClf'] and clip_st['lspBoost'] == '1'
                and clip_st['haloDisp'] == 'block'
                and clip_st['animName'] == 'mbsClf' and clip_st['animDur'] == '0.15s'
                and clip_st['bw'] == '1px' and clip_st['br'] == '6px'
                and clip_st['k'] == 'clip'
                and clip_st['lA'] == '.45' and clip_st['lC'] == 'rgb(255,40,50)'
                and clip_st['bA'] == '.45' and clip_st['bC'] == 'rgb(255,40,50)',
                'Clip flash (MBS 2/3): 0.15s mbsClf rim (1px, 6px radius), lspBoost=1, softer .45 red wall/room light',
                clip_st,
            )
            # Wait for 150 ms animationend to clear clfA/clfB
            pg.wait_for_timeout(320)
            clip_end = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const lay = document.querySelector('#tr > .lspL');
              mbsLv(-90, -90);
              return {
                hasClf: btn.classList.contains('clfA') || btn.classList.contains('clfB'),
                lspBoost: btn.dataset.lspBoost || null,
                k: MBS.k,
                lC: lay.style.getPropertyValue('--lv-mixC').trim(),
              };
            })()""")
            ok(
                not clip_end['hasClf'] and clip_end['lspBoost'] is None
                and clip_end['k'] == '0classic' and clip_end['lC'] == '#12804f',
                'Clip flash clears cleanly on animationend and returns wall/room light to level colour',
                clip_end,
            )

            # =================================================================
            # 7. Compact / tight transport bar layouts (.tmc & #tr.trs4)
            # =================================================================
            comp_st = J(R, r"""(() => {
              const tr = document.getElementById('tr');
              const btn = document.getElementById('mBtn');
              const grp = btn.closest('.mgrp');
              const mtr = document.getElementById('mtr');
              const mbi = btn.querySelector('.mbi');
              const mbl = btn.querySelector('.mbl');
              const hadTmc = grp.classList.contains('tmc');
              const hadTrs4 = tr.classList.contains('trs4');
              grp.classList.add('tmc');
              tr.classList.remove('trs4');
              const tmc = {
                btnW: Math.round(btn.getBoundingClientRect().width),
                mtrW: Math.round(mtr.getBoundingClientRect().width),
                mbiW: Math.round(parseFloat(getComputedStyle(mbi).width)),
                mblFs: getComputedStyle(mbl).fontSize,
                mblDisp: getComputedStyle(mbl).display,
              };
              tr.classList.add('trs4');
              const trs4 = {
                btnW: Math.round(btn.getBoundingClientRect().width),
                mtrW: Math.round(mtr.getBoundingClientRect().width),
                mbiDisp: getComputedStyle(mbi).display,
                mblDisp: getComputedStyle(mbl).display,
              };
              grp.classList.toggle('tmc', hadTmc);
              tr.classList.toggle('trs4', hadTrs4);
              return { tmc, trs4 };
            })()""")
            ok(
                64 <= comp_st['tmc']['btnW'] <= 72 and 46 <= comp_st['tmc']['mtrW'] <= 54
                and comp_st['tmc']['mbiW'] == 12 and comp_st['tmc']['mblFs'] == '8px'
                and comp_st['tmc']['mblDisp'] == 'block'
                and 36 <= comp_st['trs4']['btnW'] <= 44 and 22 <= comp_st['trs4']['mtrW'] <= 30
                and comp_st['trs4']['mbiDisp'] == 'block' and comp_st['trs4']['mblDisp'] == 'none',
                'Compact (.tmc: 68px/50px/12px/8px) and tightest (#tr.trs4: 40px/26px, icon-only) layouts match CSS rules',
                comp_st,
            )

            # =================================================================
            # 8. Reduced-motion modes (Lightest fxmin, Live lvmL, prefers-reduced-motion) & Light theme
            # =================================================================
            # Lightest (body.fxmin)
            R("if (typeof pmSetStop === 'function') pmSetStop(0); else document.body.classList.add('fxmin');")
            pg.evaluate(WAIT_FRAME)
            fxmin_st = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const mcs = getComputedStyle(document.getElementById('mtr'));
              const lcs = getComputedStyle(btn.querySelector('.mbl'));
              const br = btn.getBoundingClientRect();
              return {
                fxmin: document.body.classList.contains('fxmin'),
                mtrDur: mcs.transitionDuration,
                mtrProp: mcs.transitionProperty,
                mblDur: lcs.transitionDuration,
                mblProp: lcs.transitionProperty,
                cx: br.left + br.width / 2,
                cy: br.top + br.height / 2,
              };
            })()""")
            pg.mouse.move(fxmin_st['cx'], fxmin_st['cy'])
            pg.evaluate(WAIT_FRAME)
            fxmin_hov = J(R, r"""(() => ({
              mtrTf: getComputedStyle(document.getElementById('mtr')).transform,
              mblTf: getComputedStyle(document.querySelector('#mBtn .mbl')).transform,
            }))()""")
            pg.mouse.move(10, 10)
            R("if (typeof pmSetStop === 'function') pmSetStop(3); else document.body.classList.remove('fxmin');")
            pg.evaluate(WAIT_FRAME)
            ok(
                fxmin_st['fxmin']
                and (fxmin_st['mtrProp'] == 'none' or fxmin_st['mtrDur'] == '0s')
                and (fxmin_st['mblProp'] == 'none' or fxmin_st['mblDur'] == '0s')
                and abs(ty_of(fxmin_hov['mtrTf']) - (-26.0)) < 0.5
                and abs(ty_of(fxmin_hov['mblTf'])) < 0.5,
                'Lightest (body.fxmin) disables MBH slide transition and switches instantly on hover',
                {'fxmin': fxmin_st, 'hov': fxmin_hov},
            )

            # Live mode (body.lvmL)
            has_lvm = J(R, "typeof lvmSetMode === 'function'")
            if has_lvm:
                R("lvmSetMode('live');")
                pg.evaluate(WAIT_FRAME)
                lvm_st = J(R, r"""(() => ({
                  lvmL: document.body.classList.contains('lvmL'),
                  mtrProp: getComputedStyle(document.getElementById('mtr')).transitionProperty,
                  mblProp: getComputedStyle(document.querySelector('#mBtn .mbl')).transitionProperty,
                }))()""")
                R("lvmSetMode('off');")
                pg.evaluate(WAIT_FRAME)
                ok(
                    lvm_st['lvmL'] and lvm_st['mtrProp'] == 'none' and lvm_st['mblProp'] == 'none',
                    'Live mode (body.lvmL) disables MBH slide transition (instant switch)',
                    lvm_st,
                )

            # prefers-reduced-motion: reduce
            pg.emulate_media(reduced_motion='reduce')
            pg.evaluate(WAIT_FRAME)
            rm_st = J(R, r"""(() => ({
              mtrProp: getComputedStyle(document.getElementById('mtr')).transitionProperty,
              mblProp: getComputedStyle(document.querySelector('#mBtn .mbl')).transitionProperty,
            }))()""")
            pg.emulate_media(reduced_motion='no-preference')
            pg.evaluate(WAIT_FRAME)
            ok(
                rm_st['mtrProp'] == 'none' and rm_st['mblProp'] == 'none',
                'prefers-reduced-motion: reduce disables MBH slide transition',
                rm_st,
            )

            # Light theme sanity check
            has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
            if has_light_tm:
                R("window.__mbsPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');")
                pg.wait_for_timeout(250)
                lt_rect = J(R, r"""(() => {
                  const br = document.getElementById('mBtn').getBoundingClientRect();
                  return {
                    isLight: document.documentElement.classList.contains('tm-light'),
                    w: Math.round(br.width), h: Math.round(br.height),
                    cx: br.left + br.width / 2, cy: br.top + br.height / 2,
                  };
                })()""")
                pg.mouse.move(lt_rect['cx'], lt_rect['cy'])
                pg.wait_for_timeout(320)
                lt_hov = J(R, r"""(() => ({
                  mtrTf: getComputedStyle(document.getElementById('mtr')).transform,
                  mblTf: getComputedStyle(document.querySelector('#mBtn .mbl')).transform,
                }))()""")
                pg.mouse.move(10, 10)
                R("if (window.__mbsPrevTm && window.__mbsPrevTm.id) lfTmPick(window.__mbsPrevTm.id, window.__mbsPrevTm.mode || 'dark');")
                pg.wait_for_timeout(200)
                ok(
                    lt_rect['isLight'] and 88 <= lt_rect['w'] <= 96 and 26 <= lt_rect['h'] <= 30
                    and abs(ty_of(lt_hov['mtrTf']) - (-26.0)) < 0.5
                    and abs(ty_of(lt_hov['mblTf'])) < 0.5,
                    'Light theme preserves 92x28 Mixer screen geometry and MBH hover slide',
                    {'rect': lt_rect, 'hov': lt_hov},
                )

            # =================================================================
            # 9. Off switches across reloads: UI.mbhX = false, then UI.mbsX = false
            # =================================================================
            R(r"""(() => {
              UI.mbhX = false;
              delete UI.mbsX;
              saveUINow();
              return 0;
            })()""")
            pg.reload(wait_until='domcontentloaded')
            wait_ready(pg, wait_mbs=True, wait_mbh=False)
            pg.mouse.move(10, 10)
            pg.evaluate(WAIT_FRAME)

            mbh_off = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const mtr = document.getElementById('mtr');
              const mbi = btn.querySelector('.mbi');
              const mbl = btn.querySelector('.mbl');
              const br = btn.getBoundingClientRect();
              return {
                mbsOn: MBS.on,
                hasMbsCss: !!document.getElementById('mbsCss'),
                hasMbhCss: !!document.getElementById('mbhCss'),
                hasMbs: btn.classList.contains('mbs'),
                hasMbh: btn.classList.contains('mbh'),
                mtrDisp: getComputedStyle(mtr).display,
                mtrPos: getComputedStyle(mtr).position,
                mbiDisp: getComputedStyle(mbi).display,
                mblDisp: getComputedStyle(mbl).display,
                cx: br.left + br.width / 2,
                cy: br.top + br.height / 2,
              };
            })()""")
            # Hovering with MBH off must NOT show .mbi/.mbl
            pg.mouse.move(mbh_off['cx'], mbh_off['cy'])
            pg.wait_for_timeout(120)
            mbh_off_hov = J(R, r"""(() => ({
              hovered: document.getElementById('mBtn').matches(':hover'),
              mtrDisp: getComputedStyle(document.getElementById('mtr')).display,
              mbiDisp: getComputedStyle(document.querySelector('#mBtn .mbi')).display,
              mblDisp: getComputedStyle(document.querySelector('#mBtn .mbl')).display,
            }))()""")
            # Opening Mixer with MBH off hides #mtr and shows white .mbi/.mbl (pure MBS)
            pg.locator('#mBtn').click()
            pg.mouse.move(10, 10)
            pg.wait_for_timeout(120)
            mbh_off_open = J(R, r"""(() => ({
              on: document.getElementById('mBtn').classList.contains('on'),
              mtrDisp: getComputedStyle(document.getElementById('mtr')).display,
              mbiDisp: getComputedStyle(document.querySelector('#mBtn .mbi')).display,
              mblDisp: getComputedStyle(document.querySelector('#mBtn .mbl')).display,
              mblCol: getComputedStyle(document.querySelector('#mBtn .mbl')).color,
            }))()""")
            pg.locator('#mBtn').click()
            pg.evaluate(WAIT_FRAME)
            ok(
                mbh_off['mbsOn'] is True and mbh_off['hasMbsCss'] and not mbh_off['hasMbhCss']
                and mbh_off['hasMbs'] and not mbh_off['hasMbh']
                and mbh_off['mtrDisp'] == 'block' and mbh_off['mtrPos'] == 'static'
                and mbh_off['mbiDisp'] == 'none' and mbh_off['mblDisp'] == 'none'
                and mbh_off_hov['hovered'] and mbh_off_hov['mbiDisp'] == 'none' and mbh_off_hov['mblDisp'] == 'none'
                and mbh_off_open['on'] and mbh_off_open['mtrDisp'] == 'none'
                and mbh_off_open['mbiDisp'] == 'block' and mbh_off_open['mblDisp'] == 'block'
                and mbh_off_open['mblCol'] == 'rgb(244, 247, 255)',
                'UI.mbhX=false (after reload) keeps MBS screen active without hover slide; open switches #mtr -> white MIXER',
                {'off': mbh_off, 'hov': mbh_off_hov, 'open': mbh_off_open},
            )

            # Now test UI.mbsX = false (disables BOTH MBS and MBH after reload)
            R(r"""(() => {
              UI.mbsX = false;
              delete UI.mbhX;
              saveUINow();
              return 0;
            })()""")
            pg.reload(wait_until='domcontentloaded')
            wait_ready(pg, wait_mbs=False, wait_mbh=False)
            pg.evaluate(WAIT_FRAME)

            mbs_off = J(R, r"""(() => {
              const btn = document.getElementById('mBtn');
              const grp = btn.closest('.mgrp');
              clfFlash();
              const halo = document.getElementById('clfHalo');
              const hcs = halo && getComputedStyle(halo);
              const res = {
                mbsOn: MBS.on,
                winMbsOn: window.MBS_ON,
                hasMbsCss: !!document.getElementById('mbsCss'),
                hasMbhCss: !!document.getElementById('mbhCss'),
                hasMbs: btn.classList.contains('mbs'),
                hasMbh: btn.classList.contains('mbh'),
                hasMbsG: grp.classList.contains('mbsG'),
                lspLive: btn.dataset.lspLive || null,
                lspBoost: btn.dataset.lspBoost || null,
                animName: hcs ? hcs.animationName : '',
                animDur: hcs ? hcs.animationDuration : '',
              };
              btn.classList.remove('clfA', 'clfB');
              delete btn.dataset.lspBoost;
              return res;
            })()""")
            ok(
                mbs_off['mbsOn'] is False and mbs_off['winMbsOn'] is False
                and not mbs_off['hasMbsCss'] and not mbs_off['hasMbhCss']
                and not mbs_off['hasMbs'] and not mbs_off['hasMbh']
                and not mbs_off['hasMbsG'] and mbs_off['lspLive'] is None
                and mbs_off['lspBoost'] == '8'
                and mbs_off['animName'] in ('clfa', 'clfb') and mbs_off['animDur'] == '1s',
                'UI.mbsX=false (after reload) disables both MBS and MBH and restores classic clfFlash (lspBoost=8, 1s clfa/clfb)',
                mbs_off,
            )

            # Restore clean UI state
            R(r"""(() => {
              delete UI.mbsX;
              delete UI.mbhX;
              saveUINow();
              return 0;
            })()""")

            # =================================================================
            # 10. Zero console or page errors
            # =================================================================
            ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        finally:
            b.close()

    print('%d checks, %d failed' % (N[0], len(FAIL)))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
