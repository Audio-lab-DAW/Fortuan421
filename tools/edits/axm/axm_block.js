/* ===== task AXM (Ilja, 15 Dec 2026: "are these all the features when you press mix or dynamics or write? ... maybe we should show a
   little bit more that you can pick from, what it is capable of") =====
   The console tabs (task AXC) listed only the skills' chips, about 30 commands, while the skills understand far more. Each tab now
   lists its chips first, then sections with everything else the built-in rules do, every row a phrase the rules answer, with one
   technical line (no AI needed for any of them):
   - Mix: more checks and fixes (lows mono, harmonics, phase line-up, width staging, export fix, level-matched master, master to the
     reference), then "Master for a genre" (the APX loudness table).
   - Dynamics: drum bus, pads to the kick, the ways to sidechain or glue in words, then every sidechain and glue recipe one at a time.
   - Write: chord styles, keys, pads, rich chords, hooks/arps/plucks over chords, bass lock variants, then "Drums by genre".
   - Arrange: transitions (ATB) and B versions moved here from Sound (axcGroup had no word for them), more transition kinds and
     variation kinds, then "Arrangement styles".
   - Sound: tone moves, shared spaces, then "Sound recipes".
   Rows are the same AXC rows (run = aiSend of the phrase); section titles are plain divs between them, so AXC.vis indices, keyboard
   and clicks are unchanged. The palette "/" and the grid list them too. Nothing here measures, draws or runs a loop, timer or
   observer: lists are built when the console rebuilds (axcSync), as before. Off: UI.axmX=false (the tabs list only the chips). */
const AXM={on:typeof UI!=='object'||!UI||UI.axmX!==false};
/* known chips that axcGroup put in the wrong tab, with their technical line */
const AXM_KNOWN={
  'transition into bar 17':['Arrange','Three variants into the downbeat: A fill + crash + reverse tail, B sweep + gap, C tape stop + impact'],
  'tape stop and fill':['Arrange','Tape-stop fade (volume + cutoff) and a drum fill into the next downbeat, as variants to A/B'],
  'make a b version of this loop':['Arrange','B clip after the loop: rhythm shift, inversion, octave + fewer notes; mean velocity kept'],
  'make a b version':['Arrange','B clip after this one: rhythm shift, inversion, octave + fewer notes; mean velocity kept'],
  'lock the bass to the kick':['Write','Bass from the kick hits and chord roots: between, on, or pushing into the kick; level-matched'],
  'set up shared spaces':['Sound','Room, hall and echo returns timed to the tempo, sends by role (kick and bass dry), wet-matched'],
  'fix-it list for my mix':['Mix','Mix check as numbered moves with their numbers; tick one = one undo step, untick takes it back'],
  'match my mix to a reference':['Mix','16 bars after the master vs the reference’s loudest stretch: LUFS, 9 tone bands, side, low end'],
  'energy map of the arrangement':['Arrange','Energy 0-100 per section from the energy arc: sags, no contrast, weak second peak, full start'],
  'louder':['Mix','Selected track fader +1.6 dB']};
