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
  print(ev(pg,"""(async()=>{const t=mkTrack('inst','venom','A','#7ad');const d=()=>[{b:0,v:.3},{b:4,v:.9},{b:8,v:.4}];
   const a={id:'a',kind:'midi',start:0,len:8,notes:[],name:'a',env:{vol:d()}};
   const c2={id:'b',kind:'midi',start:8,len:8,notes:[],name:'b',env:{vol:d()},envCov:{vol:[{by:'b',s:2,e:5,dots:[{b:3,v:.5}],ob:{s:0,e:8},ed:null}]},envBox:{vol:{s:0,e:8}}};
   t.clips=[a,c2];t.lanes=['vol'];S.tracks.push(t);selC='a';layoutRows();renderHeaders();
   asmOpenEnv(t,a,'vol');await new Promise(r=>setTimeout(r,300));const W=ASM.w;W.nb=4;pos=0;W.rk='bars';
   const before=(tlPieces(c2,'vol')||[]).length;
   asmShapeSet('sine');await new Promise(r=>setTimeout(r,300));
   const live={pa:(tlPieces(a,'vol')||[]).length,pb:(tlPieces(c2,'vol')||[]).length,cov:!!(c2.envCov&&c2.envCov.vol)};
   asmRevert();const back={cov:!!(c2.envCov&&c2.envCov.vol)};
   return JSON.stringify({before,live,back})})()"""))
  b.close()
srv.kill();print(errs[:3])
