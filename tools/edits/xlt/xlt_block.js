/* ===== task XLT (Ilja, 15 Dec 2026): Extra light, one switch for small and old computers (MacBook Pro 2017, Radeon Pro 555) =====
   Ilja: "start building an extra light mode for everything on the MacBook, including the mixer, everything. So it actually can run on [it]".
   Settings > Performance > Extra light: one switch (UI.xlt true/false; unset = never chosen). It only turns down work that is already there:
     Look    the Lightest look (no glass, shadows, light engine or animations); your own Performance choice comes back when it is off
     Half    half resolution on a Retina Mac (4x fewer pixels for the graphics card; from the next start, Restart now card, task BMA)
     Dpr     canvases at 1x on a Retina screen right away (a getter on devicePixelRatio installed at the top of the page, XLT_DPR0() = real)
     Lights  the light layers (.lspL) that Lightest leaves standing are hidden
     Soft    blurred box-shadows off (sheet #xltSoft made once from the page's rules, hard 0-blur shadows kept)
     Fps     at most 30 even screen updates a second (the frame cap's gate, as Live mode Maximum), so a slow Mac stops trying 60
     Extras  purely decorative extras off (the same flag Live mode uses: body.lvmL and LVM_HOOKS.extrasOff)
     Mix     Mixer while playing: other strips' pictures and level bars 15 a second, the selected strip and the master 30
     MixPic  Mixer strip pictures only on the selected strip and the master (others cleared; level bars stay)
     Under   the arrangement behind an open Mixer 15 a second
     Sse     stereoscopes 15 a second, only on the selected track and the master; other screens are cleared once and stay still
     Map     the Map strip's live views (spectrum, levels, Map wave) 15 a second (stage 2)
     Hdr     track header meters of the other tracks 15 a second (the selected track keeps every frame)
     Iv      device displays (instrument pictures) 15 a second while playing; full rate while you drag
     Viz     the Visualizer 10 a second
   Each piece has its own switch UI.xlt<Piece>=false (also as tick boxes under the switch). Sound, the playhead and dragging are not slowed
   beyond the 30 cap. On an old Intel Mac (graphics card not Apple's) it switches itself on once at the first start after this release, with a
   card that can switch it off again; on any computer that keeps playing below 24 frames a second it offers itself once per start.
   Counters: XLT_HOOKS.n(). Names start with xlt / XLT. */
const XLT={soft:null,ua:0,mv:0,n:{picSkip:0,underSkip:0,mapSkip:0,mixFull:0,mixFew:0,mixSkip:0,sse:0,sseSkip:0,hdrSkip:0,ivSkip:0,vizSkip:0,fpsSkip:0},mt:0,mf:0,st:0,iv:0,vz:0,held:false,lg:{t:-1,v:true,last:0},low:0,offer:false,gpu:null};
const XLT_P=[['Look','Lightest look','No glass, shadows, lights or animations.'],['Half','Half resolution','On a Retina Mac: 4 times fewer pixels. From the next start.'],
 ['Dpr','Pictures at normal resolution','Canvases draw 4 times fewer pixels on a Retina screen, at once.'],['Lights','No leftover lights','The light layers that Lightest leaves standing.'],['Fps','30 screen updates a second','Even frames instead of uneven ones.'],['Extras','No decorative extras','The same extras Live mode leaves out.'],
 ['Mix','Lighter Mixer','Other strips 15 a second while playing; selected strip and master 30.'],['Sse','Fewer stereoscopes','Selected track and master only, 15 a second.'],
 ['Map','Map strip 15 a second','Spectrum, levels and the Map wave above the tracks.'],['Hdr','Track meters 15 a second','The selected track keeps every frame.'],['Iv','Device displays 15 a second','While playing; full speed while you drag.'],['Viz','Visualizer 10 a second','']];
