/* ===== task ASM (10 Dec 2026, Ilja): fewer automation dots, bent lines, and the pencil on every automation lane.
   Simplifier: greedy "longest segment that fits" with the lanes' own bend per segment (c, crvF; 421Thalamus reads the same c), so
   no format or engine change. From each kept point the next kept point is the furthest one where one bent segment stays inside the
   tolerance at every original point (and inside the old bends); jumps are kept. Runs (1) 0.7 s after a recorded knob gesture on the
   part just recorded (UI.asmRec=false = off), (2) in the Automation editor (pencil on parameter lanes: shapes + Simplify with an
   Amount and a preview), (3) on the clip Envelope editor's sine, swell and ramp shapes. Amount a: tolerance 0.001*100^(a/100) of the
   knob's range (50 = 1%). Report: /mnt/project-files/research/reports/automation-simplify.md. Names: asm prefix, ASM. ===== */
const ASM={w:null,rec:new Map(),cur:null};
const asmTol=a=>.001*Math.pow(100,clamp(+a,0,100)/100);
function asmErr(S,i,j,c){const a=S[i],z=S[j],d=z.b-a.b,dv=z.v-a.v;let m=0,w=i;if(d<=1e-9)return[0,i];for(let k=i+1;k<j;k++){const e=Math.abs(a.v+dv*crvF((S[k].b-a.b)/d,c)-S[k].v);if(e>m){m=e;w=k}}return[m,w]}
function asmSeg(S,i,j,tol){const r0=asmErr(S,i,j,0);if(r0[0]<=tol||Math.abs(S[j].v-S[i].v)<1e-6)return{c:0,e:r0[0]};
  let lo=-1,hi=1;const g=.618034,f=c=>asmErr(S,i,j,c)[0];let x1=hi-g*(hi-lo),x2=lo+g*(hi-lo),f1=f(x1),f2=f(x2);
  for(let n=0;n<22;n++){if(f1<f2){hi=x2;x2=x1;f2=f1;x1=hi-g*(hi-lo);f1=f(x1)}else{lo=x1;x1=x2;f1=f2;x2=lo+g*(hi-lo);f2=f(x2)}}
  const c=Math.round((lo+hi)*500)/1000,e=f(c);return e<r0[0]?{c,e}:{c:0,e:r0[0]}}
/* P sorted by b; returns new points (first and last keep their place and value) */
function asmFit(P,tol){if(!P||P.length<3)return(P||[]).map(q=>({...q}));const S=[],K=[];
  for(let i=0;i<P.length;i++){const q=P[i],z=P[i+1];S.push({b:q.b,v:q.v});K.push(1);if(q.c&&z&&z.b-q.b>1e-9)for(const t of[.25,.5,.75]){S.push({b:q.b+(z.b-q.b)*t,v:q.v+(z.v-q.v)*crvF(t,q.c)});K.push(0)}}
  const keep=new Set([0,S.length-1]);for(let i=1;i<S.length;i++)if(S[i].b-S[i-1].b<1e-7){keep.add(i-1);keep.add(i)}
  for(let i=3000;i<S.length-1;i+=3000){let j=i;while(j<S.length-1&&!K[j])j++;keep.add(j)}
  const F=[...keep].sort((a,z)=>a-z),out=[];
  for(let f=0;f<F.length-1;f++){let i=F[f];const end=F[f+1];
    while(i<end){let good=i+1,gr=asmSeg(S,i,good,tol),step=1,bad=-1;
      for(;;){let j=Math.min(end,good+step);while(j<end&&!K[j])j++;if(j<=good)break;const r=asmSeg(S,i,j,tol);if(r.e<=tol){good=j;gr=r;if(j===end)break;step*=2}else{bad=j;break}}
      if(bad>0){let lo=good,hi=bad;while(hi-lo>1){let m=(lo+hi)>>1;while(m<hi&&!K[m])m++;if(m>=hi)break;const r=asmSeg(S,i,m,tol);if(r.e<=tol){lo=m;gr=r}else hi=m}good=lo}
      const q={b:S[i].b,v:S[i].v};if(gr.c)q.c=gr.c;out.push(q);i=good}}
  const L=P[P.length-1];out.push({b:L.b,v:L.v,...(L.c?{c:L.c}:{})});return out}
/* simplify a lane between a and b in place; the points just outside are kept as fixed ends, so nothing outside moves */
function asmLane(id,a,b,tol,A){const L=A||(S.pauto&&S.pauto[id]);if(!L||L.length<3)return{n0:L?L.length:0,n1:L?L.length:0};const e=1e-6;
  let i0=L.findIndex(q=>q.b>=a-e);if(i0<0)return{n0:L.length,n1:L.length};let i1=i0;while(i1+1<L.length&&L[i1+1].b<=b+e)i1++;
  i0=Math.max(0,i0-1);i1=Math.min(L.length-1,i1+1);if(i1-i0<2)return{n0:L.length,n1:L.length};
  const R=asmFit(L.slice(i0,i1+1),tol),n0=L.length;L.splice(i0,i1-i0+1,...R);if(A)return{n0,n1:L.length};const t=paOwner(id);uvATouch('p:'+id,t);dirty=true;return{n0,n1:L.length}}
/* (1) after a recorded gesture */
{const _p=paRec;paRec=function(id,n,now){const r=_p.apply(this,arguments);try{if(UI.asmRec!==false){const b=curDisp();let s=ASM.rec.get(id);if(!s){s={a:b,b,tm:0};ASM.rec.set(id,s)}s.a=Math.min(s.a,b);s.b=Math.max(s.b,b);clearTimeout(s.tm);
  s.tm=setTimeout(()=>{ASM.rec.delete(id);try{const r2=asmLane(id,s.a,s.b,asmTol(UI.asmAmt??50));if(r2.n1<r2.n0){changed(false);if(ASM.w&&ASM.w.id===id&&!ASM.w.dirty)asmRender()}}catch(e){console.error('task ASM rec',e)}},700)}}catch(e){console.error('task ASM',e)}return r};try{Object.defineProperty(paRec,'name',{value:'paRec'})}catch(e){}}
/* (3) the clip Envelope editor's smooth shapes come out as few bent points */
{const _g=envGen;envGen=function(c,k,o){const r=_g.apply(this,arguments);try{if(UI.asmShape!==false&&o&&/^(sine|swell|ramp_up|ramp_down)$/.test(o.shape)&&c.env&&c.env[k]&&c.env[k].length>2)c.env[k]=asmFit(c.env[k],.004)}catch(e){console.error('task ASM shape',e)}return r}}
/* (2) the Automation editor (task ASM3, 10 Dec 2026): ONE editor for parameter lanes (p:) and the clip's envelope lanes (vol, pan, cut, res).
   Everything is live: each control writes into the lane at once; X / Esc puts the lane back as it was, "Apply to range" keeps it and closes.
   Tab "Editor": range, view, range tools (reverse, flip, scale, offset, tilt, ramp), Simplify amount, saved shapes (UI.asmSaved).
   Tab "Shape generator": shape, length in bars, cycles per bar (tempo-synced), depth, centre, phase, curve. Windows fit their content (no scrolling). */
