/* ===== task AS4 C1: Proxima Centauri ('acen'), the page side of the alien spaceship synth that plays only in 421Thalamus (engine:
   task AS3, native/instruments/acen.cpp). The contract is docs/alpha-centauri-instrument.md, section 2: every id, range and default
   below comes from it (AS3's envelope defaults where the contract says only "fast pluck"). Every value lives on t.inst and reaches
   421Thalamus through nbScene as it is (numbers as numbers, choices as their words, switches as 0 or 1, the text as a string,
   w1to w2to mto as comma lists of up to three ids); a dropped sample is t.inst.buf (saved in the .421 with the song, sent as
   "sfile" through niSmpInst) with its file name in sname. The web engine makes no sound for it and says so. Knobs are
   'fx:acen:<id>' controls: automation lanes 'c:<track>:acen:<id>' (NBA_INST gets 'acen'), device ids device.inst.acen.<id>.
   The shown name is ACEN_NAME (one constant, so it can be renamed). C1: the entry, every parameter, a plain first panel, the
   commands. C2 the complete plain panel, C3 the cockpit (lane AS2), C4 presets, sample drop on the reactor, preview, Render. ===== */
const ACEN_NAME='Proxima Centauri';
const AS4={
  notes:['1/64','1/32','1/16','1/16 dotted','1/16 triplet','1/8','1/8 dotted','1/8 triplet','1/4','1/4 dotted','1/4 triplet','1/2','1/2 dotted','1/1','2/1','4/1'],
  /* numeric ids: [min, max, default, unit, curve] (curve 1 = logarithmic, 2 = finer at the low end) */
  p:{voices:[1,8,4,'n'],glide:[0,2000,0,'ms',2],tune:[-36,36,0,'st'],fine:[-100,100,0,'ct'],len:[5,8000,90,'ms',1],ticks:[1,32,1,'n'],drift:[0,100,20,'%'],
    ipos:[0,100,0,'%'],sstart:[0,100,0,'%'],ssize:[1,100,10,'%'],charge:[.25,32,1,'acen:x',1],ctrack:[0,100,100,'%'],half:[2,100,100,'%'],stab:[0,100,100,'%'],seed:[0,999,115,'n'],
    fiss:[1,8,1,'n'],fus:[0,100,0,'%'],e115:[0,150,50,'%'],sub:[-90,0,-90,'acen:off'],suboct:[-2,0,-1,'acen:oct'],cenv:[-4,4,3,'acen:oct'],ctime:[5,2000,50,'ms',1],
    asel:[1,3,1,'n'],a1:[-90,0,0,'acen:off'],a1amt:[0,100,0,'%'],lens:[0,100,50,'%'],folds:[0,8,0,'f1'],
    a2:[-90,0,-90,'acen:off'],a2amt:[0,100,50,'%'],lshape:[0,100,0,'acen:shape'],lsize:[.25,8,1,'acen:x',1],lring:[10,8000,400,'ms',1],
    a3:[-90,0,-90,'acen:off'],a3amt:[0,99,60,'%'],bsweep:[-5,5,2,'acen:oct'],btime:[5,2000,80,'ms',1],focus:[0,100,100,'%'],
    e1x:[-100,100,0,'acen:pan'],e1y:[-100,100,0,'acen:tilt'],e2x:[-100,100,0,'acen:pan'],e2y:[-100,100,0,'acen:tilt'],e3x:[-100,100,0,'acen:pan'],e3y:[-100,100,0,'acen:tilt'],
    tseed:[0,999,51,'n'],lang:[0,100,70,'%'],tongue:[5,500,60,'ms',1],throat:[-12,12,0,'st'],talk:[0,100,0,'%'],
    abdep:[.5,5,2,'acen:oct'],abtime:[50,8000,1000,'ms',1],abwob:[0,100,40,'%'],abrate:[1,40,8,'acen:hz',1],absnap:[0,1000,30,'ms',2],
    space:[0,100,0,'%'],shim:[0,100,0,'%'],echo:[0,100,0,'%'],efb:[0,90,30,'%'],
    w1rate:[.02,40,1,'acen:hz',1],w1amt:[-100,100,0,'%'],w2rate:[.02,40,1,'acen:hz',1],w2amt:[-100,100,0,'%'],
    aa:[0,10,.002,'s',2],ah:[0,10,0,'s',2],ad:[0,10,.4,'s',2],as:[0,100,30,'%'],ar:[0,10,.15,'s',2],
    ma:[0,10,.002,'s',2],mh:[0,10,0,'s',2],md:[0,10,.3,'s',2],ms:[0,100,0,'%'],mr:[0,10,.1,'s',2],mamt:[-100,100,0,'%'],
    level:[-24,12,-6,'dB'],morph:[0,100,0,'%']},
  INT:new Set(['voices','tune','ticks','seed','fiss','suboct','asel','tseed']),
  lab:{voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine',len:'Length',ticks:'Emissions',drift:'Drift',ipos:'Position',sstart:'Sample start',ssize:'Size',charge:'Charge',ctrack:'Key follow',
    half:'Half-life',stab:'Stability',seed:'Seed',fiss:'Fission',fus:'Fusion',e115:'Element 115',sub:'Sub',suboct:'Octave',cenv:'Charge sweep',ctime:'Sweep time',asel:'Selected',
    a1:'Bend level',a1amt:'Mass',lens:'Lens',folds:'Folds',a2:'Lattice level',a2amt:'Strike',lshape:'Shape',lsize:'Size',lring:'Ring',a3:'Beam level',a3amt:'Feedback',bsweep:'Sweep',btime:'Time',
    focus:'Focus',e1x:'Emitter 1 left/right',e1y:'Emitter 1 dark/bright',e2x:'Emitter 2 left/right',e2y:'Emitter 2 dark/bright',e3x:'Emitter 3 left/right',e3y:'Emitter 3 dark/bright',
    tseed:'Seed',lang:'Language',tongue:'Tongue',throat:'Throat',talk:'Talk amount',abdep:'Depth',abtime:'Time',abwob:'Wobble',abrate:'Rate',absnap:'Snap',
    space:'Space',shim:'Shimmer',echo:'Echo',efb:'Echo feedback',w1rate:'Wave 1 rate',w1amt:'Wave 1 amount',w2rate:'Wave 2 rate',w2amt:'Wave 2 amount',
    aa:'Attack',ah:'Hold',ad:'Decay',as:'Sustain',ar:'Release',ma:'Env 2 attack',mh:'Env 2 hold',md:'Env 2 decay',ms:'Env 2 sustain',mr:'Env 2 release',mamt:'Env 2 amount',
    level:'Level',morph:'Morph',shot:'One-shot',mono:'Mono',subiso:'Same isotope',plock:'Phase lock',lfix:'Fixed',belly:'Belly first',rand:'Random',abd:'Abduct',abhold:'Hold',abmw:'Mod wheel',
    mode:'Mode',iso:'Isotope',lsync:'Length sync',lnote:'Length note',config:'Config',bpol:'Polarity',fshape:'Spread',text:'Text',tstep:'Step',tsync:'Step sync',abdir:'Direction',
    absync:'Time sync',abnote:'Time note',enote:'Echo time',w1sync:'Wave 1 sync',w1shape:'Wave 1 shape',w1to:'Wave 1 aims at',w2sync:'Wave 2 sync',w2shape:'Wave 2 shape',w2to:'Wave 2 aims at',mto:'Env 2 aims at'},
  /* 0/1 switches (numbers: the engine reads numbers) */
  sw:{shot:0,mono:1,subiso:0,plock:1,lfix:0,belly:1,rand:1,abd:0,abhold:0,abmw:0},
  /* choices and texts with their defaults (stored as their words) */
  init:{mode:'Pulse',iso:'basic',sname:'',lsync:'Free',lnote:'1/16',config:'Delta',bpol:'All',fshape:'Detune',text:'',tstep:'1/8',tsync:'Note',abdir:'Up',absync:'Note',abnote:'1/1',
    enote:'1/8 dotted',w1sync:'Free',w1shape:'Sine',w1to:'',w2sync:'Free',w2shape:'Sine',w2to:'',mto:''},
  modes:['Hover','Pulse','Tick','Beam','Warp','Talk'],
  ch:{config:['Omicron','Delta'],bpol:['Odd','All'],fshape:['Detune','Interval','Time'],lsync:['Free','Note'],tsync:['Note','Free'],abdir:['Up','Down'],absync:['Free','Note'],
    w1sync:['Free','Note'],w2sync:['Free','Note'],w1shape:['Sine','Triangle','Saw','Square','Flight'],w2shape:['Sine','Triangle','Saw','Square','Flight']},
  AIM:['w1to','w2to','mto'],TEXTMAX:200,
  PRE:{init:{n:'Init: Pulse psy bass'},hover:{n:'Hover: deep humming bass'},tick:{n:'Tick: metal ticks'},zap:{n:'Beam: falling zap'},talk:{n:'Talk: alien voice'}}};
