/* ===== task CDV (13 Dec 2026): clip devices core + the Audio Clip device. Ilja: "let's have an audio clip device with all the
   features that we would need", plus gain line, Clip FX, Slice & Rearrange, pitch editor, repair, spectral (other tasks, through
   CDV_HOOKS). An audio clip's own settings live in c.cd. Everything that changes the sound is RENDERED ONCE (a worker, idle) into a
   cached copy; srcView() hands that copy to the web player, the waveform drawing, bounces and 421Thalamus (nbKey), so a clip
   device costs nothing while the song plays and needs no engine change. Gain (c.gain) and fades (c.fi/c.fo/c.fic/c.foc) stay
   live as before. Selecting an audio clip shows its devices in the dock (Clip | Track switch in the dock title).
   Off: UI.cdvX=false (old dock, no renders). Rules + hooks: docs/clip-devices.md. ===== */
const CDV={buf:new Map(),last:new Map(),pend:new Map(),w:null,seq:0,cb:new Map(),ids:new WeakMap(),idn:0,stages:[],devs:[],sel:undefined,shown:null,ver:new Map(),busy:new Set(),wse:null};
/* task WSE's pitch shifter (Signalsmith Stretch in WebAssembly, keeps formants, has a formant shift) is built into the clip worker when it is in the page */
function cdvWse(){if(CDV.wse==null){try{CDV.wse=typeof wseSrc==='function'&&typeof wseWk==='function'&&typeof wseCx==='function'&&!!wseSrc()}catch(e){CDV.wse=false}}return CDV.wse&&UI.cdvWse!==false}
function cdvOn(){return typeof UI!=='object'||UI.cdvX!==false}
function cdvP(c){return c&&!c.notes&&c.cd&&c.cd.on!==false?c.cd:null}
function cdvActive(c){const d=cdvP(c);if(!d||!cdvOn())return false;if(d.st||d.ct||d.rev||d.pol||d.mono||d.swap||(d.fm&&cdvWse()))return true;for(const s of CDV.stages){try{if(s.active(c))return true}catch(e){}}return false}
function cdvBid(b){let k=CDV.ids.get(b);if(!k){k=++CDV.idn;CDV.ids.set(b,k)}return k}
function cdvKey(c,B){const d=c.cd;let k=cdvBid(B.buf)+'|'+(+d.st||0)+'|'+(+d.ct||0)+'|'+(cdvWse()?(+d.fm||0)+'w':0)+'|'+(d.pol?1:0)+(d.mono?1:0)+(d.swap?1:0);
  if(d.rev)k+='|r'+(+c.off).toFixed(5)+':'+(+c.len).toFixed(5)+':'+(+B.full).toFixed(5);
  for(const s of CDV.stages){try{if(s.active(c))k+='|'+s.name+':'+s.key(c)}catch(e){}}return k}
function cdvSig(c){return c&&c.cd?JSON.stringify(c.cd)+'#'+(CDV.ver.get(c.id)||0):''}
/* the cached copy, or the last one while a new one is made (same length), or the plain audio */
function cdvGet(c,B){const k=cdvKey(c,B),R=CDV.buf.get(k);if(R)return R;cdvQueue(c,B,k);const L=CDV.last.get(c.id);if(L&&L.buf.length>=B.buf.length&&Math.abs(L.full/L.buf.length-B.full/B.buf.length)<1e-9*Math.max(1,B.full))return L;return B}
function cdvQueue(c,B,k){if(CDV.busy.has(k))return;const p=CDV.pend.get(c.id);if(p&&p.k===k)return;if(p)clearTimeout(p.t);
  CDV.pend.set(c.id,{k,t:setTimeout(()=>{CDV.pend.delete(c.id);cdvRun(c,k)},150)})}
async function cdvRun(c,k0){if(!findClip(c.id))return;const B0=BUFS.get(c.buf);if(!B0)return;const B=cdvBase(c);if(!B)return;const k=cdvKey(c,B);if(k!==k0||CDV.buf.has(k)||CDV.busy.has(k))return;
  CDV.busy.add(k);dirty=true;
  try{const sr=B.buf.sampleRate;let chs=[];for(let i=0;i<B.buf.numberOfChannels;i++)chs.push(B.buf.getChannelData(i).slice());
    const L=[...CDV.stages].sort((a,b)=>a.order-b.order);for(const s of L){let on=false;try{on=s.active(c)}catch(e){}if(on)chs=await s.run(chs,sr,c,{call:cdvCall,base:B})}
    ensureCtx();const ab=ctx.createBuffer(chs.length,chs[0].length,sr);chs.forEach((a,i)=>ab.copyToChannel(a,i));
    const R={buf:ab,peaks:peaks(ab),full:B.full};CDV.buf.set(k,R);if(CDV.buf.size>24)CDV.buf.delete(CDV.buf.keys().next().value);
    CDV.last.delete(c.id);CDV.last.set(c.id,R);if(CDV.last.size>64)CDV.last.delete(CDV.last.keys().next().value);CDV.ver.set(c.id,(CDV.ver.get(c.id)||0)+1)}
  catch(e){console.warn('task CDV render',e);toast('Could not render the clip’s devices: '+(e&&e.message||e))}
  finally{CDV.busy.delete(k);dirty=true;cdvPaint()}}
/* the audio before the clip devices: what srcView gave before task CDV (warped copy or the file) */
function cdvBase(c){return CDV.sv?CDV.sv(c):null}
{const _sv=srcView;CDV.sv=_sv;srcView=function(c){const B=_sv(c);if(!B||!cdvActive(c))return B;return cdvGet(c,B)}}
/* worker: own code, built from these functions (no shared state with the warp worker) */
function cdvWorker(){if(CDV.w)return CDV.w;const W=cdvWse()?wseSrc()+'\n('+wseWk.toString()+')();\n'+wseCx.toString()+'\n':'';const code=W+'onmessage=async e=>{const d=e.data;let out;try{out=d.op==="pitch"?(d.wse&&typeof stretchPitch==="function"?await stretchPitch(d.chs,d.sr,d.semis,d.fm||0,true):cdvWPitch(d.chs,d.sr,d.semis)):cdvWPost(d.chs,d);if(d.wse&&typeof wseFreeBig==="function")wseFreeBig()}catch(err){postMessage({id:d.id,err:String(err)});return}postMessage({id:d.id,out},out.map(o=>o.buffer))};\n'+cdvWStretch.toString()+'\n'+cdvWRes.toString()+'\n'+cdvWPitch.toString()+'\n'+cdvWPost.toString();
  CDV.w=new Worker(URL.createObjectURL(new Blob([code],{type:'text/javascript'})));CDV.w.onmessage=e=>{const d=e.data,f=CDV.cb.get(d.id);if(!f)return;CDV.cb.delete(d.id);f(d)};return CDV.w}
