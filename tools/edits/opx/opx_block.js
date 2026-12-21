/* ===== task OPX (bench B1 1.761 leftovers, 21 Dec 2026, after PR 1031): the sound graph's sync beside 421Thalamus, minimised frames, the hex badges' page search =====
   Switches (all on by default; false = as before): UI.opxX (everything), UI.opxRest, UI.opxBg, UI.opxHx. Counters: OPX_HOOKS.n().
   1 REST  syncGraph (the web engine's graph sync, 0.62 ms/frame and 1144 runs in 133 s in the Heavy report while 421Thalamus played) was
           still asked for by every automation step, modulator paint and send/gain move (sgSoon). While the web engine rests beside
           421Thalamus (PW 2c: its AudioContext is suspended, nothing it would play is heard) such a sync changes nothing anyone hears; it is
           now held and done ONCE when the web engine wakes (Stop, a preview, a key, 421Thalamus off, a display that reads it...).
           Structural changes (changed(true): a new track, a device added) still sync at once, as before.
   2 BG    sgSoon waited for "the next frame" (requestAnimationFrame). Minimised, the background pump ran that callback 4 times a second and
           each run counted as a page frame (PFZ: the last thing that kept "minimised = 0 page frames" from holding). Hidden or minimised,
           the sync now waits on a 16 ms timer instead: same work, no frame.
   3 HX    hxTick searched the whole page (querySelectorAll 'canvas.hxc,canvas.ldbc' + '.navAtom .bubc') 4 times a second, about 1 ms each
           with Heavy's 9658 elements. Now it reads the browser's live class lists (no search). ===== */
const OPX={held:false,n:{held:0,flush:0,raf:0,tm:0,hxScan:0}};
function opxOn(k){try{return UI.opxX!==false&&(!k||UI['opx'+k]!==false)}catch(e){return true}}
function opxResting(){try{return!!(PWZ.on&&play.on&&pwOn())}catch(e){return false}}
function opxHidden(){try{if(document.hidden)return true;const h=AOS.host;return!!(h&&h.minimized)}catch(e){return false}}
{const _s=sgSoon;sgSoon=function(){if(opxOn('Rest')&&opxResting()){if(!OPX.held)OPX.n.held++;OPX.held=true;return}
  if(SGQ)return;
  if(opxOn('Bg')&&opxHidden()){OPX.n.tm++;SGQ=-1;setTimeout(()=>{SGQ=0;syncGraph()},16);return}
  OPX.n.raf++;return _s.apply(this,arguments)}}
try{Object.defineProperty(sgSoon,'name',{value:'sgSoon'})}catch(e){}
/* a sync that ran clears the held one; every way out of the rest goes through pwWake (Stop, 421Thalamus off via pwcTick, a sound, a display), which does the held one */
{const _g=syncGraph;syncGraph=function(){OPX.held=false;return _g.apply(this,arguments)};try{Object.defineProperty(syncGraph,'name',{value:'syncGraph'})}catch(e){}}
function opxFlush(){if(!OPX.held||opxResting())return;OPX.held=false;OPX.n.flush++;try{sgSoon()}catch(e){}}
{const _w=pwWake;pwWake=function(){const r=_w.apply(this,arguments);opxFlush();return r}}
/* 3: the hex badges and the atom's bubble from live class lists */
{const HC=document.getElementsByClassName('hxc'),LC=document.getElementsByClassName('ldbc'),BC=document.getElementsByClassName('bubc'),_o=ltHxCvs;
 ltHxCvs=function(){if(!opxOn('Hx'))return _o.apply(this,arguments);const L=LTHX,A=L.a;A.length=0;
  for(const x of HC)if(x.tagName==='CANVAS')A.push(x);for(const x of LC)if(x.tagName==='CANVAS'&&!x.classList.contains('hxc'))A.push(x);
  if(L.bn!==BC.length||(L.b&&!L.b.isConnected)){OPX.n.hxScan++;L.bn=BC.length;L.b=null;for(const x of BC)if(x.closest('.navAtom')){L.b=x;break}}
  L.t=performance.now();return A}}
window.OPX_HOOKS={st:OPX,n:()=>Object.assign({held:OPX.held},OPX.n),on:opxOn,flush:opxFlush};
/* ===== end of task OPX ===== */
