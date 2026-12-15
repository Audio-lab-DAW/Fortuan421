/* ===== task BMK (Ilja, 13 Dec 2026, 23:23-23:27 Brussels): the Fortuan Benchmark project and the automatic performance run.
   Every report so far came from a different free run, so two could not be compared. This adds, in Settings > General > Developer:
   - the Fortuan Benchmark project, made by code from built-in sounds only (same on every computer): a 145 BPM song in Ilja's style
     (kick, rolling bass, hats, lead, pad, arp, Fractal, a warped audio loop...), in three sizes (Light 8 tracks, Normal 24, Heavy 64;
     Heavy adds stress tracks: dense chords, fast notes, fast automation, full-scale audio). BMK.VER names the benchmark's content.
   - the automatic run: the app plays it and does the same moves itself, step by step with fixed lengths, once per look (Full,
     Optimised, Lighter, Lightest, glass Light, glass Solid, Live mode Balanced, Live mode Maximum); synthetic input through the page's
     own handlers (no OS mouse), the Push through the app's own MIDI-in path.
   - a report per pass (the normal performance report, saved as "Fortuan bench ...") with a fixed header and a per-step table, compared
     with the previous run of the same size and look on this computer (kept in localStorage).
   Zero cost when not running: four wrappers that check one flag. Off switch: UI.bmkX=false hides the Developer page's run box. ===== */
/* task BGR (14 Dec): the song stays B1 (same content, old runs stay comparable); the TEST is T2: repaired window steps (Fortuan stays visible
   behind a smaller window, a real minimise), a Push in every run (the real one, or a simulated one), a trace of the whole pass with a mark at every
   step, an optional Mixer pass (Mixer open from the start, traced). Rows 'behind' and 'minimised' of T1 runs measured something else. */
const BMK={VER:'B1',TEST:'T2',run:null,ab:false,last:null,el:null,
 SIZES:[['light','Light','8 tracks'],['normal','Normal','24 tracks, like a real song'],['heavy','Heavy','64 tracks, with stress tracks']],
 PASSES:[['full','Full','glass and every light effect'],['opt','Optimised','Performance stop 2'],['lighter','Lighter','Performance stop 1'],['lightest','Lightest','Performance stop 0'],
  ['glLight','Glass Light','Full, glass level Light'],['glSolid','Glass Solid','Full, glass level Solid'],['liveBal','Live mode Balanced','Live mode at 50'],['liveMax','Live mode Maximum','Live mode at 100']],
 /* the steps of one pass: key, name, seconds. The run waits each step out exactly, so every pass lasts the same. */
 STEPS:[['play','Play, hands off',20],['mixer','Mixer open',15],['scroll','Scroll and zoom',10],['nodes','Node editing (envelope dots, Automation editor sliders)',15],
  ['devices','Devices panel and track select ×5',10],['warp','Warp view and Find hits',8],['track','Add a track and delete it',6],['push','Push: pads, modes, Mixer mode',10],
  ['behind','Window behind another window',15],['min','Window minimised',10],['idle','Back in front, Stop, idle',10]],
 KEY:'fortuanBmkRuns'};
/* task BGR: the standard run behind the one Start button (every size, every look, the Mixer pass, a trace per size; never from saved choices) */
BMK.STD=()=>({size:'all',passes:BMK.PASSES.map(p=>p[0]),push:true,mix:true,trace:'every',keep:false,std:true});
const bmkSleep=ms=>new Promise(r=>setTimeout(r,ms));
const bmkSec=st=>(st||BMK.STEPS).reduce((a,s)=>a+s[2],0);
/* task BGR: the Mixer pass: the Mixer open from the first second, playing, traced; one step so the whole of it is in the trace */
BMK.MIXSTEPS=[['mixall','Mixer open from the start, playing',40]];
/* ---------- the project ---------- */
function bmkRng(seed){let a=seed>>>0;return()=>{a=a+0x6D2B79F5>>>0;let t=a;t=Math.imul(t^t>>>15,t|1);t^=t+Math.imul(t^t>>>7,t|61);return((t^t>>>14)>>>0)/4294967296}}
/* the audio loop: 16 bars at 145 BPM, made here from a fixed seed (no sample files), so it is the same everywhere */
function bmkLoopBuf(){const id='bmkLoop'+BMK.VER;const have=BUFS.get(id);if(have&&have.buf)return{id,buf:have.buf};
 const sr=44100,bpm=145,beats=64,spb=60/bpm,len=Math.round(beats*spb*sr),L=new Float32Array(len),R=new Float32Array(len),rnd=bmkRng(421);
 const put=(t0,dur,f)=>{const a=Math.round(t0*sr),n=Math.min(len-a,Math.round(dur*sr));for(let i=0;i<n;i++){const v=f(i/sr);L[a+i]+=v[0];R[a+i]+=v[1]}};
 for(let b=0;b<beats;b++){const t=b*spb+(rnd()-.5)*.006;
  put(t,.32,x=>{const ph=2*Math.PI*(48*x+180*(1-Math.exp(-x*38))/38),v=Math.sin(ph)*Math.exp(-x*9)*.9;return[v,v]});
  put(t+spb/2,.07,x=>{const e=Math.exp(-x*70)*.32;return[(rnd()*2-1)*e,(rnd()*2-1)*e]});
  if(b%2===1)put(t,.2,x=>{const e=(Math.exp(-x*28)+(x>.012?Math.exp(-(x-.012)*30):0)*.6)*.38;const n=rnd()*2-1;return[n*e,n*e*.9]});
  for(const q of[.25,.75])put(t+q*spb,.04,x=>{const e=Math.exp(-x*110)*.14;return[(rnd()*2-1)*e*.7,(rnd()*2-1)*e]});
  if(b%4===2||b%8===7)put(t+spb*.5,.18,x=>{const f=174.6*(b%16>=12?1.06:1),e=Math.exp(-x*16)*.22;let s=0;for(let h=1;h<9;h++)s+=Math.sin(2*Math.PI*f*h*x)/h;return[s*e,s*e*.8]})}
 let pk=0;for(let i=0;i<len;i++)pk=Math.max(pk,Math.abs(L[i]),Math.abs(R[i]));const g=.98/(pk||1);for(let i=0;i<len;i++){L[i]*=g;R[i]*=g}
 const buf=new AudioBuffer({length:len,sampleRate:sr,numberOfChannels:2});buf.copyToChannel(L,0);buf.copyToChannel(R,1);
 BUFS.set(id,{buf,peaks:peaks(buf)});try{bufStore(id,buf)}catch(e){}return{id,buf}}
