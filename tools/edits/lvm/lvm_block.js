/* ===== task LVM (Ilja, 11 Dec 2026, 16:45; built 12 Dec; made manual 13 Dec, task LVM 2): Live mode (renamed Latency, 16 Dec: Live is now the name of the clip/pad view; ids UI.lvm, LVM_HOOKS, #lvmB stay).
   Ilja (13 Dec): "the live button should be manual ... sometimes it goes live when you don't really want to be in a live. It should be kind of grayed
   out and not take up too much visual space ... when you press it you can turn it off and on, but when you right click it there is a menu with the
   settings for the live ... a slider, standard somewhere in the middle, and then you can slide it to have insane CPU savings on a slow computer
   (like my 2017 15-inch MacBook Pro i7)".
   So: no automatic switching any more. UI.lvm 'live' | 'off' (the old 'auto' becomes 'off'). UI.lvmLv = CPU saving 0..100, 50 = middle (default).
   The slider only maps onto levers that already exist (nothing new runs per frame):
     Gentle (0-24):      decorative animations at a slower step, the light engine's grain and flat texture out, glass page copies at 75 %.
     Balanced (25-59):   + frosted glass off (solid panels), decorative animations off, the lights' soft shadows out (= the old manual Live).
     Strong (60-79):     + the Lighter look (Performance stop 1), screen updates at most 60 per second.
     Very strong (80-94): + the Lightest look (Performance stop 0: no shadows, no light engine).
     Maximum (95-100):   + screen updates at most 30 per second (meters and stereoscopes still 30/s).
   Meters, stereoscopes and the Visualizer are never slowed by the levels below Maximum.
   One flag for other features: body.lvmL (on whenever Live is on) and LVM_HOOKS.extrasOff() -> purely decorative extras (piano roll note and
   velocity light effects, hover glows ...) stay off. A 'lvmchange' event on window tells them when it changes, so no one needs to poll.
   The user's own Performance choice is never overwritten: Live caps it while on (pmEff wrapper) and it comes back when Live is left. */
const LVM={st:0,dp:null,btn:null,pop:null};
const LVM_T=[[0,'Gentle'],[25,'Balanced'],[60,'Strong'],[80,'Very strong'],[95,'Maximum']];
try{if(UI.lvm!=='live'&&UI.lvm!=='off'){UI.lvm='off'}}catch(e){}
function lvmMode(){return UI.lvm==='live'?'live':'off'}
function lvmLive(){return UI.lvm==='live'}
function lvmLv(){const v=+UI.lvmLv;return isFinite(v)&&UI.lvmLv!=null?Math.max(0,Math.min(100,Math.round(v))):50}
function lvmTier(lv){lv=lv==null?lvmLv():lv;let t=0;for(let i=0;i<LVM_T.length;i++)if(lv>=LVM_T[i][0])t=i;return t}
function lvmTierName(lv){return LVM_T[lvmTier(lv)][1]}
/* what each tier turns off, for the menu text */
function lvmWhat(t){return['Slower decorative animation, no light grain or texture. Glass stays.',
 'No frosted glass, no decorative animation, simpler lights.',
 'Also the Lighter look and at most 60 screen updates a second.',
 'Also the Lightest look: no shadows and no light engine.',
 'Also at most 30 screen updates a second. For old or slow computers.'][t]}
function lvmExtrasOff(){return lvmLive()}
/* the frame limit a level asks for (0 = none) */
function lvmFps(){if(!lvmLive())return 0;const t=lvmTier();return t>=4?30:t>=2?60:0}
function lvmSet(){const live=lvmLive(),t=lvmTier(),st=live?(t>=1?3:2):0,B=document.body.classList;
  if(st!==LVM.st){LVM.st=st;for(let i=1;i<=3;i++)B.toggle('lvm'+i,st>=i);lvmGlass(st)}
  B.toggle('lvmL',live);lvmBtn()}
/* glass page copies (task UV H28 / GF 2): fewer, smaller copies; frosted, so it is not seen */
function lvmGlass(st){try{let b=UVP.s;try{b=gleBlur()==='heavy'?GF2.heavy.s:(GF2.base?GF2.base.s:UVP.s)}catch(e){}if(LVM.dp==null)LVM.dp=UVP.dtPlay;
  const s=st>=3?Math.min(b,.5):st>=2?Math.min(b,.75):b;UVP.dtPlay=st>=1?Math.max(LVM.dp,st>=3?1200:800):LVM.dp;if(UVP.s!==s){UVP.s=s;for(const T of UVP.T)T.dirty=true}}catch(e){}}
