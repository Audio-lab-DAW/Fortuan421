#!/usr/bin/env python3
# for: task GEM-49
# target: task SST (13 Dec 2026, v1.294: Sections button next to song start, faded with proximity reveal, new markers icon)
"""Task SST (Sections button moves next to the song start, faded with proximity reveal, new markers icon):
   - Presence, default state & icon:
     * /*SST*/ stylesheet, lgfSecOn, lgfSecSet, lgfSecPaint, lgfSecMount and #bSecs exist.
     * Section strip is hidden by default (UI.lgfSec unset, lgfSecOn() === false, SECH === 0).
     * #bSecs has type="button", aria-label="Mark sections", aria-pressed="false", no .on class,
       and tooltip 'Mark sections: show the strip where you drag out intro, verse, drop, chorus…'.
     * New markers-on-a-bar SVG icon (viewBox="0 0 16 16", aria-hidden="true", 2 <path> flag
       elements + 3 <rect> segmented bar blocks at opacities .95, .6, .35).
   - Placement & geometry in #hdrcol .cap:
     * Left-tracks mode: #bSecs sits pinned at the right end of #hdrcol .cap (right: 4px, top: 2px,
       20x14) right beside the song start (X0), with right-to-left order #bHcz (right: 54px) ->
       #bColl (right: 28px) -> #bSecs (right: 4px) -> cap.right.
     * Zero overlap and zero clipping for #bSecs, #bColl, #bHcz, #bLgz and the "Tracks" text node
       inside #hdrcol .cap across 1600x1000, 1280x800 and 1100x700 viewports.
     * Right-tracks mode (UI.tracksRight = true, body.tr-right): mirrored to the left edge of
       #hdrcol .cap (next to the arrangement) in order #bSecs (left: 4px) -> #bColl (left: 28px) ->
       #bHcz (left: 54px), zero overlap and zero clipping.
   - Faded idle state & proximity reveal (--lfp, R = 90 px):
     * Far pointer: #bSecs --lfp = 0.00 and opacity ~0.20; #bHcz --lfp = 0.00 and opacity ~0.30.
     * Moving pointer to 45 px -> 18 px -> 0 px (on button) increases --lfp (~0.50 -> ~0.80 -> 1.00)
       and computed opacity (~0.60 -> ~0.84 -> 1.00) monotonically.
     * Both #bSecs and #bHcz track pointer proximity independently via their own bounding boxes.
     * document pointerleave resets --lfp to 0 on both #bSecs and #bHcz and restores idle opacity.
     * Keyboard :focus-visible (Shift+Tab from #bLgz to #bSecs while pointer is far away) raises
       #bSecs opacity to 1.00.
     * Proximity reveal works identically in body.tr-right mode.
   - Toggle, active .on floor, SECH/AY layout shift, strip interaction & reload persistence:
     * Clicking #bSecs stops propagation (pointerdown & click do not bubble to #hdrcol .cap).
     * Toggling on sets UI.lgfSec === 1, SECH === 19, .on, aria-pressed="true", tooltip
       'Hide the section markers strip', and shifts AY, #hdrcol .cap top and #hdrin top down by 19 px.
     * Active .on floor keeps opacity at ~0.55 when pointer is far away or 60 px away, rises above
       0.55 at 18 px (~0.84) and reaches 1.00 on hover.
     * When open, hovering in the section strip shows cursor 'copy', right-clicking opens secMenu
       ('Add 8-bar section here'), and dragging creates a section in S.sections (undoable).
     * Persists UI.lgfSec = 1 across reload (boots with SECH === 19 and #bSecs.on).
     * Toggling off restores UI.lgfSec === undefined, SECH === 0, original AY, idle opacity ~0.20,
       clears lgfSec in localStorage, and stops right-clicks below the ruler from opening secMenu.
   - Clean state restoration & zero console/page errors.
   python3 tools/ui-tests/taskSST.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if '/*SST*/' not in SRC or 'function lgfSecMount(' not in SRC:
    print('task SST is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('ssti')) {
    sessionStorage.setItem('ssti', '1');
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


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function("()=>!!document.getElementById('bSecs')", timeout=30000)
    pg.wait_for_timeout(1500)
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
    wait_ready(pg)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, ctx, pg, logs, R


def cap_geometry(R):
    return J(R, r"""(() => {
      const cap = document.querySelector('#hdrcol .cap');
      const hc = document.getElementById('hdrcol');
      const arrEl = document.getElementById('arr');
      const cr = cap.getBoundingClientRect();
      const hr = hc.getBoundingClientRect();
      const ar = arrEl.getBoundingClientRect();
      const box = el => {
        if (!el) return null;
        const r = el.getBoundingClientRect();
        return {
          l: +(r.left - cr.left).toFixed(2),
          t: +(r.top - cr.top).toFixed(2),
          r: +(r.right - cr.left).toFixed(2),
          b: +(r.bottom - cr.top).toFixed(2),
          w: +r.width.toFixed(2),
          h: +r.height.toFixed(2),
          x: +r.left.toFixed(2),
          y: +r.top.toFixed(2),
          cx: +(r.left + r.width / 2).toFixed(2),
          cy: +(r.top + r.height / 2).toFixed(2),
          absR: +r.right.toFixed(2),
          absB: +r.bottom.toFixed(2)
        };
      };
      const items = [];
      for (const el of cap.children) {
        const cs = getComputedStyle(el);
        if (cs.display === 'none' || cs.visibility === 'hidden') continue;
        const bx = box(el);
        if (bx.w > 0 && bx.h > 0) items.push({ id: el.id || el.tagName, ...bx });
      }
      for (const n of cap.childNodes) {
        if (n.nodeType === 3 && n.textContent.trim()) {
          const rg = document.createRange();
          rg.selectNodeContents(n);
          const r = rg.getBoundingClientRect();
          items.push({
            id: 'text:' + n.textContent.trim(),
            l: +(r.left - cr.left).toFixed(2),
            t: +(r.top - cr.top).toFixed(2),
            r: +(r.right - cr.left).toFixed(2),
            b: +(r.bottom - cr.top).toFixed(2),
            w: +r.width.toFixed(2),
            h: +r.height.toFixed(2)
          });
        }
      }
      const clipped = [];
      for (const it of items) {
        if (it.t < -0.6 || it.b > cr.height + 0.6 || it.l < -0.6 || it.r > cr.width + 0.6) {
          clipped.push(it.id);
        }
      }
      const overlaps = [];
      for (let i = 0; i < items.length; i++) {
        for (let j = i + 1; j < items.length; j++) {
          const a = items[i], b = items[j];
          const ox = Math.min(a.r, b.r) - Math.max(a.l, b.l);
          const oy = Math.min(a.b, b.b) - Math.max(a.t, b.t);
          if (ox > 0.5 && oy > 0.5) overlaps.push(a.id + '<>' + b.id);
        }
      }
      return {
        cap: { l: +cr.left.toFixed(2), t: +cr.top.toFixed(2), w: +cr.width.toFixed(2), h: +cr.height.toFixed(2), r: +cr.right.toFixed(2) },
        hdr: { l: +hr.left.toFixed(2), r: +hr.right.toFixed(2), w: +hr.width.toFixed(2) },
        arr: { l: +ar.left.toFixed(2), t: +ar.top.toFixed(2) },
        X0, HDRW, AY, TY, RUL, SECH, arrW,
        capTop: parseFloat(cap.style.top) || 0,
        capClip: cap.style.clipPath || '',
        hdrinTop: parseFloat(document.getElementById('hdrin').style.top) || 0,
        trRight: document.body.classList.contains('tr-right'),
        bSecs: box(document.getElementById('bSecs')),
        bColl: box(document.getElementById('bColl')),
        bHcz: box(document.getElementById('bHcz')),
        bLgz: box(document.getElementById('bLgz')),
        clipped,
        overlaps
      };
    })()""")


def read_fade(R):
    return J(R, r"""(() => {
      const st = id => {
        const b = document.getElementById(id);
        if (!b) return null;
        const cs = getComputedStyle(b);
        return {
          lfp: b.style.getPropertyValue('--lfp'),
          lfpNum: parseFloat(b.style.getPropertyValue('--lfp') || '0'),
          op: +parseFloat(cs.opacity).toFixed(3),
          on: b.classList.contains('on'),
          fv: b.matches(':focus-visible')
        };
      };
      return { bSecs: st('bSecs'), bHcz: st('bHcz') };
    })()""")


def move_and_settle(pg, x, y, ms=260):
    pg.mouse.move(x, y)
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(ms)


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = boot(p)

        # Clean baseline view
        R(r"""(() => {
          if (typeof WS === 'object' && WS.on) wsClose();
          if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
          stop();
          UI.follow = false;
          if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
          if ((UI.scale ?? 100) !== 100) { UI.scale = 100; applyScale(); }
          V.x = 0; V.y = 0; dirty = true; drawArr();
        })()""")
        pg.evaluate(WAIT_FRAME)

        # ------------------------------------------------------------------
        # 1. Presence, default hidden state & new markers icon
        # ------------------------------------------------------------------
        info = J(R, r"""(() => {
          const btn = document.getElementById('bSecs');
          const cap = document.querySelector('#hdrcol .cap');
          const svg = btn && btn.querySelector('svg');
          const paths = svg ? [...svg.querySelectorAll('path')].map(el => ({
            d: el.getAttribute('d'),
            fill: el.getAttribute('fill'),
            stroke: el.getAttribute('stroke')
          })) : [];
          const rects = svg ? [...svg.querySelectorAll('rect')].map(el => ({
            x: el.getAttribute('x'),
            y: el.getAttribute('y'),
            w: el.getAttribute('width'),
            h: el.getAttribute('height'),
            op: el.getAttribute('opacity')
          })) : [];
          const hasStyle = [...document.querySelectorAll('style')].some(s => s.textContent.includes('/*SST*/'));
          const cs = btn ? getComputedStyle(btn) : null;
          return {
            fns: [typeof lgfSecOn, typeof lgfSecSet, typeof lgfSecPaint, typeof lgfSecMount],
            hasStyle,
            mounted: !!(btn && cap && cap.contains(btn)),
            type: btn && btn.type,
            ariaLabel: btn && btn.getAttribute('aria-label'),
            ariaPressed: btn && btn.getAttribute('aria-pressed'),
            title: btn && btn.title,
            onClass: !!(btn && btn.classList.contains('on')),
            uiLgfSec: UI.lgfSec === undefined ? null : UI.lgfSec,
            lgfSecOn: lgfSecOn(),
            SECH,
            pos: cs && cs.position,
            zIndex: cs && cs.zIndex,
            svgViewBox: svg && svg.getAttribute('viewBox'),
            svgAriaHidden: svg && svg.getAttribute('aria-hidden'),
            paths,
            rects
          };
        })()""")

        ok(info['fns'] == ['function'] * 4, 'lgfSec helpers defined', info['fns'])
        ok(info['hasStyle'] and info['mounted'], 'SST stylesheet injected and #bSecs mounted in #hdrcol .cap', info)
        ok(info['uiLgfSec'] is None and info['lgfSecOn'] is False and info['SECH'] == 0,
           'section strip hidden by default (UI.lgfSec unset, SECH === 0)', info)
        ok(info['type'] == 'button' and info['ariaLabel'] == 'Mark sections'
           and info['ariaPressed'] == 'false' and not info['onClass'],
           '#bSecs default attributes (type, aria-label, aria-pressed=false, not .on)', info)
        ok(info['title'] == 'Mark sections: show the strip where you drag out intro, verse, drop, chorus…',
           '#bSecs off-state tooltip matches SST text', info['title'])
        ok(info['pos'] == 'absolute' and info['zIndex'] == '6',
           '#bSecs is position:absolute z-index:6', (info['pos'], info['zIndex']))
        ok(info['svgViewBox'] == '0 0 16 16' and info['svgAriaHidden'] == 'true'
           and len(info['paths']) == 2 and len(info['rects']) == 3
           and [r['op'] for r in info['rects']] == ['.95', '.6', '.35'],
           '#bSecs uses new flag-on-segmented-bar SVG icon (2 paths + 3 rects at .95/.6/.35)',
           {'paths': len(info['paths']), 'rects': info['rects']})

        # ------------------------------------------------------------------
        # 2. Placement & geometry in #hdrcol .cap (left-tracks mode + viewports)
        # ------------------------------------------------------------------
        g0 = cap_geometry(R)
        bs, bc, bh = g0['bSecs'], g0['bColl'], g0['bHcz']
        ok(bs is not None and bc is not None and bh is not None,
           'all three pinned cap buttons (#bSecs, #bColl, #bHcz) present', (bs, bc, bh))
        ok(abs(bs['w'] - 20) <= 1 and abs(bs['h'] - 14) <= 1 and abs(bs['t'] - 2) <= 1
           and abs((g0['cap']['w'] - bs['r']) - 4) <= 1,
           '#bSecs pinned at right:4px top:2px 20x14 next to song start',
           {'bSecs': bs, 'capW': g0['cap']['w']})
        ok(abs(g0['hdr']['r'] - (g0['arr']['l'] + g0['X0'])) <= 1.5
           and abs((g0['arr']['l'] + g0['X0']) - bs['absR'] - 4) <= 1.5,
           '#bSecs right edge sits 4 px left of the song start (X0)',
           {'bsAbsR': bs['absR'], 'songStartX': g0['arr']['l'] + g0['X0']})
        ok(bh['r'] < bc['l'] and bc['r'] < bs['l'] and bs['r'] < g0['cap']['w'],
           'left-tracks order is #bHcz -> #bColl -> #bSecs -> song start',
           {'bHcz': (bh['l'], bh['r']), 'bColl': (bc['l'], bc['r']), 'bSecs': (bs['l'], bs['r'])})
        ok(abs((g0['cap']['w'] - bc['r']) - 28) <= 1.5 and abs((g0['cap']['w'] - bh['r']) - 54) <= 1.5,
           '#bColl shifted to right:28px and #bHcz shifted to right:54px',
           {'collRight': round(g0['cap']['w'] - bc['r'], 2), 'hczRight': round(g0['cap']['w'] - bh['r'], 2)})
        ok(g0['clipped'] == [] and g0['overlaps'] == [],
           'no clipping or overlap in #hdrcol .cap at 1600x1000',
           {'clipped': g0['clipped'], 'overlaps': g0['overlaps']})

        for vw, vh in [(1280, 800), (1100, 700)]:
            pg.set_viewport_size({'width': vw, 'height': vh})
            R("V.y=0;dirty=true;drawArr()")
            pg.evaluate(WAIT_FRAME)
            gv = cap_geometry(R)
            ok(gv['clipped'] == [] and gv['overlaps'] == []
               and gv['bHcz']['r'] < gv['bColl']['l'] < gv['bColl']['r'] < gv['bSecs']['l'],
               f'#hdrcol .cap clean and ordered at {vw}x{vh}',
               {'clipped': gv['clipped'], 'overlaps': gv['overlaps']})
        pg.set_viewport_size({'width': 1600, 'height': 1000})
        R("V.y=0;dirty=true;drawArr()")
        pg.evaluate(WAIT_FRAME)

        # ------------------------------------------------------------------
        # 3. Faded idle state & proximity reveal (--lfp, R = 90 px)
        # ------------------------------------------------------------------
        g0 = cap_geometry(R)
        bs, bh = g0['bSecs'], g0['bHcz']

        move_and_settle(pg, 900, 600)
        f_far = read_fade(R)
        ok(f_far['bSecs']['lfpNum'] == 0 and abs(f_far['bSecs']['op'] - 0.20) <= 0.03,
           'far pointer: #bSecs --lfp is 0 and opacity fades to ~0.20', f_far['bSecs'])
        ok(f_far['bHcz']['lfpNum'] == 0 and abs(f_far['bHcz']['op'] - 0.30) <= 0.03,
           'far pointer: #bHcz --lfp is 0 and opacity fades to ~0.30', f_far['bHcz'])

        # 45 px directly below #bSecs -> d = 45, R = 90 -> --lfp = 0.50, op = 0.2 + 0.8*0.5 = 0.60
        move_and_settle(pg, bs['cx'], bs['absB'] + 45)
        f_45 = read_fade(R)
        ok(abs(f_45['bSecs']['lfpNum'] - 0.50) <= 0.04 and abs(f_45['bSecs']['op'] - 0.60) <= 0.05,
           'pointer 45 px from #bSecs: --lfp ~0.50, opacity ~0.60', f_45['bSecs'])

        # 18 px directly below #bSecs -> d = 18, R = 90 -> --lfp = 0.80, op = 0.2 + 0.8*0.8 = 0.84
        move_and_settle(pg, bs['cx'], bs['absB'] + 18)
        f_18 = read_fade(R)
        ok(abs(f_18['bSecs']['lfpNum'] - 0.80) <= 0.04 and abs(f_18['bSecs']['op'] - 0.84) <= 0.05,
           'pointer 18 px from #bSecs: --lfp ~0.80, opacity ~0.84', f_18['bSecs'])

        # Directly over #bSecs -> d = 0 -> --lfp = 1.00, op = 1.00
        move_and_settle(pg, bs['cx'], bs['cy'])
        f_on = read_fade(R)
        ok(abs(f_on['bSecs']['lfpNum'] - 1.0) <= 0.01 and f_on['bSecs']['op'] >= 0.98,
           'pointer over #bSecs: --lfp = 1.00, opacity = 1.00', f_on['bSecs'])
        ok(f_far['bSecs']['op'] < f_45['bSecs']['op'] < f_18['bSecs']['op'] < f_on['bSecs']['op'],
           '#bSecs opacity increases strictly monotonically as pointer approaches',
           [f_far['bSecs']['op'], f_45['bSecs']['op'], f_18['bSecs']['op'], f_on['bSecs']['op']])
        # Independent proximity on #bHcz when pointer is on #bSecs (~30 px right of #bHcz -> partial)
        ok(0.10 < f_on['bHcz']['lfpNum'] < 0.90,
           'pointer on #bSecs partially lights nearby #bHcz according to its own distance', f_on['bHcz'])

        # Pointer directly over #bHcz -> #bHcz = 1.00 while #bSecs is partial
        move_and_settle(pg, bh['cx'], bh['cy'])
        f_hcz = read_fade(R)
        ok(abs(f_hcz['bHcz']['lfpNum'] - 1.0) <= 0.01 and f_hcz['bHcz']['op'] >= 0.98
           and 0.10 < f_hcz['bSecs']['lfpNum'] < 0.90,
           'pointer on #bHcz lights #bHcz to 1.00 and #bSecs partially', f_hcz)

        # pointerleave on document resets --lfp to 0 for both buttons
        move_and_settle(pg, bs['cx'], bs['absB'] + 18)
        pg.evaluate("()=>document.dispatchEvent(new PointerEvent('pointerleave'))")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(260)
        f_lv = read_fade(R)
        ok(f_lv['bSecs']['lfpNum'] == 0 and f_lv['bHcz']['lfpNum'] == 0
           and abs(f_lv['bSecs']['op'] - 0.20) <= 0.03 and abs(f_lv['bHcz']['op'] - 0.30) <= 0.03,
           'document pointerleave resets --lfp to 0 on #bSecs and #bHcz', f_lv)

        # Keyboard :focus-visible (Shift+Tab from #bLgz -> #bSecs) while pointer is far away
        move_and_settle(pg, 900, 600)
        pg.evaluate("()=>document.getElementById('bLgz').focus()")
        pg.keyboard.press('Shift+Tab')
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(260)
        f_kb = read_fade(R)
        focused_id = pg.evaluate("()=>document.activeElement&&document.activeElement.id")
        ok(focused_id == 'bSecs' and f_kb['bSecs']['fv'] and f_kb['bSecs']['op'] >= 0.98,
           'keyboard :focus-visible raises #bSecs opacity to 1.00 even with far pointer',
           {'active': focused_id, 'bSecs': f_kb['bSecs']})
        pg.evaluate("()=>document.activeElement&&document.activeElement.blur()")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(260)

        # ------------------------------------------------------------------
        # 4. Click toggle on, stopPropagation, SECH/AY shift, .on floor & strip
        # ------------------------------------------------------------------
        R(r"""(() => {
          const cap = document.querySelector('#hdrcol .cap');
          window.__sstBub = { pd: 0, ck: 0 };
          window.__sstPd = () => { window.__sstBub.pd++; };
          window.__sstCk = () => { window.__sstBub.ck++; };
          cap.addEventListener('pointerdown', window.__sstPd);
          cap.addEventListener('click', window.__sstCk);
        })()""")
        ay_off, cap_top_off, hdrin_top_off = g0['AY'], g0['capTop'], g0['hdrinTop']

        pg.mouse.click(bs['cx'], bs['cy'])
        pg.evaluate(WAIT_FRAME)
        bub = J(R, r"""(() => {
          const cap = document.querySelector('#hdrcol .cap');
          cap.removeEventListener('pointerdown', window.__sstPd);
          cap.removeEventListener('click', window.__sstCk);
          const out = window.__sstBub;
          delete window.__sstBub; delete window.__sstPd; delete window.__sstCk;
          return out;
        })()""")
        ok(bub == {'pd': 0, 'ck': 0},
           '#bSecs stops propagation of pointerdown and click to #hdrcol .cap', bub)

        on_st = J(R, r"""(() => {
          const btn = document.getElementById('bSecs');
          const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
          return {
            uiLgfSec: UI.lgfSec,
            lgfSecOn: lgfSecOn(),
            SECH,
            onClass: btn.classList.contains('on'),
            ariaPressed: btn.getAttribute('aria-pressed'),
            title: btn.title,
            savedLgfSec: saved.lgfSec
          };
        })()""")
        ok(on_st['uiLgfSec'] == 1 and on_st['lgfSecOn'] is True and on_st['SECH'] == 19
           and on_st['onClass'] is True and on_st['ariaPressed'] == 'true'
           and on_st['title'] == 'Hide the section markers strip'
           and on_st['savedLgfSec'] == 1,
           'clicking #bSecs turns section strip on (SECH=19, .on, aria-pressed=true, title, saved)', on_st)

        g1 = cap_geometry(R)
        ok(g1['AY'] - ay_off == 19
           and abs((g1['capTop'] - cap_top_off) - 19) <= 1
           and abs((g1['hdrinTop'] - hdrin_top_off) - 19) <= 1
           and g1['capClip'] in ('', 'none'),
           'showing section strip shifts AY, #hdrcol .cap and #hdrin down by 19 px without clipping',
           {'dAY': g1['AY'] - ay_off, 'dCapTop': g1['capTop'] - cap_top_off,
            'dHdrinTop': g1['hdrinTop'] - hdrin_top_off, 'clip': g1['capClip']})

        # Active .on opacity floor: max(.55, .2 + .8 * --lfp)
        bs1 = g1['bSecs']
        move_and_settle(pg, 900, 600)
        f_on_far = read_fade(R)
        ok(f_on_far['bSecs']['lfpNum'] == 0 and abs(f_on_far['bSecs']['op'] - 0.55) <= 0.03,
           'active #bSecs.on with far pointer stays at 0.55 floor (not 0.20)', f_on_far['bSecs'])

        # 60 px away -> --lfp ~0.33 -> .2 + .8*.33 = .464 < .55 -> still floored at 0.55
        move_and_settle(pg, bs1['cx'], bs1['absB'] + 60)
        f_on_60 = read_fade(R)
        ok(abs(f_on_60['bSecs']['lfpNum'] - 0.33) <= 0.04 and abs(f_on_60['bSecs']['op'] - 0.55) <= 0.03,
           'active #bSecs.on at 60 px (--lfp ~0.33) stays at 0.55 floor', f_on_60['bSecs'])

        # 18 px away -> --lfp ~0.80 -> .2 + .8*.80 = .84 > .55
        move_and_settle(pg, bs1['cx'], bs1['absB'] + 18)
        f_on_18 = read_fade(R)
        ok(abs(f_on_18['bSecs']['lfpNum'] - 0.80) <= 0.04 and abs(f_on_18['bSecs']['op'] - 0.84) <= 0.05,
           'active #bSecs.on at 18 px rises above floor to ~0.84', f_on_18['bSecs'])

        move_and_settle(pg, bs1['cx'], bs1['cy'])
        f_on_hov = read_fade(R)
        ok(f_on_hov['bSecs']['op'] >= 0.98,
           'active #bSecs.on hovered reaches 1.00', f_on_hov['bSecs'])

        # Strip interaction when open: hover cursor, right-click secMenu, drag-to-create section
        strip_y = g1['arr']['t'] + g1['TY'] + g1['RUL'] + g1['SECH'] / 2
        strip_x1 = g1['arr']['l'] + g1['X0'] + 40
        strip_x2 = g1['arr']['l'] + g1['X0'] + 240
        pg.mouse.move(strip_x1 + 20, strip_y)
        pg.evaluate(WAIT_FRAME)
        strip_cur = pg.evaluate("()=>document.getElementById('arr').style.cursor")
        ok(strip_cur == 'copy', 'hovering empty open section strip sets copy cursor', strip_cur)

        pg.mouse.click(strip_x1 + 20, strip_y, button='right')
        pg.evaluate(WAIT_FRAME)
        menu_items = pg.evaluate(
            "()=>[...document.querySelectorAll('#ctxm button')].map(b=>b.textContent.trim())"
        )
        ok(any('Add 8-bar section here' in t for t in menu_items),
           'right-clicking open section strip opens secMenu (Add 8-bar section here)', menu_items[:5])
        R("closeMenu()")
        pg.evaluate(WAIT_FRAME)

        sec_before = J(R, "(S.sections||[]).length")
        pg.mouse.move(strip_x1, strip_y)
        pg.mouse.down()
        pg.mouse.move((strip_x1 + strip_x2) / 2, strip_y, steps=4)
        pg.mouse.move(strip_x2, strip_y, steps=4)
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(120)
        # Dismiss the 'Name this section' prompt opened by renameSection(ad.sc, true)
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        sec_after = J(R, "({n:(S.sections||[]).length, last:(S.sections||[]).slice(-1)[0]||null})")
        ok(sec_after['n'] == sec_before + 1 and sec_after['last'] is not None and sec_after['last']['len'] >= 1,
           'dragging in open section strip creates a new section marker', sec_after)
        R("undo();dirty=true;drawArr()")
        pg.evaluate(WAIT_FRAME)
        ok(J(R, "(S.sections||[]).length") == sec_before,
           'undo removes the dragged section marker cleanly')

        # ------------------------------------------------------------------
        # 5. Reload persistence (UI.lgfSec = 1 survives reload)
        # ------------------------------------------------------------------
        pg.reload()
        wait_ready(pg)
        R("if(typeof WS==='object'&&WS.on)wsClose();stop();V.x=0;V.y=0;dirty=true;drawArr()")
        pg.evaluate(WAIT_FRAME)
        rel_st = J(R, r"""(() => {
          const btn = document.getElementById('bSecs');
          return {
            uiLgfSec: UI.lgfSec,
            lgfSecOn: lgfSecOn(),
            SECH,
            onClass: btn.classList.contains('on'),
            ariaPressed: btn.getAttribute('aria-pressed'),
            title: btn.title
          };
        })()""")
        ok(rel_st['uiLgfSec'] == 1 and rel_st['lgfSecOn'] is True and rel_st['SECH'] == 19
           and rel_st['onClass'] is True and rel_st['ariaPressed'] == 'true'
           and rel_st['title'] == 'Hide the section markers strip',
           'reload preserves UI.lgfSec=1, SECH=19 and active #bSecs.on state', rel_st)

        # ------------------------------------------------------------------
        # 6. Click toggle back off & hidden strip ignores right-click
        # ------------------------------------------------------------------
        g_rel = cap_geometry(R)
        pg.mouse.click(g_rel['bSecs']['cx'], g_rel['bSecs']['cy'])
        pg.evaluate(WAIT_FRAME)
        off_st = J(R, r"""(() => {
          const btn = document.getElementById('bSecs');
          const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
          return {
            uiLgfSec: UI.lgfSec === undefined ? null : UI.lgfSec,
            lgfSecOn: lgfSecOn(),
            SECH,
            onClass: btn.classList.contains('on'),
            ariaPressed: btn.getAttribute('aria-pressed'),
            title: btn.title,
            savedLgfSec: saved.lgfSec === undefined ? null : saved.lgfSec
          };
        })()""")
        g_off = cap_geometry(R)
        ok(off_st['uiLgfSec'] is None and off_st['lgfSecOn'] is False and off_st['SECH'] == 0
           and not off_st['onClass'] and off_st['ariaPressed'] == 'false'
           and off_st['title'] == 'Mark sections: show the strip where you drag out intro, verse, drop, chorus…'
           and off_st['savedLgfSec'] is None,
           'clicking #bSecs again hides section strip and clears saved UI.lgfSec', off_st)
        ok(g_off['AY'] == g_rel['AY'] - 19,
           'hiding section strip restores AY (-19 px)', {'before': g_rel['AY'], 'after': g_off['AY']})

        move_and_settle(pg, 900, 600)
        f_off = read_fade(R)
        ok(abs(f_off['bSecs']['op'] - 0.20) <= 0.03,
           'toggled-off #bSecs returns to ~0.20 idle opacity', f_off['bSecs'])

        # Right-clicking right below the ruler when SECH === 0 must not open secMenu
        pg.mouse.click(g_off['arr']['l'] + g_off['X0'] + 80, g_off['arr']['t'] + g_off['TY'] + g_off['RUL'] + 4, button='right')
        pg.evaluate(WAIT_FRAME)
        hid_menu = pg.evaluate(
            "()=>[...document.querySelectorAll('#ctxm button')].map(b=>b.textContent.trim())"
        )
        ok(not any('Add 8-bar section here' in t for t in hid_menu),
           'when SECH === 0, right-clicking below ruler does not open secMenu', hid_menu[:5])
        R("closeMenu()")
        pg.evaluate(WAIT_FRAME)

        # ------------------------------------------------------------------
        # 7. Right-side track headers (body.tr-right) mirroring & proximity
        # ------------------------------------------------------------------
        R("UI.tracksRight=true;applyLayout();V.y=0;dirty=true;drawArr()")
        pg.evaluate(WAIT_FRAME)
        gr = cap_geometry(R)
        bsr, bcr, bhr = gr['bSecs'], gr['bColl'], gr['bHcz']
        ok(gr['trRight'] is True, 'body.tr-right active when UI.tracksRight = true')
        ok(abs(bsr['l'] - 4) <= 1.5 and abs(bcr['l'] - 28) <= 1.5 and abs(bhr['l'] - 54) <= 1.5,
           'body.tr-right mirrors buttons to left:4px (#bSecs), left:28px (#bColl), left:54px (#bHcz)',
           {'bSecsL': bsr['l'], 'bCollL': bcr['l'], 'bHczL': bhr['l']})
        ok(bsr['r'] < bcr['l'] and bcr['r'] < bhr['l'],
           'body.tr-right left-to-right order is #bSecs -> #bColl -> #bHcz',
           {'bSecs': (bsr['l'], bsr['r']), 'bColl': (bcr['l'], bcr['r']), 'bHcz': (bhr['l'], bhr['r'])})
        ok(abs(bsr['x'] - (gr['arr']['l'] + gr['X0'] + gr['arrW']) - 4) <= 1.5,
           'body.tr-right #bSecs sits 4 px right of the arrangement edge',
           {'bSecsX': bsr['x'], 'arrRight': gr['arr']['l'] + gr['X0'] + gr['arrW']})
        ok(gr['clipped'] == [] and gr['overlaps'] == [],
           'no clipping or overlap in #hdrcol .cap under body.tr-right',
           {'clipped': gr['clipped'], 'overlaps': gr['overlaps']})

        # Proximity reveal still works in body.tr-right
        move_and_settle(pg, 400, 600)
        fr_far = read_fade(R)
        move_and_settle(pg, bsr['cx'], bsr['absB'] + 45)
        fr_45 = read_fade(R)
        move_and_settle(pg, bsr['cx'], bsr['cy'])
        fr_on = read_fade(R)
        ok(fr_far['bSecs']['lfpNum'] == 0
           and abs(fr_45['bSecs']['lfpNum'] - 0.50) <= 0.04
           and abs(fr_on['bSecs']['lfpNum'] - 1.0) <= 0.01
           and fr_on['bSecs']['op'] >= 0.98,
           'proximity reveal works accurately in body.tr-right mode',
           {'far': fr_far['bSecs'], 'd45': fr_45['bSecs'], 'on': fr_on['bSecs']})

        # ------------------------------------------------------------------
        # 8. Restore clean state & verify zero console/page errors
        # ------------------------------------------------------------------
        R("UI.tracksRight=false;applyLayout();lgfSecSet(false);saveUI();dirty=true;drawArr()")
        pg.evaluate(WAIT_FRAME)
        ok(len(logs) == 0, 'zero console/page errors', logs[:5])
        b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + (f", {len(FAIL)} failed: {FAIL}" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
