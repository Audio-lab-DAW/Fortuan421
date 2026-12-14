/* ===== task ACM (Ilja, 14 Dec 2026: the assistant helps with chords and melodies) =====
   The assistant learns music: chords from the 48 built-in chord sets and your own sets (CMB_LIB, task CPS), melodies, bass lines and
   arps from the piano roll's Generate engine (gnxMeMake, task GNX), so they follow the song's chord track (S.chords). It also opens the
   Generate window with a genre and a part. Works three ways: the built-in rules (no AI connected), the AI tools (list_chord_sets,
   write_chords, write_melody, load_chord_set, open_generate), and from the piano roll (button in the Create group: the chat then
   writes into the open clip, with quick chips for chords and melodies).
   CPU: nothing per frame, no timer, no canvas, no light of its own; work happens only on a request. The piano roll button copies the
   assistant icon from #bAI (task LVA owns that icon and the chat's axolotl look).
   Off: UI.acmX=false (rules, tools and the button stay out after a reload). ACM_HOOKS.info(). */
const ACM={on:typeof UI!=='object'||!UI||UI.acmX!==false,last:null,key:null,ico:null,q:'',
  PROG:[[1,5,6,4],[1,6,4,5],[6,4,1,5],[1,4,6,5],[1,6,2,5],[4,5,3,6],[1,3,4,5],[2,5,1,6],[1,4,1,5],[6,5,4,5]],
  /* minor keys (pad 1 = i, 3 = III, 6 = VI, 7 = VII): the progressions minor songs really use, none through the diminished ii (review ASR) */
  PROGM:[[1,6,3,7],[1,7,6,7],[1,4,6,5],[1,6,7,5],[1,3,7,6],[6,7,1,1],[1,4,7,3],[1,5,6,4],[1,7,6,5],[4,1,5,1]],
  /* style words that are not in a set's own name */
  AL:[['jazz','Jazz ii-V-I'],['soul','Neo-soul'],['neo soul','Neo-soul'],['r&b','R&B slow jam'],['rnb','R&B slow jam'],['hip hop','Boom bap'],['hip-hop','Boom bap'],['hiphop','Boom bap'],
   ['lo-fi','Lofi'],['lo fi','Lofi'],['dnb','Liquid DnB'],['drum and bass','Liquid DnB'],['drum & bass','Liquid DnB'],['house','Deep house'],['techno','Melodic techno'],['edm','Progressive'],
   ['sad','Emo trap'],['happy','Pop four'],['epic','Cinematic epic'],['cinematic','Cinematic epic'],['film','Film piano'],['ambient','Ambient lydian'],['garage','UK garage'],['dub','Dub techno'],
   ['rock','Rock power'],['country','Folk & country'],['folk','Folk & country'],['disco','Nu-disco'],['latin','Bossa nova'],['bossa','Bossa nova'],['dark','Techno drone'],['rave','Rave stabs'],
   ['dubstep','Bass music'],['hardstyle','Rave stabs'],['hardcore','Rave stabs'],['psy','Trance'],['80s','Synthwave'],['retro','Synthwave'],['pop','Pop four'],['minor','Pop minor'],['chill','Lofi'],['blues','Jazz blues']],
  /* genre words for the Generate engine (GNX.G keys) */
  GA:[['house','House'],['techno','Techno'],['euro','Eurotechno'],['trap','Trap'],['drill','Trap'],['phonk','Phonk'],['dnb','Drum & bass'],['drum and bass','Drum & bass'],['drum & bass','Drum & bass'],['liquid','Drum & bass'],
   ['afro','Afrobeats'],['amapiano','Afrobeats'],['lofi','Lo-fi hip-hop'],['lo-fi','Lo-fi hip-hop'],['lo fi','Lo-fi hip-hop'],['hip hop','Lo-fi hip-hop'],['boom bap','Lo-fi hip-hop'],['pop','Pop'],['psy','Psytrance'],['trance','Psytrance'],
   ['hardstyle','Hardcore / hardstyle'],['hardcore','Hardcore / hardstyle'],['rave','Hardcore / hardstyle']],
  ROLE:{lead:['Melody','saw'],hook:['Hook','keys'],pluck:['Pluck','pluck'],arp:['Arp','pluck'],bassl:['Bass line','bass']}};
const ACM_HOOKS={};
const acmLow=s=>String(s||'').toLowerCase();
const acmWord=(s,w)=>new RegExp('(^|[^a-z0-9])'+w.replace(/[.*+?^${}()|[\]\\]/g,'\\$&')+'($|[^a-z0-9])').test(s);
/* every chord set by its chord-memory index (own sets first, then the built-in ones) */
function acmSetsAll(){try{const N=cmbCount(),out=[];for(let i=0;i<N;i++){const M=cmbMeta(i);if(M)out.push({i,name:M.name,g:M.g})}return out}catch(e){return[]}}
function acmFamily(g){try{return g>=0&&CMB_LIBG[g]?CMB_LIBG[g][0]:'Your sets'}catch(e){return''}}
/* the set a request means: a set's own name first, then the style words */
function acmFindSet(q){const s=acmLow(q),L=acmSetsAll();if(!L.length)return null;let best=null,bs=0;
  for(const x of L){const n=acmLow(x.name);let sc=0;if(n.length>2&&s.includes(n))sc=100+n.length;else{for(const w of n.split(/[^a-z0-9&-]+/))if(w.length>=4&&acmWord(s,w))sc=Math.max(sc,10+w.length)}if(sc>bs){bs=sc;best=x}}
  if(best)return best;for(const[w,nm]of ACM.AL)if(acmWord(s,w)){const x=L.find(y=>y.name===nm);if(x)return x}return null}
