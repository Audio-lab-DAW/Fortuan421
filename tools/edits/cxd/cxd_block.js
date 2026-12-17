/* ===== task CXD (Ilja, 17 Dec 2026, 04:00 Brussels: "for Cortex, I'm not able to have the input go through audio ... only the MIDI works").
   Cause on his Mac mini: the USB microphone runs at 48 kHz and the Bluetooth speaker at 44.1 kHz; 421Thalamus up to 1.56 refused to
   monitor an input at another rate ('monitor' answered "the input runs at 48000 Hz and the output at 44100 Hz"), the Input tab kept
   saying "Starting to listen…" and only a toast said why. alengine 1.57 (task CXR) converts the rate. This block makes the Microphone
   box say what is wrong without the console, from what the page already has: the engine's refusal (NBMO.err), its status every 2 s
   (NBE.st: inputOn, inPeak, monitor.live/inRate/rs) and Cortex's report. Lines: engine refused (rate: "update the app" or set both
   rates the same), no audio input open, input level 0 (silence: channel, device or macOS access), not routed yet, and while it works
   the input level and "converted 48 → 44.1 kHz". Refreshed after each engine status read (nbVbRefresh, every 2 s), no own timer.
   Off switch: UI.cxdX=true. ===== */
const CXD={z:0,ok:0,last:''};
function cxdOff(){try{return!!UI.cxdX}catch(e){return false}}
function cxdKhz(v){v=+v||0;return(Math.round(v/100)/10)+' kHz'}
/* why the engine is not hearing a listening Cortex track: [class, text] or null */
function cxdWhy(t){if(cxdOff()||!t||!window.audiolabDesktop)return null;const id=String(t.id);if(!CXM.on.has(id)||!cxmCan())return null;
  const err=String(NBMO.err||'');
  if(err&&!NBMO.ids.has(id)){const m=/input runs at ([\d.]+) Hz and the output at ([\d.]+) Hz/.exec(err);
    if(m)return['bad','421Thalamus refused the input: it runs at '+cxdKhz(m[1])+', the output at '+cxdKhz(m[2])+'. This engine cannot convert that yet: update the app (421Thalamus 1.57 does), or set the microphone and the output to the same rate in Audio MIDI Setup'];
    return['bad','421Thalamus could not open the input: '+err]}
  const s=NBE.st;if(!cxmHeard(t)||!s)return null;
  if(s.inputOn===false)return['bad','421Thalamus has no audio input open: pick the input again above, or restart 421Thalamus (View menu)'];
  const mo=s.monitor||{};if(mo.live===false)return['warn','421Thalamus has the input but this track is not hearing it yet (reloading the song?)'];
  if(CXD.z>=2)return['bad','Input level 0: 421Thalamus gets only silence. Check the Channel (a microphone on input 2 is Right), the input device, and System Settings > Privacy & Security > Microphone for Fortuan'];
  return null}
/* the working line: level and rate */
function cxdOk(t){const s=NBE.st,mo=s&&s.monitor||{};let pk=+(s&&s.inPeak)||0,db=pk>1e-6?Math.round(20*Math.log10(pk)):-99;
  let ld=-100;try{const D=CRX_HOOKS.report&&CRX_HOOKS.report();if(D&&D.ld!=null)ld=+D.ld}catch(e){}
  const rt=+mo.inRate||0,orr=+(s&&s.rate)||0,conv=rt&&orr&&Math.abs(rt-orr)>0.5?' · converted '+cxdKhz(rt)+' → '+cxdKhz(orr):'';
  return['ok',(ld>-99?'Listening: Cortex hears you':'Listening: sing or play into it')+' · input '+(db>-99?db+' dB':'silent')+conv]}
{const _s=cxmState;cxmState=function(t){try{if(!cxdOff()&&t&&!(CXM.test&&CXM.test.id===String(t.id))&&CXM.perm!=='denied'){const w=cxdWhy(t);if(w)return w;
    if(window.audiolabDesktop&&CXM.on.has(String(t.id))&&cxmCan()&&cxmHeard(t)&&NBE.st)return cxdOk(t)}}catch(e){}return _s.apply(this,arguments)}}
/* after each engine status read: count silent reads while listening, refresh the visible lines (no own timer) */
{const _r=nbVbRefresh;nbVbRefresh=function(){const r=_r.apply(this,arguments);try{if(cxdOff()||!CXM.on.size)return r;const s=NBE.st;
    if(s&&s.inputOn&&NBMO.ids.size){if((+s.inPeak||0)<1e-6)CXD.z++;else CXD.z=0}else CXD.z=0;
    for(const id of CXM.on)if(document.querySelector('.cxm[data-cxmt="'+id+'"]'))cxmLine(id)}catch(e){}return r}}
/* a refused 'monitor' is tried again when the user presses Listen again (the same list was not resent before) */
{const _l=cxmListen;cxmListen=function(t){try{if(NBMO.err){NBMO.sig='';NBMO.err=''}CXD.z=0}catch(e){}return _l.apply(this,arguments)}}
window.CXD_HOOKS={why:cxdWhy,ok:cxdOk,S:CXD};   /* tests (tools/ui-tests/taskCXD.py) */
/* ===== end task CXD ===== */
