/* ===== task PHY3 P2: Resonant Matter ('rmat'), instrument and effect, the page side (engine: task PHY2). Contract docs/physical-devices.md
   section 0 (the kit) and 2; exact DSP docs/physical-dsp.md section 2 (the mode ratios are computed here for the display, from PHY1's
   numbers). As an instrument it lives on t.inst (preset 'rmat', controls 'fx:rm:<id>', automation 'c:<track>:rm:<id>', device ids
   device.inst.rmat.<id>); as an effect it is the device 'rmat' (mode Effect). The web engine makes no sound for it and says so.
   The kit helpers phi* (instrument path) are shared with Filament. Report from the engine under di[<track id>] for the instrument and
   dr[<fx id>] for the effect: 72 floats = 64 mode levels (dB, -90..0) and 8 Bloom flows (0..1). ===== */
const PHYK={INT:new Set(['modes','voices','tune','amt','nmodes']),
  p:{hard:[0,100,50,'%'],bpres:[0,100,50,'%'],bspd:[0,100,50,'%'],noise:[-90,0,-90,'ph:off'],pwid:[0,100,50,'%'],voices:[1,8,4,'n'],glide:[0,2000,0,'ms'],tune:[-36,36,0,'st'],fine:[-100,100,0,'ct'],mix:[0,100,100,'%']},
  lab:{hard:'Hardness',bpres:'Bow pressure',bspd:'Bow speed',noise:'Noise',strike:'Strike',pick:'Pick-up',pwid:'Pick-up width',voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine',mix:'Mix',knote:'Note',ksrc:'Pitch from',mode:'Mode',exc:'Exciter'},
  tip:{hard:'Hardness: how hard the mallet or pluck is. A soft one is darker, a hard one brighter. Never quieter.',bpres:'Bow pressure: how hard the bow presses. Too little whistles, too much scrapes.',
    bspd:'Bow speed: how fast the bow moves.',noise:'Noise: a little breath or scrape mixed into every hit; -90 dB is off.',strike:'Strike: where it is hit or plucked, from one end to the other. A spot that is a still point for one tone silences that tone.',
    pick:'Pick-up: where you listen along the body. Moving it changes which tones you hear.',pwid:'Pick-up width: the two pick-ups, left and right, move apart for a wider stereo picture.',
    voices:'Voices: how many notes can ring at once. The oldest fades out in 3 ms when you play more.',glide:'Glide: how long the pitch takes to slide to the next note.',tune:'Tune: transposes in semitones.',fine:'Fine: tunes in cents (hundredths of a semitone).',
    mix:'Mix: how much of the device you hear against the dry sound (effect mode).',exc:'Exciter: what sets it ringing: a mallet, a pluck, a bow, or the sound that comes in (effect mode).',
    mode:'Mode: Instrument plays from notes; Effect rings from the sound on this track.',ksrc:'Pitch from: in effect mode, which note it rings at: a fixed note or the song key.',knote:'Note: the fixed note the effect rings at.'}};
PHYK.notes=(()=>{const n=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'],o=[];for(let m=0;m<=127;m++)o.push(n[m%12]+(Math.floor(m/12)-1));return o})();
function phiOK(I,ty){return!!(I&&I.preset===ty)}
function phiDefaults(r){const o={};for(const k in r.p)o[k]=r.p[k][2];return Object.assign(o,JSON.parse(JSON.stringify(r.init)))}
/* a preset's values as flat ids (free: [8] becomes free1..free8) */
function phiFlat(v){const o={};for(const k in v){if(k==='free'&&Array.isArray(v[k]))v[k].forEach((x,i)=>{o['free'+(i+1)]=x});else o[k]=v[k]}return o}
function phiSlug(n){return n.toLowerCase().replace(/[^a-z0-9]+/g,'')}
function phiNative(){return phyNative()}
function phiEng(r){return phyNative()?'Plays in 421Thalamus.':'Plays in 421Thalamus only'+(typeof nbApi==='function'&&nbApi()?': turn it on in View > Play Through 421Thalamus.':' (the Fortuan 4:2:1 desktop app); the web engine stays silent.')}
function phiKn(r,I,k){const d=r.p[k];if(!d)return'';return ctl('kn','fx:'+r.pfx+':'+k,r.lab[k]||PHYK.lab[k]||k,PHYK.INT.has(k)?specSnap(d,1):specD(d),()=>I[k]??d[2],v=>{I[k]=v;changed(false)})}
function phiSel(r,I,k){const s=r.sel.find(x=>x[0]===k);if(!s)return'';const O=s[2].map(x=>Array.isArray(x)?x:[x,x]);
  return`<label class="phisel" data-bk="${k}" title="${esc(r.tip[k]||PHYK.tip[k]||'')}"><span>${esc(s[1])}</span><select data-phs="${k}" aria-label="${esc(s[1])}">${O.map(([v,l])=>`<option value="${esc(v)}"${String(I[k])===String(v)?' selected':''}>${esc(l)}</option>`).join('')}</select></label>`}
function phiPanel(r,t,I){const sec=(n,ks,ss,cls)=>`<section class="phis${cls?' '+cls:''}" data-ps="${esc(n)}"><span class="phih">${esc(n)}</span><div class="phik">${ks.map(k=>phiKn(r,I,k)).join('')}${ss.length?`<div class="phisw">${ss.map(k=>phiSel(r,I,k)).join('')}</div>`:''}</div></section>`;
  const vis=r.visI?r.visI(I):{};const body=r.sec.filter(s=>!vis[s[0]]).map(([n,ks,ss])=>sec(n,ks,ss)).join('');
  const glob=`<section class="phis phiglob" data-ps="glob"><span class="phih">${esc(r.name)}</span><div class="phik">${phiKn(r,I,'mix')}<div class="phisw">${phiSel(r,I,'mode')}<button class="smtg" data-phb="render" title="${esc('Render: 421Thalamus plays middle C once and puts the sound on a new audio track right under this one. Needs 421Thalamus.')}">Render</button><button class="smtg phihear" data-phb="hear" title="Preview: hold to hear middle C" aria-label="Preview: hold to hear middle C">Preview</button></div></div></section>`;
  return instShell(t,I,r.name,`<div class="phid0"><canvas class="phiviz" data-pht="${esc(String(t.id))}" data-pho="${r.type}" role="img" aria-label="${esc(r.name)} display"></canvas></div><div class="phibody">${body}${glob}</div>`,'phid')}
const PHYI={st:new Map(),ix:new Set(),ixAt:-1e9,cv:[],gen:0,seen:-1,last:-1e9,vt:-1e9,drawnAt:-1e9,err:0,hear:null,busy:false,warned:new Set(),cache:new WeakMap()};
function phiIs(id){if(PHYI.ix.has(id))return true;const now=performance.now();if(now-PHYI.ixAt<500)return false;PHYI.ixAt=now;PHYI.ix.clear();try{for(const t of S.tracks)if(t.inst&&PHY.reg[t.inst.preset])PHYI.ix.add(String(t.id))}catch(e){}return PHYI.ix.has(id)}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.di)for(const id in e.di)if(phiIs(id)){const a=e.di[id];if(a&&typeof a.length==='number'&&a.length>=72){const o=a.length-72,s=PHYI.st.get(id)||{v:new Float32Array(72),seq:0,at:0};
  for(let i=0;i<72;i++){const x=+a[i+o];s.v[i]=Number.isFinite(x)?x:0}s.seq++;s.at=PHYI.last=performance.now();PHYI.st.set(id,s)}}}catch(err){}return r}}