/* the app's wavetables as 421Thalamus names them (Quasar's list when it is there), then the dropped sample */
function as4Tabs(){const q=typeof QS==='object'&&QS&&QS.tabs;return(q&&q.length?q:[['basic','Basic shapes'],['pwm','Analog PWM'],['vowel','Vowels'],['sweep','Filter sweep'],['bell','Digital bells'],['organ','Drawbar organ'],
  ['metal','Metal'],['growl','Growl'],['glass','Glass'],['strings','Strings'],['sync','Hard sync'],['digital','Digital edge']])}
function as4Choices(k){if(AS4.ch[k])return AS4.ch[k].map(x=>[x,k==='tsync'?(x==='Note'?'Per note':'Per step'):x]);if(k==='mode')return AS4.modes.map(x=>[x,x]);
  if(/note$/.test(k)||k==='tstep')return AS4.notes.map(x=>[x,x]);if(k==='iso')return as4Tabs();return null}
/* a knob's spec: the shared linear and logarithmic ones, a finer-at-the-start curve for times that start at 0, whole steps where whole */
function as4Spec(k){const d=AS4.p[k];if(!d)return null;let b;if(d[4]===2){const lo=d[0],R=d[1]-d[0];b={n:v=>clamp(Math.sqrt(Math.max(0,(v-lo)/R)),0,1),v:n=>lo+R*n*n,f:v=>fmt(v,d[3]),d:d[2],bi:false}}else b=specD(d);
  return AS4.INT.has(k)?{...b,v:n=>Math.round(b.v(n))}:b}
