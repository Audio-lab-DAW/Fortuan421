/* ===== task APX (Ilja, 14 Dec 2026: the assistant learns mixing and production skills) =====
   Seven skills for the Axolotl assistant, researched in docs/assistant/production-skills.md: a mix check and gain staging, EQ carving
   (masking), a mastering chain per genre with a loudness target, drum programming, arrangement from your loop, sound design recipes,
   and a teaching mode that explains every change.
   Shared pieces for every thread that teaches the assistant:
   - AIS (window.AIS): one skill registry. AIS.add({id,title,chips(ctx),match(text),run(text),tools:[{name,description,inputSchema,run}],sys()}).
     Rules run ahead of the older aiLocal rules, tools become AI tools, sys() extends the system prompt, chips fill the chat's quick row.
     Tools and rules may return a Promise (the analyser renders audio); the assistant paths await it.
   - AMX (AMX_HOOKS.analyze): the assistant's ears. On request only it renders each track and the mix offline (renderMix, 24 kHz,
     at most 16 bars) and measures peak, loudness, crest and nine bands; finds clipping, headroom, rumble and masking pairs.
   CPU: nothing per frame, no timer, no canvas, no light, no observer; audio renders only while a request runs. Off: UI.apxX=false. */
const AIS=window.AIS||(window.AIS={list:[],teach:false,last:[],
  add(sk){if(!sk||!sk.id)return;const i=this.list.findIndex(x=>x.id===sk.id);if(i>=0)this.list[i]=sk;else this.list.push(sk);
    for(const t of sk.tools||[]){if(typeof t.run==='function')AIT[t.name]=t.run;if(!AITOOLS.some(x=>x.name===t.name))AITOOLS.push({name:t.name,description:t.description,inputSchema:t.inputSchema||{type:'object',properties:{}}})}}});
const APX={on:typeof UI!=='object'||!UI||UI.apxX!==false,why:[],lastWhy:[]};
const AMX={res:null,busy:false,sig:''};
const AMX_HOOKS={},APX_HOOKS={};
AIS.teach=!!(typeof UI==='object'&&UI&&UI.aisTeach);
/* ---------- small helpers ---------- */
const apxLow=s=>String(s||'').toLowerCase();
const apxDb=x=>x>1e-12?20*Math.log10(x):-120;
const apxF1=x=>(Math.round(x*10)/10).toFixed(1);
const apxHz=f=>f>=1000?(Math.round(f/100)/10)+' kHz':Math.round(f)+' Hz';
function apxRnd(seed){let s=(seed|0)||1;return()=>{s^=s<<13;s^=s>>>17;s^=s<<5;return((s>>>0)%100000)/100000}}
/* one action with its reason: the reason is shown in teaching mode and by "explain what you did" */
function apxDid(what,why){aiLog(what);APX.why.push({what,why})}
function apxTeachTail(){const W=APX.why.splice(0);if(W.length)APX.lastWhy=W;if(!AIS.teach||!W.length)return'';const seen=new Set(),L=[];
  for(const w of W){if(!w.why||seen.has(w.why))continue;seen.add(w.why);L.push(w.why)}return L.length?' Why: '+L.slice(0,6).join(' '):''}
function apxProgress(t){try{const m=AI.msgs[AI.msgs.length-1];if(m&&m.r==='a'&&AI.busy){m.t=t;aiRender()}}catch(e){}}
/* ---------- roles ---------- */
const APX_ROLE_NAME=[[/\bkick|\bbd\b|bass ?drum/,'kick'],[/\bsnare|\bclap|\brim/,'snare'],[/\bhat|\bhh\b|hihat|cymbal|\bride|shaker|tamb/,'hats'],[/\bperc|conga|bongo|tom\b|cowbell/,'perc'],
  [/\bdrum|\bbeat|\bkit\b|break/,'drums'],[/\b808|\bsub\b/,'sub'],[/\bbass|reese|growl|wobble/,'bass'],[/\bvox|vocal|voice|sing|acapella/,'vocal'],[/\blead|melod|hook|synth ?lead|topline/,'lead'],
  [/\bpluck|\barp/,'pluck'],[/\bpad|string|choir|atmo|drone/,'pad'],[/\bchord|\bstab|organ/,'chords'],[/\bkeys|piano|rhodes|\bep\b|\bkey\b/,'keys'],[/\bfx\b|riser|sweep|impact|noise|sfx/,'fx']];
const APX_ROLE_PRE={drums:'drums',kick:'kick',zsnare:'snare',zclap:'snare',zhat:'hats',ztom:'perc',vxkit:'drums',quasar:'drums',perc:'perc',sub:'sub',sbass:'sub',bass:'bass',reese:'bass',acid:'bass',growl:'bass',psyb:'bass',acen:'bass',
  pad:'pad',strings:'pad',pluck:'pluck',keys:'keys',saw:'lead',square:'lead',sfx:'fx',vxsyn:'vocal'};
function apxRole(t){if(!t)return'other';if(t.kind==='return')return'return';if(t.kind==='group')return'group';const n=apxLow(t.name);for(const[r,k]of APX_ROLE_NAME)if(r.test(n))return k;
  const p=t.inst&&t.inst.preset;if(p&&APX_ROLE_PRE[p])return APX_ROLE_PRE[p];const P=p&&PRESETS[p];if(P&&P.cat==='Bass')return'bass';if(P&&P.cat==='Drums')return'drums';if(P&&P.cat==='Pads')return'pad';
  if(t.kind==='audio'){const A=AMX.res&&AMX.res.tracks.find(x=>x.id===t.id);if(A){if(A.cent<180)return'bass';if(A.cent>5000)return'hats';if(A.crest>14&&A.cent<1200)return'drums'}return'audio'}
  return'synth'}
const APX_LOWROLE=new Set(['kick','sub','bass','drums']);
/* ---------- the analyser (AMX) ---------- */
const AMX_BANDS=[['sub',20,60],['bass',60,120],['low-mid',120,250],['mud',250,500],['boxy',500,1000],['presence',1000,2500],['edge',2500,5000],['brilliance',5000,10000],['air',10000,16000]];
const AMX_BW=[1,1,.8,.8,.6,.9,.9,.5,.4];
function amxSig(){try{return JSON.stringify([S.bpm,S.master,(S.mfx||[]).map(f=>[f.type,f.on,f.p]),S.tracks.map(t=>[t.id,t.vol,t.pan,t.trim||0,t.mute,t.solo,t.fx.map(f=>[f.type,f.on,f.p]),t.inst,t.clips.map(c=>[c.start,c.len,c.mute,c.off,c.notes?c.notes.length:0])]),S.loopRange])}catch(e){return String(Math.random())}}
/* how many tracks play in each bar */
function amxBusy(){const N=Math.max(1,Math.ceil(songEnd()/4)),cnt=new Array(N).fill(0);for(const t of S.tracks){if(t.kind==='group'||t.kind==='return'||t.mute)continue;const on=new Set();
  for(const c of t.clips){if(c.mute)continue;for(let b=Math.floor(c.start/4);b<Math.ceil((c.start+c.len)/4-1e-6)&&b<N;b++)on.add(b)}for(const b of on)cnt[b]++}return cnt}
/* the bars to listen to: the loop range, else the busiest stretch (at most `max` bars) */
function amxWindow(max){max=max||16;if(S.loopRange&&S.loopRange.b>S.loopRange.a)return{b0:S.loopRange.a,b1:Math.min(S.loopRange.b,S.loopRange.a+max*4),why:'the loop range'};
  const cnt=amxBusy(),N=cnt.length,L=Math.min(max,N);let best=0,bs=-1;for(let i=0;i+L<=N;i++){let s=0;for(let j=i;j<i+L;j++)s+=cnt[j];if(s>bs){bs=s;best=i}}
  return{b0:best*4,b1:(best+L)*4,why:'bars '+(best+1)+' to '+(best+L)+', where most tracks play'}}
/* integrated loudness (BS.1770 gating) of a stereo buffer */
function amxLufs(buf){const sr=buf.sampleRate,n=buf.length,seg=Math.max(1,Math.round(sr*.1)),ns=Math.floor(n/seg);if(ns<4)return-70;const P=[];
  for(let c=0;c<2;c++){const x=buf.getChannelData(Math.min(c,buf.numberOfChannels-1)),y=kFilter(x,sr),p=new Float64Array(ns);for(let s=0;s<ns;s++){let a=0;for(let i=s*seg,e=i+seg;i<e;i++)a+=y[i]*y[i];p[s]=a/seg}P.push(p)}
  const B=[];for(let s=0;s+4<=ns;s++)B.push((P[0][s]+P[0][s+1]+P[0][s+2]+P[0][s+3]+P[1][s]+P[1][s+1]+P[1][s+2]+P[1][s+3])/4);
  const L=z=>-.691+10*Math.log10(z),a=B.filter(z=>z>0&&L(z)>-70);if(!a.length)return-70;const g=L(a.reduce((p,z)=>p+z,0)/a.length)-10,b=a.filter(z=>L(z)>g);return b.length?L(b.reduce((p,z)=>p+z,0)/b.length):-70}
/* one buffer: peak, rms, crest, loudness, bands, low peak frequency, centroid, which 2048-sample frames sound */
function amxMeasure(buf){const sr=buf.sampleRate,n=buf.length,L=buf.getChannelData(0),R=buf.getChannelData(Math.min(1,buf.numberOfChannels-1));let pk=0,ss=0;
  for(let i=0;i<n;i++){const a=Math.abs(L[i]),b=Math.abs(R[i]);if(a>pk)pk=a;if(b>pk)pk=b;ss+=(L[i]*L[i]+R[i]*R[i])*.5}
  const rms=Math.sqrt(ss/Math.max(1,n)),N=2048,F=Math.floor(n/N),re=new Float64Array(N),im=new Float64Array(N),win=new Float64Array(N),pw=new Float64Array(N/2),act=new Uint8Array(F);
  for(let i=0;i<N;i++)win[i]=.5-.5*Math.cos(2*Math.PI*i/(N-1));let fa=0;const fr=[];
  for(let f=0;f<F;f++){let e=0;for(let i=0;i<N;i++){const v=(L[f*N+i]+R[f*N+i])*.5;e+=v*v;re[i]=v*win[i];im[i]=0}const fr0=Math.sqrt(e/N);fr.push(fr0);if(fr0<.0018)continue;act[f]=1;fa++;fftIP(re,im);for(let k=1;k<N/2;k++)pw[k]+=re[k]*re[k]+im[k]*im[k]}
  const hz=k=>k*sr/N,bands=AMX_BANDS.map(([nm,a,b])=>{let s=0;for(let k=Math.max(1,Math.ceil(a*N/sr));k<Math.min(N/2,b*N/sr);k++)s+=pw[k];return fa?10*Math.log10(s/fa+1e-20):-120});
  let lk=0,lv=0;for(let k=Math.ceil(30*N/sr);k<250*N/sr;k++)if(pw[k]>lv){lv=pw[k];lk=k}let low=hz(lk);if(lk>1&&lk<N/2-1){const a=pw[lk-1],b=pw[lk],c=pw[lk+1],d=a-2*b+c;if(d<0)low=hz(lk+.5*(a-c)/d)}
  let num=0,den=0;for(let k=1;k<N/2;k++){num+=hz(k)*pw[k];den+=pw[k]}let lowE=0,tot=0;for(let k=1;k<N/2;k++){tot+=pw[k];if(hz(k)<60)lowE+=pw[k]}
  /* loudest 400 ms RMS (90th percentile) for the glue compressor threshold */
  const seg=Math.round(sr*.4),st=[];for(let i=0;i+seg<=n;i+=seg){let a=0;for(let j=i;j<i+seg;j++)a+=(L[j]*L[j]+R[j]*R[j])*.5;st.push(Math.sqrt(a/seg))}st.sort((x,y)=>x-y);
  return{peak:apxDb(pk),rms:apxDb(rms),crest:apxDb(pk)-apxDb(rms),lufs:amxLufs(buf),bands,low:Math.round(low),cent:den?Math.round(num/den):0,lowShare:tot?lowE/tot:0,act,frac:F?fa/F:0,loud:st.length?apxDb(st[Math.floor(st.length*.9)]):-120}}