function acmFindGenre(q,set){const s=acmLow(q)+' '+acmLow(set&&set.name);try{for(const k of Object.keys(GNX.G))if(acmWord(s,acmLow(k)))return k}catch(e){return null}
  for(const[w,g]of ACM.GA)if(acmWord(s,w)&&GNX.G[g])return g;return null}
/* a set's key as {root, scale name, minor}; the melody scale is one the Generate engine knows */
function acmSetKey(S0){const cf=S0&&S0.cfg||{},ks=cf.ks||'',sc=(typeof CMB_SC==='object'&&CMB_SC[ks])?CMB_SC[ks][0]:null;let root=cf.kr|0,minor=false,mel='major';
  if(sc){minor=sc.includes(3)&&!sc.includes(4)}else{const c=S0&&S0.ch&&S0.ch[0];if(c){root=c.r|0;minor=/^m(?!aj)|min|dim/.test(String(c.q))}}
  if(SCALES[ks])mel=ks;else if(ks==='blues')mel='minor pentatonic';else if(minor)mel=sc&&sc.includes(9)&&sc.includes(10)?'dorian':'minor';else mel='major';
  return{root,scale:mel,minor,name:ks}}
function acmNN(r){return['C','C#','D','Eb','E','F','F#','G','Ab','A','Bb','B'][((r|0)%12+12)%12]}
function acmQiv(q){try{return cmbQ(q)[3]}catch(e){return[0,4,7]}}
function acmQname(q){try{return cmbQ(q)[1]}catch(e){return''}}
/* which pads of row 1 make the progression: is row 1 in scale order (pad 1 home, 4 the fourth, 5 the fifth)? */
function acmScaleOrder(S0){const c=S0.ch,k=(S0.cfg&&S0.cfg.kr)|0,d=i=>c[i]?(((c[i].r|0)-k)%12+12)%12:-1;return d(0)===0&&d(3)===5&&d(4)===7}
/* "1 5 6 4", "1-6-4-5" or roman numerals "I V vi IV" */
function acmPads(q){const s=String(q||'');const m=s.match(/(?:^|\s)([1-8](?:\s*[-,\s]\s*[1-8]){2,7})(?!\s*(?:bars?|beats?|x|times))/);if(m)return m[1].split(/[^1-8]+/).filter(Boolean).map(Number);
  const R={i:1,ii:2,iii:3,iv:4,v:5,vi:6,vii:7},T=s.split(/[\s,\-]+/);let run=[];for(const w of T){const k=w.toLowerCase().replace(/(maj7|m7|7)$/,'');if(R[k]){run.push(R[k]);if(run.length>=8)break}else if(run.length>=3)break;else run=[]}
  return run.length>=3?run:null}
/* the chords of a request: [{r,q,o,inv}], plus the set and the key they came from */
function acmChords(o){const L=acmSetsAll();let set=o.set!=null?(typeof o.set==='number'?L.find(x=>x.i===o.set):acmFindSet(o.set)||L.find(x=>acmLow(x.name)===acmLow(o.set))):null;
  if(!set)set=L.find(x=>x.i===cmbCfg().p)||L[0];if(!set)throw new Error('No chord sets found.');const S0=cmbSet(set.i),key=acmSetKey(S0);
  const row=o.rich?8:0,ord=acmScaleOrder(S0);let pads=Array.isArray(o.pads)&&o.pads.length?o.pads.map(x=>Math.max(1,Math.min(8,x|0))):null;
  if(!pads){if(ord){const P=key.minor?ACM.PROGM:ACM.PROG;pads=P[((o.seed||1)-1)%P.length]}else pads=[1,2,3,4]}
  let ch=pads.map(p=>S0.ch[row+p-1]||S0.ch[p-1]).filter(Boolean).map(c=>({r:c.r|0,q:c.q,inv:c.inv}));if(!ch.length)throw new Error('That chord set has no chords on those pads.');
  let shift=0;if(o.root!=null){const want=((o.root|0)%12+12)%12,base=o.minor===true&&!key.minor?(want+3)%12:o.minor===false&&key.minor?(want+9)%12:want;shift=((base-key.root)%12+12)%12;if(shift>6)shift-=12}
  if(shift){ch=ch.map(c=>({...c,r:((c.r+shift)%12+12)%12}));key.root=((key.root+shift)%12+12)%12}
  return{set,S0,key,pads,ch,fixed:!!(S0.cfg&&String(S0.cfg.inv)==='0')||ch.every(c=>c.inv===0)}}