function as4Fmt(v,u){if(u==='acen:x')return'×'+v.toFixed(v<10?2:1);if(u==='acen:off')return v<=-89.95?'off':v.toFixed(1)+' dB';if(u==='acen:oct')return(v>0?'+':'')+v.toFixed(Math.abs(v)<10&&v%1?1:0)+' oct';
  if(u==='acen:hz')return(v<1?v.toFixed(2):v<10?v.toFixed(1):Math.round(v))+' Hz';if(u==='acen:pan'){const r=Math.round(v);return r?Math.abs(r)+(r<0?' L':' R'):'centre'}
  if(u==='acen:tilt'){const r=Math.round(v);return r?Math.abs(r)+(r<0?' dark':' bright'):'flat'}
  if(u==='acen:shape'){const n=['Cubic','Hex','Quasi','Harmonic'],x=clamp(v,0,100)/100*3,i=Math.round(x);return Math.abs(x-i)<.08?n[i]:n[Math.floor(x)]+' to '+n[Math.min(3,Math.floor(x)+1)]}return v.toFixed(2)}
{const _f=fmt;fmt=function(v,u){return typeof u==='string'&&u.length>5&&u.charCodeAt(0)===97&&u.startsWith('acen:')?as4Fmt(v,u):_f(v,u)}}
function as4OK(I){return!!(I&&I.preset==='acen')}
function as4Native(){return!!(typeof nbApi==='function'&&nbApi()&&typeof NBE==='object'&&NBE.on)}
function as4Eng(){return as4Native()?'Plays in 421Thalamus.':'Plays in 421Thalamus only'+(typeof nbApi==='function'&&nbApi()?': turn it on in View > Play Through 421Thalamus.':' (the Fortuan 4:2:1 desktop app); the web engine stays silent.')}
/* the defaults, then a preset's changes (C4 brings AS1's recipes from docs/alpha-centauri-presets.json) */
function as4Params(k){const o={};for(const id in AS4.p)o[id]=AS4.p[id][2];Object.assign(o,AS4.sw,AS4.init,{b:{}});
  const X={hover:{mode:'Hover',shot:0,sub:-8,suboct:-1,drift:35,cenv:0,half:100,as:85,ad:.6,ar:.25,glide:60},
    tick:{mode:'Tick',ticks:2,a1:-90,a2:-4,a2amt:20,lshape:30,lring:250,lfix:1,tune:12,ad:.15,as:0,ar:.05},
    zap:{mode:'Beam',shot:1,a1:-12,a3:-4,a3amt:80,bsweep:-3,btime:160,charge:2,space:20},
    talk:{mode:'Talk',shot:0,rand:1,lang:55,tongue:70,throat:-3,as:70,ad:.5,space:15}}[k]||{};
  return Object.assign(o,X)}
