/* ===== task AXC (Ilja, 14 Dec 2026: the assistant as a console for people who know what they are doing; design "1 Console") =====
   Ilja: "tell me what the song needs ... a more professional explanation ... you can use technical language", "a better way to show the
   suggestions. They shouldn't be transparent ... you cannot scroll sideways if you don't have a trackpad", "for professional musicians".
   - Welcome: a technical line and a solid THIS SONG card from state already in memory (tempo, key if set, tracks and buses, selected track,
     loop) and, only when a cached mix analysis exists (AMX_HOOKS.last()), master loudness and peak, its age and a Needs: line. Never starts
     an analysis: with none cached it offers a "Check my mix" button. Rebuilt when aiRender runs; nothing periodic.
   - Suggestions: #aip .aiq stays the hidden source of truth (aisChips, asgChipRow and other threads keep writing their buttons there); after
     each run a solid console is built from its buttons: five fixed tabs (Mix, Dynamics, Write, Arrange, Sound) that open a solid list with a
     technical sub-line per command, the Teach toggle at the right of the tabs, the A/B compare buttons as a wrapped row. A click runs the
     source button's own click. A chip nobody classified lands in the last tab. "/" in the message box opens the same list with every command,
     filtered as you type; Up/Down, Enter, Esc. No sideways scrolling anywhere.
   - Persona: the user is an experienced producer/engineer; technical language with numbers. The built-in help answer reads as a command list.
   Off: UI.axcX=false (the old pill row comes back). Nothing here runs a loop, timer, observer or canvas; one CSS transition-free style. */
/* AXC 2 (Ilja, 14 Dec 2026: "start the chat ... with the console ... without the top part where it says this song", "expand into command grid",
   "when you start typing, it becomes the search drawer ... it starts filling in things for you", "the top ... should be dynamic ... relevant like
   tabs, cards at the top you can press"):
   - Welcome: title and the technical line only; the song status lives behind the "Song" context card (a solid popover, never starts an analysis).
   - Grid button at the end of the tab row: every command as solid two-column tiles under MIX, DYNAMICS, WRITE, ARRANGE, SOUND over the
     message area; closes with the button, Esc or running a command.
   - Search drawer: 2+ typed characters (no slash) show at most 6 matching picks above the tabs: commands, "@" or a word starting a track name
     (inserts "@Track" and pins it), and phrases with values the APX and ASG rules understand (APX_MT, APX_DR, APX_AR, APX_SD, ASG_RX).
     Enter alone sends the text unchanged; Down/Up highlight, Enter runs the highlighted row; Tab fills the pick in; Esc closes, keeps the text.
   - Context cards under the header (the base .aictx pill is hidden): selected tracks (selT and TSEL), loop bars (inclusive), the piano-roll clip,
     up to three tracks from the newest mix check or the last edit, "@" pins, and Song. A track card pins/unpins (and selects) that track; pins and
     the loop go to the model as one "Scope:" line in AISYS; local rules get the text unchanged. Rebuilt on aiRender, aiOpen, textarea focus,
     selectTrack and hdrMark (existing calls; no timers or observers).
   - UI.axsMode==='simple': no sub-lines in lists and tiles, the drawer offers commands only. */
const AXC={on:typeof UI!=='object'||!UI||UI.axcX!==false,tab:null,pal:false,f:'',hi:0,cmds:[],vis:[],sig:'',res:null,t:0,grid:false,dr:false,picks:[],sup:null,pin:new Set(),loopOn:true,song:false,vars:null,xsig:'',hist:[],eat:false,pushN:0};
const AXC_G=['Mix','Dynamics','Write','Arrange','Sound'];
/* known chip text: group and one technical line (numbers checked against the APX, ASG and base rules) */
function axcKnown(){const nd=typeof APX_DR==='object'?Object.keys(APX_DR).length:0,ns=typeof APX_SD==='object'?Object.keys(APX_SD).length:0;return{
  'check my mix':['Mix','Offline render, up to 16 bars: peak dBFS, LUFS, crest and 9 bands per track, masking pairs'],
  'fix gain staging':['Mix','One trim offset on every track: mix peak to -6 dBFS pre-master, faders untouched'],
  'balance my mix':['Mix','Faders by role against the kick (snare -2, bass -3, lead -4, pad -10 LU), then gain staging'],
  'carve eq space':['Mix','Assistant Pro EQ per track: low cuts by role, dips on the lower-priority side of each masking pair'],
  'master it':['Mix','EQ, 2:1 glue, imager with mono lows, true-peak limiter set by measurement to the genre LUFS'],
  'master for streaming':['Mix','Same chain, limiter to -14 LUFS with a -1 dBTP ceiling'],
  'louder':['Mix','Selected track fader +1.6 dB'],
  'sidechain bass to kick, 3 ways':['Dynamics','Up to three variants to A/B, keyed from the kick: Ducker, Volume Shaper, Dynamic EQ'],
  'glue the selected tracks':['Dynamics','Groups them; bus compression, parallel and saturation variants to A/B'],
  'duck reverb under the lead':['Dynamics','Reverb/delay return ducked under the lead (S14), as a compare set'],
  'write chords for 8 bars':['Write','Progression from the 48 chord sets, 8 bars'],
  'add a melody over the chords':['Write','Melody line over the written chords, in their key'],
  'add a bass line':['Write','Bass line under the written chords'],
  'write drums':['Write',(nd?nd+' genres, ':'Genre grooves, ')+'swing 50-75 %, fills at 4/8-bar phrase ends, humanized'],
  'chords from a chord set':['Write','Into the open clip, from the 48 chord sets'],
  'neo-soul chords':['Write','Neo-soul chord set into the open clip'],
  'melody over these chords':['Write','Melody over the clip’s chords, in key'],
  'bass line':['Write','Bass line under the clip’s chords'],
  'arp':['Write','Arpeggio from the clip’s chords'],
  'try another':['Write','Another take of the last chords or melody'],
  'arrange my loop':['Arrange','Loop to a full structure: sections, entries and exits, snare roll, risers, impacts, filter sweeps'],
  'add a riser into the next section':['Arrange','8-bar riser into the loop start or the playhead bar'],
  'make a breakdown here':['Arrange','8 bars at the loop or playhead: drums and bass out, downer in, 4-bar riser out'],
  'make this sound sharper':['Sound','Selected track: filter cutoff x1.5, +3.5 dB EQ lift near 5 kHz'],
  'make the bass hit harder':['Sound','Low-end weight and attack on the bass (best with the connected model)'],
  'add some space (reverb)':['Sound','Reverb on the selected track, 30 % mix'],
  'sound recipes':['Sound',(ns?ns+' patches':'Patches')+' with how each is built: pads, reese, wobble, sub, 808, supersaw, pluck, acid']}}
const AXC_ORD=['check my mix','fix gain staging','balance my mix','carve eq space','master it','master for streaming','louder'];
function axcGroup(t,id){const s=t.toLowerCase();
  if(/riser|breakdown|arrang|section|intro|outro|\bdrop\b|build/.test(s))return'Arrange';
  if(id==='asg'||/sidechain|side.?chain|duck|glue|compress|pump|transient|dynamic/.test(s))return'Dynamics';
  if(/\bmix\b|gain|balance|\beq\b|carve|master|louder|quieter|headroom|loudness/.test(s))return'Mix';
  if(id==='acm'||/chord|melod|bass ?line|\barp\b|drum|beat|\bwrite\b/.test(s))return'Write';
  return'Sound'}
