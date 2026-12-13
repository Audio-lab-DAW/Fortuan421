/* ===== task CDR (13 Dec 2026): repair devices + the spectral editor, clip devices. Ilja: "... repair tools, and spectral editor.
   Looks like we should have all of them integrated intuitively" (clip devices, task CDV). Plugs into CDV_HOOKS only.
   - Repair devices in the clip's dock (c.cd.sp.rp = {click,hum,noise,verb,ess}: {on, ab (1 = Before, hear without it), p}):
     De-click, De-hum, De-noise (learn a noise print or auto), De-reverb, De-ess. Stage 'repair' (order 50).
   - Spectral editor (the piano roll window, View Wave | Notes | Spectrum): a picture of the clip's frequencies drawn ONCE per change (worker), Box / Lasso / Brush / Harmonics
     select, then Attenuate / Erase / Heal. Edits stay shapes in c.cd.sp.edits ({id,on,op,db,k,...} times in beats of the clip's
     audio like the gain line, frequencies in Hz); stage 'spectral' (order 55) applies them in a worker, only around the shapes.
   Everything renders once off the page (own worker), so it costs nothing while playing. Off: UI.cdrX=false. Docs: docs/clip-devices.md. ===== */
const CDR={w:null,seq:0,cb:new Map(),an:new Map(),anq:new Set(),ck:new Map(),ckq:new Set(),pv:new Map(),info:new Map(),win:null,wc:null,spd:null,spk:'',spBusy:false,spWant:0,sel:null,selE:-1,tool:'box',drag:null,src:null,db:12,lsig:'',lut:new Map(),geo:''};
function cdrOn(){return cdvOn()&&UI.cdrX!==false}
const CDRDEV=[
  ['click','De-click','Clicks found',{s:55,ml:4},[['Default',{s:55,ml:4}],['Gentle',{s:35,ml:2}],['Vinyl crackle',{s:75,ml:6}]]],
  ['hum','De-hum','Mains hum and its harmonics',{f:0,h:4,d:30,w:12},[['Default',{f:0,h:4,d:30,w:12}],['Mains 50 Hz',{f:50,h:6,d:36,w:10}],['Mains 60 Hz',{f:60,h:6,d:36,w:10}],['Light',{f:0,h:2,d:18,w:8}]]],
  ['noise','De-noise','Noise print and signal',{r:12,s:60,sm:30},[['Default',{r:12,s:60,sm:30}],['Gentle',{r:8,s:45,sm:40}],['Strong',{r:24,s:75,sm:50}]]],
  ['verb','De-reverb','Room tail',{a:50,t:1.2,r:12},[['Default',{a:50,t:1.2,r:12}],['Small room',{a:40,t:.6,r:10}],['Big hall',{a:70,t:2.5,r:18}]]],
  ['ess','De-ess','Sibilance over time',{f:6000,th:-30,r:8},[['Default',{f:6000,th:-30,r:8}],['Soft',{f:7000,th:-26,r:5}],['Hard',{f:5000,th:-34,r:12}]]]];
const CDRCOL={heal:'#6fe0a0',att:'#ffd35a',erase:'#ff8f6b'},CDRP='#ff8f6b',CDRF0=30;
function cdrSp(c){const d=c&&c.cd;return d&&d.sp&&typeof d.sp==='object'?d.sp:null}
function cdrSpE(c){const d=c.cd=c.cd||{},s=d.sp=d.sp&&typeof d.sp==='object'?d.sp:{};if(!s.rp||typeof s.rp!=='object')s.rp={};if(!Array.isArray(s.edits))s.edits=[];return s}
/* the repair settings that sound (on, not on Before), in the fixed order */
function cdrRp(c){const s=cdrSp(c),o={};if(!s||!s.rp)return o;for(const[k,,,def]of CDRDEV){const D=s.rp[k];if(D&&D.on!==false&&!D.ab)o[k]=Object.assign({},def,D.p||{})}return o}
function cdrEd(c){const s=cdrSp(c);if(!s||s.eab||!Array.isArray(s.edits))return[];return s.edits.filter(e=>e&&e.on!==false)}
function cdrN(c){const s=cdrSp(c);return[1024,2048,4096].includes(s&&+s.n)?+s.n:2048}
/*@@WORKER@@*/
function cdrWorker(){if(CDR.w)return CDR.w;const F=[cdrWFft,cdrWWin,cdrWStft,cdrWDb,cdrWPts,cdrWToPrint,cdrWFromPrint,cdrWFloor,cdrWHumF,cdrWDehum,cdrWClicks,cdrWLpc,cdrWFill,cdrWDeclick,cdrWSpecRepair,cdrWRepair,cdrWIv,cdrWRow,cdrWEdits,cdrWBox,cdrWAn,cdrWLearn,cdrWSpec,cdrWMain];
  CDR.w=new Worker(URL.createObjectURL(new Blob([F.map(f=>f.toString()).join('\n')+'\ncdrWMain();'],{type:'text/javascript'})));CDR.w.onmessage=e=>{const d=e.data,f=CDR.cb.get(d.id);if(f){CDR.cb.delete(d.id);f(d)}};return CDR.w}
function cdrCall(op,chs,o){return new Promise((res,rej)=>{const id=++CDR.seq;CDR.cb.set(id,d=>d.err?rej(new Error(d.err)):res(d));cdrWorker().postMessage({...(o||{}),id,op,chs},chs.map(a=>a.buffer))})}
/* an edit in samples for the worker (beats of the clip's audio -> samples of the base, the gain line's mapping) */
function cdrToS(e,spb){const o={op:e.op,db:e.db,on:true,k:e.k};if(e.k==='box'||e.k==='harm'){o.s0=e.t0*spb;o.s1=e.t1*spb;o.f0=e.f0;o.f1=e.f1;o.f=e.f;o.n=e.n;o.w=e.w}else{o.pts=(e.pts||[]).map(p=>[p[0]*spb,p[1]]);o.rs=(e.rt||0)*spb;o.rf=e.rf||.1}return o}
CDV_HOOKS.stage('repair',{order:50,active:c=>cdrOn()&&Object.keys(cdrRp(c)).length>0,key:c=>JSON.stringify(cdrRp(c)),
  run:async(chs,sr,c)=>{const d=await cdrCall('repair',chs,{sr,R:cdrRp(c)});if(d.info)CDR.info.set(c.id,d.info);return d.out}});
CDV_HOOKS.stage('spectral',{order:55,active:c=>cdrOn()&&cdrEd(c).length>0,key:c=>{const B=cdvBase(c);return JSON.stringify(cdrEd(c))+'|'+cdrN(c)+'@'+(B?(+B.full).toFixed(5)+':'+B.buf.length:0)},
  run:async(chs,sr,c,x)=>{const B=x.base,spb=B.buf.length/B.full;const d=await cdrCall('edits',chs,{sr,ed:cdrEd(c).map(e=>cdrToS(e,spb)),n:cdrN(c)});return d.out}});
/* part of a buffer (beats b0..b1) as channel copies for the worker */
function cdrSlice(B,b0,b1,cap){const spb=B.buf.length/B.full,n=B.buf.length;const s0=clamp(Math.round(b0*spb),0,n);let s1=clamp(Math.round(b1*spb),s0,n);if(cap&&s1-s0>cap)s1=s0+cap;
  const o=[];for(let i=0;i<Math.min(2,B.buf.numberOfChannels);i++)o.push(B.buf.getChannelData(i).slice(s0,s1));return{chs:o,s0,s1,spb,sr:B.buf.sampleRate}}
/* analysis of the clip's used part for the pictures (cached per audio + trim) */
function cdrAnKey(c,B){return cdvBid(B.buf)+':'+(+c.off).toFixed(4)+':'+(+c.len).toFixed(4)}
function cdrAn(c){const B=cdvBase(c);if(!B||!(B.full>0))return null;const k=cdrAnKey(c,B),A=CDR.an.get(k);if(A)return A;if(CDR.anq.has(k))return null;
  const R=cdrSlice(B,c.off,c.off+c.len,B.buf.sampleRate*120);if(R.chs[0].length<4096)return null;CDR.anq.add(k);
  cdrCall('an',R.chs,{sr:R.sr}).then(d=>{CDR.an.set(k,Object.assign(d.out,{spb:R.spb,sr:R.sr}));if(CDR.an.size>16)CDR.an.delete(CDR.an.keys().next().value);CDR.anq.delete(k);cdrPaintAll(true)}).catch(e=>{CDR.anq.delete(k);console.warn('task CDR analysis',e)});return null}
function cdrClicks(c,p){const B=cdvBase(c);if(!B||!(B.full>0))return null;const k=cdrAnKey(c,B)+':'+p.s+':'+p.ml,v=CDR.ck.get(k);if(v)return v;if(CDR.ckq.has(k))return null;
  const R=cdrSlice(B,c.off,c.off+c.len,B.buf.sampleRate*120),n=R.chs[0].length;if(n<512)return null;CDR.ckq.add(k);
  cdrCall('clicks',R.chs,{sr:R.sr,s:p.s,ml:p.ml}).then(d=>{CDR.ck.set(k,{L:d.out,n});if(CDR.ck.size>24)CDR.ck.delete(CDR.ck.keys().next().value);CDR.ckq.delete(k);cdrPaintAll(true)}).catch(()=>CDR.ckq.delete(k));return null}
