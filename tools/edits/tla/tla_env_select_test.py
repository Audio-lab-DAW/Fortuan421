import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');const mk=(id,st)=>({id,kind:'midi',start:st,len:8,notes:[],name:id,env:{vol:[{b:1,v:.3},{b:4,v:.9},{b:6,v:.3}]}});t.clips=[mk('a',0),mk('b',16)];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const A=window.__A,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,xx=b=>X0+(b-V.x)*V.ppb,gy=top+3,r={};
   const click=async(b,mods={})=>{arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...mods,...cl(xx(b),gy)}));arr.dispatchEvent(new PointerEvent('pointerup',{...o,...mods,buttons:0,...cl(xx(b),gy)}));await sl(50)};
   await click(2.5);r.s1=[...TL.es];await click(18.5,{shiftKey:true});r.s2=[...TL.es];
   const a0=A.clips[0].env.vol.map(q=>q.b),b0=A.clips[1].env.vol.map(q=>q.b);
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(xx(2.5),gy)}));for(let i=1;i<=4;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(xx(2.5)+i*15,gy+1)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(xx(2.5)+60,gy)}));await sl(80);
   r.a=A.clips[0].env.vol.map(q=>q.b);r.b=A.clips[1].env.vol.map(q=>q.b);r.boxA=JSON.stringify(A.clips[0].envBox);r.shift=r.a[0]-a0[0];r.shiftB=r.b[0]-b0[0];
   arr.dispatchEvent(new KeyboardEvent('keydown',{key:'Delete',bubbles:true,cancelable:true}));r.afterDel=[A.clips[0].env.vol,A.clips[1].env.vol].map(x=>x?x.length:0);r.esAfter=TL.es.size;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