/* State B: every knob and switch (not Morph, not B itself, not the sample) */
function as4Snap(I){const o={};for(const k in AS4.p)if(k!=='morph'&&I[k]!==undefined)o[k]=I[k];for(const k of Object.keys(Object.assign({},AS4.sw,AS4.init)))if(k!=='sname'&&k!=='abd'&&I[k]!==undefined)o[k]=I[k];return JSON.parse(JSON.stringify(o))}
function as4SetB(t){const I=t&&t.inst;if(!as4OK(I))return false;try{pushUndo()}catch(e){}I.b=as4Snap(I);changed(false);try{toast(ACEN_NAME+': state B stored. Morph moves toward it, A/B jumps.')}catch(e){}return true}
function as4AB(t){const I=t&&t.inst;if(!as4OK(I))return false;if(!I.b||!Object.keys(I.b).length){try{toast(ACEN_NAME+': press Set B first.')}catch(e){}return false}
  try{pushUndo()}catch(e){}I.morph=(+I.morph||0)>=50?0:100;changed(false);try{renderFx()}catch(e){}return true}
function as4Cur(){const t=typeof curT==='function'?curT():null;return t&&as4OK(t.inst)?t:(S.tracks.find(x=>as4OK(x.inst))||null)}
function as4Add(){try{pushUndo()}catch(e){}const t=mkTrack('inst','acen');S.tracks.push(t);selT=t.id;changed(true);try{renderFx()}catch(e){}return t}
/* Abduct: held while the button is down (Hold on: one press pulls, the next lets go) */
function as4Abduct(t,on){const I=t&&t.inst;if(!as4OK(I))return false;I.abd=on?1:0;changed(false);try{const b=fxin.querySelector('[data-as4b="abd"]');if(b){b.classList.toggle('on',!!on);b.setAttribute('aria-pressed',on?'true':'false')}}catch(e){}return true}
/* the aims of a Wave or of envelope 2: a comma list of up to three knob ids */
function as4Aims(I,k){return String(I[k]||'').split(',').map(s=>s.trim()).filter(s=>s&&AS4.p[s]).slice(0,3)}
function as4SetAim(I,k,i,id){const a=as4Aims(I,k);if(id&&AS4.p[id])a[i]=id;else a.splice(i,1);I[k]=[...new Set(a.filter(Boolean))].slice(0,3).join(',')}
/* a sample as the isotope: decoded once, kept in the song (t.inst.buf), its name shown */
async function as4File(t,fl){const I=t&&t.inst;if(!as4OK(I)||!fl)return false;ensureCtx();try{const buf=await ctx.decodeAudioData(await fl.arrayBuffer()),id=addBuf(buf);pushUndo();
  I.buf=id;I.sname=String(fl.name||'sample').slice(0,80);I.iso='sample';changed(false);renderFx();toast(I.sname+' is the isotope of '+ACEN_NAME+'.');return true}catch(e){toast('Could not read that file. Try a WAV, AIFF, MP3 or FLAC.');return false}}
function as4Load(t){const f=document.createElement('input');f.type='file';f.accept='audio/*,.wav,.mp3,.aif,.aiff,.flac';f.onchange=()=>{const fl=f.files[0];if(fl)as4File(t,fl)};f.click()}
/* the web engine plays nothing for Proxima Centauri: one notice a session */
let as4Warned=false;
function as4WebNote(){if(as4Warned||as4Native())return;as4Warned=true;try{toast(ACEN_NAME+' plays in 421Thalamus only. '+(typeof nbApi==='function'&&nbApi()?'Turn it on in View > Play Through 421Thalamus.':'It plays in the Fortuan 4:2:1 desktop app.'))}catch(e){}}
/* C1's still picture (C3 puts the cockpit there): the dome, the three bays and their beams meeting over it (fanned as Focus falls) */
function as4Pic(I){const bg=(window.LOOK&&LOOK.tm&&LOOK.tm.display)||'#06080d',B='#63ccff',ink='rgba(255,255,255,.88)',mut='rgba(255,255,255,.64)',f=clamp(+I.focus||0,0,100)/100,sp=(1-f)*34,
  lv=k=>(+I[k])>-89.95,bays=[[150,128,'a1'],[280,138,'a2'],[410,128,'a3']];
  let s=`<svg class="as4pic" viewBox="0 0 560 150" preserveAspectRatio="xMidYMid meet" role="img" aria-label="${esc(ACEN_NAME)}: the reactor dome and the three amplifier beams"><rect width="560" height="150" rx="7" fill="${bg}"/>`;
  bays.forEach(([x,y,k],i)=>{const tx=280+(i-1)*sp;s+=`<line x1="${x}" y1="${y}" x2="${tx.toFixed(1)}" y2="34" stroke="${B}" stroke-width="${lv(k)?1.6:.8}" opacity="${lv(k)?.8:.25}"/><ellipse cx="${x}" cy="${y}" rx="18" ry="5" fill="none" stroke="${mut}" stroke-width="1"/>`});
  s+=`<path d="M232 118a48 40 0 0 1 96 0z" fill="#0d1a26" stroke="${B}" stroke-width="1.4"/><ellipse cx="280" cy="118" rx="62" ry="8" fill="none" stroke="${mut}" stroke-width="1"/>`;
  s+=`<text x="12" y="20" fill="${ink}" font-size="11">Mode: ${esc(I.mode||'Pulse')}</text><text x="548" y="20" fill="${ink}" font-size="11" text-anchor="end">Focus ${Math.round(f*100)} %</text>`;
  if(!as4Native())s+=`<rect x="0" y="56" width="560" height="40" fill="rgba(6,8,13,.8)"/><text x="280" y="72" fill="rgba(255,255,255,.92)" font-size="12" text-anchor="middle">${esc(ACEN_NAME)} plays in 421Thalamus only</text><text x="280" y="88" fill="rgba(255,255,255,.68)" font-size="10" text-anchor="middle">${typeof nbApi==='function'&&nbApi()?'Turn it on in View &gt; Play Through 421Thalamus. Until then it is silent.':'It plays in the Fortuan 4:2:1 desktop app. Here it is silent.'}</text>`;
  return s+'</svg>'}
