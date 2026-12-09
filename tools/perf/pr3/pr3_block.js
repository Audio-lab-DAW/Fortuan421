/* ===== task PR3 (Ilja, 7 Dec 2026: speed round 2 from the native 0.903 report and trace; same look, no sound change) ===== */
const PR3={fontSet:0,fontSkip:0,eqSkip:0};
/* 1. Every meter bar in the mixer faders ('.fm u') was its own graphics layer (will-change:transform, left from when the level was a scaleY;
   the level is a clip-path now). With the LED ladder look each of those layers also carries a mask and a filter, so the Mac trace shows
   ~70 render passes a frame with the Mixer open and layer building going from ~1 to ~4 ms a frame. Painted with their strip instead
   (same pixels; headless with moving levels 13.6 -> 17.9 fps, layer building -40 %). UI.pr3Fm=false brings the layers back (after a reload). */
/* 8 Dec, from the native 0.907 traces: the track headers' level meters change every frame and sat in the header column's one big graphics
   layer, so the graphics process redrew that layer every frame (2.4 ms a frame with the Mixer closed, 4.5 with it open, 17 to 22 ms in every
   slow 14 fps moment: 70 to 85 % of all tile drawing there). Each header meter is now its own small layer (17 x 60 px), so only that is redrawn.
   Same pixels. UI.pr3Vm=false turns it off (after a reload). */
/* fader designs that give the scale ticks a colour of their own: that colour goes into --pr3tk for the rule above */
function pr3TkD(){let o='';try{FDS.forEach((d,i)=>{const m=/§ \.fsc span::after\{background:([^;}]+)/.exec(d.css||'');if(m)o+='.fd'+(i+1)+'{--pr3tk:'+m[1]+'}'})}catch(e){}return o}
function pr3Css(){let st=document.getElementById('pr3Css');const a=UI.pr3Fm===false?'':'html body .mxf .fm u{will-change:auto!important}',b=(UI.pr3Vm===false?'':'#hdrin .hdr .vm{will-change:transform}')+
    /* 8 Dec, 0.908 trace: the same for the two other things that change every frame inside a big layer. The moving tick strip of the bar and time
       clocks made the whole transport bar's layer be redrawn every frame (0.8 to 1.6 ms of the graphics process); each clock box is now its own
       layer (UI.pr3Ck=false = off). In the Mixer a strip's whole layer was redrawn whenever its level bars moved (about ten layers a frame,
       0.5 to 1.5 ms each); the pair of bars of a strip is one small layer now (not one per bar, as before v0.904). UI.pr3Fl=false = off. */
    (UI.pr3Ck===false?'':'#tr .lcd.mdtk{will-change:transform}')+(UI.pr3Fl===false?'':'#mixWin .mxf .fm{will-change:transform}')+
    /* 8 Dec, 0.910 trace: the small pan marker in the devices panel fades between yellow and green (background-color .3s). Chromium runs a
       background colour fade on the compositor: for as long as it runs, a new picture of the page is made at every screen refresh (240 a second on
       the user's screen: about 70 extra pictures a second while a song plays, each one a full pass of the graphics process). The same fade now runs
       on the text colour, which the page thread does in the frames it makes anyway (the marker is painted in currentColor): same look.
       UI.pr3Pb=false = off. */
    /* 8 Dec (Ilja: the glass faders are slow, "maybe it needs its own light glass design, without refraction or just blur"): Glass (6),
       Neon (10) and In the groove (12) bent and blurred what is behind each cap with a backdrop filter: one extra drawing pass per cap,
       redone on every frame because the level bars behind it move. Light glass: no backdrop filter; the caps keep their gradients,
       highlights and rims, and a faint white fill and a rim sheen stand in for the brightening the filter gave. UI.pr3Fg=false = the old caps. */
    (UI.pr3Fg===false?'':'html body .fd6.fd6.fd6 .mxf .fv i::after,html body .fd10.fd10.fd10 .mxf .fv i::after,html body .fd12.fd12.fd12 .mxf .fv i::after{-webkit-backdrop-filter:none!important;backdrop-filter:none!important}'+
      'html body .fd6.fd6.fd6 .mxf .fv i::after{background-color:rgba(235,245,255,.16)!important}'+
      'html body .fd10.fd10.fd10 .mxf .fv i::after,html body .fd12.fd12.fd12 .mxf .fv i::after{background-color:rgba(235,245,255,.07)!important}')+
    /* 8 Dec (Ilja: "make the channels themselves on the mixer non-transparent ... and don't have any glass render behind it ... in between
       there's still some glass effects"): every channel strip gets a solid background like the selected one; glass shows only between strips
       (section 17 refreshes it less often). UI.pr3Mo=false = see-through strips. */
    (UI.pr3Mo===false?'':'html body #mixWin .mx[data-id]:not(.sel):not(.master){background-color:rgb(23,25,29)!important}')+
    /* 8 Dec (Ilja: "can we do something about the glass effect there to save some CPU"): no glass behind the Mixer at all (section 18);
       the window and its tab take the solid look floating windows have when glass is off. UI.pr3Mg=false = glass in the gaps. */
    (UI.pr3Mg===false||UI.pr3Mo===false?'':'html body #mixWin.fwin.pr3ng,html body #mixWin.pr3ng>.fwh{background:rgb(var(--gtr2))!important}')+
    (UI.pr3Mg===false||UI.pr3Mo===false||UI.pr3Fr===false?'':'html body #mixWin.pr3fr{isolation:isolate}html body #mixWin>canvas.pr3Fr{position:absolute;inset:0;width:100%;height:100%;z-index:-1;pointer-events:none;border-radius:inherit;display:block}')+
    (UI.pr3Pb===false?'':'.hb.pan.pan.pan:not(#_a):not(#_b) .pbm{color:#f5c84c;background-color:currentColor;transition:left .28s cubic-bezier(.25,.7,.35,1),color .3s}.hb.pan.pan.pan.pbok:not(#_a):not(#_b) .pbm{color:#3ecf8e}')+
    /* 8 Dec: what a layer list rebuild costs grows with the number of see-through, clipped or moved parts on the page (about 3,500 with the
       Mixer open). The tick marks of the pan dials (5 lines and the needle per dial, on every track header and Mixer strip) and the small
       ticks of the fader scales were each see-through with `opacity`, which makes each one a separate entry. The same see-through amount
       is now part of the line's own colour (stroke-opacity, a colour with alpha): same pixels, about 630 entries fewer.
       UI.pr3Tk=false = the old way (after a reload). */
    (UI.pr3Tk===false?'':'html body .hpd:not(#_a) svg .lfTk{opacity:1;stroke-opacity:.65}html body .hpd:not(#_a) svg .lfTk.c{opacity:1;stroke-opacity:.8}html body .hpd:not(#_a):not(#_b) svg .hpn{opacity:1;stroke-opacity:.55}'+
      '#mixWin svg.cabs.pr3cv .cflg{display:none}'+'html body #mixWin .mxf .fsc span.lfTk::after{opacity:1;background:color-mix(in srgb,var(--pr3tk,var(--lk-tick)) 70%,transparent)}'+pr3TkD());
  if(!a&&!b){if(st)st.remove();return}
  if(!st){st=document.createElement('style');st.id='pr3Css';document.head.appendChild(st)}st.textContent=a+b}
