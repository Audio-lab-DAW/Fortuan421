#!/usr/bin/env python3
"""Task PX 2f: while a performance report records (LTP.rec), an anonymous animation-frame callback is named after the first function it
   calls ('anon: ...'); with no recording nothing is renamed; named callbacks keep their names; the frame loop still runs.
   python3 tools/ui-tests/taskPX_2f.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxAnonTag==='function'"), 'pxAnonTag is there')
    ok(R("pxAnonTag(()=>{q=0;try{lfFoldPaint();lfKnFit()}catch(e){}})==='anon: lfFoldPaint'"), 'tag = the first function called')
    ok(R("(()=>{const was=LTP.rec;LTP.rec=null;const f=[()=>{}][0];requestAnimationFrame(f);LTP.rec=was;return f.name===''})()"), 'no recording: not renamed')
    ok(R("(()=>{const was=LTP.rec;LTP.rec={};const f=[()=>{try{drawMixer()}catch(e){}}][0];const g=function keepMe(){};requestAnimationFrame(f);requestAnimationFrame(g);LTP.rec=was;return f.name==='anon: drawMixer'&&g.name==='keepMe'})()"),
       'recording: anonymous named, named kept')
    ok(R("new Promise(r=>{let n=0;const t=performance.now();requestAnimationFrame(function a(){if(++n<3)requestAnimationFrame(a);else r(true)});setTimeout(()=>r(false),3000)})"), 'animation frames still run')
    pg.wait_for_timeout(300)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