function cdvCall(op,chs,o){return new Promise((res,rej)=>{const id=++CDV.seq;CDV.cb.set(id,d=>d.err?rej(new Error(d.err)):res(d.out));cdvWorker().postMessage({...(o||{}),id,op,chs},chs.map(a=>a.buffer))})}
/* WSOLA time stretch by r (length * r, pitch kept); the search runs on a mono mix, every channel gets the same cut points */
function cdvWStretch(chs,sr,r){const L=chs[0].length,Lo=Math.max(1,Math.round(L*r)),N=2048,Ha=512,tol=Math.round(sr*.006),M=512,C=chs.length;
  const x=new Float32Array(L);for(const a of chs)for(let i=0;i<L;i++)x[i]+=a[i];
  const win=new Float32Array(N);for(let i=0;i<N;i++)win[i]=.5-.5*Math.cos(2*Math.PI*i/N);
  const out=chs.map(()=>new Float32Array(Lo+N)),ws=new Float32Array(Lo+N);let prev=0;
  for(let k=0;k*Ha<Lo;k++){const tgt=Math.round(k*Ha/r);let pos=tgt;
    if(k>0){const nat=prev+Ha;if(nat+M<L){let best=-1e30,bd=0;for(let d=-tol;d<=tol;d+=2){const p=tgt+d;if(p<0||p+M>=L)continue;let s=0,e=1e-9;for(let j=0;j<M;j+=4){const v=x[p+j];s+=v*x[nat+j];e+=v*v}s/=Math.sqrt(e);if(s>best){best=s;bd=d}}pos=tgt+bd}}
    if(pos<0)pos=0;const o=k*Ha;for(let ch=0;ch<C;ch++){const a=chs[ch],b=out[ch];for(let j=0;j<N;j++){const q=pos+j;if(q>=L)break;b[o+j]+=a[q]*win[j]}}
    for(let j=0;j<N;j++)ws[o+j]+=win[j];prev=pos}
  return out.map(b=>{const y=new Float32Array(Lo);for(let i=0;i<Lo;i++){const w=ws[i];y[i]=w>1e-3?b[i]/w:b[i]}return y})}
function cdvWRes(y,L){const n=y.length,o=new Float32Array(L),r=n/L;for(let i=0;i<L;i++){const t=i*r,k=Math.floor(t),f=t-k;const p0=y[k-1<0?0:k-1],p1=y[k<n?k:n-1],p2=y[k+1<n?k+1:n-1],p3=y[k+2<n?k+2:n-1];
  o[i]=p1+.5*f*(p2-p0+f*(2*p0-5*p1+4*p2-p3+f*(3*(p1-p2)+p3-p0)))}return o}
function cdvWPitch(chs,sr,semis){if(Math.abs(semis)<1e-4)return chs;const r=Math.pow(2,semis/12),L=chs[0].length;return cdvWStretch(chs,sr,r).map(y=>cdvWRes(y,L))}
function cdvWPost(chs,d){let a=chs[0],b=chs[1];if(d.swap&&b){chs[0]=b;chs[1]=a;a=chs[0];b=chs[1]}
  if(d.mono&&b){for(let i=0;i<a.length;i++){const m=(a[i]+b[i])*.5;a[i]=m;b[i]=m}}
  if(d.pol)for(const x of chs)for(let i=0;i<x.length;i++)x[i]=-x[i];
  if(d.rev){const s0=Math.max(0,d.rev[0]|0),s1=Math.min(a.length,d.rev[1]|0);for(const x of chs)x.subarray(s0,s1).reverse()}return chs}
/* stage registry: other clip tasks add their own stage (gain line, Clip FX, slices, pitch edits, repair, spectral) */
const CDV_HOOKS={
  stage(name,o){const i=CDV.stages.findIndex(s=>s.name===name);const s={name,order:o.order??50,active:o.active||(()=>false),key:o.key||(()=>''),run:o.run};if(i>=0)CDV.stages[i]=s;else CDV.stages.push(s);return s},
  device(id,o){const i=CDV.devs.findIndex(d=>d.id===id);const d={id,...o};if(i>=0)CDV.devs[i]=d;else CDV.devs.push(d);return d},
  /* a row of buttons on the Clip out tile at the end of the clip chain (Tail, Commit, Copy chain…): html(t,c) and wire(t,c,tile) */
  clipOut(id,o){const L=CDV.outs=CDV.outs||[],i=L.findIndex(d=>d.id===id),d={id,...o};if(i>=0)L[i]=d;else L.push(d);return d},
  active:c=>cdvActive(c),base:c=>cdvBase(c),view:c=>srcView(c),sig:c=>cdvSig(c),
  /* every render of the given clips done (call before an export or a bounce of your own) */
  async ready(clips){for(let n=0;n<200;n++){let any=false;for(const c of clips||[]){if(!cdvActive(c))continue;const B=cdvBase(c);if(B&&!CDV.buf.has(cdvKey(c,B))){any=true;cdvQueue(c,B,cdvKey(c,B))}}if(!any)return true;await new Promise(r=>setTimeout(r,100))}return false},
  /* false = Transpose uses the plain WSOLA shifter instead of task WSE's engine (for A/B listening) */
  pitchEngine(on){UI.cdvWse=on!==false;if(CDV.w){CDV.w.terminate();CDV.w=null}CDV.buf.clear();dirty=true;if(CDV.shown)renderFx()},
  rerender(){CDV.buf.clear();dirty=true},
  warpModes:null};
CDV_HOOKS.stage('pitch',{order:10,active:c=>{const d=c.cd;return !!(d.st||d.ct||(cdvWse()&&d.fm))},key:c=>'',
  run:(chs,sr,c,x)=>{const d=c.cd,semis=(+d.st||0)+(+d.ct||0)/100,w=cdvWse();return x.call('pitch',chs,{sr,semis,fm:w?+d.fm||0:0,wse:w})}});
