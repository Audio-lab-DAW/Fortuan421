/* ===== task CX-U1 (Ilja, 15 Dec 2026: "build the whole Cortex device"): the page side of Cortex ('cortex'), the neural instrument and effect.
   Contract docs/cortex-device.md, plan docs/cortex-plan.md, panel notes docs/cortex-panel.md. It reuses the physical family's panel kit
   (task PHY3: phyReg for the effect on audio tracks, phiReg for the instrument on MIDI tracks, phiPanel/phiTick for the tabbed panel and the
   cached display), so it adds no loop, timer, canvas or light of its own (docs/perf/cpu-rules.md). The engine (tasks CX-E1 to CX-E4, 421Thalamus 1.50 to 1.53)
   plays it; where it is missing (the web build, an old app) the panel says so on the picture and in a toast, the sound is silent, nothing is faked. When the engine answers
   'caps' with {cortex:true} the notice goes away by itself; CRX_HOOKS is the interface for it (ready, setModels, store, report).
   Instrument values live on t.inst (preset 'cortex', controls 'fx:cx:<id>', automation 'c:<track>:cx:<id>'); as an effect the device
   'cortex' (src Audio). Models are named by id in ma/mb/mc/md ('none' = empty); a model that is not shipped sits in S.crxModels
   (saved with the project, so a project reopens with everything). Off switch: UI.crxOn=false (plain display). ===== */
const CRX={caps:null,cap:null,busy:false,toastAt:-1e9,err:0};
const CRX_HOOKS=window.CRX_HOOKS||{};window.CRX_HOOKS=CRX_HOOKS;
/* the model list: [id, name, group]; the engine thread replaces it from the models folder with CRX_HOOKS.setModels(list) */
const CRXLIST=[['proxima-beam','Proxima beam','Our devices'],['psy-bass','Psy bass','Our devices'],['base','Base (all starter sounds)','Shipped'],
  /* task CX-U2: the v2 models of 421Thalamus 1.52 (wavetable, shaper, room, performer): same instruments, a wider and quieter top end */
  ['proxima-beam-v2','Proxima beam v2','Our devices'],['psy-bass-v2','Psy bass v2','Our devices'],['base-v2','Base v2 (all starter sounds)','Shipped']];
const CRXOPT=[];
function crxModels(){const o=CRXLIST.map(m=>({id:m[0],name:m[1]+(CRX.cap&&!CRX.cap.cortexV2&&/-v2$/.test(m[0])?' (needs a newer engine)':''),g:m[2]}));try{const M=S&&S.crxModels;if(M)for(const id in M)if(!o.some(x=>x.id===id))o.push({id,name:M[id].name||id,g:M[id].g||'Mine'})}catch(e){}return o}
function crxSync(){const o=crxModels();CRXOPT.length=0;CRXOPT.push(['none','None']);for(const m of o)CRXOPT.push([m.id,m.g+' · '+m.name])}
function crxName(id){if(!id||id==='none')return'';const m=crxModels().find(x=>x.id===id);return m?m.name:String(id)}
/* is the engine there? one 'caps' question per time the engine comes on; true only when it says cortex */
function crxReady(){try{if(UI.crxEng===true)return true;if(!(typeof NBE==='object'&&NBE.on)){CRX.caps=null;CRX.cap=null;return false}if(CRX.caps!==null||CRX.busy)return CRX.caps===true;
  const A=nbApi();if(!A||!A.cmd)return false;CRX.busy=true;Promise.resolve().then(()=>A.cmd('caps')).then(r=>{CRX.caps=!!(r&&r.ok&&r.cortex);CRX.cap=CRX.caps?{cortex:true,cortexIn:!!r.cortexIn,cortexV2:!!r.cortexV2,cortexBody:!!r.cortexBody}:null}).catch(()=>{CRX.caps=false}).finally(()=>{CRX.busy=false;try{renderFx()}catch(e){}})}catch(e){}
  return false}
