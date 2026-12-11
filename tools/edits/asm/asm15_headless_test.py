# for: task ASM15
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
   w().querySelector('[data-as=swell]').click();const n0=__A.env.vol.length;o.n0=n0;
   set('amt',100);o.nMax=__A.env.vol.length;
   set('center',20);const lo=V();set('center',80);const hi=V();o.centreWorks=Math.max(...hi)>Math.max(...lo)+.1;
   set('curve',40);
   set('amt',0);const c0=V();set('curve',-40);o.curveAt0=JSON.stringify(V())!==JSON.stringify(c0);set('center',50);set('curve',0);o.nBack=__A.env.vol.length;o.fullBack=__A.env.vol.length>=n0-1;
   set('amt',100);set('t_scale',-50);set('amt',0);o.scaleOk=__A.env.vol.length>=n0-1;
   // no generator: simplify a hand lane and go back
   w().querySelector('[data-ah=u]');
   return JSON.stringify(o)})()"""))
  b.close()
print(errs)