try{pr3Css()}catch(e){}
/* 2. Setting a canvas font makes Chromium bring the page's styles up to date first, every time, even when the font is the same
   (it checks for "no change" only after the style pass). In the trace that is ~27 ms of forced style passes a second (EQ display,
   mixer, header meters, keyboard strip). Now a font that is already set (same text, same resolved font, no web font loaded since) is
   not set again. Only for plain px fonts (no em, %, var, inherit); every 0.5 s and on resize or font loads the next set goes through as before.
   UI.pr3Font=false turns it off. */
{const P=window.CanvasRenderingContext2D&&CanvasRenderingContext2D.prototype,D=P&&Object.getOwnPropertyDescriptor(P,'font');
 if(D&&D.get&&D.set){let ep=0;const bump=()=>{ep++},ok=new Map(),plain=v=>{let r=ok.get(v);if(r===undefined){r=typeof v==='string'&&/\dpx/.test(v)&&!/em\b|%|var\(|inherit|larger|smaller/.test(v);if(ok.size<500)ok.set(v,r)}return r};
  try{document.fonts&&document.fonts.addEventListener('loadingdone',bump)}catch(e){}addEventListener('resize',bump);setInterval(bump,500);
  Object.defineProperty(P,'font',{configurable:true,enumerable:D.enumerable,get:D.get,set(v){
    if(UI.pr3Font!==false){const c=this.__pr3f;if(c&&c.v===v&&c.e===ep&&plain(v)&&D.get.call(this)===c.o){PR3.fontSkip++;return}}
    D.set.call(this,v);PR3.fontSet++;this.__pr3f={v,o:D.get.call(this),e:ep}}})}}
/* 3. The EQ display's info label (live fix lfEqInfo) read the label's width and computed opacity every frame (a forced layout, ~16 ms a
   second in the trace) to learn whether the DOM label is shown. That answer only changes with layout, so it is kept per device for
   250 ms; the text and colour are still written at once. UI.pr3Eq=false = old. */
{const _q=lfEqInfo,C=new Map();lfEqInfo=function(f,txt,col){if(UI.pr3Eq===false)return _q.apply(this,arguments);const n=performance.now(),c=C.get(f.id);
  if(!c||n-c.t>250){const v=_q.apply(this,arguments);C.set(f.id,{t:n,v});return v}PR3.eqSkip++;
  for(const e of document.querySelectorAll('.dev[data-id="'+f.id+'"] .lfinfo')){if(e.dataset.t!==txt){e.dataset.t=txt;e.textContent=txt;e.title=txt}if(e.style.getPropertyValue('--bc')!==col)e.style.setProperty('--bc',col)}return c.v}}
/* 4. The devices panel's scroll bar (live fix, 'lfFxBar') re-measured the panel (scrollWidth, boxes: forced layouts) in every frame in
   which anything inside the panel changed a class or style, which is every frame while playing; it also does so every 400 ms and on
   scroll and resize. Changes inside the panel now ask for it at most every 120 ms. */
/* 5. ovReach (windows kept on screen) ran every second and reads every window handle's box; it also runs after each drag, resize
   and pointer release, so the timer is now every 4 s (done in pr3_edit.py). */
/* 6. Ilja (7 Dec 19:17, after the mixer research: DAWs such as Ardour update meters about 25 a second, openDAW caps at 60): the Mixer's
   pictures (meters, strip views, numbers; drawMixer, which already skips every second frame) draw about 30 times a second at most: only every 2nd, 4th or 8th
   frame, whichever is at least 30 ms apart (240 Hz: was 120 a second). Under ~65 fps nothing changes. Odd frames pass as before. UI.pr3Mx=false = old. */
{const _d=drawMixer;let lt=0,ema=8;drawMixer=function(){const n=performance.now();if(lt&&n>lt&&n-lt<500)ema+=(n-lt-ema)*.1;lt=n;
  if(UI.pr3Mx!==false){const k=ema*2>=30?2:ema*4>=30?4:8;PR3.k=k;/* draw frames are multiples of 2 (and of 4 for the pan field), so the other ticks stay in step */if(FRN%k){if(!(FRN%2)){PR3.mxSkip=(PR3.mxSkip||0)+1}return FRN%2?_d.apply(this,arguments):undefined}}
  return _d.apply(this,arguments)};try{Object.defineProperty(drawMixer,'name',{value:'drawMixer'})}catch(e){}}
/* 8 Dec (native 0.908 trace, Mixer open): the slow glow patterns of lit buttons (lfGlassSmoke 19 s, lspSwirl, lspSweep ...) are endless transform
   animations, which the compositor runs on every screen refresh: the screen was put together 114 times a second while the page made 42 frames,
   and each of those extra pictures costs the graphics process about 3.7 ms (over a quarter of its time). Endless, slow (3 s or longer), smooth
   animations of transform/opacity are now held and moved on by hand at most 30 times a second, in step with the page's own frames: the same
   motion (a 19 s drift in 33 ms steps), no extra pictures. UI.pr3An=false = as before. */
const PR3A=new Map();let pr3AnT=0,pr3AnR=0;
function pr3AnScan(){if(UI.pr3An===false){for(const[a] of PR3A){try{a.play()}catch(e){}}PR3A.clear();return}
  let L=[];try{L=document.getAnimations()}catch(e){return}const now=performance.now();
  for(const a of L){if(PR3A.has(a)||a.playState!=='running'||!a.effect||!a.animationName)continue;let t;try{t=a.effect.getComputedTiming()}catch(e){continue}
    if(t.iterations!==Infinity||!(t.duration>=3000)||/^steps/.test(t.easing||''))continue;
    let ok=true;try{for(const k of a.effect.getKeyframes())for(const p in k)if(!/^(offset|easing|composite|computedOffset|transform|opacity|translate|rotate|scale)$/.test(p)){ok=false;break}}catch(e){ok=false}
    if(!ok)continue;try{const ct=a.currentTime;a.pause();PR3A.set(a,{off:(typeof ct==='number'?ct:0)-now});if(!a._pr3){a._pr3=1;a.addEventListener('cancel',pr3AnGone);a.addEventListener('finish',pr3AnGone)}}catch(e){}}
  /* styles are up to date here (getAnimations above), so reading the state costs nothing */
  for(const[a] of PR3A){const tg=a.effect&&a.effect.target;if(!tg||!tg.isConnected||a.playState!=='paused')PR3A.delete(a)}
  if(PR3A.size&&!pr3AnR)pr3AnR=requestAnimationFrame(pr3AnStep)}
/* 8 Dec, 0.910 trace: the step read each animation's playState before moving it on. That read makes Chromium bring styles and layout up to
   date on the spot, and the write right after makes them stale again: 63 forced style passes and 18 forced layouts a second (31 ms a second on
   the user's Mac). The step now only writes. An animation that the styles ended (button switched off) tells us with its 'cancel' event; if a
   step moved it once more before that event arrived, it is ended again there, so it cannot stay on. */
function pr3AnGone(e){const a=e&&e.target;if(!a)return;if(PR3A.delete(a)&&e.type==='cancel'){try{a.cancel()}catch(x){}}}
function pr3AnStep(now){pr3AnR=0;if(!PR3A.size||UI.pr3An===false)return;if(UI.pr3Sl!==false&&UI.pr3Dom!==false&&pr3MixOn()?(now-pr3AnT>=50&&pr3SlowAt(now)):(now-pr3AnT>=33&&pr3DomAt(now))){/* 8 Dec: with the Mixer open, moving these on is a layer list rebuild each time: it now goes with the slow frames (about 15 a second) */pr3AnT=now;for(const[a,o] of PR3A){try{const tg=a.effect&&a.effect.target;if(tg&&tg.isConnected)a.currentTime=o.off+now;else PR3A.delete(a)}catch(e){PR3A.delete(a)}}PR3.anStep=(PR3.anStep||0)+1}
  pr3AnR=requestAnimationFrame(pr3AnStep)}
setInterval(()=>{try{pr3AnScan()}catch(e){}},400);document.addEventListener('animationstart',()=>{setTimeout(()=>{try{pr3AnScan()}catch(e){}},0)},true);
/* 8 Dec (native 0.910 trace + Chromium source): the largest single item left on the page thread with the Mixer open is the full rebuild of the
   browser's layer list (PaintArtifactCompositor::Update, about 4 ms a frame on the user's Mac; a frame without it costs about 0.3 ms). It is forced
   by any frame in which a clip, a filter or a transform value of the page changes, or a painted piece changes its outline: level bars (clip-path),
   meter heights, pan markers, the play button's pulse (filter), a seek of a held glow pattern, the arrangement's sub-pixel shift. Each of them
   had its own clock, so together they touched every frame.
   Now, while the Mixer window is open, all of them write on the same frames: the ones on which the Mixer draws (every 2nd, 4th or 8th frame,
   at least 30 ms apart: PR3.k from the wrapper above). The frames in between only draw canvases and move the playhead. Mixer closed: as before.
   - frame0: the 33 ms gate (clock text, play pulse, Map strip) and the level meters' gate follow pr3Dom() (two edits in pr3_edit.py);
   - s1Loop (devices panel pan marker and width field), lspFadTick (fader cap light, taskLSP8_block.js) and pr3AnStep wait for such a frame;
   - s1Mark (pan markers) called from the 80 ms timer of the track headers is kept until the next such frame;
   - the arrangement canvas keeps a held, empty transform animation: Chromium updates a transform written by style straight on the compositor
     only for an element with an active transform animation (DirectlyUpdateCcTransform); and frame0 writes translate3d(0px,0,0) instead of
     taking the transform away (adding or removing it is a rebuild too).
   UI.pr3Dom=false = everything as before (next start for the canvas part). */
let pr3MxF=-1,pr3MxV=false;
function pr3MixOn(){if(pr3MxF!==FRN){pr3MxF=FRN;let v=false;try{const w=document.getElementById('mixWin');v=!!(w&&!w.hidden&&MXV)}catch(e){}pr3MxV=v}return pr3MxV}
/* inside frame0 (after its frame count went up) */
function pr3Dom(){if(UI.pr3Dom===false||!pr3MixOn())return true;return FRN%(PR3.k||2)===0}
/* inside another animation-frame callback: ts is its time stamp, the same for every callback of one frame. frame0 may run before or after it. */
function pr3DomAt(ts){if(UI.pr3Dom===false||!pr3MixOn())return true;return((PR3.fT===ts&&ts!==undefined)?FRN:FRN+1)%(PR3.k||2)===0}
function pr3G30(g){if(UI.pr3Dom===false||!pr3MixOn())return g;return FRN%(PR3.k||2)===0}
/* 8 Dec (0.914 trace): a frame on which the Mixer and all page changes are drawn costs 17 to 20 ms on the Mac, the frames between 6 to
   7 ms. Drawing that only touches canvases (device pictures, the Map bar) needs no layer list rebuild, so with the Mixer open it now runs
   on the frames between: the heavy frame gets lighter, the light ones carry more. UI.pr3Bal=false = as before. */
function pr3Cv(){if(UI.pr3Bal===false||UI.pr3Dom===false||!pr3MixOn())return true;return FRN%(PR3.k||2)!==0}
try{if(typeof lfMvTick==='function'&&typeof LFMV!=='undefined'){const _m=lfMvTick;lfMvTick=function(now){try{if(UI.pr3Bal!==false&&UI.pr3Dom!==false&&pr3MixOn()&&LFMV.t&&!(LFMV.force>0))LFMV.sk=pr3DomAt(now)?0:1}catch(e){}return _m.apply(this,arguments)};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}}}catch(e){}
const PR3Q=new Map();
{const _f=frame0;frame0=function(now){PR3.fT=now;PR3.inF=1;try{return _f.apply(this,arguments)}finally{PR3.inF=0;if(PR3Q.size&&pr3Slow()){const L=[...PR3Q];PR3Q.clear();PR3.inS=1;try{for(const[h,v] of L){try{s1Mark(h,v[0],v[1])}catch(e){}}}finally{PR3.inS=0}}}};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}
{const _m=s1Mark;s1Mark=function(host,el,p){if(UI.pr3Dom===false||PR3.inS||!pr3MixOn()||(PR3.inF&&pr3Slow()))return _m.apply(this,arguments);PR3Q.set(host,[el,p]);PR3.mq=(PR3.mq||0)+1};try{Object.defineProperty(s1Mark,'name',{value:'s1Mark'})}catch(e){}}
{const _s=s1Loop;s1Loop=function(now){if(!pr3SlowAt(now)){requestAnimationFrame(s1Loop);return}PR3.inS=1;try{return _s.apply(this,arguments)}finally{PR3.inS=0}};try{Object.defineProperty(s1Loop,'name',{value:'s1Loop'})}catch(e){}}
try{if(UI.pr3Dom!==false){const a=document.getElementById('arr');if(a&&a.animate&&!a._pr3h){const h=a.animate([{transform:'none'},{transform:'none'}],{duration:1e9,iterations:Infinity,composite:'add'});h.pause();a._pr3h=h}}}catch(e){}
/* 9. Mixer cables (8 Dec, Ilja: "make the mixer cables lighter but still work in mostly the same way"). The moving parts of the cables
   (the small direction dots, the white flow dots that follow the level, the sidechain pulse on each hit, the modulation dashes) were SVG
   paths whose dash offset and opacity were written from script on every drawing frame. Any such write makes the browser redraw the whole
   cable picture (about 4 million pixels with the gradients) and rebuild its layer list. Now the cable picture (bodies, gradients, labels)
   stays still and is drawn once; the moving parts are drawn on one small canvas over the cable band, from points sampled along each cable
   once. Same dots, same speeds, same colours; they sit above the labels instead of under them. UI.pr3Cab=false = the old way. */
