/* ===== task MXO (Ilja, 15 Dec 2026: "Can we do all of those?", the seven Mixer speed-ups) =====
   Opening the Mixer and playing with it open were the slowest steps of benchmark B1. Measured headless (Heavy song, 64 tracks, playing):
   one open ran the size fit 8 times, and each fit restyled the whole Mixer (~6,500 elements) twice, because the sizes (--fh, --sh,
   --fxh, --mxzTop) were custom properties on .mxs that every element inside inherits; then the light engine relit all 64 strips.
   1+2. Off-screen strips are put to sleep (class mxoOff: content-visibility hidden, so the browser skips their style, layout and paint,
        and the light engine leaves them out of the Mixer room). They wake as they scroll into view (one strip of margin each side).
        The look of what is on screen is unchanged. UI.mxoCull=false = old.
   2b.  The size values live in one small style sheet on the elements that use them (.fwrap, .slot, .mxi, master) instead of on .mxs (and --msq/--msqh of the square pictures instead of on #mixWin), so
        a fit restyles ~200 elements, not ~6,500. Code reading or writing ms.style '--fh' etc. keeps working (the .mxs style object
        answers from the sheet). UI.mxoVar=false = old (takes effect at the next Mixer open).
   3.   The light engine relights only the Mixer's rooms when the Mixer changes size (it relit every room of the app 5 times per open).
   Part 2 (playing with the Mixer open):
   1b.  A fader moved by automation relit the whole Mixer room ~10 times a second (each move of its cap). Now at most once a second
        while it moves, and once when it rests (task OMT's rest pass); a fader you hold relights at once. UI.mxoCap=false = old.
   3.   Strip pictures and level bars of the other strips draw at most 30 times a second (no in-between frames); the selected strip and
        the master keep the full rate. UI.mxoRate=false. The pan stereoscope lives only on the selected strip (the master has its own
        scope); the other strips' stereoscope screens are cleared once and stay still. UI.mxoSse=false.
   4.   The effects lists' screen light (lspMxScr) is worked out only when a list, its size or the awake strips changed, and never for
        sleeping strips (it read every slot of all 64 strips after each Mixer relight). UI.mxoScr=false.
   5.   Cables off: no cable list is worked out on each change and no cable geometry is measured. UI.mxoCab=false.
   6.   The headroom Guard read-out on the master redraws at most 10 times a second (it ran on every change). UI.mxoHg=false.
   7.   Level wells: below Full effects (Performance stop Optimised or lower) the wells are flat (no level-lit walls); in Full effects
        they keep their light. UI.mxoWell=false.
   Wrapped functions declared inside a block (omtCapSkip and others) are also set on window, where callers in other blocks look.
   UI.mxoX=false = all of task MXO off. Counters: MXO_HOOKS.n(). */
const MXO={v:{},st:null,n:{fit:0,cull:0,wake:0,sleep:0,capLet:0,capHeld:0,full:0,few:0,scrSkip:0,scrRun:0,cabSkip:0,hgSkip:0},sl:0,capT:0,rt:0,few:null,fewK:null,fewS:null,hgT:0,hgP:0,cabWas:false,flat:null};
function mxoOn(k){return UI.mxoX!==false&&(!k||UI['mxo'+k]!==false)}
const MXO_K={'--fh':'#mixWin .mxs .mxf .fwrap','--sh':'#mixWin .mxs .mxi .slot','--fxh':'#mixWin .mxs .mxi','--mxzTop':'#mixWin .mxs>.mx.master'},
 MXO_KW={'--msq':'#mixWin .mx:not(.master) .mxv','--msqh':'#mixWin .mx:not(.master) .mxv'},MXO_SEL=Object.assign({},MXO_K,MXO_KW);
/* one small sheet per value: changing --fh restyles only the fader wraps, not the slots or pictures */
function mxoCss(){for(const k in MXO_SEL){let e=MXO.st&&MXO.st[k];const v=MXO.v[k],t=v?'html body '+MXO_SEL[k]+'{'+k+':'+v+'}':'';
  if(!e){if(!t)continue;MXO.st=MXO.st||{};e=MXO.st[k]=document.createElement('style');e.id='mxoVar'+k.slice(2)}if(!e.isConnected)document.head.appendChild(e);if(e.textContent!==t)e.textContent=t}}
