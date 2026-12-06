/* v0.000 (task NP 26, lane V): Capture's sound buffer ("keep what you just heard") from 421Thalamus (alengine 0.98). Before: the
   buffer listening to the master tapped the web engine's master, which is silent (or asleep, task PW) while 421Thalamus plays,
   so "Keep the last N seconds" kept silence. Now, with an engine that answers 'caps' with retro and a shell that has
   nativeEngine.retro, the master buffer lives in the engine: the new command 'retro' keeps the last N seconds at the meters'
   point (after the master chain, before Mono/Dim and the click, as the web tap), answers the panel's peaks, and the shell
   reads the last seconds back (al:native-retro). The page's buffer node is then a stand-in whose port answers 'peaks' and
   'get' from the engine, so the panel, the waveform and Keep work as before. A keep-alive every 2 s moves the buffer to the
   engine when 421Thalamus comes up and back to the web engine when it goes. The input buffer stays in the web engine (it
   reads the microphone itself). 421Thalamus off, an older engine or shell: as before; the web engine is unchanged. */
const NPRT={caps:null,busy:false,at:0,eng:null,n:0,err:0};
function npRtApi(){if(!(typeof NBE!=='undefined'&&NBE.on&&NBE.ready))return null;let A=null;try{A=nbApi()}catch(e){}return A&&A.cmd&&typeof A.retro==='function'?A:null}
function npRtOk(){const A=npRtApi();if(!A){NPRT.caps=null;NPRT.eng=null;return false}if(NPRT.eng!==A){NPRT.eng=A;NPRT.caps=null}
  if(NPRT.caps===null&&!NPRT.busy&&performance.now()-NPRT.at>3000){NPRT.busy=true;NPRT.at=performance.now();
    Promise.resolve().then(()=>A.cmd('caps')).then(r=>{NPRT.caps=!!(r&&r.ok&&r.retro)}).catch(()=>{NPRT.caps=false}).finally(()=>{NPRT.busy=false})}
  return NPRT.caps===true}
/* the stand-in for the al-retro worklet: its port answers 'peaks' and 'get' as the worklet's would */
function npRtNode(sec){const A=npRtApi(),me={np:true,sec,A,port:{onmessage:null,postMessage(d){npRtMsg(me,d)}}};return me}
async function npRtMsg(me,d){const A=me.A;if(!d||!A)return;const tell=x=>{try{capMsg({data:x})}catch(e){}};
  try{if(d.t==='peaks'){const r=await A.cmd('retro',{sec:me.sec,peaks:Math.max(1,Math.min(4000,d.b|0||300))});if(r&&r.ok&&Array.isArray(r.p)&&RBUF.node===me)tell({t:'peaks',p:Float32Array.from(r.p),f:+r.fill||0})}
    else if(d.t==='get'){const want=Math.max(0,(+d.n||0)/(ctx?ctx.sampleRate:48000));let r=null;try{r=await A.retro({sec:Math.min(me.sec,want)})}catch(e){r=null}
      let L=new Float32Array(0),R=L;if(r&&r.ok&&r.L&&r.L.length){L=r.L instanceof Float32Array?r.L:Float32Array.from(r.L);R=r.R instanceof Float32Array?r.R:Float32Array.from(r.R);
        const to=ctx?ctx.sampleRate:+r.rate,fr=+r.rate||to;if(to&&fr&&Math.abs(to-fr)>.5){L=npRtRs(L,fr,to);R=npRtRs(R,fr,to)}}
      else NPRT.err++;tell({t:'buf',L,R})}}catch(e){NPRT.err++;if(d.t==='get')tell({t:'buf',L:new Float32Array(0),R:new Float32Array(0)})}}
/* another rate than the page's: linear, only so the clip keeps its length and pitch */
function npRtRs(x,fr,to){const n=Math.max(0,Math.floor(x.length*to/fr)),y=new Float32Array(n),k=fr/to;for(let i=0;i<n;i++){const p=i*k,j=Math.floor(p),f=p-j,a=x[j]||0,b=j+1<x.length?x[j+1]:a;y[i]=a+(b-a)*f}return y}
function npRtOff(){const nd=RBUF.node;if(nd&&nd.np){try{nd.A&&nd.A.cmd('retro',{sec:0}).catch(()=>{})}catch(e){}RBUF.node=null}}
{const _l=capListen;capListen=async function(src){
    if(src==='master'&&npRtOk()&&!RBUF.starting){RBUF.starting=true;try{capUnhook();RBUF.node=null;const nd=npRtNode(RBUF.sec),r=await nd.A.cmd('retro',{sec:RBUF.sec});
        if(!(r&&r.ok&&r.sec>0))throw new Error(r&&r.error||'421Thalamus kept no sound buffer');RBUF.node=nd;RBUF.src='master';UI.retroSrc='master';UI.retroOn=true;saveUI();RBUF.ready=true;NPRT.n++}
      catch(e){RBUF.starting=false;NPRT.caps=false;NPRT.at=performance.now();return _l.apply(this,arguments)}RBUF.starting=false;capPaint();return}
    if(RBUF.node&&RBUF.node.np){capUnhook();RBUF.node=null}return _l.apply(this,arguments)}}
{const _u=capUnhook;capUnhook=function(){const nd=RBUF.node;if(nd&&nd.np){npRtOff();RBUF.src=null;return}return _u.apply(this,arguments)}}
/* 421Thalamus came up or went: the master buffer follows it; an engine that restarted gets its ring back */
setInterval(()=>{try{if(RBUF.starting||RBUF.src!=='master')return;const nd=RBUF.node,ok=npRtOk();
  if(nd&&nd.np){if(!ok||nd.A!==npRtApi()){capUnhook();RBUF.node=null;capListen('master')}else nd.A.cmd('retro',{sec:nd.sec}).catch(()=>{})}
  else if(ok&&nd){capUnhook();RBUF.node=null;capListen('master')}}catch(e){}},2000);
/* end of task NP 26 */
