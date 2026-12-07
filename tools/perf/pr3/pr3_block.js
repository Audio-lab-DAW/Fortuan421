/* ===== task PR3 (Ilja, 7 Dec 2026: speed round 2 from the native 0.903 report and trace; same look, no sound change) ===== */
const PR3={fontSet:0,fontSkip:0,eqSkip:0};
/* 1. Every meter bar in the mixer faders ('.fm u') was its own graphics layer (will-change:transform, left from when the level was a scaleY;
   the level is a clip-path now). With the LED ladder look each of those layers also carries a mask and a filter, so the Mac trace shows
   ~70 render passes a frame with the Mixer open and layer building going from ~1 to ~4 ms a frame. Painted with their strip instead
   (same pixels; headless with moving levels 13.6 -> 17.9 fps, layer building -40 %). UI.pr3Fm=false brings the layers back (after a reload). */
function pr3Css(){let st=document.getElementById('pr3Css');if(UI.pr3Fm===false){if(st)st.remove();return}
  if(!st){st=document.createElement('style');st.id='pr3Css';document.head.appendChild(st)}st.textContent='html body .mxf .fm u{will-change:auto!important}'}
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
/* 3. The EQ display's info label (live fix lfEqInfo) read the label's layout and computed style every frame (a forced layout, ~16 ms a
   second in the trace) also when there is nothing to show; then the answer is not used. Now the empty case only writes. UI.pr3Eq=false = old. */
{const _q=lfEqInfo;lfEqInfo=function(f,txt,col){if(txt!==''||UI.pr3Eq===false)return _q.apply(this,arguments);PR3.eqSkip++;
  for(const e of document.querySelectorAll('.dev[data-id="'+f.id+'"] .lfinfo')){if(e.dataset.t!==txt){e.dataset.t=txt;e.textContent=txt;e.title=txt}if(e.style.getPropertyValue('--bc')!==col)e.style.setProperty('--bc',col)}return false}}
window.PR3_HOOKS={st:PR3,css:pr3Css};
/* ===== end task PR3 ===== */
