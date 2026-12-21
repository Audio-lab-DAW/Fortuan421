/* ---------- Piano: the page side (the sound is 421Thalamus's: native/instruments/piano.cpp) ---------- */
/* the knobs, in piano.cpp's order and units: [key, label, min, max, default (Concert Grand), unit, tooltip] */
const PNOK=[['hard','Hardness',0,100,55,'%','Hardness: how hard the hammer felt is. Soft felt gives a round, dark tone; hard felt a bright, ringing one. Harder playing always makes it brighter too.'],
  ['dyn','Dynamics',0,100,55,'%','Dynamics: how far apart your softest and hardest notes are, from an even 18 dB to a wide 50 dB.'],
  ['strike','Strike point',6,20,12,'%','Strike point: where along the string the hammer hits, as a part of its length. Near the end (6 %) is thin and bright, further in (16 % and more) is hollow and soft.'],
  ['felt','Felt mute',0,100,0,'%','Felt mute: lowers a strip of felt between the hammers and the strings, like the moderator pedal of an upright: hushed, close, intimate.'],
  ['hnoise','Hammer noise',0,100,30,'%','Hammer noise: the knock of the hammer and the action through the frame and the soundboard. 0 is off, up to as loud as sitting at the piano with your ear at the lid.'],
  ['knoise','Key noise',0,100,22,'%','Key noise: the keys themselves, landing on the keybed felt when you press them and coming back up against the rail when you let go.'],
  ['dnoise','Damper noise',0,100,22,'%','Damper noise: the soft thud of the damper felts landing on the strings when you let a key go.'],
  ['pnoise','Pedal noise',0,100,25,'%','Pedal noise: the sustain pedal\'s thump in the case and the swish of all the dampers lifting off or landing.'],
  ['unison','Unison',0,12,1,'ct','Unison: how far apart the two or three strings of one key are tuned, in cents. A little (about 1) is a fresh, living tone; a lot is a honky-tonk chorus.'],
  ['sus','Sustain',10,300,115,'%','Sustain: how long the strings ring, against a real concert grand (100 %).'],
  ['prompt','Prompt decay',0,100,50,'%','Prompt decay: a piano note falls fast at first while its strings swing together, then rings on softly (the aftersound). More makes the first fall bigger and faster; 0 makes one even decay.'],
  ['hidec','Tone decay',0,100,65,'%','Tone decay: how long the high overtones last. Low makes notes go dark soon after the strike (worn felt, an old piano); high keeps them bright and shimmering.'],
  ['inharm','Stiffness',0,300,90,'%','Stiffness: how stiff the strings are, against a grand (100 %). Short upright strings are stiffer: the overtones climb sharp and the bass turns more metallic.'],
  ['stretch','Stretch',0,200,100,'%','Stretch: how much the tuning is stretched, as a piano tuner does: the bass a little flat, the treble a little sharp, so the octaves sound pure on stiff strings.'],
  ['damper','Damper time',10,400,100,'%','Damper time: how fast the dampers stop the strings when you let a key go. The top keys have no dampers and always ring out.'],
  ['age','Condition',0,100,0,'%','Condition: from a freshly serviced piano (0) to an old one: each key a little out of tune, the unisons uneven, the felt worn, the notes shorter.'],
  ['size','Body',0,100,100,'%','Body: the size of the instrument, from a small upright (0) to a nine-foot concert grand (100). A bigger soundboard rings fuller and lower.'],
  ['board','Soundboard',0,100,55,'%','Soundboard: how much of the wooden soundboard\'s own ringing you hear: woody, warm body.'],
  ['reso','Resonance',0,100,45,'%','Resonance: with the sustain pedal down every string is free and rings along with what you play (sympathetic resonance).'],
  ['room','Room',0,100,25,'%','Room: the room around the piano, from a dry close sound to a small hall.'],
  ['bright','Lid',0,100,65,'%','Lid: closed (dark, soft) to fully open (bright, open treble).'],
  ['width','Width',0,100,75,'%','Width: how wide the keyboard is spread across left and right.'],
  ['voices','Voices',8,64,48,'n','Voices: how many keys can ring at once. With the pedal down a piano needs many; the quietest key gives way first.'],
  ['gain','Volume',-24,12,0,'dB','Volume: the output level.'],
  ['tune','Tune',-12,12,0,'st','Tune: transposes the whole keyboard in semitones.'],
  ['fine','Fine',-50,50,0,'ct','Fine: tunes in cents (A = 440 Hz at 0).']];