const PR3C={cv:null,g:null,an:null,key:'',n:0,ms:0};
function pr3CabOn(){return UI.pr3Cab!==false}
/* the cable paths use M, L, H, V, Q and C only: they are flattened here (asking the browser for points along a path costs 0.05 ms a
   point, half a second for a full Mixer). Anything else falls back to the browser. */
function pr3CabFlat(d){const tk=d.match(/[MLHVQCZmlhvqcz]|-?\d*\.?\d+(?:e-?\d+)?/g);if(!tk)return null;const o=[];let i=0,c='',x=0,y=0,x0=0,y0=0;const num=()=>+tk[i++];
  while(i<tk.length){if(/[a-zA-Z]/.test(tk[i]))c=tk[i++];if(c==='M'){x=num();y=num();x0=x;y0=y;o.push(x,y);c='L'}else if(c==='L'){x=num();y=num();o.push(x,y)}else if(c==='H'){x=num();o.push(x,y)}else if(c==='V'){y=num();o.push(x,y)}
    else if(c==='Q'){const ax=num(),ay=num(),bx=num(),by=num();for(let k=1;k<=8;k++){const t=k/8,u=1-t;o.push(u*u*x+2*u*t*ax+t*t*bx,u*u*y+2*u*t*ay+t*t*by)}x=bx;y=by}
    else if(c==='C'){const ax=num(),ay=num(),bx=num(),by=num(),ex=num(),ey=num(),n=Math.max(12,Math.min(96,Math.ceil((Math.abs(ex-x)+Math.abs(ey-y)+Math.abs(ay-y)+Math.abs(by-ey))/6)));for(let k=1;k<=n;k++){const t=k/n,u=1-t;o.push(u*u*u*x+3*u*u*t*ax+3*u*t*t*bx+t*t*t*ex,u*u*u*y+3*u*u*t*ay+3*u*t*t*by+t*t*t*ey)}x=ex;y=ey}
    else if(c==='Z'||c==='z'){x=x0;y=y0;o.push(x,y)}else return null;if(o.length&&isNaN(o[o.length-1]))return null}
  return o.length>=4?o:null}
