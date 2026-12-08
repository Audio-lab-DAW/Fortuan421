#!/usr/bin/env python3
# for: task GEM-19
# target: task OV4 (lane F, overlays: dialogs & sheets Tab trap, focus return and key hints — v0.365 / v0.382)
"""Task OV4 (lane F, overlays — part a v0.365 & part b v0.382):
   - Part a (askText #dlg & askChoice #cdlg, v0.365):
     * Static & CSS contract: #dlg / #cdlg roles, z-index above regular .modal,
       .ovkh key hint line ('Esc cancel · ↵ OK' in #dlg; dynamic .ovkh.cdk
       'Esc cancel · ↵ <default>' in #cdlg without duplicating nodes on reuse).
     * askText (#dlg): focuses and selects #dlgI, traps Tab and Shift+Tab inside
       #dlg across wraps and from external blur, returns focus to the opener on
       Escape cancel, Enter submit (trimmed value), and Cancel button click;
       backdrop pointerdown cancels with null; OV4B skips #dlg.
     * askChoice (#cdlg): focuses .pri button (or first button when no .pri),
       updates .ovkh.cdk and icon .del class, traps Tab and Shift+Tab inside
       #cdlg across wraps and from external blur, returns focus to the opener on
       Escape cancel, Enter default activation, button click, and backdrop click;
       safe when opener was disconnected from DOM; OV4B skips #cdlg.
   - Part b (OV4B on all other .modal sheets, v0.382):
     * Static .modal sheets toggling hidden: New project (#np, 40 forward Tabs +
       Shift+Tab + blur recovery + Escape focus return), Metronome setup (#mset,
       40 forward Tabs + hidden-tab skipping + dynamic tab switch + #msDone focus
       return), Instrument browser (#ib, disabled #ibAdd skipped + external focus
       pulled in on first Tab + Escape focus return), Settings (#set, Tab trap +
       #setDone focus return).
     * Dynamically appended/removed .modal sheets (childList observer): Stem
       split (#stq via stemAsk), Import audio (#impq via impAsk), VST3 plug-ins
       (#nbVst via nbVstOpen), Updates (#updDlg via updOpen), Song info (#pfInfo
       via pfInfoSheet including textarea), and Audio to MIDI (#a2m via openA2M,
       created dynamically then hidden on close).
     * Stacking & guards: two stacked OV4B sheets (#np then #nbVst) trap Tab in
       the top sheet first, then in the underlying sheet after the top closes,
       and return focus to the original opener when the bottom closes; OV4B.hold
       suppresses focus return; intentional focus transfer outside the closing
       sheet is preserved.
   - Light performance mode (body.lite), Light theme compatibility, and zero
     console or page errors.
   python3 tools/ui-tests/taskOV4.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const OV4B=' not in SRC or 'function ovOpenerSave' not in SRC:
    print('OV4 is not in this index.html yet: nothing to test')
    sys.exit(0)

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
    pg.route(
        'https://raw.githubusercontent.com/**',
        lambda r: r.fulfill(status=200, content_type='application/json', body='{"version":"0.0.1","notes":""}'),
    )
    pg.route(
        'https://api.github.com/**',
        lambda r: r.fulfill(status=200, content_type='application/json', body='[]'),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

HELPERS_JS = r"""(() => {
  window.__ov4 = {
    focusOpener(sel) {
      const a = document.activeElement;
      if (a && a !== document.body && a.blur) a.blur();
      const el = document.querySelector(sel);
      if (!el) return null;
      el.focus({ preventScroll: true });
      return {
        id: document.activeElement ? document.activeElement.id : '',
        match: document.activeElement === el,
      };
    },
    active(modalSel) {
      const m = modalSel ? document.querySelector(modalSel) : null;
      const a = document.activeElement;
      const tag = a ? a.tagName.toLowerCase() : '';
      const id = a ? (a.id || '') : '';
      const cls = a ? String(a.className || '') : '';
      const txt = a ? (a.textContent || '').trim().slice(0, 32) : '';
      const key = tag + (id ? '#' + id : '') + (a && a.dataset && a.dataset.i != null ? '[data-i=' + a.dataset.i + ']' : '')
        + (a && a.dataset && a.dataset.up ? '[data-up=' + a.dataset.up + ']' : '')
        + (a && a.dataset && a.dataset.mt ? '[data-mt=' + a.dataset.mt + ']' : '')
        + (a && a.dataset && a.dataset.m ? '[data-m=' + a.dataset.m + ']' : '')
        + (a && a.name ? '[name=' + a.name + ':' + a.value + ']' : '')
        + (!id && txt ? ':' + txt : '');
      const domIdx = m && a ? [...m.querySelectorAll('button,input,select,textarea,a[href],[tabindex]')].indexOf(a) : -1;
      return {
        inside: !!(m && a && m.contains(a)),
        disabled: !!(a && a.disabled),
        domIdx,
        tag,
        id,
        cls,
        txt,
        key,
      };
    },
    focusables(modalSel) {
      const m = document.querySelector(modalSel);
      if (!m) return [];
      return [...m.querySelectorAll('button,input,select,textarea,a[href],[tabindex]:not([tabindex="-1"])')]
        .filter(x => !x.disabled && x.offsetParent !== null)
        .map(x => ({
          tag: x.tagName.toLowerCase(),
          id: x.id || '',
          cls: String(x.className || ''),
          txt: (x.textContent || '').trim().slice(0, 32),
        }));
    },
    activeId() {
      const a = document.activeElement;
      return a ? (a.id || a.tagName.toLowerCase()) : '';
    },
  };
})()"""


def focus_opener(pg, sel):
    info = pg.evaluate("sel => window.__ov4.focusOpener(sel)", sel)
    pg.evaluate(WAIT_FRAME)
    return info


def run_tab_trap(pg, modal_sel, forward_n=12, back_n=8):
    """Press Tab forward_n times and Shift+Tab back_n times, checking every step stays inside modal_sel."""
    fwd_seq = []
    back_seq = []
    fwd_ids = set()
    back_ids = set()
    escaped_fwd = []
    escaped_back = []
    disabled_hits = []
    for step in range(forward_n):
        pg.keyboard.press('Tab')
        st = pg.evaluate("sel => window.__ov4.active(sel)", modal_sel)
        fwd_seq.append(st['key'])
        if st['domIdx'] >= 0:
            fwd_ids.add(st['domIdx'])
        if not st['inside']:
            escaped_fwd.append((step, st))
        if st['disabled']:
            disabled_hits.append(('fwd', step, st))
    for step in range(back_n):
        pg.keyboard.press('Shift+Tab')
        st = pg.evaluate("sel => window.__ov4.active(sel)", modal_sel)
        back_seq.append(st['key'])
        if st['domIdx'] >= 0:
            back_ids.add(st['domIdx'])
        if not st['inside']:
            escaped_back.append((step, st))
        if st['disabled']:
            disabled_hits.append(('back', step, st))
    return {
        'escaped_fwd': escaped_fwd,
        'escaped_back': escaped_back,
        'disabled_hits': disabled_hits,
        'fwd_unique': len(fwd_ids),
        'back_unique': len(back_ids),
        'fwd_seq': fwd_seq,
        'back_seq': back_seq,
    }


with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    pg.evaluate(HELPERS_JS)

    # =========================================================================
    # 1. Static & CSS contract (part a + part b)
    # =========================================================================
    contract = J(R, r"""(() => {
      const dlg = document.getElementById('dlg');
      const cdlg = document.getElementById('cdlg');
      const np = document.getElementById('np');
      const dlgHint = dlg && dlg.querySelector('.ovkh');
      return {
        hasFns: typeof ovOpenerSave === 'function' && typeof ovOpenerBack === 'function'
          && typeof askText === 'function' && typeof askChoice === 'function'
          && typeof OV4B === 'object' && typeof ov4Sync === 'function',
        dlgModal: !!(dlg && dlg.classList.contains('modal')),
        dlgRole: dlg && dlg.querySelector('.sheet') && dlg.querySelector('.sheet').getAttribute('role'),
        dlgHintText: dlgHint ? dlgHint.textContent : '',
        dlgHintOp: dlgHint ? parseFloat(getComputedStyle(dlgHint).opacity) : 0,
        cdlgModal: !!(cdlg && cdlg.classList.contains('modal')),
        cdlgRole: cdlg && cdlg.querySelector('.sheet') && cdlg.querySelector('.sheet').getAttribute('role'),
        cdlgAriaModal: cdlg && cdlg.querySelector('.sheet') && cdlg.querySelector('.sheet').getAttribute('aria-modal'),
        zDlg: parseInt(getComputedStyle(dlg).zIndex, 10) || 0,
        zCdlg: parseInt(getComputedStyle(cdlg).zIndex, 10) || 0,
        zModal: parseInt(getComputedStyle(np).zIndex, 10) || 0,
        openEmpty: OV4B.open.length === 0,
      };
    })()""")
    ok(contract['hasFns'] and contract['dlgModal'] and contract['dlgRole'] == 'dialog'
       and contract['dlgHintText'] == 'Esc cancel · ↵ OK' and contract['dlgHintOp'] >= 0.5
       and contract['cdlgModal'] and contract['cdlgRole'] == 'alertdialog'
       and contract['cdlgAriaModal'] == 'true'
       and contract['zDlg'] > contract['zModal'] and contract['zCdlg'] > contract['zModal']
       and contract['openEmpty'],
       'OV4 contract: helpers, dialog roles, #dlg key hint (.ovkh), z-index above .modal, clean OV4B.open',
       contract)

    # =========================================================================
    # 2. Part a: askText (#dlg) — focus, key hint, Tab/Shift+Tab trap, blur
    #    recovery, Escape cancel, Enter submit, Cancel button, backdrop cancel
    # =========================================================================
    op1 = focus_opener(pg, '#bPlay')
    R("window.__ov4Res = '__pending__'; askText('Rename track', 'Lead 1').then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'dlgI'", timeout=4000)
    pg.evaluate(WAIT_FRAME)

    dlg_open = J(R, r"""(() => {
      const m = document.getElementById('dlg');
      const inp = document.getElementById('dlgI');
      const hint = m.querySelector('.ovkh');
      const hr = hint.getBoundingClientRect();
      return {
        shown: !m.hidden,
        title: document.getElementById('dlgT').textContent,
        val: inp.value,
        activeId: document.activeElement && document.activeElement.id,
        selStart: inp.selectionStart,
        selEnd: inp.selectionEnd,
        hintText: hint.textContent,
        hintVis: hr.width > 20 && hr.height > 6,
        ov4bCount: OV4B.open.length,
      };
    })()""")
    ok(op1['match'] and dlg_open['shown'] and dlg_open['title'] == 'Rename track'
       and dlg_open['val'] == 'Lead 1' and dlg_open['activeId'] == 'dlgI'
       and dlg_open['selStart'] == 0 and dlg_open['selEnd'] == 6
       and dlg_open['hintText'] == 'Esc cancel · ↵ OK' and dlg_open['hintVis']
       and dlg_open['ov4bCount'] == 0,
       'askText (#dlg) focuses & selects #dlgI, shows visible key hint, and is excluded from OV4B.open',
       dlg_open)

    # Exact forward & backward Tab order across [dlgI, dlgC, OK]
    dlg_tab = run_tab_trap(pg, '#dlg', forward_n=12, back_n=9)
    ok(not dlg_tab['escaped_fwd'] and not dlg_tab['escaped_back']
       and dlg_tab['fwd_unique'] == 3 and dlg_tab['back_unique'] == 3
       and dlg_tab['fwd_seq'][:4] == ['button#dlgC', 'button:OK', 'input#dlgI', 'button#dlgC']
       and dlg_tab['back_seq'][:4] == ['button:OK', 'button#dlgC', 'input#dlgI', 'button:OK'],
       'askText (#dlg) wraps Tab and Shift+Tab cleanly across [dlgI, dlgC, OK] without escaping',
       {'fwd': dlg_tab['fwd_seq'][:6], 'back': dlg_tab['back_seq'][:6]})

    # External blur recovery inside #dlg
    pg.evaluate("document.activeElement && document.activeElement.blur()")
    pg.keyboard.press('Tab')
    rec_fwd = pg.evaluate("window.__ov4.active('#dlg')")
    pg.evaluate("document.activeElement && document.activeElement.blur()")
    pg.keyboard.press('Shift+Tab')
    rec_back = pg.evaluate("window.__ov4.active('#dlg')")
    ok(rec_fwd['inside'] and rec_fwd['id'] == 'dlgI'
       and rec_back['inside'] and rec_back['txt'] == 'OK',
       'askText (#dlg) pulls escaped focus back to first control on Tab and last control on Shift+Tab',
       {'fwd': rec_fwd, 'back': rec_back})

    # Escape cancels #dlg and returns focus to #bPlay
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    dlg_esc = J(R, "({hidden: document.getElementById('dlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(dlg_esc['hidden'] and dlg_esc['res'] is None and dlg_esc['active'] == 'bPlay',
       'askText (#dlg) Escape cancels with null and returns focus to opener (#bPlay)',
       dlg_esc)

    # Submit via Enter trims value and returns focus to #bLogo
    focus_opener(pg, '#bLogo')
    R("window.__ov4Res = '__pending__'; askText('New name', 'Old').then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'dlgI'", timeout=4000)
    pg.keyboard.type('  Pad 2  ')
    pg.keyboard.press('Enter')
    pg.evaluate(WAIT_FRAME)
    dlg_sub = J(R, "({hidden: document.getElementById('dlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(dlg_sub['hidden'] and dlg_sub['res'] == 'Pad 2' and dlg_sub['active'] == 'bLogo',
       'askText (#dlg) Enter submits trimmed text and returns focus to opener (#bLogo)',
       dlg_sub)

    # Cancel button (#dlgC) returns null and restores focus to #pAdd
    focus_opener(pg, '#pAdd')
    R("window.__ov4Res = '__pending__'; askText('Cancel test', 'X').then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'dlgI'", timeout=4000)
    pg.locator('#dlgC').click()
    pg.evaluate(WAIT_FRAME)
    dlg_can = J(R, "({hidden: document.getElementById('dlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(dlg_can['hidden'] and dlg_can['res'] is None and dlg_can['active'] == 'pAdd',
       'askText (#dlg) Cancel button returns null and restores focus to opener (#pAdd)',
       dlg_can)

    # Backdrop pointerdown closes #dlg with null
    focus_opener(pg, '#bPlay')
    R("window.__ov4Res = '__pending__'; askText('Backdrop test', 'Y').then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'dlgI'", timeout=4000)
    pg.mouse.click(6, 6)
    pg.evaluate(WAIT_FRAME)
    dlg_bg = J(R, "({hidden: document.getElementById('dlg').hidden, res: window.__ov4Res})")
    ok(dlg_bg['hidden'] and dlg_bg['res'] is None,
       'askText (#dlg) backdrop click closes dialog and resolves null',
       dlg_bg)

    # =========================================================================
    # 3. Part a: askChoice (#cdlg) — .pri focus, .ovkh.cdk hint, Tab trap,
    #    Escape/Enter/click/backdrop focus return, no duplicate hint, safe
    #    disconnected opener
    # =========================================================================
    focus_opener(pg, '#bLogo')
    R(r"""window.__ov4Res = '__pending__';
      askChoice('Close “Song”?', 'Save before closing?', [
        { label: 'Cancel', v: null },
        { label: 'Don’t save', v: 'del', cls: 'dng' },
        { label: 'Save…', v: 'save', cls: 'pri' },
      ], ICSAVE).then(v => { window.__ov4Res = v; });""")
    pg.wait_for_function("()=>document.activeElement && !!document.activeElement.closest('#cdB')", timeout=4000)
    pg.evaluate(WAIT_FRAME)

    cdlg_open = J(R, r"""(() => {
      const m = document.getElementById('cdlg');
      const hints = m.querySelectorAll('.ovkh');
      const ic = document.getElementById('cdI');
      return {
        shown: !m.hidden,
        activeIdx: document.activeElement && document.activeElement.dataset.i,
        activeTxt: document.activeElement && document.activeElement.textContent,
        hintCount: hints.length,
        hintText: hints[0] ? hints[0].textContent : '',
        hintCls: hints[0] ? hints[0].className : '',
        iconHidden: ic.hidden,
        iconDel: ic.classList.contains('del'),
        ov4bCount: OV4B.open.length,
      };
    })()""")
    ok(cdlg_open['shown'] and cdlg_open['activeIdx'] == '2' and cdlg_open['activeTxt'] == 'Save…'
       and cdlg_open['hintCount'] == 1 and cdlg_open['hintText'] == 'Esc cancel · ↵ Save…'
       and 'cdk' in cdlg_open['hintCls'] and not cdlg_open['iconHidden'] and not cdlg_open['iconDel']
       and cdlg_open['ov4bCount'] == 0,
       'askChoice (#cdlg) focuses .pri button, renders .ovkh.cdk hint, and is excluded from OV4B.open',
       cdlg_open)

    # Forward & backward Tab trap across the 3 choice buttons
    cdlg_tab = run_tab_trap(pg, '#cdlg', forward_n=12, back_n=9)
    ok(not cdlg_tab['escaped_fwd'] and not cdlg_tab['escaped_back']
       and cdlg_tab['fwd_unique'] == 3 and cdlg_tab['back_unique'] == 3
       and cdlg_tab['fwd_seq'][:4] == ['button[data-i=0]:Cancel', 'button[data-i=1]:Don’t save', 'button[data-i=2]:Save…', 'button[data-i=0]:Cancel']
       and cdlg_tab['back_seq'][:4] == ['button[data-i=1]:Don’t save', 'button[data-i=0]:Cancel', 'button[data-i=2]:Save…', 'button[data-i=1]:Don’t save'],
       'askChoice (#cdlg) wraps Tab and Shift+Tab cleanly across all choice buttons without escaping',
       {'fwd': cdlg_tab['fwd_seq'][:6], 'back': cdlg_tab['back_seq'][:6]})

    # External blur recovery inside #cdlg
    pg.evaluate("document.activeElement && document.activeElement.blur()")
    pg.keyboard.press('Tab')
    crec_f = pg.evaluate("window.__ov4.active('#cdlg')")
    pg.evaluate("document.activeElement && document.activeElement.blur()")
    pg.keyboard.press('Shift+Tab')
    crec_b = pg.evaluate("window.__ov4.active('#cdlg')")
    ok(crec_f['inside'] and crec_f['txt'] == 'Cancel'
       and crec_b['inside'] and crec_b['txt'] == 'Save…',
       'askChoice (#cdlg) pulls escaped focus back to first button on Tab and last button on Shift+Tab',
       {'fwd': crec_f, 'back': crec_b})

    # Escape cancels #cdlg and returns focus to #bLogo
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    cdlg_esc = J(R, "({hidden: document.getElementById('cdlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(cdlg_esc['hidden'] and cdlg_esc['res'] is None and cdlg_esc['active'] == 'bLogo',
       'askChoice (#cdlg) Escape cancels with null and returns focus to opener (#bLogo)',
       cdlg_esc)

    # Reopen with ICDEL + Enter activates .pri; single .ovkh node reused & updated
    focus_opener(pg, '#pAdd')
    R(r"""window.__ov4Res = '__pending__';
      askChoice('Delete?', 'Cannot be undone.', [
        { label: 'Go back', v: null },
        { label: 'Delete', v: 1, cls: 'dng pri' },
      ], ICDEL).then(v => { window.__ov4Res = v; });""")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.dataset && document.activeElement.dataset.i === '1'", timeout=4000)
    cdlg_re = J(R, r"""({
      hintCount: document.querySelectorAll('#cdlg .ovkh').length,
      hintText: document.querySelector('#cdlg .cdk').textContent,
      iconDel: document.getElementById('cdI').classList.contains('del'),
    })""")
    pg.keyboard.press('Enter')
    pg.evaluate(WAIT_FRAME)
    cdlg_ent = J(R, "({hidden: document.getElementById('cdlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(cdlg_re['hintCount'] == 1 and cdlg_re['hintText'] == 'Esc cancel · ↵ Delete' and cdlg_re['iconDel']
       and cdlg_ent['hidden'] and cdlg_ent['res'] == 1 and cdlg_ent['active'] == 'pAdd',
       'askChoice (#cdlg) reuses single .ovkh.cdk node, sets .del icon, Enter resolves .pri and returns focus (#pAdd)',
       {'re': cdlg_re, 'ent': cdlg_ent})

    # Fallback without .pri button + click choice + backdrop click
    focus_opener(pg, '#bPlay')
    R(r"""window.__ov4Res = '__pending__';
      askChoice('Pick one', 'No primary class.', [
        { label: 'First', v: 'a' },
        { label: 'Second', v: 'b' },
      ]).then(v => { window.__ov4Res = v; });""")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.dataset && document.activeElement.dataset.i === '0'", timeout=4000)
    cdlg_nopri = J(R, r"""({
      hintText: document.querySelector('#cdlg .cdk').textContent,
      iconHidden: document.getElementById('cdI').hidden,
      activeTxt: document.activeElement && document.activeElement.textContent,
    })""")
    pg.locator('#cdB button[data-i="1"]').click()
    pg.evaluate(WAIT_FRAME)
    cdlg_clk = J(R, "({hidden: document.getElementById('cdlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(cdlg_nopri['hintText'] == 'Esc cancel · ↵ First' and cdlg_nopri['iconHidden'] and cdlg_nopri['activeTxt'] == 'First'
       and cdlg_clk['hidden'] and cdlg_clk['res'] == 'b' and cdlg_clk['active'] == 'bPlay',
       'askChoice (#cdlg) falls back to first button when no .pri is set; clicking choice returns focus (#bPlay)',
       {'nopri': cdlg_nopri, 'clk': cdlg_clk})

    # Backdrop click on #cdlg cancels and restores focus
    focus_opener(pg, '#bLogo')
    R("window.__ov4Res = '__pending__'; askChoice('Backdrop?', 'Click outside.', [{label:'Cancel',v:null},{label:'OK',v:1,cls:'pri'}]).then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>document.activeElement && !!document.activeElement.closest('#cdB')", timeout=4000)
    pg.mouse.click(6, 6)
    pg.evaluate(WAIT_FRAME)
    cdlg_bg = J(R, "({hidden: document.getElementById('cdlg').hidden, res: window.__ov4Res, active: document.activeElement && document.activeElement.id})")
    ok(cdlg_bg['hidden'] and cdlg_bg['res'] is None and cdlg_bg['active'] == 'bLogo',
       'askChoice (#cdlg) backdrop click cancels with null and returns focus to opener (#bLogo)',
       cdlg_bg)

    # Disconnected opener safety (ovOpenerBack checks a.isConnected)
    R(r"""(() => {
      const btn = document.createElement('button');
      btn.id = '__ov4TmpBtn';
      btn.textContent = 'Temp';
      document.body.appendChild(btn);
      btn.focus();
      window.__ov4Res = '__pending__';
      askChoice('Gone opener', 'Safe close.', [{ label: 'OK', v: 1, cls: 'pri' }]).then(v => { window.__ov4Res = v; });
      btn.remove();
    })()""")
    pg.wait_for_function("()=>!document.getElementById('cdlg').hidden", timeout=4000)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    cdlg_gone = J(R, "({hidden: document.getElementById('cdlg').hidden, res: window.__ov4Res})")
    ok(cdlg_gone['hidden'] and cdlg_gone['res'] is None,
       'ovOpenerBack handles a removed opener element cleanly without throwing',
       cdlg_gone)

    # =========================================================================
    # 4. Part b (OV4B): static .modal sheets (#np, #mset, #ib, #set)
    # =========================================================================

    # 4a. New project (#np) — 40 forward Tabs + 15 Shift+Tabs + blur recovery + Escape return
    focus_opener(pg, '#pAdd')
    R("npOpen()")
    pg.evaluate(WAIT_FRAME)
    np_open = J(R, "({shown: !document.getElementById('np').hidden, tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    np_tab = run_tab_trap(pg, '#np', forward_n=40, back_n=15)
    pg.evaluate("document.activeElement && document.activeElement.blur()")
    pg.keyboard.press('Tab')
    np_rec_f = pg.evaluate("window.__ov4.active('#np')")
    pg.evaluate("document.activeElement && document.activeElement.blur()")
    pg.keyboard.press('Shift+Tab')
    np_rec_b = pg.evaluate("window.__ov4.active('#np')")
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    np_close = J(R, "({hidden: document.getElementById('np').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(np_open['shown'] and np_open['tracked'] == ['np'] and np_open['from'] == 'pAdd'
       and not np_tab['escaped_fwd'] and not np_tab['escaped_back'] and np_tab['fwd_unique'] >= 8
       and np_rec_f['inside'] and np_rec_f['id'] == 'npX'
       and np_rec_b['inside'] and np_rec_b['id'] == 'npGo'
       and np_close['hidden'] and np_close['tracked'] == 0 and np_close['active'] == 'pAdd',
       'OV4B New project (#np): 40 Tabs + 15 Shift+Tabs stay inside, blur recovers to #npX/#npGo, Escape returns focus to #pAdd',
       {'open': np_open, 'uniq': np_tab['fwd_unique'], 'rec': [np_rec_f['id'], np_rec_b['id']], 'close': np_close})

    # 4b. Metronome setup (#mset) — 40 forward Tabs, skips hidden tab panels, dynamic tab switch, #msDone returns focus
    focus_opener(pg, '#bPlay')
    R("$('#mset').hidden = false; renderMset(); $('#msTabs [data-mt=gen]').click();")
    pg.evaluate(WAIT_FRAME)
    ms_open = J(R, "({shown: !document.getElementById('mset').hidden, tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    ms_tab = run_tab_trap(pg, '#mset', forward_n=40, back_n=12)
    # Hidden tab panels ([data-mp=snd], [data-mp=pat]) must never be visited while on General tab
    ms_hid_hit = [k for k in ms_tab['fwd_seq'] + ms_tab['back_seq'] if '#msHi' in k or '#patN' in k]
    # Switch to Click patterns tab and confirm Tab reaches #patN and stays trapped
    pg.locator('#msTabs [data-mt="pat"]').click()
    pg.evaluate(WAIT_FRAME)
    ms_pat_tab = run_tab_trap(pg, '#mset', forward_n=25, back_n=8)
    pg.locator('#msDone').click()
    pg.evaluate(WAIT_FRAME)
    ms_close = J(R, "({hidden: document.getElementById('mset').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(ms_open['shown'] and ms_open['tracked'] == ['mset'] and ms_open['from'] == 'bPlay'
       and not ms_tab['escaped_fwd'] and not ms_tab['escaped_back'] and ms_tab['fwd_unique'] >= 10
       and not ms_hid_hit
       and not ms_pat_tab['escaped_fwd'] and not ms_pat_tab['escaped_back']
       and any('#patN' in k for k in ms_pat_tab['fwd_seq'] + ms_pat_tab['back_seq'])
       and ms_close['hidden'] and ms_close['tracked'] == 0 and ms_close['active'] == 'bPlay',
       'OV4B Metronome setup (#mset): 40 Tabs stay inside, skips hidden tabs, adapts to Click patterns tab, #msDone returns focus to #bPlay',
       {'open': ms_open, 'uniq': ms_tab['fwd_unique'], 'hid': ms_hid_hit, 'close': ms_close})

    # 4c. Instrument browser (#ib) — disabled #ibAdd skipped, first Tab pulls focus in, Escape returns focus
    focus_opener(pg, '#bLogo')
    R("openBrowser(null)")
    pg.evaluate(WAIT_FRAME)
    ib_open = J(R, "({shown: !document.getElementById('ib').hidden, addDis: document.getElementById('ibAdd').disabled, tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    ib_tab = run_tab_trap(pg, '#ib', forward_n=25, back_n=10)
    ib_add_hit = [k for k in ib_tab['fwd_seq'] + ib_tab['back_seq'] if '#ibAdd' in k]
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    ib_close = J(R, "({hidden: document.getElementById('ib').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(ib_open['shown'] and ib_open['addDis'] and ib_open['tracked'] == ['ib'] and ib_open['from'] == 'bLogo'
       and not ib_tab['escaped_fwd'] and not ib_tab['escaped_back'] and not ib_tab['disabled_hits']
       and not ib_add_hit and ib_tab['fwd_unique'] >= 3
       and ib_close['hidden'] and ib_close['tracked'] == 0 and ib_close['active'] == 'bLogo',
       'OV4B Instrument browser (#ib): pulls focus inside on Tab, skips disabled #ibAdd, traps Tab/Shift+Tab, Escape returns focus to #bLogo',
       {'open': ib_open, 'uniq': ib_tab['fwd_unique'], 'addHit': ib_add_hit, 'close': ib_close})

    # 4d. Settings (#set) — Tab trap & #setDone focus return
    focus_opener(pg, '#bLogo')
    R("openSettings('general')")
    pg.evaluate(WAIT_FRAME)
    set_open = J(R, "({shown: !document.getElementById('set').hidden, tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    set_tab = run_tab_trap(pg, '#set', forward_n=20, back_n=10)
    pg.locator('#setDone').click()
    pg.evaluate(WAIT_FRAME)
    set_close = J(R, "({hidden: document.getElementById('set').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(set_open['shown'] and set_open['tracked'] == ['set'] and set_open['from'] == 'bLogo'
       and not set_tab['escaped_fwd'] and not set_tab['escaped_back'] and set_tab['fwd_unique'] >= 6
       and set_close['hidden'] and set_close['tracked'] == 0 and set_close['active'] == 'bLogo',
       'OV4B Settings (#set): Tab and Shift+Tab stay inside, #setDone returns focus to #bLogo',
       {'open': set_open, 'uniq': set_tab['fwd_unique'], 'close': set_close})

    # =========================================================================
    # 5. Part b (OV4B): dynamically appended/removed .modal sheets
    #    (#stq, #impq, #nbVst, #updDlg, #pfInfo, #a2m)
    # =========================================================================

    # 5a. Stem split (#stq via stemAsk)
    focus_opener(pg, '#bPlay')
    R("window.__ov4Res = '__pending__'; stemAsk('Breakbeat').then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>!!document.getElementById('stq')", timeout=4000)
    pg.evaluate(WAIT_FRAME)
    stq_open = J(R, "({tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    stq_tab = run_tab_trap(pg, '#stq', forward_n=18, back_n=10)
    pg.locator('#stNo').click()
    pg.evaluate(WAIT_FRAME)
    stq_close = J(R, "({gone: !document.getElementById('stq'), res: window.__ov4Res, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(stq_open['tracked'] == ['stq'] and stq_open['from'] == 'bPlay'
       and not stq_tab['escaped_fwd'] and not stq_tab['escaped_back'] and stq_tab['fwd_unique'] >= 6
       and stq_close['gone'] and stq_close['res'] is None and stq_close['tracked'] == 0 and stq_close['active'] == 'bPlay',
       'OV4B Stem split (#stq): dynamic childList tracked, Tab/Shift+Tab trapped, Cancel removes sheet and returns focus to #bPlay',
       {'open': stq_open, 'uniq': stq_tab['fwd_unique'], 'close': stq_close})

    # 5b. Import audio (#impq via impAsk)
    focus_opener(pg, '#pAdd')
    R(r"""(() => {
      ensureCtx();
      const buf = ctx.createBuffer(1, 22050, 44100);
      const ch = buf.getChannelData(0);
      for (let i = 0; i < ch.length; i++) ch[i] = Math.sin(2 * Math.PI * 440 * i / 44100) * 0.25;
      window.__ov4TestBuf = buf;
      window.__ov4Res = '__pending__';
      impAsk('Loop.wav', buf, false).then(v => { window.__ov4Res = v; });
    })()""")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'impOK'", timeout=4000)
    pg.evaluate(WAIT_FRAME)
    imp_open = J(R, "({tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    imp_tab = run_tab_trap(pg, '#impq', forward_n=12, back_n=8)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    imp_close = J(R, "({gone: !document.getElementById('impq'), res: window.__ov4Res, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(imp_open['tracked'] == ['impq'] and imp_open['from'] == 'pAdd'
       and not imp_tab['escaped_fwd'] and not imp_tab['escaped_back'] and imp_tab['fwd_unique'] >= 3
       and imp_close['gone'] and imp_close['res'] is None and imp_close['tracked'] == 0 and imp_close['active'] == 'pAdd',
       'OV4B Import audio (#impq): dynamic sheet tracked, Tab/Shift+Tab trapped, Escape returns focus to #pAdd',
       {'open': imp_open, 'uniq': imp_tab['fwd_unique'], 'close': imp_close})

    # 5c. VST3 plug-ins (#nbVst via nbVstOpen)
    focus_opener(pg, '#bPlay')
    R("nbVstOpen()")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.classList.contains('nbvq')", timeout=4000)
    pg.evaluate(WAIT_FRAME)
    vst_open = J(R, "({tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    vst_tab = run_tab_trap(pg, '#nbVst', forward_n=12, back_n=9)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    vst_close = J(R, "({gone: !document.getElementById('nbVst'), tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(vst_open['tracked'] == ['nbVst'] and vst_open['from'] == 'bPlay'
       and not vst_tab['escaped_fwd'] and not vst_tab['escaped_back'] and vst_tab['fwd_unique'] == 3
       and vst_close['gone'] and vst_close['tracked'] == 0 and vst_close['active'] == 'bPlay',
       'OV4B VST3 plug-ins (#nbVst): Tab/Shift+Tab wraps cleanly across search/Scan/Close, Escape returns focus to #bPlay',
       {'open': vst_open, 'uniq': vst_tab['fwd_unique'], 'close': vst_close})

    # 5d. Updates (#updDlg via updOpen)
    focus_opener(pg, '#bLogo')
    R("updOpen()")
    pg.wait_for_function("()=>!!document.querySelector('#updDlg .cdb button[data-up]')", timeout=6000)
    pg.evaluate(WAIT_FRAME)
    upd_open = J(R, "({tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    upd_tab = run_tab_trap(pg, '#updDlg', forward_n=10, back_n=6)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    upd_close = J(R, "({gone: !document.getElementById('updDlg'), tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(upd_open['tracked'] == ['updDlg'] and upd_open['from'] == 'bLogo'
       and not upd_tab['escaped_fwd'] and not upd_tab['escaped_back'] and upd_tab['fwd_unique'] >= 2
       and upd_close['gone'] and upd_close['tracked'] == 0 and upd_close['active'] == 'bLogo',
       'OV4B Updates (#updDlg): Tab/Shift+Tab trapped inside update sheet, Escape closes and returns focus to #bLogo',
       {'open': upd_open, 'uniq': upd_tab['fwd_unique'], 'close': upd_close})

    # 5e. Song info (#pfInfo via pfInfoSheet — includes <textarea> and hidden #pfCvDel)
    focus_opener(pg, '#bPlay')
    R("pfInfoSheet()")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'pfITitle'", timeout=4000)
    pg.evaluate(WAIT_FRAME)
    pfi_open = J(R, "({tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    pfi_tab = run_tab_trap(pg, '#pfInfo', forward_n=20, back_n=12)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    pfi_close = J(R, "({gone: !document.getElementById('pfInfo'), tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(pfi_open['tracked'] == ['pfInfo'] and pfi_open['from'] == 'bPlay'
       and not pfi_tab['escaped_fwd'] and not pfi_tab['escaped_back']
       and any('textarea#pfINotes' in k for k in pfi_tab['fwd_seq'])
       and not any('#pfCvDel' in k for k in pfi_tab['fwd_seq'] + pfi_tab['back_seq'])
       and pfi_close['gone'] and pfi_close['tracked'] == 0 and pfi_close['active'] == 'bPlay',
       'OV4B Song info (#pfInfo): Tab visits <textarea#pfINotes>, skips hidden #pfCvDel, Escape returns focus to #bPlay',
       {'open': pfi_open, 'uniq': pfi_tab['fwd_unique'], 'close': pfi_close})

    # 5f. Audio to MIDI (#a2m via openA2M — dynamically created, closed by hidden=true)
    focus_opener(pg, '#pAdd')
    R(r"""(() => {
      const bid = addBuf(window.__ov4TestBuf);
      const t = mkTrack('audio', null, '__ov4TmpAudio');
      const c = mkClip({ start: 0, len: 1, off: 0, name: 'SineTest', buf: bid, dur: window.__ov4TestBuf.duration, gain: 0, fi: 0, fo: 0 });
      t.clips.push(c);
      S.tracks.push(t);
      window.__ov4TmpTid = t.id;
      openA2M(t, c);
    })()""")
    pg.wait_for_function("()=>!!document.querySelector('#a2mS input')", timeout=5000)
    pg.evaluate(WAIT_FRAME)
    a2m_open = J(R, "({shown: !document.getElementById('a2m').hidden, tracked: OV4B.open.map(o => o.m.id), from: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    a2m_tab = run_tab_trap(pg, '#a2m', forward_n=20, back_n=8)
    pg.locator('#a2mCancel').click()
    pg.evaluate(WAIT_FRAME)
    a2m_close = J(R, "({hidden: document.getElementById('a2m').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    R("S.tracks = S.tracks.filter(t => t.id !== window.__ov4TmpTid); delete window.__ov4TmpTid; delete window.__ov4TestBuf;")
    ok(a2m_open['shown'] and a2m_open['tracked'] == ['a2m'] and a2m_open['from'] == 'pAdd'
       and not a2m_tab['escaped_fwd'] and not a2m_tab['escaped_back'] and a2m_tab['fwd_unique'] >= 8
       and a2m_close['hidden'] and a2m_close['tracked'] == 0 and a2m_close['active'] == 'pAdd',
       'OV4B Audio to MIDI (#a2m): created dynamically, Tab/Shift+Tab trapped, Cancel hides sheet and returns focus to #pAdd',
       {'open': a2m_open, 'uniq': a2m_tab['fwd_unique'], 'close': a2m_close})

    # =========================================================================
    # 6. Stacking two OV4B sheets, OV4B.hold hook, and intentional focus move
    # =========================================================================

    # 6a. Stacked OV4B sheets: #np underneath, #nbVst on top
    focus_opener(pg, '#bPlay')
    R("npOpen()")
    pg.evaluate(WAIT_FRAME)
    R("nbVstOpen()")
    pg.wait_for_function("()=>document.activeElement && document.activeElement.classList.contains('nbvq')", timeout=4000)
    pg.evaluate(WAIT_FRAME)
    stk_open = J(R, "({stack: OV4B.open.map(o => o.m.id), from0: OV4B.open[0] && OV4B.open[0].from && OV4B.open[0].from.id})")
    stk_top_tab = run_tab_trap(pg, '#nbVst', forward_n=6, back_n=4)
    # Close top sheet (#nbVst): #np remains tracked and traps Tab
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    stk_mid = J(R, "({goneTop: !document.getElementById('nbVst'), npShown: !document.getElementById('np').hidden, stack: OV4B.open.map(o => o.m.id)})")
    stk_bot_tab = run_tab_trap(pg, '#np', forward_n=8, back_n=4)
    # Close bottom sheet (#np): focus returns to original opener #bPlay
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    stk_end = J(R, "({npHidden: document.getElementById('np').hidden, stack: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(stk_open['stack'] == ['np', 'nbVst'] and stk_open['from0'] == 'bPlay'
       and not stk_top_tab['escaped_fwd'] and not stk_top_tab['escaped_back']
       and stk_mid['goneTop'] and stk_mid['npShown'] and stk_mid['stack'] == ['np']
       and not stk_bot_tab['escaped_fwd'] and not stk_bot_tab['escaped_back']
       and stk_end['npHidden'] and stk_end['stack'] == 0 and stk_end['active'] == 'bPlay',
       'OV4B stacked sheets (#np + #nbVst): top traps first, then underlying traps after top closes, bottom returns focus to #bPlay',
       {'open': stk_open, 'mid': stk_mid, 'end': stk_end})

    # 6b. OV4B.hold suppresses focus return while returning true
    focus_opener(pg, '#bPlay')
    R("OV4B.hold = () => true; $('#mset').hidden = false; renderMset();")
    pg.evaluate(WAIT_FRAME)
    pg.locator('#msDone').click()
    pg.evaluate(WAIT_FRAME)
    hold_st = J(R, "({hidden: document.getElementById('mset').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    R("delete OV4B.hold;")
    ok(hold_st['hidden'] and hold_st['tracked'] == 0 and hold_st['active'] != 'bPlay',
       'OV4B.hold hook suppresses automatic focus return when returning true',
       hold_st)

    # 6c. Intentional focus transfer outside closing sheet is NOT overridden by ov4Sync
    focus_opener(pg, '#bPlay')
    R("$('#mset').hidden = false; renderMset();")
    pg.evaluate(WAIT_FRAME)
    R("$('#mset').hidden = true; $('#pAdd').focus({ preventScroll: true });")
    pg.evaluate(WAIT_FRAME)
    xfer_st = J(R, "({hidden: document.getElementById('mset').hidden, tracked: OV4B.open.length, active: document.activeElement && document.activeElement.id})")
    ok(xfer_st['hidden'] and xfer_st['tracked'] == 0 and xfer_st['active'] == 'pAdd',
       'OV4B preserves an intentional focus transfer outside the closing sheet instead of snapping back to the old opener',
       xfer_st)

    # =========================================================================
    # 7. Light performance mode (body.lite) & Light theme compatibility
    # =========================================================================
    R(r"""(() => {
      window.__ov4Save = { pm: UI.pm, liteMan: UI.liteMan };
      if (typeof pmApply === 'function') { UI.pm = 'light'; UI.liteMan = true; pmApply(); }
    })()""")
    pg.evaluate(WAIT_FRAME)
    focus_opener(pg, '#bLogo')
    R("window.__ov4Res = '__pending__'; askChoice('Lite check', 'Works in Light performance mode.', [{label:'No',v:0},{label:'Yes',v:1,cls:'pri'}]).then(v => { window.__ov4Res = v; });")
    pg.wait_for_function("()=>document.activeElement && !!document.activeElement.closest('#cdB')", timeout=4000)
    lite_tab = run_tab_trap(pg, '#cdlg', forward_n=4, back_n=4)
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    lite_st = J(R, "({lite: document.body.classList.contains('lite'), hidden: document.getElementById('cdlg').hidden, active: document.activeElement && document.activeElement.id})")
    ok(lite_st['lite'] and not lite_tab['escaped_fwd'] and not lite_tab['escaped_back']
       and lite_st['hidden'] and lite_st['active'] == 'bLogo',
       'Light performance mode (body.lite) preserves Tab trap and focus return on #cdlg',
       lite_st)

    # Light theme check (if available)
    has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
    if has_light_tm:
        R("window.__ov4PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');")
        pg.wait_for_timeout(300)
        focus_opener(pg, '#pAdd')
        R("window.__ov4Res = '__pending__'; askText('Light theme', 'Test').then(v => { window.__ov4Res = v; });")
        pg.wait_for_function("()=>document.activeElement && document.activeElement.id === 'dlgI'", timeout=4000)
        ltm_tab = run_tab_trap(pg, '#dlg', forward_n=6, back_n=6)
        ltm_hint = J(R, "({light: document.documentElement.classList.contains('tm-light'), op: parseFloat(getComputedStyle(document.querySelector('#dlg .ovkh')).opacity)})")
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        ltm_back = J(R, "({hidden: document.getElementById('dlg').hidden, active: document.activeElement && document.activeElement.id})")
        R("if (window.__ov4PrevTm && window.__ov4PrevTm.id) lfTmPick(window.__ov4PrevTm.id, window.__ov4PrevTm.mode || 'dark');")
        pg.wait_for_timeout(200)
        ok(ltm_hint['light'] and ltm_hint['op'] >= 0.5
           and not ltm_tab['escaped_fwd'] and not ltm_tab['escaped_back']
           and ltm_back['hidden'] and ltm_back['active'] == 'pAdd',
           'Light theme preserves readable .ovkh key hint, Tab trap, and focus return',
           {'hint': ltm_hint, 'back': ltm_back})

    # =========================================================================
    # Cleanup & zero console / page errors
    # =========================================================================
    R(r"""(() => {
      const q = window.__ov4Save;
      if (q && typeof pmApply === 'function') {
        UI.pm = q.pm;
        UI.liteMan = q.liteMan;
        pmApply();
      }
      saveUI();
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:4])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
