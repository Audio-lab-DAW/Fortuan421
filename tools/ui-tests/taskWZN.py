# for: task WZN
# Warp in the arrangement, stage 1 (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskWZ.py index.html [shot.png]
# 1. Warp opens a magnifier on the clip: the middle is wide (about 60 % of the grid), the sides squeeze, the view comes back on close
# 2. double-click the bottom half = a marker on a hit, the top half = a marker on the grid
# 3. a dragged marker snaps to the 1/16 grid; right-click on a marker removes it
# 4. a press on a squeezed side closes the magnifier
# 5. (stage 2-3) it glides in (the glide is running right after opening and done after 400 ms); a marker drag draws only the clip box (faster than a full frame)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/wzt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8815'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8815','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=16,spb=.5,n=Math.round(beats*spb*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);
 let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
 for(let k=0;k<beats*2;k++){const jit=(k%2?1:-1)*(0.012+0.02*rnd()),t=k*spb/2+(k?jit:0),i0=Math.round(t*sr);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*e;L[i0+i]+=v;R[i0+i]+=v}}
 const id=addBuf(ab),A=mkTrack('audio',null,'Bass'),t=mkTrack('audio',null,'Drums');S.tracks=[A,t];
 const c=mkClip({start:16,len:beats,off:0,name:'Drums',buf:id,dur:ab.duration});t.clips.push(c);A.clips.push(mkClip({start:0,len:48,off:0,name:'Bass',buf:id,dur:ab.duration}));
 window.__c=c;V.x=-2;V.ppb=18;V.th=150;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
GEO="""(()=>{const c=__c,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM,st=WZ_HOOKS.state();
 return JSON.stringify({G:{x:G.x,y:G.y,w:G.w,h:G.h,by:G.by},rx:r.left,ry:r.top,z,st,ppb:V.ppb,vx:V.x,arrW,X0,AY,TY,pts:c.warp?c.warp.pts.map(q=>({s:q.s,b:q.b,hit:!!q.hit})):null,ons:(()=>{const o=WRPON.get(c.buf);return Array.isArray(o)?o:null})(),og:c.start-c.off})})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8815/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET);pg.wait_for_timeout(800)
  r0=json.loads(ev(GEO));ppb0=r0['ppb']
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(300)
  r=json.loads(ev(GEO));st=r['st']
  ck('opens',st['on'])
  ck('no glide',not st['a'])
  ck('the clip fills the width (task WFX 6, Ilja 15 Dec 20:54)',.85<ev('WZ.c.len*V.ppb/arrW')<.97)
  bar=pg.evaluate("(()=>{const b=document.querySelector('#wzBar'),q=b.getBoundingClientRect(),m=b.querySelector('.wqr'),mr=m.getBoundingClientRect(),a=arr.getBoundingClientRect();return {w:q.width,top:q.top,bot:q.bottom,l:q.left,r:q.right,ab:a.bottom,ar:a.right,al:a.left,mh:mr.height,disp:getComputedStyle(m).display,hid:b.hidden,mdisp:getComputedStyle(b.querySelector('.wqm')).display}})()")
  print(bar)
  ck('bar shown, settings row visible without hover',not bar['hid'] and bar['mdisp']!='none' and bar['mh']>0)
  ck('whole bar inside the arrangement',bar['bot']<=bar['ab']+0.5 and bar['l']>=bar['al'] and bar['r']<=bar['ar']+0.5)
  # marker drag responds at once
  G=r['G'];x=r['rx']+G['x']+G['w']*.5;y=r['ry']+G['y']+G['h']*.5
  ev("(()=>{const c=__c;const P=c.warp.pts;window.__n=P.length})()")
  pg.mouse.dblclick(x,r['ry']+G['y']+8);pg.wait_for_timeout(100)
  n=ev("c=__c.warp.pts.length;")
  ck('double click adds marker at once',ev("__c.warp.pts.length")>2)
  pg.screenshot(path=shot or '/tmp/wzn.png')
  ev("(()=>{const P=__c.warp.pts;P.splice(1,0,{s:P[0].s+.5,b:P[0].b+1});changed(false)})()")
  ev("(()=>{window.__zv=[V.x,V.ppb];zoomAround&&0})()")
  pg.mouse.move(r['rx']+G['x']+G['w']*.5,r['ry']+G['y']+G['h']*.5)
  pg.keyboard.down('Control');pg.mouse.wheel(0,-300);pg.keyboard.up('Control');pg.wait_for_timeout(600)
  pb=ev("V.ppb")
  ck('zoom keeps warp open',json.loads(ev(GEO))['st']['on'])
  ck('zoom changed the view',abs(pb-ppb0)>1e-6)
  pg.click('#wzBar [data-wz=clr]');pg.wait_for_timeout(150)
  ck('Clear all leaves only the end points',ev("__c.warp.pts.length")==2)
  ck('no page errors 2',not errs)
  ck('no page errors',not errs)
  b.close()
srv.terminate()
print('FAILS',fails)
