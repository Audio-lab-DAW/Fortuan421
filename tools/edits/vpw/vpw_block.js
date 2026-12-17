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
/* ===== end task VPW ===== */
