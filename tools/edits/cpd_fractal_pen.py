#!/usr/bin/env python3
"""Task CPD (the user, 6 Dec 2026): a pen on Fractal's pattern graph. Press it and draw your own steps:
heights, lengths and round or sharp edges per step, a completely custom pattern.
Saved with the project (cd, d1..d8, h1..h8 on the instrument or the effect's p), undoable, played the same by the
web engine (crkCore) and by 421Thalamus (native/engine/core/dev_crk.h, native/instruments/fractal.cpp).
Existing presets and projects have no cd (or cd 0) and sound exactly as before.
Run on a fresh index.html: python3 tools/edits/cpd_fractal_pen.py index.html"""
import sys

path = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(path, encoding='utf-8').read()
if 'task CPD' in s:
    print('already applied'); sys.exit(0)


def rep(old, new, count=1, within=None):
    global s
    n = s.count(old)
    if n != count:
        raise SystemExit(f'anchor found {n} times (want {count}): {old[:90]!r}')
    s = s.replace(old, new)


# 1. the engine (crkCore, shared by page and worklet): a drawn pattern has a length and shape per step
rep("""  if(P.md===0){const L=Math.max(1e-6,Math.min(P.d,1)*q.gap);let e=Math.max(P.sh*L/2,es);if(e>L/2)e=L/2;q.L=L;q.e=e}
  else{const L=Math.max(1e-6,P.d*q.gap);let ef=Math.max(es,0);if(ef>L*.5)ef=L*.5;q.L=L;q.ef=ef;q.R=Math.max(1e-6,L-ef);q.a=1+5*P.sh}""",
    """  /* task CPD: a drawn pattern (dd, hh) has its own length and shape per step; without one every step uses Length and Shape */
  const D=P.dd?P.dd[q.j]:P.d,SH=P.hh?P.hh[q.j]:P.sh;
  if(P.md===0){const L=Math.max(1e-6,Math.min(D,1)*q.gap);let e=Math.max(SH*L/2,es);if(e>L/2)e=L/2;q.L=L;q.e=e}
  else{const L=Math.max(1e-6,D*q.gap);let ef=Math.max(es,0);if(ef>L*.5)ef=L*.5;q.L=L;q.ef=ef;q.R=Math.max(1e-6,L-ef);q.a=1+5*SH}""")

# 2. the pattern from the settings
rep("  return{n,lv,d:clamp(crkG(o,'len')/100", "  const r={n,lv,d:clamp(crkG(o,'len')/100")
rep("spr:crkG(o,'spr')/100,esS:0}}", "spr:crkG(o,'spr')/100,esS:0};crkPD(o,r);return r}")

# presets say cd 0, so picking a preset (merged into the settings) leaves the drawing
rep("const crkPP=(o)=>Object.assign({ns:4,", "const crkPP=(o)=>Object.assign({cd:0,ns:4,")

# 3. the drawers: pen state in the cache key, geometry kept for the pointer
rep("""lit:!!nw};
  crkDrawC(g,w,h,JSON.stringify([B.pat,""", """lit:!!nw};
  st.pen=crkPenT(p);CRKGEO.set(f,crkGeo(h,xr));crkDrawC(g,w,h,JSON.stringify([st.pen,B.pat,""")
rep("""if(st.kf)st.spd=60+40*Math.log(B.hz/(bpm*16/60))/Math.log(4000/(bpm*16/60));
  crkDrawC(g,w,h,JSON.stringify([B.pat,""", """if(st.kf)st.spd=60+40*Math.log(B.hz/(bpm*16/60))/Math.log(4000/(bpm*16/60));
  st.pen=thumb?null:crkPenT(I);if(!thumb)CRKGEO.set(I,crkGeo(h,xr));crkDrawC(g,w,h,JSON.stringify([st.pen,B.pat,""")

# 4. crkPaint: in pen mode one round, fixed, with the step columns and the handles of the tool
a = s.index('function crkPaint(o,w,h,xr,B,st){')
b = s.index('function crkDrawC(', a)
fn = s[a:b]
def frep(old, new):
    global fn
    if fn.count(old) != 1:
        raise SystemExit(f'crkPaint anchor found {fn.count(old)} times: {old[:80]!r}')
    fn = fn.replace(old, new)
