import sys,time,json
import os;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from pfz_h import *
from playwright.sync_api import sync_playwright
MEAS="""(async()=>{const w=ms=>new Promise(r=>AO.nst(r,ms));const out={};
 BGR_HOOKS.play(true,true);await w(3000);
 let pumped=0,pumps=0;const _p=AO.pump;AO.pump=function(){pumps++;pumped+=AO.q.size;return _p.apply(this,arguments)};
 const meas=async(ms)=>{const t0=performance.now(),f0=AO.pcu.fr||0,p0=pumps,q0=pumped;let lt=0;const obs=new PerformanceObserver(l=>{for(const e of l.getEntries())lt+=e.duration});try{obs.observe({entryTypes:['longtask']})}catch(e){}await w(ms);obs.disconnect();const t1=performance.now();return{ltp:ltpFrames(t0,t1).length,batch:(AO.pcu.fr||0)-f0,pumps:pumps-p0,pumpedCbs:pumped-q0,longTaskMs:Math.round(lt),info:BGR_HOOKS.info(),off:AOS.off,net:AOS.net,jobs:[...AOS.jobs],pumpOn:!!AOS.pump}};
 out.front=await meas(4000);
 /* an incidental job the whole time, like render ahead / the loudness map: offline renders one after the other */
 let jobOn=true;(async()=>{while(jobOn){const oc=new OfflineAudioContext(1,44100*30,44100),o=oc.createOscillator();o.connect(oc.destination);o.start();await oc.startRendering()}})();
 /* a job step that waits for 'the next frame' (await style) must keep going while minimised */
 let steps=0;(async()=>{while(jobOn){await new Promise(r=>setTimeout(r,2000));await new Promise(r=>requestAnimationFrame(r));steps++}})();
 /* minimised */
 AOS.left=true;AOS.host={visible:false,minimized:true,focused:false};AOG.db=50;aoEval('host');await w(1500);
 const st0=steps;const NM={};{const _r=window.requestAnimationFrame;window.requestAnimationFrame=function(f){const id=_r.apply(this,arguments);try{if(window.PFZ_HOOKS&&PFZ_HOOKS.st.fr.has(id)){const k=(f.name||'')+' '+String(f).slice(0,90)+' @'+((new Error().stack||'').split(String.fromCharCode(10)).slice(2,6).map(x=>x.trim().replace('https://app.test/','').slice(0,40)).join(' < '));NM[k]=(NM[k]||0)+1}}catch(e){}return id}}out.min=await meas(8000);out.min.jobSteps=steps-st0;out.min.pfz=window.PFZ_HOOKS?PFZ_HOOKS.pumped():null;jobOn=false;out.fresh=Object.entries(NM).sort((a,b)=>b[1]-a[1]).slice(0,12);
 /* behind */
 document.hasFocus=()=>false;AOS.over=false;AOS.inT=-1e9;AOS.host={visible:true,minimized:false,focused:false};aoEval('host');await w(1500);
 {const t0=performance.now();out.behind=await meas(8000);const K=ltpFrames(t0,performance.now()),iv=K.map(j=>LTP.I[j]).sort((a,b)=>a-b),q=f=>iv.length?+iv[Math.min(iv.length-1,Math.floor(iv.length*f))].toFixed(1):null;out.behind.steps=[q(.1),q(.5),q(.9)];out.behind.hz=FPS.real||FPS.hz;out.behind.bg=window.PFZ_HOOKS?{...PFZ_HOOKS.st.bg}:null;out.behind.c=MTC.cap.c;out.behind.n=window.PFZ_HOOKS?PFZ_HOOKS.n():null}
 AOS.host=null;document.hasFocus=()=>true;AOS.left=false;aoEval('host');await w(500);out.back=BGR_HOOKS.info();BGR_HOOKS.play(false);
 __R(out)})().catch(e=>__R('ERR '+e+e.stack))"""
with sync_playwright() as pw:
    b,pg,errs=open_app(pw,sys.argv[1],size=sys.argv[2] if len(sys.argv)>2 else 'normal',ui=sys.argv[3] if len(sys.argv)>3 else None)
    r=run(pg,MEAS)
    if isinstance(r,str): print(r)
    else:
        for k,v in r.items(): print(k,json.dumps(v))
    print('errs',errs[:3]); b.close()
