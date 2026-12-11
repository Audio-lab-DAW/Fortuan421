# for: task TLA
import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"""(async()=>{const t=mkTrack('inst','venom','A','#7ad');const mk=(id,st,env)=>({id,kind:'midi',start:st,len:4,notes:[],name:id,env:env?{vol:[{b:0,v:.3},{b:4,v:.9}]}:{}});t.clips=[mk('a',0,1),mk('b',4,0)];t.lanes=['vol'];S.tracks.push(t);selC='a';layoutRows();renderHeaders();
   asmOpenEnv(t,t.clips[0],'vol');await new Promise(r=>setTimeout(r,300));const W=ASM.w;W.nb=2;pos=0;
   const bi=asmRanges(W).findIndex(q=>q.k==='bars');const r=asmRanges(W)[bi];
   const o={range:[r.a,r.b],cs:asmCS(W,r).map(c=>c.id)};
   W.rk&&0;return JSON.stringify(o)})()"""))
  b.close()
srv.kill();print(errs[:3])