async function amxRender(b0,b1,only,noMaster){const keep=S.mfx;if(noMaster)S.mfx=[];try{return await renderMix(24000,b0,b1,0,false,only||null,false)}finally{S.mfx=keep}}
/* the analysis; cached until the song changes */
async function amxAnalyze(o){o=o||{};const sig=amxSig();if(!o.force&&AMX.res&&AMX.sig===sig&&(!o.bars||AMX.res.bars===o.bars))return AMX.res;if(AMX.busy)throw new Error('I am already listening to the mix.');AMX.busy=true;
  try{const W=amxWindow(o.bars||16),solo=S.tracks.some(t=>t.solo),list=S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return'&&trkAudible(t,solo)&&t.clips.some(c=>!c.mute&&c.start<W.b1&&c.start+c.len>W.b0)),out=[];
    let i=0;for(const t of list){i++;apxProgress('Listening to the mix… '+t.name+' ('+i+' of '+list.length+')');const b=await amxRender(W.b0,W.b1,t.id,false),m=amxMeasure(b);m.id=t.id;m.name=t.name;m.role=apxRole(t);m.vol=t.vol;m.trim=t.trim||0;out.push(m);await new Promise(r=>setTimeout(r,0))}
    apxProgress('Listening to the whole mix…');const bus=amxMeasure(await amxRender(W.b0,W.b1,null,true)),mst=(S.mfx||[]).some(f=>f.on)?amxMeasure(await amxRender(W.b0,W.b1,null,false)):bus;
    for(const m of out)if(m.role==='audio'||m.role==='synth'){const t=S.tracks.find(x=>x.id===m.id);m.role=m.cent<200?'bass':m.cent>5500?'hats':m.crest>15&&m.cent<1500?'drums':m.role==='audio'?'other':'synth'}
    const R={b0:W.b0,b1:W.b1,bars:(W.b1-W.b0)/4,why:W.why,tracks:out,bus,master:mst,findings:[],masks:[]};amxFind(R);AMX.res=R;AMX.sig=amxSig();return R}
  finally{AMX.busy=false}}
/* masking pairs: both care about the band, neither wins it clearly, both play at the same time */
function amxMasks(R){const T=R.tracks,M=[];for(let i=0;i<T.length;i++)for(let j=i+1;j<T.length;j++){const a=T[i],b=T[j];if(a.lufs<-60||b.lufs<-60)continue;
  let both=0,any=0;const n=Math.min(a.act.length,b.act.length);for(let k=0;k<n;k++){if(a.act[k]&&b.act[k])both++;if(a.act[k]||b.act[k])any++}const co=any?both/any:0;if(co<.25)continue;
  const am=Math.max(...a.bands),bm=Math.max(...b.bands);AMX_BANDS.forEach((B,k)=>{const da=am-a.bands[k],db=bm-b.bands[k],gap=Math.abs(a.bands[k]-b.bands[k]);if(da>9||db>9||gap>8)return;
    if(k>=7)return;const sc=AMX_BW[k]*(1-gap/8)*(1-Math.max(da,db)/12)*co;if(sc>.12)M.push({a:a.id,b:b.id,an:a.name,bn:b.name,ar:a.role,br:b.role,band:B[0],k,lo:B[1],hi:B[2],gap:+gap.toFixed(1),score:+sc.toFixed(2)})})}
  M.sort((x,y)=>y.score-x.score);const seen=new Set(),out=[];for(const m of M){const key=m.a+'|'+m.b;if(seen.has(key))continue;seen.add(key);out.push(m)}return out.slice(0,8)}
function amxFind(R){const F=R.findings,loudest=Math.max(-70,...R.tracks.map(t=>t.lufs)),add=(lvl,txt,why,fix)=>F.push({lvl,txt,why,fix});
  const out=R.master;if(out.peak>=-.05)add('red','The master clips: it peaks at '+apxF1(out.peak)+' dBFS.','Anything at or over 0 dBFS distorts on every player.','gain');
  else if(R.bus.peak>-1)add('red','The mix leaves no headroom: it peaks at '+apxF1(R.bus.peak)+' dBFS before the master chain.','Mastering needs about 3 to 6 dB of room above the peaks.','gain');
  else if(R.bus.peak>-3)add('yellow','The mix is hot: it peaks at '+apxF1(R.bus.peak)+' dBFS before the master chain.','A mix that peaks around -6 dBFS leaves room for the master chain.','gain');
  for(const t of R.tracks){if(t.lufs<-60)continue;if(t.peak>=0)add('yellow',t.name+' peaks over 0 dBFS ('+apxF1(t.peak)+').','Fortuan does not clip inside a track, but drive and dynamics devices react to level, and it eats the mix headroom.','gain');
    else if(t.peak>-3)add('yellow',t.name+' is hot: peaks at '+apxF1(t.peak)+' dBFS.','Tracks peaking between -12 and -6 dBFS sum with room to spare.','gain');
    if(loudest-t.lufs>25&&t.frac>.2)add('blue',t.name+' is very quiet ('+apxF1(loudest-t.lufs)+' LU under the loudest track).','It may be forgotten or turned down by mistake.','balance');
    if(!APX_LOWROLE.has(t.role)&&t.role!=='other'&&t.lowShare>.15)add('yellow',t.name+' has '+Math.round(t.lowShare*100)+'% of its energy below 60 Hz.','Rumble from non-bass sounds muddies the low end; a low cut clears it.','eq');
    if((t.role==='drums'||t.role==='kick'||t.role==='snare')&&t.crest<6&&t.crest>0)add('yellow',t.name+' sounds squashed (crest '+apxF1(t.crest)+' dB).','Drums with less than about 6 dB between peak and average lose their punch.','dyn')}
  R.masks=amxMasks(R);for(const m of R.masks.slice(0,5))add(m.score>.4?'yellow':'blue',m.an+' and '+m.bn+' fight in the '+m.band+' ('+apxHz(m.lo)+' to '+apxHz(m.hi)+').','Both have their strongest energy there at about the same level, so one hides the other.','eq');
  if(R.bus.crest<6&&R.bus.lufs>-60)add('yellow','The whole mix is very dense (crest '+apxF1(R.bus.crest)+' dB).','There is little left for a master limiter to work with.','dyn')}
function amxReport(R){const L=[];L.push('I listened to '+R.why+' ('+R.bars+' bars). Mix: peaks '+apxF1(R.bus.peak)+' dBFS, '+apxF1(R.bus.lufs)+' LUFS'+(R.master!==R.bus?', after the master chain '+apxF1(R.master.peak)+' dBFS and '+apxF1(R.master.lufs)+' LUFS':'')+'.');
  if(!R.findings.length)L.push('No problems: levels have headroom and nothing fights for the same space.');
  else{const ic={red:'🔴',yellow:'🟡',blue:'🔵'};for(const f of R.findings.slice(0,9))L.push(ic[f.lvl]+' '+f.txt+(AIS.teach?' '+f.why:''))}
  const fx=new Set(R.findings.map(f=>f.fix));const S2=[];if(fx.has('gain'))S2.push('“fix gain staging”');if(fx.has('eq'))S2.push('“carve EQ space”');if(fx.has('balance'))S2.push('“balance my mix”');if(S2.length)L.push('Say '+S2.join(' or ')+' and I fix it (one undo).');
  return L.join('\n')}
function amxJson(R){return{bars:[AIBAR(R.b0),AIBAR(R.b1)-1],mix:{peak_dbfs:+apxF1(R.bus.peak),lufs:+apxF1(R.bus.lufs),crest_db:+apxF1(R.bus.crest)},master_out:{peak_dbfs:+apxF1(R.master.peak),lufs:+apxF1(R.master.lufs)},
  tracks:R.tracks.map(t=>({id:t.id,name:t.name,role:t.role,peak_dbfs:+apxF1(t.peak),lufs:+apxF1(t.lufs),crest_db:+apxF1(t.crest),low_hz:t.low,centroid_hz:t.cent,bands_db:Object.fromEntries(AMX_BANDS.map((b,k)=>[b[0],+apxF1(t.bands[k])]))})),
  masking:R.masks.map(m=>({a:m.an,b:m.bn,band:m.band,from_hz:m.lo,to_hz:m.hi,level_gap_db:m.gap,score:m.score})),findings:R.findings.map(f=>f.lvl+': '+f.txt)}}
