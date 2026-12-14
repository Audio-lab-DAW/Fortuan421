/* ===== task ARF (Ilja, 14 Dec 2026: the assistant learns reference track match, the energy map and the fix-it list) =====
   Three skills for the Axolotl assistant, registered in the shared registry (window.AIS, task APX):
   - Fix-it list ('arf-fix'): a mix check (AMX_HOOKS.analyze) turned into a numbered tick-off list. Every item is ONE concrete move with
     its numbers (Gain -4.8 dB on 4 tracks; Pad low cut 150 Hz; Bass -3 dB bell at 90 Hz) and ticking it is one undo step. Untick takes
     that item back (plain undo while it is the newest edit, otherwise only its own values are restored). By-ear items tick without an edit.
   - Reference track match ('arf-ref'): joins the Reference tracks panel (task F25, FT_HOOKS.reference: its list, its loudness match, its
     third-octave band reading and its level-matched Shift+X flip). The mix (16 bars, after the master chain, 48 kHz) and the loudest
     stretch of the reference of the same length are measured the same way, mid and side: loudness, peak to loudness, nine tonal groups
     with both normalised to the same loudness, side against mid in three ranges, the share of the low end. The moves become a tick-off
     list; a surplus is traced to the track that carries it (per-track bands of the mix check), otherwise it goes on a master Pro EQ.
   - Energy map ('arf-nrg'): joins the energy arc (lane D, NI_HOOKS.energyArc: loudness, tracks playing and brightness per beat) and reads
     the clips for who plays in which bar. Finds: no contrast, no break for too long, a later peak that lands weaker than the first,
     a peak nothing announces, a filter that is open too early, a full start, a full ending, a long stretch with no change.
     Each with bars and numbers, and a concrete fix as a tick-off item (built from the assistant's own silence_range, add_fx_hit, automate).
   Rules: analysis only on request; a question never edits (AIS.ask); the reference A/B is the panel's loudness-matched flip; no engine
   sound is touched (only Gain, faders, Pro EQ bands, the Stereo Imager, the Limiter gain, clips and clip automation, as the user could).
   Review ASR2 (14 Dec 2026, docs/assistant/skills-review.md, wave 2): the fix-it list reads the mix check the way the reviewed analyser does (the
   Gain move goes on every source track, also one that rests in the bars heard; "lost" by the loud moments; "squashed" by peak over loud-part RMS with
   a lower bar for a kick; the dense mix by peak to loudness; a masking dip at the measured peak of the track that keeps the band); "for reference, …"
   and "more energy" in a sentence no longer start a comparison or a measurement of the song; the master imager widens the highs to 125 % at most.
   CPU: nothing per frame, no timer, no canvas, no light, no observer; the cards are static HTML redrawn with the chat. Off: UI.arfX=false. */
