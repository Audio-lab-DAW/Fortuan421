/* ====== task TGF: groups read as a "map" (Ilja, 10 Dec): folding animates, member tracks sit indented inside a frame that wraps the group on the left,
   the group header looks like a folder tab, and any track can be grabbed and moved live (the others glide aside), into or out of a group ====== */
TG={D:200,IND:14,now:0,s:null,hv:new Map(),f:new Map(),m:new Map(),p:new Map(),raf:0,drag:null};
function tgEase(p){return 1-Math.pow(1-Math.min(1,Math.max(0,p)),3)}
function tgKAt(a,now){return a.k0+(a.k1-a.k0)*tgEase((now-a.t0)/TG.D)}
function tgK(t){const a=TG.f.get(t.id);if(!a)return null;if(TG.now-a.t0>=TG.D){TG.f.delete(t.id);return null}return tgKAt(a,TG.now)}
function tgOff(t){const q=TG.p.get(t.id);if(q!=null)return q;const a=TG.m.get(t.id);if(!a)return 0;const p=(TG.now-a.t0)/TG.D;if(p>=1){TG.m.delete(t.id);return 0}return a.d0*(1-tgEase(p))}
function tgRowH(t){return V.th+((t.lanes&&t.lanes.length)||0)*LH}
function tgRun(){if(TG.raf)return;const f=()=>{TG.raf=0;try{if(TG.drag&&TG.drag.ev)tgAutoScroll(TG.drag)}catch(e){}layoutRows();tgApplyDom();dirty=true;if(TG.f.size||TG.m.size||TG.p.size)TG.raf=requestAnimationFrame(f);else{layoutRows();tgApplyDom()}};TG.raf=requestAnimationFrame(f)}
/* the frame of each open group: from under its header to the end of its last shown track (content y) */
function tgSpans(){const out=[],ix=new Map();S.tracks.forEach((t,i)=>ix.set(t,i));const dr=TG.drag&&TG.drag.ids;
  for(const g of S.tracks){if(g.kind!=='group'||(dr&&dr.has(g.id)&&dr.size>1&&false))continue;const gi=ix.get(g),kg=TGKV.get(g);if(HIDT.has(g)&&kg==null)continue;
    const top=TRY[gi],hb=top+tgRowH(g)*(kg==null?1:kg);let bot=hb;
    for(const m of grpMembers(g,true)){if(dr&&dr.has(m.id)&&!dr.has(g.id))continue;const j=ix.get(m),k=TGKV.get(m);if(HIDT.has(m)&&k==null)continue;bot=Math.max(bot,TRY[j]+tgRowH(m)*(k==null?1:k))}
    out.push({g,d:grpAnc(g).length,top,hb,bot})}return out}
/* header rows: size while folding, glide while making room, hidden when folded away */
function tgApplyDom(){if(typeof hdrin==='undefined'||!hdrin)return;const dr=TG.drag&&TG.drag.ids;
  for(const el of hdrin.children){const id=el.dataset&&el.dataset.id;if(!id)continue;const t=trkById(id);if(!t)continue;const isH=el.classList.contains('hdr');if(!isH&&!el.classList.contains('lhd'))continue;
    const k=TGKV.get(t),o=TGO.get(t)||0;el.classList.toggle('hid',HIDT.has(t)&&k==null);
    if(k!=null){el.style.setProperty('height',((isH?V.th:LH)*k).toFixed(2)+'px','important');el.style.setProperty('min-height','0','important');el.style.setProperty('overflow','hidden','important');el.style.setProperty('box-sizing','border-box','important');el.style.opacity=Math.min(1,k*1.4).toFixed(3);el._tgk=1}
    else if(el._tgk){for(const p of['height','min-height','overflow','box-sizing'])el.style.removeProperty(p);el.style.opacity='';el._tgk=0}
    const tr=o?'0 '+o.toFixed(2)+'px':'';if((el._tgo||'')!==tr){el.style.translate=tr;el._tgo=tr}
    el.classList.toggle('tgdrag',!!(dr&&dr.has(id)))}
  tgBrackets()}
function tgBrackets(){const L=[...hdrin.querySelectorAll(':scope>.tgbr')],sp=tgSpans().filter(s=>s.bot-s.hb>1);let n=0;
  for(const s of sp){let b=L[n++];if(!b){b=document.createElement('i');b.className='tgbr';b.setAttribute('aria-hidden','true');hdrin.appendChild(b)}
    const l=s.d*TG.IND,css=`top:${s.hb.toFixed(2)}px;height:${(s.bot-s.hb).toFixed(2)}px;left:${l}px;width:calc(100% - ${l}px);--gc:${s.g.color}`;if(b._css!==css){b.style.cssText=css;b._css=css}}
  for(;n<L.length;n++)L[n].remove()}
