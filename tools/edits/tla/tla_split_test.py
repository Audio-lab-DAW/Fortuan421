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
  ev(pg,"""(()=>{const a=mkTrack('inst','venom','A','#7ad'),b=mkTrack('inst','venom','B','#da7');a.clips=[{id:'cA',kind:'midi',start:0,len:16,notes:[],name:'A',env:{vol:[{b:2,v:.3},{b:6,v:.9},{b:10,v:.3}]}}];b.clips=[{id:'cB',kind:'midi',start:0,len:32,notes:[],name:'B',env:{vol:[1,3,5,7,9,11,13,15,17,19,21,23,25,27,29,31].map(x=>({b:x,v:.5}))}}];a.lanes=['vol'];b.lanes=['vol'];S.tracks.push(a,b);window.__A=a;window.__B=b;V.x=-1;V.ppb=20;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const[A,B]=[window.__A,window.__B],cA=A.clips[0],cB=B.clips[0],R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms)),r={};
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},px=b=>X0+(b-V.x)*V.ppb,topOf=t=>AY+TRY[S.tracks.indexOf(t)]+V.th-V.y;
   const drag=async(ta,b0,tb,db)=>{const gx=px(b0),gy=topOf(ta)+3,ty=topOf(tb)+3;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));for(let i=1;i<=6;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+db*V.ppb*i/6,gy+(ty-gy)*i/6)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+db*V.ppb,ty)}));await sl(100)};
   const orig=JSON.stringify(cB.env.vol),pcs=c=>(tlPieces(c,'vol')||[]).map(g=>[g.s,g.e,g.pts.length]);
   await drag(A,3,B,8);r.A1=(cA.env.vol||[]).length;r.pieces=JSON.stringify(pcs(cB));r.play=tlPlay(cB,'vol').length;r.draw=tlDraw(B,'vol').length;
   r.maxJoin=0;{const P=tlPlay(cB,'vol');for(let i=1;i<P.length;i++)if(P[i].b<P[i-1].b)r.maxJoin=-1}
   await drag(B,16,A,-8);r.A2=cA.env.vol.map(q=>q.b);r.same=orig===JSON.stringify(cB.env.vol);r.cov=JSON.stringify(cB.envCov||null);r.boxB=JSON.stringify(cB.envBox||null);
   await drag(A,3,B,26);r.pieces2=JSON.stringify(pcs(cB));await drag(B,34,A,-26);r.same2=orig===JSON.stringify(cB.env.vol);
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print('errors',errs[:6])
