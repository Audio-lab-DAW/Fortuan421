#!/usr/bin/env python3
# for: task GEM-77
# target: task NTQ + task NTL (15-16 Dec 2026, v1.594/v1.623: quiet notification gate NTQ and 3-level notification setting NTL — Off, Important only, All — in Settings > General and right-click menu on cards and the bell)
"""Task NTQ + task NTL (Quiet notification gate & 3-level Notifications setting):
   - Run 1 — Default boot (UI.ntfLvl unset -> 'imp', UI.ntfQ unset -> on() === true):
     * A. Presence, wiring, stylesheet & Settings registration:
       NTQ (v='1.594', on/norm/lvl/kind/kindOld/seen/log, ERR/NEED/NEEDI/STATE/MINOR/HINT,
       n.{show,once,quiet}), window.NTL (lv 3 levels, set/menu/build, row.id='ntfLvl'),
       #ntqCss stylesheet (.lfNtq opacity:.62), window.notify === OV_HOOKS.notify === notify,
       STX/STT registration & SETT.find('notifications'/'loop removed'), #ntfLvlSel mounted
       after #setSplash label with value 'imp'.
     * B. Pure unit contracts — NTQ.norm, NTQ.lvl, NTQ.kind across imp/all/off, kindOld & seen:
       NTQ.norm() collapses quoted strings, numbers, whitespace, and 160-char cap;
       NTQ.lvl() resolves explicit UI.ntfLvl, legacy UI.ntfQ=false -> 'all', and default 'imp';
       NTQ.kind() classifies structural overrides, ERR, NEEDI, STATE vs MINOR (Saved/Opened),
       small confirmations & weak-word notices at 'imp', everything 'show' at 'all', and only
       {loud:true} 'show' at 'off'; NTQ.kindOld() & NTQ.seen() (dedup + 400-entry cap).
     * C. Live notify() & toast() filtering, bell badge count & dimmed .lfNtq history:
       At 'imp', small confirmations & Saved/Opened return null, create 0 cards, log to
       OVN.log with q:1, dedup within 3000 ms, and do NOT raise the bell badge; important
       notices show cards and raise the bell badge; bell history menu (#ctxm.ovnLogM) marks
       quiet rows with .lfNtq (opacity ~0.62) and keeps important rows at full opacity.
     * D. NTL.set() level transitions, live card drop on 'off' & {loud:true} bypass:
       'all' shows small confirmations and raises bell count; 'off' drops open cards at once
       and silences even errors/warnings/actions while keeping them in OVN.log (q:1);
       {loud:true} still displays a card even at 'off'.
     * E. Settings > General (#ntfLvlSel) UI & SETT integration:
       openSettings('general') shows synced #ntfLvlSel under Help while you work; selecting
       via DOM updates UI.ntfLvl & NTQ.lvl(); SETT.isDefault / SETT.reset restores 'imp'.
     * F. Right-click context menu on #ovNtBell and live card #ovNt .ovn:
       Right-clicking #ovNtBell opens #ctxm 'Notifications' menu with Off/Important only/All,
       descriptions, and active checkmark; clicking 'All' updates UI.ntfLvl & #ntfLvlSel;
       right-clicking a live #ovNt .ovn card and clicking 'Off' switches to 'off', syncs
       #ntfLvlSel, and immediately drops the card.
   - Run 2 — Legacy UI.ntfQ=false persistence & migration via NTL.set('imp'):
     * Booting with { ntfQ: false } (no ntfLvl) resolves NTQ.lvl() === 'all', syncs
       #ntfLvlSel === 'all', and shows small confirmations; NTL.set('imp') deletes UI.ntfQ,
       sets UI.ntfLvl = 'imp', persists to localStorage, and immediately quiets confirmations.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskNTQ.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const NTQ={' not in SRC or 'window.NTL=NTL' not in SRC:
    print('task NTQ / NTL is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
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


def make_ui_init(flag_key, extra_ui=None):
    ui = {
        "order": ["arr", "fx", "tr", "map"],
        "splash": False,
        "lat3": 1,
        "glassChecked": 1,
        "wsShow": False,
        "p1pAuto": False,
        "scale": 100,
        "scaleAuto": False,
    }
    if extra_ui:
        ui.update(extra_ui)
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        "}"
        "})();"
    )


def attach_routes(pg, root):
    def app(r):
        u = r.request.url.split('?')[0].replace('https://app.test/', '')
        if u == 'index.html':
            return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
        f = os.path.join(root, u)
        if os.path.isfile(f):
            ct = 'image/png' if f.endswith('.png') else 'application/octet-stream'
            return r.fulfill(status=200, content_type=ct, body=open(f, 'rb').read())
        return r.fulfill(status=404, body=b'')

    pg.route('https://app.test/**', alsong(app))


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run("
        "'typeof NTQ===\"object\"&&typeof window.NTL===\"object\"&&!!document.getElementById(\"ntqCss\")&&!!document.getElementById(\"ntfLvlSel\")&&!!document.getElementById(\"ovNtBell\")'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(450)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts):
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
            logs.append('console: ' + m.text[:240])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:240]))
    attach_routes(pg, root)
    for sc in init_scripts:
        pg.add_init_script(sc)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return ctx, pg, R, logs


CLEAR_JS = r"""(() => {
  for (const c of OVN.list.slice()) {
    clearTimeout(c.tm);
    if (c.el) c.el.remove();
  }
  OVN.list.length = 0;
  OVN.log.length = 0;
  OVN.seen = Date.now() - 10;
  const root = document.getElementById('ovNt');
  if (root) root.innerHTML = '';
  if (typeof ctxm !== 'undefined' && ctxm && !ctxm.hidden) ctxm.hidden = true;
  if (typeof ovnBell === 'function') ovnBell();
  return 0;
})()"""


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as pw:
        b = pw.chromium.launch(headless=True, args=ARGS)

        # =====================================================================
        # RUN 1: Default boot (UI.ntfLvl unset -> 'imp')
        # =====================================================================
        ctx, pg, R, logs1 = open_ctx(b, root, [make_ui_init('__ntq_r1')])
        try:
            # --- A. Presence, wiring, stylesheet & Settings registration ---
            pres = J(
                R,
                """(() => {
                  const st = document.getElementById('ntqCss');
                  const css = st ? st.textContent : '';
                  const sel = document.getElementById('ntfLvlSel');
                  const spLb = document.getElementById('setSplash')?.closest('label');
                  const selLb = sel?.closest('label');
                  const row = typeof STX === 'object' ? STX.get('ntfLvl') : null;
                  return {
                    hasNTQ: typeof NTQ === 'object' && NTQ !== null,
                    v: NTQ && NTQ.v,
                    ntqFns: ['on', 'norm', 'lvl', 'kind', 'kindOld', 'seen', 'log'].every(k => typeof NTQ[k] === 'function'),
                    ntqRx: ['ERR', 'NEED', 'NEEDI', 'STATE', 'MINOR', 'HINT'].every(k => NTQ[k] instanceof RegExp),
                    ntqN: !!(NTQ.n && typeof NTQ.n.show === 'number' && typeof NTQ.n.quiet === 'number'),
                    onDefault: NTQ.on(),
                    lvlDefault: NTQ.lvl(),
                    hasNTL: typeof window.NTL === 'object' && window.NTL !== null,
                    ntlLv: window.NTL ? window.NTL.lv.map(x => x[0]) : [],
                    ntlFns: ['set', 'menu', 'build'].every(k => typeof window.NTL[k] === 'function'),
                    hasCss: !!st && st.parentElement === document.head,
                    cssRule: css.includes('.ovnLogM>button[data-i].lfNtq{opacity:.62}'),
                    notifyWired: window.notify === notify && !!(window.OV_HOOKS && OV_HOOKS.notify === notify),
                    hasRow: !!row && row.pg === 'general' && row.d === 'imp' && row.c === '#ntfLvlSel' && row.t === 'select',
                    inSTT: typeof STT === 'object' && STT.some(r => r.id === 'ntfLvl'),
                    findNotif: typeof SETT === 'object' && SETT.find('notifications').includes('ntfLvl'),
                    findLoop: typeof SETT === 'object' && SETT.find('loop removed').includes('ntfLvl'),
                    hasSel: !!sel,
                    selVal: sel ? sel.value : null,
                    selOpts: sel ? [...sel.options].map(o => [o.value, o.textContent]) : [],
                    afterSplash: !!(spLb && selLb && spLb.nextElementSibling === selLb),
                  };
                })()""",
            )
            ok(
                pres['hasNTQ'] and pres['v'] == '1.594' and pres['ntqFns'] and pres['ntqRx']
                and pres['ntqN'] and pres['onDefault'] is True and pres['lvlDefault'] == 'imp',
                'NTQ v1.594 object, regex tables, counters, and default Important level present',
                pres,
            )
            ok(
                pres['hasNTL'] and pres['ntlLv'] == ['off', 'imp', 'all'] and pres['ntlFns']
                and pres['hasCss'] and pres['cssRule'] and pres['notifyWired'],
                'NTL 3-level controller, #ntqCss dimmed-row style, and notify wiring present',
                pres,
            )
            ok(
                pres['hasRow'] and pres['inSTT'] and pres['findNotif'] and pres['findLoop']
                and pres['hasSel'] and pres['selVal'] == 'imp'
                and pres['selOpts'] == [['off', 'Off'], ['imp', 'Important only'], ['all', 'All']]
                and pres['afterSplash'],
                'Settings row ntfLvl registered in STT/STX, searchable via SETT.find, and #ntfLvlSel mounted after #setSplash',
                pres,
            )

            # --- B. Pure unit contracts: NTQ.norm, NTQ.lvl, NTQ.kind, kindOld & seen ---
            unit_b = J(
                R,
                """(() => {
                  const svLvl = UI.ntfLvl, svQ = UI.ntfQ, svOnce = UI.ntqOnce;
                  try {
                    // 1. NTQ.norm
                    const nRep2 = NTQ.norm('Repeated "Lead" 2 times');
                    const nRep3 = NTQ.norm('Repeated \u201cBass\u201d 3.5 times');
                    const nFr = NTQ.norm('Saved \u00abDemo 1\u00bb   at   48,0 kHz');
                    const nLong = NTQ.norm('A'.repeat(200));

                    // 2. NTQ.lvl resolution
                    delete UI.ntfLvl; delete UI.ntfQ;
                    const lDef = NTQ.lvl();
                    UI.ntfQ = false;
                    const lLegOff = NTQ.lvl();
                    UI.ntfLvl = 'off';
                    const lExpOff = NTQ.lvl();
                    UI.ntfLvl = 'imp';
                    const lExpImp = NTQ.lvl();
                    UI.ntfLvl = 'all';
                    const lExpAll = NTQ.lvl();
                    UI.ntfLvl = 'bogus';
                    const lBogusWithQFalse = NTQ.lvl();
                    delete UI.ntfQ;
                    const lBogusDef = NTQ.lvl();

                    // 3. NTQ.kind at 'imp'
                    UI.ntfLvl = 'imp';
                    delete UI.ntfQ;
                    const impShow = [
                      { text: 'Pasted', loud: true },
                      { text: 'Pasted', keep: true },
                      { text: '', node: document.createElement('div') },
                      { text: 'Pasted', action: { label: 'Undo', run: () => {} } },
                      { text: 'Pasted', mute: true },
                      { text: 'Pasted', kind: 'warn' },
                      { text: 'Pasted', kind: 'error' },
                      { text: 'Could not save project file' },
                      { text: 'Audio output was unplugged' },
                      { text: 'Cannot freeze master track' },
                      { text: 'Export failed' },
                      { text: 'Selected clip is silent' },
                      { text: 'Select a clip first' },
                      { text: 'No audio tracks to bounce' },
                      { text: 'Nothing to export' },
                      { text: 'Only works on instrument tracks' },
                      { text: 'Audio engine is busy' },
                      { text: 'Exporting WAV\u2026' },
                      { text: '421Thalamus connected' },
                      { text: 'Update ready to install' },
                    ].map(o => [o.text || 'node', NTQ.kind(o)]);

                    const impQuiet = [
                      { text: 'Quantized 4 notes' },
                      { text: 'Pasted' },
                      { text: 'Snap: 1/16' },
                      { text: 'Loop removed' },
                      { text: 'Saved "Demo"' },
                      { text: 'Opened "Demo"' },
                      { text: 'Already at default' },
                      { text: 'Empty clip' },
                      { text: 'Only 1 bar' },
                      { text: 'Track muted', go: { track: 't1' } },
                    ].map(o => [o.text, NTQ.kind(o)]);

                    // 4. NTQ.kind at 'all'
                    UI.ntfLvl = 'all';
                    const allShow = [
                      NTQ.kind({ text: 'Loop removed' }),
                      NTQ.kind({ text: 'Saved "Demo"' }),
                      NTQ.kind({ text: 'Pasted' }),
                    ];

                    // 5. NTQ.kind at 'off'
                    UI.ntfLvl = 'off';
                    const offQuiet = [
                      NTQ.kind({ text: 'Could not save', kind: 'error' }),
                      NTQ.kind({ text: 'Audio output unplugged', kind: 'warn' }),
                      NTQ.kind({ text: 'Update ready', keep: true, action: { label: 'Restart', run: () => {} } }),
                      NTQ.kind({ text: 'Loop removed' }),
                    ];
                    const offLoud = NTQ.kind({ text: 'Critical notice', loud: true });

                    // 6. Legacy kindOld & seen() (dedup + 400-entry cap)
                    delete UI.ntfLvl; delete UI.ntfQ;
                    const oldHint = NTQ.kindOld({ text: 'Right-click a clip to open clip options.' });
                    const oldTwo = NTQ.kindOld({ text: 'Clip bounce finished cleanly here. You can now edit the rendered wave inside the track lane.' });
                    const oldQuiet = NTQ.kindOld({ text: 'Loop removed' });

                    UI.ntqOnce = {};
                    const seen1 = NTQ.seen('Clip repeated 2 times for "Lead"');
                    const seen2 = NTQ.seen('Clip repeated 5 times for "Bass"');
                    for (let i = 0; i < 410; i++) NTQ.seen('Unique tip ' + String.fromCharCode(65 + Math.floor(i / 26)) + String.fromCharCode(65 + (i % 26)));
                    const seenCap = Object.keys(UI.ntqOnce).length;

                    return {
                      nRepSame: nRep2 === nRep3 && nRep2 === 'Repeated "x" # times',
                      nFr,
                      nLongLen: nLong.length,
                      lvls: { lDef, lLegOff, lExpOff, lExpImp, lExpAll, lBogusWithQFalse, lBogusDef },
                      impShowBad: impShow.filter(x => x[1] !== 'show'),
                      impQuietBad: impQuiet.filter(x => x[1] !== 'quiet'),
                      allShow,
                      offQuiet,
                      offLoud,
                      oldHint,
                      oldTwo,
                      oldQuiet,
                      seen1,
                      seen2,
                      seenCap,
                    };
                  } finally {
                    if (svLvl === undefined) delete UI.ntfLvl; else UI.ntfLvl = svLvl;
                    if (svQ === undefined) delete UI.ntfQ; else UI.ntfQ = svQ;
                    if (svOnce === undefined) delete UI.ntqOnce; else UI.ntqOnce = svOnce;
                  }
                })()""",
            )
            ok(
                unit_b['nRepSame']
                and unit_b['nFr'] == 'Saved "x" at # kHz'
                and unit_b['nLongLen'] == 160,
                'NTQ.norm normalizes quotes, numbers, whitespace, and 160-char cap',
                {k: unit_b[k] for k in ('nRepSame', 'nFr', 'nLongLen')},
            )
            ok(
                unit_b['lvls'] == {
                    'lDef': 'imp',
                    'lLegOff': 'all',
                    'lExpOff': 'off',
                    'lExpImp': 'imp',
                    'lExpAll': 'all',
                    'lBogusWithQFalse': 'all',
                    'lBogusDef': 'imp',
                },
                'NTQ.lvl resolves default imp, legacy UI.ntfQ=false -> all, explicit UI.ntfLvl, and invalid fallback',
                unit_b['lvls'],
            )
            ok(
                len(unit_b['impShowBad']) == 0 and len(unit_b['impQuietBad']) == 0,
                'NTQ.kind at imp shows structural/ERR/NEEDI/STATE notices and quiets confirmations, weak words, and Saved/Opened',
                {'showBad': unit_b['impShowBad'], 'quietBad': unit_b['impQuietBad']},
            )
            ok(
                unit_b['allShow'] == ['show', 'show', 'show']
                and unit_b['offQuiet'] == ['quiet', 'quiet', 'quiet', 'quiet']
                and unit_b['offLoud'] == 'show',
                'NTQ.kind shows all at all-level, silences everything except loud:true at off-level',
                {'all': unit_b['allShow'], 'offQuiet': unit_b['offQuiet'], 'offLoud': unit_b['offLoud']},
            )
            ok(
                unit_b['oldHint'] == 'once' and unit_b['oldTwo'] == 'once' and unit_b['oldQuiet'] == 'quiet'
                and unit_b['seen1'] is False and unit_b['seen2'] is True and unit_b['seenCap'] == 400,
                'NTQ.kindOld classifies once/quiet and NTQ.seen deduplicates normalized text with 400-entry cap',
                {k: unit_b[k] for k in ('oldHint', 'oldTwo', 'oldQuiet', 'seen1', 'seen2', 'seenCap')},
            )

            # --- C. Live notify()/toast() filtering, bell count, dedup & .lfNtq history ---
            R(CLEAR_JS)
            live_c = J(
                R,
                """(() => {
                  NTL.set('imp');
                  const n0 = Object.assign({}, NTQ.n);
                  const r1 = notify('Loop removed');
                  const r1dup = notify('Loop removed'); // within 3000 ms -> deduped in OVN.log
                  const r2 = toast('Snap: 1/16');
                  const r3 = notify('Saved "Demo"');
                  const afterQuiet = {
                    returnsNull: r1 === null && r1dup === null && r3 === null,
                    cards: document.querySelectorAll('#ovNt .ovn').length,
                    listLen: OVN.list.length,
                    logLen: OVN.log.length,
                    allQ: OVN.log.every(o => o.q === 1),
                    bellBadge: OVN.bell?.querySelector('b')?.textContent || '',
                    dQuiet: NTQ.n.quiet - n0.quiet,
                    dShow: NTQ.n.show - n0.show,
                  };

                  const c1 = notify({ text: 'Audio output unplugged', kind: 'warn', keep: true });
                  const c2 = notify('Exporting stems\u2026');
                  const afterImp = {
                    returnedCards: !!(c1 && c1.el && c2 && c2.el),
                    cards: document.querySelectorAll('#ovNt .ovn').length,
                    listLen: OVN.list.length,
                    logLen: OVN.log.length,
                    bellBadge: OVN.bell?.querySelector('b')?.textContent || '',
                    dShow: NTQ.n.show - n0.show,
                  };
                  return { afterQuiet, afterImp };
                })()""",
            )
            ok(
                live_c['afterQuiet']['returnsNull']
                and live_c['afterQuiet']['cards'] == 0
                and live_c['afterQuiet']['listLen'] == 0
                and live_c['afterQuiet']['logLen'] == 3
                and live_c['afterQuiet']['allQ'] is True
                and live_c['afterQuiet']['bellBadge'] == ''
                and live_c['afterQuiet']['dQuiet'] == 4
                and live_c['afterQuiet']['dShow'] == 0,
                'At imp: quiet notify()/toast() return null, show 0 cards, dedup in OVN.log with q:1, and keep bell badge empty',
                live_c['afterQuiet'],
            )
            ok(
                live_c['afterImp']['returnedCards']
                and live_c['afterImp']['cards'] == 2
                and live_c['afterImp']['listLen'] == 2
                and live_c['afterImp']['logLen'] == 5
                and live_c['afterImp']['bellBadge'] == '2'
                and live_c['afterImp']['dShow'] == 2,
                'At imp: important notices render cards and bell badge counts only non-quiet cards (2)',
                live_c['afterImp'],
            )

            # Open bell history menu via real click on #ovNtBell and check .lfNtq opacity styling
            pg.click('#ovNtBell')
            pg.evaluate(WAIT_FRAME)
            bell_m = J(
                R,
                """(() => {
                  const rows = [...ctxm.querySelectorAll('button[data-i]')].map(b => ({
                    i: +b.dataset.i,
                    text: b.querySelector('.mlab')?.firstChild?.textContent || '',
                    lfNtq: b.classList.contains('lfNtq'),
                    opacity: parseFloat(getComputedStyle(b).opacity),
                  }));
                  return {
                    open: !ctxm.hidden,
                    hasLogM: ctxm.classList.contains('ovnLogM'),
                    badgeAfterOpen: OVN.bell?.querySelector('b')?.textContent || '',
                    rows,
                  };
                })()""",
            )
            pg.keyboard.press('Escape')
            pg.wait_for_timeout(120)
            ok(
                bell_m['open'] and bell_m['hasLogM'] and bell_m['badgeAfterOpen'] == ''
                and len(bell_m['rows']) == 5
                and bell_m['rows'][0]['lfNtq'] is False and bell_m['rows'][0]['opacity'] > 0.95
                and bell_m['rows'][1]['lfNtq'] is False and bell_m['rows'][1]['opacity'] > 0.95
                and all(r['lfNtq'] is True and abs(r['opacity'] - 0.62) < 0.05 for r in bell_m['rows'][2:5]),
                'Bell history menu (#ctxm.ovnLogM) dims quiet rows with .lfNtq (opacity ~0.62) and keeps important rows bright',
                bell_m,
            )

            # --- D. NTL.set() level transitions, live card drop on 'off' & {loud:true} bypass ---
            R(CLEAR_JS)
            lvl_d = J(
                R,
                """(() => {
                  NTL.set('all');
                  const cAll = notify('Loop removed');
                  const atAll = {
                    lvl: UI.ntfLvl,
                    sel: document.getElementById('ntfLvlSel')?.value,
                    cardShown: !!(cAll && cAll.el),
                    listLen: OVN.list.length,
                    badge: OVN.bell?.querySelector('b')?.textContent || '',
                  };

                  // Switching to 'off' drops currently visible cards at once
                  NTL.set('off');
                  const listAfterOff = OVN.list.length;
                  OVN.log.length = 0;
                  OVN.seen = Date.now() - 10;
                  ovnBell();

                  const rErr = notify({ text: 'Could not write disk', kind: 'error' });
                  const rAct = notify({ text: 'Update ready', action: { label: 'Restart', run: () => {} } });
                  toast('Pasted');
                  const atOff = {
                    lvl: UI.ntfLvl,
                    sel: document.getElementById('ntfLvlSel')?.value,
                    droppedOnSwitch: listAfterOff === 0,
                    silencedAll: rErr === null && rAct === null && OVN.list.length === 0,
                    loggedQuiet: OVN.log.length === 3 && OVN.log.every(o => o.q === 1),
                    badge: OVN.bell?.querySelector('b')?.textContent || '',
                  };

                  // {loud: true} bypasses Off
                  const cLoud = notify({ text: 'Emergency audio stop', loud: true, keep: true });
                  const atOffLoud = {
                    shown: !!(cLoud && cLoud.el),
                    listLen: OVN.list.length,
                    badge: OVN.bell?.querySelector('b')?.textContent || '',
                  };
                  NTL.set('imp');
                  return { atAll, atOff, atOffLoud };
                })()""",
            )
            ok(
                lvl_d['atAll']['lvl'] == 'all' and lvl_d['atAll']['sel'] == 'all'
                and lvl_d['atAll']['cardShown'] and lvl_d['atAll']['listLen'] == 1
                and lvl_d['atAll']['badge'] == '1',
                'NTL.set("all") shows small confirmations as cards and raises bell badge',
                lvl_d['atAll'],
            )
            ok(
                lvl_d['atOff']['lvl'] == 'off' and lvl_d['atOff']['sel'] == 'off'
                and lvl_d['atOff']['droppedOnSwitch'] and lvl_d['atOff']['silencedAll']
                and lvl_d['atOff']['loggedQuiet'] and lvl_d['atOff']['badge'] == '',
                'NTL.set("off") drops live cards at once and silences errors/actions into OVN.log (q:1) without raising badge',
                lvl_d['atOff'],
            )
            ok(
                lvl_d['atOffLoud']['shown'] and lvl_d['atOffLoud']['listLen'] == 1
                and lvl_d['atOffLoud']['badge'] == '1',
                '{loud: true} shows a card and counts on bell badge even when UI.ntfLvl === "off"',
                lvl_d['atOffLoud'],
            )

            # --- E. Settings > General (#ntfLvlSel) UI & SETT API ---
            R(CLEAR_JS)
            R("NTL.set('imp'); openSettings('general'); 0")
            pg.evaluate(WAIT_FRAME)
            set_vis = J(
                R,
                """(() => {
                  const sel = document.getElementById('ntfLvlSel');
                  const r = sel ? sel.getBoundingClientRect() : null;
                  return {
                    setOpen: !document.getElementById('set').hidden,
                    selVal: sel ? sel.value : null,
                    visible: !!(r && r.width > 20 && r.height > 10),
                    isDefImp: SETT.isDefault('ntfLvl'),
                  };
                })()""",
            )
            pg.select_option('#ntfLvlSel', 'all')
            pg.evaluate(WAIT_FRAME)
            set_chg = J(
                R,
                """(() => {
                  const afterAll = {
                    lvl: UI.ntfLvl,
                    ntqLvl: NTQ.lvl(),
                    isDef: SETT.isDefault('ntfLvl'),
                    val: SETT.val('ntfLvl'),
                  };
                  const resetOk = SETT.reset('ntfLvl');
                  const afterReset = {
                    resetOk,
                    lvl: UI.ntfLvl,
                    sel: document.getElementById('ntfLvlSel')?.value,
                    isDef: SETT.isDefault('ntfLvl'),
                  };
                  return { afterAll, afterReset };
                })()""",
            )
            R("if (typeof closeSet === 'function' && !$('#set').hidden) closeSet(); 0")
            pg.evaluate(WAIT_FRAME)
            ok(
                set_vis['setOpen'] and set_vis['selVal'] == 'imp'
                and set_vis['visible'] and set_vis['isDefImp'] is True
                and set_chg['afterAll'] == {'lvl': 'all', 'ntqLvl': 'all', 'isDef': False, 'val': 'all'}
                and set_chg['afterReset'] == {'resetOk': True, 'lvl': 'imp', 'sel': 'imp', 'isDef': True},
                'Settings > General #ntfLvlSel is visible, switches level on user change, and resets via SETT.reset("ntfLvl")',
                {'vis': set_vis, 'chg': set_chg},
            )

            # --- F. Right-click context menu on #ovNtBell and live card #ovNt .ovn ---
            R(CLEAR_JS)
            R("NTL.set('imp'); 0")
            pg.click('#ovNtBell', button='right')
            pg.evaluate(WAIT_FRAME)
            bell_cm = J(
                R,
                """(() => {
                  const head = ctxm.querySelector('.mh')?.textContent || '';
                  const items = [...ctxm.querySelectorAll('button[data-i]')].map(b => ({
                    label: b.querySelector('.mlab')?.firstChild?.textContent || '',
                    sub: b.querySelector('.msub')?.textContent || '',
                    checked: b.getAttribute('aria-checked') === 'true',
                    ckOn: !!b.querySelector('i.ck.on'),
                  }));
                  return { open: !ctxm.hidden, head, items };
                })()""",
            )
            # Click 'All' (data-i="3") in the right-click menu
            pg.locator('#ctxm button[data-i="3"]').click()
            pg.evaluate(WAIT_FRAME)
            after_bell_all = J(
                R,
                "({ closed: ctxm.hidden, lvl: UI.ntfLvl, ntqLvl: NTQ.lvl(), sel: document.getElementById('ntfLvlSel')?.value })",
            )
            ok(
                bell_cm['open'] and bell_cm['head'] == 'Notifications'
                and [x['label'] for x in bell_cm['items']] == ['Off', 'Important only', 'All']
                and all(len(x['sub']) > 5 for x in bell_cm['items'])
                and [x['checked'] for x in bell_cm['items']] == [False, True, False]
                and [x['ckOn'] for x in bell_cm['items']] == [False, True, False]
                and after_bell_all == {'closed': True, 'lvl': 'all', 'ntqLvl': 'all', 'sel': 'all'},
                'Right-clicking #ovNtBell opens Notifications level menu and clicking All updates UI.ntfLvl & #ntfLvlSel',
                {'menu': bell_cm, 'after': after_bell_all},
            )

            # Show a card while at 'all', then right-click the card itself and pick 'Off'
            R("notify({ text: 'Card for right-click level switch', keep: true }); 0")
            pg.evaluate(WAIT_FRAME)
            pg.locator('#ovNt .ovn').first.click(button='right')
            pg.evaluate(WAIT_FRAME)
            card_cm = J(
                R,
                """(() => {
                  const head = ctxm.querySelector('.mh')?.textContent || '';
                  const checked = [...ctxm.querySelectorAll('button[data-i]')].map(b => b.getAttribute('aria-checked') === 'true');
                  return { open: !ctxm.hidden, head, checked };
                })()""",
            )
            pg.locator('#ctxm button[data-i="1"]').click()
            pg.wait_for_timeout(160)
            after_card_off = J(
                R,
                "({ closed: ctxm.hidden, lvl: UI.ntfLvl, sel: document.getElementById('ntfLvlSel')?.value, listLen: OVN.list.length })",
            )
            ok(
                card_cm['open'] and card_cm['head'] == 'Notifications'
                and card_cm['checked'] == [False, False, True]
                and after_card_off == {'closed': True, 'lvl': 'off', 'sel': 'off', 'listLen': 0},
                'Right-clicking a live #ovNt .ovn card opens Notifications menu and clicking Off drops the card & syncs setting',
                {'menu': card_cm, 'after': after_card_off},
            )

            ok(len(logs1) == 0, 'Run 1 zero console/page errors', logs1)
        finally:
            ctx.close()

        # =====================================================================
        # RUN 2: Legacy UI.ntfQ=false persistence & migration via NTL.set('imp')
        # =====================================================================
        ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('__ntq_r2', {'ntfQ': False})])
        try:
            R2(CLEAR_JS)
            leg = J(
                R2,
                """(() => {
                  const before = {
                    ntfQ: UI.ntfQ,
                    ntfLvl: UI.ntfLvl === undefined ? null : UI.ntfLvl,
                    lvl: NTQ.lvl(),
                    on: NTQ.on(),
                    sel: document.getElementById('ntfLvlSel')?.value,
                    cardShown: !!notify('Loop removed'),
                  };
                  NTL.set('imp');
                  const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
                  const after = {
                    hasNtfQ: 'ntfQ' in UI,
                    ntfLvl: UI.ntfLvl,
                    lvl: NTQ.lvl(),
                    on: NTQ.on(),
                    sel: document.getElementById('ntfLvlSel')?.value,
                    savedLvl: saved.ntfLvl,
                    savedHasQ: 'ntfQ' in saved,
                    quietAfter: notify('Snap: 1/8') === null,
                  };
                  return { before, after };
                })()""",
            )
            ok(
                leg['before'] == {
                    'ntfQ': False,
                    'ntfLvl': None,
                    'lvl': 'all',
                    'on': False,
                    'sel': 'all',
                    'cardShown': True,
                }
                and leg['after'] == {
                    'hasNtfQ': False,
                    'ntfLvl': 'imp',
                    'lvl': 'imp',
                    'on': True,
                    'sel': 'imp',
                    'savedLvl': 'imp',
                    'savedHasQ': False,
                    'quietAfter': True,
                },
                'Legacy UI.ntfQ=false boots as level "all" and NTL.set("imp") cleanly deletes UI.ntfQ and persists UI.ntfLvl',
                leg,
            )
            ok(len(logs2) == 0, 'Run 2 zero console/page errors', logs2)
        finally:
            ctx2.close()

        b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed' + (f', {len(FAIL)} failed: ' + ', '.join(FAIL) if FAIL else ''))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
