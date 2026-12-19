/* ---------- Monolith: the page side ---------- */
const MLTC=mltCore();
/* a preset's values with its template's bands filled in (the knobs always show the bands that sound) */
function mltFill(v){const o=Object.assign({},v),t=MLTC.TPLS.indexOf(o.mtpl||'Metal bar');if(t>=0&&t<8)for(let k=0;k<8;k++){o['r'+(k+1)]=MLTC.TR[t][k];o['g'+(k+1)]=MLTC.TG[t][k]}return o}
const MLTP=(()=>{const o={};for(const q of MLTC.PAR){const u={imp:'%',ihard:'%',idiff:'%',nlev:'%',ncol:'%',nrate:'Hz',natt:'ms',ndec:'ms',nsus:'%',nrel:'ms',ndel:'ms',vsens:'%',mlev:'%',mdec:'ph:s',mtilt:'%',mpick:'%',olev:'%',osize:'ph:x',
  odec:'ph:s',olow:'%',ohigh:'%',odisp:'%',ocoup:'%',ocoll:'%',opos:'%',opmod:'%',xlev:'%',spread:'%',rdamp:'%',gain:'dB',voices:'n',glide:'ms',tune:'st',fine:'ct'}[q[0]]||(/^r[1-8]$/.test(q[0])?'ph:x':'%');
  const lg=['nrate','ndec','nrel','mdec','odec','osize'].includes(q[0])||/^r[1-8]$/.test(q[0]);o[q[0]]=lg?[q[1],q[2],q[3],u,1]:[q[1],q[2],q[3],u]}return o})();
