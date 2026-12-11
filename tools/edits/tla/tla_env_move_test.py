import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"""(()=>{for(const n of ['A','B']){const t=mkTrack('inst','venom',n,'#7ad');t.clips=[{id:'c'+n,kind:'midi',start:n==='A'?0:2,len:8,notes:[],name:n}];S.tracks.push(t)}const[A,B]=S.tracks;A.clips[0].env={vol:[{b:0,v:.3},{b:2,v:.9},{b:4,v:.3}]};A.lanes=['vol'];
    const id='t:'+B.id+':pan';S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.5},{b:4,v:.8}];B.lanes=['p:'+id];window.__A=A;window.__B=B;V.x=-1;V.ppb=40;layoutRows();renderHeaders();dirty=true;return 'ok '+dsAutoCol('vol')})()"""))
  pg.wait_for_timeout(600);pg.screenshot(path='/tmp/tlat/e1.png')
  for ppb,th in [(4,60),(7,60),(12,60),(40,60),(80,140)]:
    print('zoom',ppb,th,ev(pg,"(()=>{V.ppb=%d;V.th=%d;layoutRows();renderHeaders();dirty=true;const A=window.__A,ia=S.tracks.indexOf(A),top=AY+TRY[ia]+V.th-V.y;const H=tlLaneHs(A,'vol',top,1e9)[0];return JSON.stringify({hk:tlHK(),dot:lfAutoDot(),hit:!!tlTrimHit(H.x,H.y)})})()"%(ppb,th)));pg.wait_for_timeout(400);pg.screenshot(path='/tmp/tlat/z%d.png'%ppb)
  ev(pg,"(()=>{V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()");pg.wait_for_timeout(400)
  print('cursor',ev(pg,"(()=>{const A=window.__A,ia=S.tracks.indexOf(A),top=AY+TRY[ia]+V.th-V.y;const H=tlLaneHs(A,'vol',top,1e9)[0];const R=arr.getBoundingClientRect(),z=ZOOM;const mv=(x,y)=>{arr.dispatchEvent(new PointerEvent('pointermove',{bubbles:true,buttons:0,clientX:R.left+x*z,clientY:R.top+y*z}));const c=arr.style.cursor;return c.startsWith('url')?'pencil':c};return JSON.stringify({on:mv(H.x,H.y),near:mv(H.x+8,H.y+12),off:mv(H.x+60,H.y),bar:mv(H.fx+30,top+2),mid:mv(H.fx+30,top+20)})})()"))
  r=ev(pg,"""(async()=>{const A=window.__A,B=window.__B,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z});const sl=ms=>new Promise(r=>setTimeout(r,ms));
    const ia=S.tracks.indexOf(A),topA=AY+TRY[ia]+V.th-V.y;const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1};
    /* trim handle on A's envelope */
    const H=tlLaneHs(A,'vol',topA,1e9)[0];const hit=!!tlTrimHit(H.x,H.y);arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(H.x,H.y)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(H.x,H.y-(LH-6)*.1)}));await sl(50);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(H.x,H.y)}));
    const trimmed=A.clips[0].env.vol.map(q=>+q.v.toFixed(2));
    /* grab the grip at beat 1 and drop on track B at beat 4 */
    const gx=X0+(1-V.x)*V.ppb,gy=topA+3;const g=!!tlGripHit(gx,gy);arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));
    const ib=S.tracks.indexOf(B),yB=AY+TRY[ib]+V.th/2-V.y;arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+20,gy+10)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(X0+(4-V.x)*V.ppb,yB)}));await sl(300);
    const live={lanesB:B.lanes.slice(),envB:(B.clips[0].env||{}).vol};window.__live=live;return JSON.stringify({hit,trimmed,g,live:{lanesB:live.lanesB,n:live.envB&&live.envB.length}})})()""")
  print(r);pg.wait_for_timeout(300);pg.screenshot(path='/tmp/tlat/e2.png')
  print(ev(pg,"""(async()=>{const A=window.__A,B=window.__B;arr.dispatchEvent(new PointerEvent('pointerup',{bubbles:true,pointerId:1,button:0,buttons:0,clientX:0,clientY:0}));await new Promise(r=>setTimeout(r,200));
    return JSON.stringify({A:A.clips[0].env.vol,B:B.clips[0].env.vol.map(q=>[q.b,+q.v.toFixed(2)]),lanesB:B.lanes})})()"""))
  print(ev(pg,"(()=>{undo();return JSON.stringify({A:S.tracks[0].clips[0].env.vol.length,B:(S.tracks[1].clips[0].env||{}).vol})})()") if ev(pg,"(()=>typeof undo)()")=='function' else 'no undo fn')
  print('out',ev(pg,"""(async()=>{const B=S.tracks[1];const pid=B.lanes.find(k=>k.startsWith('p:')).slice(2);S.pauto[pid]=[{b:4,v:.5},{b:8,v:.8}];V.x=-1;V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;await new Promise(r=>setTimeout(r,300));
    const R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1};const ib=S.tracks.indexOf(B),j=B.lanes.indexOf('p:'+pid),top=AY+TRY[ib]+V.th+j*LH-V.y,y=top+LH/2;
    const hov=x=>{arr.dispatchEvent(new PointerEvent('pointermove',{bubbles:true,buttons:0,...cl(x,y)}));const c=arr.style.cursor;return c.startsWith('url')?'pencil':c};const fx=X0+(4-V.x)*V.ppb;
    const r={far:hov(fx-120),near:hov(fx-20)};const n0=S.pauto[pid].length,vx0=V.x;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(fx-120,y)}));r.adk=ad&&ad.k;arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(fx-60,y)}));r.panned=+(vx0-V.x).toFixed(2);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(fx-60,y)}));r.added=S.pauto[pid].length-n0;
    arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(fx-20,y)}));arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(fx-20,y)}));r.nearAdded=S.pauto[pid].length-n0;
    const H0=tlLaneHs(B,'p:'+pid,top,1e9)[0];r.tip=(hov(H0.x,H0.y),arr.title.slice(0,20));hov(fx+200);r.tipGone=arr.title.slice(0,5);
    /* draw a dot left of the first one and drag it: the handle stays */const px0=fx-20;arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(px0,y)}));await new Promise(r=>setTimeout(r,50));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(px0,y-15)}));const H1=tlLaneHs(B,'p:'+pid,top,1e9)[0];r.handleStill=Math.abs(H1.x-H0.x)<.5&&Math.abs(H1.y-H0.y)<.5;r.pd=!!PD;arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(px0,y-15)}));await new Promise(r=>setTimeout(r,50));const H2=tlLaneHs(B,'p:'+pid,top,1e9)[0];r.handleAfter=+(H2.x-H0.x).toFixed(1);
    V.ppb=7;dirty=true;const LAz=laneAt(X0+40,top+LH/2)||{top},Hz=tlLaneHs(B,'p:'+pid,LAz.top,1e9)[0];r.zoomedOutHit=!!tlTrimHit(Hz.x+5,Hz.y+4);r.dbg=JSON.stringify({ltop:(laneAt(Hz.x+5,Hz.y+4)||{}).top,top,hy:Hz.y,hin:tlLaneHs(B,'p:'+pid,(laneAt(Hz.x+5,Hz.y+4)||{}).top,1e9)[0].y,hk:tlHK(),x0:X0,hx:Hz.x,la:(laneAt(Hz.x+5,Hz.y+4)||{}).k,LH});r.midY=+(1-(Hz.y-top-3)/(LH-6)).toFixed(2);r.pts=S.pauto[pid].map(q=>+q.v.toFixed(2));V.ppb=40;
    return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print('errors',errs[:8])
