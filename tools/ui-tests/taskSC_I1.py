#!/usr/bin/env python3
# for: v0.904 (task GEM-8; API 7 Dec: no index.html commit names GEM-8, so the gate skipped this test)
# target: task SC-I1 (X6 change while dragging)
"""Task SC-I1 (lane G, science look: X6 change while dragging, plus 6 Dec live fix):
   - While dragging any numeric control of the control layer (CT, [data-c]), a badge
     (#scxChip.lfsx.on) shows the current value with an up/down arrow (.lfA), small grey
     delta text (#lfScxD.on) outside the box shows the signed change (+ / −), and a soft
     start marker (#scxTick.on) stays pinned at where the drag started on linear controls
     (hb, cs, fd -> vertical .h; tv, vb -> horizontal .v).
   - Vertical faders (tv, vb): badge sits beside the handle with a horizontal leader line
     (#lfScxL.on.h) and follows the handle vertically. Horizontal bars (hb, cs, fd): badge
     sits above/below the handle with a vertical leader line (#lfScxL.on.v) and follows it
     horizontally. Knobs (kn) and width sliders (ws): badge stays over the control with no
     leader line and no start tick.
   - kHz values normalize to Hz in scxParse so dragging a frequency knob across 1 kHz keeps
     the readout active and formats the delta via INS.fmt; scxDelta computes gain factors
     (× 1.189 etc.) for dB / SPEC_VOL controls; non-numeric controls (Pan C / L / R) show
     nothing while dragged.
   - Releasing (pointerup) or cancelling (pointercancel) hides all drag readout elements;
     nothing is shown at rest or on pointerdown before moving.
   - Settings > Appearance > Density and motion > "Change while dragging" (#scDeltaChk,
     UI.scDelta, STX id 'delta', XT_SAFE) switches it off/on and persists to localStorage.
   python3 tools/ui-tests/taskSC_I1.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))"
    "}"
)
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []
    def con(m):
        if (
            m.type == 'error'
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'Failed to load resource' not in m.text
        ) or (
            m.type == 'warning'
            and 'nominal range' not in m.text
            and 'GPU stall' not in m.text
            and 'willReadFrequently' not in m.text
        ):
            logs.append(m.type + ': ' + m.text[:200])
    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
               if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))


def wait_settle(pg, R, max_rounds=16):
    for _ in range(max_rounds):
        pg.evaluate(WAIT_FRAME)
        if J(R, "(!cd || (cd.cn===cd.tn && !SCX.raf))"):
            break


READ_SCX_JS = r"""(()=>{
  const rect = el => {
    if (!el) return null;
    const r = el.getBoundingClientRect();
    return {
      l: +r.left.toFixed(1), t: +r.top.toFixed(1),
      r: +r.right.toFixed(1), b: +r.bottom.toFixed(1),
      w: +r.width.toFixed(1), h: +r.height.toFixed(1),
      cx: +(r.left + r.width / 2).toFixed(1),
      cy: +(r.top + r.height / 2).toFixed(1)
    };
  };
  const ch = document.getElementById('scxChip');
  const tk = document.getElementById('scxTick');
  const df = document.getElementById('lfScxD');
  const ln = document.getElementById('lfScxL');
  const bEl = ch ? ch.querySelector('b') : null;
  const arP = ch ? ch.querySelector('svg.lfA path') : null;
  const arD = arP ? (arP.getAttribute('d') || '') : '';
  const dir = arD.startsWith('M4 1') ? 1 : arD.startsWith('M4 9') ? -1 : (ch && ch.querySelector('.lfA0') ? 0 : null);
  const probe = document.createElement('span');
  probe.style.color = 'var(--tm-ink, #ececf1)';
  document.body.appendChild(probe);
  const inkRgb = getComputedStyle(probe).color;
  probe.style.color = 'var(--unit, #ffb547)';
  const unitRgb = getComputedStyle(probe).color;
  probe.remove();
  return {
    cd: !!cd,
    pushed: !!(cd && cd.pushed),
    a0: SCX.a0,
    raf: SCX.raf,
    inkRgb,
    unitRgb,
    chip: ch ? {
      on: ch.classList.contains('on'),
      lfsx: ch.classList.contains('lfsx'),
      ariaHidden: ch.getAttribute('aria-hidden'),
      display: getComputedStyle(ch).display,
      color: getComputedStyle(ch).color,
      val: bEl ? bEl.textContent : ch.textContent,
      dir,
      rect: rect(ch)
    } : null,
    delta: df ? {
      on: df.classList.contains('on'),
      ariaHidden: df.getAttribute('aria-hidden'),
      display: getComputedStyle(df).display,
      text: df.textContent,
      rect: rect(df)
    } : null,
    leader: ln ? {
      on: ln.classList.contains('on'),
      cls: ln.className,
      display: getComputedStyle(ln).display,
      rect: rect(ln)
    } : null,
    tick: tk ? {
      on: tk.classList.contains('on'),
      cls: tk.className,
      ariaHidden: tk.getAttribute('aria-hidden'),
      display: getComputedStyle(tk).display,
      rect: rect(tk)
    } : null
  };
})()"""


def ctl_box_expr(sel, scroll_into_view=False):
    sc = "el.scrollIntoView({block:'nearest',inline:'center'});" if scroll_into_view else ""
    return (
        "(()=>{"
        f"const el=document.querySelector({json.dumps(sel)});"
        "if(!el)return null;"
        + sc +
        "const C=CT.get(el.dataset.c);"
        "const r=el.getBoundingClientRect();"
        "const cx=r.left+r.width/2,cy=r.top+r.height/2;"
        "const hit=document.elementFromPoint(cx,cy);"
        "const k=C?C.kind:'';"
        "const sub=k==='fd'?'.ft':k==='cs'?'.cr':k==='tv'?'.tvt':k==='vb'?'.vt':'';"
        "const tr=sub?el.querySelector(sub)||el:el;"
        "const q=tr.getBoundingClientRect();"
        "const n0=C?C.spec.n(C.get()):0;"
        "return{"
        "id:el.dataset.c,kind:k,val:C?C.get():null,n0:+n0.toFixed(4),"
        "x:+cx.toFixed(1),y:+cy.toFixed(1),"
        "l:+r.left.toFixed(1),t:+r.top.toFixed(1),r:+r.right.toFixed(1),b:+r.bottom.toFixed(1),"
        "w:+r.width.toFixed(1),h:+r.height.toFixed(1),"
        "ql:+q.left.toFixed(1),qt:+q.top.toFixed(1),qr:+q.right.toFixed(1),qb:+q.bottom.toFixed(1),"
        "qw:+q.width.toFixed(1),qh:+q.height.toFixed(1),"
        "inView:r.width>4&&r.height>4&&cx>0&&cx<innerWidth&&cy>0&&cy<innerHeight,"
        "hitsSelf:!!(hit&&(hit===el||el.contains(hit)))"
        "};"
        "})()"
    )


def all_hidden(st):
    return (
        (st['chip'] is None or (not st['chip']['on'] and st['chip']['display'] == 'none'))
        and (st['delta'] is None or (not st['delta']['on'] and st['delta']['display'] == 'none'))
        and (st['leader'] is None or (not st['leader']['on'] and st['leader']['display'] == 'none'))
        and (st['tick'] is None or (not st['tick']['on'] and st['tick']['display'] == 'none'))
    )


with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. Rest state & Settings / XT_SAFE registration
    init_st = J(R, r"""(()=>{
      const r = STX.get('delta');
      return {
        uiVal: UI.scDelta,
        scxOn: scxOn(),
        a0: SCX.a0,
        raf: SCX.raf,
        hasChip: !!document.getElementById('scxChip'),
        hasTick: !!document.getElementById('scxTick'),
        hasD: !!document.getElementById('lfScxD'),
        hasL: !!document.getElementById('lfScxL'),
        inSafe: Array.isArray(XT_SAFE && XT_SAFE.K) && XT_SAFE.K.includes('scDelta'),
        reg: r ? { id: r.id, l: r.l, k: r.k, c: r.c, d: r.d, b: r.b } : null
      };
    })()""")
    ok(init_st.get('uiVal') is not False and init_st['scxOn'] is True
       and init_st['a0'] is None and init_st['raf'] == 0
       and not init_st['hasChip'] and not init_st['hasTick']
       and not init_st['hasD'] and not init_st['hasL'],
       'default state: UI.scDelta on, nothing created or shown at rest', init_st)
    ok(init_st['reg'] == {'id': 'delta', 'l': 'Change while dragging', 'k': 'UI.scDelta',
                          'c': '#scDeltaChk', 'd': True, 'b': 'Density and motion'}
       and init_st['inSafe'],
       'STX and XT_SAFE register "Change while dragging" (UI.scDelta, #scDeltaChk)', init_st)

    # 2. Pure scxParse / scxText / scxDelta unit checks
    math_st = J(R, r"""(()=>{
      const p = {
        khz: scxParse('1.2 kHz'),
        umin: scxParse('−3.5 dB'),
        amin: scxParse('-12.0 dB'),
        thin: scxParse('+1.5\u2009dB'),
        pct: scxParse('100%'),
        panC: scxParse('C'),
        panL: scxParse('L30'),
        panR: scxParse('R50'),
        inf: scxParse('-∞')
      };
      const fakeDb = { spec: {} };
      const fakeVol = { spec: SPEC_VOL, get0: 0.5, get: () => 1.0 };
      const d = {
        dbUp: scxDelta(fakeDb, { v: 0, u: 'dB', dec: 1 }, { v: 1.5, u: 'dB', dec: 1 }),
        dbDn: scxDelta(fakeDb, { v: 0, u: 'dB', dec: 1 }, { v: -6.0, u: 'dB', dec: 1 }),
        dbZero: scxDelta(fakeDb, { v: 0, u: 'dB', dec: 1 }, { v: 0, u: 'dB', dec: 1 }),
        volDoub: scxDelta(fakeVol, scxText(fakeVol, 0.5), scxText(fakeVol, 1.0)),
        hzUp: scxDelta(fakeDb, { v: 500, u: 'Hz', dec: 0 }, { v: 2000, u: 'Hz', dec: 0 }),
        hzExp: '+' + INS.fmt(1500, 'Hz'),
        hzDn: scxDelta(fakeDb, { v: 2500, u: 'Hz', dec: 1 }, { v: 500, u: 'Hz', dec: 0 }),
        hzDnExp: '−' + INS.fmt(2000, 'Hz')
      };
      return { p, d };
    })()""")
    p_res, d_res = math_st['p'], math_st['d']
    ok(p_res['khz'] == {'v': 1200, 'u': 'Hz', 'dec': 1}
       and p_res['umin'] == {'v': -3.5, 'u': 'dB', 'dec': 1}
       and p_res['amin'] == {'v': -12, 'u': 'dB', 'dec': 1}
       and p_res['thin'] == {'v': 1.5, 'u': 'dB', 'dec': 1}
       and p_res['pct'] == {'v': 100, 'u': '%', 'dec': 0}
       and p_res['panC'] is None and p_res['panL'] is None
       and p_res['panR'] is None and p_res['inf'] is None,
       'scxParse normalizes kHz to Hz, parses signed units, and rejects non-numeric text (Pan/-∞)', p_res)
    ok(d_res['dbUp'] == '+1.5\u2009dB  ×\u20091.189'
       and d_res['dbDn'] == '−6.0\u2009dB  ×\u20090.501'
       and d_res['dbZero'] == '±0.0\u2009dB  ×\u20091.000'
       and d_res['volDoub'] == '+6.0\u2009dB  ×\u20092.000'
       and d_res['hzUp'] == d_res['hzExp']
       and d_res['hzDn'] == d_res['hzDnExp'],
       'scxDelta formats dB gain factor (× 1.189 / × 0.501 / × 2.000), ±0, and Hz via INS.fmt', d_res)

    # 3. Set up track 0 with known clean values + a filter device for knob tests
    setup = J(R, r"""(()=>{
      if (UI.fxHide) { UI.fxHide = false; if (typeof applyOrder === 'function') applyOrder(); }
      const t = S.tracks[0];
      t.vol = 0.8;
      t.trim = 0;
      t.pan = 0;
      t.width = 100;
      const f = mkFx('filter');
      f.kOpen = true;
      f.p.freq = 700;
      t.fx.unshift(f);
      selectTrack(t.id);
      renderHeaders();
      const fx = document.getElementById('fxin');
      if (fx) fx.scrollLeft = 0;
      return { tid: t.id, fid: f.id };
    })()""")
    pg.evaluate(WAIT_FRAME)
    tid, fid = setup['tid'], setup['fid']

    # 4. Pointerdown without drag must NOT show the badge
    trim_b = J(R, ctl_box_expr('#fxin [data-c="fx:trim"]'))
    ok(trim_b is not None and trim_b['inView'] and trim_b['hitsSelf'] and trim_b['kind'] == 'hb',
       'Trim (fx:trim, hb) is visible and directly draggable', trim_b)
    pg.mouse.move(trim_b['x'], trim_b['y'])
    pg.mouse.down()
    pg.evaluate(WAIT_FRAME)
    down_only = J(R, READ_SCX_JS)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    ok(down_only['cd'] and not down_only['pushed'] and down_only['a0'] is not None and all_hidden(down_only),
       'pointerdown without movement captures start value but shows no badge or tick', down_only)

    # 5. Horizontal bar (hb): Trim — drag right (+dB), then left (-dB), then release
    exp_trim_tx = trim_b['ql'] + trim_b['n0'] * trim_b['qw']
    pg.mouse.move(trim_b['x'], trim_b['y'])
    pg.mouse.down()
    pg.mouse.move(trim_b['x'] + 44, trim_b['y'], steps=6)
    wait_settle(pg, R)
    tr_up = J(R, READ_SCX_JS)
    tr_val_up = J(R, "CT.get('fx:trim').get()")

    pg.mouse.move(trim_b['x'] - 44, trim_b['y'], steps=8)
    wait_settle(pg, R)
    tr_dn = J(R, READ_SCX_JS)
    tr_val_dn = J(R, "CT.get('fx:trim').get()")

    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    tr_rel = J(R, READ_SCX_JS)

    ok(tr_val_up > 1.0
       and tr_up['chip'] and tr_up['chip']['on'] and tr_up['chip']['lfsx']
       and tr_up['chip']['display'] == 'flex' and tr_up['chip']['dir'] == 1
       and tr_up['chip']['color'] == tr_up['inkRgb'] and tr_up['chip']['color'] != 'rgb(255, 181, 71)'
       and 'dB' in tr_up['chip']['val']
       and tr_up['delta'] and tr_up['delta']['on'] and tr_up['delta']['text'].startswith('+')
       and 'dB' in tr_up['delta']['text'] and '×' not in tr_up['delta']['text']
       and tr_up['delta']['rect']['l'] >= tr_up['chip']['rect']['r'] + 2
       and tr_up['leader'] and tr_up['leader']['on'] and 'v' in tr_up['leader']['cls'].split()
       and tr_up['leader']['rect']['h'] >= 4
       and tr_up['tick'] and tr_up['tick']['on'] and 'h' in tr_up['tick']['cls'].split()
       and abs(tr_up['tick']['rect']['cx'] - exp_trim_tx) < 2.5,
       'dragging Trim right shows non-amber badge (+arrow, dB), right delta, vertical leader, and start tick at n0',
       {'val': round(tr_val_up, 2), 'chip': tr_up['chip'], 'delta': tr_up['delta'],
        'leader': tr_up['leader'], 'tick': tr_up['tick'], 'expTx': round(exp_trim_tx, 1)})

    ok(tr_val_dn < -1.0
       and tr_dn['chip'] and tr_dn['chip']['on'] and tr_dn['chip']['dir'] == -1
       and tr_dn['delta'] and tr_dn['delta']['on'] and tr_dn['delta']['text'].startswith('−')
       and tr_dn['chip']['rect']['cx'] < tr_up['chip']['rect']['cx'] - 8
       and tr_dn['tick'] and tr_dn['tick']['on']
       and abs(tr_dn['tick']['rect']['cx'] - tr_up['tick']['rect']['cx']) < 1.5,
       'dragging Trim left flips arrow down (−dB), badge follows handle, start tick stays pinned at n0',
       {'val': round(tr_val_dn, 2), 'upCx': tr_up['chip']['rect']['cx'],
        'dnCx': tr_dn['chip']['rect']['cx'], 't1': tr_up['tick']['rect']['cx'],
        't2': tr_dn['tick']['rect']['cx'], 'delta': tr_dn['delta']['text']})

    ok(not tr_rel['cd'] and tr_rel['a0'] is None and tr_rel['raf'] == 0 and all_hidden(tr_rel),
       'releasing Trim (pointerup) hides badge, delta, leader, and start tick cleanly', tr_rel)

    # 6. Track header Volume fader (hb, hd:<tid>, SPEC_VOL)
    hdr_b = J(R, ctl_box_expr(f'#hdrin [data-c="hd:{tid}"]'))
    ok(hdr_b is not None and hdr_b['inView'] and hdr_b['hitsSelf'] and hdr_b['kind'] == 'hb',
       'track header Volume slider (hd:<tid>, hb) is visible and draggable', hdr_b)
    pg.mouse.move(hdr_b['x'], hdr_b['y'])
    pg.mouse.down()
    pg.mouse.move(hdr_b['x'] - 38, hdr_b['y'], steps=6)
    wait_settle(pg, R)
    hd_dn = J(R, READ_SCX_JS)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    hd_rel = J(R, READ_SCX_JS)
    ok(hd_dn['chip'] and hd_dn['chip']['on'] and hd_dn['chip']['dir'] == -1
       and hd_dn['chip']['val'].endswith(' dB')
       and hd_dn['delta'] and hd_dn['delta']['on'] and hd_dn['delta']['text'].startswith('−')
       and hd_dn['leader'] and hd_dn['leader']['on'] and 'v' in hd_dn['leader']['cls'].split()
       and hd_dn['tick'] and hd_dn['tick']['on'] and 'h' in hd_dn['tick']['cls'].split()
       and all_hidden(hd_rel),
       'dragging header Volume (SPEC_VOL) shows dB badge, −dB delta, vertical leader, start tick, and hides on release',
       {'chip': hd_dn['chip'], 'delta': hd_dn['delta'], 'tick': hd_dn['tick']})

    # Reset track volume to 0.8 before vertical fader test
    R("S.tracks[0].vol=0.8;paintSel('hd:'+S.tracks[0].id);paintSel('fx:vol')")
    pg.evaluate(WAIT_FRAME)

    # 7. Vertical fader (tv): Device Volume (fx:vol) — beside handle, horizontal leader, vertical start tick, pointercancel
    vol_b = J(R, ctl_box_expr('#fxin [data-c="fx:vol"]'))
    ok(vol_b is not None and vol_b['inView'] and vol_b['hitsSelf'] and vol_b['kind'] == 'tv',
       'device Volume fader (fx:vol, tv) is visible and directly draggable', vol_b)
    exp_vol_ty = vol_b['qb'] - 5 - vol_b['n0'] * (vol_b['qh'] - 10)
    dy_up = max(14, round(vol_b['h'] * 0.16))
    dy_dn = max(24, round(vol_b['h'] * 0.34))

    pg.mouse.move(vol_b['x'], vol_b['y'])
    pg.mouse.down()
    pg.mouse.move(vol_b['x'], vol_b['y'] - dy_up, steps=6)
    wait_settle(pg, R)
    tv_up = J(R, READ_SCX_JS)

    pg.mouse.move(vol_b['x'], vol_b['y'] + dy_dn, steps=8)
    wait_settle(pg, R)
    tv_dn = J(R, READ_SCX_JS)

    R("document.dispatchEvent(new PointerEvent('pointercancel',{bubbles:true}))")
    pg.evaluate(WAIT_FRAME)
    tv_can = J(R, READ_SCX_JS)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)

    beside_tv = (
        tv_up['chip'] is not None
        and (tv_up['chip']['rect']['l'] >= vol_b['qr'] + 8 or tv_up['chip']['rect']['r'] <= vol_b['ql'] - 8)
    )
    ok(tv_up['chip'] and tv_up['chip']['on'] and tv_up['chip']['dir'] == 1
       and tv_up['chip']['val'].endswith(' dB') and beside_tv
       and tv_up['delta'] and tv_up['delta']['on'] and tv_up['delta']['text'].startswith('+')
       and tv_up['delta']['rect']['t'] >= tv_up['chip']['rect']['b'] - 1
       and tv_up['leader'] and tv_up['leader']['on'] and 'h' in tv_up['leader']['cls'].split()
       and tv_up['leader']['rect']['w'] >= 8
       and tv_up['tick'] and tv_up['tick']['on'] and 'v' in tv_up['tick']['cls'].split()
       and abs(tv_up['tick']['rect']['cy'] - exp_vol_ty) < 2.5,
       'dragging vertical fader (fx:vol) up puts badge beside handle with horizontal leader, delta below, and start tick',
       {'chip': tv_up['chip'], 'delta': tv_up['delta'], 'leader': tv_up['leader'],
        'tick': tv_up['tick'], 'expTy': round(exp_vol_ty, 1)})

    ok(tv_dn['chip'] and tv_dn['chip']['on'] and tv_dn['chip']['dir'] == -1
       and tv_dn['delta'] and tv_dn['delta']['on'] and tv_dn['delta']['text'].startswith('−')
       and tv_dn['chip']['rect']['cy'] > tv_up['chip']['rect']['cy'] + 10
       and tv_dn['tick'] and tv_dn['tick']['on']
       and abs(tv_dn['tick']['rect']['cy'] - tv_up['tick']['rect']['cy']) < 1.5,
       'dragging vertical fader down moves badge down with handle while start tick stays pinned',
       {'upCy': tv_up['chip']['rect']['cy'], 'dnCy': tv_dn['chip']['rect']['cy'],
        't1': tv_up['tick']['rect']['cy'], 't2': tv_dn['tick']['rect']['cy'],
        'delta': tv_dn['delta']['text']})

    ok(not tv_can['cd'] and tv_can['a0'] is None and all_hidden(tv_can),
       'pointercancel hides badge, delta, leader, and start tick immediately', tv_can)

    # 8. Width slider (ws): shows % badge & delta, NO start tick and NO leader line
    wid_b = J(R, ctl_box_expr('#fxin [data-c="fx:width"]'))
    ok(wid_b is not None and wid_b['inView'] and wid_b['hitsSelf'] and wid_b['kind'] == 'ws',
       'Width slider (fx:width, ws) is visible and directly draggable', wid_b)
    pg.mouse.move(wid_b['x'], wid_b['y'])
    pg.mouse.down()
    pg.mouse.move(wid_b['x'] + 38, wid_b['y'], steps=6)
    wait_settle(pg, R)
    ws_up = J(R, READ_SCX_JS)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    ws_rel = J(R, READ_SCX_JS)
    ok(ws_up['chip'] and ws_up['chip']['on'] and ws_up['chip']['dir'] == 1
       and '%' in ws_up['chip']['val']
       and ws_up['delta'] and ws_up['delta']['on'] and ws_up['delta']['text'].startswith('+')
       and '%' in ws_up['delta']['text']
       and not ws_up['tick']['on'] and not ws_up['leader']['on']
       and all_hidden(ws_rel),
       'dragging Width (ws) shows % badge and delta without start tick or leader, and hides on release',
       {'chip': ws_up['chip'], 'delta': ws_up['delta'], 'tick': ws_up['tick'], 'leader': ws_up['leader']})

    # 9. Knob (kn): Filter Cutoff (700 Hz -> >1 kHz) — Hz/kHz unit continuity, no tick/leader
    kn_b = J(R, ctl_box_expr(f'#fxin [data-c="fx:{fid}:freq"]', scroll_into_view=True))
    pg.evaluate(WAIT_FRAME)
    kn_b = J(R, ctl_box_expr(f'#fxin [data-c="fx:{fid}:freq"]'))
    ok(kn_b is not None and kn_b['inView'] and kn_b['hitsSelf'] and kn_b['kind'] == 'kn',
       'Filter Cutoff knob (kn) is visible and directly draggable', kn_b)
    pg.mouse.move(kn_b['x'], kn_b['y'])
    pg.mouse.down()
    pg.mouse.move(kn_b['x'], kn_b['y'] - 36, steps=6)
    wait_settle(pg, R)
    kn_up = J(R, READ_SCX_JS)
    kn_freq = J(R, f"CT.get('fx:{fid}:freq').get()")
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    kn_rel = J(R, READ_SCX_JS)
    ok(kn_freq > 1500
       and kn_up['chip'] and kn_up['chip']['on'] and kn_up['chip']['dir'] == 1
       and 'kHz' in kn_up['chip']['val']
       and kn_up['delta'] and kn_up['delta']['on'] and kn_up['delta']['text'].startswith('+')
       and 'Hz' in kn_up['delta']['text']
       and not kn_up['tick']['on'] and not kn_up['leader']['on']
       and all_hidden(kn_rel),
       'dragging Cutoff knob across 1 kHz (700 Hz -> >1 kHz) keeps badge active via kHz->Hz normalization and hides on release',
       {'freq': round(kn_freq, 1), 'chip': kn_up['chip'], 'delta': kn_up['delta']})

    # Scroll #fxin back to track device for Pan & Settings tests
    R("const fx=document.getElementById('fxin');if(fx)fx.scrollLeft=0;")
    pg.evaluate(WAIT_FRAME)

    # 10. Non-numeric control: Pan (fx:pan -> C / L / R) shows nothing while dragged
    pan_b = J(R, ctl_box_expr('#fxin [data-c="fx:pan"]'))
    ok(pan_b is not None and pan_b['inView'] and pan_b['hitsSelf'],
       'Pan slider (fx:pan) is visible and directly draggable', pan_b)
    pg.mouse.move(pan_b['x'], pan_b['y'])
    pg.mouse.down()
    pg.mouse.move(pan_b['x'] + 46, pan_b['y'], steps=6)
    wait_settle(pg, R)
    pan_st = J(R, READ_SCX_JS)
    pan_val = J(R, "CT.get('fx:pan').get()")
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    ok(abs(pan_val) > 0.05 and pan_st['a0'] is None and all_hidden(pan_st),
       'dragging non-numeric Pan (C/L/R) changes pan but shows no badge, delta, leader, or tick',
       {'pan': round(pan_val, 3), 'a0': pan_st['a0'], 'chip': pan_st['chip']})

    # 11. Settings > Appearance > Density and motion > "Change while dragging" (#scDeltaChk)
    R("openSettings('appearance')")
    pg.wait_for_selector('#scDeltaChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scDeltaChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : ''
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors')
       and 'Change while dragging' in chk_info['rowText'],
       'Settings > Appearance shows "Change while dragging" (#scDeltaChk) checked by default', chk_info)

    # Switch OFF via real Settings checkbox
    pg.locator('#scDeltaChk').scroll_into_view_if_needed()
    pg.locator('#scDeltaChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scDelta===false",
            timeout=2000,
        )
    except Exception:
        pass
    saved_off = J(R, "({ui:UI.scDelta,on:scxOn(),ls:JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scDelta})")
    ok(saved_off == {'ui': False, 'on': False, 'ls': False},
       'unchecking #scDeltaChk sets UI.scDelta=false and persists to localStorage', saved_off)

    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    # Drag Trim and Volume while OFF: values change, no badge/delta/leader/tick
    R("S.tracks[0].trim=0;paintSel('fx:trim')")
    pg.evaluate(WAIT_FRAME)
    tb2 = J(R, ctl_box_expr('#fxin [data-c="fx:trim"]'))
    pg.mouse.move(tb2['x'], tb2['y'])
    pg.mouse.down()
    pg.mouse.move(tb2['x'] + 42, tb2['y'], steps=6)
    wait_settle(pg, R)
    off_drag = J(R, READ_SCX_JS)
    off_trim_v = J(R, "CT.get('fx:trim').get()")
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    ok(off_trim_v > 1.0 and off_drag['a0'] is None and all_hidden(off_drag),
       'with "Change while dragging" off, dragging Trim changes value without showing badge or tick',
       {'trim': round(off_trim_v, 2), 'a0': off_drag['a0'], 'chip': off_drag['chip'], 'tick': off_drag['tick']})

    # Switch back ON via real Settings checkbox
    R("openSettings('appearance')")
    pg.wait_for_selector('#scDeltaChk', state='visible', timeout=8000)
    pg.locator('#scDeltaChk').scroll_into_view_if_needed()
    pg.locator('#scDeltaChk').check()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scDelta===true",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    R("S.tracks[0].trim=0;paintSel('fx:trim')")
    pg.evaluate(WAIT_FRAME)
    tb3 = J(R, ctl_box_expr('#fxin [data-c="fx:trim"]'))
    pg.mouse.move(tb3['x'], tb3['y'])
    pg.mouse.down()
    pg.mouse.move(tb3['x'] + 42, tb3['y'], steps=6)
    wait_settle(pg, R)
    on_again = J(R, READ_SCX_JS)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    ok(J(R, "UI.scDelta===true&&scxOn()")
       and on_again['chip'] and on_again['chip']['on']
       and on_again['delta'] and on_again['delta']['on']
       and on_again['tick'] and on_again['tick']['on']
       and on_again['leader'] and on_again['leader']['on'],
       're-checking #scDeltaChk restores drag badge, delta, leader, and start tick',
       {'chip': on_again['chip'], 'delta': on_again['delta'], 'tick': on_again['tick']})

    # 12. Light theme check
    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__sci1PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light');S.tracks[0].trim=0;paintSel('fx:trim')")
        pg.evaluate(WAIT_FRAME)
        tbl = J(R, ctl_box_expr('#fxin [data-c="fx:trim"]'))
        pg.mouse.move(tbl['x'], tbl['y'])
        pg.mouse.down()
        pg.mouse.move(tbl['x'] + 40, tbl['y'], steps=6)
        wait_settle(pg, R)
        lt_st = J(R, READ_SCX_JS)
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        ok(lt_st['chip'] and lt_st['chip']['on'] and lt_st['chip']['lfsx']
           and lt_st['chip']['color'] == lt_st['inkRgb']
           and lt_st['delta'] and lt_st['delta']['on']
           and lt_st['leader'] and lt_st['leader']['on']
           and lt_st['tick'] and lt_st['tick']['on'],
           'Light theme renders drag badge, delta, leader, and start tick with theme ink colour',
           {'chip': lt_st['chip'], 'inkRgb': lt_st['inkRgb'], 'delta': lt_st['delta']})
        R("if(window.__sci1PrevTm&&window.__sci1PrevTm.id)lfTmPick(window.__sci1PrevTm.id,window.__sci1PrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
