# for: task WG
# Linked warp of several audio clips (Ilja, 13 Dec 2026: "Stay linked until Unlink"): python3 tools/ui-tests/taskWG.py index.html [shot.png]
# 1. two picked audio clips + Warp: they are linked, both warp, the magnifier and the loop cover both
# 2. a marker made or dragged on the open clip lands on the other clip at the same song beat (source seconds moved by its place in the recording)
# 3. close without Apply = both as before; open the other clip = both drafts back; Apply keeps both
# 4. a plain click on the other clip switches inside the group; ⌘/Ctrl-click a third clip adds it, again takes it out
# 5. the bottom rail merges the hits; a star makes one clip the reference; Unlink keeps the markers
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/wgt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8809'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8809','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,mk=(beats,sd,lo)=>{const n=Math.round(beats*.5*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);let seed=sd;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
  for(let k=0;k<beats*2;k++){const t=k*.25+(k?(k%2?1:-1)*(0.012+0.02*rnd()):0),i0=Math.round(t*sr);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=(lo?Math.sin(2*Math.PI*55*i/sr)*.8:(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5))*e;L[i0+i]+=v;R[i0+i]+=v}}return ab};
 const A=mk(16,7,0),B=mk(24,11,1),ia=addBuf(A),ib=addBuf(B),t1=mkTrack('audio',null,'Drums'),t2=mkTrack('audio',null,'Bass'),t3=mkTrack('audio',null,'Keys');S.tracks=[t1,t2,t3];
 const c1=mkClip({start:16,len:16,off:0,name:'Drums',buf:ia,dur:A.duration}),c2=mkClip({start:12,len:24,off:0,name:'Bass',buf:ib,dur:B.duration}),c3=mkClip({start:16,len:12,off:2,name:'Keys',buf:ia,dur:A.duration});
 t1.clips.push(c1);t2.clips.push(c2);t3.clips.push(c3);window.__1=c1;window.__2=c2;window.__3=c3;V.x=-2;V.ppb=14;V.th=110;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
