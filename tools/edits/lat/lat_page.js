/* ---------- Lattice: the page side ---------- */
const LATC=latCore();
const LATP={tens:[0,100,50,'%'],stiff:[0,100,20,'%'],loss:[.01,10,.8,'ph:s',1],hiloss:[0,100,40,'%'],rattle:[0,100,0,'%'],gap:[0,100,30,'%'],
  sx:[0,100,30,'%'],sy:[0,100,40,'%'],px:[0,100,70,'%'],py:[0,100,60,'%'],hard:[0,100,50,'%'],bpres:[0,100,50,'%'],bspd:[0,100,50,'%'],noise:[-90,0,-90,'ph:off'],
  pwid:[0,100,50,'%'],voices:[1,4,2,'n'],tune:[-36,36,0,'st'],fine:[-100,100,0,'ct'],mix:[0,100,100,'%'],gain:[-24,12,0,'dB']};
const LATL={tens:'Tension',stiff:'Stiffness',loss:'Decay',hiloss:'High damping',rattle:'Rattle',gap:'Gap',sx:'Strike x',sy:'Strike y',px:'Pick-up x',py:'Pick-up y',
  hard:'Hardness',bpres:'Pressure',bspd:'Bow speed',noise:'Noise',pwid:'Width',voices:'Voices',tune:'Tune',fine:'Fine',mix:'Mix',gain:'Volume'};
const LATT={tens:'Tension: how tight the surface is pulled. 50 rings at the note you play; tighter rings higher (an octave up at 100), slacker lower (an octave down at 0).',
  stiff:'Stiffness: from a soft skin (0) to a stiff metal plate (100). Stiffer spreads the higher tones apart, like a bell or a sheet of steel.',
  loss:'Decay: how long the lowest tone rings, in seconds.',hiloss:'High damping: how much sooner the high tones die than the low ones. Left is glass or steel, right is felt or a damped skin.',
  rattle:'Rattle: how many points of the surface hit something when they swing too far: snare wires, a loose plate, a sitar bridge or a chain.',
  gap:'Gap: how far a point can swing before it hits. Small is a tight buzz on every hit, large only rattles on hard hits.',
  rtype:'Rattle type: Snare wires (a sizzle under the skin), Loose plate (the surface knocks on both sides), Sitar buzz (a bridge under one side) or Chain (loose links of different lengths).',
  grid:'Grid: how many masses make the surface. More is finer and brighter, and costs more: 12 x 12 is the default, 24 x 24 is about 4 times the work.',
  gshape:'Shape: a Square, a Rectangle 2:1, a round skin (Circle) or one row of masses (String, 1D).',
  edge:'Edge: Fixed holds the rim (a drum head), Free lets it swing (a plate hanging on a string), Clamped one side holds only the left side (a ruler on a table).',
  sx:'Strike x: where it is hit, from left to right.',sy:'Strike y: where it is hit, from front to back. The middle brings out the lowest tone, the rim the higher ones.',
  px:'Pick-up x: where you listen, from left to right.',py:'Pick-up y: where you listen, from front to back.',pwid:'Width: the left and right pick-ups move apart for a wider sound.',
  exc:'Exciter: a Mallet hit, a Pluck, a Bow drawn over the surface, or the sound coming in (Audio, effect mode).',hard:'Hardness: a soft mallet (dark, round) to a hard one (a bright click).',
  bpres:'Pressure: how hard the bow presses (Bow only).',bspd:'Bow speed: how fast the bow moves (Bow only).',noise:'Noise: a breath of noise that excites the surface while the key is held; -90 dB is off.',
  voices:'Voices: how many notes can ring at once (1 to 4). Each is a whole surface, so fewer is lighter. The oldest fades out in 3 ms.',
  tune:'Tune: transposes in semitones.',fine:'Fine: tunes in cents (hundredths of a semitone).',mix:'Mix: how much of the ringing surface you hear against the dry sound.',gain:'Volume: the output level.',
  knote:'Note: the note the surface is tuned to in effect mode (Pitch from Fixed; with Song key its octave is kept).',hifi:'Hi-Fi: the surface runs at twice the rate: cleaner rattle and high notes, twice the work.',
  ksrc:'Pitch from: Fixed rings at Note; Song key at the song\'s key note (in Note\'s octave); MIDI track at the newest note played on that track.',ksrcT:'Notes from: the instrument track whose notes set the pitch.',mode:'Mode: Instrument plays from notes; Effect rings the surface with the sound on this track.'};
