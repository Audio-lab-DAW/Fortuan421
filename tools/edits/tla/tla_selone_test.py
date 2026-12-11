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
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');
   const a={id:'a',kind:'midi',start:0,len:8,notes:[],name:'a',env:{vol:[{b:0,v:.3},{b:4,v:.9},{b:8,v:.4}]},envBox:{vol:{s:0,e:12}}};
   const c2={id:'b',kind:'midi',start:4,len:8,notes:[],name:'b',env:{vol:[{b:0,v:.2},{b:3,v:.8},{b:8,v:.4}]},envCov:{vol:[{by:'b',s:2,e:5,dots:[{b:3,v:.5}],ob:{s:0,e:8},ed:null}]}};
   t.clips=[a,c2];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,xx=b=>X0+(b-V.x)*V.ppb,gy=top+3,r={};
   const click=async(b)=>{arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(xx(b),gy)}));arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(xx(b),gy)}));await sl(60)};
   await click(6.5);r.overlap=[...TL.es];r.ep1=TL.ep.get('b|vol');
   await click(1);r.only=[...TL.es];
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
