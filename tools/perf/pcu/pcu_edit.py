#!/usr/bin/env python3
"""Task PCU (Ilja, 10 Dec 2026: the preview sits at ~90% CPU). Small edits to index.html; run again safely (each edit is skipped when done).
1. One screen-frame request for all frame loops: the page's 7+ endless loops (frame, lfMvTick, s1Loop, pr3FrLoop, pr3AnStep, pr4Loop, the
   glass loop ...) each asked the browser for the next frame on their own. On the Mac the browser's own requestAnimationFrame showed
   88 ms/s in the 1.033 trace (each request ~0.16 ms). Now the activity gate (AO) asks once a frame and runs every callback in the same
   order, with the same timestamp, in one browser callback. UI.pcuRaf=false = old (one browser request per callback)."""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
P = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'index.html')
s = open(P, encoding='utf-8').read()
def rep(old, new):
    global s
    if new in s: return
    assert s.count(old) == 1, (old[:80], s.count(old)); s = s.replace(old, new)
OLD_RAF = "W.requestAnimationFrame=function(f){if(A.gate){const id=--A.qn;A.q.set(id,f);return id}let id;id=nraf(function(t){if(A.gate){A.q.set(id,f);return}f(t)});return id};\n W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;"
NEW_RAF = ("/* task PCU: one browser frame request for all callbacks (B.m = next frame's list, B.c = the list running now; ids from 2^30 up so they never meet the browser's own); UI.pcuRaf=false = one request each, as before */\n"
 " const B={m:new Map(),c:null,n:1<<30,nid:0};A.pcu=B;const pcuOff=()=>{try{return UI.pcuRaf===false}catch(e){return false}};\n"
 " const pcuFire=function(t){B.nid=0;const L=B.m;B.m=new Map();B.c=L;B.fr=(B.fr||0)+1;try{for(const[id,f]of L){L.delete(id);if(A.gate){A.q.set(id,f);continue}try{f(t)}catch(e){if(typeof reportError==='function')reportError(e);else nst(()=>{throw e},0)}}}finally{B.c=null}};\n"
 " W.requestAnimationFrame=function(f){if(A.gate){const id=--A.qn;A.q.set(id,f);return id}if(typeof f==='function'&&!pcuOff()){const id=++B.n;B.m.set(id,f);if(!B.nid)B.nid=nraf(pcuFire);return id}let id;id=nraf(function(t){if(A.gate){A.q.set(id,f);return}f(t)});return id};\n"
 " W.cancelAnimationFrame=function(id){if(A.q.delete(id))return;if(id>=(1<<30)&&!A.al.has(id)){if(!B.m.delete(id)&&B.c)B.c.delete(id);if(!B.m.size&&B.nid){ncaf(B.nid);B.nid=0}return}")
rep(OLD_RAF, NEW_RAF)
open(P, 'w', encoding='utf-8').write(s); print('task PCU edit ok')
