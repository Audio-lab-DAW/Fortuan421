#!/usr/bin/env python3
"""Task PX 2c: the frame's read phase. A stale ltOP entry (not a canvas) keeps its value for the rest of the frame and is read again
   first thing in the next full frame (pxReadPhase); older than 1 s it is read at once; canvases and UI.pxRead=false: as before;
   PX_HOOKS.read functions run once each full frame.
   python3 tools/ui-tests/taskPX_2c.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PX
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pxReadPhase==='function'&&Array.isArray(PX_HOOKS.read)&&typeof PXR==='object'"), 'the read phase and its hook are there')
    ok(R("(()=>{const el=document.getElementById('fxin')||document.body.firstElementChild;LTOP.delete(el);const v=ltOP(el);return v===el.offsetParent})()"), 'first read: the real offsetParent')
    ok(R("(()=>{const el=document.createElement('div');document.body.appendChild(el);LTOP.delete(el);const a=ltOP(el);"
         "LTOP.set(el,{t:performance.now()-400,v:'old'});const l=PXR.late,b=ltOP(el),q=PXR.q.has(el);"
         "pxReadPhase(performance.now());const c=ltOP(el);el.remove();return a===document.body&&b==='old'&&q&&PXR.late===l+1&&c===document.body&&!PXR.q.size})()"),
       'stale (250 ms to 1 s): last value for this frame, the true one after the read phase')
    ok(R("(()=>{const el=document.createElement('div');document.body.appendChild(el);LTOP.set(el,{t:performance.now()-1500,v:'old'});const v=ltOP(el);el.remove();return v===document.body})()"),
       'older than 1 s: read at once, as before')
    ok(R("(()=>{const el=document.createElement('div');document.body.appendChild(el);UI.pxRead=false;LTOP.set(el,{t:performance.now()-400,v:'old'});const v=ltOP(el);UI.pxRead=undefined;el.remove();return v===document.body})()"),
       'UI.pxRead=false: read at once, as before')
    R("(()=>{window.__pxr=0;PX_HOOKS.read.push(()=>{window.__pxr++});try{ensureCtx()}catch(e){}start();return 1})()")
    # (task API-71) the first seconds after Play can draw only 1-2 frames a second on a slow runner: wait up to 6 s for 4 full frames
    for _ in range(12):
        pg.wait_for_timeout(500)
        if (R("window.__pxr") or 0) > 3: break
    n = R("(()=>{const n=window.__pxr;PX_HOOKS.read.pop();stop();return n})()")
    ok(n and n > 3, 'PX_HOOKS.read runs in the full frames while playing', n)
    pg.wait_for_timeout(300)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
