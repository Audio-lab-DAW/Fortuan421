# for: task ASM10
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
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin'),V=()=>__A.env.vol.map(q=>+q.v.toFixed(3)),o={};const set=(k,v)=>{const s=w().querySelector('[data-ag='+k+']');s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}));s.dispatchEvent(new Event('change',{bubbles:true}))};
   const orig=JSON.stringify(__A.env.vol);o.noTabs=!w().querySelector('[data-atab]');
   w().querySelector('[data-as=sine]').click();o.sine=__A.env.vol.length;o.undoBadge=!!w().querySelector('.asmun');
   set('t_tilt',50);const withRamp=V();o.rampMoved=withRamp[0]<withRamp[withRamp.length-1];
   set('t_scale',-30);const d=V();o.stillRamp=d[0]<d[d.length-1];
   set('t_tilt',0);o.rampGone=JSON.stringify(V())!==JSON.stringify(withRamp);
   __A.env.vol[3].v=0.02;set('t_scale',-80);o.handKept=__A.env.vol.some(q=>Math.abs(q.v-0.02)<1e-3);
   w().querySelector('[data-as=swell]').click();w().querySelector('.asmun').click();o.undoToSine=__A.env.vol.length;w().querySelector('.asmun')&&0;
   w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();
   o.histBack=ASM.w.hi;o.h=document.getElementById('asmWin').offsetHeight;return JSON.stringify(o)})()"""))
  pg.locator('#asmWin').screenshot(path='/tmp/asmt/a10.png');print(errs);b.close()
srv.kill()