/* ---------- skill 1: gain staging and balance ---------- */
const APX_BAL={kick:0,snare:-2,drums:0,bass:-3,sub:-3,lead:-4,vocal:-4,chords:-7,keys:-7,pluck:-7,synth:-7,audio:-6,other:-8,pad:-10,hats:-11,perc:-12,fx:-14};
async function apxGainStage(o){o=o||{};const R=await amxAnalyze({force:true}),tgt=o.target_peak_db!=null?Math.max(-12,Math.min(-1,+o.target_peak_db)):-6;if(!R.tracks.length)return'Nothing is playing in the song yet.';
  const off=Math.max(-24,Math.min(24,tgt-R.bus.peak));aiPush();let n=0;
  if(Math.abs(off)>=.5){for(const m of R.tracks){const t=S.tracks.find(x=>x.id===m.id);if(!t)continue;t.trim=Math.max(-24,Math.min(24,+((t.trim||0)+off).toFixed(1)));n++}
    apxDid('Gain '+(off>0?'+':'')+apxF1(off)+' dB on '+n+' tracks','The mix peaked at '+apxF1(R.bus.peak)+' dBFS; the same Gain change on every track brings it to '+tgt+' dBFS without changing your balance, which leaves room for the master chain.')}
  for(const m of R.tracks){const pk=m.peak+off;if(pk>-3){const t=S.tracks.find(x=>x.id===m.id);if(!t)continue;const d=-3-pk;t.trim=Math.max(-24,+((t.trim||0)+d).toFixed(1));apxDid(t.name+' Gain '+apxF1(d)+' dB','It still peaked at '+apxF1(pk)+' dBFS on its own; tracks that peak below -3 dBFS sum with room to spare.')}}
  aiDone();AMX.res=null;
  if(!AI.acts.length)return'Gain staging is already fine: the mix peaks at '+apxF1(R.bus.peak)+' dBFS, near the '+tgt+' dBFS target.'+apxTeachTail();
  return'Gain staged: '+(Math.abs(off)>=.5?'every track\'s Gain moved '+(off>0?'+':'')+apxF1(off)+' dB so the mix peaks near '+tgt+' dBFS (it was '+apxF1(R.bus.peak)+'). ':'')+'Faders are untouched.'+apxTeachTail()}
async function apxBalance(){const R=await amxAnalyze({force:true});const T=R.tracks.filter(t=>t.lufs>-60);if(!T.length)return'Nothing is playing yet.';
  const anc=T.find(t=>t.role==='kick')||T.find(t=>t.role==='drums')||T.find(t=>t.role==='bass'||t.role==='sub')||T.reduce((a,b)=>a.lufs>b.lufs?a:b),ref=anc.lufs-(APX_BAL[anc.role]??-6);aiPush();
  for(const m of T){if(m===anc)continue;const t=S.tracks.find(x=>x.id===m.id);if(!t)continue;const want=ref+(APX_BAL[m.role]??-8),d=Math.max(-18,Math.min(12,want-m.lufs));if(Math.abs(d)<1)continue;
    const nv=Math.max(0,Math.min(1,t.vol*Math.pow(10,d/20)));const real=apxDb(nv/Math.max(1e-6,t.vol));t.vol=+nv.toFixed(3);apxDid(t.name+' fader '+(real>0?'+':'')+apxF1(real)+' dB',t.name+' ('+m.role+') sits about '+Math.abs(APX_BAL[m.role]??-8)+' LU under the '+anc.name+' in a classic static mix.')}
  aiDone();AMX.res=null;const s=await apxGainStage({});return'Balanced around '+anc.name+' ('+anc.role+'): '+(AI.acts.length?AI.acts.length+' changes. ':'')+s}
/* ---------- skill 2: EQ carving ---------- */
const APX_HPF={pad:150,chords:120,keys:120,lead:150,pluck:180,vocal:100,hats:350,perc:200,snare:80,fx:150,synth:110,return:250};
const APX_PRI={lead:9,vocal:10,snare:7,pluck:6,keys:5,chords:4,pad:3,hats:5,perc:4,fx:2,synth:5,audio:5,other:4,drums:8,kick:9,bass:8,sub:8};
const APX_SUB_808=/trap|drill|hip|dubstep|808|phonk|reggaeton|rap/;
function apxEqOf(t){let f=t.fx.find(x=>x.type==='eq'&&x.apx);if(f)return f;f=mkFx('eq');f.apx=1;let i=0;while(i<t.fx.length&&FXDEF[t.fx[i].type]&&FXDEF[t.fx[i].type].midi)i++;t.fx.splice(i,0,f);return f}
/* a bell: reuse a free bell near the frequency, else the free one; the deeper cut wins when merging */
function apxBell(f,hz,g,q){const B=f.p.bands,pk=[2,3,4].map(i=>B[i]);let b=pk.find(x=>x.on&&x.g!==0&&Math.abs(Math.log2(x.f/hz))<.34)||pk.find(x=>x.g===0)||pk.reduce((a,x)=>Math.abs(x.g)<Math.abs(a.g)?x:a);
  if(b.g!==0&&Math.abs(Math.log2(b.f/hz))<.34){if(g<0&&b.g<0)g=Math.min(b.g,g)}b.t='peaking';b.f=Math.round(hz);b.g=+Math.max(-6,Math.min(2,g)).toFixed(1);b.q=q;b.on=true;return b}
function apxHp(f,hz){const b=f.p.bands[0];if(b.on&&b.f>=hz)return false;b.t='highpass';b.f=Math.round(hz);b.on=true;b.sl=24;return true}
async function apxCarve(o){o=o||{};const R=await amxAnalyze({force:true}),gen=apxLow(o.genre||'')+' '+apxLow(S.genre||''),bassOwnsSub=APX_SUB_808.test(gen)||R.tracks.some(t=>/808/.test(apxLow(t.name)));aiPush();let n=0;
  const tr=id=>S.tracks.find(x=>x.id===id);
  /* low cuts by role, where the track has little real content below the cut */
  if(o.low_cuts!==false)for(const m of R.tracks){const t=tr(m.id);if(!t||APX_LOWROLE.has(m.role))continue;const hz=APX_HPF[m.role]||(m.role==='audio'?100:0);if(!hz)continue;
    const below=m.bands[0]>-100&&m.bands[1]>-100?Math.max(m.bands[0],m.bands[1])-Math.max(...m.bands):-99;if(m.low<hz*.8&&below>-6&&m.role!=='hats')continue;
    if(apxHp(apxEqOf(t),hz)){n++;apxDid(t.name+': low cut at '+apxHz(hz),'A '+m.role+' does not need the lows under '+apxHz(hz)+'; cutting them leaves the low end to the kick and bass.')}}
  /* rumble cut on kick, bass, sub */
  for(const m of R.tracks){const t=tr(m.id);if(!t||!APX_LOWROLE.has(m.role)||m.role==='drums')continue;const f=apxEqOf(t);if(apxHp(f,m.role==='kick'?30:25)){n++;apxDid(t.name+': rumble cut at '+(m.role==='kick'?30:25)+' Hz','Sub-sonic energy below about 25-30 Hz is felt as mud and eats headroom, but nobody hears it.')}}
  /* masking pairs */
  for(const x of R.masks.slice(0,6)){const A=R.tracks.find(t=>t.id===x.a),B=R.tracks.find(t=>t.id===x.b);if(!A||!B)continue;let own=A,yield_=B;
    const low=x.k<=1,isK=r=>r==='kick'||r==='drums',isB=r=>r==='bass'||r==='sub';
    if(low&&((isK(A.role)&&isB(B.role))||(isB(A.role)&&isK(B.role)))){const K=isK(A.role)?A:B,Bs=K===A?B:A;own=bassOwnsSub?Bs:K;yield_=own===K?Bs:K}
    else if((APX_PRI[B.role]||5)>(APX_PRI[A.role]||5)){own=B;yield_=A}
    const t=tr(yield_.id),to=tr(own.id);if(!t)continue;const f=apxEqOf(t);let hz,g,q;
    if(low){hz=own.role==='kick'||own.role==='drums'?Math.max(40,Math.min(90,own.low||60)):Math.max(35,Math.min(120,own.low||55));g=-4;q=2}
    else if(x.k<=3){hz=x.k===2?200:320;g=-3;q=1.4}
    else{const c=Math.sqrt(x.lo*x.hi);hz=Math.max(800,Math.min(5000,c));g=-2.5;q=1.2}
    apxBell(f,hz,g,q);n++;
    apxDid(t.name+': '+g+' dB at '+apxHz(hz)+' (Q '+q+')',own.name+' ('+own.role+') owns the '+x.band+' here; a '+Math.abs(g)+' dB dip on '+t.name+' at '+apxHz(hz)+' lets it through'+(low&&!bassOwnsSub&&own.role!=='bass'&&own.role!=='sub'?' (in trap or hip-hop the 808 would own the sub instead)':'')+'.');
    if(to&&!low&&g<=-2.5&&o.boost!==false&&(own.role==='lead'||own.role==='vocal')){apxBell(apxEqOf(to),hz,1,1);apxDid(to.name+': +1 dB at '+apxHz(hz),'A small boost on the owner at the same spot, smaller than the cut, makes the pocket clearer.')}}
  /* effect returns: low cut and high cut */
  for(const t of S.tracks)if(t.kind==='return'&&t.fx.some(f=>/reverb|hall|conv|delay|tdelay|etape|bdelay/.test(f.type))){const f=apxEqOf(t);if(apxHp(f,250)){const lp=f.p.bands[6];lp.on=true;lp.f=10000;n++;apxDid(t.name+': low cut 250 Hz, high cut 10 kHz','Reverb and delay lows and highs smear the mix; the middle is where space is heard.')}}
  aiDone();AMX.res=null;if(!n)return'I found no clashes worth an EQ move.'+apxTeachTail();
  return'Carved space with '+n+' EQ move'+(n===1?'':'s')+' (Pro EQ on each track, marked as the assistant\'s): '+AI.acts.slice(-n).slice(0,8).join('; ')+'.'+apxTeachTail()}
/* ---------- skill 3: mastering ---------- */
const APX_MT=[['streaming',/stream|spotify|youtube|apple|tidal|soundcloud|deezer/,-14,-1,'mid'],['pop',/\bpop\b/,-9,-1,'mid'],['hip-hop',/hip.?hop|trap|drill|rap|phonk|boom.?bap/,-8,-1,'heavy'],
  ['drum and bass',/dnb|drum.?(and|&|n).?bass|jungle|dubstep|bass music|neuro/,-7,-.3,'heavy'],['psytrance',/psy/,-7,-1,'heavy'],['house',/house|techno|edm|trance|club|garage|disco|electro|hardstyle|big room/,-8,-.3,'heavy'],
  ['rock',/rock|metal|punk|grunge/,-9,-1,'mid'],['r&b',/r&b|rnb|soul|neo.?soul/,-10,-1,'mid'],['lo-fi',/lo.?fi|chill|lounge/,-12,-1,'mid'],['reggaeton',/reggaeton|dembow|afro|amapiano|dancehall/,-8,-1,'heavy'],
  ['jazz',/jazz|acoustic|folk|singer|blues|country/,-16,-1,'light'],['cinematic',/classical|orchestr|cinematic|film|score|ambient/,-18,-1,'light']];
function apxMasterGenre(q){const s=apxLow(q);for(const g of APX_MT)if(g[1].test(s))return g;
  if(S.bpm>=160)return APX_MT[3];if(S.bpm>=118&&S.bpm<=150)return APX_MT[5];if(S.bpm<100)return APX_MT[2];return APX_MT[1]}