/* the display: the surface seen at a slant, its 7 x 7 heights from the report (the newest voice) or still; the strike point, the two
   pick-ups, the edge (solid: fixed, dashed: free, a bar: clamped) and the rattle under it, lit when it hits. Painted only when a knob or
   the report changed (phiTick / phyDraw). */
function latPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',hi='#ffd68a',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');const live=!!(v&&v[0]>=1),sh=Math.max(0,LATC.SHAPES.indexOf(p.gshape||'Square')),ed=Math.max(0,LATC.EDGES.indexOf(p.edge||'Fixed')),
    rt=Math.max(0,LATC.RTYPES.indexOf(p.rtype||'Snare wires')),rat=(+p.rattle||0)/100,gap=(+p.gap||0)/100,hit=live&&v[6]>0,eff=p.mode==='Effect';
  txt(g,(sh===3?'String':LATC.SHAPES[sh])+' · '+(sh===3?'1 x '+2*(parseInt(p.grid||'12x12',10)||12):(p.grid||'12x12'))+' · '+LATC.EDGES[ed],10,14,ink,10);
  if(live&&v[1]>0)txt(g,(v[1]<1000?v[1].toFixed(1):Math.round(v[1]))+' Hz',w-10,14,mut,9,'right');else txt(g,eff?'Rings at '+(p.knote||'C3'):(p.exc||'Mallet'),w-10,14,mut,9,'right');
  /* where the surface sits: a slanted plane (a square seen from the front and above), narrower for 2:1, a line for the string */
  const top=30,bot=h-(rat>0?34:22),cx=w/2,depth=sh===3?0:Math.min(bot-top-20,(w-60)*.42)*(sh===1?.5:1),wd=Math.min(w-70,(bot-top)*1.9),sk=wd*.22,y0=top+(bot-top-depth)*.55,amp=Math.max(10,(bot-top)*.32);
  const P=(u,q,z)=>[cx-wd/2+u*wd-sk*(1-q)+sk*.5,y0+q*depth-z*amp];
  let mx=live?Math.max(1e-6,v[57]):1,lv=live?Math.max(.12,Math.min(1,(20*Math.log10(Math.max(v[57],1e-9))+30)/36)):0;
  const H=(i,j)=>{if(!live)return 0;const x=v[8+j*7+i];return x<-8?0:x/mx*lv};
  const inside=()=>true;
  g.save();g.lineCap='round';g.lineJoin='round';
  /* the rattle under the surface: wires, a second plate, a bridge or chain links, nearer when the Gap is small */
  if(rat>0){const yb=bot+6-gap*8,a=.35+.5*rat;g.globalAlpha=hit?.95:a;g.strokeStyle=hit?hi:mut;g.fillStyle=hit?hi:mut;g.lineWidth=1;
    if(rt===0){const n=3+Math.round(rat*7);for(let k=0;k<n;k++){const u=.15+.7*k/Math.max(1,n-1),A=P(u,1,0),B=P(u,0,0);g.beginPath();g.moveTo(A[0],yb+4);g.lineTo(B[0]+8,yb-6);g.stroke()}}
    else if(rt===1){const A=P(0,1,0),B=P(1,1,0);g.setLineDash([4,3]);g.beginPath();g.moveTo(A[0]+6,yb+2);g.lineTo(B[0]-6,yb+2);g.lineTo(B[0]+sk*.5,yb-8);g.lineTo(A[0]+sk*.5+12,yb-8);g.closePath();g.stroke();g.setLineDash([])}
    else if(rt===2){const A=P(.08,1,0);g.lineWidth=2.2;g.beginPath();g.moveTo(A[0],yb);g.lineTo(A[0]+wd*.12,yb);g.stroke();g.lineWidth=1;txt(g,'bridge',A[0]+wd*.06,yb+10,mut,8,'center')}
    else{const n=4+Math.round(rat*8);for(let k=0;k<n;k++){const u=.1+.8*k/Math.max(1,n-1),A=P(u,1,0);g.beginPath();g.ellipse(A[0],yb+(k%2?2:-2),4,2.2,0,0,2*PI);g.stroke()}}
    g.globalAlpha=1;txt(g,LATC.RTYPES[rt]+(hit?' · rattling':''),10,h-6,hit?hi:mut,8)}
  /* the surface */
  const col=live?hi:un;g.strokeStyle=col;g.lineWidth=live?1.4:1.1;
  if(sh===3){g.globalAlpha=live?.95:.7;g.beginPath();for(let k=0;k<49;k++){const z=live?Math.max(-1,Math.min(1,(v[8+k]||0)/mx*lv)):0,[x,y]=P(k/48,.5,z);k?g.lineTo(x,y):g.moveTo(x,y)}g.stroke();
    g.globalAlpha=.8;g.strokeStyle=ink;g.lineWidth=2;for(const u of ed===1?[]:ed===2?[0]:[0,1]){const[x,y]=P(u,.5,0);g.beginPath();g.moveTo(x,y-8);g.lineTo(x,y+8);g.stroke()}}
  else{
    /* a round skin: the grid is cut at the rim (points outside it stay still) */
    if(sh===2){g.save();g.beginPath();for(let k=0;k<=48;k++){const a=k/48*2*PI,[x,y]=P(.5+.5*Math.cos(a),.5+.5*Math.sin(a),Math.sin(a)<0?1.2:0);k?g.lineTo(x,y):g.moveTo(x,y)}g.clip()}
    for(let j=0;j<7;j++)for(let i=0;i<7;i++){if(!inside(i,j))continue;const z=H(i,j);if(z===null)continue;const A=P(i/6,j/6,z);
      for(const[di,dj]of[[1,0],[0,1]]){const i2=i+di,j2=j+dj;if(i2>6||j2>6||!inside(i2,j2))continue;const z2=H(i2,j2);if(z2===null)continue;const B=P(i2/6,j2/6,z2);
        g.globalAlpha=live?.35+.6*Math.min(1,Math.abs(z+z2)):.42;g.beginPath();g.moveTo(A[0],A[1]);g.lineTo(B[0],B[1]);g.stroke()}}
    if(sh===2)g.restore();
    /* the edge */
    g.globalAlpha=.75;g.strokeStyle=ink;g.lineWidth=1.3;if(ed===1)g.setLineDash([3,4]);g.beginPath();
    if(sh===2){for(let k=0;k<=48;k++){const a=k/48*2*PI,[x,y]=P(.5+.5*Math.cos(a),.5+.5*Math.sin(a),0);k?g.lineTo(x,y):g.moveTo(x,y)}}
    else{const c=[P(0,0,0),P(1,0,0),P(1,1,0),P(0,1,0)];g.moveTo(c[0][0],c[0][1]);for(const q of c.slice(1))g.lineTo(q[0],q[1]);g.closePath()}
    g.stroke();g.setLineDash([]);
    if(ed===2){g.lineWidth=4;g.strokeStyle=mut;g.beginPath();if(sh===2){for(let k=0;k<=16;k++){const a=PI/2+k/16*PI,[x,y]=P(.5+.5*Math.cos(a),.5+.5*Math.sin(a),0);k?g.lineTo(x,y):g.moveTo(x,y)}}else{const A=P(0,0,0),B=P(0,1,0);g.moveTo(A[0],A[1]);g.lineTo(B[0],B[1])}g.stroke()}}
  /* the strike point and the two pick-ups */
  const q1=sh===3?.5:(+p.sy||0)/100,q2=sh===3?.5:(+p.py||0)/100,pw=(+p.pwid||0)/100*.3,ppx=(+p.px||0)/100;
  const S=P((+p.sx||0)/100,q1,0);g.globalAlpha=eff?0:1;g.fillStyle=live&&v[7]?hi:un;g.beginPath();g.arc(S[0],S[1],3.6,0,2*PI);g.fill();
  if(!eff){g.globalAlpha=.6;g.strokeStyle=g.fillStyle;g.lineWidth=1.4;g.beginPath();g.moveTo(S[0]-9,S[1]-16);g.lineTo(S[0]-2,S[1]-4);g.stroke()}
  g.globalAlpha=.9;g.strokeStyle=ink;g.lineWidth=1.2;for(const[u,l]of[[Math.max(0,ppx-pw),'L'],[Math.min(1,ppx+pw),'R']]){const[x,y]=P(u,q2,0);g.beginPath();g.arc(x,y,3,0,2*PI);g.stroke();txt(g,l,x,y-6,mut,7,'center')}
  g.restore();
  if(live&&v[5]>=1)txt(g,'Note lowered: the grid cannot ring this high',w-10,h-6,hi,8,'right');
  else if(!live)txt(g,(+p.stiff||0)>60?'Plate':(+p.stiff||0)>25?'Stiff skin':'Skin',w-10,h-6,mut,8,'right')}
