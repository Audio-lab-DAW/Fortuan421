/* ===== task QS3 Q1: Quasar ('quasar'), the page side of the black hole instrument that plays only in 421Thalamus (engine: task QS2,
   native/instruments/quasar.cpp). The contract is docs/quasar-instrument.md, section 4: Quasar's own ids, and the Black Hole effect's
   ids (docs/black-hole-device.md section 4, read from BH4.p, BH4.lab and BH4.init, never copied) for the hole's sections.
   Every value lives on t.inst and reaches 421Thalamus through nbScene as it is (niSmpInst passes it on); the web engine makes no
   sound for it and says so. Knobs are 'fx:qs:<id>' controls: automation lanes 'c:<track>:qs:<id>' (NBA_INST gets 'qs') and
   device ids device.inst.quasar.<id>. Q1: the entry, every parameter, presets to start from, the commands, a still picture.
   Q2 lays the panel out (Fate first, the generators, the hole's foldable sections), Q3 draws the display from the report,
   Q4 the presets of docs/quasar-presets.json, Render and the preview key. Top-level names start with qs. ===== */
const QS={
  /* Quasar's own numeric knobs: [min, max, default, unit, log] (section 4 of the contract) */
  p:{voices:[1,8,4,'n'],glide:[0,2000,0,'ms'],tune:[-36,36,0,'st'],fine:[-100,100,0,'ct'],
    bin:[-90,0,-6,'bh:off'],btime:[.05,16,.8,'s',1],bratio:[.05,1,.8,'qs:x'],bstart:[.5,8,3,'qs:below'],becc:[0,90,0,'%'],btilt:[0,90,30,'qs:deg'],bharm:[0,100,20,'%'],bwave:[0,100,0,'%'],bcurve:[0,100,0,'%'],
    rng:[-90,0,-6,'bh:off'],rspin:[0,.998,.7,'qs:spin'],rmodes:[1,4,2,'n'],rover:[0,100,30,'%'],rstrike:[0,100,60,'%'],rlen:[25,1600,100,'%',1],
    drn:[-90,0,-90,'bh:off'],dripple:[1,12,4,'n'],dscan:[0,100,30,'%'],dmoan:[0,100,40,'%'],dcav:[0,100,20,'%'],doct:[-3,3,0,'qs:oct'],
    dsk:[-90,0,-90,'bh:off'],din:[1,6,1,'qs:r'],dout:[2,40,12,'qs:r',1],dheat:[0,100,60,'%'],dflick:[0,100,20,'%'],dfrate:[.1,30,6,'qs:hz',1],dfifth:[0,100,0,'%'],dspots:[0,6,0,'n'],dvisc:[0,100,50,'%'],
    mat:[-90,0,-90,'bh:off'],mpos:[0,100,0,'%'],mwarp:[0,100,0,'%'],msub:[-90,0,-90,'bh:off'],mnoise:[-90,0,-90,'bh:off'],mcut:[20,20000,20000,'Hz',1],mres:[0,100,0,'%'],
    msun:[1,1e8,65,'qs:sun',1]},
  lab:{voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine',bin:'Binary',btime:'Spiral time',bratio:'Ratio',bstart:'Start',becc:'Eccentric',btilt:'Tilt',bharm:'Harmonics',bwave:'Wave',bcurve:'Curve',
    rng:'Ring',rspin:'Hole spin',rmodes:'Modes',rover:'Overtones',rstrike:'Strike',rlen:'Length',drn:'Drone',dripple:'Ripples',dscan:'Scan',dmoan:'Moan',dcav:'Cavities',doct:'Octave',
    dsk:'Disk',din:'Inner edge',dout:'Outer edge',dheat:'Heat',dflick:'Flicker',dfrate:'Flicker rate',dfifth:'Fifth',dspots:'Hot spots',dvisc:'Viscosity',
    mat:'Matter',mpos:'Position',mwarp:'Warp',msub:'Sub',mnoise:'Noise',mcut:'Cutoff',mres:'Resonance',msun:'Solar masses'},
  INT:new Set(['voices','tune','rmodes','dripple','doct','dspots']),
  fates:['Collapse','Orbit','Merge','Flyby','Drone','Event'],events:['Merge','Tidal disruption','Flare','Jet','Evaporation'],
  /* the app's wavetables as 421Thalamus names them (quasar_wt.h): stored key, shown name */
  tabs:[['basic','Basic shapes'],['pwm','Analog PWM'],['vowel','Vowels'],['sweep','Filter sweep'],['bell','Digital bells'],['organ','Drawbar organ'],['metal','Metal'],['growl','Growl'],['glass','Glass'],['strings','Strings'],['sync','Hard sync'],['digital','Digital edge']],
  /* Quasar's own switches and choices with their defaults; the effect's 0/1 switches are numbers here (the engine reads numbers) */
  init:{fate:'Merge',event:'Merge',shot:1,bsync:'Free',bnote:'1/1',mtab:'basic',real:0},
  /* the effect's ids that an instrument has no use for (the note is the trigger; Listen splits an input) */
  skip:new Set(['trig','gnote','gsync','listen']),SW:new Set(['blue','hout','shold','smute']),
  /* sections: [name, level id or null, knob ids, choice ids] */
  gen:[['Binary','bin',['btime','bratio','bstart','becc','btilt','bharm','bwave','bcurve'],['bsync','bnote']],['Ring','rng',['rspin','rmodes','rover','rstrike','rlen'],[]],
    ['Drone','drn',['dripple','dscan','dmoan','dcav','doct'],[]],['Disk','dsk',['din','dout','dheat','dflick','dfrate','dfifth','dspots','dvisc'],[]],['Matter','mat',['mpos','mwarp','msub','mnoise','mcut','mres'],['mtab']]],
  hole:[['Mass',['mass','depth','sense','hold','tex'],[]],['Horizon',['hor','plunge','edge'],['hsync','hnote','pol']],['Freeze',['hang','linger'],[]],['Redshift',['shift','bend','dim','dilate'],['blue']],
    ['Tidal',['tilt','tstr','smear','tear'],[]],['Spin',['spin','srate','kepler','dopp','swid'],['ssync','snote','sdir']],['Disk',['grain','heat','turb'],['q']],['Photon ring',['ring','orbits','pgap','pfade','glow'],[]],
    ['Hawking',['hawk','htemp','hdel'],['hdsync','hdnote','hout']],['Orbit',['cap','oper','odec','insp'],['osync','onote']],['Space',['sp','curve','exp','pdel','lo','hi','res','drift','drate','loop'],['place','pdsync','pdnote','shold','smute']]],
  /* presets: 'Init' (the contract's defaults) and QS1's 16 of docs/quasar-presets.json, put in by q1.py (@@ marks): n name, g group,
     t tooltip (what it is, how to play it), p the ids that differ from JD (the engine's starting values the presets were measured on),
     b State B (only what differs from p) */
  PRE:Object.assign({init:{n:'Init: Merge',g:'Init',t:'The contract defaults: two holes spiral in and merge, then the ring.'}},@@QSPRE@@),JD:@@QSJD@@};
