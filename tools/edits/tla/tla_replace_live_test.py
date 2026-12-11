import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{for(const n of ['A','B']){const t=mkTrack('inst','venom',n,'#7ad');t.clips=[{id:'c'+n,kind:'midi',start:0,len:16,notes:[],name:n}];S.tracks.push(t)}const[A,B]=S.tracks;A.clips[0].env={vol:[{b:2,v:.3},{b:4,v:.9},{b:6,v:.3}]};A.lanes=['vol'];B.clips[0].env={vol:[{b:0,v:.5},{b:3,v:.6},{b:5,v:.7},{b:8,v:.5},{b:12,v:.6}]};B.lanes=['vol'];window.__A=A;window.__B=B;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const[A,B]=[window.__A,window.__B],R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,gx=X0+(3-V.x)*V.ppb,gy=top+3,r={};
   const before=B.clips[0].env.vol.map(q=>q.b);
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));
   const yB=AY+TRY[1]+V.th+LH*.5-V.y;
   for(let i=1;i<=5;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+(i*1.2*V.ppb),gy+(yB-gy)*i/5)}));await sl(30)}
   const el=[...document.body.children].filter(e=>e.style&&e.style.position==='fixed'&&e.querySelector&&e.querySelector('svg')).pop();
   r.rep=TL.E.rep;r.bg=el.style.background;r.bDuring=B.clips[0].env.vol.map(q=>q.b);r.dryB=before.join()===r.bDuring.join();
   arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+6*V.ppb,yB)}));await sl(80);
   r.bAfter=B.clips[0].env.vol.map(q=>q.b);r.A=(A.clips[0].env||{}).vol;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
