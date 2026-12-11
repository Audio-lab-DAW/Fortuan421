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
/* separate blocks inside one clip lane (Ilja, 11 Dec): an envelope dropped over another splits it; c.envCov[k] entries with by===c.id mark the cover ranges, the rest is the old
   envelope's left and right parts. tlPieces cuts the one dot list at those ranges into independent blocks, each with its own dots, box, bar and line: they never join. */
function tlPieces(c,k){const P=c.env&&c.env[k],L=(c.envCov&&c.envCov[k]||[]).filter(en=>en.by===c.id);if(!P||!P.length||!L.length)return null;const B=tlBox(c,k);
  const own=b=>{for(let i=L.length-1;i>=0;i--)if(b>=L[i].s-1e-6&&b<=L[i].e+1e-6)return i;return -1};
  const cuts=[...new Set([B.s,B.e,...L.flatMap(en=>[en.s,en.e]).filter(x=>x>B.s&&x<B.e)])].sort((a,b)=>a-b),seg=[];
  for(let i=0;i<cuts.length-1;i++){const m=(cuts[i]+cuts[i+1])/2,o=own(m),l=seg[seg.length-1];if(l&&l.o===o)l.e=cuts[i+1];else seg.push({s:cuts[i],e:cuts[i+1],o})}
  const out=seg.map(g=>({s:g.s,e:g.e,o:g.o,pts:[]}));for(const q of P){const o=own(q.b);let t=out.find(g=>g.o===o&&q.b>=g.s-1e-6&&q.b<=g.e+1e-6);if(t)t.pts.push(q)}
  return out.filter(g=>g.pts.length)}
function tlPlay(c,k){const pts=c.env[k],pc=c.envCov&&c.envCov[k]?tlPieces(c,k):null;
  if(pc){const d=ENVDEF[k],r=[];pc.forEach((g,i)=>{const nx=pc[i+1];if(!(i===0&&g.s<=1e-6)&&!(i>0&&g.s-pc[i-1].e<=3e-4))r.push({b:g.s-1e-4,v:d});r.push({b:g.s,v:g.pts[0].v},...g.pts,{b:g.e,v:g.pts[g.pts.length-1].v});if(!(nx&&nx.s-g.e<=3e-4)&&!(i===pc.length-1&&g.e>=c.len-1e-6))r.push({b:g.e+1e-4,v:d})});return r;}
  if(!c.envBox||!c.envBox[k]||!pts.length)return pts;const B=tlBox(c,k);if(B.s<=1e-6&&B.e>=c.len-1e-6)return pts;const d=ENVDEF[k],r=[];
  if(B.s>1e-6)r.push({b:B.s-1e-4,v:d});r.push({b:B.s,v:pts[0].v},...pts);if(B.e<c.len-1e-6)r.push({b:B.e,v:pts[pts.length-1].v},{b:B.e+1e-4,v:d});return r}
/* a clip changed (Ilja, 11 Dec): every place that copies envelopes between clips (linked repeats, same-clip copies, the Automation editor's copies, split, duplicate) also carries the block and the cover pieces,
   so a copy never keeps the old clip's pieces and blocks (they stacked into overlapping envelopes) */
function tlCopyExtra(src,dst,k,sh){sh=sh||0;const R=v=>Math.round((v+sh)*1e6)/1e6,sb=src.envBox&&src.envBox[k],sc=src.envCov&&src.envCov[k];
  if(dst.envCov){delete dst.envCov[k];if(!Object.keys(dst.envCov).length)delete dst.envCov}
  if(sb)(dst.envBox=dst.envBox||{})[k]={s:R(sb.s),e:R(sb.e)};else if(dst.envBox){delete dst.envBox[k];if(!Object.keys(dst.envBox).length)delete dst.envBox}
  if(sc&&sc.length)(dst.envCov=dst.envCov||{})[k]=sc.map(x=>{const y=JSON.parse(JSON.stringify(x));if(y.by===src.id)y.by=dst.id;y.s=R(y.s);y.e=R(y.e);if(y.ob){y.ob.s=R(y.ob.s);y.ob.e=R(y.ob.e)}for(const q of y.dots||[])q.b=R(q.b);if(y.ed&&typeof y.ed.b==='number')y.ed.b=R(y.ed.b);return y})}
/* the clip selection outline is colour aware (Ilja, 11 Dec): the theme's selection colour, unless the clip itself is close to it (a blue clip), then amber, or white when that is close too */
const TLSELM=new Map();
function tlClipSel(col){const base=lkT().sel,key=col+'|'+base;let r=TLSELM.get(key);if(r)return r;
  const rgb=h=>{const m=/^#?([0-9a-f]{6})$/i.exec(h||'');if(!m)return null;const n=parseInt(m[1],16);return[n>>16,n>>8&255,n&255]},dist=(a,b)=>Math.sqrt(2*(a[0]-b[0])**2+4*(a[1]-b[1])**2+3*(a[2]-b[2])**2),cr=rgb(col);let pick=base;
  if(cr){for(const h of[base,'#ffc857','#ffffff']){const q=rgb(h);if(!q||dist(cr,q)>=230){pick=h;break}pick=h}}
  const q=rgb(pick)||[76,141,255];r={c:pick,g:a=>'rgba('+q.join(',')+','+a+')'};if(TLSELM.size>200)TLSELM.clear();TLSELM.set(key,r);return r}
/* the dashed "no automation" line of a clip is drawn only where no envelope block of that lane (of any clip, including a block moved or resized over it) covers the clip */
function tlGaps(t,k,c){const a=c.start,z=c.start+c.len,cv=[];for(const d of t.clips||[]){if(d===c||!d.env||!d.env[k]||!d.env[k].length)continue;const B=tlBox(d,k);cv.push([d.start+B.s,d.start+B.e])}cv.sort((x,y)=>x[0]-y[0]);const o=[];let p=a;for(const[x,y]of cv){if(y<=p)continue;if(x>p)o.push([p,Math.min(x,z)]);p=Math.max(p,y);if(p>=z)break}if(p<z)o.push([p,z]);return o.filter(q=>q[1]-q[0]>1e-6)}
/* end task TLA early */
