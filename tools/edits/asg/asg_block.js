/* ===== task ASG (Ilja, 14 Dec 2026: the assistant knows every way to sidechain, duck and glue, and builds several to A/B) =====
   Research: /mnt/project-files/research/sidechain-glue-assistant.md (18 sidechain and 15 glue techniques, sources there).
   - ASG_RX: the recipes as data (id, name, when it is the right one, what it needs). The model reads them through list_mix_recipes;
     teaching mode adds the "when" sentence as the Why.
   - A compare set (S.cmp, saved with the song): every variant's devices sit in the real chains, only the chosen variant's are on;
     a variant can also carry send levels. Switching flips on flags and sends of the touched tracks only (the Effects A/B lite path:
     changed(false) + syncGraph, no project rebuild), one undo step. Shared parts (a group, a return, a ghost trigger) are made once.
     Chips under the chat (A / B / C, Off, Keep) switch at once without asking the AI.
   - Tools: list_mix_recipes, sidechain, glue, compare, set_sidechain_source, add_return, set_send, group_tracks. get_song lists
     groups, returns, sends, sidechain links and compare sets.
   - Offline rules: "sidechain the bass to the kick (3 ways)", "duck the pads under the vocal", "duck the reverb under the lead",
     "glue the drums", "parallel compression on the drums", "switch to B", "keep B", "compare off", "remove the compare".
   Registered in task APX's skill registry (AIS), ahead of the mixing rules. Reuses AMX's last analysis (never renders on its own).
   CPU: nothing per frame, no timer, no canvas, no light; off devices are disconnected by the graph. Off: UI.asgX=false. */
const ASG={on:typeof UI!=='object'||!UI||UI.asgX!==false,last:null};
const ASG_HOOKS={};
const ASG_RX=[
 {id:'S1',k:'sc',n:'Keyed compressor',when:'A classic pump that follows the real kick, also when the kick pattern changes.',dev:'comp'},
 {id:'S2',k:'sc',n:'Ducker',when:'The same pump with hold, curve and look-ahead: cleaner and easier to shape than a compressor.',dev:'duck'},
 {id:'S3',k:'sc',n:'Volume Shaper',when:'Kick on every beat: the tightest, most even duck, no latency, it does not follow the kick level.',dev:'ftvs',regular:1},
 {id:'S4',k:'sc',n:'Tempo pump',when:'Pads and chords that should breathe as an effect, locked to the tempo.',dev:'shaper',nokey:1},
 {id:'S5',k:'sc',n:'Ghost trigger',when:'A pump in a rhythm no track plays (off-beats), or a steady pump while the kick drops out: a silent trigger track drives a Ducker.',dev:'duck',ghost:1},
 {id:'S6',k:'sc',n:'Multiband ducking',when:'Only the lows clash: the low band ducks hard under the kick, the top stays.',dev:'mband'},
 {id:'S7',k:'sc',n:'Dynamic EQ',when:'The most transparent: one narrow dip exactly where the trigger lives, only while it plays.',dev:'eq'},
 {id:'S8',k:'sc',n:'Spectral ducking',when:'Make room for the trigger without choosing frequencies (Trackspacer style).',dev:'duck'},
 {id:'S9',k:'sc',n:'Keyed Resonance Suppressor',when:'Finer than spectral ducking: only the partials where both sounds collide move, moment by moment.',dev:'reson'},
 {id:'S10',k:'sc',n:'Keyed Transient Shaper',when:'The shortest duck of all: only the first milliseconds of this sound duck under each hit, the body stays.',dev:'trans'},
 {id:'S11',k:'sc',n:'Softer attack (no key)',when:'Kick fit without ducking: soften the attack of the sound that fights.',dev:'trans',nokey:1},
 {id:'S12',k:'sc',n:'Keyed gate',when:'Rhythmic chop, or a part that should only sound with the trigger.',dev:'gate'},
 {id:'S13',k:'sc',n:'Envelope follower',when:'The trigger moves any knob (opens a filter, lowers a reverb): slow moves only.',dev:'mod',info:1},
 {id:'S14',k:'sc',n:'Reverb and delay ducking',when:'The space stays out of the way while the dry sound plays and blooms after it.',dev:'duck',ret:1},
 {id:'S15',k:'sc',n:'Mid/side ducking',when:'Only the centre ducks under the vocal or kick, the sides stay wide.',dev:'mband'},
 {id:'S16',k:'sc',n:'Elbow room',when:'Balance, not effect: the music moves 1 to 2 dB under the vocal or drums.',dev:'comp'},
 {id:'S17',k:'sc',n:'Detector shaping',when:'A bus compressor pumping from the bass, or a long kick tail over-triggering: the key is high-passed and taken before its effects.',dev:'comp'},
 {id:'S18',k:'sc',n:'Delayed trigger',when:'The duck lands late for a bouncy feel: a ghost trigger with Sample Delay.',dev:'duck',info:1},
 {id:'G1',k:'glue',n:'Gentle bus compression',when:'Parts that should move as one: 1 to 2 dB of slow, soft compression on the group (Glue Compressor).',dev:'glue'},
 {id:'G2',k:'glue',n:'Drum bus punch',when:'Drums that should hit together: the attack passes, the body tightens, 3 to 4 dB (Glue Compressor).',dev:'glue'},
 {id:'G3',k:'glue',n:'Parallel compression',when:'Density and sustain while the hits stay natural: a crushed copy under the dry sound.',dev:'comp'},
 {id:'G4',k:'glue',n:'One shared room',when:'A short room on a return fed lightly from every part, so low you only miss it when it is off.',dev:'hall',ret:1},
 {id:'G5',k:'glue',n:'Shared saturation',when:'One shared colour and density on the group; lows almost clean.',dev:'sat'},
 {id:'G6',k:'glue',n:'Soft clip',when:'Density on a drum bus: the tallest peaks rounded by 1 to 2 dB.',dev:'clip'},
 {id:'G7',k:'glue',n:'Common ducking',when:'Everything musical dips 1 to 3 dB with the kick, so the parts feel bonded to the beat.',dev:'duck'},
 {id:'G8',k:'glue',n:'Light OTT',when:'Even out a synth or music bus a little, band by band.',dev:'ott'},
 {id:'G9',k:'glue',n:'Softer transients',when:'Hits stop poking out of the group, and a compressor after it works more gently.',dev:'trans'},
 {id:'G10',k:'glue',n:'Smooth build-up',when:'Layered sounds pile up resonances: a soft Resonance Suppressor on the group.',dev:'reson'},
 {id:'G11',k:'glue',n:'One gentle bus EQ',when:'One or two broad moves of 1 to 2 dB on the group; more belongs on the source.',dev:'eq',info:1},
 {id:'G12',k:'glue',n:'Shared stereo picture',when:'Lows mono, mids tight, highs a little wider, for the whole group.',dev:'imager'},
 {id:'G13',k:'glue',n:'Shared echo',when:'One ducked echo return fed lightly from every part.',dev:'delay',ret:1},
 {id:'G14',k:'glue',n:'Top-down on the master',when:'Gentle compression and saturation on the master, switched on early so you mix into it.',dev:'glue',master:1},
 {id:'G15',k:'glue',n:'Room keyed to the snare',when:'The room pumps with the backbeat: its return is compressed by the snare.',dev:'hall',ret:1,key:1},
 {id:'G16',k:'glue',n:'Drum Bus',when:'One kit, one sound: a little drive, firmer hits and a tighter low end on the drum group (Drum Bus).',dev:'dbus'}];
