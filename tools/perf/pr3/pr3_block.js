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
    (UI.pr3Pb===false?'':'.hb.pan.pan.pan:not(#_a):not(#_b) .pbm{color:#f5c84c;background-color:currentColor;transition:left .28s cubic-bezier(.25,.7,.35,1),color .3s}.hb.pan.pan.pan.pbok:not(#_a):not(#_b) .pbm{color:#3ecf8e}');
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
  if(UI.pr3Mx!==false){const k=ema*2>=30?2:ema*4>=30?4:8;/* draw frames are multiples of 2 (and of 4 for the pan field), so the other ticks stay in step */if(FRN%k){if(!(FRN%2)){PR3.mxSkip=(PR3.mxSkip||0)+1}return FRN%2?_d.apply(this,arguments):undefined}}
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
function pr3AnStep(now){pr3AnR=0;if(!PR3A.size||UI.pr3An===false)return;if(now-pr3AnT>=33){pr3AnT=now;for(const[a,o] of PR3A){try{const tg=a.effect&&a.effect.target;if(tg&&tg.isConnected)a.currentTime=o.off+now;else PR3A.delete(a)}catch(e){PR3A.delete(a)}}PR3.anStep=(PR3.anStep||0)+1}
  pr3AnR=requestAnimationFrame(pr3AnStep)}
setInterval(()=>{try{pr3AnScan()}catch(e){}},400);document.addEventListener('animationstart',()=>{setTimeout(()=>{try{pr3AnScan()}catch(e){}},0)},true);
window.PR3_HOOKS={st:PR3,css:pr3Css,anim:PR3A};
/* ===== end task PR3 ===== */