async function apxMaster(o){o=o||{};const q=apxLow(o.q||'')+' '+apxLow(o.genre||'');const G=apxMasterGenre(q);let tgt=o.target_lufs!=null?+o.target_lufs:G[2],tp=o.true_peak!=null?+o.true_peak:G[3];if(o.streaming||/stream|spotify|youtube/.test(q)){tgt=-14;tp=-1}
  tgt=Math.max(-24,Math.min(-5,tgt));tp=Math.max(-3,Math.min(0,tp));const R=await amxAnalyze({force:true});if(R.bus.lufs<-60)return'The mix is silent in '+R.why+', so there is nothing to master.';aiPush();
  /* keep the user's own master devices, switch off old limiters, loudness meters and clippers, drop an older assistant chain */
  const off=[];S.mfx=(S.mfx||[]).filter(f=>!f.apx);for(const f of S.mfx)if(f.on&&/^(limit|clip|loud)$/.test(f.type)){f.on=false;off.push(FXDEF[f.type].name)}
  /* tonal balance against a -4.5 dB/octave line, with a genre low-end offset */
  const B=R.bus.bands,ref=B[5],line=k=>{const oc=[40,85,175,350,700,1550,3500,7000,12600][k];return ref-4.5*Math.log2(oc/1550)},lo=(B[0]+B[1])/2-(line(0)+line(1))/2,hi=(B[7]+B[8])/2-(line(7)+line(8))/2,mud=B[3]-line(3);
  const lowOff=G[4]==='heavy'?3:G[4]==='light'?-2:0,ls=+Math.max(-2,Math.min(2,(lowOff-lo)/2)).toFixed(1),hs=+Math.max(-2,Math.min(2,(0-hi)/2)).toFixed(1);
  const eq=mkFx('eq');eq.apx=1;const b=eq.p.bands;b[0].on=true;b[0].f=28;b[0].sl=24;b[1].g=Math.abs(ls)>=.3?ls:0;b[5].g=Math.abs(hs)>=.3?hs:0;if(mud>2.5){b[2].f=300;b[2].g=-1.5;b[2].q=1}
  const cp=mkFx('comp');cp.apx=1;Object.assign(cp.p,{ratio:2,attack:30,release:150,knee:6,rms:60,threshold:Math.round(Math.max(-40,Math.min(-6,R.bus.loud-3))),makeup:1.5,mix:100});
  const chain=[eq,cp];if(G[4]==='heavy'){const sa=mkFx('sat');sa.apx=1;Object.assign(sa.p,{d1:12,d2:10,d3:8,mix:40});chain.push(sa)}
  const im=mkFx('imager');im.apx=1;Object.assign(im.p,{x1:120,w1:0,w2:100,w3:105,w4:110});chain.push(im);
  const li=mkFx('limit');li.apx=1;Object.assign(li.p,{ceil:tp,rel:120,look:3,tp:true,out:0,gain:0});chain.push(li);
  const me=mkFx('measure');me.apx=1;Object.assign(me.p,{tgt:'custom',tlufs:tgt,ttp:tp});chain.push(me);S.mfx=S.mfx.concat(chain);
  /* reach the target: render the loudest 8 bars, measure, move the limiter gain; at most 4 passes */
  const sub=(()=>{const cnt=amxBusy();let best=R.b0/4,bs=-1;for(let i=R.b0/4;i+8<=Math.max(R.b0/4+8,R.b1/4);i++){let s=0;for(let j=i;j<i+8;j++)s+=cnt[j]||0;if(s>bs){bs=s;best=i}}return{a:best*4,b:best*4+Math.min(32,R.b1-best*4)}})();
  /* g above 0 drives the limiter; below 0 (the mix is already louder than the target) turns its output down instead */
  let got=-70,g=Math.max(-12,Math.min(24,tgt-(R.bus.lufs+1)));let clip=null;
  for(let pass=0;pass<4;pass++){li.p.gain=+Math.max(0,g).toFixed(1);li.p.out=+Math.min(0,g).toFixed(1);apxProgress('Mastering… pass '+(pass+1)+', limiter '+(g>=0?'+':'')+apxF1(g)+' dB');const buf=await renderMix(24000,sub.a,sub.b,0,false,null,false);got=amxLufs(buf);const d=tgt-got;if(Math.abs(d)<=.5)break;
    g=Math.max(-12,Math.min(24,g+d*(pass?0.9:1)));if(g>=8&&!clip){clip=mkFx('clip');clip.apx=1;Object.assign(clip.p,{gain:3,ceil:-1.5,mix:100,out:0});S.mfx.splice(S.mfx.indexOf(li),0,clip);g-=3}}
  aiDone();AMX.res=null;const lim=li.p.gain+(clip?3:0);
  apxDid('Master chain: Pro EQ, Compressor, '+(G[4]==='heavy'?'Saturate, ':'')+'Stereo Imager, '+(clip?'Clipper, ':'')+'Limiter, Meter','The classic order: correct the tone, glue with gentle 2:1 compression (30 ms attack lets the punch through), make the lows mono for clubs, then the limiter raises loudness to the target without going over '+tp+' dBTP.');
  if(ls||hs)apxDid('Tone: low shelf '+(ls>0?'+':'')+ls+' dB, high shelf '+(hs>0?'+':'')+hs+' dB','Next to a typical '+G[0]+' master (about 4.5 dB less per octave'+(lowOff?', '+(lowOff>0?'+':'')+lowOff+' dB in the lows for this genre':'')+') your mix had '+(lo>=0?'+':'')+apxF1(lo)+' dB in the lows and '+(hi>=0?'+':'')+apxF1(hi)+' dB in the highs; half of that is corrected.');
  apxDid('Limiter '+(li.p.out<0?'output '+apxF1(li.p.out):'+'+apxF1(li.p.gain))+' dB, ceiling '+tp+' dBTP','Measured '+apxF1(got)+' LUFS on the loudest bars against the '+tgt+' LUFS target for '+G[0]+'.');
  const st=tgt>-14?' Streaming services play it about '+apxF1(-14-tgt).replace('-','')+' dB quieter (they normalise to -14 LUFS); say “master for Spotify” for a -14 version.':'';
  return'Mastered for '+G[0]+': '+apxF1(got)+' LUFS on the loudest bars (target '+tgt+'), true peak ceiling '+tp+' dBTP. Chain on the master: '+chain.map(f=>FXDEF[f.type].name).concat(clip?['Clipper']:[]).join(', ')+'.'+(off.length?' I switched off your '+off.join(', ')+'.':'')+(lim>10?' The limiter works hard (+'+apxF1(lim)+' dB): the mix itself is quiet, so gain staging first would help.':'')+st+apxTeachTail()}
/* ---------- skill 4: drum programming ---------- */
/* parts: k kick, s snare, c clap, r rim, h closed hat, ph pedal hat, o open hat, sh shaker, cg conga, cb cowbell, rd ride, cr crash, t toms.
   steps 1-16 per bar ("|" splits bar 1 and bar 2); ~N ghost, >N accent, N/2 a 1/32 double, N/3 a 1/8 triplet roll from N */
const APX_DR={
 house:{n:'House',bpm:[120,128],sw:56,fill:'snare',p:{k:'1 5 9 13',c:'5 13',o:'3 7 11 15',h:'1 2 4 5 6 8 9 10 12 13 14 16',sh:'1 3 5 7 9 11 13 15'}},
 deephouse:{n:'Deep house',bpm:[118,124],sw:58,fill:'snare',p:{k:'1 5 9 13',c:'5 13',r:'~4 ~11 ~16',o:'3 7 11 15',sh:'2 4 6 8 10 12 14 16',cg:'8 12'}},
 techno:{n:'Techno',bpm:[125,140],sw:52,fill:'clap',p:{k:'>1 5 9 13',c:'~5 ~13',h:'1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16',o:'3 7 11 15',r:'4 11'}},
 trance:{n:'Trance / psytrance',bpm:[136,148],sw:50,fill:'snare',p:{k:'>1 5 9 13',c:'13',o:'3 7 11 15',h:'2 4 6 8 10 12 14 16',rd:'1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16'}},
 hardstyle:{n:'Hardstyle',bpm:[150,160],sw:50,fill:'snare',p:{k:'>1 5 9 13',c:'5 13',o:'3 7 11 15'}},
 trap:{n:'Trap',bpm:[130,150],sw:50,fill:'trap',p:{k:'>1 8 11|1 4 11',c:'9|9',h:'1 3 5 7/2 9 11 13 15/3|1 3 5 7 9 11/2 13 15/2',o:'|16'}},
 drill:{n:'Drill',bpm:[140,145],sw:50,fill:'trap',p:{k:'>1 4 11|3 8 11',s:'9 16|9',h:'1 4 7 9 11/3 13 15|1 4 7 9 12 13/2 15'}},
 boombap:{n:'Boom bap',bpm:[85,95],sw:60,fill:'snare',p:{k:'>1 4 11|1 8 11',s:'5 13 ~16|5 13',h:'1 3 5 7 9 11 13 15'}},
 lofi:{n:'Lo-fi hip-hop',bpm:[70,90],sw:63,fill:'snare',p:{k:'1 8 11',s:'5 ~7 13 ~15',h:'1 3 5 7 9 11 13',o:'15',sh:'2 4 6 8 10 12 14 16'}},
 dnb:{n:'Drum and bass',bpm:[170,176],sw:52,fill:'snare',p:{k:'>1 11',s:'5 ~8 ~10 13',h:'1 3 5 7 9 11 13 15',rd:'1 3 5 7 9 11 13 15'}},
 jungle:{n:'Jungle / breakbeat',bpm:[160,170],sw:54,fill:'snare',p:{k:'>1 3 11',s:'5 ~8 ~10 13 ~16',h:'1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16'}},
 dubstep:{n:'Dubstep',bpm:[138,142],sw:50,fill:'snare',p:{k:'>1 11',s:'9',h:'1 3 5 7 9 11 13 15',o:'|15'}},
 garage:{n:'UK garage (2-step)',bpm:[130,136],sw:62,fill:'snare',p:{k:'>1 11|1 8 11',s:'5 13',h:'1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16',o:'3 11',r:'8'}},
 reggaeton:{n:'Reggaeton (dembow)',bpm:[88,100],sw:50,fill:'snare',p:{k:'>1 5 9 13',s:'4 7 12 15',h:'1 3 5 7 9 11 13 15'}},
 afrobeats:{n:'Afrobeats',bpm:[100,115],sw:55,fill:'tom',p:{k:'>1 7 9 15',r:'4 7 12 15',c:'13',sh:'1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16',cg:'3 11'}},
 amapiano:{n:'Amapiano',bpm:[110,115],sw:57,fill:'tom',p:{k:'1 5 9 13',c:'5 13',sh:'1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16',o:'15',cg:'4 7 11'}},
 pop:{n:'Pop / rock',bpm:[90,130],sw:50,fill:'tom',p:{k:'>1 9 11',s:'5 13',h:'1 3 5 7 9 11 13 15'}},
 funk:{n:'Funk',bpm:[95,110],sw:54,fill:'snare',p:{k:'>1 3 11',s:'5 ~8 ~10 13',h:'1 2 3 4 5 6 7 8 9 10 11 12 13 14',o:'15'}},
 jersey:{n:'Jersey club',bpm:[140,145],sw:50,fill:'clap',p:{k:'1 5 9 12 15',c:'5 13',h:'1 3 5 7 9 11 13 15'}}};
