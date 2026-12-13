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
  if(tab==='clip')pane=`<div class="fxk">${kn('g','Gain',specD([-24,24,0,'dB']),()=>c.gain||0,v=>{c.gain=v;changed(false)})}${kn('st','Transpose',specD([-24,24,0,'st']),()=>d.st||0,v=>set('st',Math.round(v)))}${kn('ct','Fine',specD([-100,100,0,'ct']),()=>d.ct||0,v=>set('ct',Math.round(v)))}<div class="cdvfm${cdvWse()?'':' off'}" title="${cdvWse()?'Formant: moves the voice character up or down without changing the notes':'Formant comes with the new stretch engine'}">${kn('fm','Formant',specD([-12,12,0,'st']),()=>d.fm||0,v=>{if(cdvWse())set('fm',Math.round(v*2)/2)})}</div></div>
    <div class="cdvtgs">${tg('rev','Reverse','Play the clip backwards (switch it off any time)')}${tg('pol','Polarity','Flip the polarity (phase) of the clip')}${tg('mono','Mono','Sum the clip to mono')}${tg('swap','Swap L/R','Swap the left and right channels')}<button class="tdbtn" data-cdva="norm" title="Set the gain so the loudest peak is at −0.3 dB">Normalize</button></div>`;
  else if(tab==='fades')pane=`<div class="fxk">${kn('fi','Fade in',specD([0,Math.max(.25,c.len/2),0,'f1']),()=>c.fi||0,v=>{c.fi=clamp(v,0,c.len-(c.fo||0));changed(false)})}${kn('fic','In curve',specD([-1,1,0,'x']),()=>c.fic||0,v=>{c.fic=Math.abs(v)<.06?0:v;changed(false)})}${kn('fo','Fade out',specD([0,Math.max(.25,c.len/2),0,'f1']),()=>c.fo||0,v=>{c.fo=clamp(v,0,c.len-(c.fi||0));changed(false)})}${kn('foc','Out curve',specD([-1,1,0,'x']),()=>c.foc||0,v=>{c.foc=Math.abs(v)<.06?0:v;changed(false)})}</div>
    <div class="cdvtgs"><span class="cdvlb">Shape</span>${[['lin','Linear',0],['slow','Slow',.5],['fast','Fast',-.5]].map(([k,l,v])=>`<button class="tdbtn${(c.fic||0)===v&&(c.foc||0)===v?' on':''}" data-cdvfs="${v}">${l}</button>`).join('')}<button class="tdbtn" data-cdva="nofade">No fades</button><span class="cdvlb">lengths in beats</span></div>`;
  else if(tab==='warp'){const W=c.warp,M=CDV_HOOKS.warpModes||[['','Smooth'],['beats','Beats'],['pitch','Re-Pitch']];
    pane=`<div class="cdvtgs"><button class="tdbtn${W&&W.on?' on':''}" data-cdva="warp" title="Stretch the clip to the song tempo with warp markers">Warp ${W&&W.on?'on':'off'}</button>${W&&W.on?M.map(([k,l])=>`<button class="tdbtn${(W.mode||'')===k?' on':''}" data-cdvwm="${k}">${esc(l)}</button>`).join(''):''}</div>
    <p class="cdvnote">${W&&W.on?'Hits and markers: drag them right on the clip. Right-click the clip › Warp markers and quantize for more.':'Turn warp on to fit the clip to the song tempo, then move hits and markers on the clip.'}</p>`}
  else{const sp=UI.cdvSp=UI.cdvSp||{g:3,st:0,ct:10};
    pane=`<p class="cdvnote">${sel.length} audio clip${sel.length===1?'':'s'} selected. Spread gives each one a different gain or pitch: Random, or a ramp in time order.</p><div class="fxk">${ctl('kn','fx:cdv:spg','Gain ±',specD([0,12,3,'dB']),()=>sp.g,v=>{sp.g=v;saveUI()})}${ctl('kn','fx:cdv:spst','Pitch ±',specD([0,12,0,'st']),()=>sp.st,v=>{sp.st=Math.round(v);saveUI()})}${ctl('kn','fx:cdv:spct','Fine ±',specD([0,50,10,'ct']),()=>sp.ct,v=>{sp.ct=Math.round(v);saveUI()})}</div>
    <div class="cdvtgs"><button class="tdbtn" data-cdvs="rnd"${sel.length<2?' disabled':''}>Random</button><button class="tdbtn" data-cdvs="up"${sel.length<2?' disabled':''}>Ramp up</button><button class="tdbtn" data-cdvs="down"${sel.length<2?' disabled':''}>Ramp down</button><button class="tdbtn" data-cdvs="reset">Reset</button></div>`}
  const pre=`<label class="cdvpre">Preset <select data-cdvpre><option value="">${esc(cdvPreName(c))}</option>${CDVPRE.map(([n],i)=>`<option value="b${i}">${esc(n)}</option>`).join('')}${(UI.cdvUser||[]).map((u,i)=>`<option value="u${i}">${esc(u.n)}</option>`).join('')}<option value="save">Save as preset…</option></select></label>`;
  const tabs=`<div class="acxTabs cdvtabs" role="tablist" aria-label="Audio Clip parameters">${CDVTABS.map(([k,n])=>`<button class="acxT${k===tab?' on':''}" role="tab" aria-selected="${k===tab}" data-cdvtab="${k}">${n}</button>`).join('')}</div>`;
  const extra=CDV.devs.map(D=>{try{return D.html?D.html(t,c):''}catch(e){console.warn('task CDV device',D.id,e);return''}}).join('');
  fxin.innerHTML=`<div class="dev cdvdev" data-d="cdv" data-id="${c.id}" style="--c:${t.color}"><div class="devh"><span>Audio Clip</span>${cdvBusy(c)?'<em class="cdvbz">rendering…</em>':''}</div><div class="devb cdvb"><div class="cdvpic"><canvas class="cdvcv" title="The clip after its devices. Drag the dots at the top corners to set the fades."></canvas></div><div class="cdvside"><div class="cdvtop">${pre}${tabs}</div><div class="cdvpane">${pane}</div></div></div></div>${extra}<div class="dev add cdvadd"><span class="cdvnote">More clip devices (gain line, Clip FX, slices, pitch, repair) arrive here.</span></div>`;
  for(const D of fxin.querySelectorAll('.dev'))D._fill=1;paintAll(fxin);VIZ=[];KVIZ=null;IVZ=[];PADEL=[];CDV.pv=null;cdvPaint();
  for(const D of CDV.devs){try{D.wire&&D.wire(t,c,fxin)}catch(e){}}}