/* ---------- devices in the clip dock ---------- */
function cdrPreName(D,p){const m=D[4].find(([,o])=>Object.keys(o).every(q=>(o[q]||0)==(p[q]||0)));return m?m[0]:'Custom'}
function cdrDevHtml(t,c,k){const D=CDRDEV.find(x=>x[0]===k),s=cdrSpE(c),R=s.rp[k],p=R.p=Object.assign({},D[3],R.p||{}),on=R.on!==false;
  const kn=(id,l,sp,r)=>ctl('kn','fx:cdr:'+k+':'+id,l,sp,()=>p[id],v=>{p[id]=r?r(v):v;changed(false);cdrPaintDev(k)});let knobs='',btns='',note='';
  if(k==='click'){knobs=kn('s','Sensitivity',specD([0,100,55,'%']),Math.round)+kn('ml','Max length',specD([1,12,4,'ms1']),v=>Math.round(v*2)/2);btns=`<span class="cdrro">Clicks fixed <b data-cdrro="click">…</b></span>`;note='Finds short clicks and pops and fills them from the sound on both sides.'}
  else if(k==='hum'){btns=[[0,'Auto'],[50,'50 Hz'],[60,'60 Hz']].map(([f,l])=>`<button class="tdbtn${(+p.f||0)===f?' on':''}" data-cdr="hf:${f}">${l}</button>`).join('')+`<span class="cdrro" data-cdrro="hum"></span>`;
    knobs=kn('h','Harmonics',specD([1,12,4,'n']),Math.round)+kn('d','Depth',specD([0,48,30,'dB']),Math.round)+kn('w','Width',specD([2,40,12,'%']),Math.round)}
  else if(k==='noise'){knobs=kn('r','Reduce',specD([0,40,12,'dB']),v=>Math.round(v*2)/2)+kn('s','Sensitivity',specD([0,100,60,'%']),Math.round)+kn('sm','Smooth',specD([0,100,30,'%']),Math.round);
    btns=`<button class="tdbtn${p.np?' on':''}" data-cdr="learn" title="Learn the noise from your selection in the spectral editor, or from the quietest part of the clip">Learn noise</button>${p.np?'<button class="tdbtn" data-cdr="auto" title="Forget the learned print and find the noise by itself">Auto</button>':''}<button class="tdbtn${p.dl?' on cdrwarn':''}" data-cdr="dl" title="Hear only what De-noise takes away (switch off again to hear the clip)">Hear the noise only</button>`;
    note=p.np?'Noise print learned from '+esc(p.nps||'the clip')+'.':'Auto: the noise is the quietest level of every frequency in the clip.'}
  else if(k==='verb'){knobs=kn('a','Amount',specD([0,100,50,'%']),Math.round)+kn('t','Room decay',specD([.2,4,1.2,'s',1]),v=>Math.round(v*20)/20)+kn('r','Floor',specD([0,30,12,'dB']),Math.round);note='Takes some of the room out of a recording: the tail that rings after each sound.'}
  else{knobs=kn('f','Frequency',specD([2000,12000,6000,'Hz',1]),v=>Math.round(v/50)*50)+kn('th','Threshold',specD([-60,0,-30,'dB']),Math.round)+kn('r','Reduce',specD([0,24,8,'dB']),v=>Math.round(v*2)/2);note='Turns down sharp “s” and “t” sounds above the frequency when they go over the threshold.'}
  const pre=`<label class="cdvpre">Preset <select data-cdrpre="${k}"><option value="">${esc(cdrPreName(D,p))}</option>${D[4].map(([n],i)=>`<option value="${i}">${esc(n)}</option>`).join('')}</select></label>`;
  const ab=`<span class="cdrab" role="group" aria-label="Before or after"><button class="${R.ab?'on':''}" data-cdr="ab:1" title="Hear the clip without this device">Before</button><button class="${R.ab?'':'on'}" data-cdr="ab:0" title="Hear the clip with this device">After</button></span>`;
  return`<div class="dev cdxdev cdrdev${on?'':' cdroff'}" data-d="cdr" data-k="${k}" data-id="cdr-${k}-${c.id}" style="--c:${t.color}"><div class="devh"><button class="cdrpw${on?' on':''}" data-cdr="pw" title="On / off">⏻</button><span>${D[1]}</span><button class="cdrrm" data-cdr="rm" title="Remove ${D[1]}">✕</button></div><div class="devb cdvb"><div class="cdxpic cdrpic"><canvas class="cdrcv" data-k="${k}"></canvas></div><div class="cdvside"><div class="cdvtop">${pre}${ab}</div><div class="cdvpane"><div class="fxk">${knobs}</div><div class="cdvtgs">${btns}</div>${note?`<p class="cdvnote">${note}</p>`:''}</div></div></div></div>`}
function cdrSpecHtml(t,c){const s=cdrSp(c)||{},E=s.edits||[];
  return`<div class="dev cdxdev cdrdev" data-d="cdr" data-k="spec" data-id="cdr-spec-${c.id}" style="--c:${t.color}"><div class="devh"><span>Spectral</span><em class="cdvbz">${E.length?E.length+' edit'+(E.length===1?'':'s'):''}</em></div><div class="devb cdvb"><div class="cdxpic cdrpic"><canvas class="cdrcv" data-k="spec" title="Double-click to open the spectral editor"></canvas></div><div class="cdvside"><div class="cdvtop"><span class="cdrab" role="group" aria-label="Before or after"><button class="${s.eab?'on':''}" data-cdr="eab:1" title="Hear the clip without the spectral edits">Before</button><button class="${s.eab?'':'on'}" data-cdr="eab:0">After</button></span></div><div class="cdvpane"><div class="cdvtgs"><button class="tdbtn on" data-cdr="spec">Open spectral editor</button><button class="tdbtn" data-cdr="eclr"${E.length?'':' disabled'}>Clear edits</button></div><p class="cdvnote">Paint out a cough, a chair squeak or a phone ring: select it in the picture of the frequencies, then Heal, Attenuate or Erase. Every edit stays a shape you can switch off, move or delete.</p></div></div></div></div>`}
function cdrHtml(t,c){if(!cdrOn())return'';const s=cdrSp(c)||{},rp=s.rp||{};let h='';for(const[k]of CDRDEV)if(rp[k])h+=cdrDevHtml(t,c,k);if((s.edits||[]).length||CDR.wc===c.id)h+=cdrSpecHtml(t,c);
  const miss=CDRDEV.filter(([k])=>!rp[k]);return h+`<div class="dev cdxdev cdradd" data-d="cdra" style="--c:${t.color}"><div class="devh"><span>Repair</span></div><div class="devb"><div class="cdrbtns">${miss.map(([k,n])=>`<button class="tdbtn" data-cdr="add:${k}">＋ ${n}</button>`).join('')}<button class="tdbtn cdrspb" data-cdr="spec" title="See the clip’s frequencies and paint sounds out">Spectral editor</button></div></div></div>`}
CDV_HOOKS.device('repair',{html:(t,c)=>cdrHtml(t,c),wire:()=>{CDR.pv.clear();cdrPaintAll(true)}});
/* the dock shows the devices in the order they process: Slices, repair + spectral, Clip FX, Gain Line */
{const L=CDV.devs,i=L.findIndex(d=>d.id==='repair'),j=L.findIndex(d=>d.id==='clipfx');if(j>=0&&i>j)L.splice(j,0,L.splice(i,1)[0])}
/* ---------- pictures (drawn on change only) ---------- */
function cdrHex(s){s=String(s||'').trim();let m=/^#([0-9a-f]{3})$/i.exec(s);if(m)return m[1].split('').map(h=>parseInt(h+h,16));m=/^#([0-9a-f]{6})/i.exec(s);if(m)return[0,2,4].map(i=>parseInt(m[1].slice(i,i+2),16));
  m=/rgba?\(([^)]+)\)/.exec(s);if(m)return m[1].split(',').slice(0,3).map(v=>parseFloat(v)||0);return[240,192,96]}
function cdrLut(col){let L=CDR.lut.get(col);if(L)return L;const S=[[0,'#06070c'],[.28,'#1e1848'],[.5,'#7a3458'],[.72,'#f09646'],[.88,col],[1,'#fffbe8']].map(([u,h])=>[u,cdrHex(h)]);L=new Uint8Array(768);
  for(let i=0;i<256;i++){const u=i/255;let j=0;while(j<S.length-2&&S[j+1][0]<u)j++;const a=S[j],b=S[j+1],f=clamp((u-a[0])/(b[0]-a[0]),0,1);for(let q=0;q<3;q++)L[i*3+q]=Math.round(a[1][q]+(b[1][q]-a[1][q])*f)}
  CDR.lut.set(col,L);if(CDR.lut.size>12)CDR.lut.delete(CDR.lut.keys().next().value);return L}