/* the hole's numeric ids (the effect's, minus what an instrument does not use) and all numeric ids */
function qsHoleP(){const o={};for(const k in BH4.p)if(!QS.skip.has(k))o[k]=BH4.p[k];return o}
function qsAllP(){return Object.assign({},QS.p,qsHoleP())}
function qsLab(k){return QS.lab[k]||(k==='ring'?'Photon ring':BH4.lab[k])||k}
/* the effect's switches for the hole (numbers for the 0/1 ones) */
function qsHoleInit(){const o={};for(const k in BH4.init){if(QS.skip.has(k)||k==='b')continue;const v=BH4.init[k];o[k]=QS.SW.has(k)?(v?1:0):v}return o}
/* the defaults, then a preset's changes */
function qsParams(k){const o={};const P=qsAllP();for(const id in P)o[id]=P[id][2];Object.assign(o,qsHoleInit(),QS.init,{b:{}});
  const R=k!=='init'&&QS.PRE[k];if(!R||!R.p)return o;
  /* a preset: the values it was measured on (JD, only ids Quasar has), then its own; State B = the preset with b's changes */
  for(const id in QS.JD)if(id in o&&id!=='b')o[id]=QS.JD[id];Object.assign(o,JSON.parse(JSON.stringify(R.p)));
  if(R.b&&Object.keys(R.b).length)o.b=Object.assign(qsSnap(o),JSON.parse(JSON.stringify(R.b)));return o}