const asmCl=a=>a.map(q=>({...q}));
const asmCol=W=>dsAutoCol(W.ec?W.ek:'p:'+W.id),asmDef=W=>W.ec?ENVDEF[W.ek]:uvADef(W.id),asmLbl=W=>W.ec?ENVNAME[W.ek]+' · '+W.ec.name:paLabel(W.id);
function asmShow(W){const t=W.ec?W.t:(paOwner(W.id)||W.t),k=W.ec?W.ek:'p:'+W.id;if(t){t.lanes=t.lanes||[];if(!t.lanes.includes(k)){t.lanes.push(k);renderHeaders()}}}
function asmCS(W,r){const e=1e-6;return(W.t.clips||[]).filter(c=>c.start<r.b-e&&c.start+c.len>r.a+e).sort((a,b)=>a.start-b.start)}
function asmGrp(W,c){W.gc=W.gc||new Map();if(!W.gc.has(c.id))W.gc.set(c.id,(typeof uvEwGroup==='function'?uvEwGroup(c):[]).filter(x=>x.c!==c));return W.gc.get(c.id)}
function asmArr(W){if(W.ec){const r=asmRange();W.cs=asmCS(W,r);const o=[];for(const c of W.cs)for(const q of(c.env&&c.env[W.ek]||[]))o.push({...q,b:q.b+c.start});return o}S.pauto=S.pauto||{};return S.pauto[W.id]||(S.pauto[W.id]=[])}
function asmTouch(id){const t=paOwner(id);uvATouch('p:'+id,t);dirty=true;changed(false)}
function asmSetRep(W,c,d,t){const sh=(+c.off||0)-(+d.off||0);d.env=d.env||{};d.env[W.ek]=(c.env&&c.env[W.ek]||[]).map(q=>({...q,b:Math.round((q.b+sh)*1e6)/1e6}));try{uvATouch(W.ek,t)}catch(e){}}
function asmCommit(W,L){if(W.ec){const e=1e-6,def=asmDef(W),done=new Set((W.cs||[]).map(c=>c.id));
    for(const c of W.cs||[]){const a=c.start,z=a+c.len;let pts=L.filter(q=>q.b>=a-e&&q.b<=z+e);if(!pts.length)continue;if(pts[0].b>a+e)pts.unshift({b:a,v:envAt(L,a,def)});if(pts[pts.length-1].b<z-e)pts.push({b:z,v:envAt(L,z,def)});
      c.env=c.env||{};c.env[W.ek]=pts.map(q=>({...q,b:Math.max(0,Math.min(c.len,q.b-a))}))}
    if(W.rep!==false)for(const c of W.cs||[])for(const x of asmGrp(W,c)){if(done.has(x.c.id))continue;done.add(x.c.id);asmSetRep(W,c,x.c,x.t)}
    dirty=true;changed(false)}else asmTouch(W.id)}
function asmRanges(W){const t=W.t,o=[],p0=(barPos(0).len||4),nb=W.nb||4;if(W.ec){const cl=t.clips||[W.ec];o.push({k:'clip',n:'Clip',a:W.ec.start,b:W.ec.start+W.ec.len});if(cl.length>1)o.push({k:'all',n:'Whole lane',a:Math.min(...cl.map(c=>c.start)),b:Math.max(...cl.map(c=>c.start+c.len))});o.push({k:'bars',n:nb+(nb===1?' bar':' bars')+' from playhead',a:W.ec.start,b:W.ec.start+nb*p0});return o}const id=W.id,L=(S.pauto&&S.pauto[id])||[];
  if(typeof SELR!=='undefined'&&SELR&&SELR.b1-SELR.b0>1e-6)o.push({k:'sel',n:'Selection',a:SELR.b0,b:SELR.b1});
  const c=t&&((t.clips||[]).find(q=>q.id===selC)||(t.clips||[]).find(q=>pos>=q.start&&pos<q.start+q.len)||(t.clips||[])[0]);if(c)o.push({k:'clip',n:'Clip',a:c.start,b:c.start+c.len});
  if(S.loopRange&&S.loopRange.b-S.loopRange.a>1e-6)o.push({k:'loop',n:'Loop',a:S.loopRange.a,b:S.loopRange.b});
  if(L.length>1)o.push({k:'all',n:'Whole lane',a:L[0].b,b:L[L.length-1].b});
  const p=p0,sc=(t.clips||[]).find(q=>q.id===selC),a=sc?sc.start:(typeof play!=='undefined'&&play.on&&typeof curDisp==='function'?curDisp():pos);o.push({k:'bars',n:nb+(nb===1?' bar':' bars')+' from playhead',a,b:a+nb*p});return o}
function asmRange(){const W=ASM.w,R=asmRanges(W);let r=R.find(q=>q.k===W.rk);if(r)return r;/* no clip selected (and no range selection): the whole lane */const sel=R.some(q=>q.k==='sel'),cl=typeof selC!=='undefined'&&selC&&(W.t.clips||[]).some(c=>c.id===selC);return(!sel&&!cl&&R.find(q=>q.k==='all'))||R[0]}
const asmBar=b=>{try{const p=barPos(b);return(p.bar+1)+(p.beat?'.'+(p.beat+1):'')}catch(e){return(+b).toFixed(1)}};
function asmMake(t,id,c,k,x,y){if(ASM.w)asmRevert();const raw=c?(c.env&&c.env[k]):(S.pauto&&S.pauto[id]);
  ASM.w={t,id,ec:c||null,ek:k||null,rk:null,tab:'edit',nb:4,seed:1,orig:raw?asmCl(raw):null,oe:c?new Map(S.tracks.flatMap(tt=>tt.clips).map(cc=>[cc.id,cc.env&&cc.env[k]?asmCl(cc.env[k]):null])):null,rep:true,gn:1,base:null,bk:null,dirty:false,applied:false,o:{shape:'sine',depth:60,center:.5,rate:1,phase:0,curve:0},tl:{scale:0,off:0,tilt:0,bend:0}};
  const w=fwin('asmWin','Automation editor',{x:220,y:110,w:344,h:420},()=>{asmRevert();ASM.w=null});w.style.zIndex=++FWZ;w.style.width='344px';w.classList.add('asmfix');if(c)ASM.w.gn=1+asmGrp(ASM.w,c).length;ASM.w.hs=[asmSnap(ASM.w)];ASM.w.hi=0;
  if(!w.querySelector('[data-ah]')){const x=w.querySelector('.fwx')||w.querySelector('.fwh'),ic=d=>`<svg viewBox="0 0 16 16"><path d="${d}" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/></svg>`;x.insertAdjacentHTML('afterbegin',`<button data-ah="u" title="Undo (this editor)">${ic('M5.5 3 2.5 6l3 3M2.5 6H9a4 4 0 010 8H6')}</button><button data-ah="r" title="Redo (this editor)">${ic('M10.5 3l3 3-3 3M13.5 6H7a4 4 0 000 8h3')}</button>`)}
  asmRender();asmHBtn();
  if(x!=null)requestAnimationFrame(()=>{const z=ZOOM||1,b=w.getBoundingClientRect();let X=x,Y=y+10;if(X+b.width>innerWidth-8)X=innerWidth-8-b.width;if(Y+b.height>innerHeight-8)Y=Math.max(8,y-10-b.height);w.style.left=Math.max(8,X)/z+'px';w.style.top=Y/z+'px'})}
const asmOpen=(t,id,x,y)=>asmMake(t,id,null,null,x,y),asmOpenEnv=(t,c,k)=>asmMake(t,null,c,k,null,null);
function asmRevert(){const W=ASM.w;if(!W||W.applied||!W.dirty)return;try{if(W.ec){for(const tt of S.tracks)for(const cc of tt.clips)if(W.oe.has(cc.id)){const o=W.oe.get(cc.id);cc.env=cc.env||{};cc.env[W.ek]=o?asmCl(o):[]}dirty=true;changed(false)}else{const L=S.pauto[W.id]||(S.pauto[W.id]=[]);L.splice(0,L.length,...(W.orig?asmCl(W.orig):[]));asmTouch(W.id)}
  if(UNDO.length===W.ulen)UNDO.pop()}catch(e){console.error('task ASM revert',e)}W.dirty=false}
