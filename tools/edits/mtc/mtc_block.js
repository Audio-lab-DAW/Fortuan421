/* ===== task MTC (Ilja, 14 Dec 2026, benchmark B1 v1.371, fixes 5 to 11: main-thread cost at Heavy) =====
   Same look and behaviour, less work on the page's main thread. UI.mtc=false switches all of it off, UI.mtc<Part>=false one part. */
window.MTC={on:k=>{try{return UI.mtc!==false&&UI['mtc'+k]!==false}catch(e){return true}},
 /* mutation records whose attributes end where they started (written again with the same value, or set and put back in one go) */
 same(ms){const first=new Map();for(const m of ms){const k=m.target;let o=first.get(k);if(!o)first.set(k,o=new Map());if(!o.has(m.attributeName))o.set(m.attributeName,m.oldValue)}
  for(const[el,o]of first)for(const[a,v]of o)if(v!==el.getAttribute(a))return false;return true},
 /* fix 8: one string of everything a light room's lights are made from (lamps, controls in relief, rows: element, class, colour, place to 0.01 px) */
 lsig(ep,k,dpr,sx,sy,Ls,ALL,RW){const f=v=>Math.round(v*100),c=e=>typeof e.className==='string'?e.className:'';let s=ep+'|'+k+'|'+dpr+'|'+sx+'|'+sy+'|';
  for(const b of Ls)s+=MTC.id(b.el)+' '+c(b.el)+' '+b.col+b.pow+','+f(b.x)+','+f(b.y)+','+f(b.w)+','+f(b.h)+';';s+='#';
  for(const b of ALL)s+=MTC.id(b.el)+' '+c(b.el)+','+f(b.x)+','+f(b.y)+','+f(b.w)+','+f(b.h)+','+(b.H==null?'':b.H)+';';s+='#';
  for(const b of RW)s+=MTC.id(b.el)+','+f(b.x)+','+f(b.y)+','+f(b.w)+','+f(b.h)+';';return s},
 id(el){let v=MTC.ids.get(el);if(!v)MTC.ids.set(el,v=++MTC.idn);return v},ids:new WeakMap(),idn:0};
/* fix 6 (Mixer open): the Mixer's shared picture canvas measured every picture after each of the 6 fits of an opening (about 90 ms each at Heavy);
   now it is measured once, in the next frame's read phase, or right before the first picture is drawn, whichever comes first */
{const _g=mxcGeo,M={p:0};const flush=()=>{if(M.p){M.p=0;_g()}};
 mxcGeo=function(){if(!MTC.on('Mxc'))return _g.apply(this,arguments);if(!M.p){M.p=1;(window.pcuPre||requestAnimationFrame)(flush)}};
 const _G=mxcG;mxcG=function(){flush();return _G.apply(this,arguments)};const _S=mxcSse;mxcSse=function(){flush();return _S.apply(this,arguments)};
 const _p=pm3Rest;pm3Rest=function(){if(M.p)return false;return _p.apply(this,arguments)};const _q=ltMxQuiet;ltMxQuiet=function(){if(M.p)return false;return _q.apply(this,arguments)};
 MTC.mxcFlush=flush}
function mtcTitle(el,t){if(el.title!==t)el.title=t}
/* Ilja (14 Dec 02:33, "smooth, or remove it completely ... one or the other"): the slow glow drift inside lit device buttons is removed; the
   buttons keep their lit glass look, standing still (the look they already had under reduced motion). Smooth would mean the compositor
   redrawing the screen at every refresh (240 a second) in the graphics process, which is already the limit at Light and Normal; held and
   stepped by hand (as since 8 Dec) every step was a full layer list rebuild on the page, 30 a second while playing. UI.mtcGlow=false = back. */
{const st=document.createElement('style');st.id='mtcGlowCss';st.textContent=['.seg','.abt','.etm','.ndtb','.eqty'].map(g=>'html:not(.mtcGlow) .dev '+g+'>button::after').join(',')+'{animation:none!important;will-change:auto!important}';document.head.appendChild(st);
 const sync=()=>{try{document.documentElement.classList.toggle('mtcGlow',UI.mtcGlow===false)}catch(e){}};sync();MTC.glow=sync}
