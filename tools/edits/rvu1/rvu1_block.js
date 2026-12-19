/* ===== task RV-U1 (Ilja, 19 Dec 2026: "Start building Synapse"): the page side of Synapse ('snps'), the RAVE-style neural effect.
   Plan docs/cortex-plan.md sections 5 and 7; engine notes docs/synapse-engine.md; panel notes docs/synapse-panel.md. Sound in, a small trained
   network squeezes it into eight numbers per 256 samples and rebuilds it as the sound it learned (drums, Proxima Centauri, Quasar). It
   lives in an audio track's chain like any effect and plays only in 421Thalamus (alengine 1.60, 'caps' says synapse); in the web build the
   sound passes through and the picture says so. Built on the physical panel kit (phyReg, phyDraw): no loop, timer, canvas or light of its own;
   the picture is repainted only when a shown value or the engine's report (at most 30 a second, nothing while idle) changed. Off switch:
   UI.snpOn=false (plain picture). ===== */
const SNP={caps:null,busy:false,trail:new Map()};
const SNPLIST=[['proxima','Proxima Centauri'],['quasar','Quasar'],['drums','Drums'],['base','All three (base)']];
function snpName(id){const m=SNPLIST.find(x=>x[0]===id);return m?m[1]:String(id||'none')}
/* the engine has the device when it says so; one 'caps' question per time the engine comes on */
function snpReady(){try{if(UI.snpEng===true)return true;if(!(typeof NBE==='object'&&NBE.on)){SNP.caps=null;return false}if(SNP.caps!==null||SNP.busy)return SNP.caps===true;
  const A=nbApi();if(!A||!A.cmd)return false;SNP.busy=true;Promise.resolve().then(()=>A.cmd('caps')).then(r=>{SNP.caps=!!(r&&r.ok&&r.synapse)}).catch(()=>{SNP.caps=false}).finally(()=>{SNP.busy=false;try{renderFx()}catch(e){}})}catch(e){}
  return false}
/* the delay the engine adds (dry and wet alike), for delay compensation: docs/synapse-engine.md (367 frames at 48 kHz) */
function snpLat(sr){const st=48000/(sr||48000);return Math.ceil(367/st)+(st===1?0:2)}
{const _fl=fxLat;fxLat=function(f,sr){if(f&&f.on&&f.type==='snps')return snpLat(sr);return _fl.apply(this,arguments)}}
{const _f=fmt;fmt=function(v,u){return u==='sn:sd'?(v>0?'+':'')+v.toFixed(2):_f(v,u)}}
const SNPS={p:{in:[-24,24,0,'dB'],s1:[-3,3,0,'sn:sd'],s2:[-3,3,0,'sn:sd'],s3:[-3,3,0,'sn:sd'],s4:[-3,3,0,'sn:sd'],width:[0,200,100,'%'],noise:[-60,12,0,'dB'],
  gate:[-100,-20,-100,'ph:off'],mix:[0,100,100,'%'],level:[-60,12,0,'dB']},
  lab:{in:'Input',s1:'Shape 1',s2:'Shape 2',s3:'Shape 3',s4:'Shape 4',width:'Width',noise:'Noise',gate:'Gate',mix:'Mix',level:'Level'},
  tip:{m:'Model: the sound Synapse rebuilds everything as. Each one learned from Fortuan\'s own devices, so there is no licence question.',
    in:'Input: how loud the sound goes into the network. Louder often means a busier, brighter answer.',
    s1:'Shape 1: moves the strongest of the eight numbers the network hears. Try it while playing: it changes the character most.',
    s2:'Shape 2: moves the second strongest number.',s3:'Shape 3: moves the third number.',s4:'Shape 4: moves the fourth number.',
    width:'Width: how far the sound may stray from the model\'s average. 0 % always plays the average, 200 % exaggerates every move.',
    noise:'Noise: the level of the noise layer (air, hats, breath) against the tone.',gate:'Gate: below this level the input counts as silence (off: everything goes in).',
    mix:'Mix: the dry sound against Synapse. Both are delayed the same, so they stay in time.',level:'Level: the output level.'}};
/* the picture: eight neurons on a ring (the eight numbers, the four Shapes first), the synapses between them, the moving dot of
   numbers 1 and 2 in the middle with a short trail, and the rebuilt spectrum (16 bands) along the bottom */