function asmBegin(W){if(W.dirty)return;W.dirty=true;pushUndo();W.ulen=UNDO.length}
function asmWork(fn){const W=ASM.w;if(!W)return;asmBegin(W);const L=asmArr(W),r=fn(L,W);asmCommit(W,L);asmShow(W);asmPreview();return r}
const asmND={scale:0,off:0,tilt:0,bend:0};
/* ONE pipeline for generator + tools: base lane -> shape generator (if a shape is on) -> Scale, Offset, Ramp, Bend -> dots moved by hand (absolute, W.ov).
   Every control restores the base and runs the pipeline again, so nothing a control did is lost when another one moves. "Baking" (asmFree) makes the lane as it is now the new base. */
function asmLive(g,fn){const W=ASM.w;if(!W)return;asmWork(L=>{if(!W.base)W.base=asmCl(L);else{if(g==='pipe')asmHarvest(W,L);L.splice(0,L.length,...asmCl(W.base))}return fn(L,W)})}
function asmEnter(g){const W=ASM.w;if(W&&W.bk!==g){asmFree();W.bk=g}}
const asmFree=()=>{const W=ASM.w;if(W){W.bk=null;W.base=null;W.ga=false;W.simp=false;W.gprev=null;W.gundo=false;W.ov=[];W.lastCur=null;W.t0={...W.tl}}},asmOvOff=()=>{const W=ASM.w;if(W){W.ov=[];W.lastCur=null}};
function asmPipeOn(L,W){if(W.ga)asmGenBase(L,W);for(const k of['scale','off','tilt','bend'])asmToolOn(L,W,k);if(W.simp&&(UI.asmAmt??50)>0){const r=asmRange();if(r.b-r.a>1e-6)asmLane(null,r.a,r.b,asmTol(UI.asmAmt),L)}/* Simplify is the last step and never changes the base */asmOvApply(L,W)}
const asmGo=()=>{const W=ASM.w;if(!W)return;asmEnter('pipe');asmLive('pipe',asmPipeOn)};
const ASMSH=[...Object.entries(ENVSH),['rand','Smooth random']];
function asmGenPts(o,len,seed){if(o.shape==='rand'){const per=4/Math.max(.0625,o.rate),n=Math.max(1,Math.ceil(len/per-1e-9)),d=o.depth/100,P=[];let x=seed*12.9898;
    for(let i=0;i<=n;i++){x=Math.sin(x+i*78.233+1.7)*43758.5453;const u=x-Math.floor(x);P.push({b:Math.min(len,i*per),v:clamp(o.center+d*(u-.5),0,1)})}return P}
  const px={start:seed*7.3,len,env:{}};envGen(px,'x',o);const P=(px.env.x||[]).map(q=>({...q}));
  /* speed ramp: speed ~ exp(a(1-2u)) so the first cycles are up to ~400x faster than the last (right) or the other way round (left); points are spread evenly over the phase */
  const a=clamp((o.warp||0)/100,-1,1)*3;if(Math.abs(a)<1e-3||P.length<2)return P;
  const cyc=Math.max(1,o.rate*len/(barPos(0).len||4)),N=Math.min(1500,Math.max(48,Math.ceil(cyc*36))),E=1-Math.exp(-2*a),Q=[];
  for(let i=0;i<=N;i++){const tau=i/N,u=-Math.log(1-tau*E)/(2*a);Q.push({b:u*len,v:clamp(envAt(P,tau*len,o.center),0,1)})}return Q}
function asmGenFit(){const W=ASM.w,r=asmRange(),len=r.b-r.a,P=asmGenPts(W.o,len,W.seed);return{P,Q:P.length>2?asmFit(P,asmTol(UI.asmAmt??50)):P}}
function asmPut(L,s,len,pts,def){const e=1e-6,va=envAt(L,s,def),vb=envAt(L,s+len,def),has=L.length>0,lf=L.filter(q=>q.b<s-e),rt=L.filter(q=>q.b>s+len+e);for(const q of pts)q.b=Math.max(0,s+q.b);const o=[...lf];
  if(has&&!(pts.length&&Math.abs(pts[0].b-s)<e&&Math.abs(pts[0].v-va)<1e-4))o.push({b:Math.max(0,s),v:va});o.push(...pts);
  if(has&&!(pts.length&&Math.abs(pts[pts.length-1].b-s-len)<e&&Math.abs(pts[pts.length-1].v-vb)<1e-4))o.push({b:Math.max(0,s+len),v:vb});o.push(...rt);L.splice(0,L.length,...o)}
/* dots the user moved by hand are remembered (W.ov, absolute time and value, keyed by the dot's time before the override) and put back after every run of the pipeline */
function asmHarvest(W,L){if(!W.lastCur||!W.lastR)return;const r=W.lastR,cur=L.filter(q=>q.b>=r.a-1e-6&&q.b<=r.b+1e-6);if(cur.length!==W.lastCur.length)return;
  cur.forEach((q,i)=>{const l=W.lastCur[i],k=W.lastKeys[i];if(k==null)return;if(Math.abs(q.b-l.b)>1e-4||Math.abs(q.v-l.v)>1e-4){W.ov=W.ov||[];const n={tb:k,b:q.b,v:q.v},o=W.ov.find(x=>Math.abs(x.tb-k)<1e-6);if(o)Object.assign(o,n);else W.ov.push(n)}})}
function asmGenBase(L,W){const r=asmRange(),len=r.b-r.a;if(len<=1e-6)return;asmPut(L,r.a,len,asmCl(asmGenFit().Q),asmDef(W))}
function asmOvApply(L,W){const r=asmRange(),e=1e-6,idx=[];L.forEach((q,i)=>{if(q.b>=r.a-e&&q.b<=r.b+e){q._k=q.b;idx.push(i)}});
  const used=new Set();for(const o of W.ov||[]){let bi=-1,bd=1e9;for(const i of idx){if(used.has(i))continue;const d=Math.abs(L[i]._k-o.tb);if(d<bd){bd=d;bi=i}}if(bi>=0){used.add(bi);L[bi].b=o.b;L[bi].v=o.v}}
  if(used.size)L.sort((a,b)=>a.b-b.b);const cur=L.filter(q=>q.b>=r.a-e&&q.b<=r.b+e);W.lastR={a:r.a,b:r.b};W.lastKeys=cur.map(q=>q._k);W.lastCur=asmCl(cur);for(const q of W.lastCur)delete q._k;for(const q of L)delete q._k}
function asmCutArr(L,a,b,def){const e=1e-6;
  for(const x of[a,b]){if(L.some(q=>Math.abs(q.b-x)<e))continue;let i=L.findIndex(q=>q.b>x);
    if(i<0){L.push({b:x,v:L.length?L[L.length-1].v:def});continue}
    if(i===0){L.unshift({b:x,v:L[0].v});continue}
    const p=L[i-1],q=L[i];if(p.c){const ins=[];for(let k=1;k<8;k++){const t=k/8;ins.push({b:p.b+(q.b-p.b)*t,v:p.v+(q.v-p.v)*crvF(t,p.c)})}delete p.c;L.splice(i,0,...ins)}
    const v=envAt(L,x,def);i=L.findIndex(q2=>q2.b>x);L.splice(i,0,{b:x,v})}
  return[L.findIndex(q=>Math.abs(q.b-a)<e),L.findIndex(q=>Math.abs(q.b-b)<e)]}
