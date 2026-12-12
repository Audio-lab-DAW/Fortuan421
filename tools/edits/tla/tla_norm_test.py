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
  print(ev(pg,"""(async()=>{const t=mkTrack('inst','venom','A','#7ad');
   const a={id:'a',kind:'midi',start:0,len:8,notes:[],name:'a',env:{vol:[{b:4,v:.9},{b:0,v:.3}]},envCov:{vol:[{by:'gone',s:2,e:5,dots:[],ob:null,ed:null},{by:'a',s:3,e:3,dots:[]},{by:'a',s:2,e:5,dots:[]}]},envBox:{vol:{s:0,e:8}},envFull:{vol:{full:[{b:0,v:1}],sig:'x'}}};
   const e={id:'e',kind:'midi',start:8,len:8,notes:[],name:'e',env:{vol:[]},envCov:{vol:[{by:'a',s:1,e:2,dots:[]}]},envBox:{vol:{s:1,e:3}}};
   t.clips=[a,e];t.lanes=['vol'];S.tracks.push(t);
   const n=tlNormAll(),n2=tlNormAll();
   return JSON.stringify({n,n2,a:a.env.vol.map(q=>q.b),cov:a.envCov.vol.length,full:!!a.envFull,e:[!!e.envCov,!!e.envBox]})})()"""))
  b.close()
srv.kill();print(errs[:3])
