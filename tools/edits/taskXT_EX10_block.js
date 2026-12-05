/* ===================== SCRIPT INSTRUMENTS (v0.712, task XT-EX10) =====================
   A device file whose script says "kind instrument" is an instrument: notes in, voices out (docs/script-language.md). The same small language and the same
   compiler as script effects (xtScCompile), so nothing outside the documented names can be reached: no network, no files, no page. Differences:
   given to the script: freq, pitch, vel (every section), gate, age, rel (block: and sample:); sections note: (a key goes down), block:, sample:; header lines
   voices (1 to 16) and tail (seconds the voice goes on after the key is up). Variables and mem[] belong to one voice (mem is 16384 slots).
   One worklet per script and track input holds all voices (xtSiHost): notes start on their sample, a key up releases, the oldest voice is faded out in 10 ms when
   there are too many, bad numbers silence that voice, 6 blocks over 1.5 times a block's duration switch the instrument off (Reset). Its sound always passes the safety
   stage (al-xtsg, EX5) before it reaches the track. The test run plays every voice at once in a Worker (refused above 25% of one core). Hook XT_HOOKS.scripts.instrument. */
const XTSI={later:[],ready:false,PRE:'xi_',COL:'#b583ff',dev:{},GRP:'My instruments'};
const XSIM=new WeakMap(),XSIN=new WeakMap();
const xsiOK=I=>!!I&&typeof I.xs==='string'&&typeof I.preset==='string'&&I.preset.startsWith('xi_');
function xtSiHost(NAME){const now=(typeof performance!=='undefined'&&performance.now)?()=>performance.now():()=>Date.now(),coarse=!(typeof performance!=='undefined'&&performance.now);
 registerProcessor(NAME,class extends AudioWorkletProcessor{
  constructor(o){super();const K=this.k=makeKernel(sampleRate),po=(o&&o.processorOptions)||{};this.t=new Float64Array(K.p.length);for(let i=0;i<this.t.length;i++)this.t[i]=K.p[i]=po.def&&typeof po.def[i]==='number'?po.def[i]:0;
   this.vs=[];this.pend=[];this.seq=0;this.acc=0;this.nb=0;this.strk=0;this.byp=false;this.nan=0;this.dead=false;this.rebuild();
   this.port.onmessage=e=>this.msg(e.data);if(po.msgs)for(const m of po.msgs)this.msg(m)}
  rebuild(){this.free=[];for(let i=this.k.POOL-1;i>=0;i--)this.free.push(i)}
  msg(d){if(!d)return;const K=this.k;
   if(d.p){for(let i=0;i<this.t.length;i++)if(typeof d.p[i]==='number'&&isFinite(d.p[i]))this.t[i]=d.p[i];if(d.sw)for(let i=0;i<this.t.length;i++)K.p[i]=this.t[i]}
   if(d.n)for(const q of d.n)this.pend.push({w:q[0],end:q[0]+q[1],pt:q[2],vl:q[3],tag:q[4]|0});
   if(d.off){const tag=d.off[0],fast=d.off[1];for(const v of this.vs)if(v.tag===tag&&v.gt===1){v.end=-1;if(fast)v.fast=1}for(const q of this.pend)if(q.tag===tag)q.end=-1}
   if(d.x){this.pend.length=0;for(const v of this.vs)if(v.gt===1){v.end=-1;v.fast=1}}
   if(d.reset){this.byp=false;this.strk=0;this.nan=0;this.vs.length=0;this.rebuild()}
   if(d.die)this.dead=true}
  start(q,T){const K=this.k;let act=0;for(const v of this.vs)if(!v.dying)act++;
   while(act>=K.NV){let b=null;for(const v of this.vs){if(v.dying)continue;if(!b||(v.gt===0&&b.gt!==0)||((v.gt===0)===(b.gt===0)&&v.born<b.born))b=v}if(!b)break;b.dying=true;b.gt=0;b.rl=0;b.tl=.01;act--}
   if(!this.free.length){let o=0;for(let i=1;i<this.vs.length;i++)if(this.vs[i].born<this.vs[o].born)o=i;this.free.push(this.vs.splice(o,1)[0].k)}
   const k=this.free.pop(),fq=440*Math.pow(2,(q.pt-69)/12);K.note(k,fq,q.pt,q.vl);
   this.vs.push({k,tag:q.tag,fq,pt:q.pt,vl:q.vl,ag:0,rl:0,gt:1,end:q.end,tl:K.tail,s0:Math.max(0,Math.round((q.w-T)*sampleRate)),born:++this.seq,dying:false,fast:0})}
  process(ins,outs){if(this.dead)return false;const O=outs[0],O0=O[0],O1=O[1]||O[0],n=O0.length,K=this.k,sr=sampleRate,T=currentTime,T1=T+n/sr;O0.fill(0);if(O[1])O1.fill(0);
   if(this.byp)return true;
   const t0=now(),t=this.t,p=K.p;for(let i=0;i<t.length;i++)p[i]+=(t[i]-p[i])*.3;
   if(this.pend.length){this.pend.sort((a,b)=>a.w-b.w);while(this.pend.length&&this.pend[0].w<T1)this.start(this.pend.shift(),T)}
   let nan=0;
   for(let j=this.vs.length-1;j>=0;j--){const v=this.vs[j];let i0=v.s0|0;v.s0=0;if(i0>=n)i0=n-1;let q=0;
    K.block(v.k,v.fq,v.pt,v.vl,v.gt,v.ag,v.rl);
    if(v.gt===1){let so=n;if(v.end<T1)so=Math.max(i0,Math.min(n,Math.round((v.end-T)*sr)));
     q+=K.run(v.k,v.fq,v.pt,v.vl,1,v.ag,0,O0,O1,i0,so,v.tl);v.ag+=(so-i0)/sr;if(so<n){v.gt=0;v.rl=0;v.tl=v.fast?.03:K.tail;i0=so}}
    if(v.gt===0&&i0<n){q+=K.run(v.k,v.fq,v.pt,v.vl,0,v.ag,v.rl,O0,O1,i0,n,v.tl);v.ag+=(n-i0)/sr;v.rl+=(n-i0)/sr}
    if(q){nan+=q;this.vs.splice(j,1);this.free.push(v.k)}else if(v.gt===0&&v.rl>=v.tl){this.vs.splice(j,1);this.free.push(v.k)}}
   if(nan)this.nan+=nan;
   const dt=now()-t0,blk=n/sr*1000;
   if(dt>blk*1.5){this.strk+=1;if(this.strk>=6){this.byp=true;this.vs.length=0;this.rebuild();this.port.postMessage({trip:true})}}else if(this.strk>0)this.strk-=.02;
   this.acc+=dt;this.nb++;if(this.nb>=96){this.port.postMessage({cpu:this.acc/(this.nb*blk),nan:this.nan,coarse,voices:this.vs.length});this.acc=0;this.nb=0}
   return true}})}
