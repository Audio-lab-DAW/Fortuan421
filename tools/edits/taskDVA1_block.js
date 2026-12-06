/* ===== task DVA 1 (the user, 6 Dec 2026: "when you press hide the picture or hide the controls, there should be a snappy, fast animation so you see what's happening").
   The device panel is built again on every change, so nothing could move: a part was simply there or not. Now, around lfFoldApply only:
   - a part that goes (the picture, the controls, or everything but the side bar when a device folds) fades and steps aside first (70 ms, on the old panel);
   - then the panel is built as before and everything that is still there glides from where it was to where it is now (150 ms): the parts of the device and the devices after it;
     the end of the device's frame draws back with them, and a part that comes back fades in from its side;
   - nothing is measured or resized per frame (only opacity and translate), no sound or saved value is touched, the state is set at the click as before;
   - no motion where the system asks for reduced motion, in a hidden window and in pinned windows; a second click during the motion finishes the first at once.
   task DVA 3 (the user, 6 Dec 2026: "not every element is sliding at the same speed ... there is like a ghosting ... sometimes it kind of flickers ... slow down the animation by 50 milliseconds"):
   - everything that moves, moves by ONE distance (how much the device got narrower or wider): the controls, their panel, the buttons and the devices after it are one block;
   - the glass layer over the devices (one canvas that is drawn from measured places, so it trailed behind as a second, ghost copy) steps aside for the motion, the way it does when
     the strip bounces: each panel's own background takes its place, and the glass comes back once it has been drawn again; the connection lines fade back in;
   - the controls' panel is placed before the motion starts (it was placed one frame later and jumped);
   - 50 ms slower (the glide 200 ms), and the controls leave in 130 ms, like they come. ===== */
const DVA={pend:null,an:[],ov:[],gh:null,t:0,gq:0,PRE:90,PREK:130,MOVE:200,KN:'.dfs,.eqside,.dug,.dvrail,.dvval,.dvface,.dspr'};
{const st=document.createElement('style');st.textContent='#fxin>svg.chain{transition:opacity .15s}#fxin.dvaon>svg.chain{opacity:0!important;transition:none}html body.dvamv .dvgCv{visibility:hidden}html body.dvamv.dvg #fxin#fxin:not(.pinb) .dev.dvf>.devb>.dvrail{background:rgba(30,32,40,.92)}html body.dvamv.dvg #fxin#fxin:not(.pinb) .dev.dvf.dvpic>.devb>.dvface{background:rgba(28,30,38,.94)}#fxin>.dvagh{position:absolute;pointer-events:none;transform-origin:0 50%;margin:0;padding:0;border:0}';document.head.appendChild(st)}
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
    if(hadK&&o.lfKn===false)for(const c of B.children)if(c.matches(DVA.KN)&&dvaVis(c))out.push([c,2])}
  return out}
function dvaStop(){for(const a of DVA.an)try{a.cancel()}catch(e){}DVA.an=[];clearTimeout(DVA.t);DVA.t=0;for(const e of DVA.ov)try{e.style.removeProperty('overflow')}catch(e2){}DVA.ov=[];if(DVA.gh){DVA.gh.remove();DVA.gh=null}fxin.classList.remove('dvaon')}
/* the motion is over: what was placed by measuring while things moved is placed again */
function dvaEnd(){dvaStop();try{for(const D of fxin.querySelectorAll(':scope>.dev.dvf'))if(D.querySelector(':scope>.devb>.dvrail'))dvRail(D)}catch(e){}try{drawChain()}catch(e){}try{dvgDirty()}catch(e){}dirty=true;
  /* the glass comes back once it has been drawn at the final places (two frames), unless another motion has started */
  const q=++DVA.gq;requestAnimationFrame(()=>requestAnimationFrame(()=>{if(q!==DVA.gq||DVA.pend||DVA.t||DVA.an.length)return;document.body.classList.remove('dvamv');try{dvgDirty()}catch(e){}}))}
