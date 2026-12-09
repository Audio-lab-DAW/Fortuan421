/* ===== task PHY3 P3: Filament ('fila'), waveguide strings and tubes, instrument and effect, the page side (engine: task PHY2). Contract
   docs/physical-devices.md section 3 (and the kit, section 0); exact DSP docs/physical-dsp.md section 3. Same path as Resonant Matter
   (phiReg for the instrument, phyReg for the effect). Report from the engine, 38 floats under di[<track id>] / dr[<fx id>]: 32 points of the
   string's displacement (-1..1, neck to bridge) and 6 sympathetic string levels (0..1). Without a report the page draws the string at rest
   from the knobs (strike and pick-up markers, sympathetic strings). ===== */
const PHYF={lens:['Real','0.25','0.5','0.75','1.5','2','3','4']};
const PHYFT={body:'Model: a plucked string, a stiff string (piano-like), a tube with a reed (clarinet-like), or a tube with a jet (flute-like).',
  loss:'Sustain: how long the string rings, from a few milliseconds to a minute.',bright:'Brightness: how bright the tone stays as it rings. Low is soft and muted, high is bright and metallic.',
  stiff:'Stiffness: makes the string stiff like a piano string, so its tones drift sharp and the sound gets bell-like.',
  len:'Length: Real plays the note on a normal string. A larger number is an impossible, very long string folded back on itself: colder, with a comb in the tone. It does not change the pitch.',
  nonlin:'Tension mod: the pitch rises a little when the string is loud, the twang of a hard pluck.',symp:'Sympathetic: extra strings that ring along with the main one, like a sitar or a harp. -90 dB is off.',
  syset:'Sympathetic tuning: what the extra strings are tuned to: octaves, fifths, a chord, or the song key.',bodyr:'Resonator body: the wooden box around the string: guitar, violin, sitar bridge or a plain box.',
  strike:'Strike: where along the string it is plucked, hit or bowed. Near the end is bright and thin, in the middle is round.',pick:'Pick-up: where along the string you listen. It changes which tones you hear.'};
const PHYFP={loss:[.05,60,4,'ph:s',1],bright:[0,100,60,'%'],stiff:[0,100,0,'%'],nonlin:[0,100,0,'%'],symp:[-90,0,-90,'ph:off'],strike:[0,100,23,'%'],pick:[0,100,20,'%']};
function phyFold(x){x=((x%2)+2)%2;return x>1?2-x:x}
function phyFilaPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');const tube=String(p.body||'').startsWith('Tube'),x0=18,x1=w-18,W=x1-x0,cy=h/2-6,Lf=p.len==='Real'||p.len==null?1:(+p.len||1);
  const sy=(+p.symp||-90)>-89.95,ns=sy?(p.syset==='Octaves'?6:p.syset==='Chord'?6:6):0;
  g.save();
  if(tube){g.strokeStyle=ink;g.lineWidth=1.4;g.globalAlpha=.8;const r=h*.16;g.beginPath();g.moveTo(x0,cy-r);g.lineTo(x1,cy-r);g.moveTo(x0,cy+r);g.lineTo(x1,cy+r);if(p.body==='Tube (reed)'){g.moveTo(x0,cy-r);g.lineTo(x0,cy+r)}g.stroke();
    g.globalAlpha=1;g.strokeStyle=un;g.lineWidth=1.5;g.beginPath();for(let i=0;i<=64;i++){const u=i/64,a=v?(v[Math.min(31,Math.round(u*31))]||0):.6,yy=cy+Math.sin(u*PI*(p.body==='Tube (jet)'?2:1.5)+.0)*r*.8*(v?a:.6);i?g.lineTo(x0+u*W,yy):g.moveTo(x0+u*W,yy)}g.stroke()}
  else{for(let k=0;k<ns;k++){const y=cy+(k+1)*(h*.07)*(k%2?1:-1);const a=v?Math.max(0,Math.min(1,v[32+k])):.25;g.globalAlpha=.15+.6*a;g.strokeStyle=mut;g.lineWidth=.8;g.beginPath();
      for(let i=0;i<=40;i++){const u=i/40,yy=y+(v?Math.sin(u*PI*(k+2)+k)*a*4:0);i?g.lineTo(x0+u*W,yy):g.moveTo(x0+u*W,yy)}g.stroke()}
    g.globalAlpha=1;g.strokeStyle=ink;g.lineWidth=1.8;g.beginPath();
    if(v){for(let i=0;i<32;i++){const x=x0+W*i/31,yy=cy-v[i]*h*.28;i?g.lineTo(x,yy):g.moveTo(x,yy)}}else{const s=Math.min(.98,Math.max(.02,phyFold((+p.strike||23)/100*Lf))),pk=h*.1*(1-.3*(+p.stiff||0)/100);g.moveTo(x0,cy);g.lineTo(x0+W*s,cy-pk);g.lineTo(x1,cy)}g.stroke();
    g.fillStyle=ink;g.fillRect(x0-2,cy-9,3,18);g.fillRect(x1-1,cy-9,3,18)}
  /* the strike marker (a small filled dot) and the two pick-ups (open rings) */
  const sx=Math.min(.98,Math.max(.02,phyFold((+p.strike||0)/100*Lf))),pw=(+p.pwid||0)/100*.4,pl=Math.min(.98,Math.max(.02,phyFold(((+p.pick||0)/100-pw*.5)*Lf))),pr=Math.min(.98,Math.max(.02,phyFold(((+p.pick||0)/100+pw*.5)*Lf)));
  g.globalAlpha=1;g.fillStyle=un;g.beginPath();g.arc(x0+W*sx,cy+h*.22,3.2,0,2*PI);g.fill();g.strokeStyle=ink;g.lineWidth=1;for(const q of[pl,pr]){g.beginPath();g.arc(x0+W*q,cy+h*.22+10,3,0,2*PI);g.stroke()}
  g.restore();
  txt(g,String(p.body||'String'),10,14,ink,10);txt(g,'Sustain '+((+p.loss||0)<1?Math.round((+p.loss||0)*1000)+' ms':(+p.loss).toFixed(1)+' s'),w-10,14,mut,9,'right');
  txt(g,'strike',x0+W*sx,cy+h*.22+22,un,8,'center');if(Lf!==1)txt(g,'Length '+Lf+' x',10,h-8,mut,9)}