const ASG_DEF={sc:['S2','S3','S7'],glue:['G1','G3','G5']};
const asgLow=s=>String(s||'').toLowerCase();
const asgBeat=()=>60000/Math.max(40,+S.bpm||120);
const asgClamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const ASG_AMT={subtle:.6,gentle:.6,light:.6,normal:1,medium:1,heavy:1.4,hard:1.4,big:1.4,strong:1.4};
function asgRole(t){return typeof apxRole==='function'?apxRole(t):'other'}
function asgTrack(x){if(!x)return null;if(typeof x==='object')return x;const s=asgLow(x).trim();return S.tracks.find(t=>t.id===x)||S.tracks.find(t=>asgLow(t.name)===s)||null}
/* a word in the request to tracks: name first, then role (kick, bass, vocal ...) */
const ASG_W=[[/\bkick|bass ?drum|\bbd\b/,'kick'],[/\bsnare|\bclap/,'snare'],[/\bhats?\b|hi.?hats?/,'hats'],[/\bdrums?|\bbeat\b|\bkit\b|\bpercussion/,'drums'],[/\b808|\bsub\b/,'sub'],[/\bbass(line)?\b/,'bass'],[/\bvocals?|\bvox|\bvoice/,'vocal'],[/\blead\b|\bmelody/,'lead'],[/\bpads?\b|\bstrings/,'pad'],[/\bchords?|\bstabs?/,'chords'],[/\bkeys|\bpiano/,'keys'],[/\bplucks?|\barps?\b/,'pluck'],[/\breverb|\bhall|\broom|\bspace/,'reverb'],[/\bdelays?|\becho/,'delay']];
function asgFind(word,not){const w=asgLow(word).trim();if(!w)return[];const nm=S.tracks.filter(t=>t!==not&&t.kind!=='group'&&asgLow(t.name).length>1&&(w.includes(asgLow(t.name))||asgLow(t.name).includes(w)));if(nm.length)return nm;
 for(const[r,role]of ASG_W)if(r.test(w)){if(role==='reverb'||role==='delay')return S.tracks.filter(t=>t.kind==='return'&&(t.fx||[]).some(f=>role==='reverb'?/hall|reverb|conv|room/.test(f.type):/delay|echo/.test(f.type)));
  const L=S.tracks.filter(t=>t!==not&&t.kind!=='group'&&t.kind!=='return'&&(asgRole(t)===role||role==='drums'&&['kick','snare','hats','perc','drums'].includes(asgRole(t))||role==='bass'&&asgRole(t)==='sub'));if(L.length)return L}
 return[]}
function asgTrigger(word){const L=asgFind(word||'kick');if(L.length)return L.find(t=>asgRole(t)==='kick')||L[0];if(!word||/kick/.test(word)){const d=S.tracks.find(t=>asgRole(t)==='drums');if(d)return d}return null}
function asgKickRegular(k){if(!k)return false;const on=new Set();for(const c of k.clips||[]){if(c.mute||!c.notes)continue;for(const n of c.notes)if(Math.abs(n.s-Math.round(n.s))<.02&&(asgRole(k)==='kick'||n.p<=37))on.add(Math.round(c.start+n.s))}
 if(on.size<4)return false;const b=[...on].sort((a,b)=>a-b);let gaps=0;for(let i=1;i<b.length;i++)if(b[i]-b[i-1]!==1)gaps++;return gaps<=b.length*.15}
/* ---------- building blocks ---------- */
function asgFx(V,t,type,pre,p,pos){if(!FXDEF[type])throw new Error('No '+type+' device.');const f=mkFx(type);if(pre&&FXPRE[type]&&FXPRE[type][pre]){Object.assign(f.p,JSON.parse(JSON.stringify(FXPRE[type][pre][1])));f.p.pre=pre}
 Object.assign(f.p,p||{});f.asg=V.set;t.fx=t.fx||[];if(pos==='first')t.fx.unshift(f);else t.fx.push(f);V.fx.push(f.id);V.on.push(t.id);return f}
function asgGlue(V,t,pre,p,old){if(FXDEF.glue)return asgFx(V,t,'glue',pre,p);return asgFx(V,t,'comp',null,old)}
function asgKey(V,f,trg,tap){if(!trg)throw new Error('This one needs a trigger track.');if(f.type!=='duck'&&!MXSCT[f.type])throw new Error(FXDEF[f.type].name+' has no sidechain input in this version');if(f.type==='duck'){const me=(abxFind(f.id)||{}).t;if(me&&abxReach(me,trg))throw new Error(me.name+' already plays into '+trg.name+', so this would make a loop.');f.p.src=trg.id;return}
 const c=mxScCan(f,trg.id);if(!c.ok)throw new Error(c.why);f.p.sc={src:trg.id,tap:tap&&MXTAP[tap]?tap:'fx'}}
function asgSilent(fn){const pu=pushUndo,to=typeof toast==='function'?toast:null;pushUndo=()=>{};if(to)toast=()=>{};try{return fn()}finally{pushUndo=pu;if(to)toast=to}}
function asgGroupOf(list){if(list.length===1&&list[0].kind==='group')return{g:list[0],made:false};const p=grpOf(list[0]);if(p&&grpMembers(p).length===list.length&&list.every(t=>grpOf(t)===p))return{g:p,made:false};
 asgSilent(()=>groupTracks(list));const g=grpOf(list[0]);if(!g)throw new Error('Could not group those tracks.');g.name=asgGlueName(list);return{g,made:true}}