CRX_HOOKS.ready=crxReady;
CRX_HOOKS.caps=()=>CRX.cap;
CRX_HOOKS.models=crxModels;
CRX_HOOKS.setModels=list=>{if(!Array.isArray(list))return;CRXLIST.length=0;for(const m of list)if(m&&m.id)CRXLIST.push([String(m.id),String(m.name||m.id),String(m.g||m.group||'Shipped')]);crxSync();try{renderFx()}catch(e){}};
/* a model that belongs to the project (a trained one, or one from another machine): kept in S.crxModels with its header, bytes optional */
CRX_HOOKS.store=(id,meta)=>{if(!id)return false;S.crxModels=S.crxModels||{};S.crxModels[id]=Object.assign({},S.crxModels[id],meta||{});crxSync();return true};
CRX_HOOKS.report=null;
const CRXLAT={Live:'Live: about 9 ms at 400 Hz, 14 ms at 200 Hz',Studio:'Studio: about 50 ms, steadier pitch'};
crxSync();
{const _f=fmt;fmt=function(v,u){return u==='cx:hz'?v.toFixed(1)+' Hz':u==='cx:oct'?(v>0?'+':'')+Math.round(v)+' oct':_f(v,u)}}
PHYK.INT.add('oct');PHYK.INT.add('hcount');
const CRXS={p:{morph:[0,100,0,'%'],oct:[-3,3,0,'cx:oct'],tune:[-12,12,0,'st'],breath:[-24,12,0,'dB'],tone:[-100,100,0,'%'],body:[0,100,0,'%'],room:[0,100,25,'%'],mix:[0,100,100,'%'],level:[-60,12,0,'dB'],
  gate:[-80,-20,-55,'dB'],snap:[0,100,0,'%'],glide:[0,500,0,'ms'],dyn:[0,200,100,'%'],fshift:[-24,24,0,'dB'],
  vib:[0,200,100,'%'],vrate:[3,8,5.5,'cx:hz'],scoop:[0,200,100,'%'],human:[0,100,50,'%'],voices:[1,8,4,'n'],
  mapx:[0,100,0,'%'],mapy:[0,100,0,'%'],
  lh:[-90,6,0,'ph:off'],ln:[-90,6,0,'ph:off'],lw:[-90,6,0,'ph:off'],ls:[-90,6,0,'ph:off'],hcount:[8,64,64,'n'],oddeven:[-100,100,0,'%'],wpos:[-100,100,0,'%'],sdrive:[-12,24,0,'dB'],
  bdec:[.05,10,1.5,'ph:s',1],bbright:[0,100,50,'%'],rsize:[25,400,100,'%']},
  lab:{morph:'Morph',oct:'Octave',tune:'Tune',breath:'Breath',tone:'Brightness',body:'Body',room:'Room',mix:'Mix',level:'Level',gate:'Sensitivity',snap:'Snap to key',glide:'Glide',dyn:'Dynamics',fshift:'Loudness shift',
    vib:'Vibrato',vrate:'Rate',scoop:'Scoop',human:'Humanize',voices:'Voices',mapx:'Map X',mapy:'Map Y',lh:'Harmonic',ln:'Noise',lw:'Wavetable',ls:'Shaper',hcount:'Harmonics',oddeven:'Odd / even',wpos:'Wave offset',sdrive:'Shaper drive',
    bdec:'Body decay',bbright:'Body brightness',rsize:'Room size'},
  tip:{ma:'Model A: the trained network that turns pitch and loudness into tone. Our devices are rendered by Fortuan itself, so there is no licence question.',mb:'Model B: a second model to blend with A (None = only A). Blending mixes what the models decide, not the audio, so a half A, half B note is one sound.',
    morph:'Morph: from Model A (0) to Model B (100).',oct:'Octave: moves the note up or down in whole octaves before the model hears it.',tune:'Tune: moves the note in semitones.',
    breath:'Breath: the level of the noise layer (air, bow scrape, consonants) against the tone.',tone:'Brightness: tilts the harmonics toward the highs or the lows.',body:'Body: how much of a string or struck body rings along with the sound.',room:'Room: how much of the short room the model learned you hear.',
    mix:'Mix: dry against Cortex (effect on an audio track).',level:'Level: the output level.',src:'Input: what gives Cortex its pitch and loudness. Audio is the sound on this track (or a microphone), MIDI is the notes, Sidechain is another track.',
    lat:'Latency: Live follows your playing with as little delay as the note allows (a tracker needs about two periods of the note); Studio waits 40 ms for a steadier pitch and reports its delay to the song.',
    low:'Low notes: lets Live also follow notes under about 150 Hz (bass). That costs up to 29 ms at 80 Hz, so it is off by default and Live stays under about 15 ms.',
    gate:'Sensitivity: below this level the input counts as silence.',snap:'Snap to key: pulls the pitch toward the song\'s scale.',glide:'Glide: smooths the pitch over this time.',dyn:'Dynamics: scales the loudness curve (below 100 % is flatter).',
    fshift:'Loudness shift: plays the model as if softer or louder, which changes the tone and not only the level.',vib:'Vibrato: how much vibrato grows on long notes.',vrate:'Rate: the vibrato speed.',scoop:'Scoop: how far notes slide up into their pitch.',
    human:'Humanize: small random changes in timing and pitch, like a player.',voices:'Voices: how many notes can sound at once (up to 8).',mc:'Model C: a third model on the map.',md:'Model D: a fourth model on the map.',
    mapx:'Map X: where the blend dot sits across the map of four models.',mapy:'Map Y: where the blend dot sits down the map of four models.',lh:'Harmonic layer level.',ln:'Noise layer level.',lw:'Wavetable layer level.',ls:'Shaper layer level.',
    hcount:'Harmonics: how many partials the harmonic layer uses (fewer is lighter on the computer).',oddeven:'Odd / even: favours the odd or the even harmonics.',wpos:'Wave offset: moves through the model\'s learned waves.',sdrive:'Shaper drive: how hard the waveshaper is pushed.',
    btype:'Body type: what rings along with the sound: a string, a bar, a bell, a glass or a plate.',bdec:'Body decay: how long the body rings.',bbright:'Body brightness.',rsize:'Room size: scales the learned room.'}};
