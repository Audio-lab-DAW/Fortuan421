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
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');const mk=(id,st)=>({id,kind:'midi',start:st,len:8,notes:[],name:id,env:{vol:[{b:1,v:.3},{b:4,v:.9},{b:6,v:.3}]}});t.clips=[mk('a',0),mk('b',16)];t.lanes=['vol'];S.tracks.push(t);window.__A=t;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const A=window.__A,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,xx=b=>X0+(b-V.x)*V.ppb,gy=top+3,r={};
   const drag=async(x0,dx,mods={})=>{arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...mods,...cl(x0,gy)}));for(let i=1;i<=4;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...mods,...cl(x0+dx*i/4,gy)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,...mods,buttons:0,...cl(x0+dx,gy)}));await sl(60)};
   const D=()=>JSON.stringify(A.clips[0].env.vol.map(q=>[+q.b.toFixed(2),+q.v.toFixed(2)]));
   await drag(xx(2.5),0);r.sel=[...TL.es];r.tabs=!!tlEdgeHit(xx(0)+3,gy)&&!!tlEdgeHit(xx(8)-3,gy);
   await drag(xx(0)+3,60);r.left=D()+' box '+JSON.stringify(A.clips[0].envBox);
   await drag(xx(8)-3,-30);r.right=D()+' box '+JSON.stringify(A.clips[0].envBox);
   await drag(xx(2)+3,-60);r.grow=D()+' box '+JSON.stringify(A.clips[0].envBox);
   await drag(xx(0)+3,60,{altKey:true});r.alt=D()+' box '+JSON.stringify(A.clips[0].envBox);
   await drag(xx(2)+3,-60);r.regrow=D();   // brings back the cut dot at 1? (alt stretched before, so stash dropped)
   r.col=[tlSelCol('#2a3cff'),tlSelCol('#ffd060'),tlSelCol('#ff5050')];
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