/* the extra commands: [tab, section, phrase, technical line, needs] (needs = the global the rule lives in) */
const AXM_MORE=[
  ['Mix','More checks and fixes','Line up the kick and bass phase','Measures as is, flipped and nudged up to ±8 ms under 150 Hz, keeps the loudest','AMK'],
  ['Mix','More checks and fixes','Make the lows mono','Master: lows mono below 120 Hz, nothing else touched','AMK'],
  ['Mix','More checks and fixes','Add harmonics to the bass','Saturate on the sub-only bass so it reads on small speakers','AMK'],
  ['Mix','More checks and fixes','Set up the stereo width','Width staging: kick, bass, snare, vocal centre; chords a little wide; pads and fx wide; one undo','AMK'],
  ['Mix','More checks and fixes','Ride the lead','Volume dots from 400 ms loudness toward the median, 70%, at most ±6 dB','AMK'],
  ['Mix','More checks and fixes','Fix the export','After Export check: limiter ceiling -1 dBTP, longer tail, 20 Hz high pass for DC, dither for 16-bit','AMK'],
  ['Mix','More checks and fixes','Level match the master','After Master it: master lowered to the unmastered loudness, to judge the chain by ear','APX'],
  ['Mix','More checks and fixes','Master at full loudness','Level match off: the assistant master plays at its target again','APX'],
  ['Mix','More checks and fixes','Master it like the reference','With a reference loaded: limiter target from the reference’s LUFS (-16 to -6), -1 dBTP ceiling','ARF'],
  ['Mix','More checks and fixes','Quieter','Selected track fader -2 dB',null],
  ['Dynamics','More dynamics','Glue the drums','Groups them if needed; default glue variants A/B/C, threshold set from the measured level','ASG'],
  ['Dynamics','More dynamics','Put a drum bus on the drums','G16 Drum Bus, warm: drive, transients and a tighter low end on the drum group','ASG'],
  ['Dynamics','More dynamics','Sidechain the pad to the kick','Pad ducks under the kick: default sidechain variants to A/B','ASG'],
  ['Dynamics','More dynamics','Ways to sidechain','The 18 sidechain techniques (S1-S18), by name; changes nothing','ASG'],
  ['Dynamics','More dynamics','Ways to glue','The glue techniques (G1-G16), by name; changes nothing','ASG'],
  ['Write','More chords and lines','Neo-soul chords for 8 bars','Neo-soul chord set, voice-led, on the chord track and a new clip','ACM'],
  ['Write','More chords and lines','Rich chords in A minor for 8 bars','Rich row of a fitting set (7ths, 9ths, add9) in the key you name','ACM'],
  ['Write','More chords and lines','Chords 1 6 4 5 for 8 bars','Pads 1-8 of the current chord set, in your order (I vi IV V works too)','ACM'],
  ['Write','More chords and lines','Strummed chords for 8 bars','Play style by word: block, stab, strum, arp, pad or pulse','ACM'],
  ['Write','More chords and lines','Chords with bass for 8 bars','Chords plus a root bass clip under them','ACM'],
  ['Write','More chords and lines','Write a hook over the chords','Hook on a new track, in the key of the chords (Generate engine)','ACM'],
  ['Write','More chords and lines','Write a sparse melody over the chords','Melody with low note density (busy or dense for more), new track, in key','ACM'],
  ['Write','More chords and lines','Pluck melody over the chords','Pluck line on a new track, in key','ACM'],
  ['Write','More chords and lines','Lock the bass to the kick, between the kicks','One bass variant: notes in the gaps, the kick keeps the low end','ATB'],
  ['Write','More chords and lines','List the chord sets','The 48 built-in sets (and yours) by family; changes nothing','ACM'],
  ['Write','More chords and lines','What key is this in','Piano roll key and the key of the last chords; changes nothing','ACM'],
  ['Arrange','Transitions and variations','Filter sweep into bar 17','Transition variants with the sweep on the incoming downbeat','ATB'],
  ['Arrange','Transitions and variations','Add a 2 bar fill into bar 9','Drum fill (roll, stutter, tom run) and crash variants into bar 9','ATB'],
  ['Arrange','Transitions and variations','Make a B version with inverted chords','Variation of one kind only: chords turned over, lines mirrored','ATB'],
  ['Arrange','Transitions and variations','Make a B version, octave and fewer notes','Second half of each bar up an octave, a quarter of quiet off-beats out','ATB'],
  ['Arrange','Transitions and variations','Silence gap before bar 17','Transition variants with a short drop-out right before the downbeat','ATB'],
  ['Sound','More sound moves','Make this sound darker','Selected track: filter cutoff x0.65',null],
  ['Sound','More sound moves','Add an echo (delay)','Delay on the selected track, 25 % mix',null],
  ['Sound','More sound moves','Set up two shared spaces','Room and echo returns only, sends by role','ATB'],
  ['Sound','More sound moves','Replace the reverbs with shared spaces','Shared returns, per-track reverbs bypassed','ATB']];
