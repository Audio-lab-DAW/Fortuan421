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
  print('place',ev(pg,"""(async()=>{const A=S.tracks[0];const mk=(st)=>({id:'cc'+st,kind:'midi',start:st,len:8,notes:[],name:'c'+st,env:{vol:[{b:0,v:.55},{b:1,v:.5},{b:2,v:.6},{b:3,v:.5},{b:4,v:.62},{b:6,v:.5},{b:8,v:.55}]}});A.clips=[mk(0),mk(8),mk(16)];A.lanes=['vol'];V.ppb=40;V.th=60;layoutRows();renderHeaders();dirty=true;await new Promise(r=>setTimeout(r,300));
    const res={};for(const vx of [0,-1,5]){V.x=vx;dirty=true;await new Promise(r=>setTimeout(r,120));const ia=S.tracks.indexOf(A),top=AY+TRY[ia]+V.th-V.y;const Hs=tlLaneHs(A,'vol',top,1600);const D=lfAutoDot();let bad=0;
      for(const H of Hs){for(const c of A.clips){const P=c.env.vol;P.forEach((q,i)=>{const px=X0+(c.start+q.b-V.x)*V.ppb,py=top+3+(1-q.v)*(LH-6);if(Math.abs(px-H.x)<4.5*tlHK().k+D.r&&Math.abs(py-H.y)<8*tlHK().k+D.r)bad++;if(i){const a=P[i-1];const mx=X0+(c.start+(a.b+q.b)/2-V.x)*V.ppb,my=top+3+(1-(a.v+(q.v-a.v)*tlF(.5,a)))*(LH-6);if((q.b-a.b)*V.ppb>=30&&Math.abs(mx-H.x)<4.5*tlHK().k+4&&Math.abs(my-H.y)<8*tlHK().k+4)bad++}})}}
      let ov=0;for(let i=0;i<Hs.length;i++)for(let j=i+1;j<Hs.length;j++)if(Math.abs(Hs[i].x-Hs[j].x)<9&&Math.abs(Hs[i].y-Hs[j].y)<16)ov++;
      res['vx'+vx]={n:Hs.length,bad,ov,xs:Hs.map(h=>Math.round(h.x-X0)),ys:Hs.map(h=>Math.round(h.y-top))}}
    window.__A2=A;return JSON.stringify(res)})()"""))
  pg.wait_for_timeout(300);ev(pg,'(()=>{V.x=0;V.ppb=24;dirty=true;return 1})()');pg.wait_for_timeout(400);pg.screenshot(path='/tmp/tlat/place.png')
  print('nd',ev(pg,"""(async()=>{const A=window.__A2;V.x=-1;dirty=true;await new Promise(r=>setTimeout(r,150));const R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},sl=ms=>new Promise(r=>setTimeout(r,ms));
    const ia=S.tracks.indexOf(A),top=AY+TRY[ia]+V.th-V.y,c=A.clips[1],orig=c.env.vol.map(q=>+q.v.toFixed(3));
    const drag=async(dyPx)=>{const H=tlLaneHs(A,'vol',top,1600).find(h=>h.c===c);arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(H.x,H.y)}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(H.x,H.y+dyPx)}));await sl(60);arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(H.x,H.y+dyPx)}));await sl(60)};
    await drag(400);const flat=c.env.vol.map(q=>+q.v.toFixed(3));const hasRec=!!(c.envTrim&&c.envTrim.vol);await drag(-400);const afterUp=c.env.vol.map(q=>+q.v.toFixed(3));
    await drag(60);const dn=c.env.vol.map(q=>+q.v.toFixed(3));await drag(-60);const back=c.env.vol.map(q=>+q.v.toFixed(3));const recGone=!(c.envTrim&&c.envTrim.vol);
    c.env.vol[2].v=.9;await drag(400);const edited=c.env.vol.map(q=>+q.v.toFixed(3));await drag(-400);const afterEdit=c.env.vol.map(q=>+q.v.toFixed(3));
    return JSON.stringify({orig,flat,hasRec,afterUp,dn,back,recGone,edited,afterEdit})})()"""))
  b.close()
srv.kill();print('errors',errs[:8])