function phiBusy(now){return now-PHYI.last<400&&PHYI.vt-PHYI.drawnAt<50}
setTimeout(()=>{try{if(typeof PX_HOOKS==='object'&&PX_HOOKS&&PX_HOOKS.busy&&!PX_HOOKS.busy.includes(phiBusy))PX_HOOKS.busy.push(phiBusy)}catch(e){console.error('task PHY3 P2',e)}},0);
function phiList(){if(PHYI.seen!==PHYI.gen||PHYI.cv.some(c=>!c.isConnected)){PHYI.seen=PHYI.gen;PHYI.cv=[...document.querySelectorAll('canvas.phiviz')]}return PHYI.cv}
function phiTick(){PHYI.vt=performance.now();if(PHYI.seen===PHYI.gen&&!PHYI.cv.length)return;const L=phiList();if(!L.length)return;
  for(const cv of L){if(!cvVis(cv))continue;const t=S.tracks.find(x=>String(x.id)===cv.dataset.pht),r=PHY.reg[cv.dataset.pho];if(!t||!r||!phiOK(t.inst,r.type))continue;PHYI.drawnAt=PHYI.vt;
    try{const I=t.inst,now=performance.now(),s=PHYI.st.get(String(t.id)),live=!!(phyNative()&&s&&now-s.at<1500),rect=fitRect(cv);if(!rect.width||!rect.height)continue;
      const T=(window.LOOK&&LOOK.tm)||{},key=r.key(I)+'|'+rect.width+'x'+rect.height+'|'+ZOOM+'|'+(window.devicePixelRatio||1)+'|'+(T.display||'')+(T.inkD||'')+'|'+(phyNative()?1:0)+'|'+(live?s.seq:-1);
      if(cv._phk===key)continue;const{g,w,h}=fit(cv),sc=cv.width/Math.max(1,w);r.paint(g,w,h,{p:I,type:r.type},live?s.v:null,sc);
      if(!phyNative()){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h-30,w,30);txt(g,r.name+' plays in 421Thalamus only',w/2,h-16,'rgba(255,255,255,.88)',11,'center');txt(g,'Here it is silent.',w/2,h-5,'rgba(255,255,255,.6)',9,'center')}
      cv._phk=key}catch(e){if(!PHYI.err){PHYI.err=1;console.warn(r.name+' display',e)}}}}