function pr3CabGeo(a,sv){/* points along the cable every 3 px, once per build */
  const el=a.el,st=3;let len=0,n=2,P=null;const F=pr3CabFlat(el.getAttribute('d')||'');
  if(F){const m=F.length/2,cum=new Float32Array(m);for(let i=1;i<m;i++)cum[i]=cum[i-1]+Math.hypot(F[i*2]-F[i*2-2],F[i*2+1]-F[i*2-1]);len=cum[m-1];n=Math.max(2,Math.ceil(len/st)+1);P=new Float32Array(n*2);let j=1;
    for(let i=0;i<n;i++){const s=Math.min(len,i*st);while(j<m-1&&cum[j]<s)j++;const d=cum[j]-cum[j-1],t=d>0?(s-cum[j-1])/d:0;P[i*2]=F[j*2-2]+(F[j*2]-F[j*2-2])*t;P[i*2+1]=F[j*2-1]+(F[j*2+1]-F[j*2-1])*t}}
  else{try{len=el.getTotalLength()}catch(e){}n=Math.max(2,Math.ceil(len/st)+1);P=new Float32Array(n*2);for(let i=0;i<n;i++){const q=el.getPointAtLength(Math.min(len,i*st));P[i*2]=q.x;P[i*2+1]=q.y}}
  const gr=sv.querySelector('#cgr'+el.getAttribute('data-i'));let x1=0,x2=1,c1='#fff',c2='#fff';if(gr){x1=+gr.getAttribute('x1');x2=+gr.getAttribute('x2');const ss=gr.querySelectorAll('stop');if(ss.length){c1=ss[0].getAttribute('stop-color');c2=ss[ss.length-1].getAttribute('stop-color')}}
  return{P,n,len,st,x1,x2,c1,c2,w:parseFloat(el.getAttribute('stroke-width'))||1.5,gs:null}}
function pr3CabSeg(g,G,s0,s1){/* a piece of the cable from length s0 to s1 */
  if(s1<=0||s0>=G.len)return;if(s0<0)s0=0;if(s1>G.len)s1=G.len;const P=G.P,st=G.st,pt=s=>{const f=s/st,i=Math.min(G.n-2,f|0),t=f-i;return[P[i*2]+(P[i*2+2]-P[i*2])*t,P[i*2+1]+(P[i*2+3]-P[i*2+1])*t]};
  const A=pt(s0);g.moveTo(A[0],A[1]);for(let i=Math.floor(s0/st)+1;i*st<s1&&i<G.n;i++)g.lineTo(P[i*2],P[i*2+1]);const B=pt(s1);g.lineTo(B[0],B[1])}
function pr3CabDash(g,G,on,per,off,lo,hi){/* SVG dashes: a dash starts at k*per - off */
  let s=-(((off%per)+per)%per);for(;s<G.len;s+=per)if(s+on>lo&&s<hi)pr3CabSeg(g,G,s,s+on)}
function pr3CabDraw(){const w=document.getElementById('mixWin'),sv=w&&!w.hidden&&w.querySelector('.mxs>svg.cabs');let cv=PR3C.cv;
  if(!pr3CabOn()||!sv||!CS2.an||!CS2.an.length||sv.classList.contains('cstill')||!CAB.G){if(cv&&cv.isConnected)cv.remove();if(sv)sv.classList.remove('pr3cv');PR3C.key='';return}
  const t0=performance.now(),ms=sv.parentElement,G0=CAB.G,SW=+sv.getAttribute('width')||0,SH=+sv.getAttribute('height')||0,yB=Math.max(0,Math.floor((G0.sy2!=null?G0.sy2:G0.sy)-16)),H=Math.max(4,SH-yB);
  let sc=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1);if(SW*sc>8000)sc=8000/SW;const key=SW+'|'+H+'|'+yB+'|'+sc.toFixed(3);
  if(!cv){cv=PR3C.cv=document.createElement('canvas');cv.className='pr3Cab';cv.setAttribute('aria-hidden','true');cv.style.cssText='position:absolute;left:0;pointer-events:none;z-index:6';PR3C.g=cv.getContext('2d')}
  if(cv.parentElement!==ms||cv.previousElementSibling!==sv)sv.after(cv);
  if(PR3C.key!==key){PR3C.key=key;cv.width=Math.max(1,Math.round(SW*sc));cv.height=Math.max(1,Math.round(H*sc));cv.style.width=SW+'px';cv.style.height=H+'px';cv.style.top=yB+'px'}
  if(!sv.classList.contains('pr3cv'))sv.classList.add('pr3cv');
  const g=PR3C.g,S=ltMxOn()?ltMxSc(ms):null,sl=S?S.sl:ms.scrollLeft,cw=S?S.cw:ms.clientWidth,lo=sl-30,hi=sl+cw+30,hov=sv.classList.contains('hov');
  g.setTransform(1,0,0,1,0,0);g.clearRect(Math.max(0,Math.floor((lo-4)*sc)),0,Math.ceil((cw+68)*sc),cv.height);
  if(PR3C.cl!=null&&(PR3C.cl!==sl||PR3C.cc!==cw))g.clearRect(0,0,cv.width,cv.height);PR3C.cl=sl;PR3C.cc=cw;
  g.setTransform(sc,0,0,sc,0,-yB*sc);g.lineCap='round';g.lineJoin='round';
  const dOff=12.5*((t0%2400)/2400);
  for(const a of CS2.an){if(a.x1<lo||a.x0>hi||!a.el)continue;const G=a._g||(a._g=pr3CabGeo(a,sv));if(G.len<2)continue;
    /* direction dots: 1.5 on, 11 off, in the cable's own gradient */
    if(!G.gs){const q=g.createLinearGradient(G.x1,0,G.x2,0);try{q.addColorStop(0,G.c1);q.addColorStop(.45,G.c1);q.addColorStop(1,G.c2);G.gs=q}catch(e){G.gs=G.c1}}
    g.globalAlpha=hov?.1:.55;g.strokeStyle=G.gs;g.lineWidth=1;g.beginPath();{const P=G.P,st=G.st;let s=dOff-12.5;for(;s<G.len;s+=12.5){if(s+1.5<=0)continue;const f=Math.max(0,s)/st,i=Math.min(G.n-2,f|0),x=P[i*2];if(x<lo||x>hi)continue;pr3CabSeg(g,G,s,s+1.5)}}g.stroke();
    /* the live part, as cs2Tick decided it (a._o = dash offset or null, a._p = opacity) */
    if(a._o==null)continue;const k=a.k;g.globalAlpha=hov?.12:Math.max(0,Math.min(1,a._p));g.strokeStyle=k==='mod'?'#eaf7ff':'#fff';g.lineWidth=G.w;g.beginPath();
    if(k==='sc'){const u=G.len/100;pr3CabSeg(g,G,-a._o*u,(-a._o+26)*u)}
    else if(k==='mod')pr3CabDash(g,G,4,10,a._o,-1e9,1e9);
    else{const P=G.P,st=G.st;let s=-(((a._o%12)+12)%12);for(;s<G.len;s+=12){if(s+1.2<=0)continue;const f=Math.max(0,s)/st,i=Math.min(G.n-2,f|0),x=P[i*2];if(x<lo||x>hi)continue;pr3CabSeg(g,G,s,s+1.2)}}
    g.stroke()}
  g.globalAlpha=1;PR3C.n++;PR3C.ms+=performance.now()-t0}
