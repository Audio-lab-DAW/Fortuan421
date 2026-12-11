# for: task ASM13/14
import subprocess,time
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8799"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/asmt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  print(ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const A={id:rid(),start:0,len:8,name:'Clip',notes:[{s:0,p:60,l:1,v:100}],env:{vol:[{b:0,v:.2},{b:4,v:.8},{b:8,v:.4}]}};t.clips.push(A);window.__A=A;selC=A.id;renderHeaders();return 1})()"""))
  print(ev("""(()=>{const o={};const w=()=>document.getElementById('asmWin');
   ASM.w&&0;const pen=document.querySelector('.penbtn,[data-pen],.pen');return 0})()"""))
  r=ev("""(()=>{const o={},W={shape:'sine',depth:60,center:.5,rate:4,phase:0,curve:0};
   const cross=P=>{const c=[];for(let i=1;i<P.length;i++){const a=P[i-1].v-.5,b=P[i].v-.5;if(a<0&&b>=0)c.push(P[i].b)}return c};
   for(const wv of [0,30,80,100,-100]){W.warp=wv;const c=cross(asmGenPts(W,8,1));o['w'+wv]=[c.length,+(c[1]-c[0]).toFixed(3),+(c[c.length-1]-c[c.length-2]).toFixed(3)]}
   return JSON.stringify(o)})()""");print(r)
  b.close()
print(errs)