/* voice leading: each chord placed close to the one before, around middle C (internal pitch 60) */
function acmVoice(ch,fixed){let prev=null;return ch.map(c=>{const iv=acmQiv(c.q),pcs=[];for(const i of iv){const p=((c.r+i)%12+12)%12;if(!pcs.includes(p))pcs.push(p)}
  const cands=[];if(fixed){let b=48+c.r;if(b>56)b-=12;cands.push(iv.map(i=>b+i).sort((x,y)=>x-y))}
  else for(let k=0;k<pcs.length;k++)for(const lo of[48,52,56]){const a=[];let p=lo+(((pcs[k]-lo)%12)+12)%12;a.push(p);for(let j=1;j<pcs.length;j++){let q=a[a.length-1]+1;q+=(((pcs[(k+j)%pcs.length]-q)%12)+12)%12;a.push(q)}cands.push(a)}
  const cost=a=>{if(!prev)return Math.abs(a[0]-55)+Math.abs(a[a.length-1]-67)*.5;let s=0;for(const p of a){let d=99;for(const q of prev)d=Math.min(d,Math.abs(p-q));s+=d}return s+Math.max(0,a[a.length-1]-76)*2+Math.max(0,48-a[0])*2};
  let best=cands[0],bs=1e9;for(const a of cands){const s=cost(a);if(s<bs){bs=s;best=a}}prev=best;return{c,ns:best,bass:c.r<=7?36+c.r:24+c.r}})}
/* notes for chords: style block | stab | strum | arp | pad | pulse; len = beats per chord */
function acmChordNotes(V,bpc,total,style,bass){const out=[];let i=0;for(let s=0;s<total-1e-9;s+=bpc,i++){const v=V[i%V.length],l=Math.min(bpc,total-s);
  if(bass)out.push({p:v.bass,s,l:l*.95,v:.85});
  if(style==='stab'){for(let b=.5;b<l-1e-9;b+=1)for(const p of v.ns)out.push({p,s:s+b,l:.22,v:.8})}
  else if(style==='pulse'){for(let b=0;b<l-1e-9;b+=.5)for(const p of v.ns)out.push({p,s:s+b,l:.4,v:b%1?.62:.8})}
  else if(style==='arp'){const a=v.ns.concat(v.ns.map(p=>p+12));for(let b=0,k=0;b<l-1e-9;b+=.5,k++)out.push({p:a[k%a.length],s:s+b,l:.45,v:k%2?.62:.82})}
  else v.ns.forEach((p,j)=>{const off=style==='strum'?j*.05:0;out.push({p,s:s+off,l:Math.max(.1,l*.97-off),v:style==='pad'?.6:.75})})}
  return out.map(n=>({p:n.p,s:+n.s.toFixed(5),l:+n.l.toFixed(5),v:+n.v.toFixed(3)}))}
function acmStyleOf(q,S0){const s=acmLow(q);if(/\bstab|off.?beat|chop/.test(s))return'stab';if(/\barp|arpeggi|broken/.test(s))return'arp';if(/\bstrum|guitar/.test(s))return'strum';if(/\bpad|ambient|sustain|long/.test(s))return'pad';if(/\bpuls|eighth|8th|pump/.test(s))return'pulse';if(/\bblock|plain|whole/.test(s))return'block';
  const cs=S0&&S0.cfg?S0.cfg.cs|0:0;return cs>=40?'pad':cs>=20?'strum':'block'}
/* where to write: the clip open in the piano roll, the last clip this wrote (for "another one"), or a new track */
function acmPrClip(){try{return typeof ftgClip==='function'?ftgClip():null}catch(e){return null}}
function acmBar0(){const lp=S.loopRange;return lp?AIBAR(lp.a):Math.max(1,Math.floor((typeof pos==='number'?pos:0)/4)+1)}
/* a clip that mostly holds chords (3 or more notes starting together): a melody goes on a new track under it, never over the chords */
function acmIsChordClip(c){const L=c.notes||[];if(ACM.chc&&ACM.chc===c.id&&L.length)return true;if(L.length<3)return false;const N=L.length>400?L.slice(0,400):L;let k3=0;
  for(const n of N){const m=n.s+n.l/2;let k=0;for(const x of N)if(x.s<=m&&x.s+x.l>m)k++;if(k>=3)k3++}return k3>=N.length*.5}
function acmTarget(o,kind){const P=o.track_id==null&&o.start_bar==null?acmPrClip():null;if(P&&!ftgDrum(P)){if(kind==='chords'||!acmIsChordClip(P.c))return{t:P.t,c:P.c,a:P.c.off||0,len:P.c.len,pr:true};o={...o,start_bar:AIBAR(P.c.start),bars:P.c.len/4}}
  if(o.reuse){const t=S.tracks.find(x=>x.id===o.reuse.tid),c=t&&t.clips.find(x=>x.id===o.reuse.cid);if(t&&c&&c.notes)return{t,c,a:c.off||0,len:c.len}}
  const bars=Math.max(1,Math.min(64,+o.bars||(S.loopRange?(S.loopRange.b-S.loopRange.a)/4:8))),sb=Math.max(1,+o.start_bar||acmBar0());let t=o.track_id!=null?aiTrack(o.track_id):null;
  if(o.track_id!=null&&(!t||t.kind!=='inst'))throw new Error('Unknown instrument track '+o.track_id);aiPush();
  if(!t){const R=ACM.ROLE[kind],pre=kind==='chords'?(o.style==='pad'?'pad':'keys'):R?R[1]:'keys',nm=kind==='chords'?'Chords':R?R[0]:'Melody';t=mkTrack('inst',PRESETS[pre]?pre:'keys',nm);S.tracks.push(t);aiLog('Added a track '+t.name)}
  const c=mkClip({start:AIB(sb),len:bars*4,name:kind==='chords'?'Chords':(ACM.ROLE[kind]||['Melody'])[0],notes:[]});t.clips.push(c);return{t,c,a:c.off||0,len:c.len,made:true}}