function asgGlueName(list){const r=new Set(list.map(asgRole));return[...r].every(x=>['kick','snare','hats','perc','drums'].includes(x))?'Drum bus':list.length<=3?list.map(t=>t.name).join(' + ').slice(0,28):'Glue bus'}
function asgRet(sh,type,name,p){const r=asgSilent(()=>retNew(type));r.name=name;if(r.fx[0])Object.assign(r.fx[0].p,p||{});sh.tracks.push(r.id);return r}
function asgGhost(sh,len){const t=mkTrack('inst','kick','Ghost trigger');t.vol=0;const L=Math.max(4,Math.min(64,len||16)),notes=[];for(let b=0;b<L;b++)notes.push({p:36,s:b+.5,l:.1,v:.9});
 t.clips=[{id:rid(),start:0,len:L,notes,name:'Off-beats'}];S.tracks.push(t);sh.tracks.push(t.id);return t}
/* one recipe on its targets. Returns a short note, or throws when it cannot be built here */
function asgBuildOne(id,c,V,sh){const R=ASG_RX.find(x=>x.id===id),a=c.amt,beat=asgBeat(),trg=c.trg,T=c.tgt,kr=trg?asgRole(trg):'',voc=/vocal|lead/.test(kr);
 if(!R)throw new Error('Unknown recipe '+id);if(R.info)throw new Error(R.n+' is not built automatically yet: '+R.when);
 if(R.k==='sc'&&!R.nokey&&!R.ret&&!trg)throw new Error('Which track should trigger it? For example “to the kick”.');
 const each=fn=>{for(const t of T)fn(t)};
 switch(id){
  case'S1':each(t=>asgKey(V,asgFx(V,t,'comp',null,{threshold:-30,ratio:asgClamp(8*a,3,16),attack:1,release:Math.round(asgClamp(beat*.5,60,600)),knee:6,makeup:0,rms:0}),trg));return'pump about '+Math.round(8*a)+' dB';
  case'S2':each(t=>{const fast=/bass|sub/.test(asgRole(t))&&S.bpm>=135;const f=asgFx(V,t,'duck',fast?'bass':a>1.2?'pump':'kick',{});f.p.amt=asgClamp(Math.round((f.p.amt||75)*a),10,100);if(!fast)f.p.rl=Math.round(asgClamp(beat*.45,60,500));asgKey(V,f,trg)});return'back to full before the next beat';
  case'S3':if(!asgKickRegular(trg))throw new Error('the kick is not on every beat, so a drawn curve would duck where nothing plays');each(t=>asgFx(V,t,'ftvs',a<.8?'kgentle':'k4',{depth:asgClamp(Math.round(85*a),20,100)}));return'drawn curve, every beat';
  case'S4':each(t=>asgFx(V,t,'shaper',a>1.2?'scdeep':a<.8?'sc4s':'sc4',{depth:asgClamp(Math.round(100*a),20,100)}));return'locked to the tempo';
  case'S5':{let g=sh.ghost&&trkById(sh.ghost);if(!g){g=asgGhost(sh,c.len);sh.ghost=g.id}each(t=>{const f=asgFx(V,t,'duck','kick',{});f.p.amt=asgClamp(Math.round(75*a),10,100);asgKey(V,f,g)});return'driven by a silent off-beat track “Ghost trigger” (edit its notes to change the rhythm)'}
  case'S6':each(t=>asgKey(V,asgFx(V,t,'mband',null,{mode:'multi',x1:180,t1:-36,r1:asgClamp(8*a,2,20),a1:1,l1:Math.round(asgClamp(beat*.4,30,600)),t2:-30,r2:asgClamp(2*a,1,6),a2:5,l2:Math.round(asgClamp(beat*.4,30,600)),t3:0,r3:1}),trg));return'lows duck, top stays';
  case'S7':{const low=c.low||55,out=voc?[[400,1.2,-3*a],[2500,1.2,-3*a]]:[[low,1.2,-8*a]];each(t=>{const f=asgFx(V,t,'eq',null,{});out.forEach(([fr,q,dr],i)=>{const b=f.p.bands[2+i];Object.assign(b,{t:'peaking',f:Math.round(fr),q,g:0,on:true,dyn:1,dr:Math.round(dr*10)/10,th:-30})});asgKey(V,f,trg)});return voc?'dips near 400 Hz and 2.5 kHz':'dip at '+Math.round(low)+' Hz'+(c.low?' (the kick’s own low note)':'')}
  case'S8':each(t=>{const f=asgFx(V,t,'duck','mxspec',{});f.p.amt=asgClamp(Math.round((voc?50:85)*a),10,100);asgKey(V,f,trg)});return'spectral';
  case'S9':each(t=>asgKey(V,asgFx(V,t,'reson',null,{depth:asgClamp(Math.round(60*a),10,100),lo:kr==='kick'||kr==='sub'?40:voc?300:80,hi:kr==='kick'||kr==='sub'?400:voc?6000:12000,att:5,rel:Math.round(asgClamp(beat*.35,40,600)),mode:'hard'}),trg));return'only where both collide';
  case'S10':each(t=>asgKey(V,asgFx(V,t,'trans',null,{attack:asgClamp(Math.round(-70*a),-100,-10),sustain:0,focus:kr==='kick'?'low':'full',look:2}),trg));return'only the first milliseconds';
  case'S11':each(t=>asgFx(V,t,'trans',null,{attack:asgClamp(Math.round(-30*a),-100,-5),sustain:5,focus:'low'}));return'no trigger needed';
  case'S12':each(t=>asgKey(V,asgFx(V,t,'gate',null,{thr:-30,att:1,hold:40,rel:Math.round(asgClamp(beat*.25,60,400)),floor:a>1.2?-80:a<.8?-12:-24}),trg));return'opens with the trigger';
  case'S14':{let rs=T.filter(t=>t.kind==='return');if(!rs.length){const ids=new Set();for(const t of T)for(const r in t.sends||{})if(t.sends[r]>0)ids.add(r);rs=[...ids].map(trkById).filter(r=>r&&r.kind==='return')}
   if(!rs.length)throw new Error('there is no reverb or delay return to duck (add one with add_return)');const src=trg||T.find(t=>t.kind!=='return');if(!src)throw new Error('Which track should the space duck under?');
   for(const r of rs){const f=asgFx(V,r,'duck',null,{amt:asgClamp(Math.round(50*a),10,100),th:-30,at:10,hd:80,rl:Math.round(asgClamp(beat*.8,250,600)),fo:'all'});asgKey(V,f,src)}return'the space ducks under '+src.name}
  case'S15':each(t=>asgKey(V,asgFx(V,t,'mband',null,{mode:'ms',t1:-34,r1:asgClamp(4*a,1.5,12),a1:2,l1:Math.round(asgClamp(beat*.4,30,600)),t2:0,r2:1}),trg));return'centre only';
  case'S16':each(t=>asgKey(V,asgFx(V,t,'comp',null,{threshold:-26,ratio:2,attack:10,release:200,knee:10,makeup:0,rms:50}),trg));return'1 to 2 dB';
  case'S17':each(t=>asgKey(V,asgFx(V,t,'comp',null,{threshold:-28,ratio:asgClamp(6*a,2,12),attack:2,release:Math.round(asgClamp(beat*.45,60,500)),knee:6,makeup:0,hpf:120}),trg,'pre'));return'key high-passed at 120 Hz, before its effects';
 }
 /* glue: on the group (made once per set) */
 const G=()=>{if(!sh.grp){const{g,made}=asgGroupOf(T);sh.grp=g.id;if(made)sh.tracks.push(g.id)}return trkById(sh.grp)},rel8=Math.round(asgClamp(beat/2,100,200));
 switch(id){
  case'G1':asgGlue(V,G(),'gentle',{thr:Math.round(-10-6*(a-1)),hpf:100,makeup:+(1.2*a).toFixed(1)},{threshold:-20,ratio:2,attack:30,release:rel8,knee:10,rms:60,hpf:100,makeup:+(1.2*a).toFixed(1)});return'about 1 to 2 dB on '+G().name;
  case'G2':asgGlue(V,G(),'punch',{thr:Math.round(-18-6*(a-1))},{threshold:-22,ratio:4,attack:10,release:100,knee:6,rms:20,hpf:60,makeup:+(2.5*a).toFixed(1)});return'3 to 4 dB on '+G().name;
  case'G3':asgFx(V,G(),'comp',null,{threshold:-38,ratio:12,attack:1,release:80,knee:3,rms:0,mix:Math.round(asgClamp(40*a,15,70)),makeup:+(3*a).toFixed(1)});return'crushed copy at '+Math.round(asgClamp(40*a,15,70))+' %';
  case'G4':{let r=sh.room&&trkById(sh.room);if(!r){r=asgRet(sh,'hall','Glue room',{decay:.9,pdl:15,lowcut:250,damp:6000,mix:100,size:.7});sh.room=r.id}const lv=+asgClamp(.15*a,.05,.35).toFixed(2);for(const t of T){V.sends[t.id]=V.sends[t.id]||{};V.sends[t.id][r.id]=lv}return'send '+Math.round(lv*100)+' % from each part'}
  case'G5':asgFx(V,G(),'sat',null,{d1:5,d2:Math.round(25*a),d3:Math.round(20*a),mix:45,out:-1});return'lows almost clean';
  case'G6':asgFx(V,G(),'clip',null,{gain:+(2*a).toFixed(1),knee:60});return'peaks rounded';
  case'G7':{if(!trg)throw new Error('Common ducking needs the kick.');let n=0;for(const t of T){if(t===trg||['kick','drums','snare','hats','perc'].includes(asgRole(t)))continue;const f=asgFx(V,t,'duck','soft',{});f.p.amt=asgClamp(Math.round(25*a),5,60);asgKey(V,f,trg);n++}if(!n)throw new Error('there is nothing musical to duck in that selection');return n+' parts dip with the kick'}
  case'G8':asgFx(V,G(),'ott',null,{depth:Math.round(asgClamp(18*a,5,40))});return'depth '+Math.round(asgClamp(18*a,5,40))+' %';
  case'G9':asgFx(V,G(),'trans',null,{attack:Math.round(asgClamp(-20*a,-60,-5)),sustain:0},'first');return'hits softer';
  case'G10':asgFx(V,G(),'reson',null,{depth:Math.round(asgClamp(25*a,10,60)),mode:'soft',lo:100,hi:12000});return'soft mode';
  case'G12':asgFx(V,G(),'imager',null,{bmono:true,x1:120,w2:90,w3:105,w4:Math.round(asgClamp(100+15*a,100,140))});return'lows mono';
  case'G13':{let r=sh.echo&&trkById(sh.echo);if(!r){r=asgRet(sh,'delay','Glue echo',{mix:100,feedback:30,lowcut:300,highcut:5000,duck:40});sh.echo=r.id}const lv=+asgClamp(.12*a,.04,.3).toFixed(2);for(const t of T){V.sends[t.id]=V.sends[t.id]||{};V.sends[t.id][r.id]=lv}return'ducked echo, send '+Math.round(lv*100)+' %'}
  case'G14':{const M={fx:S.mfx=S.mfx||[]},f1=asgGlue(V,M,'master',{},{threshold:-14,ratio:2,attack:30,release:rel8,knee:10,rms:60,hpf:80,makeup:1}),f2=asgFx(V,M,'sat',null,{d1:4,d2:12,d3:10,mix:35,out:-.5});V.on=V.on.filter(x=>x!==undefined);V.master=1;return'on the master, half strength'}
  case'G15':{const sn=trg||T.find(t=>asgRole(t)==='snare')||asgTrigger('snare');if(!sn)throw new Error('Which track is the snare?');let r=sh.room&&trkById(sh.room);if(!r){r=asgRet(sh,'hall','Snare room',{decay:1.1,pdl:10,lowcut:250,damp:6500,mix:100});sh.room=r.id}
   const f=asgFx(V,r,'comp',null,{threshold:-30,ratio:4,attack:5,release:Math.round(asgClamp(beat*.5,80,400)),makeup:0});asgKey(V,f,sn);const lv=+asgClamp(.18*a,.05,.4).toFixed(2);for(const t of T){if(t.kind==='return')continue;V.sends[t.id]=V.sends[t.id]||{};V.sends[t.id][r.id]=lv}return'room pumps with '+sn.name}
 case'G16':{const f=asgFx(V,G(),'dbus','warm',{drive:Math.round(asgClamp(20*a,5,60)),trans:Math.round(asgClamp(15*a,0,45))});return'drive '+f.p.drive+' % and firmer hits on '+G().name}}
 throw new Error('Unknown recipe '+id)}
