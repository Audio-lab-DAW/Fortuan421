import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{UI.scale=125;applyScale();for(const n of ['A','B']){const t=mkTrack('inst','venom',n,'#7ad');t.clips=[{id:'c'+n,kind:'midi',start:0,len:16,notes:[],name:n}];S.tracks.push(t)}const A=S.tracks[0];A.clips[0].env={vol:[{b:2,v:.3},{b:4,v:.9},{b:6,v:.3}]};A.lanes=['vol'];window.__A=A;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true;return ZOOM})()""")
  pg.wait_for_timeout(600)
  print(ev(pg,"""(async()=>{const A=window.__A,B=S.tracks[1],z=ZOOM,R=arr.getBoundingClientRect(),cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,gx=X0+(3-V.x)*V.ppb,gy=top+3,r={z};
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));
   arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+37,gy+2)}));await sl(60);
   const el=[...document.body.children].filter(e=>e.style&&e.style.position==='fixed'&&e.querySelector&&e.querySelector('svg')).pop();let bb=el.getBoundingClientRect();
   r.snapX=+(bb.left-R.left).toFixed(1);r.expectedSnapX=+(TL.E.land.x0*z).toFixed(1);r.snapY=+(bb.top-R.top).toFixed(1);r.expectedTopLane=+((AY+TRY[0]+V.th-V.y)*z).toFixed(1);r.w=+(bb.width).toFixed(1);r.expW=+((TL.E.B0.e-TL.E.B0.s)*V.ppb*z).toFixed(1);
   /* to track B */
   const yB=AY+TRY[1]+V.th*.5-V.y;arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+60,yB)}));await sl(60);bb=el.getBoundingClientRect();r.B={top:+(bb.top-R.top).toFixed(1),laneTopB:+((AY+TRY[1]+V.th-V.y)*z).toFixed(1),tt:TL.E.tt.name};
   arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+60,yB)}));await sl(80);r.after=document.body.querySelectorAll('div[style*="fixed"] svg').length;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