const PNOP={},PNOL={},PNOT={view:'Listen from: Player hears the bass on the left as at the keyboard; Audience the other way round, as from the hall; Mono puts the whole piano in the middle.'};
for(const q of PNOK){PNOP[q[0]]=[q[2],q[3],q[4],q[5]];PNOL[q[0]]=q[1];PNOT[q[0]]=q[6]}
/* the picture: the piano seen from above. The strings fan out from the tuning pins (long in the bass, copper wound strings; short steel
   ones in the treble) to the hammers; the dampers sit on them and lift when a key or the pedal holds them; the keyboard below. Each
   key's strings and key light up with how loud it rings, held keys stay bright; the hammer of the newest note flashes. Painted only
   when a knob or the report changed (phiTick), at most 30 times a second while notes ring. */
function pnoKeys(v){const L=new Int16Array(88);if(!v)return L;for(let i=0;i<44;i++){const x=Math.max(0,Math.round(+v[8+i]||0));L[2*i]=Math.floor(x/256);L[2*i+1]=x%256}return L}
function pnoPaint(g,w,h,f,v,sc){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255',hi='#ffd68a',cu='#c98d52';
  vbg(g,w,h,T.display||'#07080c');const live=!!(v&&v[0]>=1),K=pnoKeys(live?v:null),size=(+p.size||0)/100,grand=size>=.45,ped=live&&v[1]>.5,soft=live&&v[2]>.5;
  txt(g,(grand?(size>.85?'Concert grand':'Grand'):'Upright')+((+p.felt||0)>0?' · felt':'')+((+p.age||0)>30?' · old':''),10,14,ink,10);
  txt(g,ped?'Pedal down':soft?'Soft pedal':live?Math.round(v[0])+' keys ringing':'',w-10,14,ped?hi:mut,9,'right');
  const x0=10,x1=w-10,W=x1-x0,kx=k=>x0+W*(k+.5)/88,hy=112,ky0=124,ky1=h-8;g.save();
  /* the frame: a grand's curved case or an upright's straight one */
  g.globalAlpha=.28;g.strokeStyle=mut;g.lineWidth=1;g.beginPath();
  if(grand){g.moveTo(x0-2,hy+4);g.lineTo(x0-2,24);g.bezierCurveTo(x0+W*.5,24,x1-W*.12,hy-60,x1+2,hy-12);g.lineTo(x1+2,hy+4)}else{g.rect(x0-2,30,W+4,hy-26)}g.stroke();
  /* strings: wound copper in the bass (keys below 28), steel above; brighter while they ring */
  const top=k=>grand?28+(hy-44)*Math.pow(k/87,.85):36+(hy-60)*(k/87)*.35;
  for(let k=0;k<88;k++){const q=K[k],lv=(q%100)/99,held=q>=100,x=kx(k),y=top(k),xs=grand?x:x-6+12*(k/87);
    g.globalAlpha=.16+(live?.8*lv:0)+(held?.1:0);g.strokeStyle=lv>.75?hi:k<28?cu:ink;g.lineWidth=k<28?1.1:.6;g.beginPath();g.moveTo(xs,y);g.lineTo(x,hy-2);g.stroke()}
  /* the strike point: a line across the strings where the hammers hit */
  const st=(+p.strike||12)/100;g.globalAlpha=.5;g.strokeStyle=un;g.setLineDash([2,3]);g.beginPath();for(let k=0;k<88;k+=3){const x=kx(k),y=hy-2-(hy-2-top(k))*st*1.6;k?g.lineTo(x,y):g.moveTo(x,y)}g.stroke();g.setLineDash([]);
  /* the felt mute: a strip of felt across the strings */
  if((+p.felt||0)>0){g.globalAlpha=.15+.45*(+p.felt/100);g.fillStyle='#8f7b63';g.fillRect(x0,hy-12,W,5)}
  /* dampers (none on the top 20 keys): lifted while the key or the pedal holds them */
  for(let k=0;k<68;k+=2){const up=ped||K[k]>=100||K[k+1]>=100,x=kx(k);g.globalAlpha=up?.35:.6;g.fillStyle=up?mut:'#5d5a55';g.fillRect(x-1.5,hy-22-(up?5:0),W/44-1,4)}
  /* the hammers: raised and lit when struck; the newest flashes */
  const nk=live?Math.round(v[5])-21:-1,fl=live?Math.max(0,Math.min(1,v[3])):0;
  for(let k=0;k<88;k++){const q=K[k],lv=(q%100)/99,x=kx(k),lift=live?lv*3:0;g.globalAlpha=.35+(live?.6*lv:0);g.fillStyle=k===nk&&fl>.2?hi:'#b9b2a6';g.fillRect(x-1,hy-lift,Math.max(1.2,W/88-.6),5)}
  if(nk>=0&&fl>.05){g.globalAlpha=fl*.8;g.fillStyle=hi;g.beginPath();g.arc(kx(nk),hy+2,3+5*fl,0,2*Math.PI);g.fill()}
  /* the keyboard: 52 white keys, 36 black; held keys lit, the rest glow with their level */
  const isB=k=>[1,4,6,9,11].includes(k%12),wk=[];for(let k=0;k<88;k++)if(!isB(k))wk.push(k);const ww=W/wk.length,wx=k=>x0+wk.indexOf(k)*ww;
  for(const k of wk){const q=K[k],lv=(q%100)/99,held=q>=100;g.globalAlpha=1;g.fillStyle=held?hi:'#e9e4da';g.fillRect(wx(k)+.3,ky0,ww-.6,ky1-ky0);if(!held&&live&&lv>0){g.globalAlpha=.55*lv;g.fillStyle=un;g.fillRect(wx(k)+.3,ky0,ww-.6,ky1-ky0)}}
  for(let k=0;k<88;k++){if(!isB(k))continue;const q=K[k],lv=(q%100)/99,held=q>=100,x=wx(k-1)+ww*.68;g.globalAlpha=1;g.fillStyle=held?un:'#16161a';g.fillRect(x,ky0,ww*.64,(ky1-ky0)*.62);if(!held&&live&&lv>0){g.globalAlpha=.6*lv;g.fillStyle=un;g.fillRect(x,ky0,ww*.64,(ky1-ky0)*.62)}}
  /* the noise sliders as three small lamps above the keys: hammer, keys, dampers (flash when they sound) */
  const lamp=(x,lab,val,f2)=>{g.globalAlpha=.3+.7*Math.max(val,f2);g.fillStyle=f2>.2?hi:un;g.beginPath();g.arc(x,ky0-5,2.2,0,2*Math.PI);g.fill();g.globalAlpha=.75;txt(g,lab,x+5,ky0-2,mut,7)};
  lamp(x0+2,'hammer',(+p.hnoise||0)/100,fl);lamp(x0+50,'keys',(+p.knoise||0)/100,live?Math.max(0,Math.min(1,v[4])):0);lamp(x0+86,'dampers',(+p.dnoise||0)/100,live?Math.max(0,Math.min(1,v[54])):0);
  g.restore()}
