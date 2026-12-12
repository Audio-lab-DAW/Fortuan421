# for: task TLA
import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'a',kind:'midi',start:0,len:8,notes:[],name:'a',env:{vol:[{b:1,v:.3},{b:4,v:.9},{b:6,v:.3}]}}];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,xx=b=>X0+(b-V.x)*V.ppb,gy=top+3,r={};
   const ix=tlIconX(window.__A.clips[0],'vol',tlSpan(window.__A.clips[0],'vol'),1e9);r.ix=ix!==null&&Math.round(xx(8)-ix);
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(ix+4,gy)}));arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(ix+4,gy)}));await sl(300);
   r.open=!!(ASM.w&&ASM.w.ek==='vol');r.es=TL.es.size;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