try{if(typeof cs2Set==='function'){const _s=cs2Set;cs2Set=function(a,off,op){if(!pr3CabOn())return _s(a,off,op);a._o=off;a._p=op;if(a.s!=='h'){a.s='h';if(a.el)a.el.style.opacity='0'}}}}catch(e){}
try{if(typeof cs2Tick==='function'){const _t=cs2Tick;cs2Tick=function(){const r=_t.apply(this,arguments);try{pr3CabDraw()}catch(e){if(!PR3C.err){PR3C.err=1;console.error('AudioLab cables (canvas)',e)}}return r}}}catch(e){}
try{if(typeof cabDraw==='function'){const _c=cabDraw;cabDraw=function(){const r=_c.apply(this,arguments);try{pr3CabDraw()}catch(e){}return r}}}catch(e){}/* cables rebuilt, hidden or switched off: the canvas follows at once */
try{if(typeof ltCdTick==='function'){const _l=ltCdTick;ltCdTick=function(){if(pr3CabOn()){const sv=document.querySelector('#mixWin .mxs>svg.cabs');if(sv&&sv.classList.contains('pr3cv'))return}return _l.apply(this,arguments)}}}catch(e){}
/* 11. Mixer level bars and peak marks without a layer list rebuild (8 Dec). A level bar was cut to its level with clip-path, a peak mark
   was moved with `bottom`: both make the browser rebuild its layer list (and the mark a layout). Now the bar keeps its full size and is
   cut by a mask whose edge sits at the level (on top of the design's own mask, e.g. LED segments), and the mark is a full-height box that
   paints its line at the peak. Both are paint-only changes. Every fader design keeps its look. UI.pr3Mk=false = the old way (reload). */
const PR3B={kF:-1,k:'',n:0,m:new Map()};
function pr3BarKey(){if(PR3B.kF!==FRN){PR3B.kF=FRN;const w=document.getElementById('mixWin');PR3B.k=w?w.className:''}return PR3B.k}
function pr3BarSync(u,key){const B={img:'none',size:'',pos:'',rep:'',scol:'#fff',sh:1.5};PR3B.m.set(key,B);PR3B.n++;if(PR3B.m.size>40)PR3B.m.clear(),PR3B.m.set(key,B);const st=u.style,sv=st.cssText;for(const k of['mask-image','mask-size','mask-position','mask-repeat','mask-composite'])st.removeProperty(k);
  const cs=getComputedStyle(u);B.img=cs.maskImage||'none';B.size=cs.maskSize;B.pos=cs.maskPosition;B.rep=cs.maskRepeat;st.cssText=sv;
  const t=document.createElement('s');u.parentElement.appendChild(t);const c2=getComputedStyle(t);B.scol=c2.backgroundColor||'#fff';B.sh=parseFloat(c2.height)||1.5;t.remove();return B}
function pr3Bar(u,c){if(UI.pr3Mk===false){if(u._mk!=null){u._mk=null;for(const k of['mask-image','mask-size','mask-position','mask-repeat','mask-composite'])u.style.removeProperty(k)}u.style.clipPath='inset('+c+'% 0 0 0)';return}if(u._ms==null)u._ms=u.closest('.mx.master')?'|m':'|c';const key=pr3BarKey()+u._ms;
  if(u._mk!==key){const B=u._B=PR3B.m.get(key)||pr3BarSync(u,key);u._mk=key;const st=u.style;st.clipPath='none';
    if(B.img&&B.img!=='none'){st.maskSize='auto, '+B.size;st.maskPosition='0% 0%, '+B.pos;st.maskRepeat='no-repeat, '+B.rep;st.maskComposite='intersect'}else for(const k of['mask-size','mask-position','mask-repeat','mask-composite'])st.removeProperty(k);
    u._H=u.offsetHeight||0;if(u._s)u._s._b=null}
  const v=(100-c).toFixed(1);u.style.setProperty('mask-image','linear-gradient(to top,#000 '+v+'%,transparent '+v+'%)'+(u._B.img&&u._B.img!=='none'?', '+u._B.img:''),'important')}
function pr3Pk(s,b2,u){if(UI.pr3Mk===false){if(s._pk!=null){s._pk=null;s._d=null;for(const k of['top','height','background'])s.style.removeProperty(k)}s.style.display=b2?'block':'none';if(b2)s.style.bottom=b2;return}
  if(s._d!==!!b2){s._d=!!b2;s.style.display=b2?'block':'none'}if(!b2)return;if(s._pk!==u._mk){s._pk=u._mk;s.style.top='0';s.style.bottom='0';s.style.height='auto'}
  const B=u._B||{sh:1.5,scol:'#fff'},H=u._H||0,h=B.sh,sc=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1),y0=parseFloat(b2)/100*H,ya=Math.round(y0*sc),yb=Math.max(ya+1,Math.round((y0+h)*sc)),c=B.scol,a=(ya/sc).toFixed(3),b=(yb/sc).toFixed(3);
  s.style.background='linear-gradient(to top,transparent '+a+'px,'+c+' '+a+'px,'+c+' '+b+'px,transparent '+b+'px)'}
/* 12. Track header meters (and the devices panel's small meter) the same way: the bar stays full height and a mask stop shows the level,
   the peak mark is a full-height box whose gradient draws the line. UI.pr3Hm=false = the old height / bottom writes. */
function pr3Hb(b,hs){if(UI.pr3Hm===false){if(b._hm){b._hm=0;b.style.removeProperty('mask-image')}b.style.height=hs;return}
  if(!b._hm){b._hm=1;b.style.height='100%'}b.style.maskImage='linear-gradient(to top,#000 '+hs+',transparent '+hs+')'}
function pr3HPk(u,ps,b){const ov=b._pv>=-.1;if(u._ov!==ov){u._ov=ov;u.classList.toggle('ov',ov)}
  if(UI.pr3Hm===false){if(u._hm){u._hm=0;for(const k of['top','height','background'])u.style.removeProperty(k)}u.style.display=ps?'':'none';if(ps)u.style.bottom=ps;return}
  if(u._d!==!!ps){u._d=!!ps;u.style.display=ps?'':'none'}if(!ps)return;if(!u._hm){u._hm=1;u.style.top='0';u.style.bottom='0';u.style.height='auto'}
  let H=0;try{H=INM.hpx(u.parentElement)}catch(e){}if(!(H>0))H=u.parentElement.clientHeight||0;
  const sc=window.devicePixelRatio||1,y0=parseFloat(ps)/100*H,ya=Math.round(y0*sc),yb=Math.max(ya+1,Math.round((y0+1.5)*sc)),c=ov?'#ff3b3b':'#fff',a=(ya/sc).toFixed(3),e=(yb/sc).toFixed(3);
  u.style.background='linear-gradient(to top,transparent '+a+'px,'+c+' '+a+'px,'+c+' '+e+'px,transparent '+e+'px)'}
