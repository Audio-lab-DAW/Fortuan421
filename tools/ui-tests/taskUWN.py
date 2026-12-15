#!/usr/bin/env python3
# for: task GEM-65
# target: task UWN (15 Dec 2026, v1.517: Updates window lists everything new since your previous version, scrollable; al-uwn-last / al-uwn-from tracking, fallback to last 20 recent changes, UWN_HOOKS)
"""Task UWN (Updates window "What is new" list when up to date):
   - Presence & hooks:
     * uwnUpd, UWN_HOOKS (.from, .paint, .set), upvList, upvLoad, upvShort,
       updOpen, updPaint, updClose, UPD, UPV, UPDV2, NBU are all present.
   - Fresh boot (no prior al-uwn-last / al-uwn-from):
     * Records al-uwn-last = VERSION, leaves al-uwn-from unset, UWN_HOOKS.from() === ''.
     * Opening Updates while up to date ("You are up to date.") loads and merges
       update-notes.txt + commit titles, excludes future versions (> VERSION),
       and shows "Recent changes · 25 changes" capped at 20 items plus
       "and 5 more changes" (.upvm).
     * Verifies upvShort cleanup (strips "task ...:", "(v...)", "(#...)", trailing ".")
       and HTML escaping (no raw tags injected).
   - Scrollable list & viewport fit (1600x1000 and 1280x720):
     * .updn inline max-height is 'none' (!important) and overflow is 'visible',
       keeping <h5> pinned above the scrollable <ul class="upvl">.
     * .updn ul.upvl has overflow-y: auto, overscroll-behavior-y: contain,
       faded gradient mask, scrollHeight > clientHeight, responds to scrollTop,
       and keeps .cdb footer buttons within the viewport at both 1600x1000 and 1280x720.
   - UWN_HOOKS.set(v) filtering, formatting & fallback:
     * Known 'from' ('0.920') shows "New since 0.920 · 5 changes" with no .upvm cap.
     * Single change ('0.924') uses singular "New since 0.924 · 1 change".
     * Trailing '.0' in 'from' ('0.922.0') normalizes via updV to "New since 0.922 · 3 changes".
     * More than 20 changes with known 'from' ('0.901') lists all 24 items with no .upvm cap.
     * 'from' >= installed (VERSION or '9.999') falls back to "Recent changes" (20-item cap).
     * Browser ('web') mode also populates the scrollable changes list when up to date.
   - Guards (uwnUpd yields cleanly):
     * UPD.busy ('check') -> does not write New since / Recent changes.
     * UPD.r.status === 'error' -> does not write New since / Recent changes.
     * Offered update (UPD.r.latest > inst) -> yields to upvUpd ("New since <VER> · 2 changes").
     * Offered full update (NBU.r.offered.page > inst) -> yields to upvUpd.
     * Revert view (UPDV2.rev === true via [data-up="rev"]) -> .updn stays hidden;
       clicking Back ([data-up="revback"]) restores the task UWN list.
     * Empty matching list (S.all === 0) -> returns without overwriting .updn.
   - Upgrade boot lifecycle & "What is new" hand-off:
     * Booting with al-uwn-last = '0.920' (< VERSION) and al-upd-done sets
       al-uwn-from = '0.920', al-uwn-last = VERSION, UWN_HOOKS.from() === '0.920'.
     * Clicking "What is new" ([data-u="new"]) on #updCard hides the card and opens
       #updDlg with "New since 0.920 · 5 changes" in a scrollable .upvl list.
     * Same-version reload preserves al-uwn-from = '0.920'.
     * Newer al-uwn-last ('9.999') on reload does not overwrite al-uwn-from = '0.920'.
     * Subsequent upgrade (al-uwn-last = '0.922') updates al-uwn-from to '0.922'
       and Updates lists "New since 0.922 · 3 changes".
   - Clean teardown with zero console/page errors.
   python3 tools/ui-tests/taskUWN.py [index.html] [out dir]"""