const TGI={o:'<svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linejoin="round"><path d="M1.5 13V3.5h4.5l1.5 1.5h5.5v2"/><path d="M1.5 13l2.2-5.5h11L12.5 13z"/></svg>',c:ICGRP};
/* indent, numbers, the folder-tab look of a group header and its count */
function tgDecor(){if(typeof hdrin==='undefined'||!hdrin)return;const ix=new Map();S.tracks.forEach((t,i)=>ix.set(t.id,i));
  for(const el of hdrin.children){const id=el.dataset&&el.dataset.id;if(!id)continue;const t=trkById(id);if(!t)continue;const isH=el.classList.contains('hdr');if(!isH&&!el.classList.contains('lhd'))continue;
    const ml=grpAnc(t).length*TG.IND;if(el._tgml!==ml){el._tgml=ml;if(ml){el.style.setProperty('margin-left',ml+'px','important');el.style.setProperty('width','calc(100% - '+ml+'px)','important')}else{el.style.removeProperty('margin-left');el.style.removeProperty('width')}}
    if(!isH)continue;{const nb=el.querySelector('.tc>b'),s=String((ix.get(id)|0)+1);if(nb&&nb.textContent!==s)nb.textContent=s}
    const G=t.kind==='group';el.classList.toggle('tggrp',G);el.classList.toggle('tgfold',G&&!!t.fold);if(!G)continue;
    const b=el.querySelector('.gfold');if(b){b.classList.toggle('open',!t.fold);b.title=(t.fold?'Unfold':'Fold')+' the group (its tracks keep playing)'}
    const pic=el.querySelector('.pic');if(!pic)continue;if(!t.icon&&pic._tgf!==!!t.fold){pic._tgf=!!t.fold;pic.innerHTML=t.fold?TGI.c:TGI.o}
    const n=grpMembers(t,false).length,txt=String(n),tip=n+' track'+(n===1?'':'s')+' in this group'+(t.fold?' (folded away: click to unfold)':' (click to fold)');let c=pic.querySelector('.tgcnt');
    if(!c){c=document.createElement('i');c.className='tgcnt';pic.appendChild(c)}if(c.textContent!==txt)c.textContent=txt;if(pic.title!==tip)pic.title=tip}
  tgApplyDom()}
{const _bh=busHdrs;busHdrs=function(){const r=_bh.apply(this,arguments);try{tgDecor()}catch(e){console.error(e)}queueMicrotask(()=>{try{tgDecor()}catch(e){console.error(e)}})/* the Track controls grid rebuilds the header after this */;return r}}
/* the folder picture on a group header folds it too */
hdrin.addEventListener('click',e=>{const p=e.target.closest&&e.target.closest('.hdr.tggrp .pic');if(!p||TG.drag)return;const g=trkById(p.closest('.hdr').dataset.id);if(!g||g.kind!=='group')return;e.stopImmediatePropagation();g.fold=!g.fold;changed(true);dirty=true},true);
/* the arrangement: rows that fold keep their lane colour while they shrink or grow; an open group gets a bar in its colour down its tracks */
function tgCanvas(g,w,h){for(const[t,k]of TGKV){const i=S.tracks.indexOf(t),y=AY+TRY[i]-V.y,hh=tgRowH(t)*k;if(hh<.5||y>h||y+hh<AY)continue;g.fillStyle=i%2?TH.lane1:TH.lane0;g.fillRect(0,y,w,hh);g.fillStyle=t.color+'55';g.fillRect(X0,y,2,hh)}
  for(const s of tgSpans()){const y0=AY+s.top-V.y,y1=AY+s.bot-V.y;if(y1<AY||y0>h)continue;const c=s.g.color;g.save();
    if(s.bot-s.hb>1){g.globalAlpha=.05;g.fillStyle=c;g.fillRect(X0,AY+s.hb-V.y,w-X0,s.bot-s.hb)}
    g.globalAlpha=.9;g.fillStyle=c;const x=X0+3+s.d*4;g.beginPath();if(g.roundRect)g.roundRect(x,y0+3,3,Math.max(3,y1-y0-6),1.5);else g.rect(x,y0+3,3,Math.max(3,y1-y0-6));g.fill();g.restore()}}
{const _dg=drawGroupLanes;drawGroupLanes=function(g,w,h){_dg(g,w,h);try{tgCanvas(g,w,h)}catch(e){console.error(e)}}}
/* ---- live drag: which part of a header can be grabbed ---- */
function tgGrabOk(tg,h){if(!h||!h.classList.contains('hdr'))return false;return!tg.closest('button,input,select,textarea,a,label,[data-c],[data-a],[contenteditable="true"],.rsz,.lrz,.mrz,canvas,.vm,[role="slider"],.gfold,.lhd')}
function tgDepth(t){return t?grpAnc(t).length:0}
function tgPtrY(e){const r=arr.getBoundingClientRect();return(e.clientY-r.top)/ZOOM-AY+V.y}
function tgDragStart(T,e){const t=trkById(T.id);T.blk=[t,...(t.kind==='group'?grpMembers(t,true):[])];T.ids=new Set(T.blk.map(x=>x.id));T.order=S.tracks.slice();T.grp0=new Map(S.tracks.map(x=>[x.id,x.grp]));
  layoutRows();const i=S.tracks.indexOf(t);T.grab=tgPtrY(e)-TRY[i];T.d0=tgDepth(t);T.key=null;TG.drag=T;document.body.classList.add('tgdragging');
  /* the block must be together in the list: a group's tracks follow it */
  const rest=S.tracks.filter(x=>!T.ids.has(x.id)),at=rest.indexOf(S.tracks[S.tracks.indexOf(t)-1]);if(T.blk.some((x,j)=>S.tracks[i+j]!==x)){S.tracks=[...rest.slice(0,at+1),...T.blk,...rest.slice(at+1)];tgDomOrder()}
  for(const x of T.blk)TG.p.set(x.id,0);tgRun()}