function asmFlatten(seg){const o=[];for(let i=0;i<seg.length;i++){const p=seg[i],q=seg[i+1];o.push({b:p.b,v:p.v,...(p.c&&!q?{c:p.c}:{})});if(p.c&&q&&q.b-p.b>1e-9){for(let k=1;k<8;k++){const t=k/8;o.push({b:p.b+(q.b-p.b)*t,v:p.v+(q.v-p.v)*crvF(t,p.c)})}}}return o}
function asmToolOn(L,W,kind){const r=asmRange(),T0=W.tl,t0=W.t0,T={scale:T0.scale-(t0?t0.scale:0),off:T0.off-(t0?t0.off:0),tilt:T0.tilt-(t0?t0.tilt:0),bend:T0.bend-(t0?t0.bend:0)};if(r.b-r.a<=1e-6||L.length<2)return;
  if(kind in T&&!T[kind])return;
  /* the tools never remove or merge dots: they only move them (bent segments are sampled first where a ramp or bend needs it) */
  const[i0,i1]=asmCutArr(L,r.a,r.b,asmDef(W));const seg=L.slice(i0,i1+1);let R=seg;const vs=seg.map(q=>q.v),mn=Math.min(...vs),mx=Math.max(...vs),m=(mn+mx)/2,len=r.b-r.a,u=q=>(q.b-r.a)/len;
  if(kind==='rev'){R=[];for(let k=seg.length-1;k>=0;k--){const q=seg[k],pr=seg[k-1];R.push({b:r.a+r.b-q.b,v:q.v,...(pr&&pr.c?{c:-pr.c}:{})})}}
  else if(kind==='flip')R=seg.map(q=>({...q,v:clamp(2*m-q.v,0,1)}));
  else if(kind==='scale')R=seg.map(q=>({...q,v:clamp(m+(q.v-m)*Math.max(0,1+T.scale/100),0,1)}));
  else if(kind==='off')R=seg.map(q=>({...q,v:clamp(q.v+T.off/100,0,1)}));
  else if(kind==='tilt')R=asmFlatten(seg).map(q=>({...q,v:clamp(q.v+T.tilt/100*2*(u(q)-.5),0,1)}));
  else if(kind==='bend')R=asmFlatten(seg).map(q=>({...q,v:clamp(q.v+T.bend/100*.5*Math.sin(Math.PI*u(q)),0,1)}));
  L.splice(i0,i1-i0+1,...R)}
function asmSaved(){return Array.isArray(UI.asmSaved)?UI.asmSaved:(UI.asmSaved=[])}
function asmSave(name){const W=ASM.w;if(!W)return;const r=asmRange(),L=asmCl(asmArr(W));if(L.length<2){toast('Nothing to save: this lane has fewer than 2 dots.');return}
  const len=r.b-r.a,[i0,i1]=asmCutArr(L,r.a,r.b,asmDef(W));let P=L.slice(i0,i1+1).map(q=>({b:(q.b-r.a)/len,v:Math.round(q.v*1e4)/1e4,...(q.c?{c:q.c}:{})}));
  if(P.length>200)P=asmFit(P,.002);const A=asmSaved();A.push({n:(name||'').trim().slice(0,24)||'Shape '+(A.length+1),len,pts:P});while(A.length>12)A.shift();saveUI();asmRender()}