const MLTL={imp:'Impact',ihard:'Hardness',idiff:'Diffuse',nlev:'Noise',ncol:'Colour',nrate:'Rate',natt:'Attack',ndec:'Decay',nsus:'Sustain',nrel:'Release',ndel:'Delay',vsens:'Velocity',
  mlev:'Modal',mdec:'Decay',mtilt:'Tilt',mpick:'Pick-up',olev:'Object',osize:'Size',odec:'Decay',olow:'Low decay',ohigh:'High decay',odisp:'Dispersion',ocoup:'Coupling',ocoll:'Collision',opos:'Position',opmod:'Pitch mod',
  xlev:'Exciter',spread:'Spread',rdamp:'Release mute',gain:'Volume',voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine'};
for(let k=1;k<=8;k++){MLTL['r'+k]='Ratio '+k;MLTL['g'+k]='Level '+k}
const MLTT={imp:'Impact: how loud the hit is that sets the object ringing. 0 leaves only the noise.',ihard:'Hardness: a soft mallet (dark, round) to a hard one (a bright click). Velocity makes it harder too.',
  idiff:'Diffuse: smears the hit into a short scratch of noise, like a brush or a rough stick.',nlev:'Noise: how much noise excites the object: breath, bowing, rain. It follows its own envelope.',
  ntype:'Noise type: White (plain hiss), Coloured (hiss through a filter, set by Colour), Crackle (random pops, set by Rate) or Pulse (a buzzing tone at the note, like a reed or a bow).',
  ncol:'Colour: how bright the noise is, from a dark rumble to a bright hiss.',nrate:'Rate: how many pops a second Crackle makes.',natt:'Attack: how long the noise takes to swell in.',ndec:'Decay: how long the noise takes to fall to Sustain.',
  nsus:'Sustain: the noise level while you hold the key. 0 makes it a burst.',nrel:'Release: how long the noise takes to stop after the key is let go.',ndel:'Delay: the noise starts this long after the hit.',
  vsens:'Velocity: how much how hard you play changes the level and the hardness of the hit.',mtpl:'Template: the tuning of the 8 bands: bells, chimes, tines, harp strings, a metal bar, a marimba bar, glass or a gong. Custom is your own (Bands tab). Choosing one fills in the bands.',
  mlev:'Modal: how loud the 8 tuned bands are.',mdec:'Decay: how long the bands ring.',mtilt:'Tilt: makes the higher bands ring longer (right) or die sooner (left), like metal against wood.',
  mpick:'Pick-up: shapes the bands like a pick-up placed along the object; some bands get louder, some quieter.',otype:'Object: what the waveguide is: a String, a closed Tube (hollow, odd harmonics), a Plate, a Membrane (drum skin), a Box or a Spring.',
  olev:'Object: how loud the waveguide object is.',osize:'Size: makes the object smaller (higher) or bigger (lower) than the note. 2 is an octave up.',odec:'Decay: how long the object rings, in its middle tones.',
  olow:'Low decay: the lows ring longer (right) or shorter (left) than the middle.',ohigh:'High decay: the highs ring longer (right) or shorter (left) than the middle. Left is wood or felt, right is glass or steel.',
  odisp:'Dispersion: the higher tones run faster, like a stiff piano string or a spring: the sound turns bell-like and chirpy.',ocoup:'Coupling: how much the parts of a Plate, Membrane, Box or Spring pass their energy to each other. More is denser and more shimmering.',
  ocoll:'Collision: the object hits a stop when it swings too far, so it rattles and buzzes like a loose fret or a snare.',opos:'Position: where the object is hit, from the end to the middle. A middle hit loses some tones.',
  opmod:'Pitch mod: a hard hit raises the pitch a little and it falls as the sound dies, like a big drum or a tight string.',xlev:'Exciter: lets you hear the hit and the noise themselves, straight to the output.',
  spread:'Spread: spreads the bands and the parts of the object left and right.',rdamp:'Release mute: a hand laid on the object when you let the key go: the ringing stops sooner.',gain:'Volume: the output level.',
  route:'Routing: Parallel rings both resonators from the exciter. Modal into Object makes the bands ring the object (a bar on a body), Object into Modal the other way round.',
  vmode:'Voice mode: Poly plays chords; Mono plays one note at a time and strikes every note; Legato plays one note and glides to the next without a new hit while you hold the first.',
  voices:'Voices: how many notes can ring at once in Poly. The oldest fades out in 3 ms when you play more.',glide:'Glide: how long the pitch takes to slide to the next note.',tune:'Tune: transposes in semitones.',fine:'Fine: tunes in cents (hundredths of a semitone).'};
for(let k=1;k<=8;k++){MLTT['r'+k]='Ratio '+k+': the tuning of band '+k+' as a multiple of the note (0.25 to 16). Turning it makes the template Custom.';MLTT['g'+k]='Level '+k+': how loud band '+k+' is. Turning it makes the template Custom.'}
/* the display: the exciter at the left, the 8 bands hanging like chimes at the top (lit by how loud they ring), the object below with
   the shape of its first loop from the report; the arrows show the routing. Painted only when a knob or the report changed (phiTick). */
function mltPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',hi='#ffd68a',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');const live=!!(v&&v[0]>=1),tp=Math.max(0,MLTC.TPLS.indexOf(p.mtpl||'Metal bar')),ot=Math.max(0,MLTC.OTYPES.indexOf(p.otype||'Plate')),ro=Math.max(0,MLTC.ROUTES.indexOf(p.route||'Parallel'));
  const R=[],G=[];for(let k=0;k<8;k++){R.push(tp<8?MLTC.TR[tp][k]:+p['r'+(k+1)]||k+1);G.push(tp<8?MLTC.TG[tp][k]:(+p['g'+(k+1)]||0))}
  const ex0=10,ex1=58,mx0=72,mx1=w-10,my0=26,my1=92,oy0=104,oy1=h-12;
  txt(g,(tp<8?MLTC.TPLS[tp]:'Custom bands')+' · '+MLTC.OTYPES[ot],10,14,ink,10);
  if(live)txt(g,(v[1]<1000?v[1].toFixed(1):Math.round(v[1]))+' Hz',w-10,14,mut,9,'right');else txt(g,['Parallel','Modal → Object','Object → Modal'][ro],w-10,14,mut,9,'right');
  g.save();
  /* the exciter: a mallet (its head grows softer with Hardness) and the noise envelope under it */
  const hd=(+p.ihard||0)/100,imp=(+p.imp||0)/100,cx=(ex0+ex1)/2,hy=my0+20,hr=4+5*(1-hd),hit=live&&v[6]>0;
  g.strokeStyle=ink;g.globalAlpha=.35+.55*imp;g.lineWidth=1.6;g.beginPath();g.moveTo(cx-12,hy+16);g.lineTo(cx+2,hy+2);g.stroke();
  g.fillStyle=hit?hi:un;g.globalAlpha=(.3+.6*imp)*(hit?1:.8);g.beginPath();g.arc(cx+4,hy,hr,0,2*PI);g.fill();
  if((+p.idiff||0)>0){g.globalAlpha=.25+.5*(+p.idiff/100);g.fillStyle=ink;for(let i=0;i<9;i++){const a=i*2.4,r=hr+3+((i*7)%5);g.fillRect(cx+4+Math.cos(a)*r,hy+Math.sin(a)*r,1.2,1.2)}}
  g.globalAlpha=1;txt(g,'Impact',cx,my1-6,mut,8,'center');
  const nl=(+p.nlev||0)/100,ey0=oy0+6,ey1=oy1-14,ew=ex1-ex0;
  if(nl>0){const at=+p.natt||0,dc=+p.ndec||300,su=(+p.nsus||0)/100,rl=+p.nrel||200,dl=+p.ndel||0,tot=dl+at+dc+300+rl,X=t=>ex0+ew*t/tot,Y=e=>ey1-(ey1-ey0)*e;
    g.strokeStyle=un;g.globalAlpha=.35+.55*nl;g.lineWidth=1.3;g.beginPath();g.moveTo(X(0),Y(0));g.lineTo(X(dl),Y(0));g.lineTo(X(dl+at),Y(1));g.lineTo(X(dl+at+dc),Y(su));g.lineTo(X(dl+at+dc+300),Y(su));g.lineTo(X(tot),Y(0));g.stroke();
    if(live){g.globalAlpha=1;g.fillStyle=hi;g.beginPath();g.arc(ex0+ew*.5,Y(Math.max(0,Math.min(1,v[2]))),2.4,0,2*PI);g.fill()}
    g.globalAlpha=1;txt(g,(p.ntype||'White')+' noise',cx,oy1,mut,8,'center')}
  else{g.globalAlpha=1;txt(g,'No noise',cx,oy1,mut,8,'center')}
  /* the bands: 8 hanging bars, longer for lower tones, lit by their level */
  const mlev=(+p.mlev||0)/100,bw=(mx1-mx0)/8;g.globalAlpha=.5;g.strokeStyle=mut;g.lineWidth=1;g.beginPath();g.moveTo(mx0,my0);g.lineTo(mx1,my0);g.stroke();
  for(let k=0;k<8;k++){const r=Math.max(.25,R[k]),len=Math.max(10,(my1-my0-12)*Math.min(1,1/Math.sqrt(r)*1.05)),x=mx0+bw*(k+.5);
    const lv=live?Math.max(0,Math.min(1,(v[8+k]+62)/46)):G[k]/100*.55;g.globalAlpha=mlev>0&&G[k]>0?.18+.8*lv:.12;g.fillStyle=lv>.75&&live?hi:un;g.fillRect(x-3,my0+2,6,len);
    g.globalAlpha=.6;g.strokeStyle=ink;g.lineWidth=.8;g.beginPath();g.moveTo(x,my0);g.lineTo(x,my0+2);g.stroke();
    g.globalAlpha=1;txt(g,r<10?r.toFixed(r<1||r%1?2:0).replace(/\.?0+$/,'')||'0':r.toFixed(1),x,my1+2,mut,7,'center')}
  /* the object: its outline and the shape of its first loop (the report), or a still line from the knobs */
  const olev=(+p.olev||0)/100,ox=mx0,ow=mx1-mx0,oc=(oy0+oy1)/2,oh=oy1-oy0-4;g.globalAlpha=.35+.5*olev;g.strokeStyle=ink;g.lineWidth=1.2;g.beginPath();
  if(ot===0){g.moveTo(ox,oc);g.lineTo(ox+ow,oc);g.moveTo(ox,oc-7);g.lineTo(ox,oc+7);g.moveTo(ox+ow,oc-7);g.lineTo(ox+ow,oc+7)}
  else if(ot===1){g.rect(ox,oc-oh*.28,ow,oh*.56);g.moveTo(ox+ow,oc-oh*.28);g.lineTo(ox+ow,oc+oh*.28)}
  else if(ot===2){g.moveTo(ox+14,oc-oh*.42);g.lineTo(ox+ow,oc-oh*.42);g.lineTo(ox+ow-14,oc+oh*.42);g.lineTo(ox,oc+oh*.42);g.closePath()}
  else if(ot===3){g.ellipse(ox+ow/2,oc,ow/2,oh*.42,0,0,2*PI)}
  else if(ot===4){const d=12;g.rect(ox,oc-oh*.35+d/2,ow-d,oh*.7-d/2);g.moveTo(ox,oc-oh*.35+d/2);g.lineTo(ox+d,oc-oh*.35);g.lineTo(ox+ow,oc-oh*.35);g.lineTo(ox+ow-d,oc-oh*.35+d/2);g.moveTo(ox+ow,oc-oh*.35);g.lineTo(ox+ow,oc+oh*.35-d/2);g.lineTo(ox+ow-d,oc+oh*.35)}
  else{for(let i=0;i<=120;i++){const u=i/120,x=ox+u*ow,y=oc+Math.sin(u*PI*2*14)*oh*.22;i?g.lineTo(x,y):g.moveTo(x,y)}}
  g.stroke();
  let mxv=0;if(live)for(let j=0;j<32;j++)mxv=Math.max(mxv,Math.abs(v[16+j]));const og=mxv>1e-6?Math.max(.12,Math.min(1,(20*Math.log10(mxv)+66)/56)):0;const amp=ot===1?oh*.26:ot===5?oh*.2:oh*.38;
  g.globalAlpha=live?.95:.5;g.strokeStyle=live?hi:un;g.lineWidth=live?1.8:1.2;g.beginPath();
  for(let j=0;j<=32;j++){const u=j/32,x=ox+u*ow,s=live?(v[16+(j%32)]/Math.max(mxv,1e-6))*og:Math.sin(u*PI)*(.25+.5*(+p.opos||0)/100)*(ot===1?Math.cos(u*PI*.5):1);const y=oc-s*amp*(ot===3||ot===2?Math.sin(u*PI):1);j?g.lineTo(x,y):g.moveTo(x,y)}
  g.stroke();
  if((+p.ocoll||0)>0){g.globalAlpha=.6;g.strokeStyle=mut;g.setLineDash([2,3]);const th=amp*(1-.95*(+p.ocoll/100))*.9+3;g.beginPath();g.moveTo(ox,oc-th);g.lineTo(ox+ow,oc-th);g.moveTo(ox,oc+th);g.lineTo(ox+ow,oc+th);g.stroke();g.setLineDash([])}
  /* the routing arrows */
  const arr=(x0,y0,x1,y1)=>{g.beginPath();g.moveTo(x0,y0);g.lineTo(x1,y1);g.stroke();const a=Math.atan2(y1-y0,x1-x0);g.beginPath();g.moveTo(x1,y1);g.lineTo(x1-5*Math.cos(a-.5),y1-5*Math.sin(a-.5));g.lineTo(x1-5*Math.cos(a+.5),y1-5*Math.sin(a+.5));g.closePath();g.fill()};
  g.globalAlpha=.55;g.strokeStyle=mut;g.fillStyle=mut;g.lineWidth=1;
  if(ro!==2)arr(ex1-2,hy,mx0-3,(my0+my1)/2);if(ro!==1)arr(ex1-2,hy+10,mx0-3,oc);
  if(ro===1)arr(mx0+bw*.5-10,my1+8,mx0+bw*.5-10,oy0+2);if(ro===2)arr(mx0+bw*.5-10,oy0+2,mx0+bw*.5-10,my1+8);
  g.restore()}