/* builds the song for one size as a new S (S is left as it was) */
function bmkMake(size){const keep=S,big=size!=='light',heavy=size==='heavy';const NS={bpm:145,loop:true,click:false,master:0,tracks:[],sections:[],mfx:[],pauto:{},bmk:{v:BMK.VER,size}};S=NS;
 try{const B=b=>(b-1)*4,P=(k,f)=>{try{return f()}catch(e){return{}}};
  NS.sections=[['Intro',1,8,'#4cc9f0'],['Build',9,8,'#f5c84c'],['Drop A',17,16,'#ff6b6b'],['Break',33,8,'#b583ff'],['Drop B',41,16,'#ff9a3c'],['Outro',57,8,'#3ecf8e']].map(([name,b,len,color])=>({id:rid(),name,start:B(b),len:len*4,color}));
  NS.loopRange={a:0,b:256};
  const pre=k=>PRESETS[k]?k:'saw';
  const T=(kind,p,name,col,tweak,vol,grp)=>{const t=kind==='audio'?mkTrack('audio',null,name,col):mkTrack('inst',pre(p),name,col);if(tweak&&t.inst)Object.assign(t.inst,JSON.parse(JSON.stringify(tweak)));if(vol!=null)t.vol=vol;if(grp)t.grp=grp.id;NS.tracks.push(t);return t};
  const G=(name,col)=>{const t={id:rid(),kind:'group',name,color:col,vol:1,rel:1,pan:0,mute:false,solo:false,fx:[],clips:[],fold:false};NS.tracks.push(t);return t};
  const clip=(t,b0,bars,name,notes,extra)=>{const c=mkClip({start:B(b0),len:bars*4,name,notes,...(extra||{})});t.clips.push(c);return c};
  const fill=(bars,fn)=>{const n=[];for(let b=0;b<bars*4;b++)fn(b,n);return n};
  const fx=(t,ty,set)=>{if(!FXDEF[ty])return null;const f=mkFx(ty);try{if(typeof set==='function')set(f.p,f);else if(set)Object.assign(f.p,set)}catch(e){}t.fx.push(f);return f};
  const auto=(id,pts)=>{NS.pauto[id]=pts};
  const CH=[[53,56,60],[49,53,56],[51,55,58],[48,52,55]];/* Fm Db Eb C */
  const gD=big?G('Drums','#ff6b6b'):null;
  /* kick: psy kick in F */
  const kick=T('inst','kick','Kick','#ff6b6b',P('k',()=>({...kickParams('psyzap'),tune:29})),.9,gD);
  const kn=(bars,cut)=>fill(bars,(b,n)=>{if(cut&&b>=bars*4-cut)return;n.push({p:36,s:b,l:.25,v:.97})});
  clip(kick,1,8,'Kick intro',kn(8));clip(kick,9,8,'Kick build',kn(8,2));clip(kick,17,16,'Kick',kn(16));clip(kick,41,16,'Kick',kn(16,2));clip(kick,57,8,'Kick outro',kn(8));
  fx(kick,'eq',p=>{if(p.bands){p.bands[0].on=true;p.bands[0].f=30;p.bands[2]={t:'peaking',f:92,g:5,q:1.1,on:true}}});
  /* hats, clap, rolls */
  const hats=T('inst','drums','Hats & clap','#f5c84c',{gain:.95},.85,gD);try{ensurePads(hats.inst)}catch(e){}
  const hn=(bars,o)=>fill(bars,(b,n)=>{n.push({p:46,s:b+.5,l:.2,v:.6});if(o.c16)n.push({p:42,s:b+.25,l:.1,v:.3},{p:42,s:b+.75,l:.1,v:.36});if(o.clap&&b%2===1)n.push({p:39,s:b,l:.2,v:.82})});
  const roll=bars=>{const n=[],tot=bars*4;for(let s=0;s<tot;){const st=s<tot*.5?.5:s<tot*.8?.25:.125;n.push({p:38,s,l:.1,v:.35+.6*s/tot});s+=st}return n};
  clip(hats,5,4,'Hats',hn(4,{}));clip(hats,9,6,'Hats',hn(6,{c16:1}));clip(hats,15,2,'Snare roll',roll(2));clip(hats,17,16,'Hats + clap',hn(16,{c16:1,clap:1}));clip(hats,39,2,'Snare roll',roll(2));clip(hats,41,16,'Hats + clap',hn(16,{c16:1,clap:1}));clip(hats,57,8,'Hats',hn(8,{c16:1}));
  fx(hats,'ott',FXPRE.ott&&FXPRE.ott.air?FXPRE.ott.air[1]:null);
  /* tribal percussion */
  let perc=null;if(big){perc=T('inst','perc','Tribal perc','#3ecf8e',P('pc',()=>percParams('tom')),.6,gD);
   const tp=bars=>{const n=[];for(let bar=0;bar<bars;bar++)[3,6,7,10,11,12].forEach((s,i)=>n.push({p:[41,48,44,41,48,53][i],s:bar*4+s/4,l:.2,v:[.8,.65,.75,.8,.6,.9][i]}));return n};
   clip(perc,25,8,'Tribal groove',tp(8));clip(perc,49,8,'Tribal groove',tp(8));fx(perc,'reverb',{mix:20})}
  /* the audio loop, warped (Beats), markers on every beat */
  const L=bmkLoopBuf(),loop=T('audio',null,'Audio loop','#ff7ac8',null,big?.55:.6,gD),dur=L.buf.duration;
  const wp=()=>{const r=bmkRng(7),pts=[];for(let b=0;b<=64;b+=1)pts.push({s:b===0?0:b===64?dur:Math.max(0,b*60/145+(r()-.5)*.004),b});return{on:true,mode:'beats',pts}};
  const ac=clip(loop,17,16,'Drum loop (warped)',null,{buf:L.id,dur,gain:0,fi:0,fo:0,warp:wp()});delete ac.notes;
  const ac2=clip(loop,41,16,'Drum loop (warped)',null,{buf:L.id,dur,gain:0,fi:0,fo:0,warp:wp()});delete ac2.notes;
  fx(loop,'filter',{freq:9000,q:.8});
  /* rolling bass with a filter envelope (clip envelope lane shown: node editing target) */
  const bass=T('inst','psyb','Rolling bass','#4c8dff',null,.84);
  const bn=(bars,turn)=>fill(bars,(b,n)=>{const last=turn&&b%16>=14;[.25,.5,.75].forEach((o,i)=>n.push({p:29+(last&&i===2?12:0),s:b+o,l:.2,v:[.92,.74,.84][i]}))});
  clip(bass,9,8,'Bass (filtered)',bn(8),{envShow:'cut',env:{cut:[{b:0,v:.3},{b:8,v:.42},{b:16,v:.38},{b:24,v:.6},{b:32,v:.78}]}});
  clip(bass,17,16,'Bass',bn(16,true));clip(bass,41,16,'Bass',bn(16,true),{envShow:'cut',env:{cut:[{b:0,v:.8},{b:32,v:.55},{b:64,v:.9}]}});clip(bass,57,4,'Bass outro',bn(4));
  bass.lanes=['cut'];fx(bass,'drive',{drive:30});fx(bass,'eq',p=>{if(p.bands){p.bands[0].on=true;p.bands[0].f=38}});fx(bass,'side',FXPRE.side&&FXPRE.side.pump?{...FXPRE.side.pump[1]}:null);
  let sub=null,reese=null,acid=null,acen=null;
  if(big){sub=T('inst','sub','Sub','#4c6dff',null,.5);clip(sub,17,16,'Sub',fill(16,(b,n)=>{if(b%4===0)n.push({p:29,s:b,l:3.5,v:.8})}));clip(sub,41,16,'Sub',fill(16,(b,n)=>{if(b%4===0)n.push({p:29,s:b,l:3.5,v:.8})}));
   reese=T('inst','reese','Reese','#6a7dff',null,.32);clip(reese,49,8,'Reese swell',[{p:41,s:0,l:16,v:.7},{p:44,s:16,l:16,v:.7}],{envShow:'cut',env:{cut:[{b:0,v:.2},{b:32,v:.9}]}});fx(reese,'side',FXPRE.side&&FXPRE.side.pump?{...FXPRE.side.pump[1]}:null);
   acid=T('inst','acid','Acid 303','#ff9a3c',P('ac',()=>({...acidParams('psy'),dist:60,cut:520})),.55);
   const AS=[[0,.9],[0,.6],[12,.95],[0,.6],[-1,.7],[0,.6],[7,.95],[0,.6],[3,.7],[0,.6],[12,.95],[11,.65],[0,.7],[8,.95],[7,.7],[0,.6]];
   const an=bars=>fill(bars,(b,n)=>{for(let k=0;k<4;k++){const[iv,v]=AS[(b%4)*4+k];n.push({p:41+iv,s:b+k*.25,l:v>.9?.27:.2,v})}});
   clip(acid,25,8,'Acid A',an(8),{envShow:'cut',env:{cut:[{b:0,v:.25},{b:24,v:.7},{b:32,v:.55}]}});clip(acid,41,16,'Acid B',an(16),{envShow:'cut',env:{cut:[{b:0,v:.6},{b:32,v:.95},{b:64,v:.5}]}});
   fx(acid,'phaser');fx(acid,'tdelay',p=>{if(FXPRE.tdelay&&FXPRE.tdelay.tape)Object.assign(p,FXPRE.tdelay.tape[1]);p.mix=20});fx(acid,'reverb',{mix:16});
   acen=T('inst','acen','Proxima Centauri','#9be38a',null,.55);clip(acen,33,8,'Zaps',fill(8,(b,n)=>{if(b%2===1)n.push({p:41+(b%8===7?12:0),s:b+.5,l:.4,v:.85})}));clip(acen,53,4,'Zaps',fill(4,(b,n)=>{if(b%2===1)n.push({p:41,s:b+.5,l:.4,v:.85})}))}
  /* music group: pad, arp, keys, strings, choir */
  const gM=big?G('Music','#b583ff'):null;
  const pad=T('inst','plant','Pad','#b583ff',P('pl',()=>plantParams('lush')),.46,gM);
  const pn=bars=>{const n=[];for(let b=0;b<bars;b+=2)CH[(b/2)%4].forEach(p=>n.push({p,s:b*4,l:8,v:.62}));return n};
  clip(pad,1,16,'Pad',pn(16),{envShow:'vol',env:{vol:[{b:0,v:.2},{b:32,v:.6},{b:64,v:.85}]}});clip(pad,33,8,'Pad break',pn(8));clip(pad,41,24,'Pad',pn(24));
  const pf=fx(pad,'filter',{freq:2400,q:1.2});fx(pad,'side',FXPRE.side&&FXPRE.side.light?{...FXPRE.side.light[1]}:null);fx(pad,'blur',FXPRE.blur&&FXPRE.blur.smear?FXPRE.blur.smear[1]:null);fx(pad,'reverb',{decay:4.5,mix:30});
  if(pf){const id='f:'+pad.id+':'+pf.id+':freq',sh=['sc','sn','st','h','pu'],pts=[];for(let b=0;b<=256;b+=8)pts.push({b,v:.35+.3*Math.sin(b/18)+.15*Math.sin(b/5),...(b%32===0?{s:sh[(b/32)%5]}:{})});auto(id,pts);pad.lanes=['p:'+id]}
  const arp=T('inst','plant','Arp','#4cc9f0',P('pk',()=>({...plantParams('pluck'),gain:.4})),.45,gM);
  const ap=bars=>fill(bars,(b,n)=>{const c=CH[Math.floor(b/8)%4],up=[c[0]+12,c[1]+12,c[2]+12,c[1]+24];for(let k=0;k<4;k++)n.push({p:up[(b*4+k)%4],s:b+k*.25,l:.22,v:k?.6:.78})});
  clip(arp,9,24,'Arp',ap(24));clip(arp,41,16,'Arp',ap(16));fx(arp,'delay',{mix:24,feedback:40});fx(arp,'reverb',{mix:22});
  let keys=null,strings=null,choir=null;
  if(big){keys=T('inst','keys','Keys','#3ecf8e',null,.5,gM);clip(keys,33,8,'Keys',fill(8,(b,n)=>{if(b%4===0||b%4===2.5)CH[Math.floor(b/8)%4].forEach(p=>n.push({p:p+12,s:b,l:.8,v:.6}))}));fx(keys,'comp');
   strings=T('inst','strings','Strings','#7fd0ff',null,.4,gM);clip(strings,33,8,'Strings',pn(8));clip(strings,49,8,'Strings',pn(8));fx(strings,'eq');
   choir=T('inst','sampler','Choir','#7a8bff',P('sm',()=>({...sampParams('cloud'),gain:.45})),.45,gM);clip(choir,1,8,'Choir',[{p:60,s:0,l:16,v:.7},{p:56,s:16,l:16,v:.7}]);clip(choir,33,8,'Choir',[{p:60,s:0,l:16,v:.7},{p:55,s:16,l:16,v:.7}])}
  /* lead melody in F harmonic minor, Fractal, Orbit, more leads, FX */
  const lead=T('inst','plant','Lead','#ff4d6d',P('ld',()=>({...plantParams('supersaw'),cut:9000,gain:.42})),.6);
  const MEL=[[0,1.5,65],[1.5,.5,68],[2,1,72],[3,1,73],[4,1.5,72],[5.5,.5,68],[6,2,67],[8,1.5,65],[9.5,.5,64],[10,1,65],[11,1,68],[12,2,70],[14,1,68],[15,1,67],[16,1.5,65],[17.5,.5,68],[18,1,72],[19,1,77],[20,1.5,76],[21.5,.5,73],[22,2,72],[24,1,73],[25,1,72],[26,1,68],[27,1,67],[28,3,65],[31,1,64]];
  const mel=bars=>{const n=[];for(let r=0;r<bars/8;r++)for(const[s,l,p] of MEL)if(r*32+s<bars*4)n.push({p,s:r*32+s,l:l*.95,v:.8});return n};
  clip(lead,17,16,'Theme',mel(16),{envShow:'vol',env:{vol:[{b:0,v:.6},{b:32,v:.9},{b:64,v:.75}]}});clip(lead,41,16,'Theme',mel(16));
  fx(lead,'ott',FXPRE.ott&&FXPRE.ott.gentle?FXPRE.ott.gentle[1]:null);fx(lead,'tdelay',p=>{if(FXPRE.tdelay&&FXPRE.tdelay.ping)Object.assign(p,FXPRE.tdelay.ping[1])});fx(lead,'reverb',{decay:3,mix:24});
  {const id='t:'+lead.id+':vol',sh=['sc','sn','st','pu','h'],pts=[];for(let b=64;b<=224;b+=4)pts.push({b,v:.55+.25*Math.sin(b/7),...(b%16===0?{s:sh[(b/16)%5]}:{})});auto(id,pts);lead.lanes=['p:'+id]}
  const frac=T('inst','crk','Fractal','#ffb36b',null,.5);clip(frac,17,16,'Fractal gate',fill(16,(b,n)=>{if(b%2===0)n.push({p:53+(b%16>=8?3:0),s:b,l:1.9,v:.8})}));clip(frac,41,16,'Fractal gate',fill(16,(b,n)=>{if(b%2===0)n.push({p:53,s:b,l:1.9,v:.8})}));
  fx(frac,'comp');fx(frac,'eq');
  let orb=null,saw2=null,sq=null,sfx=null;
  if(big){orb=T('inst','orb','Orbit','#c39bff',null,.42);clip(orb,1,8,'Orbit texture',[{p:65,s:0,l:32,v:.6}]);clip(orb,33,8,'Orbit texture',[{p:60,s:0,l:16,v:.6},{p:63,s:16,l:16,v:.6}]);
   saw2=T('inst','saw','Counter lead','#ff6b9a',null,.32);clip(saw2,49,8,'Counter',fill(8,(b,n)=>{if(b%2===0)n.push({p:[77,75,72,73][Math.floor(b/2)%4],s:b+.5,l:1,v:.7})}));fx(saw2,'delay',{mix:30});
   sq=T('inst','square','Square stabs','#ffd36b',null,.35);clip(sq,25,8,'Stabs',fill(8,(b,n)=>{if(b%4===2||b%8===7)[65,68,72].forEach((p,i)=>n.push({p,s:b+.5+i*.25,l:.2,v:.7}))}));fx(sq,'reverb',{mix:18});
   sfx=T('inst','sfx','FX','#cfd3db',{kind:'multi',tone:60,space:45,gain:.5},.55);sfx.clips.push(mkClip({start:0,len:256,name:'FX hits',notes:[{p:60,s:B(13),l:16,v:.85},{p:64,s:B(17),l:.5,v:.85},{p:71,s:B(17),l:.5,v:.85},{p:62,s:B(33),l:16,v:.8},{p:60,s:B(37),l:16,v:.85},{p:64,s:B(41),l:.5,v:.85},{p:69,s:B(53),l:16,v:.8},{p:62,s:B(57),l:16,v:.8}]}))}
  /* returns and sends */
  if(big){const rt=(n,ty,set,col)=>{const t={id:rid(),kind:'return',name:n,color:col,vol:.8,pan:0,mute:false,solo:false,fx:[],clips:[]};if(FXDEF[ty]){const f=mkFx(ty);Object.assign(f.p,set);t.fx.push(f)}return t};
   const R1=rt('Reverb','reverb',{decay:2.6,mix:100},'#7fd0ff'),R2=rt('Delay','delay',{feedback:38,mix:100},'#c39bff');
   const snd=(t,r,v)=>{if(!t)return;t.sends=t.sends||{};t.sends[r.id]=v};snd(lead,R1,.18);snd(lead,R2,.12);snd(arp,R2,.15);snd(pad,R1,.2);snd(keys,R1,.15);snd(choir,R1,.25);snd(acid,R2,.1);snd(hats,R1,.06);
   NS.tracks.push(R1,R2)}
  /* master */
  {const m={tracks:[]};for(const[ty,set] of[['eq',null],['comp',{threshold:-10,ratio:1.5,attack:30,release:250,makeup:0}],['limit',{ceil:-1}]])if(FXDEF[ty]){const f=mkFx(ty);try{Object.assign(f.p,set||{})}catch(e){}NS.mfx.push(f)}void m}
  auto('m:master',[{b:0,v:.7},{b:32,v:.8},{b:224,v:.8},{b:256,v:.72}]);
  if(acid&&acid.fx[1]){const id='f:'+acid.id+':'+acid.fx[1].id+':mix',pts=[];for(let b=96;b<=224;b+=2)pts.push({b,v:.15+.2*Math.abs(Math.sin(b/9))});auto(id,pts)}
  /* Heavy: the stress tracks (dense chords, fast notes, more drums, full-scale audio, extra synths, fast automation) */
  if(heavy){const gS=G('Stress','#9aa3b5');const r=bmkRng(64);
   const rt3={id:rid(),kind:'return',name:'Long hall',color:'#9be38a',vol:.7,pan:0,mute:false,solo:false,fx:[],clips:[]};if(FXDEF.reverb){const f=mkFx('reverb');Object.assign(f.p,{decay:6,mix:100});rt3.fx.push(f)}
   const pads=['pad','strings','plant','wtab','keys','pad','strings','plant'];
   for(let i=0;i<8;i++){const t=T('inst',pads[i],'Stress chords '+(i+1),'#8f9bb3',pads[i]==='plant'?P('pl',()=>plantParams('lush')):null,.18,gS);
    const n=[];for(let b=0;b<64*4;b+=1){const c=CH[Math.floor(b/8)%4];for(const p of c)for(const o of[0,12,24])n.push({p:p+o-12+(i%3),s:b,l:.9,v:.4+.3*r()})}
    t.clips.push(mkClip({start:0,len:256,name:'Dense chords',notes:n}));fx(t,'eq');fx(t,'comp');fx(t,'reverb',{mix:15});
    const id='t:'+t.id+':pan',pts=[];for(let b=0;b<=256;b+=.5)pts.push({b,v:.5+.45*Math.sin(b*(1.3+i*.2))});auto(id,pts);t.lanes=['p:'+id];t.sends={[rt3.id]:.2}}
   const fast=['pluck','saw','square','keys','pluck','saw','bass','square'];
   for(let i=0;i<8;i++){const t=T('inst',fast[i],'Stress notes '+(i+1),'#a0a8bd',null,.16,gS);const n=[];for(let s=0;s<256;s+=.25)n.push({p:48+Math.floor(r()*36),s,l:.2,v:.5+.5*r()});
    t.clips.push(mkClip({start:0,len:256,name:'16th notes',notes:n}));fx(t,'delay',{mix:20});fx(t,'drive',{drive:20});
    const id='t:'+t.id+':vol',pts=[];for(let b=0;b<=256;b+=.25)pts.push({b,v:.4+.3*r()});auto(id,pts)}
   for(let i=0;i<8;i++){const t=T('inst','drums','Stress drums '+(i+1),'#b0a080',{gain:.8},.2,gS);try{ensurePads(t.inst)}catch(e){}const n=[];for(let s=0;s<256;s+=.25)if(r()<.7)n.push({p:36+Math.floor(r()*16),s,l:.1,v:.4+.6*r()});
    t.clips.push(mkClip({start:0,len:256,name:'Busy drums',notes:n}));fx(t,'ott');fx(t,'comp')}
   for(let i=0;i<8;i++){const t=T('audio',null,'Full-scale audio '+(i+1),'#c0a0c0',null,1,gS);for(const b0 of[1,17,33,49]){const c=mkClip({start:B(b0),len:64,name:'Loop at 0 dB',buf:L.id,dur,gain:0,fi:0,fo:0,warp:wp(),off:0});delete c.notes;t.clips.push(c)}fx(t,'eq');fx(t,'limit')}
   for(const k of['venom','wtab','vfm','fm6','growl','sbass']){const t=T('inst',k,'Stress '+(PRESETS[k]?PRESETS[k].name:k),'#9a9ab0',null,.18,gS);const n=[];for(let b=0;b<256;b+=1)n.push({p:41+[0,3,7,12,10,7][(b/1|0)%6],s:b,l:.9,v:.7});t.clips.push(mkClip({start:0,len:256,name:'Stress line',notes:n}));fx(t,'eq');fx(t,'reverb',{mix:10})}
   NS.tracks.push(rt3)}
 }finally{S=keep}
 return NS}
