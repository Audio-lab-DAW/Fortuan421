/* ===== task PNF 3 (Ilja, 13 Dec 2026 08:47Z): the note light, softer and further. Less highlight, much more reach, and a note
   never lights through another note. Per selected note ("lamp") and neighbour: windowed inverse-square falloff (as in Karis,
   Real Shading in UE4: (1-(d/D)^2)^2 / (1+(d/S)^2)), times the cosine between the edge and the direction to the lamp, summed over
   the lamps and squashed (1-exp) so many lamps add up without burning out. Blocking: one ray per lamp and neighbour, tested against
   the notes of the rows it crosses; a side edge is also blocked by the neighbour standing right before it in its own row.
   The result per note is kept until the view, the notes or the selection change. UI.pnfL3=false = the PNF 2 light. ===== */
function pnfHit(a,x0,x1){if(!a||x1<=x0)return false;for(let i=0;i<a.length;i+=2)if(a[i]<x1&&a[i+1]>x0)return true;return false}
function pnfLitIdx(){const L=PRVL.r;PNF.lr=L;let sig=PR.x+'|'+PR.y+'|'+PR.ppb+'|'+PR.rh+'|'+DSP1.rev+'|'+L.length;for(const q of L)sig+='|'+q[0]+','+q[1]+','+q[2];if(sig===PNF.ls)return;PNF.ls=sig;PNF.lc=new Map();
  const rows=PNF.rows={},o=prClip();if(!o)return;for(const n of o.c.notes){if(n.m)continue;const x=KEYW+(n.s-PR.x)*PR.ppb;(rows[n.p]||(rows[n.p]=[])).push(x,x+Math.max(3,n.l*PR.ppb-1))}}
function pnfLitCalc(x,y,nw){const rh=PR.rh,D=Math.max(420,rh*22),S=Math.max(98,rh*5.6),rows=PNF.rows,rp=Math.round(127-(y-PRUL+PR.y)/rh),rx0=x,rx1=x+nw,ry0=y+1,ry1=y+rh-1,own=rows[rp];
  let T=0,B=0,L=0,R=0,tc=0,bc=0;
  for(const[sx,sy,sw] of PRVL.r){const lx0=sx,lx1=sx+sw,ly0=sy+1,ly1=sy+rh-1,dx=Math.max(0,lx0-rx1,rx0-lx1),dy=Math.max(0,ly0-ry1,ry0-ly1),d=Math.hypot(dx,dy);if(d>=D||d===0)continue;
    const lp=Math.round(127-(sy-PRUL+PR.y)/rh),lcx=sx+sw/2,qx=Math.max(rx0,Math.min(rx1,lcx)),ax=Math.max(lx0,Math.min(lx1,qx));
    /* blocked on the way? */
    if(lp===rp){if(pnfHit(own,Math.min(rx1,lx1)+1,Math.max(rx0,lx0)-1))continue}
    else{const ay=ly0<ry0?ly1:ly0,by=ly0<ry0?ry0:ry1;let bl=false;for(let p=Math.min(lp,rp)+1;p<Math.max(lp,rp);p++){const ym=py(p)+rh/2,t=(ym-ay)/(by-ay),xx=ax+t*(qx-ax);if(pnfHit(rows[p],xx-1,xx+1)){bl=true;break}}if(bl)continue}
    const w=1-(d/D)*(d/D),f=w*w/(1+(d/S)*(d/S));
    if(dy>0){const k=f*dy/d;if(ly0<ry0){T+=k;tc+=k*qx}else{B+=k;bc+=k*qx}}
    if(dx>0){const k=f*dx/d,sp=dy>0?dx*Math.min(1,rh/2/dy):dx;if(lx0<rx0){if(!pnfHit(own,rx0-sp+1,rx0-1))L+=k}else if(!pnfHit(own,rx1+1,rx1+sp-1))R+=k}}
  const A=s=>s>0?.8*(1-Math.exp(-s)):0,E={T:A(T),B:A(B),L:A(L),R:A(R),tc:T?tc/T:0,bc:B?bc/B:0};E.on=E.T>.012||E.B>.012||E.L>.012||E.R>.012;return E}
function pnfLit3(g,x,y,nw){if(PNF.lr!==PRVL.r)pnfLitIdx();const key=x+'|'+y+'|'+nw;let E=PNF.lc.get(key);if(!E){E=pnfLitCalc(x,y,nw);PNF.lc.set(key,E)}if(!E.on)return;
  const B=lfPx(g,x,y+1,nw,PR.rh-2),th=Math.max(1,Math.round(1.5/B.p))*B.p,C='rgba(255,246,216,',W=Math.max(60,PR.rh*4);
  const hz=(a,c,yy)=>{if(a<=.012||B.w<4)return;if(B.w<48){/* a short edge: one flat tone, no gradient object */a*=1-.7*Math.min(1,Math.abs(B.x+B.w/2-c)/W);if(a>.012){g.fillStyle=C+a.toFixed(3)+')';g.fillRect(B.x+1,yy,B.w-2,th)}return}c=Math.max(B.x,Math.min(B.x+B.w,c));const gr=g.createLinearGradient(c-W,0,c+W,0);gr.addColorStop(0,C+(a*.3).toFixed(3)+')');gr.addColorStop(.5,C+a.toFixed(3)+')');gr.addColorStop(1,C+(a*.3).toFixed(3)+')');g.fillStyle=gr;g.fillRect(B.x+1,yy,B.w-2,th)};
  hz(E.T,E.tc,B.y);hz(E.B,E.bc,B.y+B.h-th);if(E.L>.012){g.fillStyle=C+E.L.toFixed(3)+')';g.fillRect(B.x,B.y+1,th,B.h-2)}if(E.R>.012){g.fillStyle=C+E.R.toFixed(3)+')';g.fillRect(B.x+B.w-th,B.y+1,th,B.h-2)}}
/* ===== end task PNF 3 ===== */