const ARF={on:typeof UI!=='object'||!UI||UI.arfX!==false,seq:0,drop:false,arc:null};
const ARF_HOOKS={};
const arfE=s=>String(s==null?'':s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const arfF1=x=>(Math.round(x*10)/10).toFixed(1);
const arfSg=x=>(x>0?'+':'')+arfF1(x);
const arfH5=x=>Math.round(x*2)/2;
const arfHz=f=>f>=1000?(Math.round(f/100)/10)+' kHz':Math.round(f)+' Hz';
const arfT=id=>(S.tracks||[]).find(t=>t.id===id)||null;
const arfRole=t=>{try{return APX_HOOKS.role(t)}catch(e){return'other'}};
const arfAsk=q=>{try{if(window.AIS&&typeof AIS.ask==='function')return!!AIS.ask(q)}catch(e){}return/\?\s*$|^(what|why|how|when|which|who|is|are|does|do|can|could|should|would|explain|tell me)\b/i.test(String(q).trim())};
const arfMsg=()=>{const m=AI.msgs[AI.msgs.length-1];return m&&m.r==='a'?m:null};
function arfProg(t){try{const m=arfMsg();if(m&&AI.busy){m.t=t;aiRender()}}catch(e){}}
const arfSecs=bars=>bars*240/Math.max(40,+S.bpm||120);
const arfClock=s=>Math.floor(s/60)+':'+String(Math.round(s%60)).padStart(2,'0');
const arfNames=L=>L.length<=1?L.join(''):L.slice(0,-1).join(', ')+' and '+L[L.length-1];
const ARF_LOW=new Set(['kick','sub','bass','drums']);
/* ---------- the tick-off engine: one item = a list of small operations = one undo step ---------- */
const ARF_HARD=new Set(['silence','hit','ramp','master']);
const arfCopy=o=>JSON.parse(JSON.stringify(o));
function arfFx(r){const L=r.w==='M'||!r.tid?S.mfx:(arfT(r.tid)||{}).fx;return(L||[]).find(x=>x.id===r.fid)||null}
function arfEqFor(w,tid,rev){
  if(w==='M'){S.mfx=S.mfx||[];let f=S.mfx.find(x=>x.type==='eq'&&x.arf);if(!f){f=mkFx('eq');f.arf=1;S.mfx.unshift(f);rev.push({k:'fx',w:'M',fid:f.id})}return f}
  const t=arfT(tid);if(!t)return null;let f=t.fx.find(x=>x.type==='eq'&&(x.apx||x.arf));
  if(!f){f=mkFx('eq');f.apx=1;f.arf=1;let i=0;while(i<t.fx.length&&FXDEF[t.fx[i].type]&&FXDEF[t.fx[i].type].midi)i++;t.fx.splice(i,0,f);rev.push({k:'fx',w:'T',tid,fid:f.id})}return f}
function arfSetBand(f,bi,nb,rev,w,tid){const b=f.p.bands[bi];rev.push({k:'band',w,tid,fid:f.id,bi,prev:arfCopy(b)});Object.assign(b,nb)}
function arfBellIdx(f,hz){const B=f.p.bands,c=[2,3,4];let i=c.find(i=>B[i].on&&B[i].g&&B[i].t==='peaking'&&Math.abs(Math.log2(B[i].f/hz))<.25);
  if(i==null)i=c.find(i=>!B[i].g);if(i==null)i=c.reduce((a,j)=>Math.abs(B[j].g)<Math.abs(B[a].g)?j:a,2);return i}
function arfNeutral(f){if(f.type==='eq')return f.p.bands.every(b=>/pass$/.test(b.t)?!b.on:!b.g);if(f.type==='imager'){const d=mkFx('imager').p;return Object.keys(d).every(k=>f.p[k]===d[k])}return false}
const ARF_OPS={
  trim(o,rev){for(const id of o.ids){const t=arfT(id);if(!t)continue;rev.push({k:'trim',tid:id,prev:t.trim||0});t.trim=+clamp((t.trim||0)+o.d,-24,24).toFixed(1)}},
  vol(o,rev){const t=arfT(o.tid);if(!t)return;rev.push({k:'vol',tid:o.tid,prev:t.vol});t.vol=+clamp(t.vol*Math.pow(10,o.d/20),0,1).toFixed(3)},
  hp(o,rev){const f=arfEqFor('T',o.tid,rev);if(!f)return;const b=f.p.bands[0];if(b.on&&b.t==='highpass'&&b.f>=o.hz)return;arfSetBand(f,0,{t:'highpass',f:Math.round(o.hz),on:true,sl:24},rev,'T',o.tid)},
  bell(o,rev){const w=o.tid?'T':'M',f=arfEqFor(w,o.tid,rev);if(!f)return;const i=arfBellIdx(f,o.hz),b=f.p.bands[i],same=b.on&&b.g&&b.t==='peaking'&&Math.abs(Math.log2(b.f/o.hz))<.25;
    arfSetBand(f,i,{t:'peaking',f:Math.round(o.hz),g:+clamp((same?b.g:0)+o.g,-9,6).toFixed(1),q:o.q||1,on:true},rev,w,o.tid)},
  shelf(o,rev){const f=arfEqFor('M',null,rev),i=o.hi?5:1,b=f.p.bands[i];arfSetBand(f,i,{t:o.hi?'highshelf':'lowshelf',f:Math.round(o.hz),g:+clamp((b.on?b.g:0)+o.g,-6,6).toFixed(1),on:true},rev,'M')},
  imager(o,rev){S.mfx=S.mfx||[];let f=S.mfx.find(x=>x.type==='imager'&&x.on!==false);
    if(!f){f=mkFx('imager');f.arf=1;let i=S.mfx.findIndex(x=>/^(limit|clip|measure|loud)$/.test(x.type));if(i<0)i=S.mfx.length;S.mfx.splice(i,0,f);rev.push({k:'fx',w:'M',fid:f.id})}
    for(const k of Object.keys(o.set)){rev.push({k:'fxp',w:'M',fid:f.id,key:k,prev:f.p[k]});f.p[k]=o.set[k]}},
  lim(o,rev){const f=(S.mfx||[]).find(x=>x.type==='limit'&&x.on!==false);if(!f)return;const g=(f.p.gain||0)+(f.p.out||0)+o.d;
    rev.push({k:'fxp',w:'M',fid:f.id,key:'gain',prev:f.p.gain},{k:'fxp',w:'M',fid:f.id,key:'out',prev:f.p.out});f.p.gain=+clamp(Math.max(0,g),0,24).toFixed(1);f.p.out=+clamp(Math.min(0,g),-12,0).toFixed(1)},
  silence(o){AIT.silence_range({start_bar:o.bar,bars:o.bars,track_ids:o.ids})},
  hit(o){AIT.add_fx_hit({kind:o.kind,start_bar:o.bar,bars:o.bars})},
  ramp(o){AIT.automate({track_id:o.tid,param:o.param,start_bar:o.bar,bars:o.bars,from:o.from,to:o.to})},
  master(o){return APX_HOOKS.master({target_lufs:o.lufs,true_peak:o.tp})}};
const arfSig=()=>{try{return JSON.stringify([S.bpm,(S.mfx||[]).map(f=>[f.id,f.on,f.p]),S.tracks.map(t=>[t.id,t.vol,t.trim||0,t.mute,t.fx.map(f=>[f.id,f.on,f.p]),t.clips.map(c=>[c.id,c.start,c.len,c.mute?1:0,c.notes?c.notes.length:0,c.env?Object.keys(c.env).length:0])])])}catch(e){return String(Math.random())}};
/* is the item's change still in the song? (an undo elsewhere opens the item again) */
function arfHolds(it){if(it.by)return true;let any=false;
  for(const r of it.rev||[]){if(r.k==='trim'||r.k==='vol'){const t=arfT(r.tid);if(t&&Math.abs((t[r.k]||0)-r.prev)>1e-4)any=true}
    else if(r.k==='band'){const f=arfFx(r);if(f&&f.p.bands[r.bi]&&JSON.stringify(f.p.bands[r.bi])!==JSON.stringify(r.prev))any=true}
    else if(r.k==='fxp'){const f=arfFx(r);if(f&&f.p[r.key]!==r.prev)any=true}}
  if(any)return true;const H=(it.ops||[]).filter(o=>ARF_HARD.has(o.k));if(!H.length)return false;
  return H.every(o=>{
    if(o.k==='silence'){const a=AIB(o.bar),b=a+o.bars*4;let n=0;for(const id of o.ids){const t=aiTrack(id);if(!t)continue;for(const c of t.clips){if(c.start+c.len<=a+1e-6||c.start>=b-1e-6)continue;if(!c.mute)return false;n++}}return n>0}
    if(o.k==='hit')return S.tracks.some(t=>t.inst&&t.inst.preset==='sfx'&&t.clips.some(c=>Math.abs(c.start-AIB(o.bar))<1e-6&&c.name===String(o.kind)));
    if(o.k==='ramp'){const t=arfT(o.tid),a=AIB(o.bar),b=a+o.bars*4;return!!t&&t.clips.some(c=>c.start<b&&c.start+c.len>a&&c.env&&c.env[o.param]&&c.env[o.param].length===2&&Math.abs(c.env[o.param][1].v-clamp(o.from+(o.to-o.from)*((Math.min(b,c.start+c.len)-a)/(b-a)),0,1))<1e-6)}
    if(o.k==='master')return(S.mfx||[]).some(f=>f.apx&&f.type==='limit');return true})}
const arfDone=it=>it.st==='done'&&arfHolds(it);
/* apply one item: one undo step (aiPush pushes once per turn; outside a turn the turn flag is reset here) */
async function arfDo(card,n,inTurn){const it=card&&card.items.find(x=>x.n===n);if(!it)return'There is no item '+n+' on the list.';if(arfDone(it))return'Item '+n+' is already done.';if(it.st==='busy')return'Item '+n+' is being applied.';
  if(!it.ops||!it.ops.length){it.st='done';it.by=1;return'Ticked item '+n+' (by ear: nothing changed in the song).'}
  const acts0=AI.acts;if(!inTurn){if(AI.busy)return'Wait until the running request is done.';AI.turnPushed=false;AI.acts=[]}
  const rev=[];let hard=false;it.st='busy';
  try{aiPush();for(const o of it.ops){if(ARF_HARD.has(o.k))hard=true;const r=ARF_OPS[o.k](o,rev);if(r&&typeof r.then==='function')await r}aiDone();try{renderTracks()}catch(e){}}
  catch(e){it.st='open';if(!inTurn)AI.acts=acts0;return'Item '+n+' could not be applied: '+(e&&e.message||e)}
  if(inTurn)aiLog('Fix-it item '+n+': '+it.fix);else AI.acts=acts0;
  it.rev=rev;it.hard=hard;it.ul=UNDO.length;it.sg=arfSig();
  if(!hard&&!arfHolds(Object.assign({},it,{by:0}))){it.st='done';it.by=1;it.rev=[];return'Item '+n+' was already in place: nothing to change.'}
  it.st='done';it.by=0;return'Done, item '+n+': '+it.fix+'. One undo step.'}
/* take one item back */
function arfUndo(card,n){ARF.drop=true;const it=card&&card.items.find(x=>x.n===n);if(!it)return'There is no item '+n+' on the list.';if(!arfDone(it)){it.st='open';return'Item '+n+' is not ticked.'}
  if(it.by){it.st='open';it.by=0;return'Unticked item '+n+'.'}
  if(UNDO.length===it.ul&&arfSig()===it.sg){undo();it.st='open';return'Took item '+n+' back (undo).'}
  if(it.hard)return'Other edits came after item '+n+', so I leave it alone. Step back with Undo (Ctrl+Z) to reach it.';
  pushUndo();const R=it.rev||[];
  for(let i=R.length-1;i>=0;i--){const r=R[i];
    if(r.k==='trim'||r.k==='vol'){const t=arfT(r.tid);if(t)t[r.k]=r.prev}
    else if(r.k==='band'){const f=arfFx(r);if(f&&f.p.bands[r.bi])f.p.bands[r.bi]=arfCopy(r.prev)}
    else if(r.k==='fxp'){const f=arfFx(r);if(f)f.p[r.key]=r.prev}
    else if(r.k==='fx'){const L=r.w==='M'?S.mfx:(arfT(r.tid)||{}).fx,j=L?L.findIndex(x=>x.id===r.fid):-1;if(j>=0&&arfNeutral(L[j]))L.splice(j,1)}}
  changed(true);renderHeaders();dirty=true;it.st='open';return'Took item '+n+' back: only its own values were restored (one undo step).'}
function arfLast(kind){for(let i=AI.msgs.length-1;i>=0;i--){const c=AI.msgs[i].arf;if(c&&c.items&&(!kind||c.kind===kind))return c}return null}
function arfNext(card){return card?card.items.find(it=>!arfDone(it)&&it.ops&&it.ops.length):null}
function arfNumber(items){const rk={red:0,yellow:1,blue:2};items.sort((a,b)=>(a.late||0)-(b.late||0)||rk[a.lvl]-rk[b.lvl]);items.forEach((it,i)=>{it.n=i+1;it.st='open'});return items}
function arfPut(card){card.seq=++ARF.seq;const m=arfMsg();if(m)m.arf=card;return card}
function arfListJson(card){return{kind:card.kind,items:card.items.map(it=>({item:it.n,level:it.lvl,problem:it.t,fix:it.fix,by_ear:!(it.ops&&it.ops.length),done:arfDone(it),why:it.why||undefined}))}}
/* ---------- skill 1: the fix-it list (from the mix check) ---------- */
const ARF_HP={pad:150,chords:120,keys:120,lead:150,pluck:180,vocal:100,hats:350,perc:200,snare:80,fx:150,synth:110,audio:100,other:100};
const ARF_PRI={vocal:10,lead:9,kick:9,drums:8,bass:8,sub:8,snare:7,pluck:6,keys:5,hats:5,synth:5,audio:5,chords:4,perc:4,other:4,pad:3,fx:2};
function arfMixItems(R){const I=[],T=R.tracks.filter(t=>t.lufs>-60),bars='bars '+AIBAR(R.b0)+' to '+(AIBAR(R.b1)-1);
  const add=(lvl,t,fix,ops,why,x)=>I.push(Object.assign({lvl,t,fix,ops:ops||[],why},x||{}));
  const pk=R.bus.peak,mst=R.master&&R.master!==R.bus?R.master:null;let off=0;
  /* every source track gets the move, also one that rests in the bars heard: otherwise the balance changes where it comes in */
  const src=S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return'),lvl=[...S.tracks.filter(t=>t.kind==='group'||t.kind==='return').filter(t=>t.fx.some(f=>f.on!==false&&/^(comp|glue|dbus|limit|clip|sat|gate|duck)/.test(f.type))).map(t=>t.name)];
  if(pk>-3&&T.length){off=+(-6-pk).toFixed(1);add(pk>-1?'red':'yellow','The mix peaks at '+arfF1(pk)+' dBFS before the master chain.','Gain '+arfSg(off)+' dB on all '+src.length+' tracks (peaks near -6 dBFS, balance and faders unchanged)',[{k:'trim',ids:src.map(t=>t.id),d:off}],
    'A master chain needs 3 to 6 dB of room above the peaks. The same Gain move on every track keeps the balance.'+(lvl.length?' Devices that react to level on '+arfNames(lvl.slice(0,4))+' get '+arfF1(-off)+' dB less: check their thresholds.':''))}
  if(mst&&mst.peak>=-.05){const d=-arfH5(Math.max(1,mst.peak+1.5)),li=(S.mfx||[]).find(f=>f.type==='limit'&&f.on!==false);
    add('red','The master output clips: '+arfF1(mst.peak)+' dBFS after the master chain.',li?'Limiter '+arfSg(d)+' dB of drive':'Lower the level into the master chain by about '+arfF1(-d)+' dB',li?[{k:'lim',d}]:[],'Anything at or over 0 dBFS distorts on every player.')}
  for(const t of T){const p=t.peak+off;if(p>-3){const d=+(-6-p).toFixed(1);add('yellow',t.name+' peaks at '+arfF1(t.peak)+' dBFS on its own'+(off?' ('+arfF1(p)+' after the Gain move on all tracks)':'')+'.',t.name+': Gain '+arfSg(d)+' dB (peak near -6 dBFS)',[{k:'trim',ids:[t.id],d}],
    'Devices that react to level (drive, compressors) behave as designed when a track peaks between -12 and -6 dBFS.',{tid:t.id})}}
  for(const t of T){if(ARF_LOW.has(t.role)||t.role==='other'||!(t.lowShare>.15))continue;const hz=ARF_HP[t.role]||100;
    add('yellow',t.name+' has '+Math.round(t.lowShare*100)+' % of its energy below 60 Hz.',t.name+': low cut at '+hz+' Hz, 24 dB/oct, on its Pro EQ',[{k:'hp',tid:t.id,hz}],'Rumble from a sound that is not the kick or the bass eats headroom and blurs the low end.',{tid:t.id})}
  for(const m of(R.masks||[]).slice(0,4)){const a=T.find(t=>t.id===m.a),b=T.find(t=>t.id===m.b);if(!a||!b)continue;const pa=ARF_PRI[a.role]||5,pb=ARF_PRI[b.role]||5,lose=pa<pb?a:pb<pa?b:a.lufs<=b.lufs?a:b,win=lose===a?b:a;
    /* the dip sits where the track that keeps the band has its measured peak there, not at the band's centre */
    let hz=Math.sqrt(m.lo*m.hi);const pf=win.pkf&&m.k!=null?win.pkf[m.k]:0;if(pf>=m.lo&&pf<=m.hi)hz=pf;if(m.hi<=250&&win.low>=m.lo&&win.low<=m.hi)hz=win.low;const g=-arfH5(2+2*Math.min(1,m.score/.5));
    add(m.score>.4?'yellow':'blue',a.name+' and '+b.name+' fight in the '+m.band+' ('+arfHz(m.lo)+' to '+arfHz(m.hi)+', '+arfF1(m.gap)+' dB apart).',lose.name+': '+arfF1(g)+' dB bell at '+arfHz(hz)+', Q 1.4 ('+win.name+' keeps the band)',[{k:'bell',tid:lose.id,hz:Math.round(hz),g,q:1.4}],
      'Two sounds at about the same level in one band hide each other. The one that matters less ('+lose.role+') gives way with a small cut.',{tid:lose.id})}
  /* by the loud moments (momentary loudness), so a part that plays rarely is not called lost */
  const lm=t=>t.mom!=null?t.mom:t.lufs,loud=Math.max(-70,...T.map(lm));
  for(const t of T){const gap=loud-lm(t);if(gap>25&&t.frac>.2){const d=arfH5(Math.min(6,gap-18));add('blue',t.name+' sits '+arfF1(gap)+' LU under the loudest track.',t.name+': fader '+arfSg(d)+' dB',[{k:'vol',tid:t.id,d}],'More than about 25 LU under the loudest track, a part is inaudible in the mix.',{tid:t.id})}}
  /* crest of the sounding part (peak over loud-part RMS); a long sine-like kick is naturally low, so it gets a lower bar */
  for(let t of T){const cr=t.loud!=null?t.peak-t.loud:t.crest;if(!((t.role==='drums'||t.role==='snare')&&cr<6&&cr>0||t.role==='kick'&&cr<3.5&&cr>0))continue;t={...t,crest:cr};const tr=arfT(t.id),c=tr&&tr.fx.find(f=>/^(comp|limit|clip|sat)/.test(f.type)&&f.on!==false);
    add('yellow',t.name+' is squashed: crest '+arfF1(t.crest)+' dB.',c?'By ear: ease '+(FXDEF[c.type]?FXDEF[c.type].name:c.type)+' on '+t.name+' until the crest is back over 8 dB':'By ear: pick a punchier sample or lengthen the attack of its dynamics until the crest is over 8 dB',[],'Drums with less than about 6 dB between peak and average lose their punch.',{tid:t.id})}
  const plr=R.bus.peak-R.bus.lufs;if(plr<8&&R.bus.lufs>-60)add('yellow','The whole mix is dense: peak to loudness '+arfF1(plr)+' dB before the master chain.','By ear: back off bus compression or saturation until peak to loudness is over 9 dB',[],'A master limiter needs transients to work with; a mix this dense only gets smaller when pushed.');
  return{items:arfNumber(I),bars}}
async function arfFixList(o){o=o||{};const R=await AMX_HOOKS.analyze({force:true,bars:o.bars});if(!R.tracks.length)return'Nothing is playing in the song yet, so there is nothing to list.';
  const L=arfMixItems(R),n=L.items.length,ear=L.items.filter(x=>!x.ops.length).length;arfPut({kind:'fix',items:L.items,bars:L.bars,mix:{pk:R.bus.peak,lu:R.bus.lufs,cr:R.bus.crest}});
  if(!n)return'Fix-it list for '+L.bars+': nothing to fix. The mix peaks at '+arfF1(R.bus.peak)+' dBFS, '+arfF1(R.bus.lufs)+' LUFS, and no two tracks mask each other.';
  return'Fix-it list for '+L.bars+': '+n+' item'+(n===1?'':'s')+(ear?' ('+ear+' by ear)':'')+', most urgent first. Tick an item and it is applied as one undo step; untick takes it back. Or say “fix 1”, “fix next”, “undo 2”, “re-check”.'}
/* ---------- skill 2: reference track match ---------- */
const ARF_G=[['sub',0,3,'31 to 63 Hz',45],['bass',4,6,'80 to 125 Hz',100],['low-mid',7,9,'160 to 250 Hz',200],['mud',10,12,'315 to 500 Hz',400],['boxy',13,15,'630 Hz to 1 kHz',800],
  ['presence',16,19,'1.25 to 2.5 kHz',1800],['edge',20,22,'3 to 5 kHz',4000],['brilliance',23,25,'6 to 10 kHz',8000],['air',26,27,'12 to 16 kHz',13000]];
const ARF_W=[['Low',0,6,'under 140 Hz'],['Mid',7,18,'140 Hz to 2.2 kHz'],['High',19,27,'over 2.2 kHz']];
function arfView(buf,s0,n){const nc=Math.min(2,buf.numberOfChannels),ch=[];for(let c=0;c<nc;c++)ch.push(buf.getChannelData(c).subarray(s0,s0+n));
  return{sampleRate:buf.sampleRate,length:n,numberOfChannels:nc,duration:n/buf.sampleRate,getChannelData:c=>ch[Math.min(c,nc-1)]}}
/* one stretch of audio: loudness, peak, and the third-octave band powers of mid and side (the Reference panel's band reading) */
async function arfSpec(buf){const sr=buf.sampleRate,n=buf.length,L=buf.getChannelData(0),R=buf.getChannelData(Math.min(1,buf.numberOfChannels-1)),N=8192,hop=4096,bands=FT_HOOKS.reference.bands;
  const M=new Float64Array(28),Sd=new Float64Array(28),xm=new Float32Array(N),xs=new Float32Array(N);let pk=0,cnt=0;
  for(let i=0;i<n;i++){const a=Math.abs(L[i]),b=Math.abs(R[i]);if(a>pk)pk=a;if(b>pk)pk=b}
  for(let s=0,w=0;s+N<=n;s+=hop,w++){let e=0;for(let i=0;i<N;i++){const l=L[s+i],r=R[s+i];xm[i]=(l+r)*.5;xs[i]=(l-r)*.5;e+=l*l+r*r}
    if(Math.sqrt(e/(2*N))<.003)continue;const bm=bands(xm,sr),bs=bands(xs,sr);for(let k=0;k<28;k++){M[k]+=bm[k];Sd[k]+=bs[k]}cnt++;if(w%40===39)await new Promise(r=>setTimeout(r,0))}
  if(cnt)for(let k=0;k<28;k++){M[k]/=cnt;Sd[k]/=cnt}
  const lufs=AMX_HOOKS.lufs(buf),pkd=20*Math.log10(pk+1e-9);return{lufs,peak:pkd,plr:pkd-lufs,M:Array.from(M),S:Array.from(Sd),win:cnt,mono:buf.numberOfChannels<2,sec:n/sr}}
function arfCompare(mx,rf){const db=x=>10*Math.log10(x+1e-20);
  const G=ARF_G.map(([nm,a,b,rng,fc],k)=>{const sum=X=>{let s=0;for(let i=a;i<=b;i++)s+=X.M[i]+X.S[i];return db(s)},m=sum(mx)-mx.lufs,r=sum(rf)-rf.lufs;return{k,nm,rng,fc,m,r,d:m-r}});
  const wd=(X,a,b)=>{let m=0,s=0;for(let i=a;i<=b;i++){m+=X.M[i];s+=X.S[i]}return Math.max(-60,db(s)-db(m))};
  const W=ARF_W.map(([nm,a,b,rng])=>({nm,rng,m:wd(mx,a,b),r:rf.mono?null:wd(rf,a,b)}));
  const share=X=>{let lo=0,all=0;for(let i=0;i<28;i++){const v=X.M[i]+X.S[i];all+=v;if(i<=6)lo+=v}return db(lo)-db(all)};
  return{G,W,low:{m:share(mx),r:share(rf)},dL:mx.lufs-rf.lufs,dP:mx.plr-rf.plr}}
/* the moves: gentle (half of the difference, at most 3 dB down or 2 dB up), on the track that carries a surplus when one clearly does */
function arfRefItems(C,R,mx,rf,name){const I=[],T=R?R.tracks.filter(t=>t.lufs>-60&&Array.isArray(t.bands)):[],G=C.G;
  const add=(lvl,t,fix,ops,why,x)=>I.push(Object.assign({lvl,t,fix,ops:ops||[],why},x||{}));
  const owner=k=>{if(T.length<1)return null;const s=T.slice().sort((a,b)=>b.bands[k]-a.bands[k]);return s.length===1||s[0].bands[k]-s[1].bands[k]>=3?s[0]:null};
  const lvl=d=>Math.abs(d)>=4?'yellow':'blue',used=new Set(),ref='A reference is a guide, not a target: half of the difference is corrected, the rest stays your mix.';
  /* lows: sub and bass move together when the same track carries both */
  const lo0=G[0],lo1=G[1],lowAvg=(lo0.d+lo1.d)/2;
  if(Math.sign(lo0.d)===Math.sign(lo1.d)&&Math.abs(lo0.d)>=1.5&&Math.abs(lo1.d)>=1.5&&Math.abs(lowAvg)>=2){const o0=owner(0),o1=owner(1),own=o0&&o1&&o0.id===o1.id&&ARF_LOW.has(o0.role)?o0:null,d=lowAvg>0?-arfH5(clamp(lowAvg/2,1,3)):arfH5(clamp(-lowAvg/2,1,2));
    add(lvl(lowAvg),'The low end (31 to 125 Hz) is '+arfF1(Math.abs(lowAvg))+' dB '+(lowAvg>0?'over':'under')+' the reference at equal loudness'+(own?'; '+own.name+' carries it':'')+'.',
      own?own.name+': Gain '+arfSg(d)+' dB':'Master Pro EQ: low shelf '+arfSg(d)+' dB at 110 Hz',own?[{k:'trim',ids:[own.id],d}]:[{k:'shelf',hz:110,g:d}],ref,own?{tid:own.id}:null);used.add(0);used.add(1)}
  const hi0=G[7],hi1=G[8],hiAvg=(hi0.d+hi1.d)/2;
  if(Math.sign(hi0.d)===Math.sign(hi1.d)&&Math.abs(hi0.d)>=1.5&&Math.abs(hi1.d)>=1.5&&Math.abs(hiAvg)>=2){const d=hiAvg>0?-arfH5(clamp(hiAvg/2,1,3)):arfH5(clamp(-hiAvg/2,1,2));
    add(lvl(hiAvg),'The top (6 to 16 kHz) is '+arfF1(Math.abs(hiAvg))+' dB '+(hiAvg>0?'brighter':'darker')+' than the reference at equal loudness.','Master Pro EQ: high shelf '+arfSg(d)+' dB at 8 kHz',[{k:'shelf',hi:1,hz:8000,g:d}],ref);used.add(7);used.add(8)}
  for(const g of G.slice().sort((a,b)=>Math.abs(b.d)-Math.abs(a.d))){if(used.has(g.k)||Math.abs(g.d)<2||I.length>=5)continue;
    if(g.d>0){const c=-arfH5(clamp(g.d/2,1,3)),own=owner(g.k),hz=own&&g.k<=1&&own.low>=ARF_G[g.k][4]*.6&&own.low<=ARF_G[g.k][4]*1.6?own.low:g.fc;
      add(lvl(g.d),'The '+g.nm+' ('+g.rng+') is '+arfF1(g.d)+' dB over the reference at equal loudness'+(own?'; '+own.name+' carries most of it':'')+'.',
        (own?own.name:'Master Pro EQ')+': '+arfF1(c)+' dB bell at '+arfHz(hz)+', Q '+(own?'1.0':'0.7'),[own?{k:'bell',tid:own.id,hz:Math.round(hz),g:c,q:1}:{k:'bell',hz:Math.round(hz),g:c,q:.7}],ref,own?{tid:own.id}:null)}
    else{const b=arfH5(clamp(-g.d/2,1,2)),own=g.k<=1?owner(g.k):null,lowOwn=own&&ARF_LOW.has(own.role)?own:null;
      add(lvl(g.d),'The '+g.nm+' ('+g.rng+') is '+arfF1(-g.d)+' dB under the reference at equal loudness.',lowOwn?lowOwn.name+': Gain '+arfSg(b)+' dB':'Master Pro EQ: '+arfSg(b)+' dB bell at '+arfHz(g.fc)+', Q 0.7',
        lowOwn?[{k:'trim',ids:[lowOwn.id],d:b}]:[{k:'bell',hz:g.fc,g:b,q:.7}],ref,lowOwn?{tid:lowOwn.id}:null)}}
  /* width */
  const wl=C.W[0],wh=C.W[2];
  if(wl.m>-18&&(wl.r==null||wl.m>wl.r+4))add('yellow','The low end is wide: under 140 Hz the side sits '+arfF1(-wl.m)+' dB under the mid'+(wl.r!=null?' (reference '+arfF1(-wl.r)+' dB)':'')+'.','Master Stereo Imager: mono below 120 Hz',[{k:'imager',set:{x1:120,w1:0}}],
    'Bass that differs between left and right partly cancels on a club system and in mono, and wastes headroom.');
  if(wh.r!=null&&wh.m<=-40&&wh.r>-30)add('blue','Nothing in the mix is wide over 2.2 kHz (the mix is mono there); in the reference the side sits '+arfF1(-wh.r)+' dB under the mid.','By ear: give the pads, hats or effects width (pan doubles apart, a chorus, a stereo delay or a hall on a return)',[],'An imager can only widen what already differs between left and right. Width has to come from the parts themselves.');
  else if(wh.r!=null&&wh.r-wh.m>=4){const pc=Math.round(clamp(100+(wh.r-wh.m)*4,110,125)/5)*5;add('blue','The highs are narrower than the reference: over 2.2 kHz the side is '+arfF1(-wh.m)+' dB under the mid, in the reference '+arfF1(-wh.r)+' dB.',
    'Master Stereo Imager: high width '+pc+' %, high-mid '+Math.round((100+pc)/10)*5+' %',[{k:'imager',set:{w4:pc,w3:Math.round((100+pc)/10)*5}}],'Width in the highs makes a mix feel open; the lows stay centred. Check mono afterwards (Reference tracks, Mono).')}
  else if(wh.r!=null&&wh.m-wh.r>=5)add('blue','The highs are wider than the reference: side '+arfF1(-wh.m)+' dB under the mid over 2.2 kHz, in the reference '+arfF1(-wh.r)+' dB.','By ear: check the mix in mono (Reference tracks, Mono) and narrow the widest pad or effect if it thins out',[],'Very wide highs can collapse in mono.');
  /* loudness and density: last, after the tone and width moves */
  const hasM=(S.mfx||[]).some(f=>f.on!==false&&/^(limit|clip)$/.test(f.type)),tgt=clamp(arfH5(rf.lufs),-16,-6);
  if(C.dL<=-1.5)add('blue','The mix is '+arfF1(-C.dL)+' LU quieter than the loudest part of the reference ('+arfF1(mx.lufs)+' against '+arfF1(rf.lufs)+' LUFS)'+(hasM?'.':': it has no limiter on the master yet.'),
    'Master to '+arfF1(tgt)+' LUFS, -1 dBTP ceiling (master chain set by measurement)',[{k:'master',lufs:tgt,tp:-1}],'Loudness comes last: the limiter is set after tone and width, because both change how hard it works.'+(rf.lufs>-9?' This reference is a loud master; streaming services turn both down to about -14 LUFS.':''),{late:1});
  else if(C.dL>=1.5)add('blue','The mix is '+arfF1(C.dL)+' LU louder than the loudest part of the reference ('+arfF1(mx.lufs)+' against '+arfF1(rf.lufs)+' LUFS).',hasM?'Limiter '+arfSg(-arfH5(C.dL))+' dB of drive':'By ear: nothing to fix unless it sounds strained',hasM?[{k:'lim',d:-arfH5(C.dL)}]:[],'Louder than a finished master usually means more limiting than the reference uses.',{late:1});
  if(hasM&&C.dP<=-2.5&&C.dL>-1.5&&C.dL<1.5)add('yellow','The mix is denser than the reference: peak to loudness '+arfF1(mx.plr)+' dB against '+arfF1(rf.plr)+' dB.','Limiter -2.0 dB of drive',[{k:'lim',d:-2}],'Less distance between peak and loudness than the reference means the limiter flattens transients the reference keeps.',{late:1});
  return arfNumber(I)}
/* the reference's energy over its length, for the energy arc lane's comparison curve */
function arfArcRef(s){try{const buf=s.buf,n=buf.length,P=160,seg=Math.max(1,Math.floor(n/P)),d=buf.getChannelData(0),v=new Float32Array(P);let mx=-200,mn=0;
  for(let p=0;p<P;p++){let a=0,c=0;for(let i=p*seg,e=Math.min(n,i+seg);i<e;i+=16){a+=d[i]*d[i];c++}v[p]=10*Math.log10(a/Math.max(1,c)+1e-9);if(v[p]>mx)mx=v[p]}mn=mx-30;
  ARF.arc={name:s.name,at:f=>clamp((v[Math.min(P-1,Math.max(0,Math.floor(f*P)))]-mn)/30,0,1)};if(typeof NI_HOOKS==='object'&&NI_HOOKS.energyArc&&NI_HOOKS.energyArc.setRef)NI_HOOKS.energyArc.setRef(ARF.arc)}catch(e){}}
function arfRefSlot(name){const H=FT_HOOKS.reference,L=H.slots();if(!L.length)return null;if(name){const q=String(name).toLowerCase(),s=L.find(x=>x.name.toLowerCase().includes(q));if(s)return s}
  const st=H.state();return L[st.act>=0?st.act:st.last>=0&&L[st.last]?st.last:L.length-1]||null}
function arfPick(){try{const inp=document.createElement('input');inp.type='file';inp.accept='audio/*,.wav,.aif,.aiff,.flac,.mp3,.m4a,.ogg';inp.onchange=()=>{const f=inp.files&&inp.files[0];if(f)arfRefFile(f)};inp.click();return true}catch(e){return false}}
/* a file picked or dropped on the chat: into the Reference tracks list (not switched on), then the comparison as a normal request */
async function arfRefFile(f){try{ensureCtx();const buf=await ctx.decodeAudioData(await f.arrayBuffer()),s=FT_HOOKS.reference.addBuf(buf,f.name.replace(/\.[^.]+$/,''));if(!s)return null;try{await s.p}catch(e){}
    const st=FT_HOOKS.reference.state();st.last=st.slots.indexOf(s);if(AI.busy){toast('Reference "'+s.name+'" is loaded. Say “match my reference” when the assistant is free.');return s}
    aiSend('Match my mix to the reference "'+s.name+'"');return s}catch(e){toast('Could not read that audio file');return null}}
async function arfRefRun(o){o=o||{};const H=typeof FT_HOOKS==='object'&&FT_HOOKS.reference;if(!H||!H.bands)return'Reference tracks are not available in this build.';const s=arfRefSlot(o.name);
  if(!s){if(o.pick!==false)arfPick();return'Pick the reference track in the file window, or drop an audio file on this chat. I compare as soon as it is loaded: loudness, tonal balance, stereo width and low end, at equal loudness.'}
  if(!S.tracks.some(t=>t.clips.some(c=>!c.mute)))return'There is no mix to compare yet: the song has no clips.';
  const W=AMX_HOOKS.window(16);arfProg('Rendering bars '+AIBAR(W.b0)+' to '+(AIBAR(W.b1)-1)+' of your mix…');const mx=await arfSpec(await renderMix(48000,W.b0,W.b1,0,false,null,false));
  if(mx.lufs<-60||!mx.win)return'The mix is silent in '+W.why+', so there is nothing to compare.';
  arfProg('Reading “'+s.name+'”…');const sr=s.buf.sampleRate,sec=Math.min(s.buf.duration,(W.b1-W.b0)*60/Math.max(40,+S.bpm||120)),t0=s.buf.duration>sec+.2?H.refLoudest(s.buf,sec):0,s0=Math.max(0,Math.min(s.buf.length-1,Math.round(t0*sr)));
  const rf=await arfSpec(arfView(s.buf,s0,Math.min(s.buf.length-s0,Math.round(sec*sr))));if(rf.lufs<-60||!rf.win)return'“'+s.name+'” is silent, so there is nothing to compare with.';
  arfProg('Finding which tracks carry the differences…');let R=null;try{R=await AMX_HOOKS.analyze({})}catch(e){}
  const C=arfCompare(mx,rf),items=arfRefItems(C,R,mx,rf,s.name);arfArcRef(s);
  arfPut({kind:'ref',name:s.name,sid:s.id,items,bars:'bars '+AIBAR(W.b0)+' to '+(AIBAR(W.b1)-1),t0,sec,int:s.lufs,mx:{lu:mx.lufs,pk:mx.peak,plr:mx.plr},rf:{lu:rf.lufs,pk:rf.peak,plr:rf.plr,mono:rf.mono},G:C.G.map(g=>({nm:g.nm,rng:g.rng,m:g.m,r:g.r,d:g.d})),W:C.W,low:C.low});
  const big=C.G.filter(g=>Math.abs(g.d)>=2).sort((a,b)=>Math.abs(b.d)-Math.abs(a.d)).slice(0,3).map(g=>g.nm+' '+arfSg(g.d)+' dB');
  return'Compared bars '+AIBAR(W.b0)+' to '+(AIBAR(W.b1)-1)+' of your mix with the loudest '+Math.round(sec)+' s of “'+s.name+'” (from '+arfClock(t0)+'), both read at equal loudness. Loudness '+arfF1(mx.lufs)+' against '+arfF1(rf.lufs)+' LUFS. '+
    (big.length?'Tone: '+big.join(', ')+'. ':'Tone: every band within 2 dB. ')+(items.length?items.length+' move'+(items.length===1?'':'s')+' below; tick one to apply it (one undo step each). Shift+X flips between the mix and the reference, level-matched.':'Nothing to move: the mix sits within 2 dB of the reference everywhere.')}
function arfRefJson(c){return{reference:c.name,mix_bars:c.bars,reference_from_s:+arfF1(c.t0),seconds:Math.round(c.sec),loudness_lufs:{mix:+arfF1(c.mx.lu),reference:+arfF1(c.rf.lu),reference_whole_track:c.int!=null?+arfF1(c.int):null},peak_to_loudness_db:{mix:+arfF1(c.mx.plr),reference:+arfF1(c.rf.plr)},
  tone_db_at_equal_loudness:c.G.map(g=>({band:g.nm,range:g.rng,mix_minus_reference:+arfF1(g.d)})),side_minus_mid_db:c.W.map(w=>({range:w.nm+' ('+w.rng+')',mix:+arfF1(w.m),reference:w.r==null?null:+arfF1(w.r)})),low_end_share_db:{mix:+arfF1(c.low.m),reference:+arfF1(c.low.r)},moves:arfListJson(c).items}}
/* ---------- skill 3: the energy map ---------- */
function arfKickPitch(t){try{if(typeof apxPad==='function')return apxPad(t,'k')}catch(e){}return 36}
/* who plays in which bar, from the clips (no audio) */
function arfPlays(nB){const solo=S.tracks.some(t=>t.solo),out=[];
  for(const t of S.tracks){if(t.kind==='group'||t.kind==='return'||!trkAudible(t,solo))continue;const role=arfRole(t),on=new Uint8Array(nB),kick=new Uint8Array(nB),kit=t.inst&&t.inst.preset==='drums',kp=kit?arfKickPitch(t):-1;let any=false;
    for(const c of t.clips){if(c.mute)continue;const a=c.start,e=c.start+c.len;
      if(c.notes){for(const n of c.notes){const at=a+n.s-(c.off||0);if(at<a-1e-6||at>=e-1e-6)continue;const b=Math.floor(at/4+1e-6);if(b<0||b>=nB)continue;on[b]=1;any=true;if(role==='kick'||(kit&&n.p===kp))kick[b]=1}}
      else for(let b=Math.max(0,Math.floor(a/4+1e-6));b<Math.min(nB,Math.ceil(e/4-1e-6));b++){on[b]=1;any=true;if(role==='kick')kick[b]=1}}
    if(any)out.push({id:t.id,name:t.name,role,on,kick,fx:role==='fx'||(t.inst&&t.inst.preset==='sfx')})}
  return out}
async function arfEnergyData(){const nB=Math.ceil(songEnd()/4-1e-6),arc=typeof NI_HOOKS==='object'&&NI_HOOKS.energyArc;if(!arc||typeof NI_anEnsure!=='function')return{err:'The energy arc is not available in this build.'};
  let t0=0;arc.stale=true;const res=await NI_anEnsure({prog:(d,n)=>{const now=performance.now();if(now-t0>500){t0=now;arfProg('Measuring the song… '+Math.round(100*d/Math.max(1,n))+' %')}}});
  arc.stale=true;const d=arc.data(),P=arfPlays(nB),E=new Float32Array(nB),lu=new Float32Array(nB),tr=new Uint8Array(nB),kick=new Uint8Array(nB),bass=new Uint8Array(nB),snd=new Uint8Array(nB),set=new Array(nB);
  for(let b=0;b<nB;b++){let e=0,p=0,c=0;for(let i=b*4;i<b*4+4&&i<d.nb;i++){if(!d.snd[i]||d.unk[i])continue;e+=d.E[i];p+=Math.pow(10,d.lu[i]/10);c++}
    if(c){E[b]=e/c;lu[b]=10*Math.log10(p/c);snd[b]=1}else lu[b]=-120;const ids=[];for(const t of P){if(!t.on[b])continue;if(!t.fx){tr[b]++;ids.push(t.id)}if(t.kick[b])kick[b]=1;if(t.role==='bass'||t.role==='sub')bass[b]=1}set[b]=ids.join(',')}
  const v=[];for(let b=0;b<nB;b++)if(snd[b])v.push(E[b]);v.sort((a,b)=>a-b);const pc=q=>v.length?v[Math.min(v.length-1,Math.floor(q*(v.length-1)))]:0,lo=pc(.03),hi=pc(.97),flatE=hi-lo<.03;
  const en=new Uint8Array(nB);for(let b=0;b<nB;b++)en[b]=snd[b]?Math.round(flatE?80:clamp((E[b]-lo)/(hi-lo),0,1)*100):0;
  return{nB,E,lu,tr,kick,bass,snd,set,en,P,flatE,partial:!d.complete||(res&&res.cancelled)}}
/* sections: the song's own when they cover it, otherwise found from the level in 4 or 8-bar blocks */
function arfSegs(D){const nB=D.nB,own=(S.sections||[]).filter(x=>x&&x.len>0&&x.start<nB*4).slice().sort((a,b)=>a.start-b.start);let segs=[];
  const cov=own.reduce((a,x)=>a+Math.min(nB*4,x.start+x.len)-x.start,0);
  if(own.length>=3&&cov>=nB*4*.8){let at=0;for(const x of own){const a=Math.max(at,Math.round(x.start/4)),b=Math.min(nB,Math.round((x.start+x.len)/4));if(a>at)segs.push({a:at,b:a,nm:''});if(b>a){segs.push({a,b,nm:String(x.name||'')});at=b}}if(at<nB)segs.push({a:at,b:nB,nm:''})}
  else{const blk=nB>=64?8:4,mean=(a,b)=>{let s=0,c=0;for(let i=a;i<b;i++)if(D.snd[i]){s+=D.E[i];c++}return c?s/c:0},kk=(a,b)=>{let s=0;for(let i=a;i<b;i++)s+=D.kick[i];return s*2>=b-a};let a=0;
    for(let b=blk;b<nB;b+=blk){const e=Math.min(nB,b+blk);if(Math.abs(mean(b,e)-mean(a,b))>.03||kk(b,e)!==kk(a,b)){segs.push({a,b,nm:''});a=b}}segs.push({a,b:nB,nm:''})}
  for(const s of segs){let e=0,p=0,c=0,t=0,k=0;for(let i=s.a;i<s.b;i++){t+=D.tr[i];k+=D.kick[i];if(!D.snd[i])continue;e+=D.en[i];p+=Math.pow(10,D.lu[i]/10);c++}const n=s.b-s.a;
    s.en=c?e/c:0;s.lu=c?10*Math.log10(p/c):-120;s.tr=Math.round(t/n);s.kick=k*2>=n;s.cls=s.en>=66?'hi':s.en<=33?'lo':'mid';
    const q=Math.max(1,Math.floor(n/4)),m=(a,b)=>{let x=0;for(let i=a;i<b;i++)x+=D.en[i];return x/(b-a)};s.rise=n>=4?m(s.b-q,s.b)-m(s.a,s.a+q):0}
  for(let i=0;i<segs.length-1;i++){const s=segs[i],nx=segs[i+1];if(nx.cls==='hi'&&nx.kick&&s.b-s.a<=16&&(/build|rise|riser|lift|pre.?drop/i.test(s.nm)||(s.rise>=25&&s.cls!=='lo')))s.cls='build'}
  let h=0,l=0,m=0,u=0;if(segs.length===1&&!segs[0].nm)segs[0].nm='Whole song';for(const s of segs)if(!s.nm)s.nm=s.cls==='build'?'Build '+(++u):s.cls==='hi'?'Peak '+(++h):s.cls==='lo'?'Low '+(++l):'Middle '+(++m);
  return segs}
function arfEnergyItems(D,segs){const I=[],nB=D.nB,P=D.P,add=(lvl,t,fix,ops,why,x)=>I.push(Object.assign({lvl,t,fix,ops:ops||[],why},x||{}));
  const rng=(a,b)=>'bars '+(a+1)+' to '+b,nm=ids=>arfNames(ids.map(id=>(arfT(id)||{}).name).filter(Boolean)),snd=[];for(let b=0;b<nB;b++)if(D.snd[b])snd.push(D.lu[b]);snd.sort((a,b)=>a-b);
  const luR=snd.length?snd[Math.floor(.95*(snd.length-1))]-snd[Math.floor(.05*(snd.length-1))]:0;let tmin=99,tmax=0;for(let b=0;b<nB;b++)if(D.snd[b]){tmin=Math.min(tmin,D.tr[b]);tmax=Math.max(tmax,D.tr[b])}
  const rhythm=P.filter(t=>!t.fx&&(t.role==='kick'||t.role==='drums'||t.role==='bass'||t.role==='sub')),front=P.filter(t=>!t.fx&&/^(bass|sub|lead|vocal|pluck)$/.test(t.role));
  const plays=(L,a,b)=>L.filter(t=>{for(let i=a;i<b;i++)if(t.on[i])return true;return false}).map(t=>t.id);
  const brk=(a,why,lvl,t)=>{const ids=plays(rhythm,a,a+8);if(!ids.length)return false;add(lvl,t,rng(a,a+8).replace(/^b/,'B')+': '+nm(ids)+' out, a downer in, a 4-bar riser back into bar '+(a+9),
    [{k:'silence',bar:a+1,bars:8,ids},{k:'hit',kind:'downer',bar:a+1,bars:2},{k:'hit',kind:'riser',bar:a+5,bars:4},{k:'hit',kind:'impact',bar:a+9,bars:1}],why,{bar:a+1});return true};
  const flat=nB>=32&&luR<3&&tmax-tmin<=1;let broke=false;
  if(flat){const a=clamp(Math.round(nB*.55/8)*8,8,Math.max(8,nB-16));broke=brk(a,'Energy is contrast: a section only feels big next to a smaller one. Eight bars without drums and bass, then everything back, is the smallest change that gives the song a shape.','yellow',
    'The energy never changes: '+arfF1(luR)+' LU between the quietest and the loudest bar, '+(tmin===tmax?tmax:tmin+' to '+tmax)+' tracks from bar 1 to bar '+nB+'.')}
  /* the longest stretch at full level with the kick running */
  if(!flat){let ba=0,bl=0,a=-1;for(let b=0;b<=nB;b++){const on=b<nB&&D.kick[b]&&D.en[b]>=60;if(on&&a<0)a=b;if(!on&&a>=0){if(b-a>bl){bl=b-a;ba=a}a=-1}}
    if(bl>=48&&arfSecs(bl)>90){const st=clamp(Math.ceil((ba+bl*.5)/8)*8,ba+16,ba+bl-16);broke=brk(st,'After about a minute at one level the ear stops hearing it as loud. A short break resets it, and the return feels bigger than what came before.','yellow',
      'No break for '+bl+' bars ('+arfClock(arfSecs(bl))+'): '+rng(ba,ba+bl)+' run at full energy with the kick.')}}
  /* a later peak that lands under the first */
  const H=segs.filter(s=>s.cls==='hi'&&s.b-s.a>=4&&s.kick);
  if(H.length>=2){const f=H[0],in1=plays(P.filter(t=>!t.fx),f.a,f.b);for(const h of H.slice(1)){const dl=h.lu-f.lu;if(!(dl<=-1.5||(h.tr<f.tr&&h.en<f.en-6)))continue;const in2=new Set(plays(P.filter(t=>!t.fx),h.a,h.b)),miss=in1.filter(id=>!in2.has(id));
      add('yellow',h.nm+' ('+rng(h.a,h.b)+') lands '+(dl<-.05?arfF1(-dl)+' LU under ':'under ')+f.nm+' ('+rng(f.a,f.b)+'), with '+h.tr+' tracks against '+f.tr+(miss.length?': '+nm(miss)+(miss.length===1?' does':' do')+' not play':'')+'.',
        'By ear: '+(miss.length?'bring '+nm(miss)+' back from bar '+(h.a+1)+', or ':'')+'add one new layer there (the lead an octave up, a ride, a crash every 8 bars) so the last peak is the biggest',[],'A song that peaks early has nowhere to go. The later peak should match the first one and add something.',{bar:h.a+1});break}}
  /* a peak that nothing announces; a filter that is open too early */
  for(let i=1;i<segs.length;i++){const h=segs[i],p=segs[i-1],X=h.a;if(h.cls!=='hi'||p.cls==='hi'||p.cls==='build'||X<8)continue;
    const fxIn=P.some(t=>t.fx&&(t.on[X-1]||t.on[X-2])),kickOut=D.kick[X-3]&&!D.kick[X-1],m=(a,b)=>{let x=0;for(let j=a;j<b;j++)x+=D.E[j];return x/(b-a)},rise=m(X-2,X)-m(X-8,X-4)>.02;let env=false,early=null;
    for(const t of S.tracks)for(const c of t.clips){if(c.mute||!c.env||c.start>=X*4||c.start+c.len<=(X-16)*4)continue;for(const k of Object.keys(c.env)){const pts=c.env[k];if(!pts||pts.length<2)continue;if(c.start+c.len>(X-4)*4)env=true;
        if(k==='cut'&&!early&&pts[0].v<.6){let top=pts[0];for(const q of pts)if(q.v>top.v+1e-6)top=q;const at=Math.round((c.start+top.b)/4);if(top.v>=.9&&X-at>=4&&c.start+c.len<=X*4+1e-6&&at>Math.floor(c.start/4))early={t,c,from:pts[0].v,at,a:Math.floor(c.start/4)}}}}
    if(early)add('blue','The filter on '+early.t.name+' is fully open at bar '+(early.at+1)+', '+(X-early.at)+' bars before '+h.nm+' at bar '+(X+1)+': the lift is spent early.',early.t.name+': one filter ramp over '+rng(early.a,X)+', open exactly on bar '+(X+1),
      [{k:'ramp',tid:early.t.id,param:'cut',bar:early.a+1,bars:X-early.a,from:+early.from.toFixed(2),to:1}],'A filter sweep is tension. It should reach the top on the first beat of the peak, not before.',{bar:early.at+1});
    else if(!fxIn&&!kickOut&&!rise&&!env){const ids=plays(P.filter(t=>!t.fx&&(t.role==='kick'||t.role==='drums')),X-1,X);
      add('blue','Nothing announces '+h.nm+' at bar '+(X+1)+': the 4 bars before it are the same as the bars before those.','A 4-bar riser into bar '+(X+1)+(ids.length?', '+nm(ids)+' out for the last bar':'')+', an impact on bar '+(X+1),
        [{k:'hit',kind:'riser',bar:X-3,bars:4}].concat(ids.length?[{k:'silence',bar:X,bars:1,ids}]:[]).concat([{k:'hit',kind:'impact',bar:X+1,bars:1}]),'A listener should feel a change coming one phrase ahead: rising noise, a gap in the drums, then the hit.',{bar:X-3})}}
  /* a full start, a full ending */
  if(nB>=48){const f=segs[0],l=segs[segs.length-1],n=nB>=96?16:8;
    if(f.cls==='hi'&&f.kick){const ids=plays(front,0,n);add('blue','The song starts at full energy: '+D.tr[0]+' tracks from bar 1.',ids.length?'Bars 1 to '+n+': hold '+nm(ids)+' back, so the song grows into bar '+(n+1):'By ear: start with fewer parts and bring one in every 4 or 8 bars',
      ids.length?[{k:'silence',bar:1,bars:n,ids}]:[],'An intro gives the first full section something to be bigger than, and a DJ something to mix over.',{bar:1})}
    if(l.cls==='hi'&&l.kick&&segs.length>1||(segs.length===1&&f.cls==='hi'&&f.kick)){const ids=plays(front,nB-n,nB);add('blue','The song ends at full energy at bar '+nB+': it stops instead of ending.',ids.length?rng(nB-n,nB).replace(/^b/,'B')+': '+nm(ids)+' out, the drums carry the ending':'By ear: take parts out over the last 8 bars',
      ids.length?[{k:'silence',bar:nB-n+1,bars:n,ids}]:[],'An outro lets the energy leave in steps, and gives a DJ bars to mix out of.',{bar:nB-n+1})}}
  /* a long stretch with no change at all */
  if(!flat&&!broke)for(const s of segs){const n=s.b-s.a;if(n<32||arfSecs(n)<60)continue;let same=true;for(let b=s.a+1;b<s.b;b++)if(D.set[b]!==D.set[s.a]){same=false;break}if(!same)continue;
    const X=s.a+Math.round(n/2/8)*8,ids=plays(P.filter(t=>!t.fx&&(t.role==='kick'||t.role==='drums')),X-1,X);
    add('blue',s.nm+' ('+rng(s.a,s.b)+'): '+n+' bars with the same '+s.tr+' tracks and no change.',(ids.length?nm(ids)+' out for bar '+X+', an':'An')+' impact on bar '+(X+1),(ids.length?[{k:'silence',bar:X,bars:1,ids}]:[]).concat([{k:'hit',kind:'impact',bar:X+1,bars:1}]),
      'Something small should change every 8 bars (a gap, a fill, a part in or out), or the loop is heard as a loop.',{bar:X});break}
  return arfNumber(I)}
async function arfEnergy(o){o=o||{};const nB=Math.ceil(songEnd()/4-1e-6);if(!S.tracks.some(t=>t.clips.some(c=>!c.mute)))return'There is nothing to map yet: the song has no clips.';
  if(nB<16)return'The song is '+nB+' bars long: that is a loop, not an arrangement yet. Say “arrange my loop” first, then ask for the energy map.';
  arfProg('Measuring the song…'+(play.on?' (quicker with playback stopped)':''));const D=await arfEnergyData();if(D.err)return D.err;const segs=arfSegs(D),items=arfEnergyItems(D,segs),step=nB>256?4:nB>128?2:1,cols=[];
  for(let b=0;b<nB;b+=step){let e=0,k=0,c=0;for(let i=b;i<Math.min(nB,b+step);i++){e+=D.en[i];k+=D.kick[i];c++}cols.push([Math.round(e/c),k*2>=c?1:0])}
  arfPut({kind:'nrg',items,nB,step,cols,segs:segs.map(s=>({a:s.a,b:s.b,nm:s.nm,en:Math.round(s.en),lu:s.lu,tr:s.tr,cls:s.cls,kick:s.kick?1:0})),partial:D.partial?1:0});
  const hi=segs.filter(s=>s.cls==='hi').length,lo=segs.filter(s=>s.cls==='lo').length;
  return'Energy map of '+nB+' bars ('+arfClock(arfSecs(nB))+'): '+(segs.length===1?'one level from start to end.':segs.length+' sections, '+hi+' at full energy, '+lo+' low.')+(D.partial?' Part of the song was not measured yet.':'')+' '+
    (items.length?items.length+' thing'+(items.length===1?'':'s')+' to fix below, each with its bars; tick one to apply it (one undo step each).':'The shape is sound: it builds, breaks and comes back, and no stretch runs too long without a change.')}
function arfEnergyJson(c){return{bars:c.nB,sections:c.segs.map(s=>({name:s.nm,from_bar:s.a+1,to_bar:s.b,energy_0_100:s.en,lufs:+arfF1(s.lu),tracks:s.tr,kick:!!s.kick,level:s.cls==='hi'?'full':s.cls==='lo'?'low':'middle'})),findings:arfListJson(c).items}}
/* ---------- the cards ---------- */
function arfItemsHtml(card,i){if(!card.items.length)return'';const done=card.items.filter(arfDone).length;
  return'<div class="arfL">'+card.items.map(it=>{const d=arfDone(it),ear=!(it.ops&&it.ops.length),busy=it.st==='busy';
    return'<div class="arfI '+it.lvl+(d?' done':'')+'"><button type="button" class="arfK" data-arfk="'+i+':'+it.n+'" role="checkbox" aria-checked="'+(d?'true':'false')+'"'+(busy?' disabled':'')+' title="'+(d?(ear?'Untick':'Take this item back'):(ear?'Tick when you have done it by ear':'Apply this item: one undo step'))+'">'+(busy?'…':d?'✓':'')+'</button>'+
      '<div class="arfX"><span><i>'+it.n+'</i>'+arfE(it.t)+'</span><b>'+arfE(it.fix)+'</b>'+(AIS.teach&&it.why?'<em>'+arfE(it.why)+'</em>':'')+'</div>'+(it.bar?'<button type="button" class="arfB" data-arfgo="'+it.bar+'" title="Move the playhead to bar '+it.bar+'">Bar '+it.bar+'</button>':'')+'</div>'}).join('')+'</div>'+
    '<div class="arfA"><small>'+done+' of '+card.items.length+' done</small>'+(arfNext(card)?'<button type="button" class="arfB pr" data-arfx="next:'+i+'">Fix next</button>':'')+'<button type="button" class="arfB" data-aiq="'+(card.kind==='fix'?'Re-check the fix-it list':card.kind==='ref'?'Re-check against the reference':'Re-check the energy map')+'">Re-check</button>'+
    (card.kind==='ref'?'<button type="button" class="arfB" data-arfx="ab:'+i+'" title="Flip between the mix and the reference at the same loudness (Shift+X)">A/B with the reference</button>':'')+(card.kind==='nrg'?'<button type="button" class="arfB" data-arfx="lane:'+i+'" title="Show or hide the energy arc under the sections">Energy lane</button>':'')+'</div>'}
function arfCardHtml(m,i){const c=m.arf,h=[],simple=typeof UI==='object'&&UI&&UI.axsMode==='simple';
  if(c.kind==='fix'){h.push('<div class="arfH"><b>Fix-it list</b><small>'+arfE(c.bars)+' · mix '+arfF1(c.mix.pk)+' dBFS, '+arfF1(c.mix.lu)+' LUFS</small></div>');if(!c.items.length)h.push('<div class="arfP">Nothing to fix.</div>')}
  else if(c.kind==='ref'){h.push('<div class="arfH"><b>Reference match</b><small>'+arfE(c.name)+' · equal loudness</small></div>');
    if(!simple){const cl=d=>Math.abs(d)>=4?' class="bad"':Math.abs(d)>=2?' class="warn"':'',row=(n,a,b,d,k)=>'<tr><td>'+arfE(n)+'</td><td>'+a+'</td><td>'+b+'</td><td'+(k?cl(d):'')+'>'+(d==null?'':arfSg(d))+'</td></tr>';
      h.push('<table class="arfT"><colgroup><col><col class="n"><col class="n"><col class="n"></colgroup><tr><th></th><th>Mix</th><th>Ref</th><th>Diff</th></tr>'+row('Loudness, LUFS',arfF1(c.mx.lu),arfF1(c.rf.lu),c.mx.lu-c.rf.lu,0)+row('Peak to loudness, dB',arfF1(c.mx.plr),arfF1(c.rf.plr),c.mx.plr-c.rf.plr,0)+
        '<tr class="g"><td colspan="4">Tone, dB against its own loudness</td></tr>'+c.G.map(g=>row(g.nm[0].toUpperCase()+g.nm.slice(1)+', '+g.rng,arfF1(g.m),arfF1(g.r),g.d,1)).join('')+
        '<tr class="g"><td colspan="4">Stereo width, side against mid in dB</td></tr>'+c.W.map(w=>{const mm=w.m<=-50,rm=w.r==null||w.r<=-50;return row(w.nm+', '+w.rng,mm?'mono':arfF1(w.m),rm?'mono':arfF1(w.r),mm||rm?null:w.m-w.r,0)}).join('')+
        '<tr class="g"><td colspan="4">Low end</td></tr>'+row('Under 140 Hz against the whole, dB',arfF1(c.low.m),arfF1(c.low.r),c.low.m-c.low.r,0)+'</table>')}
    if(!c.items.length)h.push('<div class="arfP">Within 2 dB of the reference in every band: nothing to move.</div>')}
  else if(c.kind==='nrg'){h.push('<div class="arfH"><b>Energy map</b><small>'+c.nB+' bars · bright = kick plays</small></div>');const n=c.cols.length,W=c.nB;
    h.push('<div class="arfG"><svg viewBox="0 0 '+n+' 40" preserveAspectRatio="none" aria-hidden="true">'+c.cols.map((x,j)=>'<rect x="'+(j+.08)+'" y="'+(40-(5+x[0]*.35)).toFixed(1)+'" width=".84" height="'+(5+x[0]*.35).toFixed(1)+'" fill="'+(x[1]?'#4cc9f0':'#3a6477')+'"/>').join('')+
      c.segs.slice(1).map(s=>'<rect x="'+(s.a/c.step-.06).toFixed(2)+'" y="0" width=".12" height="40" fill="rgba(255,255,255,.28)"/>').join('')+'</svg>'+
      '<div class="arfN">'+c.items.filter(it=>it.bar).map(it=>'<i class="'+it.lvl+'" style="left:'+(100*(it.bar-1)/W).toFixed(2)+'%">'+it.n+'</i>').join('')+'</div>'+
      '<div class="arfS">'+c.segs.map(s=>'<span style="flex:'+(s.b-s.a)+' 1 0" title="'+arfE(s.nm)+', bars '+(s.a+1)+' to '+s.b+'">'+arfE(s.nm)+'</span>').join('')+'</div></div>');
    if(!simple)h.push('<table class="arfT"><colgroup><col><col class="n"><col class="n"><col class="n"></colgroup><tr><th>Section, bars</th><th>Level</th><th>LUFS</th><th>Trk</th></tr>'+c.segs.map(s=>'<tr><td>'+arfE(s.nm)+' · '+(s.a+1)+' to '+s.b+'</td><td'+(s.cls==='hi'?' class="hi"':'')+'>'+s.en+'</td><td>'+(s.lu<-100?'-':arfF1(s.lu))+'</td><td>'+s.tr+'</td></tr>').join('')+'</table>');
    if(!c.items.length)h.push('<div class="arfP">No sag, no stretch that runs too long, and every peak is announced.</div>')}
  h.push(arfItemsHtml(c,i));return'<div class="arfC" data-arfc="'+i+'">'+h.join('')+'</div>'}
function arfDress(){const w=document.getElementById('aip'),L=w&&w.querySelector('.aim');if(!L)return;const B=L.querySelectorAll(':scope>.aib');if(B.length!==AI.msgs.length)return;
  for(let i=0;i<AI.msgs.length;i++){const m=AI.msgs[i];if(m.r!=='a'||!m.arf||(AI.busy&&i===AI.msgs.length-1))continue;try{B[i].insertAdjacentHTML('afterend',arfCardHtml(m,i))}catch(e){console.warn('arf',e)}}}
function arfRedraw(keep){const L=document.querySelector('#aip .aim'),st=L?L.scrollTop:0;aiRender();if(keep&&L)L.scrollTop=st}
function arfGo(bar){const b=AIB(Math.max(1,bar|0));try{if(play.on){stop();pos=b;start()}else pos=b;if(typeof V==='object'&&typeof arrW==='number'&&(b<V.x||b>V.x+arrW/Math.max(1e-6,V.ppb)-4))V.x=Math.max(0,b-8);syncTransportUI();dirty=true}catch(e){}}
/* ---------- the rules ---------- */
const ARF_Q={
  fix:'The fix-it list turns a mix check into numbered items, most urgent first. Each item is one concrete move with its numbers (a Gain change, a low cut, a bell cut); ticking it applies it as one undo step, unticking takes only that item back. By-ear items tick without changing the song. Say “fix-it list” to build one; nothing is analysed until you ask.',
  ref:'Reference match compares your mix with a finished track you trust. Both are read at equal loudness, so a louder master does not just sound better: loudness (LUFS), peak to loudness, tone in nine bands, stereo width in three ranges and the share of the low end. The differences over 2 dB become moves you can tick, half of the difference each. Say “match my mix to a reference” and pick the file, or drop it on this chat.',
  nrg:'The energy map reads the whole arrangement: loudness, how many tracks play and brightness per bar, and who plays where. It marks where the energy sags, where it never drops, and where a peak arrives without a build, each with its bars and a concrete fix. Say “energy map” to measure the song; nothing is analysed until you ask.'};
function arfFixRule(q){if(!ARF.on)return null;const s=String(q||'').toLowerCase().trim(),ask=arfAsk(q);let m;
  if((m=s.match(/^(?:please\s+)?(?:fix|do|apply|tick)\s+(?:item\s+|number\s+|no\.?\s*|#)?(\d{1,2})$/))){const c=arfLast();if(!c)return'There is no list yet. Say “fix-it list” first.';return arfDo(c,+m[1],true)}
  if((m=s.match(/^(?:please\s+)?(?:undo|untick|revert|take back)\s+(?:item\s+|number\s+|no\.?\s*|#)?(\d{1,2})$/))){const c=arfLast();if(!c)return'There is no list yet.';return arfUndo(c,+m[1])}
  if(/^(?:please\s+)?(?:fix|do|apply)\s+(?:the\s+)?next(?:\s+(?:one|item))?$/.test(s)){const c=arfLast(),it=arfNext(c);if(!c)return'There is no list yet. Say “fix-it list” first.';return it?arfDo(c,it.n,true):'Every item that I can apply is done. The rest is by ear.'}
  if((m=s.match(/^(?:should i|why|what (?:is|does)|explain)\b.*?(?:item\s+|number\s+|#)(\d{1,2})\??$/))){const c=arfLast(),it=c&&c.items.find(x=>x.n===+m[1]);return it?'Item '+it.n+': '+it.t+' The move: '+it.fix+'. '+(it.why||''):null}
  if(/^re.?check$/.test(s)||/re.?check.*(fix.?it|list)/.test(s)){const c=arfLast();if(c&&c.kind==='ref'&&!/fix.?it|list/.test(s))return arfRefRun({pick:false});if(c&&c.kind==='nrg'&&!/fix.?it|list/.test(s))return arfEnergy({});return arfFixList({})}
  if(!/fix.?it list|to.?do list|todo list|tick.?off list|check.?list|what (?:should|do) i (?:need to )?fix( first)?|list (?:of )?(?:what|things) to fix/.test(s))return null;
  if(ask&&/^(what is|what's|what are|how does|how do|explain|why)\b/.test(s)&&!/my (mix|song|track)/.test(s))return ARF_Q.fix;return arfFixList({})}
function arfRefRule(q){if(!ARF.on)return null;const s=String(q||'').toLowerCase().trim(),ask=arfAsk(q);
  if(/re.?check.*reference/.test(s))return arfRefRun({pick:false});
  /* review ASR2: the word alone is not a request ("for reference, what is the tempo?") */
  if(!/\breference (?:tracks?|songs?|tune|record|master|mix|match\w*|compar\w*)\b|\b(?:match|compare|against|like|to|with|use|load|pick|drop|add|versus|vs)\b.*\breference\b|\b(?:my|the|a) reference\b.*\b(?:mix|song|track|master|compare|match|loud|bright|wide|bass)|\bref (?:track|song)\b|sound like (?:this|that|a) (?:track|song|record)|compare (?:my |the )?(?:mix|song|track|master) (?:to|with|against)/.test(s))return null;
  if(/reference (?:tracks? )?(?:panel|window|list)|open (?:the )?reference/.test(s)&&!/match|compare/.test(s))return null;
  if(ask&&/^(what is|what's|what are|how does|how do|explain|why)\b/.test(s)&&!/my (mix|song|track|master)/.test(s))return ARF_Q.ref;
  if(!ask&&/master.*(?:to|like|as loud as).*reference/.test(s)){const sl=arfRefSlot();if(!sl||sl.lufs==null)return arfRefRun({});const t=clamp(arfH5(sl.lufs),-16,-6);return APX_HOOKS.master({target_lufs:t,true_peak:-1})}
  const nm=String(q).match(/[“"]([^”"]{2,60})[”"]/);return arfRefRun({name:nm?nm[1]:null,pick:!ask})}
function arfNrgRule(q){if(!ARF.on)return null;const s=String(q||'').toLowerCase().trim(),ask=arfAsk(q);
  if(/re.?check.*energy/.test(s))return arfEnergy({});
  /* review ASR2: the map is a measurement of the whole song, so it is asked for; "add more energy to this track" is other work */
  if(!/energy (?:map|arc|curve|flow|check)|\b(?:check|show|map|measure|analy[sz]e|review|where|why|how|does|is)\b.*\benergy\b|\benergy\b.*\b(?:sags?|dips?|drops? off|falls?|flat)\b|where\b.*\b(?:sag|sags|drag|drags|boring|lose|loses)\b|(?:check|analy[sz]e|review|map)\b.*\b(?:arrangement|structure)\b|arrangement check/.test(s))return null;
  if(ask&&/^(what is|what's|what are|how does|how do|explain|why)\b/.test(s)&&!/my (mix|song|track|arrangement)|the (song|arrangement)/.test(s))return ARF_Q.nrg;return arfEnergy({})}
/* ---------- wiring ---------- */
if(ARF.on&&window.AIS&&typeof AMX_HOOKS==='object'&&typeof APX_HOOKS==='object'){
  if(!document.getElementById('arfCss')){const st=document.createElement('style');st.id='arfCss';st.textContent=
   '#aip .arfC{position:relative;z-index:1;flex:none;align-self:stretch;min-width:0;background:#171a22;border:1px solid rgba(255,255,255,.1);border-radius:10px;overflow:hidden;color:#c9cedb;font-size:12px;line-height:1.4;white-space:normal}'+
   '#aip .arfH{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:baseline;gap:4px 8px;padding:6px 11px;border-bottom:1px solid rgba(255,255,255,.07);color:#e4e7ef}#aip .arfH small{color:#8a90a0;font-size:11px}'+
   '#aip .arfP{padding:7px 11px;color:#c9cedb}'+
   '#aip .arfT{width:100%;border-collapse:collapse;table-layout:fixed;border-bottom:1px solid rgba(255,255,255,.07)}#aip .arfT col.n{width:54px}#aip .arfT td,#aip .arfT th{padding:2px 11px 2px 4px;text-align:right;font:11.5px ui-monospace,"DejaVu Sans Mono",Menlo,monospace;color:#e4e7ef;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}'+
   '#aip .arfT th{color:#6f7482;font-weight:400}#aip .arfT td:first-child,#aip .arfT th:first-child{text-align:left;padding-left:11px;font:12px inherit;font-family:inherit;color:#c9cedb}#aip .arfT tr.g td{padding-top:5px;color:#6f7482;font-size:11px}#aip .arfT .warn{color:#ffb86b}#aip .arfT .bad{color:#ff7a70}#aip .arfT .hi{color:#4cc9f0}'+
   '#aip .arfG{padding:9px 11px 5px;border-bottom:1px solid rgba(255,255,255,.07)}#aip .arfG svg{display:block;width:100%;height:46px}'+
   '#aip .arfN{position:relative;height:15px;margin-top:2px}#aip .arfN i{position:absolute;top:0;min-width:14px;height:14px;margin-left:-2px;border-radius:7px;background:#2a2e3a;color:#e4e7ef;font:10px/14px ui-monospace,monospace;font-style:normal;text-align:center}#aip .arfN i.yellow{background:#5a4320}#aip .arfN i.red{background:#5c2622}#aip .arfN i.blue{background:#1d4656}'+
   '#aip .arfS{display:flex;gap:1px;margin-top:2px}#aip .arfS span{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-size:10px;color:#8a90a0;border-top:1px solid rgba(255,255,255,.18);padding-top:1px}'+
   '#aip .arfL{padding:3px 0}#aip .arfI{display:flex;align-items:flex-start;gap:9px;padding:5px 11px;min-width:0}#aip .arfI+.arfI{border-top:1px solid rgba(255,255,255,.05)}'+
   '#aip .arfK{flex:none;width:20px;height:20px;min-width:0;min-height:0;margin-top:1px;padding:0;border-radius:6px;background:#10131a;border:1.5px solid #6f7482;color:#06131a;font:700 13px/17px system-ui,sans-serif;text-align:center;cursor:pointer}'+
   '#aip .arfK:hover{border-color:#4cc9f0}#aip .arfI.done .arfK{background:#4cc9f0;border-color:#4cc9f0}#aip .arfK[disabled]{opacity:.6;color:#e4e7ef;cursor:default}'+
   '#aip .arfX{flex:1;min-width:0;display:flex;flex-direction:column;gap:1px}#aip .arfX span{color:#c9cedb;overflow-wrap:anywhere}#aip .arfX i{font-style:normal;font:11px ui-monospace,monospace;color:#8a90a0;margin-right:6px}'+
   '#aip .arfI.red .arfX i{color:#ff7a70}#aip .arfI.yellow .arfX i{color:#ffb86b}#aip .arfI.blue .arfX i{color:#4cc9f0}'+
   '#aip .arfX b{font-weight:600;color:#e4e7ef;overflow-wrap:anywhere}#aip .arfX em{font-style:normal;color:#8a90a0;font-size:11px}#aip .arfI.done .arfX span,#aip .arfI.done .arfX b{color:#7d8392}#aip .arfI.done .arfX b{text-decoration:line-through}'+
   '#aip .arfA{display:flex;flex-wrap:wrap;align-items:center;gap:6px;padding:7px 11px;border-top:1px solid rgba(255,255,255,.07)}#aip .arfA small{color:#8a90a0;font-size:11px;margin-right:auto}'+
   '#aip .arfB{flex:none;font:inherit;font-size:11.5px;text-transform:none;letter-spacing:0;white-space:nowrap;min-width:0;min-height:0;height:auto;line-height:1.3;padding:4px 10px;border-radius:8px;background:#2a2e3a;border:1px solid rgba(255,255,255,.1);color:#e4e7ef;cursor:pointer}'+
   '#aip .arfB:hover{border-color:#4cc9f0;color:#fff}#aip .arfB.pr{background:#4cc9f0;color:#06131a;font-weight:600;border-color:#4cc9f0}#aip.arfDrop{outline:2px dashed #4cc9f0;outline-offset:-4px}';
   document.head.appendChild(st)}
  const chips=x=>ctx=>ctx==='pr'?[]:[x];
  AIS.add({id:'arf-fix',title:'A mix check as numbered items: tick one, it is applied as one undo step',chips:chips('Fix-it list for my mix'),match:s=>/fix.?it|to.?do|tick|check.?list|what should i fix/i.test(s),run:arfFixRule,
    sys:()=>'Fix-it list: fixit_list turns a mix check into numbered items, each one concrete move (Gain, low cut, bell cut, fader) that is one undo step; fixit_apply and fixit_undo work one item by its number. Use it when the user wants to go through mix problems one at a time; never apply an item the user did not ask for.',
    tools:[{name:'fixit_list',description:'Listen to the song (as analyze_mix) and return a numbered fix-it list: per item the problem with its numbers, the one move that fixes it, whether it is by ear (no edit), and whether it is done. Shows the list as a tick-off card. Edits nothing.',inputSchema:{type:'object',properties:{bars:{type:'number'}}},run:async inp=>{const t=await arfFixList(inp||{}),c=arfLast('fix');return c&&arfMsg()&&arfMsg().arf===c?JSON.stringify(arfListJson(c)):t}},
      {name:'fixit_apply',description:'Apply one item of the newest tick-off list (fix-it list, reference match or energy map) by its number: one undo step. Only when the user asked for that item.',inputSchema:{type:'object',properties:{item:{type:'number'}},required:['item']},run:inp=>{const c=arfLast();if(!c)throw new Error('No list yet. Call fixit_list, reference_match or energy_map first.');return arfDo(c,+(inp&&inp.item),true)}},
      {name:'fixit_undo',description:'Take one item of the newest tick-off list back by its number (only its own change).',inputSchema:{type:'object',properties:{item:{type:'number'}},required:['item']},run:inp=>{const c=arfLast();if(!c)throw new Error('No list yet.');return arfUndo(c,+(inp&&inp.item))}}]});
  AIS.add({id:'arf-ref',title:'Loudness, tone, stereo width and low end against a reference track, then the moves',chips:chips('Match my mix to a reference'),match:s=>/reference|\bref\b|sound like|compare/i.test(s),run:arfRefRule,
    sys:()=>'Reference track: reference_match compares the mix with a commercial track from the Reference tracks list at equal loudness (LUFS, peak to loudness, nine tonal bands, side against mid in three ranges, low end share) and returns moves as tick-off items (fixit_apply applies one). If no reference is loaded it asks the user to pick a file. Propose the moves; apply only what the user asks for.',
    tools:[{name:'reference_match',description:'Compare the mix (16 bars, after the master chain) with the loudest stretch of a reference track from the Reference tracks list, both read at equal loudness. Returns loudness, peak to loudness, tone per band (mix minus reference, dB), stereo width per range, low end share and the proposed moves as numbered tick-off items. name picks a reference by name (default: the active or newest one). Edits nothing. If none is loaded the user is asked to pick a file.',inputSchema:{type:'object',properties:{name:{type:'string'}}},
      run:async inp=>{const t=await arfRefRun({name:inp&&inp.name}),c=arfLast('ref');return c&&arfMsg()&&arfMsg().arf===c?JSON.stringify(arfRefJson(c)):t}}]});
  AIS.add({id:'arf-nrg',title:'Where the energy of the arrangement sags or never drops, with bars and fixes',chips:chips('Energy map of the arrangement'),match:s=>/energy|sag|arrangement|structure/i.test(s),run:arfNrgRule,
    sys:()=>'Energy map: energy_map measures the whole arrangement (loudness, tracks playing, brightness per bar, who plays where) and returns the sections with their level and findings with bars (no contrast, no break for too long, a later peak weaker than the first, a peak nothing announces, a filter open too early, a full start or ending), each with a concrete fix as a tick-off item (fixit_apply applies one). Use it for questions about arrangement energy or flow.',
    tools:[{name:'energy_map',description:'Measure the energy of the whole arrangement and return sections (bars, energy 0-100 on the song\'s own scale, LUFS, tracks playing) and findings with bars and one concrete fix each, as numbered tick-off items. Takes some seconds on a long song. Edits nothing.',inputSchema:{type:'object',properties:{}},run:async()=>{const t=await arfEnergy({}),c=arfLast('nrg');return c&&arfMsg()&&arfMsg().arf===c?JSON.stringify(arfEnergyJson(c)):t}}]});
  /* our rules are precise, so they run ahead of the broader mixing rules ("re-check", "fix 2", "check my arrangement") */
  {const mine=AIS.list.filter(x=>/^arf-/.test(x.id)),rest=AIS.list.filter(x=>!/^arf-/.test(x.id)),k=rest.findIndex(x=>x.id==='apx');rest.splice(k<0?0:k,0,...mine);AIS.list=rest}
  /* the card of a turn is ours: the report card that only repeats the mix check is dropped */
  {const _s=aiSend;aiSend=async function(text){const n0=AI.msgs.length;ARF.drop=false;const r=await _s.apply(this,arguments);try{const m=AI.msgs[n0+1];if(m&&ARF.drop&&m.card){delete m.card;aiRender()}ARF.drop=false;if(m&&m.arf){if(m.card&&(m.card.kind==='mix'||!(m.acts&&m.acts.length)))delete m.card;aiRender()}}catch(e){console.warn('arf',e)}return r}}
  {const _r=aiRender;aiRender=function(){const r=_r.apply(this,arguments);try{arfDress()}catch(e){console.warn('arf',e)}return r}}
  document.addEventListener('click',e=>{const t=e.target&&e.target.closest?e.target:null;if(!t)return;
    const k=t.closest('#aip [data-arfk]');if(k){e.preventDefault();e.stopPropagation();const[i,n]=k.dataset.arfk.split(':').map(Number),c=AI.msgs[i]&&AI.msgs[i].arf,it=c&&c.items.find(x=>x.n===n);if(!it)return;
      if(arfDone(it)){const r=arfUndo(c,n);if(arfDone(it))toast(r);arfRedraw(true)}else{const p=arfDo(c,n,false);arfRedraw(true);p.then(r=>{if(!arfDone(it))toast(r);arfRedraw(true)})}return}
    const g=t.closest('#aip [data-arfgo]');if(g){e.preventDefault();e.stopPropagation();arfGo(+g.dataset.arfgo);return}
    const x=t.closest('#aip [data-arfx]');if(x){e.preventDefault();e.stopPropagation();const[a,i]=x.dataset.arfx.split(':'),c=AI.msgs[+i]&&AI.msgs[+i].arf;if(!c)return;
      if(a==='next'){const it=arfNext(c);if(it){const p=arfDo(c,it.n,false);arfRedraw(true);p.then(r=>{if(!arfDone(it))toast(r);arfRedraw(true)})}}
      else if(a==='ab'){try{const H=FT_HOOKS.reference,st=H.state(),j=st.slots.findIndex(s=>s.id===c.sid);if(st.act>=0)H.select(-1);else if(j>=0)H.select(j);else H.flip();toast(H.state().act>=0?'Reference “'+st.slots[H.state().act].name+'”, level-matched. Shift+X flips back.':'The mix')}catch(err){}}
      else if(a==='lane'){try{NI_HOOKS.energyArc.show(!UI.niArc)}catch(err){}}}},true);
  /* an audio file dropped on the chat is a reference */
  const arfAudio=e=>{const dt=e.dataTransfer;if(!dt)return false;const T=[...(dt.types||[])];return T.includes('Files')};
  document.addEventListener('dragover',e=>{const w=e.target&&e.target.closest&&e.target.closest('#aip');if(!w||!arfAudio(e))return;e.preventDefault();e.stopPropagation();w.classList.add('arfDrop')},true);
  document.addEventListener('dragleave',e=>{const w=document.getElementById('aip');if(w&&(!e.relatedTarget||!w.contains(e.relatedTarget)))w.classList.remove('arfDrop')},true);
  document.addEventListener('drop',e=>{const w=e.target&&e.target.closest&&e.target.closest('#aip');const p=document.getElementById('aip');if(p)p.classList.remove('arfDrop');if(!w)return;const f=e.dataTransfer&&e.dataTransfer.files&&e.dataTransfer.files[0];
    if(!f||(!/^audio\//.test(f.type)&&!/\.(wav|aif|aiff|flac|mp3|m4a|ogg)$/i.test(f.name)))return;e.preventDefault();e.stopPropagation();arfRefFile(f)},true);
  Object.assign(ARF_HOOKS,{fixList:arfFixList,reference:arfRefRun,energy:arfEnergy,apply:arfDo,undo:arfUndo,done:arfDone,last:arfLast,refFile:arfRefFile,spec:arfSpec,compare:arfCompare,mixItems:arfMixItems,refItems:arfRefItems,energyItems:arfEnergyItems,segs:arfSegs,ops:ARF_OPS,
    info:()=>({on:ARF.on,skills:AIS.list.filter(x=>/^arf-/.test(x.id)).map(x=>x.id)})})}
/* ===== end task ARF ===== */
