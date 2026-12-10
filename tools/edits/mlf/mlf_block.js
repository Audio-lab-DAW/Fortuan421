/* ===== task MLF (10 Dec 2026, Ilja): the Modulators tab grows up, and clip envelopes reach any knob =====
   Modulators (the column at the left of the devices): a Random modulator (steps, smooth, drift); every LFO, Random and Steps card gets
   Phase, Amount, a polarity switch (± or +) and Restart (Song: locked to the song position; Note: starts again on every new note on the
   track; Free: runs on its own clock); Steps get a step count (4 to 16) and real note lengths; every card gets ＋ (pick a target from a
   list of this track's controls, grouped by device) next to 🎯 (click a knob). Faster and triplet rates. Modulators still run once per
   screen frame (or 30 times a second in the background) and only on tracks that have modulators.
   Clip envelopes: besides Volume, Pan, Cutoff and Resonance a clip can carry an envelope for any device knob or send of its track
   (key 'e:'+parameter id in c.env), with its own loop length (c.envLoop[key] in beats, 0 = the clip's length; any length, like 3 or 5.5).
   They play as absolute values inside the clip, and the knob goes back to its own value outside the clip and when you stop.
   The page applies them with the automation tick; 421Thalamus and exports get them as ordinary parameter lanes (unrolled clip by clip,
   loop by loop), so the engine needed no change. */
const MLF={ver:0,cache:null,ck:'',cs:null,ids:null,idk:'',base:new Map(),wasPlay:false,pick:null,sw:0,n:0};
const MLE=k=>typeof k==='string'&&k.startsWith('e:');
MODT.rnd={n:'Random',c:'#ff9de2',ic:'<path d="M2 12h3V6h3v9h3V4h3v7h4"/>'};
MODSY.push(['1/32',.125],['1/16T',1/6],['1/8T',1/3],['1/4T',2/3],['16 bars',64]);
{const _n=modNew;modNew=function(type){if(type==='rnd')return{id:'m'+rid(),type,p:{mode:1,syn:true,sync:2,hz:2,uni:false,amt:1,rt:0,ph:0,sd:(Math.random()*1e4)|0},routes:[]};
  const m=_n.apply(this,arguments);if(m&&m.p&&type!=='vmap'){m.p.amt=1;if(type==='lfo'){m.p.rt=0;m.p.sd=(Math.random()*1e4)|0}if(type==='steps'){m.p.v2=1;m.p.sync=0;m.p.rt=0}}return m}}
function mlH(k,sd){const x=Math.sin(k*12.9898+(sd||0)*78.233)*43758.5453;return(x-Math.floor(x))*2-1}
function mlSm(c,sd){const k=Math.floor(c),ph=c-k,a=mlH(k-1,sd),z=mlH(k,sd);return a+(z-a)*(.5-.5*Math.cos(ph*Math.PI))}
/* a new note on the track (in a clip under the playhead, or played live) restarts a modulator set to Note */
function mlTrig(t,st,now,b){let ns=-1,lv=0;if(play.on)for(const c of t.clips){if(!c.notes||b<c.start||b>=c.start+c.len)continue;const L=b-c.start+(c.off||0);for(const n of c.notes)if(n.s<=L&&L<n.s+n.l&&c.start+n.s>ns)ns=c.start+n.s}
  for(const L of LIVE.values())if(L.hs&&L.hs.some(x=>x.t===t))lv=Math.max(lv,L.rt||1);const key=ns+'|'+lv;if(key!==st.tk){if(ns>=0||lv)st.tt=now;st.tk=key}}
