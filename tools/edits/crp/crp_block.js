/* ===== task CRP (10 Dec 2026, Ilja): clip repeats are ONE clip.
   Dragging the corner notch (top right, and now also top left) repeats the clip's content. The repeats are still ordinary clips in
   t.clips (playback, export, 421Thalamus note lists and the saved format stay what they were), but each one carries
   c.rg (repeat group id), c.rgL (length of one repeat, beats) and c.rgO (content offset where a whole repeat starts). A group is
   the chain of clips on one track with the same rg that touch end to start (so a copy pasted elsewhere is its own group).
   - drawn as one clip: the inner sides are drawn past the seam and clipped, so no rounded ends or outlines meet there; a faint
     dashed divider marks each repeat; the name and link mark only on the first
   - clicking any repeat selects them all, so they move, copy and delete together; inner edges are not handles
   - the outer edges and both notches make the clip longer or shorter in whole or cut repeats (one undo step)
   - all repeats share one link (task LK), so notes and clip envelopes (automation) edited on one change all
   - right-click: "Make this repeat a single clip" (leaves the group and its link), "Make all repeats separate clips"
   Old projects have no rg and behave exactly as before (nothing migrated). Cost: one small index per track per frame, only
   for tracks that hold repeats. */
const CRP={pad:12,padL:60,min:.25};/* padL: wide enough that the per-clip gain tag of a later repeat falls outside it */
function crpIdx(t){const z=t._crp;if(z&&z.n===FRN&&z.L===t.clips.length&&z.s===selC&&z.h===hovC&&z.k===SELCS.size)return z.m;
  const m=new Map(),rs=[];for(const c of t.clips)if(c.rg)rs.push(c);
  if(rs.length){rs.sort((a,b)=>a.start-b.start);const last=new Map();
    for(const c of rs){const p=last.get(c.rg);let e;if(p&&Math.abs(p.start+p.len-c.start)<1e-6){const pe=m.get(p.id);pe.f|=2;e={f:1,ch:pe.ch};pe.ch.ms.push(c)}else e={f:0,ch:{ms:[c],sel:false,hov:false}};m.set(c.id,e);last.set(c.rg,c)}
    for(const e of m.values()){const ch=e.ch;if(ch.done)continue;ch.done=1;for(const c of ch.ms){if(c.id===selC||SELCS.has(c.id))ch.sel=true;if(c.id===hovC)ch.hov=true}}}
  t._crp={n:FRN,L:t.clips.length,s:selC,h:hovC,k:SELCS.size,m};return m}
/* the group (chain) a clip belongs to: clip objects in time order; a lone clip is its own group */
function crpChain(t,c){const e=c&&c.rg?crpIdx(t).get(c.id):null;return e?e.ch.ms.slice():[c]}
const crpIsGrp=(t,c)=>!!(c&&c.rg&&crpChain(t,c).length>1);
/* drawing: the cache key knows the seams and whether the group is selected or hovered (the notches) */
{const _s=clipSig;clipSig=function(t,c){const r=_s.apply(this,arguments);if(!c||!c.rg||!t)return r;const e=crpIdx(t).get(c.id);return e?r+'|rg'+e.f+(e.ch.sel?'s':'')+(e.ch.hov?'h':''):r}}
{const _d=drawClip;drawClip=function(g,t,c,G,w){const e=c&&c.rg&&t?crpIdx(t).get(c.id):null;if(!e||!e.f)return _d.apply(this,arguments);
  const pl=e.f&1?CRP.padL:0,pr=e.f&2?CRP.pad:0,db=pl/V.ppb,k=Object.assign({},c,{start:c.start-db,off:(+c.off||0)-db,len:c.len+(pl+pr)/V.ppb});
  if(c.env){k.env={};for(const q in c.env){const p=c.env[q];k.env[q]=Array.isArray(p)?p.map(o=>Object.assign({},o,{b:o.b+db})):p}}
  if(pl){k.name='';delete k.link}k._crp=e;
  /* X0 is lowered while a later repeat draws, so its sticky left labels (gain tag) sit in the hidden part instead of at the seam */
  const ox=X0,cx=Math.max(G.x,ox);g.save();g.beginPath();g.rect(cx,G.y-3,G.x+G.w-cx,G.h+6);g.clip();let r;if(pl)X0=Math.min(ox,G.x-pl);
  try{r=_d.call(this,g,t,k,Object.assign({},G,{x:G.x-pl,w:G.w+pl+pr}),w);X0=ox;
    if(pl&&G.h>=8){g.globalAlpha=1;g.strokeStyle='rgba(255,255,255,.26)';g.lineWidth=1;g.setLineDash([2,3]);g.beginPath();g.moveTo(Math.round(G.x)+.5,G.y+2);g.lineTo(Math.round(G.x)+.5,G.y+G.h-2);g.stroke();g.setLineDash([])}}
  finally{X0=ox;g.restore()}return r}}
