#!/usr/bin/env python3
# for: task GEM-14
# target: task DS-B2 (lane A, preset menu pick BM2, v0.476)
"""Task DS-B2 (lane A, preset menu, pick BM2):
   - Clicking a device's preset list (instrument select[data-s="ipre"] or effect
     select[data-x="pre"] inside #fxin) — or pressing Enter / Space while it is
     focused — opens the #dsmenu pop-up instead of the plain browser list.
   - Lazy: #dsmenu is absent until opened; #dsmCss stylesheet is registered.
   - Structure & placement: role="dialog", aria-label="Presets", position:fixed,
     z-index 9800, clamped within the viewport; focused search input, category
     tag chips (.dsmt) when there are multiple optgroups, grouped rows (.dsmg
     with h5 headers), current preset ticked (.cur with ✓) and highlighted (.on).
   - Diff preview (.dsmc): shows "Same as now" on the current unchanged preset,
     and on hover or arrow move lists up to 3 largest parameter changes
     ("Label old → new · ... · +N more"), using dsmNum and dsmLab.
   - Tag chips filter to one group (.dsmt.on, DSM.cat) and toggle back off on a
     second click while keeping focus on the search input.
   - Search filters case-insensitively across preset name and group name
     (multi-word AND matching), stops keydown propagation so Space does not
     trigger transport Play, and handles zero matches cleanly (DSM.act == -1).
   - Choosing via Enter or row click closes #dsmenu, updates the select's value,
     fires a bubbling change event so the instrument/effect parameters update,
     and marks the chosen preset as current on reopen.
   - Keyboard navigation (ArrowDown / ArrowUp clamped to visible rows), Escape
     cancels without changing the preset and restores focus to the select, and
     clicking outside (dsmOut) closes #dsmenu without changing the preset.
   - Other selects inside #fxin (e.g. Plant waveform select[data-s="pw:w1"] and
     Kick select[data-s="kpre"]) are ignored and never open #dsmenu.
   - Light performance mode (pmSetStop(1), body.lite) and Light theme
     compatibility, with zero console or page errors.
   python3 tools/ui-tests/taskDS_B2.py [index.html] [out dir]"""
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

INSPECT_DSM_JS = r"""(() => {
  const m = document.getElementById('dsmenu');
  const css = document.getElementById('dsmCss');
  const out = {
    hasCss: !!css,
    open: !!m,
    dsmElMatch: !!(m && DSM.el === m),
    dsmSelTag: DSM.sel ? DSM.sel.tagName : null,
    dsmAct: DSM.act,
    dsmCat: DSM.cat,
    winW: window.innerWidth,
    winH: window.innerHeight,
  };
  if (!m) return out;
  const cs = getComputedStyle(m);
  const mr = m.getBoundingClientRect();
  const inp = m.querySelector('input');
  const chips = [...m.querySelectorAll('.dsmt')];
  const groups = [...m.querySelectorAll('.dsmg')];
  const visGroups = groups.filter(g => !g.hidden);
  const allRows = [...m.querySelectorAll('.dsmr')];
  const visRows = allRows.filter(r => !r.hidden);
  const curRow = m.querySelector('.dsmr.cur');
  const onRows = visRows.filter(r => r.classList.contains('on'));
  const dsmc = m.querySelector('.dsmc');
  out.menu = {
    role: m.getAttribute('role'),
    ariaLabel: m.getAttribute('aria-label'),
    inBody: m.parentElement === document.body,
    position: cs.position,
    zIndex: cs.zIndex,
    bg: cs.backgroundColor,
    rect: {
      l: +mr.left.toFixed(1),
      t: +mr.top.toFixed(1),
      r: +mr.right.toFixed(1),
      b: +mr.bottom.toFixed(1),
      w: +mr.width.toFixed(1),
      h: +mr.height.toFixed(1),
    },
    inViewport: mr.left >= -0.5 && mr.top >= -0.5 && mr.right <= window.innerWidth + 0.5 && mr.bottom <= window.innerHeight + 0.5,
    inputType: inp ? inp.getAttribute('type') : null,
    inputFocused: !!(inp && document.activeElement === inp),
    inputValue: inp ? inp.value : null,
    chipCount: chips.length,
    chipLabels: chips.map(c => c.dataset.g),
    activeChips: chips.filter(c => c.classList.contains('on')).map(c => c.dataset.g),
    groupCount: groups.length,
    visGroupCount: visGroups.length,
    visGroupNames: visGroups.map(g => g.dataset.g),
    h5Count: m.querySelectorAll('.dsmg h5').length,
    rowCount: allRows.length,
    visRowCount: visRows.length,
    visKeys: visRows.map(r => r.dataset.k),
    curKey: curRow ? curRow.dataset.k : null,
    curTick: curRow && curRow.querySelector('i') ? curRow.querySelector('i').textContent : null,
    onCount: onRows.length,
    onKey: onRows.length === 1 ? onRows[0].dataset.k : null,
    onIdx: onRows.length === 1 ? visRows.indexOf(onRows[0]) : -1,
    titledRows: allRows.filter(r => !!r.getAttribute('title')).length,
    changeText: dsmc ? dsmc.textContent : '',
  };
  return out;
})()"""


