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
const AXC={on:typeof UI!=='object'||!UI||UI.axcX!==false,tab:null,pal:false,f:'',hi:0,cmds:[],vis:[],sig:'',res:null,t:0};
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
/* the console under the messages: compare row, list, tabs */
function axcSync(){const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq');if(!q)return;
  if(!AXC.on){w.classList.remove('axc');const o=w.querySelector('.axcB');if(o)o.remove();return}
  w.classList.add('axc');let B=w.querySelector(':scope>.axcB');if(!B){B=document.createElement('div');B.className='axcB';B.innerHTML='<div class="axcAB"></div><div class="axcL" role="listbox" hidden></div><div class="axcT"><div class="axcTabs" role="tablist"></div></div>';q.after(B)}
  const sig=q.innerHTML+'|'+AXC.tab+'|'+AXC.pal+'|'+AXC.f+'|'+AXC.hi;if(sig===AXC.sig&&B.isConnected)return;AXC.sig=sig;AXC.cmds=axcCollect(q);
  const ab=B.querySelector('.axcAB'),A=[...q.querySelectorAll('button.asgB')];ab.hidden=!A.length;ab.innerHTML=A.map((b,i)=>'<button type="button" data-axcab="'+i+'" class="'+(b.classList.contains('on')?'on':'')+'">'+axcEsc(b.textContent)+'</button>').join('');
  const T=q.querySelector('button.aisT'),tb=B.querySelector('.axcTabs');
  tb.innerHTML=AXC_G.map(g=>{const n=AXC.cmds.filter(c=>c.g===g).length;return'<button type="button" role="tab" data-axct="'+g+'" aria-selected="'+(AXC.tab===g&&!AXC.pal)+'" class="'+(AXC.tab===g&&!AXC.pal?'on':'')+(n?'':' nil')+'" title="'+g+': '+n+' command'+(n===1?'':'s')+'">'+g+'</button>'}).join('');
  let te=B.querySelector('.axcTe');if(T){if(!te){te=document.createElement('button');te.type='button';te.className='axcTe';te.dataset.axcte='1';B.querySelector('.axcT').appendChild(te)}
    const on=T.classList.contains('on');te.classList.toggle('on',on);te.textContent='Teach';te.title=on?'Teaching mode is on: every edit comes with its reasoning. Click to turn it off.':'Teaching mode: explain every edit with its numbers';te.setAttribute('aria-pressed',String(on))}else if(te)te.remove();
  const Lh=B.querySelector('.axcL');let V=[];
  if(AXC.pal){const f=AXC.f;const sc=c=>{const t=c.t.toLowerCase();return t.startsWith(f)?0:t.includes(f)?1:2};V=AXC.cmds.filter(c=>!f||(c.t+' '+c.s+' '+c.g).toLowerCase().includes(f)).map((c,i)=>[c,i]).sort((x,y)=>(f?sc(x[0])-sc(y[0]):0)||x[1]-y[1]).map(x=>x[0]);if(AXC.hi>=V.length)AXC.hi=Math.max(0,V.length-1)}
  else if(AXC.tab)V=AXC.cmds.filter(c=>c.g===AXC.tab);
  AXC.vis=V;Lh.hidden=!(AXC.pal||AXC.tab);
  Lh.innerHTML=V.length?V.map((c,i)=>'<button type="button" role="option" data-axc="'+i+'" class="'+(AXC.pal&&i===AXC.hi?'hv':'')+'">'+(AXC.pal?'<i>'+c.g+'</i>':'')+'<b>'+axcEsc(c.t)+'</b><small>'+axcEsc(c.s)+'</small></button>').join('')+(AXC.pal?'<div class="axcH">↑↓ choose · Enter run · Esc close · '+V.length+' of '+AXC.cmds.length+'</div>':'')
    :'<div class="axcH">'+(AXC.pal?'No command matches. Enter sends the text as it is.':'No commands here in this view.')+'</div>';
  if(AXC.pal){const h=Lh.querySelector('.hv');if(h)try{h.scrollIntoView({block:'nearest'})}catch(e){}}}
