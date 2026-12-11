import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'a',kind:'midi',start:0,len:16,notes:[],name:'a',env:{vol:[{b:2,v:1},{b:6,v:0},{b:10,v:.5}]}}];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500);pg.screenshot(path='/tmp/tlat/e16.png')
  print(ev(pg,"""(async()=>{const A=window.__A,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,c=A.clips[0],r={};
   const yTop=top+3+tlD('vol'),yBot=top+LH-3;r.D=tlD('vol');
   /* drag the top dot (v=1) to the very top of the lane: value must stay 1 and it must be drawn at yTop (below the bar) */
   const px=X0+(2-V.x)*V.ppb;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(px,yTop)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(px,top-30)}));await sl(60);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(px,top-30)}));
   r.vTop=c.env.vol[0].v;
   const py=X0+(6-V.x)*V.ppb;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(py,yBot)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(py,top+LH+30)}));await sl(60);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(py,top+LH+30)}));
   r.vBot=c.env.vol[1].v;
   /* mid-height drag: pointer at middle of value band gives 0.5 */
   const pm=X0+(10-V.x)*V.ppb,ym=yTop+(LH-6-r.D)/2;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(pm,yTop+(LH-6-r.D)*.5)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(pm,ym)}));await sl(60);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(pm,ym)}));r.vMid=+c.env.vol[2].v.toFixed(2);
   const Hs=tlLaneHs(A,'vol',top,1600);r.hy=Hs.map(h=>Math.round(h.y-top));
   return JSON.stringify(r)})()"""))
  pg.wait_for_timeout(300);pg.screenshot(path='/tmp/tlat/e16b.png')
  b.close()
srv.kill();print(errs[:3])
