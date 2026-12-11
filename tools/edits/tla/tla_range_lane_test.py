import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"""(async()=>{const t=mkTrack('inst','venom','A','#7ad');const mk=(id,st)=>({id,kind:'midi',start:st,len:8,notes:[],name:id,env:{vol:[{b:0,v:.3},{b:4,v:.9},{b:8,v:.3}]}});t.clips=[mk('a',0),mk('b',12),mk('c',24)];t.lanes=['vol'];S.tracks.push(t);V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true;
   asmOpenEnv(t,t.clips[0],'vol');await new Promise(r=>setTimeout(r,300));const W=ASM.w;W.nb=2;W.rk='bars';const out={};
   for(const ph of [2,10,20,40]){pos=ph;const r=asmRange();W.phk=undefined;asmRender();await new Promise(r=>setTimeout(r,250));const bx=document.getElementById('asmBoxW');const B=bx&&bx.firstChild;out['ph'+ph]={r:[r.a,r.b],dots:asmArr(W).length,box:B?B.style.display+' w'+Math.round(parseFloat(B.style.width)||0):'none'}}
   return JSON.stringify(out)})()"""))
  b.close()
srv.kill();print(errs[:3])
