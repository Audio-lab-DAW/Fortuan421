#!/usr/bin/env python3
# for: task GEM-61
# target: task LVA (14 Dec 2026, v1.432-v1.436: LIVE next to Mixer, quiet assistant button, Fortuan mark far throw, Axolotl chat icon, solid background & water-line -> peek transition)
"""Task LVA (LIVE button placement/look, quiet Assistant button, long-throw mark lamp & Axolotl chat look):
   - Presence, stylesheets, assets & persona (LVA 1-5):
     * lvaOrd, lvaBtn, lvaDress, LVA_ICON, LVA_AX, trFit, aiOpen, aiRender, AISYS, LSP_HOOKS exist.
     * #lvaCss and #lvaAxCss are attached once in document.head.
     * LVA_ICON is valid SVG markup with the 6 gill strokes (2 paths), ellipse head, and 2 eye circles.
     * LVA_AX is a valid base64 WebP data URI that decodes in Image() with naturalWidth/Height > 0.
     * AISYS() speaks as the friendly axolotl mascot ("friendly axolotl", "release 1 is named Axolotl").
   - LIVE button (#lvmB) order, dynamic reordering & LVA 2 quiet/red-lamp look:
     * #lvmB sits in #tr with data-tm="mix" and style.order === String((+m.style.order || 0) - 1)
       where m is #tr>.mgrp:not(#p1pG).
     * Visual order in #tr: #bLogo -> #bAI (LIVE is NOT between them), then ... -> #spogrp (#bSpo) ->
       #p1pG (when visible, same order as #lvmB, earlier in DOM) -> #lvmB -> #tr>.mgrp:not(#p1pG) (#mBtn).
     * Reordering 'mix' in UI.trOrder + trApply() moves #lvmB along with Mixer (order = m.order - 1)
       and keeps #lvmB immediately left of #tr>.mgrp:not(#p1pG); restoring UI.trOrder restores placement.
     * lvaOrd() is idempotent (no LSP_HOOKS.touch() when order unchanged; calls LSP_HOOKS.touch() when
       order changes).
     * #lvmB rest look: 30 px tall, 9 px radius, opacity 1, 9 px uppercase-tracked text, quiet grey
       #6f7482, faint linear-gradient background, rgba(0,0,0,.3) border.
     * #lvmB real mouse hover: brighter grey #b9bdc8 and brighter gradient wash.
     * #lvmB active (.on via click / Live mode on): #ff6a5c text, rgba(255,80,66,.5) border, red wash,
       and --lspLamp = rgb(255, 72, 58); light engine bakes red lamp light (--lspC:rgb(255,72,58);)
       into #tr>.lspL at Gentle/Strong Live tiers; clicking again turns Live mode off and removes .on.
   - Quiet Assistant button (#bAI) & Fortuan mark long-throw lamp (data-lsp-far="3"):
     * #bAI carries dataset.lva="1", axolotl svg.ti (17x17 px), and an Axolotl title; lvaBtn() on a
       fresh button writes LVA_ICON and LVA's base Axolotl title and is idempotent on repeat calls.
     * #bAI rest look: quiet grey #7c8190, rgba(0,0,0,.3) border, faint wash (not lilac box).
     * #bAI real mouse hover: brighter grey #c6cad6 and brighter wash.
     * #bAI open (.on via clicking #bAI / aiOpen(true)): soft lilac #c9cfff text, rgba(150,160,255,.32)
       border, lilac wash, and --lspLamp = rgb(150, 160, 255); light engine bakes lilac lamp light
       (--lspC:rgb(150,160,255);) into #tr>.lspL.
     * #bLogo carries data-lsp-far="3"; hovering #bLogo activates #bLogo.lspOn with data-lsp-bulb="7"
       and produces an .lspH highlight in #tr>.lspL whose ellipse throw radius is ~81.3 px (vs ~29.4 px
       at data-lsp-far="1") and reaches #bAI's bounding rect; values > 4 clamp at 4 (~95.5 px, identical
       to data-lsp-far="4").
   - Axolotl chat panel (#aip) dressing, solid scrim & water-line -> peek transition (LVA 3-5):
     * Opening #aip calls lvaDress() (idempotent, dataset.lva="1"): prepends <i class="aiax"
       aria-hidden="true">, replaces .aih svg with class="aiaxm" (#c9cfff, flex-shrink 0) + LVA_ICON,
       sets .aih b to "Axolotl", and sets textarea aria-label starting with "Message axolotl".
     * Solid panel & scrim (LVA 4): #aip background is solid #101116 with overflow:hidden; .aiax is
       position:absolute, left:0, bottom:86px, 380x559px, pointer-events:none, z-index:0, WebP background,
       3.2s transform transition; .aih/.aim/.aif sit above at position:relative, z-index:1; assistant
       bubble .aib.a has solid #1c1f28 background and rgba(255,255,255,.05) border.
     * LVA base welcome & placeholder (with AXC.on temporarily false): fresh lvaDress() sets placeholder
       "Ask axolotl for a change…  (Enter to send)" and aria-label "Message axolotl"; empty aiRender()
       stamps .aiw with dataset.lva="1", "Hi, I’m axolotl." and "Tell me what the song needs...".
     * Water-line -> peek state (LVA 5): empty chat omits #aip.lvaGo (.aiax transform === "none");
       adding a message toggles #aip.lvaGo (.aiax target transform === translateY(250px) scale(1.05),
       matrix(1.05, 0, 0, 1.05, 0, 250)); clicking Clear ([data-aiclr]) empties AI.msgs, removes .lvaGo,
       and returns .aiax to transform === "none".
     * Lightest performance stop (body.fxmin via pmSetStop(0)): disables the .aiax CSS transition
       (transitionProperty === "none" / 0s); restoring pmSetStop(2) restores 3.2s transform transition.
     * Idle stability: #aip open with no messages runs no per-frame DOM mutations on .aiax / #lvmB / #bAI.
   - Clean teardown & zero console or page errors.
   python3 tools/ui-tests/taskLVA.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function lvaOrd(' not in SRC or 'function lvaDress(' not in SRC or 'const LVA_ICON=' not in SRC:
    print('task LVA (LIVE button placement & Axolotl chat look) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = (
    "if(!sessionStorage.getItem('lvai')){"
    "sessionStorage.setItem('lvai','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1,wsShow:false,p1pAuto:false}))"
    "}"
)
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
    pg.wait_for_function(
        "()=>{try{return AudioLab.run('typeof lvaOrd===\"function\"&&typeof lvaDress===\"function\"&&!!document.getElementById(\"lvmB\")&&!!document.getElementById(\"bAI\")')}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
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
        ):
            logs.append(m.type + ': ' + m.text[:240])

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
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
    wait_ready(pg)
    R = lambda expr: pg.evaluate("s=>AudioLab.run(s)", expr)
    return b, ctx, pg, R, logs


def wait_lsp(pg, R):
    R("try{window.LSP_HOOKS&&LSP_HOOKS.refresh()}catch(e){}0")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(100)


def parse_matrix_2d(t):
    """Return (a, b, c, d, tx, ty) from CSS matrix(...) or None."""
    if not isinstance(t, str) or not t.startswith('matrix(') or not t.endswith(')'):
        return None
    parts = [p.strip() for p in t[7:-1].split(',')]
    if len(parts) != 6:
        return None
    return tuple(float(p) for p in parts)


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        try:
            # Ensure clean Full/Normal performance stop and Live mode off so LSP runs normally
            R("""(() => {
              if (typeof pmSetStop === 'function') pmSetStop(2);
              if (typeof lvmSetMode === 'function') lvmSetMode('off');
              if (typeof aiOpen === 'function') aiOpen(false);
              if (typeof trApply === 'function') trApply();
              return 0;
            })()""")
            wait_lsp(pg, R)

            # =================================================================
            # 1. Presence, stylesheets, assets & Axolotl persona (LVA 1-5)
            # =================================================================
            pres = J(R, r"""(() => {
              const s1 = document.querySelectorAll('style#lvaCss');
              const s2 = document.querySelectorAll('style#lvaAxCss');
              const tmp = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
              tmp.innerHTML = LVA_ICON;
              const paths = [...tmp.querySelectorAll('path')];
              const gills = paths[0] ? (paths[0].getAttribute('d') || '').match(/M/g) || [] : [];
              const sys = typeof AISYS === 'function' ? String(AISYS()) : '';
              return {
                lvaOrd: typeof lvaOrd === 'function',
                lvaBtn: typeof lvaBtn === 'function',
                lvaDress: typeof lvaDress === 'function',
                lvaIcon: typeof LVA_ICON === 'string' && LVA_ICON.length > 50,
                lvaAx: typeof LVA_AX === 'string' && LVA_AX.startsWith('data:image/webp;base64,') && LVA_AX.length > 1000,
                lvaCssCount: s1.length,
                lvaAxCssCount: s2.length,
                iconPaths: paths.length,
                iconGills: gills.length,
                iconEllipses: tmp.querySelectorAll('ellipse').length,
                iconCircles: tmp.querySelectorAll('circle').length,
                sysFriendly: sys.includes('friendly axolotl'),
                sysRelease: sys.includes('release 1 is named Axolotl'),
                lspHooks: !!(window.LSP_HOOKS && typeof LSP_HOOKS.refresh === 'function' && typeof LSP_HOOKS.touch === 'function'),
              };
            })()""")
            ok(pres['lvaOrd'] and pres['lvaBtn'] and pres['lvaDress']
               and pres['lvaIcon'] and pres['lvaAx']
               and pres['lvaCssCount'] == 1 and pres['lvaAxCssCount'] == 1
               and pres['lspHooks'],
               'LVA functions, assets, single #lvaCss/#lvaAxCss stylesheets, and LSP_HOOKS present',
               pres)
            ok(pres['iconPaths'] == 2 and pres['iconGills'] == 6
               and pres['iconEllipses'] == 1 and pres['iconCircles'] == 2,
               'LVA_ICON SVG parses to 6 gill strokes, 1 head ellipse, 2 eye circles, and smile path',
               pres)
            ok(pres['sysFriendly'] and pres['sysRelease'],
               'AISYS() system prompt carries the Axolotl mascot persona (LVA 3)',
               pres)

            # Decode LVA_AX WebP in a real browser Image()
            img_info = pg.evaluate("""() => new Promise(res => {
              const src = AudioLab.run('LVA_AX');
              const img = new Image();
              img.onload = () => res({ ok: true, w: img.naturalWidth, h: img.naturalHeight });
              img.onerror = () => res({ ok: false, w: 0, h: 0 });
              img.src = src;
            })""")
            ok(img_info['ok'] and img_info['w'] > 100 and img_info['h'] > 100,
               'LVA_AX base64 WebP decodes cleanly in browser Image()',
               img_info)

            # =================================================================
            # 2. LIVE button (#lvmB) order, dynamic reordering & idempotency
            # =================================================================
            ord0 = J(R, r"""(() => {
              const tr = document.getElementById('tr');
              const logo = document.getElementById('bLogo');
              const ai = document.getElementById('bAI');
              const spo = document.getElementById('spogrp');
              const lv = document.getElementById('lvmB');
              const mix = document.querySelector('#tr>.mgrp:not(#p1pG)');
              const r = el => el ? el.getBoundingClientRect() : null;
              const rl = r(logo), ra = r(ai), rs = r(spo), rv = r(lv), rm = r(mix);
              return {
                inTr: !!(tr && lv && lv.parentElement === tr),
                dataTm: lv ? lv.dataset.tm : null,
                lvOrder: lv ? lv.style.order : null,
                mixOrder: mix ? mix.style.order : null,
                orderMatch: !!(lv && mix && lv.style.order === String((+mix.style.order || 0) - 1)),
                logoLeftOfAi: !!(rl && ra && rl.right <= ra.left + 1),
                noLiveBetweenLogoAndAi: !!(rl && ra && rv && !(rv.left >= rl.left && rv.right <= ra.right)),
                spoLeftOfLive: !!(rs && rv && rs.right <= rv.left + 1),
                liveLeftOfMix: !!(rv && rm && rv.right <= rm.left + 1),
                gapLogoAi: rl && ra ? +(ra.left - rl.right).toFixed(1) : null,
                gapLiveMix: rv && rm ? +(rm.left - rv.right).toFixed(1) : null,
              };
            })()""")
            ok(ord0['inTr'] and ord0['dataTm'] == 'mix' and ord0['orderMatch'],
               '#lvmB is in #tr with data-tm="mix" and order = mix.order - 1',
               ord0)
            ok(ord0['logoLeftOfAi'] and ord0['noLiveBetweenLogoAndAi']
               and ord0['spoLeftOfLive'] and ord0['liveLeftOfMix']
               and ord0['gapLogoAi'] is not None and ord0['gapLogoAi'] < 30
               and ord0['gapLiveMix'] is not None and ord0['gapLiveMix'] < 30,
               'visual order in #tr: #bLogo beside #bAI (not blocked by LIVE), and #spogrp -> #lvmB -> Mixer',
               ord0)

            # With Push group (#p1pG) visible, #p1pG sits before #lvmB (same order, DOM tie-break) and #lvmB before Mixer
            p1p_ord = J(R, r"""(() => {
              const g = document.getElementById('p1pG');
              const lv = document.getElementById('lvmB');
              const mix = document.querySelector('#tr>.mgrp:not(#p1pG)');
              if (!g || !lv || !mix) return { hasP1p: !!g };
              const wasHidden = g.hidden;
              g.hidden = false;
              trFit();
              const rg = g.getBoundingClientRect(), rv = lv.getBoundingClientRect(), rm = mix.getBoundingClientRect();
              const res = {
                hasP1p: true,
                p1pOrder: g.style.order,
                lvOrder: lv.style.order,
                mixOrder: mix.style.order,
                p1pBeforeLiveDom: !!(g.compareDocumentPosition(lv) & Node.DOCUMENT_POSITION_FOLLOWING),
                p1pLeftOfLive: rg.width > 0 && rg.right <= rv.left + 1,
                liveLeftOfMix: rv.right <= rm.left + 1,
              };
              g.hidden = wasHidden;
              trFit();
              return res;
            })()""")
            if p1p_ord['hasP1p']:
                ok(p1p_ord['p1pOrder'] == p1p_ord['lvOrder']
                   and p1p_ord['p1pBeforeLiveDom']
                   and p1p_ord['p1pLeftOfLive'] and p1p_ord['liveLeftOfMix'],
                   'when #p1pG is visible it ties #lvmB order and sits left of #lvmB, which stays left of Mixer',
                   p1p_ord)
            else:
                ok(True, '#p1pG absent in this boot; skipped Push tie-break check')

            # Dynamic transport bar reorder + lvaOrd idempotency / LSP_HOOKS.touch() spy
            reord = J(R, r"""(() => {
              const prevOrder = UI.trOrder ? UI.trOrder.slice() : null;
              const lv = document.getElementById('lvmB');
              const mix = document.querySelector('#tr>.mgrp:not(#p1pG)');
              // Idempotency: calling lvaOrd when order already matches does NOT call LSP_HOOKS.touch
              let touches = 0;
              const origTouch = LSP_HOOKS.touch;
              LSP_HOOKS.touch = function() { touches++; return origTouch.apply(this, arguments); };
              try {
                lvaOrd();
                const sameTouches = touches;
                // Move 'mix' near the front (after 'brand')
                const base = trOrder().filter(id => id !== 'mix');
                base.splice(1, 0, 'mix');
                UI.trOrder = base;
                trApply();
                const movedOrder = lv.style.order;
                const movedMixOrder = mix.style.order;
                const movedTouches = touches;
                const rv = lv.getBoundingClientRect(), rm = mix.getBoundingClientRect();
                const movedLeft = rv.right <= rm.left + 1;
                // Restore original order
                if (prevOrder) UI.trOrder = prevOrder; else delete UI.trOrder;
                trApply();
                const restoredOrder = lv.style.order;
                const restoredMixOrder = mix.style.order;
                return {
                  sameTouches,
                  movedTouches,
                  movedOrder,
                  movedMixOrder,
                  movedMatch: movedOrder === String((+movedMixOrder || 0) - 1),
                  movedLeft,
                  restoredMatch: restoredOrder === String((+restoredMixOrder || 0) - 1),
                };
              } finally {
                LSP_HOOKS.touch = origTouch;
              }
            })()""")
            ok(reord['sameTouches'] == 0 and reord['movedTouches'] >= 1
               and reord['movedMatch'] and reord['movedLeft'] and reord['restoredMatch'],
               'lvaOrd() follows Mixer on trApply() reorder, skips touch() when unchanged, and touches on change',
               reord)

            # =================================================================
            # 3. LIVE button (#lvmB) quiet rest, hover & active red-lamp look (LVA 2)
            # =================================================================
            # Move pointer away to neutral spot first
            pg.mouse.move(800, 500)
            pg.evaluate(WAIT_FRAME)

            lv_rest = J(R, r"""(() => {
              const b = document.getElementById('lvmB');
              const s = getComputedStyle(b);
              const r = b.getBoundingClientRect();
              return {
                on: b.classList.contains('on'),
                pressed: b.getAttribute('aria-pressed'),
                height: s.height,
                radius: s.borderTopLeftRadius,
                opacity: s.opacity,
                fontSize: s.fontSize,
                color: s.color,
                borderColor: s.borderTopColor,
                bgImg: s.backgroundImage,
                lamp: s.getPropertyValue('--lspLamp').trim(),
                cx: r.left + r.width / 2,
                cy: r.top + r.height / 2,
              };
            })()""")
            ok((not lv_rest['on']) and lv_rest['pressed'] == 'false'
               and lv_rest['height'] == '30px' and lv_rest['radius'] == '9px'
               and lv_rest['opacity'] == '1' and lv_rest['fontSize'] == '9px'
               and lv_rest['color'] == 'rgb(111, 116, 130)'
               and lv_rest['borderColor'] == 'rgba(0, 0, 0, 0.3)'
               and 'linear-gradient' in lv_rest['bgImg']
               and lv_rest['lamp'] == '',
               '#lvmB rest look matches LVA 2 quiet transport key (30px, 9px radius, #6f7482, faint wash)',
               lv_rest)

            # Real mouse hover on #lvmB
            pg.mouse.move(lv_rest['cx'], lv_rest['cy'])
            pg.evaluate(WAIT_FRAME)
            lv_hov = J(R, r"""(() => {
              const s = getComputedStyle(document.getElementById('lvmB'));
              return { color: s.color, bgImg: s.backgroundImage, borderColor: s.borderTopColor };
            })()""")
            ok(lv_hov['color'] == 'rgb(185, 189, 200)' and 'linear-gradient' in lv_hov['bgImg']
               and lv_hov['bgImg'] != lv_rest['bgImg'],
               '#lvmB real mouse hover brightens text to #b9bdc8 and lifts gradient wash',
               lv_hov)

            # Click #lvmB to turn Live mode ON (at Gentle tier lv=10 so LSP remains enabled and bakes red light)
            R("if(typeof lvmSetLevel==='function')lvmSetLevel(10);0")
            pg.mouse.click(lv_rest['cx'], lv_rest['cy'])
            pg.mouse.move(800, 500)
            wait_lsp(pg, R)

            lv_on = J(R, r"""(() => {
              const b = document.getElementById('lvmB');
              const s = getComputedStyle(b);
              const lay = document.querySelector('#tr > .lspL');
              const redEls = lay ? [...lay.querySelectorAll('.lspP,.lspH,.lspG')].filter(
                e => (e.getAttribute('style') || '').includes('--lspC:rgb(255,72,58);')
              ) : [];
              return {
                on: b.classList.contains('on'),
                pressed: b.getAttribute('aria-pressed'),
                color: s.color,
                borderColor: s.borderTopColor,
                bgImg: s.backgroundImage,
                lamp: s.getPropertyValue('--lspLamp').trim(),
                fxmin: document.body.classList.contains('fxmin'),
                hasLay: !!lay,
                redLspCount: redEls.length,
              };
            })()""")
            ok(lv_on['on'] and lv_on['pressed'] == 'true'
               and lv_on['color'] == 'rgb(255, 106, 92)'
               and lv_on['borderColor'] == 'rgba(255, 80, 66, 0.5)'
               and 'linear-gradient' in lv_on['bgImg']
               and lv_on['lamp'] == 'rgb(255, 72, 58)',
               '#lvmB.on takes red lamp styling (#ff6a5c text, red wash, --lspLamp: rgb(255, 72, 58))',
               lv_on)
            ok((not lv_on['fxmin']) and lv_on['hasLay'] and lv_on['redLspCount'] >= 1,
               'light engine bakes #lvmB.on red lamp (--lspC:rgb(255,72,58)) into #tr > .lspL',
               lv_on)

            # Click #lvmB again to turn Live mode OFF and restore default level 50
            pg.mouse.click(lv_rest['cx'], lv_rest['cy'])
            pg.mouse.move(800, 500)
            R("if(typeof lvmSetLevel==='function')lvmSetLevel(50);0")
            wait_lsp(pg, R)

            lv_off = J(R, r"""(() => {
              const b = document.getElementById('lvmB');
              const lay = document.querySelector('#tr > .lspL');
              const redEls = lay ? [...lay.querySelectorAll('.lspP,.lspH,.lspG')].filter(
                e => (e.getAttribute('style') || '').includes('--lspC:rgb(255,72,58);')
              ) : [];
              return {
                on: b.classList.contains('on'),
                color: getComputedStyle(b).color,
                redLspCount: redEls.length,
              };
            })()""")
            ok((not lv_off['on']) and lv_off['color'] == 'rgb(111, 116, 130)' and lv_off['redLspCount'] == 0,
               'clicking #lvmB again turns Live off, restores quiet grey, and clears red lamp from #tr > .lspL',
               lv_off)

            # =================================================================
            # 4. Quiet Assistant button (#bAI) rest, hover, open (.on) & lvaBtn()
            # =================================================================
            ai_rest = J(R, r"""(() => {
              const b = document.getElementById('bAI');
              const svg = b.querySelector('svg.ti');
              const s = getComputedStyle(b);
              const sv = getComputedStyle(svg);
              const r = b.getBoundingClientRect();
              return {
                lva: b.dataset.lva,
                title: b.title,
                on: b.classList.contains('on'),
                ellipses: svg ? svg.querySelectorAll('ellipse').length : 0,
                circles: svg ? svg.querySelectorAll('circle').length : 0,
                paths: svg ? svg.querySelectorAll('path').length : 0,
                tiW: sv.width,
                tiH: sv.height,
                color: s.color,
                borderColor: s.borderTopColor,
                bgImg: s.backgroundImage,
                lamp: s.getPropertyValue('--lspLamp').trim(),
                cx: r.left + r.width / 2,
                cy: r.top + r.height / 2,
              };
            })()""")
            ok(ai_rest['lva'] == '1' and ai_rest['title'].startswith('Axolotl,')
               and ai_rest['ellipses'] == 1 and ai_rest['circles'] == 2 and ai_rest['paths'] == 2
               and ai_rest['tiW'] == '17px' and ai_rest['tiH'] == '17px',
               '#bAI carries LVA axolotl icon (17x17 px), dataset.lva="1", and Axolotl tooltip',
               ai_rest)
            ok((not ai_rest['on']) and ai_rest['color'] == 'rgb(124, 129, 144)'
               and ai_rest['borderColor'] == 'rgba(0, 0, 0, 0.3)'
               and 'linear-gradient' in ai_rest['bgImg']
               and ai_rest['lamp'] == '',
               '#bAI rest look is quiet (#7c8190 grey icon, dark border, faint wash, not a lamp)',
               ai_rest)

            # Real mouse hover on #bAI
            pg.mouse.move(ai_rest['cx'], ai_rest['cy'])
            pg.evaluate(WAIT_FRAME)
            ai_hov = J(R, r"""(() => {
              const s = getComputedStyle(document.getElementById('bAI'));
              return { color: s.color, bgImg: s.backgroundImage };
            })()""")
            ok(ai_hov['color'] == 'rgb(198, 202, 214)' and 'linear-gradient' in ai_hov['bgImg']
               and ai_hov['bgImg'] != ai_rest['bgImg'],
               '#bAI real mouse hover brightens icon to #c6cad6 and lifts wash',
               ai_hov)

            # Verify lvaBtn() standalone behaviour & idempotency (temporarily reset dataset.lva on #bAI, then restore AXC title)
            btn_idemp = J(R, r"""(() => {
              const b = document.getElementById('bAI');
              const prevTitle = b.title;
              delete b.dataset.lva;
              const v = b.querySelector('svg.ti');
              v.innerHTML = '<rect width="1" height="1"/>';
              lvaBtn();
              const afterFirst = {
                lva: b.dataset.lva,
                title: b.title,
                ellipses: v.querySelectorAll('ellipse').length,
              };
              b.title = 'sentinel';
              lvaBtn();
              const keptSentinel = b.title === 'sentinel';
              b.title = prevTitle;
              return { afterFirst, keptSentinel };
            })()""")
            ok(btn_idemp['afterFirst']['lva'] == '1'
               and btn_idemp['afterFirst']['ellipses'] == 1
               and btn_idemp['afterFirst']['title'].startswith('Axolotl, your assistant. Ask for changes in plain words:')
               and btn_idemp['keptSentinel'],
               'lvaBtn() writes LVA_ICON and base Axolotl title once and is idempotent when dataset.lva is set',
               btn_idemp)

            # Click #bAI to open chat -> #bAI.on becomes soft lilac lamp in LSP
            pg.mouse.click(ai_rest['cx'], ai_rest['cy'])
            pg.mouse.move(800, 500)
            wait_lsp(pg, R)

            ai_on = J(R, r"""(() => {
              const b = document.getElementById('bAI');
              const s = getComputedStyle(b);
              const lay = document.querySelector('#tr > .lspL');
              const lilacEls = lay ? [...lay.querySelectorAll('.lspP,.lspH,.lspG')].filter(
                e => (e.getAttribute('style') || '').includes('--lspC:rgb(150,160,255);')
              ) : [];
              return {
                on: b.classList.contains('on'),
                color: s.color,
                borderColor: s.borderTopColor,
                bgImg: s.backgroundImage,
                lamp: s.getPropertyValue('--lspLamp').trim(),
                lilacLspCount: lilacEls.length,
              };
            })()""")
            ok(ai_on['on'] and ai_on['color'] == 'rgb(201, 207, 255)'
               and ai_on['borderColor'] == 'rgba(150, 160, 255, 0.32)'
               and 'linear-gradient' in ai_on['bgImg']
               and ai_on['lamp'] == 'rgb(150, 160, 255)'
               and ai_on['lilacLspCount'] >= 1,
               '#bAI.on takes soft lilac styling (#c9cfff, --lspLamp: rgb(150, 160, 255)) and lights #tr > .lspL',
               ai_on)

            # Close #aip before testing #bLogo long-throw lamp so #bAI is an unlit receiver next to #bLogo
            R("aiOpen(false); 0")
            wait_lsp(pg, R)

            # =================================================================
            # 5. Fortuan mark (#bLogo) data-lsp-far="3" & LSP throw math
            # =================================================================
            logo_pt = J(R, r"""(() => {
              const lg = document.getElementById('bLogo');
              const r = lg.getBoundingClientRect();
              return {
                far: lg.dataset.lspFar,
                cx: r.left + r.width / 2,
                cy: r.top + r.height / 2,
              };
            })()""")
            ok(logo_pt['far'] == '3',
               '#bLogo carries data-lsp-far="3" for longer throw from the small sun lamp',
               logo_pt)

            # Hover #bLogo so lspSun() activates #bLogo.lspOn (data-lsp-bulb="7")
            pg.mouse.move(logo_pt['cx'], logo_pt['cy'])
            wait_lsp(pg, R)

            PROBE_FAR_JS = r"""(farVal) => {
              const lg = document.getElementById('bLogo');
              const ai = document.getElementById('bAI');
              const tr = document.getElementById('tr');
              if (farVal != null) lg.dataset.lspFar = String(farVal);
              lg.classList.add('lspOn');
              if (!lg.dataset.lspBulb) lg.dataset.lspBulb = '7';
              if (!lg.dataset.lspC) lg.dataset.lspC = '#ffd166';
              if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh();
              return { c: lg.dataset.lspC, far: lg.dataset.lspFar, on: lg.classList.contains('lspOn') };
            }"""

            READ_FAR_JS = r"""() => {
              const lg = document.getElementById('bLogo');
              const ai = document.getElementById('bAI');
              const tr = document.getElementById('tr');
              const lay = tr && tr.querySelector(':scope > .lspL');
              const col = lg.dataset.lspC || '';
              const trR = tr.getBoundingClientRect();
              const aiR = ai.getBoundingClientRect();
              const aiRel = { x0: aiR.left - trR.left, x1: aiR.right - trR.left };
              const hs = lay ? [...lay.querySelectorAll('.lspH')].filter(
                e => (e.getAttribute('style') || '').includes('--lspC:' + col + ';')
              ) : [];
              let maxRx = 0, coversAi = false;
              for (const h of hs) {
                const st = h.getAttribute('style') || '';
                for (const m of st.matchAll(/ellipse\s+([\d.]+)px\s+([\d.]+)px/g)) {
                  const rx = parseFloat(m[1]);
                  if (rx > maxRx) maxRx = rx;
                }
                const l = parseFloat(h.style.left) || 0;
                const w = parseFloat(h.style.width) || 0;
                if (l <= aiRel.x0 + 2 && l + w >= aiRel.x0 + 1) coversAi = true;
              }
              return { count: hs.length, maxRx: +maxRx.toFixed(1), coversAi, col, far: lg.dataset.lspFar };
            }"""

            # Default far="3"
            J(R, f"({PROBE_FAR_JS})(null)")
            wait_lsp(pg, R)
            far3 = J(R, f"({READ_FAR_JS})()")

            # Compare with far="1" (no throw multiplier)
            J(R, f"({PROBE_FAR_JS})('1')")
            wait_lsp(pg, R)
            far1 = J(R, f"({READ_FAR_JS})()")

            # Compare with far="4" and far="9" (clamped to max 4)
            J(R, f"({PROBE_FAR_JS})('4')")
            wait_lsp(pg, R)
            far4 = J(R, f"({READ_FAR_JS})()")

            J(R, f"({PROBE_FAR_JS})('9')")
            wait_lsp(pg, R)
            far9 = J(R, f"({READ_FAR_JS})()")

            # Restore #bLogo data-lsp-far="3" and move mouse away
            J(R, f"({PROBE_FAR_JS})('3')")
            pg.mouse.move(800, 500)
            wait_lsp(pg, R)

            ok(far3['count'] >= 1 and far1['count'] >= 1
               and 75.0 <= far3['maxRx'] <= 86.0
               and 24.0 <= far1['maxRx'] <= 34.0
               and far3['maxRx'] > far1['maxRx'] * 2.2
               and far3['coversAi'],
               'data-lsp-far="3" multiplies #bLogo sun throw (~81.3px vs ~29.4px at 1) so highlight reaches #bAI',
               {'far3': far3, 'far1': far1})
            ok(far4['count'] >= 1 and far9['count'] >= 1
               and abs(far4['maxRx'] - far9['maxRx']) < 0.2
               and far4['maxRx'] > far3['maxRx'],
               'data-lsp-far clamps cleanly at max 4 (far="9" produces identical throw radius to far="4")',
               {'far4': far4, 'far9': far9})

            # =================================================================
            # 6. Axolotl chat panel (#aip) dressing, solid scrim & water-line -> peek (LVA 3-5)
            # =================================================================
            R("AI.msgs = []; aiOpen(true); aiRender(); 0")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(120)

            dress = J(R, r"""(() => {
              const w = document.getElementById('aip');
              lvaDress(); // verify idempotency
              const aiaxList = w.querySelectorAll('.aiax');
              const a = aiaxList[0];
              const h = w.querySelector('.aih');
              const hSvg = h && h.querySelector('svg');
              const hTitle = h && h.querySelector('b');
              const ta = w.querySelector('textarea');
              const aim = w.querySelector('.aim');
              const aif = w.querySelector('.aif');
              const aiw = w.querySelector('.aim > .aiw');
              const sw = getComputedStyle(w);
              const sa = a ? getComputedStyle(a) : null;
              const sh = h ? getComputedStyle(h) : null;
              const shs = hSvg ? getComputedStyle(hSvg) : null;
              const sm = aim ? getComputedStyle(aim) : null;
              const sf = aif ? getComputedStyle(aif) : null;
              return {
                open: !w.hidden && AI.open,
                lva: w.dataset.lva,
                aiaxCount: aiaxList.length,
                aiaxFirst: w.firstElementChild === a,
                aiaxTag: a ? a.tagName : null,
                aiaxAriaHidden: a ? a.getAttribute('aria-hidden') : null,
                headSvgClass: hSvg ? hSvg.getAttribute('class') : null,
                headSvgEllipses: hSvg ? hSvg.querySelectorAll('ellipse').length : 0,
                headSvgColor: shs ? shs.color : null,
                headSvgShrink: shs ? shs.flexShrink : null,
                headTitle: hTitle ? hTitle.textContent : null,
                taAria: ta ? ta.getAttribute('aria-label') : null,
                welTitle: aiw && aiw.querySelector('b') ? aiw.querySelector('b').textContent : null,
                panelBg: sw.backgroundColor,
                panelOverflow: sw.overflow,
                aiaxPos: sa ? sa.position : null,
                aiaxLeft: sa ? sa.left : null,
                aiaxBottom: sa ? sa.bottom : null,
                aiaxW: sa ? sa.width : null,
                aiaxH: sa ? sa.height : null,
                aiaxPtr: sa ? sa.pointerEvents : null,
                aiaxZ: sa ? sa.zIndex : null,
                aiaxBgHasWebp: sa ? sa.backgroundImage.includes('data:image/webp;base64,') : false,
                aiaxTransProp: sa ? sa.transitionProperty : null,
                aiaxTransDur: sa ? sa.transitionDuration : null,
                aiaxTransform: sa ? sa.transform : null,
                lvaGo: w.classList.contains('lvaGo'),
                zAih: sh ? [sh.position, sh.zIndex] : null,
                zAim: sm ? [sm.position, sm.zIndex] : null,
                zAif: sf ? [sf.position, sf.zIndex] : null,
              };
            })()""")
            ok(dress['open'] and dress['lva'] == '1'
               and dress['aiaxCount'] == 1 and dress['aiaxFirst']
               and dress['aiaxTag'] == 'I' and dress['aiaxAriaHidden'] == 'true',
               'lvaDress() is idempotent and prepends one decorative <i class="aiax" aria-hidden="true"> in #aip',
               dress)
            ok(dress['headSvgClass'] == 'aiaxm' and dress['headSvgEllipses'] == 1
               and dress['headSvgColor'] == 'rgb(201, 207, 255)' and dress['headSvgShrink'] == '0'
               and dress['headTitle'] == 'Axolotl'
               and (dress['taAria'] or '').startswith('Message axolotl')
               and dress['welTitle'] == 'Hi, I’m axolotl.',
               '#aip header icon (.aiaxm #c9cfff), title ("Axolotl"), textarea aria-label, and welcome title match LVA 3',
               dress)
            ok(dress['panelBg'] == 'rgb(16, 17, 22)' and dress['panelOverflow'] == 'hidden'
               and dress['aiaxPos'] == 'absolute' and dress['aiaxLeft'] == '0px' and dress['aiaxBottom'] == '86px'
               and dress['aiaxW'] == '380px' and dress['aiaxH'] == '559px'
               and dress['aiaxPtr'] == 'none' and dress['aiaxZ'] == '0'
               and dress['aiaxBgHasWebp']
               and dress['aiaxTransProp'] == 'transform' and dress['aiaxTransDur'] == '3.2s'
               and dress['zAih'] == ['relative', '1'] and dress['zAim'] == ['relative', '1'] and dress['zAif'] == ['relative', '1'],
               'solid #101116 panel, 380x559 WebP .aiax behind content (z=0, pointer-events:none, 3.2s transform), and UI layers at z=1',
               dress)
            ok((not dress['lvaGo']) and dress['aiaxTransform'] == 'none',
               'empty chat stays at water-line position (no #aip.lvaGo, .aiax transform: none)',
               dress)

            # Test LVA's own base welcome copy and placeholder when AXC is off (AXC.on = false)
            lva_base = J(R, r"""(() => {
              const hasAxc = typeof AXC === 'object' && AXC;
              const prevOn = hasAxc ? AXC.on : null;
              const w = document.getElementById('aip');
              try {
                if (hasAxc) AXC.on = false;
                // Re-run lvaDress on textarea by temporarily removing dataset.lva while keeping single .aiax
                const oldAiax = w.querySelector('.aiax');
                if (oldAiax) oldAiax.remove();
                delete w.dataset.lva;
                AI.msgs = [];
                aiRender();
                const ta = w.querySelector('textarea');
                const aiw = w.querySelector('.aim > .aiw');
                return {
                  aiaxCount: w.querySelectorAll('.aiax').length,
                  placeholder: ta ? ta.placeholder : null,
                  ariaLabel: ta ? ta.getAttribute('aria-label') : null,
                  aiwLva: aiw ? aiw.dataset.lva : null,
                  aiwB: aiw && aiw.querySelector('b') ? aiw.querySelector('b').textContent : null,
                  aiwSpan: aiw && aiw.querySelector('span') ? aiw.querySelector('span').textContent : null,
                };
              } finally {
                if (hasAxc) AXC.on = prevOn;
                aiRender();
              }
            })()""")
            ok(lva_base['aiaxCount'] == 1
               and lva_base['placeholder'] == 'Ask axolotl for a change…  (Enter to send)'
               and lva_base['ariaLabel'] == 'Message axolotl'
               and lva_base['aiwLva'] == '1'
               and lva_base['aiwB'] == 'Hi, I’m axolotl.'
               and lva_base['aiwSpan'] == 'Tell me what the song needs: a riser, a breakdown, a sharper bass, another tempo. I make the change for you, and everything can be undone.',
               'with AXC off, LVA sets its own Axolotl placeholder, aria-label, and plain-language welcome copy',
               lva_base)

            # Active chat -> #aip.lvaGo + solid assistant bubble (.aib.a) + peek transform (LVA 4 & LVA 5)
            # Disable transition momentarily via body.fxmin to read exact target transform matrix without waiting 3.2s
            active = J(R, r"""(() => {
              AI.msgs = [
                { r: 'u', t: 'Make it brighter' },
                { r: 'a', t: 'Lifted highs by +2 dB.' },
              ];
              aiRender();
              const w = document.getElementById('aip');
              const a = w.querySelector('.aiax');
              const bub = w.querySelector('.aib.a');
              const sb = bub ? getComputedStyle(bub) : null;
              const transNormal = getComputedStyle(a).transitionDuration;
              // Toggle Lightest stop (body.fxmin) to verify transition:none AND read settled target matrix immediately
              if (typeof pmSetStop === 'function') pmSetStop(0);
              const saMin = getComputedStyle(a);
              const res = {
                lvaGo: w.classList.contains('lvaGo'),
                bubBg: sb ? sb.backgroundColor : null,
                bubBorder: sb ? sb.borderTopColor : null,
                transNormal,
                fxminOn: document.body.classList.contains('fxmin'),
                fxminTransProp: saMin.transitionProperty,
                fxminTransDur: saMin.transitionDuration,
                peekTransform: saMin.transform,
              };
              if (typeof pmSetStop === 'function') pmSetStop(2);
              return res;
            })()""")
            mat = parse_matrix_2d(active['peekTransform'])
            ok(active['lvaGo']
               and active['bubBg'] == 'rgb(28, 31, 40)'
               and active['bubBorder'] == 'rgba(255, 255, 255, 0.05)',
               'active chat sets #aip.lvaGo and renders solid #1c1f28 assistant bubble (.aib.a) scrim',
               active)
            ok(mat is not None
               and abs(mat[0] - 1.05) < 0.01 and abs(mat[3] - 1.05) < 0.01
               and abs(mat[4]) < 0.5 and abs(mat[5] - 250.0) < 0.5,
               '#aip.lvaGo sinks .aiax to peek transform translateY(250px) scale(1.05)',
               {'transform': active['peekTransform'], 'matrix': mat})
            ok(active['fxminOn'] and active['transNormal'] == '3.2s'
               and (active['fxminTransProp'] == 'none' or active['fxminTransDur'] == '0s'),
               'body.fxmin (Lightest performance stop) disables the 3.2s .aiax transition',
               active)

            # Click Clear button ([data-aiclr]) -> empties AI.msgs, removes #aip.lvaGo, restores water-line position
            R("if(typeof pmSetStop==='function')pmSetStop(0);0")
            pg.dispatch_event('#aip [data-aiclr]', 'click')
            pg.evaluate(WAIT_FRAME)
            cleared = J(R, r"""(() => {
              const w = document.getElementById('aip');
              const a = w.querySelector('.aiax');
              const res = {
                msgsLen: (AI.msgs || []).length,
                lvaGo: w.classList.contains('lvaGo'),
                transform: getComputedStyle(a).transform,
              };
              if (typeof pmSetStop === 'function') pmSetStop(2);
              return res;
            })()""")
            ok(cleared['msgsLen'] == 0 and (not cleared['lvaGo']) and cleared['transform'] == 'none',
               'clicking Clear empties AI.msgs, drops #aip.lvaGo, and returns .aiax to water-line (transform: none)',
               cleared)

            # =================================================================
            # 7. Idle stability (no per-frame loops/mutations) & clean teardown
            # =================================================================
            idle_muts = pg.evaluate("""() => new Promise(res => {
              let n = 0;
              const targets = [
                document.getElementById('aip'),
                document.getElementById('bAI'),
                document.getElementById('lvmB'),
              ].filter(Boolean);
              const mo = new MutationObserver(ms => { n += ms.length; });
              for (const el of targets) mo.observe(el, { attributes: true, childList: true, subtree: true });
              setTimeout(() => { mo.disconnect(); res(n); }, 450);
            })""")
            ok(idle_muts == 0,
               'open #aip, #bAI, and #lvmB trigger zero DOM mutations while idle (no loop or timer)',
               {'mutations': idle_muts})

            # Clean teardown
            R("""(() => {
              AI.msgs = [];
              aiOpen(false);
              if (typeof lvmSetMode === 'function') lvmSetMode('off');
              if (typeof pmSetStop === 'function') pmSetStop(2);
              return 0;
            })()""")
            pg.evaluate(WAIT_FRAME)
            closed = J(R, r"""(() => ({
              open: AI.open,
              hidden: document.getElementById('aip').hidden,
              bAiOn: document.getElementById('bAI').classList.contains('on'),
              lvmOn: document.getElementById('lvmB').classList.contains('on'),
            }))()""")
            ok((not closed['open']) and closed['hidden'] and (not closed['bAiOn']) and (not closed['lvmOn']),
               'clean teardown closes #aip and clears .on from #bAI and #lvmB',
               closed)

            ok(len(logs) == 0, 'zero console or page errors', logs)
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
