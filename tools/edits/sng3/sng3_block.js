/* ===== task SNG3 (16 Dec 2026): the Sing device inside 421Thalamus, for the lowest latency. docs/sing/sing-plan.md stage 3.
   With 421Thalamus on and an engine that answers 'caps' with sing (alengine 1.54), the track of a Sing that is Listening goes in the
   engine's input monitoring list (mode In, Settings' input channels): the engine's own Sing front (the same tracker and note finder
   in C++, native/instruments/sing_front.h) plays the track's instrument at the engine's buffer, with the Glide slide. The page's
   tracker keeps running for the display and for recording takes, but stops playing notes and bends itself while the engine hears
   the track. The project key goes to the engine as km (scale mask) and kr (root) for Stay in key. An older engine, a failed monitor
   list or 421Thalamus off: everything as in stage 2. The web engine is unchanged. */
const SG3={caps:null,busy:false,at:0,eng:null};
function sg3Caps(){if(!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready)){SG3.caps=null;SG3.eng=null;return false}
 let A=null;try{A=nbApi()}catch(e){}if(!A)return false;if(SG3.eng!==A){SG3.eng=A;SG3.caps=null}
 if(SG3.caps===null&&!SG3.busy&&performance.now()-SG3.at>3000){SG3.busy=true;SG3.at=performance.now();
  Promise.resolve().then(()=>A.cmd('caps')).then(r=>{SG3.caps=!!(r&&r.ok&&r.sing)}).catch(()=>{SG3.caps=false}).finally(()=>{SG3.busy=false;try{if(SG3.caps)nbMonSync(false)}catch(e){}})}
 return SG3.caps===true}
function sg3Want(t){try{return!!(t&&t.kind==='inst'&&SGD.f&&SGD.t===t&&SGD.f.on&&t.fx.includes(SGD.f)&&sg3Caps())}catch(e){return false}}
function sg3Heard(t){try{return!!(t&&typeof NBMO!=='undefined'&&NBMO.ids.has(String(t.id))&&sg3Want(t))}catch(e){return false}}
{const _m=nbMonMode;nbMonMode=function(t){const r=_m.apply(this,arguments);try{if(r==='off'&&sg3Want(t))return'in'}catch(e){}return r}}
{const _p=nbFxP;nbFxP=function(f){const p=_p.apply(this,arguments);if(!f||f.type!=='sing')return p;let k=null;if(p.key==='project'){try{k=FT_HOOKS.projectKey()}catch(e){}}
 const sc=k&&SCALES[k.scale];let km=0;if(sc)for(const pc of sc)km|=1<<pc;return Object.assign({},p,{km,kr:sc?(k.root|0):0})}}
/* while the engine hears the track the page only keeps its note for the display and the take */
{const _on=sgdNoteOn;sgdNoteOn=function(p,db,tb){if(!sg3Heard(SGD.t))return _on.apply(this,arguments);const f=SGD.f;if(!f)return;
 SGD.cur={p,q:Math.max(0,Math.min(127,p+12*(f.p.oct|0))),v:sgdVel(f,db),h:null,b:tb}}}
{const _b=sgdBend;sgdBend=function(st,force){if(sg3Heard(SGD.t))return;return _b.apply(this,arguments)}}
{const _s=sgdStart;sgdStart=async function(){const r=await _s.apply(this,arguments);setTimeout(()=>{try{nbMonSync(false)}catch(e){}},0);return r}}
{const _x=sgdStop;sgdStop=function(){const r=_x.apply(this,arguments);setTimeout(()=>{try{nbMonSync(false)}catch(e){}},0);return r}}
/* the read-out: the engine's own path (input + output buffers as the monitor list reports them, two periods of the sung note, the
   response's frames) */
{const _l=sgdLatText;sgdLatText=function(f,t){if(!sg3Heard(t))return _l.apply(this,arguments);let m=57;for(let i=SGD.trace.length-1;i>=0;i--)if(SGD.trace[i][1]>0){m=SGD.trace[i][1];break}
 const hz=440*Math.pow(2,(m-69)/12),ms=Math.round((+NBMO.ms||6)+2000/hz+2+((SGD.RESP[f.p.resp]||[2])[0])*4);return'Listening · 421Thalamus plays your voice · about '+ms+' ms voice to sound'}}
FT_HOOKS.singEngine={caps:sg3Caps,heard:sg3Heard};
/* ===== end task SNG3 ===== */