function mxoVarHook(el,K){if(!el||el._mxoV)return;el._mxoV=1;const st=el.style,set=st.setProperty,get=st.getPropertyValue,rem=st.removeProperty;
  st.setProperty=function(k,v,p){if(k in K){v=v==null?'':String(v);if(!v){if(k in MXO.v){delete MXO.v[k];mxoCss()}return}if(MXO.v[k]!==v){MXO.v[k]=v;mxoCss()}return}return set.call(this,k,v,p)};
  st.getPropertyValue=function(k){if(k in K)return MXO.v[k]||'';return get.call(this,k)};
  st.removeProperty=function(k){if(k in K){const o=MXO.v[k]||'';if(k in MXO.v){delete MXO.v[k];mxoCss()}return o}return rem.call(this,k)}}
function mxoHook(ms){if(!ms||ms._mxo)return;ms._mxo=1;
  if(mxoOn('Var')){mxoVarHook(ms,MXO_K);mxoVarHook(ms.closest('#mixWin'),MXO_KW)}
  ms.addEventListener('scroll',()=>{MXO.sl=ms.scrollLeft;mxoCull(ms,true)},{passive:true})}
/* which strips are on screen: exact (offsets, after a fit or on scroll) or, before the first layout, an estimate from the saved scroll and the screen width */
function mxoCull(ms,exact){if(!ms)return;const S0=ms.querySelectorAll(':scope>.mx[data-id]:not(.master)');
  if(!mxoOn('Cull')){for(const e of S0)if(e.classList.contains('mxoOff'))e.classList.remove('mxoOff');return}
  MXO.n.cull++;const w=ms.closest('#mixWin'),cmp=!!(w&&w.classList.contains('mxcmp'));let L,R;
  if(exact){L=ms.scrollLeft;R=L+ms.clientWidth}else{L=MXO.sl||0;R=L+innerWidth/(ZOOM||1)}
  const pw=(cmp?46:(mxsO().w||96))+4;
  for(let i=0;i<S0.length;i++){const e=S0[i];let x0,x1;if(exact){x0=e.offsetLeft;x1=x0+e.offsetWidth}else{x0=8+i*pw;x1=x0+pw}
    const off=x1<L-pw||x0>R+pw;if(off!==e.classList.contains('mxoOff')){e.classList.toggle('mxoOff',off);MXO.n[off?'sleep':'wake']++}}}
function mxoRoom(){try{const r=window.LSP_HOOKS&&LSP_HOOKS.roomOf&&LSP_HOOKS.roomOf('#mixWin .mxs');if(r){const c=mxoOn('Cull')?'.mx.mxoOff':'';if(r.cull!==c){r.cull=c;LSP_HOOKS.touch&&LSP_HOOKS.touch(document.querySelector('#mixWin .mxs'))}}}catch(e){}}
{const st=document.createElement('style');st.id='mxoCss';st.textContent='html body #mixWin .mxs>.mx.mxoOff{content-visibility:hidden}';document.head.appendChild(st)}
{const _f=mxFit;mxFit=function(){if(!mxoOn())return _f.apply(this,arguments);const w=document.getElementById('mixWin'),ms=w&&!w.hidden&&w.querySelector('.mxs');
  if(ms){mxoHook(ms);if(!ms._mxoC){ms._mxoC=1;mxoCull(ms,false);mxoRoom()}}MXO.n.fit++;const r=_f.apply(this,arguments);
  if(ms&&ms.isConnected)try{mxoCull(ms,true)}catch(e){console.error('task MXO',e)}return r}}
{const _r=renderMixer;renderMixer=function(){const r=_r.apply(this,arguments);if(mxoOn()){const ms=document.querySelector('#mixWin .mxs');if(ms)mxoHook(ms)}return r}}
/* the strips' overhang checks (task UF ufMxOver, task MSQ msqSlack) read every child of every strip, which woke every sleeping strip.
   Strips built the same way (same children, same number of slots and sends) measure the same, so only the awake strips plus one strip
   of each other build are read (a sleeping one is laid out on its own for that read, nothing else wakes) */