/* task CX-U2: parameters that cannot act (the engine lacks the layer, or the chosen model has none) are shown dimmed, never hidden */
function crxV2(id){id=String(id||'');if(!id||id==='none')return null;if(/-v2(-light)?$/.test(id))return true;if(/^(proxima-beam|psy-bass|base)(-light)?$/.test(id))return false;return null}
function crxDimSet(p){p=p||{};const s=new Set(),c=CRX.cap,add=(...a)=>a.forEach(k=>s.add(k));
  if(c){if(!c.cortexIn)add('gate','snap','glide','lat','low');if(!c.cortexV2)add('lw','ls','wpos','sdrive','mapx','mapy','mc','md');if(!c.cortexBody)add('body','bdec','bbright','btype','room','rsize')}
  const ids=[p.ma,p.mb,p.mc,p.md].filter(i=>i&&i!=='none');if(ids.length&&ids.every(i=>crxV2(i)===false))add('lw','ls','wpos','sdrive');if(crxV2(p.ma)===false)add('room','rsize');return s}
const CRXR={type:'cortex',pfx:'cx',name:'Cortex',cat:'Pitch & voice',vw:640,grp:['Pitch & voice','#ff7ab6'],
  desc:'A small trained network that turns pitch and loudness into the sound of an instrument. Sing, hum or play into it, or play it from notes',
  hint:'Plays in 421Thalamus (the desktop app) · Model picks the instrument, Input where the pitch comes from',
  logo:['#ff7ab6','#2a0f1d','<circle cx="12" cy="14" r="3.2" stroke-width="2"/><circle cx="12" cy="34" r="3.2" stroke-width="2"/><circle cx="24" cy="24" r="3.6" stroke-width="2"/><circle cx="36" cy="14" r="3.2" stroke-width="2"/><circle cx="36" cy="34" r="3.2" stroke-width="2"/><path d="M15 15.5L21 22M15 32.5L21 26M27 22L33 15.5M27 26L33 32.5" stroke-width="1.8"/>','CORTEX'],
  icon:'<circle cx="5" cy="7" r="1.8"/><circle cx="5" cy="17" r="1.8"/><circle cx="12" cy="12" r="2"/><circle cx="19" cy="7" r="1.8"/><circle cx="19" cy="17" r="1.8"/><path d="M6.5 8l4 3M6.5 16l4-3M13.5 11l4-3M13.5 13l4 3"/>',
  p:CRXS.p,lab:CRXS.lab,init:{src:'MIDI',ma:'proxima-beam',mb:'none',mc:'none',md:'none',lat:'Live',low:'Off',btype:'String'},
  sel:[['ma','Model A',CRXOPT],['mb','Model B',CRXOPT],['mc','Model C',CRXOPT],['md','Model D',CRXOPT],['src','Input',[['MIDI','MIDI'],['Audio','Audio (microphone or track)'],['Sidechain','Sidechain']]],
    ['lat','Latency',[['Live','Live'],['Studio','Studio']]],['low','Low notes',[['Off','Off'],['On','On']]],['btype','Body type',['String','Bar','Bell','Glass','Plate']]],
  gI:[['mix','level'],['src']],glob:[['mix','level'],['src']],
  sec:[['Model',['morph'],['ma','mb']],['Pitch',['oct','tune'],[]],['Tone',['breath','tone','body','room'],[]],
    ['Tracking',['gate','snap','glide'],['lat','low']],['Loudness',['dyn','fshift'],[]],
    ['Performer',['vib','vrate','scoop','human'],[]],['Voices',['voices'],[]],
    ['Layers',['lh','ln','lw','ls'],[]],['Harmonics',['hcount','oddeven'],[]],['Wave and shaper',['wpos','sdrive'],[]],['Body',['bdec','bbright'],['btype']],['Space',['rsize'],[]],
    ['Map',['mapx','mapy'],['mc','md']],['Train',[],[]]],
  tabs:[['Sound',[['Model'],['Pitch','Tone'],['glob']],'Which instrument it is, and its pitch and tone'],['Input',[['Tracking'],['Loudness']],'Where the pitch and loudness come from, and how fast it follows'],
    ['Performer',[['Performer'],['Voices']],'How notes get human: vibrato, scoops and the number of voices'],['Layers',[['Layers','Harmonics'],['Wave and shaper','Space'],['Body']],'The parts the sound is built from, the body and the room'],
    ['Map',[['Map']],'Blend up to four models on a map'],['Train',[['Train']],'Make a model from your own recordings']],
  fold0:['Performer','Voices','Layers','Harmonics','Wave and shaper','Body','Space','Map','Train'],tip:CRXS.tip,short:{},
  pre:[{name:'Proxima beam',note:'The Proxima Centauri beam voice: a clean, glassy lead.',values:{ma:'proxima-beam',mb:'none'}},{name:'Psy bass',note:'Psy bass, an octave lower: a rolling bass.',values:{ma:'psy-bass',mb:'none',oct:-1}},
    {name:'Beam to bass',note:'Half the beam, half the bass in one sound.',values:{ma:'proxima-beam',mb:'psy-bass',morph:50}},{name:'Base model',note:'The base model all the others start from.',values:{ma:'base',mb:'none'}},
    {name:'Proxima beam v2',note:'The v2 beam: wavetable, shaper, room and a performer that plays vibrato and scoops.',values:{ma:'proxima-beam-v2',mb:'none',room:35}},{name:'Psy bass v2',note:'The v2 Psy bass an octave lower, with its room.',values:{ma:'psy-bass-v2',mb:'none',oct:-1,room:25}}],
  defNote:'The Proxima beam model, played from notes.',rep:64,
  key:I=>crxKey(I),paint:crxPaint};
