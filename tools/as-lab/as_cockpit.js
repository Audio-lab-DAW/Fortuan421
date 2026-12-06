/* task AS2 run 3: the cockpit of the instrument Proxima Centauri (type 'acen') as drop-in code for lane AS4.
   Plain JavaScript, no libraries. ONE global name: asCockpit (everything else lives inside it; the app's Assistant already
   owns other as* names). Written up in docs/alpha-centauri-cockpit.md; tested by tools/as-lab/cockpit_test.html.

   const ck = asCockpit(container, settings, report, options)
     container  an empty element with a size (wide about 900 x 420 points, compact about 560 x 300; under 760 wide = compact)
     settings   the instrument's settings by the contract's ids (docs/alpha-centauri-instrument.md, section 2): numbers,
                choices as their words ('Delta', 'Flight', '1/8'), mode as its word, asel 1..3, suboct 0 -1 -2, aims as lists of ids
     report     the engine's display report, changed in place by the caller: wave (256), flags, nf, amp[3], ferr, abd, f1, f2,
                voices, and if the engine has them env, syl, benv, mod (without them the cockpit works them out)
     options    set(id, value)   called when the player moves a control (without it the value is written into settings)
                kick()           ask the frame scheduler for a frame (without it the cockpit runs its own animation frames)
                readout(text)    the name and value being moved, for the device's title strip
                sample(file)     a file was dropped on the reactor
                storeB()         the Store button of State B
                isotopes         the wavetable names for the Isotope choice ('Sample' is added)
                reduced, dpr, width, height, auto (step the level of detail by the measured cost)
   ck.draw(now)   one frame, now in seconds; returns true while it still needs frames (sound, a pull, a skipped frame)
   ck.changed(id) a setting was changed from outside (no id: all of them, for example a preset)
   ck.resize(w,h) the container changed size (no numbers: it reads the container once)
   ck.setLod(n)   level of detail 0 full, 1 cheaper, 2 cheaper on every second frame
   ck.setCalm(b)  reduced motion      ck.report(r) another report object      ck.wake() ask for a frame      ck.destroy() */
