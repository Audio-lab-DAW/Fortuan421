/* ===== task AXR (Ilja, 14 Dec 2026: report cards after every assistant action, an Amount slider with A/B, and next-step chips) =====
   Ilja: "when you applied things, it should report to you with a variety of different cards that are relevant. And maybe some sliders
   that you can change afterwards. Or some directions you can go ... So it stays modifiable and steerable as you need it to be."
   - aiSend is wrapped: a generic snapshot of the numeric state the assistant can touch (per track volume, pan, trim, mute, sends,
     instrument and device parameters; master devices; by stable path track id / device id / key; clips, notes, automation skipped)
     is taken before and after the turn (local rule or model tools). The differences are the applied change; the skills' own state
     (AMX_HOOKS.last(), APX.lastDr, ACM.last, ASG.last, new sections, new master devices) picks the card: Mix check, Applied,
     Drums / Chords / Melody / Arrangement / Sound / Master chain, Compare. Stored on the message (m.card), redrawn by the aiRender wrapper.
   - Amount 0-150 % on the newest edit's card: before + (after - before) * amount (log for log parameters, clamped to FXDEF ranges),
     applied through changed()+renderHeaders like the assistant's own edits; one pushUndo per gesture. A/B flips 0 and the amount.
     A hand edit since (values no longer as the card left them) disables it. Only shown with numeric changes and nothing structural
     (a new assistant Pro EQ counts from its neutral defaults).
   - Directions: a wrapped row of solid chips under the newest answer, only phrases the local rules understand (plus four own rules:
     deeper/gentler cuts = amount 150/50 %, master louder / more dynamic = limiter +/-2 dB), model-only phrases only with a model.
   - Modes: UI.axsMode 'advanced' (default) | 'simple', UI.axsDense (default true). Off: UI.axrX=false.
   CPU: nothing per frame, no timer, no canvas, no observer, no shadow; work only on a turn, a render or a slider event. */
