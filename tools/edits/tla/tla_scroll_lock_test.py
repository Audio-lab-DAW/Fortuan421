import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');const mk=(id,st)=>({id,kind:'midi',start:st,len:8,notes:[],name:id,env:{vol:[{b:0,v:.3},{b:3,v:.9},{b:5,v:.4},{b:8,v:.3}]}});t.clips=[mk('a',0),mk('b',8),mk('c',16)];t.lanes=['vol'];S.tracks.push(t);S.pauto=S.pauto||{};S.pauto['t:'+t.id+':pan']=[{b:2,v:.5},{b:6,v:.9}];t.lanes.push('p:t:'+t.id+':pan');window.__A=t;V.x=-1;V.ppb=60;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(400)
  print(ev(pg,"""(()=>{const A=window.__A,top=AY+TRY[0]+V.th-V.y,res={};let bad=0,n=0;const ref={};
   for(let vx=-1;vx<=20;vx+=0.37){V.x=vx;const Hs=tlLaneHs(A,'vol',top,1600);for(const H of Hs){const song=(H.x-X0)/V.ppb+V.x,key=H.key;n++;if(ref[key]===undefined)ref[key]=[song,H.y-top];else if(Math.abs(ref[key][0]-song)>1e-6||Math.abs(ref[key][1]-(H.y-top))>1e-6)bad++}}
   const Hp=[];for(let vx=-1;vx<=10;vx+=.5){V.x=vx;const Hs=tlLaneHs(A,'p:t:'+A.id+':pan',top+LH,1600);for(const H of Hs)Hp.push(+(((H.x-X0)/V.ppb+V.x)).toFixed(3))}
   return JSON.stringify({n,bad,pSongX:[...new Set(Hp)]})})()"""))
  b.close()
srv.kill();print(errs[:3])
