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
   UI.mxoX=false = all of task MXO off. Counters: MXO_HOOKS.n(). */
const MXO={v:{},st:null,n:{fit:0,cull:0,wake:0,sleep:0},sl:0};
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
window.MXO_HOOKS={roMix:mxoRoMix,n:()=>Object.assign({},MXO.n,{v:Object.assign({},MXO.v),off:document.querySelectorAll('#mixWin .mx.mxoOff').length}),cull:mxoCull};
/* ===== end of task MXO ===== */