/* C1's plain panel (C2 makes it complete: the emitter field, drag-to-aim, every tooltip) */
function as4Kn(I,k){const d=AS4.p[k];if(!d)return'';return ctl('kn','fx:acen:'+k,AS4.lab[k]||k,as4Spec(k),()=>I[k]??d[2],v=>{I[k]=v;changed(false)})}
function as4Sw(I,k){const L=AS4.lab[k]||k;if(k in AS4.sw)return`<button class="smtg as4sw${+I[k]?' on':''}" data-as4b="${k}" aria-pressed="${+I[k]?'true':'false'}">${esc(L)}</button>`;
  let O=as4Choices(k)||[];if(k==='iso')O=O.concat([['sample',I.buf&&typeof BUFS!=='undefined'&&BUFS.has(I.buf)?'Sample: '+(I.sname||'dropped'):'Sample (load one)'],['@load','Load a sample…']]);
  return`<label class="as4sel"><span>${esc(L)}</span><select data-as4s="${k}" aria-label="${esc(L)}">${O.map(([v,l])=>`<option value="${esc(v)}"${String(I[k])===String(v)?' selected':''}>${esc(l)}</option>`).join('')}</select></label>`}
function as4AimSel(I,k){const a=as4Aims(I,k),O=Object.keys(AS4.p).filter(x=>!/^(morph|level|voices|seed|tseed|asel|w1|w2|m[ahdsr]$|mamt|a[ahdsr]$)/.test(x));
  return`<div class="as4aim"><span>${esc(AS4.lab[k])}</span>${[0,1,2].map(i=>`<select data-as4a="${k}:${i}" aria-label="${esc(AS4.lab[k]+' '+(i+1))}"><option value="">none</option>${O.map(x=>`<option value="${x}"${a[i]===x?' selected':''}>${esc(AS4.lab[x]||x)}</option>`).join('')}</select>`).join('')}</div>`}
