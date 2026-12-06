/* ===== task DVA 1 (the user, 6 Dec 2026: "when you press hide the picture or hide the controls, there should be a snappy, fast animation so you see what's happening").
   The device panel is built again on every change, so nothing could move: a part was simply there or not. Now, around lfFoldApply only:
   - a part that goes (the picture, the controls, or everything but the side bar when a device folds) fades and steps aside first (70 ms, on the old panel);
   - then the panel is built as before and everything that is still there glides from where it was to where it is now (150 ms): the parts of the device and the devices after it;
     the end of the device's frame draws back with them, and a part that comes back fades in from its side;
   - nothing is measured or resized per frame (only opacity and translate), no sound or saved value is touched, the state is set at the click as before;
   - no motion where the system asks for reduced motion, in a hidden window and in pinned windows; a second click during the motion finishes the first at once. ===== */
const DVA={pend:null,an:[],ov:[],gh:null,t:0,PRE:70,MOVE:150,KN:'.dfs,.eqside,.dug,.dvrail,.dvval,.dvface,.dspr'};
{const st=document.createElement('style');st.textContent='#fxin.dvaon>svg.chain{opacity:0!important}#fxin>.dvagh{position:absolute;pointer-events:none;transform-origin:0 50%;margin:0;padding:0;border:0}';document.head.appendChild(st)}
function dvaOff(){try{return document.hidden||matchMedia('(prefers-reduced-motion: reduce)').matches||typeof Element.prototype.animate!=='function'||!CSS.supports('translate','1px 1px')}catch(e){return true}}
function dvaDev(o){const L=[...fxin.querySelectorAll(':scope>.dev')];for(let i=0;i<L.length;i++){let w=null;try{w=lfFoldOwn(L[i])}catch(e){}if(w===o)return{D:L[i],i,n:L.length}}return null}
function dvaVis(e){return!!(e&&e.getClientRects().length)}
function dvaKey(e){return e.tagName+'.'+(typeof e.className==='string'?e.className.split(' ')[0]:'')}
/* the parts of a device by name (a name used twice is left alone) */
function dvaParts(D,L){const E=new Map(),put=(k,e)=>E.set(k,E.has(k)?null:e),B=D.querySelector(':scope>.devb');L.forEach((d,i)=>put('d'+i,d));for(const c of D.children)if(c!==B)put('c:'+dvaKey(c),c);if(B){put('c:B',B);for(const c of B.children)put('b:'+dvaKey(c),c)}return E}
function dvaSnap(E){const m=new Map();for(const[k,e] of E)if(e&&dvaVis(e)){const r=e.getBoundingClientRect();m.set(k,{x:r.left,y:r.top,w:r.width,h:r.height})}return m}
/* the parts that are about to go, with the side they leave to */
function dvaGone(D,o){const B=D.querySelector(':scope>.devb'),out=[];if(D.classList.contains('lffold'))return out;const hadP=!D.classList.contains('lfpar'),hadK=!D.classList.contains('lfnokn');
  if(o.lfFold){for(const c of D.children)if(!c.classList.contains('devh')&&dvaVis(c))out.push([c,-1])}
  else if(B){if(hadP&&o.lfPic===false)for(const c of B.children)if(!c.matches(DVA.KN+',.dvtr')&&dvaVis(c))out.push([c,-1]);
    if(hadK&&o.lfKn===false)for(const c of B.children)if(c.matches(DVA.KN)&&dvaVis(c))out.push([c,1])}
  return out}