/* the units the shared formatter does not have (anything not starting with 'qs:' goes on unchanged) */
function qsSun(v){v=Math.max(1,+v||1);return v>=1e6?(v/1e6).toFixed(v<1e7?1:0)+' million Suns':v>=1e3?Math.round(v/1e3)+' thousand Suns':Math.round(v)+(v<1.5?' Sun':' Suns')}
function qsFmt(v,u){if(u==='qs:x')return v.toFixed(2);if(u==='qs:below')return v.toFixed(1)+' oct below';if(u==='qs:deg')return Math.round(v)+'°';if(u==='qs:spin')return'a = '+v.toFixed(v>=.99?3:2);
  if(u==='qs:oct')return(v>0?'+':'')+Math.round(v)+' oct';if(u==='qs:r')return v.toFixed(v<10?1:0)+' radii';if(u==='qs:hz')return(v<10?v.toFixed(1):Math.round(v))+' Hz';if(u==='qs:sun')return qsSun(v);return v.toFixed(2)}
{const _f=fmt;fmt=function(v,u){return typeof u==='string'&&u.length>3&&u[0]==='q'&&u[1]==='s'&&u[2]===':'?qsFmt(v,u):_f(v,u)}}
function qsOK(I){return!!(I&&I.preset==='quasar')}
function qsNative(){return!!(typeof nbApi==='function'&&nbApi()&&typeof NBE==='object'&&NBE.on)}
function qsEng(){return qsNative()?'Plays in 421Thalamus.':'Plays in 421Thalamus only'+(typeof nbApi==='function'&&nbApi()?': turn it on in View > Play Through 421Thalamus.':' (the Fortuan 4:2:1 desktop app); the web engine stays silent.')}
/* Real scale (docs/quasar-dsp.md 11): one fold for every pitch. ref = 17285.5 / Solar masses; nothing moves while 30..4000 Hz,
   else whole octaves into 220..440 Hz (k up, or down when negative). The ring: 32312.5 F_220(spin) Hz per Sun (Berti's fit),
   times 2^k. The report's [7] (Quasar::realOctaves) is the engine's own k and wins when it is there. */
function qsF220(a){a=Math.max(0,Math.min(.998,+a||0));return 1.5251-1.1568*Math.pow(1-a,.1292)}
function qsRaise(I){const m=Math.max(1,+I.msun||65),ref=17285.5/m,n=ref>=30&&ref<=4000?0:Math.ceil(Math.log2(220/ref));return{n,f:32312.5*qsF220(I.rspin??.7)/m*Math.pow(2,n)}}
function qsHz(f){return f>=1000?(f/1000).toFixed(f>=1e4?1:2)+' kHz':(f<10?f.toFixed(1):Math.round(f))+' Hz'}
function qsOct(n){n=Math.round(n);const a=Math.abs(n);return n?(n>0?'raised ':'lowered ')+a+(a>1?' octaves':' octave'):'real pitch'}
/* the read-out: 'raised k octaves, ring: X Hz' ('real pitch' when nothing moves); the Drone: B flat on the Perseus wave */
function qsRealTxt(I,k){if(I.fate==='Drone')return'B flat = '+qsOct(57+Math.round(+I.doct||0));const r=qsRaise(I);if(Number.isFinite(k)&&Math.round(k)!==r.n){r.f*=Math.pow(2,Math.round(k)-r.n);r.n=Math.round(k)}
  return qsOct(r.n)+', ring: '+qsHz(r.f)}
/* 'real spiral: Y' (dsp 11, the Fate Merge with Real scale): the report's [14], the real spiral's seconds, in s, min, hours or days */
function qsSpTxt(I,sec){sec=+sec;if(!I||!+I.real||!(sec>0)||!Number.isFinite(sec))return'';const f=I.fate==='Event'?I.event:I.fate;if(f&&f!=='Merge')return'';
  const n=(x,u)=>(x<10?x.toPrecision(2):String(Math.round(x)))+' '+u;return'real spiral: '+(sec<60?n(sec,'s'):sec<3600?n(sec/60,'min'):sec<172800?n(sec/3600,'hours'):n(sec/86400,'days'))}