CDV_HOOKS.stage('post',{order:90,active:c=>{const d=c.cd;return !!(d.rev||d.pol||d.mono||d.swap)},key:c=>'',
  run:(chs,sr,c,x)=>{const d=c.cd,B=x.base,n=B.buf.length;/* base length, not chs: a Clip FX tail (task CDX) can make the render longer */const o={pol:!!d.pol,mono:!!d.mono,swap:!!d.swap};if(d.rev&&B.full>0)o.rev=[Math.round(c.off/B.full*n),Math.round((c.off+c.len)/B.full*n)];return x.call('post',chs,o)}});
/* ---------- the dock: Clip | Track ---------- */
function cdvDockClip(){if(!cdvOn()||typeof UI!=='object'||UI.cdvDock==='track'||IBCTX||typeof selC==='undefined'||!selC)return null;const f=findClip(selC);if(!f||f.c.notes||f.t.kind==='master')return null;const t=curT();if(t&&t!==f.t)return null;return f}
{const _rf=renderFx;renderFx=function(){const f=cdvDockClip();if(f){try{return cdvRender(f.t,f.c)}catch(e){console.warn('task CDV dock',e)}}CDV.shown=null;const r=_rf.apply(this,arguments);try{cdvTrackTitle()}catch(e){}return r}}
/* a "Clip" button in the Track title when an audio clip is selected, so the clip's devices are one click away */
function cdvTrackTitle(){if(!cdvOn()||typeof selC==='undefined'||!selC)return;const f=findClip(selC);if(!f||f.c.notes)return;const T=document.getElementById('fxTitle');if(!T||T.querySelector('.cdvsw'))return;
  const s=document.createElement('span');s.className='cdvsw';s.innerHTML='<button data-cdvd="clip" title="Show the selected clip’s own devices">Clip</button><button class="on" data-cdvd="track">Track</button>';const n=T.querySelector('.fxtn');if(n)n.after(s);else T.prepend(s)}