function axcRun(c){if(!c)return;const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq');AXC.tab=null;AXC.pal=false;AXC.f='';
  const ta=w&&w.querySelector('textarea');if(ta&&/^\//.test(ta.value)){ta.value='';ta.style.height=''}
  const b=c.src&&q&&[...q.querySelectorAll('button[data-aiq]')].find(x=>x.dataset.aiq===c.src);if(b)b.click();else aiSend(c.q);axcSync()}
function axcSend(t){const q=document.querySelector('#aip .aiq'),b=q&&[...q.querySelectorAll('button[data-aiq]')].find(x=>x.dataset.aiq===t);if(b)b.click();else aiSend(t)}
/* the welcome: technical line and the THIS SONG card */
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
  kv.push(['Loop',S.loopRange&&typeof AIBAR==='function'?'bars '+AIBAR(S.loopRange.a)+'–'+(AIBAR(S.loopRange.b)-1):'off']);
  let R=null;try{R=typeof AMX_HOOKS==='object'&&AMX_HOOKS.last?AMX_HOOKS.last():null}catch(e){}
  if(R&&R!==AXC.res){AXC.res=R;AXC.t=Date.now()}let stale=false;try{stale=!!R&&typeof AMX==='object'&&typeof amxSig==='function'&&AMX.sig!==amxSig()}catch(e){}
  let h='<div class="axcS"><div class="axcSt">THIS SONG</div><div class="axcKv">'+kv.map(x=>'<span>'+x[0]+'<b>'+axcEsc(x[1])+'</b></span>').join('')+'</div>'+
   '<div class="axcSl"><span>Selected</span><b>'+(sel?'<i style="background:'+axcEsc(sel.color||'#555')+'"></i>'+axcEsc(sel.name):'none')+'</b></div>';
  if(R&&R.bus){const m=R.master||R.bus;h+='<div class="axcKv axcMx"><span>Master<b>'+f1(m.lufs)+' LUFS</b></span><span>Peak<b class="'+(m.peak>-1?'axcW':'')+'">'+f1(m.peak)+' dBFS</b></span>'+
     '<span>Crest<b>'+f1(R.bus.crest)+' dB</b></span><span>Window<b>'+(R.bars?R.bars+' bars':'–')+'</b></span><span class="axcWd">Mix check<b>'+(AXC.t?axcAgo(Date.now()-AXC.t):'cached')+(stale?', song changed since':'')+'</b></span></div>';
    const N=axcNeeds(R);h+='<div class="axcNd'+(N.length?'':' axcOk')+'">'+(N.length?'Needs: '+axcEsc(N.join('; '))+'.':'Needs: nothing flagged; headroom fine, no masking pairs.')+'</div>';
    if(stale)h+='<div class="axcRn"><span>Re-run to measure the current song.</span><button type="button" data-axcq="Check my mix">Re-check</button></div>'}
  else h+='<div class="axcRn"><span>Mix check: not run</span><button type="button" data-axcq="Check my mix">Check my mix</button></div>';
  return h+'</div>'}
function axcWelcome(){if(!AXC.on)return;const x=document.querySelector('#aip .aim>.aiw');if(!x)return;
  x.innerHTML='<b>Hi, I’m axolotl.</b><span>I work on the session directly: gain structure, masking, dynamics, loudness, arrangement and writing. Every edit is one undo step.</span>'+axcCard()}
