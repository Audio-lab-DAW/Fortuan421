#!/usr/bin/env python3
"""Task PX 2e: three box reads move to the frame's read phase. pxSoon(key,fn[,ok]) queues fn for the next full frame's read phase
   (one call per key), runs it at once when no full frame ran in the last 250 ms or it waited over 300 ms, and UI.pxRead=false = at once;
   the pans' scopes (ufScTick) still run about 20 times a second while playing, and the Controls button's fade still follows the pointer.
   python3 tools/ui-tests/taskPX_2e.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxSoon==='function'&&window.pxSoon===pxSoon&&typeof PXQ==='object'"), 'pxSoon is there')
    ok(R("(()=>{let n=0;PXQ.last=-1e9;const q=pxSoon('t1',()=>n++);return q&&n===1&&!PXQ.m.has('t1')})()"), 'no recent full frame: runs at once')
    ok(R("(()=>{PXQ.last=-1e9;let n=0;const q=pxSoon('t1b',()=>n++,1);return q===false&&n===0})()"), 'no recent full frame, ok flag: left to the caller')
    ok(R("(()=>{let n=0;PXQ.last=performance.now();pxSoon('t2',()=>n++);pxSoon('t2',()=>n++);const a=n,m=PXQ.m.has('t2');"
         "pxReadPhase(performance.now());return a===0&&m&&n===1&&!PXQ.m.has('t2')})()"), 'queued: once per key, run in the read phase')
    ok(R("(()=>{let n=0;PXQ.last=performance.now();PXQ.m.set('t3',{fn:()=>n++,t:performance.now()-400});pxSoon('t3',()=>n++);return n===1&&!PXQ.m.has('t3')})()"),
       'waited over 300 ms: runs at once')
    ok(R("(()=>{let n=0;PXQ.last=performance.now();UI.pxRead=false;pxSoon('t4',()=>n++);UI.pxRead=undefined;return n===1})()"), 'UI.pxRead=false: at once, as before')
    R("(()=>{window.__uf=0;const f=ufScTick;window.__ufo=f;ufScTick=function(){window.__uf++;return f.apply(this,arguments)};try{ensureCtx()}catch(e){}start();return 1})()")
    pg.wait_for_timeout(2000)
    n = R("(()=>{const n=window.__uf;ufScTick=window.__ufo;stop();return n})()")
    ok(n and 25 <= n <= 50, 'the pans scopes still run about 20 times a second while playing', n)
    pg.mouse.move(5, 5); pg.wait_for_timeout(200)
    bx = R("(()=>{const b=document.getElementById('bHcz');if(!b)return null;const r=b.getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/2]})()")
    if bx:
        for i in range(6):
            pg.mouse.move(bx[0] + 60 - i * 10, bx[1]); pg.wait_for_timeout(60)
        v = R("parseFloat(document.getElementById('bHcz').style.getPropertyValue('--lfp'))")
        ok(v is not None and v > 0.5, 'the Controls button still lights up as the pointer comes near', v)
    else:
        ok(True, 'no Controls button in this layout (skipped)')
    pg.wait_for_timeout(300)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
