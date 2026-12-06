/* ===== task BH4 P1: Black Hole ('bhole'), the page side of a device that plays only in 421Thalamus (engine: task BH2,
   native/engine/core/dev_blackhole.h). The contract is docs/black-hole-device.md, section 4: every id, shown name, range and
   default below comes from it. The web engine has no version: there the sound passes through untouched and the picture says so.
   f.p goes to 421Thalamus as it is (nbFx, like Echo Tape's); State B is f.p.b (an object of any ids), Morph moves toward it.
   P1: the entry, the knobs and switches, Set B and A/B, the commands and a plain resting picture. P2 lays the panel out in
   sections, P3 draws the display from the engine's report, P4 puts in BH3's drawing, P5 presets and the sidechain picker. ===== */
const BH4={notes:['1/1','1/2','1/4','1/8','1/16','1/32','1/64'],sync:['Free','Note','Dotted','Triplet'],
  /* the contract's numeric knobs: [min, max, default, unit, log] */
  p:{mass:[0,150,60,'%'],depth:[-90,-6,-90,'dB'],sense:[1,24,6,'dB'],hold:[0,500,20,'ms'],tex:[0,100,80,'%'],
    hor:[5,4000,180,'ms',1],plunge:[0,100,70,'%'],edge:[0,100,50,'%'],
    hang:[-90,-12,-90,'bh:off'],linger:[.1,20,2,'s',1],
    shift:[0,36,12,'bh:st'],bend:[.25,4,1,'rx',1],dim:[0,100,50,'%'],dilate:[0,100,30,'%'],
    tilt:[-100,100,0,'%'],tstr:[0,4,1,'bh:oct'],smear:[0,100,20,'%'],tear:[0,100,0,'%'],
    spin:[0,100,0,'%'],srate:[.05,12,.5,'Hz',1],kepler:[0,100,50,'%'],dopp:[0,100,30,'%'],swid:[0,200,100,'%'],
    grain:[8,256,32,'bh:bands',1],heat:[0,100,0,'%'],turb:[0,100,10,'%'],
    ring:[-12,12,0,'dB'],orbits:[0,6,0,'n'],pgap:[5,250,40,'ms',1],pfade:[3,30,13.6,'dB'],glow:[0,100,0,'%'],
    hawk:[-90,0,-90,'bh:off'],htemp:[0,100,50,'%'],hdel:[0,2000,0,'ms'],
    cap:[0,100,0,'%'],oper:[20,2000,250,'ms',1],odec:[1,24,6,'bh:turn'],insp:[0,100,0,'%'],
    sp:[0,100,0,'%'],curve:[-100,100,50,'%'],exp:[0,100,60,'%'],pdel:[0,2000,0,'ms'],lo:[-18,12,0,'dB'],hi:[-18,12,0,'dB'],res:[0,100,0,'%'],
    drift:[0,100,20,'%'],drate:[.05,10,.5,'Hz',1],loop:[0,100,0,'bh:inf'],
    mix:[0,100,100,'%'],level:[-24,12,0,'dB'],morph:[0,100,0,'%']},
  lab:{mass:'Mass',depth:'Depth',sense:'Sense',hold:'Stable orbit',tex:'Texture',hor:'Horizon',plunge:'Plunge',edge:'Edge',hang:'Hang',linger:'Linger',
    shift:'Redshift',bend:'Bend',dim:'Dim',dilate:'Dilate',tilt:'Tilt',tstr:'Stretch',smear:'Smear',tear:'Tear',spin:'Spin',srate:'Rate',kepler:'Kepler',dopp:'Doppler',swid:'Width',
    grain:'Grain',heat:'Heat',turb:'Turbulence',ring:'Ring',orbits:'Orbits',pgap:'Gap',pfade:'Fade',glow:'Glow',hawk:'Radiation',htemp:'Temperature',hdel:'Delay',
    cap:'Capture',oper:'Period',odec:'Decay',insp:'Inspiral',sp:'Space',curve:'Curve',exp:'Expanse',pdel:'Light delay',lo:'Low',hi:'High',res:'Resonance',drift:'Drift',drate:'Drift rate',loop:'Loop',
    mix:'Mix',level:'Level',morph:'Morph'},
  /* the contract's switches and choices, with their defaults */
  init:{hsync:'Free',hnote:'1/8',trig:'Onsets',gnote:'1/8',gsync:'Note',pol:'Black',blue:false,ssync:'Free',snote:'1/4',sdir:'Right',q:'Live',
    hdsync:'Free',hdnote:'1/4',hout:false,osync:'Note',onote:'1/8',place:'After',pdsync:'Free',pdnote:'1/8',shold:false,smute:false,listen:'All',b:{}}};
