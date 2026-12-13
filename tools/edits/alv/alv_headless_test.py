# for: task ALV
# Live value line: serve a copy of index.html with the eval hook, build 3 lanes (p: sine, clip cut envelope, envelope on a p: lane),
# move the playhead while stopped and check the strips move; then play and check they glide and update. Usage: python3 alv_headless_test.py <repo>
import subprocess,time,json,sys,os,shutil
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/alvtest/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html')).read().replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(site+'/index.html','w').write(s)
subprocess.run('pkill -f "http.server 8812"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8812','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];ok=True
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':900}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8812/index.html');pg.wait_for_timeout(7000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("""(()=>{S.tracks.length=0;V.y=0;V.x=0;V.ppb=40;UI.follow=false;
   const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const id='t:'+t.id+':vol';const L=[];for(let i=0;i<=32;i++)L.push({b:i*.25,v:.5+.35*Math.sin(i*Math.PI/2)});S.pauto={};S.pauto[id]=L;
   const t2=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t2);const id2='t:'+t2.id+':pan';const c=aiPutClip(t2,0,12,'x',[{p:60,s:0,l:1,v:100}]);const L2=[];for(let i=0;i<=40;i++)L2.push({b:i*.25,v:.5+.4*Math.sin(i*Math.PI/4)});const k='e:'+id2;(c.envL={})[k]=[{id:tlLid(),z:tlTopZ(),pts:L2}];tlDirty(c,k);tlNormAll();
   const c3=aiPutClip(t,0,12,'y',[{p:60,s:0,l:1,v:100}]);c3.env.cut=[{b:0,v:.1},{b:6,v:.9},{b:12,v:.2}];
   t.lanes=['p:'+id,'cut'];t2.lanes=['p:'+id2];renderHeaders();layoutRows();pos=2;dirty=true;changed(false)})()""")
  pg.wait_for_timeout(800)
  ys=lambda:ev("[...document.querySelectorAll('#alvW i')].map(i=>i.style.display==='none'?null:i.style.transform)")
  a=ys();ev("pos=2.25;dirty=true");pg.wait_for_timeout(300);c=ys()
  st=json.loads(ev("JSON.stringify(ALV_HOOKS.stat())"));print('stopped',st,a,c)
  ok&=st['lanes']==3 and all(a) and all(c) and a[0]!=c[0] and a[1]!=c[1] and a[2]!=c[2]
  ev("pos=13;dirty=true");pg.wait_for_timeout(300);d=ys();print('past clips',d);ok&=d[0] is not None and d[1] is None
  ev("pos=0;toggle()");pg.wait_for_timeout(1500);st2=json.loads(ev("JSON.stringify(ALV_HOOKS.stat())"));ev("toggle()");print('playing',st2)
  ok&=st2['n']['set']>st['n']['set']+20
  ev("UI.alv=false;dirty=true");pg.wait_for_timeout(300);ok&=ev("document.getElementById('alvW').style.display")=='none'
  print(errs);ok&=not errs;b.close()
srv.kill();print('ALV test','PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