function axcDress(){const w=document.getElementById('aip');if(!w||!AXC.on)return;const ta=w.querySelector('textarea');if(ta){ta.placeholder='Ask, or type / for commands';ta.setAttribute('aria-label','Message axolotl; type / for commands')}
  if(w.dataset.axc)return;w.dataset.axc='1';
  w.addEventListener('click',e=>{const t=e.target.closest&&e.target.closest('[data-axc],[data-axct],[data-axcab],[data-axcte],[data-axcq]');if(!t||!w.contains(t))return;e.preventDefault();e.stopPropagation();
    const q=w.querySelector('.aiq'),d=t.dataset;
    if(d.axct!=null){AXC.pal=false;AXC.tab=AXC.tab===d.axct?null:d.axct;axcSync()}
    else if(d.axc!=null)axcRun(AXC.vis[+d.axc]);
    else if(d.axcab!=null){const b=q&&q.querySelectorAll('button.asgB')[+d.axcab];if(b)b.click()}
    else if(d.axcte!=null){const b=q&&q.querySelector('button.aisT');if(b)b.click()}
    else if(d.axcq!=null)axcSend(d.axcq)});
  /* capture: runs before the textarea's own Enter-to-send handler; only while the list or the palette is open */
  w.addEventListener('keydown',e=>{if(!(AXC.pal||AXC.tab))return;const k=e.key;
    if(k==='Escape'){e.preventDefault();e.stopPropagation();const ta2=w.querySelector('textarea');if(AXC.pal&&ta2&&/^\//.test(ta2.value)){ta2.value='';ta2.style.height=''}AXC.pal=false;AXC.tab=null;AXC.f='';axcSync();return}
    if(!AXC.pal||!e.target||e.target.tagName!=='TEXTAREA')return;
    if(k==='ArrowDown'||k==='ArrowUp'){e.preventDefault();e.stopPropagation();const n=AXC.vis.length;if(n){AXC.hi=(AXC.hi+(k==='ArrowDown'?1:n-1))%n;axcSync()}return}
    if(k==='Enter'&&!e.shiftKey&&AXC.vis.length){e.preventDefault();e.stopPropagation();axcRun(AXC.vis[AXC.hi])}},true);
  if(ta)ta.addEventListener('input',()=>{const v=ta.value;if(/^\//.test(v)){const f=v.slice(1).trim().toLowerCase();if(!AXC.pal||f!==AXC.f){AXC.pal=true;AXC.tab=null;if(f!==AXC.f)AXC.hi=0;AXC.f=f;axcSync()}}else if(AXC.pal){AXC.pal=false;AXC.f='';axcSync()}})}
function axcBtn(){if(!AXC.on)return;const b=document.getElementById('bAI');if(b)b.title='Axolotl, the assistant: mix check, gain staging, EQ carving, mastering to a target, sidechain and glue, writing and arrangement. Every edit can be undone.'}
if(typeof aisChips==='function'){const _c=aisChips;aisChips=function(){const r=_c.apply(this,arguments);try{axcSync()}catch(e){}return r}}
{const _o=aiOpen;aiOpen=function(){const r=_o.apply(this,arguments);try{axcDress();axcSync();axcBtn()}catch(e){}return r}}
{const _r=aiRender;aiRender=function(){const r=_r.apply(this,arguments);try{axcDress();axcSync();axcWelcome()}catch(e){}return r}}
/* persona: an engineer talking to an engineer */
{const _s=AISYS;AISYS=function(){let t=_s.apply(this,arguments);if(!AXC.on)return t;
  return t+' The user is an experienced producer and mix engineer. Answer in precise technical language with numbers (dB, dBFS, LUFS, dBTP, Hz, ms, ratios, bars); no beginner explanations'+((window.AIS&&AIS.teach)?' beyond what teaching mode asks for':' (teaching mode is off)')+'. Keep the axolotl touch to a minimum. To an open question such as what the song needs, answer first with the two or three most important issues, measured (use a fresh analyze_mix result when one exists, and never analyze while the song plays), then name the fix.'}}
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
  '#aip .axcS .axcRn button{height:24px;min-height:24px;padding:0 10px;border-radius:7px;background:#222735;border:1px solid rgba(76,201,240,.5);color:#e8f8ff;font-size:12px;flex:none}#aip .axcS .axcRn button:hover{background:#2a3242}';
 document.head.appendChild(st)}
try{axcBtn()}catch(e){}
/* ===== end task AXC ===== */