const PHYML={type:'mlth',pfx:'ml',name:'Monolith',cat:'Physical',vw:620,grp:['Physical','#c9b27c'],desc:'A modeling synth: a hit and a noise set tuned bands and a modelled object (string, tube, plate, skin, box or spring) ringing, alone or one into the other',
  hint:'Template tunes the bands, Object picks what rings below them',
  logo:['#c9b27c','#2a2113','<path d="M8 8h32" stroke-width="1.8"/><path d="M13 9v16M20 9v22M27 9v13M34 9v18" stroke-width="3"/><path d="M6 38c6-6 10-6 18 0s12 6 18 0" stroke-width="2.2"/>','MONOLITH'],
  icon:'<path d="M3 4h18"/><path d="M6 4v8M10 4v11M14 4v6M18 4v9"/><path d="M2 19c3-3 6-3 10 0s7 3 10 0"/>',
  p:MLTP,lab:MLTL,init:{ntype:'White',mtpl:'Metal bar',otype:'Plate',route:'Parallel',vmode:'Poly'},
  sel:[['ntype','Noise type',MLTC.NTYPES],['mtpl','Template',MLTC.TPLS],['otype','Object',MLTC.OTYPES],['route','Routing',MLTC.ROUTES.map((x,i)=>[x,['Parallel','Modal → Object','Object → Modal'][i]])],['vmode','Voice mode',MLTC.VMODES]],
  gI:[['gain'],[]],
  sec:[['Impact',['imp','ihard','idiff'],[]],['Noise',['nlev','ncol','nrate'],['ntype']],['Envelope',['natt','ndec','nsus','nrel','ndel','vsens'],[]],
    ['Modal',['mlev','mdec','mtilt','mpick'],['mtpl']],['Object',['olev','odec','osize'],['otype']],['Material',['olow','ohigh','odisp'],[]],['Motion',['ocoup','ocoll','opos','opmod'],[]],
    ['Band tuning',['r1','r2','r3','r4','r5','r6','r7','r8'],[]],['Band levels',['g1','g2','g3','g4','g5','g6','g7','g8'],[]],
    ['Mix',['xlev','spread','rdamp'],['route']],['Voice',['voices','glide','tune','fine'],['vmode']]],
  tabs:[['Exciter',[['Impact'],['Noise'],['Envelope']],'What sets it ringing: a hit and a noise with its own envelope'],['Resonators',[['Modal'],['Object'],['Material','Motion']],'The tuned bands and the modelled object'],
    ['Bands',[['Band tuning'],['Band levels']],'The 8 bands of the Modal resonator. Choosing a template fills them in; turning one makes the template Custom.'],['Mix',[['Mix'],['Voice'],['glob']],'Routing, levels and the voices']],
  fold0:[],tip:MLTT,short:{},pre:MLTPRESETS.map(q=>({name:q.name,note:q.note,values:mltFill(q.values)})),defNote:'A metal bar struck over a ringing plate: bright and clean.',rep:64,
  key:I=>[I.mtpl,I.otype,I.route,I.ntype,I.imp,I.ihard,I.idiff,I.nlev,I.natt,I.ndec,I.nsus,I.nrel,I.ndel,I.mlev,I.olev,I.opos,I.ocoll].concat([1,2,3,4,5,6,7,8].map(k=>I['r'+k]+':'+I['g'+k])).join(','),paint:mltPaint};