import sys, os, json, re
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function uwnUpd(' not in SRC or 'window.UWN_HOOKS=' not in SRC:
    print('task UWN (Updates window what-is-new list) is not in this index.html yet: nothing to test')
    sys.exit(0)

M_VER = re.search(r"const VERSION='([^']+)'", SRC)
if not M_VER:
    print('FAIL could not find VERSION in index.html')
    sys.exit(1)
VER = M_VER.group(1)

# 24 notes in update-notes.txt <= VER (VER + 0.923..0.901) + 1 future note (9.991),
# plus 1 historical commit-title note (0.924) and 1 future commit-title note (9.990)
# => 25 total changes <= VER, and 2 future changes > VER.
NOTES_LINES = [
    f"v9.991 Future headline release with <future> polish.",
    f"v{VER} Updates window lists everything new since your previous version & <scroll> support.",
]
for i in range(923, 900, -1):
    NOTES_LINES.append(
        f"v0.{i} Release note item {i} with enough plain wording to wrap comfortably across lines inside the scrollable Updates window."
    )
NOTES_TXT = "\n".join(NOTES_LINES) + "\n"

COMMITS_JSON = json.dumps([
    {"commit": {"message": "task FUT: Future commit-only change (v9.990) (#901)"}},
    {"commit": {"message": "task DEMO: Mixer glow polish from commit title (v0.924) (#900)"}},
    {"commit": {"message": "docs: no version tag here"}},
])

MANIFEST_JSON = json.dumps({
    "version": VER,
    "notes": "Manifest fallback note.",
    "size": 0,
})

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


def make_desktop_init(ver):
    return (
        "window.audiolabDesktop={"
        "isDesktop:true,platform:'darwin',"
        f"version:async()=>'{ver}.0',"
        f"updateCheck:async()=>({{status:'current',installed:'{ver}',latest:'{ver}',at:Date.now()}}),"
        "applyUpdate:async()=>true,"
        "checkForUpdates:async()=>{}"
        "};"
    )


def make_base_ui_init(flag_key, extra_js=''):
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        "localStorage.setItem('audiolab-ui',JSON.stringify({"
        "order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1,"
        "wsShow:false,p1pAuto:false,scale:100,scaleAuto:false"
        "}));"
        + extra_js
        + "}"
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
    pg.route(
        'https://raw.githubusercontent.com/**/update-notes.txt*',
        lambda r: r.fulfill(
            status=200,
            content_type='text/plain; charset=utf-8',
            headers={'access-control-allow-origin': '*'},
            body=NOTES_TXT,
        ),
    )
    pg.route(
        'https://raw.githubusercontent.com/**/app-version.json*',
        lambda r: r.fulfill(
            status=200,
            content_type='application/json',
            headers={'access-control-allow-origin': '*'},
            body=MANIFEST_JSON,
        ),
    )
    pg.route(
        'https://api.github.com/**',
        lambda r: r.fulfill(
            status=200,
            content_type='application/json',
            headers={'access-control-allow-origin': '*'},
            body=COMMITS_JSON,
        ),
    )
    pg.route('https://raw.githubusercontent.com/**', lambda r: r.abort())
    pg.route('https://github.com/**', lambda r: r.abort())


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run('typeof uwnUpd===\"function\"&&typeof UWN_HOOKS===\"object\"&&typeof updOpen===\"function\"&&typeof upvList===\"function\"')}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(800)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def wait_upd_settled(pg, expect_list=True):
    cond = (
        "!!document.getElementById('updDlg')&&!UPD.busy&&!!document.querySelector('#updDlg .updn ul.upvl')"
        if expect_list
        else "!!document.getElementById('updDlg')&&!UPD.busy"
    )
    pg.wait_for_function(
        f"()=>{{try{{return AudioLab.run({json.dumps(cond)})}}catch(e){{return false}}}}",
        timeout=15000,
    )
    pg.evaluate(WAIT_FRAME)