function cdrPaintAll(force){if(force)CDR.pv.clear();if(!CDV.shown||!cdrOn())return;for(const cv of fxin.querySelectorAll('.cdrcv'))cdrPaintCv(cv)}
function cdrPaintDev(k){const cv=fxin.querySelector(`.cdrcv[data-k="${k}"]`);if(cv)cdrPaintCv(cv)}
{const _p=cdvPaint;cdvPaint=function(){const r=_p.apply(this,arguments);try{cdrPaintAll();cdrWinVer()}catch(e){console.warn('task CDR paint',e)}return r}}
/* RBJ peaking filter gain in dB at f (run twice: forward and backward) */
function cdrPk(f,fc,db,Q,sr){const A=Math.pow(10,db/40),w0=2*Math.PI*fc/sr,al=Math.sin(w0)/(2*Q),c=Math.cos(w0),b=[1+al*A,-2*c,1-al*A],a=[1+al/A,-2*c,1-al/A],w=2*Math.PI*f/sr;
  const H=q=>{const re=q[0]+q[1]*Math.cos(w)+q[2]*Math.cos(2*w),im=-q[1]*Math.sin(w)-q[2]*Math.sin(2*w);return re*re+im*im};return 10*Math.log10(H(b)/H(a))}
function cdrPaintCv(cv){const f=findClip(CDV.shown);if(!f)return;const c=f.c,k=cv.dataset.k,s=cdrSp(c)||{},R=(s.rp||{})[k],p=R?Object.assign({},(CDRDEV.find(x=>x[0]===k)||[])[3],R.p):{},A=cdrAn(c),W=cv.clientWidth,H=cv.clientHeight;
  const ck=k==='click'&&R?cdrClicks(c,p):null,key=[JSON.stringify(R||(k==='spec'?s.edits:0)),A?1:0,ck?1:0,W,H,CDV.ver.get(c.id),f.t.color,c.off,c.len].join('|');if(CDR.pv.get(k)===key)return;CDR.pv.set(k,key);if(W<4||H<4)return;
  const dpr=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1);cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,H);
  const col=f.t.color||'#f0c060',D=CDRDEV.find(x=>x[0]===k),ro=q=>fxin.querySelector(`[data-cdrro="${q}"]`);g.lineJoin='round';
  const title=()=>{g.font='10.5px system-ui,sans-serif';g.fillStyle='rgba(255,255,255,.6)';g.fillText(D?D[2]:'Frequencies over time',8,14)};
  if(!A){title();g.fillStyle='rgba(255,255,255,.35)';g.fillText('Listening to the clip…',8,H/2);return}
  const line=(pts,st,wd,dash)=>{g.strokeStyle=st;g.lineWidth=wd;g.setLineDash(dash||[]);g.beginPath();pts.forEach(([x,y],i)=>i?g.lineTo(x,y):g.moveTo(x,y));g.stroke();g.setLineDash([])};
  const fill=(pts,st,y0)=>{if(!pts.length)return;g.fillStyle=st;g.beginPath();g.moveTo(pts[0][0],y0);for(const q of pts)g.lineTo(q[0],q[1]);g.lineTo(pts[pts.length-1][0],y0);g.closePath();g.fill()};
  const T=20,B=H-6,Y=(db,top,rg)=>T+clamp((top-db)/rg,0,1)*(B-T);
  if(k==='noise'){const P=A.pts,fx=Math.log(P[63]/CDRF0),X=fr=>clamp(Math.log(fr/CDRF0)/fx,0,1)*W,pr=p.np&&p.np.length===64?p.np:A.floor,top=Math.max(...A.mean)+6,fl=Math.pow(10,-Math.abs(p.r)/10),fac=.5*Math.pow(16,p.s/100);
    const pb=[],pn=[],pa=[];for(let i=0;i<64;i++){if(P[i]<CDRF0)continue;const x=X(P[i]),m=A.mean[i],ps=Math.pow(10,m/10),nn=Math.pow(10,pr[i]/10),g2=Math.max(fl,1-fac*nn/ps),out=p.dl?Math.pow(1-Math.sqrt(g2),2):g2;pb.push([x,Y(m,top,84)]);pn.push([x,Y(pr[i],top,84)]);pa.push([x,Y(m+10*Math.log10(Math.max(1e-9,out)),top,84)])}
    fill(pn,'rgba(255,143,107,.16)',B);line(pn,CDRP,1.2,[4,3]);line(pb,'rgba(255,255,255,.27)',1.2);line(pa,col,1.8)}
  else if(k==='hum'){const f0=+p.f||A.hum,fmx=Math.min(1000,f0*(p.h+1.4)),L=A.low,step=A.lowHz,n=Math.min(L.length,Math.ceil(fmx/step)),X=fr=>fr/fmx*W,Q=100/Math.max(2,p.w);let top=-200;for(let i=1;i<n;i++)top=Math.max(top,L[i]);top+=6;
    const pb=[],pa=[];for(let i=1;i<n;i++){const fr=i*step;let r=0;for(let h=1;h<=p.h;h++)if(f0*h<A.sr*.45)r+=2*cdrPk(fr,f0*h,-Math.abs(p.d)/2,Q,A.sr);pb.push([X(fr),Y(L[i],top,80)]);pa.push([X(fr),Y(L[i]+r,top,80)])}
    line(pb,'rgba(255,255,255,.27)',1.1);line(pa,col,1.8);g.font='600 9.5px system-ui,sans-serif';g.fillStyle=CDRP;g.strokeStyle='rgba(255,143,107,.55)';g.lineWidth=1;
    for(let h=1;h<=p.h;h++){const x=X(f0*h);if(x>W-4)break;g.beginPath();g.moveTo(x,T+4);g.lineTo(x,B-12);g.stroke();if(h<=4||x-X(f0*(h-1))>26)g.fillText(String(Math.round(f0*h)),x-8,B)}
    const r=ro('hum');if(r)r.textContent=+p.f?'':'Found '+A.hum+' Hz'}
  else if(k==='click'){const Bv=cdvBase(c),V=srcView(c),pk=(S,st,sc)=>{if(!S||!S.peaks||!(S.full>0))return;const P=S.peaks,N=P.length/2,k0=c.off/S.full*N,k1=(c.off+c.len)/S.full*N,m=(H+14)/2;g.fillStyle=st;
      for(let x=0;x<W;x++){const a=Math.floor(k0+(k1-k0)*x/W),b=Math.max(a+1,Math.floor(k0+(k1-k0)*(x+1)/W));let mx=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++)mx=Math.max(mx,-P[2*q],P[2*q+1]);const h=Math.min(m-T,mx*(m-T)*sc);g.fillRect(x,m-h,1,Math.max(1,2*h))}};
    pk(Bv,'rgba(255,255,255,.28)',1);pk(V,col,.92);g.strokeStyle=CDRP;g.lineWidth=1.4;let lx=-99,nn=0;if(ck){for(let i=0;i<ck.L.length;i+=2){const x=(ck.L[i]+ck.L[i+1])/2/ck.n*W;if(x-lx<8)continue;lx=x;if(++nn>40)break;g.beginPath();g.arc(x,(H+14)/2,11,0,7);g.stroke()}}
    const r=ro('click');if(r)r.textContent=ck?String(ck.L.length/2):'…'}
  else if(k==='verb'||k==='ess'){const C=A.cols,nb=A.nb,M=A.M,X=i=>i/(C-1)*W,lv=[];for(let i=0;i<C;i++){let s2=0;for(let j=0;j<nb;j++)if(k==='verb'||A.pts[j]>=p.f)s2+=Math.pow(10,M[i*nb+j]/10);lv.push(10*Math.log10(Math.max(1e-12,s2)))}
    const top=Math.max(...lv)+6,pb=lv.map((v,i)=>[X(i),Y(v,top,72)]);fill(pb,'rgba(255,255,255,.07)',B);line(pb,'rgba(255,255,255,.3)',1.1);
    if(k==='verb'){const cd=A.dur/C,dec=Math.exp(-13.8*cd/Math.max(.1,p.t)),amt=p.a/100*1.5,fl=Math.pow(10,-p.r/10);let rv=0;const pr=[],pa=[];
      for(let i=0;i<C;i++){const P=Math.pow(10,lv[i]/10);if(i)rv=dec*Math.max(rv,Math.pow(10,lv[i-1]/10));pr.push([X(i),Y(10*Math.log10(Math.max(1e-12,rv)),top,72)]);pa.push([X(i),Y(10*Math.log10(Math.max(fl*P,P-amt*rv,1e-12)),top,72)])}
      line(pr,CDRP,1.1,[4,3]);line(pa,col,1.8)}
    else{const yt=Y(p.th,top,72),pa=lv.map((v,i)=>{const r=v>p.th?Math.min(p.r,(v-p.th)*.6):0;return[X(i),Y(v-r,top,72)]});g.fillStyle='rgba(255,143,107,.28)';for(let i=0;i<C;i++)if(lv[i]>p.th)g.fillRect(X(i)-W/C/2,pb[i][1],W/C+.5,pa[i][1]-pb[i][1]);
      line([[0,yt],[W,yt]],CDRP,1,[4,3]);line(pa,col,1.8);g.font='9.5px system-ui,sans-serif';g.fillStyle=CDRP;g.fillText(fmt(p.f,'Hz')+' and up',W-74,B-2)}}
  else if(k==='spec'){const C=A.cols,nb=A.nb,M=A.M,Wp=Math.round(W),Hp=Math.round(H),id=new ImageData(Math.max(1,Wp),Math.max(1,Hp)),L=cdrLut(col),fx=Math.log(A.pts[63]/CDRF0);
    for(let y=0;y<Hp;y++){const fr=CDRF0*Math.exp(fx*(1-y/Hp)),l=Math.log(fr/20)/Math.log(A.pts[63]/20)*63,j=clamp(Math.floor(l),0,62),u=clamp(l-j,0,1);for(let x=0;x<Wp;x++){const i=Math.min(C-1,Math.floor(x/Wp*C)),db=M[i*nb+j]*(1-u)+M[i*nb+j+1]*u,v=clamp(Math.round((db+90)/90*255),0,255)*3,o=4*(y*Wp+x);id.data[o]=L[v];id.data[o+1]=L[v+1];id.data[o+2]=L[v+2];id.data[o+3]=255}}
    cv.width=Wp;cv.height=Hp;g.setTransform(1,0,0,1,0,0);g.putImageData(id,0,0);
    const bx=b=>(b-c.off)/c.len*W,hy=hz=>(1-Math.log(Math.max(CDRF0,hz)/CDRF0)/fx)*H;for(const e of(s.edits||[])){const b=cdrBB(e);g.strokeStyle=e.on===false?'rgba(255,255,255,.3)':CDRCOL[e.op]||'#fff';g.lineWidth=1;g.strokeRect(bx(b.t0)+.5,hy(b.f1)+.5,Math.max(2,bx(b.t1)-bx(b.t0)),Math.max(2,hy(b.f0)-hy(b.f1)))}}
  if(k!=='spec')title()}
