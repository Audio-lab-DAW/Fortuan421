/* ===== task SNG6 (19 Dec 2026): Sing's Drums mode. docs/sing/sing-plan.md stage 6.
   Mode Melody / Drums. In Drums, beatboxed sounds play the track's drum pads instead of pitched notes: Mouth Kit's hit finder (the
   'al-vxk' worklet: an energy rise, then 8 bands, centroid, roll-off, flatness, zero crossings, decay and cepstral shape) on the same
   microphone stream, sorted by Mouth Kit's nearest-neighbour vote (vxkClass) over the hits you taught Mouth Kit, or its built-in
   examples. Kick 36, rim 37, snare 38, clap 39, closed hat 42, tom 45, open hat 46 (General MIDI, what drum kits answer). Velocity
   from the hit's peak, through Loudness to velocity. Armed while recording: hits go into the take. The pitch tracker keeps running for
   the level. 421Thalamus is not asked to hear the voice in Drums (its front plays pitched notes; alengine 1.61 also stays silent in
   Drums), the page plays the hits through voiceOn (desktop: live notes into 421Thalamus). No timer or loop: drum notes end on the
   tracker's next frames. */
const SG6={node:null,mu:null,busy:false,on:[],hits:[],mon:null,
 ROWS:[['kick','Kick'],['snare','Snare'],['clap','Clap'],['rim','Rim'],['tom','Tom'],['chat','Hat'],['ohat','Open hat']]};
function sg6Drums(f){return!!(f&&f.p&&f.p.mode==='drums')}
function sg6Note(cls){const i=VXK_C.indexOf(cls);return i<0?36:VXK_N[i]}
async function sg6Open(){if(SG6.node||!SGD.src||!SGD.f)return;await vxkEnsure(ctx);if(SG6.node||!SGD.src||!sg6Drums(SGD.f))return;
 const nd=new AudioWorkletNode(ctx,'al-vxk',{numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[1],channelCount:1,channelCountMode:'explicit'}),mu=ctx.createGain();
 mu.gain.value=0;SGD.src.connect(nd);nd.connect(mu);mu.connect(ctx.destination);nd.port.onmessage=e=>{try{sg6Hit(e.data)}catch(err){console.warn('Sing drums',err)}};
 nd.port.postMessage({thr:SGD.f.p.gate!=null?SGD.f.p.gate:-48,D:20,teach:0});SG6.node=nd;SG6.mu=mu}
function sg6Close(){const nd=SG6.node;if(nd){try{nd.port.postMessage({die:1});SGD.src&&SGD.src.disconnect(nd)}catch(e){}try{nd.disconnect();SG6.mu&&SG6.mu.disconnect()}catch(e){}}SG6.node=SG6.mu=null;sg6Offs(1e9)}
function sg6Offs(now){for(let i=0;i<SG6.on.length;i++){const x=SG6.on[i];if(x.end<=now){try{x.h&&x.h.off()}catch(e){}SG6.on.splice(i--,1)}}}
/* keep the hit finder and 421Thalamus' monitoring in step with the mode */
function sg6Sync(){const want=!!(SGD.f&&sg6Drums(SGD.f));if(want&&!SG6.node&&!SG6.busy){SG6.busy=true;sg6Open().catch(e=>console.warn('Sing drums',e)).finally(()=>{SG6.busy=false})}else if(!want&&SG6.node)sg6Close();
 if(SG6.mon!==want){SG6.mon=want;setTimeout(()=>{try{nbMonSync(false)}catch(e){}},0)}}
function sg6Hit(d){const f=SGD.f,t=SGD.t;if(!f||!t||!sg6Drums(f)||!d||d.h==null||!d.f)return;
 const r=vxkClass(d.f,d.D||20,ctx.sampleRate),a=(f.p.vel!=null?f.p.vel:100)/100,v0=vxkVel(d.pk)*(r.conf<.15?.7:1),v=Math.max(.05,Math.min(1,.85*(1-a)+a*v0)),q=sg6Note(r.cls);
 let h=null;try{h=voiceOn(t,q,v)}catch(e){}const now=ctx.currentTime;SG6.on.push({h,end:now+.12});SG6.hits.push({t:now,cls:r.cls,v});if(SG6.hits.length>96)SG6.hits.splice(0,32);
 if(REC.on&&t.arm&&play.on&&!play.counting){const s=sgdBeat(d.t!=null?d.t:now);const id=t.id;if(!REC.notes.has(id))REC.notes.set(id,[]);REC.notes.get(id).push({p:q,s:Math.max(0,s),l:.125,v:+v.toFixed(3)})}}