function xltOn(k){try{return UI.xlt===true&&(!k||UI['xlt'+k]!==false)}catch(e){return false}}
function xltPlaying(){return !!(play.on||(typeof LIVE==='object'&&LIVE&&LIVE.size>0))}
addEventListener('pointerdown',()=>{XLT.held=true},true);addEventListener('pointerup',()=>{XLT.held=false},true);addEventListener('pointercancel',()=>{XLT.held=false},true);
/* Look: the Performance stop is Lightest while Extra light is on (your own stop stays in UI.pm) */
{const _e=pmEff;pmEff=function(){const e=_e.apply(this,arguments);return xltOn('Look')?0:e}}
/* Half: the half-resolution wish of task BMA follows Extra light too */
{const _h=bmaHalfWant;bmaHalfWant=function(){return _h.apply(this,arguments)||(xltOn('Half')&&UI.bmaHalf!==false)}}
/* Fps: 30 even frames through the automatic frame cap's gate (all loops follow it) */
{const _o=pr3DynOn;pr3DynOn=function(){return _o.apply(this,arguments)||xltOn('Fps')}}
{const _g=pr3DynGate;pr3DynGate=function(now){const v=_g.apply(this,arguments);if(!xltOn('Fps'))return v;const L=XLT.lg;if(L.t===now)return L.v;L.t=now;if(!v)return L.v=false;
  let hz=60;try{hz=FPS.real||FPS.hz||60}catch(e){}if(hz<=33)return L.v=true;const vs=1000/hz;if(L.last&&now>L.last&&now-L.last<1000/30-vs*.5){XLT.n.fpsSkip++;return L.v=false}L.last=now;return L.v=true}}
/* Extras: the decorative extras flag of Live mode */
{const _x=lvmExtrasOff;lvmExtrasOff=function(){return _x.apply(this,arguments)||xltOn('Extras')}}
{const _s=lvmSet;lvmSet=function(){const r=_s.apply(this,arguments);try{if(xltOn('Extras')&&!document.body.classList.contains('lvmL'))document.body.classList.add('lvmL')}catch(e){}return r}}
/* Mix: the Mixer's pictures and level bars while playing (task MXO's even-frame split stays underneath) */
function xltFew(){try{if(typeof mxoFew==='function')return mxoFew()}catch(e){}return MXV.filter(cv=>{const id=cv.dataset.id;return id==='master'||id===selT})}
{const _d=drawMixer;drawMixer=function(){if(!xltOn('Mix')||!MXV||!xltPlaying())return _d.apply(this,arguments);const now=performance.now();
  if(now-XLT.mt<30){XLT.n.mixSkip++;return}XLT.mt=now;
  if(now-XLT.mf>=64){XLT.mf=now;XLT.n.mixFull++;return _d.apply(this,arguments)}
  const all=MXV,few=xltFew();XLT.n.mixFew++;MXV=few;try{return _d.apply(this,arguments)}finally{if(MXV===few)MXV=all}};if(window.drawMixer===_d)window.drawMixer=drawMixer}
/* MixPic: the other strips' pictures (shared Mixer canvas, task MXC) are cleared and not drawn; their level bars still move */
{const _g=mxcG;mxcG=function(cv){const r=_g.apply(this,arguments);if(!r||!xltOn('MixPic')||r.g===MXC.ng)return r;const id=cv&&cv.dataset&&cv.dataset.id;if(!id||id==='master'||id===selT||cv.classList.contains('ssec'))return r;
  try{const R=MXC.r.get(cv);if(R){const g=MXC.g;g.restore();MXC.open=false;const dx=R.pin?0:(MXC.sl-MXC.ms.scrollLeft)*MXC.ks,k=MXC.k*(ZOOM||1);g.clearRect(R.x+dx,R.y,R.w*k,R.h*k)}}catch(e){}
  XLT.n.picSkip++;if(!MXC.ng){const o=document.createElement('canvas');o.width=o.height=1;MXC.ng=o.getContext('2d')}return{g:MXC.ng,w:1,h:1}};if(window.mxcG===_g)window.mxcG=mxcG}
/* Under: the arrangement behind an open Mixer redraws 15 a second (full rate while a button is held) */
{const _a=drawArr;drawArr=function(phOnly){if(xltOn('Under')&&!XLT.held&&xltPlaying()){const w=document.getElementById('mixWin');if(w&&!w.hidden){const now=performance.now();if(now-XLT.ua<64){XLT.n.underSkip++;if(!phOnly)dirty=true;/* a full redraw waits for the next turn */return}XLT.ua=now}}return _a.apply(this,arguments)};if(window.drawArr===_a)window.drawArr=drawArr}
/* Sse: 15 a second, no in-between frames, header screens only on the selected track (others cleared once) */
{const _t=sseTick;sseTick=function(){if(!xltOn('Sse'))return _t.apply(this,arguments);const now=performance.now();if(now-XLT.st<64&&XLT.st){XLT.n.sseSkip++;return}XLT.st=now;XLT.n.sse++;return _t.apply(this,arguments)};if(window.sseTick===_t)window.sseTick=sseTick}
{const _w=sseTween;sseTween=function(){if(xltOn('Sse'))return;return _w.apply(this,arguments)};if(window.sseTween===_w)window.sseTween=sseTween}
{const _u=ufScGeo;ufScGeo=function(p){if(!xltOn('Sse')||!p||!p.dataset||p.dataset.id===selT){if(p)p._xltCl=0;return _u.apply(this,arguments)}
  if(p._xltCl!==1){p._xltCl=1;const g=_u.apply(this,arguments);if(g)try{sseClear(g)}catch(e){}}return null};if(window.ufScGeo===_u)window.ufScGeo=ufScGeo}
{const _m=sseMxCv;sseMxCv=function(p){if(!xltOn('Sse'))return _m.apply(this,arguments);const mx=p&&p.closest&&p.closest('.mx[data-id]');
  if(mx&&mx.dataset.id!==selT){if(p._xltCl!==1){p._xltCl=1;const g=_m.apply(this,arguments);if(g)try{sseClear(g)}catch(e){}}return null}if(p)p._xltCl=0;return _m.apply(this,arguments)};if(window.sseMxCv===_m)window.sseMxCv=sseMxCv}