/* the Heavy frosting switch (task GF 2) sets the copies' size again: Live mode's size comes back on top */
{const _a=gf2Apply;gf2Apply=function(){const r=_a.apply(this,arguments);if(LVM.st)lvmGlass(LVM.st);return r}}
/* held decorative animations (task PR3 / PCU): slower steps in Gentle, (they are off from Balanced on) */
{const _g=pcuAnGap;pcuAnGap=function(){const g=_g.apply(this,arguments);return lvmLive()?Math.min(300,g*4):g}}
/* Balanced and up: no frosted glass, no decorative animation */
{const _f=pmFx;pmFx=function(st){const f=_f.apply(this,arguments);return lvmLive()&&lvmTier()>=1?{...f,refr:false,blur:'off',edge:false,anim:false}:f}}
/* Strong and up: the Performance stop is capped while Live is on (Lighter, then Lightest); your own stop is kept in UI.pm */
{const _e=pmEff;pmEff=function(){const e=_e.apply(this,arguments);if(!lvmLive())return e;const t=lvmTier();return t>=3?0:t>=2?Math.min(e,1):e}}
/* Strong and up: at most 60 (Maximum: 30) screen updates a second, through the automatic frame cap's gate (task PR3 / PCU 18), so all loops follow */
const LVG={t:-1,v:true,last:0};
{const _o=pr3DynOn;pr3DynOn=function(){return _o.apply(this,arguments)||!!lvmFps()}}
{const _g=pr3DynGate;pr3DynGate=function(now){const v=_g.apply(this,arguments),f=lvmFps();if(!f)return v;if(LVG.t===now)return LVG.v;LVG.t=now;if(!v)return LVG.v=false;
  let hz=60;try{hz=FPS.real||FPS.hz||60}catch(e){}const vs=1000/hz;if(hz<=f*1.1)return LVG.v=true;if(LVG.last&&now-LVG.last<1000/f-vs*.5&&now>LVG.last)return LVG.v=false;LVG.last=now;return LVG.v=true}}
/* keeps the glass you had (UI.lvmFx0) and puts it back when Live is left */
function lvmFx(on){try{if(on){if(!UI.lvmFx0)UI.lvmFx0={...fxGet()};UI.fx={...fxGet(),refr:false,blur:'off',edge:false,anim:false}}else if(UI.lvmFx0){UI.fx={...UI.lvmFx0};delete UI.lvmFx0}else return;applyTrans()}catch(e){console.error('Fortuan latency',e)}}
/* one place that applies a change of mode or level */
function lvmApply(prevLive,prevTier){const live=lvmLive(),t=lvmTier(),glassOff=live&&t>=1,wasGlassOff=prevLive&&prevTier>=1;
  lvmSet();if(glassOff!==wasGlassOff)lvmFx(glassOff);
  const look=live&&t>=2?t:0,was=prevLive&&prevTier>=2?prevTier:0;if(look!==was||glassOff!==wasGlassOff)try{pmApply()}catch(e){}
  LVG.last=0;try{PR3D.n=1;PR3D.back=4000}catch(e){}
  saveUI();lvmSync();try{dispatchEvent(new CustomEvent('lvmchange',{detail:{live,level:lvmLv(),tier:LVM_T[t][1],extrasOff:lvmExtrasOff()}}))}catch(e){}}
function lvmSetMode(m){const pl=lvmLive(),pt=lvmTier();UI.lvm=m==='live'?'live':'off';lvmApply(pl,pt)}
function lvmSetLevel(v){const pl=lvmLive(),pt=lvmTier();UI.lvmLv=Math.max(0,Math.min(100,Math.round(+v||0)));lvmApply(pl,pt)}
function lvmBtn(){const b=LVM.btn;if(!b)return;const on=lvmLive();b.classList.toggle('on',on);b.setAttribute('aria-pressed',String(on));
  const t=lvmTip(on);if(b.title!==t)b.title=t}
