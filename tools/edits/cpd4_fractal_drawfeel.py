#!/usr/bin/env python3
"""Task CPD 4 (the user, 6 Dec 2026, 22:47): Fractal's Draw: a click sets the line right where you click (high or low),
the line follows the pen at once (painted straight away, sound once per frame, save and 421Thalamus about 8 times a second
and at the end), moving up or down on the spot keeps following, and in Draw mode a grid matched to the beats sits behind it.
Needs task CPD 3 (v0.832). Run on a fresh index.html: python3 tools/edits/cpd4_fractal_drawfeel.py index.html"""
import sys
path = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(path, encoding='utf-8').read()
if 'task CPD 4' in s:
    print('already applied'); sys.exit(0)
def rep(old, new):
    global s
    if s.count(old) != 1: raise SystemExit(f'anchor found {s.count(old)} times: {old[:90]!r}')
    s = s.replace(old, new)
def span(start, end_marker, new):
    global s
    a = s.index(start); b = s.index(end_marker, a) + len(end_marker)
    if s.count(start) != 1: raise SystemExit('start not unique: ' + start[:60])
    s = s[:a] + new + s[b:]

span("function crkFdEnc(pts,G,base){", "return s}\n", r"""function crkFdEnc(pts,G,base){const W=G.x1-G.x0,A=[],a=pts[0][0],b=pts[pts.length-1][0],a0=a<G.x0+12?-1e9:a,b0=b>G.x1-12?1e9:b,lev=y=>Math.round(clamp((G.y1-y)/(G.y1-G.y0),0,1)*100);let k=0;
  for(let i=0;i<128;i++){const x=G.x0+(i/128)*W;let v=base?Math.round(base[i]*100):0;if(x>=a0&&x<=b0){let y;if(x<=a)y=pts[0][1];else if(x>=b)y=pts[pts.length-1][1];else{while(k<pts.length-2&&pts[k+1][0]<x)k++;const p=pts[k],q=pts[k+1];y=p[1]+(q[1]-p[1])*clamp((x-p[0])/(q[0]-p[0]),0,1)}v=lev(y)}A.push(v)}
  /* task CPD 4: the points under the pen's two ends are set exactly, so a click alone moves the line to where it was clicked */
  const bin=x=>clamp(Math.round((x-G.x0)/W*128),0,127);A[bin(a)]=lev(pts[0][1]);A[bin(b)]=lev(pts[pts.length-1][1]);
  return A.map(v=>(v<16?'0':'')+v.toString(16)).join('')}
""")
span("function crkPenDown(e,cv,owner,o,push){", "if(h)go(e);return true}", r"""function crkPenDown(e,cv,owner,o,push){const G=CRKGEO.get(owner);if(!G)return false;const[x0,y0]=crkPos(cv,e);let h=null;
  if(!o._dpen){if(crkFdA(o.fd))return false;h=crkHit(G,x0,y0);if(!h)return false}
  e.stopImmediatePropagation();e.preventDefault();pushUndo();const pts=[[x0,y0]],base=h?null:crkFdA(o.fd),fx=!push,snd=push||(()=>crkFxLive(owner));let raf=0,lc=0;
  /* task CPD 4: the picture follows the pen at once; the sound once per frame; the knobs, the save and 421Thalamus about 8 times a second, and at the end */
  const flush=()=>{raf=0;snd();const t=performance.now();if(t-lc>120){lc=t;try{paintAll(fxin)}catch(er){}changed(false)}};
  const go=ev=>{const[x,y]=crkPos(cv,ev);if(h){crkHDrag(o,h,x,y,G);CRKDRAG.set(owner,{k:h.k,t:h.t})}else{const l=pts[pts.length-1];if(x<=l[0])l[1]=y;else pts.push([x,y]);o.fd=crkFdEnc(pts,G,base)}
    try{crkRepaint(cv,owner,fx)}catch(er){}if(!raf)raf=requestAnimationFrame(flush)};
  const mv=ev=>{ev.preventDefault();go(ev)},up=()=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);if(raf)cancelAnimationFrame(raf);raf=0;snd();try{paintAll(fxin)}catch(er){}changed(false);CRKDRAG.delete(owner);renderFx()};
  addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true);go(e);return true}
/* task CPD 4: paint the graph now, not at the next visualiser frame */
function crkRepaint(cv,owner,fx){const{g,w,h}=fit(cv);if(fx)crkFxDraw(g,w,h,owner);else crkInDraw(g,w,h,owner,performance.now()/1000,0,9,null)}
/* the effect's sound straight to its worklet while drawing (the full graph sync waits for the save) */
function crkFxLive(f){if(typeof NODES==='undefined')return;for(const N of NODES.values()){const x=N.fxm&&N.fxm.get(f.id);if(x&&x.set){x.set(f.p);return}}}""")
span("function crkPenCols(o,X,n,y0,y1){", "}}\n", r"""/* task CPD 4: Draw mode's grid, matched to the beats: quarter steps faint, steps stronger, beats and bars strongest (synced speeds) */
function crkPenCols(o,X,n,y0,y1,st){const R=st&&st.spd!=null&&!st.kf?CRKC.rate(+st.spd,st.bpm||120):null,bps=R&&R.sy?R.beats:0;o.save();o.lineWidth=1;
  for(let i=0;i<=n*4;i++){const ph=i/4,x=Math.round(X(ph))+.5;let a=i%4===0?.14:.06;if(bps){const b=ph*bps;if(Math.abs(b-Math.round(b))<1e-9)a=Math.round(b)%4===0?.4:.26}
   o.strokeStyle='rgba(127,231,255,'+a+')';o.beginPath();o.moveTo(x,y0-4);o.lineTo(x,y1);o.stroke()}
  for(const f of[.25,.5,.75]){const y=Math.round(y1-f*(y1-y0))+.5;o.strokeStyle='rgba(127,231,255,'+(f===.5?.08:.05)+')';o.beginPath();o.moveTo(X(0),y);o.lineTo(X(n),y);o.stroke()}
  o.restore()}
""")
rep("if(st.drw)crkPenCols(o,X,n,y0,y1);", "if(st.drw)crkPenCols(o,X,n,y0,y1,st);")
open(path, 'w', encoding='utf-8').write(s)
print('ok')