function cdvSelClips(){const o=[];const ids=new Set([...(typeof SELCS!=='undefined'?SELCS:[])]);if(selC)ids.add(selC);for(const id of ids){const f=findClip(id);if(f&&!f.c.notes)o.push(f)}return o.sort((a,b)=>a.c.start-b.c.start)}
function cdvPreName(c){const d=c.cd||{};if(!(d.st||d.ct||d.rev||d.pol||d.mono||d.swap||d.fm))return'Clean';const p=CDVPRE.find(([n,o])=>['st','ct','rev','pol','mono','swap','fm'].every(k=>(o[k]||0)==(d[k]||0)));return p?p[0]:'Custom'}
function cdvBusy(c){if(!cdvActive(c))return false;const B=cdvBase(c);return !!B&&!CDV.buf.has(cdvKey(c,B))}
/* the picture: the clip as it sounds now (rendered copy), fades with their curves; drawn on change only */
function cdvPaint(){const cv=CDV.shown&&fxin.querySelector('.cdvcv');if(!cv)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c;
  const bz=fxin.querySelector('.cdvdev .devh');if(bz){const b=cdvBusy(c),e=bz.querySelector('.cdvbz');if(b&&!e)bz.insertAdjacentHTML('beforeend','<em class="cdvbz">rendering…</em>');else if(!b&&e)e.remove()}
  const B=srcView(c),k=[cdvSig(c),c.gain,c.off,c.len,c.fi,c.fo,c.fic,c.foc,B&&B.buf.length,cv.clientWidth,cv.clientHeight,CDV.ver.get(c.id)].join('|');if(CDV.pv===k)return;CDV.pv=k;
  const dpr=(window.devicePixelRatio||1)*(typeof ZOOM==='number'?ZOOM:1),W=cv.clientWidth,H=cv.clientHeight;if(W<4||H<4)return;cv.width=Math.round(W*dpr);cv.height=Math.round(H*dpr);
  const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,W,H);const col=f.t.color||'#8ab4e8';
  g.strokeStyle='rgba(255,255,255,.08)';g.beginPath();g.moveTo(0,H/2+.5);g.lineTo(W,H/2+.5);g.stroke();
  if(B&&B.peaks&&B.full>0){const P=B.peaks,N=P.length/2,ga=Math.pow(10,(c.gain||0)/20),k0=c.off/B.full*N,k1=(c.off+c.len)/B.full*N,fi=c.fi||0,fo=c.fo||0,ki=fadeK(c.fic),ko=fadeK(c.foc);
    g.fillStyle=col;g.globalAlpha=.75;for(let x=0;x<W;x++){const a=Math.floor(k0+(k1-k0)*x/W),b=Math.max(a+1,Math.floor(k0+(k1-k0)*(x+1)/W));let mn=0,mx=0;for(let q=Math.max(0,a);q<Math.min(N,b);q++){if(P[2*q]<mn)mn=P[2*q];if(P[2*q+1]>mx)mx=P[2*q+1]}
      const bt=c.len*x/W,fv=Math.min(fi>0?Math.pow(clamp(bt/fi,0,1),ki):1,fo>0?Math.pow(clamp((c.len-bt)/fo,0,1),ko):1),s=ga*fv*(H/2-6);g.fillRect(x,H/2-Math.min(H/2-2,mx*s),1,Math.max(1,Math.min(H/2-2,mx*s)+Math.min(H/2-2,-mn*s)))}
    g.globalAlpha=1;g.strokeStyle='rgba(255,255,255,.85)';g.lineWidth=1.25;const fx=fi/c.len*W,fox=W-fo/c.len*W;
    g.beginPath();g.moveTo(0,H-2);for(let i=1;i<=24;i++){const u=i/24;g.lineTo(fx*u,H-2-(H-8)*Math.pow(u,ki))}g.lineTo(fox,6);for(let i=1;i<=24;i++){const u=i/24;g.lineTo(fox+(W-fox)*u,6+(H-8)*(1-Math.pow(1-u,ko)))}g.stroke();
    g.fillStyle='#fff';for(const x of[Math.max(5,fx),Math.min(W-5,fox)]){g.beginPath();g.arc(x,6,4,0,7);g.fill()}}
  const d=c.cd||{},tags=[];if(d.st||d.ct)tags.push(((+d.st||0)+(+d.ct||0)/100>0?'+':'')+((+d.st||0)+(+d.ct||0)/100).toFixed(d.ct?2:0)+' st');if(d.rev)tags.push('◀ reversed');if(d.pol)tags.push('Ø');if(d.mono)tags.push('mono');if(d.swap)tags.push('L↔R');
  if(tags.length){g.font='600 11px system-ui,sans-serif';g.fillStyle='rgba(255,255,255,.9)';g.fillText(tags.join('  ·  '),8,H-8)}}