/* the hover text of the Latency button and its panel: what it is for and what the chosen level turns off (the same tiers as lvmWhat, added up) */
const LVM_OFF=['animation at a slower step; light grain and flat texture; glass page copies at 75 %','frosted glass (solid panels); decorative animation; soft light shadows','the Lighter look; screen updates capped at 60 a second','the Lightest look: no shadows, no light engine','screen updates capped at 30 a second'];
function lvmTip(on){const t=lvmTier(),all=[];for(let i=0;i<=t;i++)all.push(LVM_OFF[i]);
 return 'Latency: for playing live. It lowers the CPU and GPU load and the delay you feel, by simplifying what is drawn. '+(on?'On at '+lvmTierName()+' ('+lvmLv()+'/100). It turns off: '+all.join('; ')+'. ':'Off now. At the middle setting it turns off: '+LVM_OFF[0]+'; '+LVM_OFF[1]+'. ')+'Meters and stereoscopes keep their speed. Click: on/off. Right-click: the slider.'}
function lvmSync(){for(const s of document.querySelectorAll('.lvmSeg'))for(const b of s.querySelectorAll('button'))b.setAttribute('aria-pressed',String(b.dataset.lvm===lvmMode()));
  const lv=lvmLv(),t=lvmTier(lv);for(const r of document.querySelectorAll('.lvmRng')){if(+r.value!==lv)r.value=lv;r.style.setProperty('--lvp',lv+'%')}
  for(const e of document.querySelectorAll('.lvmTn'))e.textContent=LVM_T[t][1];for(const e of document.querySelectorAll('.lvmWt'))e.textContent=lvmWhat(t);if(LVM.pop)LVM.pop.title=lvmTip(lvmLive());lvmBtn()}
/* the slider and switch, the same in the right-click menu and in Settings > Performance */
function lvmCtl(){return '<div class="lvmh"><b>Latency</b><span class="lvmSeg" role="group" aria-label="Latency"><button type="button" data-lvm="off">Off</button><button type="button" data-lvm="live">On</button></span></div>'+
 '<label class="lvml"><span>CPU saving</span><span class="lvmTn"></span></label>'+
 '<input class="lvmRng" type="range" min="0" max="100" step="1" aria-label="Latency CPU saving" title="Drag up for more saving. Double-click: back to the middle.">'+
 '<div class="lvmEnds"><span>Less</span><span>Middle</span><span>Most</span></div><small class="lvmWt"></small>'}
function lvmWire(root){root.querySelector('.lvmSeg').addEventListener('click',e=>{const x=e.target.closest('[data-lvm]');if(x)lvmSetMode(x.dataset.lvm)});
  const r=root.querySelector('.lvmRng');r.addEventListener('input',()=>{lvmSetLevel(r.value)});r.addEventListener('dblclick',()=>lvmSetLevel(50))}
function lvmPopClose(){const p=LVM.pop;if(p&&!p.hidden){p.hidden=true;document.removeEventListener('pointerdown',lvmPopOut,true);document.removeEventListener('keydown',lvmPopKey,true)}}
function lvmPopOut(e){if(LVM.pop&&!LVM.pop.contains(e.target)&&e.target!==LVM.btn)lvmPopClose()}
function lvmPopKey(e){if(e.key==='Escape'){lvmPopClose();e.stopPropagation()}}
function lvmPopOpen(){let p=LVM.pop;if(!p){p=document.createElement('div');p.id='lvmPop';p.className='lvmBox';p.setAttribute('role','dialog');p.setAttribute('aria-label','Latency settings');p.hidden=true;
  p.innerHTML=lvmCtl()+'<small class="lvmMs">Meters and stereoscopes keep their speed.</small>';p.title=lvmTip(lvmLive());document.body.appendChild(p);lvmWire(p);LVM.pop=p}
  if(!p.hidden){lvmPopClose();return}p.hidden=false;lvmSync();try{popPlace(p,LVM.btn)}catch(e){}
  document.addEventListener('pointerdown',lvmPopOut,true);document.addEventListener('keydown',lvmPopKey,true)}
