# for: task AAP3  (serve a patched copy in /tmp/aapt/site with window.__E=(c)=>eval(c) added)
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/aapt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  ctx=b.new_context(service_workers='block',viewport={'width':1600,'height':1000},device_scale_factor=2);ctx.add_init_script('window.LSP_DPR=1')
  pg=ctx.new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and errs.append(m.text[:200]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  print(ev(pg,"(()=>{S.tracks.push(mkTrack('inst','venom'));const t=S.tracks[0];window.__t=t;t.lanes=[];renderHeaders();return JSON.stringify(t.lanes)})()"))
  pg.wait_for_timeout(300)
  pg.locator('.hdr .lnb').first.click();pg.wait_for_timeout(500)
  print('open',ev(pg,"JSON.stringify(__t.lanes)+' lhd:'+document.querySelectorAll('.lhd').length+' aapX:'+document.querySelectorAll('.lhd.aape .aapX').length+' badge:'+(document.querySelector('.hdr .lnb b')||{}).textContent"))
  pg.screenshot(path='/tmp/aapt/e1.png',clip={'x':0,'y':60,'width':700,'height':200})
  # click on the empty lane area in the arrangement: nothing should be added
  box=pg.locator('.lhd.aape').bounding_box();pg.mouse.click(900,box['y']+box['height']/2);pg.wait_for_timeout(200)
  print('click empty row',ev(pg,"JSON.stringify(__t.clips.map(c=>Object.keys(c.env||{})))"))
  pg.locator('.aapX .aapP').click();pg.wait_for_timeout(300);pg.keyboard.type('pan');pg.keyboard.press('Enter');pg.wait_for_timeout(400)
  print('picked',ev(pg,"JSON.stringify(__t.lanes)+' lhd:'+document.querySelectorAll('.lhd').length"))
  pg.screenshot(path='/tmp/aapt/e2.png',clip={'x':0,'y':60,'width':700,'height':200})
  pg.locator('.lhd [data-la="x"]').first.click();pg.wait_for_timeout(300);print('closed',ev(pg,"JSON.stringify(__t.lanes)"))
  print(ev(pg,"(()=>{autoAllToggle();return S.tracks.map(t=>JSON.stringify(t.lanes)).join(' ')})()"))
  print('errors',errs[:5]);b.close()
srv.kill()
