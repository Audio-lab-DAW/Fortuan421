# for: task ASM6
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  print(ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const A={id:rid(),start:0,len:8,name:'Clip',notes:[{s:0,p:60,l:1,v:100}],env:{vol:[{b:0,v:.2},{b:2,v:.4},{b:4,v:.6},{b:8,v:.4}]}};t.clips.push(A);window.__A=A;window.__t=t;selC=A.id;renderHeaders();layoutRows();openEnvEditor(t,A,'vol');return 'ok'})()"""))
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin'),V=()=>JSON.stringify(__A.env.vol.map(q=>+q.v.toFixed(3))),o={};const set=(k,v)=>{const s=w().querySelector('[data-ag='+k+']');s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}))};
   o.start=V();set('t_scale',-50);o.s50=V();__A.env.vol[1].v=0.9;set('t_scale',-40);o.s60after_move=V();set('t_tilt',40);o.tilt=V();
   const before=V();w().querySelector('[data-atab=gen]').click();o.gen=__A.env.vol.length;o.genActive=w().querySelector('[data-as=sine]').classList.contains('on');w().querySelector('[data-atab=edit]').click();o.back=V();o.same=(before===V());return JSON.stringify(o)})()"""))
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin'),o={};const set=(k,v)=>{const s=w().querySelector('[data-ag='+k+']');s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}))};
   w().querySelector('[data-atab=gen]').click();w().querySelector('[data-as=sine]').click();w().querySelector('[data-aa=apply]')&&0;w().querySelector('[data-atab=edit]').click();
   w().querySelector('[data-atab=gen]').click();const n0=__A.env.vol.length;const base=JSON.stringify(__A.env.vol);w().querySelector('[data-ar=clip]').click();
   // keep the sine as the real lane: apply it by leaving the generator through Apply later; here test tools on top of the current dots
   w().querySelector('[data-atab=edit]').click();const n1=__A.env.vol.length;set('t_tilt',60);const n2=__A.env.vol.length;set('t_bend',-80);const n3=__A.env.vol.length;set('t_tilt',0);set('t_bend',0);
   return JSON.stringify({n0,n1,n2,n3,after0:__A.env.vol.length})})()"""))
  print(errs);b.close()
srv.kill()