try{if(typeof phiReg==='function'){PHY.reg.mlth=PHYML;phiReg(PHYML)}}catch(e){console.warn('Fortuan Monolith',e)}
/* the worklet 'al-mlth' plays notes (the pooled voice engine's messages, as al-fila: {P,id,sw}, {n:[[when,dur,hz,vel,id,tag,pitch]]},
   {off:[tag,fast]}, {x}, {live}, {die}); it skips the maths once nothing has sounded for 0.25 s, so an idle Monolith costs nothing.
   With {live} it posts the display report (the same 64 numbers as 421Thalamus's) whenever the core makes a new one (30 a second). */
function mltProc(){const C=mltCore(),SR=sampleRate;
 class Mlth extends AudioWorkletProcessor{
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
 registerProcessor('al-mlth',Mlth)}
function mltWL(){return '\n/* ===== task MLT: Monolith in the web engine (mlth.cpp line for line) ===== */\n'+mltCore.toString()+'\n('+mltProc.toString()+')();\n'}
{const _w=sndWL;sndWL=function(){return _w()+mltWL()}}
/* off switch: UI.mltOn=false makes the web engine silent for Monolith (it then plays in 421Thalamus only) */
function mltOn(){return!(typeof UI==='object'&&UI&&UI.mltOn===false)}
function mltOK(I){return!!I&&I.preset==='mlth'&&mltOn()}
{const _fi=fweIs;fweIs=function(ty){return ty==='mlth'?mltOn():_fi(ty)}}
const MLTS=new WeakMap(),MLTK=Object.keys(MLTP).concat(PHYML.sel.map(s=>s[0]));
function mltPar(I){const o={};for(const k of MLTK){const v=I[k];if(typeof v==='number'||typeof v==='string'||typeof v==='boolean')o[k]=v}return o}
function mltSendP(st,I,c){const P=mltPar(I),sig=JSON.stringify(P);if(sig!==st.sig){st.sig=sig;st.pid=st.nid++;pvSend(st,{P,id:st.pid,sw:c===ctx?1:0})}return st.pid}
/* the picture: the worklet's report into the same place 421Thalamus's goes */
function mltRep(I,a){try{const t=S.tracks.find(x=>x.inst===I);if(!t)return;const id=String(t.id);if(!a||a.length<64||!(a[0]>=1)){PHYI.st.delete(id);PHYI.last=performance.now();return}
  const s=PHYI.st.get(id)||{v:new Float32Array(64),seq:0,at:0};s.v.set(a.subarray?a.subarray(0,64):a.slice(0,64));s.seq++;s.at=PHYI.last=performance.now();PHYI.st.set(id,s)}catch(e){}}
function mltPlay(c,I,ch,p,w,dur,v,tag){const key=ch.triv?ch.dest:ch.in,st=pvState(c,key,'al-mlth',MLTS),id=mltSendP(st,I,c);if(!id)return null;
 if(c===ctx){st.I=I;if(!st.hk){st.hk=1;pvSend(st,{live:1});const hook=n=>{if(st.node)st.node.port.onmessage=e=>{if(e.data&&e.data.fr)mltRep(st.I,e.data.fr)};else if(n<200)setTimeout(()=>hook(n+1),50)};hook(0)}}
 if(!st.nb){st.nb=[];if(c===ctx)queueMicrotask(()=>pvFlush(st))}st.nb.push([w,Math.max(.005,dur),440*Math.pow(2,(p-69)/12),Math.max(0,Math.min(1.5,v)),id,tag||0,p]);
 if(c===ctx){reg(c,st.stub||(st.stub={stop(){st.nb=null;pvSend(st,{x:1})},onended:null}));if(!ch.triv&&!st.tmo)st.tmo=setTimeout(()=>pvDrop(c,st),Math.max(0,(ch.end-c.currentTime)*1000)+20000)}
 try{hitMark(c,I,w,p,tag?.3:dur)}catch(e){}return st}
function mltPush(I){if(!ctx)return;const m=MLTS.get(ctx);if(!m)return;for(const st of m.values())if(st.I===I)mltSendP(st,I,ctx)}
{const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(mltOK(I)&&!phyNative()){if(c===ctx||c._wl){if(PVCH&&!CAPTS)mltPlay(c,I,PVCH,p,w,dur,v);else mltPlay(c,I,{triv:false,dest,in:dest,end:w+dur+9},p,w,dur,v,0)}return}return _s.apply(this,arguments)}}
{const _v=voiceOn;voiceOn=function(t,p,v){if(t&&mltOK(t.inst)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))&&!phyNative()){ensureCtx();if(ctx.state!=='running')ctx.resume();let N=NODES.get(t.id);if(!N){syncGraph();N=NODES.get(t.id)}if(!N)return null;
  const tag=PVTAG++,st=mltPlay(ctx,t.inst,{triv:true,dest:N.in,in:N.in,end:0},p,ctx.currentTime+.002,3600,v||.85,tag);if(!st)return null;pvFlush(st);return{off(fast){pvSend(st,{off:[tag,fast?1:0]})}}}return _v.apply(this,arguments)}}