/* the name strip: the name only on the first repeat, no per-repeat "notes · bars" tag (it is drawn far right, outside the clip) */
{const _n=dsClipName;dsClipName=function(g,c,G){if(!(c&&c._crp))return _n.apply(this,arguments);if(!c.name)return;const a=[...arguments];a[2]=Object.assign({},G,{w:G.w+1e4});return _n.apply(this,a)}}
/* the notches: top right (more repeats to the right) and top left (to the left); on a group only at its two ends, shown while any
   repeat is selected or hovered */
ftS2Mark=function(g,c,G){if(G.w<30||G.h<16)return;const e=c._crp||null,f=e?e.f:0,on=e?(e.ch.sel||e.ch.hov):(c.id===selC||SELCS.has(c.id)||c.id===hovC);if(!on)return;
  const s=10,y=G.y;g.save();g.globalAlpha=1;g.lineWidth=1.2;g.lineCap='round';g.lineJoin='round';
  const tri=(x0,x1,x2)=>{g.beginPath();g.moveTo(x0,y);g.lineTo(x1,y);g.lineTo(x2,y+s);g.closePath();g.fillStyle='rgba(8,9,12,.62)';g.fill();g.strokeStyle='rgba(255,255,255,.55)';g.stroke()};
  if(!(f&2)){const x=G.x+G.w-s;tri(x,x+s,x+s);g.strokeStyle='#fff';g.beginPath();g.moveTo(x+s-6,y+2.2);g.lineTo(x+s-2.2,y+2.2);g.lineTo(x+s-2.2,y+6);g.stroke()}
  if(!(f&1)){const x=G.x;tri(x+s,x,x);g.strokeStyle='#fff';g.beginPath();g.moveTo(x+6,y+2.2);g.lineTo(x+2.2,y+2.2);g.lineTo(x+2.2,y+6);g.stroke()}
  g.restore()};
/* hit test: inner seams are not handles; the group's outer edges and both notches repeat */
{const _h=arrHit;arrHit=function(x,y){const r=_h.apply(this,arguments);if(!r||!r.c||!r.G)return r;const c=r.c,G=r.G,e=c.rg?crpIdx(r.t).get(c.id):null,f=e?e.f:0;
  if(f&2&&(r.zone==='res'||r.zone==='loopn'))r.zone='move';
  if(f&1&&r.zone==='resl')r.zone='move';
  if(!(f&1)&&(r.zone==='move'||r.zone==='resl')&&G.w>=30&&G.h>=16&&x-G.x<10&&y-G.y<10&&(x-G.x)+(y-G.y)<10)r.zone='loopl';
  if(e&&e.ch.ms.length>1){if(r.zone==='res')r.zone='loopn';else if(r.zone==='resl')r.zone='loopl'}
  return r}}
try{CUR.loopl='w-resize'}catch(e){}
/* clicking a repeat selects the whole group (then the block move carries all of it) */
arr.addEventListener('pointerdown',e=>{try{if(e.button!==0||e.shiftKey||e.altKey||e.metaKey||e.ctrlKey||RS)return;const{x,y}=arrPt(e);if(y<AY||x<X0)return;
  if(SELR&&inSelR(x,y))return;if(typeof laneAt==='function'&&laneAt(x,y))return;
  const H=arrHit(x,y);if(!H.c||!H.c.rg||H.zone!=='move'||(H.t&&H.t.frz))return;const ms=crpChain(H.t,H.c);if(ms.length<2)return;
  if(!SELCS.has(H.c.id)){SELR=null;SELCS.clear()}for(const q of ms)SELCS.add(q.id);dirty=true}catch(er){console.error('Fortuan 4:2:1 clip repeats',er)}},true);