function dvaStop(){for(const a of DVA.an)try{a.cancel()}catch(e){}DVA.an=[];clearTimeout(DVA.t);DVA.t=0;for(const e of DVA.ov)try{e.style.removeProperty('overflow')}catch(e2){}DVA.ov=[];if(DVA.gh){DVA.gh.remove();DVA.gh=null}fxin.classList.remove('dvaon')}
/* the motion is over: what was placed by measuring while things moved is placed again */
function dvaEnd(){dvaStop();try{for(const D of fxin.querySelectorAll(':scope>.dev.dvf'))if(D.querySelector(':scope>.devb>.dvrail'))dvRail(D)}catch(e){}try{drawChain()}catch(e){}try{dvgDirty()}catch(e){}dirty=true}
function dvaMove(F,before,fk){const L=[...fxin.querySelectorAll(':scope>.dev')];if(L.length!==F.n)return;const D=L[F.i],E=dvaParts(D,L),after=dvaSnap(E),B=E.get('c:B'),o={duration:DVA.MOVE,easing:'cubic-bezier(.2,.9,.25,1)'};
  const b0=before.get('d'+F.i),a0=after.get('d'+F.i),newB=!before.has('c:B');let n=0;
  for(const[k,a] of after){const e=E.get(k),b=before.get(k);if(k==='c:B'&&b)continue;if(k[0]==='b'&&newB)continue;
    if(b){const dx=b.x-a.x,dy=b.y-a.y;if(Math.abs(dx)<1&&Math.abs(dy)<1)continue;DVA.an.push(e.animate({translate:[dx+'px '+dy+'px','0px 0px']},o));n++}
    else if(k[0]!=='d'){const s=k[0]==='b'&&e.matches(DVA.KN)?1:-1;DVA.an.push(e.animate({opacity:[0,1],translate:[(s*14)+'px 0px','0px 0px']},o));n++}}
  if(b0&&a0&&a0.w<b0.w-1){/* narrower: the parts glide in from outside the new frame, and the end of the old frame draws back with them */
    for(const e of[D,B])if(e){e.style.setProperty('overflow','visible','important');DVA.ov.push(e)}
    const g=document.createElement('div'),fr=fxin.getBoundingClientRect(),cs=getComputedStyle(D),rr=cs.borderTopRightRadius;g.className='dvagh';g.setAttribute('aria-hidden','true');
    g.style.cssText='left:'+(a0.x+a0.w-8-fr.left+fxin.scrollLeft-fxin.clientLeft)+'px;top:'+(a0.y-fr.top+fxin.scrollTop-fxin.clientTop)+'px;width:'+(b0.w-a0.w+8)+'px;height:'+a0.h+'px;background:'+cs.backgroundColor+';border-radius:0 '+rr+' '+rr+' 0';
    fxin.insertBefore(g,D);DVA.gh=g;DVA.an.push(g.animate({scale:['1 1',(8/(b0.w-a0.w+8)).toFixed(4)+' 1']},o));n++}
  if(fk)try{const b=D.querySelector('.lfdm>[data-lfd="'+fk+'"]');if(b&&b.offsetWidth&&(!document.activeElement||document.activeElement===document.body))b.focus({preventScroll:true})}catch(e){}
  if(!n){dvaStop();return}
  fxin.classList.add('dvaon');DVA.t=setTimeout(dvaEnd,DVA.MOVE+20)}
function dvaRun(o,apply){
  if(DVA.pend){const p=DVA.pend;DVA.pend=null;clearTimeout(p.t);p.go(false)}
  let F=null;if(!dvaOff())try{F=dvaDev(o)}catch(e){}
  if(!F){if(DVA.t||DVA.an.length)dvaEnd();return apply()}
  dvaStop();
  let before,gone=[],fk=null;try{before=dvaSnap(dvaParts(F.D,[...fxin.querySelectorAll(':scope>.dev')]));gone=dvaGone(F.D,o);const ae=document.activeElement;if(ae&&ae.matches&&ae.matches('.lfdm>button.lfdh')&&F.D.contains(ae))fk=ae.dataset.lfd}catch(e){return apply()}
  const go=anim=>{dvaStop();const r=apply();if(anim)try{dvaMove(F,before,fk)}catch(e){console.error('AudioLab device motion',e);dvaEnd()}return r};
  if(!gone.length)return go(true);
  fxin.classList.add('dvaon');
  for(const[e,s] of gone)try{DVA.an.push(e.animate({opacity:[1,0],translate:['0px 0px',(s*8)+'px 0px']},{duration:DVA.PRE,easing:'ease-out',fill:'forwards'}))}catch(e2){}
  const p={go,t:setTimeout(()=>{if(DVA.pend!==p)return;DVA.pend=null;go(F.D.isConnected)},DVA.PRE)};DVA.pend=p}
{const _a=lfFoldApply;lfFoldApply=function(o){const a=()=>_a.call(this,o);try{return dvaRun(o,a)}catch(e){console.error('AudioLab device motion',e);return a()}}}