const PHYLT={type:'latt',pfx:'lt',name:'Lattice',cat:'Physical',vw:580,grp:['Physical','#c9b27c'],desc:'A surface of masses on springs: a skin, a plate or a string you hit, pluck or bow, with snare wires, a loose plate, a sitar bridge or a chain that rattle against it',
  hint:'Shape and Edge set what it is, Rattle what buzzes under it',
  logo:['#c9b27c','#2a2113','<path d="M8 30l12-14h22l-12 14z" stroke-width="1.8"/><path d="M14 23h22M17 19.5h22M11 26.5h22M15 30l12-14M22 30l12-14M29 30l12-14" stroke-width="1.1"/><path d="M10 37h26" stroke-width="1.6" stroke-dasharray="2 2"/>','LATTICE'],
  icon:'<path d="M3 17l5-9h13l-5 9z"/><path d="M6 12.5h12M7.5 17l5-9M12 17l5-9"/><path d="M4 21h14" stroke-dasharray="2 2"/>',
  p:LATP,lab:LATL,init:{grid:'12x12',gshape:'Square',edge:'Fixed',rtype:'Snare wires',exc:'Mallet',mode:'Instrument',knote:'C3',hifi:'Off',ksrc:'Fixed',ksrcT:''},
  sel:[['grid','Grid',LATC.GRIDS.map(x=>[x,x.replace('x',' x ')])],['gshape','Shape',LATC.SHAPES],['edge','Edge',LATC.EDGES],['rtype','Rattle type',LATC.RTYPES],
    ['exc','Exciter',LATC.EXCS],['mode','Mode',LATC.MODES],['knote','Note',PHYK.notes],['hifi','Hi-Fi',LATC.HIFIS],['ksrc','Pitch from',['Fixed','Song key','MIDI track']],['ksrcT','Notes from',KINO]],
  gI:[['gain'],[]],
  sec:[['Surface',['tens','stiff'],['gshape','grid']],['Edge',[],['edge']],['Decay',['loss','hiloss'],[]],['Rattle',['rattle','gap'],['rtype']],
    ['Exciter',['hard','bpres','bspd','noise'],['exc']],['Strike',['sx','sy'],[]],['Pick-up',['px','py','pwid'],[]],['Voice',['voices','tune','fine'],['hifi']]],
  tabs:[['Surface',[['Surface','Edge'],['Decay'],['Rattle']],'What it is: the shape, the grid, how it rings and what rattles under it'],
    ['Playing',[['Exciter'],['Strike','Pick-up']],'How it is hit and where you listen'],['Voice',[['Voice'],['glob']],'The voices, the tuning and the output']],
  fold0:[],tip:LATT,short:{},pre:LATPRESETS,defNote:'A square skin hit with a mallet: a clean, short drum tone.',rep:64,
  key:I=>[I.grid,I.gshape,I.edge,I.rtype,I.rattle,I.gap,I.stiff,I.sx,I.sy,I.px,I.py,I.pwid,I.exc,I.mode,I.knote].join(','),paint:latPaint};