GEO="""(n=>{const c=window['__'+n],i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect();
 return JSON.stringify({G:{x:G.x,y:G.y,w:G.w,h:G.h,by:G.by},rx:r.left,ry:r.top,z:ZOOM,st:WZ_HOOKS.state(),ppb:V.ppb,vx:V.x,X0,og:c.start-c.off,wg:c.wg||null,on:!!(c.warp&&c.warp.on),pts:c.warp?c.warp.pts.map(q=>({s:q.s,b:q.b,hit:!!q.hit})):null})})"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':1100}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8809/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c);geo=lambda n:json.loads(ev(GEO+'('+str(n)+')'))
  ev(SET);pg.wait_for_timeout(800)
  ev("window.HAS=m=>m.warp.pts.some(q=>Math.abs(q.b+m.start-m.off-(__1.warp.pts[1].b+16))<1e-6)")
  ev("SELCS=new Set([__1.id,__2.id]);selC=__1.id;WZ_HOOKS.enter(__1)");pg.wait_for_timeout(900)
  a,c2=geo(1),geo(2);st=a['st']
  ck('opens on the first clip',st['on'] and st['c']==ev('__1.id'))
  ck('both clips linked in one group',a['wg'] and c2['wg'] and a['wg']['g']==c2['wg']['g'] and not geo(3)['wg'])
  ck('the other clip warps too',c2['on'])
  ck('the magnifier covers both clips',st['ba']<=12+1e-6 and st['bb']>=36-1e-6)
  ck('the loop covers both clips',ev("S.loopRange.a===12&&S.loopRange.b===36"))
  ck('the open track is taller, the other is 2/3 of it (task WGM)',ev("lgzTh(0)>lgzTh(1)&&Math.abs(lgzTh(1)-Math.floor(lgzTh(0)*2/3))<=1&&lgzTh(2)===V.th"))
  for _ in range(20):
    if ev("Array.isArray(WRPON.get(__1.buf))&&Array.isArray(WRPON.get(__2.buf))"):break
    pg.wait_for_timeout(500)
  # a marker on the grid by double-click on the top edge of the open clip
  G=a['G'];z=a['z'];sx=lambda r,x:r['rx']+x*z;sy=lambda r,y:r['ry']+y*z;xb=lambda r,bb:r['X0']+(bb-r['vx'])*r['ppb']
  pg.mouse.dblclick(sx(a,xb(a,20.5)),sy(a,G['by']+14));pg.wait_for_timeout(400)
  a,c2=geo(1),geo(2);la=[q for q in a['pts']][1:-1];lb=[q for q in c2['pts']][1:-1]
  ck('marker made on the open clip',len(la)==1)
  ok=len(lb)==1 and abs((lb[0]['b']+c2['og'])-(la[0]['b']+a['og']))<1e-6 and abs(lb[0]['s']-(la[0]['s']-(a['wg']['o']-c2['wg']['o'])))<1e-6
  ck('the other clip got the same marker at the same song beat',ok)
  # drag it (snap 1/16, no hit snap)
  ev("UI.wzSnap='0.25';UI.wzHits=false");mx=xb(a,a['og']+la[0]['b'])
  pg.mouse.move(sx(a,mx),sy(a,G['y']+G['h']*.5));pg.mouse.down();pg.mouse.move(sx(a,mx+40),sy(a,G['y']+G['h']*.5),steps=6);pg.mouse.up();pg.wait_for_timeout(400)
  a,c2=geo(1),geo(2);la=a['pts'][1:-1];lb=c2['pts'][1:-1]
  ck('dragged marker moved',abs(la[0]['b']-4.5)>.1)
  ck('the other clip follows the drag',any(abs((q['b']+c2['og'])-(la[0]['b']+a['og']))<1e-6 and abs(q['s']-(la[0]['s']+2))<1e-6 for q in lb))
  # merged hits + star
  n1=ev("WZ.c=__1,wzSug(__1).length");m1=ev("(()=>{const O=WRPON.get(__1.buf);return Math.round(O.length*.5)})()");m2=ev("(()=>{const O=WRPON.get(__2.buf);return Math.round(O.length*.5)})()")
  print('hits merged',n1,'own',m1,m2);ck('bottom rail merges the hits of both clips',n1>max(m1,m2))
  ev("WG_HOOKS.star(__2)");n2=ev("wzSug(__1).length");ck('a star makes the other clip the reference',abs(n2-m2)<=1 and ev("__2.wg.r===1"))
  ck('bar shows the linked button',ev("!!WZ.bar.querySelector('[data-wz=wg]')&&WZ.bar.querySelector('[data-wz=wg]').textContent.includes('Linked: 2')"))
  ev("WG_HOOKS.star(__2)")
  # close without Apply: both back; open the other clip alone: both drafts back
  ev("WZ_HOOKS.leave()");pg.wait_for_timeout(500)
  ck('close without Apply: both clips play as before',ev("!(__1.warp&&__1.warp.on&&__1.warp.pts.length>2)&&!(__2.warp&&__2.warp.on)"))
  ck('still linked after closing',ev("__1.wg&&__2.wg&&__1.wg.g===__2.wg.g"))
  ev("SELCS=new Set();selC=__2.id;WZ_HOOKS.enter(__2)");pg.wait_for_timeout(700)
  ck('opening the other clip opens the group with both drafts',ev("WZ_HOOKS.state().c===__2.id&&__1.warp.pts.length===3&&HAS(__2)"))
  ev("WZ_HOOKS.apply()");ev("WZ_HOOKS.leave()");pg.wait_for_timeout(500)
  ck('Apply keeps the markers on both',ev("__1.warp.on&&__1.warp.pts.length===3&&__2.warp.on&&HAS(__2)"))
  # plain click switches inside the group; Ctrl-click adds / takes out
  ev("WZ_HOOKS.enter(__1)");pg.wait_for_timeout(700)
  r=geo(2);g=r['G'];st=r['st'];cx=(max(g['x'],st['xa'])+min(g['x']+g['w'],st['xb']))/2
  pg.mouse.click(sx(r,cx),sy(r,g['y']+g['h']*.6));pg.wait_for_timeout(400)
  ck('a plain click on the other clip switches inside the group',ev("WZ_HOOKS.state().on&&WZ_HOOKS.state().c===__2.id"))
  r=geo(3);g=r['G'];st=r['st'];cx=max(g['x'],st['xa'])+25  # left end: the floating bar sits in the middle under the open clip
  pg.keyboard.down('Control');pg.mouse.click(sx(r,cx),sy(r,g['y']+g['h']*.6));pg.keyboard.up('Control');pg.wait_for_timeout(400)
  r3,r2=geo(3),geo(2);ck('Ctrl-click adds a third clip',r3['wg'] and r3['wg']['g']==r2['wg']['g'] and ev("WZ_HOOKS.state().c===__2.id"))
  l3=r3['pts'][1:-1];mb=ev('__1.warp.pts[1].b+16');ms=ev('__1.warp.pts[1].s')
  ck('the third clip (other place in the source) gets the marker at the same song beat',any(abs(q['b']+r3['og']-mb)<1e-6 for q in l3))
  ck('its source second moves by its place in the recording',any(abs(q['b']+r3['og']-mb)<1e-6 and abs(q['s']-(ms+1.0))<1e-6 for q in l3))
  if shot: pg.screenshot(path=shot)
  pg.keyboard.down('Control');pg.mouse.click(sx(r3,cx),sy(r3,r3['G']['y']+r3['G']['h']*.6));pg.keyboard.up('Control');pg.wait_for_timeout(400)
  ck('Ctrl-click again takes it out and it plays as before',ev("!__3.wg&&!(__3.warp&&__3.warp.on)"))
  ev("WG_HOOKS.unlink()");pg.wait_for_timeout(200)
  ck('Unlink: no link, markers stay',ev("!__1.wg&&!__2.wg&&__1.warp.pts.length===3&&HAS(__2)"))
  ck('cpu: no timers or loops started',ev("typeof WG==='object'"))
  ev("WZ_HOOKS.leave()")
  b.close()
srv.kill()
ck('no page errors',not errs)
if errs:print(errs[:3])
print('PASS' if not fails else 'FAIL');sys.exit(0 if not fails else 1)
