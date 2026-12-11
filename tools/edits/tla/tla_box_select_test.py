import subprocess,time
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8799','-d','/tmp/tlat/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8799/index.html');pg.wait_for_timeout(6000)
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'a',kind:'midi',start:0,len:16,notes:[],name:'a',env:{vol:[{b:1,v:.3},{b:3,v:.9},{b:5,v:.4},{b:7,v:.8},{b:12,v:.5}]}}];S.pauto=S.pauto||{};const id='t:'+t.id+':pan';S.pauto[id]=[{b:2,v:.9},{b:4,v:.9},{b:6,v:.8},{b:9,v:.5}];t.lanes=['vol','p:'+id];S.tracks.push(t);window.__A=t;window.__id=id;V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const A=window.__A,top=AY+TRY[0]+V.th-V.y,xx=b=>X0+(b-V.x)*V.ppb,r={};
   /* box from beat 2.5 to 8, spanning the lower half of the envelope lane and the top of the pan lane; started in the envelope lane */
   const box={x0:xx(2.5),x1:xx(8),y0:top+LH*.2,y1:top+LH+LH*.45};
   const R={rect:box,y0:top+LH*.5,x0:box.x0,sh:false};uvAMarq(R);
   r.env=TL.sel.size;r.p=PSEL.set.size;r.envVals=[...TL.sel].map(q=>q.b).sort();
   const H=tlLaneHs(A,'vol',top,1600)[0];r.hs=H.sel;r.hn=H.pts.length;
   /* box started in the pan lane */
   const R2={rect:box,y0:top+LH*1.3,x0:box.x0,sh:false};uvAMarq(R2);
   r.env2=TL.sel.size;r.p2=PSEL.set.size;r.pid=PSEL.id===window.__id;
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print(errs[:3])
