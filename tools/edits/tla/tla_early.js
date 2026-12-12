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
/* the clip selection outline is colour aware (Ilja, 11 Dec): the theme's selection colour, unless the clip itself is close to it (a blue clip), then amber, or white when that is close too */
const TLSELM=new Map();
function tlClipSel(col){const base=lkT().sel,key=col+'|'+base;let r=TLSELM.get(key);if(r)return r;
  const rgb=h=>{const m=/^#?([0-9a-f]{6})$/i.exec(h||'');if(!m)return null;const n=parseInt(m[1],16);return[n>>16,n>>8&255,n&255]},dist=(a,b)=>Math.sqrt(2*(a[0]-b[0])**2+4*(a[1]-b[1])**2+3*(a[2]-b[2])**2),cr=rgb(col);let pick=base;
  if(cr){for(const h of[base,'#ffc857','#ffffff']){const q=rgb(h);if(!q||dist(cr,q)>=230){pick=h;break}pick=h}}
  const q=rgb(pick)||[76,141,255];r={c:pick,g:a=>'rgba('+q.join(',')+','+a+')'};if(TLSELM.size>200)TLSELM.clear();TLSELM.set(key,r);return r}
/* ===== envelope layers (task TLA, 12 Dec 2026): ONE model for every clip envelope =====
   c.envL[k] = [{id, z, pts, s?, e?}]: the layers of one clip's lane. pts = ALL dots of the layer (clip-local beats); s/e = its window when it was moved or resized
   by hand (no s/e = the whole clip, following the clip's length). A lane (one track, one parameter) shows and plays, at every moment, only the layer with the highest z
   whose window is there (same z: the clip that starts later). Nothing is ever deleted by covering, cutting or shrinking: the hidden part returns when the cover leaves.
   Everything else is DERIVED by tlLane after every change and never edited as a source of truth:
     c.env[k]    = the visible dots (what the old code draws, drags and plays), with an edge dot {x:1} where a hidden dot continues past a cut,
     c.envBox[k] = the span of the visible pieces, tlPieces / tlDraw / tlPlay / tlGaps = the visible pieces.
   Old code still edits c.env[k]; tlBack writes those edits back into the layers (by dot identity, new dots by position). Layer-aware code edits c.envL and calls tlDirty.
   Rules that hold after tlNormAll: (1) no two visible pieces of a lane overlap; (2) every visible dot belongs to exactly one layer; (3) what is drawn is what plays;
   (4) hidden dots are kept; (5) layer ids are unique; (6) dots are in time order. See docs/envelope-layers.md. */
const TLVR=new WeakMap(),TLVT=new WeakMap(),TLVO=new WeakMap();
const tlLW=(c,L)=>L.s==null?{s:0,e:c.len}:{s:L.s,e:L.e};
function tlLid(){return'L'+Math.random().toString(36).slice(2,10)}
function tlTopZ(){let z=0;for(const t of S.tracks)for(const c of t.clips||[])for(const k in c.envL||{})for(const L of c.envL[k])if(L.z>z)z=L.z;return z+1}
function tlSetW(c,L,s,e){if(Math.abs(s)<=1e-6&&Math.abs(e-c.len)<=1e-6){delete L.s;delete L.e}else{L.s=s;L.e=e}}
function tlGeo(t){const C=t.clips||[];let h=C.length;for(let i=0;i<C.length;i++){const c=C[i];h+=(c.start*131.7+c.len*17.3+1)*(i+1)}return h}
function tlStale(t,K){const C=t.clips||[];return!K||K.g!==tlGeo(t)||K.f!==C[0]||K.l!==C[C.length-1]}
function tlDirty(c,k){const R=TLVR.get(c);if(R&&R[k])R[k].L=null}
function tlLaneP(t,k){const T=TLVT.get(t);return T&&T[k]?T[k].P:[]}
/* old code changed c.env[k]: put the change into the layers. 0 = nothing changed, 1 = the lane must be worked out again, -1 = not now (soft: called while drawing) */
function tlBack(t,c,k,soft){const R=TLVR.get(c),r=R&&R[k],F=c.env&&c.env[k],LL=c.envL&&c.envL[k];
  if(!LL||!LL.length){if(LL)delete c.envL[k];if(r)return 1;if(!Array.isArray(F)||!F.length)return 0;if(soft&&c.envLoop&&+c.envLoop[k]>0)return -1;
    const pts=F.filter(q=>q&&typeof q.b==='number');for(const q of pts)delete q.x;pts.sort((a,z)=>a.b-z.b);const B=c.envBox&&c.envBox[k],L={id:tlLid(),z:tlTopZ(),pts};let s=B?B.s:0,e=B?B.e:c.len;for(const q of pts){if(q.b<s)s=q.b;if(q.b>e)e=q.b}tlSetW(c,L,s,e);(c.envL=c.envL||{})[k]=[L];return 1}
  if(!r||r.L!==LL)return 1;
  if(!Array.isArray(F)||(F!==r.flat&&!F.length)){if(soft)return -1;delete c.envL[k];return 1}
  if(F!==r.flat&&soft)return -1;
  let same=F===r.flat&&F.length===r.vis.length;if(same)for(let i=0;i<F.length;i++){const q=F[i];if(q!==r.vis[i]||q.b!==r.b[i]||q.v!==r.v[i]){same=false;break}}
  if(same)return r.stale?1:0;
  const isV=q=>{for(const u of r.RV)if(Math.abs(u.b-q.b)<1e-9&&Math.abs(u.v-q.v)<1e-9)return true;return false},NF=[];
  for(const q of F){if(!q||typeof q.b!=='number'||(!r.own.has(q)&&isV(q)))continue;if(q.x)delete q.x;NF.push(q)}
  const keep=new Set(NF),touched=new Set(),pcs=r.pieces.map(p=>({s:p.s,e:p.e,L:p.lay})),LP=tlLaneP(t,k);
  for(const L of LL){const n=L.pts.length;L.pts=L.pts.filter(q=>!r.own.has(q)||keep.has(q));if(L.pts.length!==n)touched.add(L)}
  for(const q of NF){const L=r.own.get(q);
    if(L&&LL.includes(L)){const W=tlLW(c,L);if(q.b<W.s-1e-6||q.b>W.e+1e-6)tlSetW(c,L,Math.min(W.s,q.b),Math.max(W.e,q.b));touched.add(L);continue}
    let p=pcs.find(g=>q.b>=g.s-1e-6&&q.b<=g.e+1e-6);
    if(!p){/* a dot where this clip shows nothing: it joins the nearest own block when nothing lies between, else it starts a new block on top */
      const ab=c.start+q.b;let best=null,bd=1e18;for(const g of pcs){const d=q.b<g.s?g.s-q.b:q.b-g.e;if(d<bd){bd=d;best=g}}
      if(best){const x0=q.b<best.s?ab:c.start+best.e,x1=q.b<best.s?c.start+best.s:ab;
        if(!LP.some(g=>!(g.c===c&&g.L===best.L)&&g.ae>x0+1e-6&&g.as<x1-1e-6)&&!pcs.some(g=>g!==best&&c.start+g.e>x0+1e-6&&c.start+g.s<x1-1e-6)){const W=tlLW(c,best.L);tlSetW(c,best.L,Math.min(W.s,q.b),Math.max(W.e,q.b));best.s=Math.min(best.s,q.b);best.e=Math.max(best.e,q.b);p=best}}
      if(!p){const fp=LP.find(g=>g.c!==c&&ab>=g.as-1e-6&&ab<=g.ae+1e-6);let s=0,e=c.len;
        if(fp){s=Math.max(0,fp.as-c.start);e=Math.min(c.len,fp.ae-c.start)}else{for(const g of LP){if(g.ae<=ab+1e-6)s=Math.max(s,g.ae-c.start);else if(g.as>=ab-1e-6)e=Math.min(e,g.as-c.start)}for(const g of pcs){if(g.e<=q.b+1e-6)s=Math.max(s,g.e);else if(g.s>=q.b-1e-6)e=Math.min(e,g.s)}}
        s=Math.min(s,q.b);e=Math.max(e,q.b);if(e-s<.25)e=s+.25;const L2={id:tlLid(),z:tlTopZ(),pts:[]};tlSetW(c,L2,s,e);LL.push(L2);p={s,e,L:L2};pcs.push(p)}}
    p.L.pts.push(q);r.own.set(q,p.L);touched.add(p.L)}
  for(let i=LL.length-1;i>=0;i--){const L=LL[i];if(!L.pts.length)LL.splice(i,1);else if(touched.has(L))L.pts.sort((a,z)=>a.b-z.b)}
  r.vis=F.slice();r.b=F.map(q=>q.b);r.v=F.map(q=>q.v);r.flat=F;r.stale=true;if(!LL.length)delete c.envL[k];return 1}
/* work out one lane: the visible pieces of every layer (higher z wins), then each clip's derived dots, span and record */
function tlLane(t,k){const A=[],E=1e-6,def=ENVDEF[k],T=TLVT.get(t)||{},OLD=T[k]&&T[k].vc||new Map(),vc=new Map();let ch=false;
  for(const c of t.clips||[]){TLVO.set(c,t);const LL=c.envL&&c.envL[k];if(!LL)continue;LL.forEach((L,i)=>{const W=tlLW(c,L);if(W.e>W.s+E&&L.pts.length)A.push({c,L,i,as:c.start+W.s,ae:c.start+W.e})})}
  A.sort((a,b)=>a.L.z-b.L.z||a.c.start-b.c.start||a.i-b.i);const P=[];
  for(let i=0;i<A.length;i++){const a=A[i];let iv=[[a.as,a.ae]];for(let j=i+1;j<A.length&&iv.length;j++){const h=A[j],n=[];for(const[x,y]of iv){if(h.ae<=x+E||h.as>=y-E){n.push([x,y]);continue}if(h.as>x+E)n.push([x,h.as]);if(h.ae<y-E)n.push([h.ae,y])}iv=n}
    for(const[x,y]of iv)if(y-x>E)P.push({c:a.c,L:a.L,as:x,ae:y,s:x-a.c.start,e:y-a.c.start,pts:null})}
  P.sort((a,b)=>a.as-b.as);const by=new Map();
  for(const p of P){const L=p.L,pts=L.pts.filter(q=>q.b>=p.s-E&&q.b<=p.e+E);
    const vd=(b,cv)=>{const v=envAt(L.pts,b,def),key=p.c.id+'|'+L.id+'|'+b.toFixed(6)+'|'+v.toFixed(6);let o=OLD.get(key);if(!o||L.pts.includes(o))o={b,v};o.b=b;o.v=v;o.x=1;if(cv)o.c=cv;else delete o.c;vc.set(key,o);return o};
    if(L.pts[0].b<p.s-E&&!(pts.length&&pts[0].b<=p.s+E)){let pr=null;for(const q of L.pts){if(q.b<p.s-E)pr=q;else break}pts.unshift(vd(p.s,pr&&!pr.s&&pr.c?pr.c:0))}
    if(L.pts[L.pts.length-1].b>p.e+E&&!(pts.length&&pts[pts.length-1].b>=p.e-E))pts.push(vd(p.e,0));
    p.pts=pts;(by.get(p.c)||by.set(p.c,[]).get(p.c)).push(p)}
  for(const c of t.clips||[]){const LL=c.envL&&c.envL[k],R=TLVR.get(c)||{},r0=R[k];
    if(!LL){if(r0){if(c.env&&Array.isArray(c.env[k])&&c.env[k]===r0.flat){c.env[k].length=0;delete c.env[k]}tlSetBox(c,k,null);delete R[k];ch=true}continue}
    const pc=by.get(c)||[],flat=[];for(const p of pc)for(const q of p.pts)flat.push(q);const env=c.env=c.env||{};let F=env[k];
    let same=Array.isArray(F)&&F.length===flat.length;if(same)for(let i=0;i<flat.length;i++)if(F[i]!==flat[i]){same=false;break}
    if(!same){if(Array.isArray(F)){F.length=0;for(const q of flat)F.push(q)}else F=env[k]=flat;ch=true}
    if(pc.length)tlSetBox(c,k,{s:pc[0].s,e:pc[pc.length-1].e});else tlSetBox(c,k,null);
    const own=new Map(),RV=[];for(const p of pc)for(const q of p.pts){if(q.x)RV.push({b:q.b,v:q.v});else own.set(q,p.L)}
    if(!r0||r0.pieces.length!==pc.length||r0.pieces.some((p,i)=>p.lay!==pc[i].L||Math.abs(p.s-pc[i].s)>E||Math.abs(p.e-pc[i].e)>E))ch=true;
    R[k]={L:LL,flat:F,vis:F.slice(),b:F.map(q=>q.b),v:F.map(q=>q.v),own,RV,pieces:pc.map(p=>({s:p.s,e:p.e,o:p.L.id,lay:p.L,pts:p.pts}))};TLVR.set(c,R)}
  {const C=t.clips||[];T[k]={g:tlGeo(t),f:C[0],l:C[C.length-1],P,vc}}TLVT.set(t,T);return ch}
/* THE normalise step: runs before and after every change (the changed() wrapper), and on demand; returns how many lanes changed */
function tlNormAll(){let n=0;const seen=new Set();
  for(const t of S.tracks){const ks=new Set(),C=t.clips||[];
    for(const c of C){TLVO.set(c,t);if(c.envCov)delete c.envCov;if(c.envFull)delete c.envFull;for(const k in c.env||{})if(!k.startsWith('p:'))ks.add(k);
      for(const k in c.envL||{}){ks.add(k);for(const L of c.envL[k]){if(seen.has(L.id))L.id=tlLid();seen.add(L.id)}}if(c.envL&&!Object.keys(c.envL).length)delete c.envL}
    const T=TLVT.get(t)||{};for(const k in T)ks.add(k);
    for(const k of ks){let d=tlStale(t,T[k]);for(const c of C)if(tlBack(t,c,k))d=true;if(d&&tlLane(t,k)){n++;try{uvATouch(k,t)}catch(e){}}}}
  return n}
/* while drawing: a lane whose clips moved or changed length since it was worked out (a clip being dragged) is worked out again first */
function tlSoft(t,k){for(const c of t.clips||[])if(tlBack(t,c,k,true)<0)return;tlLane(t,k)}
function tlFresh(t,k){const T=TLVT.get(t);if(tlStale(t,T&&T[k]))tlSoft(t,k)}
function tlPieces(c,k){const R=TLVR.get(c),r=R&&R[k];return r&&r.pieces.length>1?r.pieces:null}
function tlPlay(c,k){let t=TLVO.get(c);if(!t||!TLVT.get(t)||!TLVT.get(t)[k]){try{tlNormAll()}catch(e){}t=TLVO.get(c)}const own=c.env&&c.env[k]||[];if(!t)return own;
  const a=c.start,z=a+c.len,P=tlLaneP(t,k).filter(p=>p.ae>a+1e-6&&p.as<z-1e-6&&p.pts.length&&!(p.c.envOff&&p.c.envOff[k]));if(!P.length)return[];
  if(P.length===1&&P[0].c===c&&P[0].as<=a+1e-6&&P[0].ae>=z-1e-6)return P[0].pts;const d=ENVDEF[k],r=[];
  P.forEach((g,i)=>{const s=g.as-a,e=g.ae-a,sh=g.c.start-a,pv=P[i-1],nx=P[i+1],pts=g.pts;if(!(i===0&&s<=1e-6)&&!(pv&&g.as-pv.ae<=3e-4))r.push({b:s-1e-4,v:d});
    r.push({b:s,v:pts[0].v});for(const q of pts)r.push(sh?Object.assign({},q,{b:q.b+sh}):q);r.push({b:e,v:pts[pts.length-1].v});if(!(nx&&nx.as-g.ae<=3e-4)&&!(i===P.length-1&&e>=c.len-1e-6))r.push({b:e+1e-4,v:d})});return r}
/* the parameters a clip plays: its own envelopes and any block of another clip of its track that lies over it */
function tlKeys(c){const ks=new Set(Object.keys(c.env||{})),t=TLVO.get(c),T=t&&TLVT.get(t);if(T){const a=c.start,z=a+c.len;for(const k in T)if(!ks.has(k)&&T[k].P.some(p=>p.c!==c&&p.ae>a+1e-6&&p.as<z-1e-6))ks.add(k)}return[...ks]}
/* a clip changed: every place that copies envelopes between clips (linked repeats, same-clip copies, the Automation editor's copies) copies the layers too */
function tlCopyExtra(src,dst,k,sh){sh=sh||0;const R=v=>Math.round((v+sh)*1e6)/1e6,t=TLVO.get(src);if(t)tlBack(t,src,k);const SL=src.envL&&src.envL[k],DL=dst.envL&&dst.envL[k]||[];
  if(!SL||!SL.length){if(dst.envL)delete dst.envL[k];tlDirty(dst,k);return}
  (dst.envL=dst.envL||{})[k]=SL.map((L,i)=>{const o={id:DL[i]?DL[i].id:tlLid(),z:L.z,pts:L.pts.map(q=>Object.assign({},q,{b:R(q.b)}))};if(L.s!=null){o.s=R(L.s);o.e=R(L.e)}return o})}
/* what linked clips compare: the layers themselves (all dots and windows), not the visible dots, which differ with what happens to lie over each copy */
function tlLinkPts(c,k){const t=TLVO.get(c);if(t)tlBack(t,c,k);const LL=c.envL&&c.envL[k];if(!LL||!LL.length)return c.env[k];const o=[];for(const L of LL){o.push({b:L.s==null?0:L.s,v:-1,w:L.s==null?-1:L.e-L.s});for(const q of L.pts)o.push(q)}return o}
/* clip operations that move or scale envelope time */
function tlSplit(c,c2,loc){const o=c.envL;if(!o){delete c2.envL;return}const full=loc+c2.len,n1={},n2={};
  for(const k in o)for(const L of o[k]){const W=L.s==null?{s:0,e:full}:{s:L.s,e:L.e};
    if(W.s<loc-1e-6){const a={id:L.id,z:L.z,pts:L.pts.map(q=>Object.assign({},q))};tlSetW(c,a,W.s,L.s==null?loc:Math.min(W.e,loc));(n1[k]=n1[k]||[]).push(a)}
    if(W.e>loc+1e-6){const b={id:tlLid(),z:L.z,pts:L.pts.map(q=>Object.assign({},q,{b:q.b-loc}))};tlSetW(c2,b,Math.max(W.s,loc)-loc,L.s==null?c2.len:W.e-loc);(n2[k]=n2[k]||[]).push(b)}}
  c.envL=n1;c2.envL=n2;for(const k in o){if(c.env&&c.env[k])c.env[k]=[];if(c2.env&&c2.env[k])c2.env[k]=[]}}
function tlTrimL(c,ad,sh){if(ad.tl0===undefined)ad.tl0=c.envL?JSON.stringify(c.envL):null;
  if(!ad.tl0){for(const k in ad.env0)c.env[k]=ad.env0[k].map(q=>Object.assign({},q,{b:q.b-sh})).filter(q=>q.b>=0&&q.b<=c.len);return}
  const o=JSON.parse(ad.tl0);for(const k in o)for(const L of o[k]){for(const q of L.pts)q.b-=sh;if(L.s!=null){L.s-=sh;L.e-=sh}}c.envL=o;try{tlNormAll()}catch(e){}}
function tlScale(c,o,f){if(!o.envL){delete c.envL;return}const n=JSON.parse(JSON.stringify(o.envL));for(const k in n)for(const L of n[k]){for(const q of L.pts)q.b*=f;if(L.s!=null){L.s*=f;L.e*=f}}c.envL=n}
function tlBpm(c,r){for(const k in c.envL||{}){const vis=new Set(c.env&&c.env[k]||[]);for(const L of c.envL[k]){for(const q of L.pts)if(!vis.has(q))q.b*=r;if(L.s!=null){L.s*=r;L.e*=r}}tlDirty(c,k)}}
/* the dashed "no automation" line of a clip is drawn only where no visible block of that lane lies */
function tlGaps(t,k,c){tlFresh(t,k);const a=c.start,z=c.start+c.len,o=[];let p=a;for(const g of tlLaneP(t,k)){if(g.ae<=p)continue;if(g.as>=z)break;if(g.as>p)o.push([p,Math.min(g.as,z)]);p=Math.max(p,g.ae);if(p>=z)break}if(p<z)o.push([p,z]);return o.filter(q=>q[1]-q[0]>1e-6)}
/* end task TLA early */