/* position in cycles: per = beats per cycle (in time) or 0 with hz (free) */
function mlX(t,st,now,dt,b,per,hz,rt,ph){const bps=S.bpm/60,rate=per?bps/per:hz;let x;
  if(rt===1){mlTrig(t,st,now,b);x=(now-(st.tt||now))/1000*rate}else if(rt===2){st.fx=(st.fx||0)+dt*rate;x=st.fx}else x=per?(play.on?b:now/1000*bps)/per:now/1000*rate;return x+(ph||0)}
{const _mv=modVal;modVal=function(t,m,now,dt){const P=m.p||{},amt=P.amt==null?1:+P.amt;if(m.type!=='lfo'&&m.type!=='rnd'&&m.type!=='steps')return _mv.apply(this,arguments)*amt;
  const st=MOD.st.get(m.id)||{v:0,ph:0};MOD.st.set(m.id,st);const b=curDisp();let v=0;
  if(m.type==='steps'){const n=Math.max(2,Math.min(16,P.n|0||16)),per=MODSY[P.sync|0][1]/(P.v2?1:4),c=mlX(t,st,now,dt,b,per,0,P.rt|0,0),k=Math.floor(c),fr=c-k,i=((k%n)+n)%n,a=+P.st[i]||0,nx=+P.st[(i+1)%n]||0;
    v=fr<1-P.gl||!P.gl?a:a+(nx-a)*((fr-(1-P.gl))/P.gl);if(P.bi)v=v*2-1;st.ph=(i+fr)/n}
  else{const c=mlX(t,st,now,dt,b,P.syn?MODSY[P.sync|0][1]:0,+P.hz||1,P.rt|0,+P.ph||0),k=Math.floor(c),ph=c-k,sd=P.sd|0;st.ph=ph;
    if(m.type==='lfo'){const sh=MODSH[P.sh|0];v=sh==='sine'?Math.sin(ph*6.2832):sh==='triangle'?1-4*Math.abs(ph-.5):sh==='saw up'?ph*2-1:sh==='saw down'?1-ph*2:sh==='square'?(ph<.5?1:-1):sh==='random'?mlH(k,sd):mlSm(c,sd)}
    else v=(P.mode|0)===0?mlH(k,sd):(P.mode|0)===1?mlSm(c,sd):clamp(.65*mlSm(c,sd)+.45*mlSm(c*2.71+17.3,sd+7),-1,1);
    if(P.uni)v=v*.5+.5}
  v*=amt;st.v2=v;let H=MOD.hist.get(m.id);if(!H){H=[];MOD.hist.set(m.id,H)}H.push(v);if(H.length>120)H.shift();return v}}