/* State B: every knob and switch of Quasar and the hole (not Morph, not B itself) */
function qsSnap(I){const o={},P=qsAllP();for(const k in P)if(k!=='morph'&&I[k]!==undefined)o[k]=I[k];for(const k of Object.keys(Object.assign({},qsHoleInit(),QS.init)))if(I[k]!==undefined)o[k]=I[k];return JSON.parse(JSON.stringify(o))}
function qsSetB(t){const I=t&&t.inst;if(!qsOK(I))return false;try{pushUndo()}catch(e){}I.b=qsSnap(I);changed(false);try{toast('Quasar: state B stored. Morph moves toward it, A/B jumps.')}catch(e){}return true}
function qsAB(t){const I=t&&t.inst;if(!qsOK(I))return false;if(!I.b||!Object.keys(I.b).length){try{toast('Quasar: press Set B first.')}catch(e){}return false}
  try{pushUndo()}catch(e){}I.morph=(+I.morph||0)>=50?0:100;changed(false);try{renderFx()}catch(e){}return true}
function qsCur(){const t=typeof curT==='function'?curT():null;return t&&qsOK(t.inst)?t:(S.tracks.find(x=>qsOK(x.inst))||null)}
function qsAdd(){try{pushUndo()}catch(e){}const t=mkTrack('inst','quasar');S.tracks.push(t);selT=t.id;changed(true);try{renderFx()}catch(e){}return t}
/* the web engine plays nothing for Quasar: one notice a session */
let qsWarned=false;
function qsWebNote(){if(qsWarned||qsNative())return;qsWarned=true;try{toast('Quasar plays in 421Thalamus only. '+(typeof nbApi==='function'&&nbApi()?'Turn it on in View > Play Through 421Thalamus.':'It plays in the Fortuan 4:2:1 desktop app.'))}catch(e){}}
/* Q1's still picture (Q3 replaces it with the display drawn from the engine's report): the hole, its disk, the photon ring,
   the jet, the second hole when Binary sounds; an SVG made once per panel render, so it costs nothing between renders */
function qsPic(I){const T=(window.LOOK&&LOOK.tm)||{},bg=T.display||'#07080c',un=(window.LOOK&&LOOK.unit)||'#e8a255',ink='rgba(255,255,255,.86)',mut='rgba(255,255,255,.62)',
  R=16+14*Math.min(1.5,(+I.mass||0)/100)/1.5,bin=(+I.bin)>-89.95,sp=Math.max(0,Math.min(6,+I.dspots||0)),
  fl=I.fate==='Event'?I.event:I.fate,ro=qsRaise(I);
  let s=`<svg class="qspic" viewBox="0 0 560 150" preserveAspectRatio="xMidYMid meet" role="img" aria-label="Quasar: a black hole with its disk, photon ring and jet"><rect width="560" height="150" rx="7" fill="${bg}"/>`;
  s+=`<line x1="280" y1="75" x2="280" y2="8" stroke="${un}" stroke-width="1" opacity=".55"/><line x1="280" y1="75" x2="280" y2="142" stroke="${un}" stroke-width="1" opacity=".3"/>`;
  s+=`<ellipse cx="280" cy="75" rx="${R*3.4}" ry="${R*.62}" fill="none" stroke="${mut}" stroke-width="1" opacity=".55"/><ellipse cx="280" cy="75" rx="${R*2.4}" ry="${R*.44}" fill="none" stroke="${mut}" stroke-width="1" opacity=".35"/>`;
  for(let i=0;i<sp;i++){const a=i/sp*Math.PI*2+.4;s+=`<circle cx="${(280+Math.cos(a)*R*2.9).toFixed(1)}" cy="${(75+Math.sin(a)*R*.53).toFixed(1)}" r="2.2" fill="${un}"/>`}
  s+=`<circle cx="280" cy="75" r="${R}" fill="#000"/><circle cx="280" cy="75" r="${(R*1.07).toFixed(1)}" fill="none" stroke="${un}" stroke-width="1.5"/>`;
  if(bin)s+=`<circle cx="${280+R*2.1}" cy="${75-R*.9}" r="${(R*.42*(+I.bratio||.8)).toFixed(1)}" fill="#000" stroke="${un}" stroke-width="1"/><path d="M${280+R*1.5} ${75-R*1.4}a${R*1.6} ${R*1.6} 0 0 1 ${R*1.3} ${R*1.1}" fill="none" stroke="${mut}" stroke-width="1" stroke-dasharray="2 3"/>`;
  s+=`<text x="12" y="20" fill="${ink}" font-size="11">Fate: ${esc(fl)}</text><text x="548" y="20" fill="${ink}" font-size="11" text-anchor="end">${+I.real?esc(qsSun(I.msun)+' · '+qsOct(ro.n)):'Mass '+Math.round(+I.mass||0)+' %'}</text>`;
  if(!qsNative())s+=`<rect x="0" y="56" width="560" height="40" fill="rgba(7,8,12,.78)"/><text x="280" y="72" fill="rgba(255,255,255,.9)" font-size="12" text-anchor="middle">Quasar plays in 421Thalamus only</text><text x="280" y="88" fill="rgba(255,255,255,.66)" font-size="10" text-anchor="middle">${typeof nbApi==='function'&&nbApi()?'Turn it on in View &gt; Play Through 421Thalamus. Until then it is silent.':'It plays in the Fortuan 4:2:1 desktop app. Here it is silent.'}</text>`;
  return s+'</svg>'}
