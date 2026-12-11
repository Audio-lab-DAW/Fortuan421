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
  ev(pg,"""(()=>{const a=mkTrack('inst','venom','A','#7ad');a.clips=[{id:'cA',kind:'midi',start:0,len:16,notes:[],name:'A',env:{vol:[{b:2,v:.3},{b:6,v:.9},{b:10,v:.3}]}},{id:'cB',kind:'midi',start:16,len:16,notes:[],name:'B'}];a.lanes=['vol'];S.tracks.push(a);window.__T=a;V.x=-1;V.ppb=20;V.th=60;layoutRows();renderHeaders();dirty=true;selC='cA';pos=0;openEnvEditor(a,a.clips[0],'vol');return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const T=window.__T,[cA,cB]=T.clips,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms)),r={};
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},px=b=>X0+(b-V.x)*V.ppb,gy=AY+TRY[0]+V.th-V.y+3;
   r.before=ASM.w.oe.get('cB')===null;
   const gx=px(3);arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));for(let i=1;i<=6;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+16*V.ppb*i/6,gy)}));await sl(30)}
   r.midA=ASM.w.oe.get('cA');arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+16*V.ppb,gy)}));await sl(150);
   r.afterB=!!ASM.w.oe.get('cB');r.baseNull=ASM.w.base===null;r.dirty=ASM.w.dirty;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print('errors',errs[:6])