/* the cards */
function mlName(t,m){const T=MODT[m.type]||{n:'Modulator'},o=S.tracks.find(x=>(x.mods||[]).includes(m))||t,same=(o.mods||[]).filter(x=>x.type===m.type);return same.length>1?T.n+' '+(same.indexOf(m)+1):T.n}
function mlFmt(k,v){v=+v;return k==='amt'||k==='gl'?Math.round(v*100)+'%':k==='ph'?Math.round(v*360)+'°':k==='hz'?v.toFixed(2)+' Hz':String(v)}
const mlSl=(k,l,mn,mx,st,v,tip)=>`<label class="mk" title="${tip||''}"><span>${l}</span><input type="range" data-mp="${k}" min="${mn}" max="${mx}" step="${st}" value="${v}"><output data-mlu="${k}">${mlFmt(k,v)}</output></label>`;
const mlSel=(k,opts,cur,tip)=>`<select data-mp="${k}" title="${tip||''}">${opts.map(([v,l])=>`<option value="${v}"${+v===+cur?' selected':''}>${l}</option>`).join('')}</select>`;
const MLSY=()=>MODSY.map((x,i)=>[i,x[0],x[1]]).sort((a,z)=>a[2]-z[2]).map(x=>[x[0],x[1]]);
const MLRT=[[0,'Song'],[1,'Note'],[2,'Free']],MLRTT='Restart. Song: locked to the song position. Note: starts again on every new note on this track. Free: runs on its own clock';
function mlRate(P){return`<button data-mp="syn" class="${P.syn?'on':''}" title="On: in time with the song. Off: free, in Hz">♩</button>${P.syn?mlSel('sync',MLSY(),P.sync|0,'Length of one cycle'):`<input type="range" data-mp="hz" min="0.05" max="20" step="0.05" value="${P.hz}"><output data-mlu="hz">${mlFmt('hz',P.hz)}</output>`}`}
const mlPol=(k,on,uniOn)=>`<button data-mp="${k}" class="mpol${on?' on':''}" title="${uniOn?'Unipolar: only moves up from the knob. Click for bipolar: up and down around it':'Bipolar: moves up and down around the knob. Click for unipolar: only up'}">${uniOn?'Uni':'Bi'}</button>`;
const mlTail=(P)=>`${mlSl('amt','Amt',0,1,.01,P.amt==null?1:P.amt,'Amount: scales every target of this modulator at once')}<div class="mrow"><span class="mlb">Restart</span>${mlSel('rt',MLRT,P.rt|0,MLRTT)}</div>`;
function mlHead(t,m,T){return`<div class="mct"><svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${T.ic}</svg><b>${esc(mlName(t,m))}</b><button data-mlo="tgt" title="Add a target: pick any control of this track from a list">＋</button><button data-mo="map" class="mmap${MOD.map===m.id?' on':''}" title="Map: then click any knob or slider in the devices to modulate it">🎯</button><button data-mo="pow" title="On / off">⏻</button><button data-mo="del" title="Remove">✕</button></div>`}
function mlRoutes(m,T){return m.routes.map((r,i)=>`<span class="mr" data-mr="${i}" title="Drag sideways to set the amount for this target · double-click to flip · ✕ removes"><b style="--d:${Math.abs(r.d)};--c:${r.d<0?'#ff8a8a':T.c}"></b>${esc(paLabel(r.pid).split(' · ').slice(1).join(' · ')||paLabel(r.pid))} <em>${Math.round(r.d*100)}%</em><i data-mrx="${i}">✕</i></span>`).join('')}
function mlCard(t,m){const T=MODT[m.type],P=m.p;let ctrl='';
  if(m.type==='lfo')ctrl=`<div class="mrow">${mlSel('sh',MODSH.map((s,i)=>[i,s]),P.sh|0,'Shape')}${mlPol('uni',P.uni,P.uni)}</div><div class="mrow">${mlRate(P)}</div>${mlSl('ph','Phase',0,1,.01,P.ph||0,'Where in the cycle it starts')}${mlTail(P)}`;
  else if(m.type==='rnd')ctrl=`<div class="mrow">${mlSel('mode',[[0,'Steps (sample and hold)'],[1,'Smooth'],[2,'Drift']],P.mode|0,'Steps: a new value every cycle. Smooth: glides to the next one. Drift: slow wandering')}${mlPol('uni',P.uni,P.uni)}</div><div class="mrow">${mlRate(P)}</div>${mlTail(P)}`;
  else{const n=Math.max(2,Math.min(16,P.n|0||16));ctrl=`<div class="mstep" style="grid-template-columns:repeat(${n},1fr)">${P.st.slice(0,n).map((v,i)=>`<i data-ms="${i}" style="--v:${v}"></i>`).join('')}</div><div class="mrow">${mlSel('n',[[4,'4'],[6,'6'],[8,'8'],[12,'12'],[16,'16']],n,'Number of steps')}${mlSel('sync',MLSY(),P.sync|0,'Length of one step')}${mlPol('bi',P.bi,!P.bi)}</div>${mlSl('gl','Glide',0,1,.05,P.gl||0,'Slides from one step to the next')}${mlTail(P)}`}
  return`<div class="mcard${m.off?' off':''}" data-mid="${m.id}" style="--c:${T.c}">${mlHead(t,m,T)}<canvas class="mscope"></canvas><div class="mctl mctl-${m.type}">${ctrl}</div><div class="mroutes">${mlRoutes(m,T)||'<small>No targets yet: ＋ picks one from a list, 🎯 then a knob.</small>'}</div></div>`}
{const _c=modCard;modCard=function(t,m){if(m.type==='lfo'||m.type==='rnd'||m.type==='steps')return mlCard(t,m);let r=_c.apply(this,arguments);
  if(m.type==='env'||m.type==='side'){const P=m.p;r=r.replace('<button data-mo="map"','<button data-mlo="tgt" title="Add a target: pick any control of this track from a list">＋</button><button data-mo="map"').replace('</div><div class="mroutes">',mlSl('amt','Amt',0,1,.01,P.amt==null?1:P.amt,'Amount: scales every target of this modulator at once')+'</div><div class="mroutes">')}return r}}
/* one modulator at a time: tabs on top (one per modulator), its picture on the left, its controls on the right, its targets below */
function mlSel1(t){const ms=t.mods||[];UI.mlTab=UI.mlTab||{};let id=UI.mlTab[t.id];if(!ms.some(m=>m.id===id))id=ms.length?ms[ms.length-1].id:null;return id}
{const _h=modColHtml;modColHtml=function(t){if(UI.modC||!(t.mods||[]).length)return _h.apply(this,arguments);const id=mlSel1(t),all=t.mods,sel=all.find(m=>m.id===id);
  const tabs=`<div class="mltabs" role="tablist">${all.map(m=>{const T=MODT[m.type]||{n:'Mod',c:'#999',ic:''};return`<button data-mlt="${m.id}" role="tab" aria-selected="${m===sel}" class="${m===sel?'on':''}${m.off?' moff':''}" style="--c:${T.c}" title="${esc(mlName(t,m))}${m.routes.length?' · '+m.routes.length+' target'+(m.routes.length>1?'s':''):''}"><svg viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${T.ic}</svg>${esc(mlName(t,m))}${m.routes.length?'<i>'+m.routes.length+'</i>':''}</button>`}).join('')}</div>`;
  const fake=Object.create(t);fake.mods=[sel];let r=_h.call(this,fake);r=r.replace('<div class="dev modcol"','<div class="dev modcol mlf"').replace('<div class="mlist">',tabs+'<div class="mlist">');return r}}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#fxin .modcol [data-mlt]');if(!b)return;e.stopPropagation();const t=curT();if(!t)return;UI.mlTab=UI.mlTab||{};UI.mlTab[t.id]=b.dataset.mlt;saveUI();renderFx()},true);