/* the effect (phyReg: a track effect, Mode Effect, Exciter Audio) has its own short panel: no strike, exciter or voices; the instrument
   (phiReg) has the whole panel with tabs. PHY.reg.latt is the effect's entry (its panel reads it); its key reads an effect or an instrument. */
try{if(typeof ND==='function'&&!FXDEF.latt){const R=PHYLT,eff=R.pre.filter(q=>q.values.mode==='Effect'),EK=['tens','stiff','loss','hiloss','rattle','gap','px','py','pwid','mix','gain'],ep={};for(const k of EK)ep[k]=LATP[k];
  phyReg(Object.assign({},R,{p:ep,init:Object.assign({},R.init,{mode:'Effect',exc:'Audio'}),pre:eff,defNote:'Rings the sound on this track through a square skin: a plain starting point.',
    sel:R.sel.filter(s=>!['mode','exc'].includes(s[0])),glob:[['mix','gain'],['hifi']],
    sec:[['Surface',['tens','stiff'],['gshape','grid']],['Edge',[],['edge']],['Decay',['loss','hiloss'],[]],['Rattle',['rattle','gap'],['rtype']],['Pick-up',['px','py','pwid'],[]],['Pitch',[],['ksrc','ksrcT','knote']]],fold0:[],
    vis:(p,q)=>{const e=q('knote');if(e)e.classList.toggle('phoff',p.ksrc==='Song key'||p.ksrc==='MIDI track');const t=q('ksrcT');if(t)t.classList.toggle('phoff',p.ksrc!=='MIDI track')},
    key:x=>{const q=x&&x.type&&x.p?x.p:(x||{});return R.key(q)+'|'+q.mix},paint:R.paint}))}
  if(typeof phiReg==='function')phiReg(Object.assign({},PHYLT,{sel:PHYLT.sel.filter(s=>!['mode','knote','ksrc','ksrcT'].includes(s[0])).map(s=>s[0]==='exc'?['exc','Exciter',['Mallet','Pluck','Bow']]:s)}));
  if(!PHY.reg.latt)PHY.reg.latt=PHYLT}