/* dragging a notch or an outer edge */
function crpStart(t,c,side){const ms=crpChain(t,c),c0=ms[0],cN=ms[ms.length-1];
  const L=c.rg&&c.rgL>0?c.rgL:c.len,O=c.rg&&c.rgL>0?(+c.rgO||0):(+c.off||0),P=c.start-((+c.off||0)-O);
  const tm=ms.find(m=>Math.abs(m.len-L)<1e-6&&Math.abs((+m.off||0)-O)<1e-6)||ms.slice().sort((p,q)=>q.len-p.len)[0];
  const tmpl=JSON.parse(JSON.stringify(tm)),sh=(+tm.off||0)-O;if(sh&&tmpl.env)for(const q in tmpl.env){const p=tmpl.env[q];if(Array.isArray(p))for(const o of p)o.b=Math.round((o.b+sh)*1e6)/1e6}
  tmpl.off=O;tmpl.len=L;
  let link=null;for(const m of ms)if(m.link){link=m.link;break}if(!link)link=lkId();
  return{t,side,P,L,O,tmpl,id:c.rg||('R'+rid()),link,pool:ms.slice(),A0:c0.start,B0:cN.start+cN.len,A:c0.start,B:cN.start+cN.len,fi0:+c0.fi||0,fo0:+cN.fo||0,n:ms.length}}
function crpLay(C){const{t,P,L,O,A,B}=C,segs=[];let k=Math.floor((A-P)/L+1e-9);
  for(;segs.length<FTS2.max;k++){const u=P+k*L;if(u>=B-1e-9)break;const s=Math.max(A,u),e=Math.min(B,u+L);if(e-s>1e-6)segs.push([s,e,u])}
  const live=new Set(t.clips);
  segs.forEach(([s,e,u],i)=>{let m=C.pool[i];if(!m){m={};C.pool.push(m)}const id=m.id||rid();for(const q of Object.keys(m))delete m[q];
    Object.assign(m,JSON.parse(JSON.stringify(C.tmpl)));m.id=id;m.start=Math.round(s*1e6)/1e6;m.len=Math.round((e-s)*1e6)/1e6;const off=O+(s-u);m.off=Math.round(off*1e6)/1e6;
    const sh=O-off;if(sh&&m.env)for(const q in m.env){const p=m.env[q];if(Array.isArray(p))for(const o of p)o.b=Math.round((o.b+sh)*1e6)/1e6}
    m.fi=i===0?Math.min(C.fi0,m.len):0;m.fo=i===segs.length-1?Math.min(C.fo0,m.len):0;
    if(segs.length>1){m.rg=C.id;m.rgL=L;m.rgO=O;m.link=C.link}else{delete m.rg;delete m.rgL;delete m.rgO;if(C.tmpl.link)m.link=C.tmpl.link;else delete m.link}
    if(!live.has(m))t.clips.push(m);if(m.link)LK.base.set(m.id,lkSnap(m))});
  const keep=new Set(C.pool.slice(0,segs.length)),drop=new Set(C.pool.slice(segs.length));if(drop.size)t.clips=t.clips.filter(q=>!drop.has(q));
  for(const q of drop)LK.base.delete(q.id);C.n=segs.length;C.ms=[...keep];return segs.length}
function crpMove(e){const a=ad,{x}=arrPt(e),b=V.x+(x-X0)/V.ppb;
  if(!a.crp){if(Math.abs(x-a.x0)<4)return;if(a.t&&a.t.frz)return;if(LK.S!==S)lkBaseAll();pushUndo();a.crp=crpStart(a.t,a.c,a.k==='loopl'?'l':'r')}
  const C=a.crp,d=b-a.b0;
  if(C.side==='r')C.B=Math.max(C.A+CRP.min,snapA(C.B0+d,e.altKey));else C.A=Math.max(0,Math.min(C.B-CRP.min,snapA(C.A0+d,e.altKey)));
  crpLay(C);a.moved=true;dirty=true}