/* the test run: every voice at once for one second, off the audio thread */
function xtSiBenchBody(){self.onmessage=e=>{const sr=48000,k=makeKernel(sr);k.p.set(e.data.p);const n=128,O0=new Float32Array(n),O1=new Float32Array(n),NV=k.NV,ag=new Float64Array(NV);let best=1e9,nan=0,peak=0;
  for(let pass=0;pass<3;pass++){const t0=performance.now();for(let q=0;q<NV;q++){const pt=36+q*3;k.note(q,440*Math.pow(2,(pt-69)/12),pt,.8);ag[q]=0}
   for(let b=0;b<375;b++){O0.fill(0);O1.fill(0);for(let q=0;q<NV;q++){const pt=36+q*3,fq=440*Math.pow(2,(pt-69)/12);k.block(q,fq,pt,.8,1,ag[q],0);const r=k.run(q,fq,pt,.8,1,ag[q],0,O0,O1,0,n,k.tail);ag[q]+=n/sr;if(pass===2)nan+=r}
    if(pass===2)for(let i=0;i<n;i++){const a=O0[i]<0?-O0[i]:O0[i];if(a>peak)peak=a}}
   best=Math.min(best,performance.now()-t0)}
  postMessage({ms:best,nan,peak})}}
/* knob values of an instrument in the order of the script's param lines */
function xsiVec(I,r){return r.params.map(p=>{const g=I.xv&&typeof I.xv[p.id]==='number'&&isFinite(I.xv[p.id])?I.xv[p.id]:p.default;return clamp(g,p.min,p.max)})}
function xsiSend(st,m){if(st.node&&!st.dead)st.node.port.postMessage(m);else if(!st.dead)st.q.push(m)}
function xsiFlush(st){const nb=st.nb;if(!nb)return;st.nb=null;xsiSend(st,{n:nb})}
function xsiDrop(c,st){st.dead=true;try{const m=XSIM.get(c);if(m&&m.get(st.key)===st)m.delete(st.key);if(st.node){st.node.port.postMessage({die:1});st.node.disconnect()}if(st.snode)st.snode.disconnect();st.out.disconnect()}catch(e){}}
/* the engine of one script on one track input: a worklet with all its voices, then the safety stage, then the input */
function xsiState(c,key,I){let m=XSIM.get(c);if(!m){m=new Map();XSIM.set(c,m)}const sig=xtScName(I.xs);let st=m.get(key);if(st&&st.sig===sig)return st;if(st)xsiDrop(c,st);
 const r=xtScGet(I.xs);if(!r.ok||!r.inst||!c.audioWorklet||typeof AudioWorkletNode==='undefined')return null;
 const _nr=NREC;NREC=null;let out;try{out=c.createGain();out.connect(key)}finally{NREC=_nr}
 st={q:[],node:null,snode:null,out,sig,r,key,nb:null,dead:false,I,vs:'',sg:{gr:1,nan:0,trips:0,muted:false,held:false},cost:{live:null,coarse:false,trip:false,nan:0,pre:null,ops:r.opsTotal||0,voices:0,peak:null}};m.set(key,st);
 const off=typeof OfflineAudioContext!=='undefined'&&c instanceof OfflineAudioContext;
 const mk=async()=>{try{await wlLoad(c);const pre=await xtScBench(I.xs,null);st.cost.pre=pre.pct!=null?pre.pct:null;st.cost.peak=pre.peak;
   if(pre.timeout||(pre.pct!=null&&pre.pct>XT_SC.MAXPRE)){st.fail='This instrument is too heavy: one second with every voice sounding took '+(pre.timeout?'more than 4 seconds':Math.round(pre.ms)+' ms')+' to work out.';if(c===ctx)toast('"'+(PRESETS[I.preset]?PRESETS[I.preset].name:'Script instrument')+'": '+st.fail);return}
   c._xtScP=c._xtScP||{};if(!c._xtScP[sig]){const u=URL.createObjectURL(new Blob([xtScModule(r,sig)],{type:'text/javascript'}));c._xtScP[sig]=c.audioWorklet.addModule(u).then(()=>URL.revokeObjectURL(u),e=>{URL.revokeObjectURL(u);delete c._xtScP[sig];throw e})}
   await c._xtScP[sig];if(st.dead)return;
   const n=new AudioWorkletNode(c,sig,{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{def:xsiVec(I,r),msgs:off?st.q.splice(0):[]}}),
    s=new AudioWorkletNode(c,'al-xtsg',{numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[2],channelCount:2,channelCountMode:'explicit'});
   n.port.onmessage=e=>{const x=e.data||{};if(x.cpu!=null){st.cost.live=x.cpu*100;st.cost.coarse=!!x.coarse;st.cost.nan=x.nan|0;st.cost.voices=x.voices|0}if(x.trip&&!st.cost.trip){st.cost.trip=true;if(c===ctx)toast('"'+(PRESETS[I.preset]?PRESETS[I.preset].name:'Script instrument')+'" was switched off: it kept taking longer than one block. Press Reset safety to try again.')}};
   s.port.onmessage=e=>{Object.assign(st.sg,e.data||{})};
   n.connect(s);s.connect(out);st.node=n;st.snode=s;for(const q of st.q.splice(0))n.port.postMessage(q)}catch(e){st.fail=String(e&&e.message||e)}};
 const pr=mk();if(off)(c._xtuQ=c._xtuQ||[]).push(pr);return st}