/* ---------- compare sets ---------- */
function asgSets(){return S.cmp=Array.isArray(S.cmp)?S.cmp:[]}
function asgSet(id){const L=asgSets();if(id==null||id==='')return L[L.length-1]||null;return L.find(s=>s.id===id||asgLow(s.name)===asgLow(id))||null}
function asgFxById(id){if(!id)return null;for(const f of S.mfx||[])if(f.id===id)return{t:null,f};const r=abxFind(id);return r||null}
function asgApply(C){const touched=[];C.vars.forEach((v,i)=>{const on=i===C.cur;for(const id of v.fx){const r=asgFxById(id);if(r){r.f.on=on;touched.push(r.f)}}
  for(const tid in v.sends||{}){const t=trkById(tid);if(!t)continue;t.sends=t.sends||{};for(const rid in v.sends[tid]){if(on)t.sends[rid]=v.sends[tid][rid];else if(!C.vars.some((w,j)=>j===C.cur&&w.sends&&w.sends[tid]&&w.sends[tid][rid]!=null))t.sends[rid]=0}}});
 changed(false);try{syncGraph()}catch(e){console.error('AudioLab compare',e)}
 for(const f of touched){const q=CSS.escape(String(f.id));for(const d of document.querySelectorAll('#fxin .dev[data-d="fx"][data-id="'+q+'"],#mixWin .slot[data-fid="'+q+'"]'))d.classList.toggle('off',!f.on)}try{cabSoon()}catch(e){}try{renderMixer()}catch(e){}dirty=true;asgChipsDirty()}