function snpPaint(g,w,h,f,v){const p=f.p||{},L=window.LOOK||{},T=L.tm||{},ink=T.inkD||L.ink||'#ececf1',mut=L.mut||'#9f9fab',ac='#7ad7ff',ac2='#c49bff',PI=Math.PI;
  vbg(g,w,h,T.display||'#07080c');if(UI.snpOn===false)return;
  const ready=snpReady(),live=!!(v&&v[7]>0),z=[];for(let j=0;j<8;j++)z.push(live?+v[8+j]||0:0);
  const id=String(f.id),tr=SNP.trail.get(id)||[];if(live){tr.push([z[0],z[1]]);if(tr.length>18)tr.shift();SNP.trail.set(id,tr)}else if(tr.length)SNP.trail.set(id,[]);
  const top=22,bh=Math.max(26,Math.round(h*.2)),cy=top+(h-top-bh-8)/2,cx=w*.5,R=Math.min(w*.36,(h-top-bh-8)/2-6);
  txt(g,'Synapse · '+snpName(p.m),10,14,ink,10);txt(g,live?'delay '+(+v[4]||0).toFixed(1)+' ms':ready?'listening':'',w-10,14,mut,9,'right');
  /* the latent plane: two faint rings (1 and 2 standard deviations) and the cross */
  g.save();g.strokeStyle=ink;g.lineWidth=1;g.globalAlpha=.12;for(const k of[.5,1]){g.beginPath();g.arc(cx,cy,R*.62*k,0,2*PI);g.stroke()}
  g.beginPath();g.moveTo(cx-R*.62,cy);g.lineTo(cx+R*.62,cy);g.moveTo(cx,cy-R*.62);g.lineTo(cx,cy+R*.62);g.stroke();g.restore();
  /* the eight neurons and their synapses: brightness follows how far each number is from the model's average */
  const N=[];for(let j=0;j<8;j++){const a=-PI/2+j*2*PI/8;N.push([cx+R*Math.cos(a),cy+R*Math.sin(a)])}
  g.save();g.lineWidth=1;for(let j=0;j<8;j++)for(let k=j+1;k<8;k++){const s=Math.min(1,Math.abs(z[j]*z[k])/3);g.globalAlpha=.06+(ready?.34*s:0);g.strokeStyle=j<4&&k<4?ac:ac2;g.beginPath();g.moveTo(N[j][0],N[j][1]);g.lineTo(N[k][0],N[k][1]);g.stroke()}g.restore();
  g.save();for(let j=0;j<8;j++){const s=Math.min(1,Math.abs(z[j])/2.5),r=3.2+3.8*s;g.globalAlpha=ready?.45+.55*s:.3;g.fillStyle=j<4?ac:ac2;g.beginPath();g.arc(N[j][0],N[j][1],r,0,2*PI);g.fill();
    const lx=N[j][0]+(N[j][0]-cx)*.16,ly=N[j][1]+(N[j][1]-cy)*.16+3;g.globalAlpha=.75;txt(g,j<4?'S'+(j+1):String(j+1),lx,ly,j<4?ink:mut,8.5,'center')}g.restore();
  /* the dot: numbers 1 and 2 (Shape 1 across, Shape 2 down), clamped to the plane, with its trail */
  const P=q=>[cx+Math.max(-1,Math.min(1,q[0]/2))*R*.62,cy+Math.max(-1,Math.min(1,q[1]/2))*R*.62];
  if(tr.length>1){g.save();g.lineWidth=1.4;for(let i=1;i<tr.length;i++){const a=P(tr[i-1]),b=P(tr[i]);g.globalAlpha=.08+.5*i/tr.length;g.strokeStyle=ac;g.beginPath();g.moveTo(a[0],a[1]);g.lineTo(b[0],b[1]);g.stroke()}g.restore()}
  {const d=P([z[0]+(+p.s1||0)*0,z[1]]);g.save();g.globalAlpha=live?.95:.35;g.strokeStyle=L.unit||'#e8a255';g.lineWidth=1.5;g.beginPath();g.arc(d[0],d[1],6,0,2*PI);g.stroke();g.fillStyle=L.unit||'#e8a255';g.beginPath();g.arc(d[0],d[1],2.2,0,2*PI);g.fill();g.restore()}
  /* the rebuilt spectrum: 16 bands of 1.5 kHz, -80 to 0 dB */
  const by=h-bh-6,bw=(w-20)/16;g.save();g.globalAlpha=.1;g.fillStyle=ink;g.fillRect(10,by,w-20,bh);g.restore();
  g.save();for(let b=0;b<16;b++){const d=live?+v[16+b]:-100,a=Math.max(0,Math.min(1,(d+80)/80));if(a<=0)continue;g.globalAlpha=.85;g.fillStyle=b<4?ac:b<10?'#9fb6ff':ac2;g.fillRect(10+b*bw+1,by+bh*(1-a),Math.max(1,bw-2),bh*a)}g.restore();
  txt(g,live?'in '+Math.round(+v[2]||-100)+' dB · out '+Math.round(+v[3]||-100)+' dB':'',10,by-4,mut,8.5);txt(g,'0 to 24 kHz',w-10,by-4,mut,8.5,'right');
  if(phyNative()&&SNP.caps===false){g.fillStyle='rgba(7,8,12,.78)';g.fillRect(0,h-26,w,26);txt(g,'This 421Thalamus has no Synapse yet: the sound passes through',w/2,h-14,'rgba(255,255,255,.9)',10.5,'center');txt(g,'It arrives with the next app update.',w/2,h-4,'rgba(255,255,255,.6)',8.5,'center')}}
