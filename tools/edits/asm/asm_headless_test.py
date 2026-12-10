import sys,subprocess,time,json
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8798','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  c0=b.new_context(service_workers='block',viewport={'width':1600,'height':1000});pg=c0.new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:300]))
  pg.goto('http://localhost:8798/index.html');pg.wait_for_timeout(6000)
  try:pg.evaluate("AudioLab.run('openDemoFractals')")
  except Exception as e:print('demo',e)
  pg.wait_for_timeout(5000)
  print(ev(pg,"""(()=>{const t=S.tracks.find(x=>x.kind==='inst')||S.tracks[0];const id='t:'+t.id+':vol';window.__id=id;S.pauto=S.pauto||{};const P=[];let v=.5;for(let b=0;b<=16;b+=.02){v+=Math.sin(b*.9)*.012;v=Math.max(0,Math.min(1,v));P.push({b,v:Math.round(v*127)/127})}S.pauto[id]=P;t.lanes=['p:'+id];V.y=Math.max(0,TRY[S.tracks.indexOf(t)]-20);layoutRows();renderHeaders();
   return 'set'})()"""));pg.wait_for_timeout(300)
  print(ev(pg,"""(()=>{const id=window.__id,P=S.pauto[id];const h=document.querySelector('.lhd[data-ek="p:'+id+'"]');const hasPen=!!(h&&h.querySelector('[data-la="ed"]'));
   if(!h||!hasPen)return JSON.stringify({h:!!h,hasPen,n:S.tracks.length,lhd:[...document.querySelectorAll('.lhd')].map(x=>x.dataset.ek+':'+x.innerHTML.slice(0,0)+x.querySelectorAll('button').length),dem:S.tracks.map(t=>t.name).slice(0,4)});let er='';try{h.querySelector('[data-la="ed"]').click()}catch(e){er=String(e)}window.__er=er;const w=document.getElementById('asmWin');return JSON.stringify({er,asw:!!ASM.w,hasPen,n0:P.length,open:!!w&&!w.hidden,cnt:w&&w.querySelector('.asmcnt').textContent,title:w&&w.querySelector('.fwt').textContent})})()"""))
  pg.wait_for_timeout(400);pg.screenshot(path='/tmp/asmt/win.png');print(errs)
  print(ev(pg,"""(()=>{const id=window.__id,before=S.pauto[id].map(q=>({...q}));const w=document.getElementById('asmWin');w.querySelector('[data-ar="all"]').click();w.querySelector('[data-aa="simp"]').click();const after=S.pauto[id];let m=0;for(let b=0;b<=16;b+=.01)m=Math.max(m,Math.abs(envAt(after,b,.5)-envAt(before,b,.5)));
     const n1=after.length;w.querySelector('[data-ar="clip"]')&&w.querySelector('[data-ar="clip"]').click();document.getElementById('asmWin').querySelector('[data-as="sine"]').click();return JSON.stringify({n1,maxerr:m,afterSine:S.pauto[id].length})})()"""))
  pg.wait_for_timeout(400);pg.screenshot(path='/tmp/asmt/win2.png')
  print(ev(pg,"""(async()=>{const id=window.__id;S.pauto[id]=[];for(let i=0;i<300;i++){pos=i*.02;paRec(id,.5+.3*Math.sin(i/30),performance.now()+i*10)}const n0=S.pauto[id].length;await new Promise(r=>setTimeout(r,1200));return JSON.stringify({n0,n1:S.pauto[id].length})})()"""))
  print('clip sine pts',ev(pg,"""(()=>{const c={start:0,len:16,env:{}};envGen(c,'vol',{shape:'sine',depth:60,center:.5,rate:1,phase:0,curve:0});return c.env.vol.length})()"""))
  b.close()
srv.kill();print('errors',errs[:8])