/* this track's controls, grouped by device, for the ＋ lists */
function mlParams(t,skip){try{paScan(performance.now())}catch(e){}const g=new Map();for(const[id,e]of PAREG){if(e.owner!==t||(skip&&skip(id)))continue;const p=String(e.label||paLabel(id)).split(' · ');const dev=p.length>2?p[1]:'Track',nm=p.length>2?p.slice(2).join(' · '):p.slice(1).join(' · ')||id;(g.get(dev)||g.set(dev,[]).get(dev)).push([id,nm])}return g}
function mlPickMenu(x,y,t,title,skip,pick,aim){const g=mlParams(t,skip),items=[{head:title}];if(aim)items.push({label:'🎯 Click a knob instead',sub:'In the devices or the mixer',act:aim},'-');
  for(const[dev,L]of g){items.push({head:dev});for(const[id,nm]of L)items.push({label:nm,act:()=>pick(id)})}if(items.length<3)items.push({label:'No controls on this track yet',dis:true});openMenu(x,y,items)}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#fxin .modcol [data-mlo="tgt"]');if(!b)return;const card=b.closest('.mcard'),t=curT(),m=card&&t&&(t.mods||[]).find(x=>x.id===card.dataset.mid);if(!m)return;const r=b.getBoundingClientRect();
  mlPickMenu(r.left,r.bottom+3,t,'Modulate a control of '+t.name,id=>m.routes.some(q=>q.pid===id),id=>{pushUndo();m.routes.push({pid:id,d:.35});changed(false);renderFx();toast('Modulating '+paLabel(id)+'. Drag the chip to set the amount.')},()=>{MOD.map=m.id;document.body.classList.add('modmap');renderFx();toast('Now click any knob or slider in the devices. Click elsewhere to cancel.')})});
/* a nicer add menu, with Random */
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#fxin .modcol [data-mo="add"]');if(!b)return;e.stopImmediatePropagation();e.preventDefault();const t=curT();if(!t)return;const r=b.getBoundingClientRect();
  const SUB={lfo:'A repeating wave, in time or free',rnd:'Random values: steps, smooth or slow drift',steps:'4 to 16 steps you draw, in time with the song',env:'Opens and closes with the notes on this track',side:'Follows the level of another track (ducking, pumping)',vmap:'Moving particles: up to 8 controls each follow one particle'};
  openMenu(r.left,r.bottom+3,[{head:'Add a modulator'},...['lfo','rnd','steps','env','side','vmap'].filter(k=>MODT[k]).map(k=>{const T=MODT[k];return{label:T.n,ic:`<svg viewBox="0 0 20 20" fill="none" stroke="${T.c}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${T.ic}</svg>`,sub:SUB[k],act:()=>{pushUndo();t.mods=t.mods||[];const m=modNew(k);t.mods.push(m);UI.modC=false;UI.mlTab=UI.mlTab||{};UI.mlTab[t.id]=m.id;saveUI();changed(false);renderFx()}}})])},true);
/* read-outs of the new sliders, and selects that change the card */
document.addEventListener('input',e=>{const sp=e.target.closest&&e.target.closest('#fxin .modcol [data-mp]');if(!sp)return;const o=sp.parentElement.querySelector('output[data-mlu]');if(o)o.textContent=mlFmt(sp.dataset.mp,sp.value)});
document.addEventListener('change',e=>{const sp=e.target.closest&&e.target.closest('#fxin .modcol select[data-mp="n"]');if(sp)renderFx()});

/* ---------- clip envelopes on any knob or send ---------- */
function mlBase(id){if(MLF.base.has(id))return MLF.base.get(id);const e=PAREG.get(id);try{return e?e.spec.n(e.get()):.5}catch(er){return .5}}
{const fb=f=>new Proxy({},{get:(o,k)=>MLE(k)?f(k.slice(2)):undefined});
  Object.setPrototypeOf(ENVNAME,fb(id=>{const l=String(paLabel(id)).split(' · ');return l.slice(1).join(' · ')||l[0]}));
  Object.setPrototypeOf(ENVDEF,fb(id=>mlBase(id)));Object.setPrototypeOf(ENVCOL,fb(id=>dsAutoCol('p:'+id)));Object.setPrototypeOf(EVIC,fb(()=>paIc()))}