/* fix 5 (B1: Layerize every refresh while playing). Chromium rebuilt its whole layer list on every frame because something on the page
   changed its box each frame. Every one of these had to go for the gain (one alone shows nothing); each keeps its look:
   - slider knobs (.hb .hk, automated volume/pan): moved by a transform on a held animation (see perf notes, 'held animation') instead of 'left';
   - value read-outs in the slider boxes: a zero-width, nearly see-through strip keeps the read-out's painted area the same when its text gets
     longer or shorter (-9.8 -> -10.2); the text node is rewritten in place instead of new elements every frame;
   - the pan screen's hairline (.pnsP): drawn as a background in a box that keeps its size, placed by background-position, instead of 'left';
   - peak marks (header and Mixer meters): see-through instead of display:none when the peak falls off the scale (edit script);
   - the playhead layer and the live value line dots: their transform goes through a held animation (the direct, cheap path);
   - the play button's beat pulse: its brightness flash runs as one short compositor animation per beat instead of a filter written
     every frame (a filter value change always rebuilds the list); the ring of light (box-shadow) is drawn as before.
   UI.mtcHk / mtcOut / mtcPns / mtcPk / mtcHold / mtcPlay = false brings each old way back. */
/* a see-through picture that still paints (a box with nothing to paint drops out of the layer list, and coming back rebuilds it) */
MTC.CLR='linear-gradient(rgba(0,0,0,.001),rgba(0,0,0,.001))';
MTC.HOLD=[[{transform:'none'},{transform:'none'}],{duration:1e9,iterations:Infinity,composite:'add'}];
MTC.hold=function(el){if(!el||el._mtcH||!el.animate||!MTC.on('Hold'))return;el._mtcH=1;try{el.animate(MTC.HOLD[0],MTC.HOLD[1]).pause()}catch(e){}};
/* one ResizeObserver for every slider box whose knob is held: the knob's travel in px is the box's width */
MTC.ro=function(el){if(!MTC._ro){if(typeof ResizeObserver!=='function')return;MTC._ro=new ResizeObserver(es=>{for(const e of es){const b=e.target,w=b.clientWidth,k=b._mtcK;b._mtcW=w;
   if(k&&k._mh&&k._n!=null){k._l0=k._n;k.style.left=(k._n*100).toFixed(2)+'%';k.style.transform='translate3d(0px,0,0)'}}})}
 if(!el._mtcRo){el._mtcRo=1;MTC._ro.observe(el)}};
function mtcHk(el,n){const k=el.querySelector('.hk');if(!k)return;const L=(n*100).toFixed(2)+'%';k._n=n;
 if(!MTC.on('Hk')||!k.animate){if(k._mh){k._mh=0;k.style.transform='';k.style.willChange=''}k.style.left=L;return}
 if(!k._mh){/* knobs that are moved now and then keep 'left'; three moves within 2.5 s (automation, a drag) = held from then on */
  const t=performance.now();if(!k._mt||t-k._mt>2500){k._mt=t;k._mc=0}k.style.left=L;if(++k._mc<3)return;
  k._mh=1;k._l0=n;el._mtcK=k;k.style.willChange='transform';k.style.transform='translate3d(0px,0,0)';try{k.animate(MTC.HOLD[0],MTC.HOLD[1]).pause()}catch(e){}MTC.ro(el);return}
 const w=el._mtcW;if(!(w>0)){k._l0=n;k.style.left=L;return}
 const tx='translate3d('+((n-k._l0)*w).toFixed(2)+'px,0,0)';if(k._tx!==tx){k._tx=tx;k.style.transform=tx}}
{const st=document.createElement('style');st.id='mtcCss';
 st.textContent=
  /* read-outs: the strip starts where the text starts and is 64 px long, so the painted area no longer follows the text's width */
  'html:not(.mtcOutOff) #hdrin .hb output::before{content:"";display:inline-block;width:64px;height:1px;margin-right:-64px;background:rgba(0,0,0,.001);vertical-align:top;pointer-events:none}'+
  /* the pan screen's hairline: same place (4 px in, then --pn of the rest), same colour and width */
  'html:not(.mtcPnsOff) body #hdrin#hdrin#hdrin#hdrin .hdr .zw>.lfpw:not(.lfpf)>.pnsP{left:4px;right:4px;width:auto;border-left:0;'+
  /* one picture as large as the box, only its stops move (a small picture moved by background-position still rebuilt the list) */
  '--mtcX:calc(var(--pn,.5) * 100%);background:linear-gradient(to right,transparent var(--mtcX),#eef1f7 var(--mtcX),#eef1f7 calc(var(--mtcX) + var(--pnsHw,1px)),transparent calc(var(--mtcX) + var(--pnsHw,1px)))}';
 document.head.appendChild(st);
 const sync=()=>{const h=document.documentElement;try{h.classList.toggle('mtcOutOff',!MTC.on('Out'));h.classList.toggle('mtcPnsOff',!MTC.on('Pns'))}catch(e){}};sync();MTC.css=sync}
