#!/usr/bin/env python3
"""Task BTS (Ilja, 17 Dec 2026): the device browser only lists devices (Instruments, Effects); Samples open from the top bar's Samples button,
   chord sets from the chord lane menu and the piano roll's Sets button.
   python3 tools/ui-tests/taskBTS.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task BTS
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
VIS = "s=>[...document.querySelectorAll(s)].filter(b=>b.offsetWidth).map(b=>b.textContent.trim())"
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    ok(pg.evaluate("!!document.getElementById('bSmp')&&document.getElementById('bSmp').offsetWidth>0"), 'the top bar has a Samples button')
    pg.click('#bSmp'); pg.wait_for_timeout(700)
    ok(R("SBD.open") and 'on' in pg.evaluate("document.getElementById('bSmp').className"), 'a click opens the Samples drawer and lights the button')
    ok(pg.evaluate(VIS, '#sbd .sbdSeg button') == ['Samples'], 'the Samples drawer has no device switch', pg.evaluate(VIS, '#sbd .sbdSeg button'))
    pg.click('#bSmp'); pg.wait_for_timeout(500)
    ok(not R("SBD.open") and 'on' not in pg.evaluate("document.getElementById('bSmp').className"), 'a second click closes it')
    R("openBrowser(null)"); pg.wait_for_timeout(900); seg = pg.evaluate(VIS, '#ibxBar .ibxseg button')
    ok('Instruments' in seg and 'Effects' in seg and 'Samples' not in seg and 'Chords' not in seg, 'the device browser lists Instruments and Effects only', seg)
    pg.keyboard.press('Escape'); pg.wait_for_timeout(400)
    ok(pg.evaluate("!!document.getElementById('prChSets')"), 'the piano roll bar has a Sets button')
    R("BTS_HOOKS.chords()"); pg.wait_for_timeout(700)
    ok(R("!!CMB.dOpen") and pg.evaluate(VIS, '#cmbd .sbdSeg button') == ['Chords'], 'chord sets open in their own drawer, no device switch')
    R("BTS_HOOKS.chords()"); pg.wait_for_timeout(400); ok(not R("!!CMB.dOpen"), 'and close again')
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