/* Q1's panel (Q2 lays it out properly): the picture, Fate and Event, the voice, the five generators, Real scale, the hole's
   sections (folded until opened) and the global row. Every control is a shared knob or a plain select or button. */
function qsKn(I,k){const P=qsAllP(),d=P[k];if(!d)return'';const sp=QS.INT.has(k)||k==='orbits'||k==='grain'?specSnap(d,1):specD(d);
  return ctl('kn','fx:qs:'+k,qsLab(k),sp,()=>I[k]??d[2],v=>{I[k]=v;changed(false)})}
function qsChoices(k){const S2=a=>a.map(x=>Array.isArray(x)?x:[x,x]),SY=S2(BH4.sync),NT=S2(BH4.notes);
  if(k==='bsync'||/sync$/.test(k))return SY;if(k==='bnote'||/note$/.test(k))return NT;if(k==='mtab')return QS.tabs;if(k==='pol')return[['Black','Black hole'],['White','White hole']];
  if(k==='sdir')return S2(['Left','Right','Both']);if(k==='q')return S2(['Live','Deep']);if(k==='place')return S2(['Before','After','Hawking']);if(k==='event')return S2(QS.events);return null}
const QSCL={bsync:'Spiral sync',bnote:'Spiral note',mtab:'Table',hsync:'Horizon sync',hnote:'Horizon note',pol:'Polarity',blue:'Blueshift',ssync:'Rate sync',snote:'Rate note',sdir:'Direction',q:'Quality',
  hdsync:'Delay sync',hdnote:'Delay note',hout:'To output 2',osync:'Period sync',onote:'Period note',place:'Place',pdsync:'Light delay sync',pdnote:'Light delay note',shold:'Hold',smute:'Mute',event:'Event'};
function qsSw(I,k){const L=QSCL[k]||k;if(QS.SW.has(k))return`<button class="smtg qssw${+I[k]?' on':''}" data-qsb="${k}" aria-pressed="${+I[k]?'true':'false'}" title="${esc(L)}">${esc(L)}</button>`;
  const O=qsChoices(k)||[];return`<label class="qssel"><span>${esc(L)}</span><select data-qss="${k}" aria-label="${esc(L)}">${O.map(([v,l])=>`<option value="${esc(v)}"${String(I[k])===String(v)?' selected':''}>${esc(l)}</option>`).join('')}</select></label>`}
/* the preset menu grouped by kind, each option with QS1's words as its tooltip (the shared psMenus skips it: data-ps) */
function qsGrp(h,I){const gs=[];for(const k in QS.PRE){const g=QS.PRE[k].g||'Other';if(!gs.includes(g))gs.push(g)}const cur=QS.PRE[I.ipk]?I.ipk:'init';
  return h.replace(/<select data-s="ipre"([^>]*)>[\s\S]*?<\/select>/,(m,a)=>`<select data-s="ipre"${a} data-ps="1" title="${esc(QS.PRE[cur].t||'Presets')}">`+gs.map(g=>`<optgroup label="${esc(g)}">${Object.entries(QS.PRE).filter(([,p])=>(p.g||'Other')===g).map(([k,p])=>`<option value="${k}" title="${esc(p.t||'')}"${k===cur?' selected':''}>${esc(p.n)}</option>`).join('')}</optgroup>`).join('')+'</select>')}
