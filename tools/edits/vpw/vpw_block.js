/* ===== task VPW (Ilja, 17 Dec 2026: VST plug-in windows in the native app) =====
   - One window per device: when the plug-in of a device is swapped (browsing with Change, picking another one) or removed,
     421Thalamus closes its window and says so (alengine, task VPW); the page's frame goes too (it stayed as a black box with
     the old name). When the same place (the track's instrument, or the same effect slot) now holds another VST3 plug-in,
     its window opens where the old one was, so browsing shows each plug-in in turn.
   - The show/hide window button on the device's left rail is always there for a VST3 device, also on the browser's preview
     of the device (that copy of the track is not in the song, so the button was left out).
   - The instrument/effect browser no longer hides plug-in windows (see nbZPlug in task NB's "nothing covers Settings").
   Off: UI.vpwOff=true. ===== */
const VPW={gone:new Map(),t:0,n:0};
function vpwOn(){try{return UI.vpwOff!==true}catch(e){return true}}
/* every VST3 plug-in in the song by its place: 'track id:i' (instrument), 'track id:f<n>' (effect n), 'm:f<n>' (master) */
function vpwSlots(){const M=new Map();
  for(const t of S.tracks){const I=t.inst;if(I&&I.preset==='vst3'&&I.vst3&&I.vst3.key)M.set(t.id+':i',I.vst3);
    (t.fx||[]).forEach((f,i)=>{if(f&&f.type==='vst3'&&f.p&&f.p.key)M.set(t.id+':f'+i,f.p)})}
  (S.mfx||[]).forEach((f,i)=>{if(f&&f.type==='vst3'&&f.p&&f.p.key)M.set('m:f'+i,f.p)});return M}
function vpwSlotOf(key,M){for(const[s,sp]of(M||vpwSlots()))if(sp.key===key)return s;return null}
/* the frame remembers its place, so a swap can open the new plug-in there */
{const _sh=nbPfShow;nbPfShow=function(sp,r){const x=_sh.apply(this,arguments);try{const f=NBF.m.get(sp.key);if(f)f.slot=vpwSlotOf(sp.key)||f.slot||null}catch(e){}return x};window.nbPfShow=nbPfShow}
/* a frame the engine closed (its plug-in let go): its place and position are kept a few seconds for the plug-in that follows */
{const _dr=nbPfDrop;nbPfDrop=function(key,tell){const f=NBF.m.get(key);if(f&&f.slot&&!tell)VPW.gone.set(f.slot,{key,x:f.x,y:f.y,at:performance.now()});const r=_dr.apply(this,arguments);if(vpwOn())vpwSoon();return r}}
function vpwSoon(){clearTimeout(VPW.t);VPW.t=setTimeout(vpwCheck,250)}
async function vpwOpen(sp,pos){VPW.n++;try{await nbVstWin(sp)}catch(e){return}const f=NBF.m.get(sp.key);if(!f||!pos)return;
  f.x=pos.x;f.y=pos.y;try{nbVfPlace(f);nbPfSend(f)}catch(e){}try{vrcWinPaint()}catch(e){}}