function axcEsc(x){return typeof esc==='function'?esc(x):String(x).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
/* the commands: every data-aiq button of .aiq (minus the Teach toggle and A/B buttons) plus three of our own that the APX rules answer */
function axcCollect(q){const ctx=typeof aisCtx==='function'?aisCtx():'d',K=axcKnown(),by={},L=[];
  try{for(const sk of (window.AIS&&AIS.list)||[])if(typeof sk.chips==='function'){let c=[];try{c=sk.chips(ctx)||[]}catch(e){}for(const x of c)if(!(x in by))by[x]={id:sk.id,ti:sk.title}}}catch(e){}
  for(const b of q.querySelectorAll('button[data-aiq]')){if(b.classList.contains('aisT')||b.classList.contains('asgB'))continue;const t=b.dataset.aiq,k=K[t.toLowerCase()],o=by[t]||{};
    L.push({t,q:t,src:t,g:k?k[0]:axcGroup(t,o.id),s:k?k[1]:(o.ti?o.ti:'Sends this request to axolotl')})}
  if(ctx!=='pr'&&window.AIS&&AIS.list.some(x=>x.id==='apx'))for(const t of['Fix gain staging','Balance my mix','Master for streaming'])if(!L.some(x=>x.t===t)){const k=K[t.toLowerCase()];L.push({t,q:t,src:null,g:k[0],s:k[1]})}
  const r=x=>{const i=AXC_ORD.indexOf(x.t.toLowerCase());return i<0?99:i};return L.map((x,i)=>[x,i]).sort((a,b)=>(r(a[0])-r(b[0]))||(a[1]-b[1])).map(a=>a[0])}
/* the console under the messages: compare row, list (tab, "/" palette or search drawer), tabs, grid button; the grid sheet */
const axcSimple=()=>typeof UI==='object'&&!!UI&&UI.axsMode==='simple';
function axcRow(c,i,hv,grp,mk){return'<button type="button" role="option" data-axc="'+i+'" class="'+(hv?'hv':'')+'">'+(grp?'<i>'+axcEsc(c.g)+'</i>':'')+'<b>'+(mk?axcMark(c.t,c.mi,c.mn):axcEsc(c.t))+'</b>'+(c.s?'<small>'+axcEsc(c.s)+'</small>':'')+'</button>'}
function axcSync(){const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq');if(!q)return;
  if(!AXC.on){w.classList.remove('axc','axcGo','axcSim');for(const o of w.querySelectorAll(':scope>.axcB,:scope>.axcG,:scope>.axcX,:scope>.axcSp'))o.remove();return}
  w.classList.add('axc');w.classList.toggle('axcSim',axcSimple());let B=w.querySelector(':scope>.axcB');if(!B){B=document.createElement('div');B.className='axcB';B.innerHTML='<div class="axcAB"></div><div class="axcL" role="listbox" hidden></div><div class="axcT"><div class="axcTabs" role="tablist"></div></div>';q.after(B)}
  let G=w.querySelector(':scope>.axcG');if(!G){G=document.createElement('div');G.className='axcG';G.setAttribute('role','dialog');G.setAttribute('aria-label','All commands');B.before(G)}
  const sig=q.innerHTML+'|'+AXC.tab+'|'+AXC.pal+'|'+AXC.f+'|'+AXC.hi+'|'+AXC.grid+'|'+AXC.dr+'|'+AXC.picks.map(c=>c.t+c.mi).join(',')+'|'+axcSimple();if(sig===AXC.sig&&B.isConnected)return;AXC.sig=sig;AXC.cmds=axcCollect(q);
  const ab=B.querySelector('.axcAB'),A=[...q.querySelectorAll('button.asgB')];ab.hidden=!A.length;ab.innerHTML=A.map((b,i)=>'<button type="button" data-axcab="'+i+'" class="'+(b.classList.contains('on')?'on':'')+'">'+axcEsc(b.textContent)+'</button>').join('');
  const T=q.querySelector('button.aisT'),tb=B.querySelector('.axcTabs'),tr=B.querySelector('.axcT');
  tb.innerHTML=AXC_G.map(g=>{const n=AXC.cmds.filter(c=>c.g===g).length,on=AXC.tab===g&&!AXC.pal&&!AXC.dr;return'<button type="button" role="tab" data-axct="'+g+'" aria-selected="'+on+'" class="'+(on?'on':'')+(n?'':' nil')+'" title="'+g+': '+n+' command'+(n===1?'':'s')+'">'+g+'</button>'}).join('');
  let te=B.querySelector('.axcTe');if(T){if(!te){te=document.createElement('button');te.type='button';te.className='axcTe';te.dataset.axcte='1';tr.appendChild(te)}
    const on=T.classList.contains('on');te.classList.toggle('on',on);te.textContent='Teach';te.title=on?'Teaching mode is on: every edit comes with its reasoning. Click to turn it off.':'Teaching mode: explain every edit with its numbers';te.setAttribute('aria-pressed',String(on))}else if(te)te.remove();
  let gx=B.querySelector('.axcGx');if(!gx){gx=document.createElement('button');gx.type='button';gx.className='axcGx';gx.dataset.axcgx='1';gx.innerHTML='<svg viewBox="0 0 14 14" width="14" height="14" aria-hidden="true"><rect x="1.5" y="1.5" width="4.5" height="4.5" rx="1"/><rect x="8" y="1.5" width="4.5" height="4.5" rx="1"/><rect x="1.5" y="8" width="4.5" height="4.5" rx="1"/><rect x="8" y="8" width="4.5" height="4.5" rx="1"/></svg>'}
  if(tr.lastElementChild!==gx)tr.appendChild(gx);gx.classList.toggle('on',AXC.grid);gx.setAttribute('aria-expanded',String(AXC.grid));gx.title=AXC.grid?'Close the command grid (Esc)':'All commands as a grid';gx.setAttribute('aria-label',gx.title);
  /* the grid sheet */
  w.classList.toggle('axcGo',AXC.grid);
  if(AXC.grid)G.innerHTML=AXC_G.map(g=>{const L=AXC.cmds.map((c,i)=>[c,i]).filter(x=>x[0].g===g);return L.length?'<div class="axcGt">'+g.toUpperCase()+'</div><div class="axcGr">'+L.map(([c,i])=>'<button type="button" data-axcg="'+i+'" title="'+axcEsc(c.s)+'"><b>'+axcEsc(c.t)+'</b><small>'+axcEsc(c.s)+'</small></button>').join('')+'</div>':''}).join('')+'<div class="axcH">'+AXC.cmds.length+' commands · Esc or the grid button closes</div>';
  else G.innerHTML='';
  const Lh=B.querySelector('.axcL');let V=[];
  if(AXC.pal){const f=AXC.f;const sc=c=>{const t=c.t.toLowerCase();return t.startsWith(f)?0:t.includes(f)?1:2};V=AXC.cmds.filter(c=>!f||(c.t+' '+c.s+' '+c.g).toLowerCase().includes(f)).map((c,i)=>[c,i]).sort((x,y)=>(f?sc(x[0])-sc(y[0]):0)||x[1]-y[1]).map(x=>x[0]);if(AXC.hi>=V.length)AXC.hi=Math.max(0,V.length-1)}
  else if(AXC.dr){V=AXC.picks;if(AXC.hi>=V.length)AXC.hi=V.length-1}
  else if(AXC.tab)V=AXC.cmds.filter(c=>c.g===AXC.tab);
  AXC.vis=V;Lh.hidden=!(AXC.pal||AXC.tab||(AXC.dr&&V.length));{const w0=document.getElementById('aip');if(w0)w0.classList.toggle('axcOpen',!Lh.hidden||AXC.grid)}Lh.classList.toggle('axcDr',AXC.dr);
  if(AXC.dr)Lh.innerHTML=V.map((c,i)=>axcRow(c,i,i===AXC.hi,1,1)).join('')+'<div class="axcH">↑↓ choose · Enter '+(AXC.hi>=0?'runs the highlighted row':'sends your text')+' · Tab fills in · Esc close</div>';
  else Lh.innerHTML=V.length?V.map((c,i)=>axcRow(c,i,AXC.pal&&i===AXC.hi,AXC.pal,0)).join('')+(AXC.pal?'<div class="axcH">↑↓ choose · Enter run · Esc close · '+V.length+' of '+AXC.cmds.length+'</div>':'')
    :'<div class="axcH">'+(AXC.pal?'No command matches. Enter sends the text as it is.':'No commands here in this view.')+'</div>';
  if(AXC.pal||AXC.dr){const h=Lh.querySelector('.hv');if(h)try{h.scrollIntoView({block:'nearest'})}catch(e){}}}
function axcMark(t,i,n){return i==null||i<0||!n?axcEsc(t):axcEsc(t.slice(0,i))+'<mark>'+axcEsc(t.slice(i,i+n))+'</mark>'+axcEsc(t.slice(i+n))}
function axcTa(){return document.querySelector('#aip textarea')}
function axcClearTa(){const ta=axcTa();if(ta){ta.value='';ta.style.height=''}AXC.sup=null;AXC.dr=false;AXC.picks=[];AXC.hi=0}
function axcRun(c){if(!c)return;const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq'),ta=axcTa();
  if(c.kind==='trk'){axcPickTrack(c);return}
  if(ta&&(/^\//.test(ta.value)||AXC.dr))axcClearTa();AXC.tab=null;AXC.pal=false;AXC.f='';AXC.grid=false;
  const b=c.src&&q&&[...q.querySelectorAll('button[data-aiq]')].find(x=>x.dataset.aiq===c.src);if(b)b.click();else aiSend(c.q);axcSync()}
/* ---- the search drawer: picks for the typed text ---- */
function axcReEsc(x){return x.replace(/[.*+?^${}()|[\]\\]/g,'\\$&')}
function axcScore(title,q){const t=title.toLowerCase(),i=t.indexOf(q);if(i===0)return[0,0];if(i>0&&/[^a-z0-9]/.test(t[i-1]))return[1,i];if(i>0&&q.length>=3)return[2,i];
  const W=q.split(' ').filter(Boolean);if(W.length>1&&W.every(x=>new RegExp('(^|[^a-z0-9])'+axcReEsc(x)).test(t)))return[3,-1];return null}
function axcTrkSub(t){const r=t.kind==='group'?'group':t.kind==='return'?'return':typeof apxRole==='function'?apxRole(t):'track';return(r==='other'?'track':r)+' · pins it as context'}
function axcTrkHit(name,p){const n=String(name||'').toLowerCase();if(!p)return 0;const i=n.indexOf(p);return i===0||(i>0&&/[^a-z0-9]/.test(n[i-1]))?i:-1}
function axcPicks(v){const sim=axcSimple(),q=v.trim().toLowerCase().replace(/\s+/g,' '),lw=(v.match(/(?:^|\s)(\S+)$/)||[])[1]||'',T=(S.tracks||[]).filter(t=>t&&t.name),out=[];
  if(lw[0]==='@'){if(sim)return[];const p=lw.slice(1).toLowerCase();for(const t of T){const i=axcTrkHit(t.name,p);if(i<0)continue;out.push({kind:'trk',id:t.id,t:'@'+t.name,g:'Track',s:axcTrkSub(t),mi:p?i+1:-1,mn:p.length})}return out.slice(0,6)}
  if(q.length<2||q[0]==='/')return[];
  const pool=AXC.cmds.concat(sim?[]:axcVars()),seen=new Set(),C=[];let k=0;
  for(const c of pool){const key=c.t.toLowerCase();if(seen.has(key))continue;seen.add(key);const sc=axcScore(c.t,q);if(sc)C.push({sc:sc[0],k:k++,c:Object.assign({},c,{mi:sc[1],mn:sc[1]>=0?q.length:0})})}
  if(!sim&&lw.length>=2&&!/^\//.test(lw)){const p=lw.toLowerCase();for(const t of T){const i=axcTrkHit(t.name,p);if(i<0)continue;C.push({sc:1,k:k++,c:{kind:'trk',id:t.id,t:'@'+t.name,g:'Track',s:axcTrkSub(t),mi:i+1,mn:p.length}})}}
  return C.sort((a,b)=>a.sc-b.sc||a.k-b.k).slice(0,6).map(x=>x.c)}
function axcPickTrack(c){const ta=axcTa();if(ta){const v=ta.value,m=v.match(/(?:^|\s)(\S+)$/),base=m&&(m[1][0]==='@'||axcTrkHit(c.t.slice(1),m[1].toLowerCase())>=0)?v.slice(0,v.length-m[1].length):v+(v&&!/\s$/.test(v)?' ':'');
    ta.value=base+c.t+' ';try{ta.dispatchEvent(new Event('input'))}catch(e){}ta.focus()}
  AXC.dr=false;AXC.picks=[];AXC.hi=-1;axcPin(c.id,true);axcSync()}
function axcDrawer(ta){const v=ta.value;if(!v){AXC.sup=null}
  if(AXC.sup!=null&&v===AXC.sup){if(AXC.dr){AXC.dr=false;AXC.picks=[];axcSync()}return}AXC.sup=null;
  const P=axcPicks(v),was=AXC.dr,old=AXC.picks.map(c=>c.t).join('|');AXC.picks=P;AXC.dr=P.length>0;
  if(AXC.dr){AXC.tab=null;AXC.grid=false;if(!was||old!==P.map(c=>c.t).join('|'))AXC.hi=-1}
  if(AXC.dr||was)axcSync()}
/* phrases with values that the APX and ASG rules understand (each one checked against the rule's own classifier at build time) */
function axcVars(){if(AXC.vars)return AXC.vars;const V=[];const ap=typeof APX==='object'&&APX.on,as=typeof ASG==='object'&&ASG.on&&typeof asgRule==='function';
  try{if(ap&&typeof APX_MT!=='undefined'&&typeof apxMasterGenre==='function')for(const w of['pop','hip-hop','trap','drum and bass','dubstep','psytrance','house','techno','EDM','trance','rock','R&B','lo-fi','reggaeton','afrobeats','jazz','cinematic']){
      const t='Master it for '+w,G=apxMasterGenre(t);if(!G||G[0]==='streaming'||!G[1].test(w.toLowerCase()))continue;V.push({t,q:t,src:null,g:'Mix',s:'Limiter to '+G[2]+' LUFS, '+G[3]+' dBTP ceiling'+(G[4]==='heavy'?', Saturate in the chain':'')+' ('+G[0]+' target)'})}}catch(e){}
  try{if(ap&&typeof APX_DR==='object'&&typeof apxDrGenre==='function'){const W={house:'house',deephouse:'deep house',techno:'techno',trance:'trance',hardstyle:'hardstyle',trap:'trap',drill:'drill',boombap:'boom bap',lofi:'lo-fi',dnb:'dnb',jungle:'jungle',dubstep:'dubstep',garage:'UK garage',reggaeton:'reggaeton',afrobeats:'afrobeats',amapiano:'amapiano',pop:'pop',funk:'funk',jersey:'jersey club'};
    for(const k of Object.keys(APX_DR)){const w=W[k];if(!w)continue;const t='Write '+w+' drums';if(apxDrGenre(t)!==k)continue;const G=APX_DR[k];V.push({t,q:t,src:null,g:'Write',s:G.n+': '+G.bpm[0]+'–'+G.bpm[1]+' BPM, swing '+G.sw+' %, fills at phrase ends'})}}}catch(e){}
  try{if(ap&&typeof APX_AR==='object'&&typeof apxArStyle==='function'){const W={club:'Arrange my loop, club style',edm:'Arrange my loop, EDM style',bass:'Arrange my loop, bass music style',dnb:'Arrange my loop, drum and bass style',trance:'Arrange my loop, trance style',song:'Arrange my loop as a song',lofi:'Arrange my loop, lo-fi style'};
    for(const k of Object.keys(APX_AR)){const t=W[k];if(!t||apxArStyle(t)!==k)continue;const A=APX_AR[k].sec;V.push({t,q:t,src:null,g:'Arrange',s:A.length+' sections, '+A.reduce((n,x)=>n+x[1],0)+' bars: '+A.map(x=>x[0]+' '+x[1]).join(', ')})}}}catch(e){}
  try{if(ap&&typeof APX_SD==='object'&&typeof apxSdFind==='function')for(const k of Object.keys(APX_SD)){const R=APX_SD[k],n=R.n.replace(/^[A-Z](?=[a-z])/,c=>c.toLowerCase()),t='Make '+(k==='strings'||k==='lofikeys'?'':/^[aeiou8]/i.test(n)?'an ':'a ')+n;if(apxSdFind(t)!==k)continue;
      V.push({t,q:t,src:null,g:'Sound',s:'New track: '+(R.pre||'')+' + '+R.fx.map(x=>typeof FXDEF==='object'&&FXDEF[x[0]]?FXDEF[x[0]].name:x[0]).join(', ')})}}catch(e){}
  try{if(as&&typeof ASG_RX!=='undefined'){const RX=id=>ASG_RX.find(r=>r.id===id)||{n:id,when:''};
    for(const[id,w]of[['S2','Ducker'],['S3','Volume Shaper'],['S7','Dynamic EQ'],['S1','keyed compressor'],['S4','tempo pump'],['S5','ghost trigger'],['S6','multiband ducking'],['S8','spectral ducking'],['S9','Resonance Suppressor'],['S10','Transient Shaper'],['S12','keyed gate'],['S15','mid/side ducking']]){const r=RX(id),t='Sidechain bass to kick, '+w;V.push({t,q:t,src:null,g:'Dynamics',s:id+' '+r.n+': '+r.when})}
    V.push({t:'Duck the delay under the lead',q:'Duck the delay under the lead',src:null,g:'Dynamics',s:'S14 '+RX('S14').n+': '+RX('S14').when});
    for(const[id,t]of[['G3','Parallel compression on the drums'],['G2','Glue the drums with punch'],['G5','Glue the drums with saturation'],['G6','Glue the drums, soft clip'],['G4','Glue the drums with one shared room'],['G8','Glue the drums with light OTT'],['G9','Glue the drums with softer transients'],['G10','Glue the drums, resonance smoothing'],['G12','Glue the drums, stereo imager'],['G13','Glue the drums with shared echo']]){const r=RX(id);V.push({t,q:t,src:null,g:'Dynamics',s:id+' '+r.n+': '+r.when})}}}catch(e){}
  return AXC.vars=V}
function axcSend(t){const q=document.querySelector('#aip .aiq'),b=q&&[...q.querySelectorAll('button[data-aiq]')].find(x=>x.dataset.aiq===t);if(b)b.click();else aiSend(t)}
/* the welcome (title and technical line) and the Song popover's card */
function axcAgo(ms){const m=Math.round(ms/60000);return m<1?'just now':m<60?m+' min ago':Math.round(m/60)+' h ago'}
function axcNeeds(R){const N=[],f1=x=>typeof apxF1==='function'?apxF1(x):(Math.round(x*10)/10).toFixed(1),hz=x=>typeof apxHz==='function'?apxHz(x):x+' Hz';
  if(R.master&&R.master.peak>=-.05)N.push('master clips at '+f1(R.master.peak)+' dBFS');
  else if(R.bus&&R.bus.peak>-3)N.push(f1(-R.bus.peak)+' dB of headroom pre-master (aim for about 6 dB)');
  for(const m of (R.masks||[]).slice(0,2))N.push(m.an+' and '+m.bn+' mask at '+(m.hi<1000?m.lo+'–'+m.hi+' Hz':hz(m.lo)+'–'+hz(m.hi)));
  for(const f of R.findings||[]){if(f.fix==='gain'&&/master|the mix/i.test(f.txt))continue;if(/ fight in the /.test(f.txt))continue;N.push(String(f.txt).replace(/\.$/,'').replace(/^./,c=>c.toLowerCase()))}
  return N.slice(0,3)}
function axcCard(){const f1=x=>typeof apxF1==='function'?apxF1(x):(Math.round(x*10)/10).toFixed(1),T=S.tracks||[],nt=T.filter(t=>t.kind!=='group'&&t.kind!=='return').length,nb=T.length-nt,
  sel=T.find(t=>t.id===selT),kv=[];let key='';
  try{if(typeof ACM==='object'&&ACM.key&&typeof acmNN==='function')key=acmNN(ACM.key.root)+' '+(ACM.key.name||ACM.key.scale||(ACM.key.minor?'minor':'major'));else if(typeof PR==='object'&&PR.lock&&PR.scale&&PR.scale!=='none'&&typeof acmNN==='function')key=acmNN(PR.root)+' '+PR.scale}catch(e){}
  kv.push(['Tempo',(+S.bpm||0).toFixed(S.bpm%1?2:0)+' BPM']);if(key)kv.push(['Key',key]);kv.push(['Tracks',nt+(nb?', '+nb+' bus'+(nb===1?'':'es'):'')]);
  {const lb=axcBars(S.loopRange);kv.push(['Loop',lb?'bars '+lb[0]+'–'+lb[1]:'off'])}
  let R=null;try{R=typeof AMX_HOOKS==='object'&&AMX_HOOKS.last?AMX_HOOKS.last():null}catch(e){}
  if(R&&R!==AXC.res){AXC.res=R;AXC.t=Date.now()}let stale=false;try{stale=!!R&&typeof AMX==='object'&&typeof amxSig==='function'&&AMX.sig!==amxSig()}catch(e){}
  let h='<div class="axcS"><div class="axcSt">SONG</div><div class="axcKv">'+kv.map(x=>'<span>'+x[0]+'<b>'+axcEsc(x[1])+'</b></span>').join('')+'</div>'+
   '<div class="axcSl"><span>Selected</span><b>'+(sel?'<i style="background:'+axcEsc(sel.color||'#555')+'"></i>'+axcEsc(sel.name):'none')+'</b></div>';
  if(R&&R.bus){const m=R.master||R.bus;h+='<div class="axcKv axcMx"><span>Master<b>'+f1(m.lufs)+' LUFS</b></span><span>Peak<b class="'+(m.peak>-1?'axcW':'')+'">'+f1(m.peak)+' dBFS</b></span>'+
     '<span>Crest<b>'+f1(R.bus.crest)+' dB</b></span><span>Window<b>'+(R.bars?R.bars+' bars':'–')+'</b></span><span class="axcWd">Mix check<b>'+(AXC.t?axcAgo(Date.now()-AXC.t):'cached')+(stale?', song changed since':'')+'</b></span></div>';
    const N=axcNeeds(R);h+='<div class="axcNd'+(N.length?'':' axcOk')+'">'+(N.length?'Needs: '+axcEsc(N.join('; '))+'.':'Needs: nothing flagged; headroom fine, no masking pairs.')+'</div>';
    if(stale)h+='<div class="axcRn"><span>Re-run to measure the current song.</span><button type="button" data-axcq="Check my mix">Re-check</button></div>'}
  else h+='<div class="axcRn"><span>Mix check: not run</span><button type="button" data-axcq="Check my mix">Check my mix</button></div>';
  return h+'</div>'}
function axcWelcome(){if(!AXC.on)return;const x=document.querySelector('#aip .aim>.aiw');if(!x)return;
  x.innerHTML='<b>Hi, I’m axolotl.</b><span>I work on the session directly: gain structure, masking, dynamics, loudness, arrangement and writing. Every edit is one undo step.</span>'}
/* ---- context cards under the header ---- */
function axcBars(L){if(!L||!(L.b>L.a))return null;const a=Math.floor(L.a/4+1e-6)+1;return[a,Math.max(a,Math.ceil(L.b/4-1e-6))]}
function axcByName(txt,T,out,max){const s=' '+String(txt||'').toLowerCase()+' ';for(const t of T.slice().sort((a,b)=>String(b.name).length-String(a.name).length)){if(out.length>=max)return;const n=String(t.name||'').toLowerCase();if(n.length<2||out.includes(t))continue;
    if(new RegExp('[^a-z0-9]'+axcReEsc(n)+'[^a-z0-9]').test(s))out.push(t)}}
/* track tabs (Ilja 14 Dec 17:18): every track you select opens a tab here and becomes the current one; pressing a tab selects that track in the song */
function axcSeen(){const T=S.tracks||[],H=AXC.hist;for(let i=H.length-1;i>=0;i--)if(H[i]!=='__m'&&!T.some(t=>t.id===H[i]))H.splice(i,1);
  const s=selT;if(s==null||(s!=='__m'&&!T.some(t=>t.id===s)))return;if(!H.includes(s)){H.push(s);while(H.length>6){const k=H.findIndex(x=>x!==s);H.splice(k,1)}}}
function axcCtxList(){const T=(S.tracks||[]).filter(t=>t&&t.id!=null),by=id=>T.find(t=>t.id===id),C=[];for(const id of[...AXC.pin])if(!by(id))AXC.pin.delete(id);
  const add=(t,why)=>{if(!t)return;const o=C.find(x=>x.t===t);if(o){if(!o.w.includes(why))o.w.push(why)}else C.push({t,w:[why]})};
  const mst=selT==='__m',ms=mst?[]:typeof TSEL!=='undefined'&&TSEL&&TSEL.size>1?T.filter(t=>TSEL.has(t.id)&&!AXC.hist.includes(t.id)):[];ms.forEach(t=>add(t,'sel'));
  for(const id of AXC.pin)if(!AXC.hist.includes(id))add(by(id),'pin');
  let clip=null;try{const o=typeof acmPrClip==='function'?acmPrClip():(typeof PR==='object'&&PR.open&&typeof prClip==='function'?prClip():null);if(o&&o.t&&o.c)clip=o}catch(e){}
  const X=[];try{const m=[...(AI.msgs||[])].reverse().find(x=>x.r==='a'&&x.acts&&x.acts.length);if(m)axcByName(m.acts.join(' · '),T,X,3)}catch(e){}
  try{const R=typeof AMX_HOOKS==='object'&&AMX_HOOKS.last?AMX_HOOKS.last():null;if(R){for(const k of(R.masks||[]).slice(0,3))axcByName(k.an+' · '+k.bn,T,X,3);for(const f of R.findings||[])axcByName(f.txt,T,X,3)}}catch(e){}
  for(const t of X)if(!AXC.hist.includes(t.id))add(t,X.indexOf(t)>=0&&(AI.msgs||[]).some(m=>m.r==='a'&&m.acts&&m.acts.length&&new RegExp(axcReEsc(String(t.name).toLowerCase())).test(m.acts.join(' ').toLowerCase()))?'edit':'mix');
  return{mst,C:C.slice(0,8),clip,bars:axcBars(S.loopRange)}}
function axcCtxRow(force){const w=document.getElementById('aip');if(!w||!AXC.on||w.hidden||!AI.open)return;axcSeen();AXC.lastSel=selT;const h=w.querySelector(':scope>.aih');if(!h)return;let X=w.querySelector(':scope>.axcX');
  if(!X){X=document.createElement('div');X.className='axcX';X.setAttribute('role','toolbar');X.setAttribute('aria-label','Context');h.after(X)}
  const L=axcCtxList(),tag={sel:'sel',pin:'',edit:'edit',mix:'mix'},tip={sel:'selected',pin:'pinned',edit:'touched by the last edit',mix:'named by the mix check'};
  let html='<button type="button" class="axcC axcCs'+(AXC.song?' on':'')+'" data-axcx="song" aria-expanded="'+AXC.song+'" title="Song status: tempo, tracks, master numbers from the last mix check">Song<em>'+axcEsc((+S.bpm||0).toFixed(S.bpm%1?1:0))+' BPM</em></button>';
  {const T=S.tracks||[],multi=typeof TSEL!=='undefined'&&TSEL&&TSEL.size>1;for(const id of AXC.hist){const m=id==='__m',t=m?null:T.find(x=>x.id===id),on=id===selT||(!m&&multi&&TSEL.has(id)),p=!m&&AXC.pin.has(id);
    let mt='';if(m){mt='The master: the final output of the song.';try{const R=typeof AMX_HOOKS==='object'&&AMX_HOOKS.last?AMX_HOOKS.last():null,q=R&&(R.master||R.bus);if(q&&isFinite(q.lufs))mt+=' Last mix check: '+(+q.lufs).toFixed(1)+' LUFS, peak '+(+q.peak).toFixed(1)+' dBFS.'}catch(e){}}
    const nm=m?'Master':t.name;html+='<button type="button" role="tab" class="axcC axcTb'+(on?' act':'')+(p?' pin':'')+'" data-axcx="tab" data-id="'+axcEsc(String(id))+'" aria-selected="'+on+'" title="'+axcEsc(m?mt:nm)+(on?' The current track.':' Press to go to this track.')+(m?'':' Shift-press to keep it in scope for the assistant.')+'"><i style="background:'+(m?'#cfd3db':axcEsc(t.color||'#555'))+'"></i>'+axcEsc(nm)+(p?'<em>scope</em>':'')+'<b data-axcxc="'+axcEsc(String(id))+'" title="Close this tab" aria-label="Close">×</b></button>'}}
  for(const c of L.C){const p=AXC.pin.has(c.t.id),w0=c.w.find(x=>x!=='pin');html+='<button type="button" class="axcC'+(p?' pin':'')+'" data-axcx="t" data-id="'+axcEsc(String(c.t.id))+'" aria-pressed="'+p+'" title="'+axcEsc(c.t.name)+': '+c.w.map(x=>tip[x]).join(', ')+'. '+(p?'Pinned as context; press to unpin.':'Press to pin it as context (it also selects it).')+'"><i style="background:'+axcEsc(c.t.color||'#555')+'"></i>'+axcEsc(c.t.name)+(w0&&tag[w0]?'<em>'+tag[w0]+'</em>':'')+'</button>'}
  if(L.bars)html+='<button type="button" class="axcC'+(AXC.loopOn?' pin':'')+'" data-axcx="loop" aria-pressed="'+AXC.loopOn+'" title="Loop range. '+(AXC.loopOn?'In scope for the model; press to leave it out.':'Press to put it in scope.')+'">Bars '+L.bars[0]+'–'+L.bars[1]+'</button>';
  if(L.clip)html+='<button type="button" class="axcC" data-axcx="clip" data-id="'+axcEsc(String(L.clip.t.id))+'" title="Open in the piano roll: '+axcEsc(L.clip.c.name||L.clip.t.name)+'. Press to pin its track.">Clip<em>'+axcEsc(L.clip.c.name||L.clip.t.name)+'</em></button>';
  if(!force&&html===AXC.xsig&&X.isConnected)return;AXC.xsig=html;X.innerHTML=html;if(AXC.song)axcSongPop(true)}
function axcGo(id,shift){if(id==='__m'){if(selT!=='__m')try{selMaster()}catch(e){}axcCtxRow(true);return}
  const t=(S.tracks||[]).find(x=>String(x.id)===String(id));if(!t)return;if(shift){axcPin(t.id);return}
  try{selectTrack(t.id)}catch(e){}axcCtxRow(true)}
function axcPin(id,on){const T=S.tracks||[],t=T.find(x=>String(x.id)===String(id));if(!t)return;const has=AXC.pin.has(t.id);if(on===undefined)on=!has;
  if(on){AXC.pin.add(t.id);try{if(typeof selectTrack==='function')selectTrack(t.id)}catch(e){}
    if(AXC.pin.size>1&&typeof TSEL!=='undefined'){TSEL.clear();for(const x of AXC.pin)TSEL.add(x);try{hdrMark()}catch(e){}}}
  else AXC.pin.delete(t.id);axcCtxRow(true)}
function axcScope(){const T=S.tracks||[],P=[...AXC.pin].map(id=>T.find(t=>t.id===id)).filter(Boolean).map(t=>t.name),B=AXC.loopOn?axcBars(S.loopRange):null;
  return P.length||B?'Scope: '+[P.length?'tracks '+P.join(', '):'',B?'bars '+B[0]+'–'+B[1]:''].filter(Boolean).join('; ')+'.':''}
function axcSongPop(on){const w=document.getElementById('aip');if(!w)return;let P=w.querySelector(':scope>.axcSp');AXC.song=!!on;
  const cs=w.querySelector('.axcCs');if(cs){cs.classList.toggle('on',AXC.song);cs.setAttribute('aria-expanded',String(AXC.song))}
  if(!AXC.song){if(P)P.remove();return}if(!P){P=document.createElement('div');P.className='axcSp';P.setAttribute('role','dialog');P.setAttribute('aria-label','Song');w.appendChild(P)}
  const X=w.querySelector(':scope>.axcX');P.style.top=(X?X.offsetTop+X.offsetHeight+4:48)+'px';P.innerHTML=axcCard()}
function axcDress(){const w=document.getElementById('aip');if(!w||!AXC.on)return;const ta=w.querySelector('textarea');if(ta){ta.placeholder='Ask, or type / for commands';ta.setAttribute('aria-label','Message axolotl; type / for commands, @ for tracks')}
  if(w.dataset.axcOn)return;w.dataset.axcOn='1';
  w.addEventListener('click',e=>{const xc=e.target.closest&&e.target.closest('#aip [data-axcxc]');if(xc){e.preventDefault();e.stopPropagation();const i=AXC.hist.indexOf(xc.dataset.axcxc==='__m'?'__m':AXC.hist.find(x=>String(x)===xc.dataset.axcxc));if(i>=0)AXC.hist.splice(i,1);axcCtxRow(true);return}
  const t=e.target.closest&&e.target.closest('[data-axc],[data-axct],[data-axcab],[data-axcte],[data-axcq],[data-axcg],[data-axcgx],[data-axcx]');
    if(AXC.song&&!(e.target.closest&&e.target.closest('.axcSp,[data-axcx="song"]')))axcSongPop(false);
    if(!t||!w.contains(t))return;e.preventDefault();e.stopPropagation();
    const q=w.querySelector('.aiq'),d=t.dataset;
    if(d.axct!=null){AXC.pal=false;AXC.dr=false;AXC.grid=false;AXC.tab=AXC.tab===d.axct?null:d.axct;axcSync()}
    else if(d.axc!=null)axcRun(AXC.vis[+d.axc]);
    else if(d.axcg!=null)axcRun(AXC.cmds[+d.axcg]);
    else if(d.axcgx!=null){AXC.grid=!AXC.grid;if(AXC.grid){AXC.tab=null;AXC.pal=false;AXC.dr=false}axcSync()}
    else if(d.axcab!=null){const b=q&&q.querySelectorAll('button.asgB')[+d.axcab];if(b)b.click()}
    else if(d.axcte!=null){const b=q&&q.querySelector('button.aisT');if(b)b.click()}
    else if(d.axcq!=null){axcSongPop(false);axcSend(d.axcq)}
    else if(d.axcx==='song')axcSongPop(!AXC.song);
    else if(d.axcx==='mst'){try{selMaster()}catch(e){}}
    else if(d.axcx==='tab')axcGo(d.id,e.shiftKey);
    else if(d.axcx==='t'||d.axcx==='clip')axcPin(d.id,d.axcx==='clip'?true:undefined);
    else if(d.axcx==='loop'){AXC.loopOn=!AXC.loopOn;axcCtxRow(true)}});
  /* capture: runs before the textarea's own Enter-to-send handler; only while something of ours is open */
  w.addEventListener('keydown',e=>{if(!(AXC.pal||AXC.tab||AXC.dr||AXC.grid||AXC.song))return;const k=e.key,ta2=w.querySelector('textarea');
    if(k==='Escape'){e.preventDefault();e.stopPropagation();if(AXC.song){axcSongPop(false);return}if(AXC.pal&&ta2&&/^\//.test(ta2.value)){ta2.value='';ta2.style.height=''}
      if(AXC.dr&&ta2)AXC.sup=ta2.value;AXC.pal=false;AXC.tab=null;AXC.f='';AXC.dr=false;AXC.picks=[];AXC.grid=false;axcSync();return}
    if(!(AXC.pal||AXC.dr)||!e.target||e.target.tagName!=='TEXTAREA')return;const n=AXC.vis.length;
    if(k==='ArrowDown'||k==='ArrowUp'){if(!n)return;e.preventDefault();e.stopPropagation();
      AXC.hi=AXC.dr?(AXC.hi<0?(k==='ArrowDown'?0:n-1):(AXC.hi+(k==='ArrowDown'?1:n-1))%n):(AXC.hi+(k==='ArrowDown'?1:n-1))%n;axcSync();return}
    if(k==='Tab'&&AXC.dr&&n&&!e.shiftKey){e.preventDefault();e.stopPropagation();const c=AXC.vis[Math.max(0,AXC.hi)];if(c.kind==='trk'){axcPickTrack(c);return}
      ta2.value=c.q;AXC.sup=c.q;AXC.dr=false;AXC.picks=[];try{ta2.dispatchEvent(new Event('input'))}catch(x){}try{ta2.setSelectionRange(c.q.length,c.q.length)}catch(x){}axcSync();return}
    if(k==='Enter'&&!e.shiftKey&&n&&(AXC.pal||AXC.hi>=0)){e.preventDefault();e.stopPropagation();axcRun(AXC.vis[AXC.pal?AXC.hi:AXC.hi])}},true);
  if(ta){ta.addEventListener('input',()=>{const v=ta.value;if(/^\//.test(v)){const f=v.slice(1).trim().toLowerCase();AXC.dr=false;AXC.picks=[];if(!AXC.pal||f!==AXC.f){AXC.pal=true;AXC.tab=null;AXC.grid=false;if(f!==AXC.f)AXC.hi=0;AXC.f=f;axcSync()}}
      else{if(AXC.pal){AXC.pal=false;AXC.f='';axcSync()}axcDrawer(ta)}});
    ta.addEventListener('focus',()=>{try{axcCtxRow()}catch(e){}})}}
function axcBtn(){if(!AXC.on)return;const b=document.getElementById('bAI');if(b)b.title='Axolotl, the assistant: mix check, gain staging, EQ carving, mastering to a target, sidechain and glue, writing and arrangement. Every edit can be undone.'}
if(typeof aisChips==='function'){const _c=aisChips;aisChips=function(){const r=_c.apply(this,arguments);try{axcSync()}catch(e){}return r}}
{const _o=aiOpen;aiOpen=function(){const r=_o.apply(this,arguments);try{axcDress();axcSync();axcBtn();axcCtxRow()}catch(e){}return r}}
{const _r=aiRender;aiRender=function(){const r=_r.apply(this,arguments);try{axcDress();const ta=axcTa();if(AXC.dr&&ta&&!ta.value){AXC.dr=false;AXC.picks=[];AXC.sup=null}axcSync();axcWelcome();axcCtxRow()}catch(e){}return r}}
/* clicks on the chat while a command list is open only close the list (Ilja 14 Dec 17:16: a click just above the open
   Mix list ran a report card's button such as "Fix gain staging"); window capture runs before every chat handler */
function axcIsOpen(){return!!(AXC.tab||AXC.pal||(AXC.dr&&AXC.vis.length)||AXC.grid)}
function axcClose(){const ta=axcTa();if(AXC.pal&&ta&&/^\//.test(ta.value)){ta.value='';ta.style.height=''}if(AXC.dr&&ta)AXC.sup=ta.value;AXC.pal=false;AXC.tab=null;AXC.f='';AXC.dr=false;AXC.picks=[];AXC.grid=false;axcSync()}
function axcEatAt(e){const t=e.target;return AXC.on&&t&&t.closest&&!!t.closest('#aip .aim')}
window.addEventListener('pointerdown',e=>{AXC.eat=false;if(!axcIsOpen()||!axcEatAt(e))return;AXC.eat=true;e.preventDefault();e.stopPropagation();axcClose()},true);
window.addEventListener('mousedown',e=>{if(AXC.eat){e.preventDefault();e.stopPropagation()}},true);
window.addEventListener('click',e=>{if(!AXC.eat)return;AXC.eat=false;e.preventDefault();e.stopPropagation()},true);
/* Undo on a message takes back exactly that message's edits (Ilja 14 Dec 17:16: undo sometimes did nothing): each answer
   remembers the first undo snapshot its edits pushed; Undo steps back past it, together with any later step on top of it
   (slider moves, A/B, later answers, which are marked undone too). The old one-step undo stays for older messages. */
if(typeof pushUndo==='function'){const _p=pushUndo;pushUndo=function(){const r=_p.apply(this,arguments);AXC.pushN++;return r}}
if(typeof aiSend==='function'){const _s=aiSend;aiSend=async function(){const n0=AXC.pushN,m0=(AI.msgs||[]).length;let r;try{r=await _s.apply(this,arguments)}finally{try{const k=AXC.pushN-n0;
  if(k>0){const ref=UNDO[Math.max(0,UNDO.length-k)];for(let i=m0;i<AI.msgs.length;i++){const m=AI.msgs[i];if(m&&m.r==='a'&&!m.uref)m.uref=ref}}}catch(e){}}return r}}
window.addEventListener('click',e=>{const u=e.target&&e.target.closest&&e.target.closest('#aip [data-aiundo]');if(!u||!AXC.on)return;const m=AI.msgs[+u.dataset.aiundo];if(!m||!m.uref)return;
  e.preventDefault();e.stopPropagation();if(AI.busy)return;
  if(!UNDO.includes(m.uref)){m.acts=[];m.t=(m.t||'')+' (already undone)';aiRender();return}
  while(UNDO.length&&UNDO.includes(m.uref))undo();
  for(const x of AI.msgs)if(x&&x.r==='a'&&x.uref&&!UNDO.includes(x.uref)&&x.acts&&x.acts.length){const o=x!==m;x.acts=[];x.t=(x.t||'')+(o?' (undone with an earlier answer)':' (undone)');if(x.card){x.card.g=0;x.card.hist=[];x.card.cur=1;x.card.amt=1}}
  aiRender()},true);
/* the selection changes the cards: the existing selectTrack and hdrMark calls (no observers) */
if(typeof selectTrack==='function'){const _f=selectTrack;selectTrack=function(){const r=_f.apply(this,arguments);try{if(AI.open)axcCtxRow()}catch(e){}return r}}
if(typeof selMaster==='function'){const _f=selMaster;selMaster=function(){const r=_f.apply(this,arguments);try{if(AI.open)axcCtxRow()}catch(e){}return r}}
if(typeof renderHeaders==='function'){const _f=renderHeaders;renderHeaders=function(){const r=_f.apply(this,arguments);try{if(AI.open)axcCtxRow()}catch(e){}return r}}
if(typeof renderFx==='function'){const _f=renderFx;renderFx=function(){const r=_f.apply(this,arguments);try{if(AI.open&&selT!==AXC.lastSel)axcCtxRow()}catch(e){}return r}}
if(typeof hdrMark==='function'){const _f=hdrMark;hdrMark=function(){const r=_f.apply(this,arguments);try{if(AI.open)axcCtxRow()}catch(e){}return r}}
/* persona: an engineer talking to an engineer */
{const _s=AISYS;AISYS=function(){let t=_s.apply(this,arguments);if(!AXC.on)return t;
  return t+' The user is an experienced producer and mix engineer. Answer in precise technical language with numbers (dB, dBFS, LUFS, dBTP, Hz, ms, ratios, bars); no beginner explanations'+((window.AIS&&AIS.teach)?' beyond what teaching mode asks for':' (teaching mode is off)')+'. Keep the axolotl touch to a minimum. To an open question such as what the song needs, answer first with the two or three most important issues, measured (from last_mix_check when it has a result; never start analyze_mix unless the user asked for a mix check, and never while the song plays), then name the fix.'+(()=>{const sc=axcScope();return sc?'\n'+sc+' The user pinned this in the chat: work on it unless the request names something else; it overrides a default scope.':''})()}}
/* the built-in help answer as a command list */
{const _l=aiLocal;aiLocal=function(q){const x=_l.apply(this,arguments);if(!AXC.on||typeof x!=='string'||!/^I can do risers/.test(x))return x;
  const sel=(x.match(/Selected track: ([^.]*)\./)||[])[1]||'none',apx=!!(window.AIS&&AIS.list.some(s=>s.id==='apx')),asg=typeof ASG==='object'&&ASG.on,acm=typeof ACM==='object'&&ACM.on;
  return'Commands (type / in the box for the full list):'+(apx?' “check my mix” (peak dBFS, LUFS, crest and 9 bands per track, masking pairs), “fix gain staging” (mix peak to -6 dBFS pre-master, faders untouched), “carve EQ space”, “master it for techno” or “master for streaming” (-14 LUFS, -1 dBTP),':'')+
   (asg?' “sidechain bass to kick, 3 ways”, “glue the drums”, “duck the reverb under the lead”,':'')+(acm?' “neo-soul chords for 8 bars”, “a melody over the chords”, bass lines and arps,':'')+(apx?' “write trap drums”, “arrange my loop”, “make a warm pad”,':'')+
   ' plus risers, impacts, breakdowns, tempo, fader moves, mute/solo, reverb and delay on the selected track.'+(apx?' “teach me” adds the reasoning to every edit.':'')+' Selected track: '+sel+'.'}}
{const st=document.createElement('style');st.id='axcCss';st.textContent=
  '#aip.axc>.aiq{display:none}#aip>.axcB{position:relative;z-index:1;display:flex;flex-direction:column;gap:6px;padding:4px 12px 0}'+
  '#aip .axcB button{font:inherit;text-transform:none;letter-spacing:0;white-space:normal;min-width:0}'+
  '#aip .axcAB{display:flex;flex-wrap:wrap;gap:5px}#aip .axcAB[hidden]{display:none}'+
  '#aip .axcAB button{height:24px;min-height:24px;padding:0 9px;border-radius:7px;background:#171a22;border:1px solid rgba(255,154,60,.45);color:#e4e7ef;font-size:12px}#aip .axcAB button:hover{background:#222735}#aip .axcAB button.on{background:#3a2a1a;border-color:#ff9a3c;color:#fff}'+
  '#aip .axcL{background:#171a22;border:1px solid rgba(255,255,255,.1);border-radius:10px;max-height:300px;overflow-y:auto;overflow-x:hidden;overscroll-behavior:contain;scrollbar-width:thin}#aip .axcL[hidden]{display:none}'+
  '#aip .axcL button{display:flex;flex-direction:column;align-items:flex-start;gap:1px;width:100%;height:auto;min-height:0;margin:0;padding:7px 11px;border:0;border-bottom:1px solid rgba(255,255,255,.06);border-radius:0;background:transparent;color:#e4e7ef;text-align:left;cursor:pointer;position:relative}'+
  '#aip .axcL button:last-of-type{border-bottom:0}#aip .axcL button:hover,#aip .axcL button.hv{background:#222735}#aip .axcL b{font-weight:500;font-size:13px;line-height:17px;padding-right:58px}#aip .axcL small{color:#8a90a0;font-size:11.5px;line-height:15px}'+
  '#aip .axcL i{position:absolute;right:11px;top:8px;font-style:normal;font-size:10.5px;color:#6f7482}#aip .axcH{padding:6px 11px;font-size:11px;color:#6f7482;border-top:1px solid rgba(255,255,255,.06)}#aip .axcL>.axcH:first-child{border-top:0}'+
  '#aip .axcT{display:flex;gap:6px;align-items:stretch}#aip .axcTabs{flex:1;min-width:0;display:flex;background:#171a22;border:1px solid rgba(255,255,255,.1);border-radius:10px;overflow:hidden}'+
  '#aip .axcTabs button{flex:1 1 0;min-width:0;height:30px;min-height:30px;padding:0;margin:0;border:0;border-right:1px solid rgba(255,255,255,.07);border-radius:0;background:transparent;color:#aab0bf;font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}'+
  '#aip .axcTabs button:last-child{border-right:0}#aip .axcTabs button:hover{background:#1f2330;color:#fff}#aip .axcTabs button.on{background:#252a37 linear-gradient(#4cc9f0,#4cc9f0) no-repeat 0 100%/100% 2px;color:#fff;font-weight:600}#aip .axcTabs button.nil{color:#5d6270}'+
  '#aip .axcTe{flex:none;height:32px;min-height:32px;padding:0 9px;border-radius:10px;background:#171a22;border:1px solid rgba(255,255,255,.1);color:#9aa0ae;font-size:11.5px}#aip .axcTe:hover{color:#fff}#aip .axcTe.on{color:#4cc9f0;border-color:rgba(76,201,240,.55);background:#16232c}'+
  '#aip.axc .aim>.aiw{margin:16px 2px auto;text-align:left;align-items:stretch;padding:0;gap:6px;color:#aab0bf}#aip.axc .aiw>b{font-size:15px}#aip.axc .aiw>span{line-height:1.45}'+
  '#aip .axcS{margin-top:6px;background:#171a22;border:1px solid rgba(255,255,255,.1);border-radius:10px;padding:9px 11px;font-size:12px;color:#9aa0ae;display:flex;flex-direction:column;gap:3px}'+
  '#aip .axcS .axcSt{font-size:10.5px;letter-spacing:.12em;color:#6f7482;margin-bottom:2px}#aip .axcS .axcKv{display:grid;grid-template-columns:1fr 1fr;gap:2px 14px}#aip .axcS .axcMx{margin-top:4px;padding-top:5px;border-top:1px solid rgba(255,255,255,.07)}'+
  '#aip .axcS .axcKv>span,#aip .axcS .axcSl{display:flex;align-items:baseline;border:0;padding:0;margin:0;background:none;justify-content:space-between;gap:6px;min-width:0}#aip .axcS b{font-weight:500;color:#e4e7ef;font-size:12.5px;font-variant-numeric:tabular-nums;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}'+
  '#aip .axcS .axcSl b i{display:inline-block;width:8px;height:8px;border-radius:2px;margin-right:5px;vertical-align:0}#aip .axcS .axcKv>span.axcWd{grid-column:1/-1}#aip .axcS .axcKv>span,#aip .axcS .axcSl>span{white-space:nowrap}#aip .axcS b.axcW{color:#ff8a7a}'+
  '#aip .axcS .axcNd{margin-top:5px;padding-top:6px;border-top:1px solid rgba(255,255,255,.07);color:#ffb86b;line-height:1.4}#aip .axcS .axcNd.axcOk{color:#7be0b0}'+
  '#aip .axcS .axcRn{margin-top:5px;padding-top:6px;border-top:1px solid rgba(255,255,255,.07);display:flex;align-items:center;justify-content:space-between;gap:8px}'+
  '#aip .axcS .axcRn button{height:24px;min-height:24px;padding:0 10px;border-radius:7px;background:#222735;border:1px solid rgba(76,201,240,.5);color:#e8f8ff;font-size:12px;flex:none}#aip .axcS .axcRn button:hover{background:#2a3242}'+
  '#aip.axc>.aih .aictx{display:none}#aip>.axcX{position:relative;z-index:1;flex:none;display:flex;flex-wrap:wrap;align-content:flex-start;gap:5px;padding:7px 12px;max-height:67px;overflow:hidden;background:#101116;border-bottom:1px solid rgba(255,255,255,.07)}'+
  '#aip .axcX button,#aip .axcG button,#aip .axcSp button{font:inherit;text-transform:none;letter-spacing:0;min-width:0}'+
  '#aip .axcX .axcC{flex:none;max-width:100%;height:24px;min-height:24px;margin:0;padding:0 8px;border-radius:7px;background:#1c1f28;border:1px solid rgba(255,255,255,.1);color:#e4e7ef;font-size:11.5px;display:inline-flex;align-items:center;gap:5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;cursor:pointer}'+
  '#aip .axcX .axcC:hover{background:#252a37}#aip .axcX .axcC i{flex:none;width:7px;height:7px;border-radius:2px}#aip .axcX .axcC em{font-style:normal;color:#8a90a0;overflow:hidden;text-overflow:ellipsis}#aip .axcX .axcC.pin{border-color:#4cc9f0;background:#16232c}#aip .axcX .axcCs.on{border-color:#4cc9f0;background:#252a37}'+
  '#aip .axcX .axcTb{max-width:150px;padding-right:4px}#aip .axcX .axcTb.pin{border-style:dashed}#aip .axcX .axcTb.act{background:#1d3140;border-color:#4cc9f0;color:#fff}#aip .axcX .axcTb b{flex:none;width:14px;height:14px;line-height:13px;text-align:center;border-radius:4px;color:#8a90a0;font-weight:400;opacity:0}#aip .axcX .axcTb:hover b,#aip .axcX .axcTb.act b{opacity:1}#aip .axcX .axcTb b:hover{background:#3a4152;color:#fff}'+
  '#aip.axcOpen .aim{opacity:.45}'+
  '#aip>.axcSp{position:absolute;left:12px;right:12px;z-index:6;max-height:calc(100% - 150px);overflow-y:auto;overflow-x:hidden;overscroll-behavior:contain;background:#171a22;border:1px solid rgba(76,201,240,.45);border-radius:10px}#aip>.axcSp .axcS{margin:0;border:0}'+
  '#aip>.axcG{display:none}#aip.axcGo>.aim{display:none}#aip.axcGo>.axcG{display:block;position:relative;z-index:1;flex:1 1 auto;min-height:0;overflow-y:auto;overflow-x:hidden;overscroll-behavior:contain;scrollbar-width:thin;padding:0 12px 8px;background:#101116}'+
  '#aip .axcG .axcGt{font-size:10.5px;letter-spacing:.12em;color:#6f7482;margin:10px 2px 5px}#aip .axcG .axcGr{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:6px}'+
  '#aip .axcG .axcGr button{display:flex;flex-direction:column;align-items:flex-start;justify-content:flex-start;gap:2px;height:auto;min-height:50px;margin:0;padding:7px 9px;border-radius:9px;background:#1c1f28;border:1px solid rgba(255,255,255,.08);color:#e4e7ef;text-align:left;white-space:normal;cursor:pointer;overflow:hidden}'+
  '#aip .axcG .axcGr button:hover{background:#252a37;border-color:rgba(76,201,240,.4)}#aip .axcG b{font-weight:500;font-size:12.5px;line-height:16px}#aip .axcG small{color:#8a90a0;font-size:11px;line-height:14px;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical;overflow:hidden}#aip .axcG .axcH{border-top:0;padding:10px 2px 0}'+
  '#aip .axcT .axcGx{flex:none;width:32px;height:32px;min-height:32px;padding:0;margin:0;border-radius:10px;background:#171a22;border:1px solid rgba(255,255,255,.1);color:#9aa0ae;display:flex;align-items:center;justify-content:center}#aip .axcT .axcGx svg{fill:currentColor}#aip .axcT .axcGx:hover{color:#fff}#aip .axcT .axcGx.on{color:#4cc9f0;border-color:rgba(76,201,240,.55);background:#16232c}'+
  '#aip .axcL mark{background:none;color:#4cc9f0}#aip .axcL.axcDr button{padding:6px 11px}#aip .axcL.axcDr small{display:block;max-width:100%;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#aip.axcSim .axcL small,#aip.axcSim .axcG small{display:none}#aip.axcSim .axcG .axcGr button{min-height:34px}#aip .axcTabs button{flex:1 1 auto;padding:0 4px}#aip .axcT .axcTe{padding:0 8px}';
 document.head.appendChild(st)}
try{axcBtn()}catch(e){}
/* ===== end task AXC ===== */