try{const _d=drawIV;drawIV=function(){const r=_d.apply(this,arguments);if(!IBCTX)phiTick();return r}}catch(e){console.warn('task PHY3 P2',e)}
try{const _r=renderFx;renderFx=function(){const r=_r.apply(this,arguments);PHYI.gen++;return r}}catch(e){}
function phiWeb(r){if(PHYI.warned.has(r.type)||phyNative())return;PHYI.warned.add(r.type);try{toast(r.name+' plays in 421Thalamus only. '+(typeof nbApi==='function'&&nbApi()?'Turn it on in View > Play Through 421Thalamus.':'It plays in the Fortuan 4:2:1 desktop app.'))}catch(e){}}
function phiAdd(r){try{pushUndo()}catch(e){}const t=mkTrack('inst',r.type);S.tracks.push(t);selT=t.id;changed(true);try{renderFx()}catch(e){}return t}
function phiCur(r){const t=typeof curT==='function'?curT():null;return t&&phiOK(t.inst,r.type)?t:(S.tracks.find(x=>phiOK(x.inst,r.type))||null)}
function phiTrim(buf,db){const th=Math.pow(10,(db||-90)/20);let e=0;for(let c=0;c<buf.numberOfChannels;c++){const d=buf.getChannelData(c);for(let i=d.length-1;i>=e;i--)if(Math.abs(d[i])>th){e=i+1;break}}
  const n=Math.max(1,e),o=new AudioBuffer({numberOfChannels:buf.numberOfChannels,length:n,sampleRate:buf.sampleRate});for(let c=0;c<buf.numberOfChannels;c++)o.copyToChannel(buf.getChannelData(c).subarray(0,n),c);return o}