const AXR={on:typeof UI!=='object'||!UI||UI.axrX!==false,seq:0,steer:null,drag:null,tpl:{}};
const AXR_SKIP=new Set(['id','type','name','color','kind','clips','notes','env','envL','envShow','sel','buf','peaks','data','wave','samples','smp','audio','pts','img','pic','cache','wav','apx']);
const axrMode=()=>{try{return UI&&UI.axsMode==='simple'?'simple':'advanced'}catch(e){return'advanced'}};
const axrDense=()=>{try{return!UI||UI.axsDense!==false}catch(e){return true}};
const axrE=s=>String(s==null?'':s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const axrF1=x=>(Math.round(x*10)/10).toFixed(1);
const axrSg=x=>(x>0?'+':'')+axrF1(x);
const axrHz=f=>f>=1000?(Math.round(f/100)/10)+' kHz':Math.round(f)+' Hz';
const axrNum=x=>typeof x!=='number'?String(x):Number.isInteger(x)?String(x):String(+x.toFixed(Math.abs(x)>=100?0:Math.abs(x)>=10?1:2));
/* ---------- the snapshot ---------- */
function axrLeaf(v,p,out,d){const t=typeof v;if(t==='number'){if(isFinite(v)){out[JSON.stringify(p)]=v;out.n_++}}else if(t==='boolean'||(t==='string'&&v.length<=40))out[JSON.stringify(p)]=v;else if(v&&t==='object')axrWalk(v,p,out,d+1)}
function axrWalk(o,pre,out,d){if(d>6||out.n_>40000||!o)return;if(Array.isArray(o)){if(o.length>32)return;for(let i=0;i<o.length;i++)axrLeaf(o[i],pre.concat(i),out,d);return}
  for(const k of Object.keys(o)){if(k[0]==='_'||AXR_SKIP.has(k))continue;if(k==='fx'&&Array.isArray(o[k])&&d===0){for(const f of o[k])if(f&&f.id!=null)axrWalk(f,pre.concat('fx',f.id),out,1);continue}axrLeaf(o[k],pre.concat(k),out,d)}}
function axrSnap(){const out=Object.create(null);out.n_=0;for(const t of S.tracks||[])axrWalk(t,['T',t.id],out,0);if(typeof S.master==='number')out[JSON.stringify(['S','master'])]=S.master;
  for(const f of S.mfx||[])if(f&&f.id!=null)axrWalk(f,['M',f.id],out,1);delete out.n_;return out}
function axrStruct(){const o={tr:(S.tracks||[]).map(t=>t.id),fx:{},cl:{},pre:{},mfx:(S.mfx||[]).map(f=>f.id),mt:{},sec:(S.sections||[]).map(x=>x.id),bpm:S.bpm,cmp:(S.cmp||[]).map(c=>c.id).join(',')};
  for(const f of S.mfx||[])o.mt[f.id]=f.type;
  for(const t of S.tracks||[]){o.fx[t.id]=(t.fx||[]).map(f=>[f.id,f.type]);o.cl[t.id]=(t.clips||[]).map(c=>c.id+'/'+(c.notes?c.notes.length:0)+'/'+c.start+'/'+c.len+'/'+(c.mute?1:0)).join(',');o.pre[t.id]=t.inst?t.inst.preset:''}return o}
function axrState(){return{v:axrSnap(),st:axrStruct(),amx:typeof AMX==='object'?AMX.res:null,dr:typeof APX==='object'?APX.lastDr:null,acm:typeof ACM==='object'?ACM.last:null,asg:typeof ASG==='object'?ASG.last:null,why:typeof APX==='object'?APX.lastWhy:null}}
/* resolve a path against the live song (S is replaced by undo, so always from the top) */
function axrRes(p){let o,i;if(p[0]==='T'){o=(S.tracks||[]).find(t=>t.id===p[1]);i=2}else if(p[0]==='M'){o=(S.mfx||[]).find(f=>f.id===p[1]);i=2}else if(p[0]==='S'){o=S;i=1}else return null;
  for(;o&&i<p.length-1;i++){const k=p[i];if(Array.isArray(o)&&typeof k==='string')o=o.find(x=>x&&x.id===k);else o=o[k]}return o&&typeof o==='object'?{o,k:p[p.length-1]}:null}
function axrGet(p){const r=axrRes(p);return r?r.o[r.k]:undefined}
function axrTpl(type){if(AXR.tpl[type])return AXR.tpl[type];const f=mkFx(type),out=Object.create(null);out.n_=0;axrWalk(f,[],out,1);delete out.n_;return AXR.tpl[type]=out}
/* range and kind of one parameter */
function axrDef(p,trk,fx){const k=p[p.length-1];if(p[0]==='S')return{lo:0,hi:1.5};
  const bi=p.indexOf('bands');if(bi>0&&p.length===bi+3){if(k==='f')return{lo:20,hi:22000,lg:1};if(k==='g')return{lo:-24,hi:24};if(k==='q')return{lo:.1,hi:18};return{}}
  if(fx&&p[p.length-2]==='p'){const d=FXDEF[fx.type]&&FXDEF[fx.type].p[k];if(Array.isArray(d))return{lo:d[0],hi:d[1],lg:d[4]?1:0,u:d[3]||''};return{}}
  if(p[0]==='T'&&p.length===3){if(k==='vol')return{lo:0,hi:1};if(k==='pan')return{lo:-1,hi:1};if(k==='trim')return{lo:-24,hi:24};return{}}
  if(p[2]==='sends')return{lo:0,hi:1};
  if(p[2]==='inst'&&p.length===4&&typeof IPAR==='object'&&IPAR[k])return{lo:IPAR[k][0],hi:IPAR[k][1],lg:IPAR[k][4]?1:0,u:IPAR[k][3]||''};return{}}
/* a number that did not exist before (a key written for the first time): its default, when one is known */
function axrDef0(p,sa){const k=p[p.length-1];if(p.length===3&&(k==='trim'))return 0;if(p[2]==='sends'&&p.length===4)return 0;
  if(p[2]==='fx'&&p[4]==='p'&&p.length===6){const f=(sa.fx[p[1]]||[]).find(x=>x[0]===p[3]),d=f&&FXDEF[f[1]]&&FXDEF[f[1]].p[k];if(Array.isArray(d))return d[2]}return undefined}
/* the change between two states */
function axrDiff(A,B){const sa=A.st,sb=B.st,trA=new Set(sa.tr),trB=new Set(sb.tr),st={addT:sb.tr.filter(x=>!trA.has(x)),remT:sa.tr.filter(x=>!trB.has(x)),addF:[],remF:[],addM:[],remM:[],clips:false,sec:sb.sec.filter(x=>!sa.sec.includes(x)),secRem:sa.sec.filter(x=>!sb.sec.includes(x)),pre:[],bpm:sa.bpm!==sb.bpm,cmp:sa.cmp!==sb.cmp};
  for(const id of sb.tr){if(!trA.has(id))continue;const fa=new Map(sa.fx[id]||[]),fb=new Map(sb.fx[id]||[]);for(const[fid,ty]of fb)if(!fa.has(fid))st.addF.push({tid:id,fid,type:ty});for(const[fid,ty]of fa)if(!fb.has(fid))st.remF.push({tid:id,fid,type:ty});
    if(sa.cl[id]!==sb.cl[id])st.clips=true;if(sa.pre[id]!==sb.pre[id])st.pre.push(id)}
  for(const id of sb.mfx)if(!sa.mfx.includes(id))st.addM.push({fid:id,type:sb.mt[id]});for(const id of sa.mfx)if(!sb.mfx.includes(id))st.remM.push({fid:id,type:sa.mt[id]});
  const newEq=new Set(st.addF.filter(x=>x.type==='eq').map(x=>x.fid)),skipT=new Set(st.addT),skipF=new Set(st.addF.filter(x=>x.type!=='eq').map(x=>x.fid).concat(st.addM.map(x=>x.fid))),preT=new Set(st.pre),ch=[];
  for(const key of Object.keys(B.v)){const p=JSON.parse(key),a=B.v[key];if(p[0]==='T'&&skipT.has(p[1]))continue;if((p[0]==='T'&&p[2]==='fx'&&skipF.has(p[3]))||(p[0]==='M'&&skipF.has(p[1])))continue;if(p[0]==='T'&&p[2]==='inst'&&preT.has(p[1]))continue;
    let b=A.v[key];if(b===undefined&&p[0]==='T'&&p[2]==='fx'&&newEq.has(p[3]))b=axrTpl('eq')[JSON.stringify(p.slice(4))];if(b===undefined&&typeof a==='number'&&p[0]==='T'&&trA.has(p[1])&&!(p[2]==='fx'&&newEq.has(p[3])))b=axrDef0(p,sa);if(b===undefined||typeof b!==typeof a)continue;
    if(typeof a==='number'?Math.abs(a-b)<=1e-9:a===b)continue;
    const trk=p[0]==='T'?S.tracks.find(t=>t.id===p[1]):null,fx=p[0]==='M'?(S.mfx||[]).find(f=>f.id===p[1]):(p[2]==='fx'&&trk?trk.fx.find(f=>f.id===p[3]):null);
    const c={p,b,a,k:typeof a==='number'?'n':'v',...axrDef(p,trk,fx),gid:p[0]==='T'?'T'+p[1]:'M',gn:trk?trk.name:'Master',fid:fx?fx.id:null,dn:fx?(FXDEF[fx.type]?FXDEF[fx.type].name:fx.type):'',ft:fx?fx.type:null,nw:fx&&newEq.has(fx.id)?1:0};
    const bi=p.indexOf('bands');if(bi>0&&p.length===bi+3)c.band=p[bi+1];ch.push(c)}
  /* Pro EQ bands: frequency and Q of a bell or shelf stay where they were set (the gain is the amount); slopes and types too */
  for(const c of ch)if(c.band!=null){const k=c.p[c.p.length-1],ty=axrGet(c.p.slice(0,-1).concat('t'));if(k==='sl'||((k==='f'||k==='q')&&!(String(ty||'').endsWith('pass'))))c.hold=1}
  const structural=!!(st.addT.length||st.remT.length||st.remF.length||st.addF.some(x=>x.type!=='eq')||st.addM.length||st.remM.length||st.clips||st.sec.length||st.secRem.length||st.pre.length||st.bpm||st.cmp);
  return{ch,st,structural}}
/* one parameter at an amount (0..1.5) */
function axrAt(c,A){if(A===1)return c.a;if(A===0)return c.b;if(c.k!=='n'||c.hold)return A>0?c.a:c.b;let v=c.lg&&c.b>0&&c.a>0?Math.exp(Math.log(c.b)+(Math.log(c.a)-Math.log(c.b))*A):c.b+(c.a-c.b)*A;
  if(c.lo!=null)v=Math.max(c.lo,v);if(c.hi!=null)v=Math.min(c.hi,v);return+v.toFixed(4)}
function axrSame(x,y){return typeof x==='number'&&typeof y==='number'?Math.abs(x-y)<=1e-4:x===y}
/* does the song still hold what this card left? Returns the amount it matches, or null (edited by hand) */
function axrMatch(card){if(!card.ch||!card.ch.length)return null;const test=A=>card.ch.every(c=>axrSame(axrGet(c.p),axrAt(c,A)));if(test(card.cur))return card.cur;
  for(let i=(card.hist||[]).length-1;i>=0;i--)if(test(card.hist[i])){const A=card.hist[i];card.hist=card.hist.slice(0,i);card.g=Math.max(0,(card.g||0)-1);card.cur=A;if(A>0)card.amt=A;return A}return null}
function axrSync(full){if(full){try{changed(true)}catch(e){}try{renderHeaders()}catch(e){}try{renderMixer()}catch(e){}try{dirty=true}catch(e){}}else{try{changed(false)}catch(e){}}}
function axrApply(card,A,full){for(const c of card.ch){const r=axrRes(c.p);if(r)r.o[r.k]=axrAt(c,A)}card.cur=A;if(A>0)card.amt=A;axrSync(full)}
/* ---------- the card from what happened ---------- */
function axrChordNames(tid,cid){try{const t=S.tracks.find(x=>x.id===tid),c=t&&t.clips.find(x=>x.id===cid);if(!c||!Array.isArray(S.chords))return[];const Q={maj:'',min:'m',dim:'dim',aug:'aug',sus2:'sus2',sus4:'sus4',maj7:'maj7',dom7:'7',min7:'m7'};
  const L=S.chords.filter(x=>x.b>=c.start-1e-6&&x.b<c.start+c.len-1e-6).map(x=>(typeof acmNN==='function'?acmNN(x.r):x.r)+(Q[x.q]??x.q));let p=L.length;for(let k=1;k<=L.length;k++)if(L.every((x,i)=>x===L[i%k])){p=k;break}return L.slice(0,Math.min(p,12))}catch(e){return[]}}
function axrKeyName(){try{const K=ACM.key;if(K)return acmNN(K.root)+' '+(K.name||(K.minor?'minor':'major'));const k=gnxKey();return acmNN(k.root)+' '+k.sc}catch(e){return''}}
function axrMixData(R){const fin=R.findings.filter(f=>!/ fight in the /.test(f.txt)),rk={red:0,yellow:1,blue:2};
  return{bars:R.bars,why:R.why,bus:{pk:R.bus.peak,lu:R.bus.lufs,cr:R.bus.crest},mst:R.master!==R.bus?{pk:R.master.peak,lu:R.master.lufs,cr:R.master.crest}:null,
    tr:R.tracks.map(t=>({n:t.name,id:t.id,pk:t.peak,lu:t.lufs,cr:t.crest,role:t.role})),fin:fin.slice().sort((a,b)=>rk[a.lvl]-rk[b.lvl]).map(f=>({l:f.lvl,t:f.txt,x:f.fix})),
    mk:R.masks.slice(0,5).map(m=>({a:m.an,b:m.bn,band:m.band,lo:m.lo,hi:m.hi,s:m.score})),fix:[...new Set(R.findings.map(f=>f.fix))]}}
function axrMake(A,B,m){const D=axrDiff(A,B),card={seq:++AXR.seq,kind:'edit',ch:D.ch,cur:1,amt:1,g:0,hist:[],add:[],rem:[]};const st=D.st;
  const tn=id=>{const t=S.tracks.find(x=>x.id===id);return t?t.name:'track'},fxn=ty=>FXDEF[ty]?FXDEF[ty].name:ty;
  for(const x of st.addT)card.add.push({gid:'T'+x,gn:tn(x),t:'new track'});for(const x of st.addF.filter(x=>x.type!=='eq'))card.add.push({gid:'T'+x.tid,gn:tn(x.tid),t:'+ '+fxn(x.type)});
  for(const x of st.addM)card.add.push({gid:'M',gn:'Master',t:'+ '+fxn(x.type)});for(const x of st.remF)card.rem.push({gid:'T'+x.tid,gn:tn(x.tid),t:'- '+fxn(x.type)});for(const x of st.remM)card.rem.push({gid:'M',gn:'Master',t:'- '+fxn(x.type)});
  for(const x of st.addF.filter(x=>x.type==='eq'))card.add.push({gid:'T'+x.tid,gn:tn(x.tid),t:'+ Pro EQ',eq:1});
  card.slider=D.ch.some(c=>c.k==='n')&&!D.structural;card.edit=D.ch.length>0||D.structural;
  const acts=(m&&m.acts||[]).join(' | ');
  if(typeof ASG==='object'&&ASG.last&&ASG.last!==A.asg&&(S.cmp||[]).some(c=>c.id===ASG.last)){const C=S.cmp.find(c=>c.id===ASG.last);card.kind='compare';card.w={t:C.name,rows:[['Variants',C.vars.map((v,i)=>String.fromCharCode(65+i)+' '+v.n).join(', ')]]};card.cmp=C.id}
  else if(typeof APX==='object'&&APX.lastDr&&APX.lastDr!==A.dr){const L=APX.lastDr,G=APX_DR[L.o.genre]||{},t=S.tracks.find(x=>x.id===L.tid),c=t&&t.clips.find(x=>x.id===L.cid),sw=L.o.swing!=null?+L.o.swing:G.sw;
    card.kind='drums';card.w={t:(G.n||'Drums')+' drums',rows:[['Bars',c?String(c.len/4):'-'],['Swing',sw+' %'],['Fills',L.o.fills!==false&&c&&c.len>=16?'phrase ends':'none'],['Take',String(L.o.seed||1)],['Track',t?t.name:'-']]};card.dr={g:L.o.genre,bars:c?c.len/4:8,sw,fills:L.o.fills!==false}}
  else if(typeof ACM==='object'&&ACM.last&&ACM.last!==A.acm){const L=ACM.last,t=S.tracks.find(x=>x.id===L.tid),c=t&&t.clips.find(x=>x.id===L.cid);
    if(L.kind==='chords'){const nm=axrChordNames(L.tid,L.cid);card.kind='chords';card.w={t:'Chords',rows:[['Key',axrKeyName()],['Chords',nm.join(' ')||'-'],['Bars',c?String(c.len/4):'-'],['Track',t?t.name:'-']]}}
    else{const role=(ACM.ROLE&&ACM.ROLE[L.o.role]||['Melody'])[0];card.kind='melody';card.role=L.o.role;card.w={t:role,rows:[['Notes',c&&c.notes?String(c.notes.length):'-'],['Key',axrKeyName()],['Bars',c?String(c.len/4):'-'],['Track',t?t.name:'-']]}}}
  else if(st.sec.length>=2&&st.clips){const sec=(S.sections||[]).filter(x=>st.sec.includes(x.id));const bars=sec.reduce((a,x)=>a+x.len/4,0);card.kind='arrange';card.w={t:'Arrangement',rows:[['Sections',sec.map(x=>x.name+' '+x.len/4).join(', ')],['Bars',String(bars)+' from bar '+(sec[0]?AIBAR(sec[0].start):1)]]}}
  else if(st.addM.length&&(S.mfx||[]).some(f=>f.apx&&st.addM.some(x=>x.fid===f.id))){const ch=(S.mfx||[]).filter(f=>f.apx),li=ch.find(f=>f.type==='limit'),me=ch.find(f=>f.type==='measure');card.kind='master';
    card.w={t:'Master chain',rows:[['Chain',ch.map(f=>fxn(f.type)).join(', ')]].concat(me?[['Target',me.p.tlufs+' LUFS']]:[]).concat(li?[['Ceiling',li.p.ceil+' dBTP'],['Limiter',(li.p.out<0?'out '+axrSg(li.p.out):axrSg(li.p.gain))+' dB']]:[])};card.tgt=me?me.p.tlufs:null}
  else if((st.addT.length||st.pre.length)&&typeof APX_SD==='object'){const ids=st.addT.concat(st.pre),t=S.tracks.find(x=>ids.includes(x.id));const R=t&&Object.values(APX_SD).find(r=>t.inst&&r.pre===t.inst.preset&&acts.includes(r.n));
    if(R){card.kind='sound';card.w={t:R.n,rows:[['Instrument',PRESETS[R.pre]?PRESETS[R.pre].name:R.pre],['Effects',(t.fx||[]).filter(f=>f.apx).map(f=>fxn(f.type)).join(', ')||'-'],['Track',t.name]]}}}
  if(card.kind==='edit'&&typeof AMX==='object'&&AMX.res&&AMX.res!==A.amx&&(!card.edit||!(m&&m.acts&&m.acts.length))){card.kind='mix';card.mix=axrMixData(AMX.res);card.ch=[];card.add=[];card.rem=[];card.slider=false;card.edit=false}
  if(card.kind==='edit'){const keys=new Set(D.ch.map(c=>c.p[c.p.length-1]));if(!D.ch.length&&!card.edit)return null;
    if(D.ch.length&&D.ch.every(c=>c.p.length===3&&c.p[2]==='trim'))card.kind='gain';else if(D.ch.some(c=>c.p.length===3&&c.p[2]==='vol')&&D.ch.every(c=>c.p.length===3&&/^(vol|trim)$/.test(c.p[2])))card.kind='balance';
    else if(D.ch.some(c=>c.band!=null)&&D.ch.every(c=>c.band!=null||c.ft==='eq'))card.kind='carve';else if(D.ch.length&&D.ch.every(c=>c.ft==='limit'&&c.p[0]==='M'))card.kind='mlim';card.keys=[...keys]}
  if(card.kind==='edit'&&!card.ch.length&&!card.add.length&&!card.rem.length)return null;
  return card}
/* ---------- rows of the Applied part, at an amount ---------- */
function axrBandTxt(bd,dn){const on=bd.on!==false,t=String(bd.t||'');if(!on)return[dn+' band','off'];if(t==='highpass')return[dn+' low cut',axrHz(bd.f)];if(t==='lowpass')return[dn+' high cut',axrHz(bd.f)];
  if(t==='lowshelf'||t==='highshelf')return[dn+' '+(t==='lowshelf'?'low':'high')+' shelf at '+axrHz(bd.f),axrSg(bd.g)+' dB'];return[dn+' '+(bd.g<0?'dip':'boost')+' at '+axrHz(bd.f)+', Q '+axrNum(bd.q),axrSg(bd.g)+' dB']}
function axrRows(card,A){const G=new Map(),grp=(gid,gn)=>{if(!G.has(gid))G.set(gid,{n:gn,r:[]});return G.get(gid)},bands=new Map();
  for(const x of card.add||[])if(!x.eq)grp(x.gid,x.gn).r.push([x.t,'added']);for(const x of card.rem||[])grp(x.gid,x.gn).r.push([x.t,'removed']);
  for(const c of card.ch||[]){const tr=c.p[0]==='T'?S.tracks.find(t=>t.id===c.p[1]):null,g=grp(c.gid,tr?tr.name:c.gn),v=axrAt(c,A),k=c.p[c.p.length-1];
    if(c.band!=null){const bk=c.fid+'|'+c.band;if(!bands.has(bk)){const live=axrRes(c.p);bands.set(bk,{g,dn:c.dn+(c.nw?' (new)':''),b:live?{...live.o}:{},ch:[]})}bands.get(bk).ch.push(c);continue}
    if(c.p.length===3&&k==='trim'){g.r.push(['trim',axrSg(v-c.b)+' dB']);continue}
    if(c.p.length===3&&k==='vol'){g.r.push(['fader',c.b>0&&v>0?axrSg(20*Math.log10(v/c.b))+' dB':axrNum(c.b)+' → '+axrNum(v)]);continue}
    if(c.p.length===3&&k==='pan'){g.r.push(['pan',axrNum(c.b)+' → '+axrNum(v)]);continue}
    if(c.p[2]==='sends'){const rt=S.tracks.find(t=>t.id===k);g.r.push(['send to '+(rt?rt.name:'return'),axrNum(c.b)+' → '+axrNum(v)]);continue}
    const lab=(c.dn?c.dn+' ':c.p[2]==='inst'?'':'')+(k==='on'?'':k),u=c.u?' '+c.u:'';
    if(c.k!=='n'){g.r.push([lab||c.dn||k,typeof v==='boolean'?(v?'on':'off'):'→ '+v]);continue}
    g.r.push([lab,axrNum(c.b)+' → '+axrNum(v)+u])}
  for(const B of bands.values()){const bd={...B.b};for(const c of B.ch)bd[c.p[c.p.length-1]]=axrAt(c,A);B.g.r.push(axrBandTxt(bd,B.dn))}
  return[...G.values()].filter(x=>x.r.length)}
/* ---------- directions ---------- */
function axrModel(){try{return!!AI.sample||!!(typeof AS==='object'&&AS&&AS.api&&AS.ok)}catch(e){return false}}
function axrDrPhrase(g){try{const G=APX_DR[g];for(const w of[G.n.toLowerCase().split(/[\/(]/)[0].trim(),g])if(apxDrGenre(w)===g)return w}catch(e){}return null}
function axrDirs(card,live){const D=[],add=(l,t)=>{if(!D.some(x=>x[1]===t))D.push([l,t||l])};if(!card)return D;
  const k=card.kind;
  if(k==='mix'){const f=card.mix.fix;if(f.includes('gain'))add('Fix gain staging');if(f.includes('eq'))add('Carve EQ space');if(f.includes('balance'))add('Balance my mix');add('Master it')}
  else if(k==='gain'||k==='balance'){add('Carve EQ space');add('Check my mix');add('Master it')}
  else if(k==='carve'){if(live){add('Deeper cuts');add('Gentler cuts')}add('Check my mix');add('Master it')}
  else if(k==='master'||k==='mlim'){if((S.mfx||[]).some(f=>f.apx&&f.type==='limit')){add('Louder (+2 dB)','Master louder');add('More dynamic (-2 dB)','Master more dynamic')}
    const tg=card.tgt;if(tg!==-14)add('Master for streaming');if(tg!==-9)add('Master it for pop');if(tg!==-8)add('Master it for house')}
  else if(k==='drums'){const d=card.dr,w=d&&axrDrPhrase(d.g);add('Another variation');if(w&&d.sw<75)add('More swing ('+Math.min(75,d.sw+6)+' %)','write '+w+' drums, '+d.bars+' bars, '+Math.min(75,d.sw+6)+'% swing'+(d.fills?'':', no fills'));
    if(w&&d.fills)add('No fills','write '+w+' drums, '+d.bars+' bars, '+d.sw+'% swing, no fills');add('Check my mix')}
  else if(k==='chords'){add('Add a melody over the chords');add('Add a bass line');add('Another progression')}
  else if(k==='melody'){add('Another melody');if(card.role!=='bassl')add('Add a bass line');add('Check my mix')}
  else if(k==='compare'){if(axrModel()){add('Deeper duck');add('Faster release')}add('Compare off');if(S.tracks.some(t=>/drum|kick|snare|hat/i.test(t.name)||(t.inst&&t.inst.preset==='drums')))add('Glue the drums');add('Check my mix')}
  else if(k==='arrange'||k==='sound'){add('Check my mix');add('Master it')}
  else{add('Check my mix')}
  return D}
/* ---------- own steering rules (they understand what the chips send) ---------- */
function axrLiveCard(){for(let i=AI.msgs.length-1;i>=0;i--){const c=AI.msgs[i].card;if(c&&c.edit)return{c,m:AI.msgs[i]}}return null}
function axrRule(q){const s=String(q||'').toLowerCase().trim();let m;
  if((m=s.match(/^(deeper|stronger|harder|more|gentler|softer|lighter|subtler|less)( eq)? (cuts?|dips?|carving)$/))){const L=axrLiveCard();if(!L||L.c.kind!=='carve'||!L.c.slider||/\(undone\)$/.test(L.m.t||''))return'There is no EQ carving to scale. Say “carve EQ space” first.';
    if(axrMatch(L.c)==null)return'The EQ moves were edited by hand since, so I leave them as they are.';const up=/^(deeper|stronger|harder|more)/.test(s),A=up?1.5:.5;
    if(Math.abs(L.c.cur-A)<1e-6)return'The cuts are already at '+Math.round(A*100)+' %.';pushUndo();L.c.hist.push(L.c.cur);L.c.g=(L.c.g||0)+1;axrApply(L.c,A,true);AXR.steer=L.c.seq;
    return'EQ moves at '+Math.round(A*100)+' % of what I applied ('+(up?'deeper':'gentler')+'): '+axrRows(L.c,A).map(g=>g.n+' '+g.r.map(r=>r[1]).join(', ')).slice(0,4).join('; ')+'. The Amount slider on the card shows it.'}
  if(/^(master (it )?louder|louder master)$/.test(s)||/^(master (it )?more dynamic|more dynamic master)$/.test(s)){const li=(S.mfx||[]).find(f=>f.apx&&f.type==='limit');if(!li)return'There is no assistant master chain yet. Say “master it” first.';
    const up=/louder/.test(s),d=FXDEF.limit&&FXDEF.limit.p,cl=(k,v)=>{const r=d&&d[k];return r?Math.max(r[0],Math.min(r[1],v)):v};aiPush();
    if(up){if(li.p.out<0)li.p.out=+cl('out',Math.min(0,li.p.out+2)).toFixed(1);else li.p.gain=+cl('gain',li.p.gain+2).toFixed(1)}else{if(li.p.gain>0)li.p.gain=+cl('gain',Math.max(0,li.p.gain-2)).toFixed(1);else li.p.out=+cl('out',li.p.out-2).toFixed(1)}
    aiLog('Limiter '+(li.p.out<0?'output '+axrSg(li.p.out):axrSg(li.p.gain))+' dB');aiDone();try{AMX.res=null}catch(e){}
    return(up?'Louder: ':'More dynamic: ')+'the master limiter now '+(li.p.out<0?'outputs '+axrSg(li.p.out):'drives '+axrSg(li.p.gain))+' dB (ceiling '+li.p.ceil+' dBTP). Say “check my mix” to measure it.'}
  return null}
/* ---------- drawing ---------- */
function axrTable(card){const M=card.mix,loud=Math.max(-70,...M.tr.map(t=>t.lu)),cls=(v,w,b)=>b?' class="bad"':w?' class="warn"':'';
  const row=(n,pk,lu,cr,drum,bus)=>'<tr><td>'+axrE(n)+'</td><td'+cls(pk,pk>-3,pk>=0||(bus&&pk>-1))+'>'+axrF1(pk)+'</td><td'+cls(lu,!bus&&loud-lu>25&&lu>-60,false)+'>'+(lu<-60?'-inf':axrF1(lu))+'</td><td'+cls(cr,(drum&&cr<6&&cr>0)||(bus&&cr<6),false)+'>'+axrF1(cr)+'</td></tr>';
  return'<table class="axrT"><colgroup><col><col class="axrN"><col class="axrN"><col class="axrN"></colgroup><tr><th>Track</th><th>Peak</th><th>LUFS</th><th>Crest</th></tr>'+M.tr.map(t=>row(t.n,t.pk,t.lu,t.cr,/drum|kick|snare/.test(t.role),false)).join('')+
    row('Mix',M.bus.pk,M.bus.lu,M.bus.cr,false,true)+(M.mst?row('Master out',M.mst.pk,M.mst.lu,M.mst.cr,false,true):'')+'</table>'}
function axrPlain(card,A){const k=card.kind;
  if(k==='mix'){const M=card.mix,n=M.fin.length+M.mk.length;return'The mix peaks at '+axrF1(M.bus.pk)+' dBFS and '+axrF1(M.bus.lu)+' LUFS. '+(n?n+' thing'+(n===1?'':'s')+' to fix'+(M.fin[0]?': '+M.fin[0].t.replace(/\.$/,''):M.mk[0]?': '+M.mk[0].a+' and '+M.mk[0].b+' overlap':'')+'.':'Nothing to fix.')}
  if(card.w){const r=card.w.rows.slice(0,2).map(x=>x[0].toLowerCase()+' '+x[1]).join(', ');return card.w.t+': '+r+'.'}
  const G=axrRows(card,A),n=G.length;return n?'Changed '+n+' place'+(n===1?'':'s')+': '+G.slice(0,3).map(g=>g.n).join(', ')+(n>3?' and more':'')+'.':'Done.'}
function axrCardHtml(m,i,live){const card=m.card,simple=axrMode()==='simple',undone=card.edit&&/\(undone\)$/.test(m.t||'');
  const A=undone?0:card.cur,h=[],title={mix:'Mix check',gain:'Applied: gain staging',balance:'Applied: balance',carve:'Applied: EQ carving',mlim:'Applied: master limiter',edit:'Applied'}[card.kind]||(card.w?card.w.t:'Applied');
  let sub='';if(card.kind==='mix')sub=card.mix.bars+' bars';else if(undone)sub='undone';else if(card.edit)sub='one undo step';
  h.push('<div class="axrH"><b>'+axrE(title)+'</b><small>'+axrE(sub)+'</small></div>');
  if(simple){h.push('<div class="axrP">'+axrE(axrPlain(card,A))+'</div>')}
  else{
    if(card.kind==='mix'){const M=card.mix;h.push(axrTable(card));const F=M.fin.map(f=>[f.l,f.t]).concat(M.mk.map(x=>[x.s>.4?'yellow':'blue',x.a+' × '+x.b+': '+x.band+', '+axrHz(x.lo)+' to '+axrHz(x.hi)]));
      if(F.length)h.push('<div class="axrF">'+F.slice(0,8).map((f,j)=>'<div class="axrL '+f[0]+'"><i>'+(j+1)+'</i><span>'+axrE(f[1])+'</span></div>').join('')+'</div>');else h.push('<div class="axrF"><div class="axrL"><i>-</i><span>No problems found: headroom is fine and nothing masks.</span></div></div>');
      const fx=M.fix,B=[];if(fx.includes('gain'))B.push('Fix gain staging');if(fx.includes('eq'))B.push('Carve EQ space');if(fx.includes('balance'))B.push('Balance my mix');
      const all=(fx.includes('balance')?['Balance my mix']:fx.includes('gain')?['Fix gain staging']:[]).concat(fx.includes('eq')?['Carve EQ space']:[]);card.fixall=all;
      h.push('<div class="axrA">'+(all.length>=2?'<button type="button" class="axrB pr" data-axrfix="'+i+'">Fix all ('+all.length+')</button>':'')+B.map(x=>'<button type="button" class="axrB" data-aiq="'+axrE(x)+'">'+axrE(x)+'</button>').join('')+(B.length?'':'<button type="button" class="axrB" data-aiq="Master it">Master it</button>')+'</div>')}
    if(card.w)h.push('<div class="axrW">'+card.w.rows.map(r=>'<div class="axrR"><span>'+axrE(r[0])+'</span><b>'+axrE(r[1])+'</b></div>').join('')+'</div>');
    if(card.kind==='compare'){const C=(S.cmp||[]).find(c=>c.id===card.cmp);if(C&&typeof ASG==='object'&&ASG.last===C.id){const src=[...document.querySelectorAll('#aip .aiq .asgB')];
      if(src.length)h.push('<div class="axrA axrCmp">'+src.map(b=>{const a=b.dataset.asg,kp=a[0]==='k';return'<button type="button" class="axrB'+(b.classList.contains('on')?' on':'')+(kp?' pr':'')+'" data-axrv="'+axrE(a)+'">'+axrE(kp?'Keep this one ('+b.textContent.replace(/^Keep\s*/,'')+')':b.textContent)+'</button>'}).join('')+'</div>')}
      else h.push('<div class="axrP">This compare set is closed.</div>')}
    if(card.kind!=='mix'){const G=axrRows(card,A);if(G.length)h.push('<div class="axrF axrAp">'+G.map(g=>g.r.length===1?'<div class="axrR"><span><em>'+axrE(g.n)+'</em> '+axrE(g.r[0][0])+'</span><b>'+axrE(g.r[0][1])+'</b></div>':'<div class="axrG">'+axrE(g.n)+'</div>'+g.r.map(r=>'<div class="axrR"><span>'+axrE(r[0])+'</span><b>'+axrE(r[1])+'</b></div>').join('')).join('')+'</div>')}}
  const one=card.keys&&card.keys.length===1;
  if(card.slider&&!undone&&(!simple||one)){if(live){const ok=axrMatch(card)!=null,v=Math.round((ok?card.cur:card.cur)*100);
      h.push('<div class="axrS'+(ok?'':' off')+'"><span>Amount</span><input type="range" min="0" max="150" step="1" value="'+v+'" data-axrs="'+i+'" style="--v:'+(v/1.5)+'%"'+(ok?'':' disabled')+' aria-label="Amount of the change"><output>'+v+' %</output>'+
        '<button type="button" class="axrB'+(card.cur===0?' on':'')+'" data-axrab="'+i+'"'+(ok?'':' disabled')+' title="Flip between before (0 %) and the amount">A/B</button></div>'+(ok?'':'<div class="axrP dim">Edited by hand since: the slider is off so your changes stay.</div>'))}
    else if(card.cur!==1)h.push('<div class="axrP dim">Left at '+Math.round(card.cur*100)+' %.</div>')}
  return'<div class="axrC'+(axrDense()?'':' loose')+'" data-axrc="'+i+'">'+h.join('')+'</div>'}
function axrDress(){const w=document.getElementById('aip'),L=w&&w.querySelector('.aim');if(!L)return;w.classList.toggle('axrOn',true);const B=L.querySelectorAll(':scope>.aib');if(B.length!==AI.msgs.length||!B.length)return;
  const lv=axrLiveCard(),liveSeq=lv?lv.c.seq:-1;let last=-1;for(let i=AI.msgs.length-1;i>=0;i--)if(AI.msgs[i].r==='a'){last=i;break}
  for(let i=0;i<AI.msgs.length;i++){const m=AI.msgs[i];if(!m.card||m.r!=='a'||m.card.kind==='steer')continue;try{B[i].insertAdjacentHTML('afterend',axrCardHtml(m,i,m.card.seq===liveSeq))}catch(e){console.warn(e)}}
  if(last>=0&&last===AI.msgs.length-1&&!AI.busy){const m=AI.msgs[last];let c=m.card;if(!c&&!(m.acts&&m.acts.length))for(let j=last-1;j>=0&&!c;j--)c=AI.msgs[j].card||null;if(c&&c.kind==='steer')c=AI.msgs.map(x=>x.card).find(x=>x&&x.seq===c.ref)||null;
    if(c){const lc=c.seq===liveSeq&&c.slider&&axrMatch(c)!=null;let D=axrDirs(c,lc);if(axrMode()==='simple')D=D.slice(0,3);
      if(D.length){const anchor=L.querySelector(':scope>[data-axrc="'+last+'"]')||B[last];anchor.insertAdjacentHTML('afterend','<div class="axrD"><em>Next</em>'+D.map(d=>'<button type="button" class="axrB" data-aiq="'+axrE(d[1])+'">'+axrE(d[0])+'</button>').join('')+'</div>')}}}
  L.scrollTop=L.scrollHeight}
/* ---------- events ---------- */
function axrCardAt(el){const i=+el.dataset.axrs||+el.dataset.axrab;return AI.msgs[i]&&AI.msgs[i].card}
function axrOut(inp,A){const v=Math.round(A*100);inp.value=v;inp.style.setProperty('--v',(v/1.5)+'%');const o=inp.parentElement.querySelector('output');if(o)o.textContent=v+' %';const ab=inp.parentElement.querySelector('[data-axrab]');if(ab)ab.classList.toggle('on',A===0)}
if(AXR.on){
  if(!document.getElementById('axrCss')){const st=document.createElement('style');st.id='axrCss';st.textContent=
   '#aip .axrC{position:relative;z-index:1;flex:none;align-self:stretch;min-width:0;background:#171a22;border:1px solid rgba(255,255,255,.1);border-radius:10px;overflow:hidden;color:#c9cedb;font-size:12px;line-height:1.4;white-space:normal}'+
   '#aip .axrH{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:baseline;gap:4px 8px;padding:6px 11px;border-bottom:1px solid rgba(255,255,255,.07);color:#e4e7ef}#aip .axrH small{color:#8a90a0;font-size:11px}'+
   '#aip .axrT{width:100%;border-collapse:collapse;table-layout:fixed}#aip .axrT col.axrN{width:58px}#aip .axrT td,#aip .axrT th{padding:2px 11px 2px 4px;text-align:right;font:11.5px ui-monospace,"DejaVu Sans Mono",Menlo,monospace;color:#e4e7ef;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}'+
   '#aip .axrT th{color:#6f7482;font-weight:400}#aip .axrT td:first-child,#aip .axrT th:first-child{text-align:left;padding-left:11px;font:12px inherit;font-family:inherit}#aip .axrT tr:nth-last-child(-n+1) td{border-top:0}'+
   '#aip .axrT .warn{color:#ffb86b}#aip .axrT .bad{color:#ff7a70}'+
   '#aip .axrF,#aip .axrW{padding:5px 11px 6px;border-top:1px solid rgba(255,255,255,.07)}#aip .axrH+.axrW,#aip .axrH+.axrF{border-top:0}'+
   '#aip .axrL{display:flex;gap:7px;margin:2px 0;min-width:0}#aip .axrL i{font-style:normal;color:#8a90a0;font:11px ui-monospace,monospace;flex:none;min-width:10px}#aip .axrL span{min-width:0;overflow-wrap:anywhere}'+
   '#aip .axrL.red i{color:#ff7a70}#aip .axrL.yellow i{color:#ffb86b}#aip .axrL.blue i{color:#4cc9f0}'+
   '#aip .axrG{color:#8a90a0;font-size:11px;margin-top:3px}#aip .axrG:first-child{margin-top:0}'+
   '#aip .axrR{display:flex;justify-content:space-between;gap:10px;min-width:0;padding:1px 0}#aip .axrR span{min-width:0;overflow-wrap:anywhere}#aip .axrR em{font-style:normal;color:#8a90a0}#aip .axrR b{flex:none;max-width:62%;text-align:right;font:11.5px ui-monospace,"DejaVu Sans Mono",Menlo,monospace;color:#e4e7ef;overflow-wrap:anywhere;white-space:normal}'+
   '#aip .axrP{padding:7px 11px;color:#c9cedb}#aip .axrP.dim{color:#8a90a0;font-size:11px;padding-top:0}'+
   '#aip .axrA{display:flex;flex-wrap:wrap;gap:6px;padding:7px 11px;border-top:1px solid rgba(255,255,255,.07)}'+
   '#aip .axrB{font:inherit;font-size:11.5px;text-transform:none;letter-spacing:0;white-space:normal;text-align:left;min-width:0;min-height:0;height:auto;line-height:1.3;padding:4px 10px;border-radius:8px;background:#2a2e3a;border:1px solid rgba(255,255,255,.1);color:#e4e7ef;cursor:pointer}'+
   '#aip .axrB:hover{border-color:#4cc9f0;color:#fff}#aip .axrB.pr{background:#4cc9f0;color:#06131a;font-weight:600;border-color:#4cc9f0}#aip .axrB.on{background:#3a3020;border-color:#ff9a3c;color:#fff}#aip .axrB[disabled]{opacity:.45;cursor:default}'+
   '#aip .axrS{display:flex;align-items:center;gap:9px;padding:8px 11px;border-top:1px solid rgba(255,255,255,.07);color:#9aa0ae;font-size:11.5px;min-width:0}'+
   '#aip .axrS output{font:11.5px ui-monospace,"DejaVu Sans Mono",monospace;color:#e4e7ef;min-width:40px;text-align:right}'+
   '#aip .axrS input{-webkit-appearance:none;appearance:none;flex:1;min-width:0;width:auto;height:4px;margin:0;border-radius:2px;background:linear-gradient(90deg,#4cc9f0 var(--v,66%),#2a2e3a var(--v,66%));outline:none;border:0;padding:0}'+
   '#aip .axrS input::-webkit-slider-thumb{-webkit-appearance:none;width:14px;height:14px;border-radius:50%;background:#e4e7ef;border:0}#aip .axrS input::-moz-range-thumb{width:14px;height:14px;border-radius:50%;background:#e4e7ef;border:0}'+
   '#aip .axrS.off input{filter:grayscale(1);opacity:.5}'+
   '#aip .axrD{position:relative;z-index:1;flex:none;display:flex;flex-wrap:wrap;gap:6px;align-items:center;align-self:stretch;min-width:0}#aip .axrD em{font-style:normal;color:#6f7482;font-size:11px}#aip .axrD .axrB{background:#1c1f28}'+
   '#aip .axrC.loose .axrH,#aip .axrC.loose .axrF,#aip .axrC.loose .axrW,#aip .axrC.loose .axrA,#aip .axrC.loose .axrS,#aip .axrC.loose .axrP{padding-top:9px;padding-bottom:9px}#aip .axrC.loose .axrT td{padding-top:4px;padding-bottom:4px}';
   document.head.appendChild(st)}
  {const _s=aiSend;aiSend=async function(text){if(AI.busy||!String(text||'').trim())return _s.apply(this,arguments);let A=null;try{A=axrState()}catch(e){}const n0=AI.msgs.length;AXR.steer=null;
    const r=await _s.apply(this,arguments);try{const m=AI.msgs[n0+1];if(A&&m&&m.r==='a'){if(AXR.steer!=null)m.card={kind:'steer',ref:AXR.steer,seq:0};else{const c=axrMake(A,axrState(),m);if(c)m.card=c}}AXR.steer=null;aiRender()}catch(e){console.warn('axr',e)}return r}}
  {const _l=aiLocal;aiLocal=function(q){const r=axrRule(q);return r!==null?r:_l.apply(this,arguments)}}
  {const _r=aiRender;aiRender=function(){const r=_r.apply(this,arguments);try{axrDress()}catch(e){console.warn(e)}return r}}
  document.addEventListener('input',e=>{const inp=e.target;if(!inp||!inp.matches||!inp.matches('#aip input[data-axrs]'))return;const card=axrCardAt(inp);if(!card)return;
    if(AXR.drag!==card){if(axrMatch(card)==null){inp.disabled=true;axrOut(inp,card.cur);return}pushUndo();card.hist.push(card.cur);card.g=(card.g||0)+1;AXR.drag=card}
    const A=Math.max(0,Math.min(150,+inp.value))/100;axrApply(card,A,false);axrOut(inp,A)});
  document.addEventListener('change',e=>{const inp=e.target;if(!inp||!inp.matches||!inp.matches('#aip input[data-axrs]'))return;const card=axrCardAt(inp);AXR.drag=null;if(card&&axrMatch(card)!=null)axrSync(true)});
  document.addEventListener('click',e=>{const t=e.target&&e.target.closest?e.target:null;if(!t)return;
    const ab=t.closest('#aip [data-axrab]');if(ab){e.preventDefault();e.stopPropagation();const card=axrCardAt(ab);if(!card||axrMatch(card)==null){aiRender();return}pushUndo();card.hist.push(card.cur);card.g=(card.g||0)+1;
      const amt=card.amt>0?card.amt:1;axrApply(card,card.cur>0?0:amt,true);const inp=ab.parentElement.querySelector('input');if(inp)axrOut(inp,card.cur);return}
    const fx=t.closest('#aip [data-axrfix]');if(fx){e.preventDefault();e.stopPropagation();const m=AI.msgs[+fx.dataset.axrfix],L=m&&m.card&&m.card.fixall;if(!L||AI.busy)return;(async()=>{for(const x of L){await aiSend(x)}})();return}
    const v=t.closest('#aip [data-axrv]');if(v){e.preventDefault();e.stopPropagation();const src=[...document.querySelectorAll('#aip .aiq .asgB')].find(b=>b.dataset.asg===v.dataset.axrv);if(src)src.click();return}
    const u=t.closest('#aip [data-aiundo]');if(u){const m=AI.msgs[+u.dataset.aiundo],c=m&&m.card;if(c&&c.g>0){for(let k=0;k<c.g;k++)undo();c.g=0;c.hist=[];c.cur=1;c.amt=1}}},true);
}
/* ===== end task AXR ===== */