def read_updn(R):
    return J(
        R,
        r"""(()=>{
          const d=document.getElementById('updDlg');
          if(!d)return null;
          const n=d.querySelector('.updn'),s=d.querySelector('.upds'),ul=n&&n.querySelector('ul.upvl');
          const lis=ul?[...ul.children].map(x=>({t:x.textContent,cls:x.className})):[];
          const csN=n?getComputedStyle(n):null,csU=ul?getComputedStyle(ul):null;
          const btns=[...d.querySelectorAll('.cdb button')].map(b=>{
            const rc=b.getBoundingClientRect();
            return{k:b.dataset.up||'',t:b.textContent,top:Math.round(rc.top),bottom:Math.round(rc.bottom),inView:rc.bottom<=window.innerHeight&&rc.top>=0};
          });
          return{
            status:s?s.textContent.trim():'',
            statusCls:s?s.className:'',
            hidden:n?n.hidden:null,
            display:csN?csN.display:null,
            nMaxH:csN?csN.maxHeight:null,
            nInlineMaxH:n?n.style.getPropertyValue('max-height'):'',
            nInlineMaxHPrio:n?n.style.getPropertyPriority('max-height'):'',
            nOverflow:csN?csN.overflow:null,
            h5:n&&n.querySelector('h5')?n.querySelector('h5').textContent:'',
            hasUl:!!ul,
            count:lis.length,
            moreItem:lis.find(x=>x.cls.includes('upvm'))||null,
            first:lis[0]?lis[0].t:'',
            second:lis[1]?lis[1].t:'',
            last:lis.length?lis[lis.length-1].t:'',
            allTexts:lis.map(x=>x.t),
            rawScrollTag:!!(n&&n.querySelector('scroll')),
            ulOverflowY:csU?csU.overflowY:null,
            ulOverscrollY:csU?csU.overscrollBehaviorY:null,
            ulMask:csU?(csU.maskImage||csU.webkitMaskImage||''):'',
            ulScrollH:ul?ul.scrollHeight:0,
            ulClientH:ul?ul.clientHeight:0,
            revOpen:!!(typeof UPDV2!=='undefined'&&UPDV2.rev),
            hasRevPanel:!!d.querySelector('.updrev'),
            hasRevBtn:!!d.querySelector('[data-up="rev"]'),
            btns,
            innerH:window.innerHeight,
          };
        })()""",
    )