async function phiRender(r,t){const I=t&&t.inst;if(!phiOK(I,r.type))return false;
  if(!phyNative()||typeof npBxRender!=='function'){try{toast(r.name+' plays in 421Thalamus only, so Render needs it on (View > Play Through 421Thalamus).')}catch(e){}return false}
  if(PHYI.busy||(typeof NBX==='object'&&NBX.busy)){try{toast(r.name+': 421Thalamus is still rendering.')}catch(e){}return false}
  PHYI.busy=true;try{const spb=60/S.bpm,hold=Math.min(8,Math.max(.5,+I.damp||1.5)),Lb=hold/spb,tail=Math.max(1,(+I.damp||+I.loss||2))+2,sr=typeof ctx==='object'&&ctx?ctx.sampleRate:48000;
    try{toast(r.name+': rendering middle C in 421Thalamus…')}catch(e){}
    const x=Object.assign({},t,{clips:[mkClip({start:0,len:Lb,name:r.name,notes:[{p:60,s:0,l:Lb,v:.85}]})],fx:[],vol:1,pan:0,mute:false,solo:false});
    const raw=await npBxRender(x,0,Lb,tail,sr),buf=phiTrim(raw,-90);if(buf.length<=1)throw new Error('the render came back silent');
    const id=addBuf(buf);try{pushUndo()}catch(e){}const nm=r.name+' '+String(I.shape||I.body||'').toLowerCase(),at=Math.max(0,Math.floor(+pos||0));
    const nt=mkTrack('audio',null,nm,t.color);nt.clips.push(mkClip({start:at,len:buf.duration/spb,name:nm,buf:id,dur:buf.duration,gain:0,fi:0,fo:0}));
    S.tracks.splice(S.tracks.indexOf(t)+1,0,nt);changed(true);try{toast(r.name+' rendered: '+buf.duration.toFixed(2)+' s on the new track '+nm+'.',{track:nt.id})}catch(e){}return nt}
  catch(e){console.warn(r.name+' render',e);try{toast(r.name+' could not render: '+((e&&e.message)||'no answer from 421Thalamus')+'.')}catch(x){}return false}
  finally{PHYI.busy=false}}
