#!/usr/bin/env python3
# for: task PX
# target: task PX 2d (no page layout a frame while Settings is open: AB2.tick returns at once when #setNav .navAtom has fbmOn)
"""Task PX 2d: while Settings is open and the About card shows the Fortuan mark (fbmOn hides AB2's
   canvas.nab with display:none), AB2.tick returns at once instead of measuring the 0 px canvas every
   frame and forcing a whole-page layout; UI.pxSetCard=false restores the old per-frame measure;
   without fbmOn AB2 still measures and draws as before; closing Settings stops the loop cleanly.
   python3 tools/ui-tests/taskPX_2d.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))

MARK_CHECK = r"""(()=>{
  const el = document.querySelector('#setNav .navAtom');
  const nab = el && el.querySelector('canvas.nab');
  const cv = el && el.querySelector('canvas.fbmC');
  let px = 0;
  if (cv && cv.width && cv.height) {
    const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
    for (let i = 3; i < d.length; i += 4) if (d[i] > 10) px++;
  }
  return {
    open: !$('#set').hidden,
    slpOn: !!SLP2.on,
    vis: !!AB2.vis,
    fbmOn: !!(el && el.classList.contains('fbmOn')),
    nabDisp: nab ? getComputedStyle(nab).display : null,
    fbmDisp: cv ? getComputedStyle(cv).display : null,
    fbmSize: cv ? [cv.width, cv.height, cv.clientWidth, cv.clientHeight] : [0, 0, 0, 0],
    fbmPx: px
  };
})()"""

INSTALL_SPY = r"""(()=>{
  const nab = document.querySelector('#setNav .navAtom > canvas.nab');
  if (!nab) return false;
  const findDesc = (o, k) => {
    let p = Object.getPrototypeOf(o);
    while (p) {
      const d = Object.getOwnPropertyDescriptor(p, k);
      if (d && d.get) return d;
      p = Object.getPrototypeOf(p);
    }
    return null;
  };
  window.__px2d = { cw: 0, ch: 0, rect: 0 };
  for (const [k, f] of [['clientWidth', 'cw'], ['clientHeight', 'ch']]) {
    const d = findDesc(nab, k);
    if (!d) return false;
    Object.defineProperty(nab, k, {
      configurable: true,
      get() { window.__px2d[f]++; return d.get.call(this); }
    });
  }
  const origRect = nab.getBoundingClientRect.bind(nab);
  nab.getBoundingClientRect = function() { window.__px2d.rect++; return origRect(); };
  window.__px2dClean = () => {
    delete nab.clientWidth;
    delete nab.clientHeight;
    delete nab.getBoundingClientRect;
  };
  return true;
})()"""

with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    # task API (7 Dec): count drawn frames; on a slow runner a Settings-open frame can take longer than these steps' fixed waits
    pg.evaluate("()=>{window.__apiF=0;const f=()=>{window.__apiF++;requestAnimationFrame(f)};requestAnimationFrame(f)}")
    def waitf(n):
        c = pg.evaluate("window.__apiF")
        try:
            pg.wait_for_function("c=>window.__apiF>=c", arg=c + n, timeout=30000)
        except Exception:
            pass

    # 1. API and initial boot state
    ok(R("typeof pxSetCard==='object'&&typeof pxSetCard.skips==='number'&&typeof AB2==='object'&&typeof AB2.tick==='function'"),
       'pxSetCard and AB2.tick are present')
    init = J(R, "(()=>{const el=document.querySelector('#setNav .navAtom');return {fbmOn:!!(el&&el.classList.contains('fbmOn')),hasMark:!!(el&&el.querySelector('canvas.fbmC')),setHidden:$('#set').hidden,slpOn:!!SLP2.on}})()")
    ok(init['fbmOn'] and init['hasMark'] and init['setHidden'] and not init['slpOn'],
       'Settings starts closed and card carries fbmOn with Fortuan mark canvas', init)

    # 2. Open Settings, bring card into view, verify Fortuan mark is drawn and canvas.nab is hidden
    R("openSettings('general')")
    pg.wait_for_timeout(200)
    pg.evaluate("()=>{const n=document.getElementById('setNav');if(n)n.scrollTop=n.scrollHeight}")
    pg.wait_for_function("()=>AudioLab.run('AB2.vis&&!!document.querySelector(\"#setNav .navAtom>canvas.nab\")&&(document.querySelector(\"#setNav .navAtom>canvas.fbmC\")?.width||0)>0')", timeout=10000)
    for _ in range(15):  # task API (7 Dec): the mark is drawn on a later frame on the slow runner (300x150 = not drawn yet)
        st = J(R, MARK_CHECK)
        if st.get('fbmPx', 0) > 20:
            break
        waitf(2)
    ok(st['open'] and st['slpOn'] and st['vis'] and st['fbmOn'],
       'Settings is open, setLoop is active, card is visible with fbmOn', st)
    ok(st['nabDisp'] == 'none' and st['fbmDisp'] != 'none' and st['fbmSize'][2] >= 60 and st['fbmPx'] > 20,
       'canvas.nab is display:none while Fortuan mark canvas.fbmC is drawn', st)

    # 3. Install layout-read spy on canvas.nab and verify PX 2d skips AB2.tick with zero layout reads
    ok(R(INSTALL_SPY), 'installed layout-read spy on canvas.nab')
    s0 = J(R, "(()=>{window.__px2d={cw:0,ch:0,rect:0};return {sk:pxSetCard.skips,bg:AB2.n.bg}})()")
    pg.wait_for_timeout(600)
    waitf(5)
    s1 = J(R, "({sk:pxSetCard.skips,bg:AB2.n.bg,r:window.__px2d})")
    ok(s1['sk'] - s0['sk'] >= 3, 'PX 2d on: AB2.tick early-returns on each setLoop frame', [s0['sk'], s1['sk']])
    ok(s1['r']['cw'] == 0 and s1['r']['ch'] == 0 and s1['r']['rect'] == 0,
       'PX 2d on: zero layout reads on hidden canvas.nab', s1['r'])
    ok(s1['bg'] == s0['bg'], 'PX 2d on: hidden canvas.nab is not painted', [s0['bg'], s1['bg']])

    # 4. Switch UI.pxSetCard=false reproduces the per-frame layout reads on the 0 px hidden canvas
    s0 = J(R, "(()=>{UI.pxSetCard=false;window.__px2d={cw:0,ch:0,rect:0};return {sk:pxSetCard.skips,bg:AB2.n.bg}})()")
    pg.wait_for_timeout(600)
    waitf(5)
    s1 = J(R, "({sk:pxSetCard.skips,bg:AB2.n.bg,r:window.__px2d})")
    ok(s1['sk'] == s0['sk'], 'UI.pxSetCard=false: pxSetCard.skips stops incrementing', [s0['sk'], s1['sk']])
    ok(s1['r']['cw'] >= 2 and s1['r']['ch'] >= 2,
       'UI.pxSetCard=false: AB2.measure reads hidden canvas.nab dimensions every frame', s1['r'])
    ok(s1['bg'] == s0['bg'], 'UI.pxSetCard=false: hidden 0 px canvas still paints nothing', [s0['bg'], s1['bg']])

    # 5. Restoring UI.pxSetCard stops the layout reads immediately
    R("(()=>{UI.pxSetCard=undefined;return 1})()")
    pg.wait_for_timeout(100)
    s0 = J(R, "(()=>{window.__px2d={cw:0,ch:0,rect:0};return {sk:pxSetCard.skips}})()")
    pg.wait_for_timeout(500)
    waitf(5)
    s1 = J(R, "({sk:pxSetCard.skips,r:window.__px2d})")
    ok(s1['sk'] - s0['sk'] >= 3 and s1['r']['cw'] == 0 and s1['r']['ch'] == 0 and s1['r']['rect'] == 0,
       'restoring UI.pxSetCard resumes skipping with zero canvas.nab reads', [s0, s1])

    # 6. Without fbmOn, AB2 still measures and draws as before; restoring fbmOn resumes skipping
    s0 = J(R, "(()=>{const el=document.querySelector('#setNav .navAtom');el.classList.remove('fbmOn');window.__px2d={cw:0,ch:0,rect:0};return {sk:pxSetCard.skips,bg:AB2.n.bg}})()")
    pg.wait_for_timeout(500)
    waitf(5)
    s1 = J(R, "({sk:pxSetCard.skips,bg:AB2.n.bg,r:window.__px2d,nabDisp:getComputedStyle(document.querySelector('#setNav .navAtom>canvas.nab')).display})")
    ok(s1['sk'] == s0['sk'] and s1['nabDisp'] != 'none' and s1['r']['cw'] >= 1 and s1['r']['ch'] >= 1 and s1['r']['rect'] >= 1 and s1['bg'] > s0['bg'],
       'without fbmOn: AB2 measures and draws canvas.nab as before', [s0, s1])

    R("(()=>{document.querySelector('#setNav .navAtom').classList.add('fbmOn');return 1})()")
    pg.wait_for_timeout(100)
    s0 = J(R, "(()=>{window.__px2d={cw:0,ch:0,rect:0};return {sk:pxSetCard.skips,bg:AB2.n.bg}})()")
    pg.wait_for_timeout(450)
    waitf(5)
    s1 = J(R, "({sk:pxSetCard.skips,bg:AB2.n.bg,r:window.__px2d})")
    ok(s1['sk'] - s0['sk'] >= 3 and s1['bg'] == s0['bg'] and s1['r']['cw'] == 0 and s1['r']['ch'] == 0 and s1['r']['rect'] == 0,
       'restoring fbmOn resumes skipping with zero canvas.nab reads or paints', [s0, s1])

    # 7. Playback with Settings open: zero hidden-canvas reads and Fortuan mark still visible
    R("(()=>{UI.countIn=false;S.click=false;S.loop=true;pos=0;try{ensureCtx()}catch(e){}start();return 1})()")
    pg.wait_for_timeout(150)
    p0 = J(R, "(()=>{window.__px2d={cw:0,ch:0,rect:0};return {sk:pxSetCard.skips,pos:curDisp()}})()")
    pg.wait_for_timeout(700)
    waitf(5)
    p1 = J(R, "({on:play.on,pos:curDisp(),sk:pxSetCard.skips,r:window.__px2d,mark:" + MARK_CHECK + "})")
    ok(p1['on'] and abs(p1['pos'] - p0['pos']) > 0.05,
       'playback advances normally with Settings open', [p0['pos'], p1['pos'], p1['on']])
    ok(p1['sk'] - p0['sk'] >= 3 and p1['r']['cw'] == 0 and p1['r']['ch'] == 0 and p1['r']['rect'] == 0,
       'playing with Settings open: AB2.tick skips with zero canvas.nab layout reads', [p0['sk'], p1['sk'], p1['r']])
    ok(p1['mark']['fbmOn'] and p1['mark']['fbmPx'] > 20,
       'playing with Settings open: Fortuan mark remains rendered on the card', p1['mark'])

    # 8. Closing Settings stops setLoop cleanly
    R("(()=>{stop();closeSet();return 1})()")
    pg.wait_for_timeout(250)
    c0 = J(R, "pxSetCard.skips")
    pg.wait_for_timeout(500)
    c1 = J(R, "({hidden:$('#set').hidden,slpOn:!!SLP2.on,sk:pxSetCard.skips})")
    ok(c1['hidden'] and not c1['slpOn'] and c1['sk'] == c0,
       'closing Settings stops setLoop and pxSetCard.skips stops incrementing', [c0, c1])

    # Cleanup
    R("(()=>{if(window.__px2dClean)window.__px2dClean();UI.pxSetCard=undefined;return 1})()")
    pg.wait_for_timeout(150)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()

print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