/* read-outs: the same text in the same nodes (lkOut built a new text and a new unit element on every change) */
{const _l=lkOut;lkOut=function(o,s){if(!MTC.on('Out'))return _l.apply(this,arguments);s=String(s);const f=o.firstChild,n=o.childNodes.length,m=LKU.exec(s);
  if(m){const u=o.firstElementChild;if(n===2&&f.nodeType===3&&u&&u.className==='lku'&&!u.firstElementChild){const a=m[1]+m[2];if(f.data!==a)f.data=a;if(u.textContent!==m[3])u.textContent=m[3];return}}
  else if(n===1&&f.nodeType===3){if(f.data!==s)f.data=s;return}
  return _l.apply(this,arguments)}}
/* the playhead layer and the live value line */
{const _m=phlMake;phlMake=function(){const r=_m.apply(this,arguments);try{if(PHL.c)MTC.hold(PHL.c)}catch(e){}return r}
 const _a=alvMake;alvMake=function(){const r=_a.apply(this,arguments);try{for(const e of[ALV.el,ALV.dt])if(e&&!e._mtcH&&MTC.on('Hold')){/* a box of 0 x 0 px gets no layer of its own and the cheap path does not apply: 1 x 1 px, nothing painted */e.style.width=e.style.height='1px';e.style.willChange='transform';MTC.hold(e)}}catch(e){}return r}}