function as4Open(id){const F=UI.as4Fold||{};if(id in F)return F[id]!==false;return['mode','reactor','amps','global'].includes(id)}
function as4Sec(id,name,inner){const o=as4Open(id);return`<section class="as4sec${o?'':' as4f'}" data-as4sec="${id}"><button class="as4h" data-as4b="fold:${id}" aria-expanded="${o}">${esc(name)}</button>${o?`<div class="as4k">${inner}</div>`:''}</section>`}
function as4Panel(t,I){const K=a=>a.map(k=>as4Kn(I,k)).join(''),W=a=>`<div class="as4ws">${a.map(k=>as4Sw(I,k)).join('')}</div>`,m=I.mode||'Pulse';
  const mode=as4Sec('mode','Mode',`<div class="as4modes" role="group" aria-label="Mode">${AS4.modes.map(x=>`<button class="smtg${m===x?' on':''}" data-as4b="mode:${x}" aria-pressed="${m===x}">${x}</button>`).join('')}</div>`+
    K(['voices','glide','tune','fine','len','ticks','drift'])+W(['shot','mono','lsync','lnote']));
  const reac=as4Sec('reactor','Reactor',K(['charge','half','stab','fiss','fus','e115','ipos','sstart','ssize','ctrack','seed','cenv','ctime','sub','suboct'])+W(['iso','plock','subiso']));
  const amps=as4Sec('amps','Amplifiers',K(['a1','a1amt','lens','folds','a2','a2amt','lshape','lsize','lring','a3','a3amt','bsweep','btime','asel'])+W(['config','lfix','bpol']));
  const foc=as4Sec('focus','Focus and emitters',K(['focus','e1x','e1y','e2x','e2y','e3x','e3y'])+W(['fshape','belly']));
  const tx=as4Sec('tx','Transmission',`<label class="as4txt"><span>Text</span><input type="text" data-as4t="text" maxlength="${AS4.TEXTMAX}" value="${esc(I.text||'')}" placeholder="Type words to speak" aria-label="Transmission text" spellcheck="false" autocomplete="off"></label>`+
    K(['talk','lang','tongue','throat','tseed'])+W(['rand','tstep','tsync']));
  const ab=as4Sec('abd','Abduction',`<button class="smtg as4abd${+I.abd?' on':''}" data-as4b="abd" aria-pressed="${+I.abd?'true':'false'}">Abduct</button>`+K(['abdep','abtime','abwob','abrate','absnap'])+W(['abdir','absync','abnote','abhold','abmw']));
  const fld=as4Sec('field','Field',K(['space','shim','echo','efb'])+W(['enote']));
  const mot=as4Sec('motion','Motion',K(['w1rate','w1amt','w2rate','w2amt','ma','mh','md','ms','mr','mamt'])+W(['w1sync','w1shape','w2sync','w2shape'])+AS4.AIM.map(k=>as4AimSel(I,k)).join(''));
  const env=as4Sec('env','Envelope',K(['aa','ah','ad','as','ar']));
  const glob=as4Sec('global','Global',K(['level','morph'])+`<div class="as4ws"><button class="smtg" data-as4b="setb">Set B</button><button class="smtg" data-as4b="ab">A/B</button><button class="smtg" data-as4b="render" title="${esc(as4Eng())}">Render</button></div>`);
  return instShell(t,I,esc(ACEN_NAME),`<div class="as4d0">${as4Pic(I)}</div><div class="as4body">${mode}${reac}${amps}${foc}${tx}${ab}${fld}${mot}${env}${glob}</div>`,'as4d')}
