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
    (UI.pr3Ck===false?'':'#tr .lcd.mdtk{will-change:transform}')+(UI.pr3Fl===false?'':'#mixWin .mxf .fm{will-change:transform}');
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
window.PR3_HOOKS={st:PR3,css:pr3Css};
/* ===== end task PR3 ===== */
