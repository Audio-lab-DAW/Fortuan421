# for: task ASM5
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  print(ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const N=()=>[{s:0,p:60,l:1,v:100}];const mk=(st)=>({id:rid(),start:st,len:8,name:'Clip',notes:N(),env:{vol:[{b:0,v:.3},{b:8,v:.9}]}});const A=mk(8),B=mk(16),C=mk(40);t.clips.push(A,B,C);window.__A=A;window.__B=B;window.__C=C;window.__t=t;selC=A.id;renderHeaders();layoutRows();openEnvEditor(t,A,'vol');return JSON.stringify(ASM.w.gn)})()"""))
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin');const o={};const R=asmRanges(ASM.w);o.ranges=R.map(r=>r.k+':'+r.a+'-'+r.b);
   w().querySelector('[data-atab=gen]').click();w().querySelector('[data-ar=bars]').click();w().querySelector('[data-as=tri]').click();
   const n=c=>c.env.vol.length;o.bars={A:n(__A),B:n(__B),C:n(__C),a0:__A.env.vol[0].b};
   w().querySelector('[data-ar=all]').click();w().querySelector('[data-as=sine]').click();o.all={A:n(__A),B:n(__B),C:n(__C)};
   w().querySelector('[data-ar=clip]').click();w().querySelector('[data-as=square]').click();o.clip={A:n(__A),B:n(__B),C:n(__C)};
   const t=w().querySelector('[data-aa=repT]');t.click();o.off={B:JSON.stringify(__B.env.vol),C:JSON.stringify(__C.env.vol)};
   w().querySelector('.fwc').click();o.rev={A:JSON.stringify(__A.env.vol),B:JSON.stringify(__B.env.vol)};return JSON.stringify(o)})()"""))
  print(ev("""(()=>{const w=()=>document.getElementById('asmWin');openEnvEditor(__t,__A,'vol');w().querySelector('[data-atab=gen]').click();w().querySelector('[data-ar=clip]').click();w().querySelector('[data-as=sine]').click();const E=__A.env.vol;const i=3;const before=E[i].v;E[i].v=0.05;const d=w().querySelector('[data-ag=depth]');d.value=20;d.dispatchEvent(new Event('input',{bubbles:true}));const after=__A.env.vol[i].v;
   const c=w().querySelector('[data-ag=curve]');c.value=10;c.dispatchEvent(new Event('input',{bubbles:true}));const after2=__A.env.vol[i].v;w().querySelector('[data-as=tri]').click();const reset=__A.env.vol.some(q=>Math.abs(q.v-.05)<1e-4);return JSON.stringify({before,after,after2,reset,ov:ASM.w.ov})})()"""))
  print(errs);b.close()
srv.kill()
