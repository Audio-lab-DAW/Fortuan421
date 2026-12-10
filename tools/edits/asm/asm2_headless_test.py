# for: task ASM2  (serve a patched copy in /tmp/asmt/site with window.__E=(c)=>eval(c) added)
import subprocess,time,json
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required','--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  try:pg.evaluate("AudioLab.run('openDemoFractals')")
  except Exception as e:print('demo',e)
  pg.wait_for_timeout(4000)
  print(ev(pg,'S.tracks.length+" "+typeof AudioLab'))
  print(ev(pg,"(()=>{S.tracks.push(mkTrack('inst',Object.keys(PRESETS)[0]));try{renderHeaders();layoutRows()}catch(e){return 'r'+e}return S.tracks.length})()"))
  print(ev(pg,"""(()=>{const t=S.tracks.find(x=>x.kind==='inst')||S.tracks[0];const id='t:'+t.id+':vol';window.__id=id;S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.2},{b:4,v:.8,c:.5},{b:8,v:.4},{b:16,v:.6}];t.lanes=['p:'+id];V.y=Math.max(0,TRY[S.tracks.indexOf(t)]-20);layoutRows();renderHeaders();ASM_T.open(t,id);return 'ok'})()"""));pg.wait_for_timeout(300)
  W="document.getElementById('asmWin')"
  print(ev(pg,"""(()=>{const w=document.getElementById('asmWin');w.querySelector('[data-ar="all"]').click();const L=()=>JSON.stringify(S.pauto[window.__id].map(q=>[+q.b.toFixed(2),+q.v.toFixed(2),q.c||0]));const o={};
   o.start=L();document.getElementById('asmWin').querySelector('[data-aa="rev"]').click();o.rev=L();document.getElementById('asmWin').querySelector('[data-aa="rev"]').click();o.rev2=L();
   document.getElementById('asmWin').querySelector('[data-aa="flip"]').click();o.flip=L();UNDO.pop&&0;
   return JSON.stringify(o)})()"""))
  pg.screenshot(path='/tmp/asmt/edit.png')
  print(ev(pg,"""(()=>{let w=document.getElementById('asmWin');w.querySelector('[data-atab="gen"]').click();w=document.getElementById('asmWin');const o={};o.cnt=w.querySelector('.asmcnt').textContent;
   w.querySelector('[data-as="rand"]').click();w=document.getElementById('asmWin');o.cnt2=w.querySelector('.asmcnt').textContent;w.querySelector('[data-an="2"]').click();w=document.getElementById('asmWin');w.querySelector('[data-as="sine"]').click();w=document.getElementById('asmWin');w.querySelector('[data-aa="draw"]').click();
   const r=ASM.w&&0;o.n=S.pauto[window.__id].length;o.pts=JSON.stringify(S.pauto[window.__id].slice(0,12).map(q=>[+q.b.toFixed(2),+q.v.toFixed(2),q.c||0]));return JSON.stringify(o)})()"""))
  pg.screenshot(path='/tmp/asmt/gen.png')
  print(ev(pg,"""(()=>{let w=document.getElementById('asmWin');w.querySelector('[data-atab="edit"]').click();w=document.getElementById('asmWin');w.querySelector('.asmnm').value='Wave A';w.querySelector('[data-aa="save"]').click();w=document.getElementById('asmWin');const o={saved:asmSaved().length,pts:asmSaved()[0]&&asmSaved()[0].pts.length};
   w.querySelector('[data-ar="all"]').click();w=document.getElementById('asmWin');w.querySelector('[data-aa="ramp"]').click();o.ramp=JSON.stringify(S.pauto[window.__id].slice(0,4));w=document.getElementById('asmWin');w.querySelector('[data-ai="0"]').click();o.drop=S.pauto[window.__id].length;return JSON.stringify(o)})()"""))
  pg.screenshot(path='/tmp/asmt/edit2.png');print('errors',errs[:6])
  b.close()
srv.kill()
