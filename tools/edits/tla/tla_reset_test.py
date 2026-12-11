# for: task TLA
import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000},device_scale_factor=2).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const A={id:rid(),start:0,len:16,name:'Clip',notes:[{s:0,p:60,l:1,v:100}],env:{vol:[0,4,8,12,16].map((b,i)=>({b,v:.2+.15*i}))}};t.clips.push(A);window.__A=A;selC=A.id;pos=0;renderHeaders();layoutRows();openEnvEditor(t,A,'vol');ASM.w.rk='clip';asmRender();return 1})()""")
  pg.wait_for_timeout(500)
  V=lambda:pg.evaluate("__E('JSON.stringify(__A.env.vol.map(q=>[+q.b.toFixed(1),+q.v.toFixed(2)]))')")
  o=V();pg.locator('#asmWin [data-ag=t_warp]').fill('80');pg.locator('#asmWin [data-ag=t_off]').fill('30');pg.evaluate("__E('document.querySelector(\"[data-as=sine]\").click()')");pg.wait_for_timeout(300);print('changed',V()!=o)
  pg.locator('#asmWin [data-aa=reset]').click();pg.wait_for_timeout(300)
  print('restored',V()==o,pg.locator('#asmWin [data-ag=t_warp]').input_value(),pg.locator('#asmWin [data-ag=t_off]').input_value())
  pg.locator('#asmWin .asmft').screenshot(path='/tmp/tlat/reset.png');b.close()
srv.kill();print('errors',errs[:4])