function phiHearOff(){const h=PHYI.hear;PHYI.hear=null;try{if(h&&h.off)h.off()}catch(e){}}
function phiHearOn(r,t){if(!phiOK(t&&t.inst,r.type))return;phiHearOff();if(!phyNative()){phiWeb(r);return}try{PHYI.hear=voiceOn(t,60,.85)}catch(e){PHYI.hear=null}}
/* registers the instrument half: preset entry, browser tile, panel, silent web engine, automation, commands */
function phiReg(r){const IP={init:{n:'Default',g:'Basics',t:r.defNote}},ins=r.pre.filter(q=>q.values.mode!=='Effect');
  for(const q of ins)IP[phiSlug(q.name)]={n:q.name,g:'Starting points',t:q.note,p:phiFlat(q.values)};
  const params=k=>{const o=phiDefaults(r),R=k!=='init'&&IP[k];if(R&&R.p)Object.assign(o,JSON.parse(JSON.stringify(R.p)));return o};
  if(typeof PRESETS!=='object'||PRESETS[r.type])return;
  PRESETS[r.type]={name:r.name,cat:'Physical',desc:r.desc+'. Plays in 421Thalamus only.',gain:1,...params('init'),ipk:'init'};IPRE[r.type]=[IP,params];
  try{PSMETA[r.type]={};for(const k in IP)PSMETA[r.type][k]={g:IP[k].g,t:IP[k].t,r:'fx'}}catch(e){}
  LOGO[r.type]=r.logo;PZDEV[r.type]=(t,I)=>phiPanel(r,t,I);DVIRULE[r.type]={open:true};
  {let g=IBG.find(x=>x[0]==='Physical');if(!g){g=['Physical','#c9b27c',[]];IBG.push(g)}if(!g[2].includes(r.type))g[2].push(r.type);IBWIDE.add(r.type);PHAUTO[r.type]='melody'}
  try{NBA_INST.add(r.pfx)}catch(e){}
  {const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(phiOK(I,r.type)){if(c===ctx)phiWeb(r);return}return _s.apply(this,arguments)}}
  {const _v=voiceOn;voiceOn=function(t,p,v){if(t&&phiOK(t.inst,r.type)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))){phiWeb(r);return{off(){}}}return _v.apply(this,arguments)}}
  {const _pe=paEnum;paEnum=function(){const out=_pe.apply(this,arguments);try{const have=new Set(out.map(e=>e.id));for(const t of S.tracks){const I=t.inst;if(!phiOK(I,r.type))continue;for(const k in r.p){const id='c:'+t.id+':'+r.pfx+':'+k;if(have.has(id))continue;const d=r.p[k];
    out.push({id,label:t.name+' · '+r.name+' · '+(r.lab[k]||PHYK.lab[k]||k),owner:t,spec:PHYK.INT.has(k)?specSnap(d,1):specD(d),get:()=>I[k]??d[2],set:v=>{I[k]=v}})}}}catch(e){}return out}}
  fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('.phid [data-phb]');if(!b)return;const t=curT();if(!t||!phiOK(t.inst,r.type))return;if(b.dataset.phb==='render')phiRender(r,t)});
  fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('.phid select[data-phs]');if(!s)return;const t=curT();if(!t||!phiOK(t.inst,r.type))return;pushUndo();t.inst[s.dataset.phs]=s.value;changed(false);renderFx()},true);
  fxin.addEventListener('pointerdown',e=>{const b=e.target.closest&&e.target.closest('.phid [data-phb="hear"]');if(!b||e.button)return;const t=curT();if(!t||!phiOK(t.inst,r.type))return;e.preventDefault();phiHearOn(r,t);b.classList.add('on')});
  const up=()=>{if(!PHYI.hear)return;phiHearOff();const b=document.querySelector('#fxin .phid [data-phb="hear"].on');if(b)b.classList.remove('on')};addEventListener('pointerup',up);addEventListener('pointercancel',up);addEventListener('blur',up);
  try{XT_CMD_DYN.set('inst.'+r.type+'.add',{id:'inst.'+r.type+'.add',g:'fx',l:'Add a '+r.name+' track (the physical instrument)',run:()=>phiAdd(r)});
    XT_CMD_DYN.set('inst.'+r.type+'.render',{id:'inst.'+r.type+'.render',g:'fx',l:r.name+': render middle C to a new audio track',run:()=>phiRender(r,phiCur(r))});XT_CMD.n=-1}catch(e){}}
{const st=document.createElement('style');st.textContent=`.phid .phid0{padding:2px 0}#fxin .phid .dfv>div.phid0,.phid .phid0{width:300px;flex:none}.phid canvas.phiviz{display:block;width:300px;height:172px;border-radius:7px;background:#07080c}
.phid .phibody{display:flex;flex-direction:row;align-items:stretch;gap:0}
.phid .phibody>section{flex:none;display:flex;flex-direction:column;padding:0 8px;min-width:0;box-shadow:inset 1px 0 0 color-mix(in srgb,currentColor 14%,transparent)}
.phid .phibody>section:first-child{box-shadow:none;padding-left:2px}
.phid .phih{height:18px;font-size:10px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:color-mix(in srgb,currentColor 74%,transparent);white-space:nowrap;display:block}
.phid .phiglob>.phih{color:#c9b27c}
.phid .phik{display:grid;grid-template-rows:repeat(3,auto);grid-auto-flow:column;grid-auto-columns:max-content;gap:3px 4px;align-content:start}
.phid .phik>.kn{margin:0!important}
.phid .phisw{grid-row:1/-1;display:grid;grid-template-rows:repeat(4,auto);grid-auto-flow:column;grid-auto-columns:minmax(84px,112px);gap:3px 6px;padding-top:2px;align-content:start}
.phid .phisel{display:flex;flex-direction:column;gap:1px;font-size:10px;color:color-mix(in srgb,currentColor 72%,transparent);white-space:nowrap}
.phid .phisel select{height:20px;font-size:11px;padding:0 4px;width:100%;color:#dcdee6}.phid .phisel select option{color:initial}
.phid .phisw>button{height:22px;min-height:22px;font-size:11px;padding:0 8px;margin:0}`;document.head.appendChild(st)}
/* ---------- Resonant Matter ---------- */
const PHYM={shapes:['Bar','Plate','Bell','Glass bowl','Membrane','Tube','Free']};
/* the shape's mode ratios (docs/physical-dsp.md section 2), n of them; Free reads free1..free8, then repeats an octave up per 8 */
function phyBarRoots(n){const o=[];let b=4.730040745;for(let k=0;k<n;k++){if(k===0)b=4.730040745;else if(k===1)b=7.853204624;else if(k===2)b=10.99560784;else b=(k+1.5)*Math.PI;o.push(b)}return o}
function phyRatios(p,n){n=Math.max(1,Math.min(64,Math.round(n)));const s=p.shape||'Bar',o=[];
  if(s==='Bar'){const b=phyBarRoots(n);for(let k=0;k<n;k++)o.push(Math.pow(b[k]/b[0],2))}
  else if(s==='Plate'){const a=[];for(let m=1;m<=9;m++)for(let q=1;q<=9;q++)a.push((m*m+q*q)/2);a.sort((x,y)=>x-y);for(let k=0;k<n;k++)o.push(a[k])}
  else if(s==='Membrane'){const z=[1,1.593,2.136,2.295,2.653,2.917,3.155,3.5,3.6,3.9,4.2,4.4];for(let k=0;k<n;k++)o.push(z[k]||z[11]+(k-11)*.25)}
  else if(s==='Bell'){const z=[.5,1,1.2,1.5,2,2.5,2.667,3,4];for(let k=0;k<n;k++)o.push(z[k]||4+(k-8)*.5)}
  else if(s==='Glass bowl'){const g=q=>q*(q*q-1)/Math.sqrt(q*q+1),g2=g(2);for(let k=0;k<n;k++){const q=2+Math.floor(k/2);o.push(g(q)/g2*(k%2?1.0015:1))}}
  else if(s==='Tube'){for(let k=0;k<n;k++)o.push(k+1)}
  else{for(let k=0;k<n;k++){const j=k%8,oc=Math.floor(k/8);o.push((+p['free'+(j+1)]||j+1)*Math.pow(2,oc))}}
  const st=(+p.inh||0)/100;return st>0?o.map(x=>Math.pow(x,1+.5*st)):o}
