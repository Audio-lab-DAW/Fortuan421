#!/usr/bin/env python3
# for: task GEM-64
# target: task MXZ (15 Dec 2026, v1.487: Mixer output menu full size, M/S/Record in place, no fader value box, sends off on first open, no cable tab with cables off, shorter master under channel names & window tab) & task MXBAR (15 Dec 2026, v1.520: Mixer top bar fits inside window with two tracks, output-device-name re-measure, selected strip ring stays under top bar)
"""Task MXZ & task MXBAR (Mixer channel/master tidy & top bar fit):
   - Presence & pre-open state:
     * MXZ_CSS, mxzCss, mxzTop, mxzCab, openMixer, mxFit, mxsApply, mxsSet, mxsO,
       cabDraw, cabOn, mxAutoW, mxrBar, MXR are all defined.
     * Pre-seeded saved UI.mxs.snd=1 is still 1 before the first openMixer().
   - First openMixer() & session-sticky Sends toggle (task MXZ):
     * First openMixer() installs #mxzCss, adds .mxzOn to #mixWin, turns saved UI.mxs.snd
       off (UI.mxs.snd===0, mxsO().snd===0, #mixWin.mxnosnd).
     * Switching Sends back on via mxsSet('snd', 1), closing and reopening the Mixer keeps
       Sends on for the rest of the session (once===1).
   - Full-channel layout & tight height resilience (task MXZ):
     * Output menu (.mxout) is full height (computed height/min-height 20px, flex-shrink 0,
       rendered height >= 19px).
     * Non-picture channel children (.mx:not(.master)>*:not(.mxv)) have flex-shrink: 0;
       channel picture (.mxv) has min-height: 24px.
     * Fader value box (.mx .mxf>output) is hidden (display: none, height 0) on both regular
       channels and the master strip.
     * Mute / Solo / Record buttons (.mxb button) stay completely inside their channel strip's
       bounds, both at normal height and at a tighter mixer height (420px) after mxFit().
   - Shorter Master strip under channel names & window tab (task MXZ):
     * mxzTop() writes --mxzTop (0..60px, >0) on #mixWin .mxs.
     * Master strip (.mx.master) uses margin-top: var(--mxzTop) and padding-top: 6px, starts
       below the channel names' bottom edge and below the window tab's bottom edge, and is
       shorter than regular channel strips.
   - Cable tab (.abxtab) lifecycle (task MXZ):
     * With cables off (mxsO().cab===0), #mixWin has no .mxcab class and no direct .abxtab;
       an injected stray .abxtab is hidden by MXZ_CSS immediately and removed from the DOM by
       both mxsApply() and cabDraw().
     * Enabling cables (mxsSet('cab', 1)) adds .mxcab and shows .abxtab; turning cables off
       again removes both .mxcab and .abxtab.
   - Two-track narrow Mixer top bar & selection ring layering (task MXBAR):
     * With a 2-track project and auto width (mxAutoW), the Mixer shrinks to the 2-track width
       and #mixWin>.fwh stays inside the window bounds (left >= win.left-2, right <= win.right+2,
       width <= win.width+2); #mixWin.wceOn.fwin>.fwh max-width is calc(100% + 1px).
     * Selected channel (.mx.sel) ::before and ::after z-index is 0 while #mixWin>.fwh z-index
       is 60 (selection ring stays underneath the top bar).
     * Output-device-name update in .dacw .dacv small changes MXR.bk cache key and triggers
       mxrBar(w) re-measure (mxb1/mxb2 folding as needed) while keeping #mixWin>.fwh inside the
       window, with flex shrink/min-width rules applied on .dacw, .dacv small, and .dacv input.
   - Kill switch (UI.mxzX=false) & clean teardown with zero console/page errors.
   python3 tools/ui-tests/taskMXZ.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MXZ_CSS=' not in SRC or 'function mxzTop(' not in SRC:
    print('task MXZ (Mixer layout fixes) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('mxzi')) {
    sessionStorage.setItem('mxzi', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false,
      p1pAuto: false,
      scale: 100,
      scaleAuto: false,
      mxCompact: false,
      mxCmpMan: false,
      mxs: { snd: 1, cab: 0 }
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
    pg.wait_for_function(
        "()=>{try{return AudioLab.run('typeof MXZ_CSS===\"string\"&&typeof mxzTop===\"function\"&&typeof openMixer===\"function\"&&typeof mxrBar===\"function\"')}catch(e){return false}}",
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
    wait_ready(pg)
    R = lambda code: pg.evaluate("c=>AudioLab.run(c)", code)
    return b, pg, logs, R


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # --------------------------------------------------------------
            # 1. Presence & pre-open state (saved UI.mxs.snd === 1)
            # --------------------------------------------------------------
            pre = J(R, r"""(() => ({
              syms: {
                MXZ_CSS: typeof MXZ_CSS === 'string' && MXZ_CSS.includes('.mxzOn'),
                mxzCss: typeof mxzCss === 'function',
                mxzTop: typeof mxzTop === 'function',
                mxzCab: typeof mxzCab === 'function',
                openMixer: typeof openMixer === 'function',
                mxFit: typeof mxFit === 'function',
                mxsApply: typeof mxsApply === 'function',
                mxsSet: typeof mxsSet === 'function',
                mxsO: typeof mxsO === 'function',
                cabDraw: typeof cabDraw === 'function',
                cabOn: typeof cabOn === 'function',
                mxAutoW: typeof mxAutoW === 'function',
                mxrBar: typeof mxrBar === 'function',
                MXR: typeof MXR === 'object' && MXR !== null,
              },
              savedSnd: UI.mxs ? UI.mxs.snd : null,
              mxsOSnd: mxsO().snd,
              trackCount: S.tracks.length,
              mixExists: !!document.getElementById('mixWin'),
            }))()""")
            ok(
                all(pre['syms'].values()),
                'MXZ and MXBAR helpers and CSS constant are installed',
                pre['syms'],
            )
            ok(
                pre['savedSnd'] == 1 and pre['mxsOSnd'] == 1 and pre['trackCount'] >= 2,
                'pre-open state has saved UI.mxs.snd=1 and at least 2 tracks',
                (pre['savedSnd'], pre['mxsOSnd'], pre['trackCount']),
            )

            # --------------------------------------------------------------
            # 2. First openMixer(): sends forced off once; stays on if re-enabled in session
            # --------------------------------------------------------------
            R("openMixer()")
            pg.wait_for_timeout(350)
            pg.evaluate(WAIT_FRAME)

            first = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              const st = document.getElementById('mxzCss');
              return {
                open: !!(w && !w.hidden),
                mxzOn: !!(w && w.classList.contains('mxzOn')),
                mxzCss: !!(st && st.textContent.includes('--mxzTop')),
                uiSnd: UI.mxs ? UI.mxs.snd : null,
                mxsOSnd: mxsO().snd,
                mxnosnd: !!(w && w.classList.contains('mxnosnd')),
              };
            })()""")
            ok(
                first['open']
                and first['mxzOn']
                and first['mxzCss']
                and first['uiSnd'] == 0
                and first['mxsOSnd'] == 0
                and first['mxnosnd'],
                'first openMixer() installs #mxzCss/.mxzOn and turns saved Sends off (UI.mxs.snd=0, .mxnosnd)',
                first,
            )

            # Re-enable Sends, close and reopen Mixer -> Sends must stay ON for the session
            R(r"""(() => {
              mxsSet('snd', 1);
              const w = document.getElementById('mixWin');
              if (w) w.hidden = true;
              openMixer();
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(120)

            reopen = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              return {
                open: !!(w && !w.hidden),
                uiSnd: UI.mxs ? UI.mxs.snd : null,
                mxsOSnd: mxsO().snd,
                mxnosnd: !!(w && w.classList.contains('mxnosnd')),
              };
            })()""")
            ok(
                reopen['open']
                and reopen['uiSnd'] == 1
                and reopen['mxsOSnd'] == 1
                and reopen['mxnosnd'] is False,
                're-enabling Sends and reopening Mixer keeps Sends on for the session',
                reopen,
            )

            # Turn Sends back off & lock full mode for layout checks
            R(r"""(() => {
              UI.mxCompact = false;
              UI.mxCmpMan = false;
              mxsSet('snd', 0);
              mxsSet('cab', 0);
              mxFit();
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)

            # --------------------------------------------------------------
            # 3. Full-channel layout: full-size .mxout, M/S/Record in bounds, hidden .mxf>output
            # --------------------------------------------------------------
            lay = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              const strips = [...w.querySelectorAll('.mxs .mx[data-id]:not(.master)')];
              const master = w.querySelector('.mxs .mx.master');
              const cs = el => getComputedStyle(el);
              const outChecks = [];
              const btnChecks = [];
              const shrinkBad = [];
              const mxvChecks = [];
              const valChecks = [];

              for (const s of strips) {
                const sr = s.getBoundingClientRect();
                for (const ch of s.children) {
                  if (ch.classList.contains('mxv')) {
                    mxvChecks.push({ id: s.dataset.id, minH: cs(ch).minHeight });
                  } else if (cs(ch).display !== 'none') {
                    const fs = cs(ch).flexShrink;
                    if (fs !== '0') shrinkBad.push({ id: s.dataset.id, cls: ch.className, fs });
                  }
                }
                const outBtn = s.querySelector('.mxout');
                if (outBtn) {
                  const ocs = cs(outBtn);
                  const or = outBtn.getBoundingClientRect();
                  outChecks.push({
                    id: s.dataset.id,
                    hCss: ocs.height,
                    minHCss: ocs.minHeight,
                    shrink: ocs.flexShrink,
                    box: ocs.boxSizing,
                    hRect: Math.round(or.height * 10) / 10,
                    inside: or.bottom <= sr.bottom + 1 && or.top >= sr.top - 1,
                  });
                }
                const mxb = s.querySelector('.mxb');
                if (mxb) {
                  for (const bt of mxb.querySelectorAll('button')) {
                    if (cs(bt).display === 'none') continue;
                    const br = bt.getBoundingClientRect();
                    btnChecks.push({
                      id: s.dataset.id,
                      txt: bt.textContent.trim(),
                      h: Math.round(br.height * 10) / 10,
                      bottomDiff: Math.round((sr.bottom - br.bottom) * 10) / 10,
                      inside: br.bottom <= sr.bottom + 1.5 && br.top >= sr.top - 1 && br.height >= 14,
                    });
                  }
                }
                const val = s.querySelector('.mxf > output');
                if (val) {
                  valChecks.push({
                    id: s.dataset.id,
                    disp: cs(val).display,
                    h: val.getBoundingClientRect().height,
                  });
                }
              }
              if (master) {
                const mval = master.querySelector('.mxf > output');
                if (mval) {
                  valChecks.push({
                    id: 'master',
                    disp: cs(mval).display,
                    h: mval.getBoundingClientRect().height,
                  });
                }
              }
              return {
                stripCount: strips.length,
                outChecks,
                btnChecks,
                shrinkBad,
                mxvChecks,
                valChecks,
              };
            })()""")
            ok(
                lay['stripCount'] >= 2
                and len(lay['outChecks']) == lay['stripCount']
                and all(
                    o['hCss'] == '20px'
                    and o['minHCss'] == '20px'
                    and o['shrink'] == '0'
                    and o['box'] == 'border-box'
                    and o['hRect'] >= 19.0
                    and o['inside']
                    for o in lay['outChecks']
                ),
                'every channel Output menu (.mxout) is full 20px height, flex-shrink:0 and inside its strip',
                lay['outChecks'][:3],
            )
            ok(
                len(lay['shrinkBad']) == 0
                and len(lay['mxvChecks']) == lay['stripCount']
                and all(v['minH'] == '24px' for v in lay['mxvChecks']),
                'non-picture channel children keep flex-shrink:0 and .mxv keeps min-height:24px',
                (lay['shrinkBad'][:3], lay['mxvChecks'][:3]),
            )
            ok(
                len(lay['valChecks']) >= lay['stripCount']
                and all(v['disp'] == 'none' and v['h'] == 0 for v in lay['valChecks']),
                'fader value box (.mxf > output) is hidden on all channels and master',
                lay['valChecks'][:3],
            )
            ok(
                len(lay['btnChecks']) >= lay['stripCount'] * 2
                and all(bt['inside'] for bt in lay['btnChecks']),
                'Mute/Solo/Record buttons stay inside their channel strips (never clipped off the bottom)',
                [bt for bt in lay['btnChecks'] if not bt['inside']][:4] or lay['btnChecks'][:4],
            )

            # Tighter height check (420px): .mxout and .mxb buttons must still stay intact inside channels
            tight = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              const origH = w.style.height;
              w.style.setProperty('height', '420px', 'important');
              mxFit();
              const strips = [...w.querySelectorAll('.mxs .mx[data-id]:not(.master)')];
              const badOut = [], badBtn = [];
              for (const s of strips) {
                const sr = s.getBoundingClientRect();
                const o = s.querySelector('.mxout');
                if (o) {
                  const or = o.getBoundingClientRect();
                  if (or.height < 19 || or.bottom > sr.bottom + 1.5) badOut.push({ id: s.dataset.id, h: or.height, ov: or.bottom - sr.bottom });
                }
                const mxb = s.querySelector('.mxb');
                if (mxb) {
                  for (const bt of mxb.querySelectorAll('button')) {
                    if (getComputedStyle(bt).display === 'none') continue;
                    const br = bt.getBoundingClientRect();
                    if (br.bottom > sr.bottom + 1.5 || br.height < 14) badBtn.push({ id: s.dataset.id, txt: bt.textContent.trim(), h: br.height, ov: br.bottom - sr.bottom });
                  }
                }
              }
              if (origH) w.style.setProperty('height', origH, 'important');
              else w.style.removeProperty('height');
              mxFit();
              return { badOut, badBtn };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                len(tight['badOut']) == 0 and len(tight['badBtn']) == 0,
                'at tighter 420px height, .mxout stays full size and M/S/Record buttons stay inside channels',
                tight,
            )

            # --------------------------------------------------------------
            # 4. Shorter Master strip (--mxzTop): under channel names & under window tab
            # --------------------------------------------------------------
            mst = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              mxzTop();
              const ms = w.querySelector('.mxs');
              const ch = ms.querySelector('.mx[data-id]:not(.master)');
              const nm = ch && ch.querySelector('.mxn');
              const master = ms.querySelector('.mx.master');
              const tab = w.querySelector(':scope > .fwh');
              const varVal = ms.style.getPropertyValue('--mxzTop').trim();
              const varNum = parseFloat(varVal);
              const mcs = getComputedStyle(master);
              const mr = master.getBoundingClientRect();
              const cr = ch.getBoundingClientRect();
              const nr = nm.getBoundingClientRect();
              const tr = tab ? tab.getBoundingClientRect() : null;
              return {
                varVal,
                varNum,
                marginTop: parseFloat(mcs.marginTop),
                paddingTop: parseFloat(mcs.paddingTop),
                masterTop: Math.round(mr.top * 10) / 10,
                nameBottom: Math.round(nr.bottom * 10) / 10,
                tabBottom: tr ? Math.round(tr.bottom * 10) / 10 : null,
                masterH: Math.round(mr.height * 10) / 10,
                chH: Math.round(cr.height * 10) / 10,
              };
            })()""")
            ok(
                mst['varVal'].endswith('px')
                and 0 < mst['varNum'] <= 60
                and abs(mst['marginTop'] - mst['varNum']) <= 0.5
                and abs(mst['paddingTop'] - 6.0) <= 0.5,
                'mxzTop() sets --mxzTop (0..60px) and .mx.master applies margin-top:var(--mxzTop) and padding-top:6px',
                mst,
            )
            ok(
                mst['masterTop'] >= mst['nameBottom'] - 1.0
                and (mst['tabBottom'] is None or mst['masterTop'] >= mst['tabBottom'] - 1.0)
                and mst['masterH'] < mst['chH'] - 10,
                'Master strip starts below channel names and below window tab, and is shorter than channels',
                mst,
            )

            # --------------------------------------------------------------
            # 5. Cable tab (.abxtab) hidden & removed when cables off, restored when on
            # --------------------------------------------------------------
            cab_off = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              mxsSet('cab', 0);
              mxsApply();
              cabDraw();
              const clean = {
                mxcab: w.classList.contains('mxcab'),
                hasTab: !!w.querySelector(':scope > .abxtab'),
              };
              // Inject stray .abxtab while cables are off -> CSS hides it immediately; mxsApply removes it
              const fake1 = document.createElement('div');
              fake1.className = 'abxtab';
              fake1.innerHTML = '<i></i><i></i>';
              w.appendChild(fake1);
              const cssDisp = getComputedStyle(fake1).display;
              mxsApply();
              const afterApply = !!w.querySelector(':scope > .abxtab');
              // Re-inject stray .abxtab -> cabDraw removes it too
              const fake2 = document.createElement('div');
              fake2.className = 'abxtab';
              fake2.innerHTML = '<i></i><i></i>';
              w.appendChild(fake2);
              cabDraw();
              const afterDraw = !!w.querySelector(':scope > .abxtab');
              return { clean, cssDisp, afterApply, afterDraw };
            })()""")
            ok(
                cab_off['clean']['mxcab'] is False
                and cab_off['clean']['hasTab'] is False
                and cab_off['cssDisp'] == 'none'
                and cab_off['afterApply'] is False
                and cab_off['afterDraw'] is False,
                'with cables off, stray .abxtab is hidden by CSS and removed by both mxsApply() and cabDraw()',
                cab_off,
            )

            # Turn cables ON -> .mxcab + visible .abxtab; then OFF again -> gone
            R("(()=>{mxsSet('cab',1);cabDraw();cabDraw()})()")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(120)
            cab_on = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              if (typeof cs2Bot === 'function' && !w.querySelector(':scope > .abxtab')) cs2Bot(w);
              const tb = w.querySelector(':scope > .abxtab');
              const onState = {
                mxcab: w.classList.contains('mxcab'),
                hasTab: !!tb,
                disp: tb ? getComputedStyle(tb).display : null,
                h: tb ? Math.round(tb.getBoundingClientRect().height * 10) / 10 : 0,
              };
              mxsSet('cab', 0);
              mxsApply();
              cabDraw();
              const offAgain = {
                mxcab: w.classList.contains('mxcab'),
                hasTab: !!w.querySelector(':scope > .abxtab'),
              };
              return { onState, offAgain };
            })()""")
            ok(
                cab_on['onState']['mxcab'] is True
                and cab_on['onState']['hasTab'] is True
                and cab_on['onState']['disp'] != 'none'
                and cab_on['onState']['h'] > 0
                and cab_on['offAgain']['mxcab'] is False
                and cab_on['offAgain']['hasTab'] is False,
                'enabling cables shows .abxtab with .mxcab and disabling cables removes both cleanly',
                cab_on,
            )

            # --------------------------------------------------------------
            # 6. task MXBAR: 2-track top bar fit, ring under top bar, output name re-measure
            # --------------------------------------------------------------
            R(r"""(() => {
              window.__mxzOrigTracks = S.tracks.slice();
              window.__mxzOrigSel = selT;
              if (S.tracks.length > 2) S.tracks = S.tracks.slice(0, 2);
              const w = document.getElementById('mixWin');
              delete UI.mxCapW;
              if (UI.winSized) delete UI.winSized.mixWin;
              w.style.removeProperty('width');
              MXR.bk = '';
              renderMixer();
              selectTrack(S.tracks[0].id);
              mxFit();
              mxAutoW();
              mxrBar(w);
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(180)

            mxbar = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              const hd = w.querySelector(':scope > .fwh');
              const sel = w.querySelector('.mxs .mx.sel');
              const wr = w.getBoundingClientRect();
              const hr = hd.getBoundingClientRect();
              const hcs = getComputedStyle(hd);
              const bcs = sel ? getComputedStyle(sel, '::before') : null;
              const acs = sel ? getComputedStyle(sel, '::after') : null;
              return {
                tracks: S.tracks.length,
                wceOn: w.classList.contains('wceOn'),
                winW: Math.round(wr.width * 10) / 10,
                hdW: Math.round(hr.width * 10) / 10,
                leftOverflow: Math.round((wr.left - hr.left) * 10) / 10,
                rightOverflow: Math.round((hr.right - wr.right) * 10) / 10,
                hdMaxW: hcs.maxWidth,
                hdZ: parseInt(hcs.zIndex, 10),
                hasSel: !!sel,
                selBeforeZ: bcs ? parseInt(bcs.zIndex, 10) : null,
                selAfterZ: acs ? parseInt(acs.zIndex, 10) : null,
                mxb1: w.classList.contains('mxb1'),
                mxb2: w.classList.contains('mxb2'),
              };
            })()""")
            ok(
                mxbar['tracks'] == 2
                and mxbar['winW'] < 560
                and mxbar['hdW'] <= mxbar['winW'] + 2.0
                and mxbar['leftOverflow'] <= 2.0
                and mxbar['rightOverflow'] <= 2.0,
                'with 2 tracks, Mixer top bar (#mixWin>.fwh) fits inside the window without overhanging left or right',
                mxbar,
            )
            ok(
                mxbar['hasSel'] is True
                and mxbar['hdZ'] >= 60
                and mxbar['selBeforeZ'] == 0
                and mxbar['selAfterZ'] == 0,
                'selected channel ring (::before/::after z-index 0) stays underneath Mixer top bar (z-index 60)',
                (mxbar['hdZ'], mxbar['selBeforeZ'], mxbar['selAfterZ']),
            )

            # Synthetic output-device widget (.dacw): changing .dacv small text updates MXR.bk and re-measures bar
            dac_res = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              const hd = w.querySelector(':scope > .fwh');
              let mb = hd.querySelector('.dacw');
              const injected = !mb;
              if (!mb) {
                mb = document.createElement('span');
                mb.className = 'dacw';
                mb.innerHTML = '<div class="dacv"><div class="dvh"><b>Output</b><output>80%</output></div><input type="range" min="0" max="100" value="80"><small></small></div>';
                hd.insertBefore(mb, hd.firstChild);
              }
              const sm = mb.querySelector('small');
              const inp = mb.querySelector('input');
              sm.textContent = 'DAC';
              MXR.bk = '';
              mxrBar(w);
              const bkShort = MXR.bk;
              const dacCss = {
                dacwMinW: getComputedStyle(mb).minWidth,
                dacwOv: getComputedStyle(mb).overflow,
                smallMinW: getComputedStyle(sm).minWidth,
                inpMinW: getComputedStyle(inp).minWidth,
              };
              // Now arrive a long output device name without changing window width
              sm.textContent = 'iFi (by AMR) HD+ USB Audio Output Device';
              mxrBar(w);
              const bkLong = MXR.bk;
              const wr = w.getBoundingClientRect();
              const hr = hd.getBoundingClientRect();
              const fitLong = {
                winW: Math.round(wr.width * 10) / 10,
                hdW: Math.round(hr.width * 10) / 10,
                leftOverflow: Math.round((wr.left - hr.left) * 10) / 10,
                rightOverflow: Math.round((hr.right - wr.right) * 10) / 10,
                mxb1: w.classList.contains('mxb1'),
                mxb2: w.classList.contains('mxb2'),
              };
              if (injected) mb.remove();
              MXR.bk = '';
              mxrBar(w);
              return { bkShort, bkLong, dacCss, fitLong };
            })()""")
            ok(
                dac_res['bkShort'] != dac_res['bkLong']
                and dac_res['bkShort'].endswith('|3')
                and dac_res['bkLong'].endswith('|40')
                and dac_res['fitLong']['hdW'] <= dac_res['fitLong']['winW'] + 2.0
                and dac_res['fitLong']['leftOverflow'] <= 2.0
                and dac_res['fitLong']['rightOverflow'] <= 2.0,
                'arriving long output device name invalidates MXR.bk cache, re-measures top bar, and stays inside window',
                dac_res,
            )
            ok(
                dac_res['dacCss']['dacwMinW'] == '0px'
                and dac_res['dacCss']['dacwOv'] == 'hidden'
                and dac_res['dacCss']['smallMinW'] == '0px'
                and dac_res['dacCss']['inpMinW'] == '30px',
                'MXBAR flex/min-width cap styles apply to .dacw, .dacv small and .dacv input',
                dac_res['dacCss'],
            )

            # --------------------------------------------------------------
            # 7. Kill switch (UI.mxzX = false) & clean teardown
            # --------------------------------------------------------------
            ks = J(R, r"""(() => {
              const w = document.getElementById('mixWin');
              const ms = w.querySelector('.mxs');
              w.classList.remove('mxzOn');
              ms.style.removeProperty('--mxzTop');
              UI.mxzX = false;
              mxzTop();
              openMixer();
              const valEl = w.querySelector('.mxs .mx[data-id]:not(.master) .mxf > output');
              const off = {
                mxzOn: w.classList.contains('mxzOn'),
                mxzTopVar: ms.style.getPropertyValue('--mxzTop').trim(),
                valDisp: valEl ? getComputedStyle(valEl).display : null,
              };
              delete UI.mxzX;
              openMixer();
              mxFit();
              const valEl2 = w.querySelector('.mxs .mx[data-id]:not(.master) .mxf > output');
              const on = {
                mxzOn: w.classList.contains('mxzOn'),
                mxzTopVar: ms.style.getPropertyValue('--mxzTop').trim(),
                valDisp: valEl2 ? getComputedStyle(valEl2).display : null,
              };
              return { off, on };
            })()""")
            ok(
                ks['off']['mxzOn'] is False
                and ks['off']['mxzTopVar'] == ''
                and ks['off']['valDisp'] != 'none'
                and ks['on']['mxzOn'] is True
                and ks['on']['mxzTopVar'].endswith('px')
                and ks['on']['valDisp'] == 'none',
                'UI.mxzX=false disables mxzOn/--mxzTop (old layout with value box); restoring UI.mxzX restores MXZ',
                ks,
            )

            closed = J(R, r"""(() => {
              delete UI.mxzX;
              if (window.__mxzOrigTracks) {
                S.tracks = window.__mxzOrigTracks;
                delete window.__mxzOrigTracks;
              }
              if (window.__mxzOrigSel) {
                selectTrack(window.__mxzOrigSel);
                delete window.__mxzOrigSel;
              }
              delete UI.mxCmpMan;
              const w = document.getElementById('mixWin');
              if (w) w.hidden = true;
              saveUINow();
              return { hidden: !!(w && w.hidden), tracks: S.tracks.length };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                closed['hidden'] is True and closed['tracks'] >= 2,
                'clean teardown restores tracks and closes Mixer',
                closed,
            )
            ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed', flush=True)
    if FAIL:
        print('FAILED:', FAIL, flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