function mlLoop(c,k){const L=c.envLoop&&+c.envLoop[k];return L>0?Math.min(L,c.len):c.len}
/* the ids that have clip envelopes (cached until the next edit) */
function mlIds(){const key=MLF.ver;if(MLF.ids&&MLF.idk===key&&MLF.is===S)return MLF.ids;const s=new Set();for(const t of S.tracks)for(const c of t.clips||[])if(c.env)for(const k in c.env)if(MLE(k)&&c.env[k]&&c.env[k].length)s.add(k.slice(2));MLF.ids=s;MLF.idk=key;MLF.is=S;return s}
/* one absolute lane per parameter: the knob's own value (or its automation) outside clips, the clip's envelope (looped) inside */
function mlUnroll(id,clips){const pa=(S.pauto||{})[id],hasPa=!!(pa&&pa.length&&!aqoOff(id)),bv=mlBase(id),baseAt=b=>hasPa?envAt(pa,b,bv):bv,out=[],E=1e-4,k='e:'+id;let end=-1e9;
  const paIn=(lo,hi)=>{if(hasPa)for(const q of pa)if(q.b>=lo&&q.b<hi)out.push(Object.assign({},q,{c:q.c||0}))};
  for(const c of[...clips].sort((a,z)=>a.start-z.start)){const s=Math.max(c.start,end),e=c.start+c.len;if(e<=s+E)continue;paIn(end,s);if(s-E>end)out.push({b:Math.max(0,s-E),v:baseAt(s-E),c:0});
    const P=c.env[k],L=mlLoop(c,k);for(let r=Math.floor((s-c.start)/L+1e-9);c.start+r*L<e-E;r++){const o=c.start+r*L,lo=Math.max(o,s),hi=Math.min(o+L,e);out.push({b:lo,v:envAt(P,lo-o,.5),c:0});
      for(const q of P){const bb=o+q.b;if(bb>lo+E&&bb<hi-2*E)out.push(Object.assign({},q,{b:bb,c:q.c||0}))}out.push({b:hi-E,v:envAt(P,hi-E-o,.5),c:0})}
    out.push({b:e,v:baseAt(e),c:0});end=e}
  paIn(end,1e12);return out.sort((a,z)=>a.b-z.b)}
