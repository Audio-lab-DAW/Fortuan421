/* the worklet processor, appended to the shared DSP kit's module. The song's beat: (currentTime - at) x bpm / 60 (at, on and bpm
   come with the settings: kstNode's sp, sent again on start, stop and loop jumps through resync) */
function kstWL(){return '\n/* ===== task KST: Keystone processor ===== */\nlet KSTZ=new Float32Array(128);\nconst KSTC=('+kstCore.toString()+')();\n'+
  "registerProcessor('al-kst',class extends AudioWorkletProcessor{constructor(o){super();const q=(o&&o.processorOptions)||{};this.q=q.p||{};this.e=new KSTC.Engine(sampleRate);this.e.set(this.q);this.rs=0;"+
  "this.port.onmessage=e=>{const d=e.data||{};if(d.p){this.q=d.p;this.e.set(d.p)}}}process(ins,outs){const i=ins[0]||[],o=outs[0];if(!o||!o[0])return true;const n=o[0].length,z=KSTZ.length>=n?KSTZ:(KSTZ=new Float32Array(n)),L=i[0]||z,R=i[1]||L,"+
  "q=this.q,bpm=+q.bpm>1?+q.bpm:120,bps=bpm/60/sampleRate,b=(currentTime-(+q.at||0))*bpm/60;this.e.block(L,R,o[0],o[1]||o[0],n,b,bps,q.on!==false);"+
  "if(this.e.rs!==this.rs){this.rs=this.e.rs;this.port.postMessage({r:Array.from(this.e.rep)})}return true}});\n"}
{const _w=sndWL;sndWL=function(){return _w()+kstWL()}}
const KST={rev:0,tl:new WeakMap(),fed:0,ix:new Map(),at:-1e9,
  SC:{major:[0,2,4,5,7,9,11],minor:[0,2,3,5,7,8,10],dorian:[0,2,3,5,7,9,10],phrygian:[0,1,3,5,7,8,10],lydian:[0,2,4,6,7,9,11],mixolydian:[0,2,4,5,7,9,10],'harmonic minor':[0,2,3,5,7,8,11],
    'melodic minor':[0,2,3,5,7,9,11],'major pentatonic':[0,2,4,7,9],'minor pentatonic':[0,3,5,7,10],blues:[0,3,5,6,7,10],'whole tone':[0,2,4,6,8,10],'root and fifth':[0,7],'major chord':[0,4,7],'minor chord':[0,3,7]},
  NN:['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'],
  tabs:[['rev','Reverb',['size','decay','pdly','damp','lo','early'],'The reverb: size, decay, pre-delay, damping, low cut and the early reflections'],
    ['key','Key',['src','root','scale','srcT','hold','strength','width'],'Which notes the tail keeps (song key, own scale, chord lane, a MIDI track or what it hears) and how strictly'],
    ['frz','Freeze',['freeze','shimmer'],'Freeze holds the tail as a pad; Shimmer adds the kept notes an octave up'],
    ['out','Output',['duck','mix'],'Duck the tail under the dry sound, and dry/wet']]};
