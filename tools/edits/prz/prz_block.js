/* ===== task PRZ (Ilja, 13 Dec 2026): pad and key pressure (aftertouch) everywhere.
   Press harder on a held Push 1 pad (or a key of any MIDI keyboard that sends aftertouch) and the track's instrument answers.
   How: pressure is a modulator type, "Pressure", in the Modulators tab (the same t.mods / routes / modTick as Envelope and Sidechain),
   so it moves any knob of the track, and it reaches 421Thalamus as knob values exactly like those (no engine change, no native build).
   The first time you press on a track whose instrument has no Pressure modulator, one is added with a natural target for that
   instrument (filter cutoff on synths, bow pressure on bowed/blown Resonant Matter and Filament, Charge on Proxima Centauri, ...).
   Remove it with its ✕ and it is never added again on that track (＋ > Pressure brings it back); ⏻ switches it off.
   Per pad: each pad (key) keeps its own pressure; the track follows the hardest pressed one. Channel pressure (Push "Whole grid",
   most keyboards) counts as one value for every held note. A small dead zone and a curve ("feel") make a normal hit not count.
   On/off: Settings > Record and MIDI > Controllers (Pressure: On/Off and Feel), the Push 1's own Pressure choice (Off / Per pad /
   Whole grid; now Per pad by default), the command "Pad and key pressure on or off", and each track's Pressure modulator (⏻, ✕).
   CPU: nothing runs on its own. A pressure message stores one number; the value is worked out in the existing modulator step
   (modTick, the frame batch) only for tracks that have a Pressure modulator. No timer, loop, canvas or meter of its own.
   MPE controllers (member channels 2..16 with MPE on) keep their own per-note path (task FT-F14b). */
const PRZ={k:new Map(),lt:new Map(),raw:-1,told:new Set(),miss:new Map(),n:0,add:false};
const PRZFEEL={soft:{th:.03,ex:.75},norm:{th:.08,ex:1},firm:{th:.16,ex:1.5}};
/* per instrument: the control pressure moves, and how far (a route depth); first match that exists on the track wins */
const PRZDEF={venom:[['i:','fc',.35]],plant:[['c:','pl:morph',.35]],wtab:[['c:','wt:cut',.35]],orb:[['c:','ob:idx',.35]],vfm:[['c:','vf:idx',.35]],fm6:[['c:','f6:l2',.3]],
  saw:[['c:','i:cutoff',.35]],square:[['c:','i:cutoff',.35]],pad:[['c:','i:cutoff',.3]],strings:[['c:','i:cutoff',.3]],pluck:[['c:','i:cutoff',.35]],keys:[['c:','i:cutoff',.3]],
  sub:[['c:','i:cutoff',.3]],bass:[['c:','i:cutoff',.35]],reese:[['c:','i:cutoff',.35]],bball:[['c:','bb:bfol',.35]],psyb:[['c:','pb:cut',.3]],sbass:[['c:','sb:cut',.35]],
  growl:[['c:','grw:mouth',.4]],acid:[['c:','ac:cut',.35]],acen:[['c:','acen:charge',.3]],crk:[['c:','ck:shp',.3]],quasar:[['c:','qs:bharm',.3]],kick:[['c:','k:drive',.3]],
  zsnare:[['c:','pz:snap',.3]],zclap:[['c:','pz:freq',.3]],zhat:[['c:','pz:tone',.3]],ztom:[['c:','pz:skin',.3]],perc:[['c:','pc:bright',.35]],sampler:[['c:','sm:cut',.35]],
  emit:[['c:','em:frc1',.35]],vgrain:[['c:','vg:num',.3]],sfx:[['c:','sf:tone',.35]],vxsyn:[['c:','vxs:vib',.4]],vxkit:[['c:','vxk:dec',.3]],
  rmat:[['c:','rm:bpres',.45,'bow'],['c:','rm:bright',.35]],fila:[['c:','fl:bpres',.45,'bow'],['c:','fl:bright',.35]]};