/* in Drums the tracker's frames only feed the level and end the drum notes; no pitched notes */
{const _f=sgdFrame;sgdFrame=function(d){const f=SGD.f;sg6Sync();if(!f||!sg6Drums(f))return _f.apply(this,arguments);
 if(!f.on||!SGD.t||!SGD.t.fx.includes(f)||!S.tracks.includes(SGD.t)){sgdStop();return}
 if(SGD.cur)sgdAllOff(d.t);SGD.db=d.db;SGD.trace.push([d.t,0,0]);if(SGD.trace.length>800)SGD.trace.splice(0,200);sg6Offs(ctx.currentTime)}}
{const _s=sgdStart;sgdStart=async function(){const r=await _s.apply(this,arguments);try{sg6Sync()}catch(e){}return r}}
{const _x=sgdStop;sgdStop=function(){try{sg6Close()}catch(e){}const r=_x.apply(this,arguments);SG6.mon=null;return r}}
/* 421Thalamus does not hear the voice in Drums (an older engine would play it as pitched notes) */
{const _w=sg3Want;sg3Want=function(t){if(SGD.f&&sg6Drums(SGD.f))return false;return _w.apply(this,arguments)}}
/* the picture in Drums: a row per drum, each hit a dot sized by its velocity over the last 3 s, the level and gate on the left */
function sg6Draw(g,w,h,f){vbg(g,w,h);const t=sgdTrack(f),inst=t&&t.inst?((PRESETS[t.inst.preset]||{}).name||t.inst.name||t.inst.preset||'the instrument'):'nothing yet';
 txt(g,'PLAYS',10,14,'rgba(255,255,255,.4)',8);txt(g,inst,44,14,'#e9ecf3',10);txt(g,'Drums · beatbox',w/2,14,'rgba(181,131,255,.85)',9,'center');
 const now=ctx.currentTime,L0=22,top=24,bot=h-16,R=SG6.ROWS,rh=(bot-top)/R.length,X=tt=>L0+56+(tt-(now-3))/3*(w-L0-62);
 for(let i=0;i<R.length;i++){const y=top+rh*(i+.5);g.fillStyle='rgba(255,255,255,.05)';g.fillRect(L0+56,y,w-L0-62,1);txt(g,R[i][1],L0+2,y+3,'rgba(255,255,255,.45)',8.5)}
 for(const x of SG6.hits){if(x.t<now-3)continue;const i=R.findIndex(r=>r[0]===x.cls);if(i<0)continue;const y=top+rh*(i+.5),age=Math.max(0,now-x.t);g.globalAlpha=Math.max(.35,1-age/3);g.fillStyle=age<.15?'#fff':'#3ecf8e';g.beginPath();g.arc(X(x.t),y,2+4*x.v,0,2*Math.PI);g.fill()}
 g.globalAlpha=1;const last=SG6.hits[SG6.hits.length-1];if(last&&now-last.t<.6)txt(g,VXK_NM[last.cls]||last.cls,w-10,15,'#fff',12,'right');
 const gate=f.p.gate!=null?f.p.gate:-48,lv=Math.max(0,Math.min(1,(SGD.db+70)/66)),gy=bot-Math.max(0,Math.min(1,(gate+70)/66))*(bot-top);
 g.fillStyle='rgba(255,255,255,.06)';g.fillRect(8,top,6,bot-top);g.fillStyle=SGD.db>gate?'#3ecf8e':'rgba(255,255,255,.3)';g.fillRect(8,bot-lv*(bot-top),6,lv*(bot-top));g.fillStyle='#f5c84c';g.fillRect(5,gy,12,1.5);
 txt(g,'Listening · your hits play the pads (teach your own sounds in Mouth Kit)',L0,h-5,'rgba(255,255,255,.35)',8)}
{const _d=sgdDraw;sgdDraw=function(g,w,h,f){if(SGD.f===f&&sg6Drums(f)&&!UI.sg4Old)return sg6Draw(g,w,h,f);return _d.apply(this,arguments)}}
{const _t=sg4Tag;sg4Tag=function(f){if(sg6Drums(f))return'Drums · beatbox';return _t.apply(this,arguments)}}
/* the device: Mode at the top of the Sing column, a Beatbox drums preset */
try{if(!(FXSEL.sing||[]).some(s=>s[0]==='mode')){(FXSEL.sing=FXSEL.sing||[]).unshift(['mode','Mode',[['melody','Melody'],['drums','Drums']]]);
 const R=PHY.reg.sing;if(R){R.glob[1]=['mode'].concat(R.glob[1].filter(k=>k!=='mode'));R.tip.mode='Mode: Melody plays the notes you sing; Drums plays the track\'s drum pads from your beatbox (kick, snare, hats...).'}
 for(const k in FXPRE.sing){const v=FXPRE.sing[k][1];if(v.mode==null)v.mode='melody'}
 FXPRE.sing.beatbox=['Starting points|Beatbox drums',Object.assign({},FXPRE.sing.default[1],{mode:'drums',gate:-45,vel:100})];
 Object.assign(FXMETA.sing=FXMETA.sing||{},{beatbox:{t:'Beatbox into the microphone: put Sing on a drum kit track and your kicks, snares and hats play its pads.'}})}}catch(e){console.warn('task SNG6 device',e)}
FT_HOOKS.singDrums={state:SG6,hit:sg6Hit,sync:sg6Sync};
/* ===== end task SNG6 ===== */
