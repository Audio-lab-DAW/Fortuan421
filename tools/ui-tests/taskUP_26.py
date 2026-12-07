#!/usr/bin/env python3
# for: task API-UP26 (the lane that applies the patch below names API-UP26 in its index.html commit subject; until then the gate skips this test)
"""Task API-UP26 (UP round 18): Proxima Centauri's cockpit in the dock's compact layout (the canvas is about 371 x 199 px at any window size).
   Every word the cockpit draws (a hook on fillText of the .as-cock canvases) keeps at least 1 px from every other word and stays
   inside the canvas. On v0.907 it fails: Charge/Half-life, Stability/Focus, Hover/Pulse, Beam/Warp, Sample start/Sample size touch
   or overlap and 'Element 115' runs past the right edge (the 'AS2 needs' note of AS4 C5; AS2 and AS4 are complete).
   PROPOSED holds a ready patch (compact asGeo numbers and two short tray names); --proposed applies it in memory and passes.
   python3 tools/ui-tests/taskUP_26.py [index.html] [--proposed]"""
import sys, os, json
PROPOSED = [
 [
  "co:{x:462,y:0,w:58,h:70},ab:{x:462,y:84,r:11}",
  "co:{x:452,y:0,w:58,h:70},ab:{x:452,y:84,r:11}"
 ],
 [
  "cry:[{id:'charge',x:190,y:198,w:18,h:44},{id:'half',x:222,y:188,w:18,h:42},{id:'stab',x:338,y:188,w:18,h:42},{id:'focus',x:370,y:198,w:18,h:44},",
  "cry:[{id:'charge',x:172,y:198,w:18,h:44},{id:'half',x:227,y:188,w:18,h:42},{id:'stab',x:334,y:188,w:18,h:42},{id:'focus',x:382,y:198,w:18,h:44},"
 ],
 [
  "kn:[{id:'level',x:528,y:26},{id:'e115',x:528,y:76}],sw:[],",
  "kn:[{id:'level',x:517,y:26},{id:'e115',x:517,y:76}],sw:[],"
 ],
 [
  "md:[0,1,2,3,4,5].map(i=>({x:24+i*33,y:20,r:11})),",
  "md:[0,1,2,3,4,5].map(i=>({x:20+i*37.6,y:20,r:11})),"
 ],
 [
  "sstart:['Sample start',0,100,0,'%'],ssize:['Sample size',1,100,10,'%'],",
  "sstart:['Sample start',0,100,0,'%',0,0,'Start'],ssize:['Sample size',1,100,10,'%',0,0,'Size'],"
 ]
]
PATCH = '--proposed' in sys.argv
sys.argv = [a for a in sys.argv if a != '--proposed']
H = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(H, 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
if PATCH:
    for a, b2 in PROPOSED:
        assert SRC.count(a) == 1, a
        SRC = SRC.replace(a, b2)
HOOK = """window.__apiTx=[];{const f=CanvasRenderingContext2D.prototype.fillText;CanvasRenderingContext2D.prototype.fillText=function(t,x,y,mw){
 try{const cv=this.canvas;if(cv&&cv.parentNode&&cv.parentNode.classList&&cv.parentNode.classList.contains('as-cock')&&String(t).trim()){
  const m=this.measureText(t),w=(mw?Math.min(mw,m.width):m.width),T=this.getTransform(),al=this.textAlign;
  let x0=al==='center'?x-w/2:(al==='right'||al==='end')?x-w:x;const h=m.actualBoundingBoxAscent+m.actualBoundingBoxDescent;
  const y0=y-m.actualBoundingBoxAscent;const L=T.a*x0+T.e,R=T.a*(x0+w)+T.e,Tp=T.d*y0+T.f,B=T.d*(y0+h)+T.f;
  window.__apiTx.push([String(t),L,Tp,R,B,cv.width])}}catch(e){}return f.apply(this,arguments)}}"""
LAP = """(()=>{const A=window.__apiTx,seen=new Map();for(const x of A)seen.set(x.slice(0,3).map(v=>typeof v==='number'?Math.round(v):v).join('|'),x);
 const R=[...seen.values()],laps=[],out=[];for(let i=0;i<R.length;i++){const a=R[i];if(a[1]<-1||a[3]>a[5]+1)out.push([a[0],Math.round(a[1]),Math.round(a[3]),a[5]]);
  for(let j=i+1;j<R.length;j++){const b=R[j];if(a[0]===b[0])continue;const ox=Math.min(a[3],b[3])-Math.max(a[1],b[1]),oy=Math.min(a[4],b[4])-Math.max(a[2],b[2]);
   if(ox>-2&&oy>0)laps.push([a[0],b[0],+ox.toFixed(1)])}}return {n:R.length,laps,out}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    pg.set_viewport_size({'width': 1280, 'height': 800}); pg.wait_for_timeout(400)
    pg.evaluate("c=>eval(c)", HOOK)
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]}); pg.wait_for_timeout(500)
    R("(()=>{const t=as4Add();selT=t.id;UI.as4View='cockpit';renderFx()})()"); pg.wait_for_timeout(2500)
    st = json.loads(R("JSON.stringify(AS4CK.ck&&AS4CK.ck.stats())") or 'null')
    ok(bool(st) and st.get('compact') == 1, 'the cockpit is mounted in its compact layout', st)
    o = pg.evaluate(LAP)
    ok(o['n'] > 25, 'the cockpit drew its words', o['n'])
    ok(not [x for x in o['laps'] if x[2] > -1], 'no two words closer than 1 px', o['laps'])
    ok(not o['out'], 'every word inside the canvas', o['out'])
    ok(not logs, 'no console errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