function crxKey(p){p=p||{};return[p.ma,p.mb,p.mc,p.md,p.morph,p.mapx,p.mapy,p.src,p.lat,p.low,crxReady()?1:0,CRXOPT.length,UI.crxOn===false?0:1].join(',')}
/* the display: the model map (up to four models, the blend dot), a small network and a read-out row; drawn only when a shown value changed */
function crxPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',pk='#ff7ab6',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');if(UI.crxOn===false)return;
  const ready=crxReady(),mw=Math.round(w*.62),top=24,bot=h-(ready?40:44),mh=bot-top,mx=10,my=top;
  /* the map field: faint grid, a contour ring around each model */
  g.save();g.strokeStyle=ink;g.globalAlpha=.16;g.lineWidth=1;g.strokeRect(mx+.5,my+.5,mw-20,mh);
  for(let i=1;i<4;i++){const x=mx+(mw-20)*i/4,y=my+mh*i/4;g.beginPath();g.moveTo(x,my);g.lineTo(x,my+mh);g.moveTo(mx,y);g.lineTo(mx+mw-20,y);g.stroke()}g.restore();
  const Wd=mw-20,pos=[[0,0],[1,0],[0,1],[1,1]],ids=[p.ma,p.mb,p.mc,p.md],act=[];
  for(let i=0;i<4;i++){const id=ids[i];if(!id||id==='none')continue;const X=mx+8+(Wd-16)*pos[i][0],Y=my+10+(mh-20)*pos[i][1];act.push([X,Y,id,i])}
  g.save();for(const[X,Y,id,i]of act){for(let r=1;r<=3;r++){g.globalAlpha=.22/r;g.strokeStyle=pk;g.beginPath();g.arc(X,Y,6+r*9,0,2*PI);g.stroke()}
    g.globalAlpha=.95;g.fillStyle=pk;g.beginPath();g.arc(X,Y,4,0,2*PI);g.fill();const nm=crxName(id);txt(g,'ABCD'[i]+' '+(nm.length>16?nm.slice(0,15)+'…':nm),X+(pos[i][0]?-8:8),Y+(pos[i][1]?-9:15),ink,9,pos[i][0]?'right':'left')}g.restore();
  /* the blend dot: Morph between A and B on the top edge, or Map X/Y when a third or fourth model is on the map */
  const four=(p.mc&&p.mc!=='none')||(p.md&&p.md!=='none');let bx,by;
  if(four){bx=mx+8+(Wd-16)*(+p.mapx||0)/100;by=my+10+(mh-20)*(+p.mapy||0)/100}else{bx=mx+8+(Wd-16)*(+p.morph||0)/100;by=my+10}
  if(act.length){g.save();g.globalAlpha=.9;g.strokeStyle=un;g.lineWidth=1.5;g.beginPath();g.arc(bx,by,7,0,2*PI);g.stroke();g.fillStyle=un;g.beginPath();g.arc(bx,by,2.5,0,2*PI);g.fill();g.restore()}
  /* the network: 3 layers of dots and the lines between them, dim until the engine lights them */
  const nx=mw+14,nw=w-nx-12,L3=[4,6,4],dots=[];g.save();
  for(let l=0;l<3;l++){const col=[];for(let i=0;i<L3[l];i++)col.push([nx+nw*l/2,my+10+(mh-20)*(i+.5)/L3[l]]);dots.push(col)}
  g.globalAlpha=.14;g.strokeStyle=ink;for(let l=0;l<2;l++)for(const a of dots[l])for(const b of dots[l+1]){g.beginPath();g.moveTo(a[0],a[1]);g.lineTo(b[0],b[1]);g.stroke()}
  g.globalAlpha=ready?.9:.35;g.fillStyle=ready?pk:ink;for(const c of dots)for(const d of c){g.beginPath();g.arc(d[0],d[1],2.6,0,2*PI);g.fill()}g.restore();
  const src=p.src||'MIDI',lat=src==='MIDI'?'none (MIDI)':(p.lat==='Studio'?'about 50 ms':(p.low==='On'?'9 to 29 ms':'9 to 15 ms'));
  txt(g,'Cortex · '+(act.length?act.map(a=>crxName(a[2])).join(' + '):'no model'),10,14,ink,10);txt(g,'Input '+src,w-10,14,mut,9,'right');
  txt(g,'f0 —   loudness —',10,h-(ready?14:30),mut,9);txt(g,'delay '+lat,w-10,h-(ready?14:30),mut,9,'right');
  if(!ready){g.fillStyle='rgba(7,8,12,.78)';g.fillRect(0,h-26,w,26);txt(g,'Cortex plays in 421Thalamus only: no sound here',w/2,h-14,'rgba(255,255,255,.9)',10.5,'center');txt(g,'The panel and its values are saved with the project.',w/2,h-4,'rgba(255,255,255,.6)',8.5,'center')}}