function xsiPlay(c,I,ch,p,w,dur,v,tag){const key=ch.triv?ch.dest:ch.in,st=xsiState(c,key,I);if(!st)return null;
 const vec=xsiVec(I,st.r),vs=vec.join(',');if(vs!==st.vs){st.vs=vs;xsiSend(st,{p:vec,sw:c===ctx?0:1})}
 const note=[w,Math.max(.005,dur),p,Math.max(0,Math.min(1.5,v)),tag||0];
 if(c===ctx){st.I=I;XSIN.set(I,p);if(!st.nb){st.nb=[];queueMicrotask(()=>xsiFlush(st))}st.nb.push(note);reg(c,st.stub||(st.stub={stop(){st.nb=null;xsiSend(st,{x:1})},onended:null}));
  if(!ch.triv&&!st.tmo)st.tmo=setTimeout(()=>xsiDrop(c,st),Math.max(0,(ch.end-c.currentTime)*1000)+20000)}
 else xsiSend(st,{n:[note]});
 hitMark(c,I,w,p,tag?.3:dur);return st}
/* a knob moved: held notes follow */
function xsiPush(I){if(!ctx)return;const m=XSIM.get(ctx);if(!m)return;for(const st of m.values())if(st.I===I){const vec=xsiVec(I,st.r);st.vs=vec.join(',');xsiSend(st,{p:vec})}}
/* the Reset safety button: switches the instrument and its safety stage on again */
function xsiReset(I){if(!ctx)return;const m=XSIM.get(ctx);if(!m)return;for(const st of m.values())if(st.I===I){st.cost.trip=false;if(st.node)st.node.port.postMessage({reset:1});if(st.snode)st.snode.port.postMessage({reset:1})}}
/* the instrument in the device frame: the cost bars, the knobs from the script's param lines */
function xsiDev(t,I,kn){const r=xtScGet(I.xs),P=PRESETS[I.preset]||{name:'Script instrument'},thumb=typeof IBCTX!=='undefined'&&!!IBCTX;
 const knobs=r.ok?r.params.map(p=>kn('xs:'+p.id,p.name,specD(p.curve==='log'?[p.min,p.max,p.default,p.unit,1]:[p.min,p.max,p.default,p.unit]),()=>I.xv&&typeof I.xv[p.id]==='number'?I.xv[p.id]:p.default,v=>{(I.xv=I.xv||{})[p.id]=v;xsiPush(I);changed(false)})).join(''):'';
 const msg=r.ok?'':'<div class="xsie" style="color:#ff7a59;font-size:11px;padding:4px 8px">'+esc((r.errs&&r.errs[0])||'The script does not compile.')+'</div>';
 const rst=r.ok&&!thumb?'<button class="smtg" data-xsi="reset" title="Let the instrument sound again after the safety stage or the watchdog switched it off">Reset safety</button>':'';
 return instShell(t,I,esc(P.name),`<div class="pzc"><canvas class="ivz" data-k="xsi_main" title="The cost of this script: steps per sample, the test run, and live. Click to hear a note." style="width:${thumb?560:380}px;height:${thumb?150:96}px"></canvas></div>${msg}<div class="pzks"><div class="pars p6 pzk">${knobs}</div>${rst}</div>`,'pzd xsid')}