function as4Dev(t,I){if(typeof IBCTX!=='undefined'&&IBCTX)return instShell(t,I,esc(ACEN_NAME),`<div class="as4d0">${as4Pic(I)}</div>`,'as4d');return as4Panel(t,I)}
/* Render arrives in C4 (as the Kick designer's) */
function as4Render(t){try{toast(as4Native()?ACEN_NAME+': Render arrives with a coming update.':ACEN_NAME+' plays in 421Thalamus only, so Render needs it on.')}catch(e){}return false}
try{if(typeof PRESETS==='object'&&!PRESETS.acen){
  PRESETS.acen={name:ACEN_NAME,cat:'Bass',desc:'The alien spaceship synth: a reactor of emissions, three amplifiers, a voice that speaks your text, the Abduction pull. Psy and drum and bass basses, ticks, zaps. Plays in 421Thalamus only.',gain:1,...as4Params('init'),ipk:'init'};
  IPRE.acen=[AS4.PRE,as4Params];
  LOGO.acen=['#63ccff','#0b1a2a','<path d="M6 30c4-9 12-13 18-13s14 4 18 13" stroke-width="2.4"/><path d="M14 30a10 8 0 0 1 20 0" stroke-width="2.2"/><path d="M10 34l6-4M38 34l-6-4M24 36v-6" stroke-width="2"/><circle cx="24" cy="10" r="2.6" fill="currentColor" stroke="none"/>','PROXIMA'];
  PZDEV.acen=as4Dev;DVIRULE.acen={open:true};
  {const g=IBG.find(x=>x[0]==='Bass & acid')||IBG.find(x=>x[2].includes('acid'));if(g&&!g[2].includes('acen')){const i=g[2].indexOf('acid');g[2].splice(i>=0?i+1:g[2].length,0,'acen')}IBWIDE.add('acen');PHAUTO.acen='bass'}
  try{NBA_INST.add('acen')}catch(e){}
  try{NI_SMPI.add('acen')}catch(e){}
  /* the web engine: silent, with one notice (421Thalamus plays it through the scene; the live keys go there when it is on) */
  {const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(as4OK(I)){if(c===ctx)as4WebNote();return}return _s.apply(this,arguments)}}
  {const _v=voiceOn;voiceOn=function(t,p,v){if(t&&as4OK(t.inst)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))){as4WebNote();return{off(){}}}return _v.apply(this,arguments)}}
  /* automation: every knob (and Abduct) of every Proxima Centauri track ('c:<track>:acen:<id>', as the panel's controls name them) */
  {const _pe=paEnum;paEnum=function(){const out=_pe.apply(this,arguments);try{const have=new Set(out.map(e=>e.id));
    for(const t of S.tracks){const I=t.inst;if(!as4OK(I))continue;for(const k of Object.keys(AS4.p).concat('abd')){const id='c:'+t.id+':acen:'+k;if(have.has(id))continue;
      const sp=k==='abd'?specSnap([0,1,0,'n'],1):as4Spec(k);out.push({id,label:t.name+' · '+ACEN_NAME+' · '+(AS4.lab[k]||k),owner:t,spec:sp,get:()=>I[k]??(k==='abd'?0:AS4.p[k][2]),set:v=>{I[k]=v}})}}}catch(e){}return out}}
  fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-as4b]');if(!b)return;const t=curT();if(!t||!as4OK(t.inst))return;const I=t.inst,[k,v]=b.dataset.as4b.split(':');
    if(k==='fold'){UI.as4Fold=UI.as4Fold||{};UI.as4Fold[v]=!as4Open(v);try{saveUI()}catch(e){}renderFx();return}
    if(k==='setb'){as4SetB(t);return}if(k==='render'){as4Render(t);return}if(k==='ab'){as4AB(t);return}
    if(k==='abd'){if(e.detail===0||+I.abhold){pushUndo();as4Abduct(t,!+I.abd)}return}  /* a mouse press holds it (pointerdown/up); a key or Hold toggles */
    pushUndo();if(k==='mode')I.mode=v;else I[k]=+I[k]?0:1;changed(false);renderFx()});
  fxin.addEventListener('pointerdown',e=>{const b=e.target.closest&&e.target.closest('[data-as4b="abd"]');if(!b||e.button!==0)return;const t=curT();if(!t||!as4OK(t.inst)||+t.inst.abhold)return;
    pushUndo();as4Abduct(t,1);const up=()=>{removeEventListener('pointerup',up,true);removeEventListener('pointercancel',up,true);as4Abduct(t,0)};addEventListener('pointerup',up,true);addEventListener('pointercancel',up,true)});
  fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('select[data-as4s],select[data-as4a]');if(!s)return;const t=curT();if(!t||!as4OK(t.inst))return;const I=t.inst;
    if(s.dataset.as4a){const[k,i]=s.dataset.as4a.split(':');pushUndo();as4SetAim(I,k,+i,s.value);changed(false);renderFx();return}
    const k=s.dataset.as4s;if(k==='iso'&&s.value==='@load'){s.value=I.iso;as4Load(t);return}if(k==='iso'&&s.value==='sample'&&!(I.buf&&typeof BUFS!=='undefined'&&BUFS.has(I.buf))){s.value=I.iso;as4Load(t);return}
    pushUndo();I[k]=k==='suboct'?+s.value:s.value;changed(false);renderFx()},true);
  /* the text: kept as typed (up to 200 letters), one undo step per visit, keys stay in the box */
  fxin.addEventListener('focusin',e=>{if(e.target.matches&&e.target.matches('input[data-as4t]')){try{pushUndo()}catch(err){}}});
  fxin.addEventListener('input',e=>{const x=e.target;if(!x.matches||!x.matches('input[data-as4t]'))return;const t=curT();if(!t||!as4OK(t.inst))return;t.inst.text=String(x.value).slice(0,AS4.TEXTMAX);changed(false)});
  fxin.addEventListener('keydown',e=>{if(e.target.matches&&e.target.matches('input[data-as4t]')){e.stopPropagation();if(e.key==='Enter'||e.key==='Escape')e.target.blur()}});
  XT_CMD_DYN.set('inst.acen.add',{id:'inst.acen.add',g:'fx',l:'Add a '+ACEN_NAME+' track (the alien spaceship synth)',run:()=>as4Add()});
  XT_CMD_DYN.set('inst.acen.setB',{id:'inst.acen.setB',g:'fx',l:ACEN_NAME+': store the knobs as state B',run:()=>as4SetB(as4Cur())});
  XT_CMD_DYN.set('inst.acen.ab',{id:'inst.acen.ab',g:'fx',l:ACEN_NAME+': jump between A and B',run:()=>as4AB(as4Cur())});
  XT_CMD_DYN.set('inst.acen.abduct',{id:'inst.acen.abduct',g:'fx',l:ACEN_NAME+': start or stop the Abduction pull',run:()=>{const t=as4Cur();return t?as4Abduct(t,!+t.inst.abd):false}});
  XT_CMD_DYN.set('inst.acen.loadSample',{id:'inst.acen.loadSample',g:'fx',l:ACEN_NAME+': load a sample as the isotope',run:()=>{const t=as4Cur();if(t)as4Load(t);return!!t}});XT_CMD.n=-1;
}}catch(e){console.warn('Fortuan 4:2:1 '+ACEN_NAME,e)}
{const st=document.createElement('style');st.textContent=`.as4d .as4d0{padding:2px 0}.as4d .as4pic{display:block;width:300px;max-width:100%;height:auto}
.as4d .as4body,#fxin .as4d .dfv>div.as4body{display:flex;flex-direction:row;align-items:stretch;gap:0}#fxin .as4d .dfv>div.as4d0{justify-content:center;width:300px;flex:none}
.as4d .as4body>section{flex:none;display:flex;flex-direction:column;padding:0 8px;min-width:0;box-shadow:inset 1px 0 0 color-mix(in srgb,currentColor 14%,transparent)}
.as4d .as4body>section:first-child{box-shadow:none;padding-left:2px}
.as4d .as4h{height:18px;min-height:18px;padding:0 2px;border:0;background:none;text-align:left;font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 76%,transparent);white-space:nowrap;display:block;cursor:pointer}
.as4d .as4h:hover{color:inherit}.as4d .as4h::before{content:'';display:inline-block;width:0;height:0;margin:0 5px 1px 0;border:3.5px solid transparent;border-top:4.5px solid currentColor;border-bottom:0;vertical-align:middle}
.as4d .as4f{padding:0 2px!important}.as4d .as4f>.as4h{writing-mode:vertical-rl;height:auto;min-height:0;flex:1;width:18px;text-align:start;padding:4px 0}
.as4d .as4f>.as4h::before{border:3.5px solid transparent;border-left:4.5px solid currentColor;border-right:0;margin:0 0 5px 0}
.as4d .as4k{display:grid;grid-template-rows:repeat(3,auto);grid-auto-flow:column;grid-auto-columns:max-content;gap:3px 4px;align-content:start}.as4d .as4k>.kn{margin:0!important}
.as4d .as4ws,.as4d .as4aim{grid-row:1/-1;display:grid;grid-template-rows:repeat(4,auto);grid-auto-flow:column;grid-auto-columns:minmax(84px,112px);gap:3px 6px;padding-top:2px;align-content:start}
.as4d .as4aim{grid-template-rows:auto repeat(3,auto)}.as4d .as4aim>span{font-size:10px;color:color-mix(in srgb,currentColor 76%,transparent);white-space:nowrap}
.as4d .as4sel{display:flex;flex-direction:column;align-items:stretch;gap:1px;font-size:10px;color:color-mix(in srgb,currentColor 76%,transparent);white-space:nowrap;margin:0}
.as4d select{height:22px;font-size:11px;padding:0 4px;width:100%}.as4d .as4ws>.smtg{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}
.as4d .as4modes{grid-row:1/-1;display:grid;grid-template-columns:repeat(2,64px);gap:4px;align-content:start;padding-top:2px}.as4d .as4modes .smtg{height:26px;font-size:12px;font-weight:600;padding:0 4px;margin:0}
.as4d .as4txt{grid-row:1/-1;display:flex;flex-direction:column;gap:2px;font-size:10px;color:color-mix(in srgb,currentColor 76%,transparent);width:170px;padding-top:2px}
.as4d .as4txt input{height:24px;font-size:12px;padding:0 6px;width:100%;box-sizing:border-box}
.as4d .as4abd{grid-row:1/-1;align-self:start;width:76px;height:52px;font-size:12px;font-weight:600;margin:2px 0 0;touch-action:none}
.as4d .as4eng{grid-row:1/-1;margin:0;font-size:11px;line-height:1.3;max-width:150px;white-space:normal;padding-top:2px}
/* the frame's preset bar floats over the top right corner: the last column starts below it */
.as4d [data-as4sec="global"] .as4ws{padding-top:32px}
.as4d .smtg.on{background:#63ccff;color:#04121c;border-color:#63ccff}`;document.head.appendChild(st)}
/* ===== end task AS4 C1 ===== */