fxin.addEventListener('dblclick',e=>{const cv=e.target.closest&&e.target.closest('.cdrcv[data-k="spec"]');if(cv&&CDV.shown)cdrOpen(CDV.shown)});
/* ---------- clicks in the dock ---------- */
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-cdr]');if(!b||!CDV.shown||!fxin.contains(b))return;const F=findClip(CDV.shown);if(!F)return;const c=F.c,a=b.dataset.cdr,dv=b.closest('[data-k]'),k=dv&&dv.dataset.k,s=cdrSpE(c);
  if(a==='spec'){cdrOpen(c.id);return}
  if(a.startsWith('add:')){const q=a.slice(4),D=CDRDEV.find(x=>x[0]===q);if(!D)return;pushUndo();s.rp[q]={on:true,p:Object.assign({},D[3])};changed(false);renderFx();return}
  if(a==='eclr'){pushUndo();s.edits=[];CDR.selE=-1;changed(false);renderFx();cdrWinAll();return}
  if(a.startsWith('eab:')){pushUndo();s.eab=a==='eab:1'||undefined;if(!s.eab)delete s.eab;changed(false);renderFx();cdrWinBar();return}
  const R=k&&s.rp[k];if(!R)return;if(a==='learn'){cdrLearn(c,k);return}
  pushUndo();R.p=R.p||{};
  if(a==='pw'){if(R.on===false)delete R.on;else R.on=false}else if(a==='rm')delete s.rp[k];else if(a.startsWith('ab:')){if(a==='ab:1')R.ab=1;else delete R.ab}
  else if(a.startsWith('hf:'))R.p.f=+a.slice(3);else if(a==='dl'){if(R.p.dl)delete R.p.dl;else R.p.dl=1}else if(a==='auto'){delete R.p.np;delete R.p.nps}
  changed(false);renderFx()});
fxin.addEventListener('change',e=>{const sl=e.target.closest&&e.target.closest('[data-cdrpre]');if(!sl||!CDV.shown)return;const F=findClip(CDV.shown);if(!F)return;const k=sl.dataset.cdrpre,D=CDRDEV.find(x=>x[0]===k),P=D&&D[4][+sl.value];if(!P)return;
  const R=cdrSpE(F.c).rp[k];if(!R)return;pushUndo();const keep=R.p&&R.p.np?{np:R.p.np,nps:R.p.nps}:{};R.p=Object.assign({},D[3],P[1],keep);changed(false);renderFx()});
/* Learn noise: the selection in the spectral editor, or the quietest half second of the clip */
async function cdrLearn(c,k){const B=cdvBase(c);if(!B||!(B.full>0))return;let b0,b1,src;const S0=CDR.wc===c.id&&(CDR.sel||(cdrSpE(c).edits[CDR.selE]));
  if(S0){const bb=cdrBB(S0);b0=bb.t0;b1=bb.t1;src='your selection'}
  else{const A=cdrAn(c);if(!A){toast('Still listening to the clip, try again in a moment.');return}const cd=A.dur/A.cols,w=Math.max(1,Math.round(.5/cd)),T=[];for(let i=0;i<A.cols;i++){let s=0;for(let j=0;j<A.nb;j++)s+=Math.pow(10,A.M[i*A.nb+j]/10);T.push(s)}
    let best=1e30,bi=0;for(let i=0;i+w<=A.cols;i++){let s=0;for(let j=i;j<i+w;j++)s+=T[j];if(s<best){best=s;bi=i}}const bps=A.sr/A.spb;b0=c.off+bi*cd*bps;b1=b0+w*cd*bps;src='the quietest part'}
  const R=cdrSlice(B,b0,b1);if(R.chs[0].length<2048){toast('Select at least a twentieth of a second of noise.');return}
  try{const d=await cdrCall('learn',R.chs,{sr:R.sr});const D=cdrSpE(c).rp[k];if(!D)return;pushUndo();D.p=D.p||{};D.p.np=d.out;D.p.nps=src;changed(false);renderFx();toast('Noise print learned from '+src+'.')}catch(e){toast('Could not learn the noise: '+(e&&e.message||e))}}
/* ---------- the spectral editor window ---------- */
function cdrBB(e){if(e.k==='box')return{t0:Math.min(e.t0,e.t1),t1:Math.max(e.t0,e.t1),f0:Math.min(e.f0,e.f1),f1:Math.max(e.f0,e.f1)};
  if(e.k==='harm')return{t0:Math.min(e.t0,e.t1),t1:Math.max(e.t0,e.t1),f0:e.f*Math.pow(2,-e.w/12),f1:e.f*e.n*Math.pow(2,e.w/12)};
  const P=e.pts||[[0,100]],r=e.k==='brush'?e.rt||0:0,q=e.k==='brush'?Math.pow(2,e.rf||0):1;return{t0:Math.min(...P.map(p=>p[0]))-r,t1:Math.max(...P.map(p=>p[0]))+r,f0:Math.min(...P.map(p=>p[1]))/q,f1:Math.max(...P.map(p=>p[1]))*q}}
function cdrOpName(e){return e.op==='heal'?'Heal':e.op==='erase'?'Erase':'Attenuate −'+Math.abs(e.db??12)+' dB'}
function cdrHz(v){return v>=1000?(v/1000).toFixed(v>=10000?0:1).replace(/\.0$/,'')+'k':String(Math.round(v))}
function cdrWhere(c,e){const b=cdrBB(e),sb=c.start+(b.t0-c.off);let bar;try{const q=mdBarF(Math.max(0,sb));bar=(Math.floor(q)+1)+'.'+(Math.floor((q%1)*4+1e-6)+1)}catch(_){bar=(sb/4+1).toFixed(1)}
  return'bar '+bar+' · '+cdrHz(b.f0)+'–'+cdrHz(b.f1)+' Hz · '+({box:'box',lasso:'lasso',brush:'brush',harm:'harmonics'}[e.k]||e.k)}
function cdrMap(c){const G=cdrGeo(),v=srcView(c),sr=v&&v.buf?v.buf.sampleRate:44100,fmax=Math.min(20000,sr/2),lr=Math.log(fmax/CDRF0),ppb=G.pw/c.len,ppo=G.ph/Math.log2(fmax/CDRF0);
  return{...G,fmax,sr,ppb,ppo,bx:b=>G.x0+(b-c.off)*ppb,xb:x=>c.off+(x-G.x0)/ppb,hy:hz=>G.y0+G.ph*(1-Math.log(Math.max(CDRF0,hz)/CDRF0)/lr),yh:y=>CDRF0*Math.exp(lr*(1-(y-G.y0)/G.ph))}}
function cdrGeo(){const st=CDR.win&&CDR.win.querySelector('.cdrst'),W=st?st.clientWidth:600,H=st?st.clientHeight:300;return{W,H,x0:46,y0:24,pw:Math.max(10,W-52),ph:Math.max(10,H-24-72),wy:H-66}}
/* the spectral editor lives in the piano roll window (Ilja's design pick, 13 Dec): View Wave | Notes | Spectrum. The piano roll's own
   frame (#pr, its float / full modes and its close button) holds our panel .cdrprv while it shows an audio clip; PR.open stays false,
   so the piano roll's drawing never runs under it. */