function cdvSelCheck(){if(!cdvOn())return;const id=(typeof selC!=='undefined'&&selC)||null;if(id!==CDV.sel){const was=CDV.sel;CDV.sel=id;if(id&&was!==undefined)UI.cdvDock='clip';if(id||CDV.shown)renderFx();return}if(CDV.shown&&!findClip(CDV.shown))renderFx()}
document.addEventListener('pointerup',()=>queueMicrotask(cdvSelCheck),true);document.addEventListener('keyup',()=>queueMicrotask(cdvSelCheck),true);
{const _ch=changed;changed=function(){const r=_ch.apply(this,arguments);try{if(CDV.shown){const f=findClip(CDV.shown);if(!f)queueMicrotask(cdvSelCheck);else cdvPaint()}}catch(e){}return r}}
const CDVPRE=[['Clean',{}],['Octave up',{st:12}],['Octave down',{st:-12}],['Fifth up',{st:7}],['Detune −10 ct',{ct:-10}],['Reverse',{rev:true}],['Mono',{mono:true}],['Flip polarity',{pol:true}],['Swap left and right',{swap:true}]];
const CDVTABS=[['clip','Clip'],['fades','Fades'],['warp','Warp'],['spread','Spread']];
function cdvRender(t,c){CDV.shown=c.id;CDV.sel=c.id;for(const k of[...CT.keys()])if(k.startsWith('fx:'))CT.delete(k);
  const d=c.cd=c.cd||{},tab=CDVTABS.find(x=>x[0]===UI.cdvTab)?UI.cdvTab:'clip',kn=(id,l,sp,g,s)=>ctl('kn','fx:cdv:'+id,l,sp,g,s);
  const set=(k,v)=>{d[k]=v;changed(false)},tg=(k,l,tip)=>`<button class="tdbtn cdvtg${d[k]?' on':''}" data-cdvt="${k}" title="${tip}">${l}</button>`;
  const T=$('#fxTitle');T.innerHTML=`<span class="fxtn">Devices</span><span class="cdvsw"><button class="on" data-cdvd="clip" title="The selected clip’s own devices">Clip</button><button data-cdvd="track" title="Show the track’s devices">Track</button></span><span class="cdvtn" style="--c:${t.color}"><i></i>${esc(c.name||'Audio clip')} <em>on ${esc(t.name)}</em></span>`;
  const sel=cdvSelClips();let pane='';
  if(tab==='clip')pane=`<div class="fxk">${kn('st','Transpose',specD([-24,24,0,'st']),()=>d.st||0,v=>set('st',Math.round(v)))}${kn('ct','Fine',specD([-100,100,0,'ct']),()=>d.ct||0,v=>set('ct',Math.round(v)))}<div class="cdvfm${cdvWse()?'':' off'}" title="${cdvWse()?'Formant: moves the voice character up or down without changing the notes':'Formant comes with the new stretch engine'}">${kn('fm','Formant',specD([-12,12,0,'st']),()=>d.fm||0,v=>{if(cdvWse())set('fm',Math.round(v*2)/2)})}</div></div>
    <span class="cdvlb cdvcap">Direction and channels</span><div class="cdvtgs">${tg('rev','◀ Reverse','Play the clip backwards (switch it off any time)')}${tg('pol','Ø Polarity','Flip the polarity (phase) of the clip')}${tg('mono','Mono','Sum the clip to mono')}${tg('swap','L⇄R Swap','Swap the left and right channels')}<button class="tdbtn" data-cdva="norm" title="Set the gain so the loudest peak is at −0.3 dB">Normalize</button></div>`;
  else if(tab==='fades')pane=`<div class="fxk">${kn('fi','Fade in',specD([0,Math.max(.25,c.len/2),0,'f1']),()=>c.fi||0,v=>{c.fi=clamp(v,0,c.len-(c.fo||0));changed(false)})}${kn('fic','In curve',specD([-1,1,0,'x']),()=>c.fic||0,v=>{c.fic=Math.abs(v)<.06?0:v;changed(false)})}${kn('fo','Fade out',specD([0,Math.max(.25,c.len/2),0,'f1']),()=>c.fo||0,v=>{c.fo=clamp(v,0,c.len-(c.fi||0));changed(false)})}${kn('foc','Out curve',specD([-1,1,0,'x']),()=>c.foc||0,v=>{c.foc=Math.abs(v)<.06?0:v;changed(false)})}</div>
    <div class="cdvtgs">${[['In','fic','cdvfi'],['Out','foc','cdvfo']].map(([n,key,at])=>`<span class="cdvlb cdvcap">${n}</span>`+[['Straight',0,'M2 12L20 2'],['Slow start',.5,'M2 12C14 12 19 8 20 2'],['Fast start',-.5,'M2 12C3 6 8 2 20 2'],['S-curve: slow start and slow end','s','M2 12C12 12 10 2 20 2']].map(([l,v,pth])=>`<button class="tdbtn cdvsh${(v==='s'?!!c[key==='fic'?'fis':'fos']:!c[key==='fic'?'fis':'fos']&&(c[key]||0)===v)?' on':''}" data-${at}="${v}" title="${n==='In'?'Fade in':'Fade out'}: ${l.toLowerCase()}" aria-label="${n==='In'?'Fade in':'Fade out'} shape: ${l}"><svg viewBox="0 0 22 14" aria-hidden="true"><path d="${pth}"/></svg></button>`).join('')).join('<i class="cdvgap"></i>')}<i class="cdvgap"></i><button class="tdbtn" data-cdva="nofade">No fades</button></div>`;
  else if(tab==='warp'){const W=c.warp,M=CDV_HOOKS.warpModes||[['','Smooth'],['beats','Beats'],['pitch','Re-Pitch']];
    const O=W&&W.on?WRPON.get(c.buf):null,nm=W&&W.on?Math.max(0,W.pts.length-2):0;
    pane=`<div class="cdvtgs"><button class="tdbtn${W&&W.on?' on':''}" data-cdva="warp" title="Stretch the clip to the song tempo with warp markers">Warp ${W&&W.on?'on':'off'}</button>${W&&W.on?M.map(([k,l])=>`<button class="tdbtn${(W.mode||'')===k?' on':''}" data-cdvwm="${k}">${esc(l)}</button>`).join(''):''}</div>
    ${W&&W.on?`<div class="cdvtgs"><span class="cdvro"><b>${Array.isArray(O)?O.length:'…'}</b> hits</span><span class="cdvro"><b>${nm}</b> marker${nm===1?'':'s'}</span>${typeof wzKey==='function'&&UI.wzX!==false?'<button class="tdbtn cdvwz" data-cdva="wz" title="Warp tool (W): widen the clip in place and drag its hits">Warp tool <kbd>W</kbd></button>':''}<button class="tdbtn" data-cdva="wq" title="Pull the hits onto the grid">Quantize ▾</button></div>`:''}
    <p class="cdvnote">${W&&W.on?'In the picture: drag a yellow marker to move it (Shift = no snap), double-click to add one on the nearest hit, right-click a marker to remove it.':'Turn warp on to fit the clip to the song tempo, then move hits and markers on the clip.'}</p>`}
  else{const sp=UI.cdvSp=UI.cdvSp||{g:3,st:0,ct:10};
    pane=`<p class="cdvnote">${sel.length} audio clip${sel.length===1?'':'s'} selected. Spread gives each one a different gain or pitch: Random, or a ramp in time order.</p><div class="fxk">${ctl('kn','fx:cdv:spg','Gain ±',specD([0,12,3,'dB']),()=>sp.g,v=>{sp.g=v;saveUI()})}${ctl('kn','fx:cdv:spst','Pitch ±',specD([0,12,0,'st']),()=>sp.st,v=>{sp.st=Math.round(v);saveUI()})}${ctl('kn','fx:cdv:spct','Fine ±',specD([0,50,10,'ct']),()=>sp.ct,v=>{sp.ct=Math.round(v);saveUI()})}</div>
    <div class="cdvtgs"><button class="tdbtn" data-cdvs="rnd"${sel.length<2?' disabled':''}>Random</button><button class="tdbtn" data-cdvs="up"${sel.length<2?' disabled':''}>Ramp up</button><button class="tdbtn" data-cdvs="down"${sel.length<2?' disabled':''}>Ramp down</button><button class="tdbtn" data-cdvs="reset">Reset</button></div>`}
  const pre=`<label class="cdvpre">Preset <select data-cdvpre><option value="">${esc(cdvPreName(c))}</option>${CDVPRE.map(([n],i)=>`<option value="b${i}">${esc(n)}</option>`).join('')}${(UI.cdvUser||[]).map((u,i)=>`<option value="u${i}">${esc(u.n)}</option>`).join('')}<option value="save">Save as preset…</option></select></label>`;
  const tabs=`<div class="acxTabs cdvtabs" role="tablist" aria-label="Audio Clip parameters">${CDVTABS.map(([k,n])=>`<button class="acxT${k===tab?' on':''}" role="tab" aria-selected="${k===tab}" data-cdvtab="${k}">${n}</button>`).join('')}</div>`;
  const extra=CDV.devs.map(D=>{try{return D.html?D.html(t,c):''}catch(e){console.warn('task CDV device',D.id,e);return''}}).join('');
  fxin.innerHTML=`<div class="dev cdvdev" data-d="cdv" data-id="${c.id}" style="--c:${t.color}"><div class="devh"><span>Audio Clip</span></div><div class="devb cdvb"><div class="cdvpic"><canvas class="cdvcv" title="The clip after its devices. Drag the dots at the top corners to set the fades."></canvas></div><div class="cdvside"><div class="cdvtop">${pre}${tabs}</div><div class="cdvpane">${pane}</div></div><div class="dug cdvdug" title="Clip gain: the level of this clip before any device (−24 to +24 dB). Double-click for 0 dB.">${ctl('vb','fx:cdv:g','Gain',specD([-24,24,0,'dB']),()=>c.gain||0,v=>{c.gain=v;changed(false)})}</div></div></div>${extra}<div class="dev cdvout" data-d="cdvout" style="--c:${t.color}"><div class="cdvoh"><i></i>Clip out</div><div class="cdvrl${cdvBusy(c)?' bz':''}" title="Clip devices are rendered once in the background, so they cost nothing while the song plays"><b></b><span>${cdvBusy(c)?'Rendering…':'Rendered'}</span></div>${(CDV.outs||[]).map(D=>{try{return D.html?D.html(t,c):''}catch(e){console.warn('task CDV clip out',D.id,e);return''}}).join('')}<span class="cdvsp"></span><button class="tdbtn cdvtrk" data-cdvd="track" title="Go on to the track’s devices">→ Track devices · ${(t.fx||[]).length}</button></div>`;
  for(const D of fxin.querySelectorAll('.dev'))D._fill=1;paintAll(fxin);VIZ=[];KVIZ=null;IVZ=[];PADEL=[];CDV.pv=null;cdvPaint();
  for(const D of CDV.devs){try{D.wire&&D.wire(t,c,fxin)}catch(e){}}
  const ot=fxin.querySelector('.cdvout');for(const D of CDV.outs||[]){try{D.wire&&D.wire(t,c,ot)}catch(e){}}}