frep("const span=2*n,pp=Object.assign({},P),Pt=new CRKC.Pat(pp);pp.esS=B.smS*B.hz;const s0=st.ph!=null?st.ph-n*.5:0,",
     "const span=st.pen?n:2*n,pp=Object.assign({},P),Pt=new CRKC.Pat(pp);pp.esS=B.smS*B.hz;const PH=st.pen&&st.ph!=null?((st.ph%n)+n)%n:st.ph,s0=st.pen?0:PH!=null?PH-n*.5:0,")
frep("const cur=st.ph!=null&&st.ph>=q.s&&st.ph<q.s+q.gap;", "const cur=PH!=null&&PH>=q.s&&PH<q.s+q.gap;")
frep("if(!thumb&&P.lv[q.j]>0)T(", "if(!thumb&&(!st.pen||st.pen==='lv')&&P.lv[q.j]>0)T(")
frep("  /* the pulses */\n", "  if(st.pen)crkPenCols(o,X,n,y0,y1);\n  /* the pulses */\n")
frep("if(st.ph!=null){const x=X(st.ph);", "if(st.pen)crkPenPaint(o,st.pen,P,Pt,X,y0,y1,Hh,n,T);\n  if(PH!=null){const x=X(PH);")
frep("  T((st.kf?'pulses follow the key", "  if(st.pen)T(CRKPENH[st.pen],x0,thumb?11:14,'rgba(127,231,255,.95)',thumb?8.5:9.5,'left',1);else T((st.kf?'pulses follow the key")
s = s[:a] + fn + s[b:]

# 5. the knobs: with a drawing, each step has its own length and shape, so the two dials go
rep("const crkKeys=(tab,o)=>{const n=Math.round(clamp(crkG(o,'ns'),2,8));return CRKTABS[tab].flatMap(",
    "const crkKeys=(tab,o)=>{const n=Math.round(clamp(crkG(o,'ns'),2,8));return CRKTABS[tab].filter(k=>!(+o.cd===1&&(k==='len'||k==='shp'))).flatMap(")

# 6. the instrument's Pattern tab: the pen row
rep("""   body=`<div class="pzks emc"><div class="emr emtabs">${tabs}</div>${row}""",
    """   if(tab==='p')row+=crkPenRow(I,B,sg);
   body=`<div class="pzks emc"><div class="emr emtabs">${tabs}</div>${row}""")
rep("""    if(k==='add'){crkAddAfter(t,null,v);return}
""", """    if(k==='add'){crkAddAfter(t,null,v);return}
    if(k==='pen'||k==='ptool'){crkPenSet(I,k,v);renderFx();return}
    if(k==='pall'||k==='pclr'){pushUndo();crkPenAll(I,k,v);crkPush(I);changed(false);renderFx();return}
""")
# drawing on the instrument's graph (in pen mode a press draws instead of playing the last note)
rep("""closest('canvas.ivz[data-k=crk_main]');if(!cv||e.button!==0)return;const t=cur();if(!t)return;""",
    """closest('canvas.ivz[data-k=crk_main]');if(!cv||e.button!==0)return;const t=cur();if(!t)return;if(crkPenDown(e,cv,t.inst,t.inst,()=>crkPush(t.inst)))return;""")

# 7. the effect: pen buttons on the Pattern page, drawing on its display
rep("""  NACT.crk=(f,a,t)=>{if(a[0]==='x'){""",
    """  FXBTN.crk.push(...CRKFXB);
  NACT.crk=(f,a,t)=>{if(a[0]==='d'){crkFxPen(f,a);return}if(a[0]==='x'){""")
rep("FXBTN.crk=b0.filter(b=>b[0][0]==='t'||tab==='a');",
    "FXBTN.crk=b0.filter(b=>b[0][0]==='t'||(tab==='a'&&b[0][0]==='x')||(tab==='p'&&crkFxBOk(p,b[0])));")
rep("""  /* the number of steps changes how many dials there are */
""", """  fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('canvas.viz');if(!cv||e.button!==0)return;const t=curT(),f=t&&t.fx.find(q=>q.id===cv.dataset.id);if(!f||f.type!=='crk')return;crkPenDown(e,cv,f,f.p,null)},true);
  /* the number of steps changes how many dials there are */
""")

