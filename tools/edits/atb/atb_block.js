/* ===== task ATB (Ilja, 14 Dec 2026: the assistant learns transitions, bass lines locked to the kick, loop variations and shared spaces) =====
   Four rule and data based skills in the shared registry (AIS). No audio analysis, nothing per frame: every skill reads the clips, the
   tempo and the chords that are already in the song, and writes notes, clip envelopes, returns and sends.
   - Transitions kit (atr): at a chosen bar, a drum fill, a crash, a reverse tail or riser, a filter sweep, a tape-stop style fade, a
     silence gap; three variants to A/B. Everything returns to full level on the downbeat of the chosen bar.
   - Bass lock (abl): reads where the kick hits (kick track, or the kick pad of a drum kit), puts the bass roots (chord track, else the key)
     in the gaps, on the hits or leading into them; three variants, velocity matched by note length.
   - Variation maker (avm): a B version of the selected MIDI clip as a new clip right after it (rhythm shift, inversion, octave + fewer notes).
   - Spaces (asp): two or three shared returns (room, hall, echo) timed to the tempo (decay in beats, pre-delay as a note value, echo as a
     note value), sends by role, optional bypass of the per-track reverbs; three variants, sends level-matched by decay.
   A/B: every skill builds a set of variants (S-less, in ATB.sets, one undo step); chips under the chat (A / B / C, Off, Keep) switch at
   once. A variant is a list of reversible operations (notes, envelopes, clips, tracks, sends, parameters). Questions never edit.
   Review ASR2 (14 Dec 2026, docs/assistant/skills-review.md, wave 2): questions go through AIS.ask; the rules only take sentences that
   ask for these skills ("put the chords into bar 9", "the bass clashes with the kick", "give the kick more impact" are not ours); the
   crash lands in a clip that plays on the downbeat; fills have real lengths; the bass lock keeps the notes of the bass line that is
   there, swaps its clips out instead of lying over them, and its variants are level-matched by measurement; spaces are wet-matched by
   measurement; drum clips get drum variations (no pad is moved); sets of a song that was replaced are dropped.
   CPU: nothing per frame, no timer, no canvas, no light; offline renders only while a bass lock or spaces request runs. Off: UI.atbX=false. */
const ATB={on:typeof UI!=='object'||!UI||UI.atbX!==false,sets:[],last:null,n:0};
const ATB_HOOKS={};
const atbLow=s=>String(s||'').toLowerCase();
const atbClamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const atbLetter=i=>String.fromCharCode(65+i);
const atbBeatS=()=>60/Math.max(40,+S.bpm||120);
const atbRole=t=>typeof apxRole==='function'?apxRole(t):'other';
const atbClone=x=>x==null?x:JSON.parse(JSON.stringify(x));
/* ---------- reversible operations ---------- */
function atbOp(o){return o}
const ATBO={
 addNotes:(c,ns)=>({g:0,do(){c.notes=c.notes||[];for(const n of ns)c.notes.push(n);c.notes.sort((a,b)=>a.s-b.s||a.p-b.p)},undo(){const s=new Set(ns);c.notes=(c.notes||[]).filter(n=>!s.has(n))}}),
 delNotes:(c,ns)=>({g:0,do(){const s=new Set(ns);c.notes=(c.notes||[]).filter(n=>!s.has(n))},undo(){c.notes=c.notes||[];for(const n of ns)c.notes.push(n);c.notes.sort((a,b)=>a.s-b.s||a.p-b.p)}}),
 env:(c,k,pts)=>{const old=c.env&&c.env[k]?atbClone(c.env[k]):null,had=!!(c.env&&c.env[k]);return{g:0,do(){c.env=c.env||{};c.env[k]=pts},undo(){c.env=c.env||{};if(had)c.env[k]=atbClone(old);else delete c.env[k]}}},
 clip:(t,c)=>({g:0,do(){if(!t.clips.includes(c))t.clips.push(c)},undo(){t.clips=t.clips.filter(x=>x!==c)}}),
 /* take a clip out while the variant is on (the bass lock swaps the old line out instead of lying over it) */
 unclip:(t,c)=>({g:0,do(){t.clips=t.clips.filter(x=>x!==c)},undo(){if(!t.clips.includes(c))t.clips.push(c)}}),
 track:(t)=>({g:1,do(){if(!S.tracks.includes(t))S.tracks.push(t)},undo(){S.tracks=S.tracks.filter(x=>x!==t)}}),
 prop:(o,k,v)=>{const had=Object.prototype.hasOwnProperty.call(o,k),old=o[k];return{g:1,do(){o[k]=v},undo(){if(had)o[k]=old;else delete o[k]}}}};
/* run fn (it may use the ordinary assistant tools); the clips and tracks it made become operations, and the song is put back */
function atbCapture(fn){const T0=S.tracks.slice(),C0=new Map(S.tracks.map(t=>[t,t.clips.slice()]));fn();const ops=[];
 for(const t of S.tracks){if(!T0.includes(t)){ops.push(ATBO.track(t));continue}for(const c of t.clips)if(!C0.get(t).includes(c))ops.push(ATBO.clip(t,c))}return ops}
function atbRevert(ops){for(let i=ops.length-1;i>=0;i--)ops[i].undo()}
function atbDo(ops){for(const o of ops)o.do()}
function atbRefresh(graph){try{changed(false)}catch(e){}if(graph)try{syncGraph()}catch(e){console.error('AudioLab ATB',e)}try{renderTracks()}catch(e){}try{renderHeaders()}catch(e){}try{if(typeof PR==='object'&&PR.open){if(typeof prClip==='function'&&!prClip())closePR();else drawPR()}}catch(e){}dirty=true;atbChipsDirty()}
const atbGraph=ops=>ops.some(o=>o.g);
/* ---------- the variant sets ---------- */
function atbMake(kind,title,vars){atbLive();const C={id:'atb'+(++ATB.n),kind,title,vars,cur:-1,S};ATB.sets.push(C);ATB.last=C.id;return C}
/* a set holds the song's own objects: when the song object was replaced (project opened, undo, redo) its sets are gone */
function atbLive(){if(ATB.sets.some(c=>c.S!==S))ATB.sets=ATB.sets.filter(c=>c.S===S);return ATB.sets}
const atbSet=id=>atbLive().find(c=>c.id===id)||null;
function atbSwitch(C,to,undo){if(!C)throw new Error('There is no variant set.');const i=to==null||to<0?-1:to;if(i>=C.vars.length)throw new Error('This set has '+C.vars.length+' variants.');if(undo!==false)pushUndo();
 if(C.cur>=0)atbRevert(C.vars[C.cur].ops);C.cur=i;if(i>=0)atbDo(C.vars[i].ops);atbRefresh(C.vars.some(v=>atbGraph(v.ops)));
 return i<0?C.title+': all variants off.':C.title+': '+atbLetter(i)+' '+C.vars[i].n+' is on.'}