/* ---------- the notes in force, worked out on the page (12-bit pitch-class masks) ---------- */
const kstBits=pcs=>{let m=0;for(const p of pcs||[])m|=1<<(((p|0)%12+12)%12);return m};
function kstSongBits(){try{const k=NI_key();return k&&k.pcs?kstBits(k.pcs):4095}catch(e){return 2741}}
function kstKey(p){if(String(p.src)==='scale'){const iv=KST.SC[p.scale]||KST.SC.minor,r=((+p.root|0)%12+12)%12;return kstBits(iv.map(i=>i+r))}return kstSongBits()}
/* the chord lane or a MIDI track's notes as [beat, bits, beat, bits, ...] (0 = nothing sounding); made again only after an edit */
function kstTimeline(p){const src=String(p.src||'song');if(src!=='chords'&&src!=='track')return null;const key=KST.rev+'|'+src+'|'+(p.srcT||''),c=KST.tl.get(p);if(c&&c.k===key)return c.v;
  const out=[];const push=(b,m)=>{if(out.length>=2048)return;if(out.length&&Math.abs(out[out.length-2]-b)<1e-9){out[out.length-1]=m;if(out.length>=4&&out[out.length-3]===m)out.length-=2;return}if(out.length&&out[out.length-1]===m)return;out.push(Math.round(b*1e6)/1e6,m)};
  try{if(src==='chords'){const L=(S.chords||[]).slice().sort((a,b)=>a.b-b.b);for(let i=0;i<L.length;i++){const x=L[i],m=kstBits(gnxQ(x.q).map(v=>v+(x.r|0)));push(+x.b,m);const e=+x.b+(+x.l||0),nx=L[i+1];if(!nx||nx.b>e+1e-9)push(e,0)}}
    else{const t=(S.tracks||[]).find(t=>String(t.id)===String(p.srcT));if(t){const ev=[];for(const n of NI_allNotes(t)){ev.push([n.b,1,n.p]);ev.push([n.b+n.l,-1,n.p])}ev.sort((a,b)=>a[0]-b[0]||a[1]-b[1]);
      const cnt=new Int32Array(12);for(let i=0;i<ev.length;){const b=ev[i][0];while(i<ev.length&&ev[i][0]===b){const pc=((ev[i][2]%12)+12)%12;cnt[pc]+=ev[i][1];i++}let m=0;for(let j=0;j<12;j++)if(cnt[j]>0)m|=1<<j;push(b,m)}}}}catch(e){console.warn('task KST timeline',e)}
  KST.tl.set(p,{k:key,v:out});return out}
/* what the processors get on top of the knobs: the key bits and the timeline (web and 421Thalamus alike) */
function kstDerive(p){const o={kp:kstKey(p)},tl=kstTimeline(p);if(tl)o.tl=tl;return o}
{const _c=changed;changed=function(){KST.rev++;return _c.apply(this,arguments)}}
{const _p=nbFxP;nbFxP=function(f){const r=_p.apply(this,arguments);if(f&&f.type==='kstone')try{return Object.assign({},r,kstDerive(f.p||{}))}catch(e){}return r}}
const KST_P=['size','decay','pdly','damp','lo','early','strength','width','shimmer','duck','mix','src','hold','freeze'];
function kstNode(c){const x=wk(c,'al-kst');x.sp=p=>{const o={};for(const k of KST_P)if(p&&p[k]!==undefined)o[k]=p[k];Object.assign(o,kstDerive(p||{}));o.at=originT(c);o.on=c===ctx?!!play.on:true;o.bpm=S.bpm;return o};
  x.resync=()=>{if(x.p)x.set(x.p)};return x}
{const _s=stop;stop=function(){const r=_s.apply(this,arguments);try{setTimeout(ndResync,0)}catch(e){}return r}}
/* ---------- the picture: the keyboard bent into a ring (C at the top, clockwise), four octave bands from the inside out; kept notes
   glow, what was turned down drifts off as dust. Drawn by the shared device display loop from the reports (x.m.r) ---------- */
function kstGeo(w,h){const R=Math.max(26,Math.min(h/2-24,w*0.3)),cx=R+18,cy=h/2-6,sx=cx+R+30;return{R,cx,cy,sx,r0:R*0.36}}
const kstLv=v=>{const d=v>1e-7?20*Math.log10(v):-140;return d<-72?0:d>-12?1:(d+72)/60};
function kstName(p,mb){const src=String(p.src||'song');if(src==='learn')return'LISTENING';const n=[];for(let i=0;i<12;i++)if(mb>>i&1)n.push(KST.NN[i]);
  if(n.length&&n.length<=5)return n.join(' ');if(src==='scale')return KST.NN[((+p.root|0)%12+12)%12]+' '+String(p.scale||'minor').toUpperCase();try{return NI_key().name.toUpperCase()}catch(e){return''}}