const asgLetter=i=>String.fromCharCode(65+i);
function asgSwitch(C,to,undo){if(!C)throw new Error('There is no compare set.');const i=to==null||to<0?-1:to;if(i>=C.vars.length)throw new Error('This compare set has '+C.vars.length+' variants.');if(undo!==false)pushUndo();C.cur=i;asgApply(C);
 return i<0?C.name+': all variants off (the dry sound).':C.name+': '+asgLetter(i)+' '+C.vars[i].n+' is on.'}
function asgKeep(C,i){if(!C)throw new Error('There is no compare set.');if(!(i>=0&&i<C.vars.length))throw new Error('Pick a variant to keep.');pushUndo();
 const keep=new Set(C.vars[i].fx);for(const[j,v]of C.vars.entries()){if(j===i)continue;for(const id of v.fx){if(keep.has(id))continue;const r=asgFxById(id);if(!r)continue;const L=r.t?r.t.fx:S.mfx;const k=L.indexOf(r.f);if(k>=0)L.splice(k,1)}}
 for(const id of C.vars[i].fx){const r=asgFxById(id);if(r){r.f.on=true;delete r.f.asg}}for(const tid in C.vars[i].sends||{}){const t=trkById(tid);if(t)for(const rid in C.vars[i].sends[tid])(t.sends=t.sends||{})[rid]=C.vars[i].sends[tid][rid]}
 /* shared parts no longer used by the kept variant: a ghost trigger nobody listens to, a return nobody sends to */
 for(const tid of C.shared.tracks||[]){const t=trkById(tid);if(!t)continue;const used=t.kind==='return'?S.tracks.some(x=>x.sends&&x.sends[tid]>0):t.kind==='group'?true:S.tracks.some(x=>(x.fx||[]).some(f=>f.on&&mxKeySrcId(f)===tid));if(!used){S.tracks=S.tracks.filter(x=>x!==t);for(const x of S.tracks)if(x.sends)delete x.sends[tid]}}
 S.cmp=asgSets().filter(x=>x!==C);ASG.last=null;changed(true);asgChipsDirty();return'Kept '+asgLetter(i)+' '+C.vars[i].n+'; the other variants are removed.'}
function asgRemove(C){if(!C)throw new Error('There is no compare set.');pushUndo();for(const v of C.vars)for(const id of v.fx){const r=asgFxById(id);if(!r)continue;const L=r.t?r.t.fx:S.mfx,k=L.indexOf(r.f);if(k>=0)L.splice(k,1)}
 for(const v of C.vars)for(const tid in v.sends||{}){const t=trkById(tid);if(t&&t.sends)for(const rid in v.sends[tid])delete t.sends[rid]}
 for(const tid of C.shared.tracks||[]){const t=trkById(tid);if(!t)continue;if(t.kind==='group'){for(const x of S.tracks)if(x.grp===t.id)x.grp=t.grp}S.tracks=S.tracks.filter(x=>x!==t);for(const x of S.tracks)if(x.sends)delete x.sends[tid]}
 S.cmp=asgSets().filter(x=>x!==C);ASG.last=null;changed(true);asgChipsDirty();return C.name+' removed: the song is as before it.'}
/* build a compare set: one to four recipes on the targets; skipped ones say why */
function asgMake(kind,o){const T=(o.targets||[]).filter(Boolean);if(!T.length)throw new Error(kind==='sc'?'Which track should duck? For example “sidechain the bass to the kick”.':'Which tracks should I glue? Select them or name them, for example “glue the drums”.');
 const a=typeof o.amount==='number'?asgClamp(o.amount,.3,2):ASG_AMT[asgLow(o.amount)]||1;let ids=(o.recipes||[]).map(x=>String(x).toUpperCase()).filter(x=>ASG_RX.some(r=>r.id===x&&r.k===kind));if(!ids.length)ids=ASG_DEF[kind].slice();ids=ids.slice(0,4);
 let low=null;try{const R=AMX.res;if(R&&o.trg){const m=R.tracks.find(x=>x.id===o.trg.id);if(m&&m.low>=30&&m.low<=150)low=m.low}}catch(e){}
 const C={id:'cmp'+rid(),kind,name:(kind==='sc'?T.map(t=>t.name).join(', ')+(o.trg?' under '+o.trg.name:''):'Glue '+T.map(t=>t.name).join(', ')).slice(0,48),cur:0,vars:[],shared:{tracks:[]},at:Date.now()};
 aiPush();const notes=[],skip=[];
 asgSilent(()=>{for(const id of ids){const R=ASG_RX.find(r=>r.id===id),V={n:R.n,id,fx:[],on:[],sends:{},set:C.id};try{const note=asgBuildOne(id,{tgt:T,trg:o.trg,amt:a,low,len:o.len},V,C.shared);C.vars.push(V);notes.push({R,note})}
   catch(e){for(const fid of V.fx){const r=asgFxById(fid);if(r){const L=r.t?r.t.fx:S.mfx,k=L.indexOf(r.f);if(k>=0)L.splice(k,1)}}skip.push(R.n+': '+(e&&e.message||e))}}});
 if(!C.vars.length){changed(true);throw new Error('Nothing could be built. '+skip.join(' '))}
 asgSets().push(C);ASG.last=C.id;C.cur=0;asgApply(C);changed(true);
 for(const[i,x]of notes.entries())try{if(typeof apxDid==='function')apxDid(asgLetter(i)+' '+x.R.n+' ('+x.note+')',x.R.when);else aiLog(x.R.n)}catch(e){}
 try{aiDone()}catch(e){}
 const head=(kind==='sc'?'Sidechain: ':'Glue: ')+C.vars.map((v,i)=>asgLetter(i)+' '+v.n+' ('+notes[i].note+')').join(', ')+'. ';
 const tail=C.vars.length>1?'A is on now; use the chips or say “switch to B” to compare, “keep B” to keep one, “compare off” to hear none.':'It is on.';
 return head+tail+(skip.length?' Not built: '+skip.join('; ')+'.':'')+(typeof apxTeachTail==='function'?apxTeachTail():'')}