const PHYPN={type:'pno',pfx:'pn',name:'Piano',cat:'Physical',vw:620,grp:['Physical','#c9b27c'],desc:'A modelled acoustic piano: grands and uprights, felt hammers, real string stiffness and two-stage decay, sustain pedal resonance, and the hammers, keys, dampers and pedal each with their own noise level',
  hint:'Hammer noise and Key noise are on the first tab',
  logo:['#e9e4da','#1d1b18','<path d="M7 12h34v24H7z" stroke-width="1.8"/><path d="M7 28h34" stroke-width="1.4"/><path d="M12 12v10M17 12v10M27 12v10M32 12v10M37 12v10" stroke-width="3"/>','PIANO'],
  icon:'<path d="M3 5h18v14H3z"/><path d="M3 14h18"/><path d="M7 5v6M11 5v6M15 5v6M19 5v6"/>',
  p:PNOP,lab:PNOL,init:{view:'Player'},
  sel:[['view','Listen from',['Player','Audience','Mono']]],
  gI:[['gain'],[]],
  sec:[['Hammers',['hard','dyn','strike','felt'],[]],['Noises',['hnoise','knoise','dnoise','pnoise'],[]],
    ['Strings',['unison','inharm','stretch','age'],[]],['Decay',['sus','prompt','hidec','damper'],[]],
    ['Body',['size','board','reso','bright'],[]],['Space',['room','width'],['view']],['Keys',['voices','tune','fine'],[]]],
  tabs:[['Piano',[['Hammers'],['Noises']],'The hammers and the sounds of the mechanism: hammer, keys, dampers, pedal'],['Strings',[['Strings'],['Decay']],'Tuning, stiffness and how the strings ring and stop'],
    ['Body',[['Body'],['Space']],'The case, the soundboard, the lid and the room'],['Output',[['Keys'],['glob']],'Voices, tuning and level']],
  fold0:[],tip:PNOT,short:{},pre:PNOPRESETS,defNote:'A nine-foot concert grand in a hall: full bass, long singing sustain, even hammers.',rep:64,
  key:I=>PNOK.map(q=>I[q[0]]).concat([I.view]).join(','),paint:pnoPaint};
try{if(typeof phiReg==='function'){PHY.reg.pno=PHYPN;phiReg(PHYPN)}}catch(e){console.warn('Fortuan Piano',e)}
/* words: the Piano plays in 421Thalamus; the main and boxed dials (task DBX's table) */
try{if(PRESETS.pno)PRESETS.pno.desc=PHYPN.desc+'. Plays in 421Thalamus.'}catch(e){}
try{if(typeof DBX==='object'&&DBX&&DBX.T&&!DBX.T.pno)DBX.T.pno='hnoise,knoise|hard,gain'}catch(e){}
