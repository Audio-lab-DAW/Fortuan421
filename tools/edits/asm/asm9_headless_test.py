# for: task ASM9
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  print(ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const A={id:rid(),start:0,len:8,name:'Clip',notes:[{s:0,p:60,l:1,v:100}],env:{vol:[{b:0,v:.2},{b:4,v:.8},{b:8,v:.4}]}};t.clips.push(A);window.__A=A;selC=A.id;renderHeaders();layoutRows();openEnvEditor(t,A,'vol');return 'ok'})()"""))
  pg.wait_for_timeout(300)
  box=pg.locator('#asmWin .asmcv').bounding_box();W,H=box['width'],box['height']
  bx=lambda b:box['x']+4+(b/8)*(W-8);vy=lambda v:box['y']+H-4-v*(H-8)
  V=lambda:ev("JSON.stringify(__A.env.vol.map(q=>[+q.b.toFixed(2),+q.v.toFixed(2),q.c||0]))")
  print('start',V())
  pg.mouse.move(bx(4),vy(.8));pg.mouse.down();pg.mouse.move(bx(5),vy(.3),steps=4);pg.mouse.up();print('drag',V())
  pg.mouse.move(bx(2),vy(.9));pg.mouse.down();pg.mouse.up();print('add',V())
  pg.mouse.dblclick(bx(2),vy(.9));print('del',V())
  pg.mouse.move(bx(6.5),vy(.35));pg.mouse.down();pg.mouse.move(bx(6.5),vy(.15),steps=3);pg.mouse.up();print('bend',V())
  print('hist',ev("ASM.w.hs.length+'/'+ASM.w.hi"))
  pg.locator('#asmWin').screenshot(path='/tmp/asmt/a9.png');print(errs)
  b.close()
srv.kill()