function qsDev(t,I){if(typeof IBCTX!=='undefined'&&IBCTX)return qsGrp(instShell(t,I,'Quasar',`<div class="qsd0">${qsPic(I)}</div>`,'qsd'),I);return qsPanel(t,I)}
try{if(typeof PRESETS==='object'&&!PRESETS.quasar){
  PRESETS.quasar={name:'Quasar',cat:'Drums',desc:'Black hole one-shots from real physics: two holes spiral in and merge, the ringdown, the Perseus drone, the disk. Plays in 421Thalamus only.',gain:1,...qsParams('init'),ipk:'init'};
  IPRE.quasar=[QS.PRE,qsParams];
  try{PSMETA.quasar={};for(const k in QS.PRE)PSMETA.quasar[k]={g:QS.PRE[k].g,t:QS.PRE[k].t,r:'fx'}}catch(e){}
  LOGO.quasar=['#e8a255','#1b0d2e','<ellipse cx="24" cy="26" rx="18" ry="5.5" stroke-width="2.2"/><circle cx="24" cy="26" r="7.5" fill="currentColor" stroke="none"/><circle cx="24" cy="26" r="9.6" stroke-width="1.8"/><path d="M24 15V4" stroke-width="2.4"/>','QUASAR'];
  PZDEV.quasar=qsDev;DVIRULE.quasar={open:true};
  {const g=IBG.find(x=>x[2].includes('kick'))||IBG.find(x=>x[0]==='Drums & percussion');if(g&&!g[2].includes('quasar'))g[2].splice(g[2].indexOf('kick')+1,0,'quasar');IBWIDE.add('quasar');PHAUTO.quasar='melody'}
  try{NBA_INST.add('qs')}catch(e){}
  /* the web engine: silent, with one notice (421Thalamus plays it through the scene; the live keys go there when it is on) */
  {const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(qsOK(I)){if(c===ctx)qsWebNote();return}return _s.apply(this,arguments)}}
  {const _v=voiceOn;voiceOn=function(t,p,v){if(t&&qsOK(t.inst)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))){qsWebNote();return{off(){}}}return _v.apply(this,arguments)}}
  /* automation: every knob of every Quasar track, not only the selected one ('c:<track>:qs:<id>', as the panel's controls name them) */
  {const _pe=paEnum;paEnum=function(){const out=_pe.apply(this,arguments);try{const have=new Set(out.map(e=>e.id)),P=qsAllP();
    for(const t of S.tracks){const I=t.inst;if(!qsOK(I))continue;for(const k in P){const id='c:'+t.id+':qs:'+k;if(have.has(id))continue;const d=P[k];
      out.push({id,label:t.name+' · Quasar · '+qsLab(k),owner:t,spec:QS.INT.has(k)?specSnap(d,1):specD(d),get:()=>I[k]??d[2],set:v=>{I[k]=v}})}}}catch(e){}return out}}
  fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-qsb]');if(!b)return;const t=curT();if(!t||!qsOK(t.inst))return;const I=t.inst,[k,v]=b.dataset.qsb.split(':');
    if(k==='fold'){UI.qsFold=UI.qsFold||{};UI.qsFold[v]=!qsOpen(v);try{saveUI()}catch(e){}renderFx();return}
    if(k==='hear')return;if(k==='setb'){qsSetB(t);return}if(k==='render'){qsRender(t);return}if(k==='ab'){qsAB(t);return}
    pushUndo();if(k==='fate')I.fate=v;else I[k]=+I[k]?0:1;changed(false);renderFx()});
  fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('select[data-qss]');if(!s)return;const t=curT();if(!t||!qsOK(t.inst))return;pushUndo();t.inst[s.dataset.qss]=s.value;changed(false);renderFx()},true);
  XT_CMD_DYN.set('inst.quasar.add',{id:'inst.quasar.add',g:'fx',l:'Add a Quasar track (the black hole instrument)',run:()=>qsAdd()});
  XT_CMD_DYN.set('inst.quasar.setB',{id:'inst.quasar.setB',g:'fx',l:'Quasar: store the knobs as state B',run:()=>qsSetB(qsCur())});
  XT_CMD_DYN.set('inst.quasar.ab',{id:'inst.quasar.ab',g:'fx',l:'Quasar: jump between A and B',run:()=>qsAB(qsCur())});XT_CMD.n=-1;
}}catch(e){console.warn('Fortuan 4:2:1 Quasar',e)}
/* ===== end task QS3 Q1 ===== */
