# task PNP: freehand paint with the pencil on parameter lanes (idempotent). usage: pnp_edit.py index.html
import sys
p=sys.argv[1];s=open(p,encoding='utf-8').read()
if 'task PNP' in s: print('already');sys.exit(0)
blk=r'''/* task PNP (13 Dec 2026): press on empty space of a parameter lane and slide = freehand paint. Dots under the slide are overwritten, new dots follow the pointer (one every ~4 px), Simplify thins them on release. One undo step per slide (pushUndo ran at pointerdown). A click without sliding still adds one dot. UI.pnPaint=false = old single-dot behaviour. */
let PNP=null;
function pnpStart(H,x,y,e){PNP={id:H.id,top:H.LA.top,x0:x,y0:y,mv:false,lb:0,lv:0,lo:1e9,hi:-1e9,e}}
function pnpAt(x,y){return{b:Math.max(0,V.x+(x-X0)/V.ppb),v:clamp(1-(y-PNP.top-3)/(LH-6),0,1)}}
function pnpPut(a,z){const L=S.pauto[PNP.id]||(S.pauto[PNP.id]=[]),lo=Math.min(a.b,z.b),hi=Math.max(a.b,z.b),n=Math.max(1,Math.ceil(Math.abs(z.b-a.b)*V.ppb/4)),N=[];
  for(let i=0;i<=n;i++){const t=i/n;N.push({b:a.b+(z.b-a.b)*t,v:a.v+(z.v-a.v)*t})}
  const keep=L.filter(q=>q.b<lo||q.b>hi);if(PSEL.set.size)for(const q of L)if(q.b>=lo&&q.b<=hi)PSEL.set.delete(q);
  const R=keep.concat(N);R.sort((p1,p2)=>p1.b-p2.b);L.length=0;for(const q of R)L.push(q);PNP.lo=Math.min(PNP.lo,lo);PNP.hi=Math.max(PNP.hi,hi)}
addEventListener('pointermove',e=>{if(!PNP)return;const{x,y}=arrPt(e);if(!PNP.mv){if(Math.hypot(x-PNP.x0,y-PNP.y0)<3)return;PNP.mv=true;const s0=pnpAt(PNP.x0,PNP.y0);PNP.lb=s0.b;PNP.lv=s0.v}
  const c=pnpAt(x,y);pnpPut({b:PNP.lb,v:PNP.lv},c);PNP.lb=c.b;PNP.lv=c.v;paPrev(PNP.id,c.v);dirty=true});
addEventListener('pointerup',()=>{if(!PNP)return;const P=PNP;PNP=null;
  if(!P.mv){const L=S.pauto[P.id]||(S.pauto[P.id]=[]),q={b:Math.max(0,uvSnapB(V.x+(P.x0-X0)/V.ppb,P.e)),v:clamp(1-(P.y0-P.top-3)/(LH-6),0,1)};L.push(q);L.sort((a,z)=>a.b-z.b);PSEL.id=P.id;PSEL.ids=null;PSEL.set=new Set([q]);paPrev(P.id,q.v)}
  else if(UI.asmRec!==false){try{asmLane(P.id,P.lo-1e-4,P.hi+1e-4,asmTol(UI.asmAmt??50))}catch(err){console.error('task PNP',err)}}
  dirty=true;changed(false)});
'''
a="arr.addEventListener('pointerdown',e=>{if(e.button!==0)return;const{x,y}=arrPt(e);const H=paHit(x,y);if(!H){if(PSEL.set.size"
assert s.count(a)==1
s=s.replace(a,blk+a)
b="  if(!q){q={b:Math.max(0,uvSnapB("
assert s.count(b)==1
s=s.replace(b,"  if(!q&&UI.pnPaint!==false){pnpStart(H,x,y,e);dirty=true;return}\n"+b)
open(p,'w',encoding='utf-8').write(s)