/* the display: the object as a line drawing with its mode shapes as glowing lines; Bloom's light flows outward */
function phyRmatPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');const s=p.shape||'Bar',nm=Math.min(64,Math.max(4,Math.round(+p.modes||32))),rt=phyRatios(p,Math.min(8,nm)),cx=w/2,cy=h/2-4,W=w*.78,H=h*.5;
  const lvl=i=>v?Math.max(0,Math.min(1,(v[i]+60)/60)):(i===0?.9:Math.max(.1,.6-i*.08));
  g.save();g.lineWidth=1.2;g.strokeStyle=ink;g.globalAlpha=.7;
  if(s==='Bar'||s==='Tube'||s==='Free'){const y=cy,x0=cx-W/2;g.beginPath();g.rect(x0,y-8,W,16);g.stroke();g.globalAlpha=1;
    for(let k=0;k<Math.min(5,rt.length);k++){const a=lvl(k);g.globalAlpha=.15+.75*a;g.strokeStyle=k?un:'#ffd68a';g.lineWidth=1+a*1.5;g.beginPath();for(let i=0;i<=60;i++){const u=i/60,yy=y+Math.sin(u*PI*(k+1)+(s==='Bar'?0:0))*(6+a*10)*(1-.12*k);i?g.lineTo(x0+u*W,yy):g.moveTo(x0+u*W,yy)}g.stroke()}}
  else if(s==='Plate'){const x0=cx-H*.8,y0=cy-H*.55,pw=H*1.6,ph=H*1.1;g.strokeRect(x0,y0,pw,ph);g.globalAlpha=1;
    for(let k=0;k<Math.min(4,rt.length);k++){const a=lvl(k),m=1+(k%2),q=1+Math.floor(k/2);g.globalAlpha=.2+.7*a;g.strokeStyle=k?un:'#ffd68a';g.lineWidth=1;
      for(let i=1;i<m;i++){const x=x0+pw*i/m;g.beginPath();g.moveTo(x,y0);g.lineTo(x,y0+ph);g.stroke()}for(let i=1;i<q;i++){const y=y0+ph*i/q;g.beginPath();g.moveTo(x0,y);g.lineTo(x0+pw,y);g.stroke()}}}
  else if(s==='Bell'||s==='Glass bowl'){const R=H*.7;g.beginPath();if(s==='Bell'){g.moveTo(cx-R*.35,cy-R*.9);g.quadraticCurveTo(cx-R*.45,cy,cx-R,cy+R*.75);g.lineTo(cx+R,cy+R*.75);g.quadraticCurveTo(cx+R*.45,cy,cx+R*.35,cy-R*.9);g.closePath()}
    else{g.ellipse(cx,cy-R*.5,R,R*.28,0,0,2*PI);g.moveTo(cx-R,cy-R*.5);g.quadraticCurveTo(cx-R*.9,cy+R*.7,cx,cy+R*.75);g.quadraticCurveTo(cx+R*.9,cy+R*.7,cx+R,cy-R*.5)}g.stroke();g.globalAlpha=1;
    for(let k=0;k<Math.min(4,rt.length);k++){const a=lvl(k);g.globalAlpha=.2+.7*a;g.strokeStyle=k?un:'#ffd68a';g.beginPath();g.ellipse(cx,cy+R*(.15+.18*k)*(s==='Bell'?1:.6),R*(.55+.12*k)*(s==='Bell'?1:1),R*.1,0,0,2*PI);g.stroke()}}
  else{const R=H*.8;g.beginPath();g.arc(cx,cy,R,0,2*PI);g.stroke();g.globalAlpha=1;for(let k=0;k<Math.min(4,rt.length);k++){const a=lvl(k);g.globalAlpha=.2+.7*a;g.strokeStyle=k?un:'#ffd68a';
    if(k>0){g.beginPath();g.arc(cx,cy,R*(k/(Math.min(4,rt.length))),0,2*PI);g.stroke()}if(k>1){const d=k;for(let i=0;i<d;i++){g.beginPath();g.moveTo(cx,cy);g.lineTo(cx+Math.cos(i*PI/d)*R,cy+Math.sin(i*PI/d)*R);g.stroke()}}}}
  g.restore();
  /* Bloom: light flowing outward, one dot per flow number (the report's 64..71), or a hint of it from the knob */
  const bl=(+p.bloom||0)/100;if(bl>0){g.save();for(let i=0;i<8;i++){const fl=v?Math.max(0,Math.min(1,v[64+i])):bl*.5;if(fl<.02)continue;g.globalAlpha=.15+.6*fl;g.fillStyle=un;g.beginPath();g.arc(cx-W/2+W*(i+.5)/8,h-24-fl*10,2+fl*3,0,2*PI);g.fill()}g.restore()}
  const f1=440*Math.pow(2,((+p.tune||0)-9+(+p.fine||0)/100)/12)*(+p.size||1);
  txt(g,s+' · '+Math.round(nm)+' modes',10,14,ink,10);txt(g,'Decay '+((+p.damp||0)<1?Math.round((+p.damp||0)*1000)+' ms':(+p.damp).toFixed(1)+' s'),w-10,14,mut,9,'right')}