function cdrIsOpen(){return !!(CDR.win&&!CDR.win.hidden&&CDR.wc)}
function cdrOpen(id){const F=findClip(id);if(!F||F.c.notes||!cdrOn())return;const el=$('#pr');if(!el)return;if(PR.open)closePR();
  CDR.wc=id;CDR.sel=null;CDR.selE=-1;CDR.tool=['box','lasso','brush','harm'].includes(UI.cdrTool)?UI.cdrTool:'box';CDR.view='spec';
  let w=el.querySelector(':scope>.cdrprv');if(!w){w=document.createElement('div');w.className='cdrprv';w.tabIndex=-1;w.innerHTML='<div class="cdrw"><div class="cdrbar"></div><div class="cdrmain"><div class="cdrst"><canvas class="cdrimg"></canvas><canvas class="cdrov"></canvas><div class="cdrpill" hidden></div></div><div class="cdrlist"></div></div></div>';el.appendChild(w);cdrWinWire(w)}
  w.hidden=false;CDR.win=w;el.classList.add('open','cdrsp');try{prMode(UI.prMode==='full'?'full':'float')}catch(e){}
  CDR.spd=null;CDR.spk='';CDR.geo='';cdrWinAll();setTimeout(()=>{CDR.geo='';cdrWinFit()},260);if(CDV.shown===id)renderFx()}
function cdrPrOff(){const el=$('#pr');if(el)el.classList.remove('cdrsp');if(CDR.win)CDR.win.hidden=true;const was=CDR.wc;CDR.wc=null;CDR.sel=null;CDR.selE=-1;CDR.spd=null;CDR.spk='';CDR.drag=null;if(was&&CDV.shown)renderFx()}
{const _c=closePR;closePR=function(){const r=_c.apply(this,arguments);try{cdrPrOff()}catch(e){}return r}}
{const _o=openPR;openPR=function(){try{if(CDR.wc){const el=$('#pr');if(el)el.classList.remove('cdrsp');if(CDR.win)CDR.win.hidden=true;CDR.wc=null;CDR.sel=null}}catch(e){}return _o.apply(this,arguments)}}
function cdrWinAll(){if(!CDR.win||CDR.win.hidden)return;cdrWinBar();cdrWinList();cdrWinFit();cdrOv()}
function cdrWinBar(){const w=CDR.win,F=w&&!w.hidden&&CDR.wc&&findClip(CDR.wc);if(!F)return;const s=cdrSp(F.c)||{},T=CDR.tool,has=(!!CDR.sel||CDR.selE>=0)&&CDR.view!=='wave',wv=CDR.view==='wave',np=typeof cpeWin==='function'&&cdrOn();
  const b=(a,l,on,tip,dis)=>`<button class="cdrb${on?' on':''}" data-cdrw="${a}"${tip?` title="${tip}"`:''}${dis?' disabled':''}>${l}</button>`;
  w.querySelector('.cdrbar').innerHTML=`<div class="cdrg"><i>VIEW</i>${b('v:wave','Wave',wv,'The clip’s waveform')}${b('v:notes','Notes',0,np?'The clip’s notes in the Pitch Editor':'Notes of audio clips: the Pitch Editor',!np)}${b('v:spec','Spectrum',!wv,'The clip’s frequencies: select and paint sounds out')}</div><div class="cdrg"><i>SELECT</i>${b('t:box','▭ Box',T==='box'&&!wv,'Drag a box around a sound',wv)}${b('t:lasso','◌ Lasso',T==='lasso'&&!wv,'Draw around a sound',wv)}${b('t:brush','✎ Brush',T==='brush'&&!wv,'Paint over a sound',wv)}${b('t:harm','≋ Harmonics',T==='harm'&&!wv,'Drag along a tone: picks the tone and its overtones',wv)}</div>`
    +`<div class="cdrg"><i>DO</i>${b('do:att','Attenuate',0,'Turn the selection down',!has)}${b('do:erase','Erase',0,'Take the selection out',!has)}${b('do:heal','Heal',0,'Fill the selection from the sound around it',!has)}<select class="cdrdb" data-cdrw="db" title="How far Attenuate turns down">${[6,12,18,24,36].map(v=>`<option value="${v}"${CDR.db===v?' selected':''}>−${v} dB</option>`).join('')}</select></div>`
    +`<div class="cdrg"><i>SHOW</i><label class="cdrdet" title="Higher detail: sharper tones, softer hits">Detail <select data-cdrw="n">${[1024,2048,4096].map(v=>`<option${cdrN(F.c)===v?' selected':''}>${v}</option>`).join('')}</select></label><span class="cdrab">${b('eab:1','Before',!!s.eab,'See and hear the clip without the edits')}${b('eab:0','After',!s.eab)}</span></div><em class="cdrst2"></em>`;
  const ti=$('#prTitle');if(ti)ti.textContent=F.t.name+' · '+(F.c.name||'Audio clip');cdrWinStatus()}
function cdrWinStatus(){const w=CDR.win,F=w&&CDR.wc&&findClip(CDR.wc);if(!F)return;const e=w.querySelector('.cdrst2');if(e)e.textContent=cdvBusy(F.c)?'rendering…':CDR.spBusy?'drawing…':''}
function cdrWinList(){const w=CDR.win,F=w&&!w.hidden&&CDR.wc&&findClip(CDR.wc);if(!F)return;const s=cdrSp(F.c)||{},E=s.edits||[];CDR.lsig=JSON.stringify(E)+(s.eab?1:0);
  w.querySelector('.cdrlist').innerHTML=`<div class="cdrlh">EDITS · KEPT AS SHAPES</div>${E.map((e,i)=>`<div class="cdrcard${i===CDR.selE?' sel':''}${e.on===false?' off':''}" data-cdri="${i}" style="--k:${CDRCOL[e.op]||'#fff'}"><b>${esc(cdrOpName(e))}</b><span>${esc(cdrWhere(F.c,e))}</span><button class="cdreye" data-cdrw="eon" title="Switch on / off"></button><button class="cdrdel" data-cdrw="edel" title="Delete">✕</button></div>`).join('')||'<p class="cdvnote">No edits yet. Select a sound in the picture, then Heal, Attenuate or Erase.</p>'}<p class="cdrfoot">Every edit stays a shape: switch it off, move it, or delete it any time.</p>`}
/* after a render (or undo): new picture, list and shapes when they changed */
function cdrWinVer(){const w=CDR.win;if(!w||w.hidden||!CDR.wc)return;const F=findClip(CDR.wc);if(!F||F.c.notes){closePR();return}const s=cdrSp(F.c)||{};
  if(JSON.stringify(s.edits||[])+(s.eab?1:0)!==CDR.lsig){if(CDR.selE>=(s.edits||[]).length)CDR.selE=-1;cdrWinList();cdrWinBar();cdrOv()}cdrSpecReq();cdrWinStatus()}
function cdrWinFit(){const w=CDR.win;if(!w||w.hidden)return;const G=cdrGeo(),k=G.W+'x'+G.H;if(k===CDR.geo)return;CDR.geo=k;const dpr=Math.min(2,(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1));
  for(const cv of w.querySelectorAll('.cdrst canvas')){cv.width=Math.round(G.W*dpr);cv.height=Math.round(G.H*dpr)}cdrImg();cdrOv();cdrSpecReq()}
function cdrSpecReq(){const F=CDR.wc&&findClip(CDR.wc);if(!F)return;const c=F.c,v=srcView(c);if(!v||!(v.full>0))return;const G=cdrGeo(),dpr=Math.min(2,(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1)),Wc=Math.min(2400,Math.round(G.pw*dpr)),Hc=Math.min(1200,Math.round(G.ph*dpr)),n=cdrN(c);
  const k=[cdvBid(v.buf),c.off,c.len,Wc,Hc,n].join('|');if(k===CDR.spk)return;if(CDR.spBusy){CDR.spWant=1;return}CDR.spBusy=true;cdrWinStatus();const R=cdrSlice(v,c.off,c.off+c.len);
  if(R.chs[0].length<64){CDR.spBusy=false;return}
  cdrCall('spec',R.chs,{sr:R.sr,n,W:Wc,H:Hc,fmin:CDRF0}).then(d=>{CDR.spBusy=false;CDR.spk=k;CDR.spd={u8:d.out,W:Wc,H:Hc,c:c.id,dpr};cdrImg();cdrWinStatus();if(CDR.spWant){CDR.spWant=0;cdrSpecReq()}})
    .catch(e=>{CDR.spBusy=false;CDR.spk=k;cdrWinStatus();console.warn('task CDR spectrum',e)})}