/* ---------- settings saved and put back around a run ---------- */
function bmkSave(){return{pm:UI.pm&&{...UI.pm},fxOpt:UI.fxOpt&&{...UI.fxOpt},liteMan:UI.liteMan,gl:UI.gl&&{...UI.gl},lvm:UI.lvm,lvmLv:UI.lvmLv,follow:UI.follow,viz:UI.viz,mapOff:UI.mapOff,fxHide:UI.fxHide,ltpTrace:UI.ltpTrace,recMs:LTP.recMs}}
function bmkRestore(o){if(!o)return;try{lvmSetMode('off')}catch(e){}
 UI.pm=o.pm;UI.fxOpt=o.fxOpt;UI.liteMan=o.liteMan;UI.gl=o.gl;try{pmApply()}catch(e){}try{gleApply()}catch(e){}
 try{if(o.lvmLv!=null)UI.lvmLv=o.lvmLv;if(o.lvm==='live')lvmSetMode('live')}catch(e){}
 UI.follow=o.follow;UI.ltpTrace=o.ltpTrace;LTP.recMs=o.recMs;
 try{if(!!UI.viz!==!!o.viz){UI.viz=!!o.viz;vizApply()}}catch(e){}try{if(!!UI.mapOff!==!!o.mapOff)pvMap(!o.mapOff)}catch(e){}try{if(!!UI.fxHide!==!!o.fxHide)devHide(!!o.fxHide)}catch(e){}saveUI()}