const PHYMT={shape:'Shape: what it is made of and shaped like. Each shape rings with its own set of tones: a bar, a plate, a bell, a glass bowl, a drum skin, a tube, or your own (Free).',
  modes:'Modes: how many tones it rings with. More is richer and uses more computer.',size:'Size: scales every tone up or down. 2 is an octave higher, 0.5 an octave lower.',
  mat:'Material: from wood (the highs die fast) through steel to glass (the highs ring on).',damp:'Decay: how long the lowest tone rings, from a few milliseconds to 20 seconds.',
  inh:'Inharmonic: stretches the series of tones apart, away from the shape\'s real ratios. 0 is the real thing.',bloom:'Bloom: a hard hit passes its energy up to higher tones, so the sound swells into shimmer after the strike, like a gong or cymbal.',
  mute:'Mute: a hand laid on it. Shortens every tone. Good on aftertouch.',bright:'Brightness: tilts the level of the tones toward the highs or the lows.',shape_free:'Ratios: the tones of the Free shape, as multiples of the note.'};
for(let i=1;i<=8;i++)PHYMT['free'+i]='Ratio '+i+': tone '+i+' of the Free shape, as a multiple of the note (0.5 to 16).';
const PHYMR={type:'rmat',pfx:'rm',name:'Resonant Matter',cat:'Physical',vw:560,grp:['Physical','#c9b27c'],desc:'Struck, plucked or bowed metal, wood, glass and skin, built from the tones a real object rings with',
  hint:'Resonant Matter plays in 421Thalamus · Shape sets the object, Decay how long it rings',
  logo:['#c9b27c','#2a2113','<rect x="6" y="19" width="36" height="9" rx="1.5" stroke-width="2.2"/><path d="M6 23.5c6-9 12-9 18 0s12 9 18 0" stroke-width="2"/><path d="M14 33v8M34 33v8" stroke-width="2.2"/>','MATTER'],
  icon:'<rect x="2" y="9" width="20" height="6" rx="1"/><path d="M2 12c4-6 6-6 10 0s6 6 10 0"/>',
  p:Object.assign({modes:[4,64,32,'n'],size:[.25,4,1,'ph:x',1],mat:[0,100,50,'%'],damp:[.005,20,1.5,'ph:s',1],inh:[0,100,0,'%'],bloom:[0,100,0,'%'],mute:[0,100,0,'%'],bright:[0,100,50,'%'],
    free1:[.5,16,1,'ph:x'],free2:[.5,16,2,'ph:x'],free3:[.5,16,3,'ph:x'],free4:[.5,16,4,'ph:x'],free5:[.5,16,5,'ph:x'],free6:[.5,16,6,'ph:x'],free7:[.5,16,7,'ph:x'],free8:[.5,16,8,'ph:x'],strike:[0,100,36,'%'],pick:[0,100,50,'%']},PHYK.p),
  lab:{modes:'Modes',size:'Size',mat:'Material',damp:'Decay',inh:'Inharmonic',bloom:'Bloom',mute:'Mute',bright:'Brightness',free1:'Ratio 1',free2:'Ratio 2',free3:'Ratio 3',free4:'Ratio 4',free5:'Ratio 5',free6:'Ratio 6',free7:'Ratio 7',free8:'Ratio 8',strike:'Strike',pick:'Pick-up',
    hard:'Hardness',bpres:'Bow pressure',bspd:'Bow speed',noise:'Noise',pwid:'Width',voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine',mix:'Mix'},
  init:{shape:'Bar',exc:'Mallet',mode:'Instrument',ksrc:'Fixed',knote:'C3'},
  sel:[['shape','Shape',PHYM.shapes],['exc','Exciter',['Mallet','Pluck','Bow','Audio']],['mode','Mode',['Instrument','Effect']],['ksrc','Pitch from',['Fixed','Song key']],['knote','Note',PHYK.notes]],
  glob:[['mix'],['mode']],sec:[['Body',['modes','size','mat'],['shape']],['Ring',['damp','inh','bloom'],[]],['Touch',['mute','bright'],[]],['Ratios',['free1','free2','free3','free4','free5','free6','free7','free8'],[]],
    ['Exciter',['hard','bpres','bspd','noise'],['exc']],['Where',['strike','pick','pwid'],[]],['Voice',['voices','glide','tune','fine'],[]],['Effect pitch',[],['ksrc','knote']]],
  fold0:['Ratios','Voice','Effect pitch'],tip:Object.assign({},PHYK.tip,PHYMT),short:{},
  pre:PHYPRESETS.rmat,defNote:'A free steel-like bar struck with a mallet: a clean, bright note.',rep:72,
  visI:I=>({Ratios:I.shape!=='Free','Effect pitch':I.mode!=='Effect'}),
  key:I=>[I.shape,I.modes,I.size,I.inh,I.bloom,I.damp,I.tune,I.fine,I.free1,I.free2,I.free3,I.free4,I.free5,I.free6,I.free7,I.free8].join(','),paint:phyRmatPaint};
try{if(typeof ND==='function'&&!FXDEF.rmat){
  const R=PHYMR,eff=R.pre.filter(q=>q.values.mode==='Effect').map(q=>Object.assign({},q,{values:phiFlat(q.values)}));
  phyReg(Object.assign({},R,{init:Object.assign({},R.init,{mode:'Effect',exc:'Audio'}),pre:eff,defNote:'Rings the sound on this track like a bar: a plain starting point.',
    vis:(p,q)=>{const fr=p.shape==='Free';for(const k of['free1','free2','free3','free4','free5','free6','free7','free8']){const e=q(k);if(e)e.classList.toggle('phoff',!fr)}for(const k of['bpres','bspd']){const e=q(k);if(e)e.classList.toggle('phoff',p.exc!=='Bow')}const e=q('knote');if(e)e.classList.toggle('phoff',p.ksrc==='Song key')},
    key:f=>R.key(f.p||{})+'|'+((f.p||{}).mix),paint:R.paint}));
  phiReg(R)}}catch(e){console.warn('Fortuan 4:2:1 Resonant Matter',e)}
/* ===== end task PHY3 P2 ===== */
