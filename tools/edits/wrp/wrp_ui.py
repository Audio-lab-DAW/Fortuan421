# for: task WRP (headless warp checks; paths point at /home/user/wp, copy these files there first)
import subprocess,time,sys,json
from playwright.sync_api import sync_playwright
subprocess.run(['bash','/home/user/wp/site.sh'],check=True)
srv=subprocess.Popen(['python3','-m','http.server','8811','-d','/tmp/wpt/site'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':1000},device_scale_factor=2).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8811/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(open('/home/user/wp/drums.js').read())
  # move clip to start at beat 3 (off the bar) and zoom so it is wide
  print(ev("(()=>{const c=__c;c.start=3;V.x=0;V.ppb=60;S.tracks.forEach((t,i)=>{});selC=c.id;c.warp={on:true,pts:warpDefault(c)};const t=S.tracks[S.tracks.length-1];t.h=150;layoutRows();V.y=Math.max(0,TRY[S.tracks.indexOf(t)]-10);clampV();changed(false);return 'ok '+V.y})()"))
  pg.wait_for_timeout(1500)
  # find the warp strip
  info=json.loads(ev("""(()=>{const c=__c,r=arr.getBoundingClientRect(),z=ZOOM,x=X0+(c.start+2.2-V.x)*V.ppb;let ys=[];for(let y=0;y<r.height/z;y+=1){const H=arrHit(x,y);if(H&&H.c===c&&H.zone==='wstrip')ys.push(y)}
    return JSON.stringify({x:r.left+x*z,y:ys.length?r.top+ys[Math.floor(ys.length/2)]*z:null,n:ys.length,ons:(WRPON.get(c.buf)||'').length,z})})()"""))
  print('strip',info)
  pg.mouse.move(info['x'],info['y']);pg.wait_for_timeout(800)
  print('ons after hover',ev("(()=>{const o=WRPON.get(__c.buf);return Array.isArray(o)?o.length:String(o)})()"))
  pg.screenshot(path='/tmp/wpt/ticks.png',clip={'x':info['x']-300,'y':info['y']-120,'width':900,'height':160})
  # grab near the hit at source 1.263 s (beat 2.526 from source start) -> its x
  hx=json.loads(ev("""(()=>{const c=__c,r=arr.getBoundingClientRect(),z=ZOOM,P=c.warp.pts,bb=warpMap(P,1.2627),x=X0+(c.start+bb-c.off-V.x)*V.ppb;return JSON.stringify({x:r.left+(x+3)*z})})()"""))['x']
  pg.mouse.move(hx,info['y']);pg.mouse.down();pg.mouse.move(hx+10,info['y'],steps=3);pg.mouse.move(hx+20,info['y'],steps=3);pg.mouse.up();pg.wait_for_timeout(300)
  print('after grab',ev("(()=>JSON.stringify(__c.warp.pts.map(q=>[+q.s.toFixed(4),+q.b.toFixed(3),q.hit||0])))()"),'songbeat of marker',ev("(()=>{const c=__c;return (c.warp.pts[1].b+c.start-c.off).toFixed(3)})()"))
  # shift-drag the same marker: s changes, b stays
  mx=json.loads(ev("""(()=>{const c=__c,r=arr.getBoundingClientRect(),z=ZOOM,x=X0+(c.start+c.warp.pts[1].b-c.off-V.x)*V.ppb;return JSON.stringify({x:r.left+x*z})})()"""))['x']
  pg.keyboard.down('Shift');pg.mouse.move(mx,info['y']);pg.mouse.down();pg.mouse.move(mx+15,info['y'],steps=4);pg.mouse.up();pg.keyboard.up('Shift');pg.wait_for_timeout(300)
  print('after shift',ev("(()=>JSON.stringify(__c.warp.pts.map(q=>[+q.s.toFixed(4),+q.b.toFixed(3)])))()"))
  # undo twice
  ev("(()=>{undo();undo();return 1})()");print('after undo',ev("(()=>{const c=findClip(__c.id);return c?JSON.stringify(c.c.warp.pts.length):'gone'})()"))
  # menu chips
  pg.mouse.click(info['x'],info['y']-30,button='right');pg.wait_for_timeout(500)
  sub=pg.locator('text=Warp markers and quantize');print('submenu',sub.count())
  if sub.count():sub.first.click();pg.wait_for_timeout(600);pg.screenshot(path='/tmp/wpt/menu.png')
  print('chips',pg.locator('.mchips button',has_text='Beats').count())
  b.close()
srv.kill();print('errors',errs[:5])
