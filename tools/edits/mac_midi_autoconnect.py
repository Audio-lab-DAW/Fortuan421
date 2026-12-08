import sys
p=sys.argv[1]
s=open(p,encoding='utf-8').read()
anchor="/* v0.255 (task FT-F1): linked clips."
assert s.count(anchor)==1
block=r"""/* v0.931 (task MACM, 8 Dec 2026): plug in a MIDI device and go.
   1. MIDI that fails to start is no longer silent. On a Mac, when Chromium's CoreMIDI start fails ("Platform dependent initialization
      failed", seen on the user's Mac mini with an Ableton Push plugged in), the failure sticks for the life of the app (Chromium keeps its
      MIDI manager on macOS, crbug 718140), so "Find MIDI devices" and plugging in did nothing. Now the reason shows on the MIDI controllers
      page and in a kept card that says to quit and open the app again; a few quiet retries (3 s, 10 s, 30 s) cover a failure that clears.
   2. An Ableton Push 1 that is plugged in turns itself on as a control surface (its Live Port; the User Port stays Generic MIDI), unless the
      user turned that Push off in Controllers before (UI.ctlNoAuto). Other surfaces keep the hint (task HF1). Devices that are plugged in
      later were already found by onstatechange once MIDI runs. */
const MACM={tries:0,tm:0,said:false,n:{fail:0,auto:0},start:()=>ctlStart(),page:h=>ctlPage(h)};window.MACM=MACM;
{const _st=ctlStart;ctlStart=function(){if(CTL.acc||CTL.started||!navigator.requestMIDIAccess)return _st.apply(this,arguments);
  CTL.started=true;clearTimeout(MACM.tm);MACM.tm=0;
  const go=(A,sx)=>{CTL.acc=A;CTL.sysex=sx;CTL.err=null;MACM.tries=0;if(!UI.ctlSeen){UI.ctlSeen=1;saveUI()}ctlG();ctlScan(true);A.onstatechange=()=>ctlScan(false);
    if(MACM.said){MACM.said=false;try{notify({id:'macMidi',text:'MIDI is on: your MIDI devices connect when you plug them in.',kind:'done'})}catch(e){}}ctlPagePaint()};
  const fail=e=>{CTL.started=false;MACM.n.fail++;CTL.err=(e&&e.name?e.name+': ':'')+((e&&e.message)||String(e||'unknown')).replace(/\.$/,'');console.warn('Fortuan 4:2:1 MIDI did not start',CTL.err);
    if(MACM.tries<3){const w=[3000,10000,30000][MACM.tries++];MACM.tm=setTimeout(()=>{MACM.tm=0;if(!CTL.acc&&!UI.ctlStop)ctlStart()},w)}
    else if(!MACM.said){MACM.said=true;const txt=window.audiolabDesktop?'MIDI could not start ('+CTL.err+'). Your MIDI devices are not connected. Save, then quit and open Fortuan 4:2:1 again to connect them.':'MIDI could not start ('+CTL.err+'). Reload the page to try again.';
      try{if(!notify({id:'macMidi',text:txt,kind:'warn',keep:true}))toast(txt)}catch(x){toast(txt)}}
    ctlPagePaint()};
  navigator.requestMIDIAccess({sysex:true}).then(A=>go(A,true),()=>navigator.requestMIDIAccess().then(A=>go(A,false))).catch(fail)}}
/* the reason on the page, where it said "MIDI is not on yet." */
{const _pp=ctlPagePaint;ctlPagePaint=function(){const r=_pp.apply(this,arguments);try{const b=CTL.host;if(b&&CTL.err&&!CTL.acc){
  const msg='MIDI could not start: '+CTL.err+'.'+(window.audiolabDesktop?' Quit and open Fortuan 4:2:1 again to connect your devices.':' Reload the page to try again.');
  let first=true;for(const el of b.querySelectorAll('.cnone,.cmnone'))if(/MIDI is not on yet/.test(el.textContent)){el.textContent=first?msg:'MIDI did not start (see Devices).';el.title=msg;first=false}}}catch(e){}return r}}
/* a "Find MIDI devices" click tries again at once (also after the quiet retries ran out) */
document.addEventListener('click',e=>{const x=e.target&&e.target.closest&&e.target.closest('[data-ck="start"],[data-k2="start"],[data-k="find"]');if(x&&!CTL.acc){MACM.tries=0;clearTimeout(MACM.tm);MACM.tm=0}},true);
/* 2. Push 1 on by itself */
{const _ss=ctlSurfSet;ctlSurfSet=function(name,on){try{const N=Object.assign({},UI.ctlNoAuto||{});if(on)delete N[name];else N[name]=1;UI.ctlNoAuto=N}catch(e){}return _ss.apply(this,arguments)}}
{const _h=ctlSurfHint;ctlSurfHint=function(d){if(!d||!d.cand||d.cand.id!=='push1'||(UI.ctlNoAuto&&UI.ctlNoAuto[d.name])||ctlOff(d))return _h.apply(this,arguments);
  setTimeout(()=>{if(!d.cand||ctlSurfOn(d)||CTL.devs.get(d.id)!==d)return;MACM.n.auto++;try{p1fUse(d)}catch(e){console.error('Fortuan 4:2:1 Push',e)}},300)}}
"""
s=s.replace(anchor,block+anchor)
# settings export list keeps the new key with the other controller keys
k="'ctlSeen','midiMap','a2m']"
assert s.count(k)==1
s=s.replace(k,"'ctlSeen','midiMap','a2m','ctlNoAuto']")
k2="const VERSION='0.930'"
if k2 in s: s=s.replace(k2,"const VERSION='0.931'")
open(p,'w',encoding='utf-8').write(s)
print('ok')