/* Hdr: header meters of the other tracks 15 a second */
{const _r=culRate;culRate=function(h,id){if(!xltOn('Hdr')||id===selT)return _r.apply(this,arguments);const n=performance.now();if(n-(h._xltT||0)<64){XLT.n.hdrSkip++;return false}h._xltT=n;return true};if(window.culRate===_r)window.culRate=culRate}
/* Iv: device displays 15 a second while playing, full rate while a button is held */
{const _v=drawIV;drawIV=function(){if(!xltOn('Iv')||XLT.held||!xltPlaying())return _v.apply(this,arguments);const now=performance.now();if(now-XLT.iv<64){XLT.n.ivSkip++;return}XLT.iv=now;return _v.apply(this,arguments)};if(window.drawIV===_v)window.drawIV=drawIV}
/* Viz: the Visualizer 10 a second */
{const _z=vizFrame;vizFrame=function(now){try{if(xltOn('Viz')&&typeof now==='number'&&now-XLT.vz<96){XLT.n.vizSkip++;VZ.raf=requestAnimationFrame(vizFrame);return}XLT.vz=now}catch(e){}return _z.apply(this,arguments)};try{Object.defineProperty(vizFrame,'name',{value:'vizFrame'})}catch(e){}if(window.vizFrame===_z)window.vizFrame=vizFrame}
/* Map: the Map strip's live views (spectrum, levels, Map wave) 15 a second */
{const _p=lfMvTick;lfMvTick=function(now){if(typeof now==='number'&&xltOn('Map')&&!(LFMV.force>0)&&XLT.mv&&now>XLT.mv&&now-XLT.mv<64){XLT.n.mapSkip++;requestAnimationFrame(lfMvTick);return}if(typeof now==='number')XLT.mv=now;return _p.apply(this,arguments)};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}if(window.lfMvTick===_p)window.lfMvTick=lfMvTick}
/* Soft: blurred box-shadows (Lightest keeps 377 of them) go, hard edges stay. One sheet, made once from the page's own rules: each rule with a
   blurred shadow is repeated with only its unblurred shadows (or none), !important, after all others; switched with sheet.disabled. */