def inspect_dsm(R):
    return J(R, INSPECT_DSM_JS)


with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # Save initial state so the test leaves the app clean at the end
    R(r"""(() => {
      window.__dsb2Save = {
        selT,
        fxHide: !!UI.fxHide,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan,
      };
      if (typeof pmSetOn === 'function') pmSetOn(false);
    })()""")
    pg.evaluate(WAIT_FRAME)

    # 1. Idle / lazy state before opening
    s0 = inspect_dsm(R)
    ok(s0['hasCss'] and not s0['open'] and s0['dsmSelTag'] is None and s0['dsmAct'] == -1 and s0['dsmCat'] == '',
       'DS-B2 stylesheet (#dsmCss) is registered and #dsmenu stays absent until opened',
       s0)

    # 2. Create deterministic Plant + Compressor track with rails open
    setup = J(R, r"""(() => {
      if (UI.fxHide && typeof devHide === 'function') devHide(false);
      const t = mkTrack('inst', 'plant', 'DSB2 Test');
      t.inst.kOpen = true;
      const comp = mkFx('comp');
      comp.kOpen = true;
      t.fx.push(comp);
      S.tracks.push(t);
      window.__dsb2Tid = t.id;
      window.__dsb2CompId = comp.id;
      selT = t.id;
      renderHeaders();
      renderFx();
      const fxin = document.getElementById('fxin');
      if (fxin) fxin.scrollLeft = 0;
      const ipre = document.querySelector('#fxin select[data-s="ipre"]');
      const fpre = document.querySelector(`#fxin .dev[data-id="${comp.id}"] select[data-x="pre"]`);
      return {
        ipreExists: !!ipre,
        ipreVal: ipre ? ipre.value : null,
        ipreOpts: ipre ? ipre.options.length : 0,
        ipreGroups: ipre ? ipre.querySelectorAll('optgroup').length : 0,
        fpreExists: !!fpre,
        fpreVal: fpre ? fpre.value : null,
        fpreOpts: fpre ? fpre.options.length : 0,
        fpreGroups: fpre ? fpre.querySelectorAll('optgroup').length : 0,
      };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(setup['ipreExists'] and setup['ipreVal'] == 'lush' and setup['ipreOpts'] > 20 and setup['ipreGroups'] > 1
       and setup['fpreExists'] and setup['fpreVal'] == 'init' and setup['fpreOpts'] > 10 and setup['fpreGroups'] > 1,
       'Plant (ipre) and Compressor (pre) preset selects render with grouped options',
       setup)

    ipre_sel = '#fxin select[data-s="ipre"]'
    fpre_sel = f'#fxin .dev[data-id="{J(R, "window.__dsb2CompId")}"] select[data-x="pre"]'

    # 3. Click opens #dsmenu on Plant with dialog ARIA, chips, groups, current tick & "Same as now"
    pg.locator(ipre_sel).click()
    pg.evaluate(WAIT_FRAME)
    m1 = inspect_dsm(R)
    mm1 = m1.get('menu') or {}
    ok(m1['open'] and m1['dsmElMatch'] and m1['dsmSelTag'] == 'SELECT'
       and mm1.get('role') == 'dialog' and mm1.get('ariaLabel') == 'Presets'
       and mm1.get('inBody') and mm1.get('position') == 'fixed' and mm1.get('zIndex') == '9800'
       and mm1.get('inViewport') and mm1.get('inputType') == 'search' and mm1.get('inputFocused'),
       'clicking Plant preset select opens #dsmenu dialog in viewport with focused search input',
       mm1)

    ok(mm1.get('rowCount') == setup['ipreOpts']
       and mm1.get('visRowCount') == setup['ipreOpts']
       and mm1.get('chipCount') == setup['ipreGroups']
       and mm1.get('groupCount') == setup['ipreGroups']
       and mm1.get('h5Count') == setup['ipreGroups']
       and mm1.get('curKey') == 'lush' and mm1.get('curTick') == '✓'
       and mm1.get('onKey') == 'lush' and mm1.get('onCount') == 1
       and mm1.get('titledRows', 0) > 10
       and mm1.get('changeText') == 'Same as now',
       'Plant menu lists all grouped presets, tag chips, tooltips, current tick, and "Same as now" diff line',
       {'rows': mm1.get('rowCount'), 'chips': mm1.get('chipCount'), 'cur': mm1.get('curKey'),
        'tick': mm1.get('curTick'), 'on': mm1.get('onKey'), 'titled': mm1.get('titledRows'),
        'dsmc': mm1.get('changeText')})

    # 4. Hover updates active row and .dsmc parameter diff line (+ helper formatting checks)
    pg.locator('#dsmenu .dsmr[data-k="supersaw"]').hover()
    pg.evaluate(WAIT_FRAME)
    m_hov = inspect_dsm(R)
    mh = m_hov.get('menu') or {}
    expected_diff = J(R, "dsmChange(DSM.sel, 'supersaw')")
    fmt_chk = J(R, "({n1: dsmNum(0.12345), n2: dsmNum(1200), n3: dsmNum('sawtooth'), l1: dsmLab('lowCut'), l2: dsmLab('sub_level')})")
    ok(mh.get('onKey') == 'supersaw' and m_hov['dsmAct'] == mh.get('onIdx')
       and mh.get('changeText') == expected_diff
       and ' → ' in mh.get('changeText', '')
       and ' · ' in mh.get('changeText', '')
       and 'more' in mh.get('changeText', '')
       and fmt_chk == {'n1': '0.123', 'n2': '1200', 'n3': 'sawtooth', 'l1': 'Low Cut', 'l2': 'Sub level'},
       'hovering a different preset highlights it and shows formatted parameter diffs in .dsmc',
       {'onKey': mh.get('onKey'), 'dsmc': mh.get('changeText'), 'fmt': fmt_chk})

    # 5. Tag chip filtering and toggling off
    pg.locator('#dsmenu .dsmt[data-g="Lead"]').click()
    pg.evaluate(WAIT_FRAME)
    m_cat = inspect_dsm(R)
    mc = m_cat.get('menu') or {}
    ok(m_cat['dsmCat'] == 'Lead'
       and mc.get('activeChips') == ['Lead']
       and mc.get('visGroupNames') == ['Lead']
       and 0 < mc.get('visRowCount', 0) < setup['ipreOpts']
       and 'supersaw' in mc.get('visKeys', [])
       and 'lush' not in mc.get('visKeys', [])
       and mc.get('inputFocused'),
       'clicking a tag chip filters to that group, marks the chip active, and keeps focus on search',
       {'cat': m_cat['dsmCat'], 'groups': mc.get('visGroupNames'), 'vis': mc.get('visRowCount'), 'focused': mc.get('inputFocused')})

    pg.locator('#dsmenu .dsmt[data-g="Lead"]').click()
    pg.evaluate(WAIT_FRAME)
    m_uncat = inspect_dsm(R)
    mu = m_uncat.get('menu') or {}
    ok(m_uncat['dsmCat'] == ''
       and mu.get('activeChips') == []
       and mu.get('visGroupCount') == setup['ipreGroups']
       and mu.get('visRowCount') == setup['ipreOpts']
       and mu.get('inputFocused'),
       'clicking the active tag chip again clears the category filter and restores all groups',
       {'cat': m_uncat['dsmCat'], 'visGroups': mu.get('visGroupCount'), 'visRows': mu.get('visRowCount')})

    # 6. Search keydown isolation (Space does not start playback), zero-match safety, "super" + Enter applies
    pg.keyboard.press('Space')
    pg.evaluate(WAIT_FRAME)
    play_after_space = J(R, "play.on")
    ok(not play_after_space and inspect_dsm(R)['open'],
       'pressing Space inside #dsmenu search stops propagation and does not start playback',
       {'playOn': play_after_space})

    pg.locator('#dsmenu input').fill('zzzzno_match_xyz')
    pg.evaluate(WAIT_FRAME)
    m_zero = inspect_dsm(R)
    mz = m_zero.get('menu') or {}
    pg.keyboard.press('Enter')
    pg.evaluate(WAIT_FRAME)
    m_zero_after = inspect_dsm(R)
    ok(mz.get('visRowCount') == 0 and mz.get('visGroupCount') == 0 and m_zero['dsmAct'] == -1
       and m_zero_after['open'] and J(R, "curT().inst.ipk") == 'lush',
       'zero-match search sets DSM.act=-1, hides all groups/rows, and Enter is a safe no-op',
       {'visRows': mz.get('visRowCount'), 'act': m_zero['dsmAct'], 'stillOpen': m_zero_after['open']})

    pg.locator('#dsmenu input').fill('super')
    pg.evaluate(WAIT_FRAME)
    m_sup = inspect_dsm(R)
    ms = m_sup.get('menu') or {}
    ok(ms.get('visRowCount') == 2 and ms.get('visKeys') == ['supersaw', 'sspad']
       and ms.get('onKey') == 'supersaw' and ' → ' in ms.get('changeText', ''),
       'typing "super" narrows Plant presets to supersaw and sspad with supersaw highlighted',
       {'visKeys': ms.get('visKeys'), 'onKey': ms.get('onKey'), 'dsmc': ms.get('changeText')})

    pg.keyboard.press('Enter')
    pg.evaluate(WAIT_FRAME)
    after_apply = J(R, r"""(() => {
      const t = curT(), exp = plantParams('supersaw'), s = document.querySelector('#fxin select[data-s="ipre"]');
      return {
        menuOpen: !!document.getElementById('dsmenu'),
        dsmElNull: DSM.el === null,
        ipk: t.inst.ipk,
        selVal: s ? s.value : null,
        aOk: t.inst.a === exp.a,
        cutOk: t.inst.cut === exp.cut,
        spaceOk: t.inst.space === exp.space,
        w2Ok: t.inst.w2 === exp.w2,
      };
    })()""")
    ok(not after_apply['menuOpen'] and after_apply['dsmElNull']
       and after_apply['ipk'] == 'supersaw' and after_apply['selVal'] == 'supersaw'
       and after_apply['aOk'] and after_apply['cutOk'] and after_apply['spaceOk'] and after_apply['w2Ok'],
       'pressing Enter closes #dsmenu and applies Supersaw lead via the select change event',
       after_apply)

    # 7. Reopen -> supersaw is current; ArrowDown/ArrowUp move selection; Escape closes & restores focus; Space/Enter open
    pg.locator(ipre_sel).click()
    pg.evaluate(WAIT_FRAME)
    m_re = inspect_dsm(R)
    mr = m_re.get('menu') or {}
    idx0 = mr.get('onIdx', -1)
    key0 = mr.get('onKey')
    pg.keyboard.press('ArrowDown')
    pg.evaluate(WAIT_FRAME)
    m_dn = inspect_dsm(R)
    mdn = m_dn.get('menu') or {}
    pg.keyboard.press('ArrowUp')
    pg.evaluate(WAIT_FRAME)
    m_up = inspect_dsm(R)
    mup = m_up.get('menu') or {}
    ok(mr.get('curKey') == 'supersaw' and mr.get('curTick') == '✓' and mr.get('changeText') == 'Same as now'
       and mdn.get('onIdx') == idx0 + 1 and mdn.get('onKey') != key0 and ' → ' in mdn.get('changeText', '')
       and mup.get('onIdx') == idx0 and mup.get('onKey') == key0 and mup.get('changeText') == 'Same as now',
       'reopened menu marks supersaw current, and ArrowDown/ArrowUp move highlight and update .dsmc',
       {'idx0': idx0, 'dnIdx': mdn.get('onIdx'), 'dnKey': mdn.get('onKey'), 'upIdx': mup.get('onIdx')})

    # Move off supersaw, then press Escape: no change and focus returns to select
    pg.keyboard.press('ArrowDown')
    pg.evaluate(WAIT_FRAME)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    esc_st = J(R, r"""(() => {
      const s = document.querySelector('#fxin select[data-s="ipre"]');
      return {
        open: !!document.getElementById('dsmenu'),
        ipk: curT().inst.ipk,
        selFocused: !!(s && document.activeElement === s),
      };
    })()""")
    ok(not esc_st['open'] and esc_st['ipk'] == 'supersaw' and esc_st['selFocused'],
       'Escape closes #dsmenu without changing preset and restores focus to the select',
       esc_st)

    # Space and Enter on focused select open #dsmenu
    pg.keyboard.press('Space')
    pg.evaluate(WAIT_FRAME)
    sp_open = inspect_dsm(R)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    pg.keyboard.press('Enter')
    pg.evaluate(WAIT_FRAME)
    ent_open = inspect_dsm(R)
    ok(sp_open['open'] and (sp_open.get('menu') or {}).get('inputFocused')
       and ent_open['open'] and (ent_open.get('menu') or {}).get('inputFocused'),
       'Space and Enter on a focused preset select open #dsmenu and focus the search input',
       {'space': sp_open['open'], 'enter': ent_open['open']})

    # 8. Multi-word search across preset name AND group name ("psytrance zap" -> zap)
    pg.locator('#dsmenu input').fill('psytrance zap')
    pg.evaluate(WAIT_FRAME)
    m_mw = inspect_dsm(R)
    mmw = m_mw.get('menu') or {}
    ok(mmw.get('visKeys') == ['zap'] and mmw.get('visGroupNames') == ['Psytrance'] and mmw.get('onKey') == 'zap',
       'multi-word search matches across preset name and group name ("psytrance zap" -> zap)',
       {'visKeys': mmw.get('visKeys'), 'groups': mmw.get('visGroupNames')})

    # 9. Clicking outside #dsmenu (dsmOut) closes without changing preset
    out_pt = J(R, r"""(() => {
      const m = document.getElementById('dsmenu').getBoundingClientRect();
      const a = document.getElementById('arr').getBoundingClientRect();
      let x = a.left + a.width * 0.5, y = a.top + a.height * 0.5;
      if (x >= m.left - 4 && x <= m.right + 4 && y >= m.top - 4 && y <= m.bottom + 4) {
        x = m.left > a.left + 40 ? m.left - 24 : m.right + 24;
      }
      return { x: Math.round(x), y: Math.round(y) };
    })()""")
    pg.mouse.click(out_pt['x'], out_pt['y'])
    pg.evaluate(WAIT_FRAME)
    out_st = inspect_dsm(R)
    ok(not out_st['open'] and out_st['dsmSelTag'] is None and J(R, "curT().inst.ipk") == 'supersaw',
       'clicking outside #dsmenu closes it via dsmOut without changing the preset',
       {'open': out_st['open'], 'ipk': J(R, "curT().inst.ipk")})

    # 10. Non-preset selects inside #fxin (Plant waveform pw:w1, Kick kpre) do NOT trigger #dsmenu
    non_pre = J(R, r"""(() => {
      const w = document.querySelector('#fxin select[data-s="pw:w1"]');
      const md1 = new MouseEvent('mousedown', { bubbles: true, cancelable: true, button: 0 });
      const kd1 = new KeyboardEvent('keydown', { key: 'Enter', bubbles: true, cancelable: true });
      const wFound = !!w;
      let wMdPrev = null, wKdPrev = null, wMenu = null;
      if (w) {
        w.dispatchEvent(md1); wMdPrev = md1.defaultPrevented;
        w.dispatchEvent(kd1); wKdPrev = kd1.defaultPrevented;
        wMenu = !!document.getElementById('dsmenu');
      }
      // Also verify Kick designer's kpre select keeps its own menu
      const kt = mkTrack('inst', 'kick', 'DSB2 Kick');
      kt.inst.kOpen = true;
      S.tracks.push(kt);
      selT = kt.id;
      renderFx();
      const kp = document.querySelector('#fxin select[data-s="kpre"]');
      let kFound = !!kp, kMdPrev = null, kMenu = null;
      if (kp) {
        const md2 = new MouseEvent('mousedown', { bubbles: true, cancelable: true, button: 0 });
        kp.dispatchEvent(md2);
        kMdPrev = md2.defaultPrevented;
        kMenu = !!document.getElementById('dsmenu');
      }
      S.tracks = S.tracks.filter(q => q.id !== kt.id);
      selT = window.__dsb2Tid;
      renderHeaders();
      renderFx();
      return { wFound, wMdPrev, wKdPrev, wMenu, kFound, kMdPrev, kMenu };
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(non_pre['wFound'] and not non_pre['wMdPrev'] and not non_pre['wKdPrev'] and not non_pre['wMenu']
       and non_pre['kFound'] and not non_pre['kMdPrev'] and not non_pre['kMenu'],
       'non-DS-B2 selects (Plant waveform pw:w1 and Kick kpre) are ignored and never open #dsmenu',
       non_pre)

    # 11. Effect preset select (Compressor data-x="pre"): open, chip filter, hover diff, click pick, verify params
    R(f"document.querySelector({json.dumps(fpre_sel)}).scrollIntoView({{inline:'center',block:'nearest'}})")
    pg.evaluate(WAIT_FRAME)
    pg.locator(fpre_sel).click()
    pg.evaluate(WAIT_FRAME)
    fx1 = inspect_dsm(R)
    fm1 = fx1.get('menu') or {}
    ok(fx1['open'] and fm1.get('inViewport')
       and fm1.get('chipCount') == setup['fpreGroups']
       and 'Drums' in fm1.get('chipLabels', [])
       and fm1.get('curKey') == 'init' and fm1.get('curTick') == '✓'
       and fm1.get('changeText') == 'Same as now',
       'Compressor effect preset select opens #dsmenu with groups, tag chips, init ticked, and "Same as now"',
       {'chips': fm1.get('chipLabels'), 'cur': fm1.get('curKey'), 'dsmc': fm1.get('changeText')})

    pg.locator('#dsmenu .dsmt[data-g="Drums"]').click()
    pg.evaluate(WAIT_FRAME)
    pg.locator('#dsmenu .dsmr[data-k="drums-snare-fat"]').hover()
    pg.evaluate(WAIT_FRAME)
    fx_hov = inspect_dsm(R)
    fmh = fx_hov.get('menu') or {}
    ok(fmh.get('visGroupNames') == ['Drums']
       and fmh.get('onKey') == 'drums-snare-fat'
       and ' → ' in fmh.get('changeText', ''),
       'filtering Compressor by Drums chip and hovering drums-snare-fat updates .dsmc diff line',
       {'groups': fmh.get('visGroupNames'), 'onKey': fmh.get('onKey'), 'dsmc': fmh.get('changeText')})

    pg.locator('#dsmenu .dsmr[data-k="drums-snare-fat"]').click()
    pg.evaluate(WAIT_FRAME)
    fx_aft = J(R, r"""(() => {
      const t = curT(), f = t.fx.find(q => q.id === window.__dsb2CompId);
      const exp = FXPRE.comp['drums-snare-fat'][1];
      const s = document.querySelector(`#fxin .dev[data-id="${f.id}"] select[data-x="pre"]`);
      return {
        open: !!document.getElementById('dsmenu'),
        pre: f.p.pre,
        selVal: s ? s.value : null,
        relOk: f.p.release === exp.release,
        thrOk: f.p.threshold === exp.threshold,
        ratOk: f.p.ratio === exp.ratio,
      };
    })()""")
    ok(not fx_aft['open'] and fx_aft['pre'] == 'drums-snare-fat' and fx_aft['selVal'] == 'drums-snare-fat'
       and fx_aft['relOk'] and fx_aft['thrOk'] and fx_aft['ratOk'],
       'clicking drums-snare-fat closes #dsmenu and applies Compressor preset parameters',
       fx_aft)

    # Reopen Compressor menu to verify drums-snare-fat is now current with "Same as now"
    R(f"document.querySelector({json.dumps(fpre_sel)}).scrollIntoView({{inline:'center',block:'nearest'}})")
    pg.evaluate(WAIT_FRAME)
    pg.locator(fpre_sel).click()
    pg.evaluate(WAIT_FRAME)
    fx_re = inspect_dsm(R)
    fmr = fx_re.get('menu') or {}
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    ok(fx_re['open'] and fmr.get('curKey') == 'drums-snare-fat' and fmr.get('curTick') == '✓'
       and fmr.get('changeText') == 'Same as now',
       'reopening Compressor menu marks drums-snare-fat current and shows "Same as now"',
       {'cur': fmr.get('curKey'), 'tick': fmr.get('curTick'), 'dsmc': fmr.get('changeText')})

    # 12. Light performance mode (pmSetStop(1), body.lite) and Light theme compatibility
    R("document.getElementById('fxin').scrollLeft = 0; if (typeof pmSetStop === 'function') pmSetStop(1);")
    pg.evaluate(WAIT_FRAME)
    pg.locator(ipre_sel).click()
    pg.evaluate(WAIT_FRAME)
    lite_body = J(R, "document.body.classList.contains('lite')")
    m_lite = inspect_dsm(R)
    pg.keyboard.press('Escape')
    R(r"""(() => {
      const q = window.__dsb2Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(lite_body and m_lite['open'] and (m_lite.get('menu') or {}).get('inViewport')
       and (m_lite.get('menu') or {}).get('visRowCount') == setup['ipreOpts'],
       'Light performance mode (body.lite) opens #dsmenu cleanly inside the viewport',
       {'lite': lite_body, 'open': m_lite['open'], 'inVp': (m_lite.get('menu') or {}).get('inViewport')})

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__dsb2PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light');")
        pg.evaluate(WAIT_FRAME)
        pg.locator(ipre_sel).click()
        pg.evaluate(WAIT_FRAME)
        m_ltm = inspect_dsm(R)
        pg.keyboard.press('Escape')
        R("if(window.__dsb2PrevTm&&window.__dsb2PrevTm.id)lfTmPick(window.__dsb2PrevTm.id,window.__dsb2PrevTm.mode||'dark');")
        pg.evaluate(WAIT_FRAME)
        mltm = m_ltm.get('menu') or {}
        ok(m_ltm['open'] and mltm.get('inViewport')
           and mltm.get('bg') not in ('', 'rgba(0, 0, 0, 0)', 'transparent')
           and mltm.get('curKey') == 'supersaw',
           'Light theme keeps #dsmenu visible with themed background and current row marked',
           {'bg': mltm.get('bg'), 'cur': mltm.get('curKey'), 'inVp': mltm.get('inViewport')})

    # 13. Cleanup & console/page error check
    R(r"""(() => {
      if (typeof dsmClose === 'function') dsmClose(false);
      S.tracks = S.tracks.filter(q => q.id !== window.__dsb2Tid);
      const q = window.__dsb2Save;
      if (q) {
        selT = q.selT;
        if (q.fxHide && typeof devHide === 'function') devHide(true);
      }
      renderHeaders();
      renderFx();
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