/* the panel shows the web side as "playing" (it is silent on purpose) so the physical kit adds no second notice; the notice is Cortex's own */
{const _f=fweIs;fweIs=function(ty){return ty==='cortex'||_f.apply(this,arguments)}}
/* model menus: groups (Our devices / Shipped / Mine); a model that is not installed stays selectable so a project keeps its choice */
{const _s=phiSel;phiSel=function(r,I,k){if(!r||r.type!=='cortex'||!/^m[abcd]$/.test(k))return _s.apply(this,arguments);
  const s=r.sel.find(x=>x[0]===k),cur=String(I[k]==null?'none':I[k]),G=new Map(),all=crxModels();let h='<option value="none"'+(cur==='none'?' selected':'')+'>None</option>';
  for(const m of all){if(!G.has(m.g))G.set(m.g,[]);G.get(m.g).push(m)}
  for(const[g,L]of G)h+='<optgroup label="'+esc(g)+'">'+L.map(m=>'<option value="'+esc(m.id)+'"'+(cur===m.id?' selected':'')+'>'+esc(m.name)+'</option>').join('')+'</optgroup>';
  if(cur!=='none'&&!all.some(m=>m.id===cur))h+='<option value="'+esc(cur)+'" selected>'+esc(cur)+' (not installed)</option>';
  return'<label class="phisel" data-bk="'+k+'" title="'+esc(r.tip[k]||'')+'"><span>'+esc(s[1])+'</span><select data-phs="'+k+'" aria-label="'+esc(s[1])+'">'+h+'</select></label>'}}
