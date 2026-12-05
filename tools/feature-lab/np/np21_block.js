/* v0.000 (task NP 21, lane V): the frames of user devices (XT-EX4), script devices (XT-EX6) and script instruments (XT-EX10)
   read 421Brain. Their displays showed what their web worklets say (the safety stage, the script's live cost and voices, a scope
   or spectrum from a web analyser); with 421Brain playing, the web engine rests, so they stayed empty ("Play the song to see the
   sound", "0 voices sounding", Live -). Now each such entry in the scene carries sid (its id: the device's own id, an instrument
   'i<n>') and tp (fx) / _tp (instrument) 1 while its display is drawn (the live knob path, no reload); an engine that answers
   'caps' with devRead (alengine 0.69) sends {"ev":"xsg"} lines (core/np_sg_out.h): gr, nan, trips, muted, held, off, cpu,
   voices, and while tapped the last 512 frames (w, at the engine's sr). The display then draws from them: the scope or the
   spectrum, the safety line, the script's Live cost and "Switched off", the voices. Without such lines (an older engine, 421Brain
   off) the displays are as before. The web engine, lane H's drawings and the files are unchanged. NP_SG, npSg*. */
const NP_SG={st:new Map(),tap:new Map(),sent:new Set(),iid:new WeakMap(),n:0,eng:null,off:null,lines:0,timer:0,TAP_MS:1500};
function npSgOn(){return typeof NBE!=='undefined'&&!!NBE.on&&!!NBE.ready}
function npSgHook(){let A=null;try{A=nbApi()}catch(e){}if(!A||!A.on)return;
  if(NP_SG.eng!==A){try{if(NP_SG.off)NP_SG.off()}catch(e){}NP_SG.eng=A;NP_SG.off=null;NP_SG.st.clear()}
  if(!NP_SG.off)NP_SG.off=A.on(e=>{if(!e)return;if(e.ev==='xsg'){try{npSgIn(e)}catch(er){}}else if(e.ev==='restarted'||e.ev==='rate')NP_SG.st.clear()})}
/* one line from the engine */
function npSgIn(e){const id=String(e.d||'');if(!id)return;let s=NP_SG.st.get(id);
  if(!s){s={gr:1,nan:0,trips:0,muted:false,held:false,off:false,cpu:null,voices:0,w:null,sr:48000,at:0,wat:0,an:null,db:null,dbAt:-1};NP_SG.st.set(id,s);if(NP_SG.st.size>256)NP_SG.st.delete(NP_SG.st.keys().next().value)}
  const n=x=>{x=+x;return isFinite(x)?x:0};s.gr=Math.min(1,Math.max(0,n(e.gr)||0));s.nan=n(e.nan);s.trips=n(e.trips);s.muted=!!+e.muted;s.held=!!+e.held;s.off=!!+e.off;
  s.cpu=e.cpu==null?null:n(e.cpu);s.voices=n(e.voices)|0;s.at=performance.now();
  if(Array.isArray(e.w)&&e.w.length>=64){s.w=Float32Array.from(e.w,n);s.sr=n(e.sr)>8000?n(e.sr):s.sr;s.wat=s.at}NP_SG.lines++}
/* what the engine said about this id lately (null: nothing, then the page's own read-outs as before) */
function npSgGet(id){if(!npSgOn())return null;const s=NP_SG.st.get(String(id));if(!s||performance.now()-s.at>3000)return null;return s}
/* the display of id is on screen: tapped for 1.5 s after its last draw (the knob path sends tp; a timer lets go) */
function npSgTap(id){id=String(id);const was=NP_SG.tap.has(id);NP_SG.tap.set(id,performance.now());npSgHook();if(!was){npSgKick();npSgLater()}}
function npSgKick(){try{if(typeof nbKnobs==='function')nbKnobs()}catch(e){}}
function npSgLater(){if(NP_SG.timer)return;NP_SG.timer=setTimeout(()=>{NP_SG.timer=0;const now=performance.now();let gone=false;
  for(const[k,t]of NP_SG.tap)if(now-t>NP_SG.TAP_MS){NP_SG.tap.delete(k);gone=true}if(gone)npSgKick();if(NP_SG.tap.size)npSgLater()},500)}
