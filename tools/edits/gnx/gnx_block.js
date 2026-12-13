/* v0.000 (task GNX): Generate window, stage 1 (Ilja, 13-14 Dec 2026; proposal https://claude.ai/artifact/EeDbwsdvwT7VBSXavqn18w).
   A Genre + Instrument preset menu on top (11 genres). Euclid: Length from 5% of a step up to 4 bars plus "Hold until the next hit",
   Swing, Humanize, Velocity shapes, Chance, Rolls, a Full kit (kick, snare, hats, open hat, percussion in one press, on the kit's own pads),
   and bass notes that follow the chords (the song's chord track, else the genre's progression in the piano roll key).
   Melody: hook shapes (A A B A, call and answer, one bar with small changes, or the old free walk), chord notes on the beats, every
   4-bar phrase ends on a home note, roles Lead / Pluck / Arp / Bass line / Hook, key taken from the piano roll's scale lock.
   Play previews the result in the clip on a loop and follows every change; Generate keeps it (one undo step); Stop, closing the window
   or another clip puts the old notes back. Variation = a new take with the same settings. Transform adds Humanize, Velocity ramp,
   Fit to scale and a Swing amount. Off: UI.gnxX=false gives the old window back (reopen it).
   CPU: no loop, timer, canvas or observer of its own; one 90 ms debounce only while previewing and changing a setting. */