function cdvSelClips(){const o=[];const ids=new Set([...(typeof SELCS!=='undefined'?SELCS:[])]);if(selC)ids.add(selC);for(const id of ids){const f=findClip(id);if(f&&!f.c.notes)o.push(f)}return o.sort((a,b)=>a.c.start-b.c.start)}
function cdvPreName(c){const d=c.cd||{};if(!(d.st||d.ct||d.rev||d.pol||d.mono||d.swap||d.fm))return'Clean';const p=CDVPRE.find(([n,o])=>['st','ct','rev','pol','mono','swap','fm'].every(k=>(o[k]||0)==(d[k]||0)));return p?p[0]:'Custom'}
function cdvBusy(c){if(!cdvActive(c))return false;const B=cdvBase(c);return !!B&&!CDV.buf.has(cdvKey(c,B))}
/* the picture (design picks, 13 Dec 2026: /mnt/project-files/clip-devices/design/picks.md): the clip as it sounds now on a dark screen.
   Wave in the track colour at the clip's gain (a faint copy shows 0 dB), fades as white curves with a dot to drag, pitch dot on the left rail,
   direction arrows under the wave, badges only for what is not default. Drawn on change only (one key, no timer, no frame loop). */
const CDVP={l:18,r:8,t:22,b:24};
function cdvPaint(){const cv=CDV.shown&&fxin.querySelector('.cdvcv');if(!cv)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c;
  const rl=fxin.querySelector('.cdvout .cdvrl');if(rl){const b=cdvBusy(c);if(b!==rl.classList.contains('bz')){rl.classList.toggle('bz',b);rl.lastElementChild.textContent=b?'Rendering…':'Rendered'}}
  const spr=UI.cdvTab==='spread'?cdvSelClips():null,B=srcView(c),d=c.cd||{};
  const wt=UI.cdvTab==='warp'&&c.warp&&c.warp.on;const k=[cdvSig(c),c.gain,c.off,c.len,c.fi,c.fo,c.fic,c.foc,c.fis?1:0,c.fos?1:0,wt?warpSig(c)+(Array.isArray(WRPON.get(c.buf))?'h':''):0,c.name,B&&B.buf.length,cv.clientWidth,cv.clientHeight,CDV.ver.get(c.id),spr&&spr.length>1?spr.map(q=>q.c.id+(q.c.gain||0)+'/'+((q.c.cd||{}).st||0)+'/'+((q.c.cd||{}).ct||0)).join():0].join('|');if(CDV.pv===k)return;CDV.pv=k;
  const dpr=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1),W=cv.clientWidth,H=cv.clientHeight;if(W<4||H<4)return;cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);
  const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);const col=f.t.color||'#8ab4e8',F='Inter,system-ui,sans-serif';
  g.fillStyle='#0a0c13';g.fillRect(0,0,W,H);{const sh=g.createLinearGradient(0,0,0,H);sh.addColorStop(0,'rgba(255,255,255,.035)');sh.addColorStop(.3,'rgba(255,255,255,0)');g.fillStyle=sh;g.fillRect(0,0,W,H)}
  if(spr&&spr.length>1){g.font='600 10.5px '+F;g.fillStyle='rgba(255,255,255,.75)';g.fillText(spr.length+' clips selected',14,16);
    [['Gain',q=>(q.c.gain||0)/24],['Pitch',q=>(((q.c.cd||{}).st||0)+((q.c.cd||{}).ct||0)/100)/12]].forEach(([n,fn],i)=>{const y=H*(.42+i*.34);g.font='600 10.5px '+F;g.fillStyle='rgba(255,255,255,.45)';g.fillText(n,14,y-20);g.fillStyle='rgba(255,255,255,.12)';g.fillRect(14,y,W-28,1);g.fillRect(W/2,y-14,1,28);
      spr.forEach((q,j)=>{const v=clamp(fn(q),-1,1),x=W/2+v*(W/2-22);g.globalAlpha=.25;g.fillStyle=col;g.fillRect(Math.min(x,W/2),y-1,Math.abs(x-W/2),3);g.globalAlpha=1;g.beginPath();g.arc(x,y,4.5,0,7);g.fill();if(spr.length<10){g.fillStyle='#0a0c13';g.font='700 7px '+F;g.fillText(j+1,x-2,y+2.5)}})});return}
  const P=CDVP,x0=P.l,ww=W-P.l-P.r,y0=P.t,hh=H-P.t-P.b,mid=y0+hh/2,bars=c.len/4;
  g.font='600 10.5px '+F;g.fillStyle='rgba(255,255,255,.75)';g.fillText(String(c.name||'Audio clip').slice(0,26),x0,14);g.fillStyle='rgba(255,255,255,.4)';g.textAlign='right';g.fillText(bars>=1?(+bars.toFixed(2))+(bars===1?' bar':' bars'):(+c.len.toFixed(2))+' beats',W-P.r,14);g.textAlign='left';
  if(bars<=64){const st=bars>16?4:1;for(let i=0;i<=bars;i+=st){g.fillStyle=(i/st)%4?'rgba(255,255,255,.04)':'rgba(255,255,255,.09)';g.fillRect(Math.round(x0+i/bars*ww),y0,1,hh)}}
  g.fillStyle='rgba(255,255,255,.10)';g.fillRect(x0,Math.round(mid),ww,1);
  const fi=c.fi||0,fo=c.fo||0,ki=fadeK(c.fic),ko=fadeK(c.foc),ga=Math.pow(10,(c.gain||0)/20),A=hh/2-2;
  if(B&&B.peaks&&B.full>0){const Pk=B.peaks,N=Pk.length/2,k0=c.off/B.full*N,k1=(c.off+c.len)/B.full*N,n=Math.round(ww),mn=new Float32Array(n),mx=new Float32Array(n);
    for(let x=0;x<n;x++){const a=Math.floor(k0+(k1-k0)*x/n),b=Math.max(a+1,Math.floor(k0+(k1-k0)*(x+1)/n));let lo=0,hi=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++){if(Pk[2*q]<lo)lo=Pk[2*q];if(Pk[2*q+1]>hi)hi=Pk[2*q+1]}mn[x]=lo;mx[x]=hi}
    const pass=(fill,gn,fade)=>{g.fillStyle=fill;for(let x=0;x<n;x++){const bt=c.len*x/n,fv=fade?Math.min(fi>0?cdsF(bt/fi,ki,c.fis):1,fo>0?cdsF((c.len-bt)/fo,ko,c.fos):1):1,u=Math.min(A,mx[x]*gn*fv*A),dn=Math.min(A,-mn[x]*gn*fv*A);g.fillRect(x0+x,mid-u,1,Math.max(1,u+dn))}};
    if(Math.abs(c.gain||0)>.05)pass('rgba(255,255,255,.16)',1,false);pass(col,ga,true)}
  if(wt)cdvWarpDraw(g,c,x0,ww,y0,hh);
  const fx=x0+fi/c.len*ww,fox=x0+ww-fo/c.len*ww;g.strokeStyle='#fff';g.lineWidth=1.4;
  if(fi>0){g.beginPath();for(let i=0;i<=24;i++){const u=i/24;g.lineTo(x0+(fx-x0)*u,mid-A*cdsF(u,ki,c.fis))}g.stroke()}
  if(fo>0){g.beginPath();for(let i=0;i<=24;i++){const u=i/24;g.lineTo(fox+(x0+ww-fox)*u,mid-A*cdsF(1-u,ko,c.fos))}g.stroke()}
  for(const x of[fx,fox]){g.fillStyle='#fff';g.beginPath();g.arc(x,y0,4,0,7);g.fill();g.fillStyle='#0a0c13';g.beginPath();g.arc(x,y0,1.6,0,7);g.fill()}
  const st=(+d.st||0)+(+d.ct||0)/100;g.fillStyle='rgba(255,255,255,.08)';g.fillRect(7,y0,2,hh);for(let i=-12;i<=12;i+=6){g.fillStyle='rgba(255,255,255,.25)';g.fillRect(5,Math.round(mid-i*hh/26),6,1)}
  g.fillStyle=st?'#63ccff':'rgba(255,255,255,.5)';g.beginPath();g.arc(8,mid-clamp(st,-12.5,12.5)*hh/26,3.5,0,7);g.fill();
  g.font='700 9px '+F;g.fillStyle=d.rev?'#ff8f6b':'rgba(255,255,255,.22)';for(let i=0;i<16;i++)g.fillText(d.rev?'‹':'›',x0+(i+.4)*ww/16,H-P.b+15);
  let bx=W-P.r;const badge=(t,c2)=>{g.font='700 9.5px '+F;const tw=g.measureText(t).width+10;bx-=tw;g.fillStyle=c2;g.beginPath();g.rect(bx,y0+5,tw,15);g.fill();g.fillStyle='#0a0c13';g.fillText(t,bx+5,y0+16);bx-=4};
  if(d.mono)badge('MONO','#c9b8ff');if(d.swap)badge('L⇄R','#c9b8ff');if(d.pol)badge('Ø','#c9b8ff');if(st)badge((st>0?'+':'−')+(d.ct?Math.abs(st).toFixed(2):Math.abs(st))+' st','#63ccff');if(d.rev)badge('REVERSED','#ff8f6b');if(Math.abs(c.gain||0)>.05)badge((c.gain>0?'+':'−')+Math.abs(c.gain).toFixed(1)+' dB',col)}