function mlMerged(){const ids=mlIds();if(!ids.size)return null;const key=MLF.ver;if(play.on&&MLF.cache&&MLF.ck===key&&MLF.cs===S)return MLF.cache;const M={};
  for(const t of S.tracks){const by=new Map();for(const c of t.clips||[]){if(!c.env)continue;for(const k in c.env){if(!MLE(k))continue;const P=c.env[k];if(!P||!P.length||(c.envOff&&c.envOff[k]))continue;const id=k.slice(2);(by.get(id)||by.set(id,[]).get(id)).push(c)}}
    for(const[id,cl]of by)M[id]=mlUnroll(id,cl)}
  MLF.cache=M;MLF.ck=key;MLF.cs=S;return M}
{const _ch=changed;changed=function(){MLF.ver++;return _ch.apply(this,arguments)}}
/* the page plays them with the automation tick; the knob's own value is kept while stopped and put back on stop */
function mlTick(now){if(!S||!S.tracks)return;if(!play.on){if(MLF.wasPlay){MLF.wasPlay=false;for(const[id,v]of MLF.base){const e=PAREG.get(id);if(!e)continue;try{e.set(e.spec.v(v));PALAST.set(id,v)}catch(er){}}try{paintAll(document)}catch(er){}if(typeof sgSoon==='function')sgSoon()}
    const ids=mlIds();if(ids.size)for(const id of ids){const e=PAREG.get(id);if(!e)continue;try{MLF.base.set(id,e.spec.n(e.get()))}catch(er){}}return}
  const M=mlMerged();if(!M)return;MLF.wasPlay=true;const b=curDisp();let touched=false;
  for(const id in M){if(aqoOff(id))continue;const e=PAREG.get(id);if(!e)continue;const n=envAt(M[id],b,.5);let cur;try{cur=e.spec.n(e.get())}catch(er){continue}if(Math.abs(cur-n)<5e-4)continue;try{e.set(e.spec.v(n))}catch(er){continue}PALAST.set(id,n);touched=true}
  if(touched&&(MLF.n++)%2===0){try{paintAll($('#fxin')||document)}catch(er){}if(typeof sgSoon==='function')sgSoon()}}
{const _pt=paTick;paTick=function(now){const r=_pt.apply(this,arguments);try{mlTick(now)}catch(e){if(!mlTick._e){mlTick._e=1;console.warn('MLF clip envelopes',e)}}return r}}
/* 421Thalamus and exports read parameter lanes: they see the merged lanes */
function mlWith(fn){if(MLF.sw)return fn();let M=null;try{M=mlMerged()}catch(e){}if(!M)return fn();const pa0=S.pauto;MLF.sw=1;S.pauto=Object.assign({},pa0||{},M);try{return fn()}finally{S.pauto=pa0;MLF.sw=0}}
{const _a=nbAutoList;nbAutoList=function(){const a=arguments,th=this;return mlWith(()=>_a.apply(th,a))}}
{const _s=nbAutoSync;nbAutoSync=function(){const a=arguments,th=this;return mlWith(()=>_s.apply(th,a))}}
{const _p=mxPaPlan;mxPaPlan=function(){const a=arguments,th=this;return mlWith(()=>_p.apply(th,a))}}
/* lanes: a looped envelope is drawn repeated over the whole clip, with a mark where each loop starts */
function mlRep(P,L,len){const out=[];for(let o=0;o<len-1e-6;o+=L){const hi=Math.min(L,len-o);out.push({b:o,v:envAt(P,0,.5)});for(const q of P)if(q.b>0&&q.b<hi-1e-4)out.push(Object.assign({},q,{b:o+q.b,c:q.c||0}));out.push({b:o+hi-1e-4,v:envAt(P,hi-1e-4,.5)})}return out}
{const _d=drawLanes;drawLanes=function(g,w,h){const sw=[];try{S.tracks.forEach((t,i)=>{if(!t.lanes||HIDT.has(t))return;t.lanes.forEach((k,j)=>{if(!MLE(k))return;for(const c of t.clips){const P=c.env&&c.env[k],L=c.envLoop&&+c.envLoop[k];if(!(L>0)||L>=c.len||!P||!P.length)continue;sw.push([c,k,P,i,j,L]);c.env[k]=mlRep(P,L,c.len)}})})}catch(e){}
  try{return _d.apply(this,arguments)}finally{for(const[c,k,P]of sw)c.env[k]=P;
    try{for(const[c,k,P,i,j,L]of sw){const top=AY+TRY[i]+V.th+j*LH-V.y;if(top>h||top+LH<AY)continue;g.save();g.strokeStyle='rgba(255,255,255,.35)';g.setLineDash([2,3]);g.lineWidth=1;for(let o=L;o<c.len-1e-6;o+=L){const x=Math.round(X0+(c.start+o-V.x)*V.ppb)+.5;if(x<X0||x>w)continue;g.beginPath();g.moveTo(x,top+2);g.lineTo(x,top+LH-2);g.stroke()}g.restore()}}catch(e){}}}}