function kstDraw(g,w,h,f,X){const p=f.p||{},{L,bg}=gdbL(),G=kstGeo(w,h),m=(X&&X.m)||{},r=Array.isArray(m.r)&&m.r.length>=64?m.r:null,hr=1/INS.dpr(g),{R,cx,cy,r0}=G,ACC='#7fd1ff',GOLD='#ffd27f';
  vbg(g,w,h,bg);const mb=r?(r[0]|0):kstKey(p),fa=r?+r[3]||0:0,bw=(R-r0)/4,A0=-Math.PI/2,st=Math.PI/6,gap=0.035;
  for(let pc=0;pc<12;pc++){const a0=A0+(pc-0.5)*st+gap,a1=A0+(pc+0.5)*st-gap,inK=(mb>>pc)&1,blk=[1,3,6,8,10].includes(pc);
    for(let b=0;b<4;b++){const ri=r0+b*bw+1,ro=r0+(b+1)*bw-1,lv=r?kstLv(+r[4+b*12+pc]||0):0;g.beginPath();g.arc(cx,cy,ro,a0,a1);g.arc(cx,cy,ri,a1,a0,true);g.closePath();
      g.fillStyle=blk?'rgba(255,255,255,.035)':'rgba(255,255,255,.07)';g.fill();if(lv>0){g.fillStyle=inK?'rgba(127,209,255,'+(0.18+0.82*lv).toFixed(3)+')':'rgba(255,210,127,'+(0.1+0.35*lv).toFixed(3)+')';g.fill()}}
    if(inK){g.strokeStyle=ACC;g.lineWidth=1.2;g.beginPath();g.arc(cx,cy,R+2,a0,a1);g.stroke()}
    const am=A0+pc*st;g.font=(inK?'600 ':'')+'8px '+L.mono;g.textAlign='center';g.textBaseline='middle';g.fillStyle=inK?L.ink:L.lab;g.fillText(KST.NN[pc],cx+Math.cos(am)*(R+11),cy+Math.sin(am)*(R+11));
    /* the dust: what was turned down at this note drifts outward and fades */
    if(r&&UI.kstDust!==false){const c=kstLv(+r[52+pc]||0);if(c>0){const t=performance.now()/1000,k=Math.round(c*7);g.fillStyle=L.mut;for(let j=0;j<k;j++){const ph=(t*0.35+j*0.381966+pc*0.137)%1,an=am+(((j*7919+pc*104729)%97)/97-0.5)*st*0.8,rr=R+16+ph*Math.max(8,Math.min(cx-R-6,22));
        g.globalAlpha=(1-ph)*0.8;g.fillRect(cx+Math.cos(an)*rr-hr,cy+Math.sin(an)*rr-hr,2*hr+1,2*hr+1)}g.globalAlpha=1}}}
  /* the centre: what it keeps, Freeze, and the Decay dot */
  g.textAlign='center';g.textBaseline='middle';g.font='600 9px '+L.mono;g.fillStyle=L.ink;g.fillText(kstName(p,mb),cx,cy-r0*0.38);
  if(p.freeze||fa>0.01){g.font='600 8px '+L.mono;g.fillStyle='rgba(255,210,127,'+(0.35+0.65*Math.max(fa,p.freeze?0.4:0)).toFixed(3)+')';g.fillText('FREEZE',cx,cy+r0*0.45)}
  else if(+p.shimmer>0){g.font='8px '+L.mono;g.fillStyle=L.mut;g.fillText('SHIMMER '+Math.round(+p.shimmer)+'%',cx,cy+r0*0.45)}
  /* the Strength track on the right */
  const{sx}=G,ty0=cy-R,ty1=cy+R,s=Math.max(0,Math.min(100,(p.strength??80)))/100;g.strokeStyle=L.gMid;g.lineWidth=hr;g.beginPath();g.moveTo(sx,ty0);g.lineTo(sx,ty1);g.stroke();
  g.strokeStyle=ACC;g.lineWidth=2;g.beginPath();g.moveTo(sx,ty1);g.lineTo(sx,ty1-s*(ty1-ty0));g.stroke();g.font='7px '+L.mono;g.fillStyle=L.lab;g.fillText('STRENGTH',sx,ty0-8);
  /* the readings on the right */
  g.textAlign='left';g.textBaseline='top';const tx=sx+16;if(tx<w-40){const src={song:'SONG KEY',scale:'OWN SCALE',chords:'CHORD LANE',track:'MIDI TRACK',learn:'LISTEN'}[String(p.src||'song')]||'';
    g.font='7px '+L.mono;g.fillStyle=L.lab;g.fillText('KEY FROM',tx,ty0);g.font='600 9px '+L.mono;g.fillStyle=L.ink;g.fillText(src+(p.hold&&String(p.src)!=='song'&&String(p.src)!=='scale'?' · HOLD':''),tx,ty0+10);
    const dc=+p.decay||4,[val,u]=INS.parts(dc,'s',{d:dc<10?1:0});g.font='7px '+L.mono;g.fillStyle=L.lab;g.fillText('DECAY',tx,ty0+30);g.font='600 11px '+L.mono;g.fillStyle=L.ink;g.fillText(val,tx,ty0+40);const vw=g.measureText(val).width;g.font='8px '+L.mono;g.fillStyle=L.unit;g.fillText(u,tx+vw+3,ty0+42);
    let kept=0,cut=0;if(r){for(let i=4;i<52;i++)kept+=(+r[i]||0)**2;for(let i=52;i<64;i++)cut+=(+r[i]||0)**2}const tot=kept+cut;g.font='7px '+L.mono;g.fillStyle=L.lab;g.fillText('TURNED DOWN',tx,ty0+62);
    const bx=tx,by=ty0+73,bwid=Math.max(30,w-tx-12);g.fillStyle='rgba(255,255,255,.08)';g.fillRect(bx,by,bwid,4);if(tot>1e-12){g.fillStyle=GOLD;g.fillRect(bx,by,bwid*cut/tot,4)}
    g.font='600 9px '+L.mono;g.fillStyle=L.ink;g.fillText(tot>1e-12?Math.round(100*cut/tot)+' %':'–',bx,by+8)}
  INS.corner(g,'SIZE '+Math.round(+p.size||0)+'%  PRE '+Math.round(+p.pdly||0)+' MS  WIDTH '+Math.round(+p.width||30)+' CT  MIX '+Math.round((p.mix??35))+'%'+(+p.duck>0?'  DUCK '+Math.round(+p.duck)+'%':''),6,h-12)}