/* ---------- tools ---------- */
function asgSidechainTool(o){o=o||{};const T=(o.target_ids||[]).map(asgTrack).filter(Boolean),trg=o.trigger_id?asgTrack(o.trigger_id):asgTrigger('kick');if(o.trigger_id&&!trg)throw new Error('Unknown trigger track '+o.trigger_id);
 return asgMake('sc',{targets:T.filter(t=>t!==trg),trg,recipes:o.recipes,amount:o.amount})}
function asgGlueTool(o){o=o||{};let T=(o.track_ids||[]).map(asgTrack).filter(Boolean);if(!T.length)T=[...(typeof TSEL!=='undefined'?TSEL:[])].map(trkById).filter(Boolean);const trg=o.trigger_id?asgTrack(o.trigger_id):T.find(t=>asgRole(t)==='kick')||asgTrigger('kick');
 let ids=(o.recipes||[]).slice();if(o.room&&!ids.includes('G4'))ids=(ids.length?ids:ASG_DEF.glue.slice()).slice(0,3).concat('G4');return asgMake('glue',{targets:T,trg,recipes:ids,amount:o.amount})}
function asgCompareTool(o){o=o||{};const C=asgSet(o.set);if(!C)throw new Error('There is no compare set.');const ix=v=>{if(v==null)return null;if(typeof v==='number')return v;const s=String(v).trim().toUpperCase();if(/^[A-D]$/.test(s))return s.charCodeAt(0)-65;const i=C.vars.findIndex(x=>asgLow(x.n)===asgLow(v)||x.id===s);return i};
 if(o.remove)return asgRemove(C);if(o.keep!=null)return asgKeep(C,ix(o.keep));if(o.off)return asgSwitch(C,-1);if(o.pick!=null)return asgSwitch(C,ix(o.pick));
 return JSON.stringify({id:C.id,name:C.name,on:C.cur<0?'off':asgLetter(C.cur),variants:C.vars.map((v,i)=>({letter:asgLetter(i),name:v.n,recipe:v.id}))})}
function asgScSource(o){o=o||{};const t=asgTrack(o.track_id),s=o.source_id?asgTrack(o.source_id):null;if(!t)throw new Error('Unknown track '+o.track_id);const f=(t.fx||[]).find(x=>x.id===o.effect_id)||(t.fx||[]).find(x=>x.type===o.effect_id);if(!f)throw new Error('No such effect on '+t.name);
 aiPush();if(f.type==='duck'){if(s&&abxReach(t,s))throw new Error(t.name+' already plays into '+s.name+', so this would make a loop.');f.p.src=s?s.id:null;aiDone();return(s?'The Ducker on '+t.name+' now listens to '+s.name:'The Ducker on '+t.name+' listens to nothing')+'.'}
 if(!MXSCT[f.type])throw new Error(FXDEF[f.type].name+' has no sidechain input. Devices with one: '+Object.values(MXSCT).join(', ')+', Ducker.');
 const r=asgSilent(()=>mxScSet(f,s?s.id:null,o.tap||'fx'));if(!r.ok)throw new Error(r.why);aiDone();return mxDevName(f)+' on '+t.name+(s?' now listens to '+s.name+' ('+(MXTAP[o.tap]||MXTAP.fx)+')':' listens to its own sound again')+'.'}
function asgAddReturn(o){o=o||{};const type=FXDEF[o.effect]?o.effect:'hall';aiPush();const r=asgSilent(()=>retNew(type));if(o.name)r.name=String(o.name).slice(0,32);if(r.fx[0]){r.fx[0].p.mix=100}aiDone();return'Added '+r.name+' (id '+r.id+') with '+FXDEF[type].name+' at 100 % wet. Feed it with set_send.'}
function asgSetSend(o){o=o||{};const t=asgTrack(o.track_id),r=asgTrack(o.return_id);if(!t||!r||r.kind!=='return')throw new Error('Unknown track or return.');if(typeof mxSendOk==='function'&&!mxSendOk(t,r.id))throw new Error('That send would make a loop.');aiPush();t.sends=t.sends||{};t.sends[r.id]=asgClamp(+o.level||0,0,1);if(o.pre!=null){t.sendPre=t.sendPre||{};t.sendPre[r.id]=!!o.pre}aiDone();return'Send from '+t.name+' to '+r.name+' at '+Math.round(t.sends[r.id]*100)+' %.'}
function asgGroupTool(o){o=o||{};const L=(o.track_ids||[]).map(asgTrack).filter(t=>t&&t.kind!=='return');if(!L.length)throw new Error('Which tracks?');aiPush();const{g}=asgGroupOf(L);if(o.name)g.name=String(o.name).slice(0,32);aiDone();return'Grouped '+L.map(t=>t.name).join(', ')+' into '+g.name+' (id '+g.id+').'}
/* get_song: groups, returns, sends, sidechain links, compare sets */
function asgSongExtra(){return{groups:S.tracks.filter(t=>t.kind==='group').map(g=>({id:g.id,name:g.name,members:S.tracks.filter(t=>t.grp===g.id).map(t=>t.id)})),
 returns:S.tracks.filter(t=>t.kind==='return').map(r=>({id:r.id,name:r.name,fx:(r.fx||[]).map(f=>f.type)})),
 sends:S.tracks.filter(t=>t.sends&&Object.values(t.sends).some(v=>v>0)).map(t=>({from:t.id,to:t.sends})),
 sidechains:S.tracks.flatMap(t=>(t.fx||[]).filter(f=>mxKeySrcId(f)).map(f=>({track:t.id,effect:f.id,type:f.type,listens_to:mxKeySrcId(f),on:!!f.on}))),
 compare_sets:asgSets().map(C=>({id:C.id,name:C.name,on:C.cur<0?'off':asgLetter(C.cur),variants:C.vars.map((v,i)=>asgLetter(i)+' '+v.n)}))}}
