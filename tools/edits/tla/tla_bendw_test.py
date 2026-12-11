# for: task TLA
import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const A={id:rid(),start:0,len:8,name:'Clip',notes:[{s:0,p:60,l:1,v:100}],env:{vol:[0,1,2,3,4,5,6,7,8].map(b=>({b,v:.3}))}};t.clips.push(A);window.__A=A;selC=A.id;renderHeaders();layoutRows();openEnvEditor(t,A,'vol');return 1})()""")
  pg.wait_for_timeout(500)
  V=lambda:pg.evaluate("__E('JSON.stringify(__A.env.vol.map(q=>+q.v.toFixed(2)))')")
  box=pg.locator('#asmWin .asmpad').bounding_box()
  def pad(fx,fy):
    pg.mouse.move(box['x']+box['width']*.5,box['y']+box['height']*.5);pg.mouse.down();pg.mouse.move(box['x']+box['width']*fx,box['y']+box['height']*fy,steps=3);pg.mouse.up();pg.wait_for_timeout(300)
  pad(.2,.05);print('wide',V())
  sw=pg.locator('#asmWin [data-ag=t_bendw]');sw.fill('15');pg.wait_for_timeout(300);print('narrow left',V())
  pg.mouse.dblclick(box['x']+box['width']*.5,box['y']+box['height']*.5);pg.wait_for_timeout(300);print('reset',V(),sw.input_value())
  pg.locator('#asmWin').screenshot(path='/tmp/tlat/bw.png');b.close()
srv.kill();print('errors',errs[:5])
