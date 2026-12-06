/* v0.000 (task NP 28, lane V): a MIDI keyboard's keys reach 421Thalamus without waiting for this page. Since NP 27 the keys of
   a track 421Thalamus plays went through this page's main thread (Web MIDI, the controller layer, noteOn, the live message), so a
   busy page (drawing, a long task) made them late. A new shell (desktop/lt-midi.js, task NP 28; window.audiolabNpMidi) reads the
   keyboard in lane J's hidden listening window and sends the key straight to the engine ('al:native-live', the same message as
   here). This block names the tracks for it on its own port ({npMidiPort:true}: the armed instrument tracks 421Thalamus plays
   live notes for, without a MIDI effect or chord device, not locked, no MPE controller in use), with lane J's port list, the
   notes learned to controls and MIDI learn; the page still sees every key (piano display, recording, takes) but does not send
   one the shell already sent (only after the shell acknowledged the same setting). Pitch bend, controllers and the sustain pedal
   still go from here (ccLive). An older shell, 421Thalamus off, UI.ltFast===false or UI.npFast===false: nothing changes.
   Names npFm..., NPFM. */
const NPFM={port:null,v:0,ack:-1,sent:'',ins:null,allow:new Set(),blk:new Set(),learn:false,tracks:new Set(),n:0,skip:0};
function npFmOn(){try{return!!window.audiolabNpMidi&&ltFastOK()&&npLfOn()}catch(e){return false}}
function npFmTracks(){const r=[];if(!npFmOn())return r;try{if(typeof NPMP==='object'&&NPMP.cur>=1)return r}catch(e){}
 let L=[];try{L=liveTracks()}catch(e){}
 for(const t of L){try{if(t.kind!=='inst'||!t.inst||t.inst.lock||ltMfx(t)||!npLfTakes(t))continue}catch(e){continue}r.push(String(t.id))}return r}
function npFmBack(e){const d=e&&e.data;if(!d)return;if(d.ack!=null&&d.ack===NPFM.v)NPFM.ack=d.ack;if(Array.isArray(d.ins))NPFM.ins=new Set(d.ins.map(String));if(d.np)NPFM.n++}
function npFmEval(){const tr=npFmTracks();if(!tr.length&&!NPFM.port)return;
 if(!NPFM.port){try{const mc=new MessageChannel();mc.port1.onmessage=npFmBack;window.postMessage({npMidiPort:true},'*',[mc.port2]);NPFM.port=mc.port1}catch(e){return}}
 let ports=[],blk=[];if(tr.length){ports=ltFastPorts();blk=ltFastBlk()}
 const learn=!!(typeof ML!=='undefined'&&ML.on&&ML.sel),s=JSON.stringify([ports,blk,learn,tr]);if(s===NPFM.sent)return;
 NPFM.sent=s;NPFM.v++;NPFM.ack=-1;NPFM.allow=new Set(ports);NPFM.blk=new Set(blk);NPFM.learn=learn;NPFM.tracks=new Set(tr);
 try{NPFM.port.postMessage({cfg:{ports,blk,learn,tracks:tr,v:NPFM.v}})}catch(e){}}
const npFmSoon=()=>{if(!window.audiolabNpMidi)return;clearTimeout(npFmSoon.t);npFmSoon.t=setTimeout(()=>{try{npFmEval()}catch(e){}},120)};
/* the page does not send a key the shell already sent: from a port the shell reads and the page named, on a named track, not a
   learned note, the setting acknowledged; outside NB's live-notes wrapper, so nothing below it starts a voice either */
{const _v=voiceOn;voiceOn=function(t,p,v){try{const d=LTF.from;if(d&&t&&NPFM.v>0&&NPFM.ack===NPFM.v&&!NPFM.learn&&NPFM.ins&&NPFM.ins.has(d.name)&&NPFM.allow.has(d.name)&&!NPFM.blk.has(p+24)&&NPFM.tracks.has(String(t.id))&&nbLiveOk(t)){
  NPFM.skip++;return{off(){},nb:true,np:1}}}catch(e){}return _v.apply(this,arguments)}}
setInterval(()=>{try{if(window.audiolabNpMidi)npFmEval()}catch(e){}},1000);document.addEventListener('pointerup',npFmSoon,true);document.addEventListener('keyup',npFmSoon,true);
LT_HOOKS.npNotes=()=>({on:npFmOn(),tracks:[...NPFM.tracks],ports:[...NPFM.allow],acked:NPFM.v>0&&NPFM.ack===NPFM.v,sent:NPFM.n,skipped:NPFM.skip});
/* end of task NP 28 */
