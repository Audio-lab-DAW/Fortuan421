# for: task ASM18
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
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin'),V=()=>JSON.stringify(__A.env.vol.map(q=>[+q.b.toFixed(2),+q.v.toFixed(3)])),o={};const set=(k,v)=>{const s=w().querySelector('[data-ag='+k+']');s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}));s.dispatchEvent(new Event('change',{bubbles:true}))};
   __A.env.vol=[{b:0,v:.2},{b:2,v:.9},{b:4,v:.3},{b:6,v:.7},{b:8,v:.4}];asmRender();
   const a=V();o.noDepth=!w().querySelector('[data-ag=depth]')&&!w().querySelector('[data-ag=center]');
   set('t_phase',90);const b=V();o.phaseMoves=b!==a;set('t_phase',0);o.phaseBack=V()===a;
   set('t_scale',-50);o.scaleLive=V()!==a;set('t_scale',0);set('t_off',30);o.offLive=V()!==a;set('t_off',0);o.back=V()===a;
   set('t_phase',200);set('t_scale',40);set('t_phase',0);set('t_scale',0);o.mixBack=V()===a;
   w().querySelector('[data-aa=load]').click();o.lib=!!document.getElementById('asmLib')&&!document.getElementById('asmLib').hidden;
   const lib=document.getElementById('asmLib'),q=lib.querySelector('.asmq');q.value='pump';q.dispatchEvent(new Event('input',{bubbles:true}));
   o.found=lib.querySelectorAll('.asmli').length;
   q.value='';q.dispatchEvent(new Event('input',{bubbles:true}));w().scrollIntoView();lib.querySelector('.asmli button').click();o.pumpDots=__A.env.vol.length;
   w().querySelector('[data-aa=save]').click();document.getElementById('asmLib').querySelector('.asmnm').value='My test';document.getElementById('asmLib').querySelector('[data-lb=save]').click();o.saved=(UI.asmSaved||[]).some(s=>s.n==='My test');
   return JSON.stringify(o)})()"""))
  pg.screenshot(path='/tmp/asmt/a18.png');b.close()
print(errs)
