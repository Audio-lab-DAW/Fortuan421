/* ===== task LVM (Ilja, 11 Dec 2026, 16:45; built 12 Dec): Live mode. Settings > Performance: Off | Auto | Live (UI.lvm, Auto is the default).
   Ilja: "the stereoscopes and levels are important to actually see what you're doing" -> meters, scopes and the Visualizer are never slowed here.
   Auto goes deeper in stages and eases out slowly: the clip view open (clip launcher panel, a Push or pad grid in Session) = stage 1; Play and,
   most of all, pads being played go deeper; outside the clip view only pads being played count; leaving it with nothing played = off in ~4 s.
   Stage 1: held decorative animations step at half rate, glass page copies refresh less often while playing.
   Stage 2: the light engine's grain and flat texture fade out (bands, lamps and pools stay), the glass copies at 75 % resolution (frosted, so unseen).
   Stage 3: the lights' soft shadows fade out too, glass copies at 50 %.
   Live (manual, stronger): stage 3 plus frosted glass off (solid panels), decorative animations off. Buttons and lights stay, simplified.
   A LIVE light on the transport bar shows it (brightness = how deep Auto is); a click switches Live on/off.
   No frame loop: one short timer chain runs only while the depth moves or something live is going on. UI.lvm='off' = as before. */
const LVM={d:0,st:0,pad:0,tm:0,lt:0,dp:null,btn:null};
function lvmMode(){const m=UI.lvm;return m==='off'||m==='live'?m:'auto'}
function lvmLive(){return lvmMode()==='live'}
function lvmClip(){try{if(FTL8.open&&FTL8.el&&!FTL8.el.hidden)return true}catch(e){}try{for(const d of CTL.devs.values())if(d&&d.p1&&d.p1.ses&&!d.p1.scales)return true}catch(e){}try{for(const d of CTL.devs.values())if(d&&d.g&&d.g.mode==='ses')return true}catch(e){}return false}
function lvmTarget(){const clip=lvmClip(),pl=!!(play&&play.on),pad=LVM.pad;const act=(pl?.35:0)+.4*pad;if(clip)return Math.min(1,.3+act);return pad>.15?Math.min(1,.3+act):0}
function lvmKick(){if(lvmMode()!=='auto')return;if(!LVM.tm){LVM.lt=performance.now();LVM.tm=setTimeout(lvmTick,250)}}
function lvmTick(){LVM.tm=0;if(lvmMode()!=='auto'){lvmSet(lvmLive()?1:0);return}const n=performance.now(),dt=Math.min(1,(n-LVM.lt)/1000);LVM.lt=n;
  LVM.pad*=Math.pow(.5,dt/20);if(LVM.pad<.01)LVM.pad=0;
  const T=lvmTarget();let d=LVM.d;if(T>d)d=Math.min(T,d+.6*dt);else if(T<d)d=Math.max(T,d-((T===0&&!lvmClip())?.25:.03)*dt);
  lvmSet(d);if(d>0||T>0||LVM.pad>0||document.hidden===false&&play&&play.on&&lvmClip())LVM.tm=setTimeout(lvmTick,document.hidden?1000:250)}
function lvmSet(d){LVM.d=d;const st=lvmLive()?3:d>=.8?3:d>=.5?2:d>=.2?1:0,B=document.body.classList;
  if(st!==LVM.st){LVM.st=st;for(let i=1;i<=3;i++)B.toggle('lvm'+i,st>=i);lvmGlass(st)}
  B.toggle('lvmL',lvmLive());lvmBtn()}
/* glass page copies (task UV H28 / GF 2): fewer, smaller copies; frosted, so it is not seen */
function lvmGlass(st){try{let b=UVP.s;try{b=gleBlur()==='heavy'?GF2.heavy.s:(GF2.base?GF2.base.s:UVP.s)}catch(e){}if(LVM.dp==null)LVM.dp=UVP.dtPlay;
  const s=st>=3?Math.min(b,.5):st>=2?Math.min(b,.75):b;UVP.dtPlay=st>=1?Math.max(LVM.dp,st>=3?1200:800):LVM.dp;if(UVP.s!==s){UVP.s=s;for(const T of UVP.T)T.dirty=true}}catch(e){}}