if(typeof OfflineAudioContext!=='undefined'&&!OfflineAudioContext.prototype._mlt){const sr0=OfflineAudioContext.prototype.startRendering;OfflineAudioContext.prototype.startRendering=function(){const m=MLTS.get(this);if(m)for(const st of m.values())st.fin&&st.fin();return sr0.apply(this,arguments)};OfflineAudioContext.prototype._mlt=1}
try{CHSENG.push(['al-mlth',()=>MLTS,I=>mltOK(I)])}catch(e){}
/* the bands always show what sounds: a knob of the Bands tab that no longer matches the template makes it Custom; a knob or choice that
   moves while a note rings reaches the web engine at once (as 421Thalamus's) */
function mltSync(I){if(!I||I.preset!=='mlth')return;const t=MLTC.TPLS.indexOf(I.mtpl);if(t<0||t>=8)return;
  for(let k=0;k<8;k++)if(Math.abs((+I['r'+(k+1)])-MLTC.TR[t][k])>1e-9||Math.abs((+I['g'+(k+1)])-MLTC.TG[t][k])>1e-9){I.mtpl='Custom';try{const s=fxin.querySelector('.phid select[data-phs="mtpl"]');if(s)s.value='Custom'}catch(e){}return}}
try{const _c=changed;changed=function(){try{const t=typeof curT==='function'?curT():null;if(t&&t.inst&&t.inst.preset==='mlth')mltSync(t.inst)}catch(e){}const r=_c.apply(this,arguments);try{const t=typeof curT==='function'?curT():null;if(t&&mltOK(t.inst))mltPush(t.inst)}catch(e){}return r}}catch(e){}
/* choosing a template fills in its bands (first, before the kit's own handler stores the choice and calls changed) */
document.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('#fxin .phid select[data-phs="mtpl"]');if(!s)return;const t=curT();if(!t||!t.inst||t.inst.preset!=='mlth')return;
  const k=MLTC.TPLS.indexOf(s.value);if(k<0||k>=8)return;Object.assign(t.inst,mltFill({mtpl:s.value}))},true);
/* words: Monolith plays in the web engine and in 421Thalamus */
try{if(PRESETS.mlth)PRESETS.mlth.desc=PHYML.desc+'. Plays in the web engine and in 421Thalamus.'}catch(e){}