/* clicks in the dock */
fxin.addEventListener('click',e=>{if(!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,d=c.cd=c.cd||{},b=e.target.closest('button');if(!b||!fxin.contains(b))return;
  if(b.dataset.cdvtab){UI.cdvTab=b.dataset.cdvtab;saveUI();renderFx();return}
  if(b.dataset.cdvt){pushUndo();d[b.dataset.cdvt]=!d[b.dataset.cdvt];changed(false);renderFx();return}
  if(b.dataset.cdvfi!=null){pushUndo();const v=b.dataset.cdvfi;if(v==='s'){c.fis=1;c.fic=0}else{delete c.fis;c.fic=+v}changed(false);renderFx();return}
  if(b.dataset.cdvfo!=null){pushUndo();const v=b.dataset.cdvfo;if(v==='s'){c.fos=1;c.foc=0}else{delete c.fos;c.foc=+v}changed(false);renderFx();return}
  if(b.dataset.cdvwm!=null&&c.warp){pushUndo();c.warp.mode=b.dataset.cdvwm;c.warp.mp=1;delete c.warp.am;changed(false);renderFx();return}
  if(b.dataset.cdvs){cdvSpread(b.dataset.cdvs);return}
  const a=b.dataset.cdva;if(a==='norm'){if(typeof normalize==='function')normalize(c);renderFx()}else if(a==='nofade'){pushUndo();c.fi=c.fo=0;changed(false);renderFx()}
  else if(a==='warp'){pushUndo();if(!c.warp)c.warp={on:true,pts:warpDefault(c)};else c.warp.on=!c.warp.on;changed(false);renderFx()}
  else if(a==='wz'&&typeof wzKey==='function'){wzKey()}
  else if(a==='wq'&&c.warp&&c.warp.on){const it=(n,gr,s2)=>({label:n,act:()=>{warpQuantize(c,gr,s2);dirty=true;renderFx()}});openMenu(e.clientX-20,e.clientY+14,[{head:'Quantize: pull the hits onto the grid'},it('1/4',1,1),it('1/8',.5,1),it('1/16',.25,1),it('1/32',.125,1),'-',{head:'Halfway (keeps some feel)'},it('1/8 · 50%',.5,.5),it('1/16 · 50%',.25,.5)])}});
fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('[data-cdvpre]');if(!s||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,v=s.value;
  if(v==='save'){const L=UI.cdvUser=UI.cdvUser||[],d=c.cd||{};L.push({n:'My clip preset '+(L.length+1),o:{st:d.st||0,ct:d.ct||0,rev:!!d.rev,pol:!!d.pol,mono:!!d.mono,swap:!!d.swap,fm:d.fm||0}});saveUI();toast('Saved as “My clip preset '+L.length+'”.');renderFx();return}
  const o=v[0]==='b'?(CDVPRE[+v.slice(1)]||[])[1]:v[0]==='u'?((UI.cdvUser||[])[+v.slice(1)]||{}).o:null;if(!o)return;pushUndo();const d=c.cd=c.cd||{};for(const k of['st','ct','rev','pol','mono','swap','fm'])d[k]=o[k]||0;changed(false);renderFx()});
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-cdvd]');if(!b)return;UI.cdvDock=b.dataset.cdvd;saveUI();renderFx()},true);
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#fxTitle [data-cdvd]');if(!b)return;e.stopPropagation();UI.cdvDock=b.dataset.cdvd;saveUI();renderFx()},true);
/* fade dots on the picture */
fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown||UI.cdvTab==='spread')return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,x=e.offsetX,y=e.offsetY,P=CDVP,ww=cv.clientWidth-P.l-P.r;
  const fx=P.l+(c.fi||0)/c.len*ww,fox=P.l+ww-(c.fo||0)/c.len*ww;let k=null;if(Math.abs(y-P.t)<13){if(Math.abs(x-fx)<10&&(x<=fox||Math.abs(x-fx)<=Math.abs(x-fox)))k='fi';else if(Math.abs(x-fox)<10)k='fo'}if(!k)return;
  e.preventDefault();pushUndo();cv.setPointerCapture(e.pointerId);const mv=ev=>{const X=ev.offsetX-P.l;if(k==='fi')c.fi=clamp(X/ww*c.len,0,c.len-(c.fo||0));else c.fo=clamp((ww-X)/ww*c.len,0,c.len-(c.fi||0));dirty=true;cdvPaint()};
  const up=()=>{cv.removeEventListener('pointermove',mv);cv.removeEventListener('pointerup',up);changed(false);renderFx()};cv.addEventListener('pointermove',mv);cv.addEventListener('pointerup',up)});