/* the picture layer: frequency axis, bar ruler, the spectrogram (one bitmap per render) and the wave strip */
function cdrImg(){const w=CDR.win;if(!w||w.hidden)return;const F=findClip(CDR.wc);if(!F)return;const c=F.c,cv=w.querySelector('.cdrimg'),M=cdrMap(c),dpr=cv.width/Math.max(1,M.W),g=cv.getContext('2d');g.setTransform(1,0,0,1,0,0);g.clearRect(0,0,cv.width,cv.height);
  const D=CDR.view==='wave'?null:CDR.spd;if(D&&D.c===c.id){const id=new ImageData(D.W,D.H),L=cdrLut(F.t.color||'#f0c060'),u=D.u8,o=id.data;for(let i=0;i<u.length;i++){const q=u[i]*3,j=4*i;o[j]=L[q];o[j+1]=L[q+1];o[j+2]=L[q+2];o[j+3]=255}g.putImageData(id,Math.round(M.x0*dpr),Math.round(M.y0*dpr))}
  g.setTransform(dpr,0,0,dpr,0,0);if(CDR.view==='wave'){cdrBigWave(g,M,c,F.t.color||'#f0c060');cdrRuler(g,M,c);return}if(!D||D.c!==c.id){g.fillStyle='#06070c';g.fillRect(M.x0,M.y0,M.pw,M.ph);g.fillStyle='rgba(255,255,255,.4)';g.font='12px system-ui,sans-serif';g.fillText('Drawing the frequencies…',M.x0+12,M.y0+22)}
  g.font='10px system-ui,sans-serif';g.textAlign='right';for(const hz of[50,100,200,500,1000,2000,5000,10000]){if(hz>M.fmax)break;const y=M.hy(hz);g.fillStyle='rgba(255,255,255,.07)';g.fillRect(M.x0,Math.round(y),M.pw,1);g.fillStyle='rgba(255,255,255,.5)';g.fillText(cdrHz(hz),M.x0-6,y+3)}
  g.textAlign='left';cdrRuler(g,M,c);
  const V=srcView(c);if(V&&V.peaks&&V.full>0){const P=V.peaks,N=P.length/2,k0=c.off/V.full*N,k1=(c.off+c.len)/V.full*N,m=M.wy+30;g.fillStyle=F.t.color||'#f0c060';g.globalAlpha=.85;
    for(let x=0;x<M.pw;x++){const a=Math.floor(k0+(k1-k0)*x/M.pw),b=Math.max(a+1,Math.floor(k0+(k1-k0)*(x+1)/M.pw));let mx=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++)mx=Math.max(mx,-P[2*q],P[2*q+1]);const h=Math.min(29,mx*29*Math.pow(10,(c.gain||0)/20));g.fillRect(M.x0+x,m-h,1,Math.max(1,2*h))}g.globalAlpha=1}}
function cdrRuler(g,M,c){g.font='10px system-ui,sans-serif';g.textAlign='left';const ppb=M.ppb,ev=Math.max(1,Math.pow(2,Math.ceil(Math.log2(Math.max(1,46/ppb)))));for(let b=Math.ceil(c.off-1e-6);b<=c.off+c.len+1e-6;b++){const x=M.bx(b);if(x>M.x0+M.pw+1)break;const sb=c.start+(b-c.off);let q;try{q=mdBarF(Math.max(0,sb))}catch(_){q=sb/4}
    const bar=Math.abs(q-Math.round(q))<1e-4;g.fillStyle=bar?'rgba(255,255,255,.35)':'rgba(255,255,255,.14)';g.fillRect(Math.round(x),M.y0-(bar?9:5),1,bar?9:5);if(bar&&(Math.round(sb)%Math.max(4,ev)===0||ev<=4)){g.fillStyle='rgba(255,255,255,.6)';g.fillText(String(Math.round(q)+1),x+3,M.y0-11)}}}
/* Wave view: the clip's waveform over the whole picture (drawn once, like the spectrum) */
function cdrBigWave(g,M,c,col){g.fillStyle='#0a0c13';g.fillRect(M.x0,M.y0,M.pw,M.ph+70);const V=srcView(c);if(!V||!V.peaks||!(V.full>0))return;const P=V.peaks,N=P.length/2,k0=c.off/V.full*N,k1=(c.off+c.len)/V.full*N,m=M.y0+(M.ph+60)/2,hh=(M.ph+60)/2-6,ga=Math.pow(10,(c.gain||0)/20);
  g.fillStyle='rgba(255,255,255,.08)';g.fillRect(M.x0,Math.round(m),M.pw,1);g.fillStyle=col;for(let x=0;x<M.pw;x++){const a=Math.floor(k0+(k1-k0)*x/M.pw),b=Math.max(a+1,Math.floor(k0+(k1-k0)*(x+1)/M.pw));let mn=0,mx=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++){if(P[2*q]<mn)mn=P[2*q];if(P[2*q+1]>mx)mx=P[2*q+1]}g.fillRect(M.x0+x,m-Math.min(hh,mx*hh*ga),1,Math.max(1,Math.min(hh,mx*hh*ga)+Math.min(hh,-mn*hh*ga)))}}
/* the shapes layer: edits (op colours), the selection (white dashed), harmonics (blue dashed); redrawn on pointer moves only */
function cdrPath(g,e,M){g.beginPath();if(e.k==='box'){const b=cdrBB(e);g.rect(M.bx(b.t0),M.hy(b.f1),M.bx(b.t1)-M.bx(b.t0),M.hy(b.f0)-M.hy(b.f1))}
  else if(e.k==='harm'){const t0=Math.min(e.t0,e.t1),t1=Math.max(e.t0,e.t1);for(let i=1;i<=e.n;i++){const f=e.f*i;if(f>M.fmax)break;const ya=M.hy(f*Math.pow(2,e.w/12)),yb=M.hy(f*Math.pow(2,-e.w/12));g.rect(M.bx(t0),ya,M.bx(t1)-M.bx(t0),Math.max(2,yb-ya))}}
  else if(e.k==='lasso'){(e.pts||[]).forEach((p,i)=>i?g.lineTo(M.bx(p[0]),M.hy(p[1])):g.moveTo(M.bx(p[0]),M.hy(p[1])));g.closePath()}
  else for(const p of e.pts||[]){const x=M.bx(p[0]),y=M.hy(p[1]);g.moveTo(x+(e.rt||0)*M.ppb,y);g.ellipse(x,y,Math.max(1,(e.rt||0)*M.ppb),Math.max(1,(e.rf||0)*M.ppo),0,0,7)}}
function cdrOv(){const w=CDR.win;if(!w||w.hidden)return;const F=findClip(CDR.wc);if(!F)return;const c=F.c,cv=w.querySelector('.cdrov'),M=cdrMap(c),dpr=cv.width/Math.max(1,M.W),g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,M.W,M.H);
  const s=cdrSp(c)||{},E=s.edits||[];if(CDR.view==='wave'){for(const e of E){const b=cdrBB(e);g.fillStyle=(CDRCOL[e.op]||'#fff')+(e.on===false?'14':'30');g.fillRect(M.bx(b.t0),M.y0,M.bx(b.t1)-M.bx(b.t0),M.ph+60)}cdrPill(M);return}g.save();g.beginPath();g.rect(M.x0,M.y0,M.pw,M.ph);g.clip();g.font='600 10px system-ui,sans-serif';
  E.forEach((e,i)=>{const sel=i===CDR.selE,k=CDRCOL[e.op]||'#fff';g.globalAlpha=e.on===false?.35:1;cdrPath(g,e,M);if(e.k==='brush'){g.fillStyle=sel?'rgba(255,255,255,.22)':k+'40';g.fill()}
    g.strokeStyle=sel?'#fff':k;g.lineWidth=sel?1.5:1;g.setLineDash(e.op==='att'&&!sel?[4,3]:[]);if(e.k!=='brush')g.stroke();g.setLineDash([]);
    const b=cdrBB(e),x=M.bx(b.t0),y=Math.max(M.y0+12,M.hy(b.f1)-4),t=e.op==='heal'?'healed':e.op==='erase'?'erased':'−'+Math.abs(e.db??12)+' dB';g.fillStyle='rgba(10,12,19,.75)';g.fillRect(x,y-11,g.measureText(t).width+8,14);g.fillStyle=sel?'#fff':k;g.fillText(t,x+4,y)});
  g.globalAlpha=1;const S0=CDR.sel;if(S0){cdrPath(g,S0,M);if(S0.k==='harm'){g.strokeStyle='#63ccff';g.setLineDash([4,3]);g.lineWidth=1.2;g.stroke()}else{g.fillStyle='rgba(255,255,255,.1)';g.fill();if(S0.k!=='brush'){g.strokeStyle='#fff';g.setLineDash([5,4]);g.lineWidth=1.5;g.stroke()}}g.setLineDash([])}
  g.restore();cdrPill(M)}