/* ---------- offline rules ---------- */
function asgRule(q){if(!ASG.on)return null;const s=asgLow(q).trim();if(!s)return null;const C=asgSet();
 if(C){let m=s.match(/^(?:compare:?\s*|switch( back)? to |try |use |hear |listen to |go to |turn on )?(?:variant |version |option )?([a-d])(?:\s|$|\b)/);if(m&&/^(compare|switch|try|use|hear|listen|go to|turn on|variant|version|option|[a-d]$)/.test(s))return asgSwitch(C,m[2].toUpperCase().charCodeAt(0)-65);
  m=s.match(/^keep (?:variant |version |option )?([a-d])\b/);if(m)return asgKeep(C,m[1].toUpperCase().charCodeAt(0)-65);if(/^keep (it|this( one)?|that( one)?|the current one)\b/.test(s)&&C.cur>=0)return asgKeep(C,C.cur);
  if(/^(compare off|all off|bypass (the )?(compare|sidechain|glue)|none|dry|off)$/.test(s))return asgSwitch(C,-1);if(/\b(remove|delete|undo|clear) (the )?(compare|sidechain test|glue test|variants)/.test(s))return asgRemove(C)}
 const n=(s.match(/\b(two|three|four|2|3|4) (ways|variants|versions|options)\b/)||[])[1],cnt={two:2,three:3,four:4,2:2,3:3,4:4}[n]||null,amt=(s.match(/\b(subtle|gentle|light|heavy|hard|big|strong)\b/)||[])[1]||'normal';
 const rec=[];for(const[r,id]of[[/\bcompressor\b/,'S1'],[/\bducker\b/,'S2'],[/\bvolume shaper|drawn curve/,'S3'],[/\btempo pump|lfo/,'S4'],[/\bghost/,'S5'],[/\bmultiband/,'S6'],[/\bdynamic eq/,'S7'],[/\bspectral|trackspacer/,'S8'],[/\bresonance|soothe/,'S9'],[/\btransient/,'S10'],[/\bgate\b/,'S12'],[/\bmid.?side/,'S15']])if(r.test(s))rec.push(id);
 /* duck the reverb (delay) under the vocal */
 let m=s.match(/\bduck (?:the )?(reverb|delay|echo|hall|room|space)s? (?:under|below|to|with|for) (?:the )?(.+)$/);if(m){const R=asgFind(m[1]),src=asgFind(m[2])[0]||asgTrigger(m[2]);if(!R.length)return'There is no '+m[1]+' return to duck yet. Say “add a reverb return” or put one on a send first.';if(!src)return'Which track should the '+m[1]+' duck under?';return asgMake('sc',{targets:R,trg:src,recipes:['S14'],amount:amt})}
 /* sidechain / duck X to / under Y */
 m=s.match(/\b(?:sidechain|side.?chain|duck|pump)\s+(?:the\s+)?(.+?)\s+(?:to|under|below|with|from|by)\s+(?:the\s+)?(.+?)(?:,|\.|\s+(?:in|with|using)\s+\w+\s+ways|\s+(?:two|three|four|\d)\s+ways|$)/);
 if(m&&!/\breverb|delay|echo\b/.test(m[1])){const trg=asgTrigger(m[2]);if(!trg)return'I could not find the trigger track “'+m[2]+'”. Which track should it duck under?';const T=asgFind(m[1],trg).filter(t=>t!==trg&&t.kind!=='return');if(!T.length)return'I could not find “'+m[1]+'”. Which track should duck?';
  let ids=rec.length?rec:ASG_DEF.sc.slice();if(cnt&&!rec.length){const more=['S2','S3','S7','S9','S10','S6'];ids=more.slice(0,cnt);if(cnt>=3&&!asgKickRegular(trg))ids=['S2','S7','S9','S10'].slice(0,cnt)}return asgMake('sc',{targets:T,trg,recipes:ids,amount:amt})}
 /* glue */
 m=s.match(/\b(?:glue|bus compress(?:ion)?|gel|bind)\s+(?:the\s+|my\s+|these\s+|this\s+)?(.*)$/);const par=/\bparallel compress/.test(s);
 if(m||par){const w=(m?m[1]:s.replace(/.*parallel compress(ion)?\s*(on|for|to)?\s*(the)?/,'')).replace(/\b(together|tracks?|please|selected|selection)\b/g,'').trim();let T=w?asgFind(w):[];if(!T.length)T=[...(typeof TSEL!=='undefined'?TSEL:[])].map(trkById).filter(t=>t&&t.kind!=='return');if(!T.length&&/drum|beat/.test(s))T=asgFind('drums');
  if(!T.length)return'Which tracks should I glue? Select them (Shift-click the headers) or name them, for example “glue the drums”.';const room=/\broom|reverb|space/.test(s);
  let ids=par?['G3']:[];for(const[r,id]of[[/\bsaturat/,'G5'],[/\bclip/,'G6'],[/\bott\b/,'G8'],[/\btransient/,'G9'],[/\bresonance/,'G10'],[/\bimager|stereo/,'G12'],[/\becho|delay/,'G13'],[/\bpunch/,'G2'],[/\bdrum ?bus\b|\bbulldozer\b/,'G16']])if(r.test(s)&&!ids.includes(id))ids.push(id);if(!ids.length)ids=ASG_DEF.glue.slice();if(room&&!ids.includes('G4'))ids.push('G4');
  return asgMake('glue',{targets:T,trg:T.find(t=>asgRole(t)==='kick')||asgTrigger('kick'),recipes:ids.slice(0,4),amount:amt})}
 if(/\b(sidechain|ducking|glue)\b.*\b(ways|recipes|techniques|kinds|types|options)\b|\bways to (sidechain|duck|glue)\b|\bwhat (sidechain|ducking|glue)\b/.test(s)){const k=/glue/.test(s)?'glue':'sc';return(k==='sc'?'Ways to sidechain here: ':'Ways to glue here: ')+ASG_RX.filter(r=>r.k===k).map(r=>r.id+' '+r.n).join(', ')+'. Say for example “'+(k==='sc'?'sidechain the bass to the kick, 3 ways':'glue the drums with a room')+'”.'}
 return null}
/* ---------- chips: the compare set's letters under the chat (instant, no AI round trip) ---------- */
function asgChipsDirty(){try{const q=document.querySelector('#aip .aiq');if(q){q.dataset.ais='';if(typeof aisChips==='function')aisChips()}}catch(e){}}
function asgChipRow(){const q=document.querySelector('#aip .aiq');if(!q)return;q.querySelectorAll('.asgB').forEach(b=>b.remove());const C=asgSet(ASG.last);if(!C||!asgSets().includes(C))return;
 const mk=(t,a,on)=>{const b=document.createElement('button');b.type='button';b.className='asgB'+(on?' on':'');b.dataset.asg=a;b.textContent=t;return b},L=[];
 C.vars.forEach((v,i)=>L.push(mk(asgLetter(i)+' '+v.n,'p'+i,C.cur===i)));L.push(mk('Off','p-1',C.cur<0));if(C.cur>=0&&C.vars.length>1)L.push(mk('Keep '+asgLetter(C.cur),'k'+C.cur));L.reverse().forEach(b=>q.prepend(b))}