/* the Heavy frosting switch (task GF 2) sets the copies' size again: Live mode's size comes back on top */
{const _a=gf2Apply;gf2Apply=function(){const r=_a.apply(this,arguments);if(LVM.st)lvmGlass(LVM.st);return r}}
/* held decorative animations (task PR3 / PCU): half the steps from stage 1, a slow step in Live */
{const _g=pcuAnGap;pcuAnGap=function(){const g=_g.apply(this,arguments);return LVM.st>=1&&UI.lvm!=='off'?Math.min(300,g*(lvmLive()?4:2)):g}}
/* Live: no frosted glass, no decorative animation (the Performance stop stays as it was and comes back when Live is left) */
{const _f=pmFx;pmFx=function(st){const f=_f.apply(this,arguments);return lvmLive()?{...f,refr:false,blur:'off',edge:false,anim:false}:f}}
/* what counts as playing live: pads (notes) most, buttons a little; Play */
{const _m=ctlMsg;ctlMsg=function(d,data){try{const a=data,c=a&&a[0]&0xf0;if(a&&a[0]<0xF0&&d&&(d.prof||d.p1||d.g)){if(c===0x90&&a[2]>0)LVM.pad=Math.min(1,LVM.pad+.12);else if(c===0xB0&&a[2]>0)LVM.pad=Math.min(1,LVM.pad+.02);if(c===0x90||c===0xB0)lvmKick()}}catch(e){}return _m.apply(this,arguments)}}
{const _s=start;start=function(){const r=_s.apply(this,arguments);lvmKick();return r}}
{const _o=ftF8Open;ftF8Open=function(){const r=_o.apply(this,arguments);lvmKick();return r}}
{const _c=ftF8Close;ftF8Close=function(){const r=_c.apply(this,arguments);lvmKick();return r}}
/* Live keeps the glass you had (UI.lvmFx0) and puts it back when it is left */
function lvmFx(on){try{if(on){if(!UI.lvmFx0)UI.lvmFx0={...fxGet()};UI.fx={...fxGet(),refr:false,blur:'off',edge:false,anim:false}}else if(UI.lvmFx0){UI.fx={...UI.lvmFx0};delete UI.lvmFx0}else return;applyTrans()}catch(e){console.error('Fortuan 4:2:1 live mode',e)}}
function lvmSetMode(m){const was=lvmLive();UI.lvm=m;if(m!=='auto'){clearTimeout(LVM.tm);LVM.tm=0;LVM.pad=0}lvmSet(m==='live'?1:0);if(was!==lvmLive())lvmFx(lvmLive());saveUI();if(m==='auto')lvmKick();lvmSync()}
function lvmBtn(){const b=LVM.btn;if(!b)return;const m=lvmMode(),on=m==='live'||LVM.d>0;b.classList.toggle('on',on);b.classList.toggle('man',m==='live');b.classList.toggle('off',m==='off');
  const v=m==='live'?1:Math.round(LVM.d*20)/20;if(b._v!==v){b._v=v;b.style.setProperty('--lvd',v)}
  const t=m==='off'?'Live mode is off (Settings > Performance).':m==='live'?'Live mode is on: no frosted glass, simpler lights, no decorative animation. Meters and scopes stay at full speed. Click to go back to Auto.':'Live mode: Auto. Lights up as you play live (clip view, Play, pads) and makes the screen lighter step by step. Meters and scopes are never slowed. Click for full Live mode.';if(b.title!==t)b.title=t}
