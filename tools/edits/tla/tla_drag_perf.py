import subprocess,time,sys
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page()
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{for(const n of ['A','B','C','D']){const t=mkTrack('inst','venom',n,'#7ad');t.clips=[{id:'c'+n,kind:'midi',start:0,len:32,notes:[],name:n}];S.tracks.push(t)}const A=S.tracks[0];A.clips[0].env={vol:[{b:2,v:.3},{b:4,v:.9},{b:6,v:.3},{b:10,v:.8}]};A.lanes=['vol'];window.__A=A;V.x=-1;V.ppb=20;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const A=window.__A,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,gx=X0+(3-V.x)*V.ppb,gy=top+3;
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));
   const frames=[];let last=performance.now(),run=true;const loop=()=>{const n=performance.now();frames.push(n-last);last=n;if(run)requestAnimationFrame(loop)};requestAnimationFrame(loop);
   const sync=[];const yEnd=AY+TRY[3]+V.th*.5-V.y;
   for(let i=1;i<=60;i++){const t0=performance.now();arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+i*6,gy+(yEnd-gy)*i/60)}));sync.push(performance.now()-t0);await new Promise(r=>requestAnimationFrame(r))}
   run=false;arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+360,yEnd)}));await sl(100);
   const f=frames.slice(2),avg=a=>a.reduce((x,y)=>x+y,0)/a.length;
   return JSON.stringify({syncAvg:+avg(sync).toFixed(2),syncMax:+Math.max(...sync).toFixed(1),frameAvg:+avg(f).toFixed(1),frameMax:+Math.max(...f).toFixed(1),slow:f.filter(x=>x>25).length,n:f.length,first:f.slice(0,4).map(x=>+x.toFixed(0))})})()"""))
  b.close()
srv.kill()