if(ASG.on){
 if(!document.getElementById('asgCss')){const st=document.createElement('style');st.id='asgCss';st.textContent='#aip .aiq .asgB{border-color:rgba(255,154,60,.45)}#aip .aiq .asgB.on{background:rgba(255,154,60,.22);border-color:#ff9a3c;color:#fff}';document.head.appendChild(st)}
 document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('#aip .asgB');if(!b)return;e.preventDefault();e.stopPropagation();const C=asgSet(ASG.last);if(!C)return;const a=b.dataset.asg;let r;
  try{r=a[0]==='k'?asgKeep(C,+a.slice(1)):asgSwitch(C,+a.slice(1))}catch(err){r=String(err&&err.message||err)}try{AI.msgs.push({r:'a',t:r,acts:[]});aiRender()}catch(err){}},true);
 if(typeof aisChips==='function'){const _c=aisChips;aisChips=function(){const r=_c.apply(this,arguments);try{asgChipRow()}catch(e){}return r}}
 /* get_song: add the routing the model needs */
 if(typeof AIT==='object'&&typeof AIT.get_song==='function'){const _g=AIT.get_song;AIT.get_song=function(){const r=_g.apply(this,arguments);try{const o=typeof r==='string'?JSON.parse(r):r;Object.assign(o,{routing:asgSongExtra()});return typeof r==='string'?JSON.stringify(o):o}catch(e){return r}}}
 if(typeof AIS==='object'&&AIS&&AIS.add){
  AIS.add({id:'asg',title:'Sidechain and glue',chips:ctx=>ctx==='pr'?[]:['Sidechain bass to kick, 3 ways','Glue the selected tracks','Duck reverb under the lead'],
   match:s=>/sidechain|side.?chain|duck|pump|glue|bus comp|parallel comp|keep [a-d]\b|switch to [a-d]\b|compare/i.test(s),run:asgRule,
   sys:()=>'Sidechain and glue: list_mix_recipes gives 18 sidechain (S1-S18) and 15 glue (G1-G15) techniques with when each is right. sidechain builds one to four of them on the target tracks keyed from the trigger as a compare set (A, B, C...); glue groups the tracks if needed and builds glue variants; compare switches (pick), keeps one or removes the set. When the user asks to sidechain or glue without naming a method, build three variants so they can A/B (defaults: Ducker, Volume Shaper or Dynamic EQ for sidechain; gentle bus compression, parallel compression, shared saturation for glue). Messages like “Compare: B”, “switch to B”, “keep B”, “compare off” go to compare. set_sidechain_source, add_return, set_send and group_tracks are the building blocks; get_song lists routing (groups, returns, sends, sidechains, compare sets).'+(MXSCT.trans?' The Transient Shaper and Resonance Suppressor have real sidechain inputs.':'')+' Never call analyze_mix while the song plays.',
   tools:[
    {name:'list_mix_recipes',description:'The sidechain (kind "sidechain", S1-S18) or glue (kind "glue", G1-G15) techniques: id, name, when it is the right one, the main device, whether it needs a trigger.',inputSchema:{type:'object',properties:{kind:{type:'string',enum:['sidechain','glue']}}},run:o=>{const k=o&&o.kind==='glue'?'glue':o&&o.kind==='sidechain'?'sc':null;return JSON.stringify(ASG_RX.filter(r=>!k||r.k===k).map(r=>({id:r.id,name:r.n,when:r.when,device:r.dev,needs_trigger:r.k==='sc'&&!r.nokey,auto:!r.info})))}},
    {name:'sidechain',description:'Build one to four sidechain variants as a compare set: target_ids duck under trigger_id (default: the kick). recipes: ids from list_mix_recipes (default S2 Ducker, S3 Volume Shaper (only when the kick is on every beat), S7 Dynamic EQ). amount: subtle, normal, heavy. Variant A is switched on; the rest wait for compare.',inputSchema:{type:'object',properties:{target_ids:{type:'array',items:{type:'string'}},trigger_id:{type:'string'},recipes:{type:'array',items:{type:'string'}},amount:{type:'string'}},required:['target_ids']},run:asgSidechainTool},
    {name:'glue',description:'Glue tracks together: groups them if needed (track_ids, default the selected tracks) and builds glue variants as a compare set. recipes: G ids (default G1 gentle bus compression, G3 parallel, G5 saturation). room true adds G4, a shared room return. amount: subtle, normal, heavy. Level-matched starting points; listen and tune.',inputSchema:{type:'object',properties:{track_ids:{type:'array',items:{type:'string'}},recipes:{type:'array',items:{type:'string'}},room:{type:'boolean'},amount:{type:'string'},trigger_id:{type:'string'}}},run:asgGlueTool},
    {name:'compare',description:'Work a compare set (default: the newest): pick a variant (letter A-D or name) to hear it, off true for none, keep a variant (the others are removed), or remove true to take the whole set out. No arguments: list the variants.',inputSchema:{type:'object',properties:{set:{type:'string'},pick:{type:'string'},off:{type:'boolean'},keep:{type:'string'},remove:{type:'boolean'}}},run:asgCompareTool},
    {name:'set_sidechain_source',description:'Choose what a device listens to: track_id, effect_id (id or type), source_id (empty for its own sound), tap fx (after its effects, default), fader, pre (before its effects). Works for the Ducker, Compressor, Gate, Multiband, OTT, Pro EQ dynamic bands, Transient Shaper and Resonance Suppressor; refuses loops.',inputSchema:{type:'object',properties:{track_id:{type:'string'},effect_id:{type:'string'},source_id:{type:'string'},tap:{type:'string'}},required:['track_id','effect_id']},run:asgScSource},
    {name:'add_return',description:'Add a return track with one effect (hall, conv, delay, tdelay ...) at 100 % wet. Returns its id.',inputSchema:{type:'object',properties:{effect:{type:'string'},name:{type:'string'}}},run:asgAddReturn},
    {name:'set_send',description:'Set a send level (0-1) from a track to a return; pre true = before the fader.',inputSchema:{type:'object',properties:{track_id:{type:'string'},return_id:{type:'string'},level:{type:'number'},pre:{type:'boolean'}},required:['track_id','return_id','level']},run:asgSetSend},
    {name:'group_tracks',description:'Put tracks in one group (bus). Returns the group id.',inputSchema:{type:'object',properties:{track_ids:{type:'array',items:{type:'string'}},name:{type:'string'}},required:['track_ids']},run:asgGroupTool}]});
  /* ahead of the mixing rules ("make room", "bass") so "sidechain the bass to the kick" is ours */
  const i=AIS.list.findIndex(x=>x.id==='asg');if(i>0)AIS.list.unshift(AIS.list.splice(i,1)[0])}}
Object.assign(ASG_HOOKS,{RX:ASG_RX,rule:asgRule,make:asgMake,sidechain:asgSidechainTool,glue:asgGlueTool,compare:asgCompareTool,switch:asgSwitch,keep:asgKeep,remove:asgRemove,sets:asgSets,extra:asgSongExtra,kickRegular:asgKickRegular});
/* ===== end task ASG ===== */