# 8. the pen's own functions, after crkAddAfter
anchor = "/* the instrument: a source chopped"  # not used; insert before CRK-END instead
PEN = r"""
/* ===== task CPD (the user, 6 Dec 2026): the pen. "Press it and draw your own steps how you want, also if it's rounded off,
   so you can have a completely custom drawn pattern." Tools: Height (the step levels A..H, the same as the dials), Length
   (how long each pulse is) and Round (sharp to round edges). Length and Round make a drawing: cd 1 with d1..d8 and h1..h8
   (0..100, like Length and Shape), saved with the project and read by crkCore and 421Thalamus. "Use dials" goes back. ===== */
const CRKGEO=new WeakMap();
const CRKPENI='<svg viewBox="0 0 16 16" width="12" height="12" aria-hidden="true" style="vertical-align:-2px;margin-right:4px"><path d="M11.2 2.2l2.6 2.6-7.9 7.9-3.4.8.8-3.4z" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/><path d="M9.6 3.8l2.6 2.6" stroke="currentColor" stroke-width="1.5"/></svg>';
const CRKPENH={lv:'Pen · Height: drag across the steps to draw how high each one is',len:'Pen · Length: drag inside a step, left is short, right is the whole step',rd:'Pen · Round: drag up for round edges, down for sharp ones'};
const crkGeo=(h,xr)=>({x0:14,x1:xr-14,y0:24,y1:Math.round(h*.6)});
const crkGD=(o,k,d)=>{const v=o[k];return v!=null&&v!==''&&isFinite(+v)?+v:d};
function crkPenT(o){return o&&o._dpen?(o._dlen?'len':o._drd?'rd':'lv'):null}
/* the drawing's lengths and shapes per step, only when one was drawn: without it the pattern (and its sound) is exactly as before */
function crkPD(o,r){if(+o.cd!==1)return;const L=crkG(o,'len'),S=crkG(o,'shp');r.dd=[];r.hh=[];for(let i=1;i<=8;i++){r.dd.push(clamp(crkGD(o,'d'+i,L)/100,.02,1));r.hh.push(clamp(crkGD(o,'h'+i,S)/100,0,1))}}
/* the first stroke of Length or Round starts the drawing from the dials, so nothing jumps */
function crkPenSeed(o){if(+o.cd===1)return;const L=crkG(o,'len'),S=crkG(o,'shp');for(let i=1;i<=8;i++){o['d'+i]=L;o['h'+i]=S}o.cd=1}
function crkPenSet(o,k,v){if(k==='pen'){o._dpen=!o._dpen;if(o._dpen&&!o._dlen&&!o._drd)o._dlv=true;return}o._dlv=v==='lv';o._dlen=v==='len';o._drd=v==='rd'}
function crkPenAll(o,k,v){if(k==='pclr'){o.cd=0;return}crkPenSeed(o);for(let i=1;i<=8;i++)o['h'+i]=+v}
/* one point of a stroke: the step under the pen gets the value; a fast stroke fills the steps it jumped over */
function crkPenAt(o,G,x,y,tool,D){const n=Math.round(clamp(crkG(o,'ns'),2,8)),cw=(G.x1-G.x0)/n,fk=(x-G.x0)/cw,k=clamp(Math.floor(fk),0,n-1),fy=clamp((G.y1-y)/(G.y1-G.y0),0,1),fx=clamp(fk-k,0,1),v=Math.round(fy*100);
  if(tool==='lv'){if(D.k!=null&&D.k!==k){const a=D.k,s=k>a?1:-1;for(let j=a+s;j!==k;j+=s)o['l'+(j+1)]=Math.round(D.v+(v-D.v)*(j-a)/(k-a))}o['l'+(k+1)]=v}
  else{crkPenSeed(o);if(tool==='len')o['d'+(k+1)]=Math.round(clamp(fx*104,2,100));else o['h'+(k+1)]=v}
  D.k=k;D.v=v}
/* a press on the graph in pen mode: draws until the button is let go; one undo step per stroke */
function crkPenDown(e,cv,owner,o,push){const tool=crkPenT(o),G=CRKGEO.get(owner);if(!tool||!G)return false;e.stopImmediatePropagation();e.preventDefault();
  const pos=ev=>{const r=cv.getBoundingClientRect(),z=r.width/(cv.clientWidth||r.width)||1;return[(ev.clientX-r.left)/z,(ev.clientY-r.top)/z]},D={k:null,v:null};
  pushUndo();const go=ev=>{const[x,y]=pos(ev);crkPenAt(o,G,x,y,tool,D);if(push)push();try{paintAll(fxin)}catch(er){}changed(false)};
  const mv=ev=>{ev.preventDefault();go(ev)},up=()=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);renderFx()};
  addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true);go(e);return true}
/* the instrument's pen row (Pattern tab) */
function crkPenRow(I,B,sg){const on=!!I._dpen;let s=`<div class="emr"><button class="smtg${on?' on':''}" data-ckb="pen" title="Draw your own pattern on the graph: how high, how long and how round each step is">${CRKPENI}Draw</button>`;
  if(on){s+=sg('ptool',crkPenT(I),[['lv','Height'],['len','Length'],['rd','Round']],'What the pen draws: Height (how loud each step is), Length (how long each pulse is), Round (sharp or round edges)')+
    B('pall:0','All sharp',false,'Every step gets sharp edges')+B('pall:100','All round',false,'Every step gets round edges');if(+I.cd===1)s+=B('pclr','Use dials',false,'Forget the drawn lengths and edges: Length and Shape set every step again (the heights stay)')}
  return s+'</div>'}
/* the effect's buttons (Pattern page) */
const CRKFXB=[['dpen',CRKPENI+'Draw','Draw your own pattern on the display: how high, how long and how round each step is'],['dlv','Height','The pen draws how loud each step is'],['dlen','Length','The pen draws how long each pulse is'],['drd','Round','The pen draws sharp (down) or round (up) edges'],
  ['dsh','All sharp','Every step gets sharp edges'],['dro','All round','Every step gets round edges'],['dclr','Use dials','Forget the drawn lengths and edges: Length and Shape set every step again (the heights stay)']];
function crkFxBOk(p,a){if(a==='dpen')return true;if(a[0]!=='d'||!p._dpen)return false;return a!=='dclr'||+p.cd===1}
function crkFxPen(f,a){const p=f.p;if(a==='dpen'){crkPenSet(p,'pen')}else if(a==='dlv'||a==='dlen'||a==='drd'){crkPenSet(p,'ptool',a.slice(1))}
  else{pushUndo();if(a==='dclr')crkPenAll(p,'pclr');else crkPenAll(p,'pall',a==='dro'?100:0);changed(false)}renderFx()}
/* pen mode drawing: the step columns behind the pulses, then the handles of the tool */
function crkPenCols(o,X,n,y0,y1){for(let k=0;k<n;k++){const xa=X(k),xb=X(k+1);o.fillStyle=k&1?'rgba(127,231,255,.03)':'rgba(127,231,255,.07)';o.fillRect(xa,y0-4,xb-xa,y1-y0+4)}}
function crkPenPaint(o,tool,P,Pt,X,y0,y1,Hh,n,T){const C='#7fe7ff';o.save();o.fillStyle=C;o.strokeStyle=C;o.lineWidth=1.5;
  for(let k=0;k<n;k++){const q=Pt.get(k),j=q.j,L=Math.min(q.L||q.gap,q.gap),xm=X(q.s+L/2),yt=y1-P.lv[j]*Hh;
   if(tool==='lv'){o.beginPath();o.arc(xm,yt,3.5,0,Math.PI*2);o.fill()}
   else if(tool==='len'){const xe=X(q.s+L);o.beginPath();o.moveTo(Math.round(xe)+.5,y0);o.lineTo(Math.round(xe)+.5,y1);o.stroke();o.beginPath();o.moveTo(xe-4,y1+1);o.lineTo(xe+4,y1+1);o.lineTo(xe,y1-5);o.closePath();o.fill();
    T(Math.round((P.dd?P.dd[j]:P.d)*100)+'%',xm,Math.max(y0+6,yt-4),'rgba(127,231,255,.85)',8,'center')}
   else{const r=P.hh?P.hh[j]:P.sh;T((r<.05?'sharp':Math.round(r*100)+'% round'),xm,Math.max(y0+6,yt-4),'rgba(127,231,255,.85)',8,'center')}}
  o.restore()}
"""
rep("\n/*CRK-END*/", PEN + "\n/*CRK-END*/")
open(path, 'w', encoding='utf-8').write(s)
print('ok')
