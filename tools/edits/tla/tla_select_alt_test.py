import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'a',kind:'midi',start:0,len:16,notes:[],name:'a',env:{vol:[{b:2,v:.3},{b:5,v:.8},{b:8,v:.4},{b:12,v:.7}]}}];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const A=window.__A,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,c=A.clips[0],r={},D=tlD('vol'),vy=v=>top+3+D+(1-v)*(LH-6-D),xx=b=>X0+(b-V.x)*V.ppb;
   const rc=(b,sh)=>arr.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,shiftKey:!!sh,...cl(xx(b),vy(c.env.vol.find(q=>q.b===b).v))}));
   rc(5);rc(8,true);r.sel=TL.sel.size;
   const H=tlLaneHs(A,'vol',top,1600)[0];r.hsel=H.sel;r.hn=H.pts.length;
   arr.dispatchEvent(new PointerEvent('pointermove',{bubbles:true,buttons:0,...cl(H.x,H.y)}));await sl(60);
   r.hit=!!tlTrimHit(H.x,H.y);
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(H.x,H.y)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(H.x,H.y-30)}));await sl(60);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(H.x,H.y-30)}));await sl(60);
   r.afterHandle=c.env.vol.map(q=>+q.v.toFixed(2));
   /* alt drag the segment between dot b=8 and b=12 (grab at b=10) */
   const sy=vy(envAt(c.env.vol,10,.5)),sx=xx(10);arr.dispatchEvent(new PointerEvent('pointerdown',{...o,altKey:true,...cl(sx,sy)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,altKey:true,...cl(sx,sy+15)}));await sl(60);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,altKey:true,...cl(sx,sy+15)}));await sl(60);
   r.afterAlt=c.env.vol.map(q=>+q.v.toFixed(2));
   arr.dispatchEvent(new KeyboardEvent('keydown',{key:'Delete',bubbles:true,cancelable:true}));r.afterDel=c.env.vol.map(q=>q.b);r.selAfter=TL.sel.size;
   return JSON.stringify(r)})()"""))
  pg.wait_for_timeout(300);pg.screenshot(path='/tmp/tlat/e17.png')
  b.close()
srv.kill();print(errs[:3])