arr.addEventListener('pointermove',e=>{if(!(ad&&(ad.k==='loopn'||ad.k==='loopl')))return;e.stopImmediatePropagation();try{crpMove(e)}catch(er){console.error('Fortuan 4:2:1 clip repeats',er)}},true);
arr.addEventListener('pointerup',e=>{if(!(ad&&(ad.k==='loopn'||ad.k==='loopl')))return;const a=ad;ad=null;const C=a.crp;if(!C)return;
  SELR=null;SELCS.clear();if(C.ms.length>1)for(const q of C.ms)SELCS.add(q.id);selC=(C.ms[0]||a.c).id;changed(false);
  if(C.ms.length>1&&!UI.crpTold){UI.crpTold=1;try{saveUI()}catch(er){}toast('One clip with '+C.ms.length+' repeats: they move together and share notes and automation. Right-click a repeat to make it a single clip.')}},true);
/* Duplicate (menu, Mod+D) on a repeat copies the whole group after it */
{const _dc=dupClip;dupClip=function(t,c){if(!crpIsGrp(t,c))return _dc.apply(this,arguments);const ms=crpChain(t,c),A=ms[0].start,Bn=ms[ms.length-1].start+ms[ms.length-1].len,id='R'+rid(),nw=[];
  for(const m of ms){const k=JSON.parse(JSON.stringify(m));k.id=rid();k.start=m.start+(Bn-A);k.rg=id;t.clips.push(k);nw.push(k);if(k.link&&typeof LK==='object')LK.base.set(k.id,lkSnap(k))}
  SELCS.clear();for(const k of nw)SELCS.add(k.id);selC=nw[0].id}}
/* unlocking */
function crpUnlock(t,c){pushUndo();delete c.rg;delete c.rgL;delete c.rgO;if(c.link){delete c.link;LK.base.delete(c.id)}SELCS.clear();selC=c.id;changed(false);toast('This repeat is a single clip now: it moves and edits on its own.')}
function crpSplitAll(t,c){const ms=crpChain(t,c);pushUndo();for(const m of ms){delete m.rg;delete m.rgL;delete m.rgO}changed(false);toast(ms.length+' separate clips now. They stay linked copies: right-click › Make unique to edit one on its own.')}
{const _cm=clipMenu;clipMenu=function(x,y,t,c){CRP.menu=crpIsGrp(t,c)?{t,c}:null;try{return _cm.apply(this,arguments)}finally{CRP.menu=null}}}
{const _om=openMenu;openMenu=function(cx,cy,items){const M=CRP.menu;if(M&&Array.isArray(items)){CRP.menu=null;try{const{t,c}=M,ms=crpChain(t,c);
    items=items.filter(o=>!(o&&(o.label==='Make unique'||o.label==='Select linked copies')));
    const di=items.findIndex(o=>o&&o.label==='Delete clip');if(di>=0)items[di]=Object.assign({},items[di],{label:'Delete clip ('+ms.length+' repeats)',act:()=>{pushUndo();const D=new Set(ms);t.clips=t.clips.filter(k=>!D.has(k));if(PR.cid&&ms.some(m=>m.id===PR.cid))closePR();selC=null;SELCS.clear();changed(false)}});
    const add=[{head:'Repeats ('+ms.length+')'},{label:'Make this repeat a single clip',sub:'unlock it: it moves and edits on its own',dis:!!t.frz,act:()=>crpUnlock(t,c)},{label:'Make all repeats separate clips',sub:'still linked: edit one, all change',dis:!!t.frz,act:()=>crpSplitAll(t,c)}];
    let i=items.findIndex(o=>o&&o.label==='Duplicate as linked copy');if(i<0)i=items.findIndex(o=>o&&o.label==='Duplicate');
    items=i>=0?items.slice(0,i+1).concat(add,items.slice(i+1)):items.concat(['-'],add)}catch(e){console.error('Fortuan 4:2:1 clip repeats',e)}}return _om.call(this,cx,cy,items)}}
window.CRP_HOOKS={chain:id=>{const f=findClip(id);return f?crpChain(f.t,f.c).map(q=>q.id):[]},unlock:id=>{const f=findClip(id);if(f)crpUnlock(f.t,f.c)}};
/* ===== end of task CRP ===== */