function mxoSig(mx){let k='';for(const c of mx.children)k+=c.tagName+'.'+c.className+':'+c.childElementCount+(c.classList.contains('mxi')?'/'+c.getElementsByClassName('slot').length:'')+'|';return k}
function mxoMeasured(ms){const all=ms.querySelectorAll(':scope>.mx[data-id]:not(.master)'),seen=new Set(),out=[],late=[];
  for(const e of all){if(e.classList.contains('mxoOff'))late.push(e);else{seen.add(mxoSig(e));out.push(e)}}
  for(const e of late){const k=mxoSig(e);if(!seen.has(k)){seen.add(k);out.push(e)}}return out}
function mxoOver(ms,z){let n=-1e9;for(const mx of mxoMeasured(ms)){const r=mx.getBoundingClientRect(),pb=parseFloat(getComputedStyle(mx).paddingBottom)||0;
    for(const c of mx.children){if(!c.offsetParent&&getComputedStyle(c).display==='none')continue;const p=getComputedStyle(c).position;if(p==='absolute'||p==='fixed')continue;n=Math.max(n,(c.getBoundingClientRect().bottom-(r.bottom-pb*z))/z)}}return n}
{const _o=ufMxOver;ufMxOver=function(ms){if(!mxoOn('Cull')||!ms||!ms.querySelector(':scope>.mx.mxoOff'))return _o.apply(this,arguments);const n=mxoOver(ms,ZOOM||1);return n===-1e9?0:Math.max(0,n)}}
{const _s=msqSlack;msqSlack=function(ms){if(!mxoOn('Cull')||!ms||!ms.querySelector(':scope>.mx.mxoOff'))return _s.apply(this,arguments);const n=mxoOver(ms,ZOOM||1);return n===-1e9?0:-n}}
/* the light engine relit every room (track headers ~80 ms each at Heavy) whenever any room changed size; the Mixer floats over the others,
   so its resizes (5 while it opens) relight only the Mixer's own rooms. UI.mxoLro=false = old */
function mxoRoMix(ents,rooms){if(!mxoOn('Lro')||!ents||!ents.length)return null;const w=document.getElementById('mixWin');if(!w)return null;
  for(const en of ents)if(!w.contains(en.target))return null;return rooms.filter(r=>r.el&&r.el.isConnected&&w.contains(r.el))}
/* 1b: automated fader caps */
{const _c=omtCapSkip;omtCapSkip=function(el,room){if(!mxoOn('Cap')||!el||!el.closest||!el.closest('#mixWin')||lfMxDrag)return _c.apply(this,arguments);
  const now=performance.now();if(now-MXO.capT>=1000){MXO.capT=now;MXO.n.capLet++;return _c.apply(this,arguments)}
  MXO.n.capHeld++;try{OMT.cap.add([el,room]);clearTimeout(OMT.capT);OMT.capT=setTimeout(omtCapRest,400)}catch(e){}return true};if(window.omtCapSkip===_c)window.omtCapSkip=omtCapSkip}