def main():
    root = os.path.dirname(os.path.abspath(F))
    errs = []
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)

        # =====================================================================
        # Context 1: Fresh boot (no al-uwn-last / al-uwn-from) + hooks + guards
        # =====================================================================
        cx1 = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
        pg = cx1.new_page()
        pg.on('pageerror', lambda e: errs.append('ctx1 pageerror: ' + str(e)))
        pg.on(
            'console',
            lambda m: errs.append('ctx1 console: ' + m.text)
            if m.type == 'error' and 'net::' not in m.text and 'Failed to load resource' not in m.text
            else None,
        )
        attach_routes(pg, root)
        pg.add_init_script(
            make_base_ui_init(
                'uwn_c1',
                "localStorage.removeItem('al-uwn-last');localStorage.removeItem('al-uwn-from');localStorage.removeItem('al-upd-done');localStorage.removeItem('al-upv-exp');",
            )
            + make_desktop_init(VER)
        )
        pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
        wait_ready(pg)
        R = lambda js: pg.evaluate("js=>window.AudioLab.run(js)", js)

        # 1. Presence & fresh-boot localStorage state
        boot1 = J(
            R,
            r"""({
              ver: VERSION,
              hasUwnUpd: typeof uwnUpd === 'function',
              hasHooks: typeof UWN_HOOKS === 'object' && typeof UWN_HOOKS.from === 'function' && typeof UWN_HOOKS.paint === 'function' && typeof UWN_HOOKS.set === 'function',
              hasUpv: typeof upvList === 'function' && typeof upvLoad === 'function' && typeof upvShort === 'function',
              lsLast: localStorage.getItem('al-uwn-last'),
              lsFrom: localStorage.getItem('al-uwn-from'),
              hookFrom: UWN_HOOKS.from(),
            })""",
        )
        ok(
            boot1['hasUwnUpd'] and boot1['hasHooks'] and boot1['hasUpv'],
            'task UWN functions and UWN_HOOKS (.from/.paint/.set) are defined',
            boot1,
        )
        ok(
            boot1['lsLast'] == VER and boot1['lsFrom'] is None and boot1['hookFrom'] == '',
            'fresh boot records al-uwn-last=VERSION and leaves al-uwn-from / UWN_HOOKS.from() empty',
            boot1,
        )

        # 2. Open Updates while up to date (fallback: Recent changes, 20-item cap)
        R("updOpen()")
        wait_upd_settled(pg, expect_list=True)
        st1 = read_updn(R)
        ok(
            st1 is not None
            and 'You are up to date' in st1['status']
            and not st1['hidden']
            and st1['display'] != 'none'
            and st1['hasUl'],
            'Updates window shows "You are up to date." with a visible .updn ul.upvl list',
            {k: st1[k] for k in ('status', 'hidden', 'display', 'hasUl', 'h5')} if st1 else st1,
        )
        ok(
            st1['h5'] == 'Recent changes · 25 changes'
            and st1['count'] == 21
            and st1['moreItem'] is not None
            and st1['moreItem']['t'] == 'and 5 more changes',
            'without a known prior version, shows "Recent changes · 25 changes" with 20 items + "and 5 more changes"',
            {'h5': st1['h5'], 'count': st1['count'], 'more': st1['moreItem']},
        )
        ok(
            'Updates window lists everything new since your previous version & <scroll> support' == st1['first']
            and not st1['rawScrollTag']
            and st1['second'] == 'Mixer glow polish from commit title'
            and not any('Future' in t for t in st1['allTexts']),
            'merges update-notes.txt + commit titles, strips task/version/PR prefixes, escapes HTML, and excludes future (>VERSION) entries',
            {'first': st1['first'], 'second': st1['second'], 'rawScrollTag': st1['rawScrollTag']},
        )

        # 3. Scrollability & viewport fit at 1600x1000
        scroll_res = J(
            R,
            r"""(()=>{
              const u=document.querySelector('#updDlg .updn ul.upvl');
              const before=u.scrollTop;
              u.scrollTop=120;
              const after=u.scrollTop;
              u.scrollTop=0;
              return{before,after,maxScroll:u.scrollHeight-u.clientHeight};
            })()""",
        )
        ok(
            st1['nInlineMaxH'] == 'none'
            and st1['nInlineMaxHPrio'] == 'important'
            and st1['nMaxH'] == 'none'
            and st1['nOverflow'] == 'visible'
            and st1['ulOverflowY'] == 'auto'
            and st1['ulOverscrollY'] == 'contain'
            and 'gradient' in st1['ulMask']
            and st1['ulScrollH'] > st1['ulClientH'] > 0
            and st1['ulClientH'] <= 305
            and scroll_res['after'] > 0
            and all(bt['inView'] for bt in st1['btns']),
            'list scrolls cleanly inside ul.upvl with fade mask, unclipped .updn wrapper, and in-view buttons at 1600x1000',
            {
                'nMaxH': st1['nMaxH'],
                'nOv': st1['nOverflow'],
                'ulOv': st1['ulOverflowY'],
                'scrollH': st1['ulScrollH'],
                'clientH': st1['ulClientH'],
                'scrollAfter': scroll_res['after'],
                'btns': st1['btns'],
            },
        )

        # 4. Compact 1280x720 viewport scrollability & button fit
        pg.set_viewport_size({'width': 1280, 'height': 720})
        pg.evaluate(WAIT_FRAME)
        st_720 = read_updn(R)
        ok(
            st_720['ulScrollH'] > st_720['ulClientH'] > 0
            and st_720['ulClientH'] <= 280
            and len(st_720['btns']) >= 2
            and all(bt['inView'] for bt in st_720['btns']),
            'at 1280x720 the scrollable list shrinks to fit (<=38vh) and all footer buttons stay inside the viewport',
            {'clientH': st_720['ulClientH'], 'scrollH': st_720['ulScrollH'], 'btns': st_720['btns']},
        )
        pg.set_viewport_size({'width': 1600, 'height': 1000})
        pg.evaluate(WAIT_FRAME)

        # 5. UWN_HOOKS.set(v): range filtering, singular/plural, .0 normalization, >20 uncapped, >=inst fallback
        R("UWN_HOOKS.set('0.920'); updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_from = read_updn(R)
        ok(
            R("UWN_HOOKS.from()") == '0.920'
            and st_from['h5'] == 'New since 0.920 · 5 changes'
            and st_from['count'] == 5
            and st_from['moreItem'] is None
            and '921' in st_from['last']
            and not any('920' in t for t in st_from['allTexts']),
            'UWN_HOOKS.set("0.920") renders "New since 0.920 · 5 changes" with exact exclusive-from..inclusive-inst range',
            {'h5': st_from['h5'], 'count': st_from['count'], 'last': st_from['last']},
        )

        R("UWN_HOOKS.set('0.924'); updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_one = read_updn(R)
        ok(
            st_one['h5'] == 'New since 0.924 · 1 change' and st_one['count'] == 1,
            'single change uses singular wording ("New since 0.924 · 1 change")',
            {'h5': st_one['h5'], 'count': st_one['count']},
        )

        R("UWN_HOOKS.set('0.922.0'); updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_dot0 = read_updn(R)
        ok(
            st_dot0['h5'] == 'New since 0.922 · 3 changes' and st_dot0['count'] == 3,
            '3-part ".0" from version ("0.922.0") is normalized via updV to "New since 0.922 · 3 changes"',
            {'h5': st_dot0['h5'], 'count': st_dot0['count']},
        )

        R("UWN_HOOKS.set('0.901'); updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_many = read_updn(R)
        ok(
            st_many['h5'] == 'New since 0.901 · 24 changes'
            and st_many['count'] == 24
            and st_many['moreItem'] is None
            and st_many['ulScrollH'] > st_many['ulClientH'],
            'known prior version with >20 changes lists all 24 changes (no 20-item cap) and scrolls',
            {'h5': st_many['h5'], 'count': st_many['count'], 'more': st_many['moreItem'], 'scrollH': st_many['ulScrollH'], 'clientH': st_many['ulClientH']},
        )

        R(f"UWN_HOOKS.set({json.dumps(VER)}); updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_eq = read_updn(R)
        R("UWN_HOOKS.set('9.999'); updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_gt = read_updn(R)
        ok(
            st_eq['h5'] == 'Recent changes · 25 changes'
            and st_eq['count'] == 21
            and st_gt['h5'] == 'Recent changes · 25 changes'
            and st_gt['count'] == 21,
            'from >= installed (VERSION or 9.999) falls back cleanly to "Recent changes" (20-item cap)',
            {'eq': (st_eq['h5'], st_eq['count']), 'gt': (st_gt['h5'], st_gt['count'])},
        )

        # 6. Guards: busy, error, offered update (UPD.r.latest & NBU.r.offered.page), Revert view, S.all===0
        R("UWN_HOOKS.set('0.920'); UPD.busy='check'; updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_busy = read_updn(R)
        R("UPD.busy=''; UPD.r={shell:'new',status:'error',reason:'offline',installed:VERSION,at:Date.now()}; updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_err = read_updn(R)
        ok(
            'Looking for a newer version' in st_busy['status']
            and not st_busy['h5'].startswith('New since')
            and not st_busy['h5'].startswith('Recent changes')
            and 'not connected' in st_err['status']
            and not st_err['h5'].startswith('New since')
            and not st_err['h5'].startswith('Recent changes'),
            'uwnUpd stays out of the way when UPD.busy is active or status is "error"',
            {'busy': (st_busy['status'], st_busy['h5']), 'err': (st_err['status'], st_err['h5'])},
        )

        R("UPD.r={shell:'new',status:'available',installed:VERSION,latest:'9.991',at:Date.now()}; updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_offer = read_updn(R)
        ok(
            st_offer['h5'] == f'New since {VER} · 2 changes'
            and st_offer['count'] == 2
            and any('Future headline release' in t for t in st_offer['allTexts'])
            and any('Future commit-only change' in t for t in st_offer['allTexts']),
            'when an update is offered (latest > inst), uwnUpd yields to upvUpd ("New since <VER> · 2 changes")',
            {'h5': st_offer['h5'], 'all': st_offer['allTexts']},
        )

        R("UPD.r={shell:'new',status:'current',installed:VERSION,latest:VERSION,at:Date.now()}; if(typeof NBU!=='undefined')NBU.r={offered:{page:'9.991'}}; updPaint()")
        pg.evaluate(WAIT_FRAME)
        st_nbu = read_updn(R)
        R("if(typeof NBU!=='undefined')NBU.r=null; updPaint()")
        pg.evaluate(WAIT_FRAME)
        ok(
            st_nbu['h5'] == f'New since {VER} · 2 changes' and st_nbu['count'] == 2,
            'when a full update is offered via NBU.r.offered.page > inst, uwnUpd yields to upvUpd',
            {'h5': st_nbu['h5'], 'count': st_nbu['count']},
        )

        # Revert view guard (UPDV2.rev === true) and Back recovery
        st_pre_rev = read_updn(R)
        ok(
            st_pre_rev['hasRevBtn'] and st_pre_rev['h5'] == 'New since 0.920 · 5 changes',
            'after clearing offered update, Updates restores "New since 0.920 · 5 changes" and Revert button',
            {'hasRevBtn': st_pre_rev['hasRevBtn'], 'h5': st_pre_rev['h5']},
        )
        pg.click('#updDlg [data-up="rev"]')
        pg.evaluate(WAIT_FRAME)
        st_rev = read_updn(R)
        R("UWN_HOOKS.paint()")
        pg.evaluate(WAIT_FRAME)
        st_rev2 = read_updn(R)
        pg.click('#updDlg [data-up="revback"]')
        pg.evaluate(WAIT_FRAME)
        st_back = read_updn(R)
        ok(
            st_rev['revOpen']
            and st_rev['hasRevPanel']
            and st_rev['display'] == 'none'
            and st_rev2['display'] == 'none'
            and not st_back['revOpen']
            and not st_back['hasRevPanel']
            and st_back['display'] != 'none'
            and st_back['h5'] == 'New since 0.920 · 5 changes',
            'Revert view hides .updn (even on direct UWN_HOOKS.paint()), and Back restores "New since 0.920 · 5 changes"',
            {
                'revDisp': st_rev['display'],
                'rev2Disp': st_rev2['display'],
                'backH5': st_back['h5'],
                'backDisp': st_back['display'],
            },
        )

        # Empty-match guard (S.all === 0)
        st_empty = J(
            R,
            r"""(()=>{
              const savedUpv=UPV.notes, savedUpd=UPD.notes;
              UPV.notes=[{v:'0.910',t:'Older than from'}];
              UPD.notes=[];
              UWN_HOOKS.set('0.920');
              updPaint();
              const n=document.querySelector('#updDlg .updn');
              const out={hidden:n.hidden,h5:n.querySelector('h5')?n.querySelector('h5').textContent:'',ul:!!n.querySelector('ul.upvl')};
              UPV.notes=savedUpv; UPD.notes=savedUpd;
              updPaint();
              return out;
            })()""",
        )
        ok(
            st_empty['hidden'] is True and st_empty['h5'] == '' and not st_empty['ul'],
            'when no notes fall in (from, inst], uwnUpd returns without writing an empty .upvl list',
            st_empty,
        )

        # Browser ('web') mode check
        R("updClose(); delete window.audiolabDesktop; UWN_HOOKS.set('0.922'); updOpen()")
        wait_upd_settled(pg, expect_list=True)
        st_web = read_updn(R)
        ok(
            'web version' in st_web['status']
            and st_web['h5'] == 'New since 0.922 · 3 changes'
            and st_web['count'] == 3,
            'browser ("web") mode also shows the task UWN changes list when current',
            {'status': st_web['status'], 'h5': st_web['h5'], 'count': st_web['count']},
        )
        R("updClose()")
        cx1.close()

        # =====================================================================
        # Context 2: Real upgrade boot (al-uwn-last < VERSION) + al-upd-done
        #            "What is new" button + same-version / downgrade / next-upgrade reloads
        # =====================================================================
        cx2 = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
        pg2 = cx2.new_page()
        pg2.on('pageerror', lambda e: errs.append('ctx2 pageerror: ' + str(e)))
        pg2.on(
            'console',
            lambda m: errs.append('ctx2 console: ' + m.text)
            if m.type == 'error' and 'net::' not in m.text and 'Failed to load resource' not in m.text
            else None,
        )
        attach_routes(pg2, root)
        pg2.add_init_script(
            make_base_ui_init(
                'uwn_c2',
                "localStorage.setItem('al-uwn-last','0.920');"
                "localStorage.removeItem('al-uwn-from');"
                f"localStorage.setItem('al-upd-done',JSON.stringify({{from:'0.920',to:{json.dumps(VER)},auto:false,t:Date.now()}}));",
            )
            + make_desktop_init(VER)
        )
        pg2.goto('https://app.test/index.html', wait_until='domcontentloaded')
        wait_ready(pg2)
        R2 = lambda js: pg2.evaluate("js=>window.AudioLab.run(js)", js)

        boot2 = J(
            R2,
            r"""({
              lsFrom: localStorage.getItem('al-uwn-from'),
              lsLast: localStorage.getItem('al-uwn-last'),
              hookFrom: UWN_HOOKS.from(),
            })""",
        )
        ok(
            boot2['lsFrom'] == '0.920' and boot2['lsLast'] == VER and boot2['hookFrom'] == '0.920',
            'upgrade boot (al-uwn-last="0.920" < VERSION) persists al-uwn-from="0.920" and updates al-uwn-last=VERSION',
            boot2,
        )

        # Wait for the 2.5 s "Fortuan was updated" card and click "What is new"
        pg2.wait_for_function(
            "()=>{const c=document.getElementById('updCard');return !!(c&&!c.hidden&&c.querySelector('[data-u=\"new\"]'))}",
            timeout=10000,
        )
        pg2.wait_for_timeout(400)
        card_txt = R2("document.getElementById('updCard').innerText")
        ok(
            'was updated to version' in card_txt and 'What is new' in card_txt,
            'post-update card appears with "What is new" button',
            card_txt[:160],
        )
        pg2.click('#updCard [data-u="new"]')
        wait_upd_settled(pg2, expect_list=True)
        card_hidden = R2("document.getElementById('updCard').hidden")
        st_wn = read_updn(R2)
        ok(
            card_hidden is True
            and st_wn is not None
            and 'You are up to date' in st_wn['status']
            and st_wn['h5'] == 'New since 0.920 · 5 changes'
            and st_wn['count'] == 5
            and st_wn['hasUl'],
            'clicking "What is new" hides #updCard and opens #updDlg listing "New since 0.920 · 5 changes"',
            {'cardHidden': card_hidden, 'h5': st_wn['h5'] if st_wn else None, 'count': st_wn['count'] if st_wn else None},
        )
        R2("updClose()")

        # Reload 2: same-version restart keeps al-uwn-from='0.920'
        pg2.reload(wait_until='domcontentloaded')
        wait_ready(pg2)
        same_v = J(
            R2,
            "({lsFrom:localStorage.getItem('al-uwn-from'),lsLast:localStorage.getItem('al-uwn-last'),hookFrom:UWN_HOOKS.from()})",
        )
        ok(
            same_v['lsFrom'] == '0.920' and same_v['lsLast'] == VER and same_v['hookFrom'] == '0.920',
            'same-version reload keeps al-uwn-from="0.920" intact until the next update',
            same_v,
        )

        # Reload 3: newer al-uwn-last ('9.999') does NOT overwrite al-uwn-from
        R2("localStorage.setItem('al-uwn-last','9.999')")
        pg2.reload(wait_until='domcontentloaded')
        wait_ready(pg2)
        down_v = J(
            R2,
            "({lsFrom:localStorage.getItem('al-uwn-from'),lsLast:localStorage.getItem('al-uwn-last'),hookFrom:UWN_HOOKS.from()})",
        )
        ok(
            down_v['lsFrom'] == '0.920' and down_v['lsLast'] == VER and down_v['hookFrom'] == '0.920',
            'reload from a higher al-uwn-last ("9.999") preserves al-uwn-from="0.920" and resets al-uwn-last=VERSION',
            down_v,
        )

        # Reload 4: next upgrade (al-uwn-last='0.922') updates al-uwn-from to '0.922'
        R2("localStorage.setItem('al-uwn-last','0.922')")
        pg2.reload(wait_until='domcontentloaded')
        wait_ready(pg2)
        next_v = J(
            R2,
            "({lsFrom:localStorage.getItem('al-uwn-from'),lsLast:localStorage.getItem('al-uwn-last'),hookFrom:UWN_HOOKS.from()})",
        )
        R2("updOpen()")
        wait_upd_settled(pg2, expect_list=True)
        st_next = read_updn(R2)
        ok(
            next_v['lsFrom'] == '0.922'
            and next_v['lsLast'] == VER
            and next_v['hookFrom'] == '0.922'
            and st_next['h5'] == 'New since 0.922 · 3 changes'
            and st_next['count'] == 3,
            'next upgrade updates al-uwn-from to "0.922" and Updates shows "New since 0.922 · 3 changes"',
            {'next': next_v, 'h5': st_next['h5'], 'count': st_next['count']},
        )
        R2("updClose()")
        cx2.close()
        b.close()

    ok(not errs, 'zero console/page errors during task UWN checks', errs[:5])
    print(f'PASSED {N[0] - len(FAIL)}/{N[0]}')
    if FAIL:
        sys.exit(1)


if __name__ == '__main__':
    main()