/* the play button's beat pulse. Beats on the grid: one endless compositor animation a bar long (four flashes, the first one brighter),
   started in step with the song and started again only when the tempo changes or the timing drifts more than 40 ms (at most every 2 s).
   Following the kick, or counting in: one short animation per flash. The ring of light (box-shadow) is drawn as before. */
{const _g=playGlow,M={id:null,a:null,loop:null,key:'',spb:0,stable:0,tol:40,gap:2000,t:0,n:0};
 const F=i=>({filter:'brightness('+(1+.55*i).toFixed(3)+') saturate('+(1+.3*i).toFixed(3)+')'}),D=.36,N=12;
 const kill=a=>{if(a){try{a.cancel()}catch(e){}}return null};
 const stop=()=>{M.a=kill(M.a);M.loop=kill(M.loop);M.id=null;M.key=''};
 /* four beats; acc 1 on the first, .7 on the others (as before); each flash decays over D seconds or until the next beat */
 const barK=spb=>{const K=[],L=Math.min(D,spb*.98);for(let q=0;q<4;q++){const acc=q===0?1:.7,o0=q/4;
   for(let s=0;s<=N;s++){const t=s*L/N,i=s===N?0:Math.exp(-t/.045)*acc;K.push(Object.assign(F(i),{offset:o0+t/spb/4}))}}
  K.push(Object.assign(F(0),{offset:1-1e-4}));K.push(Object.assign(F(1),{offset:1}));return K};
 playGlow=function(){if(!MTC.on('Play')){stop();return _g.apply(this,arguments)}const b=$('#bPlay');
  if(!play.on){stop();if(b.style.boxShadow){b.style.boxShadow='';b.style.filter='';b.style.background=''}return}
  let dt,acc=1,id=null;const spb=60/S.bpm,src=UI.flashSrc==='kick'?'kick':'beat';
  if(play.counting){const x=(ctx.currentTime-(play.t0-1e9))*S.bpm/60;dt=((x%1))*spb;id='c'+Math.floor(x)}
  else{const bd=curDisp(),beatDt=(((bd%1)+1)%1)*spb;acc=Math.floor(bd)%4===0?1:.7;
   if(src==='kick'){kickDetect();dt=ctx.currentTime-KLAST;id='k'+KLAST}else dt=beatDt;
   if(src==='beat'){M.stable=Math.abs(spb-M.spb)<1e-6?M.stable+1:0;M.spb=spb;
    if(M.stable>=3&&b.animate){const P=spb*4000,want=((((bd%4)+4)%4)/4)*P,key=spb.toFixed(6);let ok=M.loop&&M.key===key;
     if(ok){const ct=M.loop.currentTime;let e=Math.abs(((ct%P)+P)%P-want);e=Math.min(e,P-e);if(!(e<=M.tol)&&performance.now()-M.t>M.gap)ok=false}
     if(!ok){M.loop=kill(M.loop);M.a=kill(M.a);try{M.loop=b.animate(barK(spb),{duration:P,iterations:Infinity});M.loop.currentTime=want;M.key=key;M.t=performance.now();M.n++}catch(e){M.loop=null}}
     if(M.loop)id=null}
    else{M.loop=kill(M.loop);M.key='';id='b'+Math.floor(bd)}}}
  if(b.style.filter)b.style.filter='';
  if(id&&id!==M.id&&dt<.3){M.id=id;M.a=kill(M.a);const K=[];for(let s=0;s<=N;s++){const i=s===N?0:Math.exp(-(dt+s*D/N)/.045)*acc;K.push(F(i))}
   try{M.a=b.animate(K,{duration:D*1000,easing:'linear'})}catch(e){M.a=null}}
  const i=Math.exp(-dt/.045)*acc,j=i.toFixed(2);if(b._ltG===j&&b.style.boxShadow)return;b._ltG=j;
  b.style.boxShadow=`0 0 0 1px rgba(190,255,225,${(.25+.75*i).toFixed(2)}),0 0 3px 0 rgba(170,255,215,${(.9*i).toFixed(2)}),0 0 9px 0 rgba(62,207,142,${(.55*i).toFixed(2)}),inset 0 1px 0 rgba(255,255,255,${(.35+.5*i).toFixed(2)}),inset 0 0 6px rgba(255,255,255,${(.45*i).toFixed(2)})`}
 MTC.pg=M;try{Object.defineProperty(playGlow,'name',{value:'playGlow'})}catch(e){}try{if(typeof ltpW==='function')playGlow=ltpW(playGlow,1,'playGlow')}catch(e){}}
