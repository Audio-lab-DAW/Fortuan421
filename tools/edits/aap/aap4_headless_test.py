# for: task AAP4  (serve a patched copy in /tmp/aapt/site with window.__E=(c)=>eval(c) added)
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/aapt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  ctx=b.new_context(service_workers='block',viewport={'width':1600,'height':1000},device_scale_factor=2);ctx.add_init_script('window.LSP_DPR=1')
  pg=ctx.new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"(()=>{S.tracks.push(mkTrack('inst','venom'));const t=S.tracks[0];window.__t=t;selectTrack(t.id);const ids=paEnum().filter(e=>e.owner===t).map(e=>e.id);t.lanes=['vol','p:'+ids[0],'p:'+ids.find(i=>i.startsWith('i:'))];renderHeaders();layoutRows();dirty=true;return hdrin.className+' LH='+LH})()"))
  pg.wait_for_timeout(600)
  print(ev(pg,"[...document.querySelectorAll('.lhd>b')].map(b=>b.textContent+':'+b.scrollWidth+'/'+b.clientWidth+':'+b.title).join(' | ')"))
  pg.screenshot(path='/tmp/aapt/n1.png',clip={'x':0,'y':60,'width':520,'height':300})
  ev(pg,"(()=>{UI.laneZ=.5;layoutRows();renderHeaders();dirty=true})()");pg.wait_for_timeout(600)
  print(ev(pg,"hdrin.className+' LH='+LH"))
  pg.screenshot(path='/tmp/aapt/n2.png',clip={'x':0,'y':60,'width':520,'height':300})
  print('errors',errs[:5]);b.close()
srv.kill()