/* the units the shared formatter does not have (a small wrap: anything not starting with 'bh:' goes on unchanged) */
function bhFmt(v,u){if(u==='bh:off')return v<=-89.95?'off':v.toFixed(1)+' dB';if(u==='bh:st')return v.toFixed(v<10?1:0)+' st';if(u==='bh:oct')return v.toFixed(2)+' oct';
  if(u==='bh:bands')return Math.round(v)+' bands';if(u==='bh:turn')return v.toFixed(1)+' dB a turn';if(u==='bh:inf')return v>=99.5?'infinite':Math.round(v)+'%';return v.toFixed(2)}
{const _f=fmt;fmt=function(v,u){return typeof u==='string'&&u.length>3&&u[0]==='b'&&u[1]==='h'&&u[2]===':'?bhFmt(v,u):_f(v,u)}}
/* State B: every knob and switch of the contract (not Morph, not B itself) */
function bhSnap(p){const o={};for(const k in BH4.p)if(k!=='morph'&&p[k]!==undefined)o[k]=p[k];for(const k in BH4.init)if(k!=='b'&&p[k]!==undefined)o[k]=p[k];return JSON.parse(JSON.stringify(o))}
function bhSetB(f){if(!f||f.type!=='bhole')return false;try{pushUndo()}catch(e){}f.p.b=bhSnap(f.p);changed(false);try{toast('Black Hole: state B stored. Morph moves toward it, A/B jumps.')}catch(e){}return true}
function bhAB(f){if(!f||f.type!=='bhole')return false;if(!f.p.b||!Object.keys(f.p.b).length){try{toast('Black Hole: press Set B first.')}catch(e){}return false}
  try{pushUndo()}catch(e){}f.p.morph=(+f.p.morph||0)>=50?0:100;changed(false);try{renderFx()}catch(e){}return true}
function bhOn(t){t=t||(typeof curT==='function'?curT():null);return t&&(t.fx||[]).find(q=>q&&q.type==='bhole')||null}
function bhAdd(){const t=typeof curT==='function'?curT():null;if(!t||!FXDEF.bhole)return null;try{pushUndo()}catch(e){}t.fx=t.fx||[];const f=mkFx('bhole');t.fx.push(f);changed(true);try{renderFx()}catch(e){}return f}
function bhNative(){return!!(typeof nbApi==='function'&&nbApi()&&typeof NBE==='object'&&NBE.on)}
/* P1's resting picture (P3 replaces it with the display from the engine's report): the shadow sized by Mass, the photon ring,
   the disk edge-on, two read-outs; drawn only when the frame draws the device (no loop of its own) */
function bhDrawP1(g,w,h,f){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',un=L.unit||'#e8a255';
  vbg(g,w,h,T.display||'#07080c');const cx=w/2,cy=h/2+4,R=Math.min(w*.18,h*.3)*(.45+.55*Math.min(1.5,(+p.mass||0)/100)/1.5);
  g.save();g.lineWidth=1;g.strokeStyle=mut;g.globalAlpha=.45;g.beginPath();g.ellipse(cx,cy,R*3.1,R*.62,0,0,Math.PI*2);g.stroke();g.globalAlpha=.25;g.beginPath();g.ellipse(cx,cy,R*2.3,R*.46,0,0,Math.PI*2);g.stroke();
  g.globalAlpha=1;g.fillStyle='#000';g.beginPath();g.arc(cx,cy,R,0,Math.PI*2);g.fill();g.strokeStyle=un;g.lineWidth=1.5;g.beginPath();g.arc(cx,cy,R*1.06,0,Math.PI*2);g.stroke();g.restore();
  const hs=String(p.hsync||'Free')==='Free'?Math.round(+p.hor||180)+' ms':(p.hnote||'1/8')+(p.hsync==='Dotted'?' dotted':p.hsync==='Triplet'?' triplet':'');
  txt(g,'Horizon '+hs,10,16,ink,10);txt(g,'Mass '+Math.round(+p.mass||0)+' %',w-10,16,ink,10,'right');
  if(+p.morph>0)txt(g,'Morph '+Math.round(+p.morph)+' % to B',10,h-8,mut,9);
  if(!bhNative()){g.fillStyle='rgba(7,8,12,.74)';g.fillRect(0,h/2-22,w,40);txt(g,'Black Hole plays in 421Thalamus only',w/2,h/2-6,'rgba(255,255,255,.88)',12,'center');
    txt(g,nbApi()?'Turn it on in View > Play Through 421Thalamus. Until then the sound passes through.':'It plays in the Fortuan 4:2:1 desktop app with 421Thalamus. Here the sound passes through.',w/2,h/2+10,'rgba(255,255,255,.6)',10,'center')}}
