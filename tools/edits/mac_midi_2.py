# task MAC round 2 (vNEXT): MIDI start failure on macOS heals itself with one restart; every recognised control surface turns on by itself
import sys
p=sys.argv[1];s=open(p,encoding='utf-8').read()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:60]
    s=s.replace(a,b)
rep("""    if(MACM.tries<3){const w=""","""    if(macmHeal(e))return ctlPagePaint();
    if(MACM.tries<3){const w=""")
rep("""/* the reason on the page, where it said "MIDI is not on yet." */""","""/* vNEXT (task MAC 2, the user: "any MIDI device just works when you plug it in, for everybody that installs this app"): on a Mac the
   failed start cannot clear while the app runs, so the desktop app restarts itself once (the shell's al:midi-relaunch, which asks to save
   first when a song has unsaved changes; --al-midi-retry stops a loop). Early in a session (first 2 minutes, nothing playing) it does so
   by itself; later a kept card offers "Restart to connect MIDI". An older shell without the call keeps the v0.931 card. */
function macmHeal(e){const D=window.audiolabDesktop;if(!D||!D.midiRelaunch||!/Mac/i.test(navigator.platform||navigator.userAgent||'')||!e||e.name!=='InvalidStateError')return false;
  if(MACM.rl)return true;MACM.rl=1;
  Promise.resolve(D.midiRetried?D.midiRetried():false).then(again=>{
    if(again){MACM.said=true;const t='MIDI could not start ('+CTL.err+'), also after a restart. Your MIDI devices are not connected. Unplug them, plug them in again and restart Fortuan 4:2:1; if it keeps happening, restart the Mac.';try{if(!notify({id:'macMidi',text:t,kind:'warn',keep:true}))toast(t)}catch(x){toast(t)}return}
    const busy=typeof play!=='undefined'&&play&&play.on,early=performance.now()<120000,go=()=>{try{D.midiRelaunch()}catch(x){}};
    if(early&&!busy){try{notify({id:'macMidi',text:'Connecting MIDI: Fortuan 4:2:1 restarts once…',kind:'info',keep:true})}catch(x){}setTimeout(go,1500);return}
    MACM.said=true;const t='MIDI could not start, so your MIDI devices are not connected. A restart of Fortuan 4:2:1 fixes it.';
    try{if(!notify({id:'macMidi',text:t,kind:'warn',keep:true,action:{label:'Restart to connect MIDI',run:go}}))toast(t)}catch(x){toast(t)}},()=>{MACM.rl=0});
  return true}
/* the reason on the page, where it said "MIDI is not on yet." */""")
rep("""/* 2. Push 1 on by itself */""","""/* 2. Push 1 on by itself; vNEXT: every recognised control surface (Mackie Control, HUI, Launchpad, APC) too, unless turned off before.
   Never a virtual port (IAC Driver, Network Session, loopMIDI, a bus "to Cubase"): those loop back to the app and keep the HF1 hint. */
const macmVirtual=d=>/^apple\\b/i.test(d.man||'')||/\\bIAC\\b|Cubase|Network Session|loopMIDI|\\bBus\\s*\\d/i.test(d.name||'');""")
rep("""{const _h=ctlSurfHint;ctlSurfHint=function(d){if(!d||!d.cand||d.cand.id!=='push1'||(UI.ctlNoAuto&&UI.ctlNoAuto[d.name])||ctlOff(d))return _h.apply(this,arguments);
  setTimeout(()=>{if(!d.cand||ctlSurfOn(d)||CTL.devs.get(d.id)!==d)return;MACM.n.auto++;try{p1fUse(d)}catch(e){console.error('Fortuan 4:2:1 Push',e)}},300)}}""","""{const _h=ctlSurfHint;ctlSurfHint=function(d){if(!d||!d.cand||(UI.ctlNoAuto&&UI.ctlNoAuto[d.name])||ctlOff(d)||macmVirtual(d))return _h.apply(this,arguments);
  setTimeout(()=>{if(!d.cand||ctlSurfOn(d)||CTL.devs.get(d.id)!==d)return;MACM.n.auto++;
    try{if(d.cand.id==='push1')p1fUse(d);else{const nm=d.cand.name;ctlSurfSet(d.name,true);toast(d.name+' is on as a control surface ('+nm+'). Turn it off in Settings, MIDI controllers.',{ctl:d.name})}}catch(e){console.error('Fortuan 4:2:1 controller',e)}},300)}}""")
import re
v=re.search(r"const VERSION='0\.(\d+)'",s);nv='0.%03d'%(int(v.group(1))+1);s=s.replace(v.group(0),"const VERSION='"+nv+"'",1);print('version',nv)
open(p,'w',encoding='utf-8').write(s);print('ok')