function acmPut(T,notes){aiPush();const c=T.c,a=T.a,b=a+T.len,keep=(c.notes||[]).filter(n=>n.s+n.l<=a+1e-6||n.s>=b-1e-6);c.notes=keep.concat(notes.map(n=>({...n,s:+(n.s+a).toFixed(5)})).filter(n=>n.s<b-1e-6).map(n=>({...n,l:+Math.max(1/64,Math.min(n.l,b-n.s)).toFixed(5)}))).sort((x,y)=>x.s-y.s||x.p-y.p);
  try{if(typeof selT!=='undefined'&&!T.pr)selT=T.t.id}catch(e){}}
function acmRedraw(){aiDone();try{renderTracks()}catch(e){}try{if(PR.open)drawPR()}catch(e){}}
/* the song's chord track over the written range, so melodies, bass lines and the Generate window follow these chords */
function acmSongChords(T,ch,bpc,minor){if(!Array.isArray(S.chords))S.chords=[];const s0=T.c.start,e0=T.c.start+T.len;S.chords=S.chords.filter(x=>x.b+x.l<=s0+1e-6||x.b>=e0-1e-6);
  const M={maj:'maj',min:'min',dim:'dim',aug:'aug',sus2:'sus2',sus4:'sus4',maj7:'maj7',maj9:'maj7','maj7#11':'maj7',add9:'maj','6':'maj','69':'maj','7':'dom7','9':'dom7','13':'dom7','7b9':'dom7','7#9':'dom7','7#5':'aug','7sus4':'sus4','9sus4':'sus4',m7:'min7',m9:'min7',m11:'min7',m6:'min',madd9:'min',mmaj7:'min',m7b5:'dim',dim7:'dim'},
    qq=q=>M[q]||(q==='5'?(minor?'min':'maj'):'maj');
  let i=0;for(let b=s0;b<e0-1e-6;b+=bpc,i++){const c=ch[i%ch.length];S.chords.push({b:+b.toFixed(5),l:+Math.min(bpc,e0-b).toFixed(5),r:c.r,q:qq(c.q)})}S.chords.sort((x,y)=>x.b-y.b)}
const acmChName=(c,fl)=>acmNN(c.r)+acmQname(c.q);
/* write chords: returns a short sentence */
function acmWriteChords(o){o=o||{};const K=acmChords(o),style=o.style||acmStyleOf(o.q||'',K.S0),bpc=Math.max(.5,Math.min(16,(+o.bars_per_chord||1)*4)),T=acmTarget({...o,style},'chords');
  const V=acmVoice(K.ch,K.fixed),notes=acmChordNotes(V,bpc,T.len,style,!!o.bass);acmPut(T,notes);if(o.song_chords!==false)acmSongChords(T,K.ch,bpc,K.key.minor);
  ACM.key=K.key;ACM.chc=T.c.id;ACM.last={kind:'chords',o:{...o,seed:o.seed||1},tid:T.t.id,cid:T.c.id,pr:!!T.pr};acmRedraw();
  const names=K.ch.map(acmChName).join(' ');aiLog('Chords '+names+' on '+T.t.name);
  return'Wrote '+names+' from the chord set “'+K.set.name+'” ('+acmNN(K.key.root)+' '+(K.key.name||(K.key.minor?'minor':'major'))+'), '+(bpc===4?'one bar':bpc<4?bpc+' beats':bpc/4+' bars')+' per chord, '+style+', on '+(T.pr?'the open clip':T.t.name)+(o.song_chords!==false?'. The song chord track follows, so a melody or bass line fits.':'.')}
/* write a melody / hook / pluck / arp / bass line with the Generate engine, following the chord track */
function acmWriteMelody(o){o=o||{};const role=ACM.ROLE[o.role]?o.role:'lead',T=acmTarget(o,role),gw=o.genre&&GNX.G[o.genre]?o.genre:null,g0=GNX.g;
  const s0=T.c.start,e0=T.c.start+T.len,has=Array.isArray(S.chords)&&S.chords.some(x=>x.b<e0-1e-6&&x.b+x.l>s0+1e-6),K=has&&ACM.key?ACM.key:(()=>{const k=gnxKey();return{root:k.root,scale:k.sc,minor:k.minor}})();
  if(gw)GNX.g=gw;try{const G=GNX.G[GNX.g]||GNX.G.House,d=GNX.ME[role],dens=o.density!=null?Math.max(10,Math.min(100,+o.density)):d.dens;
    const P=Object.assign({},d,{role,res:.25,seed:(o.seed|0)||1,scale:SCALES[K.scale]?K.scale:(K.minor?'minor':'major'),root:K.root|0,fol:true,swing:G.sw||50,dens,form:d.form});
    const notes=gnxMeMake(P,T.len,0,{c:{start:T.c.start,off:0,len:T.len}});acmPut(T,notes);
    ACM.last={kind:'melody',o:{...o,role,seed:P.seed},tid:T.t.id,cid:T.c.id,pr:!!T.pr};acmRedraw();const nm=ACM.ROLE[role][0].toLowerCase();aiLog('Wrote a '+nm+' on '+T.t.name);
    return'Wrote a '+nm+' ('+notes.length+' notes, '+acmNN(K.root)+' '+P.scale+(gw?', '+gw:'')+') on '+(T.pr?'the open clip':T.t.name+(T.made?' (new track)':''))+(has?', following the chords.':', following the '+GNX.g+' chords (no chord track here yet).')}
  finally{GNX.g=g0}}