function kstHnd(p,w,h){const G=kstGeo(w,h),{R,cx,cy,sx}=G,dc=Math.max(0.3,Math.min(60,+p.decay||4)),y=cy+R*0.55-Math.log(dc/0.3)/Math.log(200)*R*1.1,s=Math.max(0,Math.min(100,(p.strength??80)))/100;
  return[{x:cx,y,c:'#ffd27f',l:'Decay',v:(dc<10?dc.toFixed(1):Math.round(dc))+' s',drag:(x,yy)=>{const t=clamp((cy+R*0.55-yy)/(R*1.1),0,1);p.decay=Math.round(0.3*Math.pow(200,t)*10)/10}},
    {x:sx,y:cy+R-s*2*R,c:'#7fd1ff',l:'Strength',v:Math.round(s*100)+'%',drag:(x,yy)=>{p.strength=clamp(Math.round((cy+R-yy)/(2*R)*100),0,100)}}]}
/* ---------- the device ---------- */
const kS=o=>Object.assign({size:55,decay:4,pdly:20,damp:7000,lo:120,early:25,strength:80,width:30,shimmer:0,duck:0,mix:35,src:'song',root:'0',scale:'minor',srcT:'',hold:false,freeze:false},o||{});
try{if(typeof ND==='function'&&!FXDEF.kstone){
  ND('kstone',{name:'Keystone',vw:440,grp:['Delay & space','#7fd1ff'],desc:'A big reverb that keeps only the notes of the song key or the chord playing, so huge tails stay clean; Freeze holds the tail as a pad, Shimmer adds the kept notes an octave up',
    hint:'The ring is the keyboard bent into a circle: lit notes are kept, the dust is what it turned down · drag the gold dot for Decay, the blue dot for Strength',
    logo:['#7fd1ff','#ffd27f','<circle cx="24" cy="24" r="15" stroke-width="2.4"/><path d="M24 9v6M24 33v6M9 24h6M33 24h6" stroke-width="2.4"/><path d="M19 28l5-9 5 9z" stroke-width="2"/>','KEYSTONE'],
    p:{size:[0,100,55,'%'],decay:[0.3,60,4,'s',1],pdly:[0,250,20,'ms'],damp:[1000,20000,7000,'Hz',1],lo:[20,1000,120,'Hz',1],early:[0,100,25,'%'],strength:[0,100,80,'%'],width:[5,100,30,'ct'],shimmer:[0,100,0,'%'],duck:[0,100,0,'%'],mix:[0,100,35,'%']},
    dial:['size','decay','pdly','damp','lo','early','strength','width','shimmer','duck','mix'],
    lab:{size:'Size',decay:'Decay',pdly:'Pre-delay',damp:'Damping',lo:'Low cut',early:'Early',strength:'Strength',width:'Width',shimmer:'Shimmer',duck:'Duck',mix:'Dry/wet'},
    init:{src:'song',root:'0',scale:'minor',srcT:'',hold:false,freeze:false},
    sel:[['src','Key from',[['song','Song key'],['scale','Own scale'],['chords','Chord lane'],['track','MIDI track'],['learn','Listen']]],['root','Root',KST.NN.map((n,i)=>[String(i),n])],
      ['scale','Scale',Object.keys(KST.SC).map(k=>[k,k[0].toUpperCase()+k.slice(1)])],['srcT','Track',KINO],['hold','Hold notes',null,'chk'],['freeze','Freeze',null,'chk']],
    pre:mergePre(PRS('Vocals & leads',[['vocal','In-key vocal hall',kS({size:70,decay:3.2,pdly:40,damp:8000,lo:180,early:20,strength:85,mix:28,duck:35})],['lead','Long lead tail',kS({size:85,decay:7,pdly:60,strength:90,width:25,mix:32,duck:45})],
        ['psy','Psy lead tail (ducked)',kS({size:75,decay:6,pdly:80,lo:300,strength:95,width:20,mix:40,duck:80})],['piano','Piano bloom',kS({size:60,decay:4.5,damp:6000,strength:75,width:40,mix:30})]]),
      PRS('Pads & ambient',[['wash','Huge chord wash',kS({src:'chords',hold:true,size:100,decay:18,pdly:30,early:10,strength:95,width:20,mix:45})],['shim','Shimmer heaven',kS({size:90,decay:12,damp:12000,lo:250,strength:90,shimmer:60,mix:40})],
        ['frz','Freeze the first sound',kS({freeze:true,size:90,decay:10,strength:90,mix:50})],['learn','Ambient from anything (Listen)',kS({src:'learn',size:95,decay:14,strength:90,mix:50})],
        ['dark','Dark cathedral',kS({size:100,decay:25,damp:2500,lo:90,strength:80,mix:40})],['trk','Follow a MIDI track',kS({src:'track',hold:true,decay:6,strength:95,mix:40})]]),
      PRS('Rooms & mixes',[['room','Tight in-key room',kS({size:20,decay:0.9,pdly:5,early:50,strength:70,mix:25})],['mixb','Full mix, subtle',kS({size:50,decay:2,lo:250,strength:60,width:40,mix:12})]])),
    node:c=>kstNode(c),draw:(g,w,h,f,X)=>kstDraw(g,w,h,f,X),hnd:kstHnd});
  try{const c=FXCAT.find(x=>x[0]==='Space & time');if(c&&!c[1].includes('kstone')){const i=c[1].indexOf('reverb');c[1].splice(i<0?c[1].length:i+1,0,'kstone')}}catch(e){}
  try{SDL_FX.kstone='Keystn'}catch(e){}
  try{FXIC.kstone='<circle cx="12" cy="12" r="8"/><path d="M12 4v3M12 17v3M4 12h3M17 12h3"/>'}catch(e){}
  try{Object.assign(FXMETA.kstone=FXMETA.kstone||{},{vocal:{t:'A clean hall for vocals: the tail keeps only the notes of the song key.'},lead:{t:'A long tail for leads that never clashes with the next chord.'},
    psy:{t:'Bright, long and ducked under the lead, so it fills the gaps only.'},piano:{t:'A warm bloom for keys; a wider Width lets more of the piano\'s own colour through.'},
    wash:{t:'Follows the chord lane: every chord change cleans the tail to the new chord (Hold keeps the last chord in gaps).'},shim:{t:'An octave up on the kept notes, fed back into the tail.'},
    frz:{t:'Freeze is on: the first sound that comes in is held as a pad and recoloured by each new key or chord.'},learn:{t:'Listens to what plays and keeps the notes it hears most.'},
    dark:{t:'A huge, dark space; out-of-key notes fall away.'},trk:{t:'Pick a MIDI track in the Key tab: the tail keeps the notes that track plays.'},room:{t:'A short room with strong early reflections.'},mixb:{t:'A little in-key space for a whole mix.'}})}catch(e){}
  if(typeof DBX!=='undefined'&&DBX.T&&!DBX.T.kstone){DBX.T.kstone='strength|decay,mix';DBX.M=null}   // task DBX table: Strength is the main dial, Decay and Mix boxed
}}catch(e){console.warn('task KST',e)}
/* ---------- the tabs: the shared tab layout of task GDB (presets on top of the parameter side), the key controls shown only where they act ---------- */
if(typeof GDB!=='undefined'&&GDB.tabs)GDB.tabs.kstone=KST.tabs;
{const _d=fxDevHtml;fxDevHtml=function(t,f,kn){const h=_d.apply(this,arguments);if(!f||f.type!=='kstone')return h;try{const T=document.createElement('template');T.innerHTML=h;const D=T.content.querySelector('.dev');if(!D)return h;D.classList.add('kstdev');
  const src=String(f.p.src||'song'),hide=k=>{const s=D.querySelector(`[data-x="${k}"]`),l=s&&(s.closest('label')||s);if(l)l.remove()};
  if(src!=='scale'){hide('root');hide('scale')}if(src!=='track')hide('srcT');if(src==='song'||src==='scale')hide('hold');return T.innerHTML}catch(e){console.warn('task KST tabs',e);return h}}}
{const _nt=ndTb;ndTb=function(f){if(f&&f.type==='kstone')kinFill();return _nt.apply(this,arguments)}}
document.addEventListener('change',e=>{const el=e.target;if(!el||!el.dataset||el.dataset.x!=='src')return;const dv=el.closest&&el.closest('.dev.kstdev');if(dv)setTimeout(renderFx,0)},true);
/* ---------- 421Thalamus: the reports arrive in the meter line ("dr": [count, 64 numbers]); each goes into the device's node like the worklet's ---------- */
function kstX(id){let o=KST.ix.get(id);const now=performance.now();if(o||now-KST.at<500)return o;KST.at=now;KST.ix=new Map();
  try{for(const t of S.tracks.concat([MSTO])){const fx=t.fx||[];const M=t===MSTO?MFXM:(NODES.get(t.id)||{}).fxm;if(!M)continue;for(const f of fx)if(f&&f.type==='kstone'){const X=M.get(f.id);if(X)KST.ix.set(String(f.id),X)}}}catch(e){}return KST.ix.get(id)}
function kstIn(e){for(const id in e.dr){const v=e.dr[id];if(!Array.isArray(v)||v.length!==65)continue;const X=kstX(id);if(!X)continue;X.m=X.m||{};X.m.r=v.slice(1);KST.fed++}}
{const _mi=nbMIn;nbMIn=function(e){const r=_mi.apply(this,arguments);try{if(e&&e.dr)kstIn(e)}catch(err){}return r}}
{const st=document.createElement('style');st.textContent=`#fxin .kstdev .gdbsw select{max-width:118px}`;document.head.appendChild(st)}
window.KST_HOOKS={core:kstCore,derive:kstDerive,timeline:kstTimeline,key:kstKey,stat:()=>({fed:KST.fed,rev:KST.rev})};
