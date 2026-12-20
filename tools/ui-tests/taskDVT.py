#!/usr/bin/env python3
"""Task DVT: the device tabs above the devices are hidden by default; Settings > Layout > Panels > Device tabs turns them on.
   python3 tools/ui-tests/taskDVT.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task DVT
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
Q = "()=>{const t=document.getElementById('fxTitle');return [getComputedStyle(t).display,document.body.classList.contains('dvTabsOff'),!!document.getElementById('layDevTabs')]}"
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    pg.set_viewport_size({'width': 1800, 'height': 1000})
    R("(()=>{S.tracks.length=0;const t=mkTrack('inst','square');S.tracks.push(t);selT=t.id;changed(true);renderFx();return 1})()"); pg.wait_for_timeout(600)
    d, off, has = pg.evaluate(Q)
    ok(has, 'Settings has the Device tabs box'); ok(off and d == 'none', 'tabs hidden by default', (d, off))
    pg.evaluate("()=>{const c=document.getElementById('layDevTabs');c.checked=true;c.dispatchEvent(new Event('change'))}"); pg.wait_for_timeout(400)
    d, off, has = pg.evaluate(Q)
    ok(not off and d != 'none', 'tabs show after switching on', (d, off))
    ok(pg.evaluate("()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').devTabs===true"), 'choice is saved')
    pg.evaluate("()=>{const c=document.getElementById('layDevTabs');c.checked=false;c.dispatchEvent(new Event('change'))}"); pg.wait_for_timeout(300)
    ok(pg.evaluate(Q)[0] == 'none', 'tabs hide again')
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors')
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