const przOn=()=>!(UI.prz&&UI.prz.off);
const przFeelK=()=>(UI.prz&&PRZFEEL[UI.prz.feel])?UI.prz.feel:'norm';
function przSet(k,v){UI.prz=Object.assign({},UI.prz||{},{[k]:v});try{saveUI()}catch(e){}if(k==='off'){if(v)PRZ.k.clear();toast(v?'Pad and key pressure is off.':'Pad and key pressure is on: press harder on a held pad or key.')}try{przPaint()}catch(e){}}
/* Push 1 sends pressure only when it is asked to: Per pad is the new default (once; your own choice stays) */
if(!UI.przInit){UI.przInit=1;try{if(!UI.p1||UI.p1.at===undefined)p1Set('at','poly');else saveUI()}catch(e){}}
/* the tracks a pressure message belongs to: the track(s) playing that note, else every track with a held note, else the selected one */
function przTracks(key){const out=new Set();if(key){const L=LIVE.get(key);if(L&&L.hs)for(const x of L.hs)if(x&&x.t)out.add(x.t)}
  if(!out.size)for(const L of LIVE.values())if(L&&L.hs)for(const x of L.hs)if(x&&x.t)out.add(x.t);if(!out.size){const t=curT&&curT();if(t)out.add(t)}return out}
function przFeed(id,liveKey,v){if(!przOn())return;v=clamp(+v||0,0,1);const now=performance.now();PRZ.n++;
  for(const t of przTracks(liveKey)){if(!t||t.kind==='audio')continue;let M=PRZ.k.get(t.id);if(!M){M=new Map();PRZ.k.set(t.id,M)}if(v>0)M.set(id,v);else M.delete(id);PRZ.lt.set(t.id,now);
    if(v>.2&&!t.przNo&&!(t.mods||[]).some(m=>m.type==='prs'))przAuto(t,now)}}
function przDrop(id){for(const M of PRZ.k.values())M.delete(id)}
/* the control pressure moves on this instrument by default: [pid, depth] or null */
function przDefault(t){const I=t&&t.inst;if(!I)return null;try{paScan(performance.now())}catch(e){}const L=PRZDEF[I.preset]||[];
  for(const[pre,k,d,cond]of L){if(cond==='bow'&&!/bow|breath|blow/i.test(String(I.exc||'')))continue;const id=pre+t.id+':'+k;if(PAREG.has(id))return[id,d]}
  for(const[id,e]of PAREG){if(e.owner!==t||!/^[ci]:/.test(id))continue;if(/cutoff|bright|tone|frequency|charge/i.test(String(e.label||'').split(' · ').slice(-1)[0]))return[id,.3]}return null}
function przNew(t){const m=modNew('prs'),D=przDefault(t);if(D)m.routes.push({pid:D[0],d:D[1]});return m}
function przAuto(t,now){if(now-(PRZ.miss.get(t.id)||0)<1500)return;const D=przDefault(t);if(!D){PRZ.miss.set(t.id,now);return}
  const m=modNew('prs');m.routes.push({pid:D[0],d:D[1]});t.mods=t.mods||[];t.mods.push(m);UI.mlTab=UI.mlTab||{};UI.mlTab[t.id]=m.id;try{changed(false)}catch(e){}
  if(curT&&curT()===t)try{renderFx()}catch(e){}
  const nm=String(paLabel(D[0])).split(' · ').slice(-1)[0];if(!PRZ.told.has(t.id)){PRZ.told.add(t.id);toast('Pressure now moves '+nm+' on '+t.name+'. Change or remove it in Modulators > Pressure.')}}
/* the track's pressure right now: the hardest pressed pad, after the dead zone and the feel curve; nothing held for 0.3 s = 0 */
function przRaw(t,cv){const M=PRZ.k.get(t.id);if(!M||!M.size||!przOn())return 0;const now=performance.now();let held=false;
  for(const L of LIVE.values())if(L&&L.hs&&L.hs.some(x=>x.t===t)){held=true;break}
  if(held)PRZ.lt.set(t.id,now);else if(now-(PRZ.lt.get(t.id)||0)>300){M.clear();return 0}
  let r=0;for(const v of M.values())if(v>r)r=v;const F=PRZFEEL[cv===1?'soft':cv===3?'firm':cv===2?'norm':przFeelK()];if(r<=F.th)return 0;return Math.pow((r-F.th)/(1-F.th),F.ex)}
