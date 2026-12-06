#!/usr/bin/env python3
"""Task PX 3a: the playhead layer (#arrPhC) is moved by a Web Animation while the playhead travels across the view (follow off):
   the shown position stays on the whole device pixel the old way computes (within two), a jump (scroll) is followed, Stop or
   Center follow ends the animation and the old transform is written, UI.pxPh=false = as before (no animation).
   python3 tools/ui-tests/taskPX_3a.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
POS = ("(()=>{const c=PHL.c;if(!c)return null;const px=X0+(curDisp()-V.x)*V.ppb,d=(window.devicePixelRatio||1)*ZOOM;"
       "const want=Math.round((px-PHL.pad-(SUBAP||0))*d);const got=Math.round(new DOMMatrix(getComputedStyle(c).transform).m41*d);"
       "return {diff:got-want,anims:c.getAnimations().filter(a=>!(a instanceof CSSTransition)).length,starts:PXPH.starts,keep:PXPH.keep,shown:c.style.display!=='none'}})()")
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxPhMove==='function'&&typeof pxPhStop==='function'&&typeof PXPH==='object'"), 'pxPhMove is there')
    R("(()=>{UI.follow=false;V.x=0;dirty=true;try{ensureCtx()}catch(e){}start();return 1})()")
    pg.wait_for_timeout(2500)
    xs = []
    for i in range(5):
        xs.append(R(POS)); pg.wait_for_timeout(300)
    ok(all(x and x['shown'] for x in xs), 'the playhead is shown while playing', xs[:2])
    ok(all(x['anims'] == 1 for x in xs), 'one animation moves it', xs[:2])
    ok(all(abs(x['diff']) <= 2 for x in xs), 'on the old whole device pixel (within two)', [x['diff'] for x in xs])
    ok(xs[-1]['keep'] > xs[0]['keep'] and xs[-1]['starts'] - xs[0]['starts'] <= 4, 'kept, not restarted every frame', (xs[0], xs[-1]))
    R("(()=>{V.x+=2;dirty=true;return 1})()"); pg.wait_for_timeout(400)
    x = R(POS); ok(x and abs(x['diff']) <= 2, 'a scroll is followed', x)
    R("(()=>{UI.follow=true;UI.followMode='center';dirty=true;return 1})()"); pg.wait_for_timeout(800)
    x = R(POS); ok(x and x['anims'] == 0 and abs(x['diff']) <= 1, 'Center follow: no animation, the old transform', x)
    R("(()=>{UI.follow=false;UI.pxPh=false;dirty=true;return 1})()"); pg.wait_for_timeout(500)
    x = R(POS); ok(x and x['anims'] == 0 and abs(x['diff']) <= 1, 'UI.pxPh=false: as before', x)
    R("(()=>{UI.pxPh=undefined;dirty=true;return 1})()"); pg.wait_for_timeout(500)
    R("(()=>{stop();return 1})()"); pg.wait_for_timeout(600)
    ok(R("PHL.c.getAnimations().filter(a=>!(a instanceof CSSTransition)).length===0"), 'Stop ends the animation')
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