function asCockpit(host,S,R,opt){
'use strict';
opt=opt||{};S=S||{};R=R||{};
const TAU=Math.PI*2,BLUE='#63ccff',LILAC='#c4b5ff',AMB='#ff8a3c',AC=['#b68cff','#5ff0d0','#ffb45e'],INK='#d3dbec',MUT='#a3aecb';
const AS_NOTES=['1/32','1/16','1/8','1/8 dotted','1/4','1/2','1/1','2/1'];
const AS_P={glide:['Glide',0,2000,0,'ms',2],tune:['Tune',-36,36,0,'st',0,1],fine:['Fine',-100,100,0,'ct',0,1],voices:['Voices',1,8,4,'',0,1],len:['Length',5,8000,90,'ms',1],ticks:['Emissions',1,32,1,'',0,1],drift:['Drift',0,100,20,'%'],
 ipos:['Position',0,100,0,'%'],sstart:['Sample start',0,100,0,'%'],ssize:['Sample size',1,100,10,'%'],charge:['Charge',.25,32,1,'x',1],ctrack:['Key follow',0,100,100,'%'],half:['Half-life',2,100,100,'%'],
 stab:['Stability',0,100,100,'%'],seed:['Seed',0,999,115,'',0,1],fiss:['Fission',1,8,1,'',0,1],fus:['Fusion',0,100,0,'%'],e115:['Element 115',0,150,50,'%'],sub:['Sub',-90,0,-90,'dB'],
 cenv:['Charge sweep',-4,4,3,'oct'],ctime:['Sweep time',5,2000,50,'ms',1],
 a1:['Bend level',-90,0,0,'dB'],a1amt:['Mass',0,100,0,'%'],lens:['Lens',0,100,50,'%'],folds:['Folds',0,8,0,''],
 a2:['Lattice level',-90,0,-90,'dB'],a2amt:['Strike',0,100,50,'%'],lshape:['Shape',0,100,0,'%'],lsize:['Lattice size',.25,8,1,'x',1,0,'Size'],lring:['Ring',10,8000,400,'ms',1],
 a3:['Beam level',-90,0,-90,'dB'],a3amt:['Feedback',0,99,60,'%'],bsweep:['Sweep',-5,5,2,'oct'],btime:['Beam time',5,2000,80,'ms',1,0,'Time'],
 focus:['Focus',0,100,100,'%'],
 e1x:['Emitter 1 left to right',-100,100,0,''],e1y:['Emitter 1 dark to bright',-100,100,0,''],e2x:['Emitter 2 left to right',-100,100,0,''],e2y:['Emitter 2 dark to bright',-100,100,0,''],
 e3x:['Emitter 3 left to right',-100,100,0,''],e3y:['Emitter 3 dark to bright',-100,100,0,''],
 tseed:['Talk seed',0,999,51,'',0,1],lang:['Language',0,100,70,'%'],tongue:['Tongue',5,500,60,'ms',1],throat:['Throat',-12,12,0,'st'],talk:['Talk amount',0,100,0,'%'],
 abdep:['Pull depth',.5,5,2,'oct',0,0,'Depth'],abtime:['Pull time',50,8000,1000,'ms',1,0,'Time'],abwob:['Wobble',0,100,40,'%'],abrate:['Wobble rate',1,40,8,'Hz',1,0,'Rate'],absnap:['Snap',0,1000,30,'ms'],
 space:['Space',0,100,0,'%'],shim:['Shimmer',0,100,0,'%'],echo:['Echo',0,100,0,'%'],efb:['Echo feedback',0,90,30,'%'],level:['Level',-24,12,-6,'dB'],morph:['Morph',0,100,0,'%'],
 w1rate:['Wave 1 rate',.02,40,1,'Hz',1,0,'Rate 1'],w1amt:['Wave 1 amount',-100,100,0,'%',0,0,'Amount 1'],w2rate:['Wave 2 rate',.02,40,1,'Hz',1,0,'Rate 2'],w2amt:['Wave 2 amount',-100,100,0,'%',0,0,'Amount 2'],
 aa:['Attack',0,10,.001,'s',2],ah:['Hold',0,10,0,'s',2],ad:['Decay',0,10,.25,'s',2],as:['Sustain',0,100,0,'%'],ar:['Release',0,10,.05,'s',2],
 ma:['Envelope 2 attack',0,10,.001,'s',2,0,'Attack 2'],mh:['Envelope 2 hold',0,10,0,'s',2,0,'Hold 2'],md:['Envelope 2 decay',0,10,.25,'s',2,0,'Decay 2'],ms:['Envelope 2 sustain',0,100,0,'%',0,0,'Sustain 2'],mr:['Envelope 2 release',0,10,.05,'s',2,0,'Release 2'],
 mamt:['Envelope 2 amount',-100,100,0,'%',0,0,'Amount 2']};
const AS_C={shot:['One-shot',null,0],mono:['Mono',null,1],lsync:['Length sync',['Free','Sync'],0],lnote:['Length note',AS_NOTES,1],
 iso:['Isotope',(opt.isotopes||['Core','Hollow','Prime','Shard']).concat('Sample'),0],suboct:['Sub octave',['0','-1','-2'],1],subiso:['Sub same isotope',null,0,'Same isotope'],plock:['Phase lock',null,1],
 config:['Config',['Omicron','Delta'],1],asel:['Selected amplifier',['Bend','Lattice','Beam'],0],lfix:['Lattice fixed',null,0,'Fixed'],bpol:['Polarity',['Odd','All'],1],
 fshape:['Spread',['Detune','Interval','Time'],0],belly:['Belly first',null,1],
 rand:['Random syllables',null,1,'Random'],tstep:['Talk step',AS_NOTES,2,'Step'],tsync:['Talk step sync',['Free','Note'],1,'Step sync'],
 abdir:['Pull direction',['Up','Down'],0,'Direction'],absync:['Pull sync',['Free','Note'],1,'Sync'],abnote:['Pull note',AS_NOTES,6,'Note'],abhold:['Pull hold',null,0,'Hold'],abmw:['Pull with the mod wheel',null,0,'Mod wheel'],
 enote:['Echo time',AS_NOTES,3],w1sync:['Wave 1 sync',null,0,'Sync 1'],w1shape:['Wave 1 shape',['Sine','Triangle','Saw','Square','Flight'],0,'Shape 1'],
 w2sync:['Wave 2 sync',null,0,'Sync 2'],w2shape:['Wave 2 shape',['Sine','Triangle','Saw','Square','Flight'],0,'Shape 2']};
const AS_AIM={w1to:['Wave 1 aims','Aims 1','w1amt'],w2to:['Wave 2 aims','Aims 2','w2amt'],mto:['Envelope 2 aims','Aims 2','mamt']};
const AS_ISO=AS_C.iso[1].length-1,AS_FO=[0,-1,1],AS_NOMOD={},AS_Z256=new Float32Array(256),AS_Z8=new Uint8Array(8),AS_Z3=new Float32Array(3);
const P={mode:1,abd:0,text:'',sname:'',w1to:[],w2to:[],mto:[]};
const AS_MODES=['Hover','Pulse','Tick','Beam','Warp','Talk'];
/* The tray's eight stations. g = the decoration glyph. An id that the layout already has on the face is left out of the tray. */
const AS_ST=[{n:'Voice',g:3,ids:['shot','voices','mono','glide','tune','fine','len','lsync','lnote','ticks','drift']},
 {n:'Reactor',g:7,ids:['iso','ipos','sstart','ssize','ctrack','seed','plock','cenv','ctime','sub','suboct','subiso','fiss','fus','e115']},
 {n:'Amplifiers',g:16,ids:['config','lens','folds','lshape','lsize','lfix','lring','bsweep','btime','bpol','fshape','belly','a1','a2','a3']},
 {n:'Transmission',s:'Talk',g:12,ids:['talk','rand','tseed','lang','tongue','throat','tstep','tsync']},
 {n:'Abduction',g:33,ids:['abdir','abdep','abtime','absync','abnote','abwob','abrate','absnap','abhold','abmw']},
 {n:'Field',g:25,ids:['space','shim','echo','enote','efb','level','morph','setb']},
 {n:'Waves',g:19,ids:['w1rate','w1sync','w1shape','w1amt','w1to','w2rate','w2sync','w2shape','w2amt','w2to']},
 {n:'Envelopes',g:28,ids:['aa','ah','ad','as','ar','ma','mh','md','ms','mr','mamt','mto']}];
const asStOf={};AS_ST.forEach((s,i)=>s.ids.forEach(id=>asStOf[id]=i));
for(const id of ['charge','half','stab'])asStOf[id]=1;for(const id of ['a1amt','a2amt','a3amt','focus'])asStOf[id]=2;
function asN(id){const d=AS_P[id],v=P[id];return d[5]===1?Math.log(v/d[1])/Math.log(d[2]/d[1]):d[5]===2?Math.sqrt((v-d[1])/(d[2]-d[1])):(v-d[1])/(d[2]-d[1])}
function asDen(id,n){const d=AS_P[id];n=n<0?0:n>1?1:n;let v=d[5]===1?d[1]*Math.pow(d[2]/d[1],n):d[5]===2?d[1]+(d[2]-d[1])*n*n:d[1]+(d[2]-d[1])*n;if(d[6])v=Math.round(v/d[6])*d[6];return v}
function asSetN(id,n){P[id]=asDen(id,n);asEmit(id);asRead(id);asTouch(id)}
function asSetC(id,v){const c=AS_C[id],n=c[1]?c[1].length:2;P[id]=((v%n)+n)%n;asEmit(id);asRead(id);asTouch(id)}
function asName(id){return (AS_P[id]||AS_C[id]||AS_AIM[id]||[id])[0]}
function asShort(id){const d=AS_P[id];if(d)return d[7]||d[0];const c=AS_C[id];if(c)return c[3]||c[0];return AS_AIM[id]?AS_AIM[id][1]:id}
function asFmt(id){const c=AS_C[id];if(c)return c[1]?(id==='iso'&&P.iso===AS_ISO&&P.sname?'sample '+P.sname:c[1][P[id]]):P[id]?'on':'off';
  const d=AS_P[id],v=P[id],a=Math.abs(v);return (a>=100||d[6]?v.toFixed(0):a>=10?v.toFixed(1):a>=1?v.toFixed(2):v.toFixed(3))+(d[4]?' '+d[4]:'')}
function asSay(t){if(opt.readout)opt.readout(t)}
function asRead(id){asSay(asName(id)+'  '+asFmt(id))}
function asClamp(v,a,b){return v<a?a:v>b?b:v}
/* settings in (the contract's values to the cockpit's own: a choice is kept as its index) and out again */
function asIn(id){const v=S[id];
  if(id==='mode'){const i=typeof v==='number'?v|0:AS_MODES.indexOf(v);return i<0||i>5?1:i}
  const d=AS_P[id];if(d)return typeof v==='number'&&v===v?(v<d[1]?d[1]:v>d[2]?d[2]:v):d[3];
  const c=AS_C[id];if(v===undefined||v===null)return c[2];
  if(id==='asel')return v>=1&&v<=3?(v|0)-1:0;
  if(id==='suboct')return v<=0&&v>=-2?(-v)|0:1;
  if(!c[1])return v&&v!=='off'?1:0;
  if(typeof v==='number'||typeof v==='boolean'){const n=+v|0;return n<0?0:n>=c[1].length?c[1].length-1:n}
  const t=String(v).toLowerCase();for(let i=0;i<c[1].length;i++)if(c[1][i].toLowerCase()===t)return i;return c[2]}
function asOut(id){if(id==='mode')return typeof S.mode==='number'?P.mode:AS_MODES[P.mode];
  if(id==='abd')return P.abd;if(id==='text')return P.text;if(AS_AIM[id])return P[id].slice();
  if(AS_P[id])return P[id];const c=AS_C[id],v=P[id],was=typeof S[id];
  if(id==='asel')return v+1;if(id==='suboct')return v?-v:0;
  if(was==='boolean')return !!v;if(!c[1]||was==='number')return v;
  return id==='iso'&&v===AS_ISO?'sample':c[1][v]}
function asEmit(id){const v=asOut(id);if(opt.set)opt.set(id,v);else S[id]=v}
function asPull(id){
  if(id==='mode')P.mode=asIn('mode');else if(id==='abd')P.abd=S.abd?1:0;else if(id==='text')P.text=String(S.text||'').slice(0,200);else if(id==='sname')P.sname=String(S.sname||'');
  else if(AS_AIM[id])P[id]=Array.isArray(S[id])?S[id].filter(t=>AS_P[t]).slice(0,3):[];
  else if(AS_P[id]||AS_C[id])P[id]=asIn(id);else return 0;return 1}
function asPullAll(){for(const k in AS_P)asPull(k);for(const k in AS_C)asPull(k);for(const k in AS_AIM)asPull(k);asPull('mode');asPull('abd');asPull('text');asPull('sname')}
asPullAll();

/* The display report. asRep is the cockpit's own copy of the numbers (filled each frame, nothing is made); what the engine
   does not send is worked out: env from the amplifiers' levels, syl from the vowel changing, benv from the note's start. */
let asMo=AS_NOMOD,asRng=115,asCalm=opt.reduced!==undefined?!!opt.reduced:!!(window.matchMedia&&window.matchMedia('(prefers-reduced-motion: reduce)').matches),asT10=-1;
const asRep={wave:AS_Z256,flags:AS_Z8,amp:AS_Z3,nf:1,ferr:0,abd:0,f1:500,f2:1500,voices:0,env:0,syl:0,benv:0};
const asSt={t:0,age:9,note:-9,syl:-9,pe:0,pf:0};
function asRand(){asRng=(Math.imul(asRng,1664525)+1013904223)>>>0;return asRng/4294967296}
function asV(id){const o=asMo[id];if(!o)return P[id];return asDen(id,asN(id)+o)}
function asAims(){}
function asWob(){return asCalm?0:Math.sin(asSt.t*P.abrate*TAU)}
function asTrack(now){const r=asRep,s=asSt;s.t=now;asMo=R.mod||AS_NOMOD;r.wave=R.wave||AS_Z256;r.flags=R.flags||AS_Z8;r.amp=R.amp||AS_Z3;
  r.nf=asClamp((R.nf||P.fiss)|0,1,8);r.ferr=asClamp(R.ferr||0,0,1);r.abd=asClamp(R.abd||0,0,1);r.f1=R.f1||500;r.f2=R.f2||1500;r.voices=R.voices||0;
  let e=R.env;if(e===undefined){e=0;if(r.voices>0){const a=r.amp;e=a[0]>a[1]?a[0]:a[1];if(a[2]>e)e=a[2]}}e=e>1?1:e<.002||e!==e?0:e;
  if(e>s.pe+.25||(e>0&&s.pe===0))s.note=now;s.pe=e;r.env=e;
  r.benv=R.benv!==undefined?R.benv:Math.exp(-(now-s.note)/(P.btime/1000)*3);
  let sy=R.syl;if(sy===undefined){sy=r.syl;const f=r.f1+r.f2*.37;if(e>0&&(f>s.pf*1.03||f<s.pf*.97)){sy++;s.pf=f}}
  if(sy!==r.syl){r.syl=sy;s.syl=now}s.age=now-s.syl}

/* =====================================================================================================
   The glyph alphabet: 40 signs on a six-point ring (points 0..5, 0 on top, clockwise; 6 = the centre).
   A sign is a few tokens: 'ab' a stroke from point a to b, 'aXY' an arc on the ring from X clockwise to Y,
   'dX' a dot on point X, 'o' a small ring in the centre. Invented here; decoration only.
   ===================================================================================================== */
const AS_GL=['03 d1','06 62 64','01 12 63','a02 63','a04 d6','05 52 23','06 a24','o 03','o a13 a40','14 d0 d3',
 '02 24 d6','36 61 65','a15 13 35','01 34 d6','06 61 a23','o 60 d3','25 a50 d1','04 46 62','a03 36','12 45 o',
 '03 14 d5','06 a51','23 34 60','a24 a51 d6','05 01 63','o a02 a35','13 36 65','02 35 d6','a14 d0 46','50 01 12 d3',
 '36 a50 a12','04 15 d2','o 61 63 65','a05 d6','03 a12 a45','24 46 d0 d1','06 63 a42','12 23 34 d0','a30 61','o d0 d2 d4'];
function asGlyph(c,i,x,y,s){const t=AS_GL[i%40].split(' ');c.lineWidth=s*.16;c.lineCap='round';c.lineJoin='round';
  const px=k=>k===6?x:x+s*Math.sin(k*TAU/6),py=k=>k===6?y:y-s*Math.cos(k*TAU/6);
  for(const k of t){c.beginPath();
    if(k==='o'){c.arc(x,y,s*.3,0,TAU);c.stroke()}
    else if(k[0]==='a'){c.arc(x,y,s,-Math.PI/2+(+k[1])*TAU/6,-Math.PI/2+(+k[2])*TAU/6);c.stroke()}
    else if(k[0]==='d'){c.arc(px(+k[1]),py(+k[1]),s*.15,0,TAU);c.fill()}
    else{c.moveTo(px(+k[0]),py(+k[0]));c.lineTo(px(+k[1]),py(+k[1]));c.stroke()}}}
/* one sign per syllable of the typed text; '.', ',' and '-' are a rest (an empty place on the strip) */
let asSyl=[];
function asSyls(){const t=P.text.toUpperCase().replace(/[^A-Z .,\-]/g,'');asSyl=[];let n=0,h=0;
  for(let i=0;i<=t.length;i++){const ch=t[i],rest=ch==='.'||ch===','||ch==='-',gap=!ch||ch===' '||rest;if(!gap){h=h*7+t.charCodeAt(i);n++}
    if(n&&(gap||n>=3||'AEIOUY'.indexOf(ch)>=0)){asSyl.push((h+n*13)%40);n=0;h=0}if(rest)asSyl.push(-1)}
  if(!asSyl.length)asSyl.push(0)}

/* Pictures made once and shared by every cockpit on the page: soft lights, the beams, the glyph atlas, the cone of light. */
const asSp=[],asBm=[];let asAtlas=null,asConeSp=null;
function asSprites(){
  for(const col of [BLUE,LILAC,AC[0],AC[1],AC[2],AMB,'#ffffff']){const cv=document.createElement('canvas');cv.width=cv.height=64;const c=cv.getContext('2d'),g=c.createRadialGradient(32,32,0,32,32,32);
    g.addColorStop(0,'#fff');g.addColorStop(.18,col);g.addColorStop(1,'rgba(0,0,0,0)');c.globalAlpha=.9;c.fillStyle=g;c.fillRect(0,0,64,64);asSp.push(cv)}
  /* a beam is one small picture (a bright core in a soft edge), stretched and turned along its line: no path to stroke */
  for(const [col,core] of [[AC[0],'#e6d4ff'],[AC[1],'#cffff2'],[AC[2],'#ffe6c4']]){const cv=document.createElement('canvas');cv.width=4;cv.height=32;const c=cv.getContext('2d'),g=c.createLinearGradient(0,0,0,32);
    g.addColorStop(0,'rgba(0,0,0,0)');g.addColorStop(.3,col);g.addColorStop(.46,col);g.addColorStop(.5,core);g.addColorStop(.54,col);g.addColorStop(.7,col);g.addColorStop(1,'rgba(0,0,0,0)');c.fillStyle=g;c.fillRect(0,0,4,32);
    c.globalCompositeOperation='destination-in';const m=c.createLinearGradient(0,0,0,32);m.addColorStop(0,'rgba(0,0,0,0)');m.addColorStop(.38,'rgba(0,0,0,.3)');m.addColorStop(.47,'#000');m.addColorStop(.53,'#000');m.addColorStop(.62,'rgba(0,0,0,.3)');m.addColorStop(1,'rgba(0,0,0,0)');c.fillStyle=m;c.fillRect(0,0,4,32);asBm.push(cv)}
  asAtlas=document.createElement('canvas');asAtlas.width=48*40;asAtlas.height=48;let c=asAtlas.getContext('2d');c.strokeStyle=c.fillStyle='#a8e4ff';
  for(let i=0;i<40;i++)asGlyph(c,i,i*48+24,24,15);
  asConeSp=document.createElement('canvas');asConeSp.width=128;asConeSp.height=256;c=asConeSp.getContext('2d');
  const g=c.createLinearGradient(0,0,0,256);g.addColorStop(0,'rgba(180,235,255,.95)');g.addColorStop(.7,'rgba(99,204,255,.35)');g.addColorStop(1,'rgba(99,204,255,0)');
  c.filter='blur(3px)';c.fillStyle=g;c.beginPath();c.moveTo(60,0);c.lineTo(68,0);c.lineTo(122,256);c.lineTo(6,256);c.fill();
}
if(asCockpit.kit){const k=asCockpit.kit;for(const x of k.sp)asSp.push(x);for(const x of k.bm)asBm.push(x);asAtlas=k.at;asConeSp=k.co}
else{asSprites();asCockpit.kit={sp:asSp.slice(),bm:asBm.slice(),at:asAtlas,co:asConeSp}}

/* =====================================================================================================
   Drawing kit: the moulded skin, hollows, wells, the dome, crystals, knobs, pills, the three bay controls.
   ===================================================================================================== */
let asS=1,asK=1,asFs=9.5;
function asBlob(c,p){const n=p.length/2,t=1/6;c.beginPath();c.moveTo(p[0],p[1]);
  for(let i=0;i<n;i++){const a=((i-1+n)%n)*2,b=i*2,d=((i+1)%n)*2,e=((i+2)%n)*2;
    c.bezierCurveTo(p[b]+(p[d]-p[a])*t,p[b+1]+(p[d+1]-p[a+1])*t,p[d]-(p[e]-p[b])*t,p[d+1]-(p[e+1]-p[b+1])*t,p[d],p[d+1])}c.closePath()}
function asBlur(c,px){c.filter='blur('+(px*asS).toFixed(1)+'px)'}
function asSkin(c,p,y0,y1,lift){c.save();asBlob(c,p);const g=c.createLinearGradient(0,y0,0,y1);g.addColorStop(0,lift?'#2a3348':'#1a2030');g.addColorStop(.3,lift?'#141926':'#0e121c');g.addColorStop(1,'#06070c');
  c.fillStyle=g;c.fill();c.clip();asBlur(c,5);c.lineWidth=6;c.strokeStyle='rgba(150,180,240,.45)';c.translate(0,5);asBlob(c,p);c.stroke();
  c.translate(0,-12);c.lineWidth=12;c.strokeStyle='rgba(0,0,0,.8)';asBlob(c,p);c.stroke();c.restore()}
function asSheen(c,x,y,rx,ry,rot,a){c.save();asBlur(c,9);c.fillStyle='rgba(140,170,240,'+a+')';c.beginPath();c.ellipse(x,y,rx,ry,rot,0,TAU);c.fill();c.restore()}
/* a seat: a shallow hollow pressed into the metal, dark on its upper side and catching light on its lower lip */
function asHollow(c,x,y,rx,ry){c.save();asBlur(c,7);c.fillStyle='rgba(0,0,0,.7)';c.beginPath();c.ellipse(x,y-3,rx,ry,0,0,TAU);c.fill();
  c.strokeStyle='rgba(140,170,240,.34)';c.lineWidth=5;c.beginPath();c.ellipse(x,y+2,rx,ry,0,.2,Math.PI-.2);c.stroke();c.restore()}
function asWell(c,x,y,r){c.save();c.beginPath();c.arc(x,y,r,0,TAU);const g=c.createRadialGradient(x,y-r*.3,r*.2,x,y,r);g.addColorStop(0,'#030408');g.addColorStop(1,'#0a0d16');c.fillStyle=g;c.fill();c.clip();
  asBlur(c,4);c.lineWidth=6;c.strokeStyle='rgba(0,0,0,.95)';c.beginPath();c.arc(x,y+4,r,0,TAU);c.stroke();c.strokeStyle='rgba(140,170,235,.4)';c.lineWidth=3;c.beginPath();c.arc(x,y-3,r,0,TAU);c.stroke();c.restore()}
function asCaps(c,x,y,w,h){const r=h/2;c.beginPath();c.arc(x+r,y+r,r,Math.PI/2,Math.PI*1.5);c.arc(x+w-r,y+r,r,-Math.PI/2,Math.PI/2);c.closePath()}
function asSlot(c,t){c.save();asCaps(c,t.x,t.y,t.w,t.h);const g=c.createLinearGradient(0,t.y,0,t.y+t.h);g.addColorStop(0,'#04050a');g.addColorStop(1,'#0b0e17');c.fillStyle=g;c.fill();c.clip();
  asBlur(c,4);c.lineWidth=7;c.strokeStyle='rgba(0,0,0,.95)';c.translate(0,5);asCaps(c,t.x,t.y,t.w,t.h);c.stroke();c.translate(0,-9);c.lineWidth=3;c.strokeStyle='rgba(140,170,235,.35)';asCaps(c,t.x,t.y,t.w,t.h);c.stroke();c.restore()}
function asDomePath(c,q){c.beginPath();c.arc(q.x,q.y,q.r,Math.PI,0);c.ellipse(q.x,q.y,q.r,q.r*.2,0,0,Math.PI)}
function asDome(c,g){const x=g.x,y=g.y,r=g.r;c.save();asDomePath(c,g);
  const gr=c.createRadialGradient(x-r*.3,y-r*.6,r*.05,x,y-r*.2,r*1.05);gr.addColorStop(0,'rgba(120,165,245,.26)');gr.addColorStop(.6,'rgba(28,38,66,.5)');gr.addColorStop(1,'rgba(6,8,16,.95)');
  c.fillStyle=gr;c.fill();c.lineWidth=1;c.strokeStyle='rgba(150,195,255,.55)';c.stroke();c.clip();asBlur(c,3);c.fillStyle='rgba(225,238,255,.32)';
  c.beginPath();c.ellipse(x-r*.4,y-r*.62,r*.24,r*.08,-.7,0,TAU);c.fill();c.restore()}
function asLab(c,t,x,y,al,col){c.font='500 '+asFs.toFixed(1)+'px Inter,system-ui,sans-serif';c.textAlign=al||'center';c.textBaseline='middle';c.fillStyle=col||INK;c.fillText(t,x,y)}
function asSec(c,t,x,y,gi){c.globalAlpha=.55;c.drawImage(asAtlas,gi*48,0,48,48,x-7,y-7,14,14);c.globalAlpha=1;asLab(c,t,x+11,y,'left',MUT)}
const AS_CP=[-.42,0,-.5,.55,-.12,1,.3,.82,.5,.3,.38,0];
function asCryPath(c,w,h){c.beginPath();for(let i=0;i<6;i++){const x=AS_CP[i*2]*w,y=-AS_CP[i*2+1]*h;i?c.lineTo(x,y):c.moveTo(x,y)}c.closePath()}
function asCry(c,x,y,w,h,v,hot){c.save();c.translate(x,y);
  c.globalAlpha=.12+.5*v;c.drawImage(asSp[hot?0:1],-w*1.3,-w*.75,w*2.6,w*1.3);c.globalAlpha=1;
  asCryPath(c,w,h);c.fillStyle='rgba(15,20,33,.95)';c.fill();c.save();c.clip();
  if(v>.001){const g=c.createLinearGradient(0,0,0,-h*v);g.addColorStop(0,hot?BLUE:LILAC);g.addColorStop(1,hot?'rgba(99,204,255,.5)':'rgba(196,181,255,.45)');c.fillStyle=g;c.fillRect(-w,-h*v,2*w,h*v);
    c.fillStyle='rgba(255,255,255,.85)';c.fillRect(-w,-h*v-.6,2*w,1.2)}
  c.fillStyle='rgba(0,0,0,.30)';c.beginPath();c.moveTo(-.08*w,0);c.lineTo(-.12*w,-h);c.lineTo(.3*w,-.82*h);c.lineTo(.5*w,-.3*h);c.lineTo(.38*w,0);c.fill();
  c.fillStyle='rgba(255,255,255,.12)';c.beginPath();c.moveTo(-.12*w,-h);c.lineTo(.3*w,-.82*h);c.lineTo(.1*w,-.58*h);c.fill();c.restore();
  c.lineWidth=.6;c.strokeStyle='rgba(205,220,255,.3)';c.beginPath();c.moveTo(-.08*w,0);c.lineTo(-.12*w,-h);c.moveTo(.1*w,-.58*h);c.lineTo(.5*w,-.3*h);c.moveTo(.1*w,-.58*h);c.lineTo(-.12*w,-h);c.stroke();
  asCryPath(c,w,h);c.lineWidth=.8;c.strokeStyle=hot?'rgba(160,225,255,.9)':'rgba(205,215,255,.55)';c.stroke();c.restore()}
function asKnob(c,x,y,r,v,hot,bi){const g=c.createRadialGradient(x-r*.3,y-r*.45,r*.1,x,y,r);g.addColorStop(0,'#3d4866');g.addColorStop(.55,'#161b29');g.addColorStop(1,'#07080d');c.fillStyle=g;c.beginPath();c.arc(x,y,r,0,TAU);c.fill();
  const a0=.75*Math.PI,a=a0+1.5*Math.PI*v,am=bi?a0+.75*Math.PI:a0;c.lineWidth=1.6;c.lineCap='round';c.strokeStyle='rgba(125,140,180,.3)';c.beginPath();c.arc(x,y,r+3.2,a0,a0+1.5*Math.PI);c.stroke();
  c.strokeStyle=hot?BLUE:LILAC;c.beginPath();c.arc(x,y,r+3.2,Math.min(am,a),Math.max(am,a)+.001);c.stroke();c.beginPath();c.moveTo(x+Math.cos(a)*r*.4,y+Math.sin(a)*r*.4);c.lineTo(x+Math.cos(a)*r*.82,y+Math.sin(a)*r*.82);c.stroke()}
/* a pill moulded into the skin: a switch (lit when on) or a choice (shows its word) */
function asPill(c,x,y,w,h,on,hot,t){asCaps(c,x-w/2,y-h/2,w,h);const g=c.createLinearGradient(0,y-h/2,0,y+h/2);g.addColorStop(0,on?'#1d4466':'#232b40');g.addColorStop(1,on?'#0c2238':'#090b12');c.fillStyle=g;c.fill();
  c.lineWidth=on||hot?1.2:.8;c.strokeStyle=hot?BLUE:on?'rgba(120,205,255,.85)':'rgba(150,165,205,.45)';c.stroke();
  if(t)asLab(c,t,x,y+.5,'center',on?'#e6f6ff':INK);else{c.fillStyle=on?'#bfeaff':'#59627c';c.beginPath();c.arc(x+(on?w/2-h/2:-w/2+h/2),y,h*.26,0,TAU);c.fill();if(on){c.globalAlpha=.6;c.drawImage(asSp[0],x+w/2-h/2-h*.6,y-h*.6,h*1.2,h*1.2);c.globalAlpha=1}}}
function asModeShape(c,i,x,y,s){c.beginPath();
  if(i===0){c.moveTo(x-s,y);c.bezierCurveTo(x-s*.4,y-s*.6,x+s*.4,y+s*.6,x+s,y);c.stroke()}
  else if(i===1){c.lineWidth*=2.8;c.moveTo(x-s*.3,y);c.lineTo(x+s*.3,y);c.stroke()}
  else if(i===2){for(let j=0;j<3;j++){c.beginPath();c.arc(x-s*.7+j*s*.7,y+(1-j)*s*.3,s*(.3-j*.08),0,TAU);c.fill()}}
  else if(i===3){c.moveTo(x-s*.85,y+s*.6);c.lineTo(x+s*.45,y-s*.35);c.stroke();c.beginPath();c.arc(x+s*.65,y-s*.5,s*.2,0,TAU);c.fill()}
  else if(i===4){c.moveTo(x-s,y+s*.6);c.bezierCurveTo(x+s*.2,y+s*.6,x+s*.7,y+s*.1,x+s*.8,y-s*.8);c.stroke()}
  else{c.arc(x-s*1.1,y,s*.9,-.75,.75);c.stroke();c.beginPath();c.arc(x+s*1.1,y,s*.9,Math.PI-.75,Math.PI+.75);c.stroke();c.beginPath();c.arc(x,y,s*.15,0,TAU);c.fill()}}
/* The three bay controls: each draws what it does to the sound. a = brightness (resting line or lit by the amplifier). */
function asBendLine(c,b,a,col){const r=b.r,m=asV('a1amt')/100,lx=(asV('lens')/100*2-1)*.6,fo=P.folds;c.beginPath();
  for(let i=0;i<=28;i++){const u=-1+i/14,d=u-lx,y=b.y+r*.25-m*r*.8*Math.exp(-d*d*9)+(d>0?fo/8*r*.16*Math.sin(d*(2+fo)*4):0);i?c.lineTo(b.x+u*r*.86,y):c.moveTo(b.x+u*r*.86,y)}
  c.strokeStyle=col;c.globalAlpha=a;c.lineWidth=1.2;c.stroke()}
function asBendStill(c,b){const r=b.r,lx=b.x+(P.lens/100*2-1)*.6*r*.86,m=P.a1amt/100;c.save();c.beginPath();c.arc(b.x,b.y,r-2,0,TAU);c.clip();
  c.strokeStyle='rgba(120,140,190,.25)';c.lineWidth=.6;c.beginPath();c.moveTo(b.x-r,b.y+r*.25);c.lineTo(b.x+r,b.y+r*.25);c.stroke();
  const hw=r*(.1+.14*m),hh=r*.62;c.beginPath();c.moveTo(lx,b.y-hh);c.quadraticCurveTo(lx+hw*2,b.y,lx,b.y+hh);c.quadraticCurveTo(lx-hw*2,b.y,lx,b.y-hh);
  c.fillStyle='rgba(150,200,255,.10)';c.fill();c.strokeStyle='rgba(170,215,255,.6)';c.lineWidth=.8;c.stroke();asBendLine(c,b,.55,AC[0]);c.restore();c.globalAlpha=1}
let asLx=0,asLy=0;
function asLatSet(i,s){if(s===0){asLx=((i&3)-1.5)*.42;asLy=((i>>2)-1)*.5}else if(s===1){const row=i>>2;asLx=((i&3)-1.5+(row&1?.25:-.25))*.42;asLy=(row-1)*.42}
  else if(s===2){const r=Math.sqrt((i+.6)/12)*.82,a=i*2.39996;asLx=r*Math.cos(a);asLy=r*Math.sin(a)}else{const a=i/12*TAU-Math.PI/2;asLx=.74*Math.cos(a);asLy=.74*Math.sin(a)}}
function asLat(i){const sh=asV('lshape')/100*3,s=Math.min(2,sh|0),f=sh-s;asLatSet(i,s);const x=asLx,y=asLy;asLatSet(i,s+1);const z=.6+.4*Math.min(1,Math.log2(P.lsize*4)/5+.3);asLx=(x+(asLx-x)*f)*z;asLy=(y+(asLy-y)*f)*z}
function asLatStill(c,b){const r=b.r*.9;c.strokeStyle='rgba(95,240,208,.35)';c.lineWidth=.6;c.beginPath();
  for(let i=0;i<12;i++){asLat(i);const x=b.x+asLx*r,y=b.y+asLy*r;if((i&3)<3){asLat(i+1);c.moveTo(x,y);c.lineTo(b.x+asLx*r,b.y+asLy*r)}if(i<8){asLat(i+4);c.moveTo(x,y);c.lineTo(b.x+asLx*r,b.y+asLy*r)}}c.stroke();
  c.fillStyle='rgba(150,250,225,.8)';for(let i=0;i<12;i++){asLat(i);c.beginPath();c.arc(b.x+asLx*r,b.y+asLy*r,1.3,0,TAU);c.fill()}}
function asSweepStill(c,b){const r=b.r,px=b.x,py=b.y+r*.6,th=P.bsweep/5*1.25,L=r*1.35,tl=Math.log(P.btime/5)/Math.log(400);c.save();c.beginPath();c.arc(b.x,b.y,r-2,0,TAU);c.clip();
  c.fillStyle='rgba(255,180,94,.13)';c.beginPath();c.moveTo(px,py);c.arc(px,py,L,-Math.PI/2+Math.min(0,th),-Math.PI/2+Math.max(0,th));c.fill();
  c.strokeStyle='rgba(255,180,94,.6)';c.lineWidth=.8;c.beginPath();c.moveTo(px,py);c.lineTo(px+Math.sin(th)*L,py-Math.cos(th)*L);c.stroke();
  c.strokeStyle='rgba(200,210,235,.4)';c.setLineDash([1.5,2.5]);c.beginPath();c.moveTo(px,py);c.lineTo(px,py-L);c.stroke();c.setLineDash([]);
  c.strokeStyle='rgba(255,180,94,.5)';c.beginPath();c.arc(px,py,r*(.35+.55*tl),-Math.PI/2+Math.min(0,th),-Math.PI/2+Math.max(0,th));c.stroke();
  c.fillStyle=AC[2];c.beginPath();c.arc(px,py,2,0,TAU);c.fill();c.restore()}

/* =====================================================================================================
   The layouts. Units are layout points: wide 900 x 420, compact 560 x 300 (its own layout, not the wide one scaled).
   re reactor, ho hologram, fp where the beams meet, bay[3] and their name tags bl, em emitter plate, tx glyph strip, ti text box,
   co cone, ab abduct button, cry crystals, kn face knobs, sw face switches, md mode shapes, sk the two skins, tr the tray, sec section names.
   ===================================================================================================== */
const AS_BG=['lens','lshape','bsweep'],AS_BG2=['folds','lsize','btime'],AS_AMT=['a1amt','a2amt','a3amt'],AS_LV=['a1','a2','a3'],AS_BN=['Bend','Lattice','Beam'];
function asGeo(cp){return cp?{W:560,H:300,fs:10,kr:10,cp:1,
  re:{x:280,y:160,r:34},ho:{x:204,y:4,w:152,h:62},fp:{x:280,y:38},hr:{x:280,y:70,rx:58,ry:5},
  bay:[{x:62,y:172,r:28},{x:280,y:206,r:22},{x:498,y:172,r:28}],bl:[{x:62,y:210},{x:252,y:226,al:'right'},{x:498,y:210}],
  em:{x:280,y:98,rx:74,ry:20},tx:{x:12,y:56,w:180,h:22},ti:{x:12,y:82,w:180,h:16},co:{x:462,y:0,w:58,h:70},ab:{x:462,y:84,r:11},
  cry:[{id:'charge',x:190,y:198,w:18,h:44},{id:'half',x:222,y:188,w:18,h:42},{id:'stab',x:338,y:188,w:18,h:42},{id:'focus',x:370,y:198,w:18,h:44},
       {id:'a1amt',x:124,y:160,w:16,h:40},{id:'a2amt',x:316,y:232,w:13,h:26,lx:327,ly:226,al:'left'},{id:'a3amt',x:436,y:160,w:16,h:40}],
  kn:[{id:'level',x:528,y:26},{id:'e115',x:528,y:76}],sw:[],
  md:[0,1,2,3,4,5].map(i=>({x:24+i*33,y:20,r:11})),
  sk:[[-40,150,110,122,280,112,450,122,600,150,600,360,-40,360],[-40,172,100,138,280,128,460,138,600,172,600,360,-40,360]],
  tr:{x:8,y:236,w:544,h:60,n:7},sec:[]}
 :{W:900,H:420,fs:9.5,kr:11,cp:0,
  re:{x:450,y:234,r:50},ho:{x:320,y:8,w:260,h:92},fp:{x:450,y:58},hr:{x:450,y:106,rx:96,ry:7},
  bay:[{x:128,y:292,r:36},{x:450,y:306,r:30},{x:772,y:292,r:36}],bl:[{x:128,y:338},{x:450,y:346},{x:772,y:338}],
  em:{x:450,y:138,rx:112,ry:30},tx:{x:592,y:40,w:198,h:28},ti:{x:592,y:74,w:198,h:18},co:{x:846,y:0,w:80,h:118},ab:{x:846,y:132,r:15},
  cry:[{id:'charge',x:330,y:268,w:24,h:62},{id:'half',x:372,y:258,w:24,h:58},{id:'stab',x:528,y:258,w:24,h:58},{id:'focus',x:570,y:268,w:24,h:62},
       {id:'a1amt',x:206,y:262,w:22,h:54},{id:'a2amt',x:502,y:334,w:18,h:44},{id:'a3amt',x:694,y:262,w:22,h:54}],
  kn:[{id:'a1',x:186,y:318},{id:'fiss',x:252,y:304},{id:'fus',x:298,y:312},{id:'e115',x:346,y:318},{id:'a2',x:398,y:300},
      {id:'ipos',x:554,y:318},{id:'space',x:602,y:312},{id:'level',x:648,y:304},{id:'a3',x:714,y:318}],
  sw:[{id:'belly',x:668,y:134}],
  md:[{x:50,y:118,r:14},{x:94,y:98,r:14},{x:140,y:84,r:14},{x:188,y:76,r:14},{x:236,y:72,r:14},{x:284,y:74,r:14}],
  sk:[[-60,256,170,202,450,182,730,202,960,256,960,520,-60,520],[-60,284,150,226,450,208,750,226,960,284,960,520,-60,520]],
  tr:{x:20,y:354,w:860,h:62,n:12},sec:[['Mode',34,50,3],['Hologram',556,104,19],['Emitters',574,134,25],['Transmission',596,30,12],['Reactor',420,262,7]]}}
function asBase(c,g){
  let gr=c.createLinearGradient(0,0,0,g.H);gr.addColorStop(0,'#04050a');gr.addColorStop(1,'#0b0e18');c.fillStyle=gr;c.fillRect(-300,-300,g.W+600,g.H+600);
  /* the hull's ribs behind the console */
  c.strokeStyle='rgba(95,115,175,.13)';c.lineWidth=1;for(let i=0;i<5;i++){c.beginPath();c.ellipse(g.W/2,g.H*.7,g.W*(.22+i*.166),g.H*(.78+i*.086),0,Math.PI,TAU);c.stroke()}
  const s0=g.sk[0],s1=g.sk[1];asSkin(c,s0,s0[5]+10,g.H,0);asSkin(c,s1,s1[5]+20,g.H+10,1);
  /* the lip of the console and its sheen */
  c.save();asBlob(c,s1);c.clip();asBlur(c,1.2);c.strokeStyle='rgba(190,215,255,.30)';c.lineWidth=1.2;c.translate(0,2.5);asBlob(c,s1);c.stroke();c.restore();
  asSheen(c,g.W*.33,s1[5]+62,g.W*.16,g.H*.02,-.08,.10);asSheen(c,g.W*.71,s1[5]+84,g.W*.13,g.H*.018,.1,.08);
  /* three seats: a hollow around each amplifier bay, then its well */
  for(const b of g.bay)asHollow(c,b.x,b.y,b.r*1.75,b.r*1.3);
  for(const b of g.bay)asWell(c,b.x,b.y,b.r);
  asSlot(c,g.tr);
  /* the glass plate of the emitters, floating over the reactor */
  const e=g.em;c.beginPath();c.ellipse(e.x,e.y,e.rx,e.ry,0,0,TAU);gr=c.createRadialGradient(e.x,e.y-e.ry,10,e.x,e.y,e.rx);gr.addColorStop(0,'rgba(140,200,255,.10)');gr.addColorStop(1,'rgba(60,100,180,.03)');c.fillStyle=gr;c.fill();
  c.lineWidth=1;c.strokeStyle='rgba(150,205,255,.45)';c.stroke();c.strokeStyle='rgba(150,205,255,.14)';c.beginPath();c.ellipse(e.x,e.y,e.rx*.5,e.ry*.5,0,0,TAU);c.moveTo(e.x-e.rx,e.y);c.lineTo(e.x+e.rx,e.y);c.stroke();
  c.beginPath();c.ellipse(e.x,e.y+3,e.rx,e.ry,0,.15,Math.PI-.15);c.strokeStyle='rgba(150,205,255,.2)';c.stroke();
  asDome(c,g.re);
  c.strokeStyle='rgba(99,204,255,.22)';c.beginPath();c.ellipse(g.hr.x,g.hr.y,g.hr.rx,g.hr.ry,0,0,TAU);c.stroke();
  asStripStill(c,g.tx);
  {const o=g.co;c.strokeStyle='rgba(99,204,255,.16)';c.lineWidth=1;c.setLineDash([2,4]);c.beginPath();c.moveTo(o.x-3,o.y);c.lineTo(o.x-o.w*.32,o.y+o.h);c.moveTo(o.x+3,o.y);c.lineTo(o.x+o.w*.32,o.y+o.h);c.stroke();c.setLineDash([])}
  for(const s of g.sec)asSec(c,s[0],s[1],s[2],s[3]);
  /* plain words (the bay names are buttons and are drawn with the controls) */
  for(const k of g.kn)asLab(c,asShort(k.id),k.x,k.y+g.kr+13);
  for(const k of g.sw)asLab(c,asShort(k.id),k.x,k.y+18);
  for(const q of g.cry)asLab(c,asShort(q.id),q.lx||q.x,q.ly||q.y+(g.cp?10:11),q.al);
  for(let i=0;i<6;i++)asLab(c,AS_MODES[i],g.md[i].x,g.md[i].y+g.md[i].r+(g.cp?8:9));
  asLab(c,'Abduct',g.ab.x,g.ab.y+g.ab.r+(g.cp?8:10))}
function asStripStill(c,t){asCaps(c,t.x,t.y,t.w,t.h);
  const g=c.createLinearGradient(0,t.y,0,t.y+t.h);g.addColorStop(0,'rgba(99,204,255,.20)');g.addColorStop(.5,'rgba(99,204,255,.07)');g.addColorStop(1,'rgba(99,204,255,.14)');c.fillStyle=g;c.fill();c.lineWidth=1;c.strokeStyle='rgba(140,215,255,.5)';c.stroke()}
let asEx=0,asEy=0;
function asEm(k){const e=G.em;if(P.belly){asEx=e.x+(k-1)*e.rx*.09;asEy=e.y+e.ry*.38}else{asEx=e.x+P['e'+(k+1)+'x']/100*e.rx*.84;asEy=e.y-P['e'+(k+1)+'y']/100*e.ry*.8}}
/* a beam's route: out of the bay, through its crystal, through its emitter light, to the meeting point */
function asRoute(k,p){const g=G,b=g.bay[k],q=g.cry[4+k];p[0]=b.x;p[1]=b.y-b.r*.5;if(k===1){p[2]=b.x;p[3]=g.re.y+g.re.r*.2}else{p[2]=q.x;p[3]=q.y-q.h*.5}asEm(k);p[4]=asEx;p[5]=asEy;p[6]=g.fp.x;p[7]=g.fp.y}
function asAct(k){return P.config===1||P.asel===k}

/* =====================================================================================================
   The control layer (l1). Every control is an object with a hit box (x y w h), a draw box (bx by bw bh) and the ids it shows.
   A change marks the draw boxes of the controls that show that id; the next frame clears and redraws only that rectangle.
   ===================================================================================================== */
let asW=900,asH=420,asD=1,asRaf=0,asDirty=1,asOx=0,asOy=0,asFn=0,asEma=0,asOver=0,asUnder=0,asArm='',asDead=0,asRc=null;
let G=null,asC0,asC1,asC2,asC3,asHot='',asHot2='',asCt=[],asById={},asStn=1,asPg=0,asNFace=0,asFace={};
const asRt=[new Float32Array(8),new Float32Array(8),new Float32Array(8)],asDr=[1e9,1e9,-1e9,-1e9],asAimed={};
function asInv(x,y,w,h){if(x<asDr[0])asDr[0]=x;if(y<asDr[1])asDr[1]=y;if(x+w>asDr[2])asDr[2]=x+w;if(y+h>asDr[3])asDr[3]=y+h;asDirty=1}
function asInvCt(o){asInv(o.bx,o.by,o.bw,o.bh);if(o.box){o.box(o);asInv(o.bx,o.by,o.bw,o.bh)}}
function asInvId(id){const l=asById[id];if(l)for(const o of l)asInvCt(o)}
function asInvAll(){asInv(asCl[0],asCl[1],asCl[2],asCl[3])}
function asIsHot(id){return asHot===id||asHot2===id||asAimed[id]>0}
function asAdd(o){if(o.bx===undefined){o.bx=o.x-4;o.by=o.y-4;o.bw=o.w+8;o.bh=o.h+8}if(o.box)o.box(o);asCt.push(o);for(const id of o.ids){(asById[id]||(asById[id]=[])).push(o)}return o}
function asDrawCt(c,o){const g=G,id=o.id;
  switch(o.kind){
  case 'rt':{const p=asRt[o.k];asRoute(o.k,p);c.strokeStyle=AC[o.k];c.globalAlpha=asAct(o.k)?.2:.05;c.lineWidth=.8;c.beginPath();c.moveTo(p[0],p[1]);c.lineTo(p[2],p[3]);c.lineTo(p[4],p[5]);c.lineTo(p[6],p[7]);c.stroke();c.globalAlpha=1;break}
  case 'cry':asCry(c,o.q.x,o.q.y,o.q.w,o.q.h,asN(id),asIsHot(id));break;
  case 'kn':asKnob(c,o.cx,o.cy,o.r,asN(id),asIsHot(id),AS_P[id][1]<0&&AS_P[id][2]>0&&AS_P[id][1]===-AS_P[id][2]);if(o.lab)asLab(c,asShort(id),o.cx,o.cy+o.r+13);break;
  case 'sw':case 'ch':{const cd=AS_C[id];asPill(c,o.cx,o.cy,o.pw,15,cd[1]?o.kind==='sw'&&P[id]===1&&id!=='config':P[id]===1,asHot===id,cd[1]?(id==='iso'&&P.iso===AS_ISO?'Sample':cd[1][P[id]]):'');if(o.lab)asLab(c,asShort(id),o.cx,o.cy+o.r+13);break}
  case 'aim':{const l=P[id],t=l.length?asShort(l[0]).slice(0,9)+(l.length>1?' +'+(l.length-1):''):'none';asPill(c,o.cx,o.cy,o.pw,15,l.length>0,asHot===id,t);
    c.fillStyle=BLUE;c.beginPath();c.arc(o.cx-o.pw/2+1,o.cy,2.2,0,TAU);c.fill();asLab(c,asShort(id),o.cx,o.cy+o.r+13);break}
  case 'btn':asPill(c,o.cx,o.cy,o.pw,15,0,asHot===id,o.t);if(o.lab)asLab(c,o.lab,o.cx,o.cy+o.r+13);break;
  case 'tab':{const on=asStn===o.k,s=AS_ST[o.k];if(!g.cp){c.globalAlpha=on?1:.5;c.drawImage(asAtlas,s.g*48,0,48,48,o.x+2,o.cy-6,12,12);c.globalAlpha=1}
    asLab(c,g.cp&&s.s?s.s:s.n,g.cp?o.cx:o.x+17,o.cy,g.cp?'center':'left',on?'#bfeaff':MUT);if(on){c.fillStyle=BLUE;c.fillRect(o.x+2,o.cy+7,o.w-4,1.2)}
    if(asHot==='tab'+o.k){c.strokeStyle=BLUE;c.lineWidth=.8;asCaps(c,o.x,o.y,o.w,o.h);c.stroke()}break}
  case 'bay':{const b=g.bay[o.k];c.globalAlpha=asAct(o.k)?1:.35;if(o.k===0)asBendStill(c,b);else if(o.k===1)asLatStill(c,b);else asSweepStill(c,b);c.globalAlpha=1;
    if(asHot===id||asHot===o.id2){c.strokeStyle=BLUE;c.lineWidth=1;c.beginPath();c.arc(b.x,b.y,b.r-1,0,TAU);c.stroke()}break}
  case 'bsel':{const on=asAct(o.k);asLab(c,AS_BN[o.k],o.lx,o.cy,o.al,on?AC[o.k]:MUT);if(P.config===0&&on){c.fillStyle=AC[o.k];c.fillRect(o.x+2,o.cy+7,o.w-4,1.2)}break}
  case 'dome':{/* Element 115: the wedge of fuel sinks into the reactor as the value rises; above 100 % it is white hot (critical) */
    const r=g.re,d=P.e115/150,ty=r.y-r.r*1.02+d*r.r*.62,w=r.r*.15,h=r.r*.36,cr=P.e115>100;
    c.globalAlpha=.25+.55*d;c.drawImage(asSp[cr?6:5],r.x-h,ty-h*1.2,h*2,h*2);c.globalAlpha=1;
    const gr=c.createLinearGradient(0,ty-h,0,ty);gr.addColorStop(0,cr?'rgba(255,200,140,.6)':'rgba(255,138,60,.35)');gr.addColorStop(1,cr?'#ffffff':'#ffb070');c.fillStyle=gr;c.beginPath();c.moveTo(r.x-w,ty-h);c.lineTo(r.x+w,ty-h);c.lineTo(r.x,ty);c.closePath();c.fill();
    c.strokeStyle=asHot==='e115'?BLUE:cr?'#fff3d8':'rgba(255,200,150,.8)';c.lineWidth=cr?1.1:.7;c.stroke();
    if(P.iso===AS_ISO){c.strokeStyle='rgba(140,215,255,.7)';c.lineWidth=.8;c.setLineDash([2,2]);c.beginPath();c.ellipse(r.x,r.y-2,r.r*.5,r.r*.07,0,0,TAU);c.stroke();c.setLineDash([])}break}
  case 'em':{const k=o.k;asEm(k);c.globalAlpha=asAct(k)?.5:.15;c.drawImage(asSp[k+2],asEx-9,asEy-9,18,18);c.globalAlpha=asAct(k)?1:.4;c.fillStyle=AC[k];c.beginPath();c.arc(asEx,asEy,3.2,0,TAU);c.fill();
    c.strokeStyle=asHot===id||asHot===o.id2?BLUE:'rgba(255,255,255,.75)';c.lineWidth=.9;c.beginPath();c.arc(asEx,asEy,6,0,TAU);c.stroke();c.globalAlpha=1;break}
  case 'mode':{const m=g.md[o.k],on=P.mode===o.k;c.beginPath();c.arc(m.x,m.y,m.r,0,TAU);const gr=c.createRadialGradient(m.x-4,m.y-6,2,m.x,m.y,m.r);gr.addColorStop(0,on?'#24507a':'#2c3550');gr.addColorStop(1,on?'#0c2238':'#090b12');c.fillStyle=gr;c.fill();
    c.lineWidth=on?1.4:.8;c.strokeStyle=on?BLUE:'rgba(150,165,205,.45)';c.stroke();c.strokeStyle=c.fillStyle=on?'#e6f6ff':'#aab4cf';c.lineWidth=1.3;c.lineCap='round';asModeShape(c,o.k,m.x,m.y,m.r*.5);break}
  case 'hold':{const a=g.ab,on=P.abd;c.beginPath();c.arc(a.x,a.y,a.r,0,TAU);const gr=c.createRadialGradient(a.x,a.y,2,a.x,a.y,a.r);gr.addColorStop(0,on?'#bfeaff':'#1b2740');gr.addColorStop(1,on?'#2a7fb0':'#080a11');c.fillStyle=gr;c.fill();
    c.lineWidth=1.2;c.strokeStyle=on||asHot==='abd'?BLUE:'rgba(140,215,255,.55)';c.stroke();break}}}
function asCtl(){const c=asC1,d=asD,ox=asOx*d,oy=asOy*d;
  const x0=(Math.floor(asDr[0]*asS+ox)-ox)/asS,y0=(Math.floor(asDr[1]*asS+oy)-oy)/asS,x1=(Math.ceil(asDr[2]*asS+ox)-ox)/asS,y1=(Math.ceil(asDr[3]*asS+oy)-oy)/asS;
  c.save();c.beginPath();c.rect(x0,y0,x1-x0,y1-y0);c.clip();c.clearRect(x0,y0,x1-x0,y1-y0);
  for(let i=0;i<asCt.length;i++){const o=asCt[i];if(o.bx<x1&&o.bx+o.bw>x0&&o.by<y1&&o.by+o.bh>y0)asDrawCt(c,o)}
  c.restore();asDr[0]=asDr[1]=1e9;asDr[2]=asDr[3]=-1e9;asDirty=0;asCtlN++}
function asRtBox(o){const p=asRt[o.k];asRoute(o.k,p);let x0=1e9,y0=1e9,x1=-1e9,y1=-1e9;for(let j=0;j<4;j++){const x=p[j*2],y=p[j*2+1];if(x<x0)x0=x;if(x>x1)x1=x;if(y<y0)y0=y;if(y>y1)y1=y}o.bx=x0-2;o.by=y0-2;o.bw=x1-x0+4;o.bh=y1-y0+4}
function asEmBox(o){asEm(o.k);o.x=asEx-10;o.y=asEy-10;o.bx=asEx-11;o.by=asEy-11;o.bw=o.bh=22}
/* the face: built once per layout */
function asBuildFace(){const g=G;asCt=[];asById={};asFace={};
  for(let k=0;k<3;k++)asAdd({kind:'rt',k,x:0,y:0,w:0,h:0,ids:['e'+(k+1)+'x','e'+(k+1)+'y','belly','config','asel'],box:asRtBox});
  for(let i=0;i<8;i++){const w=g.tr.w/8-(g.cp?0:8),x=g.tr.x+g.tr.w*i/8+(g.cp?0:12);asAdd({kind:'tab',k:i,id:'tab'+i,x,y:g.tr.y+2,w:w-4,h:17,cx:x+(w-4)/2,cy:g.tr.y+11,bx:x-1,by:g.tr.y+1,bw:w-2,bh:19,ids:['tab']})}
  for(const q of g.cry){asFace[q.id]=1;asAdd({kind:'cry',id:q.id,q,x:q.x-q.w/2-2,y:q.y-q.h-2,w:q.w+4,h:q.h+4,bx:q.x-q.w*1.3,by:q.y-q.h-2,bw:q.w*2.6,bh:q.h+2+q.w*.6,ids:[q.id]})}
  for(const k of g.kn){asFace[k.id]=1;asAdd({kind:'kn',id:k.id,cx:k.x,cy:k.y,r:g.kr,x:k.x-g.kr-4,y:k.y-g.kr-4,w:g.kr*2+8,h:g.kr*2+8,ids:[k.id]})}
  for(const k of g.sw){asFace[k.id]=1;asAdd({kind:'sw',id:k.id,cx:k.x,cy:k.y,pw:44,x:k.x-22,y:k.y-8,w:44,h:16,ids:[k.id]})}
  for(let i=0;i<3;i++){const b=g.bay[i],l=g.bl[i],tw=AS_BN[i].length*asFs*.56+8,lx=l.x,x=l.al==='right'?lx-tw+4:lx-tw/2;
    asAdd({kind:'bay',k:i,id:AS_BG[i],id2:AS_BG2[i],x:b.x-b.r,y:b.y-b.r,w:b.r*2,h:b.r*2,round:1,bx:b.x-b.r,by:b.y-b.r,bw:b.r*2,bh:b.r*2,ids:[AS_BG[i],AS_BG2[i],AS_AMT[i],'config','asel','folds']});
    asAdd({kind:'bsel',k:i,id:'bsel'+i,lx,al:l.al,cy:l.y,x,y:l.y-8,w:tw,h:16,bx:x-2,by:l.y-9,bw:tw+4,bh:19,ids:['config','asel']})}
  {const q=g.re;asAdd({kind:'dome',id:'half',id2:'charge',x:q.x-q.r,y:q.y-q.r,w:q.r*2,h:q.r*1.2,round:1,bx:q.x-q.r*.4,by:q.y-q.r*1.1,bw:q.r*.8,bh:q.r*1.15,ids:['e115','iso']})}
  for(let k=0;k<3;k++)asAdd({kind:'em',k,id:'e'+(k+1)+'x',id2:'e'+(k+1)+'y',x:0,y:0,w:20,h:20,ids:['e'+(k+1)+'x','e'+(k+1)+'y','belly','config','asel'],box:asEmBox});
  for(let i=0;i<6;i++){const m=g.md[i];asAdd({kind:'mode',k:i,id:'mode'+i,x:m.x-m.r-1,y:m.y-m.r-1,w:m.r*2+2,h:m.r*2+2,ids:['mode']})}
  asAdd({kind:'hold',id:'abd',x:g.ab.x-g.ab.r,y:g.ab.y-g.ab.r,w:g.ab.r*2,h:g.ab.r*2,ids:['abd']});
  asNFace=asCt.length}
/* the tray: rebuilt when the station or its page changes */
function asBuildTray(){const g=G,t=g.tr;
  for(let i=asCt.length-1;i>=asNFace;i--){const o=asCt[i];for(const id of o.ids){const l=asById[id],j=l.indexOf(o);if(j>=0)l.splice(j,1)}}asCt.length=asNFace;axt.textContent='';
  const ids=AS_ST[asStn].ids.filter(id=>!asFace[id]),pages=ids.length>t.n?Math.ceil(ids.length/(t.n-1)):1,per=pages>1?t.n-1:t.n;if(asPg>=pages)asPg=0;
  const sw=(t.w-24)/t.n,cy=t.y+34,show=ids.slice(asPg*per,asPg*per+per),x0=t.x+12+(pages>1?0:(t.n-show.length)*sw/2);
  show.forEach((id,i)=>{const cx=x0+sw*(i+.5),bb={bx:cx-sw/2+1,by:t.y+21,bw:sw-2,bh:t.h-23,lab:1,r:9,cx,cy,ids:[id]};let o;
    if(AS_P[id])o=Object.assign(bb,{kind:'kn',id,x:cx-13,y:cy-13,w:26,h:26});
    else if(AS_AIM[id])o=Object.assign(bb,{kind:'aim',id,pw:Math.min(64,sw-6),x:cx-32,y:cy-9,w:64,h:18});
    else if(id==='setb')o=Object.assign(bb,{kind:'btn',id,t:'Store',lab:'State B',pw:46,x:cx-23,y:cy-9,w:46,h:18});
    else{const cd=AS_C[id],pw=cd[1]?Math.min(62,sw-6):36;o=Object.assign(bb,{kind:cd[1]&&cd[1].length>2?'ch':'sw',id,pw,x:cx-pw/2,y:cy-9,w:pw,h:18})}
    asAdd(o)});
  if(pages>1){const cx=t.x+12+sw*(t.n-.5);asAdd({kind:'btn',id:'page',t:(asPg+1)+' of '+pages,lab:'More',pw:46,r:9,cx,cy,x:cx-23,y:cy-9,w:46,h:18,bx:cx-sw/2+1,by:t.y+21,bw:sw-2,bh:t.h-23,ids:['page']})}
  for(let i=asNFace;i<asCt.length;i++)asAxFor(asCt[i],axt);
  asInv(t.x,t.y,t.w,t.h)}
function asStation(i,pg){if(i===asStn&&pg===undefined)return;asStn=i;asPg=pg||0;asBuildTray();for(const b of ax.querySelectorAll('[role=tab]'))b.setAttribute('aria-selected',b.dataset.k==i);asKick()}

/* =====================================================================================================
   The lights. l2 holds the three beams (one signature for all three). l3 holds zones that never overlap: reactor, the three bays,
   hologram, the glyph strip, the cone, and one small zone per modulated crystal. Each zone has a signature (a number made of what
   its picture depends on, coarsely stepped); a zone is cleared and drawn only when its signature changed. No objects are made here.
   Level of detail asLod: 0 full; 1 cheaper (thinner beams, the hologram at 64 points with one stroke, no sparks or rings, slower
   twinkle); 2 = level 1 drawn on every second frame.
   ===================================================================================================== */
let asLod=0,asAuto=1,asZf=1,asGv=0,asBSig=NaN,asDraws=0,asCtlN=0;const asCl=[0,0,900,420],asZ=[],asBB=[0,0,0,0];
let asTx=0,asTy=0;const asBx=new Float32Array(48);
function asSeg(c,sp,x0,y0,x1,y1,w){const dx=x1-x0,dy=y1-y0,L=Math.sqrt(dx*dx+dy*dy)||1,ux=dx/L*asS,uy=dy/L*asS;c.setTransform(ux,uy,-uy,ux,asS*x0+asTx,asS*y0+asTy);c.drawImage(sp,0,-w/2,L,w)}
/* the beams: out of each bay, through its crystal and its emitter light, to the meeting point. Focus moves only the Lattice's and
   the Beam's ends apart (Bend stays on the note); the pull draws the three lights to the top (Up) or the bottom (Down) of the plate */
function asBeams(force){const c=asC2,g=G,r=asRep,B=asBx,e=g.em;
  const a0=r.amp[0]>1?1:r.amp[0],a1=r.amp[1]>1?1:r.amp[1],a2=r.amp[2]>1?1:r.amp[2];
  const sig=(asGv%1000)*1e12+Math.round(r.abd*50)*1e10+Math.round(a0*40)*1e6+Math.round(a1*40)*1e4+Math.round(a2*40)*100+Math.round(r.ferr*60);
  if(sig===asBSig&&!force)return;asBSig=sig;
  if(force)c.clearRect(asCl[0],asCl[1],asCl[2],asCl[3]);else for(let i=0;i<48;i+=4)if(B[i+2]>0)c.clearRect(B[i],B[i+1],B[i+2],B[i+3]);
  const w=asLod?6:10,pull=r.abd*.8,ty=P.abdir?e.y+e.ry*.8:e.y-e.ry*.8;
  for(let k=0;k<3;k++){const a=k===0?a0:k===1?a1:a2,p=asRt[k],o=k*16;asRoute(k,p);if(pull>0)p[5]+=(ty-p[5])*pull;if(a<.01){B[o+2]=B[o+6]=B[o+10]=B[o+14]=0;continue}
    const ex=p[6]+AS_FO[k]*r.ferr*24,z=10+14*a;c.globalAlpha=a;
    for(let j=0;j<3;j++){const x0=p[j*2],y0=p[j*2+1],x1=j===2?ex:p[j*2+2],y1=p[j*2+3],q=o+j*4;
      B[q]=(x0<x1?x0:x1)-6;B[q+1]=(y0<y1?y0:y1)-6;B[q+2]=(x0<x1?x1-x0:x0-x1)+12;B[q+3]=(y0<y1?y1-y0:y0-y1)+12;asSeg(c,asBm[k],x0,y0,x1,y1,w)}
    c.setTransform(asS,0,0,asS,asTx,asTy);c.drawImage(asSp[k+2],p[4]-z,p[5]-z,z*2,z*2);B[o+12]=p[4]-z;B[o+13]=p[5]-z;B[o+14]=B[o+15]=z*2}
  c.setTransform(asS,0,0,asS,asTx,asTy);c.globalAlpha=1;asDraws++}
function asZone(x,y,w,h,sig,draw){asZ.push({x,y,w,h,s:NaN,sig,draw,slow:0,n:0})}
function asZones(){const g=G,r=asRep,s=asSt;asZ.length=0;
  /* reactor: one light per emission of the cycle; a skipped one is an empty ring; Fission = more, smaller lights; Fusion shakes them;
     Charge = rings inside; Half-life = size; while it talks the light takes the vowel's shape; above 100 % fuel the wedge flares */
  {const q=g.re;asZone(q.x-q.r-1,q.y-q.r-1,q.r*2+2,q.r*1.2+3,()=>{let f=0;for(let k=0;k<r.nf;k++)f=f*2+r.flags[k];const fus=asV('fus');
      return Math.round(r.env*48)+f*64+r.nf*16384+(fus>0&&r.env>0?((asCalm?Math.floor(s.t*4):asFn)&1023)*131072:0)+Math.round(asV('half'))*1e9+Math.round(asN('charge')*40)*1e11+(P.mode===5||P.talk>0?r.syl%50:0)*1e13},
    c=>{const e=r.env;if(e<=0)return;const F=r.nf,fus=asV('fus')/100,cy=q.y-q.r*.36,sz=q.r*(.3+.75*asV('half')/100)/Math.sqrt(F),nr=Math.min(5,1+Math.round(Math.log2(asV('charge')*4)/1.4)),tk=P.mode===5||P.talk>0;
      const vx=tk?asClamp(.7+(r.f2-800)/1500*.8,.5,1.6):1,vy=tk?asClamp(.55+(r.f1-250)/500*.8,.5,1.6):1;
      c.save();asDomePath(c,q);c.clip();
      for(let k=0;k<F;k++){let x=q.x+((k+.5)/F-.5)*q.r*1.25,y=cy;
        if(r.flags[k]){if(fus>0){x+=(asRand()-.5)*fus*q.r*.5;y+=(asRand()-.5)*fus*q.r*.4}
          c.globalAlpha=e;c.drawImage(asSp[0],x-sz*vx,y-sz*vy,sz*2*vx,sz*2*vy);
          if(!asLod){c.strokeStyle=BLUE;c.lineWidth=.7;c.globalAlpha=e*.6;for(let j=1;j<=nr;j++){c.beginPath();c.ellipse(x,y,sz*.75*j/nr*vx,sz*.75*j/nr*vy,0,0,TAU);c.stroke()}
            if(fus>.3&&!asCalm)for(let j=0;j<4;j++){const a=asRand()*TAU,d=sz*(.6+asRand()*fus);c.globalAlpha=e*fus;c.drawImage(asSp[6],x+Math.cos(a)*d-2,y+Math.sin(a)*d-2,4,4)}}}
        else{c.globalAlpha=.55*e+.35;c.strokeStyle='#e6dcff';c.lineWidth=1;c.setLineDash([2,3]);c.beginPath();c.arc(x,y,Math.max(4,sz*.55),0,TAU);c.stroke();c.setLineDash([]);
          c.lineWidth=.8;c.beginPath();c.moveTo(x-2.5,y-2.5);c.lineTo(x+2.5,y+2.5);c.moveTo(x+2.5,y-2.5);c.lineTo(x-2.5,y+2.5);c.stroke()}}
      if(P.e115>100){const d=P.e115/150,ty=q.y-q.r*1.02+d*q.r*.62,z=q.r*(.3+.5*e*(P.e115-100)/50);c.globalAlpha=e;c.drawImage(asSp[5],q.x-z,ty-z,z*2,z*2);
        c.globalAlpha=e*.7;c.strokeStyle=AMB;c.lineWidth=2.4;c.beginPath();c.arc(q.x,q.y,q.r-1.2,Math.PI,0);c.stroke()}
      c.restore()})}
  /* the three bays, lit by their amplifier: the bent line, the ringing lattice points, the ray swinging back from its sweep */
  for(let k=0;k<3;k++){const b=g.bay[k];asZone(b.x-b.r,b.y-b.r,b.r*2,b.r*2,
    k===0?()=>Math.round(r.amp[0]*40)+Math.round((asMo.lens||0)*200+(asMo.a1amt||0)*200)*100:k===1?()=>Math.round(r.amp[1]*40)+(r.amp[1]>.01&&!asCalm?Math.floor(s.t*(asLod?15:30))%1000*100:0):()=>Math.round(r.amp[2]*40)+Math.round(r.benv*80)*100,
    c=>{const a=r.amp[k];if(a<.01)return;c.save();c.beginPath();c.arc(b.x,b.y,b.r-2,0,TAU);c.clip();
      if(k===0){asBendLine(c,b,a,'#e2ccff');if(!asLod){c.lineWidth=3.5;c.globalAlpha=a*.3;c.stroke()}}
      else if(k===1){const R=b.r*.9;c.globalAlpha=a;for(let i=0;i<12;i++){asLat(i);const z=3+5*a*(asCalm?.8:.55+.45*Math.sin(s.t*31*(1+i*.37)));c.drawImage(asSp[3],b.x+asLx*R-z,b.y+asLy*R-z,z*2,z*2)}}
      else{const px=b.x,py=b.y+b.r*.6,th=asV('bsweep')/5*1.25*r.benv,L=b.r*1.35;c.globalAlpha=a;asSeg(c,asBm[2],px,py,px+Math.sin(th)*L,py-Math.cos(th)*L,asLod?5:8);c.setTransform(asS,0,0,asS,asTx,asTy)}
      c.restore()})}
  /* hologram: the real cycle of the wave; one sharp line at full Focus, three ghosts as it falls */
  {const h=g.ho,px=h.w*.06+5;asZone(h.x-px,h.y-4,h.w+px*2,h.h+8,()=>{let q=0;for(let i=0;i<256;i+=8)q+=r.wave[i]*(1+(i>>3)*(i>>3)%13);return Math.round(q*90)+Math.round(r.ferr*80)*1e6+Math.round(Math.min(1,r.env*1.5)*24)*1e9},
    c=>{const st=asLod?4:2,fe=r.ferr,al=.3+.7*Math.min(1,r.env*1.5),n=fe<.012?1:3,sx=h.w/256,sy=h.h*.34;c.lineJoin='bevel';c.lineCap='butt';
      for(let k=0;k<n;k++){const o=n===1?0:AS_FO[k],dx=h.x+o*fe*h.w*.06,my=h.y+h.h/2+o*fe*h.h*.14;c.strokeStyle=n===1?'#a8e4ff':AC[k];c.beginPath();
        for(let i=0;i<=256;i+=st){const y=my-r.wave[i&255]*sy;i?c.lineTo(dx+i*sx,y):c.moveTo(dx+i*sx,y)}
        /* one path, a soft wide stroke under a thin bright one (the cheaper level: the thin one alone) */
        if(!asLod){c.globalAlpha=al*.3;c.lineWidth=3.2;c.stroke()}c.globalAlpha=n===1?al:al*.85;c.lineWidth=1.1;c.stroke()}
      c.lineJoin='round';c.lineCap='round'})}
  /* transmission: one glyph per syllable, the one being spoken bright */
  {const t=g.tx,cs=t.h*.78,n=Math.floor((t.w-t.h*.6)/cs),mid=n>>1,x0=t.x+(t.w-n*cs)/2;
    asZone(t.x,t.y,t.w,t.h,()=>{const talk=(P.mode===5||P.talk>0)&&r.env>0;return r.syl+(talk?Math.round(Math.max(0,1-s.age/.07)*8)*1e4+Math.round(r.env*10)*1e6:0)+asSyl.length*1e8+asSyl[0]*1e10},
    c=>{const L=asSyl.length,talk=(P.mode===5||P.talk>0)&&r.env>0,sh=talk?Math.max(0,1-s.age/.07)*cs*.5:0;c.save();asCaps(c,t.x+1,t.y+1,t.w-2,t.h-2);c.clip();
      for(let i=0;i<n;i++){const gi=asSyl[(((r.syl-mid+i)%L)+L)%L];c.globalAlpha=i===mid?(talk?.55+.45*r.env:.75):.32;if(gi>=0)c.drawImage(asAtlas,gi*48,0,48,48,x0+i*cs+sh,t.y+(t.h-cs)/2,cs,cs)}c.restore()})}
  /* abduction: the cone tightens with the pull and wobbles at the wobble's rate */
  {const o=g.co;asZone(o.x-o.w*.68,o.y,o.w*1.36,o.h,()=>r.abd<=.004?0:1+Math.round(r.abd*200)+Math.round(asWob()*r.abd*P.abwob*.3)*1e4,
    c=>{const a=r.abd;if(a<=.004)return;const wb=asWob()*a*P.abwob/100,w=o.w*(1.3-.95*a);c.globalAlpha=.25+.75*a;c.drawImage(asConeSp,o.x-w/2+wb*o.w*.2,o.y,w,o.h)})}
  /* a crystal that a Wave or the second envelope moves: a clear blue line rides at the moved value */
  for(const q of g.cry){const id=q.id;asZone(q.x-q.w*.5,q.y-q.h-1,q.w,q.h+2,()=>asMo[id]?Math.round((asN(id)+asMo[id])*80)+1:0,
    c=>{const o=asMo[id];if(!o)return;let v=asN(id)+o;v=v<0?0:v>1?1:v;const y=q.y-q.h*v;c.globalAlpha=.9;c.fillStyle='#dff4ff';c.fillRect(q.x-q.w*.4,y-.7,q.w*.8,1.4);c.globalAlpha=.7;c.drawImage(asSp[0],q.x-q.w*.5,y-5,q.w,10)})}
}
function asLive(force){const c=asC3,t10=Math.floor(asSt.t*10),hold=asCalm&&!force&&asRep.env>0&&t10===asT10;asT10=t10;for(let i=0;i<asZ.length;i++){const z=asZ[i];if(hold&&z.slow)continue;const sg=z.sig();if(sg===z.s&&!force)continue;z.s=sg;z.n++;c.clearRect(z.x,z.y,z.w,z.h);z.draw(c);asDraws++}c.globalAlpha=1}

/* =====================================================================================================
   The page side: the elements, set-up, the frame, input, keyboard and screen-reader names.
   ===================================================================================================== */
if(!document.getElementById('as-cockpit-css')){const st=document.createElement('style');st.id='as-cockpit-css';st.textContent=
  '.as-cock{position:relative;background:#05060a;overflow:hidden;touch-action:none;user-select:none;-webkit-user-select:none}'+
  '.as-cock>canvas{position:absolute;left:0;top:0;width:100%;height:100%;display:block}'+
  '.as-cock .as-glow{position:absolute;border-radius:50%;pointer-events:none;background:radial-gradient(closest-side,rgba(99,204,255,.20),rgba(99,204,255,0));animation:asCockGlow 6s ease-in-out infinite alternate;will-change:opacity}'+
  '@keyframes asCockGlow{from{opacity:.25}to{opacity:1}}'+
  '@media (prefers-reduced-motion:reduce){.as-cock .as-glow{animation:none}}.as-cock.as-calm .as-glow{animation:none}'+
  '.as-cock .as-ax input,.as-cock .as-ax button{position:absolute;opacity:0;pointer-events:none;margin:0;padding:0;border:0}'+
  '.as-cock .as-ring{position:absolute;border:1.5px solid #63ccff;border-radius:14px;pointer-events:none;display:none}'+
  '.as-cock .as-aim{position:absolute;height:1.5px;background:#63ccff;transform-origin:0 50%;pointer-events:none;display:none;box-shadow:0 0 6px #63ccff}'+
  '.as-cock .as-txt{position:absolute;background:transparent;border:0;border-bottom:1px solid rgba(99,204,255,.45);color:#dfe6f5;font:11px Inter,system-ui,sans-serif;letter-spacing:.06em;outline:none;padding:0 4px;text-transform:uppercase;user-select:text;-webkit-user-select:text}'+
  '.as-cock .as-txt:focus{border-bottom-color:#63ccff}';document.head.appendChild(st)}
const asEls=[],asAb=new AbortController();
function asMk(tag,cls,hide){const e=document.createElement(tag);if(cls)e.className=cls;if(hide)e.setAttribute('aria-hidden','true');host.appendChild(e);asEls.push(e);return e}
host.classList.add('as-cock');if(asCalm)host.classList.add('as-calm');host.setAttribute('role','group');if(!host.getAttribute('aria-label'))host.setAttribute('aria-label','Proxima Centauri cockpit');
const asCv=[asMk('canvas','',1)],glow=asMk('div','as-glow',1);asCv.push(asMk('canvas','',1),asMk('canvas','',1),asMk('canvas','',1));
const ax=asMk('div','as-ax'),axt=asMk('div','as-ax'),txt=asMk('input','as-txt'),ring=asMk('div','as-ring',1),aimEl=asMk('div','as-aim',1);
axt.setAttribute('role','group');axt.setAttribute('aria-label','Tray');txt.type='text';txt.maxLength=200;txt.spellcheck=false;txt.setAttribute('aria-label','Transmission text');
/* the app's own keys (Space for the transport and so on) must not fire while a word is typed */
txt.addEventListener('keydown',ev=>ev.stopPropagation());
const cock={addEventListener:(t,f)=>host.addEventListener(t,f,{signal:asAb.signal}),setPointerCapture:id=>{try{host.setPointerCapture(id)}catch(e){}},querySelectorAll:q=>host.querySelectorAll(q)};
function asBox(el,x,y,w,h){el.style.left=(asOx+x*asK)+'px';el.style.top=(asOy+y*asK)+'px';el.style.width=(w*asK)+'px';el.style.height=(h*asK)+'px'}
function asSetup(w,h){
  asW=w||opt.width||host.clientWidth||900;asH=h||opt.height||host.clientHeight||420;
  G=asGeo(asW<760);const g=G;asK=Math.min(asW/g.W,asH/g.H);asOx=(asW-g.W*asK)/2;asOy=(asH-g.H*asK)/2;asD=opt.dpr||window.devicePixelRatio||1;const d=asD;asS=d*asK;asFs=g.fs*Math.max(1,.85/asK);
  asCl[0]=-asOx/asK;asCl[1]=-asOy/asK;asCl[2]=asW/asK;asCl[3]=asH/asK;
  const cs=asCv.map(cv=>{cv.width=Math.round(asW*d);cv.height=Math.round(asH*d);const c=cv.getContext('2d');c.setTransform(asS,0,0,asS,asOx*d,asOy*d);return c});
  asC0=cs[0];asC1=cs[1];asC2=cs[2];asC3=cs[3];asTx=asOx*d;asTy=asOy*d;asBx.fill(0);asBSig=NaN;for(const c of [asC2,asC3]){c.lineJoin='round';c.lineCap='round'}
  asHot=asHot2='';asDr[0]=asDr[1]=1e9;asDr[2]=asDr[3]=-1e9;
  asBuildFace();ax.textContent='';for(let i=0;i<asNFace;i++)asAxFor(asCt[i],ax);asBuildTray();asZones();asZ[0].slow=asZ[4].slow=1;
  asBox(txt,g.ti.x,g.ti.y,g.ti.w,g.ti.h);if(txt.value!==P.text)txt.value=P.text;
  const q=g.re;asBox(glow,q.x-q.r*1.5,q.y-q.r*1.9,q.r*3,q.r*3);
  asBase(asC0,g);asInvAll();asZf=1;asAimsChanged();asKick()}
/* the hidden inputs: every control gets a name, the arrow keys and a focus ring */
function asAxFor(o,host){const k=o.kind;if(k==='rt'||k==='dome')return;
  const fin=(el,id)=>{asBox(el,o.x,o.y,o.w,o.h);el.onfocus=()=>{asHotSet(id||o.id);asBox(ring,o.x-2,o.y-2,o.w+4,o.h+4);ring.style.display='block';if(id&&(AS_P[id]||AS_C[id]))asRead(id)};
    const ob=el.onblur;el.onblur=()=>{asHotSet('');ring.style.display='none';if(ob)ob()};host.appendChild(el)};
  const btn=(lab,fn)=>{const b=document.createElement('button');b.setAttribute('aria-label',lab);b.onclick=fn;return b};
  if(k==='mode'){const b=btn('Mode '+AS_MODES[o.k],()=>asMode(o.k));b.setAttribute('aria-pressed',P.mode===o.k);b.dataset.m=o.k;fin(b)}
  else if(k==='tab'){const b=btn(AS_ST[o.k].n,()=>asStation(o.k));b.setAttribute('role','tab');b.setAttribute('aria-selected',asStn===o.k);b.dataset.k=o.k;fin(b)}
  else if(k==='bsel'){const b=btn('Amplifier '+AS_BN[o.k]+' alone in Omicron',()=>asSetC('asel',o.k));fin(b)}
  else if(k==='hold'){const b=btn('Abduct, hold',null);b.onkeydown=ev=>{if(ev.key===' '||ev.key==='Enter'){ev.preventDefault();if(!ev.repeat)asAbd(1)}};b.onkeyup=()=>asAbd(0);b.onblur=()=>asAbd(0);fin(b)}
  else if(k==='btn'){fin(btn(o.id==='page'?'More controls of this station, page '+o.t:'Store state B',()=>asPress(o)))}
  else if(k==='aim'){const b=btn(asName(o.id)+': '+(P[o.id].map(asName).join(', ')||'none')+'. Enter, then go to a control and press Enter; Delete removes the last',()=>{asArm=o.id;asSay(asName(o.id)+'  go to a control and press Enter')});
    b.onkeydown=ev=>{if(ev.key==='Delete'||ev.key==='Backspace'){P[o.id].pop();asEmit(o.id);asAimsChanged(o.id)}};fin(b)}
  else if(k==='sw'&&!AS_C[o.id][1]){const b=btn(asName(o.id),()=>asSetC(o.id,P[o.id]+1));b.setAttribute('aria-pressed',!!P[o.id]);b.dataset.id=o.id;fin(b,o.id)}
  else for(const id of (o.id2?[o.id,o.id2]:[o.id])){const i=document.createElement('input'),cd=AS_C[id];i.type='range';i.dataset.id=id;i.setAttribute('aria-label',asName(id));
    if(cd){i.min=0;i.max=cd[1].length-1;i.step=1;i.value=P[id];i.oninput=()=>{asSetC(id,+i.value);i.setAttribute('aria-valuetext',asFmt(id))}}
    else{i.min=0;i.max=1000;i.step=AS_P[id][6]?Math.max(1,Math.round(1000*AS_P[id][6]/(AS_P[id][2]-AS_P[id][1]))):5;i.value=Math.round(asN(id)*1000);i.oninput=()=>{asSetN(id,i.value/1000);i.setAttribute('aria-valuetext',asFmt(id))}}
    i.setAttribute('aria-valuetext',asFmt(id));i.onkeydown=ev=>{if(ev.key==='Enter'&&asArm&&AS_P[id]){asAimAdd(asArm,id);asArm=''}};fin(i,id)}}
function asHotSet(a,b){for(const id of [asHot,asHot2]){if(id){asInvId(id);if(id.slice(0,3)==='tab')asInvId('tab')}}asHot=a;asHot2=b||'';for(const id of [asHot,asHot2]){if(id){asInvId(id);if(id.slice(0,3)==='tab')asInvId('tab')}}
  asKick()}
function asSync(id){for(const el of cock.querySelectorAll('[data-id="'+id+'"]')){if(el.type==='range'){el.value=AS_C[id]?P[id]:Math.round(asN(id)*1000);el.setAttribute('aria-valuetext',asFmt(id))}else el.setAttribute('aria-pressed',!!P[id])}}
function asTouch(id){asInvId(id);if(id[0]==='e'&&id.length===3||id==='belly'||id==='config'||id==='asel')asGv++;if(id==='w1amt'||id==='w2amt'||id==='mamt')asAimsChanged();asZf=1;asKick()}
function asAimsChanged(id){asAims();for(const k in asAimed)asAimed[k]=0;for(const a in AS_AIM)if(P[AS_AIM[a][2]]!==0)for(const t of P[a])asAimed[t]=(asAimed[t]||0)+1;
  for(const q of G.cry)asInvId(q.id);for(const o of asCt)if(o.kind==='kn')asInvCt(o);if(id){asInvId(id);asSay(asName(id)+'  '+(P[id].map(asName).join(', ')||'none'))}asZf=1;asKick()}
function asAimAdd(a,id){const l=P[a];if(l.indexOf(id)>=0)l.splice(l.indexOf(id),1);else{if(l.length>=3)l.shift();l.push(id)}asEmit(a);asAimsChanged(a)}
function asPress(o){if(o.id==='page'){asStation(asStn,asPg+1)}else{if(opt.storeB)opt.storeB();else{const b={};for(const k in AS_P)b[k]=P[k];S.b=b}asSay('State B  stored (Morph moves between the two)')}}
function asMode(k){P.mode=k;asEmit('mode');asSay('Mode  '+AS_MODES[k]);for(const b of ax.querySelectorAll('button[data-m]'))b.setAttribute('aria-pressed',b.dataset.m==k);asTouch('mode')}
/* Abduct is held; with Hold on, a press starts the pull and the next press lets go */
function asAbd(v){if(P.abhold){if(!v)return;v=P.abd?0:1}if(P.abd===v)return;P.abd=v;asEmit('abd');asSay(v?'Abduction  pulling':'Abduction  released');asTouch('abd')}
/* Frames. In the app the caller owns the frame (options.kick asks its scheduler, which then calls draw); alone, the cockpit asks for
   animation frames itself and stops as soon as draw says it is still. */
function asKick(){if(asDead)return;if(opt.kick){opt.kick();return}if(!asRaf)asRaf=requestAnimationFrame(asOwn)}
function asOwn(ts){asRaf=0;if(asDraw(ts/1000))asRaf=requestAnimationFrame(asOwn)}
function asDraw(now){if(asDead)return false;asTrack(now);const t0=opt.auto?performance.now():0;
  if(asDirty)asCtl();
  const skip=asLod>=2&&(asFn&1)&&!asZf;
  if(!skip){asBeams(asZf);asLive(asZf);asZf=0}
  asFn++;
  if(opt.auto){const ms=performance.now()-t0;asEma+=(ms-asEma)*.1;
    if(asEma>.5){asUnder=0;if(++asOver>30&&asLod<2){asLod++;asOver=0;asZf=1}}else if(asEma<.2){asOver=0;if(++asUnder>480&&asLod>0){asLod--;asUnder=0;asZf=1}}else asOver=asUnder=0}
  return !!skip||asRep.env>0||asRep.abd>.004||P.abd===1}
/* pointer input (the container's place on the page is read once per press, never per frame) */
function asPt(ev){if(ev.type==='pointerdown'||!asRc)asRc=host.getBoundingClientRect();return{x:(ev.clientX-asRc.left-asOx)/asK,y:(ev.clientY-asRc.top-asOy)/asK}}
function asHit(x,y){for(let i=asCt.length-1;i>=0;i--){const o=asCt[i];if(!o.w)continue;if(o.round){const cx=o.x+o.w/2,cy=o.y+o.w/2;if(Math.hypot(x-cx,y-cy)<o.w/2&&(o.kind!=='dome'||y<o.y+o.h))return o}else if(x>=o.x&&x<=o.x+o.w&&y>=o.y&&y<=o.y+o.h)return o}return null}
let asDrag=null;
cock.addEventListener('pointerdown',ev=>{if(ev.target===txt)return;const p=asPt(ev),o=asHit(p.x,p.y);if(!o)return;ev.preventDefault();cock.setPointerCapture(ev.pointerId);const k=o.kind;
  if(k==='mode'){asMode(o.k);return}if(k==='tab'){asStation(o.k);return}if(k==='btn'){asPress(o);return}if(k==='bsel'){asSetC('asel',o.k);asStation(2);return}
  if(k==='hold'){asAbd(1);asDrag={o};asStation(4);return}
  if(k==='sw'||k==='ch'){asSetC(o.id,P[o.id]+(ev.shiftKey?-1:1));asSync(o.id);return}
  if(k==='aim'){asDrag={o,x:p.x,y:p.y,moved:0};asHotSet(o.id);return}
  if(k==='em'&&P.belly){asSetC('belly',0);asSync('belly')}
  asDrag={o,x:p.x,y:p.y,n:AS_P[o.id]?asN(o.id):0,n2:o.id2?asN(o.id2):0};asHotSet(o.id,o.kind==='dome'||o.kind==='bay'||o.kind==='em'?o.id2:'');asRead(o.id);
  if(asStOf[o.id]!==undefined&&asStOf[o.id]!==asStn)asStation(asStOf[o.id])});
cock.addEventListener('pointermove',ev=>{const d=asDrag;if(!d||d.o.kind==='hold')return;const p=asPt(ev),o=d.o,f=ev.shiftKey?.25:1;
  if(o.kind==='aim'){const x0=o.cx-o.pw/2+1,y0=o.cy,L=Math.hypot(p.x-x0,p.y-y0);if(L>6)d.moved=1;aimEl.style.display='block';aimEl.style.left=(asOx+x0*asK)+'px';aimEl.style.top=(asOy+y0*asK)+'px';aimEl.style.width=(L*asK)+'px';aimEl.style.transform='rotate('+Math.atan2(p.y-y0,p.x-x0)+'rad)';return}
  if(o.kind==='em'){const e=G.em;asSetN(o.id,((p.x-e.x)/(e.rx*.84)+1)/2);asSetN(o.id2,((e.y-p.y)/(e.ry*.8)+1)/2)}
  else if(o.kind==='kn'||o.kind==='cry')asSetN(o.id,d.n+((d.y-p.y)+(p.x-d.x)*.3)/150*f);
  else{asSetN(o.id2,d.n2+(d.y-p.y)/150*f);asSetN(o.id,d.n+(p.x-d.x)/150*f)}});
const asUp=ev=>{const d=asDrag;if(!d)return;asDrag=null;const o=d.o;
  if(o.kind==='hold'){asAbd(0);return}
  if(o.kind==='aim'){aimEl.style.display='none';if(!d.moved){P[o.id].pop();asEmit(o.id);asAimsChanged(o.id)}else{const p=asPt(ev),t=asHit(p.x,p.y),id=t&&AS_P[t.id]?t.id:'';if(id)asAimAdd(o.id,id)}asHotSet('');return}
  asHotSet('');asSync(o.id);if(o.id2)asSync(o.id2)};
cock.addEventListener('pointerup',asUp);cock.addEventListener('pointercancel',asUp);
cock.addEventListener('dblclick',ev=>{const p=asPt(ev),o=asHit(p.x,p.y);if(o&&AS_P[o.id]){for(const id of [o.id,o.id2])if(id){P[id]=AS_P[id][3];asEmit(id);asTouch(id);asSync(id)}asRead(o.id)}});
/* a sample dropped on the reactor becomes the isotope */
cock.addEventListener('dragover',ev=>{ev.preventDefault()});
cock.addEventListener('drop',ev=>{ev.preventDefault();const f=ev.dataTransfer&&ev.dataTransfer.files&&ev.dataTransfer.files[0];if(!f)return;P.sname=f.name;P.iso=AS_ISO;if(opt.sample)opt.sample(f);asEmit('iso');asRead('iso');asTouch('iso');asStation(1)});
txt.addEventListener('input',()=>{P.text=txt.value;asEmit('text');asSyls();asZf=1;asKick()});
txt.addEventListener('focus',()=>asStation(3));
/* contrast of the words (WCAG): the label colours against the lightest metal they can sit on */
function asContrast(){const L=h=>{const v=[1,3,5].map(i=>{const c=parseInt(h.slice(i,i+2),16)/255;return c<=.03928?c/12.92:Math.pow((c+.055)/1.055,2.4)});return .2126*v[0]+.7152*v[1]+.0722*v[2]},r=(a,b)=>{const x=L(a),y=L(b);return (Math.max(x,y)+.05)/(Math.min(x,y)+.05)};
  return{words:r(INK,'#2a3348'),sections:r(MUT,'#2a3348'),fontPx:asFs*asK}}
/* a setting changed outside the cockpit (automation, a preset, undo): take it in and redraw only what shows it */
function asChanged(id){if(asDead)return;
  if(id===undefined){asPullAll();asSyls();if(document.activeElement!==txt)txt.value=P.text;asGv++;
    for(const b of ax.querySelectorAll('button[data-m]'))b.setAttribute('aria-pressed',b.dataset.m==P.mode);
    for(const el of host.querySelectorAll('[data-id]'))asSync(el.dataset.id);asBuildTray();asAimsChanged();asInvAll();asZf=1;asKick();return}
  if(!asPull(id))return;
  if(id==='text'){asSyls();if(document.activeElement!==txt)txt.value=P.text;asZf=1;asKick()}
  else if(id==='sname')asTouch('iso');
  else if(AS_AIM[id]){asAimsChanged();asInvId(id)}
  else if(id==='mode'){for(const b of ax.querySelectorAll('button[data-m]'))b.setAttribute('aria-pressed',b.dataset.m==P.mode);asTouch('mode')}
  else{asTouch(id);asSync(id)}}
asSyls();asSetup();
return{draw:asDraw,changed:asChanged,resize:(w,h)=>{if(!asDead)asSetup(w,h)},setLod:n=>{n=n|0;n=n<0?0:n>2?2:n;if(n!==asLod){asLod=n;asZf=1;asKick()}},
  setCalm:b=>{asCalm=!!b;host.classList.toggle('as-calm',asCalm);asZf=1;asKick()},report:r=>{R=r||{};asZf=1;asKick()},wake:asKick,station:(i,pg)=>{asStation(i,pg);return asPg},
  destroy:()=>{if(asDead)return;asDead=1;if(asRaf)cancelAnimationFrame(asRaf);asAb.abort();for(const e of asEls)e.remove();host.classList.remove('as-cock','as-calm')},
  stats:()=>({draws:asDraws,controls:asCtlN,zones:asZ.length+1,holo:asZ[4].n,lod:asLod,compact:G.cp,width:asW,height:asH,ms:asEma}),
  placed:()=>{const l=[];for(const o of asCt)for(const id of [o.id,o.id2])if(id)l.push(id);return l},contrast:asContrast,
  ids:{numbers:AS_P,choices:AS_C,aims:AS_AIM,modes:AS_MODES,stations:AS_ST},glyphs:AS_GL};
}
