#!/usr/bin/env python3
"""Task MQZ (1x, Retina 2x, 2x at 125% interface size): the Map never ends up squashed into the top band. With the automation strip on, the Map fills its box above the strip,
   the strip sits at the bottom, and a Map picture made too small (as a stale size once did) heals back to the full size.
   python3 tools/ui-tests/taskMQZ.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task MQZ
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
Q = "()=>{const m=document.getElementById('map'),a=document.getElementById('lfAu'),c=m.parentNode;return JSON.stringify({cls:document.getElementById('mapw').className,cv:c.clientHeight,map:[m.offsetTop,m.clientHeight,m.height],au:a?[a.offsetTop,a.clientHeight]:null})}"
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    for DSF, SC in ((1, 100), (2, 100), (2, 125)):
      print('-- device scale', DSF, 'interface size', SC)
      b, pg, logs, R = boot(p, dsf=DSF)
      R("(()=>{UI.scale=%d;UI.scaleAuto=false;applyScale();return 1})()" % SC); pg.wait_for_timeout(800)
      R("openDemoFractals();0"); pg.wait_for_timeout(7000)
      pg.evaluate("()=>{document.getElementById('mapw').style.height='240px'}"); pg.wait_for_timeout(800)
      R("(()=>{const id=[...PAREG.keys()][0];S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.2},{b:16,v:.9}];return id})()"); pg.wait_for_timeout(1500)
      H = json.loads(pg.evaluate(Q))
      ok('lfauOn' in H['cls'], 'automation strip on', H['cls'])
      ok(H['map'][0] == 0 and abs(H['map'][1] - (H['cv'] - 26)) <= 1, 'the Map fills its box above the strip', H)
      ok(H['au'][0] == H['cv'] - 26, 'the automation strip sits at the bottom, under the Map', H)
      pg.evaluate("()=>{document.getElementById('map').height=12}"); R("(()=>{FITV++;MAPK='';dirty=true;return 1})()"); pg.wait_for_timeout(1500)
      H = json.loads(pg.evaluate(Q))
      ok(abs(H['map'][1] - (H['cv'] - 26)) <= 1 and H['map'][2] >= H['map'][1]*DSF*SC/100 - 2, 'a Map picture made too small heals back to full size', H)
      pg.evaluate("()=>{document.getElementById('mapw').style.height='150px'}"); pg.wait_for_timeout(1200)
      H = json.loads(pg.evaluate(Q))
      ok(abs(H['map'][1] - (H['cv'] - 26)) <= 1 and abs(H['map'][2] - H['map'][1]*DSF*SC/100) <= 2*DSF, 'after a resize the Map and its picture match the box', H)
      R("(()=>{S.pauto={};return 1})()"); pg.wait_for_timeout(1500)
      H = json.loads(pg.evaluate(Q))
      ok('lfauOn' not in H['cls'] and H['map'][1] == H['cv'] and abs(H['map'][2] - H['map'][1]*DSF*SC/100) <= 2*DSF, 'without automation the Map fills the whole box', H)
      n0 = R("MQZ.heal"); pg.wait_for_timeout(2500); n1 = R("MQZ.heal")
      ok(n1 == n0, 'no refits while all is well', [n0, n1])
      ok(not [l for l in logs if 'pageerror' in l], 'no page errors', [l for l in logs if 'pageerror' in l][:3])
      b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