const APX_DRW=[['deephouse',/deep house|deep-house/],['techno',/techno/],['trance',/trance|psy/],['hardstyle',/hardstyle|hardcore/],['drill',/drill/],['trap',/trap|phonk/],['boombap',/boom.?bap|hip.?hop|90s/],['lofi',/lo.?fi|chill/],
  ['dnb',/dnb|drum.?(and|&|n).?bass|liquid|neuro/],['jungle',/jungle|breakbeat|amen|breaks/],['dubstep',/dubstep|riddim|bass music/],['garage',/garage|2.?step|ukg/],['reggaeton',/reggaeton|dembow|latin/],['afrobeats',/afro/],
  ['amapiano',/amapiano|piano/],['funk',/funk|disco/],['jersey',/jersey|club beat/],['house',/house|edm/],['pop',/pop|rock|indie/]];
const APX_PART={k:['kick'],s:['snare'],c:['clap','snare'],r:['rim','snare'],h:['chat'],ph:['chat'],o:['ohat','chat'],sh:['shaker','perc'],cg:['perc','tom'],cb:['cowbell','perc'],rd:['ride','chat'],cr:['crash','ride'],t:['tom'],t1:['tom'],t2:['tom'],t3:['tom']};
const APX_GM={k:36,s:38,c:39,r:37,h:42,ph:44,o:46,sh:48,cg:47,cb:50,rd:51,cr:49,t1:45,t2:43,t3:41};
function apxDrGenre(q){const s=apxLow(q);for(const[k,r]of APX_DRW)if(r.test(s))return k;const b=S.bpm;return b>=165?'dnb':b>=150?'hardstyle':b>=136?'trance':b>=118?'house':b>=96?'pop':b>=80?'boombap':'lofi'}
function apxPad(t,part){const PG=APX_GM[part];if(!t||!t.inst||t.inst.preset!=='drums')return PG;try{const P=ensurePads(t.inst),ty=APX_PART[part]||['perc'];if(part==='t1'||part==='t2'||part==='t3'){const toms=P.map((p,i)=>p.type==='tom'?i:-1).filter(i=>i>=0);
  if(toms.length){const i=toms[Math.min(toms.length-1,{t1:toms.length-1,t2:Math.floor(toms.length/2),t3:0}[part])];return 36+i}}for(const x of ty){const i=P.findIndex(p=>p.type===x&&!p.mute);if(i>=0)return 36+i}}catch(e){}return PG}
function apxDrTokens(str){return String(str||'').trim().split(/\s+/).filter(Boolean).map(w=>{const m=w.match(/^([~>]?)(\d+)(?:\/(\d))?$/);return m?{st:+m[2],mod:m[1],div:m[3]?+m[3]:1}:null}).filter(Boolean)}
function apxDrVel(part,st,mod){if(mod==='~')return.34;if(mod==='>')return 1;if(part==='k')return.95;if(part==='s'||part==='c')return.9;if(part==='h'||part==='sh'||part==='rd')return st%4===1?.8:st%2?.66:.5;if(part==='o')return.72;return.75}
/* swing (MPC style): even 16ths start at sw % of their 8th */
const apxSwing=(st,sw)=>{const i=st-1,pair=Math.floor(i/2);return i%2?pair*.5+.5*sw/100:pair*.5};
function apxDrBar(G,b,o,rnd,t,out,s0){const sw=o.swing!=null?Math.max(50,Math.min(75,+o.swing)):G.sw;for(const part of Object.keys(G.p)){const ph=String(G.p[part]).split('|'),str=ph.length>1?ph[b%2]:ph[0];const pad=apxPad(t,part);
  for(const k of apxDrTokens(str)){if(k.st<1||k.st>16)continue;const base=s0+apxSwing(k.st,sw),v0=apxDrVel(part,k.st,k.mod);const n=k.div===3?3:k.div===2?2:1,step=k.div===3?(.5/3):.125;
    for(let j=0;j<n;j++){let s=base+j*step,v=n>1?Math.min(1,v0*(.75+.25*j/(n-1||1))):v0;if(o.humanize!==false&&!(part==='k'&&k.st%4===1)){s+=(rnd()-.5)*.03;v*=1+(rnd()-.5)*.12}
      out.push({p:pad,s:Math.max(s0,+s.toFixed(4)),l:part==='o'||part==='cr'||part==='rd'?.45:.2,v:+Math.max(.08,Math.min(1,v)).toFixed(3)})}}}}
function apxDrFill(G,kind,big,t,out,s0,rnd){const from=big?9:13,kill=new Set(['s','c','k','t1','t2','t3','h','o']);for(let i=out.length-1;i>=0;i--){const n=out[i];if(n.s>=s0+(from-1)*.25-1e-6&&n.s<s0+4&&[apxPad(t,'s'),apxPad(t,'c'),apxPad(t,'o')].includes(n.p))out.splice(i,1)}
  const L=17-from;for(let i=0;i<L;i++){const st=from+i,s=s0+(st-1)*.25,v=+(.5+.5*i/(L-1)).toFixed(3);
    if(kind==='tom'){const part=i<L/3?'t1':i<2*L/3?'t2':'t3';out.push({p:apxPad(t,part),s,l:.2,v})}
    else if(kind==='trap'){for(let j=0;j<2;j++)out.push({p:apxPad(t,'h'),s:+(s+j*.125).toFixed(4),l:.1,v:+(v*.9).toFixed(3)});if(i===L-1)out.push({p:apxPad(t,'o'),s,l:.4,v:.8})}
    else if(kind==='clap'){if(i%2===0||i>=L-4)out.push({p:apxPad(t,'c'),s,l:.2,v})}
    else out.push({p:apxPad(t,'s'),s,l:.18,v})}}
function apxDrumTrack(o){let t=o.track_id!=null?aiTrack(o.track_id):null;if(t)return{t};const sel=S.tracks.find(x=>x.id===selT);if(sel&&sel.inst&&sel.inst.preset==='drums')return{t:sel};
  t=S.tracks.find(x=>x.inst&&x.inst.preset==='drums');if(t)return{t};aiPush();t=mkTrack('inst','drums','Drums');S.tracks.push(t);apxDid('Added a drum kit track','');return{t,made:true}}
function apxWriteDrums(o){o=o||{};const key=APX_DR[o.genre]?o.genre:apxDrGenre(o.genre||o.q||''),G=APX_DR[key],bars=Math.max(1,Math.min(32,+o.bars||(S.loopRange?(S.loopRange.b-S.loopRange.a)/4:8))),
  sb=Math.max(1,+o.start_bar||(S.loopRange?AIBAR(S.loopRange.a):1)),seed=(o.seed|0)||1,rnd=apxRnd(seed*7919+bars),{t,made}=apxDrumTrack(o);aiPush();
  const notes=[];for(let b=0;b<bars;b++){apxDrBar(G,b,o,rnd,t,notes,b*4);const last=b===bars-1,ph=bars>=8?8:4;if(o.fills!==false&&bars>=4&&((b+1)%4===0||last)){const big=(b+1)%ph===0||last;const kinds=[G.fill,'snare','tom'];apxDrFill(G,seed>1?kinds[seed%3]:G.fill,big,t,notes,b*4,rnd)}
    if(o.fills!==false&&bars>=4&&b>0&&b%4===0)notes.push({p:apxPad(t,'cr'),s:b*4,l:1,v:.85})}
  notes.sort((x,y)=>x.s-y.s||x.p-y.p);
  let c=o.reuse?(t.clips.find(x=>x.id===o.reuse)):null;if(c&&c.notes){c.notes=notes}else{c=mkClip({start:AIB(sb),len:bars*4,name:G.n,notes});t.clips=t.clips.filter(x=>!(x.start>=c.start-1e-6&&x.start<c.start+c.len-1e-6&&x.notes&&x.name===G.n));t.clips.push(c)}
  AIS.lastId='drums';try{selT=t.id}catch(e){}APX.lastDr={o:{...o,genre:key,seed},cid:c.id,tid:t.id};
  apxDid(G.n+' drums, '+bars+' bars on '+t.name,G.n+' sits at '+G.bpm[0]+'-'+G.bpm[1]+' BPM with '+(G.sw>50?'about '+G.sw+'% swing (the even 16ths come late, a '+(G.sw>=60?'lazy, bouncy':'subtle')+' feel)':'a straight grid')+'; fills mark every '+(bars>=8?'8':'4')+'-bar phrase so the listener feels the sections.');
  aiDone();try{renderTracks()}catch(e){}const bpmOk=S.bpm>=G.bpm[0]-4&&S.bpm<=G.bpm[1]+4;
  return'Wrote '+G.n+' drums: '+bars+' bars from bar '+sb+' on '+t.name+(made?' (new kit track)':'')+', '+(o.swing!=null?o.swing:G.sw)+'% swing'+(o.fills!==false&&bars>=4?', fills at the phrase ends':'')+'.'+(bpmOk?'':' Tip: '+G.n+' is usually '+G.bpm[0]+'-'+G.bpm[1]+' BPM; the song is '+S.bpm+'. Say “tempo '+Math.round((G.bpm[0]+G.bpm[1])/2)+'” to change it.')+apxTeachTail()}
/* ---------- skill 5: arrangement ---------- */
const APX_AR={club:{n:'Club',sec:[['Intro',16,'intro'],['Groove',16,'groove'],['Breakdown',16,'break'],['Build',8,'build'],['Drop',16,'drop'],['Break',8,'break'],['Drop 2',16,'drop2'],['Outro',16,'outro']]},
 edm:{n:'EDM',sec:[['Intro',8,'intro'],['Verse',16,'groove'],['Build',8,'build'],['Drop',16,'drop'],['Break',8,'break'],['Build',8,'build'],['Drop 2',16,'drop2'],['Outro',8,'outro']]},
 bass:{n:'Bass music',sec:[['Intro',16,'intro'],['Build',8,'build'],['Drop',16,'drop'],['Break',16,'break'],['Build',8,'build'],['Drop 2',16,'drop2'],['Outro',8,'outro']]},
 dnb:{n:'Drum and bass',sec:[['Intro',32,'intro'],['Drop',32,'drop'],['Breakdown',16,'break'],['Build',8,'build'],['Drop 2',32,'drop2'],['Outro',16,'outro']]},
 trance:{n:'Trance',sec:[['Intro',32,'intro'],['Build',16,'build'],['Breakdown',32,'break'],['Build',16,'build'],['Climax',32,'drop2'],['Outro',32,'outro']]},
 song:{n:'Song',sec:[['Intro',8,'intro'],['Verse',16,'groove'],['Hook',8,'drop'],['Verse 2',16,'groove'],['Hook',8,'drop'],['Bridge',8,'break'],['Hook',8,'drop2'],['Outro',8,'outro']]},
 lofi:{n:'Lo-fi',sec:[['Intro',4,'intro'],['A',16,'groove'],['B',16,'drop'],['A',16,'groove'],['Outro',4,'outro']]}};