try{if(typeof ND==='function'&&!FXDEF.bhole){
  const S2=a=>a.map(x=>Array.isArray(x)?x:[x,x]),NT=BH4.notes,SY=BH4.sync;
  ND('bhole',{name:'Black Hole',vw:560,grp:['Delay & space','#4cc9f0'],desc:'Makes long sounds short: each band falls into the hole, redshifted, spun and swallowed',
   hint:'Black Hole plays in 421Thalamus · Mass sets the pull, Horizon how long a tail lives',
   logo:['#e8a255','#3a1d08','<ellipse cx="24" cy="24" rx="19" ry="6.5" stroke-width="2.4"/><circle cx="24" cy="24" r="9" stroke-width="2.6"/><circle cx="24" cy="24" r="5.5" fill="currentColor" stroke="none"/>','HOLE'],
   p:BH4.p,dial:Object.keys(BH4.p),lab:BH4.lab,init:BH4.init,
   sel:[['hsync','Horizon sync',S2(SY)],['hnote','Horizon note',NT],['trig','Trigger',S2(['Onsets','Grid','Sidechain',['Both','Onsets + Grid']])],['gnote','Grid',NT],['gsync','Grid sync',S2(SY)],
     ['pol','Polarity',S2([['Black','Black hole'],['White','White hole']])],['blue','Blueshift',null,'chk'],['ssync','Rate sync',S2(SY)],['snote','Rate note',NT],['sdir','Direction',['Left','Right','Both']],
     ['q','Quality',['Live','Deep']],['hdsync','Hawking delay sync',S2(SY)],['hdnote','Hawking delay note',NT],['hout','To output 2',null,'chk'],['osync','Period sync',S2(SY)],['onote','Period note',NT],
     ['place','Place',['Before','After','Hawking']],['pdsync','Light delay sync',S2(SY)],['pdnote','Light delay note',NT],['shold','Hold',null,'chk'],['smute','Mute',null,'chk'],['listen','Listen',['All','Kept','Swallowed']]],
   btn:[['setb','Set B','Store the knobs as state B; Morph moves toward it'],['ab','A/B','Jump between A and B (Morph to 0 or 100 %)']],
   act:{setb:f=>bhSetB(f),ab:f=>bhAB(f)},
   node:c=>{const g=c.createGain();return{in:g,out:g,set(){}}},
   draw:(g,w,h,f)=>{try{bhDrawP1(g,w,h,f)}catch(e){}}});
  Object.defineProperty(FXDESC,'bhole',{get:()=>'Makes long sounds short: each band falls into the hole, redshifted, spun and swallowed. '+(bhNative()?'Plays in 421Thalamus.':'Plays in 421Thalamus only (desktop app); the web engine lets the sound through.'),enumerable:true,configurable:true});
  try{const c=FXCAT.find(x=>x[0]==='Space & time');if(c&&!c[1].includes('bhole')){const i=c[1].indexOf('etape');c[1].splice(i>=0?i+1:c[1].length,0,'bhole')}}catch(e){}
  try{FXIC.bhole='<ellipse cx="12" cy="12" rx="10" ry="3.6"/><circle cx="12" cy="12" r="4.6"/><circle cx="12" cy="12" r="2.4" fill="currentColor" stroke="none"/>'}catch(e){}
  try{XT_CMD_DYN.set('fx.blackHole.add',{id:'fx.blackHole.add',g:'fx',l:'Add Black Hole to the selected track',run:()=>bhAdd()});
    XT_CMD_DYN.set('fx.blackHole.setB',{id:'fx.blackHole.setB',g:'fx',l:'Black Hole: store the knobs as state B',run:()=>bhSetB(bhOn())});
    XT_CMD_DYN.set('fx.blackHole.ab',{id:'fx.blackHole.ab',g:'fx',l:'Black Hole: jump between A and B',run:()=>bhAB(bhOn())});XT_CMD.n=-1}catch(e){}
}}catch(e){console.warn('Fortuan 4:2:1 Black Hole',e)}
/* ===== end task BH4 P1 ===== */