function atbKeep(C,i){if(!C)throw new Error('There is no variant set.');if(!(i>=0&&i<C.vars.length))throw new Error('Pick a variant to keep.');if(C.cur!==i)atbSwitch(C,i);ATB.sets=ATB.sets.filter(x=>x!==C);atbChipsDirty();return'Kept '+atbLetter(i)+' '+C.vars[i].n+'; the others are gone.'}
function atbRemove(C){if(!C)throw new Error('There is no variant set.');if(C.cur>=0){pushUndo();atbRevert(C.vars[C.cur].ops);atbRefresh(true)}ATB.sets=ATB.sets.filter(x=>x!==C);atbChipsDirty();return'Removed the variants ('+C.title+').'}
/* build: every variant is made, measured, taken out again; then A goes on. One undo step. */
function atbFinish(kind,title,vars){const C=atbMake(kind,title,vars);pushUndo();C.cur=0;atbDo(vars[0].ops);atbRefresh(vars.some(v=>atbGraph(v.ops)));AIS.lastId=kind;return C}
function atbSummary(C,extra){return C.title+': '+C.vars.map((v,i)=>atbLetter(i)+' '+v.n+(v.note?' ('+v.note+')':'')).join(', ')+'. A is on; say “hear B”, “hear C”, “hear off”, “take B” to keep one, or use the buttons under the chat.'+(extra?' '+extra:'')}
/* ---------- question guard: questions explain, they never edit ---------- */
const ATB_DO=/\b(add|make|build|set ?up|create|put|give|write|insert|place|use|do|apply|lock|generate|drop|try|want|need|let'?s|please|can you|could you|would you)\b/;
function atbIsQuestion(s){try{if(window.AIS&&typeof AIS.ask==='function')return!!AIS.ask(s)}catch(e){}s=atbLow(s).trim();if(/\b(can|could|would) you\b|^please\b|\bfor me\b/.test(s))return false;if(/^(what|why|how|when|which|should|does|is|are|explain|tell me|teach|do i|whats|what's)\b/.test(s)&&!/^how about\b/.test(s))return true;return/\?\s*$/.test(s)&&!ATB_DO.test(s)}
/* ---------- shared readers ---------- */
function atbBarIn(s,dflt){const m=s.match(/\bbars?\s*(\d+)/)||s.match(/\bat\s+(\d+)\b/);return m?Math.max(1,+m[1]):dflt}
function atbDefaultBar(){if(S.loopRange&&S.loopRange.b>S.loopRange.a)return Math.round(AIBAR(S.loopRange.b));const b=Math.floor((+pos||0)/4)+1;return b>1?b:9}
function atbEnvAt(c,k,b){const p=c.env&&c.env[k];if(!p||!p.length)return ENVDEF[k]!=null?ENVDEF[k]:1;if(b<=p[0].b)return p[0].v;for(let i=1;i<p.length;i++)if(b<=p[i].b){const a=p[i-1],q=p[i],u=q.b===a.b?1:(b-a.b)/(q.b-a.b);return a.v+(q.v-a.v)*u}return p[p.length-1].v}
/* new envelope points for [a,b] (clip-local beats) over the clip's existing ones: edges keep the existing value so nothing jumps outside */
function atbEnvOp(c,k,a,b,mid){const old=(c.env&&c.env[k])||[],pts=old.filter(p=>p.b<a-1e-6||p.b>b+1e-6).map(p=>({...p})),va=atbEnvAt(c,k,a),vb=atbEnvAt(c,k,b);
 const add=[{b:a,v:va},...mid,{b:b,v:vb}];for(const p of add)pts.push({b:+atbClamp(p.b,0,c.len).toFixed(4),v:+atbClamp(p.v,0,1).toFixed(4)});pts.sort((x,y)=>x.b-y.b);return ATBO.env(c,k,pts)}
function atbClipsAt(t,x0,x1){return t.clips.filter(c=>c.start<x1-1e-6&&c.start+c.len>x0+1e-6)}
const ATB_SWEEP=new Set(['pad','chords','keys','lead','pluck','synth','vocal','audio','other','bass','sub']);
function atbMusic(){return S.tracks.filter(t=>t.kind!=='return'&&t.kind!=='group'&&ATB_SWEEP.has(atbRole(t)))}
function atbDrumTrack(){const sel=S.tracks.find(x=>x.id===selT);if(sel&&sel.inst&&sel.inst.preset==='drums')return sel;return S.tracks.find(x=>x.inst&&x.inst.preset==='drums')||S.tracks.find(x=>atbRole(x)==='drums')||null}
/* ======================= 1. TRANSITIONS ======================= */
const ATB_TR=[['fill',/\bfills?\b|roll|drum break/],['crash',/\bcrash|cymbal/],['reverse',/\breverse|reversed|rev tail/],['riser',/\brisers?|build.?up/],['sweep',/\bsweep|filter|low.?pass|high.?pass/],['tape',/\btape.?stops?|tape stop|vinyl stop|slow.?down/],['gap',/\bsilence|\bgap|drop.?out|\bstop\b|\bcut out|\bbreath/],['impact',/\bimpact|boom|hit\b/]];
function atbTrComps(s){const L=[];for(const[k,r]of ATB_TR)if(r.test(s))L.push(k);return L}
function atbBeatsIn(s,d){const m=s.match(/(\d+(?:\.\d+)?|half a|half|one|two|three|four|a)\s*(beats?|bars?)\b/);if(!m)return d;const w={'half a':.5,half:.5,one:1,two:2,three:3,four:4,a:1}[m[1]]??+m[1];return m[2][0]==='b'&&/^bar/.test(m[2])?w*4:w}
/* "a 2 bar fill", "half a bar fill", "one-beat roll": the fill's length in beats, else null (each style has its own) */
function atbFillIn(s){const m=s.match(/(\d+(?:\.\d+)?|half(?: a)?|one|two|a)[\s-]*(beat|bar)s?[\s-]+(?:long )?(?:drum |snare |tom )?(?:fill|roll)/);if(!m)return null;const w={'half a':.5,half:.5,one:1,two:2,a:1}[m[1]]??+m[1];return m[2]==='bar'?w*4:w}
/* one component of a variant. X = beat of the downbeat, style 0..2. Returns operations (not yet applied). */
function atbTrPart(comp,X,style,o){const ops=[],bar=Math.round(AIBAR(X)),len=o.len||1;
 if(comp==='fill'||comp==='crash'){const t=atbDrumTrack();if(!t||typeof apxPad!=='function')return{ops:[],skip:'no drum kit track'};
  if(comp==='crash'){/* the crash belongs to the new section: it goes into the drum clip that plays on the downbeat. A clip that ends there cannot play it, so
     where the place is free the crash gets a one-bar clip of its own (never over another clip). */
   const p=apxPad(t,'cr'),c=t.clips.find(x=>x.notes&&!x.mute&&x.start<=X+1e-6&&x.start+x.len>X+1e-6);
   if(c){ops.push(ATBO.addNotes(c,[{id:rid(),p,s:+(X-c.start+(c.off||0)).toFixed(4),l:1,v:.9}]));return{ops,what:'crash'}}
   if(t.clips.some(x=>x.start<X+4-1e-6&&x.start+x.len>X+1e-6))return{ops:[],skip:'no room for a crash on bar '+bar};
   ops.push(ATBO.clip(t,mkClip({start:X,len:4,name:'Crash',notes:[{id:rid(),p,s:0,l:1,v:.9}]})));return{ops,what:'crash (own clip on bar '+bar+')'}}
  const c=t.clips.find(x=>x.notes&&!x.mute&&x.start<=X-1+1e-6&&x.start+x.len>=X-1e-6);if(!c)return{ops:[],skip:'no drum clip under bar '+(bar-1)};
  /* length in beats: half a bar for the roll and the stutter, a whole bar for the tom run, or what was asked */
  const fb=atbClamp(+o.fill||[2,4,2][style],.5,8),f0=Math.max(c.start,X-fb),span=X-f0,loc=n=>n.s+c.start-(c.off||0),pads=[apxPad(t,'s'),apxPad(t,'c'),apxPad(t,'o'),apxPad(t,'t1'),apxPad(t,'t2'),apxPad(t,'t3')],
   rm=c.notes.filter(n=>loc(n)>=f0-1e-6&&loc(n)<X-1e-6&&pads.includes(n.p)),add=[];
  const n16=Math.round(span*4);for(let i=0;i<n16;i++){const s=+(f0-c.start+(c.off||0)+i*.25).toFixed(4),u=i/Math.max(1,n16-1),v=+(.45+.5*u).toFixed(3);
   if(style===0)add.push({id:rid(),p:apxPad(t,'s'),s,l:.2,v});
   else if(style===1){const part=u<.34?'t1':u<.67?'t2':'t3';add.push({id:rid(),p:apxPad(t,part),s,l:.2,v})}
   else{if(i%2===0)add.push({id:rid(),p:apxPad(t,'s'),s,l:.15,v});if(i>=n16-4){add.push({id:rid(),p:apxPad(t,'s'),s:+(s+.125).toFixed(4),l:.1,v:+(v*.8).toFixed(3)})}if(i%4===0&&!c.notes.some(n=>n.p===apxPad(t,'k')&&Math.abs(n.s-s)<.02))add.push({id:rid(),p:apxPad(t,'k'),s,l:.2,v:.8})}}
  if(rm.length)ops.push(ATBO.delNotes(c,rm));ops.push(ATBO.addNotes(c,add));return{ops,what:['snare roll','tom run','stutter'][style]+' fill ('+(span===4?'1 bar':span+' beat'+(span===1?'':'s'))+')'}}
 if(comp==='reverse'||comp==='riser'||comp==='impact'){const n=len;const o0=atbCapture(()=>{if(comp==='impact')AIT.add_fx_hit({kind:'impact',start_bar:bar,bars:1});else AIT.add_fx_hit({kind:comp==='reverse'?'reverse':'riser',start_bar:Math.max(1,bar-Math.max(1,n)),bars:Math.max(1,n)})});atbRevert(o0);return{ops:o0,what:comp==='reverse'?'reverse tail':comp==='riser'?'riser':'impact'}}
 if(comp==='sweep'){const T=atbMusic(),down=style===1,L=Math.max(1,len)*4;let n=0;for(const t of T)for(const c of atbClipsAt(t,X-L,X)){const a=Math.max(0,X-L-c.start),b=Math.min(c.len,X-c.start);if(b-a<.5)continue;n++;
   const mid=down?[{b:b-.02,v:.12}]:[{b:a+.02,v:.1},{b:b-.02,v:.92}];ops.push(atbEnvOp(c,'cut',a,b,mid));if(!down){/* back to the clip's own value on the downbeat */}}
  return{ops,what:'filter sweep '+(down?'closing':'opening')+' over '+len+' bar'+(len>1?'s':''),skip:n?null:'no clips under the sweep'}}
 if(comp==='tape'){const ts=atbClamp(o.tape||[1.5,1,2][style],.5,4);let n=0;for(const t of S.tracks){if(t.kind==='return'||t.kind==='group'||atbRole(t)==='fx')continue;for(const c of atbClipsAt(t,X-ts,X)){const a=Math.max(0,X-ts-c.start),b=Math.min(c.len,X-c.start);if(b-a<.25)continue;n++;
    ops.push(atbEnvOp(c,'vol',a,b,[{b:a+(b-a)*.35,v:atbEnvAt(c,'vol',a)*.8},{b:b-.03,v:0}]));ops.push(atbEnvOp(c,'cut',a,b,[{b:b-.03,v:.1}]))}}
  return{ops,what:'tape-stop style fade ('+ts+' beat'+(ts>1?'s':'')+')',skip:n?null:'nothing playing there'}}
 if(comp==='gap'){const g=atbClamp(o.gap||[1,.5,2][style],.25,4);let n=0;for(const t of S.tracks){if(t.kind==='return'||t.kind==='group'||atbRole(t)==='fx')continue;for(const c of atbClipsAt(t,X-g,X)){const a=Math.max(0,X-g-c.start),b=Math.min(c.len,X-c.start);if(b-a<.1)continue;n++;
    ops.push(atbEnvOp(c,'vol',a,b,[{b:Math.min(b,a+.02),v:0},{b:Math.max(a,b-.02),v:0}]))}}
  return{ops,what:'silence gap ('+g+' beat'+(g!==1?'s':'')+')',skip:n?null:'nothing playing there'}}
 return{ops:[],skip:'unknown part'}}
const ATB_TRV=[['fill','crash','reverse'],['sweep','gap'],['tape','impact']];
const ATB_TRN=['Fill, crash and reverse tail','Filter sweep and silence gap','Tape stop and impact'];
function atbTransitions(o){o=o||{};const bar=Math.max(2,+o.bar||atbDefaultBar()),X=AIB(bar),named=(o.parts||[]).filter(x=>ATB_TR.some(t=>t[0]===x));
 const combos=named.length?[0,1,2].map(i=>named):ATB_TRV,wantN=named.length?(o.variants||3):3,vars=[],skips=new Set();
 for(let i=0;i<Math.min(3,wantN);i++){const parts=combos[i],ops=[],what=[];for(const p of parts){const r=atbTrPart(p,X,named.length?i:Math.min(2,i),o);if(r.skip&&!r.ops.length){skips.add(r.skip);continue}ops.push(...r.ops);if(r.what)what.push(r.what)}
  if(!ops.length)continue;vars.push({n:named.length?(i===0?'As asked':['Variant B','Variant C'][i-1]):ATB_TRN[i],note:what.join(', '),ops})}
 if(!vars.length)throw new Error('Nothing to do at bar '+bar+(skips.size?': '+[...skips].join(', '):'')+'. Put a drum clip or other clips before it first.');
 aiPush();const C=atbFinish('atr','Transition into bar '+bar,vars);
 apxDid('Built '+vars.length+' transitions into bar '+bar,'A transition marks a section change: energy drops or rises in the last one or two bars, then the new section lands at full level on the downbeat. Three versions on the same bars let you choose by ear, not by habit.');
 aiDone();return atbSummary(C,'Everything is back at full level on the downbeat of bar '+bar+'.'+(skips.size?' Skipped: '+[...skips].join(', ')+'.':'')+(vars.some(v=>/tape/.test(v.note||''))?' (The tape stop is a fade plus a closing filter: clips have no pitch bend.)':'')+apxTeachTail())}
/* ======================= 2. BASS LOCKED TO THE KICK ======================= */
function atbKickHits(a,b){const out=new Set(),tr=S.tracks.filter(t=>t.kind==='inst'||t.kind==='audio');for(const t of tr){const r=atbRole(t);if(r!=='kick'&&!(t.inst&&t.inst.preset==='drums'))continue;const kp=r==='kick'?null:(typeof apxPad==='function'?apxPad(t,'k'):36);
  for(const c of t.clips){if(!c.notes||c.mute)continue;const k=c.len>0?c.len:0;const rep=c.start+k;for(const n of c.notes){if(kp!=null&&n.p!==kp)continue;if(n.s<(c.off||0)-1e-6||n.s>=(c.off||0)+c.len-1e-6)continue;const x=c.start+n.s-(c.off||0);if(x>=a-1e-6&&x<b-1e-6)out.add(+x.toFixed(3))}}}
 return[...out].sort((x,y)=>x-y)}
function atbKey(){try{if(typeof ACM==='object'&&ACM.key)return{root:ACM.key.root|0,minor:!!ACM.key.minor}}catch(e){}try{const k=gnxKey();return{root:k.root|0,minor:!!k.minor}}catch(e){return{root:9,minor:true}}}
function atbRootAt(x,K){const ch=Array.isArray(S.chords)?S.chords.find(c=>x>=c.b-1e-6&&x<c.b+c.l-1e-6):null;return ch&&ch.r!=null?((ch.r%12)+12)%12:K.root}
const atbBassPitch=pc=>{let p=24+pc;while(p<28)p+=12;while(p>39)p-=12;return p};
function atbBassTrack(o){let t=o.track_id!=null&&typeof aiTrack==='function'?aiTrack(o.track_id):null;if(t&&t.kind==='inst')return t;const sel=S.tracks.find(x=>x.id===selT);if(sel&&sel.kind==='inst'&&['bass','sub'].includes(atbRole(sel)))return sel;
 return S.tracks.find(x=>x.kind==='inst'&&['bass','sub'].includes(atbRole(x)))||null}
/* pit(x) = the note the bass plays at beat x; keep(x0,x1) = the old line's notes of a bar without a kick */
function atbBassLine(kind,hits,a,b,pit,keep){const out=[],bars=Math.round((b-a)/4);
 const kicksIn=(x0,x1)=>hits.filter(h=>h>=x0-1e-6&&h<x1-1e-6);
 for(let i=0;i<bars;i++){const x0=a+i*4,x1=x0+4,ks=kicksIn(x0,x1);
  if(!ks.length){const old=keep(x0,x1);if(old.length)out.push(...old);else out.push({p:pit(x0),s:x0,l:3.5});continue}
  const edges=ks.concat([x1]);
  if(kind==='gap'){/* the bass plays in the gap after each kick, not on it */
   for(let j=0;j<ks.length;j++){const g=edges[j+1]-ks[j];if(g<.75)continue;const s=ks[j]+Math.min(.5,Math.round(g*.5*4)/4),l=Math.min(g-(s-ks[j])-.05,1),p=pit(s);if(l>=.1)out.push({p:(i+j)%4===3&&p+12<=52?p+12:p,s,l})}}
  else if(kind==='hit'){/* tight: the note starts with every kick and stays short, so kick and bass start together */
   for(let j=0;j<ks.length;j++){const g=edges[j+1]-ks[j];out.push({p:pit(ks[j]),s:ks[j],l:Math.max(.1,Math.min(g*.6,.75))})}}
  else{/* push: a note a 16th before each kick, and the fifth leading into the last one */
   for(let j=0;j<ks.length;j++){const s=ks[j]-.25;if(s<x0-1e-6)continue;if(ks.some(k=>Math.abs(k-s)<.01))continue;const last=j===ks.length-1,p=pit(ks[j]);out.push({p:last&&j>0?p+7:p,s,l:.2})}
   const g0=edges[1]-ks[0];if(g0>=1)out.push({p:pit(ks[0]),s:ks[0]+.5,l:Math.min(g0-.6,.75)})}}
 return out}
const ATB_BL=[['gap','Between the kicks','Bass sits in the gaps; the kick keeps the low end on each hit.'],['hit','On the kick, tight','Every note starts with a kick and stays short.'],['push','Pushing into the kick','Notes land a 16th before each kick.']];
const atbVolDot=db=>+atbClamp(.75*Math.pow(10,db/40),0,1).toFixed(4);
/* level match by measurement: every variant is rendered alone (the bass track, before the master chain) and its loud moments (momentary loudness, 95th
   percentile) are brought to the old line's, or to the middle one when there was none. A clip Volume dot does it (at most +2.5 dB up); what is left
   above that goes into the velocities, then it is measured once more. */
async function atbBassMatch(vars,cl,t,a,b,ref){if(typeof amxLufsX!=='function'||typeof renderMix!=='function')return'';if(typeof play==='object'&&play&&play.on)return' Not level-matched: the song is playing and I do not render while it plays. Stop and ask again.';
 const e=Math.min(b,a+32),keep=S.mfx,hear=async i=>{atbDo(vars[i].ops);try{changed(false)}catch(x){}S.mfx=[];try{return amxLufsX(await renderMix(24000,a,e,0,false,t.id,false)).m}finally{S.mfx=keep;atbRevert(vars[i].ops);try{changed(false)}catch(x){}}};
 const say=x=>{try{apxProgress(x)}catch(e){}},m=[];for(let i=0;i<vars.length;i++){say('Matching the level… '+atbLetter(i)+' of '+atbLetter(vars.length-1));m.push(await hear(i))}
 if(m.some(x=>!(x>-60)))return'';const srt=m.slice().sort((x,y)=>x-y),tgt=ref!=null&&ref>-60?ref:srt[Math.floor(srt.length/2)],set=(i,d)=>{const v=atbVolDot(d);cl[i].env={vol:[{b:0,v},{b:cl[i].len,v}]};cl[i].atbDb=d};let worst=0;
 for(let i=0;i<vars.length;i++){let d=tgt-m[i];if(d>2.4){const k=Math.pow(10,(d-1.5)/20);for(const n of cl[i].notes)n.v=+atbClamp(n.v*k,.05,1).toFixed(3);const m2=await hear(i);if(m2>-60){m[i]=m2;d=tgt-m2}}
  set(i,atbClamp(d,-18,2.5));worst=Math.max(worst,Math.abs(d-atbClamp(d,-18,2.5)))}
 return' Level-matched by measurement: the loud moments of every variant sit at '+(Math.round(tgt*10)/10).toFixed(1)+' LUFS on the bass track'+(ref!=null&&ref>-60?', where the old line was':'')+(worst>.5?' (within '+(Math.round(worst*10)/10).toFixed(1)+' LU: a clip Volume dot lifts at most 2.5 dB)':'')+'.'}
async function atbBass(o){o=o||{};const L=S.loopRange&&S.loopRange.b>S.loopRange.a?S.loopRange:null;let a=o.start_bar?AIB(o.start_bar):L?L.a:0,bars=Math.max(1,Math.min(32,+o.bars||(L?Math.round((L.b-L.a)/4):8))),b=a+bars*4;a=Math.floor(a/4+1e-6)*4;
 let t=atbBassTrack(o),over=[];const made=!t;
 /* never over another clip: the bass clips under the range are swapped out whole while a variant is on, so the range grows to their edges */
 if(t)for(let k=0;k<8;k++){over=t.clips.filter(x=>x.start<b-1e-6&&x.start+x.len>a+1e-6);const a2=Math.min(a,...over.map(x=>Math.floor(x.start/4+1e-6)*4)),b2=Math.max(b,...over.map(x=>Math.ceil((x.start+x.len)/4-1e-6)*4));if(a2===a&&b2===b)break;a=a2;b=b2}
 bars=Math.round((b-a)/4);if(bars>128)throw new Error('The bass clips under that range are '+bars+' bars long. Set the loop over the part to lock (or split the clip) and ask again.');
 const hits=atbKickHits(a,b);if(hits.length<2)throw new Error('I need a kick pattern to lock to: no kick hits found in bars '+Math.round(AIBAR(a))+'-'+Math.round(AIBAR(b)-1)+'. Write drums first (“write house drums”), or select the loop.');
 const K=atbKey(),old=[];for(const c of over)if(c.notes&&!c.mute)for(const n of c.notes){if(n.s<(c.off||0)-1e-6||n.s>=(c.off||0)+c.len-1e-6)continue;old.push({x:c.start+n.s-(c.off||0),p:n.p,l:n.l,v:n.v==null?.8:n.v})}old.sort((x,y)=>x.x-y.x||x.p-y.p);
 /* the notes come from the bass line that is there (the note sounding at that beat, else the last one before it in the bar, else the bar's first); without one, the roots of the chord track, else the key */
 const pit=x=>{if(old.length){const x0=Math.floor(x/4+1e-6)*4;let on=null,bef=null,first=null;for(const n of old){if(n.x<x0-1e-6||n.x>=x0+4-1e-6)continue;if(!first)first=n;if(n.x<=x+1e-6){bef=n;if(n.x+Math.max(n.l,.25)>x+1e-6&&!on)on=n}}const n=on||bef||first;if(n)return n.p}return atbBassPitch(atbRootAt(x,K))};
 const keep=(x0,x1)=>old.filter(n=>n.x>=x0-1e-6&&n.x<x1-1e-6).map(n=>({p:n.p,s:n.x,l:n.l}));
 let ref=null;if(old.length&&typeof amxLufsX==='function'&&!(typeof play==='object'&&play&&play.on)){const km=S.mfx;S.mfx=[];try{ref=amxLufsX(await renderMix(24000,a,Math.min(b,a+32),0,false,t.id,false)).m}catch(e){}finally{S.mfx=km}}
 if(made){t=mkTrack('inst',PRESETS.bass?'bass':'keys','Bass')}
 aiPush();let kinds=ATB_BL.filter(x=>!o.kinds||!o.kinds.length||o.kinds.includes(x[0]));if(!kinds.length)kinds=ATB_BL;
 const vars=[],cl=[];for(const[k,n,why]of kinds){const raw=atbBassLine(k,hits,a,b,pit,keep);
  const c=mkClip({start:a,len:b-a,name:'Bass lock '+atbLetter(vars.length),notes:raw.map(x=>({id:rid(),p:x.p,s:+(x.s-a).toFixed(4),l:+x.l.toFixed(4),v:.8}))});
  const ops=[];if(made)ops.push(ATBO.track(t));for(const x of over)ops.push(ATBO.unclip(t,x));ops.push(ATBO.clip(t,c));cl.push(c);vars.push({n,note:why,ops})}
 if(made)S.tracks.push(t);let lm='';try{lm=await atbBassMatch(vars,cl,t,a,b,ref)}catch(e){console.warn('AudioLab ATB',e)}if(made)S.tracks=S.tracks.filter(x=>x!==t);
 const C=atbFinish('abl','Bass locked to the kick',vars);
 try{selT=t.id}catch(e){}
 const src=old.length?'the bass line that was there':Array.isArray(S.chords)&&S.chords.length?'the chord track':'the key';
 apxDid('Wrote a bass line locked to the kick on '+t.name,'Kick and bass fight for the same low frequencies, so the bass is placed against the kick pattern: in its gaps, together with it, or leading into it. The notes follow '+src+'.');
 aiDone();return atbSummary(C,'Kick hits found: '+hits.length+' in '+bars+' bars; notes from '+(old.length?'your bass line (same notes, new rhythm)':Array.isArray(S.chords)&&S.chords.length?'the chord track':'the key ('+(['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'][K.root])+(K.minor?' minor':' major')+')')+(made?'; new Bass track':'; on '+t.name+(over.length?', whose '+(over.length>1?over.length+' clips':'clip')+' in bars '+Math.round(AIBAR(a))+'-'+Math.round(AIBAR(b)-1)+' '+(over.length>1?'are':'is')+' swapped out while a variant is on and back with “hear off”':''))+'.'+lm+' If the lows still clash, say “sidechain the bass to the kick”.'+apxTeachTail())}
/* ======================= 3. VARIATION MAKER ======================= */
function atbSourceClip(){const hit=(t,c)=>c&&c.notes&&c.notes.length?{t,c}:null;try{const P=typeof acmPrClip==='function'?acmPrClip():null;if(P&&P.c&&P.c.notes&&P.c.notes.length)return{t:P.t,c:P.c}}catch(e){}
 for(const t of S.tracks){const c=t.clips.find(x=>x.id===selC);if(c){const h=hit(t,c);if(h)return h}}
 const t=S.tracks.find(x=>x.id===selT);if(t&&t.clips){const L=S.loopRange,cs=t.clips.filter(c=>c.notes&&c.notes.length&&(!L||(c.start<L.b&&c.start+c.len>L.a)));if(cs.length)return{t,c:cs[0]}}return null}
function atbMeanV(ns){return ns.length?ns.reduce((s,n)=>s+(n.v==null?.8:n.v),0)/ns.length:.8}
const atbRid=()=>typeof rid==='function'?rid():Math.random().toString(36).slice(2,8);
function atbGroups(ns){const g=[];for(const n of ns){const l=g[g.length-1];if(l&&Math.abs(l[0].s-n.s)<.03)l.push(n);else g.push([n])}return g}
function atbVar(kind,c,rnd){const src=c.notes.slice().sort((a,b)=>a.s-b.s||a.p-b.p).map(n=>({...n})),out=[];
 if(kind==='rhythm'){/* off-beat 8ths push early, some on-beat notes lag, bar downbeats stay */
  for(const n of src){const f=((n.s%1)+1)%1,bar=n.s%4;let s=n.s;if(Math.abs(bar)<.02||Math.abs(bar-4)<.02){}else if(Math.abs(f-.5)<.02)s-=.25;else if(f<.02&&rnd()<.4)s+=.25;out.push({...n,id:atbRid(),s:+Math.max(0,s).toFixed(4)})}
  return out}
 if(kind==='invert'){const G=atbGroups(src);if(G.some(g=>g.length>=3)){let bi=0;for(const g of G){const bar=Math.floor(g[0].s/4);if(g.length>=3){const k=1+((bar)%2),srt=g.slice().sort((a,b)=>a.p-b.p);srt.forEach((n,i)=>out.push({...n,id:atbRid(),p:i<k?n.p+12:n.p}))}else g.forEach(n=>out.push({...n,id:atbRid()}))}return out}
  /* a line: mirror the contour around its middle, snapped to the notes it already uses */
  const pcs=[...new Set(src.map(n=>((n.p%12)+12)%12))],mid=(Math.max(...src.map(n=>n.p))+Math.min(...src.map(n=>n.p)))/2;
  for(const n of src){let p=Math.round(2*mid-n.p),best=p,d=99;for(let q=p-6;q<=p+6;q++){if(!pcs.includes(((q%12)+12)%12))continue;const e=Math.abs(q-p);if(e<d){d=e;best=q}}out.push({...n,id:atbRid(),p:atbClamp(best,12,108)})}return out}
 /* octave and fewer: second half of each bar an octave up, the quietest off-beat notes dropped */
 const drop=new Set();const cand=src.filter(n=>Math.abs(n.s%1)>.02&&(n.v==null?.8:n.v)<=Math.max(...src.map(x=>x.v||.8))*.95).sort((a,b)=>(a.v||.8)-(b.v||.8));for(let i=0;i<Math.floor(src.length*.25)&&i<cand.length;i++)drop.add(cand[i]);
 for(const n of src){if(drop.has(n))continue;const bp=n.s%4,up=bp>=2&&n.p+12<=96;out.push({...n,id:atbRid(),p:up?n.p+12:n.p})}return out}
/* after a shift two notes of one pitch can land on each other: the double goes, an overlap is cut short */
function atbTidy(ns){ns.sort((a,b)=>a.p-b.p||a.s-b.s);const out=[];for(const n of ns){const l=out[out.length-1];if(l&&l.p===n.p){if(Math.abs(l.s-n.s)<.01)continue;if(l.s+l.l>n.s-.01)l.l=+Math.max(.05,n.s-l.s-.01).toFixed(4)}out.push(n)}return out.sort((a,b)=>a.s-b.s||a.p-b.p)}
/* drums: a pitch is a pad, so nothing is moved to another note. Ghost notes, a thinner pattern, a turnaround in the last beat. */
const atbIsDrums=t=>!!(t&&(t.inst&&t.inst.preset==='drums'||['drums','kick','snare','hats','perc'].includes(atbRole(t))));
function atbDrumVar(kind,t,c){const kit=t.inst&&t.inst.preset==='drums'&&typeof apxPad==='function',src=c.notes.slice().sort((a,b)=>a.s-b.s||a.p-b.p).map(n=>({...n,id:atbRid()})),o0=c.off||0,end=o0+c.len,cnt={};for(const n of src)cnt[n.p]=(cnt[n.p]||0)+1;
 const busy=+Object.keys(cnt).sort((a,b)=>cnt[b]-cnt[a])[0],sn=kit?apxPad(t,'s'):null,ch=kit?apxPad(t,'h'):null,oh=kit?apxPad(t,'o'):null,kk=kit?apxPad(t,'k'):null,free=(p,s)=>!src.some(n=>n.p===p&&Math.abs(n.s-s)<.05);
 if(kind==='dghost'){const out=src.slice();
  if(kit&&cnt[sn]){for(const n of src)if(n.p===sn){for(const d of[-.25,.75]){const s=+(n.s+d).toFixed(4);if(s>=o0-1e-6&&s<end-1e-6&&free(sn,s)&&free(kk,s))out.push({id:atbRid(),p:sn,s,l:.1,v:.28})}}
   /* an open hat on the last off-beat of every second bar, in place of the closed one */
   if(cnt[ch]&&oh!==ch)for(let x=o0+4;x<end+1e-6;x+=8){const s=x+3.5;const h=out.find(n=>n.p===ch&&Math.abs(n.s-s)<.05);if(h){h.p=oh;h.l=.4}}}
  else for(const n of out){const f=((n.s%1)+1)%1;n.v=+atbClamp((n.v==null?.8:n.v)*(f<.02?1.1:Math.abs(f-.5)<.02?.8:.55),.05,1).toFixed(3)}/* one sound: accents on the beat, ghosts between */
  return out}
 if(kind==='dthin'){/* every second hit of the busiest pad goes (never a bar's first), the rest stays */let k=0;return src.filter(n=>{if(n.p!==busy)return true;const first=Math.abs(((n.s-o0)%4+4)%4)<.02;k++;return first||k%2===1})}
 /* turnaround: the last beat gets busier, everything before it stays */
 const x1=end,x0=Math.max(o0,x1-1),out=src.filter(n=>!(n.s>=x0-1e-6&&kit&&(n.p===ch||n.p===oh)));
 if(kit){for(let i=0;i<4;i++){const s=+(x0+i*.25).toFixed(4);if(free(sn,s))out.push({id:atbRid(),p:sn,s,l:.15,v:+(.5+.14*i).toFixed(3)})}const s=+(x0+.5).toFixed(4);if(free(kk,s)&&cnt[kk])out.push({id:atbRid(),p:kk,s,l:.2,v:.8})}
 else{for(const n of src)if(n.s>=x0-1e-6){const s=+(n.s+.25).toFixed(4);if(s<x1-1e-6&&free(n.p,s))out.push({...n,id:atbRid(),s,v:+atbClamp((n.v==null?.8:n.v)*.75,.05,1).toFixed(3)})}}
 return out.sort((a,b)=>a.s-b.s||a.p-b.p)}
const ATB_DV=[['dghost','Ghost notes','Quiet snares around the backbeat and an open hat every second bar (one sound: accents on the beat, ghosts between).'],['dthin','Thinner','Every second hit of the busiest part is taken out; the bar starts stay.'],['dturn','Turnaround','The last beat gets busier; everything before it stays.']];
const ATB_VM=[['rhythm','Rhythm shift','Off-beats push early, a few beats lag; same notes.'],['invert','Inversion','Chords turn over; a line is mirrored inside its own notes.'],['octave','Octave and fewer notes','Second half of each bar up an octave, a quarter of the quiet off-beat notes removed.']];
function atbVariation(o){o=o||{};const src=o.src||atbSourceClip();if(!src)throw new Error('Select a MIDI clip (or open it in the piano roll) and I will make a B version of it.');const{t,c}=src;if(!c.notes||!c.notes.length)throw new Error('That clip has no notes. Variations work on MIDI clips.');
 const dr=atbIsDrums(t),VM=dr?ATB_DV:ATB_VM;let kinds=VM.filter(x=>!o.kinds||!o.kinds.length||o.kinds.includes(x[0]));if(!kinds.length)kinds=VM;const rnd=apxRnd(((o.seed|0)||1)*131+Math.round(c.len)),mv=atbMeanV(c.notes);
 /* where B goes: right after the clip on its track when free, else on a new track below */
 const start=+(c.start+c.len).toFixed(4),busy=t.clips.some(x=>x!==c&&x.start<start+c.len-1e-6&&x.start+x.len>start+1e-6);let t2=t,made=false;
 if(busy){t2=mkTrack('inst',t.inst&&t.inst.preset||'keys',t.name+' B');if(t.inst)t2.inst=atbClone(t.inst);made=true}
 aiPush();const vars=[];
 for(const[k,n,why]of kinds){let ns=dr?atbDrumVar(k,t,c):atbTidy(atbVar(k,c,rnd));const m=atbMeanV(ns);if(m>0&&!dr)ns=ns.map(x=>({...x,v:+atbClamp((x.v==null?.8:x.v)*mv/m,.05,1).toFixed(3)}));
  const nc=mkClip({start,len:c.len,name:(c.name||t.name)+' B ('+k+')',notes:ns});const ops=[];if(made)ops.push(ATBO.track(t2));ops.push(ATBO.clip(t2,nc));vars.push({n,note:why+' '+ns.length+' of '+c.notes.length+' notes.',ops})}
 const C=atbFinish('avm','B version of '+(c.name||t.name),vars);
 apxDid('Made a B version of '+(c.name||t.name),'A loop that repeats unchanged for 16 bars stops being heard after about 4. A B version keeps the same notes and the same feel, so it still belongs, but moves the rhythm, the voicing or the octave.');
 aiDone();return atbSummary(C,'B goes at bar '+Math.round(AIBAR(start))+', right after the original'+(made?' (on a new track, the place was taken)':'')+'. '+(dr?'It is a drum clip, so no hit is moved to another pad: the variants change which hits play and how hard.':'The average velocity is kept the same.')+apxTeachTail())}
/* ======================= 4. SHARED SPACES ======================= */
const ATB_REVFX=/reverb|hall|conv|room|plate|space|verb/;
function atbSpaceRet(tag,type,name,make){let r=S.tracks.find(t=>t.kind==='return'&&t.atb===tag);if(r)return{r,made:false};const pu=pushUndo,to=typeof toast==='function'?toast:null;pushUndo=()=>{};if(to)toast=()=>{};try{r=retNew(type)}finally{pushUndo=pu;if(to)toast=to}
 r.name=name;r.atb=tag;if(r.fx[0]){r.fx[0].p.mix=100;if(make)make(r.fx[0].p)}return{r,made:true}}
/* the send each role gets: [room, hall, echo] (fraction of the track's level); kick and bass stay dry */
const ATB_SEND={kick:[0,0,0],sub:[0,0,0],bass:[0,0,0],snare:[.22,.1,0],drums:[.12,.05,0],hats:[.08,0,0],perc:[.14,.06,.06],vocal:[.08,.22,.2],lead:[.08,.18,.18],pluck:[.1,.16,.12],pad:[.05,.26,.04],chords:[.08,.22,.08],keys:[.1,.2,.1],synth:[.08,.18,.1],fx:[0,.28,.12],audio:[.1,.16,.08],other:[.08,.14,.08]};
/* variants: decay in beats [room, hall], pre-delay as a note fraction of a beat, echo as a note value in beats */
const ATB_SP=[{n:'Tight and clean',room:.75,hall:4,pre:[1/16,1/8],echo:1,fb:30},{n:'Roomy',room:1.5,hall:6,pre:[1/16,1/8],echo:.75,fb:38},{n:'Big and slow',room:2,hall:10,pre:[1/8,1/4],echo:1.5,fb:42}];
/* wet match by measurement: the mix is rendered dry and with each variant (8 bars, before the master chain); what a variant adds (its power over the dry
   mix) is brought to the quietest variant's with the faders of the returns, so a longer tail is not also a louder one. */
async function atbSpaceMatch(vars,rets,tracks){if(typeof amxLufsX!=='function'||typeof amxWindow!=='function'||typeof renderMix!=='function')return'';if(typeof play==='object'&&play&&play.on)return' Not level-matched by measurement: the song is playing and I do not render while it plays. Stop and ask again.';
 const W=amxWindow(8),keep=S.mfx,say=x=>{try{apxProgress(x)}catch(e){}},hear=async ops=>{atbDo(ops);try{changed(false);syncGraph()}catch(e){}S.mfx=[];try{return Math.pow(10,amxLufsX(await renderMix(24000,W.b0,W.b1,0,false,null,false)).i/10)}finally{S.mfx=keep;atbRevert(ops);try{changed(false)}catch(e){}}};
 const dryOps=[];for(const t of tracks)for(const x of rets)dryOps.push(ATBO.prop(t.sends,x.r.id,0));say('Listening to the mix without the spaces…');const d=await hear(dryOps);if(!(d>1e-7))return'';
 const w=[];for(let i=0;i<vars.length;i++){say('Matching the spaces… '+atbLetter(i)+' of '+atbLetter(vars.length-1));w.push(await hear(vars[i].ops)-d)}
 if(w.some(x=>!(x>d*.003)))return' The spaces add too little to this mix to measure, so the variants are matched by their decay only.';
 const lo=Math.min(...w);let far=0;vars.forEach((v,i)=>{const g=10*Math.log10(lo/w[i]);far=Math.max(far,-g);if(g<-.1)for(const x of rets)v.ops.push(ATBO.prop(x.r,'vol',+atbClamp(x.r.vol*Math.pow(10,g/20),0,1).toFixed(3)))});
 return' Level-matched by measurement: every variant adds the same amount of space to the mix ('+(10*Math.log10(1+lo/d)).toFixed(1)+' LU over the dry mix; the return faders take up to '+far.toFixed(1)+' dB).'}
async function atbSpaces(o){o=o||{};const bs=atbBeatS(),want=o.two?2:3,tracks=S.tracks.filter(t=>t.kind!=='return'&&t.kind!=='group');if(!tracks.length)throw new Error('There are no tracks to send anywhere yet.');aiPush();
 const room=atbSpaceRet('room','reverb','Room',p=>Object.assign(p,{decay:.6,predelay:15,damp:7000,lowcut:200})),hall=want>2||o.two?atbSpaceRet('hall','reverb','Hall',p=>Object.assign(p,{decay:3,predelay:30,damp:5500,lowcut:300})):null,echo=atbSpaceRet('echo','delay','Echo',p=>Object.assign(p,{time:bs*.75,feedback:35,lowcut:350,highcut:5500}));
 const rets=[{r:room.r,i:0,f:room.r.fx[0]},...(hall?[{r:hall.r,i:1,f:hall.r.fx[0]}]:[]),{r:echo.r,i:2,f:echo.r.fx[0]}].filter(x=>x.f);
 if(!room.made&&!echo.made&&(!hall||!hall.made)){}
 const per=tracks.filter(t=>ATB_REVFX.test(t.fx.map(f=>f.type).join(' '))),replace=!!o.replace&&per.length,ref=ATB_SP[0];
 const sc=(i,V)=>{const dRef=i===0?ref.room:ref.hall,d=i===0?V.room:V.hall;return atbClamp(Math.sqrt(dRef/d),.55,1.3)};
 const vars=ATB_SP.map((V,vi)=>{const ops=[],lines=[];
  for(const x of rets){const p=x.f.p;if(x.i===0){ops.push(ATBO.prop(p,'decay',+atbClamp(V.room*bs,.3,8).toFixed(3)));ops.push(ATBO.prop(p,'predelay',+atbClamp(V.pre[0]*bs*1000,0,200).toFixed(1)))}
   else if(x.i===1){ops.push(ATBO.prop(p,'decay',+atbClamp(V.hall*bs,.3,8).toFixed(3)));ops.push(ATBO.prop(p,'predelay',+atbClamp(V.pre[1]*bs*1000,0,200).toFixed(1)))}
   else{ops.push(ATBO.prop(p,'time',+atbClamp(V.echo*bs,.02,2).toFixed(3)));ops.push(ATBO.prop(p,'feedback',V.fb))}}
  for(const t of tracks){const S0=ATB_SEND[atbRole(t)]||ATB_SEND.other;t.sends=t.sends||{};for(const x of rets){const base=S0[x.i]||0,lv=x.i===2?base:+atbClamp(base*sc(x.i,V),0,1).toFixed(3);if(typeof mxSendOk==='function'&&!mxSendOk(t,x.r.id))continue;ops.push(ATBO.prop(t.sends,x.r.id,lv))}}
  if(replace)for(const t of per)for(const f of t.fx)if(ATB_REVFX.test(f.type))ops.push(ATBO.prop(f,'on',false));
  return{n:V.n,note:'room '+(V.room)+' beat'+(V.room>1?'s':'')+', hall '+(V.hall/4)+' bar'+(V.hall>4?'s':'')+', echo '+(V.echo===.75?'dotted 8th':V.echo===1?'quarter':'dotted quarter'),ops}});
 const mine=S.tracks.filter(t=>t.kind==='return'&&!t.atb&&t.fx.some(f=>ATB_REVFX.test(f.type)||/delay|echo/.test(f.type)));
 let lm='';try{lm=await atbSpaceMatch(vars,rets,tracks)}catch(e){console.warn('AudioLab ATB',e)}
 const C=atbFinish('asp','Shared spaces',vars);
 apxDid('Set up shared spaces: Room'+(hall?', Hall':'')+' and Echo','One reverb on a return for the whole mix is one place for the sound to be, so the parts sit together and the mix stays clear. Tails timed to the tempo end before the next hit, and a short pre-delay keeps the dry sound in front.');
 aiDone();const ms=n=>Math.round(n*bs*1000);
 return atbSummary(C,'Returns: Room'+(room.made?' (new)':'')+(hall?', Hall'+(hall.made?' (new)':''):'')+', Echo'+(echo.made?' (new)':'')+' at '+S.bpm+' BPM (1 beat = '+ms(1)+' ms). Kick and bass stay dry. Longer tails get lower sends.'+lm+(mine.length?' You already have '+(mine.length>1?mine.length+' returns':'a return')+' with a reverb or delay ('+mine.slice(0,3).map(t=>t.name).join(', ')+'): '+(mine.length>1?'their':'its')+' sends are untouched, so check the spaces do not double.':'')+(per.length?(replace?' '+per.length+' per-track reverb'+(per.length>1?'s are':' is')+' bypassed while a variant is on.':' '+per.length+' track'+(per.length>1?'s have':' has')+' their own reverb: say “replace the reverbs on every track” and I bypass them.'):'')+apxTeachTail())}
/* ======================= rules ======================= */
const ATB_EXPLAIN={atr:'A transition tells the listener a new section is coming: take energy away (a gap, a closing filter) or add it (fill, riser, reverse tail) in the last one or two bars, then land everything at full level on the downbeat. Say, for example, “add a transition into bar 17” or “tape stop and a fill at bar 33”.',
 abl:'A bass locked to the kick plays against its pattern so the two never fight for the same low frequencies: in the gaps after each kick, together with it (short), or leading into it. Say “lock the bass to the kick”.',
 avm:'A B version keeps the notes and feel but moves the rhythm, turns the chords over, or lifts a half-bar an octave with fewer notes, so 16 bars do not repeat. Select the clip and say “make a B version”.',
 asp:'Two or three shared returns (a short room, a hall, a tempo-timed echo) instead of a reverb on every track: the parts sit in one space, the mix stays clear and the CPU stays low. Say “set up shared spaces”.'};
function atbSetFor(s,kind){const m=s.match(/\b(?:hear|play|show|take|keep|use|variant|version)\s*([a-d])\b/);const C=atbSet(ATB.last)||[...ATB.sets].reverse().find(c=>!kind||c.kind===kind);return{C,i:m?m[1].charCodeAt(0)-97:null}}
function atbRule(q){if(!ATB.on)return null;const s=atbLow(q).trim();if(!s)return null;atbLive();
 /* A/B in words: "hear B", "hear off", "take B" (keep), "undo the variants" */
 if(ATB.sets.length){let m=s.match(/^(?:please )?(?:hear|play|audition|show me)\s+(?:variant |version )?([a-d])\b/);if(m){const C=atbSet(ATB.last)||ATB.sets[ATB.sets.length-1];return atbSwitch(C,m[1].charCodeAt(0)-97)}
  if(/^(?:please )?(?:hear|play) (?:it )?(?:off|dry|without)\b/.test(s)){return atbSwitch(atbSet(ATB.last)||ATB.sets[ATB.sets.length-1],-1)}
  m=s.match(/^(?:please )?(?:take|keep|i(?:'ll| will)? take|go with)\s+(?:variant |version )?([a-d])\b/);if(m){const C=atbSet(ATB.last)||ATB.sets[ATB.sets.length-1];return atbKeep(C,m[1].charCodeAt(0)-97)}
  if(/^(?:remove|undo|discard|clear) (?:the |all )?(?:variants?|transitions?|variations?)\b/.test(s))return atbRemove(atbSet(ATB.last)||ATB.sets[ATB.sets.length-1])}
 const FL=/\bfills?\b/.test(s)&&!/\bno fills?\b|without (?:a |any )?fills?|fills? off/.test(s)&&/\b(?:add|put|insert|place|need|want|give me)\b.*\bfills?\b|\bfills? (?:at|into|before)\b/.test(s)&&!/\b(?:beat|drums|write|trap|house|techno|dnb|hip.?hop)\b/.test(s),
  /* review ASR2: only sentences that ask for a transition. "put the chords into bar 9" and "give the kick more impact" are other work. */
  T=FL||/\btransitions?\b|reverse (?:tail|cymbal)|tape.?stop|filter sweep|silence gap|section change|\bturnaround|\b(?:risers?|impact|crash|sweep|gap)\b.*\b(?:into|before|at|on) (?:bar \d+|the (?:drop|chorus|break|verse))|\b(?:add|build|make|need|want|put|give me|create)\b.*\b(?:before|into) the drop/.test(s)&&!/\bsidechain|\bduck|\bglue\b/.test(s),
  /* a bass LINE against the kick: locking, following, a line or notes. "the bass clashes with the kick" and "carve the bass to fit the kick" are mixing. */
  B=/\block(?:ed|ing|s)?\b.*\bbass\b|\bbass\b.*\block(?:ed|s)?\b.*\bkick\b|\bbass ?line\b.*\bkick\b|\bkick\b.*\bbass ?line\b|\bbass\b.*\bkick pattern|\bbass\b.*\b(?:follow\w*|groov\w* (?:with|to)|play\w* (?:with|around|against|off))\b.*\bkick\b|\b(?:tie|tighten)\b.*\bbass\b.*\b(?:to|with)\b.*\bkick\b|\b(?:write|make|build|create|generate|give me)\b.*\bbass\b.*\b(?:fit\w*|match\w*|around|against|with)\b.*\bkick\b/.test(s)&&!/\bsidechain|\bduck|\bpump|\bphase|\bpolarity|\beq\b|\bcarv|\bclash|\bfight|\bmud|\bmask|\bmake room|\blevels?\b|\bvolume|\bloud|\bglue\b/.test(s),
  V=/\b(b version|b-version|b section|variation|variations|vary|varied|a variant|so (?:the )?\d+ bars? (?:do ?n[o']?t|don'?t) repeat|not repeat|stop repeating|alternate (?:version|take)|second version)\b/.test(s)&&!/\bsidechain|\bduck|\bvelocit|\bhumani[sz]|\bswing\b|\btiming\b|\bglue\b/.test(s)
   /* review ASR: a bare "another variation" right after a drum groove is the drum skill's next take (its chip), not a B version */
   &&!(window.AIS&&AIS.lastId==='drums'&&/^\s*(another|one more|different|new) variation\s*$/i.test(s)),
  P=/\b(?:how many|which|what) (?:reverbs?|delays?|spaces?) (?:should|do i need|to use|would you|are best)\b|\bshared (?:spaces?|reverbs?|rooms?)|\breverb (?:design|bus|returns?)|\b(?:two|2|three|3) (?:shared )?(?:reverbs?|spaces)\b|\breverb and delay design|\bspaces?\b.*\b(?:tempo|timed|return)|(?:one|a) reverb (?:for|on) (?:everything|all|the mix)|instead of (?:a )?reverb on every|replace the reverbs?|reverbs? (?:on|for) every track|set up (?:the )?(?:reverbs?|reverb and delay)/.test(s);
 if(!(T||B||V||P))return null;const kind=P?'asp':B?'abl':V?'avm':'atr';
 if(atbIsQuestion(s))return ATB_EXPLAIN[kind];
 try{
  const late=p=>p&&typeof p.then==='function'?p.catch(e=>'I could not do that: '+(e&&e.message||e)):p;
  if(P)return late(atbSpaces({two:/\b(two|2)\b/.test(s)&&!/\b(three|3)\b/.test(s),replace:/\b(replace|instead of|remove|clean up|consolidate|bypass|every track|each track)\b/.test(s)}));
  if(B){const kinds=ATB_BL.filter(x=>new RegExp('\\b('+({gap:'gap|between|offbeat|off-beat',hit:'on the kick|with the kick|tight|unison',push:'push|anticipat|leading|into the kick'})[x[0]]+')').test(s)).map(x=>x[0]);return late(atbBass({kinds,bars:(s.match(/(\d+)\s*bars?/)||[])[1],start_bar:(s.match(/\bfrom bar\s*(\d+)/)||[])[1]}))}
  if(V){const kinds=ATB_VM.filter(x=>({rhythm:/shift|rhythm|syncop/,invert:/invert|inversion|voicing/,octave:/octave|fewer|thinner|sparser|less notes/})[x[0]].test(s)).map(x=>x[0]);return atbVariation({kinds,seed:/another|again|different/.test(s)?2:1})}
  const parts=atbTrComps(s);return atbTransitions({bar:atbBarIn(s,null),parts,len:/\b(2|two)\s*bars?\b/.test(s)?2:1,gap:/\bhalf a beat\b/.test(s)?.5:null,fill:atbFillIn(s),tape:/\btape/.test(s)?atbBeatsIn(s.replace(/.*tape.?stop\s*/,''),null):null})
 }catch(e){return'I could not do that: '+(e&&e.message||e)}}
/* ---------- tools ---------- */
const atbToolRes=r=>r;
function atbToolTr(o){o=o||{};return atbTransitions({bar:o.bar,parts:o.parts||[],len:o.bars_before||1,variants:o.variants,gap:o.gap_beats,tape:o.tape_beats,fill:o.fill_beats})}
function atbToolBass(o){o=o||{};return atbBass({track_id:o.track_id,bars:o.bars,start_bar:o.start_bar,kinds:o.kinds||[]})}
function atbToolVar(o){o=o||{};let src=null;if(o.clip_id){for(const t of S.tracks){const c=t.clips.find(x=>x.id===o.clip_id);if(c){src={t,c};break}}if(!src)throw new Error('Unknown clip '+o.clip_id)}return atbVariation({src,kinds:o.kinds||[],seed:o.seed})}
function atbToolSp(o){o=o||{};return atbSpaces({two:o.shared_spaces===2,replace:!!o.replace_track_reverbs})}
function atbToolSet(o){o=o||{};const C=o.set?atbSet(o.set):(atbSet(ATB.last)||ATB.sets[ATB.sets.length-1]);if(!C&&ATB.sets.length===0)return'There are no variants to switch.';if(!C)throw new Error('Unknown set');
 if(o.remove)return atbRemove(C);if(o.keep!=null&&o.keep!=='')return atbKeep(C,String(o.keep).toLowerCase().charCodeAt(0)-97);if(o.off)return atbSwitch(C,-1);if(o.pick!=null&&o.pick!=='')return atbSwitch(C,String(o.pick).toLowerCase().charCodeAt(0)-97);
 return C.title+': '+C.vars.map((v,i)=>atbLetter(i)+' '+v.n+(i===C.cur?' (on)':'')).join(', ')}
function atbSongExtra(){return ATB.sets.map(C=>({id:C.id,title:C.title,on:C.cur>=0?atbLetter(C.cur):'off',variants:C.vars.map((v,i)=>atbLetter(i)+' '+v.n)}))}
/* ---------- chips under the chat ---------- */
function atbChipsDirty(){try{const q=document.querySelector('#aip .aiq');if(q){q.dataset.ais='';if(typeof aisChips==='function')aisChips()}}catch(e){}}
function atbChipRow(){const q=document.querySelector('#aip .aiq');if(!q)return;q.querySelectorAll('.atbB').forEach(b=>b.remove());const C=atbSet(ATB.last);if(!C)return;
 const mk=(t,a,on)=>{const b=document.createElement('button');b.type='button';b.className='atbB'+(on?' on':'');b.dataset.atb=a;b.textContent=t;return b},L=[];
 C.vars.forEach((v,i)=>L.push(mk(atbLetter(i)+' '+v.n,'p'+i,C.cur===i)));L.push(mk('Off','p-1',C.cur<0));if(C.cur>=0&&C.vars.length>1)L.push(mk('Keep '+atbLetter(C.cur),'k'+C.cur));L.reverse().forEach(b=>q.prepend(b))}
if(ATB.on){
 if(!document.getElementById('atbCss')){const st=document.createElement('style');st.id='atbCss';st.textContent='#aip .aiq .atbB{border-color:rgba(124,200,255,.45)}#aip .aiq .atbB.on{background:rgba(124,200,255,.2);border-color:#7cc8ff;color:#fff}';document.head.appendChild(st)}
 document.addEventListener('click',e=>{const b=e.target&&e.target.closest&&e.target.closest('#aip .atbB');if(!b)return;e.preventDefault();e.stopPropagation();const C=atbSet(ATB.last);if(!C)return;const a=b.dataset.atb;let r;
  try{r=a[0]==='k'?atbKeep(C,+a.slice(1)):atbSwitch(C,+a.slice(1))}catch(err){r=String(err&&err.message||err)}try{AI.msgs.push({r:'a',t:r,acts:[]});aiRender()}catch(err){}},true);
 if(typeof aisChips==='function'){const _c=aisChips;aisChips=function(){const r=_c.apply(this,arguments);try{atbChipRow()}catch(e){}return r}}
 /* undo and redo rebuild the song from a snapshot: the variants hold the old objects, so they are dropped */
 {const _u=undo,_r=redo,drop=()=>{if(ATB.sets.length){ATB.sets.length=0;atbChipsDirty()}};undo=function(){if(UNDO.length)drop();return _u.apply(this,arguments)};redo=function(){if(REDO.length)drop();return _r.apply(this,arguments)}}
 if(typeof AIT==='object'&&typeof AIT.get_song==='function'){const _g=AIT.get_song;AIT.get_song=function(){const r=_g.apply(this,arguments);try{const o=typeof r==='string'?JSON.parse(r):r;if(ATB.sets.length)Object.assign(o,{variant_sets:atbSongExtra()});return typeof r==='string'?JSON.stringify(o):o}catch(e){return r}}}
 if(typeof AIS==='object'&&AIS&&AIS.add){
  const tidy=(id,fn)=>{fn()};
  AIS.add({id:'atr',title:'Transitions',chips:ctx=>ctx==='pr'?[]:['Transition into bar 17','Tape stop and fill'],match:s=>/transition|\bfill\b|tape.?stop|filter sweep|reverse tail|silence gap/i.test(s),run:atbRule,
   sys:()=>'Transitions kit: the transitions tool builds up to three variants (A/B/C) of fills, crash, reverse tail, riser, impact, filter sweep, tape-stop style fade and silence gap into a chosen bar (parts = any of fill, crash, reverse, riser, sweep, tape, gap, impact; none = three ready-made combinations). Everything is back at full level on the downbeat. Use variant_sets to switch (pick A-C, off, keep, remove). Questions are answered in words; never edit on a question.',
   tools:[{name:'transitions',description:'Build transition variants into a bar: bar (the downbeat the new section starts on), parts (fill, crash, reverse, riser, sweep, tape, gap, impact; omit for three combinations), bars_before (length of the sweep or riser, default 1), fill_beats (default 2, the tom run 4), gap_beats, tape_beats, variants (1-3). Variant A is on; switch with variant_sets.',inputSchema:{type:'object',properties:{bar:{type:'number'},parts:{type:'array',items:{type:'string'}},bars_before:{type:'number'},fill_beats:{type:'number'},gap_beats:{type:'number'},tape_beats:{type:'number'},variants:{type:'number'}},required:['bar']},run:atbToolTr}]});
  AIS.add({id:'abl',title:'Bass locked to the kick',chips:ctx=>ctx==='pr'?[]:['Lock the bass to the kick'],match:s=>/\bbass\b.*\bkick\b|\bkick\b.*\bbass\b/i.test(s),run:atbRule,
   sys:()=>'Bass lock: the bass_lock tool reads the kick pattern (kick track or the kick pad of a drum kit) and writes a bass line against it with the notes of the bass line that is there (else roots from the chord track, else the key). Three variants: between the kicks, on the kick (short), pushing into the kick, level-matched by measurement to the old line. The old bass clips in the range are swapped out while a variant is on, never covered. It needs drums first. For ducking use the sidechain tool.',
   tools:[{name:'bass_lock',description:'Write a bass line locked to the kick pattern as variants A-C: track_id (default the selected or first bass track, a new Bass track is made if none), start_bar, bars (default the loop or 8), kinds (gap, hit, push; default all three).',inputSchema:{type:'object',properties:{track_id:{type:'string'},start_bar:{type:'number'},bars:{type:'number'},kinds:{type:'array',items:{type:'string'}}}},run:atbToolBass}]});
  AIS.add({id:'avm',title:'Variation maker',chips:ctx=>ctx==='pr'?['Make a B version']:['Make a B version of this loop'],match:s=>/b.?version|variation|vary|not repeat|stop repeating|second version/i.test(s),run:atbRule,
   sys:()=>'Variation maker: the variation tool makes a B version of a MIDI clip (clip_id, default the open or selected clip) as a new clip right after it, as variants A-C: rhythm shift, inversion (chords turned over, a line mirrored), octave and fewer notes, same average velocity. A drum clip gets drum variations instead (ghost notes, thinner, turnaround; kinds dghost, dthin, dturn): no hit moves to another pad.',
   tools:[{name:'variation',description:'Make B versions of a MIDI clip: clip_id (default the open or selected clip), kinds (rhythm, invert, octave; for a drum clip dghost, dthin, dturn; default all three), seed.',inputSchema:{type:'object',properties:{clip_id:{type:'string'},kinds:{type:'array',items:{type:'string'}},seed:{type:'number'}}},run:atbToolVar}]});
  AIS.add({id:'asp',title:'Shared spaces',chips:ctx=>ctx==='pr'?[]:['Set up shared spaces'],match:s=>/shared (?:space|reverb|room)|reverb and delay|reverb design|instead of (?:a )?reverb|replace the reverb|spaces/i.test(s),run:atbRule,
   sys:()=>'Spaces: the spaces tool makes two or three shared returns (Room, Hall, Echo) timed to the tempo (decay in beats, pre-delay as a note value, echo as a note value), sends by role (kick and bass stay dry), three variants (tight, roomy, big and slow) that add the same measured amount of space; replace_track_reverbs bypasses reverbs that sit on single tracks while a variant is on.',
   tools:[{name:'spaces',description:'Set up shared spaces: shared_spaces 2 (room + echo) or 3 (room, hall, echo; default), replace_track_reverbs true to bypass the per-track reverbs. Variants A-C are matched by measurement (same added level); A is on.',inputSchema:{type:'object',properties:{shared_spaces:{type:'number'},replace_track_reverbs:{type:'boolean'}}},run:atbToolSp}]});
  AIS.add({id:'atbset',title:'Variant sets',chips:()=>[],match:s=>/^(?:hear|take|keep|play)\b/i.test(s),run:s=>ATB.sets.length?atbRule(s):null,sys:()=>'',
   tools:[{name:'variant_sets',description:'Work the newest transition, bass, variation or spaces variant set: pick (A-D) to hear it, off true for none, keep (letter) to keep one and drop the rest, remove true to take the set out. No arguments lists the variants.',inputSchema:{type:'object',properties:{set:{type:'string'},pick:{type:'string'},off:{type:'boolean'},keep:{type:'string'},remove:{type:'boolean'}}},run:atbToolSet}]});
  {const g=AIS.list.find(x=>x.id==='asg');if(g&&typeof g.run==='function'&&!g.atbW){const _r=g.run;g.atbW=1;g.run=function(q){try{if(atbLive().length&&['atr','abl','avm','asp'].includes(AIS.lastId)&&/^(?:please )?(?:hear|play|audition|take|keep|go with)\b/i.test(String(q).trim())){const r=atbRule(q);if(r!=null)return r}}catch(e){}return _r.apply(this,arguments)}}}
  /* ahead of the mixing rules, behind the sidechain skill (which moves itself to the front) */
  const mine=['atbset','asp','avm','abl','atr'].map(id=>AIS.list.find(x=>x.id===id)).filter(Boolean);AIS.list=AIS.list.filter(x=>!mine.includes(x));const at=AIS.list.findIndex(x=>x.id==='asg')+1;AIS.list.splice(at,0,...mine)}}
Object.assign(ATB_HOOKS,{rule:atbRule,transitions:atbTransitions,bass:atbBass,variation:atbVariation,spaces:atbSpaces,switch:atbSwitch,keep:atbKeep,remove:atbRemove,sets:()=>ATB.sets,kickHits:atbKickHits,isQuestion:atbIsQuestion});
/* ===== end task ATB ===== */