/* one look per pass */
function bmkLook(k){try{lvmSetMode('off')}catch(e){}
 if(k==='opt')pmSetStop(2);else if(k==='lighter')pmSetStop(1);else if(k==='lightest')pmSetStop(0);else pmSetOn(false);
 if(k==='glLight')gleSet('lv','light');else if(k==='glSolid')gleSet('lv','solid');
 if(k==='liveBal'||k==='liveMax'){lvmSetLevel(k==='liveMax'?100:50);lvmSetMode('live')}}
/* ---------- synthetic input through the page's own handlers ---------- */
function bmkPt(type,x,y,o){const r=arr.getBoundingClientRect(),z=ZOOM||1;(o&&o.tg||arr).dispatchEvent(new PointerEvent(type,{bubbles:true,cancelable:true,clientX:r.left+x*z,clientY:r.top+y*z,button:0,buttons:type==='pointerup'?0:1,pointerId:7,pointerType:'mouse',isPrimary:true,...(o||{})}))}
function bmkWheel(x,y,dx,dy,zoom){const r=arr.getBoundingClientRect(),z=ZOOM||1;arr.dispatchEvent(new WheelEvent('wheel',{bubbles:true,cancelable:true,clientX:r.left+x*z,clientY:r.top+y*z,deltaX:dx,deltaY:dy,deltaMode:0,ctrlKey:!!zoom}))}
/* synthetic pointers have no real pointer behind them: pointer capture is skipped for the run's own pointer id while a step drags */
const BMKC={n:0,sp:null,rp:null};
function bmkCap(on){const E=Element.prototype;if(on){if(BMKC.n++)return;BMKC.sp=E.setPointerCapture;BMKC.rp=E.releasePointerCapture;
  E.setPointerCapture=function(id){if(id===7)return;return BMKC.sp.apply(this,arguments)};E.releasePointerCapture=function(id){if(id===7)return;return BMKC.rp.apply(this,arguments)}}
 else if(BMKC.n&&!--BMKC.n){E.setPointerCapture=BMKC.sp;E.releasePointerCapture=BMKC.rp}}
/* runs f(i, elapsed ms) once a frame for ms (stops early on Stop) */
function bmkFrames(ms,f){return new Promise(res=>{const t0=performance.now();let i=0;const st=now=>{if(BMK.ab||now-t0>=ms){res();return}try{f(i++,now-t0)}catch(e){console.warn('task BMK',e)}requestAnimationFrame(st)};requestAnimationFrame(st)})}
const bmkTi=t=>S.tracks.indexOf(t);
function bmkShow(t,b){const i=bmkTi(t);if(i<0)return;V.th=Math.max(V.th,72);layoutRows();V.x=Math.max(0,b);V.y=Math.max(0,TRY[i]-30);clampV();layoutRows();renderHeaders();dirty=true}
function bmkLog(s){const R=LTP.rec;if(R&&R.log.length<600)R.log.push({t:performance.now(),s:'BENCH: '+s})}
/* ---------- the Push (the app's own MIDI-in path; response = press until the pad's light goes out to the Push) ---------- */
function bmkPush(){let s=null;try{for(const d of CTL.devs.values())if(d.prof&&d.prof.id==='push1'&&d.out){if(!d.bmkSim)return d;s=d}}catch(e){}return s}
/* task BGR: no Push connected = a simulated Push 1 for the run: the app's own Push code (profile, pads, lights, modes) with an output that goes
   nowhere, so the steps and the background pads still measure press -> pad light out. It counts as a connected controller (no sleep). */
function bmkSimPush(on){const id='bmkSimPush';try{let d=CTL.devs.get(id);if(on){if(d)return d;const p=CTL.profs.find(x=>x.id==='push1');if(!p)return null;
  d={id,name:'Push 1 (simulated by the benchmark)',man:'',inp:null,out:{state:'connected',send(){}},prof:p,base:'bmkSim',bmkSim:true};CTL.devs.set(id,d);try{p.attach(d)}catch(e){console.warn('task BGR sim push',e)}return d}
 if(d){try{if(d.prof&&d.prof.detach)d.prof.detach(d)}catch(e){}CTL.devs.delete(id)}}catch(e){}return null}
try{if(typeof ctlScan==='function'){const _c=ctlScan;ctlScan=function(){const d=CTL.devs.get('bmkSimPush');if(d)CTL.devs.delete('bmkSimPush');try{return _c.apply(this,arguments)}finally{if(d)CTL.devs.set('bmkSimPush',d)}}}}catch(e){}
const BMKP={pend:null,res:[],miss:0};
{const _e=ctlEcho;ctlEcho=function(a){const p=BMKP.pend;if(p&&a&&(a[0]&0xF0)===0x90&&a[1]===p.n){BMKP.res.push({t:p.t,ms:performance.now()-p.t,k:p.k});BMKP.pend=null}return _e.apply(this,arguments)}}
function bmkPad(d,n,k){if(BMKP.pend)BMKP.miss++;BMKP.pend={n,t:performance.now(),k};try{ctlMsg(d,new Uint8Array([0x90,n,100]))}catch(e){}setTimeout(()=>{try{ctlMsg(d,new Uint8Array([0x80,n,0]))}catch(e){}},120);
 setTimeout(()=>{if(BMKP.pend&&BMKP.pend.t+400<performance.now()+1){BMKP.miss++;BMKP.pend=null}},450)}
function bmkCC(d,cc){try{ctlMsg(d,new Uint8Array([0xB0,cc,127]));setTimeout(()=>{try{ctlMsg(d,new Uint8Array([0xB0,cc,0]))}catch(e){}},60)}catch(e){}}
/* the shell's window moves (next app build); without them the run asks for one click on another app */
function bmkWin(a,ms){const D=window.audiolabDesktop;if(D&&D.bmk&&D.bmk.win)return D.bmk.win(a,ms||0).catch(()=>false);return Promise.resolve(false)}
/* task BGR: what the window really did (newer app builds answer with the window's state) and what the page made of it */
const yn=v=>v==null?'?':v?'yes':'no';
function bmkWinLog(k,st){const R=BMK.run&&BMK.run.cur;let s=k+': ';if(!st)s+='the app could not move its window';else if(st===true)s+='done (this app build does not say how)';
 else s+='window visible '+yn(st.visible)+', focused '+yn(st.focused)+', minimised '+yn(st.minimized)+', full screen '+yn(st.full)+' ('+st.ms+' ms)';
 if(R){(R.win||(R.win={}))[k]=st;}bmkLog(s);return st}
function bmkPageSt(){try{return window.BGR_HOOKS?BGR_HOOKS.info():{lv:AOS.lv,why:AOS.why,fg:AOS.fg,gate:AO.gate,vis:document.visibilityState,focus:document.hasFocus()}}catch(e){return{}}}
/* ---------- the steps ---------- */
const BMK_DO={
 async play(c){UI.follow=true;await bmkSleep(c.ms)},
 async mixall(c){UI.follow=true;await bmkSleep(c.ms-300);const w=$('#mixWin');if(w&&!w.hidden){const x=w.querySelector('.fwc');if(x)x.click()}await bmkSleep(300)},
 async mixer(c){if(!$('#mixWin')||$('#mixWin').hidden)runCommand('mixer');await bmkSleep(c.ms-400);const w=$('#mixWin');if(w&&!w.hidden){const x=w.querySelector('.fwc');if(x)x.click()}await bmkSleep(400)},
 async scroll(c){UI.follow=false;const y=AY+40,x=X0+arrW*.5,h=c.ms/2;await bmkFrames(h,i=>bmkWheel(x,y,i%120<60?24:-24,0,false));await bmkFrames(c.ms-h,i=>bmkWheel(x,y,0,i%80<40?-8:8,true))},
 async nodes(c){bmkCap(true);try{await bmkNodes(c)}finally{bmkCap(false)}},
 };