const PHYFR={type:'fila',pfx:'fl',name:'Filament',cat:'Physical',vw:560,grp:['Physical','#c9b27c'],desc:'Plucked, bowed and blown strings and tubes: a loop of delay that rings at the note, with a body, sympathetic strings and impossible lengths',
  hint:'Filament plays in 421Thalamus · Model sets the string or tube, Sustain how long it rings',
  logo:['#c9b27c','#2a2113','<path d="M6 24h36" stroke-width="1.6"/><path d="M6 24c6-12 10-12 18 0s12 12 18 0" stroke-width="2.4"/><circle cx="14" cy="14" r="2.4" fill="currentColor" stroke="none"/>','FILAMENT'],
  icon:'<path d="M2 12h20"/><path d="M2 12c3-8 6-8 10 0s7 8 10 0"/>',
  p:Object.assign({},PHYK.p,PHYFP),
  lab:{loss:'Sustain',bright:'Brightness',stiff:'Stiffness',nonlin:'Tension mod',symp:'Sympathetic',strike:'Strike',pick:'Pick-up',hard:'Hardness',bpres:'Pressure',bspd:'Bow speed',noise:'Noise',pwid:'Width',voices:'Voices',glide:'Glide',tune:'Tune',fine:'Fine',mix:'Mix'},
  init:{body:'String',len:'Real',syset:'Fifths',bodyr:'None',exc:'Pluck',mode:'Instrument',ksrc:'Fixed',knote:'C3'},
  sel:[['body','Model',['String','Stiff string','Tube (reed)','Tube (jet)']],['len','Length',PHYF.lens.map(x=>x==='Real'?['Real','Real']:[x,x+' x'])],['syset','Sympathetic tuning',['Octaves','Fifths','Chord','Song key']],
    ['bodyr','Resonator body',['None','Guitar','Violin','Sitar bridge','Box']],['exc','Exciter',['Mallet','Pluck','Bow','Breath','Audio']],['mode','Mode',['Instrument','Effect']],['ksrc','Pitch from',['Fixed','Song key']],['knote','Note',PHYK.notes]],
  glob:[['mix'],['mode']],sec:[['String',['loss','bright','stiff'],['body','len']],['Twang',['nonlin'],[]],['Sympathetic',['symp'],['syset']],['Body',[],['bodyr']],
    ['Exciter',['hard','bpres','bspd','noise'],['exc']],['Where',['strike','pick','pwid'],[]],['Voice',['voices','glide','tune','fine'],[]],['Effect pitch',[],['ksrc','knote']]],
  fold0:['Twang','Voice','Effect pitch'],tip:Object.assign({},PHYK.tip,PHYFT,{bpres:'Pressure: how hard the bow presses, or how hard the breath blows (Breath exciter).'}),short:{},
  pre:PHYPRESETS.fila,defNote:'A plain plucked string: a quiet, warm note.',rep:38,
  visI:I=>({'Effect pitch':I.mode!=='Effect'}),
  key:I=>[I.body,I.len,I.symp,I.syset,I.strike,I.pick,I.pwid,I.loss,I.stiff].join(','),paint:phyFilaPaint};
try{if(typeof ND==='function'&&!FXDEF.fila){
  const R=PHYFR,eff=R.pre.filter(q=>q.values.mode==='Effect').map(q=>Object.assign({},q,{values:phiFlat(q.values)}));
  phyReg(Object.assign({},R,{init:Object.assign({},R.init,{mode:'Effect',exc:'Audio'}),pre:eff,defNote:'Rings the sound on this track like a string: a plain starting point.',
    vis:(p,q)=>{for(const k of['bpres','bspd']){const e=q(k);if(e)e.classList.toggle('phoff',p.exc!=='Bow'&&p.exc!=='Breath')}const e=q('knote');if(e)e.classList.toggle('phoff',p.ksrc==='Song key')},
    key:f=>R.key(f.p||{})+'|'+((f.p||{}).mix),paint:R.paint}));
  phiReg(R)}}catch(e){console.warn('Fortuan 4:2:1 Filament',e)}
/* ===== end task PHY3 P3 ===== */
