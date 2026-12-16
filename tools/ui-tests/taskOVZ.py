# for: task OVZ
# Overview threshold + warp zoom (Ilja, 15 Dec 2026): python3 tools/ui-tests/taskOVZ.py index.html
# 1. a pinch (ctrl+wheel) zooms time on after the track height reached its limit; the overview opens only at the real far end
# 2. after it opened, a small zoom-in bounce does not leave it (lock + threshold); a real zoom-in does
# 3. right after leaving, zooming out does not open it again at once (cool-down)
# 4. a notched mouse wheel (eased) still opens it about one notch past the far end
# 5. warp view: zoom is time and height together (task WFX 25, Ilja 16 Dec 02:45; was time only), zooming out is held softly (the clip stays in view), never the overview; zooming in answers at once
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/ovzt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8843'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8843','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=16,spb=.5,n=Math.round(beats*spb*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0);
 for(let k=0;k<beats*2;k++){const i0=Math.round(k*spb/2*sr);for(let i=0;i<sr*.1&&i0+i<n;i++)L[i0+i]+=Math.sin(i*.05)*Math.exp(-i/1000)}
 const id=addBuf(ab),A=mkTrack('audio',null,'Bass'),t=mkTrack('audio',null,'Drums');S.tracks=[A,t];
 const c=mkClip({start:16,len:beats,off:0,name:'Drums',buf:id,dur:ab.duration});t.clips.push(c);A.clips.push(mkClip({start:0,len:48,off:0,name:'Bass',buf:id,dur:ab.duration}));
 window.__c=c;V.x=-2;V.ppb=18;V.th=150;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
ST="JSON.stringify({ppb:V.ppb,th:V.th,min:Math.min(arrW/(mapLen()-MAPL())*.55,600),ov:OVW.on,wz:WZ.on,fit:WZ.c?arrW*.92/WZ.c.len:0})"
fails=[]
def ck(n,v,info=''):
  print(('ok   ' if v else 'FAIL ')+n+('  '+str(info) if info else ''))
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8843/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c);st=lambda:json.loads(ev(ST))
  def pinch(dy,n,wait=16,stop_ov=None):
    for i in range(n):
      pg.keyboard.down('Control');pg.mouse.wheel(0,dy);pg.keyboard.up('Control');pg.wait_for_timeout(wait)
      if stop_ov is not None and ev('OVW.on')==stop_ov:return i
    return n
  ev(SET);pg.wait_for_timeout(500)
  r=ev("(()=>{const q=arr.getBoundingClientRect();return [q.left+q.width/2,q.top+q.height/2]})()");pg.mouse.move(r[0],r[1])
  # 1
  last=None
  for i in range(200):
    pre=st();pinch(8,1)
    if ev('OVW.on'):last=pre;break
  ck('overview opened by pinching out',last is not None)
  if last:
    ck('time went on after the track height bottomed out',last['th']<=34.5 and last['ppb']<=last['min']*1.02,last)
  pg.wait_for_timeout(100)
  # 2
  pinch(-3,4)
  ck('a small zoom-in bounce right after opening keeps the overview',ev('OVW.on'))
  pg.wait_for_timeout(500)
  k=pinch(-10,60,stop_ov=False)
  ck('a real zoom-in leaves the overview',not ev('OVW.on'),k)
  # 3
  pinch(10,6)
  ck('zooming out right after leaving does not reopen it at once',not ev('OVW.on'))
  pg.wait_for_timeout(700)
  # 4 notched wheel (eased), no Control: set the zoom key so a plain notch zooms? use ctrl + 80 px notches
  ev("V.ppb=1e-3;clampV();dirty=true");pg.wait_for_timeout(700)
  opened=False
  for i in range(4):
    pg.keyboard.down('Control');pg.mouse.wheel(0,80);pg.keyboard.up('Control');pg.wait_for_timeout(250)
    if ev('OVW.on'):opened=i+1;break
  ck('a notched wheel opens it within two notches at the far end',opened and opened<=2,opened)
  ev("ovwLeave(null)");pg.wait_for_timeout(700)
  ck('fade is slower (300 ms)',ev('OVW.DUR')==300)
  # 5 warp
  ev("V.ppb=18;V.th=150;V.x=-2;clampV();dirty=true");pg.wait_for_timeout(200)
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(400)
  r=ev("(()=>{const c=__c,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),q=arr.getBoundingClientRect();return [q.left+(G.x+G.w/2)*ZOOM,q.top+(G.y+G.h*.4)*ZOOM]})()");pg.mouse.move(r[0],r[1])
  ck('pointer is over the arrangement',ev("document.elementFromPoint(%f,%f)===arr"%(r[0],r[1])))
  s0=st();pinch(8,10);s1=st()
  ck('warp: zooming out answers at full speed at first',s1['ppb']<s0['ppb']*.55,(s0['ppb'],s1['ppb']))
  ck('warp: zoom is time and height together (task WFX 25)',s1['th']<s0['th']-.01)
  pinch(8,150);s2=st()
  ck('warp: never the overview, warp stays open',(not s2['ov']) and s2['wz'])
  ck('warp: held softly, the clip stays in view',s2['ppb']>=s2['fit']*.219 and s2['ppb']<s2['fit']*.3,(s2['ppb'],s2['fit']))
  pinch(-8,1);s3=st()
  ck('warp: zooming in answers at once',s3['ppb']>s2['ppb']*1.03,(s2['ppb'],s3['ppb']))
  ev("WZ_HOOKS.leave?WZ_HOOKS.leave():wzLeave()");pg.wait_for_timeout(300)
  ck('no page errors',not errs,errs[:3])
  b.close()
srv.kill()
print('FAILED: '+', '.join(fails) if fails else 'ALL OK')
sys.exit(1 if fails else 0)