catch(e){console.warn('Fortuan Lattice',e)}
/* the worklets: 'al-latt' plays notes (the pooled voice engine's messages, as al-mlth: {P,id,sw}, {n:[[when,dur,hz,vel,id,tag,pitch]]},
   {off:[tag,fast]}, {x}, {live}, {die}); 'al-latt-fx' is the effect (Mode Effect: the input rings the surface at Note). Both skip the
   maths once nothing has sounded for 0.25 s (the effect: 3 s of silent input), so an idle Lattice costs nothing. With {live} they post
   the display report (the same 64 numbers as 421Thalamus's) whenever the core makes a new one (30 a second while it rings). */
function latProc(){const C=latCore(),SR=sampleRate;
 class Latt extends AudioWorkletProcessor{
  constructor(o){super();this.e=new C.Engine(SR);this.pp=new Map();this.pid=-1;this.pend=[];this.tg=new Map();this.live=0;this.dead=0;this.q=0;this.ds=0;this.zz=new Float32Array(128);
   this.port.onmessage=e=>this.apply(e.data);const po=(o&&o.processorOptions)||{};for(const d of(po.msgs||[]))this.apply(d)}
  apply(d){if(!d)return;
   if(d.P){this.pp.set(d.id,d.P);if(this.pp.size>64)this.pp.delete(this.pp.keys().next().value);if(d.sw||this.pid<0){this.e.set(d.P);this.pid=d.id}}
   if(d.n)for(const q of d.n){const s=Math.round(q[0]*SR),p=Math.round(q[6]!=null?q[6]:69+12*Math.log2(q[2]/440)),tg=q[5]||0;
    this.pend.push([s,1,p,q[3],tg,q[4]]);this.pend.push([s+Math.max(1,Math.round(q[1]*SR)),0,p,0,tg,0])}
   if(d.off){const tg=d.off[0];let on=false;for(let k=this.pend.length-1;k>=0;k--){const x=this.pend[k];if(x[4]===tg){if(x[1]===1)on=true;this.pend.splice(k,1)}}
    if(!on&&this.tg.has(tg)){this.e.noteOff(this.tg.get(tg));this.tg.delete(tg)}}
   if(d.x){this.pend.length=0;this.tg.clear();this.e.allOff()}
   if(d.live)this.live=1;if(d.die){this.dead=1;this.pend.length=0}}
  fire(x){if(x[1]){if(x[5]!==this.pid&&this.pp.has(x[5])){this.e.set(this.pp.get(x[5]));this.pid=x[5]}if(x[4])this.tg.set(x[4],x[2]);this.e.noteOn(x[2],x[3])}
   else{if(x[4])this.tg.delete(x[4]);this.e.noteOff(x[2])}}
  process(ins,outs){const out=outs[0],L=out[0],R=out[1]||(this.zz.length>=L.length?this.zz:(this.zz=new Float32Array(L.length))),N=L.length,f0=currentFrame,e=this.e;if(this.dead)return true;
   let due=null;const pd=this.pend;if(pd.length){for(let k=pd.length-1;k>=0;k--)if(pd[k][0]<f0+N){(due||(due=[])).push(pd[k]);pd.splice(k,1)}if(due&&due.length>1)due.sort((a,b)=>a[0]-b[0]||a[1]-b[1])}
   if(!due&&this.q>SR*.25){L.fill(0);R.fill(0);return true}
   let done=0;if(due)for(const x of due){const off=Math.max(0,Math.min(N,x[0]-f0));if(off>done){e.render(L,R,off-done,null,done);done=off}this.fire(x)}
   if(done<N)e.render(L,R,N-done,null,done);
   const nv=e.voices();if(nv||due)this.q=0;else{let pk=0;for(let i=0;i<N;i++){const a=Math.abs(L[i])+Math.abs(R[i]);if(a>pk)pk=a}if(pk<1e-7){this.q+=N;if(this.q>SR*.25)e.quiet()}else this.q=0}
   if(this.live&&e.drSeq!==this.ds){this.ds=e.drSeq;this.port.postMessage({fr:new Float32Array(e.drV)})}
   return true}}
 registerProcessor('al-latt',Latt);
 class LattFx extends AudioWorkletProcessor{
  constructor(o){super();this.e=new C.Engine(SR);const po=(o&&o.processorOptions)||{};this.set(po.p);this.m=new Float32Array(128);this.q=0;this.ds=0;
   this.port.onmessage=e=>{const d=e.data||{};if(d.p)this.set(d.p)}}
  set(p){this.e.set(Object.assign({},p||{},{mode:'Effect',exc:'Audio'}))}
  process(ins,outs){const i=ins[0]||[],o=outs[0];if(!o||!o[0])return true;const N=o[0].length,L=o[0],R=o[1]||o[0];if(this.m.length<N)this.m=new Float32Array(N);const m=this.m,a=i[0],b=i[1]||i[0];
   let sil=true;if(a){for(let k=0;k<N;k++){const v=(a[k]+b[k])*.5;m[k]=v;if(v!==0)sil=false}}else m.fill(0,0,N);
   if(sil){this.q+=N;if(this.q>SR*3){if(this.q-N<=SR*3)this.e.quiet();L.fill(0);if(R!==L)R.fill(0);return true}}else this.q=0;
   this.e.input(m,N);this.e.render(L,R,N,null,0);
   if(this.e.drSeq!==this.ds){this.ds=this.e.drSeq;this.port.postMessage({fr:new Float32Array(this.e.drV)})}
   return true}}
 registerProcessor('al-latt-fx',LattFx)}
