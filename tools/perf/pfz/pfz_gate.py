import sys,json
import os;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from pfz_h import *
from playwright.sync_api import sync_playwright
CODE="""(()=>{const out={};const sim=(on,lo,hi)=>{UI.pfzBg=on;const was=BGR.on,r0=FPS.real,c0=MTC.cap.c;BGR.on=true;FPS.real=240;const vs=1000/240;let seed=7;const rnd=()=>(seed=(seed*16807)%2147483647)/2147483647;
  let c=(lo+hi)/2,last=0;const iv=[];PFZ_HOOKS.st.bg.la=0;PFZ_HOOKS.st.bg.n=0;try{OMT_HOOKS.st.la=0}catch(e){}
  for(let i=1;i<240*20;i++){const now=1e6+i*vs;MTC.cap.c=c;if(pr3DynGate(now)){if(last)iv.push(now-last);last=now;const d=lo+(hi-lo)*rnd();c=c*.9+d*.1}}
  BGR.on=was;FPS.real=r0;MTC.cap.c=c0;const h={};for(const v of iv){const k=v.toFixed(1);h[k]=(h[k]||0)+1}const m=iv.reduce((a,b)=>a+b,0)/iv.length;let ch=0;for(let i=1;i<iv.length;i++)if(Math.abs(iv[i]-iv[i-1])>1)ch++;
  return{fps:+(1000/m).toFixed(1),stepChanges:ch,hist:h}};
 for(const[lo,hi]of[[10,20],[24,30],[28,40],[30,46],[38,44]]){out[lo+'-'+hi+' old']=sim(false,lo,hi);out[lo+'-'+hi+' new']=sim(true,lo,hi)}
 delete UI.pfzBg;__R(JSON.stringify(out))})()"""
with sync_playwright() as pw:
    b,pg,errs=open_app(pw,sys.argv[1],size=None)
    for k,v in json.loads(run(pg,CODE)).items(): print(k,json.dumps(v))
    print(errs[:2]); b.close()
