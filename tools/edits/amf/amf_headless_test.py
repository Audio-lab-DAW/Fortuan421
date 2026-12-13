# for: task AMF
# The Map's automation strip scrolls with the playhead while playing (like the wave view), keeps the playhead in place, and draws nothing at rest.
# Usage: python3 amf_headless_test.py <repo>   (needs pip playwright and /usr/bin/google-chrome)
import subprocess,time,json,sys,os,hashlib
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/amftest/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html')).read().replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(site+'/index.html','w').write(s)
subprocess.run('pkill -f "http.server 8815"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8815','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];ok=True
def chk(n,c):
  global ok;print(('PASS ' if c else 'FAIL ')+n);ok&=bool(c)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':900}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8815/index.html');pg.wait_for_timeout(8000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("""(()=>{S.tracks.length=0;V.y=0;V.x=0;V.ppb=6;UI.follow=false;UI.mapH=160;applyMapH();
   const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const id='t:'+t.id+':vol';S.pauto={};S.pauto[id]=[{b:0,v:.2},{b:4,v:.9,c:.6},{b:8,v:.3},{b:8,v:.8},{b:16,v:.1},{b:24,v:.7}];
   const c=aiPutClip(t,0,64,'y',[{p:60,s:0,l:1,v:100}]);c.env.cut=[{b:0,v:.1},{b:2,v:.9},{b:4,v:.2}];c.envLoop={cut:4};
   t.lanes=['p:'+id,'cut'];renderHeaders();layoutRows();dirty=true;changed(false);pos=0;lfMvVis()})()""")
  pg.wait_for_timeout(1500)
  snap=lambda:hashlib.md5(ev("document.getElementById('lfAu').toDataURL()").encode()).hexdigest()
  st=lambda:json.loads(ev("JSON.stringify({on:LFAU.on,d:LFAU.draws,b0:LFAU.b0,phx:LFAU.phx,vx:V.x,pos:curDisp(),play:play.on})"))
  s0=st();print(s0);chk('strip on',s0['on'])
  ev("toggle()");pg.wait_for_timeout(600);a=st();h1=snap();pg.wait_for_timeout(1000);c=st();h2=snap();print(a,c)
  chk('playing with Follow off in the arrangement: arrangement view still (V.x %s -> %s)'%(a['vx'],c['vx']),a['vx']==c['vx'])
  chk('strip keeps drawing while playing (%d draws in 1 s)'%(c['d']-a['d']),c['d']-a['d']>=15)
  chk('strip window scrolls with the playhead (b0 %.3f -> %.3f)'%(a['b0'],c['b0']),c['b0']>a['b0']+.5)
  chk('picture changes while playing',h1!=h2)
  chk('playhead stays in place (x %.1f / %.1f)'%(a['phx'] or -1,c['phx'] or -1),a['phx'] is not None and c['phx'] is not None and abs(a['phx']-c['phx'])<2)
  ev("toggle()");pg.wait_for_timeout(500);e1=st();pg.wait_for_timeout(1200);e2=st()
  chk('rests after stop (%d -> %d draws)'%(e1['d'],e2['d']),e1['d']==e2['d'])
  ev("pos=12;dirty=true");pg.wait_for_timeout(400);e3=st();chk('moving the playhead while stopped scrolls it',e3['d']>e2['d'] and e3['b0']>e2['b0'])
  ev("UI.lfWv=UI.lfWv||{};UI.lfWv.z=2");pg.wait_for_timeout(400);e4=st();chk('wave zoom applies to the strip',e4['d']>e3['d'])
  ev("UI.amf=false;LFAU.dirty=true");pg.wait_for_timeout(400);e5=st();chk('UI.amf=false = old arrangement window (b0 = V.x)',abs(e5['b0']-e5['vx'])<1e-6)
  ev("UI.amf=true;LFAU.dirty=true")
  print(errs);chk('no page errors',not errs);b.close()
srv.kill();print('AMF test','PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