/* who plays in each kind of section */
const APX_PLAY={intro:new Set(['hats','perc','drums','kick','pad','chords','fx','keys']),groove:new Set(['kick','snare','hats','perc','drums','bass','sub','chords','keys','pad','pluck','synth','audio','other']),
 build:new Set(['snare','hats','perc','drums','chords','keys','pad','pluck','lead','synth','vocal']),drop:'all',drop2:'all',break:new Set(['chords','keys','pad','lead','vocal','pluck','fx','synth']),outro:new Set(['kick','hats','perc','drums','pad','chords'])};
function apxArStyle(q){const s=apxLow(q);if(/trance|psy/.test(s))return'trance';if(/dnb|drum.?(and|&|n).?bass|jungle/.test(s))return'dnb';if(/dubstep|bass music|riddim|trap edm|future bass/.test(s))return'bass';
  if(/house|techno|club|tech/.test(s))return'club';if(/edm|big room|festival/.test(s))return'edm';if(/lo.?fi|chill|jazz/.test(s))return'lofi';if(/song|pop|hip.?hop|rap|trap|verse|chorus|hook|rnb|r&b/.test(s))return'song';
  const b=S.bpm;return b>=165?'dnb':b>=136?'trance':b>=118?'club':b>=100?'edm':b>=80?'song':'lofi'}
function apxLoopSrc(){if(S.loopRange&&S.loopRange.b>S.loopRange.a)return{a:S.loopRange.a,b:S.loopRange.b};const cnt=amxBusy(),N=cnt.length;for(const L of[8,4,16,2,1]){if(L>N)continue;let best=0,bs=-1;for(let i=0;i+L<=N;i++){let s=0;for(let j=i;j<i+L;j++)s+=cnt[j];if(s>bs){bs=s;best=i}}if(bs>0)return{a:best*4,b:(best+L)*4}}return null}
function apxClipCopy(c,start,len){const k=JSON.parse(JSON.stringify(c));k.id=rid();k.start=start;if(len!=null)k.len=len;delete k.sel;return k}
function apxArrange(o){o=o||{};const src=apxLoopSrc();if(!src)return'There are no clips to arrange yet. Make a loop of 4 or 8 bars first (drums, bass, chords), then ask again.';
  const key=APX_AR[o.style]?o.style:apxArStyle(o.style||o.q||''),A=APX_AR[key],L=src.b-src.a,end=songEnd(),span=Math.ceil(end/4);
  const fresh=span<=32,start0=o.start_bar?AIB(+o.start_bar):fresh?0:Math.ceil(end/16)*16;
  const T=S.tracks.filter(t=>t.kind!=='group'&&t.kind!=='return'&&t.clips.some(c=>!c.mute&&c.start<src.b-1e-6&&c.start+c.len>src.a+1e-6)&&!(t.inst&&t.inst.preset==='sfx'));if(!T.length)return'The loop has no clips to arrange.';aiPush();
  const mat=new Map();for(const t of T){mat.set(t.id,t.clips.filter(c=>!c.mute&&c.start>=src.a-1e-6&&c.start<src.b-1e-6).map(c=>({c,rel:c.start-src.a,len:Math.min(c.len,src.b-c.start)})));}
  if(fresh&&!o.start_bar)for(const t of T)t.clips=[];
  const roles=new Map(T.map(t=>[t.id,apxRole(t)]));const isKit=t=>t.inst&&t.inst.preset==='drums';let b=start0;const secs=[],kickP=new Map(T.filter(isKit).map(t=>[t.id,apxPad(t,'k')]));
  S.sections=(S.sections||[]).filter(x=>x.start+x.len<=start0+1e-6||x.start>=start0+A.sec.reduce((a,s)=>a+s[1]*4,0)-1e-6);
  for(const[nm,bars,kind]of A.sec){const s0=b,len=bars*4,P=APX_PLAY[kind];secs.push({nm,s0,len,kind});
    for(const t of T){const r=roles.get(t.id);const plays=P==='all'||P.has(r)||(isKit(t)&&(P.has('drums')||P.has('hats')));if(!plays)continue;
      for(let x=0;x<len-1e-6;x+=L)for(const m of mat.get(t.id)){const st=s0+x+m.rel;if(st>=s0+len-1e-6)continue;const ln=Math.min(m.len,s0+len-st);const k=apxClipCopy(m.c,st,ln);
        if(isKit(t)&&k.notes){const kp=kickP.get(t.id),rel0=st-(k.off||0);
          if(kind==='intro'&&key==='song')k.notes=k.notes.filter(n=>n.p!==kp);
          if(kind==='build'||kind==='break')k.notes=k.notes.filter(n=>n.p!==kp||(kind==='build'&&rel0+n.s<s0+len-4-1e-6));
          if(kind==='build'){const sn=apxPad(t,'s');for(let bb=0;bb<len;bb+=1){const at=s0+bb;if(at<st-1e-6||at>=st+ln-1e-6)continue;const ph=(bb)/len,div=ph<.5?1:ph<.75?.5:.25;for(let y=0;y<1-1e-6;y+=div)k.notes.push({p:sn,s:+(at+y-st+(k.off||0)).toFixed(4),l:.15,v:+(.45+.5*((bb+y)/len)).toFixed(3)})}}}
        if(kind==='drop2'&&(r==='lead'||r==='pluck')&&k.notes&&x>=len/2-1e-6)k.notes=k.notes.concat(k.notes.filter(n=>n.p+12<=96).map(n=>({...n,p:n.p+12,v:+(n.v*.7).toFixed(3)})));
        if(kind==='build'&&k.notes){const cut=s0+len-1;k.notes=k.notes.filter(n=>st+n.s-(k.off||0)<cut-1e-6)}
        else if(kind==='build'&&st+ln>s0+len-1+1e-6)k.len=Math.max(.25,s0+len-1-st);
        t.clips.push(k)}}
    S.sections.push({id:rid(),name:nm,start:s0,len,color:PAL[secs.length%PAL.length]});b+=len}
  /* transitions */
  const sb=x=>AIBAR(x);for(let i=0;i<secs.length;i++){const s=secs[i],nx=secs[i+1];
    if(s.kind==='build'){const rl=Math.min(8,s.len/4);AIT.add_fx_hit({kind:'riser',start_bar:sb(s.s0+s.len)-rl,bars:rl})}
    if((s.kind==='drop'||s.kind==='drop2')&&i>0){AIT.add_fx_hit({kind:'impact',start_bar:sb(s.s0),bars:1});for(const t of T)if(isKit(t)){const c=t.clips.find(c=>Math.abs(c.start-s.s0)<1e-6&&c.notes);if(c)c.notes.push({p:apxPad(t,'cr'),s:c.off||0,l:1,v:.9})}}
    if(s.kind==='break'&&i>0)AIT.add_fx_hit({kind:'downer',start_bar:sb(s.s0),bars:Math.min(4,s.len/4)});
    if(s.kind==='intro'||s.kind==='build')for(const t of T){const r=roles.get(t.id);if(r==='pad'||r==='chords'||r==='keys')try{AIT.automate({track_id:t.id,param:'cut',start_bar:sb(s.s0),bars:s.len/4,from:.3,to:1})}catch(e){}}}
  aiDone();try{renderTracks()}catch(e){}const total=(b-start0)/4;
  apxDid(A.n+' arrangement, '+secs.length+' sections, '+total+' bars from bar '+sb(start0),'Sections come in 8, 16 or 32-bar phrases so DJs and listeners feel the changes; elements enter and leave by role (no kick or bass in breakdowns, kick out in the last bar of a build, a snare roll that speeds up, a riser into each drop, an impact and crash on its first beat, a filter opening in intros and builds).');
  return'Arranged your '+L/4+'-bar loop into a '+A.n+' structure ('+total+' bars'+(fresh?'':', after the end of the song')+'): '+secs.map(s=>s.nm+' '+s.len/4).join(', ')+'. Risers, impacts, a snare roll and filter sweeps are in; one undo takes it all back.'+apxTeachTail()}