async function bmkNodes(c){UI.follow=false;const T=c.T;
  /* 1: param lane dots on the pad (filter) and the lead (volume): press a dot, drag it on a curve, let go */
  const drag=async(t,ms,k)=>{const id=(t.lanes||[])[0];if(!id||!id.startsWith('p:'))return;const L=S.pauto&&S.pauto[id.slice(2)];if(!L||!L.length)return;const q=L[Math.min(L.length-1,4+k)];
   bmkShow(t,q.b-4);await bmkSleep(60);const i=bmkTi(t),top=AY+TRY[i]+lgzTh(i)-V.y,x0=X0+(q.b-V.x)*V.ppb,y0=top+3+(1-q.v)*(LH-6);bmkPt('pointerdown',x0,y0);
   await bmkFrames(ms,(j)=>bmkPt('pointermove',x0+Math.min(220,arrW/4)*Math.sin(j*.09),y0+(LH/2-8)*Math.sin(j*.13)));bmkPt('pointerup',x0,y0,{tg:window})};
  const u=c.ms/15000;await drag(T.pad,2500*u,0);await drag(T.lead,2000*u,1);
  /* 2: a clip envelope dot on the bass (filter envelope) */
  {const t=T.bass,c0=t.clips[0],P=c0&&c0.env&&c0.env.cut;if(P&&P.length>2){const q=P[2];bmkShow(t,c0.start+q.b-6);await bmkSleep(60);const i=bmkTi(t),top=AY+TRY[i]+lgzTh(i)-V.y,x0=X0+(c0.start+q.b-V.x)*V.ppb,y0=top+3+11+(1-q.v)*(LH-17);
    bmkPt('pointerdown',x0,y0);await bmkFrames(3000*u,j=>bmkPt('pointermove',x0+80*Math.sin(j*.1),y0+(LH/2-12)*Math.sin(j*.15)));bmkPt('pointerup',x0,y0,{tg:window})}}
  /* 3: the Automation editor on the pad's lane: every slider moved, then closed (closing puts the lane back) */
  {const t=T.pad,id=(t.lanes||[])[0];if(id&&typeof asmOpen==='function'){try{asmOpen(t,id.slice(2),300,160)}catch(e){}await bmkSleep(300);const w=document.getElementById('asmWin');
    if(w){const left=c.ms-(7500+500)*u-300;await bmkFrames(Math.max(300,left-400),(j)=>{const S2=[...w.querySelectorAll('input[type=range]')].filter(s=>s.offsetParent);if(!S2.length)return;const s=S2[Math.floor(j/40)%S2.length],mn=+s.min,mx=+s.max;
      s.value=String(Math.round(mn+(mx-mn)*(.5+.45*Math.sin(j*.15))));s.dispatchEvent(new Event('input',{bubbles:true}))});const x=w.querySelector('.fwc');if(x)x.click()}}}
  await bmkSleep(150)}
Object.assign(BMK_DO,{
 async devices(c){if(UI.fxHide)devHide(false);const L=[c.T.lead,c.T.pad,c.T.bass,c.T.frac,c.T.hats].filter(Boolean);for(let i=0;i<5;i++){if(BMK.ab)return;const t=L[i%L.length];selectTrack(t.id);await bmkSleep(c.ms/5)}},
 async warp(c){const t=c.T.loop,cl=t&&t.clips[0],u=c.ms/8000;let ok=false;if(cl&&typeof wzEnter==='function'){try{selectTrack(t.id);ok=wzEnter(cl)!==false}catch(e){}}await bmkSleep(2500*u);
  if(ok&&typeof wzHpOpen==='function')try{wzHpOpen(WZ.c||cl)}catch(e){}await bmkSleep(c.ms-3300*u);try{if(typeof wzHpClose==='function')wzHpClose();if(typeof wzLeave==='function')wzLeave()}catch(e){}await bmkSleep(800*u)},
 async track(c){const i=Math.max(0,bmkTi(c.T.arp));const nt=mkTrack('inst','pluck','Bench new track','#88ccff');pushUndo();S.tracks.splice(i+1,0,nt);selectTrack(nt.id);changed(true);await bmkSleep(c.ms/2);
  pushUndo();S.tracks=S.tracks.filter(x=>x!==nt);if(selT===nt.id)selT=c.T.lead.id;changed(true);await bmkSleep(c.ms/2)},
 async push(c){const d=bmkPush();if(!d){bmkLog('Push not connected: step waits without it');await bmkSleep(c.ms);return}
  selectTrack(c.T.lead.id);const t0=performance.now(),at=ms=>bmkSleep(Math.max(0,t0+ms-performance.now()));
  bmkCC(d,50);await at(300);for(let k=0;k<12;k++){bmkPad(d,36+((k*5)%32),'Note mode');await at(300+k*180)}
  bmkCC(d,51);await at(3000);bmkCC(d,110);await at(4000);bmkCC(d,50);await at(4500);for(let k=0;k<6;k++){bmkPad(d,44+k,'Note mode');await at(4600+k*150)}
  bmkCC(d,3);await at(6000);/* Tap Tempo opens the Mixer: Push mixer mode, pad meters */await at(9200);bmkCC(d,3);await at(9600);bmkCC(d,50);await at(c.ms)},
 async behind(c){const ok=bmkWinLog('behind',await bmkWin('cover',c.ms));if(!ok){bmkNote('Please click once on another app (Finder) now and leave Fortuan behind it until the run brings it back.');bmkLog('asked to click another app')}
  await bmkBgPads(c);if(!ok)bmkNote('')},
 async min(c){const ok=bmkWinLog('min',await bmkWin('min',c.ms));if(!ok)bmkLog('this app build cannot minimise by itself: window stays');else if(ok.minimized===false)bmkLog('min: the window is NOT minimised, so this step does not measure a minimised window');
  await bmkBgPads(c);bmkWinLog('restore',await bmkWin('restore'))},
 async idle(c){if(!document.hasFocus())await bmkWin('restore');await bmkSleep(1500);try{if(play.on)stop()}catch(e){}await bmkSleep(c.ms-1500)}});
/* while the window is away: one pad a second, so the report shows whether the Push still answers at once */
async function bmkBgPads(c){const d=bmkPush(),t0=performance.now(),R=BMK.run&&BMK.run.cur,k=c.k||'bg';let last=t0;
 while(!BMK.ab&&performance.now()-t0<c.ms-200){if(d)bmkPad(d,36+Math.floor(Math.random()*8),'background');await bmkSleep(1000);const n=performance.now();
  if(R){(R.bg||(R.bg=[])).push({k,t:n,gap:n-last,...bmkPageSt()})}last=n}
 const left=c.ms-(performance.now()-t0);if(left>0)await bmkSleep(left)}
function bmkNote(s){let n=document.getElementById('bmkBan');if(!n)return;const m=n.querySelector('.m');if(m)m.textContent=s}
function bmkBanner(s){let n=document.getElementById('bmkBan');if(!s){if(n)n.remove();return}if(!n){n=document.createElement('div');n.id='bmkBan';n.innerHTML='<b></b><span class="m"></span>';document.body.appendChild(n)}n.querySelector('b').textContent=s}
/* ---------- one pass ---------- */
async function bmkPass(o){const R={pass:o.pass,size:o.size,steps:[],push:[],t0:0,t1:0,file:'',trace:'',wantTrace:!!o.trace};BMK.run.cur=R;
 bmkLook(o.pass);bmkBanner('Fortuan Benchmark · '+o.label+' · getting ready');await bmkSleep(4000);
 /* the same start every pass: song start, a fixed view, playing */
 try{closeSet()}catch(e){}V.x=0;V.y=0;V.ppb=Math.max(4,arrW/(32*4));V.th=Math.max(60,V.th);clampV();layoutRows();renderHeaders();if(UI.fxHide)devHide(false);selectTrack(o.T.lead.id);
 try{if(play.on)stop()}catch(e){}pos=0;await bmkSleep(300);try{ensureCtx();start()}catch(e){console.warn('task BMK start',e)}
 if(o.steps===BMK.MIXSTEPS){try{if(!$('#mixWin')||$('#mixWin').hidden)runCommand('mixer')}catch(e){}await bmkSleep(1200)}
 UI.ltpTrace=!!o.trace;/* task BTR (Ilja 15 Dec): a traced pass switches tracing on itself; it used to copy the Record trace switch, which was off in all 27 Mac mini reports */LTP.recMs=(bmkSec(o.steps)+30)*1000;const btn=document.createElement('span');
 const done=new Promise(res=>{BMK.run.fin=res});ltpRecStart(btn);
 {const w0=performance.now();while(!LTP.rec&&!BMK.ab&&performance.now()-w0<10000)await bmkSleep(50)}if(BMK.ab||!LTP.rec){BMK.run.fin=null;return R}R.t0=LTP.rec.t0;BMKP.res=[];BMKP.miss=0;
 for(const[k,nm,s] of(o.steps||BMK.STEPS)){if(BMK.ab)break;const a=performance.now();bmkBanner('Fortuan Benchmark · '+o.label+' · '+nm+' ('+s+' s) · Esc stops');bmkLog(nm);
  try{performance.mark('Fortuan bench '+BMK.VER+' step '+k)}catch(e){}
  try{await BMK_DO[k]({ms:s*1000,T:o.T,push:true,k})}catch(e){console.warn('task BMK step '+k,e);bmkLog(nm+' failed: '+e)}
  const left=s*1000-(performance.now()-a);if(left>0)await bmkSleep(left);R.steps.push({k,nm,t0:a,t1:performance.now()})}
 R.push=BMKP.res.slice();R.miss=BMKP.miss;bmkBanner('Fortuan Benchmark · '+o.label+' · writing the report');
 if(LTP.rec)LTP.recMs=Math.max(1000,performance.now()-LTP.rec.t0);
 const txt=await done;R.txt=txt;R.file=PR2.file||'';R.trace=PR2.traceFile||'';R.t1=performance.now();return R}