/* the Envelopes window: rows for knob envelopes, ＋ to add one, and a loop length */
function mlEnvAdd(t,c,id){if(!c.env)c.env={};const k='e:'+id;pushUndo();if(!c.env[k])c.env[k]=[];t.lanes=t.lanes||[];if(!t.lanes.includes(k))t.lanes=[...t.lanes,k];if(ENVW&&ENVW.c===c)ENVW.k=k;changed(false);try{renderHeaders()}catch(e){}renderEnvEditor();toast('Envelope for '+paLabel(id)+'. Pick a shape and Apply, or draw it in its lane.')}
function mlEnvUI(){const w=$('#envWin');if(!w||!ENVW)return;const{t,c,k}=ENVW,evl=w.querySelector('.evl');if(!evl||evl.querySelector('.mleadd'))return;c.env=c.env||{};
  const SI=d=>`<svg viewBox="0 0 16 16"><path d="${d}" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"/></svg>`;
  const rows=Object.keys(c.env).filter(MLE).map(q=>{const on=!(c.envOff&&c.envOff[q]),lane=t.lanes&&t.lanes.includes(q),L=c.envLoop&&+c.envLoop[q];return`<div class="evr${q===k?' sel':''}" data-ek="${q}" style="--ec:${dsAutoCol(q)}">${EVIC[q]}<b title="${esc(paLabel(q.slice(2)))}">${esc(ENVNAME[q])}${L>0&&L<c.len?' <i class="mlel">↻ '+(+L.toFixed(3))+'</i>':''}</b><canvas class="evp" data-ek="${q}"></canvas><small>${(c.env[q]||[]).length}</small><label class="tgl" title="Active"><input type="checkbox" data-eo="on"${on?' checked':''}><i></i></label><button data-eo="lane" class="evb${lane?' on':''}" title="Show as a lane under the track">${SI('M2 4h12M2 8h12M2 12h7')}</button><button data-mle="rm" class="evb" title="Remove this envelope">${SI('M4 4l8 8M12 4l-8 8')}</button></div>`}).join('');
  evl.insertAdjacentHTML('beforeend',rows+`<button class="mleadd" data-mle="add" title="An envelope for any knob of this track's devices, or a send">＋ Device knob or send</button>`);
  if(MLE(k)){const h5=w.querySelector('.evgen h5'),L=c.envLoop&&+c.envLoop[k]||0,OPT=[[0,'Clip'],[1,'1 beat'],[2,'2 beats'],[4,'1 bar'],[8,'2 bars'],[16,'4 bars']];
    if(h5)h5.insertAdjacentHTML('afterend',`<div class="evrt mleloop" title="Loop length of this envelope. Clip: as long as the clip. Any number of beats works too, like 3 or 5.5, so a short loop drifts against the clip"><span>Loop</span><div class="seg">${OPT.map(([v,l])=>`<button data-mll="${v}" class="${Math.abs((L||0)-v)<1e-6?'on':''}">${l}</button>`).join('')}</div><input type="number" data-mll="free" min="0.25" max="256" step="0.25" value="${L||''}" placeholder="beats"></div>`)}}
{const _r=renderEnvEditor;renderEnvEditor=function(){const r=_r.apply(this,arguments);try{mlEnvUI()}catch(e){console.warn('MLF envelopes window',e)}return r}}
{const _g=envGen;envGen=function(c,k,o){const L=MLE(k)&&c.envLoop&&+c.envLoop[k];if(!(L>0)||L>=c.len)return _g.apply(this,arguments);const l0=c.len;c.len=L;try{return _g.apply(this,arguments)}finally{c.len=l0}}}
function mlSetLoop(v){if(!ENVW)return;const{c,k}=ENVW;if(!MLE(k))return;pushUndo();c.envLoop=c.envLoop||{};if(v>0)c.envLoop[k]=Math.min(256,Math.max(.25,v));else delete c.envLoop[k];changed(false);dirty=true;renderEnvEditor()}
document.addEventListener('click',e=>{const w=$('#envWin');if(!w||!ENVW||!w.contains(e.target)&&!(e.target.closest&&e.target.closest('[data-mle]')))return;const b=e.target.closest&&e.target.closest('[data-mle],[data-mll]');if(!b)return;const{t,c}=ENVW;
  if(b.dataset.mll!=null){if(b.dataset.mll!=='free')mlSetLoop(+b.dataset.mll);return}
  if(b.dataset.mle==='rm'){const row=b.closest('[data-ek]'),q=row&&row.dataset.ek;if(!MLE(q))return;pushUndo();delete c.env[q];if(c.envOff)delete c.envOff[q];if(c.envLoop)delete c.envLoop[q];if(!t.clips.some(x=>x.env&&x.env[q]))t.lanes=(t.lanes||[]).filter(x=>x!==q);if(ENVW.k===q)ENVW.k='vol';changed(false);try{renderHeaders()}catch(er){}renderEnvEditor();return}
  if(b.dataset.mle==='add'){const r=b.getBoundingClientRect();mlPickMenu(r.left,r.bottom+3,t,'Envelope for a control of '+t.name,id=>id==='t:'+t.id+':vol'||id==='t:'+t.id+':pan'||!!(c.env&&c.env['e:'+id]),id=>mlEnvAdd(t,c,id),()=>{MLF.pick={t,c};try{if(curT()!==t)selectTrack(t.id);renderFx()}catch(er){}document.body.classList.add('modmap');toast('Click any knob or send of '+t.name+' in the devices or the mixer. Esc cancels.')})}});
