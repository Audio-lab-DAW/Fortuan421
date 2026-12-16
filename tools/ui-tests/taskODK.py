#!/usr/bin/env python3
# for: task GEM-48
# target: task ODK (13 Dec 2026, v1.298-v1.316: outside grids, shelf above ruler, docked loops, folded strip & notches, looping envelopes, record into song, press modes & follow actions)
"""Task ODK (Loop dock, shelf above the ruler, grids outside the song):
   - Stage 1 (v1.298): surfaces, grids, geometry, menus & Settings:
     * ODK globals, window.ODK_HOOKS (all 17 keys) and core helpers exist; defaults are
       odkOn()=true, odkR()='fade', odkL()='ladder', ODK.bars=8, odkStart()=-36, odkLeft()=39,
       odkShH()=92.
     * clampV() allows scrolling left to -odkLeft(); UI.odkX=false disables ODK (odkLeft()=0,
       odkShH()=0, TY shrinks by 92px).
     * odkSet('R', ...) and odkSet('L', ...) accept all 6 right-hand and 8 left-hand styles,
       clear UI.odkR/UI.odkL on default ('fade'/'ladder'), reject invalid names, and change
       the drawn arrangement pixels (including Lightest / fxmin and Live mode Strong / lvm3).
     * odkVeil(g, xe) returns a CanvasGradient in 'fade' mode and solid 'rgba(0,0,0,.42)' for
       other styles or in Lightest / Live mode Strong.
     * Ruler loop button (ODK.btn) and right-click on empty dock space open odkMenuL; Grid menu
       (#bSnap) includes 'Outside the song' -> 'Grid after the song end: ...' -> odkMenuR2;
       Settings > Editing mounts card #odkC after #st17SnapC with synced #odkSelR and #odkSelL.
   - Stage 2 (v1.311): shelf above the ruler & parked cards:
     * odkShSet adjusts shelf height (60/92/140/0) and shifts TY/AY accordingly; right-clicking
       empty ledge opens the Shelf height menu.
     * odkTake(id, 'shelf', p) removes a song clip from t.clips, parks it on S.shelf (with undo),
       and records its rect in ODK.SR.
     * Clicking a parked MIDI card starts/stops odkPreview (ODK.pv); dragging inside the shelf
       moves the card; dragging down onto a matching track copies it into t.clips while keeping
       the card on the shelf; incompatible track kind (audio) is rejected; right-click menu
       removes the card from S.shelf.
   - Stage 3 (v1.311): docked loops, auto-fit ODK.bars, launch, hand-back & drags:
     * odkTake(id, 'dock', p) moves a song clip into S.ses ('Dock 1' scene, odkIsDock=true) and
       draws it in ODK.LR at odkStart(); docking a second clip stacks vertically under 'Dock 2'.
     * odkFit() expands ODK.bars (8 -> 16) for a 12-bar loop and shrinks back when removed.
     * Clicking a docked loop launches it (ftF8bState 'play'/'queued', FTL8B.st active, ODK.NR
       notch lit); clicking again toggles stop; clicking the lit notch hands the track back.
     * Dragging a docked loop into the song creates a baked copy in t.clips; dragging it onto
       the shelf parks a copy in S.shelf; both leave the docked loop intact.
   - Folded strip & hand-back notches (v1.314):
     * Scrolling past the song start (xs <= X0 + 1) replaces ODK.LR with left-edge rings (ODK.FR),
       a rail notch (ODK.NR) and the folded ruler record dot (ODK.rbtn when odkAny()=true, hidden
       when no loops are docked).
     * Clicking a folded ring toggles playback, right-clicking opens odkLoopMenu, clicking the
       lit notch hands the track back; odkBarsTxt formats whole, fractional and sub-bar lengths.
   - Stage 5 (v1.315): looping envelopes with their own length:
     * Adding an envelope via odkLoopMenu ('Filter cutoff') creates c.env.cut and draws a strip
       in ODK.ER under the loop.
     * Shorter envelope (1 bar under 4-bar loop) repeats 4 cycles via odkEnvWin / odkCopyOut;
       longer envelope (4 bars over 1-bar loop) advances across loop repeats via wrapped ftF8bBeh
       / odkBake; >8-bar envelope expands ODK.bars via odkFit; setting length = c.len clears
       c.envLoop[k] and rescales dot beats.
     * Strip mouse interactions: click empty space adds a dot, drag moves it clamped between
       neighbours, double-click removes it (keeping at least 1 dot), right-click opens odkEnvMenu
       (length, shape 'Sine', switch off c.envOff, remove).
   - Stages 6 & 7 (v1.316): press modes, follow actions & record into the song:
     * Press modes via odkLoopMenu: 're' (odkNote 'restarts'; click while playing restarts via
       odkStartRaw instead of stopping) and 'hold' (odkNote 'held'; pointerdown starts, pointerup
       stops, both in full dock and folded strip).
     * Follow actions via odkLoopMenu ('Next', '2 times'): c.fa={a:'next',n:2}, odkNote combines
       press mode + follow action, and launching from Stop sets z.nx via ftF8bFollow.
     * Record loops into the song: clicking ODK.rbtn toggles FTL8C.arm/ODK.recD; with S.loop=false
       recording a docked loop with a custom-length envelope writes baked clips into t.clips, then
       hands tracks back and disarms after ftF8cEnd's timer.
   - Clean state restoration & zero console/page errors.
   python3 tools/ui-tests/taskODK.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function odkGrid(' not in SRC or 'window.ODK_HOOKS=' not in SRC:
    print('task ODK is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('odki')) {
    sessionStorage.setItem('odki', '1');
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


def redraw(pg, R):
    R("(()=>{try{PADH.f=-1}catch(e){}dirty=true;drawArr()})()")
    pg.evaluate(WAIT_FRAME)


def pt_client(R, x, y):
    return J(R, f"(()=>{{const r=arr.getBoundingClientRect(),z=ZOOM;return{{x:r.left+({x})*z,y:r.top+({y})*z}}}})()")


def menu_info(R):
    return J(R, r"""(() => ({
      hidden: ctxm.hidden,
      heads: [...ctxm.querySelectorAll('.mh')].map(el => el.textContent.trim()),
      items: [...ctxm.querySelectorAll('button[data-i]')].map(b => ({
        i: b.dataset.i,
        label: (b.querySelector('.mlab') ? b.querySelector('.mlab').textContent : b.textContent).trim(),
        checked: b.getAttribute('aria-checked'),
        dis: b.disabled
      })),
      chips: [...ctxm.querySelectorAll('button[data-ci]')].map(b => ({
        ci: b.dataset.ci,
        label: b.textContent.trim(),
        on: b.classList.contains('on'),
        dis: b.disabled
      }))
    }))()""")


def click_menu_item(pg, R, text_part):
    res = J(R, f"""(() => {{
      if (ctxm.hidden) return {{ found: false }};
      const want = {json.dumps(text_part)};
      const b = [...ctxm.querySelectorAll('button[data-i]')].find(el => el.textContent.includes(want));
      if (!b) return {{ found: false }};
      b.click();
      return {{ found: true, hiddenAfter: ctxm.hidden }};
    }})()""")
    pg.evaluate(WAIT_FRAME)
    return res


def click_menu_chip(pg, R, exact_label):
    res = J(R, f"""(() => {{
      if (ctxm.hidden) return {{ found: false }};
      const want = {json.dumps(exact_label)};
      const b = [...ctxm.querySelectorAll('button[data-ci]')].find(el => el.textContent.trim() === want);
      if (!b) return {{ found: false }};
      b.click();
      return {{ found: true, hiddenAfter: ctxm.hidden }};
    }})()""")
    pg.evaluate(WAIT_FRAME)
    return res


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


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)
        R("UI.lvbDock=false")  # task LVB: with both toggles on the dock shows the Live page now; this tests the loop dock behind the switch

        BASE = J(R, r"""({
          odkX: UI.odkX ?? null,
          odkR: UI.odkR ?? null,
          odkL: UI.odkL ?? null,
          odkSh: UI.odkSh ?? null,
          scale: UI.scale ?? 100,
          tracksRight: !!UI.tracksRight,
          follow: !!UI.follow,
          fxmin: document.body.classList.contains('fxmin'),
          lvm3: document.body.classList.contains('lvm3')
        })""")

        # Build a clean 2-track song (1 instrument track + 1 audio track)
        pg.evaluate(
            'r => AudioLab.build(r)',
            {
                'bpm': 120,
                'tracks': [
                    {
                        'name': 'Lead',
                        'kind': 'inst',
                        'preset': 'acid',
                        'clips': [
                            {'name': 'Riff A', 'start': 0, 'len': 8, 'notes': [{'p': 60, 's': 0, 'l': 1, 'v': 100}, {'p': 64, 's': 2, 'l': 1, 'v': 95}, {'p': 67, 's': 4, 'l': 1, 'v': 90}]},
                            {'name': 'Riff B', 'start': 8, 'len': 16, 'notes': [{'p': 62, 's': 0, 'l': 2, 'v': 100}, {'p': 65, 's': 8, 'l': 2, 'v': 100}]},
                            {'name': 'Riff C', 'start': 24, 'len': 4, 'notes': [{'p': 72, 's': 0, 'l': 1, 'v': 100}]},
                        ],
                    },
                    {
                        'name': 'Vox',
                        'kind': 'audio',
                        'clips': [],
                    },
                ],
            },
        )
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
          stop();
          closeMenu();
          UI.follow = false;
          if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
          if ((UI.scale ?? 100) !== 100) { UI.scale = 100; applyScale(); }
          delete UI.odkX; delete UI.odkR; delete UI.odkL; delete UI.odkSh;
          document.body.classList.remove('fxmin', 'lvm3');
          S.loop = false;
          S.shelf = [];
          delete S.ses;
          FTL8B.st.clear();
          if (FTL8C.arm) ftF8cArm(false);
          FTL8C.rec = null;
          ODK.recD = false;
          ODK.tipS = 1; ODK.tipD = 1;
          FTL8B.hint = true;
          V.y = 0; V.ppb = 24; V.x = -39; pos = 0;
          renderHeaders();
          layoutRows();
        })()""")
        redraw(pg, R)

        # ------------------------------------------------------------------
        # 1. Stage 1: presence, defaults, geometry, style switching & pixels
        # ------------------------------------------------------------------
        pres = J(R, r"""(() => {
          const hk = window.ODK_HOOKS || {};
          const wantKeys = ['rec','pressMode','envAdd','envLen','envWin','start','bar','set','styles','menu','shelf','shelfH','setShelfH','dock','loops','toggle','preview'];
          const fns = ['odkOn','odkR','odkL','odkBar','odkStart','odkLeft','odkLite','odkSet','odkVeil','odkGrid','odkRuler','odkMenuL','odkMenuR','odkMenuR2','odkShH','odkShSet','odkShW','odkStrip','odkOver','odkLoops','odkEK','odkEL','odkEnvWin','odkBake','odkEnvAdd','odkEnvDel','odkEnvLen','odkIsDock','odkPm','odkNote','odkSweep','odkToggle','odkBackT','odkTake','odkDrop','odkRec'];
          return {
            hasObj: typeof ODK === 'object' && ODK !== null,
            hkOk: wantKeys.every(k => typeof hk[k] === 'function'),
            fnsOk: fns.every(fn => typeof eval(fn) === 'function'),
            on: odkOn(),
            R: odkR(),
            L: odkL(),
            bar: odkBar(),
            bars: ODK.bars,
            start: odkStart(),
            left: odkLeft(),
            shH: odkShH(),
            vx: V.x,
            TY,
            AY,
            X0,
            btn: ODK.btn,
            rbtn: ODK.rbtn,
            rCount: ODK.R.length,
            lCount: ODK.L.length
          };
        })()""")
        ok(pres['hasObj'] and pres['hkOk'] and pres['fnsOk'], 'ODK globals, ODK_HOOKS (17 functions) and core helpers exist', pres)
        ok(
            pres['on'] is True and pres['R'] == 'fade' and pres['L'] == 'ladder'
            and pres['bar'] == 4 and pres['bars'] == 8 and pres['start'] == -36
            and pres['left'] == 39 and pres['shH'] == 0 and pres['rCount'] == 6 and pres['lCount'] == 8,
            'Stage 1 defaults: fade / ladder / 8 bars / start=-36 / left=39 / ruler at the top (v1.317: shelf height 0)',
            pres,
        )
        ok(
            abs(pres['vx'] - (-39)) < 1e-6 and pres['btn'] is not None and pres['rbtn'] is not None
            and pres['btn']['x'] > pres['X0'] and pres['rbtn']['x'] > pres['X0'],
            'clampV() allows scrolling to -39 and odkRuler places ODK.btn and ODK.rbtn right of X0',
            {'vx': pres['vx'], 'X0': pres['X0'], 'btn': pres['btn'], 'rbtn': pres['rbtn']},
        )

        # UI.odkX = false restores old look (left=0, shelf=0, TY shrinks by 92)
        ty_on = pres['TY']
        off_st = J(R, r"""(() => {
          UI.odkX = false;
          try { PADH.f = -1; } catch(e) {}
          dirty = true; drawArr();
          const out = { on: odkOn(), left: odkLeft(), shH: odkShH(), TY, btn: ODK.btn, rbtn: ODK.rbtn };
          delete UI.odkX;
          try { PADH.f = -1; } catch(e) {}
          V.x = -39; dirty = true; drawArr();
          out.tyBack = TY;
          return out;
        })()""")
        ok(
            (not off_st['on']) and off_st['left'] == 0 and off_st['shH'] == 0
            and abs(ty_on - off_st['TY']) <= 1 and off_st['btn'] is None
            and abs(off_st['tyBack'] - ty_on) <= 1,
            'UI.odkX=false disables the dock (TY unchanged since v1.317) and restoring UI.odkX brings it back',
            off_st,
        )

        # odkSet validation, odkVeil & odkLite
        st_chk = J(R, r"""(() => {
          const g = arr.getContext('2d');
          const rBad = odkSet('R', 'bogus'), lBad = odkSet('L', 'bogus');
          const allR = ODK.R.every(([k]) => odkSet('R', k) && odkR() === k);
          const allL = ODK.L.every(([k]) => odkSet('L', k) && odkL() === k);
          odkSet('R', 'fade'); odkSet('L', 'ladder');
          const defUndef = UI.odkR === undefined && UI.odkL === undefined;
          const veilFade = typeof odkVeil(g, 500) === 'object';
          odkSet('R', 'hatch');
          const veilHatch = odkVeil(g, 500) === 'rgba(0,0,0,.42)';
          odkSet('R', 'fade');
          document.body.classList.add('fxmin');
          const liteFx = odkLite() && odkVeil(g, 500) === 'rgba(0,0,0,.42)';
          document.body.classList.remove('fxmin');
          document.body.classList.add('lvm3');
          const liteLv = odkLite() && odkVeil(g, 500) === 'rgba(0,0,0,.42)';
          document.body.classList.remove('lvm3');
          return { rBad, lBad, allR, allL, defUndef, veilFade, veilHatch, liteFx, liteLv, liteOff: !odkLite() };
        })()""")
        ok(
            (not st_chk['rBad']) and (not st_chk['lBad']) and st_chk['allR'] and st_chk['allL'] and st_chk['defUndef'],
            'odkSet validates all 6 right-hand and 8 left-hand styles and clears UI keys on default',
            st_chk,
        )
        ok(
            st_chk['veilFade'] and st_chk['veilHatch'] and st_chk['liteFx'] and st_chk['liteLv'] and st_chk['liteOff'],
            'odkVeil uses gradient in fade mode and solid veil for non-fade, fxmin (Lightest) and lvm3 (Live Strong)',
            st_chk,
        )

        # Pixel check: dock styles (ladder vs none) and right styles (hatch vs none) change rendered canvas
        px_grid = J(R, r"""(() => {
          const snap = (x0, y0, w0, h0) => {
            const g = arr.getContext('2d'), d = DPX;
            const d0 = g.getImageData(Math.round(x0 * d), Math.round(y0 * d), Math.round(w0 * d), Math.round(h0 * d)).data;
            let sum = 0;
            for (let i = 0; i < d0.length; i += 4) sum += d0[i] + d0[i + 1] + d0[i + 2];
            return { n: d0.length / 4, data: d0, sum };
          };
          const diffPx = (a, b) => {
            let c = 0;
            for (let i = 0; i < a.data.length; i += 4) {
              if (Math.abs(a.data[i] - b.data[i]) + Math.abs(a.data[i+1] - b.data[i+1]) + Math.abs(a.data[i+2] - b.data[i+2]) > 4) c++;
            }
            return c;
          };
          V.ppb = 24; V.x = -39;
          odkSet('L', 'ladder'); dirty = true; drawArr();
          const rxL = Math.max(X0 + 8, X0 + (odkStart() - V.x) * V.ppb + 4);
          const aL = snap(rxL, AY + 4, 220, 48);
          odkSet('L', 'none'); dirty = true; drawArr();
          const bL = snap(rxL, AY + 4, 220, 48);
          odkSet('L', 'weave'); dirty = true; drawArr();
          const cL = snap(rxL, AY + 4, 220, 48);
          odkSet('L', 'ladder');

          // Right side past song end
          const eb = Math.max(songEnd(), loopEnd());
          V.x = eb - 12; dirty = true; drawArr();
          const xe = X0 + (eb - V.x) * V.ppb;
          odkSet('R', 'hatch'); dirty = true; drawArr();
          const aR = snap(xe + 12, AY + 4, 180, 48);
          odkSet('R', 'none'); dirty = true; drawArr();
          const bR = snap(xe + 12, AY + 4, 180, 48);
          odkSet('R', 'fade'); V.x = -39; dirty = true; drawArr();
          return {
            diffLadderNone: diffPx(aL, bL),
            diffWeaveNone: diffPx(cL, bL),
            diffHatchNoneR: diffPx(aR, bR)
          };
        })()""")
        ok(
            px_grid['diffLadderNone'] > 200 and px_grid['diffWeaveNone'] > 200 and px_grid['diffHatchNoneR'] > 100,
            'outside grid styles visibly paint distinct pixels on dock (ladder/weave vs none) and right side (hatch vs none)',
            px_grid,
        )

        # ------------------------------------------------------------------
        # 2. Menus & Settings integration
        # ------------------------------------------------------------------
        redraw(pg, R)
        btn_box = J(R, "ODK.btn")
        btn_pt = pt_client(R, btn_box['x'] + btn_box['w'] / 2, btn_box['y'] + btn_box['h'] / 2)
        pg.mouse.click(btn_pt['x'], btn_pt['y'])
        pg.evaluate(WAIT_FRAME)
        mL = menu_info(R)
        ok(
            (not mL['hidden']) and 'Loop dock' in mL['heads'] and 'Loop dock grid' in mL['heads']
            and any('Record the loops into the song' in x['label'] for x in mL['items'])
                        and any('Beat dots on each row' in x['label'] for x in mL['items']),
            'clicking ruler loop button (ODK.btn) opens odkMenuL with dock actions and all dock grid styles',
            {'heads': mL['heads'], 'count': len(mL['items'])},
        )
        res_beat = click_menu_item(pg, R, 'Beat dots on each row')
        ok(res_beat['found'] and J(R, "odkL()") == 'beat', 'choosing Beat dots from odkMenuL updates odkL() to "beat"')

        # Right-click empty dock space opens odkMenuL too
        empty_dock = J(R, "(()=>{const xs=X0+(0-V.x)*V.ppb,xL=X0+(odkStart()-V.x)*V.ppb;return{x:(xL+xs)/2,y:AY+TRY[0]+20}})()")
        ed_pt = pt_client(R, empty_dock['x'], empty_dock['y'])
        pg.mouse.click(ed_pt['x'], ed_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        mL2 = menu_info(R)
        ok(
            (not mL2['hidden']) and 'Loop dock' in mL2['heads'],
            'right-clicking empty dock space opens odkMenuL',
            mL2['heads'],
        )
        click_menu_item(pg, R, 'Length ladder with dotted bar lines')
        ok(J(R, "odkL()") == 'ladder', 'restoring Length ladder from empty-dock context menu sets odkL()="ladder"')

        # Grid menu (#bSnap) -> Outside the song -> Grid after the song end submenu
        pg.locator('#bSnap').click()
        pg.evaluate(WAIT_FRAME)
        mSnap = menu_info(R)
        ok(
            (not mSnap['hidden']) and 'Outside the song' in mSnap['heads']
            and any('Grid after the song end: Fade out' in x['label'] for x in mSnap['items']),
            'Grid menu (#bSnap) lists "Outside the song" and "Grid after the song end: Fade out…"',
            mSnap['heads'],
        )
        click_menu_item(pg, R, 'Grid after the song end:')
        pg.wait_for_timeout(60)
        mR2 = menu_info(R)
        ok(
            (not mR2['hidden']) and 'Grid after the song end' in mR2['heads'] and len(mR2['items']) == 6,
            'clicking Grid after the song end opens odkMenuR2 with all 6 right-hand styles',
            {'heads': mR2['heads'], 'count': len(mR2['items'])},
        )
        click_menu_item(pg, R, 'Fine hatch')
        ok(J(R, "odkR()") == 'hatch', 'selecting Fine hatch from odkMenuR2 sets odkR()="hatch"')

        # Settings > Editing card #odkC after #st17SnapC
        R("openSettings('editing')")
        pg.evaluate(WAIT_FRAME)
        set_chk = J(R, r"""(() => {
          const snap = document.getElementById('st17SnapC');
          const card = document.getElementById('odkC');
          const selR = document.getElementById('odkSelR');
          const selL = document.getElementById('odkSelL');
          return {
            hasCard: !!card,
            afterSnap: !!(snap && snap.nextElementSibling === card),
            valR: selR ? selR.value : null,
            valL: selL ? selL.value : null,
            optR: selR ? selR.options.length : 0,
            optL: selL ? selL.options.length : 0
          };
        })()""")
        ok(
            set_chk['hasCard'] and set_chk['afterSnap'] and set_chk['valR'] == 'hatch' and set_chk['valL'] == 'ladder'
            and set_chk['optR'] == 6 and set_chk['optL'] == 8,
            'Settings > Editing shows #odkC right after #st17SnapC with synced #odkSelR/#odkSelL',
            set_chk,
        )
        R(r"""(() => {
          const r = document.getElementById('odkSelR'), l = document.getElementById('odkSelL');
          r.value = 'fade'; r.dispatchEvent(new Event('change', { bubbles: true }));
          l.value = 'weave'; l.dispatchEvent(new Event('change', { bubbles: true }));
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(
            J(R, "odkR()") == 'fade' and J(R, "odkL()") == 'weave',
            'changing #odkSelR and #odkSelL in Settings updates odkR() and odkL()',
        )
        R("(()=>{odkSet('L','ladder');document.getElementById('set').hidden=true})()")
        redraw(pg, R)

        # ------------------------------------------------------------------
        # 3. Stage 2: the clip dock (v1.317: above the first track, left of the song start) & parked clips
        # ------------------------------------------------------------------
        sh_geom = J(R, r"""(() => {
          const ty0 = TY;
          V.y = odkTopLim(); clampV(); dirty = true; drawArr();
          return { ty0, ty1: TY, vy: V.y, shH: odkShH(), inShelf: odkInShelf({x: X0 + 60, y: AY + 20}), notInSong: !odkInShelf({x: X0 + (2 - V.x) * V.ppb, y: AY + 20}) };
        })()""")
        ok(
            sh_geom['ty0'] == sh_geom['ty1'] and sh_geom['shH'] == 0 and sh_geom['vy'] < -40
            and sh_geom['inShelf'] and sh_geom['notInSong'],
            'clip dock: ruler stays at the top, the space above the first track left of the song start is the clip dock',
            sh_geom,
        )

        # Right-click the empty clip dock -> the loop dock menu
        sh_empty = J(R, "({x: X0 + 60, y: AY + 20})")
        sh_pt = pt_client(R, sh_empty['x'], sh_empty['y'])
        pg.mouse.click(sh_pt['x'], sh_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        mSh = menu_info(R)
        ok(
            (not mSh['hidden']) and 'Loop dock' in mSh['heads'],
            'right-clicking the empty clip dock opens the loop dock menu',
            mSh,
        )
        pg.keyboard.press('Escape')
        R("(()=>{try{closeMenu()}catch(e){}})()")
        redraw(pg, R)

        # Park Riff C onto the shelf via odkTake, check undo & re-park
        park_res = J(R, r"""(() => {
          const t = S.tracks[0];
          const c = t.clips.find(x => x.name === 'Riff C');
          const nBefore = t.clips.length;
          odkTake(c.id, 'shelf', { x: X0 + 120, y: AY - V.y - 60 });
          dirty = true; drawArr();
          const afterTake = { clips: t.clips.length, shelf: (S.shelf || []).length, sr: ODK.SR.length, name: S.shelf[0] && S.shelf[0].c.name };
          undo();
          dirty = true; drawArr();
          const afterUndo = { clips: S.tracks[0].clips.length, shelf: (S.shelf || []).length };
          const c2 = S.tracks[0].clips.find(x => x.name === 'Riff C');
          odkTake(c2.id, 'shelf', { x: X0 + 120, y: AY - V.y - 60 });
          dirty = true; drawArr();
          return { nBefore, afterTake, afterUndo, finalSR: ODK.SR[0] ? { x: ODK.SR[0].x, y: ODK.SR[0].y, w: ODK.SR[0].w, h: ODK.SR[0].h } : null };
        })()""")
        ok(
            park_res['afterTake']['clips'] == park_res['nBefore'] - 1
            and park_res['afterTake']['shelf'] == 1 and park_res['afterTake']['sr'] == 1
            and park_res['afterTake']['name'] == 'Riff C'
            and park_res['afterUndo']['clips'] == park_res['nBefore'] and park_res['afterUndo']['shelf'] == 0
            and park_res['finalSR'] is not None,
            'odkTake("shelf") removes song clip, parks card on S.shelf (ODK.SR) and supports undo()',
            park_res,
        )

        # Click parked card -> preview on, click again -> preview off
        sr0 = park_res['finalSR']
        c_pt = pt_client(R, sr0['x'] + sr0['w'] / 2, sr0['y'] + sr0['h'] / 2)
        pg.mouse.click(c_pt['x'], c_pt['y'])
        pg.evaluate(WAIT_FRAME)
        pv1 = J(R, "!!(ODK.pv && ODK.pv.it === S.shelf[0])")
        pg.mouse.click(c_pt['x'], c_pt['y'])
        pg.evaluate(WAIT_FRAME)
        pv2 = J(R, "ODK.pv === null")
        ok(pv1 and pv2, 'clicking a parked MIDI card toggles odkPreview on and off', {'pv1': pv1, 'pv2': pv2})

        # Drag parked card horizontally inside shelf -> moves x without deleting card
        x_before = J(R, "S.shelf[0].b * V.ppb + S.shelf[0].yo")
        pg.mouse.move(c_pt['x'], c_pt['y'])
        pg.mouse.down()
        pg.mouse.move(c_pt['x'] - 70, c_pt['y'] - 20, steps=6)
        pg.mouse.up()
        redraw(pg, R)
        x_after = J(R, "S.shelf[0].b * V.ppb + S.shelf[0].yo")
        ok(
            J(R, "S.shelf.length") == 1 and abs(x_after - x_before) >= 30,
            'dragging a parked clip inside the clip dock moves it freely (b, yo) without removing it',
            {'x_before': x_before, 'x_after': x_after},
        )

        # Drag parked card down onto instrument track in the song -> drops a copy while keeping card on shelf
        sr1 = J(R, "({x:ODK.SR[0].x,y:ODK.SR[0].y,w:ODK.SR[0].w,h:ODK.SR[0].h})")
        src_pt = pt_client(R, sr1['x'] + sr1['w'] / 2, sr1['y'] + sr1['h'] / 2)
        dst_song = J(R, "({x: X0 + (4 - V.x) * V.ppb, y: AY + TRY[0] - V.y + 20})")
        dst_pt = pt_client(R, dst_song['x'], dst_song['y'])
        clips_pre = J(R, "S.tracks[0].clips.length")
        pg.mouse.move(src_pt['x'], src_pt['y'])
        pg.mouse.down()
        pg.mouse.move(dst_pt['x'], dst_pt['y'], steps=8)
        pg.mouse.up()
        redraw(pg, R)
        drop_res = J(R, "({clips: S.tracks[0].clips.length, last: S.tracks[0].clips.at(-1)?.name, shelf: S.shelf.length})")
        ok(
            drop_res['clips'] == clips_pre + 1 and drop_res['last'] == 'Riff C' and drop_res['shelf'] == 1,
            'dragging a parked card onto an instrument track copies it into t.clips and keeps the card parked',
            drop_res,
        )

        # Incompatible track check: MIDI card target over audio track -> ok === false
        bad_tgt = J(R, "(()=>{const p={x:X0+(4-V.x)*V.ppb,y:AY+TRY[1]-V.y+20};const T=odkTarget(p,S.shelf[0].c);return{ok:T&&T.ok,kind:T&&T.t.kind}})()")
        ok(bad_tgt['kind'] == 'audio' and bad_tgt['ok'] is False, 'odkTarget rejects dropping a MIDI card onto an audio track', bad_tgt)

        # Right-click parked card -> card menu -> Remove from the clip dock
        pg.mouse.click(src_pt['x'], src_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        mCard = menu_info(R)
        ok(
            (not mCard['hidden']) and 'Riff C' in mCard['heads']
            and any('Listen' in x['label'] for x in mCard['items'])
            and any('Remove from the clip dock' in x['label'] for x in mCard['items']),
            'right-clicking a parked card opens its menu (Listen / Remove from the clip dock)',
            mCard,
        )
        click_menu_item(pg, R, 'Remove from the clip dock')
        redraw(pg, R)
        ok(J(R, "S.shelf.length === 0 && ODK.SR.length === 0"), 'Remove from the clip dock empties S.shelf and ODK.SR')
        R("(()=>{V.y=0;clampV();dirty=true;drawArr()})()")

        # ------------------------------------------------------------------
        # 4. Stage 3: docked loops, auto-fit ODK.bars, launch, hand-back & drags
        # ------------------------------------------------------------------
        dock_res = J(R, r"""(() => {
          const t = S.tracks[0];
          const a = t.clips.find(x => x.name === 'Riff A');
          const b = t.clips.find(x => x.name === 'Riff B');
          odkTake(a.id, 'dock', { x: X0 + 100, y: AY + TRY[0] + 15 });
          odkTake(b.id, 'dock', { x: X0 + 100, y: AY + TRY[0] + 15 });
          dirty = true; drawArr();
          const L = odkSlots(t);
          const xStart = X0 + (odkStart() - V.x) * V.ppb;
          return {
            nLoops: L.length,
            names: L.map(([, c]) => c.name),
            scNames: S.ses.sc.map(x => x.n),
            isDock: L.every(([sc]) => odkIsDock(sc)),
            lrCount: ODK.LR.length,
            lr: ODK.LR.map(r => ({ x: r.x, y: r.y, w: r.w, h: r.h, name: r.c.name })),
            xStart,
            w0Exp: 8 * V.ppb,
            w1Exp: 16 * V.ppb,
            nrCount: ODK.NR.length,
            nrLit: ODK.NR[0] ? ODK.NR[0].lit : null
          };
        })()""")
        ok(
            dock_res['nLoops'] == 2 and dock_res['names'] == ['Riff A', 'Riff B']
            and dock_res['isDock'] and dock_res['lrCount'] == 2
            and abs(dock_res['lr'][0]['x'] - dock_res['xStart']) < 1
            and abs(dock_res['lr'][0]['w'] - dock_res['w0Exp']) < 1
            and abs(dock_res['lr'][1]['w'] - dock_res['w1Exp']) < 1
            and dock_res['lr'][1]['y'] > dock_res['lr'][0]['y']
            and dock_res['nrCount'] == 1 and dock_res['nrLit'] is False,
            'docked loops live in Dock 1/Dock 2, stack vertically at odkStart() at real length, and draw unlit rail notch',
            dock_res,
        )

        # Auto-fit ODK.bars for a 12-bar (48-beat) loop -> grows 8 -> 16, shrinks back to 8 on removal
        fit_res = J(R, r"""(() => {
          const t = S.tracks[0];
          const big = { id: rid(), name: 'Long12', start: 0, len: 48, notes: [{ p: 60, s: 0, l: 4, v: 90 }] };
          odkDock(t, big);
          odkFit();
          const barsBig = ODK.bars, startBig = odkStart();
          const scBig = odkSlots(t).find(([, c]) => c.name === 'Long12')[0];
          ftF8Put(t.id, scBig, null);
          S.ses.sc = S.ses.sc.filter(x => x.id !== scBig);
          odkFit();
          return { barsBig, startBig, barsBack: ODK.bars, startBack: odkStart() };
        })()""")
        ok(
            fit_res['barsBig'] == 16 and fit_res['startBig'] == -68
            and fit_res['barsBack'] == 8 and fit_res['startBack'] == -36,
            'odkFit() expands ODK.bars 8 -> 16 for a 12-bar loop and shrinks back to 8 when removed',
            fit_res,
        )
        redraw(pg, R)

        # Click docked loop 0 -> launches, notch lights up; click again -> toggles stop; click notch -> hands track back
        lr0 = J(R, "({x:ODK.LR[0].x,y:ODK.LR[0].y,w:ODK.LR[0].w,h:ODK.LR[0].h,sc:ODK.LR[0].sc})")
        l0_pt = pt_client(R, lr0['x'] + lr0['w'] / 2, lr0['y'] + lr0['h'] / 2)
        pg.mouse.click(l0_pt['x'], l0_pt['y'])
        pg.evaluate(WAIT_FRAME)
        redraw(pg, R)
        launch1 = J(R, r"""(() => {
          const t = S.tracks[0], sc = ODK.LR[0].sc;
          return {
            playOn: play.on,
            st: ftF8bState(t.id, sc),
            hasSt: FTL8B.st.has(String(t.id)),
            nrLit: ODK.NR[0] ? ODK.NR[0].lit : null,
            nr: ODK.NR[0] ? { x: ODK.NR[0].x, y: ODK.NR[0].y, w: ODK.NR[0].w, h: ODK.NR[0].h } : null
          };
        })()""")
        ok(
            launch1['playOn'] and launch1['st'] in ('play', 'queued') and launch1['hasSt'] and launch1['nrLit'] is True,
            'clicking a docked loop launches it and lights the rail hand-back notch (ODK.NR)',
            launch1,
        )

        # Click playing docked loop again -> default press mode toggles stop
        pg.mouse.click(l0_pt['x'], l0_pt['y'])
        pg.evaluate(WAIT_FRAME)
        tog_stop = J(R, r"""(() => {
          const z = FTL8B.st.get(String(S.tracks[0].id));
          return { curK: z && z.cur && z.cur.k, nxK: z && z.nx && z.nx.k, st: ftF8bState(S.tracks[0].id, ODK.LR[0].sc) };
        })()""")
        ok(
            tog_stop['curK'] == 'stop' or tog_stop['nxK'] == 'stop' or tog_stop['st'] in ('stopping', ''),
            'second click on a docked loop (default toggle mode) stops it',
            tog_stop,
        )

        # Stop transport, then click lit notch to hand track back cleanly
        R("stop()")
        pg.wait_for_timeout(160)
        redraw(pg, R)
        nr_box = J(R, "ODK.NR[0] ? {x:ODK.NR[0].x,y:ODK.NR[0].y,w:ODK.NR[0].w,h:ODK.NR[0].h,lit:ODK.NR[0].lit} : null")
        if nr_box and nr_box['lit']:
            nr_pt = pt_client(R, nr_box['x'] + nr_box['w'] / 2, nr_box['y'] + nr_box['h'] / 2)
            pg.mouse.click(nr_pt['x'], nr_pt['y'])
            redraw(pg, R)
        back_chk = J(R, "({hasSt: FTL8B.st.has(String(S.tracks[0].id)), nrLit: ODK.NR[0] && ODK.NR[0].lit})")
        ok((not back_chk['hasSt']) and (not back_chk['nrLit']), 'clicking the lit hand-back notch returns the track to the song', back_chk)

        # Drag a docked loop into the song (copy) and onto the shelf (park copy)
        lr0 = J(R, "({x:ODK.LR[0].x,y:ODK.LR[0].y,w:ODK.LR[0].w,h:ODK.LR[0].h})")
        l0_pt = pt_client(R, lr0['x'] + lr0['w'] / 2, lr0['y'] + lr0['h'] / 2)
        song_dst = pt_client(R, J(R, "X0 + (6 - V.x) * V.ppb"), J(R, "AY + TRY[0] + 20"))
        clips_pre = J(R, "S.tracks[0].clips.length")
        pg.mouse.move(l0_pt['x'], l0_pt['y'])
        pg.mouse.down()
        pg.mouse.move(song_dst['x'], song_dst['y'], steps=8)
        pg.mouse.up()
        redraw(pg, R)
        drag_song = J(R, "({clips: S.tracks[0].clips.length, last: S.tracks[0].clips.at(-1)?.name, loops: odkSlots(S.tracks[0]).length})")
        ok(
            drag_song['clips'] == clips_pre + 1 and drag_song['last'] == 'Riff A' and drag_song['loops'] == 2,
            'dragging a docked loop into the song drops a copy in t.clips and keeps the loop docked',
            drag_song,
        )

        shelf_dst = pt_client(R, J(R, "X0 + 180"), J(R, "TY - odkShH() / 2"))
        pg.mouse.move(l0_pt['x'], l0_pt['y'])
        pg.mouse.down()
        pg.mouse.move(shelf_dst['x'], shelf_dst['y'], steps=8)
        pg.mouse.up()
        redraw(pg, R)
        drag_sh = J(R, "({shelf: S.shelf.length, name: S.shelf.at(-1)?.c?.name, loops: odkSlots(S.tracks[0]).length})")
        ok(
            drag_sh['shelf'] == 1 and drag_sh['name'] == 'Riff A' and drag_sh['loops'] == 2,
            'dragging a docked loop onto the shelf parks a copy while keeping the loop docked',
            drag_sh,
        )
        R("S.shelf = []")
        redraw(pg, R)

        # ------------------------------------------------------------------
        # 5. Folded strip & hand-back notches (v1.314)
        # ------------------------------------------------------------------
        R("(()=>{V.x=8;V.ppb=24})()")
        redraw(pg, R)
        # v1.318: the strip is off by default (Ilja: no rings that follow the scroll); UI.odkStrip=true keeps the old one for these checks
        gone = J(R, "({fr: ODK.FR.length, rbtn: ODK.rbtn})")
        ok(gone['fr'] == 0 and gone['rbtn'] is None, 'v1.318: no folded ring strip or folded record dot by default', gone)
        R("UI.odkStrip=true")
        redraw(pg, R)
        fold = J(R, r"""(() => ({
          xs: X0 + (0 - V.x) * V.ppb,
          X0,
          lr: ODK.LR.length,
          fr: ODK.FR.map(r => ({ cx: r.cx, cy: r.cy, r: r.r, name: r.c.name })),
          nr: ODK.NR.map(r => ({ x: r.x, lit: r.lit })),
          rbtn: ODK.rbtn,
          barsTxt: [odkBarsTxt({len:4}), odkBarsTxt({len:16}), odkBarsTxt({len:2}), odkBarsTxt({len:6})]
        }))()""")
        ok(
            fold['xs'] <= fold['X0'] + 1 and fold['lr'] == 0 and len(fold['fr']) == 2
            and len(fold['nr']) == 1 and fold['rbtn'] is not None
            and fold['barsTxt'] == ['1', '4', '·', '1.5'],
            'folded strip replaces ODK.LR with left-edge rings (ODK.FR), notch (ODK.NR), folded rbtn and odkBarsTxt',
            fold,
        )

        # Click folded ring -> launches loop & lights folded notch; right-click ring -> odkLoopMenu
        fr0 = fold['fr'][0]
        fr0_pt = pt_client(R, fr0['cx'], fr0['cy'])
        pg.mouse.click(fr0_pt['x'], fr0_pt['y'])
        pg.evaluate(WAIT_FRAME)
        redraw(pg, R)
        fold_on = J(R, "({playOn: play.on, hasSt: FTL8B.st.has(String(S.tracks[0].id)), nrLit: ODK.NR[0] && ODK.NR[0].lit})")
        ok(fold_on['playOn'] and fold_on['hasSt'] and fold_on['nrLit'], 'clicking a folded ring launches its loop and lights the rail notch', fold_on)

        pg.mouse.click(fr0_pt['x'], fr0_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        mFold = menu_info(R)
        ok(
            (not mFold['hidden']) and 'Riff A' in mFold['heads']
            and 'A click on it' in mFold['heads'] and 'After it has played' in mFold['heads']
            and 'Looping envelopes' in mFold['heads'],
            'right-clicking a folded ring opens odkLoopMenu (press modes, follow actions, looping envelopes)',
            mFold['heads'],
        )
        R("(()=>{closeMenu();stop()})()")
        pg.wait_for_timeout(160)
        R("odkBackT(S.tracks[0])")
        redraw(pg, R)

        # Folded rbtn is omitted when no loops are docked
        no_loops_rbtn = J(R, r"""(() => {
          const saved = S.ses;
          delete S.ses;
          dirty = true; drawArr();
          const rNo = ODK.rbtn;
          S.ses = saved;
          dirty = true; drawArr();
          return { rNo, rYes: !!ODK.rbtn };
        })()""")
        ok(no_loops_rbtn['rNo'] is None and no_loops_rbtn['rYes'], 'folded ruler record dot hides when no loops are docked', no_loops_rbtn)

        # ------------------------------------------------------------------
        # 6. Stage 5: looping envelopes with their own length (v1.315)
        # ------------------------------------------------------------------
        R("(()=>{V.x=-39;V.ppb=24})()")
        redraw(pg, R)

        # Open odkLoopMenu on Riff B (16-beat / 4-bar loop) and add Filter cutoff envelope via chip
        lr1 = J(R, "({x:ODK.LR[1].x,y:ODK.LR[1].y,w:ODK.LR[1].w,h:ODK.LR[1].h})")
        l1_pt = pt_client(R, lr1['x'] + lr1['w'] / 2, lr1['y'] + lr1['h'] / 2)
        pg.mouse.click(l1_pt['x'], l1_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        add_cut = click_menu_chip(pg, R, 'Filter cutoff')
        redraw(pg, R)
        env_init = J(R, r"""(() => {
          const [, c] = odkSlots(S.tracks[0])[1];
          return {
            ek: odkEK(c),
            el: odkEL(c, 'cut'),
            loopProp: c.envLoop && c.envLoop.cut,
            erCount: ODK.ER.length,
            er0: ODK.ER[0] ? { x: ODK.ER[0].x, y: ODK.ER[0].y, w: ODK.ER[0].w, h: ODK.ER[0].h, k: ODK.ER[0].k, L: ODK.ER[0].L } : null,
            pts: c.env.cut
          };
        })()""")
        ok(
            add_cut['found'] and env_init['ek'] == ['cut'] and env_init['el'] == 4 and env_init['loopProp'] == 4
            and env_init['erCount'] == 1 and env_init['er0']['k'] == 'cut' and env_init['er0']['L'] == 4,
            'adding Filter cutoff via odkLoopMenu creates a 1-bar looping envelope (c.envLoop.cut=4) and ODK.ER strip',
            env_init,
        )

        # Shorter envelope (4 beats under 16-beat loop): odkEnvWin & odkCopyOut bake 4 repeating cycles
        short_bake = J(R, r"""(() => {
          const [, c] = odkSlots(S.tracks[0])[1];
          const w = odkEnvWin(c.env.cut, 4, 0, 16);
          const baked = odkCopyOut(c, 12);
          const vals = [0.2, 4.2, 8.2, 12.2].map(b => envAt(baked.env.cut, b, 0.5));
          const lows = [3.8, 7.8, 11.8, 15.8].map(b => envAt(baked.env.cut, b, 0.5));
          return {
            winLen: w.length,
            hasEnvLoopAfterBake: !!baked.envLoop,
            start: baked.start,
            vals,
            lows,
            spreadHigh: Math.max(...vals) - Math.min(...vals),
            spreadLow: Math.max(...lows) - Math.min(...lows)
          };
        })()""")
        ok(
            (not short_bake['hasEnvLoopAfterBake']) and short_bake['start'] == 12
            and short_bake['spreadHigh'] < 0.02 and short_bake['spreadLow'] < 0.02
            and short_bake['vals'][0] > short_bake['lows'][0] + 0.5,
            'shorter 1-bar envelope under 4-bar loop bakes 4 identical cycles via odkCopyOut and strips envLoop',
            short_bake,
        )

        # Longer envelope (16 beats over 8-beat Riff A) -> wrapped ftF8bBeh produces ascending slices per repeat
        # Also >8-bar envelope (64 beats = 16 bars) expands ODK.bars via odkFit()
        long_env = J(R, r"""(() => {
          const t = S.tracks[0];
          const [sc0, c0] = odkSlots(t)[0]; // len = 8 beats (2 bars)
          odkEnvAdd(c0, 'vol'); // defaults to Ramp up: 0.3 -> 0.75
          odkEnvLen(c0, 'vol', 16); // 4 bars over 2-bar loop
          const B = { k: 'slot', sc: sc0, q: 0, id: 77 };
          const copies = ftF8bBeh(t, B, -1e9, 1e9, 0, 16);
          const mid0 = envAt(copies[0].env.vol, 4, 0.5); // beat 4 of 16 -> ~0.4125
          const mid1 = envAt(copies[1].env.vol, 4, 0.5); // beat 12 of 16 -> ~0.6375
          // Expand to 16 bars (64 beats) -> ODK.bars grows to 16
          odkEnvLen(c0, 'vol', 64);
          const bars64 = ODK.bars;
          // Set same length as loop -> deletes c.envLoop.vol & rescales dots
          odkEnvLen(c0, 'vol', c0.len);
          const sameCleared = !(c0.envLoop && 'vol' in c0.envLoop);
          const lastDotB = c0.env.vol[c0.env.vol.length - 1].b;
          odkEnvDel(c0, 'vol');
          return {
            nCopies: copies.length,
            mid0,
            mid1,
            bars64,
            sameCleared,
            lastDotB,
            barsBack: ODK.bars
          };
        })()""")
        ok(
            long_env['nCopies'] == 2 and abs(long_env['mid0'] - 0.4125) < 0.03 and abs(long_env['mid1'] - 0.6375) < 0.03
            and long_env['bars64'] == 16 and long_env['sameCleared'] and abs(long_env['lastDotB'] - 8) < 1e-6
            and long_env['barsBack'] == 8,
            'longer envelope slices cleanly across repeats in ftF8bBeh, expands ODK.bars when >8 bars, and clears envLoop at loop length',
            long_env,
        )
        redraw(pg, R)

        # Interactive envelope strip editing (click adds dot, drag moves dot, dblclick removes dot, right-click menu)
        er0 = J(R, "({x:ODK.ER[0].x,y:ODK.ER[0].y,w:ODK.ER[0].w,h:ODK.ER[0].h,L:ODK.ER[0].L})")
        pts_pre = J(R, "odkSlots(S.tracks[0])[1][1].env.cut.length")
        mid_pt = pt_client(R, er0['x'] + er0['w'] * 0.5, er0['y'] + er0['h'] * 0.5)
        pg.mouse.click(mid_pt['x'], mid_pt['y'])
        redraw(pg, R)
        pts_add = J(R, "odkSlots(S.tracks[0])[1][1].env.cut.map(q=>({b:q.b,v:q.v}))")
        ok(len(pts_add) == pts_pre + 1, 'clicking empty space in ODK.ER strip adds a new envelope dot', {'pre': pts_pre, 'after': pts_add})

        # Drag the newly added middle dot up and right
        mid_dot = pts_add[1]
        dot_x = er0['x'] + mid_dot['b'] * 24
        dot_y = er0['y'] + 2 + (1 - mid_dot['v']) * (er0['h'] - 4)
        d_start = pt_client(R, dot_x, dot_y)
        d_end = pt_client(R, dot_x + 24, er0['y'] + 3)
        pg.mouse.move(d_start['x'], d_start['y'])
        pg.mouse.down()
        pg.mouse.move(d_end['x'], d_end['y'], steps=6)
        pg.mouse.up()
        redraw(pg, R)
        pts_drag = J(R, "odkSlots(S.tracks[0])[1][1].env.cut.map(q=>({b:q.b,v:q.v}))")
        ok(
            pts_drag[1]['b'] > mid_dot['b'] and pts_drag[1]['v'] > mid_dot['v'],
            'dragging a dot inside ODK.ER moves its beat and value',
            {'before': mid_dot, 'after': pts_drag[1]},
        )

        # Double-click the moved middle dot -> removes it
        md2 = pts_drag[1]
        d2_pt = pt_client(R, er0['x'] + md2['b'] * 24, er0['y'] + 2 + (1 - md2['v']) * (er0['h'] - 4))
        pg.mouse.dblclick(d2_pt['x'], d2_pt['y'])
        redraw(pg, R)
        pts_del = J(R, "odkSlots(S.tracks[0])[1][1].env.cut.length")
        ok(pts_del == pts_pre, 'double-clicking an envelope dot in ODK.ER removes it', {'pts_del': pts_del, 'want': pts_pre})

        # Right-click ODK.ER strip -> odkEnvMenu -> Sine shape, Switch off, Remove
        pg.mouse.click(mid_pt['x'], mid_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        mEnv = menu_info(R)
        ok(
            (not mEnv['hidden']) and any('Filter cutoff envelope of Riff B' in h for h in mEnv['heads'])
            and 'Its own length' in mEnv['heads'] and 'Shape' in mEnv['heads']
            and any(ch['label'] == 'Sine' for ch in mEnv['chips'])
            and any('Switch this envelope off' in it['label'] for it in mEnv['items']),
            'right-clicking ODK.ER opens odkEnvMenu with length chips, shape chips, switch off and remove',
            {'heads': mEnv['heads'], 'chips': [c['label'] for c in mEnv['chips']]},
        )
        click_menu_chip(pg, R, 'Sine')
        redraw(pg, R)
        ok(J(R, "odkSlots(S.tracks[0])[1][1].env.cut.length") == 9, 'choosing Sine shape replaces dots with 9-point sine curve')

        pg.mouse.click(mid_pt['x'], mid_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_item(pg, R, 'Switch this envelope off')
        redraw(pg, R)
        ok(J(R, "!!(odkSlots(S.tracks[0])[1][1].envOff && odkSlots(S.tracks[0])[1][1].envOff.cut)"), 'Switch this envelope off sets c.envOff.cut')

        pg.mouse.click(mid_pt['x'], mid_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_item(pg, R, 'Remove this envelope')
        redraw(pg, R)
        ok(J(R, "odkEK(odkSlots(S.tracks[0])[1][1]).length === 0 && ODK.ER.length === 0"), 'Remove this envelope deletes c.env.cut and removes ODK.ER strip')

        # ------------------------------------------------------------------
        # 7. Stages 6 & 7: press modes, follow actions & record into the song
        # ------------------------------------------------------------------
        # Set press mode = 're' (Restarts it) and follow action = Next, 2 times on Riff A via odkLoopMenu
        lr0 = J(R, "({x:ODK.LR[0].x,y:ODK.LR[0].y,w:ODK.LR[0].w,h:ODK.LR[0].h})")
        l0_pt = pt_client(R, lr0['x'] + lr0['w'] / 2, lr0['y'] + lr0['h'] / 2)
        pg.mouse.click(l0_pt['x'], l0_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_chip(pg, R, 'Restarts it')
        pg.mouse.click(l0_pt['x'], l0_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_chip(pg, R, 'Next')
        pg.mouse.click(l0_pt['x'], l0_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_chip(pg, R, '2 times')
        redraw(pg, R)

        pm_fa = J(R, r"""(() => {
          const t = S.tracks[0];
          const [sc0, c0] = odkSlots(t)[0];
          const [sc1] = odkSlots(t)[1];
          // Launch from Stop -> ftF8bLaunch wrapper assigns follow action z.nx immediately
          stop();
          FTL8B.st.clear();
          pos = 0;
          ftF8bLaunch(t.id, sc0);
          const z1 = FTL8B.st.get(String(t.id));
          const nxAfterStart = z1 && z1.nx ? { k: z1.nx.k, sc: z1.nx.sc, q: z1.nx.q } : null;
          // In 're' mode, calling odkToggle while playing restarts instead of stopping
          odkToggle(ODK.LR[0]);
          const z2 = FTL8B.st.get(String(t.id));
          const afterRe = { st: ftF8bState(t.id, sc0), nxK: z2 && z2.nx && z2.nx.k, nxSc: z2 && z2.nx && z2.nx.sc };
          stop();
          return {
            pm: odkPm(c0),
            fa: c0.fa,
            note: odkNote(c0),
            sc0,
            sc1,
            nxAfterStart,
            afterRe
          };
        })()""")
        pg.wait_for_timeout(160)
        R("FTL8B.st.clear()")
        ok(
            pm_fa['pm'] == 're' and pm_fa['fa'] == {'a': 'next', 'n': 2}
            and pm_fa['note'] == 'restarts · 2× → Next',
            'odkLoopMenu sets press mode ("re") + follow action (Next, 2×) and odkNote formats "restarts · 2× → Next"',
            pm_fa,
        )
        ok(
            pm_fa['nxAfterStart'] is not None and pm_fa['nxAfterStart']['k'] == 'slot'
            and pm_fa['nxAfterStart']['sc'] == pm_fa['sc1'] and abs(pm_fa['nxAfterStart']['q'] - 16) < 1e-6,
            'launching a docked loop from Stop schedules its follow action (Next after 2×8=16 beats)',
            pm_fa['nxAfterStart'],
        )
        ok(
            pm_fa['afterRe']['st'] in ('play', 'queued') and pm_fa['afterRe']['nxK'] == 'slot'
            and pm_fa['afterRe']['nxSc'] == pm_fa['sc0'],
            'in Restart press mode ("re"), clicking while playing queues a restart of the same loop instead of stopping',
            pm_fa['afterRe'],
        )

        # Hold press mode ('hold'): pointerdown starts, pointerup stops (full dock AND folded ring)
        pg.mouse.click(l0_pt['x'], l0_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_chip(pg, R, 'Plays while held')
        pg.mouse.click(l0_pt['x'], l0_pt['y'], button='right')
        pg.evaluate(WAIT_FRAME)
        click_menu_chip(pg, R, 'Keeps looping')
        redraw(pg, R)
        ok(J(R, "odkNote(odkSlots(S.tracks[0])[0][1])") == 'held', 'Hold press mode clears follow action and sets odkNote="held"')

        pg.mouse.move(l0_pt['x'], l0_pt['y'])
        pg.mouse.down()
        pg.evaluate(WAIT_FRAME)
        hold_dn = J(R, "({st: ftF8bState(S.tracks[0].id, ODK.LR[0].sc), held: !!(ODK.drag && ODK.drag.held)})")
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        hold_up = J(R, "({z: FTL8B.st.get(String(S.tracks[0].id)) ? {curK: FTL8B.st.get(String(S.tracks[0].id)).cur?.k, nxK: FTL8B.st.get(String(S.tracks[0].id)).nx?.k} : null, drag: ODK.drag})")
        R("stop()")
        pg.wait_for_timeout(160)
        R("FTL8B.st.clear()")
        ok(
            hold_dn['st'] in ('play', 'queued') and hold_dn['held']
            and hold_up['drag'] is None and hold_up['z'] is not None
            and (hold_up['z']['curK'] == 'stop' or hold_up['z']['nxK'] == 'stop'),
            'Hold press mode starts on pointerdown and stops on pointerup in the dock',
            {'dn': hold_dn, 'up': hold_up},
        )

        # Hold press mode in folded strip (ODK.FR)
        R("(()=>{V.x=8;V.ppb=24})()")
        redraw(pg, R)
        fr0 = J(R, "({cx:ODK.FR[0].cx,cy:ODK.FR[0].cy,sc:ODK.FR[0].sc})")
        fr0_pt = pt_client(R, fr0['cx'], fr0['cy'])
        pg.mouse.move(fr0_pt['x'], fr0_pt['y'])
        pg.mouse.down()
        pg.evaluate(WAIT_FRAME)
        fhold_dn = J(R, "({st: ftF8bState(S.tracks[0].id, ODK.FR[0].sc), dk: ODK.drag && ODK.drag.k})")
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        fhold_up = J(R, "({z: FTL8B.st.get(String(S.tracks[0].id)) ? {curK: FTL8B.st.get(String(S.tracks[0].id)).cur?.k, nxK: FTL8B.st.get(String(S.tracks[0].id)).nx?.k} : null, drag: ODK.drag})")
        R("stop()")
        pg.wait_for_timeout(160)
        R("FTL8B.st.clear()")
        ok(
            fhold_dn['st'] in ('play', 'queued') and fhold_dn['dk'] == 'hold'
            and fhold_up['drag'] is None and fhold_up['z'] is not None
            and (fhold_up['z']['curK'] == 'stop' or fhold_up['z']['nxK'] == 'stop'),
            'Hold press mode starts on pointerdown and stops on pointerup on a folded strip ring',
            {'dn': fhold_dn, 'up': fhold_up},
        )

        # Record loops into the song: clicking ODK.rbtn toggles arm; recording bakes looping envelopes,
        # hands tracks back and disarms automatically via ftF8cEnd wrapper
        R("(()=>{V.x=-39;V.ppb=24;delete odkSlots(S.tracks[0])[0][1].pm})()")
        redraw(pg, R)
        rbtn = J(R, "ODK.rbtn")
        rb_pt = pt_client(R, rbtn['x'] + rbtn['w'] / 2, rbtn['y'] + rbtn['h'] / 2)
        pg.mouse.click(rb_pt['x'], rb_pt['y'])
        pg.evaluate(WAIT_FRAME)
        arm1 = J(R, "({arm: FTL8C.arm, recD: ODK.recD})")
        pg.mouse.click(rb_pt['x'], rb_pt['y'])
        pg.evaluate(WAIT_FRAME)
        arm2 = J(R, "({arm: FTL8C.arm, recD: ODK.recD})")
        ok(arm1['arm'] and arm1['recD'] and (not arm2['arm']) and (not arm2['recD']), 'clicking ODK.rbtn arms and disarms loop recording (FTL8C.arm / ODK.recD)', {'arm1': arm1, 'arm2': arm2})

        # Deterministic end-to-end record into song with a looping 1-bar cut envelope on 8-beat Riff A
        rec_pre = J(R, r"""(() => {
          const t = S.tracks[0];
          t.clips = [];
          S.loop = false;
          const [sc0, c0] = odkSlots(t)[0];
          odkEnvAdd(c0, 'cut'); // 1-bar (4-beat) envelope on 8-beat loop
          odkRec(); // arm + ODK.recD = true
          // Simulate playback recording from beat 0 to beat 8 deterministically
          FTL8B.st.set(String(t.id), { cur: { k: 'slot', sc: sc0, q: 0, id: ++FTL8B.k }, nx: null });
          FTL8C.rec = { t0: 0, tr: new Map([[String(t.id), [{ k: 'slot', sc: sc0, a: 0, q: 0 }]]]) };
          const written = ftF8cEnd(8);
          return {
            written,
            clips: t.clips.length,
            clip0: t.clips[0] ? { start: t.clips[0].start, len: t.clips[0].len, hasCut: !!(t.clips[0].env && t.clips[0].env.cut && t.clips[0].env.cut.length >= 4), hasEnvLoop: !!t.clips[0].envLoop } : null
          };
        })()""")
        pg.wait_for_timeout(300)
        rec_post = J(R, "({arm: FTL8C.arm, recD: ODK.recD, stSize: FTL8B.st.size})")
        ok(
            rec_pre['written'] >= 1 and rec_pre['clips'] >= 1 and rec_pre['clip0'] is not None
            and rec_pre['clip0']['len'] == 8 and rec_pre['clip0']['hasCut'] and (not rec_pre['clip0']['hasEnvLoop']),
            'recording docked loops into the song writes clips with baked looping envelopes',
            rec_pre,
        )
        ok(
            (not rec_post['arm']) and (not rec_post['recD']) and rec_post['stSize'] == 0,
            'after recording a take, ftF8cEnd hands tracks back to the song and disarms ODK record dot',
            rec_post,
        )

        # ------------------------------------------------------------------
        # 8. Clean state restoration & zero console/page errors
        # ------------------------------------------------------------------
        R(
            f"""(() => {{
          stop();
          closeMenu();
          odkPvStop();
          FTL8B.st.clear();
          if (FTL8C.arm) ftF8cArm(false);
          FTL8C.rec = null;
          ODK.recD = false;
          if ({json.dumps(BASE['odkX'])} === null) delete UI.odkX; else UI.odkX = {json.dumps(BASE['odkX'])};
          if ({json.dumps(BASE['odkR'])} === null) delete UI.odkR; else UI.odkR = {json.dumps(BASE['odkR'])};
          if ({json.dumps(BASE['odkL'])} === null) delete UI.odkL; else UI.odkL = {json.dumps(BASE['odkL'])};
          if ({json.dumps(BASE['odkSh'])} === null) delete UI.odkSh; else UI.odkSh = {json.dumps(BASE['odkSh'])};
          UI.follow = {json.dumps(BASE['follow'])};
          document.body.classList.toggle('fxmin', {json.dumps(BASE['fxmin'])});
          document.body.classList.toggle('lvm3', {json.dumps(BASE['lvm3'])});
          if (!!UI.tracksRight !== {json.dumps(BASE['tracksRight'])}) {{
            UI.tracksRight = {json.dumps(BASE['tracksRight'])};
            applyLayout();
          }}
          if ((UI.scale ?? 100) !== {json.dumps(BASE['scale'])}) {{
            UI.scale = {json.dumps(BASE['scale'])};
            applyScale();
          }}
          try {{ PADH.f = -1; }} catch(e) {{}}
          dirty = true;
          drawArr();
        }})()"""
        )
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console/page errors', logs[:5] if logs else '')
        b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
