# for: task TLA
import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'cA',kind:'midi',start:0,len:16,notes:[],name:'A',env:{vol:[{b:2,v:.3},{b:4,v:.9},{b:6,v:.3},{b:8,v:.8},{b:10,v:.2}]}}];t.lanes=['vol'];S.tracks.push(t);window.__T=t;V.x=-1;V.ppb=20;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const T=window.__T,c=T.clips[0],R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms)),r={};
   const top=AY+TRY[0]+V.th-V.y,px=b=>X0+(b-V.x)*V.ppb,py=v=>top+3+tlD('vol')+(1-v)*(LH-6-tlD('vol'));
   const P=c.env.vol;TL.sel=new Set([P[0],P[1],P[2]]);const u0=UNDO.length;
   arr.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,button:2,...cl(px(4),py(.9))}));await sl(200);
   const m=document.querySelector('#ctxm');r.head=m&&m.innerText.split('\\n')[0];
   const it=[...document.querySelectorAll('#ctxm *')].find(e=>e.children.length===0&&e.textContent.trim()==='Hold');if(it)it.click();await sl(200);
   r.s=P.map(q=>q.s||'');r.undo=UNDO.length-u0;r.sel=TL.sel.size;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print('errors',errs[:6])