function cdrPill(M){const w=CDR.win,el=w.querySelector('.cdrpill'),F=findClip(CDR.wc),s=F&&cdrSp(F.c),E=CDR.selE>=0&&s?s.edits[CDR.selE]:null,S0=CDR.sel||E;if(!S0||CDR.drag||CDR.view==='wave'){el.hidden=true;return}
  const op=E?E.op:'';el.innerHTML=`<button data-cdrw="do:heal" class="${op==='heal'?'on':''}">Heal</button><button data-cdrw="do:att" class="${op==='att'?'on':''}">Attenuate −${E&&E.op==='att'?Math.abs(E.db??12):CDR.db} dB</button><button data-cdrw="do:erase" class="${op==='erase'?'on':''}">Erase</button><i></i><button data-cdrw="listen" title="Play this part of the clip">Listen ▶</button>${E?`<i></i><button data-cdrw="eon">${E.on===false?'Switch on':'Switch off'}</button><button data-cdrw="edel">Delete</button>`:''}`;el.hidden=false;
  const b=cdrBB(S0),cx=(M.bx(b.t0)+M.bx(b.t1))/2,pw=el.offsetWidth||300;let y=Math.min(M.hy(b.f0),M.y0+M.ph)+8;if(y+34>M.y0+M.ph)y=Math.max(M.y0+2,M.hy(b.f1)-40);el.style.left=clamp(cx-pw/2,M.x0,M.x0+M.pw-pw)+'px';el.style.top=y+'px'}
function cdrHit(E,b,hz,M){for(let i=E.length-1;i>=0;i--){const e=E[i],B=cdrBB(e),tol=4/M.ppb;if(b<B.t0-tol||b>B.t1+tol||hz<B.f0*.97||hz>B.f1*1.03)continue;if(e.k!=='harm')return i;for(let h=1;h<=e.n;h++)if(Math.abs(12*Math.log2(hz/(e.f*h)))<=e.w+.3)return i}return-1}
function cdrShift(E,o,db,dl){const q=Math.pow(2,dl);if(E.k==='box'){E.t0=o.t0+db;E.t1=o.t1+db;E.f0=o.f0*q;E.f1=o.f1*q}else if(E.k==='harm'){E.t0=o.t0+db;E.t1=o.t1+db;E.f=o.f*q}else E.pts=o.pts.map(p=>[p[0]+db,p[1]*q])}
function cdrRound(e){const r=(v,d)=>Math.round(v*d)/d;for(const k of['t0','t1','rt'])if(e[k]!=null)e[k]=r(e[k],1e4);for(const k of['f0','f1','f'])if(e[k]!=null)e[k]=r(e[k],10);if(e.rf!=null)e.rf=r(e.rf,1e3);if(e.pts)e.pts=e.pts.map(p=>[r(p[0],1e4),r(p[1],10)]);return e}
/* Harmonics: the strongest row within a semitone of the click in the picture */
function cdrPeak(M,x,y){const D=CDR.spd;let hz=M.yh(y);if(!D)return hz;const sx=D.W/M.pw,sy=D.H/M.ph,cx=Math.round((x-M.x0)*sx),cy=Math.round((y-M.y0)*sy),r=Math.max(2,Math.round(M.ppo/12*sy));let best=-1,by=cy;
  for(let yy=Math.max(0,cy-r);yy<=Math.min(D.H-1,cy+r);yy++){let s=0;for(let xx=Math.max(0,cx-3);xx<=Math.min(D.W-1,cx+3);xx++)s+=D.u8[yy*D.W+xx];if(s>best){best=s;by=yy}}return M.yh(M.y0+by/sy)}
function cdrDo(op){const F=findClip(CDR.wc);if(!F)return;const s=cdrSpE(F.c),E=s.edits[CDR.selE];pushUndo();
  if(E){E.op=op;if(op==='att')E.db=CDR.db;else delete E.db}
  else if(CDR.sel){const N=cdrRound(Object.assign({id:'e'+Date.now().toString(36)+Math.floor(Math.random()*1296).toString(36),on:true,op},JSON.parse(JSON.stringify(CDR.sel))));if(op==='att')N.db=CDR.db;s.edits.push(N);CDR.sel=null;CDR.selE=s.edits.length-1}
  else{UNDO.pop();return}
  delete s.eab;changed(false);cdrWinBar();cdrWinList();cdrOv();if(CDV.shown===F.c.id)renderFx()}
function cdrListen(){const F=findClip(CDR.wc);if(!F)return;const c=F.c,s=cdrSp(c)||{},e=CDR.sel||(s.edits||[])[CDR.selE];if(!e)return;const b=cdrBB(e),v=srcView(c);if(!v||!v.buf)return;ensureCtx();try{CDR.src&&CDR.src.stop()}catch(_){}
  const spb=v.buf.length/v.full,sr=v.buf.sampleRate,t0=clamp(b.t0*spb/sr,0,v.buf.duration),t1=clamp(b.t1*spb/sr,t0+.05,v.buf.duration),src=ctx.createBufferSource(),hp=ctx.createBiquadFilter(),lp=ctx.createBiquadFilter(),gn=ctx.createGain();
  src.buffer=v.buf;hp.type='highpass';hp.frequency.value=clamp(b.f0,10,sr/2-200);lp.type='lowpass';lp.frequency.value=clamp(b.f1,40,sr/2-100);gn.gain.value=Math.pow(10,(c.gain||0)/20);src.connect(hp);hp.connect(lp);lp.connect(gn);gn.connect(ctx.destination);
  try{ctx.resume()}catch(_){}src.start(0,t0,t1-t0);CDR.src=src}
function cdrWinWire(w){const ov=w.querySelector('.cdrov'),st=w.querySelector('.cdrst');
  ov.addEventListener('pointerdown',e=>{if(e.button!==0||CDR.view==='wave')return;const F=findClip(CDR.wc);if(!F)return;const c=F.c,M=cdrMap(c),x=e.offsetX,y=e.offsetY;if(x<M.x0||x>M.x0+M.pw||y<M.y0||y>M.y0+M.ph)return;
    e.preventDefault();try{CDR.win.focus({preventScroll:true})}catch(_){}try{ov.setPointerCapture(e.pointerId)}catch(_){}const s=cdrSpE(c),b=M.xb(x),hz=M.yh(y),hi=CDR.tool!=='brush'&&!e.shiftKey?cdrHit(s.edits,b,hz,M):-1;
    if(hi>=0){CDR.selE=hi;CDR.sel=null;const E=s.edits[hi],o=JSON.parse(JSON.stringify(E));let moved=false;pushUndo();
      CDR.drag={mv:ev=>{if(!moved&&Math.abs(ev.offsetX-x)+Math.abs(ev.offsetY-y)<=3)return;moved=true;cdrShift(E,o,M.xb(ev.offsetX)-b,Math.log2(M.yh(ev.offsetY)/hz));cdrOv()},
        up:()=>{if(moved){cdrRound(E);changed(false)}else UNDO.pop();cdrWinBar();cdrWinList();cdrOv()}}}
    else{CDR.selE=-1;const T=CDR.tool;let S0;if(T==='box')S0={k:'box',t0:b,t1:b,f0:hz,f1:hz};else if(T==='lasso')S0={k:'lasso',pts:[[b,hz]]};else if(T==='brush')S0={k:'brush',pts:[[b,hz]],rt:10/M.ppb,rf:10/M.ppo};
      else{const f=cdrPeak(M,x,y);S0={k:'harm',t0:b,t1:b,f,n:Math.max(1,Math.min(16,Math.floor(M.fmax/f))),w:.4}}
      CDR.sel=S0;let lx=x,ly=y;
      CDR.drag={mv:ev=>{const X=clamp(ev.offsetX,M.x0,M.x0+M.pw),Y=clamp(ev.offsetY,M.y0,M.y0+M.ph),bb=M.xb(X),hh=M.yh(Y);if(S0.k==='box'){S0.t1=bb;S0.f1=hh}else if(S0.k==='harm')S0.t1=bb;else if(Math.hypot(X-lx,Y-ly)>=3){S0.pts.push([bb,hh]);lx=X;ly=Y}cdrOv()},
        up:()=>{const B=cdrBB(S0),wpx=(B.t1-B.t0)*M.ppb;let ok=true;if(S0.k==='box'){Object.assign(S0,B);ok=wpx>=3&&M.hy(B.f0)-M.hy(B.f1)>=3}else if(S0.k==='harm'){S0.t0=B.t0;S0.t1=B.t1;ok=wpx>=3}else if(S0.k==='lasso')ok=S0.pts.length>=3;if(!ok)CDR.sel=null;cdrWinBar();cdrWinList();cdrOv()}}}
    cdrOv()});
  ov.addEventListener('pointermove',e=>{if(CDR.drag)CDR.drag.mv(e)});
  const up=e=>{const D=CDR.drag;if(!D)return;CDR.drag=null;D.up(e)};ov.addEventListener('pointerup',up);ov.addEventListener('pointercancel',up);
  st.addEventListener('pointerover',()=>cdrWinFit());$('#pr').addEventListener('pointerup',()=>{if(cdrIsOpen())setTimeout(cdrWinFit,0)});
  w.addEventListener('click',e=>{const bt=e.target.closest&&e.target.closest('[data-cdrw],[data-cdri]');if(!bt||!w.contains(bt))return;const F=findClip(CDR.wc);if(!F)return;const s=cdrSpE(F.c),card=e.target.closest('[data-cdri]'),a=bt.dataset.cdrw;
    if(card)CDR.selE=+card.dataset.cdri;if(card)CDR.sel=null;if(!a){cdrWinList();cdrWinBar();cdrOv();return}
    if(a.startsWith('t:')){CDR.tool=a.slice(2);UI.cdrTool=CDR.tool;saveUI();cdrWinBar();return}
    if(a==='v:wave'||a==='v:spec'){CDR.view=a==='v:wave'?'wave':'spec';CDR.sel=null;cdrWinBar();cdrImg();cdrOv();return}
    if(a==='v:notes'){const id=CDR.wc;closePR();selC=id;UI.cdvDock='clip';renderFx();try{if(typeof cpeWin==='function'&&!CPE.win)cpeWin(true)}catch(_){}return}
    if(a.startsWith('do:')){cdrDo(a.slice(3));return}
    if(a.startsWith('eab:')){pushUndo();if(a==='eab:1')s.eab=true;else delete s.eab;changed(false);cdrWinBar();cdrWinList();if(CDV.shown===F.c.id)renderFx();return}
    if(a==='listen'){cdrListen();return}
    const E=s.edits[CDR.selE];if(!E)return;pushUndo();if(a==='eon'){if(E.on===false)E.on=true;else E.on=false}else if(a==='edel'){s.edits.splice(CDR.selE,1);CDR.selE=-1}
    changed(false);cdrWinBar();cdrWinList();cdrOv();if(CDV.shown===F.c.id)renderFx()});
  w.addEventListener('change',e=>{const sl=e.target.closest&&e.target.closest('select[data-cdrw]');if(!sl)return;const F=findClip(CDR.wc);if(!F)return;const s=cdrSpE(F.c);
    if(sl.dataset.cdrw==='db'){CDR.db=+sl.value;const E=s.edits[CDR.selE];if(E&&E.op==='att'){pushUndo();E.db=CDR.db;changed(false);cdrWinList()}cdrOv()}
    else if(sl.dataset.cdrw==='n'){pushUndo();s.n=+sl.value;changed(false);cdrSpecReq()}})}
