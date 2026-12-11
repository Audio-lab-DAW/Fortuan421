/* task TLA (10 Dec 2026): segment shapes. A point's s = the shape of the segment that starts at it: h hold, sc S-curve, st stairs, sn sine, pu pulse;
   its c (-1..1) then sets the steepness or how many steps / waves. Points without s bend with crvF as before. tlBake turns shaped segments into plain
   points for 421Thalamus, so the engine and its format stay unchanged. */
const TLSH={h:'Hold',sc:'S-curve',st:'Stairs',sn:'Sine wave',pu:'Pulse'};
const tlK=c=>2+Math.round(((+c||0)+1)*3.5),tlNs=c=>2+Math.round(((+c||0)+1)*3);
function tlShape(t,s,c){t=t<0?0:t>1?1:t;c=+c||0;
  if(s==='h')return t<1?0:1;
  if(s==='sc'){const p=1.2+(c+1)*2.5,x=Math.pow(t,p);return x/(x+Math.pow(1-t,p))}
  if(s==='st'){const n=tlNs(c);return t>=1?1:Math.min(1,Math.floor(t*n)/(n-1))}
  if(s==='sn')return .5-.5*Math.cos(Math.PI*(2*tlK(c)-1)*t);
  if(s==='pu'){const x=t*(2*tlK(c)-1)/2;return t>=1?1:(x-Math.floor(x))<.5?0:1}
  return crvF(t,c)}
const tlF=(t,a)=>a.s?tlShape(t,a.s,a.c):crvF(t,a.c);
const tlN=w=>Math.max(14,Math.min(600,Math.ceil(Math.abs(w)/1.5)));
/* the jumps of a stepped shape, as 0..1 positions in the segment */
function tlEdges(s,c){const r=[];if(s==='st'){const n=tlNs(c);for(let j=1;j<n;j++)r.push(j/n)}else if(s==='pu'){const m=2*tlK(c)-1;for(let j=1;j<m;j++)r.push(j/m)}return r}
function tlBake(P){if(!P||!P.some(q=>q&&q.s))return P;const r=[];
  for(let i=0;i<P.length;i++){const a=P[i],z=P[i+1];if(!a.s||!z){r.push(a);continue}r.push({b:a.b,v:a.v});const L=z.b-a.b;if(L<=1e-9)continue;const at=t=>a.v+(z.v-a.v)*tlShape(t,a.s,a.c);
    if(a.s==='sc'||a.s==='sn'){const n=a.s==='sn'?Math.min(1024,24*tlK(a.c)):32;for(let k=1;k<n;k++)r.push({b:a.b+L*k/n,v:at(k/n)})}
    else{const e=Math.min(1e-3,L/1e4);for(const t of tlEdges(a.s,a.c)){r.push({b:a.b+L*t-e,v:at(t-1e-9)});r.push({b:a.b+L*t,v:at(t)})}r.push({b:z.b-e,v:at(1-1e-9)})}}
  return r}

/* envelope blocks (task TLA, FL style): c.envBox[k]={s,e} clip-local, may reach past the clip; default the whole clip; always covers its dots.
   tlPlay = what the clip chain plays: inside the block the envelope, outside it the parameter's neutral value (the block is the automation). */
function tlBox(c,k){const pts=c.env&&c.env[k];if(!pts||!pts.length)return null;const B=c.envBox&&c.envBox[k];let s=B?B.s:0,e=B?B.e:c.len;for(const q of pts){if(q.b<s)s=q.b;if(q.b>e)e=q.b}return{s,e:Math.max(e,s+1e-6)}}
function tlSetBox(c,k,B){if(B&&(B.s<-1e-6||B.s>1e-6||B.e<c.len-1e-6||B.e>c.len+1e-6)){(c.envBox=c.envBox||{})[k]={s:B.s,e:B.e}}else if(c.envBox){delete c.envBox[k];if(!Object.keys(c.envBox).length)delete c.envBox}}
/* clip envelope lanes keep their values below the 10 px title bar (Ilja, 11 Dec): 11 px of the lane are not used for values */
function tlD(k){return typeof k==='string'&&k!=='+'&&!k.startsWith('p:')&&!k.startsWith('tk:')?11:0}
function tlPlay(c,k){const pts=c.env[k];if(!c.envBox||!c.envBox[k]||!pts.length)return pts;const B=tlBox(c,k);if(B.s<=1e-6&&B.e>=c.len-1e-6)return pts;const d=ENVDEF[k],r=[];
  if(B.s>1e-6)r.push({b:B.s-1e-4,v:d});r.push({b:B.s,v:pts[0].v},...pts);if(B.e<c.len-1e-6)r.push({b:B.e,v:pts[pts.length-1].v},{b:B.e+1e-4,v:d});return r}