/* the Train page: a shell until the training helper exists (task CX-L3/CX-U3); nothing here is active */
{const _p=phiPanel;phiPanel=function(r,t,I){const h=_p.apply(this,arguments);if(!r||r.type!=='cortex')return h;
  const tr='<section class="phis crxtr" data-ps="Train"><span class="phih">Train your own model</span><div class="crxtb"><div class="crxdz">Drop 5 to 15 minutes of one instrument here, one voice at a time</div>'
    +'<div class="crxst"><b>Not available yet.</b> The training helper comes in a later build. Models you make will appear under Mine in the model menus and are saved with the project.</div>'
    +'<div class="crxrw"><select disabled aria-label="Start from"><option>Start from: Base model</option></select><button type="button" disabled>Train</button><button type="button" disabled>Listen now</button></div><div class="crxpb"><i></i></div></div></section>';
  let o=h.replace(/<section class="phis" data-ps="Train">[\s\S]*?<\/section>/,tr);
  for(const k of crxDimSet(I))o=o.replace('<div class="kn" data-c="fx:cx:'+k+'"','<div class="kn phoff" data-c="fx:cx:'+k+'"').replace('<label class="phisel" data-bk="'+k+'"','<label class="phisel phoff" data-bk="'+k+'"');
  return o}}