/* 13. Meters on every frame (8 Dec, Ilja: "the meters, I want it smoother"). Now that level bars and peak marks need no layer list
   rebuild (11, 12), they no longer have to wait for the Mixer's drawing frame: with the Mixer open the track header meters, the transport
   meter and the Mixer's fader bars move on every frame; the read-outs in text and everything else that does force a rebuild stay on the
   drawing frames. UI.pr3Fm=false = meters on the drawing frames only, as in 0.913 to 0.916. */
/* between the drawing frames at most every 14 ms: about 60 times a second on any screen, so a 240 Hz screen does not raster the meters 240 times */
function pr3Mt(){return pr3Dom()||(UI.pr3Fm!==false&&UI.pr3Hm!==false&&UI.pr3Mk!==false&&PR3.fT-LM30>=14)}
function pr3FastBars(){if(typeof MXV==='undefined'||!MXV||!ctx)return;const n2=performance.now(),hold=mtrHold(),dn=x=>x>1e-6?dbN(20*Math.log10(x)):0;
  for(const cv of MXV){if(cv.dataset.v||!cv.isConnected)continue;const id=cv.dataset.id,isM=id==='master',st=cv._st,mv=st&&st._w9v==='meter';let fm=cv._fm;
    if(isM||mv){fm=cv._fm2;if(mv&&!isM)continue}else if(typeof CVIS!=='undefined'&&CVIS.get(cv)===false)continue;if(!fm||fm.length!==2)continue;
    const N=isM?null:NODES.get(id),aL=isM?anL:N&&N.aL,aR=isM?anR:N&&N.aR;if(!aL)continue;
    const lv=[dn(peakOf(aL)),dn(peakOf(aR))];for(let k=0;k<2;k++){const ub=fm[k],v=lv[k],cc=((1-v)*100).toFixed(1);if(ub._c!==cc){ub._c=cc;pr3Bar(ub,cc)}
      const sp=ub._s;if(!sp)continue;if(v>=ub._pv||n2-ub._pt>hold){ub._pv=v;ub._pt=n2}const bp=ub._pv>.01?(ub._pv*100).toFixed(1)+'%':'';if(sp._b!==bp){sp._b=bp;pr3Pk(sp,bp,ub)}}}}
{const _f=frame0;frame0=function(now){const f0=FRN,r=_f.apply(this,arguments);try{if(FRN!==f0&&pr3MixOn()){if(pr3Dom())PR3.fbT=now;else if(UI.pr3Fm!==false&&UI.pr3Mk!==false&&(play.on||LIVE.size>0)&&now-(PR3.fbT||0)>=14){PR3.fbT=now;pr3FastBars()}}}catch(e){}return r};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}
/* 14. Slow frames (8 Dec). What still forces a layer list rebuild (pan markers, peak and loudness read-outs in text, the master's
   correlation and loudness bars) now runs on every second drawing frame of the Mixer only: with the meters moving on their own (13) the
   rebuilds drop from every second frame to every fourth. UI.pr3Sl=false = on every drawing frame. */
function pr3Slow(){if(UI.pr3Sl===false||UI.pr3Dom===false||!pr3MixOn())return pr3Dom();return FRN%((PR3.k||2)*2)===0}
function pr3SlowAt(ts){if(UI.pr3Sl===false||UI.pr3Dom===false||!pr3MixOn())return pr3DomAt(ts);return((PR3.fT===ts&&ts!==undefined)?FRN:FRN+1)%((PR3.k||2)*2)===0}
try{if(typeof lmPaint==='function'){const _l=lmPaint;lmPaint=function(){if(UI.pr3Sl===false||!pr3MixOn()||(PR3.inF&&pr3Slow())||PR3.inL)return _l.apply(this,arguments);PR3.lmQ=_l};try{Object.defineProperty(lmPaint,'name',{value:'lmPaint'})}catch(e){}}}catch(e){}
{const _f=frame0;frame0=function(now){const r=_f.apply(this,arguments);if(PR3.lmQ&&pr3Slow()){const f=PR3.lmQ;PR3.lmQ=null;PR3.inL=1;try{f()}catch(e){}PR3.inL=0}return r};try{Object.defineProperty(frame0,'name',{value:'frame0'})}catch(e){}}
try{if(UI.pr3Fl2===false)document.documentElement.classList.add('lspOldFl')}catch(e){}
/* 10. Dynamic frame cap (8 Dec, Ilja: "the frame cap should be dynamic: if the computer is struggling it goes lower, if it can, higher").
   Screen updates = Automatic (UI.fpsCap -1, the default now): the app draws on every n-th refresh of the screen, so frames come evenly.
   Every second it looks at how many frames came late (over 30 % longer than the step): more than 20 % late = one step slower (240 -> 120 -> 80 -> 60, never below 60: Ilja's 0.919 reports
   showed it stuck at 30 fps when going lower, where uncapped frames come faster); under 6 % late for a while = one step faster again.
   A step up that fails at once makes the next try wait longer (4 s up to 8 s). The Map bar's own loop follows the same cap. "As fast as the screen" (0) and the fixed 120 / 60 stay as they were. */
const PR3D={n:1,last:0,gt:-1,gv:true,w0:0,cnt:0,late:0,okT:0,upT:0,back:4000,steps:0,fps:0};
function pr3DynOn(){return UI.fpsCap===-1}
function pr3DynGate(now){const D=PR3D;if(D.gt===now)return D.gv;D.gt=now;if(!pr3DynOn()){D.n=1;D.last=now;return D.gv=true}
  const hz=FPS.real||FPS.hz||60,vs=1000/hz,P=vs*D.n,iv=now-D.last;if(D.last&&iv<P-vs*.5)return D.gv=false;
  if(D.last&&iv<250){D.cnt++;if(iv>P*1.3+.5)D.late++/* late = more than 30 % over the step (one refresh of a 240 Hz screen on a 60 fps step is not) */}D.last=now;if(!D.w0){D.w0=now;D.okT=now}
  if(now-D.w0>=1000){const sh=D.cnt?D.late/D.cnt:0,nMax=Math.max(1,Math.floor(hz/60+.01));D.fps=Math.round(hz/D.n);
    if(D.n>nMax){D.n=nMax;D.steps++}if(D.cnt>=8&&sh>.2){if(D.n<nMax){D.n++;D.steps++;if(now-D.upT<3000)D.back=Math.min(8000,D.back*2)}D.okT=now}
    else if(sh>.06)D.okT=now;
    else if(D.n>1&&now-D.okT>=D.back){D.n--;D.steps++;D.upT=now;D.okT=now}
    else if(now-D.upT>20000&&D.back>4000)D.back=4000;
    D.w0=now;D.cnt=0;D.late=0}
  return D.gv=true}
try{if(!UI.pr3DynInit){UI.pr3DynInit=1;if(!(+UI.fpsCap>0))UI.fpsCap=-1;saveUI()}}catch(e){}
{const _f=frame0;frame0=function(now){if(typeof now==='number'&&!pr3DynGate(now)){try{fpsTrack(now)}catch(e){}return}return _f.apply(this,arguments)}}
try{if(typeof lfMvTick==='function'){const _m=lfMvTick;lfMvTick=function(now){if(typeof now==='number'&&pr3DynOn()&&!pr3DynGate(now)){requestAnimationFrame(lfMvTick);return}return _m.apply(this,arguments)};try{Object.defineProperty(lfMvTick,'name',{value:'lfMvTick'})}catch(e){}}}catch(e){}
try{const fs=document.getElementById('fpsSel');if(fs){if(!fs.querySelector('option[value="-1"]'))fs.insertAdjacentHTML('afterbegin','<option value="-1">Automatic (even frames, as fast as this computer manages)</option>');fs.value=String(+UI.fpsCap||0);
  fs.onchange=()=>{UI.fpsCap=+fs.value||0;saveUI();PR3D.n=1;PR3D.back=4000;toast(UI.fpsCap===-1?'Screen updates: automatic. The rate follows what this computer manages evenly.':UI.fpsCap?'Screen updates capped at '+UI.fpsCap+' fps.':'Screen updates follow your screen (up to 240 fps).')}}}catch(e){}
