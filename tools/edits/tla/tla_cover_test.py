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
  ev(pg,"""(()=>{const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'cA',kind:'midi',start:0,len:16,notes:[],name:'A',env:{vol:[{b:2,v:.3},{b:6,v:.9},{b:10,v:.3}]}},{id:'cB',kind:'midi',start:16,len:16,notes:[],name:'B',env:{vol:[{b:1,v:.5},{b:5,v:.2},{b:9,v:.8},{b:13,v:.4}]}}];t.lanes=['vol'];S.tracks.push(t);window.__T=t;V.x=-1;V.ppb=20;V.th=60;layoutRows();renderHeaders();dirty=true;return 1})()""")
  pg.wait_for_timeout(500)
  print(ev(pg,"""(async()=>{const T=window.__T,[A,B]=T.clips,R=arr.getBoundingClientRect(),z=ZOOM,cl=(x,y)=>({clientX:R.left+x*z,clientY:R.top+y*z}),sl=ms=>new Promise(r=>setTimeout(r,ms));
   const o={bubbles:true,cancelable:true,pointerId:1,button:0,buttons:1},top=AY+TRY[0]+V.th-V.y,gy=top+3,r={},px=b=>X0+(b-V.x)*V.ppb;
   const drag=async(b0,db)=>{const gx=px(b0);arr.dispatchEvent(new PointerEvent('pointerdown',{...o,...cl(gx,gy)}));for(let i=1;i<=6;i++){arr.dispatchEvent(new PointerEvent('pointermove',{...o,...cl(gx+db*V.ppb*i/6,gy)}));await sl(30)}arr.dispatchEvent(new PointerEvent('pointerup',{...o,buttons:0,...cl(gx+db*V.ppb,gy)}));await sl(100)};
   const f=c=>JSON.stringify((c.env&&c.env.vol||[]).map(q=>q.b)),orig=JSON.stringify(B.env.vol);
   const runCase=async(db)=>{await drag(3,db);const o2={a:f(A),b:f(B),cv:(B.envCov||{}).vol?B.envCov.vol[0].dots.length:0};const bb=tlBox(B,'vol');await drag(B.start+bb.s+(db===20?10:6)-16+16-(db===20?10:6)+ (db===20?10:6) ,-db);return o2};
   r.case20=await runCase(20);r.afterBack20=f(B)+f(A)+(orig===JSON.stringify(B.env.vol));
   r.case16=await runCase(16);r.afterBack16=f(B)+f(A)+(orig===JSON.stringify(B.env.vol));
   r.case32=await runCase(32);r.afterBack32=f(B)+f(A)+(orig===JSON.stringify(B.env.vol));
   await drag(3,20);r.A1=f(A);r.B1=f(B);r.cov=JSON.stringify((B.envCov||{}).vol&&B.envCov.vol.map(e=>[e.s,e.e,e.dots.length]));
   const play=tlPlay(B,'vol').length;r.play=play;
   arr.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,button:2,...cl(px(16+6),top+3+tlD('vol')+(1-.9)*(LH-6-tlD('vol')))}));
   uvAMarq({rect:{x0:px(16),x1:px(40),y0:top,y1:top+LH},sh:false});const GM=tlGrpMap();r.selGroups=[...new Set([...TL.sel].map(q=>GM.get(q)))].length;r.sel=TL.sel.size;
   await drag(26,-20);r.A2=f(A);r.B2=f(B);r.boxB=JSON.stringify(B.envBox||null);r.covAfter=JSON.stringify(B.envCov||null);r.same=orig===JSON.stringify(B.env.vol);
   return JSON.stringify(r)})()"""))
  b.close()
srv.kill();print('errors',errs[:6])