/* Delete / Backspace removes the selected edit, Esc drops the selection (only while the window has the focus) */
document.addEventListener('keydown',e=>{const w=CDR.win;if(!w||w.hidden||!w.contains(document.activeElement)||/^(INPUT|SELECT|TEXTAREA)$/.test(document.activeElement.tagName))return;
  if(e.key==='Escape'){if(CDR.sel||CDR.selE>=0){CDR.sel=null;CDR.selE=-1;cdrWinBar();cdrWinList();cdrOv()}else closePR();e.preventDefault();e.stopImmediatePropagation();return}
  if((e.key==='Delete'||e.key==='Backspace')&&CDR.selE>=0){const F=findClip(CDR.wc);if(!F)return;const s=cdrSpE(F.c);if(!s.edits[CDR.selE])return;pushUndo();s.edits.splice(CDR.selE,1);CDR.selE=-1;changed(false);cdrWinBar();cdrWinList();cdrOv();if(CDV.shown===F.c.id)renderFx();e.preventDefault();e.stopImmediatePropagation()}},true);
{const st=document.createElement('style');st.textContent=`
#fxin .cdrdev{min-width:560px}#fxin .cdrpic{flex:0 0 220px}#fxin .cdrcv{width:220px;height:100%;min-height:130px;border-radius:8px;background:#0a0c13;display:block}#fxin .cdrdev.cdroff .devb{opacity:.45}
#fxin .cdrpw,#fxin .cdrrm{font:inherit;font-size:11px;background:transparent;border:0;color:inherit;opacity:.6;cursor:pointer;padding:0 5px}#fxin .cdrpw.on{opacity:1;color:var(--c)}#fxin .cdrrm{margin-left:auto}
.cdrab{display:inline-flex;border:1px solid rgba(255,255,255,.14);border-radius:7px;overflow:hidden}.cdrab button{font:inherit;font-size:11px;padding:2px 9px;border:0;border-radius:0;background:transparent;color:inherit;opacity:.65;cursor:pointer}.cdrab button.on{opacity:1;background:#63ccff;color:#04121c}
#fxin .cdrro{font-size:11.5px;opacity:.75}#fxin .cdrro b{font-variant-numeric:tabular-nums}#fxin .tdbtn.cdrwarn{background:rgba(255,143,107,.25);border-color:#ff8f6b}
#fxin .cdradd{min-width:190px;max-width:230px}#fxin .cdrbtns{display:flex;flex-direction:column;gap:5px;padding:6px 10px}#fxin .cdrbtns .tdbtn{text-align:left}#fxin .cdrspb{margin-top:4px;border-color:#63ccff}
#pr>.cdrprv{grid-row:2;grid-column:1/-1;display:flex;min-height:0;min-width:0;outline:0}#pr>.cdrprv[hidden]{display:none}#pr.cdrsp>.cv,#pr.cdrsp>#prDiv{display:none!important}#pr.cdrsp .prbar>:not(#prTitle):not(.sp):not(.prwin){display:none!important}
.cdrprv .cdrw{display:flex;flex-direction:column;flex:1 1 auto;min-height:0;min-width:0;background:#0b0d14}
.cdrprv .cdrbar{display:flex;gap:16px;align-items:flex-end;padding:6px 10px;flex-wrap:wrap}.cdrprv .cdrg{display:flex;gap:4px;align-items:center;position:relative;padding-top:13px}.cdrprv .cdrg>i{position:absolute;top:0;left:2px;font-style:normal;font-size:9px;letter-spacing:.08em;color:#63ccff;opacity:.85}
.cdrprv .cdrb{font:inherit;font-size:12px;padding:3px 10px;border-radius:7px;border:1px solid rgba(255,255,255,.12);background:rgba(255,255,255,.05);color:inherit;cursor:pointer}.cdrprv .cdrb.on{background:#04121c;border-color:#63ccff;color:#cfeeff}.cdrprv .cdrb:disabled{opacity:.35;cursor:default}
.cdrprv .cdrab .cdrb{border:0;border-radius:0}.cdrprv .cdrab .cdrb.on{background:#63ccff;color:#04121c}.cdrprv select{font:inherit;font-size:12px}.cdrprv .cdrdet{font-size:11px;opacity:.85;display:flex;gap:4px;align-items:center}.cdrprv .cdrst2{margin-left:auto;font-style:normal;font-size:11px;opacity:.6}
.cdrprv .cdrmain{flex:1 1 auto;display:flex;min-height:0}.cdrprv .cdrst{position:relative;flex:1 1 auto;min-width:0}.cdrprv .cdrst canvas{position:absolute;inset:0;width:100%;height:100%;display:block}.cdrprv .cdrov{cursor:crosshair;touch-action:none}
.cdrprv .cdrlist{flex:0 0 210px;border-left:1px solid rgba(255,255,255,.08);padding:8px;overflow:auto;display:flex;flex-direction:column;gap:6px}.cdrprv .cdrlh{font-size:10px;letter-spacing:.06em;opacity:.6}
.cdrprv .cdrcard{position:relative;display:flex;flex-direction:column;justify-content:center;min-height:40px;padding:4px 44px 4px 13px;border-radius:8px;background:rgba(255,255,255,.05);cursor:pointer;box-sizing:border-box}
.cdrprv .cdrcard::before{content:'';position:absolute;left:5px;top:7px;bottom:7px;width:3px;border-radius:2px;background:var(--k)}.cdrprv .cdrcard b{font-size:12px}.cdrprv .cdrcard span{font-size:10.5px;opacity:.6}.cdrprv .cdrcard.sel{outline:1px solid rgba(255,255,255,.7)}.cdrprv .cdrcard.off{opacity:.45}
.cdrprv .cdrcard button{position:absolute;top:50%;translate:0 -50%;background:transparent;border:0;color:inherit;cursor:pointer;font-size:11px;opacity:.75}.cdrprv .cdreye{right:26px;width:10px;height:10px;min-width:0;min-height:0;box-sizing:border-box;border-radius:50%;background:#fff!important;padding:0!important}.cdrprv .cdrcard.off .cdreye{background:transparent!important;outline:1px solid #fff}.cdrprv .cdrdel{right:6px}
.cdrprv .cdrfoot{font-size:10.5px;opacity:.5;margin-top:6px}
.cdrprv .cdrpill{position:absolute;display:flex;gap:2px;align-items:center;height:32px;padding:0 5px;border-radius:16px;background:#1a1f30;border:1px solid rgba(255,255,255,.14);white-space:nowrap;box-sizing:border-box}.cdrprv .cdrpill[hidden]{display:none}
.cdrprv .cdrpill button{font:inherit;font-size:11.5px;height:22px;padding:0 9px;border-radius:11px;border:0;background:transparent;color:inherit;cursor:pointer}.cdrprv .cdrpill button.on{background:rgba(255,211,90,.22);outline:1px solid rgba(255,211,90,.7);outline-offset:-1px;color:#ffe39a}.cdrprv .cdrpill i{width:1px;height:16px;background:rgba(255,255,255,.18)}`;document.head.appendChild(st)}
/* ===== end of task CDR ===== */