/* task BGR: the window steps checked against Ilja's rules: behind = 30 fps in even steps, minimised = no page frames, timers never stop, Push at once */
function bmkBgLines(R,rows){const L=['','== WINDOW STEPS (task BGR: behind = 30 fps in even steps, minimised = no page frames, timers never stop, Push answers at once)'];
 const F=(v,d)=>v==null||!isFinite(v)?'–':(+v).toFixed(d),W=R.win||{},Bg=R.bg||[];
 for(const k of['behind','min']){const s=R.steps.find(x=>x.k===k),r=rows.find(x=>x.k===k);if(!s||!r)continue;const st=W[k],K=ltpFrames(s.t0+1500,s.t1),iv=K.map(j=>LTP.I[j]).filter(v=>v<1000).sort((a,b)=>a-b),q=f=>iv.length?iv[Math.min(iv.length-1,Math.floor(iv.length*f))]:null;
  const B=Bg.filter(b=>b.k===k),gap=B.length?Math.max(...B.map(b=>b.gap)):null,lv=[...new Set(B.map(b=>(b.behind?'behind':'')+' lv'+b.lv+(b.gate?' gate shut':'')))].join(', ');
  const win=!st?'window not moved':st===true?'window moved (no state from this app build)':'visible '+yn(st.visible)+', focused '+yn(st.focused)+', minimised '+yn(st.minimized)+', full screen '+yn(st.full);
  L.push('  '+(k==='behind'?'Behind':'Minimised')+': '+win);
  if(k==='behind'){const ok=r.fps>=27&&r.fps<=33&&q(.9)!=null&&q(.9)<1000/30*1.6;L.push('    page '+F(r.fps,1)+' fps (after the first 1.5 s), frame steps median '+F(q(.5),1)+' ms, 10-90 % '+F(q(.1),1)+'-'+F(q(.9),1)+' ms -> '+(ok?'OK':'NOT 30 fps in even steps'))}
  else{const n=K.length,ok=st&&st.minimized&&n<=2;L.push('    page frames '+n+' (after the first 1.5 s) -> '+(ok?'OK':st&&st.minimized===false?'window was not minimised':'NOT zero'))}
  L.push('    page state: '+(lv||'?')+' · longest gap of the 1 s timer '+F(gap,0)+' ms'+(gap!=null?(gap<1300?' (timers ran)':' (TIMERS STOPPED)'):'')+' · Push '+(r.pushN?F(r.push,1)+' ms avg, '+F(r.pushMax,1)+' max ('+r.pushN+')':'no answers'))}
 const pf=rows.find(x=>x.k==='push');if(pf)L.push('  In front (Push step): Push '+(pf.pushN?F(pf.push,1)+' ms avg, '+F(pf.pushMax,1)+' max ('+pf.pushN+')':'no answers'));
 return L}
/* the report: header on top, the per-step table and the comparison at the end (from the wrappers below) */
function bmkName(stamp){const r=BMK.run,R=r&&r.cur;if(!R)return null;return'Fortuan bench '+BMK.VER+' '+VERSION+' '+R.size+' '+R.pass+' '+stamp}
function bmkTrOpt(){return BMK.run&&BMK.run.cur?{lean:true,whole:true}:undefined}
function bmkHead(txt){const r=BMK.run,R=r&&r.cur;if(!R)return txt;const sz=BMK.SIZES.find(s=>s[0]===R.size),ps=BMK.PASSES.find(p=>p[0]===R.pass);
 return['FORTUAN BENCHMARK '+BMK.VER+' · size '+(sz?sz[1]+' ('+sz[2]+')':R.size)+' · look '+(ps?ps[1]+' ('+ps[2]+')':R.pass)+' · Fortuan '+VERSION,
  'machine: '+(r.mach||'?')+' · screen '+screen.width+'x'+screen.height+' at '+devicePixelRatio+'x, window '+innerWidth+'x'+innerHeight+', zoom '+(typeof ZOOM!=='undefined'?ZOOM:1)+' · Push '+(bmkPush()?(bmkPush().bmkSim?'simulated (none connected)':'connected'):'none'),
  'Computer: '+(r.mach||'?')+(BMK.mem?' · '+BMK.mem+' GB':'')+' · id '+bmkMid(r.mach)+' (the same id = the same computer and screen)',
  'test '+BMK.TEST+(r.o&&r.o.std?' · standard run':' · CUSTOM run (not the standard choices)')+' · steps (s): '+(R.steps.length?R.steps.map(s=>s.k+' '+Math.round((s.t1-s.t0)/1000)):BMK.STEPS.map(s=>s[0]+' '+s[2])).join(', '),'',txt].join('\n')}
function bmkMid(m){let h=2166136261;for(const c of String(m||''))h=Math.imul(h^c.charCodeAt(0),16777619);return(h>>>0).toString(36).toUpperCase()}
function bmkRows(R){const rows=[],SM=PR2.sm;
 const pc=(mt,f)=>!mt||!mt.procs?null:mt.procs.filter(f).reduce((a,p)=>a+(p.cpu||0),0),isPage=p=>p.type==='Tab'||p.type==='Renderer',isGpu=p=>p.type==='GPU',isAud=p=>/audio/i.test(p.name||'')||/audio/i.test(p.type||'');
 for(const s of R.steps){const K=ltpFrames(s.t0,s.t1),iv=K.map(k=>LTP.I[k]),secs=(s.t1-s.t0)/1000,main=K.map(k=>LTP.J[k]+LTP.R[k]);
  const sm=SM.filter(x=>x.t>=s.t0&&x.t<=s.t1),mt=sm.filter(x=>x.mt&&x.mt.procs),av=a=>a.length?a.reduce((x,y)=>x+y,0)/a.length:null;
  const cp=f=>av(mt.map(x=>pc(x.mt,f)||0)),d=(k)=>sm.length>1&&sm[0][k]!=null&&sm[sm.length-1][k]!=null?sm[sm.length-1][k]-sm[0][k]:null;
  const P=R.push.filter(p=>p.t>=s.t0&&p.t<=s.t1).map(p=>p.ms);
  rows.push({k:s.k,nm:s.nm,fps:K.length/secs,w1:ltpQ(iv,.99),ms:av(main),frz:iv.filter(v=>v>100).length,cpuP:cp(isPage),cpuG:cp(isGpu),cpuA:cp(isAud),cpuAll:cp(()=>true),
   drop:d('xd'),late:d('xl'),ovl:d('xo'),push:P.length?av(P):null,pushMax:P.length?Math.max(...P):null,pushN:P.length})}
 return rows}
function bmkLines(R){const L=[],rows=bmkRows(R),F=(v,d)=>v==null||!isFinite(v)?'–':(+v).toFixed(d==null?1:d),anyMt=PR2.sm.some(x=>x.mt&&x.mt.procs),newShell=PR2.sm.some(x=>x.mt&&x.mt.cpuOk);R.rows=rows;
 L.push('','== BENCHMARK STEPS (task BMK; frames from this page; CPU in cores: 1.0 = one core fully busy'+(!anyMt?' · CPU only in the desktop app':newShell?'':' · this app build reports CPU on the old scale (about 1/cores of the real value): the next app build fixes it')+')');
 L.push('  step                                    fps  worst1%  main ms/fr  freezes  CPU page  GPU  audio  all  drops/late/ovl  Push ms (max, n)');
 for(const r of rows)L.push('  '+r.nm.slice(0,36).padEnd(38)+F(r.fps,0).padStart(5)+F(r.w1,1).padStart(9)+F(r.ms,2).padStart(12)+String(r.frz).padStart(9)+F(r.cpuP!=null?r.cpuP/100:null,2).padStart(10)+F(r.cpuG!=null?r.cpuG/100:null,2).padStart(5)+F(r.cpuA!=null?r.cpuA/100:null,2).padStart(7)+F(r.cpuAll!=null?r.cpuAll/100:null,2).padStart(5)+('  '+[r.drop,r.late,r.ovl].map(v=>v==null?'–':v).join('/')).padEnd(16)+(r.push!=null?F(r.push,1)+' ('+F(r.pushMax,0)+', '+r.pushN+')':'–'));
 if(R.miss)L.push('  Push: '+R.miss+' pad presses got no light back within 0.4 s');
 try{L.push(...bmkBgLines(R,rows))}catch(e){L.push('  window steps: '+e)}
 L.push('  (compositor frames per second and GPU thread time are in the trace; main ms/fr = page scripts + style/layout/paint per drawn frame)');
 /* the comparison with the last run of the same size and look on this computer */
 const key=BMK.run.mach+'|'+R.size+'|'+R.pass,all=bmkLoad(),prev=all[key];L.push('','== COMPARED WITH THE LAST RUN ON THIS COMPUTER (same size and look)');
 if(!prev)L.push('  first run of this size and look here: the next run compares itself with this one');
 else{L.push('  last run: Fortuan '+prev.ver+', benchmark '+prev.bv+', '+new Date(prev.at).toLocaleString()+(prev.bv!==BMK.VER?' (another benchmark version: not comparable)':(prev.tv||'T1')!==BMK.TEST?' (older test '+(prev.tv||'T1')+': the behind and minimised rows measured something else)':''));
  const pct=(a,b)=>a==null||b==null||!b?'   –  ':((a-b)/b*100>=0?'+':'')+((a-b)/b*100).toFixed(0)+'%';
  L.push('  step                                    fps now (was)       worst1% now (was)    main ms now (was)    CPU all now (was)');
  for(const r of rows){const p=(prev.rows||[]).find(x=>x.k===r.k);if(!p)continue;
   L.push('  '+r.nm.slice(0,36).padEnd(38)+(F(r.fps,0)+' ('+F(p.fps,0)+') '+pct(r.fps,p.fps)).padEnd(20)+(F(r.w1,1)+' ('+F(p.w1,1)+') '+pct(r.w1,p.w1)).padEnd(21)+(F(r.ms,2)+' ('+F(p.ms,2)+') '+pct(r.ms,p.ms)).padEnd(21)+(r.cpuAll!=null?F(r.cpuAll/100,2)+' ('+F(p.cpuAll!=null?p.cpuAll/100:null,2)+') '+pct(r.cpuAll,p.cpuAll):'–'))}
  L.push('  (two runs of the same build should be within about 5 %; more than that on a step is a real change, or something else ran on the computer)')}
 all[key]={ver:VERSION,bv:BMK.VER,tv:BMK.TEST,at:Date.now(),rows:rows.map(r=>({k:r.k,fps:r.fps,w1:r.w1,ms:r.ms,frz:r.frz,cpuAll:r.cpuAll,push:r.push})),prev:prev?{ver:prev.ver,at:prev.at,rows:prev.rows}:null};bmkStore(all);return L}
