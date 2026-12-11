import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');const mk=(id,st,e)=>({id,kind:'midi',start:st,len:8,notes:[],name:id,env:{vol:e}});
   t.clips=[mk('a',0,[{b:0,v:.3},{b:2,v:.9},{b:4,v:.3},{b:8,v:.4}]),mk('b',8,[{b:0,v:.4},{b:3,v:.8},{b:5,v:.4},{b:8,v:.3}])];t.lanes=['vol'];S.tracks.push(t);V.x=-1;V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;
   const top=AY+TRY[0]+V.th-V.y;const Hs=tlLaneHs(t,'vol',top,1600);const hw=4.5*tlHK().k;return JSON.stringify(Hs.map(h=>({x:Math.round(h.x),bx0:Math.round(h.bx0),bx1:Math.round(h.bx1),inside:h.x-hw>=h.bx0&&h.x+hw<=h.bx1})))})()"""))
  b.close()
srv.kill();print(errs[:3])
