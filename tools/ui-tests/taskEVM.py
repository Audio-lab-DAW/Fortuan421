#!/usr/bin/env python3
# for: task GEM-46
# target: task EVM (13 Dec 2026, v1.313: right-click on a clip envelope opens its own menu)
"""Task EVM (Right-click on a clip envelope opens a menu about that envelope only):
   - Presence & hit-testing (evmAt):
     * evmAt, evmEdit, evmWin, evmRev, evmFlip, evmFlat, evmSimp, evmDup, evmDel, evmMenu exist.
     * evmAt returns null left of X0, on a track row, on a '+' add-lane row, on empty clip space
       outside an envelope, and on a parameter lane away from its clip envelope; returns {t, k, c, L, b}
       inside a clip envelope block (on both clip envelope lanes and aliased p: lanes).
   - Contextmenu routing & DOM menu layout:
     * Right-clicking the envelope block opens #ctxm with head 'Envelope · <name>', command row
       (Bypass, Duplicate, Delete) and body items (Open in Automation editor, Simplify, Reverse,
       Flip upside down, Reset to flat), excludes track/clip/segment items, and selects the envelope
       in TL.es / TL.ep while clearing TL.sel.
     * Right-clicking empty space inside the clip outside the envelope does not open the EVM menu
       (opens Add envelope).
     * Right-clicking the line between two dots falls through to Segment shape (tlShapeMenu).
     * Right-clicking a dot deletes that dot immediately (task RCD) without opening a menu; undo restores it.
     * Respects the 450 ms RSEND cooldown after a right-drag box.
   - Menu actions, edge cases & undo:
     * Reverse mirrors in-window dots around the window centre, carries segment shapes (s) and negates
       bend curves (c), preserves out-of-window hidden dots, and reversing twice restores the original.
     * Flip upside down maps v -> 1 - v; flipping twice restores exact values.
     * Simplify collapses collinear dots with toast 'Simplified: N dots became M.', disables Simplify
       when fewer than 3 dots remain, and reports 'Nothing to simplify: the dots are already needed.'
       on a 3-dot non-collinear V-shape.
     * Duplicate creates a contiguous layer right after the window with shifted dots, new id, higher z,
       and selects it; when there is no room before clip end, refuses with the 'No room after this
       envelope in its clip' toast and adds no layer.
     * Bypass toggles c.envOff[k], updates Bypass button state (on / aria-checked / mute icon), and
       is undoable.
     * Reset to flat replaces in-window dots with two endpoints at ENVDEF[k] (0.75 for Volume, 1.0 for
       Filter cutoff) while keeping out-of-window hidden dots intact.
     * Open in Automation editor opens #asmWin bound to that clip & lane (ASM.w.ec / ASM.w.ek).
     * Delete removes only the clicked layer (preserving sibling layers and uncovering covered layers in
       z-order), clears TL.es, is undoable, and deletes c.envL[k] when the last layer is removed.
   - Parameter lane (p:<id>) carrying an e:<id> clip envelope:
     * Right-clicking the envelope block opens the EVM menu for that parameter's envelope (without
       'Add envelope' or track items); right-clicking away from the envelope keeps the normal p: menu.
   - Clean state restoration & zero console/page errors.
   python3 tools/ui-tests/taskEVM.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function evmAt(' not in SRC or 'function evmMenu(' not in SRC:
    print('task EVM is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('evmi')) {
    sessionStorage.setItem('evmi', '1');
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


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)

        BASE = J(R, r"""({
          scale: UI.scale ?? 100,
          tracksRight: !!UI.tracksRight,
          follow: !!UI.follow
        })""")

        # Build a clean 2-track song and install test helpers on window.__evm
        pg.evaluate(
            'r => AudioLab.build(r)',
            {
                'bpm': 120,
                'tracks': [
                    {'name': 'Lead', 'preset': 'acid', 'clips': []},
                    {'name': 'Pad', 'preset': 'acid', 'clips': []},
                ],
            },
        )
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
          stop();
          UI.follow = false;
          if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
          if ((UI.scale ?? 100) !== 100) { UI.scale = 100; applyScale(); }
          if (typeof RS !== 'undefined') RS = null;
          if (typeof RSEND !== 'undefined') RSEND = 0;
          if (typeof LGT === 'object' && LGT) LGT.noCtx = 0;
          if (typeof ASM === 'object' && ASM.w) {
            const w = document.getElementById('asmWin');
            if (w && w.querySelector('.fwc')) w.querySelector('.fwc').click();
          }

          const t1 = S.tracks[0], t2 = S.tracks[1];
          const c1 = aiPutClip(t1, 0, 16, 'LeadClip', [{ p: 60, s: 0, l: 2, v: 100 }]);
          c1.envL = {
            vol: [{
              id: 'EVM_L1',
              z: 1,
              s: 2,
              e: 6,
              pts: [
                { b: 0.5, v: 0.42 },
                { b: 2, v: 0.2, c: 0.3 },
                { b: 3, v: 0.8, s: 'st' },
                { b: 4, v: 0.5 },
                { b: 5, v: 0.5 },
                { b: 6, v: 0.9 }
              ]
            }],
            cut: [
              { id: 'EVM_BOT', z: 1, s: 1, e: 9, pts: [{ b: 1, v: 0.2 }, { b: 5, v: 0.6 }, { b: 9, v: 0.3 }] },
              { id: 'EVM_TOP', z: 5, s: 3, e: 7, pts: [{ b: 3, v: 0.85 }, { b: 5, v: 0.25 }, { b: 7, v: 0.75 }] }
            ]
          };
          t1.lanes = ['vol', 'cut', '+'];

          const c2 = aiPutClip(t2, 0, 16, 'PadClip', [{ p: 48, s: 0, l: 2, v: 100 }]);
          pmScan(performance.now());
          const pid = 't:' + t2.id + ':vol';
          S.pauto = { [pid]: [{ b: 1, v: 0.2 }, { b: 15, v: 0.2 }] };
          t2.lanes = ['p:' + pid];
          lfEnvItem(c2, 'e:' + pid, 2).act();

          tlDirty(c1, 'vol');
          tlDirty(c1, 'cut');
          tlNormAll();
          V.x = 0; V.y = 0; V.ppb = 40; V.th = 60; pos = 0;
          layoutRows();
          renderHeaders();
          changed(false);
          dirty = true;

          window.__evm = {
            pid,
            bx: b => X0 + (b - V.x) * V.ppb,
            ltop: (ti, li) => AY + TRY[ti] + lgzTh(ti) + li * LH - V.y,
            vy: (ti, li, k, v) => {
              const top = AY + TRY[ti] + lgzTh(ti) + li * LH - V.y;
              const D = k.startsWith('p:') || k.startsWith('e:') ? 0 : 11;
              return top + 3 + D + (1 - v) * (LH - 6 - D);
            },
            rc(x, y) {
              closeMenu();
              MENU = [];
              const r = arr.getBoundingClientRect(), z = ZOOM;
              arr.dispatchEvent(new MouseEvent('contextmenu', {
                bubbles: true, cancelable: true, button: 2,
                clientX: r.left + x * z, clientY: r.top + y * z
              }));
              const btns = [...ctxm.querySelectorAll('button[data-i]')];
              return {
                hidden: ctxm.hidden,
                items: (MENU || []).map(it => it === '-' ? '-' : {
                  head: it.head || null,
                  label: it.label || null,
                  crow: it.crow || null,
                  crowL: it.crowL || null,
                  on: it.on,
                  danger: !!it.danger,
                  dis: !!it.dis,
                  sub: it.sub || null
                }),
                crow: [...ctxm.querySelectorAll('.ovcrow button[data-i]')].map(b => ({
                  label: b.getAttribute('aria-label'),
                  k: b.dataset.k,
                  on: b.classList.contains('on'),
                  checked: b.getAttribute('aria-checked'),
                  danger: b.classList.contains('dng'),
                  dis: b.disabled
                })),
                bodyLabels: btns.filter(b => !b.closest('.ovcrow')).map(b => {
                  const it = MENU[+b.dataset.i];
                  return { label: it && it.label, dis: b.disabled };
                })
              };
            },
            click(label) {
              const idx = (MENU || []).findIndex(it => it && it.label === label);
              if (idx < 0) return { found: false, labels: (MENU || []).map(i => i && (i.label || i.head) || '-') };
              const btn = ctxm.querySelector('button[data-i="' + idx + '"]');
              if (!btn) return { found: false, noBtn: true, idx };
              const dis = btn.disabled;
              if (!dis) btn.click();
              return { found: true, idx, dis, hiddenAfter: ctxm.hidden };
            },
            lastToast() {
              if (typeof OVN === 'object' && OVN.log && OVN.log.length) return OVN.log[OVN.log.length - 1].text;
              const t = document.getElementById('toast');
              return t ? t.textContent : '';
            }
          };
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence & evmAt hit-testing
        # =====================================================================
        hit_chk = J(R, r"""(() => {
          const H = window.__evm;
          const t1 = S.tracks[0], t2 = S.tracks[1];
          const c1 = t1.clips[0], c2 = t2.clips[0];
          const fns = [
            typeof evmAt, typeof evmEdit, typeof evmWin, typeof evmRev,
            typeof evmFlip, typeof evmFlat, typeof evmSimp, typeof evmDup,
            typeof evmDel, typeof evmMenu
          ].every(t => t === 'function');
          const topVol = H.ltop(0, 0);
          const topAdd = H.ltop(0, 2);
          const topP = H.ltop(1, 0);
          const inBlock = evmAt(H.bx(2.5), topVol + 4);
          const onP = evmAt(H.bx(3), topP + 4);
          return {
            fns,
            leftOfX0: evmAt(X0 - 5, topVol + 4),
            onTrackRow: evmAt(H.bx(2.5), AY + TRY[0] + 10 - V.y),
            onPlusLane: evmAt(H.bx(2.5), topAdd + 4),
            outsideEnv: evmAt(H.bx(8), topVol + 4),
            inBlock: inBlock ? { k: inBlock.k, cid: inBlock.c.id, lid: inBlock.L.id, tid: inBlock.t.id } : null,
            onP: onP ? { k: onP.k, cid: onP.c.id, tid: onP.t.id } : null,
            awayOnP: evmAt(H.bx(12), topP + 4),
            exp: { c1: c1.id, t1: t1.id, c2: c2.id, t2: t2.id, ek: 'e:' + H.pid }
          };
        })()""")
        ok(
            hit_chk['fns']
            and hit_chk['leftOfX0'] is None
            and hit_chk['onTrackRow'] is None
            and hit_chk['onPlusLane'] is None
            and hit_chk['outsideEnv'] is None
            and hit_chk['awayOnP'] is None
            and hit_chk['inBlock'] == {'k': 'vol', 'cid': hit_chk['exp']['c1'], 'lid': 'EVM_L1', 'tid': hit_chk['exp']['t1']}
            and hit_chk['onP'] == {'k': hit_chk['exp']['ek'], 'cid': hit_chk['exp']['c2'], 'tid': hit_chk['exp']['t2']},
            'EVM functions exist and evmAt hits clip envelope blocks (clip & aliased p: lanes) and ignores all non-envelope spots',
            hit_chk,
        )

        # =====================================================================
        # 2. Contextmenu routing: block vs empty clip space vs line vs dot vs RSEND cooldown
        # =====================================================================
        block_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          const topVol = H.ltop(0, 0);
          TL.sel = new Set([c1.env.vol[0]]);
          const m = H.rc(H.bx(2.5), topVol + 4);
          const key = c1.id + '|vol';
          return {
            m,
            esHas: TL.es.has(key),
            esSize: TL.es.size,
            epId: TL.ep.get(key),
            selSize: TL.sel.size
          };
        })()""")
        m_items = block_res['m']['items']
        labels = [it['label'] for it in m_items if isinstance(it, dict) and it.get('label')]
        heads = [it['head'] for it in m_items if isinstance(it, dict) and it.get('head')]
        ok(
            block_res['m']['hidden'] is False
            and heads == ['Envelope · Volume']
            and labels == [
                'Bypass', 'Duplicate', 'Delete', 'Open in Automation editor',
                'Simplify', 'Reverse', 'Flip upside down', 'Reset to flat'
            ]
            and [c['label'] for c in block_res['m']['crow']] == ['Bypass', 'Duplicate', 'Delete']
            and block_res['m']['crow'][0]['k'] == 'spk'
            and block_res['m']['crow'][0]['on'] is False
            and block_res['m']['crow'][2]['danger'] is True
            and block_res['esHas'] is True and block_res['esSize'] == 1
            and block_res['epId'] == 'EVM_L1'
            and block_res['selSize'] == 0,
            'Right-clicking envelope block opens exact EVM menu (head, 3 command-row buttons, 5 body actions) and selects the envelope',
            {'heads': heads, 'labels': labels, 'crow': block_res['m']['crow'], 'epId': block_res['epId']},
        )

        # Empty clip space outside [2, 6] (beat 8) -> NOT EVM menu (opens Add envelope)
        empty_res = J(R, "window.__evm.rc(window.__evm.bx(8), window.__evm.ltop(0, 0) + 4)")
        empty_labels = [it['label'] for it in empty_res['items'] if isinstance(it, dict) and it.get('label')]
        ok(
            empty_res['hidden'] is False
            and 'Add envelope' in empty_labels
            and 'Bypass' not in empty_labels and 'Duplicate' not in empty_labels and 'Reverse' not in empty_labels,
            'Right-clicking empty clip space outside the envelope does not open EVM menu (opens Add envelope)',
            empty_labels,
        )

        # Line between two dots (beat 2.5 at exact curve height) -> Segment shape menu
        line_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          const v = envAt(c1.env.vol, 2.5, 0.5);
          const y = H.vy(0, 0, 'vol', v);
          return H.rc(H.bx(2.5), y);
        })()""")
        line_heads = [it['head'] for it in line_res['items'] if isinstance(it, dict) and it.get('head')]
        line_labels = [it['label'] for it in line_res['items'] if isinstance(it, dict) and it.get('label')]
        ok(
            line_res['hidden'] is False
            and any('Segment shape' in h for h in line_heads)
            and 'Curve' in line_labels
            and 'Bypass' not in line_labels,
            'Right-clicking the line between two dots keeps the Segment shape menu',
            {'heads': line_heads, 'labels': line_labels[:6]},
        )

        # Dot at (b=3, v=0.8) -> deletes immediately without opening a menu; undo restores
        dot_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          const n0 = c1.env.vol.length;
          const m = H.rc(H.bx(3), H.vy(0, 0, 'vol', 0.8));
          const n1 = c1.env.vol.length;
          undo();
          const n2 = S.tracks[0].clips[0].env.vol.length;
          return { hidden: m.hidden, itemsLen: m.items.length, n0, n1, n2 };
        })()""")
        ok(
            dot_res['hidden'] is True
            and dot_res['itemsLen'] == 0
            and dot_res['n1'] == dot_res['n0'] - 1
            and dot_res['n2'] == dot_res['n0'],
            'Right-clicking a dot deletes it immediately with no menu and undo restores it',
            dot_res,
        )

        # RSEND 450 ms cooldown guard -> suppresses EVM menu right after a right-drag box
        rsend_res = J(R, r"""(() => {
          const H = window.__evm;
          RSEND = performance.now();
          const m = H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          RSEND = 0;
          return { hidden: m.hidden, itemsLen: m.items.length };
        })()""")
        ok(
            rsend_res['hidden'] is True and rsend_res['itemsLen'] == 0,
            'RSEND 450 ms cooldown suppresses EVM menu right after a right-drag box',
            rsend_res,
        )

        # =====================================================================
        # 3. Reverse (twice = identity, mirrors shapes/curves, preserves out-of-window dots)
        # =====================================================================
        rev_res = J(R, r"""(() => {
          const H = window.__evm;
          const snap = () => S.tracks[0].clips[0].envL.vol.find(q => q.id === 'EVM_L1').pts.map(q => ({
            b: Math.round(q.b * 1e6) / 1e6,
            v: Math.round(q.v * 1e6) / 1e6,
            s: q.s || null,
            c: q.c ? Math.round(q.c * 1e6) / 1e6 : 0
          }));
          const before = snap();
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const ck1 = H.click('Reverse');
          const after1 = snap();
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const ck2 = H.click('Reverse');
          const after2 = snap();
          return { ck1, ck2, before, after1, after2 };
        })()""")
        a1 = rev_res['after1']
        ok(
            rev_res['ck1']['found'] and rev_res['ck1']['hiddenAfter'] is True
            and rev_res['ck2']['found']
            and a1[0] == {'b': 0.5, 'v': 0.42, 's': None, 'c': 0}
            and a1[1]['b'] == 2 and a1[1]['v'] == 0.9
            and a1[4]['b'] == 5 and a1[4]['v'] == 0.8 and a1[4]['s'] is None and abs(a1[4]['c'] - (-0.3)) < 1e-6
            and a1[3]['b'] == 4 and a1[3]['s'] == 'st'
            and a1[5]['b'] == 6 and a1[5]['v'] == 0.2
            and rev_res['after2'] == rev_res['before'],
            'Reverse mirrors in-window dots/shapes/curves (negating bend c), preserves out-of-window dot, and twice restores original',
            {'after1': a1, 'restored': rev_res['after2'] == rev_res['before']},
        )

        # =====================================================================
        # 4. Flip upside down (twice = identity)
        # =====================================================================
        flip_res = J(R, r"""(() => {
          const H = window.__evm;
          const vs = () => S.tracks[0].clips[0].envL.vol.find(q => q.id === 'EVM_L1').pts.map(q => Math.round(q.v * 1e6) / 1e6);
          const before = vs();
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const ck1 = H.click('Flip upside down');
          const after1 = vs();
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const ck2 = H.click('Flip upside down');
          const after2 = vs();
          return { ck1, ck2, before, after1, after2 };
        })()""")
        ok(
            flip_res['ck1']['found'] and flip_res['ck2']['found']
            and all(abs(a + b - 1.0) < 1e-6 for a, b in zip(flip_res['before'], flip_res['after1']))
            and flip_res['after2'] == flip_res['before'],
            'Flip upside down maps every dot v -> 1 - v and flipping twice restores exact values',
            {'before': flip_res['before'], 'after1': flip_res['after1']},
        )

        # =====================================================================
        # 5. Simplify: collinear reduction, disabled when <3 dots, no-op toast on V-shape
        # =====================================================================
        simp_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          const L1 = c1.envL.vol.find(q => q.id === 'EVM_L1');
          // 5a. Collinear 5-dot ramp -> collapses to 2 dots
          L1.pts = [
            { b: 2, v: 0.2 }, { b: 3, v: 0.4 }, { b: 4, v: 0.6 }, { b: 5, v: 0.8 }, { b: 6, v: 1.0 }
          ];
          tlDirty(c1, 'vol'); tlNormAll();
          const m5 = H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const s5Item = m5.items.find(i => i && i.label === 'Simplify');
          H.click('Simplify');
          const nAfter5 = L1.pts.length;
          const toast5 = H.lastToast();

          // 5b. With only 2 dots left, Simplify is disabled in MENU and DOM
          const m2 = H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const s2Item = m2.items.find(i => i && i.label === 'Simplify');
          const s2Dom = m2.bodyLabels.find(x => x.label === 'Simplify');

          // 5c. 3-dot non-collinear V-shape -> enabled, keeps all 3 dots, shows 'Nothing to simplify' toast
          L1.pts = [{ b: 2, v: 0.1 }, { b: 4, v: 0.9 }, { b: 6, v: 0.1 }];
          tlDirty(c1, 'vol'); tlNormAll();
          const m3 = H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const s3Item = m3.items.find(i => i && i.label === 'Simplify');
          H.click('Simplify');
          const nAfter3 = L1.pts.length;
          const toast3 = H.lastToast();

          // Restore hidden dot + ramp for later checks
          L1.pts = [{ b: 0.5, v: 0.42 }, { b: 2, v: 0.2 }, { b: 4, v: 0.9 }, { b: 6, v: 0.3 }];
          tlDirty(c1, 'vol'); tlNormAll();
          return { s5Item, nAfter5, toast5, s2Item, s2Dom, s3Item, nAfter3, toast3 };
        })()""")
        ok(
            simp_res['s5Item']['dis'] is False and '(5 now)' in simp_res['s5Item']['sub']
            and simp_res['nAfter5'] == 2
            and simp_res['toast5'] == 'Simplified: 5 dots became 2.'
            and simp_res['s2Item']['dis'] is True and simp_res['s2Dom']['dis'] is True
            and '(2 now)' in simp_res['s2Item']['sub']
            and simp_res['s3Item']['dis'] is False
            and simp_res['nAfter3'] == 3
            and simp_res['toast3'] == 'Nothing to simplify: the dots are already needed.',
            'Simplify reduces collinear dots (5 -> 2 + toast), disables when <3 dots, and reports no-op toast on needed dots',
            {
                'nAfter5': simp_res['nAfter5'],
                'toast5': simp_res['toast5'],
                's2Dis': simp_res['s2Dom']['dis'],
                'nAfter3': simp_res['nAfter3'],
                'toast3': simp_res['toast3'],
            },
        )

        # =====================================================================
        # 6. Duplicate (room available + no-room refusal)
        # =====================================================================
        dup_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const ck = H.click('Duplicate');
          const layers = c1.envL.vol.map(L => ({ id: L.id, z: L.z, s: L.s, e: L.e, pts: L.pts.map(q => [q.b, q.v]) }));
          const key = c1.id + '|vol';
          const selEp = TL.ep.get(key);

          // Now test no-room refusal: put a layer spanning [10, 16] on a 16-beat clip (16 + 6 > 16)
          const L_end = { id: 'EVM_END', z: tlTopZ(), s: 10, e: 16, pts: [{ b: 10, v: 0.3 }, { b: 16, v: 0.7 }] };
          c1.envL.vol.push(L_end);
          tlDirty(c1, 'vol'); tlNormAll();
          const countBefore = c1.envL.vol.length;
          H.rc(H.bx(12), H.ltop(0, 0) + 4);
          H.click('Duplicate');
          const countAfter = c1.envL.vol.length;
          const noRoomToast = H.lastToast();

          // Remove temporary L_end so vol has [EVM_L1, copy]
          c1.envL.vol = c1.envL.vol.filter(L => L.id !== 'EVM_END');
          tlDirty(c1, 'vol'); tlNormAll();
          return { ck, layers, selEp, countBefore, countAfter, noRoomToast };
        })()""")
        L1_info, L2_info = dup_res['layers'][0], dup_res['layers'][1]
        ok(
            dup_res['ck']['found']
            and len(dup_res['layers']) == 2
            and L2_info['id'] != L1_info['id']
            and L2_info['z'] > L1_info['z']
            and L2_info['s'] == 6 and L2_info['e'] == 10
            and L2_info['pts'] == [[6, 0.2], [8, 0.9], [10, 0.3]]
            and dup_res['selEp'] == L2_info['id']
            and dup_res['countAfter'] == dup_res['countBefore']
            and 'No room after this envelope in its clip' in dup_res['noRoomToast'],
            'Duplicate creates shifted copy right after window, selects it, and refuses with toast when no room remains in clip',
            {'L2': L2_info, 'selEp': dup_res['selEp'], 'noRoomToast': dup_res['noRoomToast']},
        )

        # =====================================================================
        # 7. Bypass (toggle on/off, button state & undo)
        # =====================================================================
        byp_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          H.click('Bypass');
          const onFlag = !!(c1.envOff && c1.envOff.vol);
          const mOn = H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const bypBtnOn = mOn.crow.find(b => b.label === 'Bypass');
          H.click('Bypass');
          const offFlag = !!(c1.envOff && c1.envOff.vol);
          const mOff = H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const bypBtnOff = mOff.crow.find(b => b.label === 'Bypass');
          closeMenu();
          undo();
          const afterUndo = !!(S.tracks[0].clips[0].envOff && S.tracks[0].clips[0].envOff.vol);
          undo();
          const afterUndo2 = !!(S.tracks[0].clips[0].envOff && S.tracks[0].clips[0].envOff.vol);
          return { onFlag, bypBtnOn, offFlag, bypBtnOff, afterUndo, afterUndo2 };
        })()""")
        ok(
            byp_res['onFlag'] is True
            and byp_res['bypBtnOn']['on'] is True
            and byp_res['bypBtnOn']['k'] == 'mute'
            and byp_res['bypBtnOn']['checked'] == 'true'
            and byp_res['offFlag'] is False
            and byp_res['bypBtnOff']['on'] is False
            and byp_res['bypBtnOff']['k'] == 'spk'
            and byp_res['bypBtnOff']['checked'] == 'false'
            and byp_res['afterUndo'] is True
            and byp_res['afterUndo2'] is False,
            'Bypass toggles c.envOff[k], flips command-row mute/spk & aria-checked state, and supports undo',
            byp_res,
        )

        # =====================================================================
        # 8. Reset to flat (uses ENVDEF[k] & preserves out-of-window dots)
        # =====================================================================
        flat_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          H.click('Reset to flat');
          const volPts = c1.envL.vol.find(q => q.id === 'EVM_L1').pts.map(q => [q.b, q.v]);

          // Also check Filter cutoff (ENVDEF.cut === 1) on EVM_TOP ([3, 7])
          H.rc(H.bx(5), H.ltop(0, 1) + 4);
          H.click('Reset to flat');
          const cutPts = c1.envL.cut.find(q => q.id === 'EVM_TOP').pts.map(q => [q.b, q.v]);
          return { volPts, cutPts };
        })()""")
        ok(
            flat_res['volPts'] == [[0.5, 0.42], [2, 0.75], [6, 0.75]]
            and flat_res['cutPts'] == [[3, 1], [7, 1]],
            'Reset to flat sets in-window endpoints to ENVDEF[k] (vol=0.75, cut=1) and keeps out-of-window hidden dot',
            flat_res,
        )

        # =====================================================================
        # 9. Open in Automation editor (#asmWin bound to clip & lane)
        # =====================================================================
        ed_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          const ck = H.click('Open in Automation editor');
          const w = document.getElementById('asmWin');
          const openOk = !!(w && !w.hidden && ASM.w && ASM.w.ec === c1 && ASM.w.ek === 'vol');
          if (w && w.querySelector('.fwc')) w.querySelector('.fwc').click();
          const closedOk = !!(w && w.hidden && !ASM.w);
          return { ck, openOk, closedOk };
        })()""")
        ok(
            ed_res['ck']['found'] and ed_res['openOk'] and ed_res['closedOk'],
            'Open in Automation editor opens #asmWin bound to the clicked clip and envelope lane and closes cleanly',
            ed_res,
        )

        # =====================================================================
        # 10. Delete (sibling layer preservation, z-order uncovering, undo & empty cleanup)
        # =====================================================================
        del_res = J(R, r"""(() => {
          const H = window.__evm, c1 = S.tracks[0].clips[0];
          // 10a. vol has 2 layers [EVM_L1, dup]: delete EVM_L1 -> dup stays, TL.es clears, undo restores EVM_L1
          const idsBefore = c1.envL.vol.map(L => L.id);
          H.rc(H.bx(2.5), H.ltop(0, 0) + 4);
          H.click('Delete');
          const idsAfter = (c1.envL.vol || []).map(L => L.id);
          const esAfter = TL.es.size;
          undo();
          const idsUndo = (S.tracks[0].clips[0].envL.vol || []).map(L => L.id);

          // 10b. cut has stacked EVM_BOT (z=1, [1,9]) & EVM_TOP (z=5, [3,7]):
          //      evmAt(5) hits EVM_TOP, evmAt(1.5) hits EVM_BOT; deleting EVM_TOP uncovers EVM_BOT at beat 5
          //      (use topCut + 2 so even after flat cut=1 at vy=topCut+14, click stays >=12px above the line)
          const topCut = H.ltop(0, 1);
          const hit5Before = evmAt(H.bx(5), topCut + 2);
          const hit15Before = evmAt(H.bx(1.5), topCut + 2);
          H.rc(H.bx(5), topCut + 2);
          H.click('Delete');
          const hit5After = evmAt(H.bx(5), topCut + 2);
          // Delete remaining EVM_BOT -> c1.envL.cut is deleted cleanly
          H.rc(H.bx(5), topCut + 2);
          H.click('Delete');
          const cutHasKey = !!(S.tracks[0].clips[0].envL && 'cut' in S.tracks[0].clips[0].envL);
          return {
            idsBefore,
            idsAfter,
            esAfter,
            idsUndo,
            hit5Before: hit5Before && hit5Before.L.id,
            hit15Before: hit15Before && hit15Before.L.id,
            hit5After: hit5After && hit5After.L.id,
            cutHasKey
          };
        })()""")
        ok(
            len(del_res['idsBefore']) == 2
            and len(del_res['idsAfter']) == 1 and 'EVM_L1' not in del_res['idsAfter']
            and del_res['esAfter'] == 0
            and del_res['idsUndo'] == del_res['idsBefore']
            and del_res['hit5Before'] == 'EVM_TOP'
            and del_res['hit15Before'] == 'EVM_BOT'
            and del_res['hit5After'] == 'EVM_BOT'
            and del_res['cutHasKey'] is False,
            'Delete removes only the targeted layer, uncovers lower z-layer, supports undo, and deletes c.envL[k] when empty',
            del_res,
        )

        # =====================================================================
        # 11. Parameter lane (p:<id>) with an e:<id> clip envelope vs away from it
        # =====================================================================
        plane_res = J(R, r"""(() => {
          const H = window.__evm;
          const topP = H.ltop(1, 0);
          // Envelope is flat at v=0.2 (near bottom of lane), so topP + 4 is far above the line
          const onEnv = H.rc(H.bx(3), topP + 4);
          const away = H.rc(H.bx(12), topP + 4);
          closeMenu();
          return {
            onEnvHeads: onEnv.items.filter(i => i && i.head).map(i => i.head),
            onEnvLabels: onEnv.items.filter(i => i && i.label).map(i => i.label),
            awayLabels: away.items.filter(i => i && i.label).map(i => i.label)
          };
        })()""")
        ok(
            len(plane_res['onEnvHeads']) == 1 and plane_res['onEnvHeads'][0].startswith('Envelope · ')
            and 'Bypass' in plane_res['onEnvLabels']
            and 'Duplicate' in plane_res['onEnvLabels']
            and 'Reset to flat' in plane_res['onEnvLabels']
            and 'Add envelope' not in plane_res['onEnvLabels']
            and 'Rename…' not in plane_res['onEnvLabels']
            and 'Bypass' not in plane_res['awayLabels']
            and 'Flip upside down' not in plane_res['awayLabels'],
            'Parameter lane (p:) opens EVM menu over its e: clip envelope and keeps the normal parameter menu away from it',
            plane_res,
        )

        # Clean state restoration
        R(f"""((B) => {{
          closeMenu();
          if (typeof ASM === 'object' && ASM.w) {{
            const w = document.getElementById('asmWin');
            if (w && w.querySelector('.fwc')) w.querySelector('.fwc').click();
          }}
          UI.scale = B.scale;
          applyScale();
          UI.follow = B.follow;
          if (B.tracksRight !== !!UI.tracksRight) {{ UI.tracksRight = B.tracksRight; applyLayout(); }}
          delete window.__evm;
          dirty = true;
          return 0;
        }})({json.dumps(BASE)})""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors or page errors', logs[:5])
        b.close()

    print(f'taskEVM: {N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