function dvaMove(F,before,fk){const L=[...fxin.querySelectorAll(':scope>.dev')];if(L.length!==F.n){dvaEnd();return}const D=L[F.i];try{if(D.querySelector(':scope>.devb>.dvrail'))dvRail(D)}catch(e){}
  const E=dvaParts(D,L),after=dvaSnap(E),B=E.get('c:B'),o={duration:DVA.MOVE,easing:'cubic-bezier(.2,.9,.25,1)'};
  const b0=before.get('d'+F.i),a0=after.get('d'+F.i),newB=!before.has('c:B'),dW=b0&&a0?b0.w-a0.w:0;let n=0;
  const sk=after.has('b:DIV.dfs')?'b:DIV.dfs':'b:DIV.eqside';/* the controls' panel does what the controls do (it is hidden while the picture is, so it would count as new) */
  for(const[k,a0r] of after){const rl=k==='b:DIV.dvrail'&&after.has(sk),a=rl?after.get(sk):a0r,e=E.get(k),b=before.get(rl?sk:k);if(k==='c:B'&&b)continue;if(k[0]==='b'&&newB)continue;
    if(b){const dx=b.x-a.x;if(k==='d'+F.i||Math.abs(dW)<1||Math.abs(dx)<1||dx*dW<0)continue;DVA.an.push(e.animate({translate:[dW+'px 0px','0px 0px']},o));n++}
    else if(k[0]!=='d'){const s=k[0]==='b'&&e.matches(DVA.KN)?1:-1;DVA.an.push(e.animate({opacity:[0,1],translate:[(s*14)+'px 0px','0px 0px']},o));n++}}
  if(b0&&a0&&a0.w<b0.w-1){/* narrower: the parts glide in from outside the new frame, and the end of the old frame draws back with them */
    for(const e of[D,B])if(e){e.style.setProperty('overflow','visible','important');DVA.ov.push(e)}
    const g=document.createElement('div'),fr=fxin.getBoundingClientRect(),cs=getComputedStyle(D),rr=cs.borderTopRightRadius;g.className='dvagh';g.setAttribute('aria-hidden','true');
    g.style.cssText='left:'+(a0.x+a0.w-8-fr.left+fxin.scrollLeft-fxin.clientLeft)+'px;top:'+(a0.y-fr.top+fxin.scrollTop-fxin.clientTop)+'px;width:'+(b0.w-a0.w+8)+'px;height:'+a0.h+'px;background:'+cs.backgroundColor+';border-radius:0 '+rr+' '+rr+' 0';
    fxin.insertBefore(g,D);DVA.gh=g;DVA.an.push(g.animate({scale:['1 1',(8/(b0.w-a0.w+8)).toFixed(4)+' 1']},o));n++}
  if(fk)try{const b=D.querySelector('.lfdm>[data-lfd="'+fk+'"]');if(b&&b.offsetWidth&&(!document.activeElement||document.activeElement===document.body))b.focus({preventScroll:true})}catch(e){}
  if(!n){dvaEnd();return}
  fxin.classList.add('dvaon');DVA.t=setTimeout(dvaEnd,DVA.MOVE+20)}
function dvaRun(o,apply){
  if(DVA.pend){const p=DVA.pend;DVA.pend=null;clearTimeout(p.t);p.go(false);dvaEnd()}
  let F=null;if(!dvaOff())try{F=dvaDev(o)}catch(e){}
  if(!F){if(DVA.t||DVA.an.length)dvaEnd();return apply()}
  dvaStop();DVA.gq++;document.body.classList.add('dvamv');
  let before,gone=[],fk=null;try{before=dvaSnap(dvaParts(F.D,[...fxin.querySelectorAll(':scope>.dev')]));gone=dvaGone(F.D,o);const ae=document.activeElement;if(ae&&ae.matches&&ae.matches('.lfdm>button.lfdh')&&F.D.contains(ae))fk=ae.dataset.lfd}catch(e){dvaEnd();return apply()}
  const go=anim=>{dvaStop();const r=apply();if(anim)try{dvaMove(F,before,fk)}catch(e){console.error('AudioLab device motion',e);dvaEnd()}return r};
  if(!gone.length)return go(true);
  fxin.classList.add('dvaon');
  const kn=gone.some(g=>g[1]===2),ms=kn?DVA.PREK:DVA.PRE;
  for(const[e,s] of gone)try{DVA.an.push(e.animate({opacity:[1,0],translate:['0px 0px',(s===2?14:-8)+'px 0px']},{duration:ms,easing:kn?'ease-in-out':'ease-out',fill:'forwards'}))}catch(e2){}
  const p={go,t:setTimeout(()=>{if(DVA.pend!==p)return;DVA.pend=null;if(F.D.isConnected)go(true);else{go(false);dvaEnd()}},ms)};DVA.pend=p}
{const _a=lfFoldApply;lfFoldApply=function(o){const a=()=>_a.call(this,o);try{return dvaRun(o,a)}catch(e){console.error('AudioLab device motion',e);return a()}}}