function xsiFind(I){try{const m=XSIM.get(ctx);if(m)for(const s of m.values())if(s.I===I||s.sig===xtScName(I.xs))return s}catch(e){}return null}
function xsiDraw(g,w,h,I){const L=lkT(),st=xsiFind(I);g.fillStyle='#0a0b0f';g.fillRect(0,0,w,h);txt(g,'SCRIPT INSTRUMENT',10,14,XTSI.COL,9);
 if(st&&st.fail)txt(g,st.fail.slice(0,60),w/2,h/2,'#ff7a59',9,'center');
 else if(st&&st.sg&&st.sg.held)txt(g,'Muted until you press Reset safety',w-8,14,'#ff7a59',9,'right');else if(st&&st.sg&&st.sg.muted)txt(g,'The safety stage muted this instrument',w-8,14,'#ff7a59',9,'right');
 else txt(g,(st?st.cost.voices:0)+' voices sounding',w-8,14,L.mut,9,'right');
 xtScMeter(g,w,h,{script:I.xs},{dv:{cost:st?st.cost:null}})}
/* the file of an instrument becomes an instrument in the browser (group My instruments); the key is xi_<id> */
function xtSiKey(d){return XTSI.PRE+String(d.id).replace(/[^a-z0-9]/g,'_')}
function xtSiReg(d,o){const key=xtSiKey(d);if(!XTSI.ready){XTSI.later.push([d,o]);return key}
 const xv={};for(const p of d.params)xv[p.id]=p.default;const pre={default:{n:'Default',xv:Object.assign({},xv)}};
 for(const[k,v]of Object.entries(d.presets||{}))pre['p_'+k]={n:String(v[0]).slice(0,30),xv:xtDvVals(d,v[1])};
 PRESETS[key]={name:d.name,cat:'Synths',desc:(d.author?'By '+d.author+'. ':'')+'A script instrument from a file (version '+d.version+'). Every sound passes the safety limiter.',gain:1,a:.005,d:.2,s:.7,r:Math.min(4,d.tail||.3),xs:d.script,xv:Object.assign({},xv),ipk:'default'};
 IPRE[key]=[pre,k=>({xv:Object.assign({},pre[k]?pre[k].xv:xv)})];
 LOGO[key]=[XTSI.COL,'#4cc9f0','<path d="M6 30c5-14 9-14 14 0s9 14 14 0" stroke-width="2.2" fill="none"/><path d="M10 38h28" stroke-width="2"/>','MINE'];
 PZDEV[key]=xsiDev;XTSI.dev[key]=d;
 let g=IBG.find(x=>x[0]===XTSI.GRP);if(!g){g=[XTSI.GRP,XTSI.COL,[]];IBG.push(g)}if(!g[2].includes(key))g[2].push(key);return key}