/* ---------- skill 6: sound design recipes ---------- */
const APX_SAW=2/7,APX_SQ=3/7;
const APX_SD={
 warmpad:{n:'Warm pad',w:/warm pad|lush pad|soft pad|warm.*pad|pad.*warm/,pre:'wtab',name:'Warm pad',i:{pos:APX_SAW,uni:5,det:14,width:80,cut:1400,res:.8,a:.9,d:1,s:.85,r:2.5,gain:.4},fx:[['chorus',{rate:.3,depth:45,mix:35}],['hall',{decay:4.5,mix:35,lowcut:200}],['eq',{hp:150}]],why:'Five slightly detuned saws beat against each other (that is the warmth), the filter at 1.4 kHz rounds off the top, a slow 0.9 s attack swells in, chorus and a long hall widen it, and the low cut keeps it out of the bass.'},
 darkpad:{n:'Dark pad',w:/dark pad|evil pad|horror|dark.*atmos/,pre:'wtab',name:'Dark pad',i:{pos:APX_SQ,uni:4,det:10,width:70,cut:700,res:1.2,noise:4,a:1.2,d:1,s:.9,r:3,gain:.4},fx:[['hall',{decay:6,mix:40,lowcut:150}],['filter2',{freq:2500,res:10}]],why:'Square-ish waves with the filter low at 700 Hz and a touch of noise sound hollow and shadowy; a 6 s hall makes it huge.'},
 strings:{n:'Airy strings',w:/string|airy pad|orchestra/,pre:'strings',name:'Strings',i:{cutoff:4000,a:.4,r:1.4},fx:[['chorus',{mix:25}],['hall',{decay:3,mix:30}]],why:'A slower 0.4 s attack like a bow, the filter open to 4 kHz for air, chorus for ensemble width.'},
 reese:{n:'Reese bass',w:/reese/,pre:'wtab',name:'Reese bass',i:{pos:APX_SAW,uni:2,det:28,width:0,cut:650,res:2,a:.01,d:.3,s:1,r:.15,gain:.45},fx:[['drive',{drive:30,tone:6000}],['chorus',{rate:.15,depth:30,mix:20}],['imager',{x1:120,w1:0}]],why:'Two saws detuned 28 cents phase against each other: that slow swirl is the reese. The filter at 650 Hz keeps it dark, drive adds grit, and the lows stay mono so it hits in clubs.'},
 wobble:{n:'Wobble bass',w:/wobble|dubstep bass|wub/,pre:'wtab',name:'Wobble bass',i:{pos:APX_SAW,uni:2,det:22,width:0,cut:900,res:3,a:.01,d:.3,s:1,r:.15,gain:.45},fx:[['afilt',{freq:400,res:55,lamt:70,lrate:0,mix:100}],['drive',{drive:35}],['imager',{x1:120,w1:0}]],why:'A detuned saw bass through an Auto Filter whose LFO opens and closes it on the beat: that is the wobble.'},
 sub:{n:'Sub bass',w:/\bsub bass|\bsub\b|deep bass|clean bass/,pre:'sbass',name:'Sub bass',i:{gl:.04,drv:0},fx:[['sat',{d1:10,d2:0,d3:0,mix:100}]],why:'A pure sine has only the fundamental, so it fills the 30-60 Hz range cleanly; a little saturation adds harmonics so it is heard on small speakers too.'},
 b808:{n:'808',w:/\b808\b|trap bass/,pre:'sbass',name:'808',i:{pa:12,pt:.06,drv:25,gl:.08,rel:.5},fx:[['sat',{d1:20,d2:15,d3:5,mix:100}],['clip',{gain:3,ceil:-1,mix:100}]],why:'The pitch starts 12 semitones up and drops in 60 ms: that gives the 808 its punch; drive, saturation and a clipper make the long tail audible on phones.'},
 supersaw:{n:'Supersaw lead',w:/supersaw|super saw|trance lead|festival lead|big lead/,pre:'wtab',name:'Supersaw',i:{pos:APX_SAW,uni:5,det:22,width:100,cut:7000,res:1,a:.005,d:.3,s:.8,r:.3,gain:.4},fx:[['chorus',{mix:30}],['hall',{decay:2.2,mix:18}],['tdelay',{mix:15}]],why:'Five saws spread 22 cents and fully wide make the classic wall of saw; chorus, a 2 s hall and a dotted-8th delay give it size without mud.'},
 pluck:{n:'Pluck',w:/\bpluck/,pre:'pluck',name:'Pluck',i:{cutoff:3500,res:4,a:.002,d:.2,s:0,r:.25},fx:[['delay',{mix:20}],['reverb',{mix:20}]],why:'No sustain and a 0.2 s decay make a short pluck; resonance at the cutoff gives the snap; an 8th delay fills the gaps between notes.'},
 stab:{n:'House stab',w:/\bstab|chord stab|organ/,pre:'square',name:'Stab',i:{cutoff:2200,res:3,a:.003,d:.15,s:0,r:.1},fx:[['chord',{notes:[0,3,7,10],cp:'min7'}],['reverb',{mix:25}]],why:'One key plays a minor 7th chord (Chord device); a 0.15 s decay with no sustain makes it a stab.'},
 acid:{n:'Acid line',w:/\bacid|303/,pre:'acid',name:'Acid',i:{cut:450,res:21,env:78,acc:70},fx:[['drive',{drive:25}],['delay',{mix:15}]],why:'A resonant filter (21) with a strong envelope (78) and accents squelches on every note: the 303 sound.'},
 lofikeys:{n:'Lo-fi keys',w:/lo.?fi (keys|piano|rhodes|ep)|dusty keys/,pre:'keys',name:'Lo-fi keys',i:{},fx:[['crush',{bits:12,mix:30}],['chorus',{rate:.5,depth:35,mix:20}],['filter',{freq:4500,q:.7}]],why:'Bit reduction adds grit, a slow chorus wobbles like old tape, and the low-pass at 4.5 kHz takes the shine off.'},
 bell:{n:'Bell',w:/\bbell|chime|glass/,pre:'pluck',name:'Bell',i:{wave:'triangle',cutoff:8000,res:1,a:.001,d:1.2,s:0,r:1.2},fx:[['hall',{decay:3,mix:30}]],why:'A bright triangle with a long 1.2 s decay and no sustain rings like a bell; the hall gives it a room.'}};
function apxSdFind(q){const s=apxLow(q);for(const k of Object.keys(APX_SD))if(APX_SD[k].w.test(s))return k;return null}
function apxSdFx(t,list){const out=[];for(const[type,P]of list){if(!FXDEF[type])continue;const f=mkFx(type);f.apx=1;for(const[k,v]of Object.entries(P)){if(k==='hp'&&type==='eq'){const b=f.p.bands[0];b.on=true;b.f=v;continue}if(k in f.p||type==='chord')f.p[k]=v}
  if(type==='afilt'&&P.lrate===0)f.p.lrate=+(S.bpm/60).toFixed(3);let i=t.fx.length;if(type==='chord'){i=0}t.fx.splice(i,0,f);out.push(FXDEF[type].name)}return out}
function apxSound(o){o=o||{};const k=APX_SD[o.recipe]?o.recipe:apxSdFind(o.recipe||o.q||'');if(!k)return null;const R=APX_SD[k];aiPush();let t=null,made=false;
  if(o.track_id!=null){t=aiTrack(o.track_id);if(!t||t.kind!=='inst')throw new Error('Unknown instrument track '+o.track_id)}
  if(!t&&o.selected){const s=S.tracks.find(x=>x.id===selT);if(s&&s.kind==='inst')t=s}
  if(t&&o.fx_only){const fx=apxSdFx(t,R.fx);apxDid(R.n+' effects on '+t.name,R.why);aiDone();return'Added the '+R.n.toLowerCase()+' effects to '+t.name+': '+fx.join(', ')+'.'+apxTeachTail()}
  if(!t){if(!PRESETS[R.pre])throw new Error('That instrument is not available.');t=mkTrack('inst',R.pre,R.name);S.tracks.push(t);made=true}else{const keep={id:t.id,name:t.name,color:t.color};t.inst=JSON.parse(JSON.stringify({preset:R.pre,...PRESETS[R.pre]}));Object.assign(t,keep)}
  for(const[p,v]of Object.entries(R.i))if(t.inst&&(p in t.inst||R.pre==='wtab'))t.inst[p]=v;const fx=apxSdFx(t,R.fx);try{selT=t.id}catch(e){}
  apxDid((made?'New track ':'')+R.n+(made?'':' on '+t.name),R.why);aiDone();try{renderTracks()}catch(e){}
  return'Made a '+R.n.toLowerCase()+' on '+(made?'a new track “'+t.name+'”':t.name)+' ('+(PRESETS[R.pre]?PRESETS[R.pre].name:R.pre)+(fx.length?' with '+fx.join(', '):'')+'). Play a few notes; every knob stays yours to tweak.'+apxTeachTail()}
/* ---------- the built-in rules ---------- */
function apxRule(q){if(!APX.on)return null;const s=apxLow(q).trim();if(!s)return null;
  if(/^(teach me|teaching( mode)?( on)?|explain as you go|turn on teaching)$/.test(s)||/\bteach(ing)? mode on\b|\bturn (on )?teach/.test(s)){aisTeach(true);return'Teaching mode is on: after every change I say why, with the numbers. Say “teaching off” to stop.'}
  if(/^(teaching: on|teaching off|stop teaching|teaching mode off|turn off teaching|no explanations?)$/.test(s)){aisTeach(false);return'Teaching mode is off.'}
  if(/\b(explain|why did you|what did you (do|change)|tell me why)\b/.test(s)&&APX.lastWhy.length)return APX.lastWhy.map(w=>'• '+w.what+(w.why?': '+w.why:'')).join('\n');
  const mixy=/\bmix\b|\blevels?\b|\bheadroom|\bclip(ping)?\b|\bgain/.test(s);
  if(/\b(check|analy[sz]e|listen to|look at|review|how is|how's|whats wrong|what's wrong|problems?)\b/.test(s)&&(mixy||/\bsong|track|master/.test(s))&&!/\bdrum|chord|melod/.test(s))return amxAnalyze({force:true}).then(R=>amxReport(R));
  if(/\bgain.?stag|\bfix (the )?(levels|gain|headroom|clipping)|\bmore headroom|\bstop (it )?clipping|\bnormali[sz]e (the )?(tracks|levels)/.test(s))return apxGainStage({});
  if(/\b(balance|rough mix|static mix|level) (my |the )?(mix|tracks|levels)|\bbalance (it|everything)\b|\bset (the )?levels\b/.test(s))return apxBalance();
  if(/\b(carve|eq space|unmask|masking|make room|clean up the mix|separat|clarity|muddy|mud\b|fight|clash)/.test(s)&&!/\bdrum|chord|arrang/.test(s))return apxCarve({q:s});
  if(/\bmaster(ing)?\b/.test(s)&&!/\bmaster (volume|fader)\b/.test(s))return apxMaster({q:s,streaming:/stream|spotify|youtube|apple/.test(s)});
  if(/\b(arrange|arrangement|structure|full song|whole song|into a song|song structure|make (it|this) a (song|track))\b/.test(s)&&!/\bchord/.test(s))return apxArrange({q:s,style:apxArStyle(s)});
  if(!/\bchords?\b|progression|melod|bass ?line/.test(s)&&(/\bdrums?\b|\bbeat\b|\bgroove\b|drum pattern|\brhythm\b/.test(s)&&/\b(write|make|program|give|add|create|build|new|another|some|a)\b/.test(s))&&!/\bdrum ?bus|drum (eq|mix)/.test(s)){
    const bars=(s.match(/(\d+)\s*bars?/)||[])[1],sw=(s.match(/(\d{2})\s*%?\s*swing|swing\s*(\d{2})/)||[]);return apxWriteDrums({q:s,bars:bars?+bars:null,swing:sw[1]||sw[2]?+(sw[1]||sw[2]):null,fills:!/\bno fills?\b/.test(s),humanize:!/\b(straight|robotic|quantized|no humani[sz]e)\b/.test(s)})}
  if(APX.lastDr&&/^(another|again|try again|different|variation|new|one more)\b/.test(s)&&(/drum|beat|groove/.test(s)||AIS.lastId==='drums')){const L=APX.lastDr;return'Another one. '+apxWriteDrums({...L.o,seed:(L.o.seed||1)+1,reuse:L.cid,track_id:L.tid})}
  const mus=/\bchords?\b|progression|melod|bass ?line|\barp(eggio)?s?\b|chord sets?/.test(s);if(mus)return null;
  const k=apxSdFind(s);if(k&&(/\b(make|give|create|build|design|want|need|add|a |an |turn)\b/.test(s)||s.split(/\s+/).length<=3)){const sel=/\b(this|selected|this one|my)\b/.test(s);return apxSound({recipe:k,selected:sel,fx_only:sel&&/\beffects?|\bmake (this|it) (sound )?(warm|dark|lo.?fi)/.test(s)})}
  if(/\b(recipes?|sound design)\b/.test(s))return'Sound recipes: '+Object.values(APX_SD).map(r=>r.n).join(', ')+'. Say for example “make a warm pad” or “give me a reese bass”.'+(AIS.teach?' Each one says how it is built.':'');
  return null}