(function(){const st=document.createElement('style');st.id='lvmCss';st.textContent=
 /* quiet when off: small, grey, no box; on: a red word with a faint red edge */
 '#lvmB{height:16px;min-height:16px;padding:0 4px;margin:0 3px;font:var(--fw7,700) 8.5px/1 var(--ffu,system-ui);letter-spacing:.14em;color:#565b66;background:none;border:1px solid transparent;border-radius:4px;align-self:center;opacity:.6}'+
 '#lvmB:hover{opacity:1;color:#8a8f9b;border-color:rgba(255,255,255,.1)}'+
 '#lvmB.on{opacity:1;color:#ff5a4c;border-color:rgba(255,80,66,.45);background:rgba(150,20,12,.22)}'+
 /* lights: grain and flat texture out in all levels, the soft shadows from Balanced (fade, then gone from painting) */
 '.lspL .lspG,.lspL .lspF,.lspL .lspS{transition:opacity 1.2s ease,visibility 0s}'+
 'body.lvm2 .lspL .lspG,body.lvm2 .lspL .lspF,body.lvm3 .lspL .lspS{opacity:0!important;visibility:hidden;transition:opacity 1.2s ease,visibility 0s 1.2s}'+
 'body.lvmL .lspL .lspG,body.lvmL .lspL .lspF,body.lvmL .lspL .lspS{transition:none}'+
 '.lvmBox .lvmh{display:flex;align-items:center;gap:10px}.lvmBox .lvmh b{flex:1}.lvmBox small{display:block;color:#9a9fad;font-size:var(--fs1,11px);line-height:15px;margin-top:6px}'+
 '.lvmSeg{display:inline-flex;border:1px solid rgba(255,255,255,.12);border-radius:7px;overflow:hidden}.lvmSeg button{padding:3px 11px;background:none;border:0;border-radius:0;color:#c9ccd4}'+
 '.lvmSeg button[aria-pressed=true]{background:#3a3e48;color:#fff}.lvmSeg button[data-lvm=live][aria-pressed=true]{background:#c4231a;color:#fff}'+
 '.lvmBox .lvml{display:flex;justify-content:space-between;margin:12px 0 4px;color:#c9ccd4;font-size:var(--fs1,11px)}.lvmBox .lvmTn{color:#fff;font-weight:var(--fw7,700)}'+
 '.lvmBox .lvmRng{width:100%;margin:0;accent-color:#e0281c}.lvmBox .lvmEnds{display:flex;justify-content:space-between;color:#6f7482;font-size:10px;margin-top:2px}'+
 '#lvmPop{position:fixed;z-index:9000;width:250px;padding:12px 14px;background:#16181e;border:1px solid rgba(255,255,255,.12);border-radius:10px;color:#e6e8ee;font-size:var(--fs2,12px)}'+
 '#lvmPop .lvmMs{color:#6f7482;margin-top:8px}#lvmBox{margin:0 0 12px}';document.head.appendChild(st)})();
/* the transport button, left of the CPU meter: click = on/off, right-click = settings */
(function(){const tr=document.getElementById('tr'),cpu=document.getElementById('cpu');if(!tr)return;const b=document.createElement('button');b.id='lvmB';b.type='button';b.textContent='LATENCY';b.setAttribute('aria-label','Latency');b.setAttribute('aria-haspopup','dialog');
 if(cpu&&cpu.parentNode)cpu.before(b);else tr.appendChild(b);LVM.btn=b;b.addEventListener('click',e=>{lvmSetMode(lvmLive()?'off':'live');if(e.detail)b.blur()});
 b.addEventListener('contextmenu',e=>{e.preventDefault();e.stopPropagation();lvmPopOpen()})})();
/* Settings > Performance: Off | On and the same slider */
function lvmSettings(){const sec=document.querySelector('#setBody section[data-page=perf]');if(!sec||sec.querySelector('#lvmBox'))return;const box=document.createElement('div');box.id='lvmBox';box.className='pmhero lvmBox';
 box.innerHTML=lvmCtl()+'<small>For playing live in front of an audience. Switch it on and off with the small LATENCY button on the transport bar (right-click it for this slider). It never switches on by itself. Meters and stereoscopes keep their speed.</small>';
 const h=sec.querySelector('.pmhero');if(h)h.after(box);else sec.prepend(box);lvmWire(box);lvmSync()}
{const _b=pmBuild;pmBuild=function(){const r=_b.apply(this,arguments);try{lvmSettings()}catch(e){console.error('Fortuan latency',e)}return r}}
setTimeout(()=>{try{lvmSettings();const live=lvmLive();if(!live&&UI.lvmFx0)lvmFx(false);lvmApply(false,0)}catch(e){console.error('Fortuan latency',e)}},0);
window.LVM_HOOKS={stat:()=>({mode:lvmMode(),level:lvmLv(),tier:lvmTierName(),st:LVM.st,fps:lvmFps(),extrasOff:lvmExtrasOff(),uvs:UVP.s}),set:lvmSetMode,level:lvmSetLevel,
 extrasOff:lvmExtrasOff,open:lvmPopOpen,pad:()=>{}};
/* ===== end of task LVM ===== */
