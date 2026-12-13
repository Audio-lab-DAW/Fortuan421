#!/usr/bin/env python3
"""Task DPS: no device picture ever grows by itself (width or height), on any screen scaling.
   Every instrument and every effect is built with its rail open and closed. Then three things that used to ratchet a picture wider
   (a canvas whose backing store is resized, the screen scaling changing at run time like a window moved between monitors, window resizes)
   are done to it, and the size of every device in the panel must come back unchanged. Runs at 1.25 and 1.5 (Windows 125% and 150%).
   python3 tools/ui-tests/taskDPS.py [index.html]   (AL_CHROME=/usr/bin/google-chrome; DPS_ONLY=square,kick limits the list)"""
# for: task DPS
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
Q = "()=>[...document.querySelectorAll('#fxin .dev[data-d]')].map(D=>[D.dataset.d,D.offsetWidth,D.offsetHeight])"
only = [x for x in os.environ.get('DPS_ONLY', '').split(',') if x]
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    for dsf in (1.25, 1.5):
        b, pg, logs, R = boot(p, dsf=dsf); pg.set_viewport_size({'width': 2560, 'height': 1100})
        cdp = pg.context.new_cdp_session(pg)
        kinds = [('inst', k) for k in json.loads(R("JSON.stringify(Object.keys(PRESETS))"))] + [('fx', k) for k in json.loads(R("JSON.stringify(Object.keys(FXDEF))"))]
        if only: kinds = [x for x in kinds if x[1] in only]
        ok(len(kinds) > 40 or only, 'device list found', len(kinds))
        grew = []
        for kind, k in kinds:
            for kopen in ('true', 'false'):
                if kind == 'inst': code = "(()=>{S.tracks.length=0;const t=mkTrack('inst','%s');t.inst.kOpen=%s;S.tracks.push(t);selT=t.id;changed(true);renderFx();return 1})()" % (k, kopen)
                else: code = "(()=>{S.tracks.length=0;const t=mkTrack('inst','square');const f=mkFx('%s');f.kOpen=%s;t.fx.push(f);S.tracks.push(t);selT=t.id;changed(true);renderFx();return 1})()" % (k, kopen)
                R(code); pg.wait_for_timeout(700)
                a = pg.evaluate(Q)
                pg.evaluate("()=>{for(const c of document.querySelectorAll('#fxin .dev canvas')){c.width=3000;c.height=300}}")
                for i in range(2): pg.evaluate("()=>window.dispatchEvent(new Event('resize'))"); pg.wait_for_timeout(300)
                for d in (1.5 if dsf != 1.5 else 1.25, dsf):
                    cdp.send('Emulation.setDeviceMetricsOverride', {'width': 2560, 'height': 1100, 'deviceScaleFactor': d, 'mobile': False}); pg.wait_for_timeout(250)
                    pg.evaluate("()=>window.dispatchEvent(new Event('resize'))"); pg.wait_for_timeout(250)
                c = pg.evaluate(Q)
                if a != c and (len(a) != len(c) or any(abs(x[1] - y[1]) > 1 or abs(x[2] - y[2]) > 1 for x, y in zip(a, c))): grew.append((kind, k, kopen, a, c))
        ok(not grew, 'no device changes size at DPR %s (%d devices, rail open and closed)' % (dsf, len(kinds)), grew[:3])
        ok(not [l for l in logs if 'pageerror' in l], 'no page errors')
        b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
