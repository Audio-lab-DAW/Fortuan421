# for: task WSE (headless checks: python3 tools/edits/wse/wse_t.py tools/edits/wse/wse_test.js)
import subprocess,time,sys,os
from playwright.sync_api import sync_playwright
here=os.path.dirname(os.path.abspath(__file__))
subprocess.run(['bash',os.path.join(here,'wse_site.sh')],check=True)
srv=subprocess.Popen(['python3','-m','http.server','8812','-d','/tmp/wset/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8812/index.html');pg.wait_for_timeout(6000)
  print(pg.evaluate("c=>__E(c)",open(sys.argv[1]).read()))
  b.close()
srv.kill();print('page errors',errs[:5])