/* fix 7 (envelope click 128-168 ms at Heavy): after any edit the loudness map compares one fingerprint per 8-bar piece of the song. Each piece
   walked every clip of every track and wrote out each clip it touches again (its envelope as text, its warp markers), so a long clip was written
   out once per piece: about 110 ms per edit at Heavy in the cloud. Now each clip is written out once per comparison and shared by the pieces it
   touches. Same fingerprints, character for character (the clip list below is the one in mapHash). UI.mtcMap=false = as before. */
{const _q=mpqHashes,_h=mapHash;let CC=null;
 mpqHashes=function(D){if(!MTC.on('Map')||CC)return _q.apply(this,arguments);CC=new Map();try{return _q.apply(this,arguments)}finally{CC=null}};
 mapHash=function(ci,SG){if(!CC)return _h.apply(this,arguments);SG=SG||mapSigs();const b0=ci*MAPCH-MAPPRE,b1=(ci+1)*MAPCH,o=[S.bpm];
  for(const t of S.tracks){const cl=[];for(const c of t.clips)if(c.start+c.len>b0&&c.start<b1){let a=CC.get(c);
    if(!a){a=[c.start,c.len,c.off,c.mute,c.buf,c.gain,c.fi,c.fo,c.notes?c.notes.length+':'+(c.notes.reduce((a,n)=>a+n.p*7+n.s*13+n.l*3+(n.m?1:0),0)):0,c.env?JSON.stringify(c.env):0,c.warp?warpSig(c):0,c.cd?cdvSig(c):0];CC.set(c,a)}
    cl.push(a)}if(cl.length)o.push(SG.get(t.id),cl)}return JSON.stringify(o)}}
/* fix 6 (add track, Warp, any header rebuild): a header rebuild measured the whole header column three times over (about 40 ms each at Heavy):
   the group brackets after the group look, the level meters after the Track controls grid, the brackets again from a follow-up. Now the brackets
   and the meter fit wait until the rebuild and its follow-ups are done, in the same task (before anything is drawn), and run once; the meter fit
   reads every header first and then writes, instead of read, write, read. UI.mtcRh=false = as before. */
function mtcHmf(){if(typeof hdrin==='undefined'||!hdrin)return;if(!HMF.ro&&MTC.hmf0)return MTC.hmf0();/* the first time: the original, which makes the meters' one size observer */
 const W=[],off=UI.hmf===false;for(const vm of hdrin.querySelectorAll('.hdr .zw>.vm')){const zw=vm.parentElement;if(HMF.ro&&!zw._hmf){zw._hmf=1;HMF.ro.observe(zw)}
  W.push([vm,!off&&zw.classList.contains('zw')&&vm.style.gridRow?Math.max(8,zw.clientHeight-vm.offsetTop)+'px':null])}
 for(const[vm,v]of W){if(v==null){if(vm.style.maxHeight)vm.style.removeProperty('max-height')}else if(vm.style.maxHeight!==v){vm.style.setProperty('max-height',v,'important');HMF.n++}}}
{const M={d:0,b:0,h:0,q:0,n:0},_rh=renderHeaders,_tb=tgBrackets,_ha=hmfAll;
 const flush=()=>{M.q=0;const h=M.h,b=M.b;M.h=M.b=0;M.n++;if(h)try{mtcHmf()}catch(e){console.error('header meters fit',e)}if(b)try{_tb()}catch(e){console.error(e)}};
 renderHeaders=function(){if(!MTC.on('Rh'))return _rh.apply(this,arguments);M.d++;try{return _rh.apply(this,arguments)}finally{if(--M.d===0&&!M.q){M.q=1;M.b=M.h=1;queueMicrotask(flush)}}};
 tgBrackets=function(){if(M.d||M.q){M.b=1;return}return _tb.apply(this,arguments)};
 hmfAll=function(){if(M.d||M.q){M.h=1;return}return _ha.apply(this,arguments)};MTC.rh=M;MTC.hmf0=_ha}
/* fix 6 (Warp enter and leave, the clip pitch tool): opening and closing them laid out the rows and then rebuilt all 64 track headers (about
   80 ms of script plus a full restyle at Heavy) only because one row changes height. The headers are the same tracks in the same order, so
   they are kept; the rows are laid out as before and a grown header gets its height the usual way (lgzHdr / cptHdr). If the tracks differ,
   the full rebuild runs. UI.mtcWz=false = as before. */