function aisTeach(on){AIS.teach=!!on;try{UI.aisTeach=!!on;saveUI()}catch(e){}try{const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq');if(q)q.dataset.ais='';aisChips()}catch(e){}}
/* ---------- the registry glue: rules first, tools awaited, system prompt, chips ---------- */
{const _l=aiLocal;aiLocal=function(q){AIS.lastId0=AIS.lastId;for(const sk of AIS.list){if(typeof sk.run!=='function')continue;let r=null;try{r=sk.run(q)}catch(e){r='I could not do that: '+(e&&e.message||e)}
    if(r!=null){if(r&&typeof r.then==='function'){const p=r.catch(e=>'I could not do that: '+(e&&e.message||e));p.toString=()=>'Working on it…';return p}return r}}
  const a0=typeof ACM==='object'?ACM.last:null,x=_l.apply(this,arguments);if(typeof ACM==='object'&&ACM.last!==a0)AIS.lastId='acm';return APX.on&&typeof x==='string'&&/^I can do risers/.test(x)?x+' And mixing help: “check my mix”, “fix gain staging”, “carve EQ space”, “master it for techno”, “write trap drums”, “arrange my loop”, “make a warm pad”, “teach me”.':x}}
{const _s=AISYS;AISYS=function(){let t=_s.apply(this,arguments);for(const sk of AIS.list)if(typeof sk.sys==='function')try{t+=' '+sk.sys()}catch(e){}if(AIS.teach)t+=' Teaching mode is ON: after your edits, explain in two or three plain sentences why each change helps, with the numbers (dB, Hz, ms, bars).';return t}}
function aisCtx(){try{return typeof acmPrClip==='function'&&acmPrClip()?'pr':'d'}catch(e){return'd'}}
function aisChips(){const w=document.getElementById('aip'),q=w&&w.querySelector('.aiq');if(!q)return;const ctx=aisCtx(),k=ctx+(AIS.teach?'1':'0')+AIS.list.length;if(q.dataset.ais===k)return;
  if(!q.dataset.ais0)q.dataset.ais0=q.dataset.acm0||q.innerHTML;q.dataset.ais=k;const b=(x,c)=>'<button data-aiq="'+esc(x)+'"'+(c?' class="'+c+'"':'')+'>'+esc(x)+'</button>';let L=[];
  for(const sk of AIS.list)if(typeof sk.chips==='function')try{L=L.concat(sk.chips(ctx)||[])}catch(e){}
  q.innerHTML=(ctx==='pr'?'':q.dataset.ais0)+L.map(x=>b(x)).join('')+b(AIS.teach?'Teaching: on':'Teach me','aisT'+(AIS.teach?' on':''))}
{const _r=aiRender;aiRender=function(){const r=_r.apply(this,arguments);try{aisChips()}catch(e){}return r}}
{const _o=aiOpen;aiOpen=function(){const r=_o.apply(this,arguments);try{aisChips()}catch(e){}return r}}
/* ---------- register the skills ---------- */
if(typeof ACM_HOOKS==='object'&&ACM_HOOKS.rule)AIS.add({id:'acm',title:'Chords and melodies',chips:ctx=>ctx==='pr'?ACM_QP:ACM_QD,match:s=>/chords?|progression|melod|hook|bass ?line|arp|chord sets?|generate/i.test(s)});
if(APX.on){
 AIS.add({id:'apx',title:'Mixing and production',chips:ctx=>ctx==='pr'?[]:['Check my mix','Carve EQ space','Master it','Write drums','Arrange my loop','Sound recipes'],
  match:s=>apxRule!==null&&/mix|master|gain|eq|drum|beat|arrange|pad|bass|lead|pluck|teach/i.test(s),run:apxRule,
  sys:()=>'Mixing and production help: analyze_mix listens to the song (levels, peaks, loudness, bands, masking pairs) before mixing decisions; fix_gain_staging, balance_mix, carve_eq and master_song act on that analysis; write_drums programs a genre groove (list_drum_genres); arrange_song turns the loop into a full structure with transitions; sound_recipe builds a sound (list_sound_recipes). Prefer these over hand-made EQ, notes or effects for these jobs. After a change, say what changed in dB, Hz or bars.',
  tools:[
   {name:'analyze_mix',description:'Listen to the song (offline render of each track and the mix, at most 16 bars: the loop range, else the busiest bars) and return levels (peak dBFS, LUFS, crest), nine band levels per track, the strongest low frequency, masking pairs and findings (clipping, headroom, hot or lost tracks, rumble, squashed drums). Takes a few seconds.',inputSchema:{type:'object',properties:{bars:{type:'number'}}},run:async inp=>JSON.stringify(amxJson(await amxAnalyze({force:true,bars:inp&&inp.bars})))},
   {name:'fix_gain_staging',description:'Gain staging: one Gain (trim) offset on every track so the mix peaks at target_peak_db (default -6 dBFS) before the master chain; faders keep the balance; tracks still above -3 dBFS get their own cut.',inputSchema:{type:'object',properties:{target_peak_db:{type:'number'}}},run:inp=>apxGainStage(inp||{})},
   {name:'balance_mix',description:'Rough static balance: faders set by role relative to the kick (kick 0, snare -2, bass -3, lead -4, chords -7, pad -10, hats -11, perc -12, fx -14 LU), then gain staging. Changes the user\'s balance: only when asked.',inputSchema:{type:'object',properties:{}},run:()=>apxBalance()},
   {name:'carve_eq',description:'EQ carving from the analysis: low cuts by role, rumble cuts on kick and bass, a dip on the lower-priority track of each masking pair (kick vs bass by genre: in trap/hip-hop/dubstep the 808 owns the sub), a small boost on a lead or vocal, low and high cuts on reverb/delay returns. Uses one assistant Pro EQ per track.',inputSchema:{type:'object',properties:{genre:{type:'string'},low_cuts:{type:'boolean'},boost:{type:'boolean'}}},run:inp=>apxCarve(inp||{})},
   {name:'master_song',description:'Put a mastering chain on the master (Pro EQ with tonal balance, glue Compressor 2:1, Saturate for loud genres, Stereo Imager with mono lows, true-peak Limiter, Meter) and set the limiter by measurement to the genre loudness (pop -9, hip-hop -8, house/techno/EDM -8 at -0.3 dBTP, DnB -7, psytrance -7, rock -9, lo-fi -12, jazz -16, cinematic -18; streaming -14). genre or target_lufs/true_peak; streaming true = -14 LUFS.',inputSchema:{type:'object',properties:{genre:{type:'string'},target_lufs:{type:'number'},true_peak:{type:'number'},streaming:{type:'boolean'}}},run:inp=>apxMaster(inp||{})},
   {name:'list_drum_genres',description:'List the drum genres write_drums knows, with BPM range and swing.',inputSchema:{type:'object',properties:{}},run:()=>JSON.stringify(Object.entries(APX_DR).map(([k,g])=>({id:k,name:g.n,bpm:g.bpm,swing:g.sw})))},
   {name:'write_drums',description:'Program a drum groove on a drum kit track (the selected kit, else the first, else a new one): genre id or words (house, deephouse, techno, trance, hardstyle, trap, drill, boombap, lofi, dnb, jungle, dubstep, garage, reggaeton, afrobeats, amapiano, pop, funk, jersey), bars (default loop length or 8), start_bar, swing 50-75 (default per genre), fills (default true: fills at 4/8-bar phrase ends with a crash after), humanize (default true), seed for another take.',inputSchema:{type:'object',properties:{genre:{type:'string'},bars:{type:'number'},start_bar:{type:'number'},track_id:{type:'string'},swing:{type:'number'},fills:{type:'boolean'},humanize:{type:'boolean'},seed:{type:'number'}}},run:inp=>apxWriteDrums(inp||{})},
   {name:'arrange_song',description:'Turn the loop (loop range, else the busiest 8 bars) into a full arrangement with sections, roles entering and leaving, a build snare roll, risers, impacts, crashes, downers and filter sweeps. style: club, edm, bass, dnb, trance, song, lofi (default from tempo). A short song is rebuilt from bar 1; a long one gets the arrangement after its end.',inputSchema:{type:'object',properties:{style:{type:'string'},start_bar:{type:'number'}}},run:inp=>apxArrange(inp||{})},
   {name:'list_sound_recipes',description:'List the sound design recipes.',inputSchema:{type:'object',properties:{}},run:()=>JSON.stringify(Object.entries(APX_SD).map(([k,r])=>({id:k,name:r.n,instrument:r.pre})))},
   {name:'sound_recipe',description:'Build a sound from a recipe (warmpad, darkpad, strings, reese, wobble, sub, b808, supersaw, pluck, stab, acid, lofikeys, bell, or words like "warm pad"): a new track by default; track_id rebuilds that track; fx_only with track_id only adds the recipe\'s effects.',inputSchema:{type:'object',properties:{recipe:{type:'string'},track_id:{type:'string'},fx_only:{type:'boolean'}},required:['recipe']},run:inp=>{const r=apxSound(inp||{});if(r==null)throw new Error('Unknown recipe. Call list_sound_recipes.');return r}},
   {name:'set_teaching',description:'Turn teaching mode on or off (on: explain every change with its reason).',inputSchema:{type:'object',properties:{on:{type:'boolean'}},required:['on']},run:inp=>{aisTeach(!!(inp&&inp.on));return'Teaching mode '+(AIS.teach?'on':'off')}}]})}
/* the AI tool paths await a tool that returns a Promise (patched by apx_edit.py in aiSend and asRun) */
Object.assign(AMX_HOOKS,{analyze:amxAnalyze,report:amxReport,json:amxJson,measure:amxMeasure,window:amxWindow,lufs:amxLufs,last:()=>AMX.res});
Object.assign(APX_HOOKS,{rule:apxRule,gain:apxGainStage,balance:apxBalance,carve:apxCarve,master:apxMaster,drums:apxWriteDrums,arrange:apxArrange,sound:apxSound,role:apxRole,teach:aisTeach,DR:APX_DR,SD:APX_SD,AR:APX_AR,info:()=>({on:APX.on,skills:AIS.list.map(x=>x.id),teach:AIS.teach})});
/* ===== end task APX ===== */