MODT.prs={n:'Pressure',c:'#7ee0a1',ic:'<path d="M10 2.5v8"/><path d="M6.5 7 10 10.5 13.5 7"/><path d="M3.5 13.5c2 2.2 11 2.2 13 0"/>'};
{const _n=modNew;modNew=function(type){if(type==='prs')return{id:'m'+rid(),type:'prs',p:{amt:1,cv:0,sm:60},routes:[]};return _n.apply(this,arguments)}}
{const _mv=modVal;modVal=function(t,m,now,dt){if(m.type!=='prs')return _mv.apply(this,arguments);const P=m.p||{},st=MOD.st.get(m.id)||{v:0};MOD.st.set(m.id,st);
  const x=przRaw(t,P.cv|0),sm=Math.max(0,+P.sm||0),tc=x>st.v?Math.max(6,sm*.35):Math.max(6,sm);st.v+=(x-st.v)*(1-Math.exp(-dt*1000/tc));if(st.v<1e-4&&x===0)st.v=0;
  const v=st.v*(P.amt==null?1:+P.amt);st.v2=v;let H=MOD.hist.get(m.id);if(!H){H=[];MOD.hist.set(m.id,H)}H.push(v);if(H.length>120)H.shift();return v}}
function przCard(t,m){const T=MODT.prs,P=m.p||{};
  const ctrl=`<div class="mrow">${mlSel('cv',[[0,'Feel from Settings'],[1,'Soft (light touch)'],[2,'Normal'],[3,'Firm (press hard)']],P.cv|0,'How hard you must press: a dead zone so a normal hit does not count, and a curve')}</div>${mlSl('sm','Smooth',0,300,5,P.sm==null?60:P.sm,'Smooths the pressure: rises a little quicker than it falls back')}${mlSl('amt','Amt',0,1,.01,P.amt==null?1:P.amt,'Amount: scales every target of this modulator at once')}<small class="przHint">${przOn()?'The hardest pressed pad or key on this track. Push 1: Per pad or Whole grid on its page.':'Pressure is off in Settings > Record and MIDI > Controllers.'}</small>`;
  return`<div class="mcard${m.off?' off':''}" data-mid="${m.id}" style="--c:${T.c}">${mlHead(t,m,T)}<canvas class="mscope"></canvas><div class="mctl mctl-prs">${ctrl.replace(/(data-mlu="sm">)([0-9.]+)/,'$1$2 ms')}</div><div class="mroutes">${mlRoutes(m,T)||'<small>No targets yet: ＋ picks one from a list, 🎯 then a knob.</small>'}</div></div>`}
{const _c=modCard;modCard=function(t,m){return m&&m.type==='prs'?przCard(t,m):_c.apply(this,arguments)}}
document.addEventListener('input',e=>{const sp=e.target.closest&&e.target.closest('#fxin .modcol .mctl-prs input[data-mp="sm"]');if(!sp)return;const o=sp.parentElement.querySelector('output');if(o)o.textContent=sp.value+' ms'});
/* ✕ on a Pressure modulator: never added again by itself on this track */
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#fxin .modcol [data-mo="del"]');if(!b)return;const card=b.closest('.mcard'),t=curT&&curT(),m=card&&t&&(t.mods||[]).find(x=>x.id===card.dataset.mid);
  if(m&&m.type==='prs'){t.przNo=1;toast('Pressure removed from '+t.name+'. It will not come back by itself: ＋ > Pressure adds it again.')}},true);
/* ＋ Add a modulator: Pressure at the end of the list (the list is built by task MLF's handler) */
window.addEventListener('click',e=>{if(e.target.closest&&e.target.closest('#fxin .modcol [data-mo="add"]'))PRZ.add=true},true);
{const _o=openMenu;openMenu=function(x,y,items){if(PRZ.add){PRZ.add=false;try{if(Array.isArray(items)&&items[0]&&items[0].head==='Add a modulator'){const t=curT&&curT(),T=MODT.prs;if(t)items=items.concat([{label:T.n,ic:`<svg viewBox="0 0 20 20" fill="none" stroke="${T.c}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${T.ic}</svg>`,sub:'Press harder on a held pad or key (aftertouch)',act:()=>{pushUndo();t.mods=t.mods||[];const m=przNew(t);t.mods.push(m);delete t.przNo;UI.modC=false;UI.mlTab=UI.mlTab||{};UI.mlTab[t.id]=m.id;saveUI();changed(false);renderFx()}}])}}catch(err){}}return _o.call(this,x,y,items)}}
/* Push 1: per pad (poly) or whole grid (channel) pressure, as the Push's own Pressure choice says */
{const pf=CTL.profs.find(x=>x.id==='push1');if(pf){const _m=pf.msg;pf.msg=function(d,a){const c=a[0]&0xf0;
  if(c===0xA0)PRZ.raw=a[1];else if((c===0x80||(c===0x90&&a[2]===0))&&a[1]>=36&&a[1]<=99)przDrop('pad'+a[1]);
  try{return _m.apply(this,arguments)}finally{PRZ.raw=-1}}}}