function tgDomOrder(){const els=new Map(),anchor=[...hdrin.children].find(el=>!(el.dataset&&el.dataset.id)&&!el.classList.contains('tgbr'));for(const el of[...hdrin.children]){const id=el.dataset&&el.dataset.id;if(!id||!(el.classList.contains('hdr')||el.classList.contains('lhd')))continue;if(!els.has(id))els.set(id,[]);els.get(id).push(el)}
  const fr=document.createDocumentFragment();for(const t of S.tracks)for(const el of els.get(t.id)||[])fr.appendChild(el);hdrin.insertBefore(fr,anchor||null)}
/* the slot nearest to where the dragged block's top is, and the group it lands in */
function tgPlan(T,top,dx){const K=S.tracks.filter(x=>!T.ids.has(x.id)),t=T.blk[0],ret=t.kind==='return';let y=0,best=null;
  const vis=x=>!grpAnc(x).some(g=>g.fold);
  for(let j=0;j<=K.length;j++){const b=K[j];if(b&&!vis(b))continue;
    if(j>0||b){const a=K[j-1];let max=0,ch=[];if(a){const rep=vis(a)?a:grpAnc(a).filter(g=>g.fold).pop();ch=(rep.kind==='group'&&!rep.fold?[rep]:[]).concat(grpAnc(rep));max=rep.kind==='group'&&!rep.fold?tgDepth(rep)+1:tgDepth(rep)}
      const min=b?tgDepth(b):0;let d=Math.round(T.d0+dx/(TG.IND*1.6));if(ret)d=0;d=Math.max(min,Math.min(max,d));if(ret&&min>0){}else{const dist=Math.abs(y-top);if(!best||dist<best.dist){const par=d>0?ch.find(g=>tgDepth(g)===d-1)||null:null;best={j,d,par,dist,K}}}}
    if(b)y+=tgRowH(b)}
  if(!best)best={j:K.length,d:0,par:null,dist:0,K};return best}
function tgDragMove(T,e){T.ev={clientX:e.clientX,clientY:e.clientY};const t=T.blk[0],yy=tgPtrY(e),dx=(e.clientX-T.x0)/ZOOM,top=yy-T.grab,P=tgPlan(T,top,dx),key=P.j+'|'+(P.par?P.par.id:'');
  if(key!==T.key){const cur=S.tracks.indexOf(t),curPar=grpOf(t),nw=[...P.K.slice(0,P.j),...T.blk,...P.K.slice(P.j)];const same=nw.every((x,i)=>x===S.tracks[i])&&curPar===P.par;T.key=key;
    if(!same){layoutRows();const old=new Map();S.tracks.forEach((x,i)=>old.set(x,TRY[i]));S.tracks=nw;if(P.par)t.grp=P.par.id;else delete t.grp;
      for(const x of TG.m.keys())TG.m.delete(x);layoutRows();const now=performance.now();
      S.tracks.forEach((x,i)=>{if(T.ids.has(x.id)||HIDT.has(x))return;const base=TRY[i]-(TGO.get(x)||0),d0=old.get(x)-base;if(Math.abs(d0)>.5)TG.m.set(x.id,{d0,t0:now})});
      tgDomOrder();tgDecor()}}
  layoutRows();const hi=S.tracks.indexOf(t),base=TRY[hi]-(TGO.get(t)||0),off=top-base;for(const x of T.blk)TG.p.set(x.id,off);tgRun()}