function acmLoadSet(q){const x=typeof q==='number'?acmSetsAll().find(y=>y.i===q):acmFindSet(q);if(!x)throw new Error('No chord set matches “'+q+'”. Call list_chord_sets.');cmbLoad(x.i);aiLog('Chord set '+x.name);return'Loaded the chord set “'+x.name+'” into chord memory (Push pads, keyboard and the Chords window).'}
function acmList(q){const s=acmLow(q).replace(/\b(list|show|which|what|chord|chords|sets?|are|there|for|me|the|all|do|you|have|of|kind|kinds)\b/g,' ').trim(),L=acmSetsAll();
  const hit=s?L.filter(x=>acmLow(x.name).includes(s)||acmLow(acmFamily(x.g)).includes(s)||s.split(/\s+/).some(w=>w.length>=3&&(acmLow(x.name).includes(w)||acmLow(acmFamily(x.g)).includes(w)))):[];
  const pick=hit.length?hit:L,fam=new Map();for(const x of pick){const f=acmFamily(x.g);if(!fam.has(f))fam.set(f,[]);fam.get(f).push(x)}
  return pick.map(x=>{const S0=cmbSet(x.i),k=acmSetKey(S0);return{name:x.name,family:acmFamily(x.g),key:acmNN(k.root)+' '+(k.name||(k.minor?'minor':'major')),row1:S0.ch.slice(0,8).map(c=>c?acmChName(c):'-').join(' '),row2:S0.ch.slice(8,16).map(c=>c?acmChName(c):'-').join(' ')}})}
function acmOpenGen(o){o=o||{};const P=acmPrClip();if(!P)throw new Error('Open a MIDI clip in the piano roll first.');if(typeof ftgOpen!=='function')throw new Error('The Generate window is not available.');
  ftgOpen();const g=o.genre&&GNX.G[o.genre]?o.genre:acmFindGenre(o.genre||'',null);if(g)GNX.g=g;const r=o.role&&GNX.ROLES.find(x=>x[0]===o.role||acmLow(x[1])===acmLow(o.role));if(r){GNX.role=r[0];try{gnxPreset()}catch(e){}}
  try{ftgPaint()}catch(e){}if(o.preview)try{gnxPrevOn()}catch(e){}return'Opened Generate'+(g?' with '+GNX.g:'')+(r?', '+r[1]:'')+(o.preview?', playing a preview: press Generate to keep it.':'. Press Play preview to hear it, Generate to keep it.')}
/* ---- the built-in rules (no AI connected) ---- */
function acmBars(s){const m=s.match(/(\d+)\s*bars?(?!\s*(?:per|each|a))/);return m?Math.max(1,Math.min(64,+m[1])):null}
function acmBpc(s){let m=s.match(/(\d+|one|two|four|half)\s*(?:bars?|beats?)?\s*(?:per|each|a)\s*chord/)||s.match(/chords?\s*every\s*(\d+|one|two|four|half)\s*(bars?|beats?)?/);
  if(m){const w={one:1,two:2,four:4,half:.5}[m[1]]??+m[1],beats=/beat/.test(m[0]);return beats?w/4:w}return/\bslow|ballad|ambient|half.?time/.test(s)?2:/\bfast|double/.test(s)?.5:null}