function latWL(){return '\n/* ===== task LTC: Lattice in the web engine (latt_core.h line for line) ===== */\n'+latCore.toString()+'\n('+latProc.toString()+')();\n'}
{const _w=sndWL;sndWL=function(){return _w()+latWL()}}
/* ---------- main thread ---------- */
/* off switch: UI.latOn=false makes the web engine silent for Lattice (it then plays in 421Thalamus only; the effect lets the sound through) */
function latOn(){return!(typeof UI==='object'&&UI&&UI.latOn===false)}
function latOK(I){return!!I&&I.preset==='latt'&&latOn()}
{const _fi=fweIs;fweIs=function(ty){return ty==='latt'?latOn():_fi(ty)}}
const LATS=new WeakMap(),LATK=Object.keys(LATP).concat(PHYLT.sel.map(s=>s[0]));
function latPar(I){const o={};for(const k of LATK){const v=I[k];if(typeof v==='number'||typeof v==='string'||typeof v==='boolean')o[k]=v}o.mode='Instrument';return o}
function latSendP(st,I,c){const P=latPar(I),sig=JSON.stringify(P);if(sig!==st.sig){st.sig=sig;st.pid=st.nid++;pvSend(st,{P,id:st.pid,sw:c===ctx?1:0})}return st.pid}
/* the picture: the worklet's report into the same place 421Thalamus's goes */
function latRep(I,a){try{const t=S.tracks.find(x=>x.inst===I);if(!t)return;const id=String(t.id);if(!a||a.length<64||!(a[0]>=1)){PHYI.st.delete(id);PHYI.last=performance.now();return}
  const s=PHYI.st.get(id)||{v:new Float32Array(64),seq:0,at:0};s.v.set(a.subarray?a.subarray(0,64):a.slice(0,64));s.seq++;s.at=PHYI.last=performance.now();PHYI.st.set(id,s)}catch(e){}}
