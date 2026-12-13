# for: task DCR
# Double-click reset: clip gain handle and readout, fade length, fade curve, one undo step, no nudge; a data-d slider.
# Usage: python3 dcr_headless_test.py <repo>
import subprocess,time,json,sys,os
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/dcrtest/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html')).read().replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1);open(site+'/index.html','w').write(s)
subprocess.run('pkill -f "http.server 8813"',shell=True);srv=subprocess.Popen(['python3','-m','http.server','8813','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];ok=True
def chk(n,c):
  global ok;print(('PASS ' if c else 'FAIL ')+n);ok&=bool(c)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':900}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8813/index.html');pg.wait_for_timeout(7000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("""(()=>{S.tracks.length=0;V.y=0;V.x=0;V.ppb=40;UI.follow=false;const t=mkTrack('audio',null,'a','#4c8dff');S.tracks.push(t);
   const c=mkClip({start:0,len:16,name:'w'});c.gain=-15.2;c.fi=2;c.fo=2;c.fic=.4;c.foc=-.3;t.clips.push(c);window.cl=()=>S.tracks[0].clips[0];
   renderHeaders();layoutRows();dirty=true;changed(true)})()""")
  pg.wait_for_timeout(600)
  geo=json.loads(ev("""(()=>{const c=cl(),G=clipGeom(0,c),r=arr.getBoundingClientRect();return JSON.stringify({gx:G.x+G.w/2,gy:gainY(G,c.gain),r:[r.left,r.top],fx:G.x+Math.max(c.fi*V.ppb,CHL.inset),by:G.by+(G.top?0:5),bh:G.bh})})()"""))
  L,T=geo['r'];print(geo)
  def dbl(x,y,jit=0):
    pg.mouse.move(L+x,T+y);pg.mouse.down();pg.mouse.move(L+x,T+y+jit);pg.mouse.up();pg.mouse.down();pg.mouse.up();pg.mouse.dblclick(L+x,T+y)
  u0=ev("UNDO.length")
  # a real double-click: two clicks (with a jitter) then the dblclick event
  pg.mouse.move(L+geo['gx']+30,T+geo['gy'])  # over the readout text
  pg.mouse.dblclick(L+geo['gx']+30,T+geo['gy'],delay=40)
  pg.wait_for_timeout(200)
  chk('gain readout dblclick -> 0 dB',ev("cl().gain")==0)
  chk('one undo step',ev("UNDO.length")==u0+1)
  ev("undo()")
  pg.wait_for_timeout(200);print('after undo gain',ev("cl().gain"))
  chk('undo restores -15.2',abs(ev("cl().gain")+15.2)<.01)
  # handle itself with a jittery pointer between the clicks
  pg.mouse.move(L+geo['gx'],T+geo['gy']);pg.mouse.down();pg.mouse.move(L+geo['gx'],T+geo['gy']+4);pg.mouse.up()
  pg.mouse.dblclick(L+geo['gx'],T+geo['gy']+4,delay=40);pg.wait_for_timeout(200)
  chk('handle dblclick after nudge -> 0',ev("cl().gain")==0)
  # fade length
  ev("DCR_HOOKS");pg.mouse.dblclick(L+geo['fx'],T+geo['by'],delay=40);pg.wait_for_timeout(200)
  print('fi',ev("cl().fi"),'fic',ev("cl().fic"))
  chk('fade length dblclick -> 0',ev("cl().fi")==0)
  chk('count',ev("DCR_HOOKS.count()")>=2)
  # slider with data-d
  ev("""(()=>{const i=document.createElement('input');i.type='range';i.min=0;i.max=100;i.value=80;i.dataset.d='25';i.id='dcrT';i.style.cssText='position:fixed;left:5px;top:5px;width:200px;z-index:99999';document.body.appendChild(i);window.__in=0;i.addEventListener('input',()=>__in++)})()""")
  pg.mouse.dblclick(100,12);pg.wait_for_timeout(100)
  chk('slider with data-d resets',ev("document.getElementById('dcrT').value")=='25' and ev("__in")>=1)
  # the families resolved by key (Quantize, Feel, Push arp, modulators, strip silence, voice, live quantize)
  cases=[('data-pq','str',30,'100'),('data-pq','sw',70,'50'),('data-fs','ht',30,'12'),('data-r','gate',150,'60'),('data-mp','hz',9,'1'),('data-cd','thr',-20,'-45'),('data-eg','depth',10,'60'),('data-a','minMs',200,'60'),('data-k','thr',-20,'-42')]
  for n,(at,k,v,d) in enumerate(cases):
    ev("""(()=>{const w=document.createElement('label');w.className='a2r';const i=document.createElement('input');i.type='range';i.min=-100;i.max=300;i.value=%d;i.setAttribute('%s','%s');i.id='dcrF%d';w.style.cssText='position:fixed;left:5px;top:%dpx;width:200px;z-index:99999';w.appendChild(i);document.body.appendChild(w)})()"""%(v,at,k,n,40+n*20))
    pg.mouse.dblclick(100,48+n*20);pg.wait_for_timeout(60)
    chk(at+'='+k+' -> '+d,ev("document.getElementById('dcrF%d').value"%n)==d)
  # settings slider by id, piano roll velocity lane
  ev("""(()=>{const i=document.createElement('input');i.type='range';i.min=0;i.max=100;i.value=70;i.id='setEdge2';document.body.appendChild(i)})()""")
  ev("""(()=>{const i=document.getElementById('setEdge');window.__se=i;i.value=80;i.style.cssText='position:fixed;left:5px;top:260px;width:200px;z-index:99999';document.body.appendChild(i)})()""")
  pg.mouse.dblclick(100,268);pg.wait_for_timeout(80)
  chk('settings slider by id (Edge light -> 0)',ev("__se.value")=='0')
  ev("""(()=>{S.tracks.length=0;const t=mkTrack('inst',Object.keys(PRESETS)[0]);S.tracks.push(t);const c=mkClip({start:0,len:8,name:'k',notes:[{p:60,s:1,l:1,v:.3},{p:62,s:2,l:1,v:.5}]});t.clips.push(c);renderHeaders();layoutRows();openPR(t,c);window.__pn=()=>S.tracks[0].clips[0].notes})()""")
  pg.wait_for_timeout(900)
  g=json.loads(ev("""(()=>{const r=prc.getBoundingClientRect(),h=r.height/ZOOM;return JSON.stringify({x:r.left+(KEYW+(1-PR.x)*PR.ppb)*ZOOM,y:r.top+(h-VELH/2)*ZOOM})})()"""))
  u1=ev("UNDO.length");pg.mouse.dblclick(g['x'],g['y'],delay=40);pg.wait_for_timeout(200)
  chk('velocity lane dblclick -> .8',abs(ev("__pn()[0].v")-.8)<1e-6 and abs(ev("__pn()[1].v")-.5)<1e-6)
  chk('velocity reset is one undo step',ev("UNDO.length")==u1+1)
  chk('no page errors',not errs);print(errs)
srv.terminate();sys.exit(0 if ok else 1)