function bmkLoad(){try{return JSON.parse(localStorage.getItem(BMK.KEY)||'{}')||{}}catch(e){return{}}}
function bmkStore(o){try{localStorage.setItem(BMK.KEY,JSON.stringify(o))}catch(e){}}
{const _ps=pr2Sections;pr2Sections=function(rec){const L=_ps.apply(this,arguments);try{if(BMK.run&&BMK.run.cur&&BMK.run.cur.steps.length)L.push(...bmkLines(BMK.run.cur))}catch(e){L.push('','== BENCHMARK sections failed: '+e)}return L}}
{const _r=ltpReport;ltpReport=async function(rec){const t=await _r.apply(this,arguments);try{if(rec&&BMK.run&&BMK.run.fin){const f=BMK.run.fin;BMK.run.fin=null;f(t)}}catch(e){}return t}}
{const _s=ltpShow;ltpShow=function(txt){if(BMK.run)return;return _s.apply(this,arguments)}}
/* the computer's name for the comparison key */
async function bmkMach(){const D=window.audiolabDesktop;let s='';try{if(D&&D.sysInfo){const i=await D.sysInfo();s=[i.model,i.cpu,i.cores+' cores',i.arch].filter(Boolean).join(', ');if(i.mem)BMK.mem=Math.round(i.mem/1073741824)}}catch(e){}
 if(!s)s=(navigator.platform||'?')+', '+(navigator.hardwareConcurrency||'?')+' threads';return s+' · '+screen.width+'x'+screen.height+'@'+devicePixelRatio}
/* ---------- opening the project and the whole run ---------- */
/* closes earlier benchmark tabs without the unsaved-changes question (the project is made again for every run) */
async function bmkCloseTabs(){for(const p of PJ.list.slice())if(/^Fortuan Benchmark/.test(p.name||'')&&PJ.list.length>1){p.dirty=false;try{await closeTab(p.id)}catch(e){}}}
async function bmkOpen(size){await bmkCloseTabs();
 const NS=bmkMake(size),nm='Fortuan Benchmark '+BMK.VER+' · '+(BMK.SIZES.find(s=>s[0]===size)||[0,size])[1];if(!wsNewTab(nm,NS)){toast('Close one project tab first: the benchmark opens as its own project.');return null}
 try{changed(true)}catch(e){}const T={};for(const t of S.tracks){const k={Kick:'kick','Hats & clap':'hats','Audio loop':'loop','Rolling bass':'bass',Pad:'pad',Arp:'arp',Lead:'lead',Fractal:'frac'}[t.name];if(k)T[k]=t}return T}
async function bmkRun(o){if(BMK.run)return;const sizes=o.size==='all'?['light','normal','heavy']:[o.size],passes=o.passes.length?o.passes:['full'];
 BMK.ab=false;const keep=bmkSave(),cap0=UI.fpsCap;UI.fpsCap=-1;/* task BGR: every run with the automatic frame limit, like B1 */BMK.run={o,mach:await bmkMach(),push:true,cur:null,out:[],fin:null};try{if(!bmkPush())bmkSimPush(true)}catch(e){}try{closeSet()}catch(e){}
 try{if(!UI.viz){UI.viz=true;vizApply()}}catch(e){}try{if(UI.mapOff)pvMap(true)}catch(e){}
 const kd=e=>{if(e.key==='Escape'&&BMK.run){BMK.ab=true;bmkNote('Stopping after this step…')}};addEventListener('keydown',kd,true);
 try{let n=0;for(const size of sizes){const T=await bmkOpen(size);if(!T){break}await bmkSleep(2500);
   for(const pass of passes){if(BMK.ab)break;n++;const ps=BMK.PASSES.find(p=>p[0]===pass)||[pass,pass],sz=BMK.SIZES.find(s=>s[0]===size)||[size,size];
    let R=null;try{R=await bmkPass({size,pass,T,push:true,trace:o.trace==='every'||(o.trace==='first'&&n===1)||(o.trace==='size'&&pass===passes[0]),oldTrace:keep.ltpTrace,label:sz[1]+' · '+ps[1]+' ('+n+' of '+sizes.length*passes.length+(o.mix?' + Mixer':'')+')'})}
    catch(e){console.error('task BGR: pass '+size+' '+pass+' failed, the run goes on',e);try{if(LTP.rec)LTP.recMs=1000}catch(x){}}/* one failing look no longer ends the run */
    if(R){BMK.run.out.push(R);BMK.last=BMK.run.out}}
   /* task BGR: the Mixer pass, traced: the Mixer open from the start for 40 s while playing (the 1.371 traces never reached the Mixer step) */
   if(o.mix&&!BMK.ab){const sz=BMK.SIZES.find(s=>s[0]===size)||[size,size];try{const R=await bmkPass({size,pass:'mixer',T,push:true,trace:o.trace!=='off',steps:BMK.MIXSTEPS,oldTrace:keep.ltpTrace,label:sz[1]+' · Mixer pass'});if(R){BMK.run.out.push(R);BMK.last=BMK.run.out}}catch(e){console.error('task BGR mixer pass',e)}}
   if(BMK.ab)break}}
 catch(e){console.error('task BMK',e)}
 finally{removeEventListener('keydown',kd,true);bmkSimPush(false);UI.fpsCap=cap0;try{if(play.on)stop()}catch(e){}bmkRestore(keep);bmkBanner('');const out=BMK.run.out;BMK.run=null;
  if(!o.keep)bmkCloseTabs();
  try{bmkPaint()}catch(e){}const D=window.audiolabDesktop,f=out.map(r=>r.file).filter(Boolean);
  const tf=out.filter(r=>r.trace).length,want=out.filter(r=>r.wantTrace).length;
  toast((BMK.ab?'Benchmark stopped. ':'Benchmark done. ')+out.length+' report'+(out.length===1?'':'s')+(f.length?' saved in Downloads/Fortuan performance reports':'')+(want?', '+tf+' of '+want+' traces':'')+(want&&tf<want?' (TRACES MISSING: the reports say why)':'')+'. Send them (and the traces) in the chat.');
  try{if(f.length&&D&&D.perf&&D.perf.show)D.perf.show(f[f.length-1])}catch(e){}}}
/* ---------- Settings > General > Developer (always shown, last sub-page of General, its own muted amber, a little greyed out) ---------- */
function bmkPaint(){const box=document.getElementById('bmkRes');if(!box)return;const all=bmkLoad(),K=Object.keys(all).sort((a,b)=>all[b].at-all[a].at).slice(0,8);
 if(!K.length){box.innerHTML='<p class="hint">No runs on this computer yet.</p>';return}
 const F=(v,d)=>v==null||!isFinite(v)?'–':(+v).toFixed(d);
 box.innerHTML='<table><tr><th>Size · look</th><th>When</th><th>fps</th><th>worst 1 %</th><th>main ms</th><th>vs last</th></tr>'+K.map(k=>{const e=all[k],[,size,pass]=k.split('|'),rs=e.rows||[],av=f=>{const a=rs.map(f).filter(v=>v!=null&&isFinite(v));return a.length?a.reduce((x,y)=>x+y,0)/a.length:null};
  const pv=e.prev&&e.prev.rows,pf=pv?(()=>{const a=pv.map(r=>r.fps).filter(isFinite);return a.length?a.reduce((x,y)=>x+y,0)/a.length:null})():null,nf=av(r=>r.fps);
  return'<tr><td>'+esc(((BMK.SIZES.find(s=>s[0]===size)||[0,size])[1])+' · '+((BMK.PASSES.find(p=>p[0]===pass)||[0,pass])[1]))+'</td><td>'+esc(new Date(e.at).toLocaleString([], {month:'short',day:'numeric',hour:'2-digit',minute:'2-digit'}))+'</td><td>'+F(nf,0)+'</td><td>'+F(av(r=>r.w1),1)+'</td><td>'+F(av(r=>r.ms),2)+'</td><td>'+(pf&&nf?((nf-pf)/pf*100>=0?'+':'')+((nf-pf)/pf*100).toFixed(0)+' % fps':'–')+'</td></tr>'}).join('')+'</table>'}