const GNX={prev:null,deb:0,kitL:'kick',g:'House',role:'',
 LAY:[['kick','Kick'],['snare','Snare'],['hats','Hats'],['ohat','Open hat'],['perc','Perc']],
 /* per genre: sw = swing %, bm = bass moves, prog = chords as [semitones above the minor tonic, quality], one per bar;
    roles = [steps, hits, rotate, step (beats), length (x step), velocity, chance %, rolls %, hold] */
 G:{
  'House':{sw:56,prog:[[0,'min7'],[8,'maj7'],[3,'maj'],[10,'maj']],kick:[16,4,0,.25,.5,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,12,0,.25,.3,'beat',95,0],ohat:[16,4,2,.25,.6,'flat',100,0],perc:[16,5,1,.25,.3,'rand',85,0],bass:[16,4,2,.25,.9,'flat',100,0]},
  'Techno':{sw:50,prog:[[0,'min'],[0,'min'],[8,'maj'],[10,'maj']],kick:[16,4,0,.25,.4,'flat',100,0],snare:[16,2,4,.25,.5,'flat',100,0],hats:[16,12,0,.25,.3,'beat',100,0],ohat:[16,4,2,.25,.5,'flat',100,0],perc:[16,7,3,.25,.25,'ramp',80,0],bass:[16,3,2,.25,.8,'flat',100,0]},
  'Eurotechno':{sw:50,bm:'oct',prog:[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']],kick:[16,4,0,.25,.45,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,16,0,.25,.2,'beat',100,0],ohat:[16,4,2,.25,.5,'flat',100,0],perc:[16,5,2,.25,.3,'rand',80,0],bass:[16,8,1,.25,.7,'beat',100,0]},
  'Trap':{sw:50,prog:[[0,'min'],[8,'maj'],[5,'min'],[7,'maj']],kick:[8,3,0,.5,.6,'flat',100,0],snare:[8,1,4,.5,.6,'flat',100,0],hats:[16,16,0,.25,.3,'beat',100,30],ohat:[16,1,14,.25,.6,'flat',60,0],perc:[16,3,5,.25,.3,'rand',70,0],bass:[8,3,0,.5,4,'flat',100,0,1]},
  'Phonk':{sw:52,perc:'cow',prog:[[0,'min'],[0,'min'],[8,'maj'],[7,'maj']],kick:[8,3,0,.5,.6,'flat',100,0],snare:[8,1,4,.5,.6,'flat',100,0],hats:[16,8,0,.25,.3,'beat',100,15],ohat:[16,2,6,.25,.5,'flat',80,0],perc:[16,5,0,.25,.4,'beat',100,0],bass:[8,3,0,.5,3,'flat',100,0,1]},
  'Drum & bass':{sw:50,prog:[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']],kick:[16,3,0,.25,.5,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,8,0,.25,.3,'beat',100,10],ohat:[16,2,6,.25,.5,'flat',80,0],perc:[16,5,2,.25,.3,'rand',80,0],bass:[16,3,0,.25,2.5,'flat',100,0,1]},
  'Afrobeats':{sw:54,prog:[[3,'maj'],[8,'maj'],[0,'min'],[10,'maj']],kick:[8,3,0,.25,.5,'flat',100,0],snare:[16,5,0,.25,.4,'beat',100,0],hats:[16,12,0,.25,.3,'rand',90,0],ohat:[16,2,6,.25,.5,'flat',90,0],perc:[16,16,0,.25,.2,'ramp',90,0],bass:[8,3,0,.25,1.2,'flat',100,0]},
  'Lo-fi hip-hop':{sw:62,prog:[[5,'min7'],[10,'dom7'],[3,'maj7'],[0,'min7']],kick:[16,3,0,.25,.6,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,8,0,.25,.4,'rand',100,0],ohat:[16,1,14,.25,.6,'flat',70,0],perc:[16,3,6,.25,.4,'flat',80,0],bass:[16,3,0,.25,1.5,'flat',100,0,1]},
  'Pop':{sw:50,prog:[[0,'min'],[8,'maj'],[3,'maj'],[10,'maj']],kick:[16,4,0,.25,.5,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,8,0,.25,.4,'beat',100,0],ohat:[16,1,14,.25,.6,'flat',80,0],perc:[16,5,0,.25,.3,'rand',80,0],bass:[8,8,0,.5,.9,'beat',100,0]},
  'Psytrance':{sw:50,prog:[[0,'min'],[0,'min'],[8,'maj'],[10,'maj']],kick:[16,4,0,.25,.35,'flat',100,0],snare:[16,2,4,.25,.5,'flat',100,0],hats:[16,16,0,.25,.2,'beat',100,0],ohat:[16,4,2,.25,.5,'flat',100,0],perc:[16,9,0,.25,.25,'ramp',90,0],bass:[16,12,1,.25,.7,'flat',100,0]},
  'Hardcore / hardstyle':{sw:50,prog:[[0,'min'],[8,'maj'],[10,'maj'],[7,'maj']],kick:[16,4,0,.25,.9,'flat',100,0],snare:[16,2,4,.25,.6,'flat',100,0],hats:[16,4,2,.25,.4,'flat',100,0],ohat:[16,4,2,.25,.6,'flat',100,0],perc:[16,6,1,.25,.3,'rand',85,0],bass:[16,8,1,.25,.7,'flat',100,0]}
 },
 ROLES:[['kit','Full kit','eu'],['kick','Kick','eu'],['snare','Snare / clap','eu'],['hats','Closed hats','eu'],['ohat','Open hat','eu'],['perc','Percussion','eu'],
  ['sub','Sub bass','eu'],['b808','808','eu'],['offb','Off-beat bass','eu'],['lead','Lead synth','me'],['pluck','Pluck','me'],['arp','Arp','me'],['bassl','Bass line','me'],['hook','Vocal-style hook','me']],
 /* melody rhythm per role over one bar of 16ths: x = usually a note, o = sometimes, . = rarely */
 RH:{lead:'x..o..x.o.x...o.',pluck:'..x.o.x..x.o.x.o',arp:'xoxoxoxoxoxoxoxo',bassl:'x..o..x...o.x..o',hook:'x.o.x...o.x.x...'},
 ME:{lead:{lo:60,hi:79,dens:55,leap:3,len:.9,form:'AABA'},pluck:{lo:60,hi:76,dens:60,leap:2,len:.5,form:'ABAB'},arp:{lo:57,hi:79,dens:100,leap:2,len:.8,form:'AAAA'},
  bassl:{lo:33,hi:52,dens:55,leap:2,len:.9,form:'AAAA'},hook:{lo:64,hi:79,dens:45,leap:2,len:1.6,form:'AABA'}},
 PADT:{kick:['kick'],snare:['snare','clap'],hats:['chat'],ohat:['ohat'],perc:['perc','shaker','rim'],cow:['cowbell']},GM:{kick:36,snare:38,hats:42,ohat:46,perc:37,cow:56}};
Object.assign(FTG.eu,{swing:50,hum:0,vel:'first',prob:100,rat:0,tie:false,seed:1,fol:false,bmove:'root'});
Object.assign(FTG.me,{form:'AABA',fol:true,role:'lead',swing:50});
FTG.tr=FTG.tr||{sw:60};FTG.kit=null;
const gnxOn=()=>!(typeof UI==='object'&&UI&&UI.gnxX===false);
function gnxKey(){let sc='minor',root=9;try{if(typeof PR==='object'&&PR.scale&&PR.scale!=='none'&&SCALES[PR.scale]){sc=PR.scale;root=PR.root|0}else if(typeof PR==='object')root=PR.root|0}catch(e){}
 const minor=/minor|dorian|phryg/.test(sc);return{sc,root,minor,tonic:minor?root:(root+9)%12,pcs:(SCALES[sc]||SCALES.minor).map(x=>(x+root)%12)}}
function gnxQ(q){const Q=(typeof FTC==='object'&&FTC.Q)||{maj:['',[0,4,7]],min:['m',[0,3,7]]};return(Q[q]||Q.maj)[1]}
/* which chord sounds at clip beat s: the song's chord track first, else the genre's progression from the clip's start, one chord per bar */
function gnxChordAt(c,s){const sb=(c.start||0)+s-(c.off||0);
 try{if(Array.isArray(S.chords)&&S.chords.length&&typeof ftcAt==='function'){const x=ftcAt(sb);if(x)return{r:x.r,pcs:x.pcs}}}catch(e){}
 const G=GNX.G[GNX.g]||GNX.G.House,K=gnxKey(),bar=Math.max(0,Math.floor((s-(c.off||0))/4+1e-9)),pr=G.prog[bar%G.prog.length],r=(K.tonic+pr[0])%12;
 return{r,pcs:gnxQ(pr[1]).map(i=>(r+i)%12)}}
const gnxNear=(pc,ref)=>{let p=ref+((((pc-ref)%12)+12)%12);if(p-ref>5)p-=12;return p};
function gnxPad(o,role){const ty=GNX.PADT[role]||GNX.PADT.kick;try{if(o&&ftgDrum(o)){const P=ensurePads(o.t.inst);for(const x of ty){const i=P.findIndex(p=>p&&p.type===x);if(i>=0)return 36+i}}}catch(e){}return GNX.GM[role]||36}
const gnxP=(a,sw,seed)=>({steps:a[0],hits:a[1],rot:a[2],res:a[3],len:a[4],vel:a[5],prob:a[6],rat:a[7],tie:!!a[8],swing:sw,hum:10,acc:.35,seed:seed||1,fol:false,bmove:'root',on:true,pitch:36,mode:FTG.eu.mode});
/* length slider 0..1000 = 5% of a step up to 4 bars, on a log scale so the short end stays fine */
const gnxLMax=res=>Math.max(1,16/Math.max(1/64,res));
const gnxLenFrom=(v,res)=>{const mn=.05,mx=gnxLMax(res);return+(mn*Math.pow(mx/mn,Math.max(0,Math.min(1000,v))/1000)).toFixed(4)};
const gnxLenTo=(l,res)=>{const mn=.05,mx=gnxLMax(res);return Math.round(1000*Math.log(Math.max(mn,Math.min(mx,l))/mn)/Math.log(mx/mn))};
function gnxLenTxt(l,res){if(l<1)return Math.round(l*100)+'% of a step';const b=l*res;if(b<4-1e-6){const s=Math.round(l*10)/10;return s+(s===1?' step':' steps')}const br=Math.round(b/4*4)/4;return br+(br===1?' bar':' bars')}
function gnxCutSame(ns){ns.sort((x,y)=>x.s-y.s||x.p-y.p);const last=new Map();for(const n of ns){const q=last.get(n.p);if(q&&q.s+q.l>n.s)q.l=Math.max(1/64,n.s-q.s);last.set(n.p,n)}
 for(const n of ns){n.s=+n.s.toFixed(5);n.l=+n.l.toFixed(5);n.v=+Math.max(.05,Math.min(1,n.v)).toFixed(3)}return ns}
function gnxEuNotes(P,len,a,o,pitch,bass,R){const pat=ftgEuclid(P.steps,P.hits,P.rot),d=P.res,hits=[];if(!(d>0))return[];
 for(let j=0;j*d<len-1e-9;j++)if(pat[j%P.steps])hits.push(j);
 const out=[],first=pat.indexOf(1),hm=(P.hum||0)/100,acc=P.acc==null?.35:P.acc;let bi=0;
 const at=j=>j*d+(j%2===1&&P.swing>50?d*(2*P.swing/100-1):0);
 hits.forEach((j,n)=>{if(R()*100>=(P.prob==null?100:P.prob))return;const i=j%P.steps,s0=j*d;let s=at(j);
  let v=P.vel==='beat'?(Math.abs(s0%1)<1e-6?1:1-acc):P.vel==='ramp'?1-acc+acc*(i+1)/P.steps:P.vel==='rand'?1-acc*R():P.vel==='flat'?1-acc/2:(i===first?1:Math.max(.2,1-acc));
  if(hm){s+=(R()*2-1)*.03*hm;v+=(R()*2-1)*.2*hm}s=Math.max(0,Math.min(len-1/64,s));
  const nx=hits[n+1]!=null?Math.min(len,at(hits[n+1])):len;let l=P.tie?nx-s:d*P.len;l=Math.max(1/64,Math.min(l,len-s));
  let p=pitch;if(bass){if(P.fol){p=gnxNear(gnxChordAt(o.c,a+s).r,pitch)}if(P.bmove==='oct'&&bi%2)p+=12;else if(P.bmove==='fifth'&&bi%4===2)p+=7;bi++}
  if(!bass&&P.rat&&R()*100<P.rat){const k=d<=.125?2:(R()<.5?2:3);for(let r=0;r<k;r++)out.push({p,s:a+s+r*d/k,l:d/k*.8,v:v*(1-r*.12)});return}
  out.push({p,s:a+s,l,v})});
 return out}
function gnxRole(){return GNX.ROLES.find(r=>r[0]===GNX.role)||null}
const gnxIsBass=r=>r==='sub'||r==='b808'||r==='offb';
function gnxCurEu(){return GNX.role==='kit'&&FTG.kit?FTG.kit[GNX.kitL]:FTG.eu}
function gnxMeMake(P,len,a,o){if(P.form==='free')return ftgMeMake(P,len,a);
 const R=ftgRng(P.seed),sc=SCALES[P.scale]||SCALES.minor,pcs=sc.map(x=>(x+P.root)%12),pool=[];
 for(let p=P.lo;p<=P.hi;p++)if(pcs.includes(((p%12)+12)%12))pool.push(p);if(!pool.length)return[];
 const d=P.res,spb=Math.max(1,Math.round(4/d)),role=GNX.RH[P.role]?P.role:'lead',T=GNX.RH[role],tm=k=>T[Math.floor(k*16/spb)%16];
 const mk=()=>{const rh=[],ct=[];for(let k=0;k<spb;k++){const c=tm(k);rh.push(c==='x'?R()*100<P.dens+25:c==='o'?R()*100<P.dens*.5:R()*100<P.dens*.15);ct.push(Math.round((R()*2-1)*P.leap))}if(!rh.some(x=>x))rh[0]=true;return{rh,ct}};
 const A=mk(),B=mk(),bars=Math.max(1,Math.ceil(len/4-1e-9)),F=(P.form||'AABA')+'AAAA',out=[];let ix=pool.length>>1;
 const near=(want,from)=>{let b=-1,bd=1e9;pool.forEach((p,k)=>{if(want(p%12)&&Math.abs(k-from)<bd){bd=Math.abs(k-from);b=k}});return b<0?from:b};
 for(let bar=0;bar<bars;bar++){const m=F[bar%4]==='B'?B:A,end=role!=='arp'&&(bar%4===3||bar===bars-1),endK=Math.floor(spb*3/4);
  for(let k=0;k<spb;k++){const s=bar*4+k*d;if(s>=len-1e-9)break;const ch=gnxChordAt(o.c,a+s),strong=Math.abs((k*d)%1)<1e-6;
   if(end&&k===endK){const home=bar===bars-1&&ch.pcs.includes(P.root%12)?P.root%12:ch.r;ix=near(pc=>pc===home,ix);out.push({p:pool[ix],s:a+s,l:4-k*d,v:.85,e:1});break}
   if(!m.rh[k])continue;
   if(role==='arp'){const ct=pool.filter(p=>ch.pcs.includes(p%12));if(!ct.length)continue;const st=Math.max(0,Math.min(ct.length-1,Math.floor(ct.length/3))),w=ct.slice(st,st+4);out.push({p:w[k%w.length],s:a+s,l:0,v:strong?.9:.6});continue}
   let ii=Math.max(0,Math.min(pool.length-1,ix+m.ct[k]+(F[bar%4]==='A'&&P.form==='AAAA'&&bar%2&&k===spb>>1?1:0)));
   if(role==='bassl'&&k===0)ii=near(pc=>pc===ch.r,ii);else if(P.fol&&strong)ii=near(pc=>ch.pcs.includes(pc),ii);
   ix=ii;out.push({p:pool[ii],s:a+s,l:0,v:strong?.92:.6+R()*.25})}}
 const sw=(P.swing||50)>50?d*(2*P.swing/100-1):0;
 out.forEach((n,i)=>{const nx=out[i+1],lim=(nx?nx.s:a+len)-n.s;let l=d*P.len;if(n.e)l=Math.max(l,n.l);n.l=Math.max(1/64,Math.min(l,lim));delete n.e});
 if(sw)for(const n of out){if(Math.round((n.s-a)/d)%2===1){n.s+=sw;n.l=Math.max(1/64,n.l-sw)}}
 return gnxCutSame(out)}
function gnxMake(kind,o){const c=o.c,a=c.off||0,len=c.len;
 if(kind==='me')return gnxMeMake(FTG.me,len,a,o);
 if(GNX.role==='kit'&&FTG.kit){let out=[];GNX.LAY.forEach(([L],i)=>{const P=FTG.kit[L];if(!P||P.on===false)return;const pr=L==='perc'&&(GNX.G[GNX.g]||{}).perc==='cow'?'cow':L;out=out.concat(gnxEuNotes(P,len,a,o,gnxPad(o,pr),false,ftgRng((P.seed||1)*7+i)))});return gnxCutSame(out)}
 const E=FTG.eu;return gnxCutSame(gnxEuNotes(E,len,a,o,E.pitch,gnxIsBass(GNX.role)||(!ftgDrum(o)&&E.fol),ftgRng(E.seed||1)))}
/* presets */
function gnxPreset(){const G=GNX.G[GNX.g]||GNX.G.House,r=gnxRole(),o=ftgClip();if(!r)return;const seed=FTG.eu.seed||1;
 if(r[2]==='eu'){FTG.tab='eu';
  if(r[0]==='kit'){FTG.kit={};for(const[L]of GNX.LAY)FTG.kit[L]=gnxP(G[L],G.sw,seed);FTG.kit.kick.hum=4;if(!FTG.kit[GNX.kitL])GNX.kitL='kick';return}
  const src=r[0]==='sub'?G.bass:r[0]==='b808'?[8,3,0,.5,4,'flat',100,0,1]:r[0]==='offb'?[16,4,2,.25,.9,'flat',100,0]:G[r[0]];
  const mode=FTG.eu.mode;Object.assign(FTG.eu,gnxP(src,G.sw,seed),{mode});
  if(gnxIsBass(r[0])){FTG.eu.fol=true;FTG.eu.bmove=r[0]==='sub'?(G.bm||'root'):r[0]==='offb'?'oct':'root';FTG.eu.hum=0;FTG.eu.pitch=gnxNear(gnxKey().tonic,r[0]==='b808'?36:40)}
  else FTG.eu.pitch=gnxPad(o,r[0]==='perc'&&G.perc==='cow'?'cow':r[0]);return}
 FTG.tab='me';const M=FTG.me,d=GNX.ME[r[0]],K=gnxKey();Object.assign(M,d,{role:r[0],swing:G.sw,res:.25,fol:true});M.scale=K.sc;M.root=K.root}
/* preview: the result plays in the clip on a loop; the old notes come back on Stop, close or another clip */
function gnxPrevClip(){const P=GNX.prev;if(!P)return null;const t=S.tracks.find(t=>t.id===P.tid),c=t&&t.clips.find(c=>c.id===P.cid);return t&&c&&c.notes?{t,c}:null}
function gnxPrevApply(){clearTimeout(GNX.deb);const P=GNX.prev,o=gnxPrevClip();if(!P||!o)return;const c=o.c,a=c.off||0,b=a+c.len,mode=P.kind==='me'?FTG.me.mode:gnxCurEuMode();
 const base=P.notes.map(n=>({...n})),keep=mode==='rep'?base.filter(n=>n.s+n.l<=a||n.s>=b):base;c.notes=keep.concat(gnxMake(P.kind,o));c.notes.sort((x,y)=>x.s-y.s||x.p-y.p);
 changed(false);dirty=true;try{if(PR.open)drawPR()}catch(e){}}
const gnxCurEuMode=()=>FTG.eu.mode||'rep';
function gnxPrevSoon(){if(!GNX.prev)return;clearTimeout(GNX.deb);GNX.deb=setTimeout(gnxPrevApply,90)}
function gnxPrevOn(){const o=ftgClip();if(!o){toast('Open a MIDI clip in the piano roll first.');return false}if(GNX.prev)gnxPrevOff(false);
 GNX.prev={tid:o.t.id,cid:o.c.id,notes:o.c.notes.map(n=>({...n})),loop:S.loop,lr:S.loopRange?{...S.loopRange}:null,pos,kind:FTG.tab==='me'?'me':'eu'};
 gnxPrevApply();if(play.on)stop();S.loopRange={a:o.c.start,b:o.c.start+o.c.len};S.loop=true;pos=o.c.start;syncTransportUI();start();ftgPaint();return true}
function gnxPrevOff(keep){const P=GNX.prev;if(!P)return 0;const o=gnxPrevClip();GNX.prev=null;clearTimeout(GNX.deb);let n=0;
 if(o){const now=o.c.notes;o.c.notes=P.notes;if(keep){pushUndo();o.c.notes=now;n=now.length-P.notes.length}}
 if(play.on)stop();S.loop=P.loop;S.loopRange=P.lr;pos=P.pos;syncTransportUI();changed(false);dirty=true;try{if(PR.open)drawPR()}catch(e){}if(FTG.el&&!FTG.el.hidden)ftgPaint();return n}
/* Transform additions */
function gnxTransform(kind,arg){const o=ftgClip();if(!o)return 0;const c=o.c,a=c.off||0,b=a+c.len;let ns=c.notes.filter(n=>n.sel);if(!ns.length)ns=c.notes.filter(n=>n.s>=a&&n.s<b);if(!ns.length)return 0;
 pushUndo();const R=ftgRng(Math.floor(Math.random()*1e6)+1);
 if(kind==='hum'){for(const n of ns){n.s=+Math.max(a,Math.min(b-1/64,n.s+(R()*2-1)*.02)).toFixed(5);n.v=+Math.max(.05,Math.min(1,(n.v==null?.8:n.v)+(R()*2-1)*.12)).toFixed(3)}}
 else if(kind==='vramp'){const lo=Math.min(...ns.map(n=>n.s)),hi=Math.max(...ns.map(n=>n.s));for(const n of ns)n.v=+(.45+.55*(hi>lo?(n.s-lo)/(hi-lo):1)).toFixed(3)}
 else if(kind==='fit'){const K=gnxKey(),M=FTG.me,pcs=(typeof PR==='object'&&PR.scale&&PR.scale!=='none')?K.pcs:(SCALES[M.scale]||SCALES.minor).map(x=>(x+M.root)%12);
  for(const n of ns){let best=n.p,bd=99;for(let p=n.p-6;p<=n.p+6;p++)if(pcs.includes(((p%12)+12)%12)&&Math.abs(p-n.p)<bd){bd=Math.abs(p-n.p);best=p}n.p=Math.max(0,Math.min(127,best))}}
 c.notes.sort((x,y)=>x.s-y.s||x.p-y.p);changed(false);dirty=true;try{if(PR.open)drawPR()}catch(e){}return ns.length}
/* the window */
function gnxBuild(){if(FTG.el&&FTG.el._gnx)return FTG.el;if(FTG.el){FTG.el.remove();FTG.el=null}
 if(!document.getElementById('gnxCss')){const st=document.createElement('style');st.id='gnxCss';st.textContent=`
.ftg{position:fixed;z-index:45;width:340px;max-height:calc(100vh - 80px);overflow-y:auto;display:flex;flex-direction:column;gap:8px;padding:10px 12px;background:var(--tm-panel,#121216);border:1px solid rgba(255,255,255,.13);border-radius:12px;box-shadow:0 18px 50px rgba(0,0,0,.55);color:var(--tm-ink,#ececf1);font:400 12px Inter,system-ui,sans-serif}
.ftg[hidden],.ftg [hidden]{display:none!important}.ftg.off .ftgb,.ftg.off .gnxp,.ftg.off .gnxf{opacity:.45;pointer-events:none}.ftg b{font-weight:600;font-size:13px}.ftg .ftgh{display:flex;align-items:center;gap:8px}.ftg .ftgh span{flex:1;color:var(--tm-mut,#9f9fab)}
.ftg .ftgb{display:flex;flex-direction:column;gap:7px}.ftg .ftgr{display:flex;align-items:center;gap:8px}.ftg .ftgr>span{width:64px;flex:none;color:var(--tm-mut,#9f9fab)}.ftg input[type=range]{flex:1;min-width:80px}.ftg input[type=number]{width:70px}
.ftg .ftgr small{width:70px;flex:none;text-align:right;color:var(--tm-mut,#9f9fab);font-size:11px;white-space:nowrap}
.ftg .seg{display:flex;gap:2px;flex-wrap:wrap}.ftg button{min-height:24px;padding:0 8px;font-size:12px;border-radius:6px;border:1px solid rgba(255,255,255,.12);background:transparent;color:inherit}
.ftg .seg button.on,.ftg button.pri{background:var(--tm-accentFill,#2f6fe6);border-color:transparent;color:var(--tm-onAccent,#fff)}.ftg select{min-height:24px;font-size:12px;flex:1;min-width:0}.ftg .sp{flex:1}
.ftg .dots{display:flex;gap:2px;flex-wrap:wrap}.ftg .dots i{width:12px;height:12px;border-radius:50%;border:1px solid rgba(255,255,255,.25)}.ftg .dots i.on{background:var(--tm-accentFill,#2f6fe6);border-color:transparent}
.ftg .gnxp{display:grid;grid-template-columns:1fr 1fr;gap:6px}.ftg .gnxp label{display:flex;flex-direction:column;gap:2px;color:var(--tm-mut,#9f9fab);font-size:11px}
.ftg .gnxk{display:flex;flex-direction:column;gap:3px}.ftg .gnxk div{display:flex;align-items:center;gap:6px}.ftg .gnxk button{width:66px;flex:none;text-align:left;padding:0 6px}.ftg .gnxk button.on{background:rgba(255,255,255,.12)}
.ftg .gnxk .dots{flex:1;flex-wrap:nowrap;gap:1px;min-width:0}.ftg .gnxk .dots i{width:9px;height:9px;flex:none}.ftg .gnxk input{margin:0}.ftg .gnxf{display:flex;gap:6px;align-items:center}.ftg .gnxf button[data-a="play"].on{background:rgba(62,207,142,.18);border-color:rgba(62,207,142,.6)}
.ftg label.gnxc{display:flex;align-items:center;gap:6px;color:var(--tm-mut,#9f9fab)}`;document.head.appendChild(st)}
 const el=document.createElement('div');el.className='ftg';el._gnx=true;el.hidden=true;el.setAttribute('role','dialog');el.setAttribute('aria-label','Generators');
 const rg=(a,mi,ma,stp,t,x)=>`<div class="ftgr"><span>${t}</span><input type="range" min="${mi}" max="${ma}" step="${stp}" data-a="${a}" title="${x||''}"><small data-o="${a}"></small></div>`;
 const sel=(a,t,opts,x)=>`<div class="ftgr"><span>${t}</span><select data-a="${a}" title="${x||''}">${opts}</select></div>`;
 const chk=(a,t,x)=>`<label class="gnxc" title="${x||''}"><input type="checkbox" data-a="${a}">${t}</label>`;
 const RES=FTG.RES.map(r=>`<option value="${r[0]}">${r[1]}</option>`).join(''),MODE=`<option value="rep">Replace the clip's notes</option><option value="add">Add to the notes</option>`,
  NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'].map((n,i)=>`<option value="${i}">${n}</option>`).join(''),NO=()=>Array.from({length:73},(_,i)=>`<option value="${24+i}">${ftgNoteName(24+i)}</option>`).join(''),
  VEL=[['first','Accent the first hit'],['beat','Accent the beats'],['ramp','Ramp up'],['rand','Random'],['flat','Even']].map(v=>`<option value="${v[0]}">${v[1]}</option>`).join(''),
  BM=[['root','Root only'],['oct','Root and octave'],['fifth','Root and fifth']].map(v=>`<option value="${v[0]}">${v[1]}</option>`).join(''),
  FORM=[['AABA','A A B A (hook)'],['ABAB','Call and answer'],['AAAA','One bar, small changes'],['free','Free (random walk)']].map(v=>`<option value="${v[0]}">${v[1]}</option>`).join(''),
  GEN=Object.keys(GNX.G).map(g=>`<option>${g}</option>`).join(''),ROLE=`<option value="">Pick an instrument…</option><optgroup label="Drums and bass (Euclid)">${GNX.ROLES.filter(r=>r[2]==='eu').map(r=>`<option value="${r[0]}">${r[1]}</option>`).join('')}</optgroup><optgroup label="Melody">${GNX.ROLES.filter(r=>r[2]==='me').map(r=>`<option value="${r[0]}">${r[1]}</option>`).join('')}</optgroup>`;
 el.innerHTML=`<div class="ftgh"><b>Generate</b><span data-a="cnt"></span><button data-a="x" title="Close (Esc)" aria-label="Close" style="min-height:22px">✕</button></div>
<div class="gnxp"><label>Genre<select data-a="g.genre" title="Sets swing, chords and the patterns of each instrument">${GEN}</select></label><label>Instrument<select data-a="g.role" title="Fills the settings below for this instrument">${ROLE}</select></label></div>
<div class="seg"><button data-tab="eu" title="Spread hits evenly over steps">Euclid</button><button data-tab="me" title="A melody in the key that follows the chords">Melody</button><button data-tab="tr" title="Change the selected notes">Transform</button></div><div class="ftgb">
<div data-pane="eu"><div class="gnxk" data-a="kit"></div>${rg('eu.steps',2,32,1,'Steps','Number of steps in the pattern')}${rg('eu.hits',0,32,1,'Hits','How many steps get a note')}${rg('eu.rot',0,31,1,'Rotate','Turn the pattern: the first hit moves along')}
 <div class="dots" data-a="eu.dots" style="margin:0 0 2px 72px"></div>${sel('eu.res','Step',RES,'Length of one step')}<div data-a="eu.pr">${sel('eu.pitch','Note','','The note, or the pad of a drum kit')}</div>
 ${rg('eu.lenv',0,1000,1,'Length','From 5% of a step up to 4 bars')}<div class="ftgr"><span></span>${chk('eu.tie','Hold until the next hit','Each note lasts until the next hit, as subs and 808s do')}</div>
 ${rg('eu.swing',50,75,1,'Swing','Delays every second step: 50% is straight, 66% is a triplet feel')}${rg('eu.hum',0,100,5,'Humanize','Small random shifts in timing and loudness')}
 ${sel('eu.vel','Velocity',VEL,'Which hits are loud')}${rg('eu.acc',0,80,5,'Accent','How much softer the other hits are')}${rg('eu.prob',30,100,5,'Chance','How likely each hit is to play')}${rg('eu.rat',0,60,5,'Rolls','Chance that a hit becomes a quick roll of 2 or 3')}
 <div data-a="eu.bass"><div class="ftgr"><span>Bass</span>${chk('eu.fol','Follow the chords','The note becomes the root of the chord that plays (chord track, else the genre progression in the piano roll key)')}</div>${sel('eu.bmove','Moves',BM,'How the bass moves around the root')}</div>
 ${sel('eu.mode','Apply',MODE)}</div>
<div data-pane="me">${sel('me.form','Shape',FORM,'How the bars repeat')}${sel('me.scale','Scale',Object.keys(SCALES).filter(k=>SCALES[k]).map(k=>`<option>${k}</option>`).join(''))}${sel('me.root','Root',NN)}${sel('me.lo','Lowest',NO(),'Lowest note')}${sel('me.hi','Highest',NO(),'Highest note')}${sel('me.res','Step',RES)}
 ${rg('me.dens',10,100,5,'Density','How many steps get a note')}${rg('me.leap',1,7,1,'Leaps','Largest jump between notes, in scale steps')}${rg('me.lenv',0,1000,1,'Length','From 5% of a step up to 4 bars, cut at the next note')}${rg('me.swing',50,75,1,'Swing','Delays every second step')}
 <div class="ftgr"><span></span>${chk('me.fol','Chord notes on the beats','Notes on the beats are taken from the chord that plays')}</div>${sel('me.mode','Apply',MODE)}
 <div class="ftgr"><span>Seed</span><input type="number" data-a="me.seed" min="1" max="999999" title="The same seed always gives the same melody"></div></div>
<div data-pane="tr"><div class="seg"><button data-t="rev" title="Play the selected notes backwards in time">Reverse</button><button data-t="dbl" title="Twice as fast">Double time</button><button data-t="half" title="Half as fast">Half time</button><button data-t="shiftL" title="Move one snap step earlier, wrapping around the clip">◀ Shift</button><button data-t="shiftR" title="Move one snap step later, wrapping around the clip">Shift ▶</button><button data-t="swing" title="Delay every second 16th by the Swing amount below">Swing</button><button data-t="thin" title="Remove every second note">Thin out</button><button data-t="inv" title="Mirror the pitches around their middle">Invert</button><button data-t="legato" title="Each note lasts until the next one">Legato</button><button data-t="stac" title="Shorter notes">Staccato</button><button data-t="hum" title="Small random shifts in timing and loudness">Humanize</button><button data-t="vramp" title="Softer at the start, louder at the end">Velocity ramp</button><button data-t="fit" title="Move every note to the nearest note of the scale">Fit to scale</button></div>
 ${rg('tr.sw',10,100,5,'Swing','How much the Swing button delays')}<div class="ftgr" style="margin-top:6px"><span data-a="trh" style="width:auto;flex:1">Works on the selected notes, or all notes of the clip when none is selected.</span></div></div></div>
<div class="gnxf"><button data-a="var" title="A new take with the same settings">Variation</button><i class="sp"></i><button data-a="play" title="Hear it in the clip on a loop before keeping it">▶ Play</button><button class="pri" data-a="go" title="Keep it in the open clip. One undo step.">Generate</button></div>`;
 document.body.appendChild(el);FTG.el=el;
 el.addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;const d=b.dataset;
  if(d.a==='x'){ftgClose();return}
  if(d.tab){if(GNX.prev&&d.tab!==GNX.prev.kind)gnxPrevOff(false);FTG.tab=d.tab;ftgPaint();return}
  if(d.layer){GNX.kitL=d.layer;ftgPaint();return}
  if(d.a==='play'){if(GNX.prev)gnxPrevOff(false);else gnxPrevOn();return}
  if(d.a==='go'){ftgRun(FTG.tab==='me'?'me':'eu');return}
  if(d.a==='var'){const s=1+Math.floor(Math.random()*999999);if(FTG.tab==='me')FTG.me.seed=s;else{FTG.eu.seed=s;if(FTG.kit)GNX.LAY.forEach(([L],i)=>{FTG.kit[L].seed=s+i})}ftgPaint();if(GNX.prev)gnxPrevApply();else gnxPrevOn();return}
  if(d.t){const m={shiftL:['shift',-1],shiftR:['shift',1],swing:['swing',FTG.tr.sw]}[d.t]||[d.t,0];const n=(m[0]==='hum'||m[0]==='vramp'||m[0]==='fit')?gnxTransform(m[0]):ftgTransform(m[0],m[1]);if(!n)toast('Open a MIDI clip with notes first.')}});
 const upd=(t,live)=>{const a=t.dataset.a;if(!a||a.indexOf('.')<0)return false;const[g,k]=a.split('.');
  if(g==='g'){if(GNX.prev)gnxPrevOff(false);if(k==='genre')GNX.g=t.value;else GNX.role=t.value;if(GNX.role)gnxPreset();ftgPaint();return true}
  if(g==='kl'){if(FTG.kit&&FTG.kit[k])FTG.kit[k].on=t.checked;gnxPrevSoon();return true}
  const P=g==='eu'?gnxCurEu():g==='me'?FTG.me:FTG.tr;let v=t.type==='checkbox'?t.checked:t.value;
  if(k==='lenv'){P.len=gnxLenFrom(+v,P.res)}else if(k==='mode'||k==='scale'||k==='vel'||k==='bmove'||k==='form')P[k]=v;else if(t.type==='checkbox')P[k]=v;else if(k==='acc')P[k]=+v/100;else P[k]=+v;
  if(k==='res'&&P.len>gnxLMax(P.res))P.len=gnxLMax(P.res);
  if(g==='eu'){if(k==='steps'){P.hits=Math.min(P.hits,P.steps);P.rot=Math.min(P.rot,P.steps-1)}if(k==='hits')P.hits=Math.min(P.hits,P.steps);
   if(GNX.role==='kit'&&FTG.kit&&(k==='swing'||k==='hum'||k==='mode'))for(const[L]of GNX.LAY)FTG.kit[L][k]=P[k];if(k==='mode')FTG.eu.mode=P.mode}
  if(g==='me'&&k==='lo'&&P.lo>P.hi)P.hi=P.lo;if(g==='me'&&k==='hi'&&P.hi<P.lo)P.lo=P.hi;
  ftgPaint();if(g!=='tr')gnxPrevSoon();return true};
 el.addEventListener('change',e=>upd(e.target,false));
 el.addEventListener('input',e=>{if(e.target.type==='range')upd(e.target,true)});
 el.addEventListener('keydown',e=>{if(e.key==='Escape'){ftgClose();e.stopPropagation()}});return el}
function gnxPaint(){const el=FTG.el;if(!el)return;const o=ftgClip(),q=s=>el.querySelector(s);
 if(GNX.prev&&(!o||o.c.id!==GNX.prev.cid))gnxPrevOff(false);
 el.querySelectorAll('[data-tab]').forEach(b=>b.classList.toggle('on',b.dataset.tab===FTG.tab));el.querySelectorAll('[data-pane]').forEach(p=>p.hidden=p.dataset.pane!==FTG.tab);
 el.classList.toggle('off',!o);q('[data-a="cnt"]').textContent=o?(GNX.prev?'Playing a preview':''):'Open a MIDI clip first.';q('.gnxf').hidden=FTG.tab==='tr';
 const pl=q('[data-a="play"]');pl.textContent=GNX.prev?'■ Stop':'▶ Play';pl.classList.toggle('on',!!GNX.prev);pl.title=GNX.prev?'Stop and put the old notes back':'Hear it in the clip on a loop before keeping it';
 const v=(a,x)=>{const e=q('[data-a="'+a+'"]');if(!e)return;if(e.type==='checkbox'){e.checked=!!x}else if(e.value!==String(x))e.value=x},w=(a,t)=>{const e=q('[data-o="'+a+'"]');if(e)e.textContent=t};
 v('g.genre',GNX.g);v('g.role',GNX.role);
 const kit=GNX.role==='kit'&&FTG.kit,E=gnxCurEu(),M=FTG.me,dr=ftgDrum(o),bass=gnxIsBass(GNX.role)||(!dr&&!kit&&GNX.role!=='kick'&&GNX.role!=='snare'&&GNX.role!=='hats'&&GNX.role!=='ohat'&&GNX.role!=='perc');
 for(const k of['steps','hits','rot','res','swing','hum','prob','rat','vel','tie','fol','bmove','mode'])v('eu.'+k,E[k]);v('eu.acc',Math.round((E.acc==null?.35:E.acc)*100));v('eu.lenv',gnxLenTo(E.len,E.res));
 q('[data-a="eu.rot"]').max=Math.max(0,E.steps-1);
 w('eu.steps',E.steps);w('eu.hits',E.hits+' of '+E.steps);w('eu.rot',E.rot);w('eu.lenv',E.tie?'held':gnxLenTxt(E.len,E.res));w('eu.swing',E.swing+'%');w('eu.hum',E.hum);w('eu.acc',Math.round((E.acc==null?.35:E.acc)*100)+'%');w('eu.prob',E.prob+'%');w('eu.rat',E.rat+'%');
 q('[data-a="eu.lenv"]').disabled=!!E.tie;q('[data-a="eu.pr"]').hidden=!!kit;q('[data-a="eu.bass"]').hidden=!!kit||!bass;
 if(!kit){const pe=q('[data-a="eu.pitch"]');pe.innerHTML=(dr?Array.from({length:16},(_,i)=>{let nm='';try{const P=ensurePads(o.t.inst);nm=P[i]&&P[i].name?' · '+P[i].name:''}catch(e){}return`<option value="${36+i}">Pad ${i+1}${nm}</option>`}):Array.from({length:61},(_,i)=>`<option value="${24+i}">${ftgNoteName(24+i)}</option>`)).join('');v('eu.pitch',E.pitch)}
 const dots=P=>ftgEuclid(P.steps,P.hits,P.rot).map(x=>`<i class="${x?'on':''}"></i>`).join('');
 q('[data-a="eu.dots"]').innerHTML=dots(E);q('[data-a="eu.dots"]').hidden=!!kit;
 const K=q('[data-a="kit"]');K.hidden=!kit;if(kit)K.innerHTML=GNX.LAY.map(([L,n])=>{const P=FTG.kit[L];return`<div><input type="checkbox" data-a="kl.${L}" ${P.on!==false?'checked':''} title="Include ${n}"><button data-layer="${L}" class="${GNX.kitL===L?'on':''}" title="Edit the ${n} layer">${n}</button><div class="dots">${dots(P)}</div></div>`}).join('');
 for(const k of['form','scale','root','lo','hi','res','dens','leap','swing','fol','mode','seed'])v('me.'+k,M[k]);v('me.lenv',gnxLenTo(M.len,M.res));
 w('me.dens',M.dens+'%');w('me.leap',M.leap);w('me.lenv',gnxLenTxt(M.len,M.res));w('me.swing',M.swing+'%');
 v('tr.sw',FTG.tr.sw);w('tr.sw',FTG.tr.sw+'%')}
function gnxRun(kind){const o=ftgClip();if(!o){toast('Open a MIDI clip in the piano roll first.');return 0}
 if(GNX.prev){const n=gnxPrevOff(true);toast('Kept the preview: '+(kind==='me'?'melody':'pattern')+' in the clip. One undo step.');return Math.max(0,n)}
 const notes=gnxMake(kind==='me'?'me':'eu',o),mode=kind==='me'?FTG.me.mode:FTG.eu.mode,n=ftgPlace(o,notes,mode);
 const r=gnxRole();toast((r?r[1]:kind==='me'?'Melody':'Euclid')+(GNX.role?' · '+GNX.g:'')+': '+n+' notes.');return n}
{const O={b:ftgBuild,p:ftgPaint,r:ftgRun,c:ftgClose,o:ftgOpen};
 ftgBuild=function(){if(gnxOn())return gnxBuild();if(FTG.el&&FTG.el._gnx){FTG.el.remove();FTG.el=null}return O.b()};
 ftgPaint=function(){return FTG.el&&FTG.el._gnx?gnxPaint():O.p()};
 ftgRun=function(k){return gnxOn()&&(k==='eu'||k==='me')?gnxRun(k):O.r(k)};
 ftgClose=function(){if(GNX.prev)gnxPrevOff(false);return O.c()};
 ftgOpen=function(){if(gnxOn()){const K=gnxKey();if(typeof PR==='object'&&PR.scale&&PR.scale!=='none'&&SCALES[PR.scale]){FTG.me.scale=K.sc;FTG.me.root=K.root}if(FTG.tab!=='eu'&&FTG.tab!=='me'&&FTG.tab!=='tr')FTG.tab='eu'}return O.o.apply(this,arguments)};
 Object.assign(FT_HOOKS.generators,{open:(...a)=>ftgOpen(...a),close:()=>ftgClose(),run:k=>ftgRun(k),gnx:{state:GNX,make:gnxMake,eu:gnxEuNotes,me:gnxMeMake,chordAt:gnxChordAt,preset:gnxPreset,prevOn:gnxPrevOn,prevOff:gnxPrevOff,transform:gnxTransform,lenFrom:gnxLenFrom,lenTxt:gnxLenTxt}});
 const gb=document.getElementById('prGen');if(gb){gb.onclick=()=>{FTG.open?ftgClose():ftgOpen()};gb.title='Generate: drums, bass and melodies by genre and instrument, plus note transforms, for this clip.'}}