/* 3: the other strips at most 30 a second, only on the frames that draw everything (even frames), while playing */
function mxoFew(){const all=MXV;if(MXO.fewK!==all||MXO.fewS!==selT){MXO.few=all.filter(cv=>{const id=cv.dataset.id;return id==='master'||id===selT});MXO.fewK=all;MXO.fewS=selT}return MXO.few}
{const _d=drawMixer;drawMixer=function(){if(!mxoOn())return _d.apply(this,arguments);
  {const w=document.getElementById('mixWin');if(w){const fl=mxoOn('Well')&&pmEff()<3;if(MXO.flat!==fl||w.classList.contains('mxoFlat')!==fl){MXO.flat=fl;w.classList.toggle('mxoFlat',fl)}}}
  if(!mxoOn('Rate')||!MXV||!(play.on||(typeof LIVE==='object'&&LIVE&&LIVE.size>0)))return _d.apply(this,arguments);
  const now=performance.now();if(!(FRN%2)&&now-MXO.rt>=25){MXO.rt=now;MXO.n.full++;return _d.apply(this,arguments)}
  const all=MXV,few=mxoFew();MXO.n.few++;MXV=few;try{return _d.apply(this,arguments)}finally{if(MXV===few)MXV=all}}}
{const st=document.createElement('style');st.id='mxoCss2';st.textContent='html body #mixWin.mxoFlat .mxf .fm>i.lspWw{display:none!important}';document.head.appendChild(st)}
/* 3: stereoscope only on the selected strip */
{const _s=sseMxCv;sseMxCv=function(p){if(!mxoOn('Sse'))return _s.apply(this,arguments);const mx=p&&p.closest&&p.closest('.mx[data-id]');
  if(mx&&mx.dataset.id!==selT){if(p._mxoCl!==1){const g=_s.apply(this,arguments);if(g)try{sseClear(g)}catch(e){}p._mxoCl=1}return null}p._mxoCl=0;return _s.apply(this,arguments)};if(window.sseMxCv===_s)window.sseMxCv=sseMxCv}
/* 4: the effects lists' screen light: skipped when nothing it reads can have changed */
function mxoScrSame(r,fx,w){if(!mxoOn('Scr'))return false;let k=w.className+'|'+(MXO.v['--fxh']||'')+'|'+(MXO.v['--sh']||'')+'|'+(r.cull||'')+'|'+(typeof ZOOM!=='undefined'?ZOOM:1)+'|'+(fx.clientWidth|0);
  for(const m of fx.querySelectorAll('.mxi')){const st=m.parentElement;if(r.cull&&m.closest(r.cull)){k+='z';continue}k+='#'+(st?st.dataset.id+st.className+(st.getAttribute('style')||''):'');for(const sl of m.children)k+=sl.className+(sl.dataset.fid||'')+',';}
  if(r._mxoScr===k){MXO.n.scrSkip++;return true}r._mxoScr=k;MXO.n.scrRun++;return false}
/* 5: cables off = no cable list and no cable geometry */
{const _cc=cabChanged;cabChanged=function(){if(!mxoOn('Cab')||cabOn())return _cc.apply(this,arguments);const w=document.getElementById('mixWin');if(!w||w.hidden)return;const T=CAB.rT;
  if(!T||T.length!==S.tracks.length||S.tracks.some((t,i)=>t!==T[i]))return _cc.apply(this,arguments);MXO.n.cabSkip++};if(window.cabChanged===_cc)window.cabChanged=cabChanged}
{const _cd=cabDraw;cabDraw=function(){const on=cabOn();if(!mxoOn('Cab')||on||MXO.cabWas){MXO.cabWas=on;return _cd.apply(this,arguments)}
  const w=document.getElementById('mixWin');if(w&&w.classList.contains('mxcab'))w.classList.remove('mxcab');if(w&&w.querySelector('.mxs>svg.cabs'))return _cd.apply(this,arguments);MXO.n.cabSkip++};if(window.cabDraw===_cd)window.cabDraw=cabDraw}
/* 6: the Guard read-out at most 10 a second */
{const _h=mdHgPaint;mdHgPaint=function(){if(!mxoOn('Hg'))return _h.apply(this,arguments);const now=performance.now();if(now-MXO.hgT>=100){MXO.hgT=now;return _h.apply(this,arguments)}
  MXO.n.hgSkip++;if(!MXO.hgP)MXO.hgP=setTimeout(()=>{MXO.hgP=0;MXO.hgT=performance.now();try{_h()}catch(e){}},Math.max(10,100-(now-MXO.hgT)))};if(window.mdHgPaint===_h)window.mdHgPaint=mdHgPaint}
window.MXO_HOOKS={scrSame:mxoScrSame,roMix:mxoRoMix,n:()=>Object.assign({},MXO.n,{v:Object.assign({},MXO.v),off:document.querySelectorAll('#mixWin .mx.mxoOff').length}),cull:mxoCull};
/* ===== end of task MXO ===== */