/* a project that holds an instrument this browser has not got: it is made again from the script saved with the track */
function xsiHeal(St){let n=0;for(const t of(St&&St.tracks)||[]){const I=t&&t.inst;if(!I||typeof I.preset!=='string'||!I.preset.startsWith('xi_')||PRESETS[I.preset]||typeof I.xs!=='string')continue;
  const r=xtScGet(I.xs);if(!r.ok||!r.inst)continue;xtSiReg({id:I.preset.slice(3),name:String(r.name||'Script instrument').slice(0,40),author:'',version:'1.0.0',params:r.params.map(p=>Object.assign({},p)),presets:{},script:I.xs,tail:r.tail,voices:r.voices},null);n++}return n}
/* the test run in words: plays a chord through the real engine and the safety stage off the audio thread */
async function xtSiTest(src,vals){const r=xtScGet(src);if(!r||!r.ok||!r.inst)return{ok:false,level:'broken',sentence:'The script does not compile as an instrument.'};
 const sr=44100,c=new OfflineAudioContext(2,sr*1.5,sr),I={preset:'xi_test',xs:src,xv:vals||{},name:'Test'},ch={triv:false,dest:c.destination,in:c.destination,end:9};
 for(const p of[48,55,60,64])xsiPlay(c,I,ch,p,.05,.8,.8,0);
 let o;try{o=await c.startRendering()}catch(e){return{ok:false,level:'broken',sentence:'The instrument could not be built: '+(e&&e.message||e)}}
 const st=XSIM.get(c)&&XSIM.get(c).get(c.destination);if(st&&st.fail)return{ok:false,level:'broken',sentence:st.fail};
 const L=o.getChannelData(0);let pk=0,nan=0;for(let i=0;i<L.length;i++){const a=L[i];if(!(a>-1e9&&a<1e9)){nan++;continue}const m=a<0?-a:a;if(m>pk)pk=m}
 const pdb=pk>1e-9?20*Math.log10(pk):-Infinity,round=x=>Math.round(x*10)/10,pr=await xtScBench(src,null);let level,sentence;
 if(nan){level='broken';sentence='The instrument makes broken numbers ('+nan+' in the test).'}else if(pk<1e-6){level='silent';sentence='The instrument made no sound in the test.'}
 else if(pk>Math.pow(10,XT_SG.CEIL_DB/20)-1e-4){level='loud';sentence='The instrument is loud ('+round(pdb)+' dB in the test). The safety limiter holds it at '+XT_SG.CEIL_DB+' dB.'}else{level='ok';sentence='The instrument passed the test (a four-note chord, loudest '+round(pdb)+' dB).'}
 sentence+=' Script: '+(r.opsTotal||0)+' steps per sample and voice, '+r.voices+' voices, test run '+(pr&&pr.pct!=null?(pr.pct<.1?'under 0.1':pr.pct.toFixed(1))+'% of one core with every voice sounding.':'not measured.');
 return{ok:level==='ok'||level==='loud'||level==='silent',level,sentence,peakDb:pdb,nan}}
