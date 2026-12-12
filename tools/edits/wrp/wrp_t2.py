# for: task WRP (headless warp checks; paths point at /home/user/wp, copy these files there first)
import subprocess,time,sys
from playwright.sync_api import sync_playwright
subprocess.run(['bash','/home/user/wp/site.sh'],check=True)
srv=subprocess.Popen(['python3','-m','http.server','8811','-d','/tmp/wpt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8811/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(open('/home/user/wp/drums.js').read())
  print(ev(open(sys.argv[1]).read()))
  b.close()
srv.kill();print('errors',errs[:5])