function mtcHdrSame(){if(typeof hdrin==='undefined'||!hdrin)return false;let i=0;for(const el of hdrin.children){if(!el.classList.contains('hdr'))continue;const t=S.tracks[i++];if(!t||el.dataset.id!==String(t.id))return false}return i===S.tracks.length}
{let keep=0;const _rh=renderHeaders;renderHeaders=function(){if(keep&&MTC.on('Wz')&&mtcHdrSame()){MTC.wzKept=(MTC.wzKept||0)+1;try{lgzHdr.k=null;lgzHdr()}catch(e){}return}return _rh.apply(this,arguments)};
 const W=f=>function(){keep++;try{return f.apply(this,arguments)}finally{keep--}};wzTall=W(wzTall);wzLeave=W(wzLeave);cptEnter=W(cptEnter);cptLeave=W(cptLeave)}
/* fix 6 (Mixer open, 340-560 ms stalls at Heavy): every Mixer fit restyles the whole Mixer (about 8,600 elements) several times, because it
   sets the fader height and picture size on the Mixer's outer boxes. A rebuild asked for two fits in a row (after the strips, and again after
   the settings part is mounted); now the fits asked for during a rebuild run once, at its end. The later fit (the window's size observer)
   still runs: the fit needs a second pass to settle the master strip. UI.mtcMx=false = as before. */
{const M={d:0,p:0,n:0},_rm=renderMixer,_mf=mxFit;
 renderMixer=function(){if(!MTC.on('Mx'))return _rm.apply(this,arguments);M.d++;let r;try{r=_rm.apply(this,arguments)}finally{M.d--}
  if(!M.d&&M.p){M.p=0;mxFit()}return r};
 mxFit=function(){if(M.d&&MTC.on('Mx')){M.p=1;return}M.n++;return _mf.apply(this,arguments)};MTC.mx=M}
/* fix 11 (B1: the automatic frame limit changed step 131 to 285 times a run, 1 to 2 a second): on the 240 Hz screen it tried the next faster
   step every 4 to 8 s whenever few frames came late, and fell back a second later because the page could not draw that fast. Now it measures
   what one frame really costs the page (from the start of the frame to the first task after it: scripts, style, layout, paint) and tries a
   faster step only when that cost fits it (95 % of the step; in a simulation of 3 min at Normal-like loads 24 steps -> 2, same fps); a try that still fails waits longer before the next one
   (8, 16, then 30 s; back to 4 s after a step holds 20 s, Play, Stop or the Mixer opening or closing). Slowing down is unchanged. UI.mtcCap=false = as before. */
{const M={c:0,t0:0,q:0,n:PR3D.n,upT:0,fail:0,k:'',blk:0,tries:0,fails:0},_pre=AO.pcu.pre,_g=pr3DynGate;
 const done=()=>{M.q=0;const d=performance.now()-M.t0;if(d>0&&d<1000)M.c=M.c?M.c*.9+d*.1:d};
 AO.pcu.pre=function(now){if(!M.q&&MTC.on('Cap')){M.q=1;M.t0=performance.now();setTimeout(done,0)}return _pre&&_pre.apply(this,arguments)};
 pr3DynGate=function(now){const D=PR3D;if(!MTC.on('Cap')||!pr3DynOn())return _g.apply(this,arguments);
  let k='';try{const w=document.getElementById('mixWin');k=(play.on?1:0)+'|'+(w&&!w.hidden?1:0)}catch(e){}if(k!==M.k){M.k=k;M.fail=0}
  const hz=FPS.real||FPS.hz||60,fits=D.n>1&&M.c>0&&M.c<.95*1000/hz*(D.n-1);if(D.n>1&&!fits){D.okT=now;M.blk++}
  const v=_g.apply(this,arguments);
  if(D.n!==M.n){if(D.n<M.n){M.upT=now;M.tries++}else if(M.upT&&now-M.upT<3000){M.fail=Math.min(3,M.fail+1);M.fails++}M.n=D.n}
  if(M.fail&&M.upT&&D.n===M.n&&now-M.upT>20000)M.fail=0;
  if(M.fail){const want=Math.min(30000,4000*Math.pow(2,M.fail));if(D.back<want)D.back=want}
  return v};MTC.cap=M}
/* ===== end task MTC ===== */
