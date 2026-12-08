#!/usr/bin/env python3
# for: task GEM-21
# target: task OV6b (lane F, overlays, pick T3 — OV_TIPS 34 entries, empty-title ovT3Lab fallback, ovT3Named last resort, ovT3Val read-outs, ST_HOOKS/ST9 help-line integration & tooltip live fixes, v0.319)
"""Task OV6b (lane F, overlays, pick T3 — tooltip texts for unlabelled controls & name+value fallback):
   - OV_TIPS table (34 entries) & TIPS merge:
     * All 34 OV_TIPS keys exist, merge into TIPS with matching values, end with
       :not([data-tip]), and use Fortuan 4:2:1 branding (no stale AudioLab text).
     * :not([data-tip]) yields to a control's own data-tip or title and restores
       the OV_TIPS fallback when data-tip is removed.
   - Main window & floating window OV_TIPS controls:
     * #bpm (name Tempo, live BPM value read-out, description, real hover delay),
       #bpmUp, #bpmDn, .addfxb (Add effect), .fwc (Mixer floating window Close).
     * lfTipKeep keeps button tooltips visible on pointerdown while input
       pointerdown hides them; tutText() inherits OV_TIPS via tipText().
   - Settings window (#set) OV_TIPS controls & ST9 help line (#st9Help):
     * #setX, #setDone, #setQ; ST_HOOKS.helpFor / ST9.show read OV_TIPS via TIPS
       for controls absent from ST9C (#setX, #setQ, #pmSl).
     * General (.pmlink button, #genTour F1, #genKeys ⌘/), Performance (#pmSl
       role=slider aria-valuetext + 24-char truncation), Appearance (#presBtn,
       #set .zm button), Nav (#phRst), Audio (#ttPre button), DAC (#ifdProfSel
       select value), Project file (#pfSave ⌘S, #pfSaveAs ⇧⌘S, #pfOpen ⌘O),
       Export (#exFastB aria-pressed ON/OFF, #exGo).
   - Instrument browser (#ib, Cards view) empty-title ovT3Lab fallback & ovT3Named:
     * Empty-title entries (.ibgo, #ibPlane .ibc, .ibzoom button, #ibKeys .wk)
       populate the heading from ovT3Lab (textContent / aria-label).
     * #ibGrpOn, #ibAutoOn, #ibPh (select value), #ibCancel, #ibAdd.
     * Real ovT3Named controls (#ibRe, #ibTry [data-oc], .ibx2) populate OV_T3.rt
       and render name-only bars without .ovtx.
   - Keyboard piano (#kbov):
     * .kbm [data-km=piano|qwerty|pads] retain their own title text via
       :not([data-tip]), while a title-less probe falls back to OV_TIPS.
     * .kbpow (role=switch, aria-label="Keyboard piano input") resolves via
       ovT3Named and shows both name and ON/OFF read-out.
   - ovT3Named(t) & ovT3Lab(el) unit contracts:
     * Supported control selectors vs ignored elements, aria-label > label span/b
       > label direct text nodes, <=34 char & /^[a-z]{1,2}$/ filters, #tip/#ctxm
       exclusion, ovT3Tgt precedence, and ovT3Lab stripping/length/children rules.
   - ovT3Val(el) read-outs & lfKbd(k) key-cap splitting:
     * select, checkbox, role=switch, aria-valuetext (+ unit split & precedence),
       range/number + dataset.unit, aria-valuenow, aria-pressed, single-control
       wrapper vs multi-control wrapper, >24 char ellipsis; lfKbd glyph/+/space/single.
   - Tooltip live-fix guards, Light performance mode (pmSetStop(1)), Light theme
     (tm-light), and zero console/page errors:
     * lfTipCrop SVG viewBox & width clamping, arrangement/header suppression in
       ovT3Start (excluding .aar/.lnb/#bAut), OV_T3.lfDown suppression, and
       400 ms disconnected-target cleanup watchdog.
   python3 tools/ui-tests/taskOV6b.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const OV_TIPS=' not in SRC or 'function ovT3Named(' not in SRC:
    print('OV6b is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('ov6bi')){"
    "sessionStorage.setItem('ov6bi','1');"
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
            and 'AudioContext' not in m.text
        ):
            logs.append(f"{m.type}: {m.text[:240]}")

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
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000)
    pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("pmSetOn(false);if(typeof UI==='object'){UI.tips=true;saveUI()}if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    return b, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


SNAP_TIP = r"""(() => {
  const t = document.getElementById('tip');
  if (!t) return { vis: false, nm: '', keys: [], pls: 0, val: '', unit: '', tx: '', df: '', hasTv: false, still: false, hov: false };
  const q = s => { const e = t.querySelector(s); return e ? e.textContent : ''; };
  return {
    vis: t.classList.contains('ovt3') && t.classList.contains('on'),
    hov: t.classList.contains('hov'),
    still: t.classList.contains('still'),
    nm: q('.ovtn span'),
    keys: [...t.querySelectorAll('.ovtn .lfkeys kbd')].map(k => k.textContent),
    pls: t.querySelectorAll('.ovtn .lfkeys .lfpl').length,
    val: q('.ovtv'),
    unit: q('.ovtv u'),
    tx: q('.ovtx'),
    df: q('.ovtd'),
    hasTv: !!t.querySelector('.tv svg'),
  };
})()"""

RESET_TIP = r"""(() => {
  try { tipHide(); } catch (e) {}
  if (typeof OV_T3 === 'object' && OV_T3) {
    OV_T3.dis = null;
    OV_T3.lfDown = false;
    OV_T3.warm = 0;
  }
  return 0;
})()"""

EXPECTED_KEYS = [
    '#bpm:not([data-tip])',
    '#bpmUp:not([data-tip])',
    '#bpmDn:not([data-tip])',
    '.addfxb:not([data-tip])',
    '.fwc:not([data-tip])',
    '#setX:not([data-tip])',
    '#setDone:not([data-tip])',
    '#setQ:not([data-tip])',
    '.pmlink button:not([data-tip])',
    '#genTour:not([data-tip])',
    '#genKeys:not([data-tip])',
    '#pmSl:not([data-tip])',
    '#presBtn:not([data-tip])',
    '#set .zm button:not([data-tip])',
    '#phRst:not([data-tip])',
    '#ttPre button:not([data-tip])',
    '#ifdProfSel:not([data-tip])',
    '#pfSave:not([data-tip])',
    '#pfSaveAs:not([data-tip])',
    '#pfOpen:not([data-tip])',
    '#exGo:not([data-tip])',
    '.kbm [data-km=piano]:not([data-tip])',
    '.kbm [data-km=qwerty]:not([data-tip])',
    '.kbm [data-km=pads]:not([data-tip])',
    '.ibgo:not([data-tip])',
    '#ibPlane .ibc:not([data-tip])',
    '#ibGrpOn:not([data-tip])',
    '#ibAutoOn:not([data-tip])',
    '#ibPh:not([data-tip])',
    '#ibKeys .wk:not([data-tip])',
    '#exFastB:not([data-tip])',
    '.ibzoom button:not([data-tip])',
    '#ibCancel:not([data-tip])',
    '#ibAdd:not([data-tip])',
]


with sync_playwright() as p:
    b, pg, R, logs = boot(p)
    try:
        print('version', R("VERSION"), flush=True)

        # Save restorable UI state
        R(r"""(() => {
          window.__ov6bSave = {
            tips: UI.tips,
            ibView: UI.ibView,
            ibGroups: UI.ibGroups,
            ibPianoOff: UI.ibPianoOff,
            kbPiano: UI.kbPiano,
            kbHidden: UI.kbHidden,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            lite: UI.lite,
            liteMan: UI.liteMan,
          };
          return 0;
        })()""")

        # =====================================================================
        # 1. OV_TIPS table integrity, TIPS merge, :not([data-tip]) guard & brand
        # =====================================================================
        tbl = J(R, r"""(() => {
          const keys = typeof OV_TIPS === 'object' && OV_TIPS ? Object.keys(OV_TIPS) : [];
          const mergedOk = keys.every(k => TIPS[k] === OV_TIPS[k]);
          const allGuarded = keys.every(k => k.endsWith(':not([data-tip])'));
          const staleBrand = keys.filter(k => /audiolab/i.test(String(OV_TIPS[k])));
          const fortuanHits = ['#genTour:not([data-tip])', '#phRst:not([data-tip])', '#ifdProfSel:not([data-tip])']
            .every(k => String(OV_TIPS[k] || '').includes('Fortuan 4:2:1'));
          return { n: keys.length, keys, mergedOk, allGuarded, staleBrand, fortuanHits };
        })()""")
        missing_keys = [k for k in EXPECTED_KEYS if k not in tbl['keys']]
        ok(tbl['n'] == 34 and not missing_keys and tbl['mergedOk'] and tbl['allGuarded']
           and not tbl['staleBrand'] and tbl['fortuanHits'],
           'OV_TIPS holds all 34 :not([data-tip]) entries merged into TIPS with Fortuan 4:2:1 branding',
           {'n': tbl['n'], 'missing': missing_keys, 'merged': tbl['mergedOk'],
            'guarded': tbl['allGuarded'], 'stale': tbl['staleBrand'], 'brand': tbl['fortuanHits']})

        guard_res = J(R, r"""(() => {
          const b = document.getElementById('bpmUp');
          const had = b.hasAttribute('data-tip');
          const prev = b.getAttribute('data-tip');
          const defTxt = tipText(b);
          b.dataset.tip = 'Custom bpm|Own tooltip text wins';
          const customTxt = tipText(b);
          if (had) b.setAttribute('data-tip', prev); else b.removeAttribute('data-tip');
          const restoredTxt = tipText(b);
          // Also check title -> data-tip conversion beats :not([data-tip])
          const pr = document.createElement('button');
          pr.className = 'addfxb';
          pr.title = 'Custom add|Own title wins over OV_TIPS';
          const titleTxt = tipText(pr);
          const titleAttrGone = !pr.hasAttribute('title') && pr.dataset.tip === 'Custom add|Own title wins over OV_TIPS';
          return { defTxt, customTxt, restoredTxt, titleTxt, titleAttrGone };
        })()""")
        ok(guard_res['defTxt'].startswith('Tempo up|')
           and guard_res['customTxt'] == 'Custom bpm|Own tooltip text wins'
           and guard_res['restoredTxt'] == guard_res['defTxt']
           and guard_res['titleTxt'] == 'Custom add|Own title wins over OV_TIPS'
           and guard_res['titleAttrGone'],
           ':not([data-tip]) yields to a control\'s own data-tip or title and falls back to OV_TIPS otherwise',
           guard_res)

        # =====================================================================
        # 2. Main window & floating Mixer OV_TIPS + real hover + lfTipKeep + tutText
        # =====================================================================
        R(RESET_TIP)
        pg.mouse.move(900, 500)
        pg.wait_for_timeout(150)
        bpm_box = pg.locator('#bpm').bounding_box()
        delay_ms = J(R, "ovMs('tipDelay')")
        pg.mouse.move(bpm_box['x'] + bpm_box['width'] / 2, bpm_box['y'] + bpm_box['height'] / 2, steps=4)
        pg.wait_for_timeout(int(delay_ms) + 220)
        bpm_hover = J(R, SNAP_TIP)
        cur_bpm = J(R, "String(document.getElementById('bpm').value)")
        ok(bpm_hover['vis'] and bpm_hover['hov'] and bpm_hover['nm'] == 'Tempo'
           and bpm_hover['val'] == cur_bpm and 'Beats per minute' in bpm_hover['tx'],
           'hovering #bpm shows the bottom bar with OV_TIPS text and live BPM read-out',
           {'hover': bpm_hover, 'bpm': cur_bpm})

        # Pointerdown on #bpm (input, not button) hides the tooltip; clicking #bpmUp keeps it (lfTipKeep)
        keep_res = J(R, r"""(() => {
          const bpm = document.getElementById('bpm');
          const up = document.getElementById('bpmUp');
          const dn = document.getElementById('bpmDn');
          // 1. pointerdown on #bpm hides active tip
          tipShow(bpm);
          const beforeInp = document.getElementById('tip').classList.contains('on');
          const inpKeep = lfTipKeep(bpm);
          bpm.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, cancelable: true }));
          const afterInp = document.getElementById('tip').classList.contains('on');
          bpm.dispatchEvent(new PointerEvent('pointerup', { bubbles: true }));
          // 2. pointerdown on #bpmUp (a button) keeps its tip (lfTipKeep === true)
          OV_T3.lfDown = false;
          tipFor = up;
          tipShow(up);
          const btnKeep = lfTipKeep(up);
          up.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, cancelable: true }));
          const afterBtn = document.getElementById('tip').classList.contains('on');
          up.dispatchEvent(new PointerEvent('pointerup', { bubbles: true }));
          OV_T3.lfDown = false;
          // 3. #bpmDn parse & tutText inheritance
          const pUp = ovT3Parse(up, tipText(up));
          const pDn = ovT3Parse(dn, tipText(dn));
          const tutBpm = typeof tutText === 'function' ? tutText(bpm) : '';
          const tutUp = typeof tutText === 'function' ? tutText(up) : '';
          tipHide();
          return { beforeInp, inpKeep, afterInp, btnKeep, afterBtn, pUp, pDn, tutBpm, tutUp };
        })()""")
        ok(keep_res['beforeInp'] and not keep_res['inpKeep'] and not keep_res['afterInp']
           and keep_res['btnKeep'] and keep_res['afterBtn']
           and keep_res['pUp']['nm'] == 'Tempo up' and 'faster' in keep_res['pUp']['tx']
           and keep_res['pDn']['nm'] == 'Tempo down' and 'slower' in keep_res['pDn']['tx']
           and keep_res['tutBpm'].startswith('Tempo|') and keep_res['tutUp'].startswith('Tempo up|'),
           '#bpmUp/#bpmDn use OV_TIPS, lfTipKeep keeps button tips on pointerdown (hides inputs), and tutText reads OV_TIPS',
           keep_res)

        # Device chain .addfxb & floating Mixer .fwc
        chain_fw = J(R, r"""(() => {
          const add = document.querySelector('.addfxb');
          let addRes = null;
          if (add) {
            tipShow(add);
            const t = document.getElementById('tip');
            addRes = {
              raw: tipText(add),
              nm: (t.querySelector('.ovtn span') || {}).textContent || '',
              tx: (t.querySelector('.ovtx') || {}).textContent || '',
              tut: typeof tutText === 'function' ? tutText(add) : '',
            };
            tipHide();
          }
          openMixer();
          const fwc = document.querySelector('#mixWin .fwc');
          let fwcRes = null;
          if (fwc) {
            tipShow(fwc);
            const t = document.getElementById('tip');
            fwcRes = {
              raw: tipText(fwc),
              nm: (t.querySelector('.ovtn span') || {}).textContent || '',
              tx: (t.querySelector('.ovtx') || {}).textContent || '',
            };
            tipHide();
            fwc.click();
          }
          return { addRes, fwcRes };
        })()""")
        ok(chain_fw['addRes'] and chain_fw['addRes']['nm'] == 'Add effect'
           and 'effects browser' in chain_fw['addRes']['tx']
           and chain_fw['addRes']['tut'] == chain_fw['addRes']['raw']
           and chain_fw['fwcRes'] and chain_fw['fwcRes']['nm'] == 'Close window'
           and 'Closes this window' in chain_fw['fwcRes']['tx'],
           '.addfxb and floating window .fwc render their OV_TIPS entries cleanly',
           chain_fw)

        # =====================================================================
        # 3. Settings (#set) OV_TIPS controls + ST9 help line (#st9Help)
        # =====================================================================
        R(RESET_TIP)
        R("openSettings('general');0")
        pg.evaluate(WAIT_FRAME)

        set_chrome = J(R, r"""(() => {
          const check = sel => {
            const el = document.querySelector(sel);
            if (!el) return null;
            tipShow(el);
            const t = document.getElementById('tip');
            const out = {
              nm: (t.querySelector('.ovtn span') || {}).textContent || '',
              keys: [...t.querySelectorAll('.ovtn .lfkeys kbd')].map(k => k.textContent),
              pls: t.querySelectorAll('.ovtn .lfkeys .lfpl').length,
              val: (t.querySelector('.ovtv') || {}).textContent || '',
              tx: (t.querySelector('.ovtx') || {}).textContent || '',
              help: typeof ST_HOOKS === 'object' && ST_HOOKS.helpFor ? ST_HOOKS.helpFor(el) : null,
            };
            tipHide();
            return out;
          };
          // Also drive ST9.show directly on #setX (absent from ST9C -> reads OV_TIPS via TIPS)
          const setX = document.getElementById('setX');
          if (typeof ST9 === 'object' && setX) { ST9.last = null; ST9.show(setX); }
          const st9TxtX = (document.getElementById('st9Help') || {}).textContent || '';
          const setQ = document.getElementById('setQ');
          if (typeof ST9 === 'object' && setQ) { ST9.last = null; ST9.show(setQ); }
          const st9TxtQ = (document.getElementById('st9Help') || {}).textContent || '';
          return {
            setX: check('#setX'),
            setDone: check('#setDone'),
            setQ: check('#setQ'),
            pmlink: check('.pmlink button'),
            genTour: check('#genTour'),
            genKeys: check('#genKeys'),
            st9TxtX,
            st9TxtQ,
          };
        })()""")
        ok(set_chrome['setX'] and set_chrome['setX']['nm'] == 'Close'
           and 'Closes Settings' in set_chrome['setX']['tx']
           and set_chrome['setX']['help'] and 'Closes Settings' in set_chrome['setX']['help']['text']
           and 'Closes Settings' in set_chrome['st9TxtX']
           and set_chrome['setDone'] and set_chrome['setDone']['nm'] == 'Done'
           and set_chrome['setQ'] and set_chrome['setQ']['nm'] == 'Search settings'
           and 'Type a word' in set_chrome['st9TxtQ']
           and set_chrome['pmlink'] and set_chrome['pmlink']['nm'] == 'Performance',
           'Settings chrome (#setX, #setDone, #setQ, .pmlink button) use OV_TIPS and feed ST_HOOKS.helpFor / #st9Help',
           {'setX': set_chrome['setX'], 'setQ': set_chrome['setQ'], 'st9TxtX': set_chrome['st9TxtX'],
            'st9TxtQ': set_chrome['st9TxtQ'], 'pmlink': set_chrome['pmlink']})

        ok(set_chrome['genTour'] and set_chrome['genTour']['nm'] == 'Guided tour'
           and set_chrome['genTour']['keys'] == ['F1'] and set_chrome['genTour']['pls'] == 0
           and 'Fortuan 4:2:1' in set_chrome['genTour']['tx']
           and set_chrome['genKeys'] and set_chrome['genKeys']['nm'] == 'Keyboard shortcuts'
           and set_chrome['genKeys']['keys'] == ['⌘', '/'] and set_chrome['genKeys']['pls'] == 1,
           '#genTour (F1) and #genKeys (⌘ + /) parse shortcut key caps via ovT3Parse + lfKbd',
           {'genTour': set_chrome['genTour'], 'genKeys': set_chrome['genKeys']})

        # Performance page: #pmSl (role=slider, aria-valuetext short & truncated >24 chars, ST9 help line)
        R("ST5.go('perf');0")
        pg.evaluate(WAIT_FRAME)
        perf_res = J(R, r"""(() => {
          const sl = document.getElementById('pmSl');
          if (!sl) return null;
          pmSetOn(false);
          tipShow(sl);
          const offVal = (document.getElementById('tip').querySelector('.ovtv') || {}).textContent || '';
          const offRawVt = sl.getAttribute('aria-valuetext') || '';
          tipHide();
          pmSetStop(2);
          tipShow(sl);
          const t = document.getElementById('tip');
          const onNm = (t.querySelector('.ovtn span') || {}).textContent || '';
          const onVal = (t.querySelector('.ovtv') || {}).textContent || '';
          const onTx = (t.querySelector('.ovtx') || {}).textContent || '';
          const onRawVt = sl.getAttribute('aria-valuetext') || '';
          tipHide();
          const help = typeof ST_HOOKS === 'object' && ST_HOOKS.helpFor ? ST_HOOKS.helpFor(sl) : null;
          pmSetOn(false);
          return { offVal, offRawVt, onNm, onVal, onTx, onRawVt, help };
        })()""")
        ok(perf_res and perf_res['onNm'] == 'How light'
           and 'How far Light mode goes' in perf_res['onTx']
           and perf_res['onVal'] == perf_res['onRawVt'] and len(perf_res['onVal']) > 0
           and len(perf_res['offRawVt']) > 24 and perf_res['offVal'].endswith('…') and len(perf_res['offVal']) == 24
           and perf_res['help'] and 'How far Light mode goes' in perf_res['help']['text'],
           '#pmSl shows OV_TIPS text, reads aria-valuetext (with 24-char truncation when long), and feeds ST_HOOKS.helpFor',
           perf_res)

        # Remaining Settings pages: appearance (#presBtn, #set .zm button), nav (#phRst),
        # audio (#ttPre button), dac (#ifdProfSel), files (#pfSave/#pfSaveAs/#pfOpen), export (#exFastB/#exGo)
        pages_res = J(R, r"""(() => {
          const out = {};
          const visit = (tab, sels) => {
            ST5.go(tab);
            for (const [k, sel] of sels) {
              const el = document.querySelector(sel);
              if (!el) { out[k] = null; continue; }
              tipShow(el);
              const t = document.getElementById('tip');
              out[k] = {
                nm: (t.querySelector('.ovtn span') || {}).textContent || '',
                keys: [...t.querySelectorAll('.ovtn .lfkeys kbd')].map(x => x.textContent),
                pls: t.querySelectorAll('.ovtn .lfkeys .lfpl').length,
                val: (t.querySelector('.ovtv') || {}).textContent || '',
                tx: (t.querySelector('.ovtx') || {}).textContent || '',
              };
              tipHide();
            }
          };
          visit('appearance', [['presBtn', '#presBtn'], ['zmBtn', '#set .zm button']]);
          visit('nav', [['phRst', '#phRst']]);
          visit('audio', [['ttPre', '#ttPre button']]);
          visit('dac', [['ifdProfSel', '#ifdProfSel']]);
          visit('files', [['pfSave', '#pfSave'], ['pfSaveAs', '#pfSaveAs'], ['pfOpen', '#pfOpen']]);
          visit('export', [['exFastB', '#exFastB'], ['exGo', '#exGo']]);
          // Toggle #exFastB aria-pressed to verify ON/OFF live read-out
          const ef = document.getElementById('exFastB');
          if (ef) {
            const prev = ef.getAttribute('aria-pressed');
            ef.setAttribute('aria-pressed', prev === 'true' ? 'false' : 'true');
            out.exFastBFlip = ovT3Val(ef);
            ef.setAttribute('aria-pressed', prev);
          }
          closeSet();
          return out;
        })()""")
        ok(pages_res['presBtn'] and pages_res['presBtn']['nm'] == 'Layout presets'
           and (pages_res['zmBtn'] is None or (pages_res['zmBtn']['nm'] == 'Preview' and 'do nothing' in pages_res['zmBtn']['tx']))
           and pages_res['phRst'] and pages_res['phRst']['nm'] == 'Standard playhead'
           and pages_res['ttPre'] and pages_res['ttPre']['nm'] == 'Test tone pitch'
           and pages_res['ifdProfSel'] and pages_res['ifdProfSel']['nm'] == 'Device profile'
           and len(pages_res['ifdProfSel']['val']) > 0,
           'Appearance, Nav, Audio & DAC OV_TIPS controls render titles, descriptions, and select read-outs',
           {k: pages_res[k] for k in ('presBtn', 'zmBtn', 'phRst', 'ttPre', 'ifdProfSel')})

        ok(pages_res['pfSave'] and pages_res['pfSave']['nm'] == 'Save' and pages_res['pfSave']['keys'] == ['⌘', 'S']
           and pages_res['pfSaveAs'] and pages_res['pfSaveAs']['nm'] == 'Save as' and pages_res['pfSaveAs']['keys'] == ['⇧', '⌘', 'S'] and pages_res['pfSaveAs']['pls'] == 2
           and pages_res['pfOpen'] and pages_res['pfOpen']['nm'] == 'Open' and pages_res['pfOpen']['keys'] == ['⌘', 'O']
           and pages_res['exFastB'] and pages_res['exFastB']['nm'] == 'Fast render' and pages_res['exFastB']['val'] in ('ON', 'OFF')
           and pages_res['exFastBFlip'] and pages_res['exFastBFlip']['n'] != pages_res['exFastB']['val']
           and pages_res['exGo'] and pages_res['exGo']['nm'] == 'Export mix',
           'Project file (#pfSave/#pfSaveAs/#pfOpen key caps) & Export (#exFastB ON/OFF, #exGo) render OV_TIPS cleanly',
           {k: pages_res[k] for k in ('pfSave', 'pfSaveAs', 'pfOpen', 'exFastB', 'exFastBFlip', 'exGo')})

        # =====================================================================
        # 4. Instrument browser (#ib, Cards view): empty-title ovT3Lab + ovT3Named
        # =====================================================================
        R(RESET_TIP)
        R("UI.ibView='cards';UI.ibGroups=true;UI.ibPianoOff=false;openBrowser();0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(300)

        ib_res = J(R, r"""(() => {
          const read = el => {
            if (!el) return null;
            const tgt = ovT3Tgt(el);
            if (!tgt) return { tgt: null };
            tipShow(tgt);
            const t = document.getElementById('tip');
            const out = {
              tgtTag: tgt.tagName,
              nm: (t.querySelector('.ovtn span') || {}).textContent || '',
              val: (t.querySelector('.ovtv') || {}).textContent || '',
              tx: (t.querySelector('.ovtx') || {}).textContent || '',
            };
            tipHide();
            return out;
          };
          const go = document.querySelector('#ib .ibgo');
          const card = document.querySelector('#ibPlane .ibc');
          const grpOn = document.getElementById('ibGrpOn');
          const autoOn = document.getElementById('ibAutoOn');
          const ph = document.getElementById('ibPh');
          const wk = document.querySelector('#ibKeys .wk');
          const zOut = document.querySelector('.ibzoom button[data-z=out]');
          const zFit = document.querySelector('.ibzoom button[data-z=fit]');
          const zIn = document.querySelector('.ibzoom button[data-z=in]');
          const cancel = document.getElementById('ibCancel');
          const add = document.getElementById('ibAdd');
          // Real ovT3Named controls (not in TIPS/OV_TIPS, no title/data-tip)
          const ibRe = document.getElementById('ibRe');
          const ocDn = document.querySelector('#ibTry [data-oc="-1"]');
          const ocUp = document.querySelector('#ibTry [data-oc="1"]');
          const ibx2 = document.querySelector('#ib .ibx2');
          const res = {
            go: read(go),
            goLab: go ? go.textContent.trim() : '',
            card: read(card),
            cardLab: card ? (card.getAttribute('aria-label') || '') : '',
            grpOn: read(grpOn),
            autoOn: read(autoOn),
            ph: read(ph),
            wk: read(wk),
            wkLab: wk ? (wk.getAttribute('aria-label') || '') : '',
            zOut: read(zOut),
            zFit: read(zFit),
            zIn: read(zIn),
            cancel: read(cancel),
            add: read(add),
            ibRe: read(ibRe),
            ocDn: read(ocDn),
            ocUp: read(ocUp),
            ibx2: read(ibx2),
          };
          // Close browser and restore view prefs
          document.getElementById('ib').hidden = true;
          UI.ibView = window.__ov6bSave.ibView;
          UI.ibGroups = window.__ov6bSave.ibGroups;
          UI.ibPianoOff = window.__ov6bSave.ibPianoOff;
          saveUI();
          return res;
        })()""")

        ok(ib_res['go'] and ib_res['go']['nm'] == ib_res['goLab'] and 'Jumps to this group' in ib_res['go']['tx']
           and ib_res['card'] and ib_res['card']['nm'] == ib_res['cardLab'] and 'Click to hear it' in ib_res['card']['tx']
           and ib_res['wk'] and ib_res['wk']['nm'] == ib_res['wkLab'] and 'Plays this note' in ib_res['wk']['tx']
           and ib_res['zOut'] and ib_res['zOut']['nm'] == 'Zoom out' and 'Changes how large' in ib_res['zOut']['tx']
           and ib_res['zFit'] and ib_res['zFit']['nm'] == 'Fit' and 'Fit shows them all' in ib_res['zFit']['tx']
           and ib_res['zIn'] and ib_res['zIn']['nm'] == 'Zoom in' and 'Changes how large' in ib_res['zIn']['tx'],
           'empty-title OV_TIPS browser entries (.ibgo, .ibc, #ibKeys .wk, .ibzoom) derive their heading from ovT3Lab',
           {k: ib_res[k] for k in ('go', 'card', 'wk', 'zOut', 'zFit', 'zIn')})

        ok(ib_res['grpOn'] and ib_res['grpOn']['nm'] == 'Groups' and ib_res['grpOn']['val'] == 'ON'
           and 'Sorts the list into groups' in ib_res['grpOn']['tx']
           and ib_res['autoOn'] and ib_res['autoOn']['nm'] == 'Autoplay' and ib_res['autoOn']['val'] in ('ON', 'OFF')
           and ib_res['ph'] and ib_res['ph']['nm'] == 'Phrase to play' and len(ib_res['ph']['val']) > 0
           and ib_res['cancel'] and ib_res['cancel']['nm'] == 'Cancel'
           and ib_res['add'] and ib_res['add']['nm'] == 'Add',
           'browser OV_TIPS controls (#ibGrpOn, #ibAutoOn, #ibPh, #ibCancel, #ibAdd) render names, values and descriptions',
           {k: ib_res[k] for k in ('grpOn', 'autoOn', 'ph', 'cancel', 'add')})

        ok(ib_res['ibRe'] and ib_res['ibRe']['nm'] == 'Play again' and ib_res['ibRe']['tx'] == ''
           and ib_res['ocDn'] and ib_res['ocDn']['nm'] == 'Octave down' and ib_res['ocDn']['tx'] == ''
           and ib_res['ocUp'] and ib_res['ocUp']['nm'] == 'Octave up' and ib_res['ocUp']['tx'] == ''
           and ib_res['ibx2'] and ib_res['ibx2']['nm'] == 'Close' and ib_res['ibx2']['tx'] == '',
           'real un-tipped browser controls (#ibRe, [data-oc], .ibx2) resolve via ovT3Named into name-only tooltips',
           {k: ib_res[k] for k in ('ibRe', 'ocDn', 'ocUp', 'ibx2')})

        # =====================================================================
        # 5. Keyboard piano (#kbov): :not([data-tip]) yield + fallback + .kbpow switch
        # =====================================================================
        R(RESET_TIP)
        kb_res = J(R, r"""(() => {
          UI.kbPiano = true;
          UI.kbHidden = false;
          kbSync();
          const ov = document.getElementById('kbov');
          const pBtn = ov.querySelector('.kbm [data-km=piano]');
          const qBtn = ov.querySelector('.kbm [data-km=qwerty]');
          const dBtn = ov.querySelector('.kbm [data-km=pads]');
          const pow = ov.querySelector('.kbpow');
          const ownP = pBtn ? tipText(pBtn) : '';
          const ownQ = qBtn ? tipText(qBtn) : '';
          const ownD = dBtn ? tipText(dBtn) : '';
          // Probe matching .kbm [data-km=piano] with no title/data-tip gets OV_TIPS fallback
          const wrap = document.createElement('div');
          wrap.className = 'kbm';
          const pb = document.createElement('button');
          pb.dataset.km = 'piano';
          wrap.appendChild(pb);
          const fbP = tipText(pb);
          // .kbpow (role=switch, aria-checked, aria-label) resolves via ovT3Named + ovT3Val
          let powRes = null;
          if (pow) {
            const tgt = ovT3Tgt(pow);
            if (tgt) {
              tipShow(tgt);
              const t = document.getElementById('tip');
              powRes = {
                isPow: tgt === pow,
                nm: (t.querySelector('.ovtn span') || {}).textContent || '',
                val: (t.querySelector('.ovtv') || {}).textContent || '',
                tx: (t.querySelector('.ovtx') || {}).textContent || '',
              };
              tipHide();
            }
          }
          UI.kbPiano = window.__ov6bSave.kbPiano;
          UI.kbHidden = window.__ov6bSave.kbHidden;
          kbSync();
          return { ownP, ownQ, ownD, fbP, powRes };
        })()""")
        ok('how many rows' in kb_res['ownP']
           and 'which computer key' in kb_res['ownQ']
           and 'drum pads' in kb_res['ownD']
           and kb_res['fbP'] == 'Piano|Shows the keyboard piano as piano keys.'
           and kb_res['powRes'] and kb_res['powRes']['isPow']
           and kb_res['powRes']['nm'] == 'Keyboard piano input'
           and kb_res['powRes']['val'] in ('ON', 'OFF')
           and kb_res['powRes']['tx'] == '',
           'keyboard piano .kbm buttons keep own titles via :not([data-tip]), probe uses OV_TIPS, and .kbpow uses ovT3Named + ON/OFF',
           kb_res)

        # =====================================================================
        # 6. ovT3Named(t) & ovT3Lab(el) unit contracts & edge cases
        # =====================================================================
        named_res = J(R, r"""(() => {
          const box = document.createElement('div');
          box.id = 'ov6bProbeBox';
          box.style.cssText = 'position:fixed;left:40px;top:40px;visibility:hidden;pointer-events:none';
          box.innerHTML = `
            <button id="pAria" aria-label="  Trimmed Label  ">X</button>
            <label><span>Span Name</span><input id="pSpanChk" type="checkbox" checked></label>
            <label><b>Bold Name</b><select id="pBoldSel"><option>Warm</option><option selected>Bright</option></select></label>
            <label>Direct Text <input id="pTextRng" type="range" min="0" max="100" value="42" data-unit="%"></label>
            <div id="pSlider" role="slider" aria-label="Stereo spread" aria-valuetext="64 %"></div>
            <div id="pSwitch" role="switch" aria-checked="false" aria-label="Mono bass"></div>
            <button id="pTiny1" aria-label="a">a</button>
            <button id="pTiny2" aria-label="xy">xy</button>
            <button id="pUpper2" aria-label="OK">OK</button>
            <button id="pAlphaNum" aria-label="a1">a1</button>
            <button id="pThree" aria-label="abc">abc</button>
            <button id="pLen34" aria-label="1234567890123456789012345678901234">34</button>
            <button id="pLen35" aria-label="12345678901234567890123456789012345">35</button>
            <button id="pEmpty" aria-label="   ">NoLabel</button>
            <div id="pPlainDiv" aria-label="Div label">Div</div>
            <input id="pTextInp" type="text" aria-label="Text box" value="hi">
            <button id="pExplicit" aria-label="Named fallback" data-tip="Explicit|Explicit wins">E</button>
            <button id="pLabMenu"><span class="mlab">Menu row ⌘K</span></button>
            <button id="pLabMany"><span>A</span><span>B</span><span>C</span></button>
            <button id="pLabOne">Z</button>
          `;
          document.body.appendChild(box);
          try {
            const q = id => document.getElementById(id);
            const run = el => {
              const r = ovT3Named(el);
              return r ? { ok: true, same: r === el, rt: OV_T3.rt.get(r), val: ovT3Val(r) } : { ok: false };
            };
            // Inside #tip exclusion
            if (!TIPEL) { tipShow(document.getElementById('bpm')); tipHide(); }
            const inTipBtn = document.createElement('button');
            inTipBtn.setAttribute('aria-label', 'Inside tip');
            TIPEL.appendChild(inTipBtn);
            const inTipRes = ovT3Named(inTipBtn);
            inTipBtn.remove();
            // Inside #ctxm exclusion
            const ctxm = document.getElementById('ctxm');
            let inCtxRes = null;
            if (ctxm) {
              const cb = document.createElement('button');
              cb.setAttribute('aria-label', 'Inside menu');
              ctxm.appendChild(cb);
              inCtxRes = ovT3Named(cb);
              cb.remove();
            }
            // Precedence in ovT3Tgt: explicit data-tip beats ovT3Named
            const expTgt = ovT3Tgt(q('pExplicit'));
            const expTxt = expTgt ? tipText(expTgt) : null;
            return {
              aria: run(q('pAria')),
              spanChk: run(q('pSpanChk')),
              boldSel: run(q('pBoldSel')),
              textRng: run(q('pTextRng')),
              slider: run(q('pSlider')),
              sw: run(q('pSwitch')),
              tiny1: run(q('pTiny1')),
              tiny2: run(q('pTiny2')),
              upper2: run(q('pUpper2')),
              alphaNum: run(q('pAlphaNum')),
              three: run(q('pThree')),
              len34: run(q('pLen34')),
              len35: run(q('pLen35')),
              empty: run(q('pEmpty')),
              plainDiv: run(q('pPlainDiv')),
              textInp: run(q('pTextInp')),
              inTipNull: inTipRes === null,
              inCtxNull: inCtxRes === null,
              expWins: expTgt === q('pExplicit') && expTxt === 'Explicit|Explicit wins',
              labMenu: ovT3Lab(q('pLabMenu')),
              labMany: ovT3Lab(q('pLabMany')),
              labOne: ovT3Lab(q('pLabOne')),
            };
          } finally {
            box.remove();
          }
        })()""")

        ok(named_res['aria']['ok'] and named_res['aria']['rt'] == 'Trimmed Label|'
           and named_res['spanChk']['ok'] and named_res['spanChk']['rt'] == 'Span Name|' and named_res['spanChk']['val'] == {'n': 'ON', 'u': ''}
           and named_res['boldSel']['ok'] and named_res['boldSel']['rt'] == 'Bold Name|' and named_res['boldSel']['val'] == {'n': 'Bright', 'u': ''}
           and named_res['textRng']['ok'] and named_res['textRng']['rt'] == 'Direct Text|' and named_res['textRng']['val'] == {'n': '42', 'u': '%'}
           and named_res['slider']['ok'] and named_res['slider']['val'] == {'n': '64', 'u': '%'}
           and named_res['sw']['ok'] and named_res['sw']['val'] == {'n': 'OFF', 'u': ''},
           'ovT3Named extracts names from aria-label, <label> span/b, and direct text across all 6 control types with ovT3Val read-outs',
           {k: named_res[k] for k in ('aria', 'spanChk', 'boldSel', 'textRng', 'slider', 'sw')})

        ok(not named_res['tiny1']['ok'] and not named_res['tiny2']['ok']
           and named_res['upper2']['ok'] and named_res['alphaNum']['ok'] and named_res['three']['ok']
           and named_res['len34']['ok'] and not named_res['len35']['ok']
           and not named_res['empty']['ok'] and not named_res['plainDiv']['ok'] and not named_res['textInp']['ok']
           and named_res['inTipNull'] and named_res['inCtxNull'] and named_res['expWins']
           and named_res['labMenu'] == 'Menu row' and named_res['labMany'] == '' and named_res['labOne'] == '',
           'ovT3Named enforces /^[a-z]{1,2}$/, >34 char, tag, #tip/#ctxm, and explicit-tip precedence; ovT3Lab handles .mlab/children/length',
           {k: named_res[k] for k in ('tiny1', 'tiny2', 'upper2', 'alphaNum', 'three', 'len34', 'len35', 'empty', 'plainDiv', 'textInp', 'inTipNull', 'inCtxNull', 'expWins', 'labMenu', 'labMany', 'labOne')})

        # =====================================================================
        # 7. ovT3Val(el) read-outs & lfKbd(k) key-cap splitting
        # =====================================================================
        val_kbd = J(R, r"""(() => {
          const box = document.createElement('div');
          box.innerHTML = `
            <input id="vVt" type="range" value="50" aria-valuetext="-6.5 dB">
            <input id="vNum" type="number" value="120" data-unit="Hz">
            <div id="vNow" role="slider" aria-valuenow="75"></div>
            <button id="vPrT" aria-pressed="true">On</button>
            <button id="vPrF" aria-pressed="false">Off</button>
            <div id="vLong" role="slider" aria-valuetext="Very long readout text beyond twenty four chars"></div>
            <div id="vWrap1"><span>One</span><input type="checkbox" checked></div>
            <div id="vWrap2"><input type="checkbox"><input type="checkbox"></div>
          `;
          document.body.appendChild(box);
          try {
            const q = id => document.getElementById(id);
            // Render #vVt into #tip to check <u> unit markup
            q('vVt').dataset.tip = 'Gain|Output level';
            tipShow(q('vVt'));
            const t = document.getElementById('tip');
            const renderedUnit = (t.querySelector('.ovtv u') || {}).textContent || '';
            const renderedVal = (t.querySelector('.ovtv') || {}).textContent || '';
            tipHide();
            // lfKbd parsing cases
            const parseKbd = k => {
              const d = document.createElement('div');
              d.innerHTML = lfKbd(k);
              return {
                keys: [...d.querySelectorAll('kbd')].map(x => x.textContent),
                pls: d.querySelectorAll('.lfpl').length,
              };
            };
            return {
              vt: ovT3Val(q('vVt')),
              num: ovT3Val(q('vNum')),
              now: ovT3Val(q('vNow')),
              prT: ovT3Val(q('vPrT')),
              prF: ovT3Val(q('vPrF')),
              long: ovT3Val(q('vLong')),
              wrap1: ovT3Val(q('vWrap1')),
              wrap2: ovT3Val(q('vWrap2')),
              renderedUnit,
              renderedVal,
              kbd: {
                glyph2: parseKbd('⌘S'),
                glyph3: parseKbd('⇧⌘S'),
                plus: parseKbd('Cmd+Shift+Z'),
                plusSp: parseKbd('Ctrl + S'),
                wordSp: parseKbd('Cmd K'),
                single: parseKbd('Space'),
              },
            };
          } finally {
            box.remove();
          }
        })()""")
        ok(val_kbd['vt'] == {'n': '-6.5', 'u': 'dB'}
           and val_kbd['renderedUnit'] == 'dB' and val_kbd['renderedVal'] == '-6.5dB'
           and val_kbd['num'] == {'n': '120', 'u': 'Hz'}
           and val_kbd['now'] == {'n': '75', 'u': ''}
           and val_kbd['prT'] == {'n': 'ON', 'u': ''} and val_kbd['prF'] == {'n': 'OFF', 'u': ''}
           and val_kbd['long'] == {'n': 'Very long readout text …', 'u': ''}
           and val_kbd['wrap1'] == {'n': 'ON', 'u': ''} and val_kbd['wrap2'] is None,
           'ovT3Val handles aria-valuetext precedence & unit split, number+unit, valuenow, pressed, 1-child wrapper, and 24-char truncation',
           {k: val_kbd[k] for k in ('vt', 'num', 'now', 'prT', 'prF', 'long', 'wrap1', 'wrap2', 'renderedUnit', 'renderedVal')})

        ok(val_kbd['kbd']['glyph2'] == {'keys': ['⌘', 'S'], 'pls': 1}
           and val_kbd['kbd']['glyph3'] == {'keys': ['⇧', '⌘', 'S'], 'pls': 2}
           and val_kbd['kbd']['plus'] == {'keys': ['Cmd', 'Shift', 'Z'], 'pls': 2}
           and val_kbd['kbd']['plusSp'] == {'keys': ['Ctrl', 'S'], 'pls': 1}
           and val_kbd['kbd']['wordSp'] == {'keys': ['Cmd', 'K'], 'pls': 1}
           and val_kbd['kbd']['single'] == {'keys': ['Space'], 'pls': 0},
           'lfKbd splits modifier glyphs, + shortcuts, word-modifier pairs, and single keys into <kbd> caps',
           val_kbd['kbd'])

        # =====================================================================
        # 8. Live-fix protections: lfTipCrop, arr/hdr suppression, lfDown, disconnect watchdog
        # =====================================================================
        R(RESET_TIP)
        guards = J(R, r"""(() => {
          // 1. lfTipCrop on a tooltip with SVG illustration (TV.limiter)
          const p = document.createElement('button');
          p.dataset.tip = 'Safety limiter|Catches sudden loud peaks.|limiter';
          p.style.cssText = 'position:fixed;left:40px;top:40px;width:20px;height:20px';
          document.body.appendChild(p);
          tipShow(p);
          const tv = document.querySelector('#tip .tv');
          const sv = tv && tv.querySelector('svg');
          const crop = {
            hasSvg: !!sv,
            vb: sv ? sv.getAttribute('viewBox') : '',
            par: sv ? sv.getAttribute('preserveAspectRatio') : '',
            tvW: tv ? parseInt(tv.style.width, 10) : 0,
          };
          tipHide();
          p.remove();

          // 2. Arrangement/header suppression: #hdrin .hdr button.m blocked, .lnb allowed
          const hdrM = document.querySelector('#hdrin .hdr button.m');
          const hdrLnb = document.querySelector('#hdrin .hdr .lnb');
          let mBlocked = true, lnbAllowed = true;
          if (hdrM) {
            OV_T3.src = null; OV_T3.dis = null; OV_T3.lfDown = false;
            ovT3Start(hdrM, false);
            mBlocked = OV_T3.src === null;
            tipHide();
          }
          if (hdrLnb) {
            OV_T3.src = null; OV_T3.dis = null; OV_T3.lfDown = false;
            ovT3Start(hdrLnb, false);
            lnbAllowed = OV_T3.src === hdrLnb || (OV_T3.src && OV_T3.src.closest && !!OV_T3.src.closest('.lnb'));
            tipHide();
          }

          // 3. OV_T3.lfDown prevents ovT3Start from queueing a tooltip
          OV_T3.src = null; OV_T3.dis = null; OV_T3.lfDown = true;
          ovT3Start(document.getElementById('bpm'), false);
          const lfDownBlocked = OV_T3.src === null;
          OV_T3.lfDown = false;
          tipHide();

          return { crop, mBlocked, lnbAllowed, lfDownBlocked };
        })()""")
        ok(guards['crop']['hasSvg'] and len(guards['crop']['vb'].split()) == 4
           and guards['crop']['par'] == 'xMidYMid meet' and 18 <= guards['crop']['tvW'] <= 220
           and guards['mBlocked'] and guards['lnbAllowed'] and guards['lfDownBlocked'],
           'lfTipCrop crops SVG viewBox/width (18..220 px), #hdrin blocks non-automation buttons (allows .lnb), and OV_T3.lfDown blocks start',
           guards)

        # Disconnected-target 400 ms cleanup watchdog
        R(r"""(() => {
          const e = document.createElement('button');
          e.id = 'ov6bDrop';
          e.dataset.tip = 'Temporary|Removed while open';
          document.body.appendChild(e);
          tipFor = e;
          tipShow(e);
          window.__ov6bDropBefore = document.getElementById('tip').classList.contains('on');
          e.remove();
          return 0;
        })()""")
        pg.wait_for_timeout(650)
        drop_res = J(R, "({ before: !!window.__ov6bDropBefore, after: document.getElementById('tip').classList.contains('on'), tipForNull: tipFor === null })")
        ok(drop_res['before'] and not drop_res['after'] and drop_res['tipForNull'],
           '400 ms disconnected-target watchdog hides the tooltip when its control is removed from the DOM',
           drop_res)

        # =====================================================================
        # 9. Light performance mode (pmSetStop(1)) & Light theme (tm-light)
        # =====================================================================
        R(RESET_TIP)
        R("pmSetStop(1);0")
        pg.evaluate(WAIT_FRAME)
        lite_res = J(R, r"""(() => {
          const bpm = document.getElementById('bpm');
          tipShow(bpm);
          const t = document.getElementById('tip');
          const out = {
            bodyLite: document.body.classList.contains('lite'),
            vis: t.classList.contains('on'),
            still: t.classList.contains('still'),
            nm: (t.querySelector('.ovtn span') || {}).textContent || '',
            val: (t.querySelector('.ovtv') || {}).textContent || '',
          };
          tipHide();
          pmSetOn(false);
          return out;
        })()""")
        ok(lite_res['bodyLite'] and lite_res['vis'] and lite_res['still']
           and lite_res['nm'] == 'Tempo' and len(lite_res['val']) > 0,
           'Light performance mode (pmSetStop(1)) renders OV_TIPS tooltips cleanly without fade',
           lite_res)

        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__ov6bPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            lt_res = J(R, r"""(() => {
              const bpm = document.getElementById('bpm');
              tipShow(bpm);
              const t = document.getElementById('tip');
              const r = t.getBoundingClientRect();
              const out = {
                isLight: document.documentElement.classList.contains('tm-light'),
                vis: t.classList.contains('on'),
                w: r.width,
                h: r.height,
                nm: (t.querySelector('.ovtn span') || {}).textContent || '',
              };
              tipHide();
              if (window.__ov6bPrevTm && window.__ov6bPrevTm.id) {
                lfTmPick(window.__ov6bPrevTm.id, window.__ov6bPrevTm.mode || 'dark');
              }
              return out;
            })()""")
            pg.wait_for_timeout(200)
            ok(lt_res['isLight'] and lt_res['vis'] and lt_res['w'] > 120 and lt_res['h'] >= 18
               and lt_res['nm'] == 'Tempo',
               'Light theme (tm-light) renders OV_TIPS tooltip bar with readable bounds',
               lt_res)

        # Restore UI state & assert zero console/page errors
        R(r"""(() => {
          const s = window.__ov6bSave;
          if (s) {
            UI.tips = s.tips;
            UI.ibView = s.ibView;
            UI.ibGroups = s.ibGroups;
            UI.ibPianoOff = s.ibPianoOff;
            UI.kbPiano = s.kbPiano;
            UI.kbHidden = s.kbHidden;
            if (typeof pmApply === 'function') {
              UI.pm = s.pm && typeof s.pm === 'object' ? Object.assign({}, s.pm) : s.pm;
              UI.liteMan = s.liteMan;
              pmApply();
            }
            saveUI();
          }
          try { tipHide(); } catch (e) {}
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(not logs, 'no console errors or page errors', logs[:4])
    finally:
        b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
