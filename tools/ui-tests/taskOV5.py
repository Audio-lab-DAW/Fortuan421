#!/usr/bin/env python3
# for: task GEM-20
# target: task OV5 (lane F, overlays: notification centre, OV5b/OV5c & N1/N2 bell/reachability — v0.348 / v0.355 / v0.356 / v0.399 / v0.424)
"""Task OV5 (lane F, overlays — one notification centre, bell, OV5b/OV5c & N1/N2):
   - Core setup & N2 bell placement (v0.348 / v0.355):
     * OV_HOOKS.notify / OV_HOOKS.notifyLog, OVN state, ovLook() tokens (cards=3,
       drain=6000, out=50, card=80).
     * #ovNt fixed top-right status stack (role=status, aria-live=polite,
       pointer-events:none); #ovNtBell visible from start inside #ptabs #bellgrp
       immediately after #tutgrp without overlapping #tutgrp, #fsgrp hidden.
     * Invalid/empty notify() calls return null and leave stack/log untouched.
   - Kinds, ARIA roles, source icons, string shorthand & toast() wrapper:
     * notify(str) and notify({kind}) for info / done / warn / error + fallback;
       role="alert" for error, role="status" for others; distinct left-edge colours.
     * Task API source icon auto-classification (engine, update, midi, audio, perf,
       project, device, info) plus explicit src override.
     * toast(m) routes through notify (legacy #toast stays unused); toastOnce dedupes.
   - Deduplication, id updates, stack cap (3) & OV5c keep protection:
     * Duplicate plain text reuses the active card; same id updates class, text,
       and action in place without adding a second card.
     * 4th non-keep card evicts the oldest non-keep card while keeping all 4 in OVN.log.
     * keep:true cards survive eviction when newer non-keep notices arrive.
   - Card controls: action button (runs callback + dismisses), Dismiss (✕), and
     "Do not show again" (mute:true + id only; persists UI.ovMuted[id] and blocks
     future notify() cards and log entries).
   - Auto-drain timer (ovLook().ms.drain), keep:true persistence, pointer hover
     pause (pointerenter/pointerleave) and keyboard focus pause (focusin/focusout).
   - Bell & log menu (ovnLog / ovnBell / UP15 / API updNote):
     * Badge hidden when 0 unread, shows 1..9 and 9+; 50-entry OVN.log cap;
       12-row #ctxm.ovnLogM menu cap newest-first.
     * UP15 full message text restored (>90 chars without mid-word cut, title set).
     * Action replay from the bell menu (HH:MM · label, → hint, executes run()).
     * Opening bell dismisses active stack cards, clears unread badge, marks old
       rows .lfSeen on reopen, toggles closed on second bell click, .lfClr clears
       OVN.log -> disabled "Nothing yet" without .lfClr; OV_HOOKS.notifyLog opens it.
     * updNote() records update notices in OVN.log (ignoring "Do not restart").
   - OV5b (v0.399): liteNotice() creates id='ovLite' card whose "Turn off" clears
     UI.lite/UI.liteMan, removes body.lite, and dispatches 'ovLiteOff';
     updCard() / audiolabHost.updateReady() creates keep:true done card 'ovUpd'
     whose "Restart now" calls audiolabDesktop.applyUpdate().
   - OV5c (v0.424): SG_HOOKS.card(j) & sgCard(j) mount #sgCard inside .ovn with
     hidden empty .ovnT, position:static, keep:true survival, no duplicate close
     button, no OVN.log entry, and clean removal via sgCardClose(j).
   - N1 / N1b (v0.355 / v0.356): ovReach() keeps #mixWin and #devWin grab strips
     (.fwh) reachable inside the viewport from all 4 off-screen directions
     (up to min(width, 220) px horizontally, 0..vh-30 vertically).
   - Modes & themes: body.fxzero opaque card background, body.lkm1 immediate drop
     (ovMs('out')===0), body.lite (Light performance mode), Light theme (tm-light),
     and zero console or page errors.
   python3 tools/ui-tests/taskOV5.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const OVN=' not in SRC or 'function notify(' not in SRC:
    print('OV5 is not in this index.html yet: nothing to test')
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
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


def has_ovn_kind(cls, kind):
    toks = set((cls or '').split())
    return 'ovn' in toks and kind in toks and not (toks & ({'info', 'done', 'warn', 'error'} - {kind}))


J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

CLEAR_JS = r"""(() => {
  for (const c of OVN.list.slice()) ovnDrop(c);
  const root = document.getElementById('ovNt');
  if (root) root.innerHTML = '';
  if (!ctxm.hidden) closeMenu();
  OVN.log.length = 0;
  OVN.seen = Date.now() - 1000;
  ovnBell();
  return 0;
})()"""

CLEAR_STACK_JS = r"""(() => {
  for (const c of OVN.list.slice()) ovnDrop(c);
  const root = document.getElementById('ovNt');
  if (root) root.innerHTML = '';
  return 0;
})()"""


with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    try:
        # Save baseline UI / timing state so the test leaves everything clean
        R(r"""(() => {
          window.__ov5Save = {
            drain: ovLook().ms.drain,
            lite: UI.lite,
            liteMan: UI.liteMan,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            fx: UI.fx,
            muted: Object.assign({}, UI.ovMuted || {}),
            desktop: window.audiolabDesktop,
          };
          if (typeof pmSetOn === 'function') { pmSetOn(false); UI.liteMan = false; }
          else { UI.lite = false; UI.liteMan = false; applyLite(); }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Core setup, LOOK tokens, hooks, N2 bell placement & invalid inputs
        # =====================================================================
        setup = J(R, r"""(() => {
          const stack = document.getElementById('ovNt');
          const bell = document.getElementById('ovNtBell');
          const bg = document.getElementById('bellgrp');
          const tg = document.getElementById('tutgrp');
          const fg = document.getElementById('fsgrp');
          const cs = stack ? getComputedStyle(stack) : null;
          const br = bell ? bell.getBoundingClientRect() : null;
          const tr = tg ? tg.getBoundingClientRect() : null;
          const L = ovLook();
          return {
            hookNotify: window.OV_HOOKS && OV_HOOKS.notify === notify,
            hookLog: !!(window.OV_HOOKS && typeof OV_HOOKS.notifyLog === 'function'),
            cards: L.cards,
            drain: L.ms.drain,
            out: L.ms.out,
            cardMs: L.ms.card,
            stackRole: stack && stack.getAttribute('role'),
            stackLive: stack && stack.getAttribute('aria-live'),
            stackPos: cs && cs.position,
            stackPe: cs && cs.pointerEvents,
            stackZ: cs ? parseInt(cs.zIndex, 10) : 0,
            bellVis: !!(bell && !bell.hidden && br && br.width > 0 && br.height > 0),
            bellLabel: bell && bell.getAttribute('aria-label'),
            bellTip: bell && bell.getAttribute('data-tip'),
            bellSvg: !!(bell && bell.querySelector('svg')),
            bellBadgeEl: !!(bell && bell.querySelector('b')),
            inBellGrp: !!(bell && bg && bell.parentElement === bg),
            bellGrpRole: bg && bg.getAttribute('role'),
            bellGrpLabel: bg && bg.getAttribute('aria-label'),
            afterTut: !!(bg && tg && bg.previousElementSibling === tg),
            noOverlapTut: !!(br && tr && (br.left >= tr.right - 1 || br.right <= tr.left + 1)),
            fsHidden: !fg || getComputedStyle(fg).display === 'none',
          };
        })()""")
        ok(setup['hookNotify'] and setup['hookLog']
           and setup['cards'] == 3 and setup['drain'] == 6000
           and setup['out'] == 50 and setup['cardMs'] == 80,
           'OV_HOOKS (notify, notifyLog) and ovLook() notification tokens match OV5 contract',
           setup)
        ok(setup['stackRole'] == 'status' and setup['stackLive'] == 'polite'
           and setup['stackPos'] == 'fixed' and setup['stackPe'] == 'none'
           and setup['stackZ'] >= 2147481000,
           '#ovNt notification stack exists at start with role=status, aria-live=polite, pointer-events:none',
           setup)
        ok(setup['bellVis'] and setup['inBellGrp'] and setup['afterTut']
           and setup['noOverlapTut'] and setup['fsHidden']
           and setup['bellLabel'] == 'Recent notifications'
           and 'Recent notifications' in (setup['bellTip'] or '')
           and 'Fortuan' in (setup['bellTip'] or '')
           and setup['bellSvg'] and setup['bellBadgeEl']
           and setup['bellGrpRole'] == 'group' and setup['bellGrpLabel'] == 'Notifications',
           'N2 bell (#ovNtBell) is visible from start inside #ptabs #bellgrp right after #tutgrp without overlap',
           setup)

        R(CLEAR_JS)
        inv = J(R, r"""(() => {
          const r1 = notify(null);
          const r2 = notify(undefined);
          const r3 = notify({});
          const r4 = notify({ text: '' });
          return {
            allNull: r1 === null && r2 === null && r3 === null && r4 === null,
            listLen: OVN.list.length,
            logLen: OVN.log.length,
          };
        })()""")
        ok(inv['allNull'] and inv['listLen'] == 0 and inv['logLen'] == 0,
           'Empty or invalid notify() calls return null without touching OVN.list or OVN.log',
           inv)

        # =====================================================================
        # 2. String shorthand, 4 kinds, ARIA roles, source icons, toast/toastOnce
        # =====================================================================
        R(CLEAR_JS)
        str_st = J(R, r"""(() => {
          const c = notify('Plain string notice');
          const el = c && c.el;
          return {
            hasCard: !!el,
            cls: el && el.className,
            role: el && el.getAttribute('role'),
            text: el && el.querySelector('.ovnT') && el.querySelector('.ovnT').textContent,
            hasIcon: !!(el && el.querySelector('.apiIc svg')),
            hasDismiss: !!(el && el.querySelector('button.x[aria-label="Dismiss"]')),
            btnCount: el ? el.querySelectorAll('.ovnA button').length : 0,
            logLen: OVN.log.length,
          };
        })()""")
        ok(str_st['hasCard'] and has_ovn_kind(str_st['cls'], 'info') and str_st['role'] == 'status'
           and str_st['text'] == 'Plain string notice' and str_st['hasIcon']
           and str_st['hasDismiss'] and str_st['btnCount'] == 1 and str_st['logLen'] == 1,
           'notify(string) creates an info status card with source icon and Dismiss button',
           str_st)

        # Check all four kinds + fallback
        kinds = {}
        for k in ['info', 'done', 'warn', 'error', 'bogus']:
            R(CLEAR_STACK_JS)
            kinds[k] = J(R, r"""(() => {
              const c = notify({ kind: %s, text: 'Kind check ' + %s });
              const cs = getComputedStyle(c.el);
              return {
                cls: c.el.className,
                role: c.el.getAttribute('role'),
                blw: cs.borderLeftWidth,
                blc: cs.borderLeftColor,
                logKind: OVN.log[OVN.log.length - 1].kind,
              };
            })()""" % (json.dumps(k), json.dumps(k)))
        ok(has_ovn_kind(kinds['info']['cls'], 'info') and kinds['info']['role'] == 'status'
           and has_ovn_kind(kinds['done']['cls'], 'done') and kinds['done']['role'] == 'status'
           and kinds['done']['blc'] == 'rgb(76, 201, 138)'
           and has_ovn_kind(kinds['warn']['cls'], 'warn') and kinds['warn']['role'] == 'status'
           and kinds['warn']['blc'] != kinds['info']['blc']
           and has_ovn_kind(kinds['error']['cls'], 'error') and kinds['error']['role'] == 'alert'
           and kinds['error']['blc'] == 'rgb(255, 93, 108)'
           and has_ovn_kind(kinds['bogus']['cls'], 'info') and kinds['bogus']['role'] == 'status'
           and kinds['bogus']['logKind'] == 'info'
           and all(kinds[x]['blw'] == '2px' for x in kinds),
           'All 4 kinds (info/done/warn/error) and unknown fallback apply class, ARIA role (alert for error), and 2 px left accent',
           kinds)

        # Task API source icon classification + explicit src override
        R(CLEAR_JS)
        src_cases = [
            ('421Thalamus engine ready', None, 'engine'),
            ('New version 2.0 available', None, 'update'),
            ('MIDI keyboard connected', None, 'midi'),
            ('Audio output sample rate changed', None, 'audio'),
            ('CPU overload detected', None, 'perf'),
            ('Project saved to backup', None, 'project'),
            ('VST plug-in added to track', None, 'device'),
            ('Hello plain message', None, 'info'),
            ('Hello plain message override', 'midi', 'midi'),
        ]
        src_got = {}
        for txt, explicit, expected in src_cases:
            R(CLEAR_STACK_JS)
            arg = json.dumps({'text': txt, 'src': explicit}) if explicit else json.dumps({'text': txt})
            src_got[expected + ('_ovr' if explicit else '')] = J(R, r"""(() => {
              const c = notify(%s);
              const ic = c.el.querySelector('.apiIc');
              return {
                ds: ic && ic.dataset.src,
                svg: !!(ic && ic.querySelector('svg path')),
                logSrc: OVN.log[OVN.log.length - 1].src,
              };
            })()""" % arg)
        ok(all(v['ds'] == (k.replace('_ovr', '')) and v['svg'] and v['logSrc'] == v['ds']
               for k, v in src_got.items()),
           'Source icons auto-classify all 8 categories (engine/update/midi/audio/perf/project/device/info) and honour explicit src',
           src_got)

        # toast() wrapper and toastOnce()
        R(CLEAR_JS)
        tw = J(R, r"""(() => {
          toast('Via toast wrapper');
          const tEl = document.getElementById('toast');
          const shownLegacy = !!(tEl && tEl.classList.contains('show'));
          const cards = [...document.querySelectorAll('#ovNt .ovn .ovnT')].map(e => e.textContent);
          TOK.delete('ov5-once-test');
          toastOnce('ov5-once-test', 'Only once notice');
          toastOnce('ov5-once-test', 'Only once notice');
          const onceCount = OVN.log.filter(o => o.text === 'Only once notice').length;
          TOK.delete('ov5-once-test');
          return { shownLegacy, cards, onceCount };
        })()""")
        ok(not tw['shownLegacy'] and 'Via toast wrapper' in tw['cards']
           and 'Only once notice' in tw['cards'] and tw['onceCount'] == 1,
           'toast() delegates to notify() without activating legacy #toast; toastOnce() notifies only once per key',
           tw)

        # =====================================================================
        # 3. Deduplication, id in-place update, stack cap (3) & keep protection
        # =====================================================================
        R(CLEAR_JS)
        dedup = J(R, r"""(() => {
          const c1 = notify('Repeated plain text');
          const el1 = c1.el;
          const c2 = notify('Repeated plain text');
          const samePlain = (c1 === c2) && (el1 === c2.el) && OVN.list.length === 1;

          const u1 = notify({ id: 'ov5-upd', kind: 'info', text: 'Phase 1' });
          const uEl = u1.el;
          const u2 = notify({ id: 'ov5-upd', kind: 'done', text: 'Phase 2', action: { label: 'Open', run: () => {} } });
          const sameId = (u1 === u2) && (uEl === u2.el) && OVN.list.length === 2;
          return {
            samePlain,
            sameId,
            updCls: u2.el.className,
            updText: u2.el.querySelector('.ovnT').textContent,
            updAction: u2.el.querySelector('.ovnA button') && u2.el.querySelector('.ovnA button').textContent,
            domCards: document.querySelectorAll('#ovNt .ovn:not(.out)').length,
          };
        })()""")
        ok(dedup['samePlain'] and dedup['sameId']
           and has_ovn_kind(dedup['updCls'], 'done') and dedup['updText'] == 'Phase 2'
           and dedup['updAction'] == 'Open' and dedup['domCards'] == 2,
           'Duplicate plain text reuses the active card; matching id updates kind, text, and action in place',
           dedup)

        # Stack cap of 3 (oldest non-keep card evicted, all 4 kept in OVN.log)
        R(CLEAR_JS)
        cap = J(R, r"""(() => {
          notify('Cap 1');
          notify('Cap 2');
          notify('Cap 3');
          notify('Cap 4');
          return {
            active: OVN.list.map(x => x.text),
            logged: OVN.log.map(x => x.text),
          };
        })()""")
        ok(cap['active'] == ['Cap 2', 'Cap 3', 'Cap 4']
           and cap['logged'] == ['Cap 1', 'Cap 2', 'Cap 3', 'Cap 4'],
           'Stack caps at LOOK.ov.cards (3), evicting the oldest non-keep card while keeping all 4 in OVN.log',
           cap)

        # OV5c keep:true eviction protection
        R(CLEAR_JS)
        keep_ev = J(R, r"""(() => {
          notify({ id: 'ov5-pin', text: 'Pinned keep card', keep: true });
          notify('Temp A');
          notify('Temp B');
          notify('Temp C');
          const after4 = OVN.list.map(x => x.text);
          notify('Temp D');
          const after5 = OVN.list.map(x => x.text);
          return { after4, after5 };
        })()""")
        ok(keep_ev['after4'] == ['Pinned keep card', 'Temp B', 'Temp C']
           and keep_ev['after5'] == ['Pinned keep card', 'Temp C', 'Temp D'],
           'OV5c: keep:true cards are not evicted by newer non-keep notices; oldest non-keep cards are evicted instead',
           keep_ev)

        # =====================================================================
        # 4. Action button, Dismiss (✕) button, and "Do not show again" mute
        # =====================================================================
        R(CLEAR_JS)
        R(r"""(() => {
          window.__ov5Act = 0;
          notify({ text: 'Action test card', keep: true, action: { label: 'Apply now', run: () => { window.__ov5Act++; } } });
          return 0;
        })()""")
        pg.locator('#ovNt .ovn .ovnA button', has_text='Apply now').click()
        pg.wait_for_timeout(120)
        act_st = J(R, "({ ran: window.__ov5Act, listLen: OVN.list.length, domLen: document.querySelectorAll('#ovNt .ovn').length })")
        ok(act_st['ran'] == 1 and act_st['listLen'] == 0 and act_st['domLen'] == 0,
           'Clicking a notification action button runs action.run() and dismisses the card',
           act_st)

        R(CLEAR_JS)
        R("notify({ text: 'Dismiss me card', keep: true }); 0")
        pg.locator('#ovNt .ovn button.x[aria-label="Dismiss"]').click()
        pg.wait_for_timeout(120)
        dis_st = J(R, "({ listLen: OVN.list.length, domLen: document.querySelectorAll('#ovNt .ovn').length })")
        ok(dis_st['listLen'] == 0 and dis_st['domLen'] == 0,
           'Clicking the Dismiss (✕) button removes the card from OVN.list and the DOM',
           dis_st)

        # "Do not show again" mute: requires both mute:true AND id
        R(CLEAR_JS)
        no_id_mute = J(R, r"""(() => {
          notify({ text: 'Mute without id', mute: true, keep: true });
          return { hasQ: !!document.querySelector('#ovNt .ovn button.q') };
        })()""")
        ok(not no_id_mute['hasQ'],
           'mute:true without an id does not render a "Do not show again" button',
           no_id_mute)

        R(CLEAR_JS)
        R(r"""(() => {
          if (UI.ovMuted) delete UI.ovMuted['ov5-mute-id'];
          notify({ id: 'ov5-mute-id', text: 'Muteable hint', mute: true, keep: true });
          return 0;
        })()""")
        q_btn = pg.locator('#ovNt .ovn button.q')
        q_txt = q_btn.text_content()
        q_btn.click()
        pg.wait_for_timeout(120)
        mute_st = J(R, r"""(() => {
          const logBefore = OVN.log.length;
          const ret = notify({ id: 'ov5-mute-id', text: 'Should stay muted', mute: true });
          const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
          const res = {
            uiMuted: !!(UI.ovMuted && UI.ovMuted['ov5-mute-id']),
            lsMuted: !!(saved.ovMuted && saved.ovMuted['ov5-mute-id']),
            blockedRet: ret === null,
            listLen: OVN.list.length,
            logUnchanged: OVN.log.length === logBefore,
          };
          if (UI.ovMuted) delete UI.ovMuted['ov5-mute-id'];
          saveUI();
          return res;
        })()""")
        ok(q_txt == 'Do not show again' and mute_st['uiMuted'] and mute_st['lsMuted']
           and mute_st['blockedRet'] and mute_st['listLen'] == 0 and mute_st['logUnchanged'],
           '"Do not show again" persists UI.ovMuted[id] to localStorage, dismisses the card, and suppresses future notices with that id',
           mute_st)

        # =====================================================================
        # 5. Auto-drain timer, keep:true persistence, hover pause & focus pause
        # =====================================================================
        R(CLEAR_JS)
        R("ovLook().ms.drain = 320; 0")
        try:
            # 5a. Normal card drains automatically; keep:true card persists
            pg.mouse.move(10, 10)
            R("notify('Auto drain card'); notify({ text: 'Persistent keep card', keep: true }); 0")
            pg.wait_for_timeout(100)
            mid_drain = J(R, "OVN.list.map(x => x.text)")
            pg.wait_for_timeout(520)
            after_drain = J(R, "({ active: OVN.list.map(x => x.text), dom: [...document.querySelectorAll('#ovNt .ovn .ovnT')].map(e => e.textContent) })")
            ok('Auto drain card' in mid_drain and 'Persistent keep card' in mid_drain
               and after_drain['active'] == ['Persistent keep card']
               and after_drain['dom'] == ['Persistent keep card'],
               'Normal cards auto-drain after ovLook().ms.drain while keep:true cards stay on screen',
               {'mid': mid_drain, 'after': after_drain})

            # 5b. Pointer hover pauses drain; pointer leave resumes drain
            R(CLEAR_STACK_JS)
            R("notify('Hover pause card'); 0")
            pg.locator('#ovNt .ovn').hover()
            pg.wait_for_timeout(520)
            hov_held = J(R, "({ count: OVN.list.length, hold: !!(OVN.list[0] && OVN.list[0].hold) })")
            pg.mouse.move(10, 10)
            pg.wait_for_timeout(560)
            hov_gone = J(R, "({ count: OVN.list.length, dom: document.querySelectorAll('#ovNt .ovn').length })")
            ok(hov_held['count'] == 1 and hov_held['hold']
               and hov_gone['count'] == 0 and hov_gone['dom'] == 0,
               'Hovering a card pauses its drain timer (c.hold=true); leaving resumes and drains it',
               {'held': hov_held, 'gone': hov_gone})

            # 5c. Keyboard focus inside card pauses drain; blur resumes drain
            R(CLEAR_STACK_JS)
            pg.mouse.move(10, 10)
            R(r"""(() => {
              notify({ text: 'Focus pause card', action: { label: 'Focus btn', run: () => {} } });
              const b = document.querySelector('#ovNt .ovn .ovnA button');
              if (b) b.focus();
              return 0;
            })()""")
            pg.wait_for_timeout(520)
            foc_held = J(R, "({ count: OVN.list.length, hold: !!(OVN.list[0] && OVN.list[0].hold), active: document.activeElement && document.activeElement.textContent })")
            R("if (document.activeElement && document.activeElement.blur) document.activeElement.blur(); 0")
            pg.wait_for_timeout(560)
            foc_gone = J(R, "({ count: OVN.list.length, dom: document.querySelectorAll('#ovNt .ovn').length })")
            ok(foc_held['count'] == 1 and foc_held['hold'] and foc_held['active'] == 'Focus btn'
               and foc_gone['count'] == 0 and foc_gone['dom'] == 0,
               'Keyboard focus inside a card pauses its drain timer; blurring resumes and drains it',
               {'held': foc_held, 'gone': foc_gone})
        finally:
            R("ovLook().ms.drain = window.__ov5Save.drain; 0")

        # =====================================================================
        # 6. Bell badge, 50-log cap, 12-row menu, UP15 full text, action replay,
        #    .lfSeen, toggle, .lfClr clear, OV_HOOKS.notifyLog, and updNote
        # =====================================================================
        R(CLEAR_JS)
        empty_badge = J(R, r"""(() => {
          const b = document.querySelector('#ovNtBell b');
          return { text: b ? b.textContent : null, disp: b ? getComputedStyle(b).display : null };
        })()""")
        R("OV_HOOKS.notifyLog(); 0")
        pg.evaluate(WAIT_FRAME)
        empty_menu = J(R, r"""(() => {
          const m = document.getElementById('ctxm');
          const rows = [...m.querySelectorAll('button[data-i]')];
          return {
            open: !m.hidden && m.classList.contains('ovnLogM'),
            head: m.querySelector('.mh') && m.querySelector('.mh').textContent.trim(),
            rows: rows.map(r => ({ text: r.textContent.trim(), dis: r.disabled })),
            hasClr: !!m.querySelector('.lfClr'),
          };
        })()""")
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        ok(empty_badge['text'] == '' and empty_badge['disp'] == 'none'
           and empty_menu['open'] and empty_menu['head'] == 'Recent notifications'
           and len(empty_menu['rows']) == 1 and empty_menu['rows'][0]['text'] == 'Nothing yet'
           and empty_menu['rows'][0]['dis'] and not empty_menu['hasClr'],
           'Empty log hides the badge; OV_HOOKS.notifyLog() opens #ctxm.ovnLogM with disabled "Nothing yet" and no clear button',
           {'badge': empty_badge, 'menu': empty_menu})

        # 50-entry log cap and 9+ badge
        R(CLEAR_JS)
        cap50 = J(R, r"""(() => {
          OVN.seen = 0;
          for (let i = 1; i <= 55; i++) notify('History entry #' + i);
          const b = document.querySelector('#ovNtBell b');
          return {
            logLen: OVN.log.length,
            first: OVN.log[0].text,
            last: OVN.log[OVN.log.length - 1].text,
            badge: b ? b.textContent : '',
            badgeDisp: b ? getComputedStyle(b).display : '',
          };
        })()""")
        ok(cap50['logLen'] == 50 and cap50['first'] == 'History entry #6'
           and cap50['last'] == 'History entry #55' and cap50['badge'] == '9+'
           and cap50['badgeDisp'] != 'none',
           'OVN.log caps at the latest 50 entries and the bell badge displays "9+" for >9 unread notices',
           cap50)

        # 3 notices: short, action-replayable, and long (>110 chars for UP15 full text)
        R(CLEAR_JS)
        long_msg = (
            'Long notification text verifying UP15 restores the complete message without '
            'cutting off mid-word at ninety characters inside the bell history menu.'
        )
        R(r"""(() => {
          window.__ov5Replay = 0;
          OVN.seen = Date.now() - 1000;
          notify({ kind: 'info', text: 'First short notice' });
          notify({ kind: 'done', text: 'Replayable action notice', action: { label: 'Run again', run: () => { window.__ov5Replay++; } } });
          notify({ kind: 'warn', text: %s });
          return 0;
        })()""" % json.dumps(long_msg))
        pg.wait_for_timeout(450)  # clear any lfShut debounce
        pre_bell = J(R, "({ badge: document.querySelector('#ovNtBell b').textContent, active: OVN.list.length })")
        pg.locator('#ovNtBell').click()
        pg.wait_for_timeout(150)  # allow 75ms slide-out of active toasts
        menu3 = J(R, r"""(() => {
          const m = document.getElementById('ctxm');
          const br = document.getElementById('ovNtBell').getBoundingClientRect();
          const mr = m.getBoundingClientRect();
          const rows = [...m.querySelectorAll('button[data-i]')].map(r => {
            const lb = r.querySelector('.mlab');
            const tn = lb && [...lb.childNodes].find(n => n.nodeType === 3);
            return {
              text: tn ? tn.textContent : (lb ? lb.textContent : ''),
              title: lb ? lb.title : '',
              sub: r.querySelector('.msub') ? r.querySelector('.msub').textContent.trim() : '',
              kbd: r.querySelector('kbd') ? r.querySelector('kbd').textContent.trim() : '',
              hasIc: !!r.querySelector('i.mic svg'),
              seen: r.classList.contains('lfSeen'),
            };
          });
          return {
            open: !m.hidden && m.classList.contains('ovnLogM'),
            belowBell: mr.top >= br.bottom - 1,
            inViewport: mr.left >= 0 && mr.right <= innerWidth + 1,
            badgeAfter: document.querySelector('#ovNtBell b').textContent,
            activeAfter: OVN.list.length,
            domToastsAfter: document.querySelectorAll('#ovNt .ovn').length,
            hasClr: !!m.querySelector('.lfClr'),
            rows,
          };
        })()""")
        ok(pre_bell['badge'] == '3' and pre_bell['active'] == 3
           and menu3['open'] and menu3['belowBell'] and menu3['inViewport']
           and menu3['badgeAfter'] == '' and menu3['activeAfter'] == 0
           and menu3['domToastsAfter'] == 0 and menu3['hasClr']
           and len(menu3['rows']) == 3
           and menu3['rows'][0]['text'] == long_msg and menu3['rows'][0]['title'] == long_msg
           and menu3['rows'][1]['text'] == 'Replayable action notice'
           and '· Run again' in menu3['rows'][1]['sub'] and menu3['rows'][1]['kbd'] == '→'
           and menu3['rows'][2]['text'] == 'First short notice'
           and all(r['hasIc'] and not r['seen'] for r in menu3['rows']),
           'Bell click dismisses active cards, clears badge, opens newest-first menu with UP15 full text (>90 chars) and action subtitle/arrow',
           {'pre': pre_bell, 'menu': menu3})

        # Replay action directly from bell menu row 2
        pg.locator('#ctxm.ovnLogM > button[data-i="2"]').click()
        pg.evaluate(WAIT_FRAME)
        replay_st = J(R, "({ replay: window.__ov5Replay, closed: document.getElementById('ctxm').hidden })")
        ok(replay_st['replay'] == 1 and replay_st['closed'],
           'Clicking an action row in #ctxm.ovnLogM replays action.run() and closes the menu',
           replay_st)

        # Wait past 400ms lfShut debounce, reopen bell -> previously viewed rows marked .lfSeen; click bell again -> toggles closed
        pg.wait_for_timeout(460)
        pg.locator('#ovNtBell').click()
        pg.evaluate(WAIT_FRAME)
        seen_st = J(R, "({ open: !ctxm.hidden && ctxm.classList.contains('ovnLogM'), seen: document.querySelectorAll('#ctxm.ovnLogM > button[data-i].lfSeen').length })")
        pg.locator('#ovNtBell').click()
        pg.evaluate(WAIT_FRAME)
        tog_closed = J(R, "document.getElementById('ctxm').hidden")
        ok(seen_st['open'] and seen_st['seen'] == 3 and tog_closed,
           'Reopening the bell marks previously viewed items .lfSeen, and clicking the bell again toggles the menu closed',
           {'seen': seen_st, 'tog_closed': tog_closed})

        # 12-row display cap & .lfClr clear button
        R(CLEAR_JS)
        R(r"""(() => {
          OVN.seen = Date.now() - 1000;
          for (let i = 1; i <= 15; i++) notify('Menu cap item #' + i);
          return 0;
        })()""")
        pg.wait_for_timeout(460)
        pg.locator('#ovNtBell').click()
        pg.evaluate(WAIT_FRAME)
        cap12 = J(R, r"""(() => {
          const rows = [...document.querySelectorAll('#ctxm.ovnLogM > button[data-i] .mlab')].map(lb => {
            const tn = [...lb.childNodes].find(n => n.nodeType === 3);
            return tn ? tn.textContent : lb.textContent;
          });
          return { n: rows.length, first: rows[0], last: rows[rows.length - 1] };
        })()""")
        pg.locator('#ctxm.ovnLogM .lfClr').click()
        pg.evaluate(WAIT_FRAME)
        clr_st = J(R, "({ logLen: OVN.log.length, badge: document.querySelector('#ovNtBell b').textContent, hidden: ctxm.hidden })")
        ok(cap12['n'] == 12 and cap12['first'] == 'Menu cap item #15' and cap12['last'] == 'Menu cap item #4'
           and clr_st['logLen'] == 0 and clr_st['badge'] == '' and clr_st['hidden'],
           'Bell menu caps display at the 12 newest entries and .lfClr clears OVN.log, badge, and closes the menu',
           {'cap12': cap12, 'clr': clr_st})

        # Task API updNote integration (logs update notices; ignores "Do not restart")
        R(CLEAR_JS)
        upd_log = J(R, r"""(() => {
          OVN.seen = Date.now() - 1000;
          updNote('<b>Fortuan 9.9.9</b><small>Test update notes</small><button>Restart</button>', 5000);
          updNote('<b>Do not restart now</b><button>OK</button>', 5000);
          const card = document.getElementById('updCard');
          if (card) card.hidden = true;
          clearTimeout(updNote.t);
          return {
            len: OVN.log.length,
            entry: OVN.log[0] || null,
            badge: document.querySelector('#ovNtBell b').textContent,
          };
        })()""")
        ok(upd_log['len'] == 1 and upd_log['entry']
           and upd_log['entry']['src'] == 'update'
           and upd_log['entry']['go'] and upd_log['entry']['go'].get('upd') == 1
           and 'Fortuan 9.9.9' in upd_log['entry']['text']
           and 'Test update notes' in upd_log['entry']['text']
           and upd_log['badge'] == '1',
           'updNote() logs actionable update notices in OVN.log with src="update" and ignores "Do not restart" notices',
           upd_log)

        # =====================================================================
        # 7. OV5b (liteNotice & updCard / audiolabHost.updateReady) & OV5c (sgCard)
        # =====================================================================
        R(CLEAR_JS)
        R(r"""(() => {
          window.__ov5LiteOff = 0;
          window.__ov5LiteFn = () => { window.__ov5LiteOff++; };
          document.addEventListener('ovLiteOff', window.__ov5LiteFn);
          UI.lite = true; UI.liteMan = true; applyLite();
          liteNotice('slow graphics test');
          return 0;
        })()""")
        lite_card = J(R, r"""(() => {
          const c = OVN.list.find(x => x.id === 'ovLite');
          return {
            found: !!c,
            text: c && c.text,
            bodyLite: document.body.classList.contains('lite'),
            btn: c && c.el.querySelector('.ovnA button') && c.el.querySelector('.ovnA button').textContent,
          };
        })()""")
        pg.locator('#ovNt .ovn .ovnA button', has_text='Turn off').click()
        pg.wait_for_timeout(120)
        lite_after = J(R, r"""(() => {
          document.removeEventListener('ovLiteOff', window.__ov5LiteFn);
          return {
            uiLite: UI.lite,
            uiLiteMan: UI.liteMan,
            bodyLite: document.body.classList.contains('lite'),
            evFired: window.__ov5LiteOff,
            listLen: OVN.list.length,
          };
        })()""")
        ok(lite_card['found'] and 'Light mode is on: slow graphics test' in (lite_card['text'] or '')
           and lite_card['bodyLite'] and lite_card['btn'] == 'Turn off'
           and not lite_after['uiLite'] and lite_after['uiLiteMan'] is False
           and not lite_after['bodyLite'] and lite_after['evFired'] == 1
           and lite_after['listLen'] == 0,
           'OV5b: liteNotice() routes through notify (id=ovLite); "Turn off" disables Light mode and dispatches ovLiteOff',
           {'before': lite_card, 'after': lite_after})

        # OV5b: updCard / window.audiolabHost.updateReady
        R(CLEAR_JS)
        R(r"""(() => {
          window.__ov5Apply = 0;
          window.audiolabDesktop = { applyUpdate: () => { window.__ov5Apply++; } };
          window.__ov5UpdRet = window.audiolabHost.updateReady('9.8.8', 'Faster startup.');
          return 0;
        })()""")
        upd_card = J(R, r"""(() => {
          const c = OVN.list.find(x => x.id === 'ovUpd');
          return {
            ret: window.__ov5UpdRet,
            found: !!c,
            keep: !!(c && c.keep),
            cls: c && c.el.className,
            text: c && c.text,
            btn: c && c.el.querySelector('.ovnA button') && c.el.querySelector('.ovnA button').textContent,
          };
        })()""")
        pg.locator('#ovNt .ovn .ovnA button', has_text='Restart now').click()
        pg.wait_for_timeout(120)
        upd_after = J(R, r"""(() => {
          window.audiolabDesktop = window.__ov5Save.desktop;
          return { applied: window.__ov5Apply, listLen: OVN.list.length };
        })()""")
        ok(upd_card['ret'] is True and upd_card['found'] and upd_card['keep']
           and has_ovn_kind(upd_card['cls'], 'done')
           and 'Fortuan 9.8.8 is ready.' in (upd_card['text'] or '')
           and 'Faster startup.' in (upd_card['text'] or '')
           and upd_card['btn'] == 'Restart now'
           and upd_after['applied'] == 1 and upd_after['listLen'] == 0,
           'OV5b: audiolabHost.updateReady() / updCard() creates a keep:true done card whose "Restart now" calls applyUpdate()',
           {'card': upd_card, 'after': upd_after})

        # OV5c: SG_HOOKS.card(j) & sgCard(j) mounted inside notify()
        R(CLEAR_JS)
        sg_st = J(R, r"""(() => {
          const j = sgJob({
            kind: 'quick',
            name: 'OV5 Stem Test',
            len: 44100,
            sr: 44100,
            stems: [{ name: 'Drums', col: '#f5c84c', k: 0 }, { name: 'Bass', col: '#4c8dff', k: 1 }],
          });
          sgSetCw(j, 128);
          const hookNode = SG_HOOKS.card(j);
          const hookCanvases = hookNode.querySelectorAll('.sgSts .sgSs canvas').length;
          sgDrop(j, hookNode);

          const logBefore = OVN.log.length;
          sgCard(j);
          const card = document.getElementById('sgCard');
          const ovn = card && card.closest('#ovNt .ovn');
          const ovnT = ovn && ovn.querySelector('.ovnT');
          const csCard = card ? getComputedStyle(card) : null;
          const csT = ovnT ? getComputedStyle(ovnT) : null;

          // Push 3 regular toasts: keep:true sgJob card must survive eviction
          notify('After stem 1');
          notify('After stem 2');
          notify('After stem 3');
          const survived = !!(document.getElementById('sgCard') && OVN.list.some(x => x.id === 'sgJob'));
          const activeCount = OVN.list.length;

          const res = {
            hookCanvases,
            inOvn: !!ovn,
            ncId: j.nc && j.nc.id,
            ncKeep: !!(j.nc && j.nc.keep),
            tEmptyHidden: !!(ovnT && ovnT.textContent === '' && csT && csT.display === 'none'),
            cardStatic: !!(csCard && csCard.position === 'static' && csCard.borderTopWidth === '0px'),
            canvases: card ? card.querySelectorAll('.sgCs canvas').length : 0,
            hasOrb: !!(card && card.querySelector('.sgCo svg')),
            openVis: !!(card && !card.querySelector('[data-sg="open"]').hidden),
            stopVis: !!(card && !card.querySelector('[data-sg="stop"]').hidden),
            undoHidden: !!(card && card.querySelector('[data-sg="undo"]').hidden),
            noInnerClose: !(card && card.querySelector('.sgCx')),
            hasOvnClose: !!(ovn && ovn.querySelector('button.x[aria-label="Dismiss"]')),
            notLogged: OVN.log.length === logBefore + 3,
            survived,
            activeCount,
          };
          sgCardClose(j);
          clearInterval(j.tick);
          SG2.jobs.delete(j);
          res.closedClean = !document.getElementById('sgCard') && !OVN.list.some(x => x.id === 'sgJob');
          return res;
        })()""")
        ok(sg_st['hookCanvases'] == 2 and sg_st['inOvn'] and sg_st['ncId'] == 'sgJob'
           and sg_st['ncKeep'] and sg_st['tEmptyHidden'] and sg_st['cardStatic']
           and sg_st['canvases'] == 2 and sg_st['hasOrb']
           and sg_st['openVis'] and sg_st['stopVis'] and sg_st['undoHidden']
           and sg_st['noInnerClose'] and sg_st['hasOvnClose']
           and sg_st['notLogged'] and sg_st['survived'] and sg_st['activeCount'] == 3
           and sg_st['closedClean'],
           'OV5c: sgCard(j) mounts #sgCard inside notify() (hidden .ovnT, static layout, keep:true survival, no duplicate ✕, clean close)',
           sg_st)

        # =====================================================================
        # 8. N1 / N1b: ovReach() keeps draggable window grab strips reachable
        # =====================================================================
        R("openMixer(); devPop(true); 0")
        pg.evaluate(WAIT_FRAME)
        reach = J(R, r"""(() => {
          const vw = innerWidth, vh = innerHeight;
          const checkWin = (id) => {
            const w = document.getElementById(id);
            const h = w && w.querySelector(':scope > .fwh');
            if (!w || !h) return { ok: false, id };
            const tests = [
              ['left', '-2200px', '140px'],
              ['right', String(vw + 900) + 'px', '140px'],
              ['top', '140px', '-400px'],
              ['bottom', '140px', String(vh + 500) + 'px'],
            ];
            const out = {};
            for (const [dir, l, t] of tests) {
              w.style.left = l;
              w.style.top = t;
              ovReach();
              const hr = h.getBoundingClientRect();
              const keep = Math.min(hr.width, 220);
              out[dir] = {
                ok: hr.right >= keep - 1 && hr.left <= vw - keep + 1 && hr.top >= -1 && hr.top <= vh - 30 + 1,
                l: Math.round(hr.left),
                r: Math.round(hr.right),
                t: Math.round(hr.top),
                w: Math.round(hr.width),
                keep: Math.round(keep),
              };
            }
            return { ok: Object.values(out).every(x => x.ok), out };
          };
          const mix = checkWin('mixWin');
          const dev = checkWin('devWin');
          devPop(false);
          const mw = document.getElementById('mixWin');
          if (mw) mw.hidden = true;
          return { mix, dev };
        })()""")
        ok(reach['mix']['ok'] and reach['dev']['ok'],
           'N1/N1b: ovReach() pulls off-screen #mixWin and #devWin grab strips (.fwh) back inside the viewport from all 4 directions',
           reach)

        # =====================================================================
        # 9. Performance modes (fxzero, lkm1, lite) & Light theme (tm-light)
        # =====================================================================
        R(CLEAR_JS)
        modes = J(R, r"""(() => {
          // body.fxzero opaque card background
          document.body.classList.add('fxzero');
          const c0 = notify('Solid fxzero card');
          const fxzBg = getComputedStyle(c0.el).backgroundColor;
          document.body.classList.remove('fxzero');
          ovnDrop(c0);

          // body.lkm1 (reduce motion): ovMs('out')===0 -> synchronous DOM removal
          document.body.classList.add('lkm1');
          const outZero = ovMs('out') === 0;
          const c1 = notify('Reduce motion card');
          const el1 = c1.el;
          ovnDrop(c1);
          const syncRemoved = !el1.isConnected;
          document.body.classList.remove('lkm1');

          // body.lite (Light performance mode): no CSS animation on .ovn
          if (typeof pmSetStop === 'function') { pmSetStop(1); }
          else { UI.lite = true; applyLite(); }
          const c2 = notify('Lite mode card');
          const liteAnim = getComputedStyle(c2.el).animationName;
          const liteOn = document.body.classList.contains('lite');
          return { fxzBg, outZero, syncRemoved, liteOn, liteAnim };
        })()""")
        pg.wait_for_timeout(460)
        pg.locator('#ovNtBell').click()
        pg.evaluate(WAIT_FRAME)
        lite_menu = J(R, "({ open: !ctxm.hidden && ctxm.classList.contains('ovnLogM'), rows: document.querySelectorAll('#ctxm.ovnLogM > button[data-i]').length })")
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        ok(modes['fxzBg'] == 'rgb(36, 36, 46)' and modes['outZero'] and modes['syncRemoved']
           and modes['liteOn'] and modes['liteAnim'] == 'none'
           and lite_menu['open'] and lite_menu['rows'] >= 1,
           'fxzero gives opaque card fill, lkm1 drops cards synchronously (ovMs out=0), and Light performance mode disables animation cleanly',
           {'modes': modes, 'lite_menu': lite_menu})

        # Light theme check (if available)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R(CLEAR_JS)
            R("window.__ov5PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');")
            pg.wait_for_timeout(300)
            R("OVN.seen = Date.now() - 1000; notify({ kind: 'info', text: 'Light theme notification check' }); 0")
            pg.evaluate(WAIT_FRAME)
            lt_card = J(R, r"""(() => {
              const el = document.querySelector('#ovNt .ovn');
              const r = el ? el.getBoundingClientRect() : null;
              const b = document.getElementById('ovNtBell');
              const br = b ? b.getBoundingClientRect() : null;
              return {
                isLight: document.documentElement.classList.contains('tm-light'),
                cardVis: !!(r && r.width > 80 && r.height > 20),
                bellVis: !!(br && br.width > 12 && br.height > 12),
                badge: b && b.querySelector('b') && b.querySelector('b').textContent,
              };
            })()""")
            pg.wait_for_timeout(460)
            pg.locator('#ovNtBell').click()
            pg.evaluate(WAIT_FRAME)
            lt_menu = J(R, r"""(() => {
              const m = document.getElementById('ctxm');
              const r = m.getBoundingClientRect();
              return { open: !m.hidden && m.classList.contains('ovnLogM'), w: r.width, h: r.height };
            })()""")
            pg.keyboard.press('Escape')
            R("if (window.__ov5PrevTm && window.__ov5PrevTm.id) lfTmPick(window.__ov5PrevTm.id, window.__ov5PrevTm.mode || 'dark');")
            pg.wait_for_timeout(200)
            ok(lt_card['isLight'] and lt_card['cardVis'] and lt_card['bellVis']
               and lt_card['badge'] == '1' and lt_menu['open']
               and lt_menu['w'] > 120 and lt_menu['h'] > 40,
               'Light theme renders notification cards, bell badge, and #ctxm.ovnLogM cleanly',
               {'card': lt_card, 'menu': lt_menu})

        # =====================================================================
        # Restore state & check zero console / page errors
        # =====================================================================
        R(CLEAR_JS)
        R(r"""(() => {
          const s = window.__ov5Save;
          if (s) {
            ovLook().ms.drain = s.drain;
            UI.ovMuted = Object.assign({}, s.muted);
            window.audiolabDesktop = s.desktop;
            if (typeof pmApply === 'function') {
              UI.pm = s.pm && typeof s.pm === 'object' ? Object.assign({}, s.pm) : s.pm;
              UI.liteMan = s.liteMan;
              pmApply();
            } else { UI.lite = s.lite; UI.liteMan = s.liteMan; applyLite(); }
            saveUI();
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(not logs, 'no console errors or page errors', logs[:4])
    finally:
        b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