function tgAutoScroll(T){const r=arr.getBoundingClientRect(),y=T.ev.clientY,a=r.top+AY*ZOOM,b=r.bottom-(BY||0)*ZOOM-20;let v=0;if(y<a+24)v=-Math.min(18,(a+24-y)/3);else if(y>b-24)v=Math.min(18,(y-b+24)/3);if(!v)return;const y0=V.y;V.y+=v;clampV();if(V.y!==y0)tgDragMove(T,T.ev)}
function tgDragEnd(T,keep){const t=T.blk[0];TG.drag=null;document.body.classList.remove('tgdragging');const now=performance.now();
  for(const x of T.blk){const o=TG.p.get(x.id)||0;TG.p.delete(x.id);if(Math.abs(o)>.5)TG.m.set(x.id,{d0:o,t0:now})}
  if(!keep){S.tracks=T.order.slice();for(const x of S.tracks){const g0=T.grp0.get(x.id);if(g0===undefined)delete x.grp;else x.grp=g0}TG.m.clear();renderHeaders();dirty=true;return false}
  const moved=S.tracks.some((x,i)=>x!==T.order[i]),g0=T.grp0.get(t.id),gch=(t.grp||undefined)!==(g0||undefined);
  if(!moved&&!gch){UNDO.pop();tgDecor();tgRun();return false}
  if(gch&&t.out){delete t.out}/* in a group it plays through the group's bus; taken out it plays into the master */
  changed(true);tgRun();
  if(gch){const g=grpOf(t),o=g0&&trkById(g0);toast(g?t.name+' moved into '+g.name+': it plays through the '+g.name+' bus.':t.name+' taken out of '+(o?o.name:'the group')+': it plays straight into the Master.')}
  return true}
const tgCss=document.createElement('style');tgCss.id='tgCss';{const Q='html body #hdrin#hdrin#hdrin#hdrin#hdrin#hdrin#hdrin';tgCss.textContent=
  Q+' .hdr.hdr.hid,'+Q+' .lhd.lhd.hid{display:none!important}'+
  Q+' .hdr.hdr.gm{box-shadow:none!important}'+Q+' .hdr.gm .tc{padding-left:0!important}'+
  Q+' .hdr.hdr.tggrp{background:linear-gradient(90deg,color-mix(in srgb,var(--c) 30%,transparent),color-mix(in srgb,var(--c) 8%,transparent) 80%)!important;border-top-left-radius:11px!important;box-shadow:inset 3px 0 0 var(--c),inset 0 2px 0 var(--c)!important}'+
  Q+' .hdr.hdr.tggrp.tgfold{border-bottom-left-radius:11px!important;box-shadow:inset 3px 0 0 var(--c),inset 0 2px 0 var(--c),inset 0 -2px 0 color-mix(in srgb,var(--c) 75%,transparent),0 3px 0 -1px color-mix(in srgb,var(--c) 35%,transparent)!important}'+
  Q+' .hdr.hdr.tggrp .nm{font-weight:700!important;letter-spacing:.02em}'+Q+' .hdr.hdr.tggrp .pic{cursor:pointer;color:var(--c)!important}'+
  Q+' .hdr.hdr.tggrp .tc .gfold{font-size:13px!important;width:18px!important;height:18px!important}'+
  Q+' .hdr.hdr.tggrp .pic{position:relative!important;overflow:visible!important}'+'#hdrin .tggrp .pic>.tgcnt{position:absolute;right:-5px;bottom:-4px;min-width:15px;height:15px;padding:0 4px;box-sizing:border-box;border-radius:8px;font:700 10px/15px Inter,system-ui,sans-serif;font-style:normal;text-align:center;color:#fff;background:var(--c);box-shadow:0 0 0 2px rgba(0,0,0,.55);pointer-events:none;z-index:3}'+'#hdrin .tggrp.tgfold .pic>.tgcnt{right:-6px;bottom:-5px;min-width:17px;height:17px;line-height:17px;font-size:11px}'+
  '#hdrin>.tgbr{position:absolute;pointer-events:none;z-index:6;box-sizing:border-box;border-left:3px solid var(--gc);border-bottom:2px solid color-mix(in srgb,var(--gc) 80%,transparent);border-bottom-left-radius:11px;background:linear-gradient(90deg,color-mix(in srgb,var(--gc) 18%,transparent),color-mix(in srgb,var(--gc) 8%,transparent) '+TG.IND+'px,transparent '+TG.IND+'px)}'+
  Q+' .hdr.hdr.tgdrag,'+Q+' .lhd.lhd.tgdrag{z-index:40!important;position:relative;background:color-mix(in srgb,var(--c) 16%,#1c1d23)!important;backdrop-filter:none!important;box-shadow:0 12px 30px rgba(0,0,0,.6),0 0 0 1px rgba(255,255,255,.22)!important}'+
  'body.tgdragging,body.tgdragging *{user-select:none!important;-webkit-user-select:none!important;cursor:grabbing!important}';document.head.appendChild(tgCss)}
