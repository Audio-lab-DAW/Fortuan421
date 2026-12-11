import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and 'Failed to load' not in m.text and errs.append(m.text[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{for(const n of ['A','B']){const t=mkTrack('inst','venom',n,'#7ad');t.clips=[{id:'c'+n,kind:'midi',start:n==='A'?0:20,len:16,notes:[],name:n}];S.tracks.push(t)}const[A,B]=S.tracks;A.clips[0].env={vol:[{b:2,v:.3},{b:4,v:.9},{b:6,v:.3}]};A.lanes=['vol'];window.__A=A;window.__B=B;V.x=-1;V.ppb=20;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const[A,B]=[window.__A,window.__B],R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},ia=S.tracks.indexOf(A),top=AY+TRY[ia]+V.th-V.y,c=A.clips[0],r={};
   const gx=X0+(3-V.x)*V.ppb,gy=top+3;
   const drag=async(tx,ty,mods={})=>{arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...mods,...cl(gx,gy)}));for(let i=1;i<=5;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...mods,...cl(gx+(tx-gx)*i/5,gy+(ty-gy)*i/5)}));await sl(30)}
     r.mid=!!(TL.E&&TL.E.hand);r.srcEmpty=c.env.vol.length;arr.dispatchEvent(new PointerEvent('pointerup',{...o,...mods,buttons:0,...cl(tx,ty)}));await sl(100)};
   await drag(gx+25*V.ppb,gy);r.farRight=c.env.vol.map(q=>q.b);r.boxR=JSON.stringify(c.envBox);r.play=tlPlay(c,'vol').map(q=>[+q.b.toFixed(3),+q.v.toFixed(2)]).slice(0,3);
   const gx2=X0+(c.env.vol[1].b+1-V.x)*V.ppb;
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx2,gy)}));for(let i=1;i<=5;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx2-40*V.ppb*i/5,gy)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx2-40*V.ppb,gy)}));await sl(100);r.farLeft=c.env.vol.map(q=>q.b);r.boxL=JSON.stringify(c.envBox);
   V.x=-20;dirty=true;await sl(200);const ib=S.tracks.indexOf(B),yB=AY+TRY[ib]+V.th*.5-V.y;const gx3=X0+(c.env.vol[1].b+1-V.x)*V.ppb;
   arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx3,gy)}));for(let i=1;i<=5;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx3+(X0+(30-V.x)*V.ppb-gx3)*i/5,gy+(yB-gy)*i/5)}));await sl(30)}r.E=TL.E?{go:TL.E.go,n:TL.E.n,tt:TL.E.tt&&TL.E.tt.name,land:TL.E.land}:'noE';r.yB=yB;r.tb=trackAt(yB-AY+V.y);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(X0+(30-V.x)*V.ppb,yB)}));await sl(100);
   r.dbg=JSON.stringify({n:window.__dbg});r.A=(c.env||{}).vol;r.BB=JSON.stringify(B.clips[0].envBox);r.B=B.clips[0].env&&B.clips[0].env.vol.map(q=>q.b);r.lanesB=B.lanes;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print('errors',errs[:6])