function lvmSync(){const s=document.getElementById('lvmSeg');if(s)for(const b of s.querySelectorAll('button'))b.setAttribute('aria-pressed',String(b.dataset.lvm===lvmMode()));lvmBtn()}
(function(){const st=document.createElement('style');st.id='lvmCss';st.textContent=
 '#lvmB{height:22px;min-height:22px;padding:0 7px;margin:0 4px;font:var(--fw7,700) 10px/1 var(--ffu,system-ui);letter-spacing:.12em;color:#6b707c;background:#101217;border:1px solid #2a2d36;border-radius:5px;align-self:center}'+
 '#lvmB.on{color:rgb(255,calc(120 - 60*var(--lvd,0)),calc(110 - 60*var(--lvd,0)));border-color:rgba(255,70,60,calc(.25 + .6*var(--lvd,0)));background:rgba(120,14,10,calc(.15 + .5*var(--lvd,0)))}'+
 '#lvmB.man{color:#fff;background:#b3170f;border-color:#ff5a4c}#lvmB.off{opacity:.45}'+
 /* lights: grain and flat texture out from stage 2, the soft shadows from stage 3 (fade, then gone from painting) */
 '.lspL .lspG,.lspL .lspF,.lspL .lspS{transition:opacity 1.2s ease,visibility 0s}'+
 'body.lvm2 .lspL .lspG,body.lvm2 .lspL .lspF,body.lvm3 .lspL .lspS{opacity:0!important;visibility:hidden;transition:opacity 1.2s ease,visibility 0s 1.2s}'+
 'body.lvmL .lspL .lspG,body.lvmL .lspL .lspF,body.lvmL .lspL .lspS{transition:none}'+
 '#lvmBox{margin:0 0 12px}#lvmBox .lvmh{display:flex;align-items:center;gap:10px}#lvmBox b{flex:1}#lvmBox small{display:block;color:#9a9fad;font-size:var(--fs1);line-height:16px;margin-top:6px}'+
 '#lvmSeg{display:inline-flex;border:1px solid rgba(255,255,255,.12);border-radius:8px;overflow:hidden}#lvmSeg button{padding:4px 12px;background:none;border:0;border-radius:0;color:#c9ccd4}'+
 '#lvmSeg button[aria-pressed=true]{background:#2ef2c2;color:#0b0d10}#lvmSeg button[data-lvm=live][aria-pressed=true]{background:#e0281c;color:#fff}';document.head.appendChild(st)})();
/* the transport light, left of the CPU meter */
(function(){const tr=document.getElementById('tr'),cpu=document.getElementById('cpu');if(!tr)return;const b=document.createElement('button');b.id='lvmB';b.type='button';b.textContent='LIVE';b.setAttribute('aria-label','Live mode');
 if(cpu&&cpu.parentNode)cpu.before(b);else tr.appendChild(b);LVM.btn=b;b.addEventListener('click',()=>lvmSetMode(lvmLive()?'auto':'live'))})();
/* Settings > Performance: Off | Auto | Live (Off left, Live right) */
function lvmSettings(){const sec=document.querySelector('#setBody section[data-page=perf]');if(!sec||sec.querySelector('#lvmBox'))return;const box=document.createElement('div');box.id='lvmBox';box.className='pmhero';
 box.innerHTML='<div class="lvmh"><b class="pmq">Live mode</b><span id="lvmSeg" role="group" aria-label="Live mode"><button type="button" data-lvm="off">Off</button><button type="button" data-lvm="auto">Auto</button><button type="button" data-lvm="live">Live</button></span></div>'+
  '<small>For playing in front of an audience. Auto lightens the screen step by step while you play live (the clip view open, Play, pads on your controller) and slowly lets go when you stop. Live does it all at once: no frosted glass, simpler lights, no decorative animation. Meters, stereoscopes and the Visualizer always keep full speed.</small>';
 const h=sec.querySelector('.pmhero');if(h)h.after(box);else sec.prepend(box);box.querySelector('#lvmSeg').addEventListener('click',e=>{const x=e.target.closest('[data-lvm]');if(x)lvmSetMode(x.dataset.lvm)});lvmSync()}
{const _b=pmBuild;pmBuild=function(){const r=_b.apply(this,arguments);try{lvmSettings()}catch(e){console.error('Fortuan 4:2:1 live mode',e)}return r}}
setTimeout(()=>{try{lvmSettings();if(lvmLive()){lvmSet(1);lvmFx(true)}else{if(UI.lvmFx0)lvmFx(false);lvmSync()};lvmKick()}catch(e){console.error('Fortuan 4:2:1 live mode',e)}},0);
window.LVM_HOOKS={stat:()=>({mode:lvmMode(),d:LVM.d,st:LVM.st,pad:LVM.pad,clip:lvmClip(),uvs:UVP.s}),set:lvmSetMode,pad:n=>{LVM.pad=Math.min(1,LVM.pad+.12*(n||1));lvmKick()}};
/* ===== end of task LVM ===== */