/* Spread: Random or a ramp in time order over the selected audio clips (Bitwig's Spread / Chaos idea) */
function cdvSpread(m){const L=cdvSelClips(),sp=UI.cdvSp||{g:3,st:0,ct:10};if(!L.length)return;pushUndo();const n=L.length;
  L.forEach(({c},i)=>{const d=c.cd=c.cd||{};if(m==='reset'){c.gain=0;d.st=0;d.ct=0;return}const u=m==='rnd'?Math.random()*2-1:n<2?0:(m==='up'?-1:1)*(1-2*i/(n-1));
    if(sp.g)c.gain=clamp(+(u*sp.g).toFixed(1),-24,24);if(sp.st)d.st=Math.round(u*sp.st);if(sp.ct)d.ct=Math.round((m==='rnd'?Math.random()*2-1:u)*sp.ct)});
  changed(false);renderFx();toast(m==='reset'?'Gain and pitch reset on '+n+' clips.':'Spread over '+n+' clips.')}
{const st=document.createElement('style');st.textContent=`
#fxin .cdvdev{min-width:760px}#fxin .cdvb{display:flex;gap:14px;align-items:stretch}
#fxin .cdvpic{flex:0 0 300px;display:flex}#fxin .cdvcv{width:300px;height:100%;min-height:130px;border-radius:8px;background:rgba(0,0,0,.28);color:var(--c,#8cf);cursor:default;display:block}
#fxin .cdvside{flex:1 1 auto;display:flex;flex-direction:column;gap:8px;min-width:420px}#fxin .cdvtop{display:flex;gap:10px;align-items:center;flex-wrap:wrap}
#fxin .cdvpre select{max-width:170px}#fxin .cdvtabs{display:flex;gap:4px}#fxin .cdvtgs{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
#fxin .cdvpane .fxk{display:flex!important;flex-direction:row!important;flex-wrap:nowrap;gap:16px;align-items:flex-start;grid-template-columns:none}#fxin .cdvpane .fxk>.kn,#fxin .cdvpane .fxk>.cdvfm{flex:0 0 auto}#fxin .cdvpane{display:flex;flex-direction:column;gap:10px}
#fxin .cdvtabs .acxT.on{background:#63ccff;color:#04121c;opacity:1}#fxin .cdvtabs .acxT{opacity:.8}
#fxin .cdvfm.off{opacity:.38;pointer-events:none}#fxin .cdvlb{opacity:.6;font-size:11px}#fxin .cdvnote{opacity:.7;font-size:11.5px;margin:2px 0;max-width:460px}
#fxin .cdvcv{background:#0a0c13}#fxin .cdvdug{position:relative;left:0;flex:0 0 44px!important;width:44px;padding:0;border-left:1px solid rgba(255,255,255,.07);justify-content:center}
#fxin .cdvdev .tdbtn,#fxin .cdvout .tdbtn{height:24px!important;min-height:24px!important;padding:0 10px!important;border-radius:7px;white-space:nowrap}
#fxin .cdvdev .cdvtg.on,#fxin .cdvdev .cdvsh.on{background:var(--c,#f5c84c);color:#17130a;border-color:transparent}
#fxin .cdvsh{width:34px;padding:0!important;display:inline-flex;align-items:center;justify-content:center}#fxin .cdvsh svg{width:22px;height:14px;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round}
#fxin .cdvro{font-size:11.5px;opacity:.75;padding:0 4px}#fxin .cdvro b{color:#ffd35a;font-weight:700;margin-right:3px}#fxin .cdvdev .cdvwz{color:#63ccff;border-color:rgba(99,204,255,.45)}#fxin .cdvwz kbd{font:inherit;font-size:10px;opacity:.7;margin-left:4px}
#fxin .cdvcap{text-transform:uppercase;letter-spacing:.06em;font-size:10px;font-weight:600;opacity:.55}#fxin .cdvgap{width:8px}
#fxin .cdvout{flex:none;width:176px;min-width:176px;padding:8px 10px;box-sizing:border-box;display:flex;flex-direction:column;gap:7px;align-items:stretch}
#fxin .cdvoh{display:flex;align-items:center;gap:7px;height:24px;font-weight:600;font-size:13px}#fxin .cdvoh i{width:9px;height:9px;border-radius:3px;background:var(--c)}
#fxin .cdvrl{display:flex;align-items:center;gap:6px;font-size:11px;color:#6fe0a0;height:20px}#fxin .cdvrl b{width:7px;height:7px;border-radius:50%;background:currentColor}#fxin .cdvrl.bz{color:#f5c84c}
#fxin .cdvsp{flex:1 1 auto}#fxin .cdvout .cdvtrk{width:100%;text-align:left}
#fxTitle .cdvsw{display:inline-flex;gap:2px;margin:0 8px;vertical-align:middle}#fxTitle .cdvsw button{font:inherit;font-size:11px;padding:2px 9px;border-radius:6px;border:1px solid rgba(255,255,255,.14);background:transparent;color:inherit;opacity:.7;cursor:pointer}
#fxTitle .cdvsw{padding:2px;border-radius:9px;background:rgba(255,255,255,.07)}#fxTitle .cdvsw button{border-color:transparent;border-radius:7px;font-weight:600}#fxTitle .cdvsw button.on{opacity:1;background:#f5c84c;color:#17130a}#fxTitle .cdvtn{height:22px;padding:0 10px;border-radius:12px;background:color-mix(in srgb,var(--c) 20%,transparent)}#fxTitle .cdvtn{font-size:12px;display:inline-flex;align-items:center;gap:6px}#fxTitle .cdvtn i{width:8px;height:8px;border-radius:2px;background:var(--c)}#fxTitle .cdvtn em{opacity:.55;font-style:normal}`;document.head.appendChild(st)}
/* task CDS (15 Dec 2026, design picks): warp markers in the picture (Warp tab): yellow #ffd35a 1 px line + 8 px triangle, white hit ticks 7 px
   at the bottom. Drawn inside cdvPaint (on change only). Drag a marker (Shift = no snap), double-click = marker on the nearest hit, right-click = remove. */