function vpwCheck(){if(!vpwOn()||typeof NBF!=='object')return;const M=vpwSlots(),keys=new Set([...M.values()].map(sp=>sp.key)),now=performance.now();
  /* frames whose plug-in left the song: closed (the engine may still be loading the new song) */
  for(const[key,f]of[...NBF.m]){if(keys.has(key))continue;if(f.slot)VPW.gone.set(f.slot,{key,x:f.x,y:f.y,at:now});nbPfDrop(key,true)}
  /* the same place holds another plug-in now: its window opens where the old one was */
  for(const[slot,g]of[...VPW.gone]){if(now-g.at>6000){VPW.gone.delete(slot);continue}const sp=M.get(slot);if(!sp||sp.key===g.key)continue;
    VPW.gone.delete(slot);if(!NBF.m.has(sp.key)&&NBE.on&&NBE.ready)vpwOpen(sp,{x:g.x,y:g.y})}
  try{vrcWinPaint()}catch(e){}}
{const _ch=changed;changed=function(){const r=_ch.apply(this,arguments);try{if(vpwOn()&&(NBF.m.size||VPW.gone.size))vpwSoon()}catch(e){}return r}}
/* the rail button: always there for a VST3 device (the browser's preview track is a copy outside the song: use the song's track) */
{const _vh=vrcHead;vrcHead=function(t,sp,fi){let h=_vh.apply(this,arguments);if(h||!vpwOn()||!sp||!sp.key)return h;
  const x=vrcSpOf(sp.key),rt=x&&x.t&&S.tracks.includes(x.t)?x.t:null;if(rt){h=_vh.call(this,rt,sp,fi);if(h)return h}
  const o=vrcWinOpen(sp.key);
  return`<span class="vrchb"><button class="vrcw${o?' on':''}" data-vrcw="${esc(String(t&&t.id||''))}" data-vrcf="${esc(String(fi))}" data-vrcwk="${esc(sp.key)}" aria-pressed="${o}" title="${o?'Hide':'Show'} the plug-in's own window"${NBE.on?'':' disabled'}>${VRC_WIC}</button></span>`}}
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-vrcw]');if(!b||!vpwOn())return;if(vrcSpOf(b.dataset.vrcwk))return;
  e.stopPropagation();toast('This plug-in is still loading into 421Thalamus: try again in a moment.')},true);
window.VPW_HOOKS={check:vpwCheck,slots:vpwSlots,stat:()=>({opened:VPW.n,waiting:VPW.gone.size,frames:typeof NBF==='object'?NBF.m.size:0})};
/* ---- VPW 2 (Ilja, 17 Dec 04:49: "a zoom percentage on the top next to the grab icon ... the drag corner ... is outside of
   the window and way too big"): the window's tab gets a zoom menu (50 to 300 %) left of the plug-in's name: 421Thalamus shows
   the plug-in's own view that many times as big (alengine 'editor' action 'zoom', Mac); the choice is kept with the plug-in
   (sp.vpwZoom) and comes back when its window opens again. The corner grip moves into a thin bar under the plug-in, inside
   the frame, and is small; it still resizes the plug-in (more of it shows) at the zoom chosen. ---- */
const VPW_Z=[50,75,100,125,150,200,250,300];
(function(){if(document.getElementById('vpwCss'))return;const st=document.createElement('style');st.id='vpwCss';
  st.textContent='.nbpf.vpw{border-radius:0}'+
  '.nbpf.vpw .vpwft{position:absolute;left:-1px;right:-1px;top:100%;height:11px;box-sizing:border-box;background:rgb(var(--gtr2,30,33,42));border:1px solid rgba(255,255,255,.24);border-top:0;border-radius:0 0 6px 6px;pointer-events:auto}'+
  '.nbpf.vpw .nbpfg{right:2px;bottom:-11px;width:10px;height:10px;background:linear-gradient(135deg,transparent 52%,rgba(255,255,255,.5) 52% 60%,transparent 60% 74%,rgba(255,255,255,.5) 74% 82%,transparent 82%)}'+
  '.nbpf.vpw .nbpfg:hover{background:linear-gradient(135deg,transparent 52%,rgba(255,255,255,.9) 52% 60%,transparent 60% 74%,rgba(255,255,255,.9) 74% 82%,transparent 82%)}'+
  '.nbpf .vpwz{flex:none;height:20px;min-height:20px!important;padding:0 16px 0 6px!important;margin:0;border-radius:6px;border:1px solid rgba(255,255,255,.18)!important;background:rgba(0,0,0,.22) url("data:image/svg+xml,%3Csvg xmlns=%27http://www.w3.org/2000/svg%27 width=%278%27 height=%275%27%3E%3Cpath d=%27M1 1l3 3 3-3%27 fill=%27none%27 stroke=%27white%27 stroke-opacity=%27.6%27 stroke-width=%271.2%27/%3E%3C/svg%3E") no-repeat right 5px center!important;-webkit-appearance:none;appearance:none;color:inherit;font:var(--fw6,600) var(--fs1,11px) var(--ffu,system-ui);font-variant-numeric:tabular-nums;opacity:.85;cursor:pointer}'+
  '.nbpf .vpwz:hover{opacity:1;border-color:rgba(255,255,255,.32)!important}.nbpf .vpwz:focus{outline:none}';
  document.head.appendChild(st)})();