function latPlay(c,I,ch,p,w,dur,v,tag){const key=ch.triv?ch.dest:ch.in,st=pvState(c,key,'al-latt',LATS),id=latSendP(st,I,c);if(!id)return null;
 if(c===ctx){st.I=I;if(!st.hk){st.hk=1;pvSend(st,{live:1});const hook=n=>{if(st.node)st.node.port.onmessage=e=>{if(e.data&&e.data.fr)latRep(st.I,e.data.fr)};else if(n<200)setTimeout(()=>hook(n+1),50)};hook(0)}}
 if(!st.nb){st.nb=[];if(c===ctx)queueMicrotask(()=>pvFlush(st))}st.nb.push([w,Math.max(.005,dur),440*Math.pow(2,(p-69)/12),Math.max(0,Math.min(1.5,v)),id,tag||0,p]);
 if(c===ctx){reg(c,st.stub||(st.stub={stop(){st.nb=null;pvSend(st,{x:1})},onended:null}));if(!ch.triv&&!st.tmo)st.tmo=setTimeout(()=>pvDrop(c,st),Math.max(0,(ch.end-c.currentTime)*1000)+20000)}
 try{hitMark(c,I,w,p,tag?.3:dur)}catch(e){}return st}
function latPush(I){if(!ctx)return;const m=LATS.get(ctx);if(!m)return;for(const st of m.values())if(st.I===I)latSendP(st,I,ctx)}
{const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(latOK(I)&&!phyNative()){if(c===ctx||c._wl){if(PVCH&&!CAPTS)latPlay(c,I,PVCH,p,w,dur,v);else latPlay(c,I,{triv:false,dest,in:dest,end:w+dur+9},p,w,dur,v,0)}return}return _s.apply(this,arguments)}}
{const _v=voiceOn;voiceOn=function(t,p,v){if(t&&latOK(t.inst)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))&&!phyNative()){ensureCtx();if(ctx.state!=='running')ctx.resume();let N=NODES.get(t.id);if(!N){syncGraph();N=NODES.get(t.id)}if(!N)return null;
  const tag=PVTAG++,st=latPlay(ctx,t.inst,{triv:true,dest:N.in,in:N.in,end:0},p,ctx.currentTime+.002,3600,v||.85,tag);if(!st)return null;pvFlush(st);return{off(fast){pvSend(st,{off:[tag,fast?1:0]})}}}return _v.apply(this,arguments)}}