function cdvWarpDraw(g,c,x0,ww,y0,hh){const P=c.warp.pts,X=b=>x0+(b-c.off)/c.len*ww;let O=WRPON.get(c.buf);if(O==null&&!playing)O=wrpOns(c);
  if(Array.isArray(O)){g.fillStyle='rgba(255,255,255,.55)';for(const s of O){const x=X(warpMap(P,s));if(x<x0-1||x>x0+ww+1)continue;g.fillRect(Math.round(x),y0+hh-7,1,7)}}
  for(let i=1;i<P.length-1;i++){const x=X(P[i].b);if(x<x0-4||x>x0+ww+4)continue;const xr=Math.round(x)+.5,on=CDV.wd===i;
    g.fillStyle=on?'#fff3c0':'#ffd35a';g.fillRect(xr-.5,y0,1,hh);g.beginPath();g.moveTo(xr-4,y0);g.lineTo(xr+4,y0);g.lineTo(xr,y0+8);g.closePath();g.fill()}}
function cdvWarpAt(c,cv,x){if(UI.cdvTab!=='warp'||!c.warp||!c.warp.on)return -1;const P=c.warp.pts,ww=cv.clientWidth-CDVP.l-CDVP.r;let bi=-1,bd=6;
  for(let i=1;i<P.length-1;i++){const d=Math.abs(CDVP.l+(P[i].b-c.off)/c.len*ww-x);if(d<bd){bd=d;bi=i}}return bi}
fxin.addEventListener('pointerdown',e=>{if(e.defaultPrevented||e.button!==0)return;const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,i=cdvWarpAt(c,cv,e.offsetX);if(i<0)return;
  e.preventDefault();cv.setPointerCapture(e.pointerId);CDV.wd=i;let mvd=false;const P=c.warp.pts,ww=cv.clientWidth-CDVP.l-CDVP.r,og=c.start-c.off;
  const mv=ev=>{if(!mvd){mvd=true;pushUndo()}let b=c.off+(ev.offsetX-CDVP.l)/ww*c.len;if(!ev.shiftKey)b=snapA(b+og,false)-og;P[i].b=clamp(b,P[i-1].b+.001,P[i+1].b-.001);dirty=true;cdvPaint()};
  const up=()=>{cv.removeEventListener('pointermove',mv);cv.removeEventListener('pointerup',up);CDV.wd=null;if(mvd){changed(false);renderFx()}else cdvPaint()};cv.addEventListener('pointermove',mv);cv.addEventListener('pointerup',up);cdvPaint()});
fxin.addEventListener('contextmenu',e=>{const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,i=cdvWarpAt(c,cv,e.offsetX);if(i<0)return;
  e.preventDefault();e.stopPropagation();pushUndo();c.warp.pts.splice(i,1);changed(false);renderFx()});
fxin.addEventListener('dblclick',e=>{const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown||UI.cdvTab!=='warp')return;const f=findClip(CDV.shown);if(!f||!f.c.warp||!f.c.warp.on)return;const c=f.c,P=c.warp.pts,ww=cv.clientWidth-CDVP.l-CDVP.r,O=WRPON.get(c.buf);
  const xb=s=>CDVP.l+(warpMap(P,s)-c.off)/c.len*ww;let s=null,bd=6,hit=0;if(Array.isArray(O))for(const o of O){const d=Math.abs(xb(o)-e.offsetX);if(d<bd){bd=d;s=o;hit=1}}
  if(s==null)s=wrpInv(P,c.off+(e.offsetX-CDVP.l)/ww*c.len);if(!(s>P[0].s+.002&&s<P[P.length-1].s-.002))return;if(P.some(q=>Math.abs(q.s-s)<.004))return;
  e.preventDefault();pushUndo();let i=1;while(i<P.length-1&&P[i].s<s)i++;const q={s,b:warpMap(P,s)};if(hit)q.hit=1;P.splice(i,0,q);changed(false);renderFx()});
fxin.addEventListener('pointermove',e=>{if(e.buttons||UI.cdvTab!=='warp')return;const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;
  const cu=cdvWarpAt(f.c,cv,e.offsetX)>=0?'ew-resize':'default';if(cv.style.cursor!==cu)cv.style.cursor=cu});
/* hits found / a warp render done: the picture picks it up (its key decides whether anything is drawn) */
{const _wd=warpDone;warpDone=function(){const r=_wd.apply(this,arguments);try{if(CDV.shown)cdvPaint()}catch(e){}return r}}
/* ===== end of task CDV ===== */