function vpwMac(){try{return!/win/i.test(navigator.platform||'')}catch(e){return true}}
function vpwZSel(f,z){const s=f&&f.el&&f.el.querySelector('.vpwz');if(!s)return;const p=Math.round((+z||1)*100);
  if(!VPW_Z.includes(p)&&!s.querySelector('option[data-x]'))s.insertAdjacentHTML('beforeend','<option data-x value="'+p+'">'+p+' %</option>');
  const x=s.querySelector('option[data-x]');if(x&&VPW_Z.includes(p))x.remove();else if(x){x.value=String(p);x.textContent=p+' %'}
  s.value=String(p)}
async function vpwZoom(key,z){const f=NBF.m.get(key),A=nbApi();if(!f||!A)return;const x=vrcSpOf(key),sp=x&&x.sp;
  const r=await A.cmd('editor',{key,action:'zoom',zoom:z}).catch(()=>null);
  if(!r||!r.ok){vpwZSel(f,sp&&sp.vpwZoom||1);const er=(r&&r.error)||'no answer';
    toast(/action is/.test(er)?'Zoom needs the next app build (421Thalamus).':(sp&&sp.name||'The plug-in')+': '+er+'.');return}
  if(sp)sp.vpwZoom=+r.zoom||z;vpwZSel(f,r.zoom||z);if(r.cssW)nbPfSize(f,r.cssW,r.cssH);else nbPfSend(f)}
function vpwDress(f,sp){if(!f||!f.el||f.el.classList.contains('vpw'))return;f.el.classList.add('vpw');
  f.el.insertAdjacentHTML('beforeend','<div class="vpwft"></div>');const g=f.el.querySelector('.nbpfg');if(g)f.el.appendChild(g);   /* the grip above the bar */
  if(!vpwMac())return;const tab=f.el.querySelector('.nbpfh'),name=tab&&tab.querySelector('span');if(!tab||!name)return;
  const s=document.createElement('select');s.className='vpwz';s.title='Zoom: show the plug-in bigger or smaller';s.setAttribute('aria-label','Zoom');
  s.innerHTML=VPW_Z.map(p=>'<option value="'+p+'">'+p+' %</option>').join('');s.value='100';tab.insertBefore(s,name);
  for(const t of['pointerdown','mousedown','dblclick'])s.addEventListener(t,e=>e.stopPropagation());
  s.addEventListener('keydown',e=>e.stopPropagation());
  s.addEventListener('change',()=>{const z=(+s.value||100)/100;s.blur();vpwZoom(f.key,z)})}
{const _sh2=nbPfShow;nbPfShow=function(sp,r){const isNew=!NBF.m.has(sp.key);const x=_sh2.apply(this,arguments);
  try{if(vpwOn()){const f=NBF.m.get(sp.key);vpwDress(f,sp);if(f){if(r&&r.zoom)vpwZSel(f,r.zoom);
    if(isNew&&sp.vpwZoom&&Math.abs(sp.vpwZoom-1)>.01&&vpwMac())vpwZoom(sp.key,sp.vpwZoom)}}}catch(e){console.warn('Fortuan plug-in zoom',e)}return x};window.nbPfShow=nbPfShow}
VPW_HOOKS.zoom=vpwZoom;
/* ===== end task VPW ===== */