function asmDrop(k){const W=ASM.w,s=asmSaved()[k];if(!W||!s)return;const r=asmRange(),len=r.b-r.a;if(len<=1e-6)return;asmFree();asmWork(L=>asmPut(L,r.a,len,s.pts.map(q=>({b:q.b*len,v:q.v,...(q.c?{c:q.c}:{})})),asmDef(W)));asmRender()}
const asmLg=(p,mn,mx)=>mn*Math.pow(mx/mn,p/1000),asmLgI=(v,mn,mx)=>Math.max(0,Math.min(1000,Math.round(1000*Math.log(Math.max(mn,v)/mn)/Math.log(mx/mn)))),asmBpm=()=>(S&&S.bpm)||120,asmHz=r=>r*asmBpm()/240;
const asmCyTxt=W=>W.cu==='hz'?(+asmHz(W.o.rate).toFixed(2))+' Hz':(+W.o.rate.toFixed(2))+' /bar';
function asmRender(){const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W)return;asmBoxStart();const{o,tl}=W,R=asmRanges(W),r=asmRange();W.rk=r.k;const col=asmCol(W),fb=w.querySelector('.fwb'),amt=UI.asmAmt??50;
  {const pr=asmLbl(W).split(' · '),tc=(W.t&&W.t.color)||col,ch=pr.length>1?[pr[0],pr.slice(1).join(' · ')]:[pr[0]];w.querySelector('.fwt').innerHTML='<span class="asmti">Automation editor</span>'+ch.map((x,i)=>`<span class="asmch" style="--tc:${ch.length>1&&i===ch.length-1?col:tc}">${esc(x)}</span>`).join('');w.style.setProperty('--tc',tc)}
  const per=/sine|tri|square|saw|steps|rand/.test(o.shape),RATES=[[.25,'1/4'],[.5,'1/2'],[1,'1'],[2,'2'],[4,'4'],[8,'8'],[16,'16']];
  const sl=(key,l,mn,mx,v,u)=>`<label class="asmc"><span>${l}</span><input type="range" data-ag="${key}" min="${mn}" max="${mx}" step="1" value="${v}"><output>${v}${u}</output></label>`;
  const nbs=[1,2,3,4,6,8,12,16,24,32],pill=q=>q.k==='bars'?`<span class="asmbp"><button data-ar="bars" class="${q.k===r.k?'on':''}">${W.nb+(W.nb===1?' bar':' bars')} from playhead</button><select data-ab title="How many bars">${(nbs.includes(W.nb)?nbs:[...nbs,W.nb].sort((a,b)=>a-b)).map(v=>`<option value="${v}"${v===W.nb?' selected':''}>${v} ${v===1?'bar':'bars'}</option>`).join('')}</select></span>`:`<button data-ar="${q.k}" class="${q.k===r.k?'on':''}">${q.n}</button>`;
  const hdr=`${R.length>1?`<div class="asmrg"><small>Range</small>${R.map(pill).join('')}</div>`:''}<canvas class="asmcv"></canvas>`;
  const lenOn=W.cuL||(r.k==='bars'&&![1,2,3,4,8,16].includes(W.nb)),cyOn=W.cuC||!RATES.some(([v])=>Math.abs(o.rate-v)<1e-3);
  const body=`<div class="evsh asmsh">${ASMSH.map(([q,n])=>{const on=W.ga&&o.shape===q;return`<button data-as="${q}" class="${on?'on':''}" title="${n}"><svg viewBox="0 0 16 16"><path d="${q==='rand'?'M1 11C3 11 3 4 5 4s2 8 4 8 2-9 4-9 1 5 2 5':ESHG[q]}" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"/></svg>${on&&W.gundo?'<b class="asmun" data-aa="gundo" title="Go back to what you had before this shape">Undo</b>':''}${on&&/^(rand|steps)$/.test(q)?'<i class="asmrr" data-aa="seed" title="New random">&#x21bb;</i>':''}</button>`}).join('')}</div>
   <div class="asmrow"><span>Length</span><div class="seg">${[1,2,3,4,8,16].map(v=>`<button data-an="${v}" class="${W.nb===v&&r.k==='bars'&&!W.cuL?'on':''}">${v}</button>`).join('')}<button data-ac="len" class="${lenOn?'on':''}">Custom</button></div></div>${lenOn?`<div class="asmrow asmcu"><span></span><input type="range" data-ag="len" min="1" max="64" step="1" value="${W.nb}"><output>${W.nb} bars</output></div>`:''}
   ${per?`<div class="asmrow"><span>Cycles</span><div class="seg">${RATES.map(([v,l])=>`<button data-at="${v}" class="${Math.abs(o.rate-v)<1e-3&&!W.cuC?'on':''}">${l}</button>`).join('')}<button data-ac="cyc" class="${cyOn?'on':''}">Custom</button></div></div>${cyOn?`<div class="asmrow asmcu"><div class="seg"><button data-au="bar" class="${W.cu==='hz'?'':'on'}">per bar</button><button data-au="hz" class="${W.cu==='hz'?'on':''}">Hz</button></div>${W.cu==='hz'?`<input type="range" data-ag="cyc" min="0" max="1000" step="1" value="${asmLgI(asmHz(o.rate),.05,30)}">`:`<input type="range" data-ag="cyc" min=".5" max="32" step=".5" value="${Math.max(.5,Math.round(o.rate*2)/2)}">`}<output>${asmCyTxt(W)}</output></div><label class="asmrow asmcu"><span>Speed ramp</span><input type="range" data-ag="warp" min="-100" max="100" step="1" value="${o.warp||0}" title="0 = even. Right: fast first, then slower. Left: slow first, then faster."><output>${o.warp||0}</output></label>`:''}`:''}
   <div class="asmg">${sl('depth','Depth',0,100,o.depth,'%')}${sl('center','Centre',0,100,Math.round(o.center*100),'%')}${per?sl('phase','Phase',0,360,o.phase,'°'):''}${sl('curve','Curve',-50,50,o.curve,'')}</div>
   <div class="asmrow asmtl2"><button data-aa="rev" title="Play the range backwards">Reverse</button><button data-aa="flip" title="Turn the range upside down around its middle">Flip</button></div>
   <div class="asmg">${sl('t_scale','Scale',-100,100,tl.scale,'%')}${sl('t_off','Offset',-100,100,tl.off,'%')}${sl('t_tilt','Ramp',-100,100,tl.tilt,'%')}${sl('t_bend','Bend',-100,100,tl.bend,'%')}${sl('amt','Simplify',0,100,amt,'')}</div>
   <div class="asmsv"><input type="text" class="asmnm" maxlength="24" placeholder="Save the range as a shape"><button data-aa="save">Save</button></div>
   <div class="asmsl">${asmSaved().map((s,k)=>`<button class="asmth" data-ai="${k}" title="${esc(s.n)}: drop onto the range"><canvas data-ak="${k}"></canvas><i data-ax="${k}" title="Delete">&times;</i></button>`).join('')}</div>`;
  fb.innerHTML=`<div class="asmw" style="--ec:${col}">${hdr}${body}<div class="asmft">${W.ec&&W.gn>1?`<label class="tgl" title="Apply every edit to the other copies of this clip too"><input type="checkbox" data-aa="repT"${W.rep!==false?' checked':''}><i></i><span>${W.gn-1} repeat${W.gn>2?'s':''}</span></label>`:''}${W.ec?'':`<label class="chk" title="After you record a knob move, simplify it with the Simplify amount"><input type="checkbox" data-aa="rec"${UI.asmRec!==false?' checked':''}> Simplify recordings</label>`}<button class="pri" data-aa="apply">Apply to range</button></div></div>`;
  requestAnimationFrame(()=>{for(const cv of fb.querySelectorAll('canvas[data-ak]')){const s=asmSaved()[+cv.dataset.ak];if(!s)continue;const{g,w:Wd,h:H}=fit(cv);g.fillStyle='#0b0c10';g.fillRect(0,0,Wd,H);g.beginPath();g.moveTo(2,H-2-s.pts[0].v*(H-4));envTrace(g,s.pts,b=>2+b*(Wd-4),v=>H-2-v*(H-4));g.strokeStyle=col;g.lineWidth=1.3;g.stroke()}
    const a=fb.querySelector('.asmw');if(a&&!w.hidden&&a.offsetHeight>50){const ch=a.lastElementChild;w.style.height=(w.querySelector('.fwh').offsetHeight+ch.offsetTop+ch.offsetHeight+9)+'px'}});
  asmPreview()}
function asmPreview(){const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W)return;const cv=w.querySelector('.asmcv');if(!cv)return;const r=asmRange(),L=asmArr(W),e=1e-6,col=asmCol(W);
  const{g,w:Wd,h:H}=fit(cv),bx=b=>4+(b-r.a)/Math.max(1e-9,r.b-r.a)*(Wd-8),vy=v=>H-4-v*(H-8);g.fillStyle='#0b0c10';g.fillRect(0,0,Wd,H);
  g.strokeStyle='rgba(255,255,255,.06)';for(let i=1;i<4;i++){g.beginPath();g.moveTo(0,Math.round(H*i/4)+.5);g.lineTo(Wd,Math.round(H*i/4)+.5);g.stroke()}
  if(r.b>r.a&&Wd>0)for(let i=0;i<=8;i++){const x=Math.round(bx(r.a+(r.b-r.a)*i/8))+.5;g.beginPath();g.moveTo(x,0);g.lineTo(x,H);g.stroke()}
  const P=L.filter(q=>q.b>=r.a-e&&q.b<=r.b+e);
  if(L.length){g.beginPath();g.moveTo(bx(r.a),vy(envAt(L,r.a,.5)));envTrace(g,P,bx,vy);g.lineTo(bx(r.b),vy(envAt(L,r.b,.5)));g.strokeStyle=col;g.lineWidth=1.6;g.stroke();g.fillStyle=col;for(const q of P){g.beginPath();g.arc(bx(q.b),vy(q.v),2.5,0,7);g.fill()}}
  for(let i=0;i+1<L.length;i++){const p=L[i],q=L[i+1];if(p.b<r.a-e||q.b>r.b+e||bx(q.b)-bx(p.b)<28)continue;const mx=bx((p.b+q.b)/2),my=vy(p.v+(q.v-p.v)*crvF(.5,p.c||0));g.beginPath();g.moveTo(mx,my-3.5);g.lineTo(mx+3.5,my);g.lineTo(mx,my+3.5);g.lineTo(mx-3.5,my);g.closePath();g.strokeStyle='rgba(255,255,255,.55)';g.lineWidth=1;g.stroke()}
  g.fillStyle='rgba(255,255,255,.45)';g.font='10px system-ui,sans-serif';g.fillText(P.length+' dots · bars '+asmBar(r.a)+' to '+asmBar(r.b),6,11)}
function asmApply(){const W=ASM.w,w=document.getElementById('asmWin');if(!W||!w)return;W.applied=true;const x=w.querySelector('.fwc');if(x)x.click()}
/* the editor's own undo / redo: a list of lane states, one per finished step (a click, or a slider let go) */
function asmSnap(W){const d=W.ec?S.tracks.flatMap(t=>t.clips).filter(c=>W.oe.has(c.id)).map(c=>[c.id,c.env&&c.env[W.ek]?asmCl(c.env[W.ek]):null]):asmCl((S.pauto&&S.pauto[W.id])||[]);return{d,k:JSON.stringify(d)}}
function asmRestore(W,sn){asmBegin(W);if(W.ec){const m=new Map(sn.d);for(const t of S.tracks)for(const c of t.clips)if(m.has(c.id)){const o=m.get(c.id);c.env=c.env||{};c.env[W.ek]=o?asmCl(o):[]}dirty=true;changed(false)}else{const L=S.pauto[W.id]||(S.pauto[W.id]=[]);L.splice(0,L.length,...asmCl(sn.d));asmTouch(W.id)}}
function asmHBtn(){const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W)return;const u=w.querySelector('[data-ah=u]'),r=w.querySelector('[data-ah=r]');if(u)u.disabled=!(W.hi>0);if(r)r.disabled=!(W.hi<W.hs.length-1)}
function asmStep(){const W=ASM.w;if(!W||!W.hs)return;const sn=asmSnap(W);if(sn.k===W.hs[W.hi].k)return;W.hs.length=W.hi+1;W.hs.push(sn);if(W.hs.length>60)W.hs.shift();W.hi=W.hs.length-1;asmHBtn()}
function asmHist(k){const W=ASM.w;if(!W||!W.hs)return;asmStep();const n=k==='u'?W.hi-1:W.hi+1;if(n<0||n>=W.hs.length)return;W.hi=n;asmRestore(W,W.hs[n]);asmFree();asmRender();asmHBtn()}
/* a range 'from playhead' follows the playhead live: a light check four times a second, only while the editor is open, redraws just when the playhead or the selected clip changed */
setInterval(()=>{const W=ASM.w;if(!W)return;const w=document.getElementById('asmWin');if(!w||w.hidden||W.ec||W.rk!=='bars')return;const k=pos+'|'+selC;if(W.phk===undefined){W.phk=k;return}if(W.phk===k)return;W.phk=k;if(W.base)asmFree();asmRender()},250);
/* a subtle box on the arrangement over the lane and range the editor works on, with a small two-part label (what it is | how many bars); it runs on a frame loop only while the editor is open and writes styles only when something changed */
const ASMBOX={w:null,b:null,raf:0,k:''};
function asmBoxMake(){if(ASMBOX.w&&ASMBOX.w.isConnected)return;const w=document.createElement('div');w.id='asmBoxW';w.setAttribute('aria-hidden','true');w.style.cssText='position:absolute;left:0;top:0;width:100%;height:100%;overflow:hidden;pointer-events:none;z-index:3';w.innerHTML='<div class="asmbx"><div class="asmbl"><i>Automation editor</i><b></b></div></div>';arr.after(w);ASMBOX.w=w;ASMBOX.b=w.firstChild;ASMBOX.k=''}
function asmBoxTick(){ASMBOX.raf=0;const W=ASM.w;if(!W){if(ASMBOX.b)ASMBOX.b.style.display='none';ASMBOX.k='';return}ASMBOX.raf=requestAnimationFrame(asmBoxTick);
  const t=W.ec?W.t:(paOwner(W.id)||W.t),key=W.ec?W.ek:'p:'+W.id,i=S.tracks.indexOf(t),j=t&&t.lanes?t.lanes.indexOf(key):-1;if(i<0||j<0||TRY[i]==null){if(ASMBOX.b)ASMBOX.b.style.display='none';ASMBOX.k='';return}
  const r=asmRange(),k=[r.a,r.b,V.x,V.ppb,V.y,V.th,LH,TRY[i],j,AY,X0,arr.clientWidth,arr.clientHeight,W.id||W.ek].join('|');if(k===ASMBOX.k)return;ASMBOX.k=k;asmBoxMake();const B=ASMBOX.b,top=AY+TRY[i]+V.th+j*LH-V.y;
  const x0=X0+(r.a-V.x)*V.ppb,x1=X0+(r.b-V.x)*V.ppb,L=Math.max(X0,x0),R=Math.min(arr.clientWidth,x1),n=(r.b-r.a)/(barPos(0).len||4);
  if(R-L<2||top+LH<AY||top>arr.clientHeight){B.style.display='none';return}const col=asmCol(W),nn=Math.round(n*10)/10;
  B.style.cssText='display:block;left:'+L+'px;top:'+Math.max(top,AY)+'px;width:'+(R-L)+'px;height:'+(Math.min(top+LH,arr.clientHeight)-Math.max(top,AY))+'px;border-color:color-mix(in srgb,'+col+' 45%,transparent);background:color-mix(in srgb,'+col+' 6%,transparent);--c:'+col;
  const lb=B.firstChild;lb.lastChild.textContent=nn+(nn===1?' bar':' bars');lb.className='asmbl'+(top-16<AY?' in':'')+(x0<X0?' r':'')}
function asmBoxStart(){if(!ASMBOX.raf&&ASM.w)ASMBOX.raf=requestAnimationFrame(asmBoxTick)}
/* the playhead blinks once when a range is tied to it */
function asmPhBlink(){for(const id of['arrPhC','arrPhJ','phFlag']){const el=document.getElementById(id);if(el&&el.animate)el.animate([{opacity:1},{opacity:.1},{opacity:1},{opacity:.1},{opacity:1}],{duration:520})}}
function asmClick(e){const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W||!w.contains(e.target))return;const b=e.target.closest('[data-ah],[data-atab],[data-ar],[data-as],[data-at],[data-an],[data-ac],[data-au],[data-aa],[data-ai],[data-ax]');if(!b)return;const d=b.dataset;
  if(d.ah){asmHist(d.ah);return}
  if(d.aa==='gundo'){asmEnter('pipe');if(W.gprev){W.o.shape=W.gprev;W.ga=true}else W.ga=false;W.gprev=null;W.gundo=false;asmOvOff();asmRender();asmGo();return}
  if(d.ar){W.rk=d.ar;if(d.ar==='bars')asmPhBlink();if(d.ar==='bars'&&!W.ec){const sc=(W.t.clips||[]).find(q=>q.id===selC);if(sc&&typeof pos!=='undefined'){pos=sc.start;dirty=true;if(play.on){stop();start()}}}asmOvOff();asmRender();if(W.bk==='pipe'&&W.base)asmGo();return}
  if(d.as){asmEnter('pipe');if(!W.ga||W.o.shape!==d.as){W.gprev=W.ga?W.o.shape:null;W.gundo=true}W.o.shape=d.as;W.ga=true;asmOvOff();asmRender();asmGo();return}
  if(d.at){W.o.rate=+d.at;W.cuC=false;asmRender();if(W.ga)asmGo();return}
  if(d.an){asmOvOff();W.nb=+d.an;W.rk='bars';W.cuL=false;asmRender();if(W.ga)asmGo();return}
  if(d.ac){if(d.ac==='len'){asmOvOff();W.cuL=!W.cuL;W.rk='bars'}else W.cuC=!W.cuC;asmRender();if(d.ac==='len'&&W.ga)asmGo();return}
  if(d.au){W.cu=d.au;asmRender();return}
  if(d.ai!=null){asmDrop(+d.ai);return}if(d.ax!=null){asmSaved().splice(+d.ax,1);saveUI();asmRender();return}
  if(d.aa==='seed'){asmOvOff();W.seed=(W.seed%97)+1;if(W.ga)asmGo();return}
  if(d.aa==='save'){const nm=w.querySelector('.asmnm');asmSave(nm&&nm.value);return}
  if(d.aa==='apply'){asmApply();return}
  if(d.aa==='rev'||d.aa==='flip'){if(asmArr(W).length<2){toast('Draw or record some automation first.');return}asmFree();asmWork((L,W2)=>asmToolOn(L,W2,d.aa));asmRender()}}
document.addEventListener('click',e=>{asmClick(e);asmStep()});
document.addEventListener('change',e=>{const w=document.getElementById('asmWin');if(!w||!ASM.w||!w.contains(e.target))return;if(e.target.dataset.ag)asmStep();if(e.target.dataset.ab!=null){const W=ASM.w;asmOvOff();W.nb=+e.target.value;W.rk='bars';asmPhBlink();W.cuL=false;asmRender();if(W.ga)asmGo();return}if(e.target.dataset.aa==='rec'){UI.asmRec=e.target.checked;saveUI()}if(e.target.dataset.aa==='repT'){const W=ASM.w;W.rep=e.target.checked;if(W.rep)asmWork(()=>{});else{for(const c of W.cs||[W.ec])for(const x of asmGrp(W,c)){if((W.cs||[]).includes(x.c))continue;const o=W.oe.get(x.c.id);x.c.env=x.c.env||{};x.c.env[W.ek]=o?asmCl(o):[]}dirty=true;changed(false)}}});
document.addEventListener('input',e=>{const w=document.getElementById('asmWin'),W=ASM.w;if(!w||!W||!w.contains(e.target)||!e.target.dataset.ag)return;const k=e.target.dataset.ag,v=+e.target.value,o=e.target.parentElement.querySelector('output');if(o&&k!=='cyc'&&k!=='len')o.textContent=v+o.textContent.replace(/^-?[\d.]+/,'');
  if(k==='len'){asmEnter('pipe');asmOvOff();W.nb=v;W.rk='bars';if(o)o.textContent=v+' bars';const b=w.querySelector('.asmbp [data-ar]');if(b)b.textContent=v+(v===1?' bar':' bars')+' from playhead';if(W.ga)asmGo();return}
  if(k==='cyc'){const hz=W.cu==='hz',x=hz?asmLg(v,.05,30):v;W.o.rate=hz?x*240/asmBpm():x;if(o)o.textContent=asmCyTxt(W);if(W.ga)asmGo();return}
  if(k==='amt'){asmEnter('pipe');UI.asmAmt=v;W.simp=!W.ga;clearTimeout(ASM.sv);ASM.sv=setTimeout(saveUI,400);asmLive('pipe',asmPipeOn);return}
  if(k.startsWith('t_')){asmEnter('pipe');W.tl[k.slice(2)]=v;asmLive('pipe',asmPipeOn);return}
  W.o[k]=k==='center'?v/100:v;if(W.ga){asmEnter('pipe');asmLive('pipe',asmPipeOn)}else asmPreview()});
/* the graph in the window is editable like the lane: drag a dot, press empty space to add one, double-click a dot to delete it, drag a small diamond (middle of a long segment) to bend that segment */
const asmPx=(W,cv)=>{const r=asmRange();return{r,Wd:cv.clientWidth,H:cv.clientHeight}};
function asmCvPos(e,cv){const q=cv.getBoundingClientRect(),k=q.width/cv.clientWidth||1;return{x:(e.clientX-q.left)/k,y:(e.clientY-q.top)/k}}
function asmCvHit(W,cv,x,y){const{r,Wd,H}=asmPx(W,cv),L=asmArr(W),e=1e-6,bx=b=>4+(b-r.a)/Math.max(1e-9,r.b-r.a)*(Wd-8),vy=v=>H-4-v*(H-8);let best=-1,bd=81;
  for(let i=0;i<L.length;i++){const q=L[i];if(q.b<r.a-e||q.b>r.b+e)continue;const d=(bx(q.b)-x)**2+(vy(q.v)-y)**2;if(d<bd){bd=d;best=i}}
  if(best>=0)return{k:'dot',i:best};
  for(let i=0;i+1<L.length;i++){const p=L[i],q=L[i+1];if(p.b<r.a-e||q.b>r.b+e||bx(q.b)-bx(p.b)<28)continue;const mx=bx((p.b+q.b)/2),my=vy(p.v+(q.v-p.v)*crvF(.5,p.c||0));if((mx-x)**2+(my-y)**2<64)return{k:'bend',i}}
  return null}
function asmCvEdit(e){const W=ASM.w,D=ASM.dr;if(!W||!D)return;const{x,y}=asmCvPos(e,D.cv),{r,Wd,H}=D,v=clamp(1-(y-4)/(H-8),0,1),b=r.a+clamp((x-4)/(Wd-8),0,1)*(r.b-r.a);
  asmWork(L=>{if(D.k==='dot'){const q=L[D.i];if(!q)return;const lo=Math.max(r.a,D.i>0?L[D.i-1].b:r.a),hi=Math.min(r.b,D.i+1<L.length?L[D.i+1].b:r.b);q.b=clamp(b,lo,hi);q.v=v}
    else{const p=L[D.i],q=L[D.i+1];if(!p||!q)return;const dv=q.v-p.v;if(Math.abs(dv)<.004)return;const f=clamp((v-p.v)/dv,.03,.97),pw=Math.log(f<.5?f:1-f)/Math.log(.5),c=clamp((pw-1)/4,0,1)*(f<.5?1:-1);if(Math.abs(c)<.03)delete p.c;else p.c=Math.round(c*1000)/1000}})}
document.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('#asmWin .asmcv'),W=ASM.w;if(!cv||!W||e.button)return;const{x,y}=asmCvPos(e,cv),{r,Wd,H}=asmPx(W,cv);if(r.b-r.a<=1e-6)return;let h=asmCvHit(W,cv,x,y);
  if(!h){const b=r.a+clamp((x-4)/(Wd-8),0,1)*(r.b-r.a),v=clamp(1-(y-4)/(H-8),0,1);let idx=-1;asmWork(L=>{let i=L.findIndex(q=>q.b>b);if(i<0)i=L.length;const p=L[i-1],n={b,v};if(p&&p.c)n.c=p.c;L.splice(i,0,n);idx=i});asmFree();asmRender();h={k:'dot',i:idx}}
  ASM.dr={cv,k:h.k,i:h.i,r,Wd,H};try{cv.setPointerCapture(e.pointerId)}catch(_){}e.preventDefault()});
document.addEventListener('pointermove',e=>{if(ASM.dr){asmCvEdit(e);return}const cv=e.target.closest&&e.target.closest('#asmWin .asmcv'),W=ASM.w;if(!cv||!W)return;const{x,y}=asmCvPos(e,cv),h=asmCvHit(W,cv,x,y);cv.style.cursor=h?(h.k==='dot'?'grab':'ns-resize'):'crosshair'});
document.addEventListener('pointerup',e=>{if(!ASM.dr)return;const D=ASM.dr;ASM.dr=null;try{D.cv.releasePointerCapture(e.pointerId)}catch(_){}asmStep()});
document.addEventListener('dblclick',e=>{const cv=e.target.closest&&e.target.closest('#asmWin .asmcv'),W=ASM.w;if(!cv||!W)return;const{x,y}=asmCvPos(e,cv),h=asmCvHit(W,cv,x,y);if(h&&h.k==='dot'){asmWork(L=>{L.splice(h.i,1)});asmFree();asmRender();asmStep()}});
/* the pencil on every parameter lane (clip envelope lanes already have one) */
function asmPencils(){try{for(const h of hdrin.querySelectorAll('.lhd[data-ek^="p:"]')){if(h.querySelector('[data-la="ed"]'))continue;const bt=document.createElement('button');bt.dataset.la='ed';bt.title='Automation editor: shapes, waves and Simplify';
  bt.innerHTML='<svg viewBox="0 0 16 16"><path d="M3 13l1-3.5L11 2.5l2.5 2.5L6.5 12z" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/></svg>';const on=h.querySelector('[data-la="on"],[data-la="x"]');h.insertBefore(bt,on||null)}}catch(e){console.error('task ASM pencil',e)}}
/* headers are built in more than one place (and some in a later frame), so the pencils follow the header list's changes */
{let q=false;new MutationObserver(()=>{if(q)return;q=true;queueMicrotask(()=>{q=false;asmPencils()})}).observe(hdrin,{childList:true,subtree:true})}
hdrin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.lhd[data-ek^="p:"] [data-la="ed"]');if(!b)return;e.stopImmediatePropagation();const h=b.closest('.lhd'),t=S.tracks.find(q=>q.id===h.dataset.id);asmOpen(t,h.dataset.ek.slice(2),e.clientX,e.clientY)},true);
try{asmPencils()}catch(e){}
try{SCA.push({id:'auto.simplify',g:'edit',l:'Simplify automation (fewer dots, bent lines) on the selected lane',d:'',ic:'M3 15C7 15 8 5 17 5',run:()=>{for(const t of S.tracks)for(const k of(t.lanes||[]))if(k.startsWith('p:')&&(S.pauto[k.slice(2)]||[]).length>2){asmOpen(t,k.slice(2));return true}toast('Open a parameter lane with dots first.');return false}});SCM.set('auto.simplify',SCA[SCA.length-1])}catch(e){}
{const st=document.createElement('style');st.textContent='#asmBoxW .asmbx{position:absolute;box-sizing:border-box;border:1px dashed;border-radius:3px;display:none}#asmBoxW .asmbl{position:absolute;left:0;top:-15px;display:flex;gap:3px;font:9px/12px system-ui,sans-serif;white-space:nowrap;opacity:.8}#asmBoxW .asmbl.in{top:2px;left:3px}#asmBoxW .asmbl i,#asmBoxW .asmbl b{font-style:normal;font-weight:500;padding:0 5px;border-radius:6px;background:rgba(14,15,19,.72);color:#c9ccd4;border:1px solid var(--c)}#asmBoxW .asmbl b{color:var(--c)}#asmWin .fwb{overflow:hidden}#asmWin .asmw{flex:none;box-sizing:border-box;width:100%;min-width:0;display:flex;flex-direction:column;gap:6px;padding:8px 10px 9px;font-size:11px}#asmWin .seg button,#asmWin button{font-size:11px}#asmWin .seg button{padding:3px 7px}#asmWin .asmtab{align-self:flex-start}#asmWin .asmrr{flex-wrap:wrap}#asmWin .asmcv{touch-action:none;width:100%;height:58px;border-radius:7px;display:block}#asmWin .asmrow{display:flex;align-items:center;gap:6px}#asmWin .asmrow>span{width:62px;color:#9aa0ac}#asmWin .asmg{display:grid;grid-template-columns:1fr 1fr;gap:4px 12px}#asmWin .asmg3{grid-template-columns:1fr 1fr 1fr;gap:4px 8px}#asmWin .asmc{display:grid;grid-template-columns:auto 1fr 28px;align-items:center;gap:5px;min-width:0}#asmWin .asmc span{color:#9aa0ac}#asmWin .asmc input{min-width:0;width:100%}#asmWin .asmc output{text-align:right;color:#c9ccd4}#asmWin .asmsh{display:grid!important;grid-template-columns:repeat(5,minmax(0,1fr))!important;gap:4px!important;width:100%}#asmWin .asmsh button{height:26px!important;min-height:0!important;padding:0!important;min-width:0}#asmWin .asmsh svg{width:18px;height:18px}#asmWin .asmsh button{position:relative}#asmWin .asmsh .asmun{position:absolute;left:2px;top:0;font-size:8.5px;line-height:12px;font-weight:600;padding:0 3px;border-radius:4px;background:var(--tc);color:#fff}#asmWin .asmsh .asmrr{position:absolute;right:2px;top:0;font-style:normal;font-size:11px;line-height:13px;color:#fff;padding:0 2px;border-radius:5px;background:rgba(255,255,255,.18)}#asmWin .asmsh .asmrr:hover{background:rgba(255,255,255,.35)}#asmWin .asmsv{display:flex;gap:6px}#asmWin .asmnm{flex:1;min-width:0;font-size:11px}#asmWin .asmsl{display:flex;flex-wrap:wrap;gap:4px;min-height:0}#asmWin .asmth{position:relative;padding:0;width:48px;height:26px;border-radius:5px;overflow:hidden}#asmWin .asmth canvas{width:100%;height:100%;display:block}#asmWin .asmth i{position:absolute;top:0;right:2px;font-style:normal;opacity:0;color:#fff}#asmWin .asmth:hover i{opacity:.9}#asmWin .asmft{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-top:2px}#asmWin .asmft .pri{margin-left:auto}#asmWin.asmfix .rzh{display:none!important}#asmWin.asmfix{resize:none}#asmWin .fwh button[data-ah]{min-width:22px;padding:0 4px;opacity:.9}#asmWin .fwh button[data-ah]:disabled{opacity:.3}#asmWin .fwh{background:transparent!important;border:0!important;box-shadow:none!important;padding:7px 8px 0 12px;gap:6px}#asmWin .fwt{display:flex;align-items:center;gap:5px;min-width:0;overflow:hidden;white-space:nowrap}#asmWin .asmti{font-size:9.5px;font-weight:500;color:#8d93a0;letter-spacing:.02em;margin-right:3px}#asmWin .asmch{font-size:10.5px;font-weight:600;padding:1px 8px;border-radius:9px;color:#fff;background:color-mix(in srgb,var(--tc) 30%,transparent);border:1px solid var(--tc);overflow:hidden;text-overflow:ellipsis;max-width:120px}#asmWin .asmtabs{display:flex;gap:16px;border-bottom:1px solid rgba(255,255,255,.1)}#asmWin .asmtabs button{background:none!important;border:0!important;border-bottom:2px solid transparent!important;border-radius:0!important;padding:3px 1px 5px!important;margin-bottom:-1px;font-size:12px;font-weight:500;color:#9aa0ac;box-shadow:none!important;min-height:0}#asmWin .asmtabs button.on{color:#fff;border-bottom-color:var(--tc)!important}#asmWin .asmrg{display:flex;align-items:center;gap:4px;flex-wrap:wrap}#asmWin .asmrg small{font-size:9.5px;color:#7d8390;margin-right:2px}#asmWin .asmrg button{font-size:10px!important;padding:1px 8px!important;min-height:0;border-radius:9px!important;background:transparent!important;border:1px solid rgba(255,255,255,.16)!important;color:#aeb2bd;box-shadow:none!important}#asmWin .asmrg button.on{background:rgba(255,255,255,.14)!important;color:#fff;border-color:rgba(255,255,255,.4)!important}#asmWin .asmbp{display:inline-flex;align-items:stretch}#asmWin .asmbp button{border-radius:9px 0 0 9px!important;border-right:0!important}#asmWin .asmbp select{appearance:none;-webkit-appearance:none;width:17px;height:auto;align-self:stretch;box-sizing:border-box;padding:0;margin:0;border:1px solid rgba(255,255,255,.16);border-radius:0 9px 9px 0;background:transparent url("data:image/svg+xml,%3Csvg xmlns=\'http://www.w3.org/2000/svg\' viewBox=\'0 0 10 10\'%3E%3Cpath d=\'M2 3.5 5 6.5 8 3.5\' fill=\'none\' stroke=\'%23aeb2bd\' stroke-width=\'1.4\'/%3E%3C/svg%3E") center/9px no-repeat;color:transparent;cursor:pointer;font-size:11px}#asmWin .asmbp select option{color:#000}#asmWin .asmcu{margin-top:-2px}#asmWin .asmcu input{flex:1;min-width:0}#asmWin .asmcu output{min-width:52px;text-align:right;color:#c9ccd4}';document.head.appendChild(st)}
window.ASM_T={fit:asmFit,lane:asmLane,tol:asmTol,open:asmOpen,openEnv:asmOpenEnv,gen:asmGenPts,save:asmSave,drop:asmDrop};
/* the clip Envelope editor is gone: its menu item and its lane pencils open this editor */
{const _o=openEnvEditor;openEnvEditor=function(t,c,k){try{asmOpenEnv(t,c,k||c.envShow||'vol')}catch(e){console.error('task ASM3',e);return _o.apply(this,arguments)}}}
/* ===== end of task ASM ===== */