if(typeof OfflineAudioContext!=='undefined'&&!OfflineAudioContext.prototype._lat){const sr0=OfflineAudioContext.prototype.startRendering;OfflineAudioContext.prototype.startRendering=function(){const m=LATS.get(this);if(m)for(const st of m.values())st.fin&&st.fin();return sr0.apply(this,arguments)};OfflineAudioContext.prototype._lat=1}
try{CHSENG.push(['al-latt',()=>LATS,I=>latOK(I)])}catch(e){}
/* a knob or choice that moves while a note rings reaches the web engine at once (as 421Thalamus's) */
try{const _c=changed;changed=function(){const r=_c.apply(this,arguments);try{const t=typeof curT==='function'?curT():null;if(t&&latOK(t.inst))latPush(t.inst)}catch(e){}return r}}catch(e){}
/* the effect half: the worklet instead of the pass-through, and its report to the picture */
try{if(FXDEF.latt&&NDN.latt){NDN.latt0=c=>{const g=c.createGain();return{in:g,out:g,set(){}}};NDN.latt=c=>latOn()&&!phyNative()?latKin(wk(c,'al-latt-fx')):NDN.latt0(c);
  const _d=VIZX.latt;VIZX.latt=function(g,w,h,f,X){try{if(X&&X.m&&X.m.fr&&X._ltr!==X.m.fr){X._ltr=X.m.fr;if(!phyFeed(String(f.id),X.m.fr,64,'latt'))PHY.st.delete(String(f.id))}}catch(e){}return _d.apply(this,arguments)}}}catch(e){console.warn('task LTC effect',e)}
/* Pitch from (effect): Song key writes the key's note into Note (its octave kept), here and for 421Thalamus; MIDI track follows the
   newest live key of that track in the web engine (task KIN's KIN.last; 421Thalamus reads the clip notes itself, scene_load.h) */
function latKeyNote(p){try{const k=ftcKey(),i=Math.max(0,PHYK.notes.indexOf(p.knote||'C3')),r=((k.root|0)%12+12)%12;return PHYK.notes[Math.min(127,12*Math.floor(i/12)+r)]}catch(e){return p.knote}}
function latSongKey(){try{for(const t of S.tracks)for(const f of t.fx||[])if(f&&f.type==='latt'&&f.p&&f.p.ksrc==='Song key'){const n=latKeyNote(f.p);if(n&&n!==f.p.knote)f.p.knote=n}}catch(e){}}
try{const _c2=changed;changed=function(){latSongKey();return _c2.apply(this,arguments)}}catch(e){}
function latKin(w){const kx={cur:{},set(){w.set(w.p)}};const s0=w.set;
  w.set=function(p){p=p||{};kx.cur=p.ksrc==='MIDI track'&&p.ksrcT?{psrc:'notes',ptrk:p.ksrcT}:{};const kn=kx.cur.ptrk!=null?KIN.last[kx.cur.ptrk]:undefined;
    const q=kn>=0&&kn<128?Object.assign({},p,{knote:PHYK.notes[kn]}):p;this.p=p;if(this.node)this.node.port.postMessage({p:q});else s0.call(this,q),this.p=p};
  try{KIN.X.add(kx)}catch(e){}return w}
/* the dial boxes (task DBX): Tension is the main dial, Decay and Mix boxed, the rest plain */
if(typeof DBX!=='undefined'&&DBX.T){DBX.T['i:latt']='tens|loss,gain';DBX.T.latt='tens|loss,mix';DBX.M=null}
/* words: Lattice plays in the web engine and in 421Thalamus */
try{if(PRESETS.latt)PRESETS.latt.desc=PHYLT.desc+'. Plays in the web engine and in 421Thalamus.';
  Object.defineProperty(FXDESC,'latt',{get:()=>PHYLT.desc+'. Plays in the web engine and in 421Thalamus.',enumerable:true,configurable:true})}catch(e){}