document.addEventListener('change',e=>{const i=e.target.closest&&e.target.closest('#envWin input[data-mll="free"]');if(i)mlSetLoop(+i.value)});
document.addEventListener('pointerdown',e=>{if(!MLF.pick)return;const k=e.target.closest&&e.target.closest('#fxin [data-c],#devWin [data-c],#mixWin [data-c]');if(!k){if(e.target.closest&&e.target.closest('#fx,#devWin,#mixWin'))return;MLF.pick=null;document.body.classList.remove('modmap');return}
  e.preventDefault();e.stopImmediatePropagation();const{t,c}=MLF.pick;MLF.pick=null;document.body.classList.remove('modmap');const pid=ct2pa(k.dataset.c,curT()||t);try{paScan(performance.now())}catch(er){}
  if(!pid||!PAREG.has(pid)){toast('That control cannot have an envelope yet.');return}if(pid.split(':')[1]!==String(t.id)){toast('That control is on another track. Pick one of '+t.name+'.');return}if(pid==='t:'+t.id+':vol'||pid==='t:'+t.id+':pan'){toast('Volume and Pan have their own envelope rows.');return}mlEnvAdd(t,c,pid)},true);
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&MLF.pick){MLF.pick=null;document.body.classList.remove('modmap')}});
{const st=document.createElement('style');st.textContent=`#fxin .mcard .mpol{min-width:30px;font:var(--fw6) var(--fs1) var(--ffu)}#fxin .modcol.mlf .mctl-steps .mrow select[data-mp="n"]{flex:0 0 42px}#fxin .mcard .mrow>select{flex:1;min-width:0}#fxin .mcard .mlb{font-size:var(--fs1);color:#9aa0b0;width:44px;flex:none}
#fxin .mct button[data-mlo]{font-weight:var(--fw6)}
#fxin .modcol.mlf{min-width:400px!important;max-width:440px!important}
#fxin .modcol.mlf .mltabs{display:flex;gap:3px;overflow-x:auto;overflow-y:hidden;flex:none;scrollbar-width:none;margin-top:-2px}#fxin .modcol.mlf .mltabs::-webkit-scrollbar{display:none}
#fxin .modcol.mlf .mltabs button{display:flex;align-items:center;gap:4px;min-height:22px;height:22px;padding:0 7px;border-radius:6px;font:var(--fw6) var(--fs1) var(--ffu);white-space:nowrap;flex:none;color:#c9ccd6;background:rgba(255,255,255,.05);border:1px solid transparent}
#fxin .modcol.mlf .mltabs button svg{width:13px;height:13px;color:var(--c)}#fxin .modcol.mlf .mltabs button i{font-style:normal;opacity:.6;font-size:.9em}
#fxin .modcol.mlf .mltabs button.on{color:#fff;background:color-mix(in srgb,var(--c) 22%,transparent);border-color:color-mix(in srgb,var(--c) 60%,transparent)}#fxin .modcol.mlf .mltabs button.moff{opacity:.5}
#fxin .modcol.mlf .mlist:not(.mgrid2)>.mcard{display:grid;grid-template-columns:118px minmax(0,1fr);grid-template-rows:auto minmax(0,1fr) auto;gap:4px 8px;padding:5px 7px;min-height:0;overflow:hidden}
#fxin .modcol.mlf .mcard>.mct{grid-column:1/3}#fxin .modcol.mlf .mcard>.mscope{grid-column:1;grid-row:2;width:118px;height:100%!important;min-height:40px}
#fxin .modcol.mlf .mcard>.mctl{grid-column:2;grid-row:2;display:grid;grid-template-columns:1fr 1fr;gap:3px 8px;align-content:start;min-height:0;overflow:hidden}
#fxin .modcol.mlf .mcard>.mctl>.mstep{grid-column:1/3;height:30px}
#fxin .modcol.mlf .mcard>.mroutes{grid-column:1/3;flex-wrap:nowrap;overflow-x:auto;scrollbar-width:none;min-height:20px}
#fxin .modcol.mlf .mcard .mk{grid-template-columns:34px minmax(0,1fr) 34px;gap:3px}#fxin .modcol.mlf .mcard .mk output{font-size:var(--fs1)}
#fxin .modcol.mlf .mcard select,#fxin .modcol.mlf .mcard .mrow button{min-height:20px;height:20px}#fxin .modcol.mlf .mcard .mlb{width:auto;margin-right:2px}#envWin .mleadd{margin:6px 4px 2px;min-height:24px;font-size:var(--fs1);border-style:dashed;opacity:.85}#envWin .mleadd:hover{opacity:1}
#envWin .mleloop{display:flex;align-items:center;gap:6px;flex-wrap:wrap;margin:2px 0 6px}#envWin .mleloop input{width:64px;min-height:22px;font-size:var(--fs1)}#envWin .evr .mlel{font-style:normal;font-weight:var(--fw5,500);opacity:.7;font-size:var(--fs1)}`;document.head.appendChild(st)}
/* ===== end of task MLF ===== */
