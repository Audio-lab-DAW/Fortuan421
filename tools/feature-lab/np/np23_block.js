/* v0.000 (task NP 23, lane V): live MPE (FT-F14b) in 421Thalamus. With MPE input on and 421Thalamus playing, every finger of an
   MPE controller (channels 2 to 16) bends and presses its own note again: the note goes to the engine's new 'mpe' message
   (alengine 0.77) with its channel, and the engine plays it on one of the track's live lanes (the scene's "npmpe"), so the bend
   and the pressure move that note only. Without the engine, with an older engine, with MPE off or on a VST3 instrument nothing
   changes (the web path, or the plain live note as before). */
const NPMP={caps:null,busy:null,cur:-1,lanes:6,sent:0,byCh:new Map()};
function npMpApi(){const A=nbApi();return A&&typeof A.mpe==='function'?A:null}
function npMpCaps(){const A=npMpApi();if(!A||!NBE.on||!NBE.ready){NPMP.caps=null;return false}
  if(NPMP.caps===null&&!NPMP.busy)NPMP.busy=Promise.resolve().then(()=>A.cmd('caps')).then(r=>{NPMP.caps=!!(r&&r.ok&&r.mpe)}).catch(()=>{NPMP.caps=false}).finally(()=>{NPMP.busy=null;if(NPMP.caps&&ftmpOn())npMpResend()});
  return NPMP.caps===true}
function npMpResend(){try{if(typeof nbSend==='function'&&NBE.on&&NBE.ready)nbSend()}catch(e){}}
function npMpTrackOk(t){return!!(t&&t.inst&&t.inst.preset!=='vst3'&&nbLiveOk(t))}
function npMpOn(){return ftmpOn()&&npMpCaps()}
/* the scene: live lanes on every built-in instrument track while MPE input is on (the engine skips the ones that listen) */
function npMpScene(sc){if(!sc||!sc.nodes||!npMpOn())return;const byId=new Map(S.tracks.map(t=>[String(t.id),t]));
  for(const n of sc.nodes){const t=byId.get(n.id);if(n.inst&&n.inst.preset!=='vst3'&&t&&t.inst)n.npmpe=NPMP.lanes}}
{const _ns=nbScene;nbScene=function(lite){const r=_ns.apply(this,arguments);try{npMpScene(r&&r.scene)}catch(e){console.error('Fortuan 4:2:1 live MPE (421Thalamus)',e)}return r}}
/* MPE switched on or off: the engine gets the lanes (or loses them) with the next scene */
{const _s=ftmpSet;ftmpSet=function(on,auto){const was=ftmpOn(),r=_s.apply(this,arguments);if(was!==ftmpOn()){npMpCaps();npMpResend()}return r}}
/* a member channel's message (note on, bend, pressure): its channel is known while the controller's message is handled
   (other lanes wrap the voice handle later, so the channel is kept here, not on the handle) */
{const G=CTL.profs.find(x=>x.id==='generic');if(G){const _m=G.msg;G.msg=function(d,a){const c=a&&a[0]<0xF0?a[0]&0xf0:0,ch=a?a[0]&15:0;
  if(ch>0&&ftmpOn()&&((c===0x90&&a[2]>0)||c===0xE0||c===0xD0||c===0xA0)){const pv=NPMP.cur;NPMP.cur=ch;try{return _m.apply(this,arguments)}finally{NPMP.cur=pv}}return _m.apply(this,arguments)}}}
{const _vo=voiceOn;voiceOn=function(t,p,v){if(NPMP.cur<1||!npMpOn()||!npMpTrackOk(t))return _vo.apply(this,arguments);
  const A=npMpApi(),n=String(t.id),c=NPMP.cur,pp=Math.max(0,Math.min(127,Math.round(p)));A.mpe({n,t:'on',c,p:pp,v:Math.max(.01,Math.min(1,v||.85))});NPMP.sent++;
  let S0=NPMP.byCh.get(c);if(!S0)NPMP.byCh.set(c,S0=new Set());S0.add(n);
  let done=false;return{off(){if(done)return;done=true;try{const s=NPMP.byCh.get(c);if(s)s.delete(n);A.mpe({n,t:'off',c,p:pp})}catch(e){}},nb:true}}}
/* the finger's bend (semitones) and pressure (0..1; the engine squares it, as ftmpPress), to the tracks its channel plays */
function npMpSend(k,v){const A=npMpApi(),s=NPMP.cur>0&&NPMP.byCh.get(NPMP.cur);if(!A||!s)return;for(const n of s)A.mpe({n,t:k,c:NPMP.cur,v:+v||0})}
{const _p=ftmpPitch;ftmpPitch=function(L,st){const r=_p.apply(this,arguments);try{npMpSend('bend',Math.max(-48,Math.min(48,st)))}catch(e){}return r}}
{const _q=ftmpPress;ftmpPress=function(L,q){const r=_q.apply(this,arguments);try{npMpSend('press',Math.max(0,Math.min(1,q)))}catch(e){}return r}}
/* end of task NP 23 */
