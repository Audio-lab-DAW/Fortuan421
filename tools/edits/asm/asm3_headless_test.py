# for: task ASM3
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  print(ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const c={id:rid(),start:0,len:8,name:'Clip A',notes:[]};t.clips.push(c);window.__c=c;window.__t=t;const id='t:'+t.id+':vol';window.__id=id;S.pauto={};S.pauto[id]=[{b:0,v:.2},{b:4,v:.8,c:.5},{b:8,v:.4},{b:16,v:.6}];c.env={vol:[{b:0,v:.3},{b:8,v:.9}]};renderHeaders();layoutRows();openEnvEditor(t,c,'vol');return String(!!ASM.w&&!!ASM.w.ec)})()"""))
  pg.wait_for_timeout(400);pg.locator('#asmWin').screenshot(path='/tmp/asmt/a3-edit.png')
  print(ev("""(()=>{const w=document.getElementById('asmWin');w.querySelector('[data-as]')&&0;const n=()=>JSON.stringify(window.__c.env.vol.map(q=>[+q.b.toFixed(2),+q.v.toFixed(2)]));const o={orig:n()};w.querySelector('[data-aa=rev]').click();o.rev=n();const s=w.querySelector('[data-ag=t_scale]');s.value=50;s.dispatchEvent(new Event('input',{bubbles:true}));o.sc=n();s.value=100;s.dispatchEvent(new Event('input',{bubbles:true}));o.sc100=n();
   w.querySelector('[data-atab=gen]').click();let w2=document.getElementById('asmWin');w2.querySelector('[data-as=sine]').click();o.gen=window.__c.env.vol.length;w2=document.getElementById('asmWin');const d=w2.querySelector('[data-ag=depth]');d.value=30;d.dispatchEvent(new Event('input',{bubbles:true}));o.gen2=window.__c.env.vol.length;
   w2.querySelector('.fwc').click();o.closed=n();o.hidden=w2.hidden;return JSON.stringify(o)})()"""))
  ev("(()=>{openEnvEditor(window.__t,window.__c,'vol');document.querySelector('#asmWin [data-atab=gen]').click();document.querySelector('#asmWin [data-as=rand]').click()})()");pg.wait_for_timeout(400);pg.locator('#asmWin').screenshot(path='/tmp/asmt/a3-gen.png')
  print(ev("""(()=>{ASM_T.open(window.__t,window.__id);const w=document.getElementById('asmWin');w.querySelector('[data-atab=gen]').click();let w2=document.getElementById('asmWin');w2.querySelector('[data-as=tri]').click();const n1=S.pauto[window.__id].length;w2=document.getElementById('asmWin');w2.querySelector('[data-aa=apply]').click();return JSON.stringify({n1,after:S.pauto[window.__id].length,hid:w2.hidden,h:w2.style.height})})()"""))
  pg.wait_for_timeout(300);pg.screenshot(path='/tmp/asmt/a3-x.png');print(errs)
  b.close()
srv.kill()