try{if(typeof phyReg==='function'&&!FXDEF.snps){
  if(typeof DBX!=='undefined'&&DBX.T&&!DBX.T.snps){DBX.T.snps='mix|s1';DBX.M=null}   // task DBX table: Mix is the main dial, Shape 1 boxed, the rest plain
  phyReg({type:'snps',name:'Synapse',cat:'Pitch & voice',vw:600,grp:['Pitch & voice','#7ad7ff'],
    desc:'A small trained network that hears any sound and plays it back as drums, Proxima Centauri or Quasar. Works on beats, noise, chords and voices',
    hint:'Synapse plays in 421Thalamus · Model picks the sound it rebuilds, Shape 1 to 4 move its character',
    logo:['#7ad7ff','#0c2433','<circle cx="10" cy="24" r="3.4" stroke-width="2"/><circle cx="38" cy="24" r="3.4" stroke-width="2"/><path d="M13.5 24 C19 14 29 34 34.5 24" stroke-width="2"/><path d="M6 17 L10 20.6 M6 31 L10 27.4 M42 17 L38 20.6 M42 31 L38 27.4" stroke-width="1.8"/><circle cx="24" cy="24" r="1.6" stroke-width="1.6"/>','SYNAPSE'],
    icon:'<circle cx="5" cy="12" r="2"/><circle cx="19" cy="12" r="2"/><path d="M7 12c3-5 7 5 10 0"/><path d="M2 8l2 2.5M2 16l2-2.5M22 8l-2 2.5M22 16l-2-2.5"/>',
    p:SNPS.p,lab:SNPS.lab,init:{m:'proxima'},
    sel:[['m','Model',SNPLIST]],
    glob:[['mix','level'],['m']],
    sec:[['Input',['in','gate'],[]],['Main shape',['s1','s2'],[]],['Fine shape',['s3','s4'],[]],['Character',['width','noise'],[]]],fold0:[],
    tip:SNPS.tip,short:{},rep:64,
    pre:[{name:'Anything to drums',note:'Whatever comes in, drums come out: hums become kicks, clicks become hats.',values:{m:'drums'}},
      {name:'Proxima voice',note:'The sound rebuilt as Proxima Centauri: zaps and talking leads.',values:{m:'proxima'}},
      {name:'Quasar haze',note:'The sound rebuilt as Quasar\'s pads and bells.',values:{m:'quasar',width:120}},
      {name:'All three',note:'The base model that knows all three sounds.',values:{m:'base'}},
      {name:'Calm drums',note:'Drums that stay near the model\'s average: steady and simple.',values:{m:'drums',width:45}},
      {name:'Wild Proxima',note:'Every move exaggerated: busier, stranger zaps.',values:{m:'proxima',width:180,in:4}},
      {name:'Half ghost',note:'Half dry, half Quasar: the original with a rebuilt shadow.',values:{m:'quasar',mix:50}},
      {name:'Bright hats',note:'Drums with the noise layer up and Shape 1 pushed.',values:{m:'drums',noise:6,s1:1.5}}],
    defNote:'Proxima Centauri, the sound rebuilt as it hears it.',
    key:f=>{const p=f.p||{};return[p.m,p.mix,p.width,p.s1,p.s2,snpReady()?1:0,SNP.caps===false?0:1,UI.snpOn===false?0:1].join(',')},paint:snpPaint});
}}catch(e){console.warn('Fortuan Synapse',e)}
/* the toolbar and the browser: Synapse sits beside Cortex in 'Pitch & voice' */
{const st=document.createElement('style');st.textContent=`.phdev[data-pht="snps"] .phglob>.phh{color:#7ad7ff}`;document.head.appendChild(st)}
/* ===== end task RV-U1 ===== */