/* 15. Mute and Solo without rebuilding the headers, the Mixer and the devices panel (8 Dec, Ilja: "when you press solo or mute, on the Mixer
   or on the tracks, the whole UI freezes for a fraction of a second"). A click on M or S went through changed(true) plus renderMixer: every
   track header, the whole Mixer (twice, with its fit chain) and the devices panel were rebuilt, 140-200 ms on the Mac with 65 forced style
   recalculations. The sound path is the same (changed, then syncGraph at once); only the lit buttons, the one-solo hint and the solo dimming
   are updated in place. Several selected tracks, menus and commands keep the old path. UI.pr3Ms=false = old. */
function pr3MsPaint(){const T=new Map();for(const t of S.tracks)T.set(String(t.id),t);
  for(const r of document.querySelectorAll('#hdrin .hdr[data-id],#mixWin .mx[data-id]')){const t=T.get(r.dataset.id);if(!t)continue;for(const b of r.querySelectorAll('[data-a="mute"],[data-a="solo"]'))b.classList.toggle('on',!!t[b.dataset.a])}
  try{const ct=curT();if(ct)for(const b of document.querySelectorAll('#fxin [data-tda="mute"],#fxin [data-tda="solo"]'))b.classList.toggle('on',!!ct[b.dataset.tda])}catch(e){}
  let n=0;for(const t of S.tracks)if(t.solo)n++;document.body.classList.toggle('lfsolo1',n===1);
  try{lfSoloSync()}catch(e){}dirty=true}
window.addEventListener('click',e=>{if(UI.pr3Ms===false||e.button)return;const tg=e.target;if(!tg||!tg.closest)return;
  const b=tg.closest('[data-a="mute"],[data-a="solo"],[data-tda="mute"],[data-tda="solo"]');if(!b)return;let t=null,k='';
  if(b.dataset.tda){const fx=document.getElementById('fxin');if(!fx||!fx.contains(b))return;t=curT();k=b.dataset.tda}
  else{const r=b.closest('#hdrin .hdr[data-id],#mixWin .mx[data-id]');if(!r||r.dataset.id==='master')return;if(TSEL.size>1&&TSEL.has(r.dataset.id))return;t=S.tracks.find(x=>String(x.id)===r.dataset.id);k=b.dataset.a}
  if(!t||(k!=='mute'&&k!=='solo'))return;e.stopImmediatePropagation();e.preventDefault();
  pushUndo();t[k]=!t[k];changed(false);try{syncGraph()}catch(err){console.error('AudioLab mute/solo',err)}pr3MsPaint()},true);
/* 16. The overview, fully zoomed out (8 Dec, Ilja: "when you snap into the overview all the way zoomed out while playing, that's still
   really slow"). While playing it repainted the whole song about 9 times a second and, on every other frame, copied the full canvas back
   (2800x1526 px on a 2x screen) only to move the playhead, so the browser uploaded a new full-size picture each frame. Now, once the
   overview has settled, the playhead is its own thin line (a held transform, no layer rebuild) and the canvas is repainted only when what
   it shows changes (view, selection, an edit, mute/solo, the loudness lane, loop, size), at least once a second while playing.
   Same look. UI.pr3Ov=false = old. */
const PR3O={sig:'',t:0,box:null,ph:null,an:null,on:false,lx:NaN,bs:''};
function pr3OvOn(){return UI.pr3Ov!==false&&OVW.on&&!OVW.a&&OVW.e>=1}
function pr3OvSig(){let lp='',mg=0,sc='';try{const L=loopShow();if(L)lp=L.a+','+L.b+','+L.on}catch(e){}try{mg=masterGain()}catch(e){}
  try{sc=SELCS.size<40?[...SELCS].join(','):String(SELCS.size)}catch(e){}
  return[OVW.x,OVW.y,OVW.z,OVW.bot,arr.width,arr.height,ZOOM,selT,selC,sc,UVX.ver,typeof MPQ==='object'?MPQ.gen:0,MAP.d?MAP.d.N:0,MAP.busy?1:0,S.tracks.length,UI.tracksRight?1:0,HDRW,TY,RUL,SECH,BY,lp,mg,TH&&TH.bg,S.sections?S.sections.length:0,S.pauto?1:0].join('|')}
function pr3OvHide(){PR3O.on=false;PR3O.sig='';if(PR3O.box&&PR3O.box.style.display!=='none')PR3O.box.style.display='none'}
function pr3OvPh(){const L=document.getElementById('ovwL');if(!L)return;let B=PR3O.box;
  if(!B||!B.isConnected){B=PR3O.box=document.createElement('div');B.id='pr3OvB';B.style.cssText='position:absolute;left:0;top:0;width:0;height:0;overflow:hidden;pointer-events:none;z-index:1';
    const p=PR3O.ph=document.createElement('i');p.style.cssText='position:absolute;left:0;top:0;bottom:0;width:11px;margin-left:-5px;will-change:transform;background:linear-gradient(#3ecf8e,#3ecf8e) 5px 0/1.5px 100% no-repeat';
    const hd=document.createElement('b');hd.style.cssText='position:absolute;left:0;top:0;width:11px;height:7px;background:#3ecf8e;clip-path:polygon(0 0,100% 0,52.27% 100%)';p.appendChild(hd);B.appendChild(p);L.insertBefore(B,L.firstChild);
    try{PR3O.an=p.animate([{transform:'none'},{transform:'none'}],{duration:1e9,iterations:Infinity,composite:'add'});PR3O.an.pause()}catch(e){}PR3O.bs='';PR3O.lx=NaN}
  const w=OVW.w||arr.clientWidth,h=OVW.h||arr.clientHeight,cw=HDRW+(OVW.HW-HDRW)*OVW.e,x0=UI.tracksRight?0:cw,x1=UI.tracksRight?w-cw:w,dx=arr.offsetLeft-L.offsetLeft,dy=arr.offsetTop-L.offsetTop;
  const bs=(dx+x0)+','+(dy+TY)+','+(x1-x0)+','+(h-TY);if(bs!==PR3O.bs){PR3O.bs=bs;const st=B.style;st.left=(dx+x0)+'px';st.top=(dy+TY)+'px';st.width=Math.max(0,x1-x0)+'px';st.height=Math.max(0,h-TY)+'px'}
  if(B.style.display==='none')B.style.display='';
  const px=OVW.xo+curDisp()*OVW.pe-x0,v=Math.round(px*DPX)/DPX;if(v!==PR3O.lx){PR3O.lx=v;PR3O.ph.style.transform='translate3d('+v+'px,0,0)'}}
{const _p=ovwPH;ovwPH=function(){if(PR3O.on&&pr3OvOn())return;return _p.apply(this,arguments)}}
{const _f=ovwFrame;ovwFrame=function(ph){if(!pr3OvOn()){if(PR3O.on||PR3O.box)pr3OvHide();return _f.apply(this,arguments)}
  PR3O.on=true;const now=performance.now();
  if(ARRC&&ARRWH===arr.width+'x'+arr.height&&PR3O.sig&&pr3OvSig()===PR3O.sig&&(ph||play.on&&now-PR3O.t<1000)){try{pr3OvPh()}catch(e){}return}
  PR3O.t=now;OVW.full=0;OVW.late=false;const r=_f.call(this,false);try{PR3O.sig=pr3OvSig();pr3OvPh()}catch(e){PR3O.sig=''}return r}}