FT_HOOKS.pressure=(m,v)=>{if(m==null)przFeed('ch',null,v);else przFeed('pad'+(PRZ.raw>=0?PRZ.raw:m),'p1:'+m,v)};
/* any other keyboard: polyphonic key pressure or channel pressure (MPE member channels keep their own path) */
{const G=CTL.profs.find(x=>x.id==='generic');if(G){const _m=G.msg;G.msg=function(d,a){const c=a[0]&0xf0,ch=a[0]&15;
  if((c===0xA0||c===0xD0)&&!(ftmpOn()&&ch>0)){try{if(c===0xA0)przFeed('m'+a[1],'m'+a[1],a[2]/127);else przFeed('ch',null,a[1]/127)}catch(e){}return}
  if(c===0x80||(c===0x90&&a[2]===0))przDrop('m'+a[1]);return _m.apply(this,arguments)}}}
/* Settings > Record and MIDI > Controllers: Pressure On/Off and Feel */
const PRZCSS='.przBox{display:flex;flex-wrap:wrap;align-items:center;gap:6px 12px;padding:6px 4px;margin:2px 0 4px;border-top:1px solid rgba(255,255,255,.07)}.przBox b{font:var(--fw6) var(--fs1) var(--ffu)}.przBox .przSeg{display:inline-flex;gap:2px}.przBox .przSeg button{min-width:52px}.przBox .przSeg button.on{background:#2c6e4a;color:#eafff2}.przBox small{opacity:.65;flex:1 1 260px}.mctl-prs .przHint{display:block;opacity:.6;margin-top:3px;line-height:1.3}';
function przBoxHtml(){const on=przOn(),f=przFeelK(),sb=(k,v,l,cur,tip)=>`<button type="button" data-prz="${k}" data-v="${v}" class="${cur?'on':''}" title="${tip}">${l}</button>`;
  return`<b title="Aftertouch: press harder on a held pad or key">Pressure</b><span class="przSeg">${sb('off',0,'On',on,'Pad and key pressure moves each track’s Pressure target')}${sb('off',1,'Off',!on,'Pressure is ignored everywhere')}</span><b>Feel</b><span class="przSeg">${sb('feel','soft','Soft',f==='soft','A light touch already counts')}${sb('feel','norm','Normal',f==='norm','A normal hit does not count, pressing in does')}${sb('feel','firm','Firm',f==='firm','Only pressing hard counts')}</span><small>Press harder on a held pad or key: the instrument opens up (Modulators > Pressure on each track). Push 1: Pressure Off / Per pad / Whole grid on its page.</small>`}
function przPaint(){const b=CTL.host;if(!b||!b.isConnected)return;if(!document.getElementById('przCss')){const s=document.createElement('style');s.id='przCss';s.textContent=PRZCSS;document.head.appendChild(s)}
  let x=b.querySelector('.przBox');if(!x){x=document.createElement('div');x.className='przBox';x.dataset.sid='midi.pressure';const bar=b.querySelector('.cbar');if(bar)bar.after(x);else b.prepend(x);
    x.addEventListener('click',e=>{const q=e.target.closest('[data-prz]');if(!q)return;e.stopPropagation();if(q.dataset.prz==='off')przSet('off',q.dataset.v==='1');else przSet('feel',q.dataset.v)})}
  x.innerHTML=przBoxHtml()}
{const _p=ctlPagePaint;ctlPagePaint=function(){const r=_p.apply(this,arguments);try{przPaint()}catch(e){console.error('Fortuan pressure',e)}return r}}
if(!document.getElementById('przCss')){const s=document.createElement('style');s.id='przCss';s.textContent=PRZCSS;document.head.appendChild(s)}
try{SCA.push({id:'midi.pressure',g:'edit',l:'Pad and key pressure on or off',d:'',ic:'M10 3v8M6.5 7.5 10 11l3.5-3.5M4 15.5h12',run:()=>{przSet('off',przOn());return true}});SCM.set('midi.pressure',SCA[SCA.length-1])}catch(e){}
window.PRZ_HOOKS={feed:przFeed,raw:przRaw,def:przDefault,on:przOn,set:przSet,state:PRZ};
/* ===== end task PRZ ===== */
