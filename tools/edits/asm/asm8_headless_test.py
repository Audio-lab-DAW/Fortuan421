# for: task ASM8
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
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin'),n=()=>__A.env.vol.length,V=()=>JSON.stringify(__A.env.vol),o={};const set=(k,v)=>{const s=w().querySelector('[data-ag='+k+']');s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}));s.dispatchEvent(new Event('change',{bubbles:true}))};
   const orig=V();w().querySelector('[data-atab=gen]').click();o.preview=n();w().querySelector('[data-atab=edit]').click();o.untouched_back=(V()===orig);
   w().querySelector('[data-atab=gen]').click();w().querySelector('[data-as=sine]').click();const sine=V();w().querySelector('[data-atab=edit]').click();o.kept=(V()===sine);
   w().querySelector('[data-atab=gen]').click();set('depth',30);const d30=V();w().querySelector('[data-atab=edit]').click();o.kept2=(V()===d30);
   o.hist=ASM.w.hs.length+'/'+ASM.w.hi;w().querySelector('[data-ah=u]').click();o.undo1=(V()===sine);w().querySelector('[data-ah=u]').click();w().querySelector('[data-ah=u]').click();o.undoAll=(V()===orig);w().querySelector('[data-ah=r]').click();o.redo=(V()!==orig);
   w().querySelector('[data-atab=gen]').click();w().querySelector('[data-ac=cyc]').click();const c=w().querySelector('[data-ag=cyc]');o.cycAttr=c.step+'/'+c.min;set('cyc',1.5);o.rate=ASM.w.o.rate;w().querySelector('[data-au=hz]').click();const h=w().querySelector('[data-ag=cyc]');o.hzAttr=h.step;
   return JSON.stringify(o)})()"""))
  print(errs);b.close()
srv.kill()