/* 17. The glass behind the Mixer (8 Dec, with the solid strips of pr3Css): when a floating glass layer holds only the Mixer window and its
   tab, the strips hide almost all of it, so the arrangement behind it (playhead, follow scroll) and the device displays under it are sent
   to the glass at most 8 times a second instead of every frame; only the thin gaps between strips show it. UI.pr3Mo=false = old. */
function pr3MoOnly(L){if(UI.pr3Mo===false||!L||!L.ids||!L.ids.size)return false;const w=document.getElementById('mixWin');if(!w||w.hidden)return false;const h=w.querySelector(':scope>.fwh');
  for(const id of L.ids)if(id!==w._glf&&!(h&&id===h._glf))return false;return true}
{const _gf=glfFeed;glfFeed=function(L,full){try{if(!full&&L&&pr3MoOnly(L)){const now=performance.now();if(now-(L._pr3F||0)<125){L.dT=now;return}L._pr3F=now;L.dT=now-1000}}catch(e){}return _gf.apply(this,arguments)}}
/* 18. No glass behind the Mixer (8 Dec, Ilja's pick): with solid strips the glass showed only in the thin gaps, yet the engine still blurred
   the arrangement behind the whole window (15-40 ms of page work a second in the 0.922 trace, plus the blur on the graphics card). The Mixer
   window and its tab are no longer floating glass: they get the solid window look. UI.pr3Mg=false = old. */
function pr3NoGl(){return UI.pr3Mg!==false&&UI.pr3Mo!==false}
{const _gc=glfCands;glfCands=function(n){const L=_gc.apply(this,arguments);const w=document.getElementById('mixWin');const on=pr3NoGl();if(w&&w.classList.contains('pr3ng')!==on)w.classList.toggle('pr3ng',on);
  if(!on||!w)return L;return L.filter(x=>x[0]!==w&&!(x[0].parentElement===w&&x[0].classList.contains('fwh')))}}
/* 19. A cheap frost for the Mixer (8 Dec, Ilja: "a much more CPU-friendly effect, still some of the refraction and the blur, a special glass
   for the Mixer"). Instead of the live glass engine (section 18 took the Mixer off it): one tiny canvas behind the strips (1/8 of the window's
   size, scaled up by the graphics card, which blurs it for free) holds a copy of the song view under the window, drawn a little magnified
   towards the middle (the lens), darkened, with a light top edge and a darker bottom (the sheen). It is redrawn at most 5 times a second
   while the Mixer is open; drawing a 150x60 px picture costs well under a millisecond. Only the gaps between the solid strips show it.
   UI.pr3Fr=false = the plain solid window. */
const PR3F={cv:null,g:null,t:0,tm:0,on:false};
function pr3FrOn(){return pr3NoGl()&&UI.pr3Fr!==false}
function pr3FrDraw(){const w=document.getElementById('mixWin');if(!w||w.hidden||!pr3FrOn()){if(PR3F.cv&&PR3F.cv.isConnected)PR3F.cv.remove();if(w)w.classList.remove('pr3fr');return}
  let c=PR3F.cv;if(!c||c.parentElement!==w){c=PR3F.cv||document.createElement('canvas');c.className='pr3Fr';c.setAttribute('aria-hidden','true');PR3F.cv=c;PR3F.g=null;w.prepend(c)}
  if(!w.classList.contains('pr3fr'))w.classList.add('pr3fr');
  const R=w.getBoundingClientRect();if(R.width<20||R.height<20)return;const W=Math.max(8,Math.round(R.width/3/ZOOM)),H=Math.max(8,Math.round(R.height/3/ZOOM));
  if(c.width!==W||c.height!==H){c.width=W;c.height=H;PR3F.g=null}const g=PR3F.g||(PR3F.g=c.getContext('2d',{alpha:false}));
  g.setTransform(1,0,0,1,0,0);g.filter='none';g.globalAlpha=1;g.fillStyle='rgb(14,16,20)';g.fillRect(0,0,W,H);
  try{const A=arr.getBoundingClientRect();if(A.width>4&&arr.width>4){const sx=W/R.width,sy=H/R.height,m=1.06,cx=W/2,cy=H/2,kx=arr.width/A.width,ky=arr.height/A.height;
    /* the part of the song view under the window, magnified m times about the window's middle */
    const x0=Math.max(A.left,R.left),y0=Math.max(A.top,R.top),x1=Math.min(A.right,R.right),y1=Math.min(A.bottom,R.bottom);
    if(x1>x0&&y1>y0){g.filter='blur(.7px)';g.globalAlpha=.8;const dx=cx+((x0-R.left)*sx-cx)*m,dy=cy+((y0-R.top)*sy-cy)*m;
      g.drawImage(arr,(x0-A.left)*kx,(y0-A.top)*ky,(x1-x0)*kx,(y1-y0)*ky,dx,dy,(x1-x0)*sx*m,(y1-y0)*sy*m);g.filter='none';g.globalAlpha=1}}}catch(e){}
  /* sheen: light along the top, a soft dark fall towards the bottom, faint light on the side rims */
  let gr=g.createLinearGradient(0,0,0,H);gr.addColorStop(0,'rgba(255,255,255,.16)');gr.addColorStop(.06,'rgba(255,255,255,.05)');gr.addColorStop(.5,'rgba(255,255,255,0)');gr.addColorStop(1,'rgba(0,0,0,.22)');g.fillStyle=gr;g.fillRect(0,0,W,H);
  gr=g.createLinearGradient(0,0,W,0);gr.addColorStop(0,'rgba(255,255,255,.07)');gr.addColorStop(.03,'rgba(255,255,255,0)');gr.addColorStop(.97,'rgba(255,255,255,0)');gr.addColorStop(1,'rgba(255,255,255,.07)');g.fillStyle=gr;g.fillRect(0,0,W,H)}
/* 9 Dec (Ilja: the blur was too strong and coarse, and it lagged while the window moved): the canvas is now 1/3 of the window (finer), blurred
   only ~2 px on screen, and redrawn on every frame while the window moves or resizes (the picture behind follows at once), about 30 times a
   second while the song plays (content behind the glass may be a little slower), once a second when stopped. */
let pr3FrK='',pr3FrRaf=0;
function pr3FrLoop(now){pr3FrRaf=requestAnimationFrame(pr3FrLoop);try{const w=document.getElementById('mixWin');if(!w||w.hidden||document.hidden){if(PR3F.cv&&PR3F.cv.isConnected&&(!w||!pr3FrOn()))pr3FrDraw();return}
  const st=w.style,k=st.left+'|'+st.top+'|'+st.width+'|'+st.height+'|'+st.transform,moved=k!==pr3FrK;pr3FrK=k;
  const gap=moved?0:play.on?32:(dirty?200:1000);if(now-PR3F.t<gap)return;PR3F.t=now;pr3FrDraw()}catch(e){}}
if(!pr3FrRaf)pr3FrRaf=requestAnimationFrame(pr3FrLoop);
window.PR3_HOOKS={st:PR3,css:pr3Css,anim:PR3A,dom:pr3Dom,domAt:pr3DomAt,cab:PR3C,cabDraw:pr3CabDraw,dyn:PR3D,gate:pr3DynGate};
/* ===== end task PR3 ===== */
