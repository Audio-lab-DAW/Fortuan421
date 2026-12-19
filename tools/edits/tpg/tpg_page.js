/* ---------- Topograph: the page side ---------- */
const TPGC=tpgCore();
const TPGP=(()=>{const o={};const U={morph:'%',det:'%',rip:'%',ten:'%',damp:'%',push:'%',press:'%',rain:'%',size:'%',cx:'%',cy:'%',tilt:'tp:deg',sq:'%',chaos:'%',drift:'%',
  cut:'Hz',res:'%',ktrk:'%',fenv:'%',drive:'%',att:'ms',dec:'ms',sus:'%',rel:'ms',vsens:'%',eatt:'ms',edec:'ms',esus:'%',erel:'ms',esize:'%',emorph:'%',
  spread:'%',gain:'dB',voices:'n',glide:'ms',tune:'st',fine:'ct'};
  for(const q of TPGC.PAR){const lg=['cut','att','dec','rel','eatt','edec','erel','glide'].includes(q[0]);o[q[0]]=lg?[q[1],q[2],q[3],U[q[0]]||'%',1]:[q[1],q[2],q[3],U[q[0]]||'%']}return o})();
{const _f=fmt;fmt=function(v,u){return u==='tp:deg'?Math.round(v)+'°':_f(v,u)}}
const TPGL={morph:'Morph',det:'Detail',rip:'Ripple',ten:'Tension',damp:'Damping',push:'Push',press:'Press',rain:'Rain',size:'Size',cx:'Centre X',cy:'Centre Y',tilt:'Tilt',sq:'Squash',
  chaos:'Chaos',drift:'Drift',cut:'Cutoff',res:'Resonance',ktrk:'Key track',fenv:'Env amount',drive:'Drive',att:'Attack',dec:'Decay',sus:'Sustain',rel:'Release',vsens:'Velocity',
  eatt:'Attack',edec:'Decay',esus:'Sustain',erel:'Release',esize:'Env > Size',emorph:'Env > Morph',spread:'Spread',gain:'Volume',voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine'};
const TPGT={ta:'Terrain A: the landscape the orbit flies over. Hills and Waves are soft and round, Ridges and Plateaus buzz, Crater rings, Saddle is hollow, Dunes lean, Organ is a row of harmonics, Noise and Fractal are rough country.',
  tb:'Terrain B: the second landscape. Morph blends from A to B.',morph:'Morph: blends the landscape from Terrain A (left) to Terrain B (right).',
  det:'Detail: adds the smaller hills on top of the big ones: brighter, busier.',rip:'Ripple: how much the moving water surface lifts and lowers the ground under the orbit. The tone starts to live and shimmer.',
  ten:'Tension: how fast the ripples run across the surface. High is a quick, bright shimmer, low a slow swell.',damp:'Damping: how soon the ripples die away. Low keeps the water moving long after a note.',
  push:'Push: every note you press drops a stone where its orbit flies, harder with velocity.',press:'Press: a held note keeps pressing the water while you hold it (map the key pressure here to play it with your fingers).',
  rain:'Rain: drops fall at random places while notes sound: a lively, never-quite-still tone.',
  oshape:'Orbit: the path that flies over the landscape. Ellipse is the purest, Lissajous, Rose and Epicycle draw richer figures (set by Ratio), Attractor is a chaotic orbit whose Chaos goes from a tone through octaves below into noise.',
  ratio:'Ratio: the figure of Lissajous, Rose and Epicycle. Simple ratios are harmonic, odd ones bell-like.',size:'Size: how wide the orbit is. Bigger crosses more hills: brighter and louder.',
  cx:'Centre X: where the orbit flies, left to right. The main sweep: turn it and the tone travels across the hills.',cy:'Centre Y: where the orbit flies, front to back.',
  tilt:'Tilt: turns the orbit on the landscape.',sq:'Squash: flattens the Ellipse into a line, like a classic scanned string.',chaos:'Chaos: for the Attractor orbit: a clean tone at 0, then the pitch splits into octaves below (period doubling), then noise.',
  drift:'Drift: the orbit\'s centre wanders slowly on its own, so each note moves a little.',cut:'Cutoff: the filter\'s corner frequency.',res:'Resonance: a peak at the cutoff.',
  ktrk:'Key track: how much the cutoff follows the note (100 % = it moves with the keys).',fenv:'Env amount: how far the mod envelope moves the cutoff, up (right) or down (left), up to 7 octaves.',
  fmode:'Filter: Low-pass, Band-pass, High-pass, or Off.',drive:'Drive: soft saturation before the filter: thicker, warmer.',att:'Attack: how long a note takes to fade in.',
  dec:'Decay: how long it takes to fall to Sustain.',sus:'Sustain: the level while you hold the key.',rel:'Release: how long the note rings after you let go.',vsens:'Velocity: how much how hard you play changes the level.',
  eatt:'Mod envelope attack.',edec:'Mod envelope decay.',esus:'Mod envelope sustain.',erel:'Mod envelope release.',esize:'Env > Size: the mod envelope makes the orbit bigger (right) or smaller (left).',
  emorph:'Env > Morph: the mod envelope moves the landscape toward B (right) or A (left).',spread:'Spread: spreads the voices left and right.',gain:'Volume: the output level.',
  vmode:'Voice mode: Poly plays chords; Mono one note at a time; Legato glides to the next note without starting again while you hold the first.',
  voices:'Voices: how many notes can ring at once in Poly.',glide:'Glide: how long the pitch takes to slide to the next note.',tune:'Tune: transposes in semitones.',fine:'Fine: tunes in cents.',
  hifi:'Quality: Hi-Fi flies the orbit at twice the rate and filters the result down: cleaner highs on bright landscapes, about twice the CPU.'};
/* the picture: the landscape as a lifted contour map (a topographic map seen from the front), the ripples as glints on the water,
   the orbit drawn on the ground, its centre and size as handles. Landscapes and contours are cached by their settings; painted only
   when a knob or the report changed (phiTick), at most 30 times a second while a note sounds. */
const TPGV={T:new Map(),C:new Map(),A:new Map()};
function tpgTab(ty,d){const k=ty+':'+d;let T=TPGV.T.get(k);if(!T){T=new Float64Array(64*64);TPGC.terrain(ty,d,T);if(TPGV.T.size>12)TPGV.T.delete(TPGV.T.keys().next().value);TPGV.T.set(k,T)}return T}
function tpgMix(I,m){const ta=Math.max(0,TPGC.TERR.indexOf(I.ta||'Hills')),tb=Math.max(0,TPGC.TERR.indexOf(I.tb||'Crater')),d=Math.round(+(I.det??40))/100,mm=Math.round(m*20)/20,k=ta+':'+tb+':'+d+':'+mm;
  let M=TPGV.C.get(k);if(M)return M;const A=tpgTab(ta,d),B=tpgTab(tb,d);M=new Float64Array(4096);for(let i=0;i<4096;i++)M[i]=A[i]*(1-mm)+B[i]*mm;M.key=k;
  if(TPGV.C.size>8)TPGV.C.delete(TPGV.C.keys().next().value);TPGV.C.set(k,M);return M}
function tpgH(M,x,y){const u=((x+1)*32%64+64)%64,w=((y+1)*32%64+64)%64,i=Math.floor(u),j=Math.floor(w),f=u-i,g=w-j,a=M[j*64+i],b=M[j*64+((i+1)&63)],c=M[((j+1)&63)*64+i],d=M[((j+1)&63)*64+((i+1)&63)];
  return(a*(1-f)+b*f)*(1-g)+(c*(1-f)+d*f)*g}
/* the view: x left to right, y front (bottom) to back (top), the ground lifted by its height */
function tpgProj(w,h){const pad=10,sk=w*.14,W=w-2*pad-sk,H=h-40,top=22;
  const P=(x,y,z)=>[pad+(x+1)/2*W+(y+1)/2*sk,top+H*.16+(1-(y+1)/2)*H*.78-(z||0)*H*.15];
  P.inv=(X,Y)=>{const y=2*(1-(Y-top-H*.16)/(H*.78))-1,x=2*(X-pad-(y+1)/2*sk)/W-1;return[x,y]};P.W=W;P.H=H;P.sk=sk;return P}
function tpgWrap(x){return((x+1)%2+2)%2-1}
/* contour lines of the landscape at 7 heights, in screen space (cached by landscape and size) */
function tpgCont(M,w,h){const k=M.key+'|'+w+'x'+h;let o=TPGV.A.get(k);if(o)return o;const P=tpgProj(w,h),N=32,st=2,L=[-.72,-.48,-.24,0,.24,.48,.72];o=[];
  const z=(i,j)=>M[((j*st)&63)*64+((i*st)&63)],gx=i=>-1+2*i/N;
  for(const lv of L){const p=new Path2D();
   for(let j=0;j<N;j++)for(let i=0;i<N;i++){const a=z(i,j),b=z(i+1,j),c=z(i+1,j+1),d=z(i,j+1),cs=(a>lv?8:0)|(b>lv?4:0)|(c>lv?2:0)|(d>lv?1:0);if(cs===0||cs===15)continue;
    const x0=gx(i),x1=gx(i+1),y0=gx(j),y1=gx(j+1),t=(p,q)=>(lv-p)/(q-p);
    const E=[[x0+(x1-x0)*t(a,b),y0],[x1,y0+(y1-y0)*t(b,c)],[x0+(x1-x0)*t(d,c),y1],[x0,y0+(y1-y0)*t(a,d)]];
    const S={1:[[3,2]],2:[[1,2]],3:[[3,1]],4:[[0,1]],5:[[3,0],[1,2]],6:[[0,2]],7:[[3,0]],8:[[3,0]],9:[[0,2]],10:[[0,1],[3,2]],11:[[0,1]],12:[[3,1]],13:[[1,2]],14:[[3,2]]}[cs];
    for(const s of S){const A=P(E[s[0]][0],E[s[0]][1],lv),B=P(E[s[1]][0],E[s[1]][1],lv);p.moveTo(A[0],A[1]);p.lineTo(B[0],B[1])}}
   o.push([lv,p])}
  if(TPGV.A.size>6)TPGV.A.delete(TPGV.A.keys().next().value);TPGV.A.set(k,o);return o}
/* the orbit's path from the knobs (the Attractor's from a short run of the same equations) */
function tpgPath(I){const sh=Math.max(0,TPGC.SHAPES.indexOf(I.oshape||'Ellipse')),ri=Math.max(0,TPGC.RATIOS.indexOf(I.ratio||'2:3')),sq=(+(I.sq??0))/100,o=new Float64Array(2),pts=[];
  if(sh===4){const ch=Math.round(+(I.chaos??40)),c=2.3+3.9*ch/100,rs=1/(2.6+1.6*c),k='a'+ch;let A=TPGV.A.get(k);if(!A){A=[];let x=-1,y=-3,z=0;const h=.03;
    for(let n=0;n<9000;n++){const k1x=-y-z,k1y=x+.2*y,k1z=.2+z*(x-c),mx=x+.5*h*k1x,my=y+.5*h*k1y,mz=z+.5*h*k1z;x+=h*(-my-mz);y+=h*(mx+.2*my);z+=h*(.2+mz*(mx-c));if(n>=5000&&n%10===0)A.push([x*rs,y*rs])}TPGV.A.set(k,A)}return A}
  for(let n=0;n<=160;n++){TPGC.orbit(sh,TPGC.RA[ri],TPGC.RB[ri],sq,n/160,o);pts.push([o[0],o[1]])}return pts}
function tpgPlace(I,pts,S,dx,dy){const tl=(+(I.tilt??0))*Math.PI/180,ct=Math.cos(tl),st=Math.sin(tl),cx=(+(I.cx??25))/100+(dx||0),cy=(+(I.cy??-15))/100+(dy||0);
  return pts.map(q=>[cx+S*(q[0]*ct-q[1]*st),cy+S*(q[0]*st+q[1]*ct)])}
function tpgPaint(g,w,h,f,v,sc){const I=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',hi='#ffd68a',wat='#7fd4ff',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');const live=!!(v&&v[0]>=1),m=live?Math.max(0,Math.min(1,v[7])):(+(I.morph??0))/100,M=tpgMix(I,m),P=tpgProj(w,h);
  const ta=I.ta||'Hills',tb=I.tb||'Crater';txt(g,(m<.03?ta:m>.97?tb:ta+' → '+tb+' '+Math.round(m*100)+'%')+' · '+(I.oshape||'Ellipse'),10,14,ink,10);
  if(live)txt(g,(v[1]<1000?v[1].toFixed(1):Math.round(v[1]))+' Hz',w-10,14,mut,9,'right');else txt(g,(I.oshape==='Attractor'?'Chaos '+Math.round(+(I.chaos??40))+'%':['Lissajous','Rose','Epicycle'].includes(I.oshape)?'Ratio '+(I.ratio||'2:3'):'')+((I.hifi==='Hi-Fi')?'  Hi-Fi':''),w-10,14,mut,9,'right');
  g.save();
  /* the tile's edge: the landscape wraps round, so this is one tile of an endless country */
  const c0=P(-1,-1,0),c1=P(1,-1,0),c2=P(1,1,0),c3=P(-1,1,0);g.globalAlpha=.22;g.strokeStyle=mut;g.lineWidth=1;g.beginPath();g.moveTo(c0[0],c0[1]);g.lineTo(c1[0],c1[1]);g.lineTo(c2[0],c2[1]);g.lineTo(c3[0],c3[1]);g.closePath();g.stroke();
  /* contours, back to front by height: low ones cool, high ones warm */
  const C=tpgCont(M,w,h),CC=['#4d6a8a','#56789a','#6f8aa0','#9a9a92','#c19a6a','#d99c5a',un];for(let k=0;k<C.length;k++){const t=k/(C.length-1);g.globalAlpha=.32+.45*t;g.strokeStyle=CC[k];g.lineWidth=t>.8?1.3:1;g.stroke(C[k][1])}
  /* the ripples: glints on the water where the surface moves (the report), or a still sprinkle that shows how much Ripple there is */
  const rip=(+(I.rip??25))/100;if(rip>0){g.fillStyle=wat;
   for(let j=0;j<8;j++)for(let i=0;i<10;i++){const x=-1+(i+.5)/5,y=-1+(j+.5)/4;let r;
     if(live){const fx=(i+.5)/2-.5,fy=(j+.5)/2-.5,i0=Math.max(0,Math.min(3,Math.floor(fx))),j0=Math.max(0,Math.min(2,Math.floor(fy))),a=Math.max(0,Math.min(1,fx-i0)),b=Math.max(0,Math.min(1,fy-j0)),R=(ii,jj)=>v[43+jj*5+ii];
      r=(R(i0,j0)*(1-a)+R(i0+1,j0)*a)*(1-b)+(R(i0,j0+1)*(1-a)+R(i0+1,j0+1)*a)*b}else r=((i*7+j*3)%5-2)*.08;
     const al=Math.min(1,Math.abs(r)*rip*1.6);if(al<.04)continue;const q=P(x,y,tpgH(M,x,y)+r*rip*.6);g.globalAlpha=.15+.65*al;g.fillRect(q[0]-2,q[1]-.5,4,1)}}
  /* the orbit on the ground, from the knobs (while a note sounds: at its real size), and the voice flying on it as a comet */
  const S0=(+(I.size??55))/100,S1=live&&v[42]>=0?v[42]:S0,pts=tpgPlace(I,tpgPath(I),S1),line=(Q,al,lw,col)=>{g.globalAlpha=al;g.strokeStyle=col;g.lineWidth=lw;g.beginPath();let px=null,py=null;
    for(const q of Q){const x=tpgWrap(q[0]),y=tpgWrap(q[1]),s=P(x,y,tpgH(M,x,y)+.04);if(px===null||Math.abs(x-px)>1||Math.abs(y-py)>1)g.moveTo(s[0],s[1]);else g.lineTo(s[0],s[1]);px=x;py=y}g.stroke()};
  line(pts,live?.7:.85,1.5,hi);
  if(live){const e=Math.max(.25,Math.min(1,v[2]));for(let k=11;k<16;k++){const a=[v[8+2*k],v[9+2*k]],b=k<15?[v[10+2*k],v[11+2*k]]:[v[40],v[41]];if(Math.abs(a[0]-b[0])>.6||Math.abs(a[1]-b[1])>.6)continue;line([a,b],(k-10)/6*e,1+(k-10)*.4,'#fff')}
   const x=tpgWrap(v[40]),y=tpgWrap(v[41]),s=P(x,y,tpgH(M,x,y)+.04);g.globalAlpha=.25*e;g.fillStyle=hi;g.beginPath();g.arc(s[0],s[1],6,0,2*PI);g.fill();g.globalAlpha=1;g.fillStyle='#fff';g.beginPath();g.arc(s[0],s[1],2.4,0,2*PI);g.fill()}
  /* the bottom line: what the knobs say */
  g.globalAlpha=1;txt(g,'Ripple '+Math.round(rip*100)+'%'+((+(I.rain??0))>0?' · rain':'')+' · size '+Math.round(S0*100)+'%',10,h-6,mut,8);
  if(live&&v[63]>0)txt(g,'Filter '+(v[63]<1000?Math.round(v[63]):(v[63]/1000).toFixed(1)+'k')+' Hz',w-10,h-6,mut,8,'right');
  g.restore()}
const PHYTP={type:'topo',pfx:'tp',name:'Topograph',cat:'Physical',vw:620,grp:['Physical','#c9b27c'],desc:'Wave terrain and scanned synthesis: an orbit flies over a landscape that ripples like water, and the height under it is the sound. Evolving pads, glassy leads, vocal sweeps, morphing basses',
  hint:'Centre X sweeps the orbit across the hills; Ripple makes the ground move',
  logo:['#7fd4ff','#0f1d26','<path d="M4 34c6-10 10-10 14-4s8 6 12-2 8-10 14-2" stroke-width="2"/><path d="M6 24c5-7 9-7 12-3s7 4 10-1 7-7 12-1" stroke-width="1.4" opacity=".7"/><ellipse cx="25" cy="17" rx="11" ry="5" stroke-width="2"/><circle cx="35" cy="16" r="2.2" fill="#ffd68a" stroke="none"/>','TOPOGRAPH'],
  icon:'<path d="M2 18c3-5 5-5 7-2s4 3 6-1 4-5 7-1"/><path d="M3 12c3-3 5-3 7-1s4 2 6-1 3-3 6 0" opacity=".6"/><ellipse cx="12" cy="7" rx="6" ry="2.6"/>',
  p:TPGP,lab:TPGL,init:{ta:'Hills',tb:'Crater',oshape:'Ellipse',ratio:'2:3',fmode:'Low-pass',vmode:'Poly',hifi:'Standard'},
  sel:[['ta','Terrain A',TPGC.TERR],['tb','Terrain B',TPGC.TERR],['oshape','Orbit',TPGC.SHAPES],['ratio','Ratio',TPGC.RATIOS],['fmode','Filter',TPGC.FMODES],['vmode','Voice mode',TPGC.VMODES],['hifi','Quality',TPGC.QUAL]],
  gI:[['gain'],['hifi']],
  sec:[['Landscape',['morph','det'],['ta','tb']],['Water',['rip','ten','damp'],[]],['Touch',['push','press','rain'],[]],
    ['Orbit',['size','cx','cy'],['oshape','ratio']],['Shape',['tilt','sq','chaos','drift'],[]],
    ['Filter',['cut','res','ktrk','fenv','drive'],['fmode']],['Amp envelope',['att','dec','sus','rel','vsens'],[]],['Mod envelope',['eatt','edec','esus','erel','esize','emorph'],[]],
    ['Voice',['voices','glide','tune','fine','spread'],['vmode']]],
  tabs:[['Orbit',[['Orbit'],['Shape']],'Where and how the orbit flies over the landscape'],['Terrain',[['Landscape'],['Water','Touch']],'The two landscapes and the water that ripples on them'],
    ['Tone',[['Filter'],['Amp envelope']],'The filter and the loudness of each note'],['Motion',[['Mod envelope']],'An envelope that moves the cutoff, the orbit\'s size and the morph with each note'],['Voice',[['Voice'],['glob']],'Voices, tuning and the output']],
  fold0:[],tip:TPGT,short:{},pre:TPGPRESETS.map(q=>({name:q.name,note:q.note,values:q.values})),defNote:'An orbit circling over soft hills: warm and round, the ground rippling a little.',rep:64,
  key:I=>['ta','tb','morph','det','rip','rain','oshape','ratio','size','cx','cy','tilt','sq','chaos','hifi'].map(k=>I[k]).join(','),paint:tpgPaint};
try{if(typeof phiReg==='function'){PHY.reg.topo=PHYTP;phiReg(PHYTP)}}catch(e){console.warn('Fortuan Topograph',e)}
/* the worklet 'al-topo' plays notes (the pooled voice engine's messages, as al-mlth: {P,id,sw}, {n:[[when,dur,hz,vel,id,tag,pitch]]},
   {off:[tag,fast]}, {x}, {live}, {die}); it skips the maths once nothing has sounded for 0.25 s, so an idle Topograph costs nothing.
   With {live} it posts the display report (the same 64 numbers as 421Thalamus's) whenever the core makes a new one (30 a second). */
function tpgProc(){const C=tpgCore(),SR=sampleRate;
 class Topo extends AudioWorkletProcessor{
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
 registerProcessor('al-topo',Topo)}
function tpgWL(){return '\n/* ===== task TPG: Topograph in the web engine (topo.cpp line for line) ===== */\n'+tpgCore.toString()+'\n('+tpgProc.toString()+')();\n'}
{const _w=sndWL;sndWL=function(){return _w()+tpgWL()}}
/* off switch: UI.tpgOn=false makes the web engine silent for Topograph (it then plays in 421Thalamus only) */
function tpgOn(){return!(typeof UI==='object'&&UI&&UI.tpgOn===false)}
function tpgOK(I){return!!I&&I.preset==='topo'&&tpgOn()}
{const _fi=fweIs;fweIs=function(ty){return ty==='topo'?tpgOn():_fi(ty)}}
const TPGS=new WeakMap(),TPGK=Object.keys(TPGP).concat(PHYTP.sel.map(s=>s[0]));
function tpgPar(I){const o={};for(const k of TPGK){const v=I[k];if(typeof v==='number'||typeof v==='string'||typeof v==='boolean')o[k]=v}return o}
function tpgSendP(st,I,c){const P=tpgPar(I),sig=JSON.stringify(P);if(sig!==st.sig){st.sig=sig;st.pid=st.nid++;pvSend(st,{P,id:st.pid,sw:c===ctx?1:0})}return st.pid}
/* the picture: the worklet's report into the same place 421Thalamus's goes */
function tpgRep(I,a){try{const t=S.tracks.find(x=>x.inst===I);if(!t)return;const id=String(t.id);if(!a||a.length<64||!(a[0]>=1)){PHYI.st.delete(id);PHYI.last=performance.now();return}
  const s=PHYI.st.get(id)||{v:new Float32Array(64),seq:0,at:0};s.v.set(a.subarray?a.subarray(0,64):a.slice(0,64));s.seq++;s.at=PHYI.last=performance.now();PHYI.st.set(id,s)}catch(e){}}
function tpgPlay(c,I,ch,p,w,dur,v,tag){const key=ch.triv?ch.dest:ch.in,st=pvState(c,key,'al-topo',TPGS),id=tpgSendP(st,I,c);if(!id)return null;
 if(c===ctx){st.I=I;if(!st.hk){st.hk=1;pvSend(st,{live:1});const hook=n=>{if(st.node)st.node.port.onmessage=e=>{if(e.data&&e.data.fr)tpgRep(st.I,e.data.fr)};else if(n<200)setTimeout(()=>hook(n+1),50)};hook(0)}}
 if(!st.nb){st.nb=[];if(c===ctx)queueMicrotask(()=>pvFlush(st))}st.nb.push([w,Math.max(.005,dur),440*Math.pow(2,(p-69)/12),Math.max(0,Math.min(1.5,v)),id,tag||0,p]);
 if(c===ctx){reg(c,st.stub||(st.stub={stop(){st.nb=null;pvSend(st,{x:1})},onended:null}));if(!ch.triv&&!st.tmo)st.tmo=setTimeout(()=>pvDrop(c,st),Math.max(0,(ch.end-c.currentTime)*1000)+20000)}
 try{hitMark(c,I,w,p,tag?.3:dur)}catch(e){}return st}
function tpgPush(I){if(!ctx)return;const m=TPGS.get(ctx);if(!m)return;for(const st of m.values())if(st.I===I)tpgSendP(st,I,ctx)}
{const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(tpgOK(I)&&!phyNative()){if(c===ctx||c._wl){if(PVCH&&!CAPTS)tpgPlay(c,I,PVCH,p,w,dur,v);else tpgPlay(c,I,{triv:false,dest,in:dest,end:w+dur+9},p,w,dur,v,0)}return}return _s.apply(this,arguments)}}
{const _v=voiceOn;voiceOn=function(t,p,v){if(t&&tpgOK(t.inst)&&!(typeof nbLiveOk==='function'&&nbLiveOk(t))&&!phyNative()){ensureCtx();if(ctx.state!=='running')ctx.resume();let N=NODES.get(t.id);if(!N){syncGraph();N=NODES.get(t.id)}if(!N)return null;
  const tag=PVTAG++,st=tpgPlay(ctx,t.inst,{triv:true,dest:N.in,in:N.in,end:0},p,ctx.currentTime+.002,3600,v||.85,tag);if(!st)return null;pvFlush(st);return{off(fast){pvSend(st,{off:[tag,fast?1:0]})}}}return _v.apply(this,arguments)}}
if(typeof OfflineAudioContext!=='undefined'&&!OfflineAudioContext.prototype._tpg){const sr0=OfflineAudioContext.prototype.startRendering;OfflineAudioContext.prototype.startRendering=function(){const m=TPGS.get(this);if(m)for(const st of m.values())st.fin&&st.fin();return sr0.apply(this,arguments)};OfflineAudioContext.prototype._tpg=1}
try{CHSENG.push(['al-topo',()=>TPGS,I=>tpgOK(I)])}catch(e){}
/* a knob or choice that moves while a note rings reaches the web engine at once (as 421Thalamus's) */
try{const _c=changed;changed=function(){const r=_c.apply(this,arguments);try{const t=typeof curT==='function'?curT():null;if(t&&tpgOK(t.inst))tpgPush(t.inst)}catch(e){}return r}}catch(e){}
/* words: Topograph plays in the web engine and in 421Thalamus */
try{if(PRESETS.topo)PRESETS.topo.desc=PHYTP.desc+'. Plays in the web engine and in 421Thalamus.'}catch(e){}
/* the shared tables of other lanes that are defined further down the page: dial boxes (task DBX: Centre X / Y and Morph are the main
   dials, Size, Ripple and Cutoff boxed), the key-pressure default (task PRZ: pressure presses the water) and the picture's handles
   (task IVT: drag the orbit's centre, and its edge for Size) */
setTimeout(()=>{
  try{if(typeof DBX!=='undefined'&&DBX.T&&!DBX.T.topo){DBX.T.topo='cx,cy,morph|size,rip,cut,gain';DBX.M=null}}catch(e){}
  try{if(typeof PRZDEF!=='undefined'&&!PRZDEF.topo)PRZDEF.topo=[['c:','tp:press',.5]]}catch(e){}
  try{if(typeof ivtReg==='function')ivtReg('phi_topo',(I,w,h)=>{const P=tpgProj(w,h),g=(k,d)=>+(I[k]??d),cx=g('cx',25)/100,cy=g('cy',-15)/100,S=g('size',55)/100,tl=g('tilt',0)*Math.PI/180,
     M=tpgMix(I,g('morph',0)/100),c=P(tpgWrap(cx),tpgWrap(cy),tpgH(M,tpgWrap(cx),tpgWrap(cy))),ex=cx+S*Math.cos(tl),ey=cy+S*Math.sin(tl),e=P(tpgWrap(ex),tpgWrap(ey),tpgH(M,tpgWrap(ex),tpgWrap(ey))),
     x0=g('cx',25),y0=g('cy',-15),s0=g('size',55);
    return[{id:'ctr',x:c[0],y:c[1],c:'#ffd68a',tag:()=>'Centre '+Math.round(g('cx',25))+', '+Math.round(g('cy',-15)),
       set:(I,x,y,dx,dy)=>{const yy=-dy/(P.H*.78)*2,xx=(dx-yy/2*P.sk)/P.W*2;I.cx=clamp(Math.round(x0+xx*100),-100,100);I.cy=clamp(Math.round(y0+yy*100),-100,100)}},
      {id:'size',x:e[0],y:e[1],c:'#7fd4ff',tag:()=>'Size '+Math.round(g('size',55))+'%',set:(I,x,y,dx)=>{I.size=clamp(Math.round(s0+dx/P.W*200),0,100)}}]})}catch(e){}
},0);
