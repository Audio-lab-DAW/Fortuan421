# for: task PNP
import subprocess,time,json
from playwright.sync_api import sync_playwright
subprocess.run('pkill -f "http.server 8797"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8797','-d','/tmp/pnp/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  print(ev("""(()=>{const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);renderHeaders();layoutRows();const id=t.id+':fk';window.__id=id;const L=[];for(let i=0;i<=40;i++)L.push({b:i*.2,v:.5+.3*Math.sin(i)});S.pauto={};S.pauto[id]=L;t.lanes=['p:'+id];window.__t=t;renderHeaders();layoutRows();dirty=true;changed(false);return 'ok '+id+' '+t.lanes})()"""))
  pg.wait_for_timeout(500)
  pos=ev("""(()=>{const i=S.tracks.indexOf(__t);const top=AY+TRY[i]+lgzTh(i)-V.y;const r=arr.getBoundingClientRect();return JSON.stringify({x0:r.left+X0,ppb:V.ppb,top:r.top+top,LH,n:S.pauto[__id].length})})()""")
  print(pos);P=json.loads(pos)
  # slide across from beat 1.0 to beat 5.0, drawing a ramp from low to high, starting in empty space (y near top of lane)
  y0=P['top']+4;y1=P['top']+P['LH']-4;xa=P['x0']+1.01*P['ppb'];xb=P['x0']+5.0*P['ppb']
  u0=ev("UNDO.length");pg.mouse.move(xa,y1);pg.mouse.down()
  for i in range(1,41):pg.mouse.move(xa+(xb-xa)*i/40,y1+(y0-y1)*i/40)
  pg.mouse.up()
  print(ev("""(()=>{const L=S.pauto[__id];const inr=L.filter(q=>q.b>1.05&&q.b<4.95);const o={n:L.length,inRange:inr.length,undo:UNDO.length,sorted:L.every((q,i)=>!i||L[i-1].b<=q.b+1e-9)};
    o.rising=inr.length>2&&inr[inr.length-1].v>inr[0].v+.5;o.maxdev=Math.max(...inr.map(q=>{const t=(q.b-1.01)/4,e=1-(1-0)*0;return 0}));return JSON.stringify(o)})()"""),'undo before',u0)
  print(ev("(()=>{const L=S.pauto[__id];return JSON.stringify(L.filter(q=>q.b>0.8&&q.b<5.3).map(q=>[+q.b.toFixed(2),+q.v.toFixed(2)]))})()"))
  # sine stroke, then a plain click
  import math
  xs=P['x0']+6*P['ppb'];xe=P['x0']+10*P['ppb'];mid=P['top']+P['LH']/2
  pg.mouse.move(xs,mid);pg.mouse.down()
  for i in range(1,161):pg.mouse.move(xs+(xe-xs)*i/160,mid-16*math.sin(i/160*4*math.pi))
  pg.mouse.up()
  print(ev("(()=>{const L=S.pauto[__id].filter(q=>q.b>5.9&&q.b<10.1);return JSON.stringify({n:L.length,min:Math.min(...L.map(q=>q.v)),max:Math.max(...L.map(q=>q.v)),undo:UNDO.length})})()"))
  n0=ev("S.pauto[__id].length");pg.mouse.click(P['x0']+11*P['ppb'],P['top']+8)
  print('click adds',ev("S.pauto[__id].length")-n0)
  # dense lane: 600 dots over 0..12 beats (about 2 px apart), press 9 px above the line and slide flat
  ev("(()=>{const L=[];for(let i=0;i<=600;i++)L.push({b:i*.02,v:.3});S.pauto[__id]=L;dirty=true;changed(false)})()")
  xa=P['x0']+3*P['ppb'];xb=P['x0']+6*P['ppb'];yy=P['top']+3+(1-.3)*(P['LH']-6)-9
  pg.mouse.move(xa,yy);pg.mouse.down()
  for i in range(1,31):pg.mouse.move(xa+(xb-xa)*i/30,yy)
  pg.mouse.up()
  print('dense',ev("(()=>{const L=S.pauto[__id].filter(q=>q.b>2.9&&q.b<6.1);return JSON.stringify({n:L.length,pts:L.map(q=>[+q.b.toFixed(2),+q.v.toFixed(2)]),total:S.pauto[__id].length})})()"))
  print(errs);b.close()
srv.kill()
