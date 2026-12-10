import subprocess,time,json
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  c0=b.new_context(service_workers='block',viewport={'width':1600,'height':1000});pg=c0.new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  try:pg.evaluate("AudioLab.run('openDemoFractals')")
  except Exception as e:print('demo',e)
  pg.wait_for_timeout(5000)
  print('tracks',ev(pg,"(()=>S.tracks.length+' '+S.tracks.map(t=>t.kind).join(','))()"))
  if ev(pg,"(()=>S.tracks.length)()")==0:
    print(ev(pg,"(()=>{const t=mkTrack('inst','venom','Lead','#7ad');S.tracks.push(t);layoutRows();renderHeaders();dirty=true;return 'made'})()"));pg.wait_for_timeout(1500);print('tracks',ev(pg,"(()=>S.tracks.length)()"))
  # 1. shapes: envAt vs baked
  print('shapes',ev(pg,"""(()=>{const r={};for(const s of ['h','sc','st','sn','pu']){for(const c of [-1,0,.6]){const P=[{b:0,v:.2,s,c},{b:4,v:.8},{b:6,v:.5}],B=tlBake(P);let m=0;for(let x=0;x<=6;x+=.0137){const d=Math.abs(envAt(B,x,.5)-envAt(P,x,.5));if(d>m&&!(tlEdges(s,c).some(t=>Math.abs(x-4*t)<.01))&&Math.abs(x-4)>.01)m=d}r[s+c]=[B.length,+m.toFixed(4)]}}
    r.vals=[0,.5,1,1.9,2.1,3.99].map(x=>+envAt([{b:0,v:0,s:'st',c:0},{b:4,v:1}],x,0).toFixed(3));return JSON.stringify(r)})()"""))
  # set up a lane
  print(ev(pg,"""(()=>{const t=S.tracks.find(x=>x.kind==='inst')||S.tracks[0];const id='t:'+t.id+':vol';window.__t=t;window.__id=id;S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.2},{b:32,v:.2}];t.lanes=['p:'+id];V.x=0;V.y=Math.max(0,TRY[S.tracks.indexOf(t)]-20);layoutRows();renderHeaders();dirty=true;return 'lane '+id+' bpm '+S.bpm})()"""))
  # 2. Touch: hold 4..6, release, glide
  def rec(mode,rel,end):
    return ev(pg,"""(async()=>{const id=window.__id,t=window.__t,e=PAREG.get(id)||paEnum().find(x=>x.id===id);S.pauto[id]=[{b:0,v:.2},{b:32,v:.2}];UI.autoMode='%s';UI.autoGlide=250;UI.autoRec=true;t.autoArm=false;
      const TT=()=>DISP_T!=null?DISP_T:(ctx?ctx.currentTime:0);window.__b=4;S.loop=false;play.counting=false;play.on=true;const setB=()=>{play.b0=window.__b;play.t0=TT()};setB();const sl=ms=>new Promise(r=>setTimeout(r,ms));
      TL.ptr=true;await sl(80);window.__pr=[];const _q=paRec;paRec=function(id,n,now){window.__pr.push([+curDisp().toFixed(3),TL.in,(PASESS.get(id)||{}).t,now,S.pauto[id].length]);return _q.apply(this,arguments)};t.vol=SPEC_VOL.v(.8);await sl(80);paRec=_q;
      while(curDisp()<%s){await sl(10)}TL.ptr=false;window.__lg=[TL.a.size,JSON.stringify([...TL.a.keys()])];
      while(curDisp()<%s){await sl(10)}play.on=false;await sl(100);
      const P=S.pauto[id];const at=x=>+envAt(P,x,.5).toFixed(3);return JSON.stringify({n:P.length,v3:at(3.9),v5:at(5),v59:at(%s-.05),vg:at(%s+.25),v7:at(%s+1.2),v8:at(%s-.1),tl:TL.a.size,P:P.map(q=>[+q.b.toFixed(2),+q.v.toFixed(2)]).slice(0,6),log:window.__pr.slice(0,3)})})()"""%(mode,rel,end,rel,rel,rel,end))
  print('touch',rec('touch',6,8))
  print('latch',rec('latch',6,8))
  print('write',rec('write',6,8))
  # 3. shape menu + trim
  print(ev(pg,"""(()=>{const id=window.__id;UI.autoMode='write';UI.autoRec=false;S.pauto[id]=[{b:0,v:.3},{b:8,v:.7},{b:16,v:.4}];renderHeaders();V.ppb=40;V.x=0;dirty=true;return 'ok'})()"""))
  pg.wait_for_timeout(400)
  print('menu',ev(pg,"""(()=>{const id=window.__id,LA=[...Array(40)].map((_,j)=>null);const t=window.__t,i=S.tracks.indexOf(t);const top=AY+TRY[i]+V.th-V.y;const x=X0+4*V.ppb,y=top+LH/2;const G=tlSeg(x,y);if(!G)return 'noseg '+top;
     const r=arr.getBoundingClientRect(),z=ZOOM;arr.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,clientX:r.left+x*z,clientY:r.top+y*z}));const items=[...ctxm.querySelectorAll('button .mlab')].map(b=>b.firstChild.textContent);
     const bt=[...ctxm.querySelectorAll('button')].find(b=>b.textContent.startsWith('Stairs'));bt&&bt.click();return JSON.stringify({open:!ctxm.hidden,items,s:S.pauto[id][0].s})})()"""))
  pg.wait_for_timeout(400)
  print('more',ev(pg,"""(()=>{const id=window.__id;tlShapeMenu(100,100,{id,pts:S.pauto[id],a:S.pauto[id][0]});const bt=[...ctxm.querySelectorAll('button')].find(b=>b.textContent.startsWith('More'));bt&&bt.click();return JSON.stringify(S.pauto[id][0])})()"""))
  ev(pg,"(()=>{const id=window.__id;S.pauto[id][1].s='sn';dirty=true;return 1})()");pg.wait_for_timeout(500)
  print('trim',ev(pg,"""(async()=>{const id=window.__id,t=window.__t,i=S.tracks.indexOf(t);const top=AY+TRY[i]+V.th-V.y;const p=tlTrimPos(top,v=>top+3+(1-v)*(LH-6),S.pauto[id]);const r=arr.getBoundingClientRect(),z=ZOOM,cx=r.left+p.x*z,cy=r.top+p.y*z;
     const v0=S.pauto[id].map(q=>q.v);const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1};arr.dispatchEvent(new PointerEvent('pointerdown',{...o,clientX:cx,clientY:cy}));arr.dispatchEvent(new PointerEvent('pointermove',{...o,clientX:cx,clientY:cy-(LH-6)*.1*z}));
     window.__lab=TL.T&&TL.T.lab;await new Promise(r=>setTimeout(r,200));arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,clientX:cx,clientY:cy-10}));return JSON.stringify({v0,v1:S.pauto[id].map(q=>+q.v.toFixed(3)),lab:window.__lab,hit:!!tlTrimHit(p.x,p.y)})})()"""))
  pg.wait_for_timeout(500)
  for vx in [-2,-6,-10,-14,-18,-24]:
    ev(pg,"(()=>{V.x=%d;dirty=true;return 1})()"%vx);pg.wait_for_timeout(250)
  pg.screenshot(path='/tmp/tlat/neg.png')
  print('neghit',ev(pg,"(()=>{const id=window.__id,t=window.__t,i=S.tracks.indexOf(t);const top=AY+TRY[i]+V.th-V.y;const p=tlTrimPos(top,v=>top+3+(1-v)*(LH-6),S.pauto[id]);return JSON.stringify({p,x0:X0+(0-V.x)*V.ppb,hit:!!tlTrimHit(p.x,p.y),hitEdge:!!tlTrimHit(X0+10,p.y)})})()"))
  ev(pg,"(()=>{V.x=0;dirty=true;return 1})()");pg.wait_for_timeout(300)
  ev(pg,"(()=>{const t=window.__t;LH=60;layoutRows();renderHeaders();dirty=true;return 1})()");pg.wait_for_timeout(600)
  pg.screenshot(path='/tmp/tlat/lane.png')
  print('nb',ev(pg,"(()=>{const L=nbAutoList();const x=L.find(o=>o.pts&&o.pts.length>9);return JSON.stringify({n:L.length,pts:x?x.pts.length:0})})()"))
  b.close()
srv.kill();print('errors',errs[:8])
