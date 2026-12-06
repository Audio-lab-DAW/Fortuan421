#!/usr/bin/env python3
"""Task CPD 2 (the user, 6 Dec 2026, 22:21): Fractal's graph is always editable, no tool buttons: bright dots pull each
step's height, a faint hairline its length, a small ring its round edge; numbers show only while dragging. Draw: draw
anything from left to right on the graph and the engine plays exactly that (fd: 128 points as hex, read by crkCore and
421Thalamus); draw again to change it. Reset forgets a drawing. Needs task CPD (v0.825) in index.html.
Run on a fresh index.html: python3 tools/edits/cpd2_fractal_freehand.py index.html"""
import sys

path = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
s = open(path, encoding='utf-8').read()
if 'task CPD 2' in s:
    print('already applied'); sys.exit(0)


def rep(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        raise SystemExit(f'anchor found {n} times (want {count}): {old[:90]!r}')
    s = s.replace(old, new)


# ---- engine (crkCore, page and worklet): a freehand drawing (P.fw, 32 points per step) is the whole pattern
rep("st=k+((k&1)?P.sw/3:0)+P.rt*.3*(2*rnd(P.seed,k,2)-1);", "st=P.fw?k:k+((k&1)?P.sw/3:0)+P.rt*.3*(2*rnd(P.seed,k,2)-1);")
rep("  const lv=P.lv[j]*(1-P.rl*rnd(P.seed,k,1));let gl=1,gr=1;", "  const lv=P.fw?1:P.lv[j]*(1-P.rl*rnd(P.seed,k,1));let gl=1,gr=1;")
rep("const D=P.dd?P.dd[q.j]:P.d,SH=P.hh?P.hh[q.j]:P.sh;\n  if(P.md===0){",
    "const D=P.dd?P.dd[q.j]:P.d,SH=P.hh?P.hh[q.j]:P.sh;\n  if(P.fw){q.L=1;q.e=0}else if(P.md===0){")
rep(" function val(Pt,q,ph,dps){const P=Pt.P,s=q.s;",
    " function val(Pt,q,ph,dps){const P=Pt.P,s=q.s;/* task CPD 2: a freehand drawing, straight lines between its points */\n  if(P.fw){const F=P.fw,N=F.length,u=(q.j+(ph-s))*32,i=Math.floor(u),f=u-i,a=F[((i%N)+N)%N],b=F[(((i+1)%N)+N)%N];return a+(b-a)*f}\n ")
rep(" function evs(Pt,q,dps,o){if(q.evd===dps)return q.ev;q.evd=dps;o=q.ev||(q.ev=[]);o.length=0;const P=Pt.P;",
    " function evs(Pt,q,dps,o){if(q.evd===dps)return q.ev;q.evd=dps;o=q.ev||(q.ev=[]);o.length=0;const P=Pt.P;\n  if(P.fw){/* task CPD 2: the corners of the drawing (changes of slope per step), band-limited like the pulses' */const F=P.fw,N=F.length,b=q.j*32;for(let m=0;m<32;m++){const i=b+m,v=F[i%N],sa=(F[(i+1)%N]-v)*32,sb=(v-F[(i-1+N)%N])*32,ds=sa-sb;if(ds!==0)o.push(m/32,0,ds)}return o}\n ")

# presets forget a drawing
rep("const crkPP=(o)=>Object.assign({cd:0,ns:4,", "const crkPP=(o)=>Object.assign({cd:0,fd:'',ns:4,")

# ---- the drawers
rep("st.pen=crkPenT(p);CRKGEO.set(f,crkGeo(h,xr));crkDrawC(g,w,h,JSON.stringify([st.pen,",
    "crkEdSt(st,p,f,B,h,xr);crkDrawC(g,w,h,JSON.stringify([st.drw,st.dg,")
rep("st.pen=thumb?null:crkPenT(I);if(!thumb)CRKGEO.set(I,crkGeo(h,xr));crkDrawC(g,w,h,JSON.stringify([st.pen,",
    "if(!thumb)crkEdSt(st,I,I,B,h,xr);crkDrawC(g,w,h,JSON.stringify([st.ed,st.drw,st.dg,")
a = s.index('function crkPaint(o,w,h,xr,B,st){')
b = s.index('function crkDrawC(', a)
fn = s[a:b]
for old, new in [
    ("const span=st.pen?n:2*n", "const span=st.ed?n:2*n"),
    ("PH=st.pen&&st.ph!=null", "PH=st.ed&&st.ph!=null"),
    ("s0=st.pen?0:", "s0=st.ed?0:"),
    ("(!st.pen||st.pen==='lv')", "!st.ed"),
    ("if(st.pen)crkPenCols(o,X,n,y0,y1);", "if(st.drw)crkPenCols(o,X,n,y0,y1);"),
    ("if(st.pen)crkPenPaint(o,st.pen,P,Pt,X,y0,y1,Hh,n,T);", "if(st.ed&&!st.drw)crkPenPaint(o,st,P,y0,y1,T);"),
    ("if(st.pen)T(CRKPENH[st.pen],", "if(st.drw)T(CRKPENH,"),
]:
    if fn.count(old) != 1:
        raise SystemExit(f'crkPaint anchor found {fn.count(old)} times: {old!r}')
    fn = fn.replace(old, new)
s = s[:a] + fn + s[b:]

# ---- knobs: a freehand drawing replaces the step dials, Length and Shape
rep("CRKTABS[tab].filter(k=>!(+o.cd===1&&(k==='len'||k==='shp'))).flatMap(k=>k==='STEPS'?[1,2,3,4,5,6,7,8].slice(0,n).map(i=>'l'+i):[k])",
    "CRKTABS[tab].filter(k=>!(crkCustom(o)&&(k==='len'||k==='shp'))).flatMap(k=>k==='STEPS'?(crkFdA(o.fd)?[]:[1,2,3,4,5,6,7,8].slice(0,n).map(i=>'l'+i)):[k])")
# the instrument: Draw (and Reset) in the Kind row
rep("   if(tab==='p')row+=crkPenRow(I,B,sg);", "   if(tab==='p')row=row.replace(/<\\/div>$/,crkPenRow(I,B)+'</div>');")
# hover: the pointer shows what a drag does
rep("""  /* the number of steps changes how many dials there are */
""", """  fxin.addEventListener('pointermove',crkHover,{passive:true});
  /* the number of steps changes how many dials there are */
""")

# ---- the pen's functions: the old block is replaced
a = s.index('/* ===== task CPD (the user, 6 Dec 2026): the pen.')
b = s.index('\n/*CRK-END*/', a)
PEN = r"""/* ===== task CPD (the user, 6 Dec 2026): draw your own Fractal pattern. task CPD 2 (22:21): no tool buttons, everything is on at
   once and subtle: a bright dot on top of each step pulls its height, a faint hairline at its end its length, a small ring where its
   edge ends how round it is (cd 1 with d1..d8 and h1..h8, like Length and Shape); the numbers show only while dragging.
   Draw: draw anything from left to right on the graph (never backwards) and the engine plays exactly that: fd, 128 points over one
   round as hex (0..100), read by crkCore (P.fw, 32 points per step) and by 421Thalamus. Draw again to change it; Reset forgets it. ===== */
const CRKGEO=new WeakMap(),CRKDRAG=new WeakMap();
const CRKPENI='<svg viewBox="0 0 16 16" width="12" height="12" aria-hidden="true" style="vertical-align:-2px;margin-right:4px"><path d="M11.2 2.2l2.6 2.6-7.9 7.9-3.4.8.8-3.4z" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/><path d="M9.6 3.8l2.6 2.6" stroke="currentColor" stroke-width="1.5"/></svg>';
const CRKPENH='Draw anything from left to right: you hear it as you draw. Draw again to change it';
const crkGeo=(h,xr)=>({x0:14,x1:xr-14,y0:24,y1:Math.round(h*.6)});
const crkGD=(o,k,d)=>{const v=o[k];return v!=null&&v!==''&&isFinite(+v)?+v:d};
/* a freehand drawing: 128 levels 0..1, or null */
function crkFdA(s){if(typeof s!=='string'||s.length!==256)return null;const A=[];for(let i=0;i<128;i++){const v=parseInt(s.substr(2*i,2),16);if(!(v>=0))return null;A.push(Math.min(100,v)/100)}return A}
const crkCustom=o=>+o.cd===1||!!crkFdA(o.fd);
/* what the engine plays besides the plain settings: a freehand drawing (fw, 32 points per step, straight lines between the 128 drawn
   points; the same sums in 421Thalamus), else the dragged lengths and shapes per step. Without either the pattern is exactly as before */
function crkPD(o,r){const A=crkFdA(o.fd);if(A){const n=r.n,fw=[];for(let m=0;m<32*n;m++){const u=m*128/(32*n),i=Math.floor(u),f=u-i;fw.push(A[i%128]*(1-f)+A[(i+1)%128]*f)}r.fw=fw;return}
  if(+o.cd!==1)return;const L=crkG(o,'len'),S=crkG(o,'shp');r.dd=[];r.hh=[];for(let i=1;i<=8;i++){r.dd.push(clamp(crkGD(o,'d'+i,L)/100,.02,1));r.hh.push(clamp(crkGD(o,'h'+i,S)/100,0,1))}}
/* the first drag of a length or an edge starts from the dials, so nothing jumps */
function crkPenSeed(o){if(+o.cd===1)return;const L=crkG(o,'len'),S=crkG(o,'shp');for(let i=1;i<=8;i++){o['d'+i]=L;o['h'+i]=S}o.cd=1}
function crkPenSet(o,k){if(k==='pen')o._dpen=!o._dpen}
function crkPenAll(o,k){if(k==='pclr'){o.cd=0;o.fd=''}}
/* the handles of one round, worked out every frame from what is drawn */
function crkHs(B,G){const P=B.pat,n=P.n,H=[];if(P.fw)return H;const pp=Object.assign({},P);pp.esS=B.smS*B.hz;const Pt=new CRKC.Pat(pp),X=ph=>G.x0+ph/n*(G.x1-G.x0),Hh=G.y1-G.y0;
  for(let k=0;k<n;k++){const q=Pt.get(k),j=q.j,L=Math.min(q.L,q.gap),xs=X(q.s),xe=X(q.s+L),yt=G.y1-P.lv[j]*Hh,c={k,j,y:yt,xs,sw:X(q.s+q.gap)-xs,L:xe-xs};
   H.push(Object.assign({t:'len',x:xe},c));if(P.md===0)H.push(Object.assign({t:'rd',x:X(q.s+q.e)},c));H.push(Object.assign({t:'lv',x:(xs+xe)/2},c))}
  return H}
function crkEdSt(st,o,owner,B,h,xr){const G=crkGeo(h,xr),d=CRKDRAG.get(owner);G.hs=crkHs(B,G);CRKGEO.set(owner,G);st.ed=1;st.drw=!!o._dpen;st.hs=G.hs;st.dgo=d||null;st.dg=d?d.t+d.k:''}
/* which handle is under the pointer: the dots first, then a length hairline */
function crkHit(G,x,y){let b=null,bd=10;for(const h of G.hs){if(h.t==='len')continue;const d=Math.hypot(h.x-x,h.y-y);if(d<bd||(d===bd&&h.t==='lv')){bd=d;b=h}}if(b)return b;
  for(const h of G.hs)if(h.t==='len'&&Math.abs(h.x-x)<5&&y>=G.y0-4&&y<=G.y1)return h;return null}
function crkHDrag(o,h,x,y,G){if(h.t==='lv'){o['l'+(h.j+1)]=Math.round(clamp((G.y1-y)/(G.y1-G.y0),0,1)*100);return}crkPenSeed(o);
  if(h.t==='len')o['d'+(h.j+1)]=Math.round(clamp((x-h.xs)/h.sw*100,2,100));else o['h'+(h.j+1)]=Math.round(clamp(h.L>0?(x-h.xs)/(h.L/2):0,0,1)*100)}
/* the drawing as 128 levels over the round; a stroke that starts or ends close to the edges reaches them, outside it is silence */
function crkFdEnc(pts,G){const a=pts[0][0],b=pts[pts.length-1][0],a0=a<G.x0+12?-1e9:a,b0=b>G.x1-12?1e9:b;let s='',k=0;
  for(let i=0;i<128;i++){const x=G.x0+(i/128)*(G.x1-G.x0);let v=0;if(x>=a0&&x<=b0){let y;if(x<=a)y=pts[0][1];else if(x>=b)y=pts[pts.length-1][1];else{while(k<pts.length-2&&pts[k+1][0]<x)k++;const p=pts[k],q=pts[k+1];y=p[1]+(q[1]-p[1])*clamp((x-p[0])/(q[0]-p[0]),0,1)}
   v=Math.round(clamp((G.y1-y)/(G.y1-G.y0),0,1)*100)}s+=(v<16?'0':'')+v.toString(16)}return s}
const crkPos=(cv,ev)=>{const r=cv.getBoundingClientRect(),z=r.width/(cv.clientWidth||r.width)||1;return[(ev.clientX-r.left)/z,(ev.clientY-r.top)/z]};
/* a press on the graph: with Draw on, a freehand stroke (only rightwards); else a handle, if one is under the pointer. One undo step each */
function crkPenDown(e,cv,owner,o,push){const G=CRKGEO.get(owner);if(!G)return false;const[x0,y0]=crkPos(cv,e);let h=null;
  if(!o._dpen){if(crkFdA(o.fd))return false;h=crkHit(G,x0,y0);if(!h)return false}
  e.stopImmediatePropagation();e.preventDefault();pushUndo();const pts=[[x0,y0]];
  const go=ev=>{const[x,y]=crkPos(cv,ev);if(h){crkHDrag(o,h,x,y,G);CRKDRAG.set(owner,{k:h.k,t:h.t})}else{if(x<=pts[pts.length-1][0])return;pts.push([x,y]);o.fd=crkFdEnc(pts,G)}if(push)push();try{paintAll(fxin)}catch(er){}changed(false)};
  const mv=ev=>{ev.preventDefault();go(ev)},up=()=>{removeEventListener('pointermove',mv,true);removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);CRKDRAG.delete(owner);renderFx()};
  addEventListener('pointermove',mv,true);addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true);if(h)go(e);return true}
function crkHover(e){if(e.buttons)return;const cv=e.target.closest&&e.target.closest('canvas.ivz[data-k=crk_main],canvas.viz[data-t=crk]');if(!cv)return;const t=curT();if(!t)return;
  const fx=cv.matches('.viz'),own=fx?t.fx.find(q=>q.id===cv.dataset.id):t.inst;if(!own)return;const o=fx?own.p:own,G=CRKGEO.get(own);if(!G)return;const[x,y]=crkPos(cv,e);
  let c='';if(o._dpen)c='crosshair';else if(!crkFdA(o.fd)){const h=crkHit(G,x,y);c=h?(h.t==='lv'?'ns-resize':'ew-resize'):''}if(cv.style.cursor!==c)cv.style.cursor=c}
/* the instrument's Draw and Reset, in the Kind row */
function crkPenRow(I,B){const on=!!I._dpen;return`<button class="smtg${on?' on':''}" data-ckb="pen" style="margin-left:8px" title="Draw: draw anything from left to right on the graph and it is played as you draw. Without it, drag the dots and lines on the graph">${CRKPENI}Draw</button>`+
  (crkCustom(I)?B('pclr','↺',false,'Forget what was drawn or dragged: the dials set the pattern again'):'')}
/* the effect's buttons (Pattern page) */
const CRKFXB=[['dpen',CRKPENI+'Draw','Draw: draw anything from left to right on the display and it is played as you draw. Without it, drag the dots and lines on the display'],['dclr','Reset','Forget what was drawn or dragged: the dials set the pattern again']];
function crkFxBOk(p,a){return a==='dpen'||(a==='dclr'&&crkCustom(p))}
function crkFxPen(f,a){const p=f.p;if(a==='dpen')crkPenSet(p,'pen');else if(a==='dclr'){pushUndo();crkPenAll(p,'pclr');changed(false)}renderFx()}
/* Draw on: faint step columns behind the drawing */
function crkPenCols(o,X,n,y0,y1){for(let k=0;k<n;k++){const xa=X(k),xb=X(k+1);o.fillStyle=k&1?'rgba(127,231,255,.025)':'rgba(127,231,255,.055)';o.fillRect(xa,y0-4,xb-xa,y1-y0+4)}}
/* the handles: length hairlines faint, round rings small, height dots bright; the number of the one being dragged */
function crkPenPaint(o,st,P,y0,y1,T){const hs=st.hs||[],d=st.dgo;o.save();o.lineWidth=1;
  for(const h of hs)if(h.t==='len'){const on=d&&d.k===h.k&&d.t==='len',xx=Math.round(h.x)+.5;o.strokeStyle='rgba(127,231,255,'+(on?.7:.2)+')';o.beginPath();o.moveTo(xx,y0-4);o.lineTo(xx,y1);o.stroke()}
  for(const h of hs)if(h.t==='rd'){o.strokeStyle='rgba(127,231,255,.65)';o.beginPath();o.arc(h.x,h.y,2.5,0,Math.PI*2);o.stroke()}
  o.fillStyle='#d4faff';for(const h of hs)if(h.t==='lv'){o.beginPath();o.arc(h.x,h.y,3.4,0,Math.PI*2);o.fill()}
  if(d){const h=hs.find(q=>q.k===d.k&&q.t===d.t);if(h){const j=h.j,r=P.hh?P.hh[j]:P.sh,v=d.t==='lv'?Math.round(P.lv[j]*100)+'%':d.t==='len'?'length '+Math.round((P.dd?P.dd[j]:P.d)*100)+'%':r<.02?'sharp':'round '+Math.round(r*100)+'%';
   T(v,h.x,Math.max(y0+8,h.y-8),'#eafdff',9,'center',1)}}
  o.restore()}"""
s = s[:a] + PEN + s[b:]
open(path, 'w', encoding='utf-8').write(s)
print('ok')