function xltSplit(v){const out=[];let d=0,c='';for(const ch of v){if(ch==='(')d++;else if(ch===')')d--;if(ch===','&&!d){out.push(c.trim());c=''}else c+=ch}if(c.trim())out.push(c.trim());return out}
function xltHard(v){if(!v||/^(none|inherit|initial|unset|var\()/i.test(v.trim()))return null;let soft=false;const keep=[];
  for(const sh of xltSplit(v)){const L=sh.replace(/#[0-9a-f]{3,8}\b/gi,' C ').replace(/(rgba?|hsla?|color-mix|var|calc)\([^()]*(\([^()]*\)[^()]*)*\)/gi,' C ').match(/-?\d*\.?\d+(px|em|rem)?\b/g)||[];if(/var\(|calc\(/i.test(sh)){keep.push(sh);continue}
    const blur=L.length>=3?parseFloat(L[2]):0;if(blur>0.5){soft=true;continue}keep.push(sh)}
  return soft?(keep.length?keep.join(', '):'none'):null}
function xltSoftBuild(){const out=[];let n=0;const walk=(rules,wrap)=>{for(const r of rules){try{
    if(r.type===1){const v=r.style&&r.style.getPropertyValue('box-shadow');if(v){const h=xltHard(v);if(h){out.push(wrap[0]+r.selectorText+'{box-shadow:'+h+'!important}'+wrap[1]);n++}}}
    else if(r.type===4&&r.cssRules)walk(r.cssRules,['@media '+r.conditionText+'{','}'])}catch(e){}}};
  for(const sh of document.styleSheets){if(sh.ownerNode&&sh.ownerNode.id==='xltSoft')continue;try{walk(sh.cssRules,['',''])}catch(e){}}
  let el=document.getElementById('xltSoft');if(!el){el=document.createElement('style');el.id='xltSoft';document.head.appendChild(el)}el.textContent=out.join('\n');XLT.soft={n,el};return el}
function xltSoftSync(){const on=xltOn('Soft');try{if(on&&!XLT.soft)xltSoftBuild();if(XLT.soft){const el=XLT.soft.el;if(!el.isConnected)document.head.appendChild(el);else if(el!==document.head.lastElementChild)document.head.appendChild(el);if(el.sheet)el.sheet.disabled=!on}}catch(e){console.error('task XLT soft',e)}}
/* switching */
function xltApply(){const on=UI.xlt===true,B=document.body.classList;B.toggle('xlt',on);B.toggle('xltNoL',xltOn('Lights'));
  {const d=xltOn('Dpr');if(window.__xltDpr!==d){window.__xltDpr=d;try{FITV++;MAPK=''}catch(e){}setTimeout(()=>{try{dispatchEvent(new Event('resize'))}catch(e){}},0)}}
  try{lvmSet()}catch(e){}if(!xltOn('Extras')&&!(typeof lvmLive==='function'&&lvmLive()))B.remove('lvmL');
  XLT.lg.last=0;try{PR3D.n=1;PR3D.back=4000}catch(e){}try{pmApply()}catch(e){console.error('task XLT',e)}
  try{dispatchEvent(new CustomEvent('lvmchange',{detail:{live:lvmLive(),level:lvmLv(),tier:lvmTierName(),extrasOff:lvmExtrasOff()}}))}catch(e){}
  for(const p of document.querySelectorAll('.lfpw,.mxp'))p._xltCl=0;xltSoftSync();dirty=true;xltSync()}
function xltSet(on,quiet){UI.xlt=!!on;saveUI();xltApply();if(!quiet)toast(on?'Extra light is on: the lightest screen for small and old computers.':'Extra light is off.')}
function xltPiece(k,on){UI['xlt'+k]=!!on;if(on)delete UI['xlt'+k];saveUI();xltApply()}
function xltSync(){for(const b of document.querySelectorAll('.xltSeg button'))b.setAttribute('aria-pressed',String((b.dataset.xlt==='on')===(UI.xlt===true)));
  for(const c of document.querySelectorAll('.xltBox input[data-xp]')){c.checked=UI['xlt'+c.dataset.xp]!==false;c.disabled=UI.xlt!==true}
  for(const e of document.querySelectorAll('.xltBox .xltList'))e.classList.toggle('off',UI.xlt!==true)}
function xltSettings(){const sec=document.querySelector('#setBody section[data-page=perf]');if(!sec||sec.querySelector('#xltBox'))return;const box=document.createElement('div');box.id='xltBox';box.className='pmhero xltBox';
  box.innerHTML='<div class="xlth"><b>Extra light</b><span class="xltSeg" role="group" aria-label="Extra light"><button type="button" data-xlt="off">Off</button><button type="button" data-xlt="on">On</button></span></div>'+
   '<small>For small and old computers (for example an Intel MacBook Pro). Everything gets as light as it can: sound and the playhead are not touched. Untick a line to keep that part as it is.</small>'+
   '<div class="xltList">'+XLT_P.map(([k,t,d])=>'<label title="'+d+'"><input type="checkbox" data-xp="'+k+'"><span>'+t+'</span>'+(d?'<em>'+d+'</em>':'')+'</label>').join('')+'</div>';
  const lv=sec.querySelector('#lvmBox'),h=sec.querySelector('.pmhero');if(lv)lv.after(box);else if(h)h.after(box);else sec.prepend(box);
  box.querySelector('.xltSeg').addEventListener('click',e=>{const x=e.target.closest('[data-xlt]');if(x)xltSet(x.dataset.xlt==='on')});
  box.addEventListener('change',e=>{const c=e.target.closest&&e.target.closest('input[data-xp]');if(c)xltPiece(c.dataset.xp,c.checked)});xltSync()}
{const _b=pmBuild;pmBuild=function(){const r=_b.apply(this,arguments);try{xltSettings()}catch(e){console.error('task XLT',e)}return r}}
(function(){const st=document.createElement('style');st.id='xltCss';st.textContent=
 'html body.xltNoL .lspL{display:none!important}'+
 '.xltBox{margin:0 0 12px}.xltBox .xlth{display:flex;align-items:center;gap:10px}.xltBox .xlth b{flex:1}.xltBox small{display:block;color:#9a9fad;font-size:var(--fs1,11px);line-height:15px;margin-top:6px}'+
 '.xltSeg{display:inline-flex;border:1px solid rgba(255,255,255,.12);border-radius:7px;overflow:hidden}.xltSeg button{padding:3px 11px;background:none;border:0;border-radius:0;color:#c9ccd4}'+
 '.xltSeg button[aria-pressed=true]{background:#3a3e48;color:#fff}.xltSeg button[data-xlt=on][aria-pressed=true]{background:#1f8a6a;color:#fff}'+
 '.xltList{display:grid;grid-template-columns:1fr 1fr;gap:4px 14px;margin-top:10px}.xltList.off{opacity:.45}.xltList label{display:flex;align-items:baseline;gap:6px;font-size:var(--fs1,11px);color:#c9ccd4;flex-wrap:wrap}'+
 '.xltList em{flex-basis:100%;padding-left:20px;font-style:normal;color:#6f7482;font-size:10px;line-height:13px}';document.head.appendChild(st)})();
/* commands */
setTimeout(()=>{try{if(typeof SCA==='undefined'||typeof SCM==='undefined'||SCM.has('xlt.toggle'))return;
  SCA.push({id:'xlt.toggle',g:'view',l:'Extra light on or off',d:'The lightest screen for small and old computers (Settings > Performance)',ic:'M3 10h14M10 3v14',run:()=>xltSet(UI.xlt!==true)});SCM.set('xlt.toggle',SCA[SCA.length-1])}catch(e){}},0);
/* old Intel Mac: on by itself once (a choice of your own is never overwritten); slow anywhere: offered once per start */
function xltGpu(){if(XLT.gpu!=null)return XLT.gpu;let n='';try{n=typeof pr2Gl==='function'?String(pr2Gl()).split(' · ')[0]:''}catch(e){}return XLT.gpu=n}
function xltOldMac(){try{const D=window.audiolabDesktop;if(!D||D.platform!=='darwin')return false;const n=xltGpu();return !!n&&!/apple/i.test(n)&&/intel|amd|radeon|nvidia|geforce/i.test(n)}catch(e){return false}}
setTimeout(()=>{try{if(typeof CHILD!=='undefined'&&CHILD)return;if(UI.xlt==null&&!UI.xltAsked&&xltOldMac()){UI.xltAsked=1;xltSet(true,true);
  try{notify({id:'xlt-auto',kind:'info',keep:true,text:'This Mac has an older graphics card ('+xltGpu().replace(/^ANGLE \(|\)$/g,'')+'), so Fortuan switched on Extra light: the lightest screen. Settings > Performance.',action:{label:'Switch off',run:()=>xltSet(false)}})}catch(e){toast('Extra light is on for this Mac (Settings > Performance).')}}}catch(e){console.error('task XLT',e)}},6000);
/* the slow check rides on the frame counter (a new reading every half second), no timer of its own */
{const _f=fpsTrack;fpsTrack=function(now){const t0=FPS.t,r=_f.apply(this,arguments);try{if(FPS.t!==t0&&UI.xlt==null&&!XLT.offer&&!document.hidden&&play.on){const f=FPS.fps|0;if(f>0&&f<24)XLT.low++;else XLT.low=0;
  if(XLT.low>=30){XLT.offer=true;notify({id:'xlt-offer',kind:'info',keep:true,text:'Fortuan draws only '+f+' frames a second on this computer. Extra light makes the screen much lighter (Settings > Performance).',action:{label:'Switch on',run:()=>xltSet(true)}})}}}catch(e){}return r};if(window.fpsTrack===_f)window.fpsTrack=fpsTrack}
setTimeout(()=>{try{xltSettings();if(UI.xlt===true)xltApply()}catch(e){console.error('task XLT',e)}},0);
window.XLT_HOOKS={on:xltOn,set:xltSet,piece:xltPiece,oldMac:xltOldMac,gpu:xltGpu,n:()=>Object.assign({},XLT.n,{soft:XLT.soft?XLT.soft.n:0,on:UI.xlt===true,eff:pmEff(),fpsCap:pr3DynOn()})};
/* ===== end of task XLT ===== */