function acmKeyIn(s){const m=s.match(/\bin\s+(?:the\s+)?(?:key\s+of\s+)?([a-g])\s*(#|b|sharp|flat)?\s*(major|minor|maj|min|m)?(?=$|[\s,.;!?])/i);if(!m)return null;
  /* "in a jazz style", "in a higher octave": a bare letter only counts as a key at the end or before for/with/and/a number */
  if(!m[2]&&!m[3]&&!/key\s+of/i.test(m[0])){const rest=s.slice(m.index+m[0].length).trim();if(rest&&!/^(for|with|and|over|on|at|from|[,.;!?]|\d)/i.test(rest))return null}const B={c:0,d:2,e:4,f:5,g:7,a:9,b:11}[m[1].toLowerCase()];let r=B+(m[2]==='#'||m[2]==='sharp'?1:m[2]==='b'||m[2]==='flat'?-1:0);
  return{root:(r+12)%12,minor:m[3]?/^m(in)?$|minor/.test(m[3].toLowerCase()):null}}
function acmDiatonic(root,minor){const st=minor?[0,2,3,5,7,8,10]:[0,2,4,5,7,9,11],q=minor?['m','dim','','m','m','','']:['','m','m','','','m','dim'],rn=minor?['i','ii°','III','iv','v','VI','VII']:['I','ii','iii','IV','V','vi','vii°'],L=st.map((x,i)=>rn[i]+' '+acmNN(root+x)+q[i]);
  return'Chords in '+acmNN(root)+(minor?' minor':' major')+': '+L.join(', ')+'. '+(minor?'Common moves: i VI III VII, i VII VI VII, i iv VI v; the major V ('+acmNN(root+7)+') pulls harder back to '+acmNN(root)+'m.':'Common moves: I V vi IV, I vi IV V, ii V I, vi IV I V.')+' Say “chords in '+acmNN(root)+(minor?' minor':' major')+' for 8 bars” and I write them.'}
function acmRoleOf(s){if(/\bbass ?line|\bbassline|\bwrite (a |the )?bass\b|\bbass melody/.test(s))return'bassl';if(/\barp(eggio|eggiate|s)?\b/.test(s)&&!/\bchords?\b/.test(s))return'arp';if(/\bhook|\btopline|\bvocal/.test(s))return'hook';if(/\bpluck/.test(s))return'pluck';
  if(/\bmelod|\blead\b|\btune\b|\briff\b|\bcounter/.test(s))return'lead';return null}
function acmRule(q){if(!ACM.on)return null;const s=acmLow(q).trim(),out=[];if(!s)return null;
  try{
  if(/\b(what|which)\s+key\b/.test(s)){const k=gnxKey();const c=Array.isArray(S.chords)?S.chords.length:0;return'The piano roll key is '+acmNN(k.root)+' '+k.sc+'.'+(ACM.key?' The last chords I wrote are in '+acmNN(ACM.key.root)+' '+(ACM.key.name||ACM.key.scale)+'.':'')+(c?' The song chord track has '+c+' chord'+(c===1?'':'s')+'.':'')}
  if(/\bchord sets?\b/.test(s)&&/\b(list|show|which|what|any|have|all)\b/.test(s)&&!/\b(load|use|switch)\b/.test(s)){const L=acmList(s.replace(/chord sets?/,''));
    const fam=new Map();for(const x of L){if(!fam.has(x.family))fam.set(x.family,[]);fam.get(x.family).push(x.name)}return'Chord sets: '+[...fam].map(([f,n])=>f+': '+n.join(', ')).join('. ')+'. Say for example “'+(L[0]?L[0].name:'Neo-soul')+' chords for 8 bars”.'}
  if(/\b(load|use|switch to|pick|select)\b/.test(s)&&/\b(set|chord memory|on the push|push)\b/.test(s)&&!/\b(write|make|give|add)\b/.test(s)){const x=acmFindSet(s);if(x)return acmLoadSet(x.i)}
  if(ACM.last&&/^(another|again|try again|one more|different|something else|variation|next|redo|new one|try another)\b|\b(another|different|new) (one|version|take|melody|progression|variation)\b/.test(s)){const L=ACM.last,o={...L.o,seed:(L.o.seed||1)+1,reuse:L.pr?null:{tid:L.tid,cid:L.cid}};
    return L.kind==='chords'?'Another one. '+acmWriteChords(o):'Another one. '+acmWriteMelody(o)}
  if(/\b(generate|generator|melody builder)\b/.test(s)&&acmPrClip()){const g=acmFindGenre(s,null),R=GNX.ROLES.find(r=>acmWord(s,acmLow(r[1]))||acmWord(s,r[0]))||(acmRoleOf(s)?GNX.ROLES.find(r=>r[0]===acmRoleOf(s)):null);
    return acmOpenGen({genre:g,role:R?R[0]:null,preview:/\b(play|preview|hear|listen)\b/.test(s)})}
  /* a question changes nothing (review ASR): "what chords go with A minor?" gets the chords of the key in words */
  if(window.AIS&&AIS.ask&&AIS.ask(s)){const k=acmKeyIn(s.replace(/\b(with|for|of|to)\s+(?=[a-g]\s*(#|b|sharp|flat)?\s*(major|minor|maj|min)\b)/,'in '));if(k&&/\bchords?\b|progression|harmon|\bkey\b|scale/.test(s))return acmDiatonic(k.root,!!k.minor);return null}
  const role0=acmRoleOf(s),overCh=!!role0&&/\b(over|on|to|with|follow\w*|fits?|under)\s+(the|these|this|my|those|our)?\s*(chords?|progression|harmony)\b/.test(s),wantCh=!overCh&&/\bchords?\b|\bprogression|\bharmon/.test(s)&&!/\bchord sets?\b/.test(s)||/\bchord sets?\b/.test(s)&&/\b(write|make|give|add|from)\b/.test(s),role=role0;
  if(!wantCh&&!role)return null;const set=acmFindSet(s),kin=acmKeyIn(s),bars=acmBars(s),genre=acmFindGenre(s,set),seed=1;
  if(wantCh){const o={q:s,set:set?set.i:null,pads:acmPads(s),rich:/\brich|jazz|7th|seventh|9th|lush|fancy|colou?r/.test(s),bars,bars_per_chord:acmBpc(s),bass:/\bwith (a )?bass|\band bass\b|\broot/.test(s)&&!role,seed};
    if(kin){o.root=kin.root;o.minor=kin.minor}out.push(acmWriteChords(o))}
  if(role){const o={role,genre,bars,seed,density:/\bsparse|simple|few|calm/.test(s)?30:/\bbusy|dense|fast|lots/.test(s)?85:null};
    if(wantCh&&ACM.last&&ACM.last.tid){const t=S.tracks.find(x=>x.id===ACM.last.tid),c=t&&t.clips.find(x=>x.id===ACM.last.cid);if(c){o.start_bar=AIBAR(c.start);o.bars=c.len/4}}out.push(acmWriteMelody(o))}
  }catch(e){return'I could not do that: '+(e&&e.message||e)}
  return out.length?out.join(' '):null}
/* ---- AI tools ---- */
Object.assign(AIT,{
 list_chord_sets(inp){const r=acmList(inp&&inp.find||'');return JSON.stringify(r.slice(0,60))},
 write_chords(inp){inp=inp||{};const o={set:inp.set,pads:inp.pads,rich:!!inp.rich,bars:inp.bars,bars_per_chord:inp.bars_per_chord,start_bar:inp.start_bar,track_id:inp.track_id,style:inp.style,bass:!!inp.bass,song_chords:inp.song_chords,seed:inp.seed};
  if(inp.key){const k=acmKeyIn('in '+inp.key);if(k){o.root=k.root;o.minor=k.minor}}return acmWriteChords(o)},
 write_melody(inp){inp=inp||{};const g=inp.genre?(GNX.G[inp.genre]?inp.genre:acmFindGenre(inp.genre,null)):null;return acmWriteMelody({role:inp.role,genre:g,bars:inp.bars,start_bar:inp.start_bar,track_id:inp.track_id,seed:inp.seed,density:inp.density})},
 load_chord_set(inp){return acmLoadSet(inp&&inp.name||'')},
 open_generate(inp){return acmOpenGen(inp||{})}});
AITOOLS.push(
 {name:'list_chord_sets',description:'List the chord sets (48 built-in ones in 6 families, plus the user\'s own): name, family, key, row 1 (pads 1-8; in most sets pad 1 = home, 4 = the fourth, 5 = the fifth, in scale order) and row 2 (richer chords or a progression). find filters by name or family words.',inputSchema:{type:'object',properties:{find:{type:'string'}}}},
 {name:'write_chords',description:'Write a chord progression from a chord set with voice leading, and (by default) write the song chord track over the same bars so melodies and the piano roll Generate window follow it. pads = pad numbers of row 1 in order, e.g. [1,5,6,4] (default: a good progression for the set); rich = use row 2 (7ths, 9ths). key e.g. "A minor" transposes the set. style: block, stab, strum, arp, pad, pulse. bass adds the root an octave down. With the piano roll open and no track_id/start_bar it fills the open clip; else it makes a new Chords track at start_bar (default loop start or playhead). seed changes the default progression.',inputSchema:{type:'object',properties:{set:{type:'string',description:'chord set name or style word'},pads:{type:'array',items:{type:'number'}},rich:{type:'boolean'},key:{type:'string'},bars:{type:'number'},bars_per_chord:{type:'number'},start_bar:{type:'number'},track_id:{type:'string'},style:{type:'string'},bass:{type:'boolean'},song_chords:{type:'boolean'},seed:{type:'number'}}}},
 {name:'write_melody',description:'Write a melody with the piano roll Generate engine. It follows the song chord track (write_chords first for a set\'s chords) and the key of the last chords written. role: lead, hook, pluck, arp, bassl (bass line). genre e.g. House, Techno, Trap, Phonk, Drum & bass, Afrobeats, Lo-fi hip-hop, Pop, Psytrance (sets swing and fallback chords). density 10-100. seed gives another take. With the piano roll open and no track_id/start_bar it fills the open clip; else a new track.',inputSchema:{type:'object',properties:{role:{type:'string'},genre:{type:'string'},bars:{type:'number'},start_bar:{type:'number'},track_id:{type:'string'},density:{type:'number'},seed:{type:'number'}}}},
 {name:'load_chord_set',description:'Load a chord set into chord memory, so the Push pads, the keyboard and the Chords window play it.',inputSchema:{type:'object',properties:{name:{type:'string'}},required:['name']}},
 {name:'open_generate',description:'Open the piano roll Generate window (melody builder) for the open clip, with a genre and a part preset. role: kit, kick, snare, hats, ohat, perc, sub, b808, offb, lead, pluck, arp, bassl, hook (and chord parts). preview true plays it on a loop; the user presses Generate to keep it.',inputSchema:{type:'object',properties:{genre:{type:'string'},role:{type:'string'},preview:{type:'boolean'}}}});
{const _s=AISYS;AISYS=function(){let t=_s.apply(this,arguments);if(!ACM.on)return t;const P=acmPrClip();
  t+=' Music help: for chords use write_chords with a chord set (list_chord_sets shows them); it also writes the song chord track. For melodies, hooks, arps and bass lines use write_melody, which follows that chord track. Prefer these over add_notes for chords and melodies.';
  if(P)t+=' The piano roll is open on the clip "'+(P.c.name||'clip')+'" of track '+P.t.name+' (bars '+AIBAR(P.c.start)+' to '+(AIBAR(P.c.start+P.c.len)-1)+'): write_chords, write_melody and open_generate work on that clip when no track_id or start_bar is given.';
  return t}}
/* the built-in rules go first for music words; the old helper's "I can do" line learns the new abilities */
{const _l=aiLocal;aiLocal=function(q){const r=acmRule(q);if(r!==null)return r;const x=_l.apply(this,arguments);
  return ACM.on&&typeof x==='string'&&/^I can do risers/.test(x)?x+' Also chords from 48 chord sets, melodies, bass lines and arps: try “neo-soul chords for 8 bars”, then “a melody over the chords”.':x}}
/* ---- quick chips in the chat: music ones, and piano roll ones while a clip is open there ---- */
const ACM_QD=['Write chords for 8 bars','Add a melody over the chords','Add a bass line'],ACM_QP=['Chords from a chord set','Neo-soul chords','Melody over these chords','Bass line','Arp','Try another'];
function acmChips(){if(window.AIS)return;const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq');if(!q)return;const pr=!!acmPrClip(),k=pr?'pr':'d';if(q.dataset.acm===k)return;
  if(!q.dataset.acm0)q.dataset.acm0=q.innerHTML;q.dataset.acm=k;const b=x=>'<button data-aiq="'+esc(x)+'">'+esc(x)+'</button>';
  q.innerHTML=pr?ACM_QP.map(b).join(''):q.dataset.acm0+ACM_QD.map(b).join('')}
{const _r=aiRender;aiRender=function(){const r=_r.apply(this,arguments);if(ACM.on)try{acmChips()}catch(e){}return r}}
/* ---- the assistant button in the piano roll (Create group, next to Generate) ---- */
const ACM_AX='<svg class="ti" viewBox="0 0 20 20" aria-hidden="true"><ellipse cx="10" cy="11.4" rx="5.2" ry="3.9" fill="none" stroke="currentColor" stroke-width="1.6"/><path d="M5.3 9.6Q3.5 8.3 3.4 6.1M4.8 11.3Q2.7 10.9 1.7 9.2M5.3 13.2Q3.3 13.9 2 13M14.7 9.6Q16.5 8.3 16.6 6.1M15.2 11.3Q17.3 10.9 18.3 9.2M14.7 13.2Q16.7 13.9 18 13" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round"/><circle cx="7.9" cy="10.9" r=".85" fill="currentColor"/><circle cx="12.1" cy="10.9" r=".85" fill="currentColor"/></svg>';
function acmIcon(b){const src=document.querySelector('#bAI>svg');if(src&&src===ACM.ico)return;ACM.ico=src||null;const h=src?src.outerHTML:ACM_AX,sp=b.querySelector(':scope>span');
  const o=b.querySelector(':scope>svg');if(o)o.remove();b.insertAdjacentHTML('afterbegin',h);const sv=b.querySelector(':scope>svg');if(sv){sv.setAttribute('width','16');sv.setAttribute('height','16');sv.dataset.ptb='1'}if(!sp)b.insertAdjacentHTML('beforeend','<span>Ask</span>')}
function acmPrBtn(){const bar=document.querySelector('#pr>.prbar');if(!bar)return;let b=document.getElementById('acmPR');
  if(!b){b=document.createElement('button');b.id='acmPR';b.className='prsel';b.type='button';b.setAttribute('aria-label','Assistant');b.setAttribute('aria-pressed','false');
    b.title='Assistant: ask for chords from a chord set, a melody, a bass line or an arp for this clip, or to set up Generate. Everything can be undone.';
    b.onclick=()=>{const was=AI.open;aiOpen(!was);};const g=document.getElementById('prGen');if(g&&g.parentElement)g.after(b);else{const sp=bar.querySelector(':scope>.sp');bar.insertBefore(b,sp||null)}}
  acmIcon(b);b.classList.toggle('on',!!AI.open);b.setAttribute('aria-pressed',AI.open?'true':'false')}
if(ACM.on){
  try{const g=typeof PTB==='object'&&PTB.G&&PTB.G.find(x=>x[0]==='make');if(g&&!g[2].includes('acmPR'))g[2].splice(g[2].indexOf('prGen')+1,0,'acmPR')}catch(e){}
  const _pa=prAll;prAll=function(){try{acmPrBtn()}catch(e){console.warn(e)}return _pa.apply(this,arguments)};
  const _ao=aiOpen;aiOpen=function(){const r=_ao.apply(this,arguments);try{const b=document.getElementById('acmPR');if(b){b.classList.toggle('on',!!AI.open);b.setAttribute('aria-pressed',AI.open?'true':'false')}acmChips()}catch(e){}return r};
  try{if(typeof PR==='object'&&PR.open)prAll()}catch(e){}}
Object.assign(ACM_HOOKS,{info:()=>({on:ACM.on,last:ACM.last,key:ACM.key,sets:acmSetsAll().length}),rule:acmRule,chords:acmWriteChords,melody:acmWriteMelody,list:acmList,findSet:acmFindSet,voice:acmVoice,openGen:acmOpenGen});
/* ===== end task ACM ===== */