const XTSI_STARTER='name My instrument\nkind instrument\nvoices 8\ntail 0.4\nparam tone 0..100 = 40 %\nparam level 0..100 = 70 %\n\nnote:\n  ph = 0;\n\nsample:\n  ph = ph + freq / sr;  ph = ph - floor(ph);\n  s = sin(2 * pi * ph) + tone / 100 * sin(4 * pi * ph);\n  e = exp(-rel * 8);\n  out0 = s * 0.5 * e * vel * level / 100;\n';
/* the library: an instrument file is kept with the others in My devices, but it is made as an instrument, not as an effect */
{const _r=xtuReg;xtuReg=function(d,o){if(d&&d.kind==='instrument')return xtSiReg(d,o);return _r.apply(this,arguments)}}
{const _h=xtuHeal;xtuHeal=function(St){const n=_h.apply(this,arguments);try{return n+(XTSI.ready?xsiHeal(St):0)}catch(e){return n}}}
{const _w=xtIcWhat;xtIcWhat=function(d){if(d&&d.kind==='instrument')return'A script instrument: '+d.params.length+' knob'+(d.params.length===1?'':'s')+', '+d.voices+' voices, a small script in the safe language (no network, no files, no access to the page).';return _w.apply(this,arguments)}}
function xtSiInit(){if(XTSI.ready)return true;XTSI.ready=true;
 PL2.xsi_main=(g,w,h,I)=>{if(xsiOK(I))xsiDraw(g,w,h,I)};
 const _s=synth0;synth0=function(c,I,dest,p,w,dur,v){if(xsiOK(I)){if(c.audioWorklet){if(PVCH&&!CAPTS)xsiPlay(c,I,PVCH,p,w,dur,v);else xsiPlay(c,I,{triv:false,dest,in:dest,end:w+dur+(I.r||1)+9},p,w,dur,v,0)}return}return _s.apply(this,arguments)};
 const _v=voiceOn;voiceOn=function(t,p,v){if(t&&xsiOK(t.inst)){ensureCtx();if(ctx.state!=='running')ctx.resume();let N=NODES.get(t.id);if(!N){syncGraph();N=NODES.get(t.id)}if(!N)return null;
   const tag=PVTAG++,st=xsiPlay(ctx,t.inst,{triv:true,dest:N.in,in:N.in,end:0},p,ctx.currentTime+.003,3600,v||.85,tag);if(!st)return null;xsiFlush(st);return{off(fast){xsiSend(st,{off:[tag,fast?1:0]})}}}return _v.apply(this,arguments)};
 const _pv=preview;preview=function(t,p,v){if(t&&t.inst&&xsiOK(t.inst)&&(p==null||p===60))return _pv.call(this,t,XSIN.get(t.inst)??60,v);return _pv.apply(this,arguments)};
 fxin.addEventListener('click',e=>{const b=e.target.closest&&e.target.closest('[data-xsi]');if(!b)return;const t=curT();if(!t||!xsiOK(t.inst))return;if(b.dataset.xsi==='reset'){xsiReset(t.inst);toast('Instrument and safety stage reset')}});
 fxin.addEventListener('pointerdown',e=>{const cv=e.target.closest&&e.target.closest('canvas.ivz[data-k=xsi_main]');if(!cv||e.button!==0)return;const t=curT();if(!t||!xsiOK(t.inst))return;e.stopImmediatePropagation();e.preventDefault();preview(t,60,.9)},true);
 for(const[d,o]of XTSI.later.splice(0))xtSiReg(d,o);try{xsiHeal(S)}catch(e){}
 try{SCA.push({id:'device.newInstrument',g:'view',l:'New script instrument in My devices',d:'',ic:'M10 4v12M4 10h12',run:()=>{xtuAdd(JSON.stringify({format:'audiolab.device',formatVersion:1,id:'user.my-instrument',name:'My instrument',kind:'instrument',script:XTSI_STARTER}),true);toast('"My instrument" is in the instrument browser, group My instruments.');return true}});SCM.set('device.newInstrument',SCA[SCA.length-1])}catch(e){}
 XT_HOOKS.scripts.instrument={test:xtSiTest,play:xsiPlay,state:xsiState,heal:xsiHeal,starter:XTSI_STARTER,key:xtSiKey,limits:XTSI};
 return true}