function bmkUi(){if(UI.bmkX===false)return;const gv=document.getElementById('gvDev'),lf=document.getElementById('lfRow');if(!gv||document.getElementById('bmkDev'))return;
 const box=document.createElement('div');box.id='bmkDev';box.className='bmkDev';gv.before(box);
 const pre=(UI.bmkO&&typeof UI.bmkO==='object')?UI.bmkO:{size:'normal',passes:BMK.PASSES.map(p=>p[0]),push:true,trace:'every'};
 if(pre.trv!==2){pre.trace='every';pre.trv=2}/* task BTR: the old saved choice 'first look only' is reset once */
 const mins=n=>Math.round(n*(bmkSec()+12)/60);
 box.innerHTML='<h4>Developer <small>for building the app: these are tests, not settings</small></h4>'+
  /* task BGR (Ilja, 14 Dec 02:22: "I just have to press start ... so I don't have the wrong settings on"): one Start button runs the standard,
     comparable run; nothing to choose. The old choices are folded away under 'Custom run' and say they are not comparable. */
  '<div class="bmkStd"><button type="button" id="bmkStart">Start performance test</button><p class="hint">The standard run, always the same: Light, Normal and Heavy, every look ('+BMK.PASSES.length+'), plus a Mixer pass per size; the Push (the real one when connected, otherwise simulated); a full Chromium trace of EVERY look and of each Mixer pass (large files, saved next to each report; the trace switch next to Record does not matter here). About '+Math.round((3*BMK.PASSES.length*(bmkSec()+12)+3*50)/60)+' minutes. Leave the computer alone while it runs (Esc stops). Reports and traces go to Downloads/Fortuan performance reports.</p></div>'+
  '<details class="bmkCust"><summary>Custom run (not comparable with the standard run)</summary>'+
  '<div class="bmkRun"><b>Run performance test</b><p class="hint">Opens the Fortuan Benchmark project (built-in sounds, the same on every computer), plays it and does the same moves itself: Mixer, scroll and zoom, node editing, devices, Warp, a new track, the Push, the window behind another one and minimised. Once per look you tick. Leave the computer alone while it runs (Esc stops). One report per look is saved in Downloads/Fortuan performance reports and compared with the last run here.</p>'+
  '<div class="bmkRow"><span>Size</span><span class="seg" id="bmkSize">'+BMK.SIZES.map(s=>'<button type="button" data-bs="'+s[0]+'" title="'+s[2]+'">'+s[1]+'</button>').join('')+'<button type="button" data-bs="all" title="Light, then Normal, then Heavy">All</button></span></div>'+
  '<div class="bmkRow bmkPs"><span>Looks</span><span class="bmkPl">'+BMK.PASSES.map(p=>'<label class="chk" title="'+p[2]+'"><input type="checkbox" data-bp="'+p[0]+'"> '+p[1]+'</label>').join('')+'</span></div>'+
  '<div class="bmkRow"><span class="hint" title="task BGR: every run tests the Push">Push: always tested (pads, modes, Mixer mode, also behind and minimised), the real Push 1 when it is connected and on, otherwise a simulated one</span>'+
  '<label class="chk" title="An extra 40 s pass per size with the Mixer open from the start, traced"><input type="checkbox" id="bmkMix"> Mixer pass</label><span>Trace</span><select id="bmkTr"><option value="every">every look (large files)</option><option value="first">first look only</option><option value="off">off</option></select></div>'+
  '<div class="bmkRow"><button type="button" id="bmkGo">Run</button><button type="button" id="bmkOpen" title="Open the benchmark project to look and listen, without the run">Open the project</button><label class="chk"><input type="checkbox" id="bmkKeep"> keep it open after the run</label><span class="hint" id="bmkEst"></span></div></div></details>'+
  '<p class="hint" id="bmkTrWarn" hidden></p><div id="bmkRes"></div>';
 if(lf){box.appendChild(lf);const h=lf.querySelector('h4');if(h)h.textContent='Load from folder'}box.appendChild(gv);{const h=gv.querySelector('h4');if(h)h.textContent='Measure'}
 const o={...pre};const save=()=>{UI.bmkO={...o,trv:2};saveUI();paint()};
 const paint=()=>{for(const b of box.querySelectorAll('[data-bs]'))b.classList.toggle('on',b.dataset.bs===o.size);for(const c of box.querySelectorAll('[data-bp]'))c.checked=o.passes.includes(c.dataset.bp);
box.querySelector('#bmkTr').value=o.trace||'every';box.querySelector('#bmkMix').checked=o.mix!==false;const sz=o.size==='all'?3:1,mx=o.mix!==false?sz:0,n=sz*Math.max(1,o.passes.length)+mx;box.querySelector('#bmkEst').textContent='about '+(mins(n-mx)+Math.round(mx*50/60))+' min · '+n+' report'+(n>1?'s':'')};
 box.querySelector('#bmkSize').onclick=e=>{const b=e.target.closest('[data-bs]');if(b){o.size=b.dataset.bs;save()}};
 box.querySelector('.bmkPl').onchange=e=>{const c=e.target.closest('[data-bp]');if(!c)return;o.passes=BMK.PASSES.map(p=>p[0]).filter(k=>k===c.dataset.bp?c.checked:o.passes.includes(k));save()};
box.querySelector('#bmkTr').onchange=e=>{o.trace=e.target.value;save()};box.querySelector('#bmkMix').onchange=e=>{o.mix=e.target.checked;save()};
 box.querySelector('#bmkGo').onclick=()=>{if(BMK.run)return;if(!o.passes.length){toast('Tick at least one look.');return}
  try{ensureCtx()}catch(e){}bmkRun({size:o.size,passes:o.passes.slice(),push:true,mix:o.mix!==false,trace:o.trace||'every',keep:box.querySelector('#bmkKeep').checked})};
 box.querySelector('#bmkStart').onclick=()=>{if(BMK.run)return;try{ensureCtx()}catch(e){}bmkRun(BMK.STD())};
 box.querySelector('#bmkOpen').onclick=()=>{try{closeSet()}catch(e){}bmkOpen(o.size==='all'?'normal':o.size)};
 {const D=window.audiolabDesktop,w=box.querySelector('#bmkTrWarn'),ok=!!(D&&D.perf&&D.perf.traceStart);
  if(!ok){w.hidden=false;w.style.color='#e0735a';w.textContent=D&&D.perf?'No traces will be recorded: this desktop app is too old to record traces. Install the newest Fortuan app build, then run again.':'No traces will be recorded: traces only work in the desktop app, not in the browser.'}
  else{w.hidden=false;w.textContent='Traces: '+(o.trace==='off'?'OFF for the custom run.':'a full trace is recorded by itself on '+(o.trace==='first'?'the first look only':'every look')+'; the Record trace switch is not used. The standard run traces every look.')}}
 paint();bmkPaint()}
/* the Developer card leaves the Removed drawer: General gets a last sub-page, Developer */
try{if(UI.bmkX!==false&&typeof SFB==='object'){SFB.R=SFB.R.filter(r=>r[0]!=='genDev');
  /* the old General page wraps its cards in boxes: the Developer card is its own card, last on the page */
  const _as=SFB.assign;SFB.assign=function(){try{const box=document.getElementById('bmkDev'),sec=SFB.sec('general');if(box&&sec&&box.parentNode!==sec){sec.appendChild(box);delete box.dataset.sfbS}}catch(e){}return _as.apply(this,arguments)};const g=SFB.T.find(t=>t[0]==='general');if(g&&!g[3].some(s=>s[0]==='dev'))g[3].push(['dev','Developer','general',['#bmkDev']])}}catch(e){console.error('task BMK',e)}
try{bmkUi()}catch(e){console.error('task BMK',e)}
{const st=document.createElement('style');st.id='bmkCss';st.textContent=
 '#bmkDev{--bmk:#c9a55a;border-left:3px solid color-mix(in srgb,var(--bmk) 55%,transparent);padding:2px 0 2px 12px;opacity:.62;filter:saturate(.75);transition:opacity .2s,filter .2s}'+
 '#bmkDev:hover,#bmkDev:focus-within{opacity:1;filter:none}#bmkDev h4{color:var(--bmk)}#bmkDev h4 small{font-weight:400;opacity:.7;margin-left:6px;font-size:11px}'+
 '#bmkDev .bmkStd{margin:8px 0 10px}#bmkDev #bmkStart{color:#1b1406;background:var(--bmk);font-weight:700;font-size:14px;padding:8px 18px;border-radius:8px}'+
 '#bmkDev .bmkCust{margin:4px 0 10px;opacity:.8}#bmkDev .bmkCust>summary{cursor:pointer;font-size:12px}'+
 '#bmkDev .bmkRun{margin:6px 0 10px}#bmkDev .bmkRow{display:flex;gap:8px;align-items:center;flex-wrap:wrap;margin:5px 0}#bmkDev .bmkRow>span:first-child{min-width:46px;opacity:.8}'+
 '#bmkDev .bmkPl{display:grid;grid-template-columns:repeat(4,auto);gap:2px 12px}#bmkDev .seg button.on,#bmkDev #bmkGo{color:#1b1406;background:var(--bmk)}'+
 '#bmkDev #lfRow h4,#bmkDev #gvDev h4{font-size:12px;color:inherit;opacity:.8}#bmkDev #gvDev #gvOut{max-height:120px}'+
 '#bmkRes table{border-collapse:collapse;font-size:11px;width:100%}#bmkRes th,#bmkRes td{text-align:left;padding:2px 6px;border-bottom:1px solid rgba(255,255,255,.07)}#bmkRes th{opacity:.7;font-weight:500}'+
 '#set.sfb #sfbSub .sfbS[data-sfbs="dev"]{color:#c9a55a;opacity:.6;margin-left:auto}#set.sfb #sfbSub .sfbS[data-sfbs="dev"].on,#set.sfb #sfbSub .sfbS[data-sfbs="dev"]:hover{opacity:1}'+
 '#set.sfb[data-sfb-sub="dev"] #setBody{overflow:auto}'+
 '#bmkBan{position:fixed;left:50%;top:6px;transform:translateX(-50%);z-index:99999;pointer-events:none;font:600 11px Inter,Arial,sans-serif;color:#1b1406;background:#c9a55a;border-radius:8px;padding:3px 10px;display:flex;gap:10px;opacity:.85}#bmkBan .m:empty{display:none}#bmkBan .m{font-weight:700}';
 document.head.appendChild(st)}
window.BMK_HOOKS={sim:bmkSimPush,pad:bmkPad,pushRes:()=>BMKP.res,do:BMK_DO,song:()=>S,make:bmkMake,open:bmkOpen,run:bmkRun,stop:()=>{BMK.ab=true},state:()=>BMK,rows:bmkRows,lines:bmkLines,load:bmkLoad,look:bmkLook,steps:BMK.STEPS,passes:BMK.PASSES};
/* ===== end task BMK ===== */