/* the scene: fx entries (xu, xs) and script instruments carry their id and the tap */
function npSgFx(r){if(!r||(r.type!=='xu'&&r.type!=='xs')||r.id==null||!r.p)return r;const id=String(r.id);if(id.length>39||/["\\\u0000-\u001f]/.test(id))return r;
  r.p.sid=id;r.p.tp=NP_SG.tap.has(id)?1:0;NP_SG.sent.add(id);return r}
function npSgIid(I){let k=NP_SG.iid.get(I);if(!k){k='i'+(++NP_SG.n);NP_SG.iid.set(I,k)}return k}
{const _x=npXuFx;npXuFx=function(f){const r=_x.apply(this,arguments);try{if(r!==f)npSgFx(r)}catch(e){}return r}}
{const _i=npXsiInst;npXsiInst=function(I){const o=_i.apply(this,arguments);try{if(o&&o!==I&&o.preset==='xsi'){const k=npSgIid(I);o.sid=k;o._tp=NP_SG.tap.has(k)?1:0;NP_SG.sent.add(k)}}catch(e){}return o}}
/* the scope and spectrum from the snapshot: a stand-in for the web analyser (spectrum() and INS.fft read it) */
function npSgFft(s,out){const W=s.w;if(!W){out.fill(-140);return}const N=512,H=N>>1;
  if(s.dbAt!==s.wat){const re=new Float64Array(N),im=new Float64Array(N);for(let i=0;i<N;i++)re[i]=(W[i%W.length]||0)*(.5-.5*Math.cos(2*Math.PI*i/(N-1)));
    for(let i=1,j=0;i<N;i++){let b=N>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){let t=re[i];re[i]=re[j];re[j]=t}}
    for(let len=2;len<=N;len<<=1){const a=-2*Math.PI/len,wr=Math.cos(a),wi=Math.sin(a);for(let i=0;i<N;i+=len){let cr=1,ci=0;for(let k=0;k<len/2;k++){const p=i+k,q=p+len/2,tr=re[q]*cr-im[q]*ci,ti=re[q]*ci+im[q]*cr;re[q]=re[p]-tr;im[q]=im[p]-ti;re[p]+=tr;im[p]+=ti;const nc=cr*wr-ci*wi;ci=cr*wi+ci*wr;cr=nc}}}
    const db=s.db&&s.db.length===H?s.db:(s.db=new Float32Array(H).fill(-140));for(let k=0;k<H;k++){const m=Math.hypot(re[k],im[k])*2/(N*.5);const d=m>1e-7?20*Math.log10(m):-140;db[k]=Math.max(d,db[k]*.75+d*.25,-140)}s.dbAt=s.wat}
  const ny=((typeof ctx!=='undefined'&&ctx&&ctx.sampleRate)||48000)/2,ns=s.sr/2,L=out.length;
  for(let k=0;k<L;k++){const j=Math.round(k/L*ny/ns*H);out[k]=j<H?s.db[j]:-140}}
function npSgAn(s){if(!s.an)s.an={fftSize:512,frequencyBinCount:256,smoothingTimeConstant:.75,minDecibels:-100,maxDecibels:-20,_np:1,
  getFloatTimeDomainData(b){const W=s.w;b.fill(0);if(W)for(let i=0;i<b.length&&i<W.length;i++)b[i]=W[i]},
  getFloatFrequencyData(b){npSgFft(s,b)},getByteFrequencyData(b){const f=new Float32Array(b.length);npSgFft(s,f);for(let i=0;i<b.length;i++)b[i]=Math.max(0,Math.min(255,(f[i]+100)/80*255))}};return s.an}
/* a user or script device's display from 421Brain (lane H's xtuDraw with the engine's numbers); false: draw as before */
function npSgDraw(g,w,h,f){if(!f||!npSgOn()||!NP_SG.sent.has(String(f.id)))return false;const d=typeof XTU!=='undefined'&&XTU.dev[f.type];if(!d)return false;
  npSgTap(f.id);const s=npSgGet(f.id);if(!s)return false;const L=lkT();vbg(g,w,h);txt(g,d.name.toUpperCase(),10,14,XTU.COL,9);
  if(!s.w)txt(g,'421Thalamus: waiting for the sound',w/2,h/2,L.mut,10,'center');
  else if(d.display&&d.display.type==='scope'){const B=s.w;g.strokeStyle='rgba(181,131,255,.9)';g.lineWidth=1.4;g.beginPath();
    for(let k=0;k<w;k++){const v=B[Math.floor(k/w*B.length)];const y=h/2-clamp(v,-1,1)*(h/2-6);k?g.lineTo(k,y):g.moveTo(k,y)}g.stroke()}
  else spectrum(g,w,h,npSgAn(s),'rgba(181,131,255,.2)',10);
  if(s.held)txt(g,'Muted until you press Reset safety',w-8,14,'#ff7a59',9,'right');
  else if(s.muted)txt(g,'The safety stage muted this device',w-8,14,'#ff7a59',9,'right');
  else if(s.gr<.9)txt(g,'Safety limiter '+(20*Math.log10(Math.max(1e-6,s.gr))).toFixed(1)+' dB',w-8,14,L.mut,9,'right');
  if(d.script){const X=vizInst(f),wc=X&&X.dv&&X.dv.cost;xtScMeter(g,w,h,d,{dv:{cost:npSgCost(s,wc,d.script)}})}
  return true}
/* the cost rows of xtScMeter with the engine's live numbers (Steps and Test stay the page's) */
function npSgCost(s,wc,src){let ops=0;try{const r=xtScGet(src);ops=r.opsTotal||r.ops||0}catch(e){}
  return{ops:wc?wc.ops:ops,pre:wc?wc.pre:null,live:s.cpu==null?null:s.cpu*100,coarse:false,trip:!!s.off,nan:s.nan,voices:s.voices}}
/* a script instrument's display from 421Brain (lane H's xsiDraw with the engine's numbers) */
function npSgInstDraw(g,w,h,I){if(!I||!npSgOn())return false;const k=NP_SG.iid.get(I);if(!k||!NP_SG.sent.has(k))return false;npSgTap(k);const s=npSgGet(k);if(!s)return false;
  const L=lkT(),st=typeof xsiFind==='function'?xsiFind(I):null;g.fillStyle='#0a0b0f';g.fillRect(0,0,w,h);txt(g,'SCRIPT INSTRUMENT',10,14,XTSI.COL,9);
  if(s.w){g.strokeStyle='rgba(181,131,255,.55)';g.lineWidth=1.2;g.beginPath();const B=s.w,y0=h/2-8;for(let x=0;x<w;x++){const v=B[Math.floor(x/w*B.length)];const y=y0-clamp(v,-1,1)*(h/2-24);x?g.lineTo(x,y):g.moveTo(x,y)}g.stroke()}
  if(s.held)txt(g,'Muted until you press Reset safety',w-8,14,'#ff7a59',9,'right');else if(s.muted)txt(g,'The safety stage muted this instrument',w-8,14,'#ff7a59',9,'right');
  else txt(g,s.voices+' voices sounding',w-8,14,L.mut,9,'right');
  xtScMeter(g,w,h,{script:I.xs},{dv:{cost:npSgCost(s,st&&st.cost,I.xs)}});return true}
{const _d=xtuDraw,nd=function(g,w,h,f){try{if(npSgDraw(g,w,h,f))return}catch(e){console.warn('Fortuan 4:2:1 device display (421Brain)',e)}return _d.apply(this,arguments)};
  try{for(const k in VIZX)if(VIZX[k]===_d)VIZX[k]=nd}catch(e){}xtuDraw=nd}
{const _d=xsiDraw;xsiDraw=function(g,w,h,I){try{if(npSgInstDraw(g,w,h,I))return}catch(e){console.warn('Fortuan 4:2:1 instrument display (421Brain)',e)}return _d.apply(this,arguments)}}
/* end of task NP 21 */