/* the value phrases of AXC (axcVars) get a section by tab */
const AXM_SEC={Mix:'Master for a genre',Write:'Drums by genre',Arrange:'Arrangement styles',Sound:'Sound recipes'};
function axmNeed(n){if(!n)return true;try{const o=window[n]||(n==='AMK'&&typeof AMK==='object'?AMK:n==='APX'&&typeof APX==='object'?APX:n==='ARF'&&typeof ARF==='object'?ARF:n==='ASG'&&typeof ASG==='object'?ASG:n==='ACM'&&typeof ACM==='object'?ACM:n==='ATB'&&typeof ATB==='object'?ATB:null);return!!(o&&o.on)}catch(e){return false}}
function axmExtra(){const L=[];for(const[g,sec,t,s,n]of AXM_MORE)if(axmNeed(n))L.push({t,q:t,src:null,g,s,sec});
  /* simple mode (UI.axsMode) keeps to commands: the value phrases stay out, as in the AXC search drawer */
  let V=[];try{V=typeof axcVars==='function'&&!(typeof axcSimple==='function'&&axcSimple())?axcVars():[]}catch(e){}
  for(const v of V){const sec=v.g==='Dynamics'?(/^glue|^parallel/i.test(v.t)?'Glue, one way at a time':'Sidechain, one way at a time'):AXM_SEC[v.g]||'More';L.push(Object.assign({},v,{sec,s:String(v.s||'').replace(/ \/ /g,'/')}))}
  return L}
if(AXM.on&&typeof axcCollect==='function'&&typeof axcSync==='function'&&typeof axcKnown==='function'){
  {const _k=axcKnown;axcKnown=function(){return Object.assign(_k.apply(this,arguments)||{},AXM_KNOWN)}}
  {const _c=axcCollect;axcCollect=function(q){const L=_c.apply(this,arguments)||[];const ctx=typeof aisCtx==='function'?aisCtx():'d';if(ctx==='pr')return L;
    const seen=new Set(L.map(c=>c.t.toLowerCase()));for(const c of axmExtra()){const k=c.t.toLowerCase();if(seen.has(k))continue;seen.add(k);L.push(c)}return L}}
  /* section titles between the rows of an open tab (and in the grid) */
  {const _s=axcSync;axcSync=function(){const r=_s.apply(this,arguments);try{
    const w=document.getElementById('aip'),Lh=w&&w.querySelector(':scope>.axcB .axcL');
    if(Lh&&!Lh.hidden&&AXC.tab&&!AXC.pal&&!AXC.dr&&!Lh.querySelector('.axmH')){let prev=null;
      for(const b of Lh.querySelectorAll('button[data-axc]')){const c=AXC.vis[+b.dataset.axc];const sec=c&&c.sec||null;if(sec&&sec!==prev){const h=document.createElement('div');h.className='axmH';h.textContent=sec;b.before(h)}prev=sec}
      const n=AXC.vis.length;if(n&&!Lh.querySelector('.axmN')){const f=document.createElement('div');f.className='axmN';f.textContent=n+' commands in '+AXC.tab+' · type / to search all';Lh.appendChild(f)}}
    const G=w&&w.querySelector(':scope>.axcG');
    if(G&&AXC.grid&&!G.querySelector('.axmH'))for(const gr of G.querySelectorAll('.axcGr')){let prev=null;
      for(const b of [...gr.querySelectorAll('button[data-axcg]')]){const c=AXC.cmds[+b.dataset.axcg];const sec=c&&c.sec||null;if(sec&&sec!==prev){const h=document.createElement('div');h.className='axmH';h.textContent=sec;b.before(h)}prev=sec}}
  }catch(e){}return r}}
  if(!document.getElementById('axmCss')){const st=document.createElement('style');st.id='axmCss';st.textContent=
    '#aip .axcL .axmH{position:sticky;top:0;z-index:1;padding:7px 11px 5px;background:#13151c;border-top:1px solid rgba(255,255,255,.08);border-bottom:1px solid rgba(255,255,255,.06);font-size:10.5px;letter-spacing:.12em;text-transform:uppercase;color:#6f7482}'+
    '#aip .axcL .axmN{padding:7px 11px;font-size:11px;color:#6f7482;border-top:1px solid rgba(255,255,255,.06)}'+
    '#aip .axcG .axcGr .axmH{grid-column:1/-1;font-size:10px;letter-spacing:.1em;text-transform:uppercase;color:#5d6270;margin:6px 2px 0}';document.head.appendChild(st)}
}
window.AXM_HOOKS={more:AXM_MORE,known:AXM_KNOWN,extra:axmExtra};
/* ===== end task AXM ===== */