/* clicks in the dock */
fxin.addEventListener('click',e=>{if(!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,d=c.cd=c.cd||{},b=e.target.closest('button');if(!b||!fxin.contains(b))return;
  if(b.dataset.cdvtab){UI.cdvTab=b.dataset.cdvtab;saveUI();renderFx();return}
  if(b.dataset.cdvt){pushUndo();d[b.dataset.cdvt]=!d[b.dataset.cdvt];changed(false);renderFx();return}
  if(b.dataset.cdvfs!=null){pushUndo();c.fic=c.foc=+b.dataset.cdvfs;changed(false);renderFx();return}
  if(b.dataset.cdvwm!=null&&c.warp){pushUndo();c.warp.mode=b.dataset.cdvwm;c.warp.mp=1;delete c.warp.am;changed(false);renderFx();return}
  if(b.dataset.cdvs){cdvSpread(b.dataset.cdvs);return}
  const a=b.dataset.cdva;if(a==='norm'){if(typeof normalize==='function')normalize(c);renderFx()}else if(a==='nofade'){pushUndo();c.fi=c.fo=0;changed(false);renderFx()}
  else if(a==='warp'){pushUndo();if(!c.warp)c.warp={on:true,pts:warpDefault(c)};else c.warp.on=!c.warp.on;changed(false);renderFx()}});
fxin.addEventListener('change',e=>{const s=e.target.closest&&e.target.closest('[data-cdvpre]');if(!s||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,v=s.value;
  if(v==='save'){const L=UI.cdvUser=UI.cdvUser||[],d=c.cd||{};L.push({n:'My clip preset '+(L.length+1),o:{st:d.st||0,ct:d.ct||0,rev:!!d.rev,pol:!!d.pol,mono:!!d.mono,swap:!!d.swap,fm:d.fm||0}});saveUI();toast('Saved as “My clip preset '+L.length+'”.');renderFx();return}
  const o=v[0]==='b'?(CDVPRE[+v.slice(1)]||[])[1]:v[0]==='u'?((UI.cdvUser||[])[+v.slice(1)]||{}).o:null;if(!o)return;pushUndo();const d=c.cd=c.cd||{};for(const k of['st','ct','rev','pol','mono','swap','fm'])d[k]=o[k]||0;changed(false);renderFx()});
fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-cdvd]');if(!b)return;UI.cdvDock=b.dataset.cdvd;saveUI();renderFx()},true);
document.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('#fxTitle [data-cdvd]');if(!b)return;e.stopPropagation();UI.cdvDock=b.dataset.cdvd;saveUI();renderFx()},true);
/* fade dots on the picture */
fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('.cdvcv');if(!cv||!CDV.shown)return;const f=findClip(CDV.shown);if(!f)return;const c=f.c,x=e.offsetX,y=e.offsetY,W=cv.clientWidth;
  const fx=(c.fi||0)/c.len*W,fox=W-(c.fo||0)/c.len*W;let k=null;if(y<22){if(Math.abs(x-Math.max(5,fx))<10)k='fi';else if(Math.abs(x-Math.min(W-5,fox))<10)k='fo'}if(!k)return;
  e.preventDefault();pushUndo();cv.setPointerCapture(e.pointerId);const mv=ev=>{const X=ev.offsetX;if(k==='fi')c.fi=clamp(X/W*c.len,0,c.len-(c.fo||0));else c.fo=clamp((W-X)/W*c.len,0,c.len-(c.fi||0));dirty=true;cdvPaint()};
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
#fxin .cdvtabs .acxT.on{background:rgba(255,255,255,.16);border-bottom:2px solid var(--c,#8cf);opacity:1}#fxin .cdvtabs .acxT{opacity:.75}
#fxin .cdvfm.off{opacity:.38;pointer-events:none}#fxin .cdvlb{opacity:.6;font-size:11px}#fxin .cdvnote{opacity:.7;font-size:11.5px;margin:2px 0;max-width:460px}
#fxin .cdvbz{font-style:normal;opacity:.7;font-size:11px;margin-left:8px}#fxin .cdvadd{display:flex;align-items:center;padding:0 14px;max-width:220px}
#fxTitle .cdvsw{display:inline-flex;gap:2px;margin:0 8px;vertical-align:middle}#fxTitle .cdvsw button{font:inherit;font-size:11px;padding:2px 9px;border-radius:6px;border:1px solid rgba(255,255,255,.14);background:transparent;color:inherit;opacity:.7;cursor:pointer}
#fxTitle .cdvsw button.on{opacity:1;background:rgba(255,255,255,.12)}#fxTitle .cdvtn{font-size:12px;display:inline-flex;align-items:center;gap:6px}#fxTitle .cdvtn i{width:8px;height:8px;border-radius:50%;background:var(--c)}#fxTitle .cdvtn em{opacity:.55;font-style:normal}`;document.head.appendChild(st)}
/* ===== end of task CDV ===== */