/* register: the effect (audio tracks), then the instrument (MIDI tracks); the instrument goes in the browser's Voice group, not Physical */
try{if(typeof ND==='function'&&!FXDEF.cortex){
  const R=CRXR,effPre=R.pre.map(q=>({name:q.name,note:q.note,values:Object.assign({src:'Audio'},q.values)}));
  phyReg(Object.assign({},R,{init:Object.assign({},R.init,{src:'Audio'}),pre:effPre,defNote:'The Proxima beam model, following the sound on this track.',
    sec:R.sec.filter(s=>s[0]!=='Train'),fold0:R.fold0.filter(n=>n!=='Train'),
    vis:(p,q)=>{const m=p.src==='MIDI',D=crxDimSet(p);for(const k of['gate','snap','glide','dyn','fshift','lat','low']){const e=q(k);if(e)e.classList.toggle('phoff',m||D.has(k))}for(const k of['vib','vrate','scoop','human','voices']){const e=q(k);if(e)e.classList.toggle('phoff',!m)}
      for(const k of D)if(!['gate','snap','glide','dyn','fshift','lat','low'].includes(k)){const e=q(k);if(e)e.classList.add('phoff')}},
    key:f=>crxKey(f.p||{})+'|'+((f.p||{}).mix),paint:R.paint}));
  phiReg(R);
  try{PRESETS.cortex.cat='Voice';PRESETS.cortex.desc=R.desc+'. Plays in 421Thalamus (the desktop app).';
    const P=IBG.find(x=>x[0]==='Physical');if(P)P[2]=P[2].filter(x=>x!=='cortex');let V=IBG.find(x=>x[0]==='Voice');if(!V){V=['Voice',typeof VXSAC==='string'?VXSAC:'#ff7ab6',[]];IBG.push(V)}if(!V[2].includes('cortex'))V[2].push('cortex')}catch(e){console.warn('task CX-U1 browser',e)}
  Object.defineProperty(FXDESC,'cortex',{get:()=>R.desc+'. '+(crxReady()?'Plays in 421Thalamus.':'Plays in 421Thalamus only (the desktop app, View > Play Through 421Thalamus).'),enumerable:true,configurable:true});
}}catch(e){console.warn('Fortuan Cortex',e)}
/* no sound and no pretending: notes, the preview button and Render say the engine is not ready (once in 8 s) */
function crxSay(){const now=performance.now();if(now-CRX.toastAt<8000)return;CRX.toastAt=now;try{toast('Cortex plays in 421Thalamus only (the desktop app, View > Play Through 421Thalamus), so there is no sound here.')}catch(e){}}
{const _v=voiceOn;voiceOn=function(t,p,v){if(t&&phiOK(t.inst,'cortex')&&!crxReady()){crxSay();return{off(){}}}return _v.apply(this,arguments)}}
fxin.addEventListener('pointerdown',e=>{const b=e.target.closest&&e.target.closest('.phid [data-ip="play"]');if(!b||e.button)return;const t=curT();if(!t||!phiOK(t.inst,'cortex'))return;e.preventDefault();e.stopPropagation();
  if(!crxReady()){crxSay();return}let h=null;try{h=voiceOn(t,60,.85)}catch(x){}const off=()=>{try{h&&h.off&&h.off()}catch(x){}};b.classList.add('on');const up=()=>{b.classList.remove('on');setTimeout(off,300);removeEventListener('pointerup',up);removeEventListener('pointercancel',up)};addEventListener('pointerup',up);addEventListener('pointercancel',up)},true);
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.phid [data-ip="play"],.phid [data-phb="render"]');if(!b)return;const t=curT();if(!t||!phiOK(t.inst,'cortex'))return;if(b.dataset.ip==='play'){e.stopPropagation();e.preventDefault();return}
  if(!crxReady()){e.stopPropagation();e.preventDefault();crxSay()}},true);
{const st=document.createElement('style');st.textContent=`.phid .crxtr{min-width:300px}.phid .crxtb{display:flex;flex-direction:column;gap:6px;padding-top:2px;max-width:420px}
.phid .crxdz{border:1px dashed color-mix(in srgb,currentColor 28%,transparent);border-radius:7px;padding:12px 10px;font-size:10.5px;text-align:center;color:color-mix(in srgb,currentColor 55%,transparent)}
.phid .crxst{font-size:10.5px;line-height:1.35;color:color-mix(in srgb,currentColor 72%,transparent)}.phid .crxst b{color:#ff9fcf}
.phid .crxrw{display:flex;gap:6px;align-items:center}.phid .crxrw select{height:20px;font-size:11px;flex:1;min-width:0}.phid .crxrw button{height:22px;min-height:22px;font-size:11px;padding:0 10px;margin:0;opacity:.45}
.phid .crxpb{height:4px;border-radius:2px;background:color-mix(in srgb,currentColor 12%,transparent)}.phid .crxpb>i{display:block;width:0;height:100%}
.phid .phitabs>button.on{background:color-mix(in srgb,#ff7ab6 18%,transparent);border-color:color-mix(in srgb,#ff7ab6 60%,transparent);color:#ffb3d9}
.phid .phiglob>.phih{color:#ff7ab6}.phid .phik>.phoff,.phid .phisel.phoff{opacity:.38}`;document.head.appendChild(st)}
/* ===== end task CX-U1 ===== */
