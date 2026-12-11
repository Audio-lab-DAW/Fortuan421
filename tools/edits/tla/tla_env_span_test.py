import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and 'Failed to load' not in m.text and errs.append(m.text[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'cA',kind:'midi',start:0,len:16,notes:[],name:'A',env:{vol:[{b:2,v:.3},{b:4,v:.9},{b:6,v:.3}]}}];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const A=window.__A,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},mv=(x,y)=>arr.dispatchEvent(new PointerEvent('pointermove',{bubbles:true,buttons:0,...cl(x,y)}));
   const ia=S.tracks.indexOf(A),top=AY+TRY[ia]+V.th-V.y,c=A.clips[0],r={};
   mv(5,5);await sl(80);r.hvOff=TL.hv;mv(X0+(8-V.x)*V.ppb,top+30);await sl(80);r.hvOn=TL.hv;
   const H=tlLaneHs(A,'vol',top,1e9)[0];r.hit=!!tlTrimHit(H.x,H.y);mv(5,5);await sl(80);r.hitOff=!!tlTrimHit(H.x,H.y);
   const gx=X0+(5-V.x)*V.ppb,gy=top+3;r.grip=!!tlGripHit(gx,gy);
   const drag=async(dxb,mods)=>{arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...mods,...cl(gx,gy)}));for(let i=1;i<=4;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...mods,...cl(gx+dxb*V.ppb*i/4,gy+2)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,...mods,buttons:0,...cl(gx+dxb*V.ppb,gy+2)}));await sl(80)};
   await drag(4,{});r.plain={dots:c.env.vol.map(q=>q.b),span:c.envSpan&&c.envSpan.vol};
   const gx2=X0+(9-V.x)*V.ppb;
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,ctrlKey:true,...cl(gx2,gy)}));for(let i=1;i<=4;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,ctrlKey:true,...cl(gx2-V.ppb*i/4,gy+2)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,ctrlKey:true,buttons:0,...cl(gx2-V.ppb,gy+2)}));await sl(80);
   r.ctrl={dots:c.env.vol.map(q=>q.b),span:c.envSpan&&c.envSpan.vol};
   return JSON.stringify(r)})()"""))
  pg.screenshot(path='/tmp/tlat/e11.png')
  b.close()
srv.kill();print('errors',errs[:6])
