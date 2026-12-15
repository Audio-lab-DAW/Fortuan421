# for: task WQ
# Quiet warp view (Ilja, 13 Dec 2026, "Quiet until you reach"): python3 tools/ui-tests/taskWQ.py index.html [shot-prefix]
# 1. at rest: the bar is a small pill (settings row hidden), Apply is not lit, nothing is revealed
# 2. the pointer near a marker lights that marker; on the top edge the grid shows with a ghost on the grid; on the bottom edge the hits show
# 3. after a marker drag Apply lights up; hovering the pill opens the settings row without moving the pill
# 4. UI.wqX=false brings the old bar back; a frame costs no more than with the old look
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/wqt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8806'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8806','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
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
  pg.goto('http://localhost:8806/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET);pg.wait_for_timeout(800)
  ev(SET);pg.wait_for_timeout(800)
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(1500)
  ev("(()=>{const P=__c.warp.pts,e=P[P.length-1];__c.warp.pts=[P[0],{s:2,b:4.3},{s:4,b:8},{s:6,b:11.6},e];changed(false);WZ_HOOKS.apply();dirty=true;return 1})()");pg.wait_for_timeout(700)
  r=json.loads(ev(GEO));G=r['G'];z=r['z'];sx=lambda x:r['rx']+x*z;sy=lambda y:r['ry']+y*z;xb=lambda b:r['X0']+(b-r['vx'])*r['ppb'];mid=sy(G['y']+G['h']*.5)
  pg.mouse.move(sx(xb(r['og']+6)),sy(G['y']-60));pg.wait_for_timeout(500)
  BAR="(()=>{const b=document.getElementById('wzBar'),m=b.querySelector('.wqm'),a=b.querySelector('[data-wz=apply]'),s=b.querySelector('.wqs');return JSON.stringify({wq:b.classList.contains('wq'),sum:s?s.textContent:'',row:m?getComputedStyle(m).display:'none?',lit:a.classList.contains('wqd'),left:b.getBoundingClientRect().left,n:b.querySelectorAll('button').length})})()"
  bs=json.loads(ev(BAR));print(bs);st=ev("WQ_HOOKS.state()")
  ck('at rest: small pill, settings row always shown (15 Dec)',bs['wq'] and bs['row']!='none' and len(bs['sum'])>2)
  ck('at rest: Apply not lit, nothing revealed',not bs['lit'] and st['near']==-1 and st['zone']=='')
  if shot: pg.screenshot(path=shot+'-rest.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  pg.mouse.move(sx(xb(r['og']+8)+3),mid);pg.wait_for_timeout(200);st=ev("WQ_HOOKS.state()");ck('near a marker: that marker lights',st['near']==2)
  if shot: pg.screenshot(path=shot+'-marker.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  pg.mouse.move(sx(xb(r['og']+6.1)),sy(G['by']+8));pg.wait_for_timeout(200);st=ev("WQ_HOOKS.state()");ck('top edge: grid and a ghost on the grid',st['zone']=='top' and st['gb'] is not None and abs(st['gb']*4-round(st['gb']*4))<1e-6)
  if shot: pg.screenshot(path=shot+'-top.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  pg.mouse.move(sx(xb(r['og']+6.1)),sy(G['y']+G['h']-8));pg.wait_for_timeout(300);st=ev("WQ_HOOKS.state()");ck('bottom edge: hits',st['zone']=='bot')
  if shot: pg.screenshot(path=shot+'-bottom.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  pg.mouse.move(sx(xb(r['og']+6)),mid);pg.wait_for_timeout(200);st=ev("WQ_HOOKS.state()");ck('middle of a piece: nothing revealed',st['near']==-1 and st['zone']=='')
  mx=xb(r['og']+8);pg.mouse.move(sx(mx),mid);pg.mouse.down();pg.mouse.move(sx(mx+30),mid,steps=5)
  if shot: pg.screenshot(path=shot+'-drag.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  pg.mouse.up();pg.wait_for_timeout(300);pg.mouse.move(sx(xb(r['og']+6)),mid);pg.wait_for_timeout(400);ev("dirty=true");pg.wait_for_timeout(400)
  bs2=json.loads(ev(BAR));ck('after a drag Apply lights up',bs2['lit'])
  bb=pg.evaluate("()=>{const r=document.querySelector('#wzBar .wqs').getBoundingClientRect();return [r.left+r.width/2,r.top+r.height/2]}")
  pg.mouse.move(bb[0],bb[1]);pg.wait_for_timeout(300);ev("dirty=true");pg.wait_for_timeout(300);bs3=json.loads(ev(BAR))
  ck('hovering the pill opens the settings row',bs3['row']=='block');ck('the pill does not move when it opens',abs(bs3['left']-bs2['left'])<1)
  if shot: pg.screenshot(path=shot+'-bar.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  pg.mouse.move(sx(xb(r['og']+6)),mid);pg.wait_for_timeout(200)
  T="(()=>{for(let i=0;i<5;i++)drawArr(false);const t0=performance.now();for(let i=0;i<30;i++)drawArr(false);return (performance.now()-t0)/30})()"
  qs=[];os_=[]
  for k in range(5):
    ev("UI.wqX=true;dirty=true");pg.wait_for_timeout(150);qs.append(ev(T));ev("UI.wqX=false;dirty=true");pg.wait_for_timeout(150);os_.append(ev(T))
  pg.wait_for_timeout(300);quiet=sorted(qs)[2];old=sorted(os_)[2];print('rounds quiet',[round(x,2) for x in qs],'old',[round(x,2) for x in os_]);bs4=json.loads(ev(BAR))
  print('frame ms quiet',round(quiet,2),'old look',round(old,2));ck('a frame costs no more than the old look (median of 5 alternating rounds)',quiet<=old*1.1+.3)
  ck('UI.wqX=false brings the old bar back',not bs4['wq'] and bs4['sum']=='')
  if shot: pg.screenshot(path=shot+'-old.png',clip={'x':0,'y':max(0,sy(G['y'])-60),'width':1500,'height':(G['h']+150)*z})
  ev("UI.wqX=true;dirty=true");pg.wait_for_timeout(300)
  ck('no page errors',not errs)
  if errs: print(errs)
  b.close()
srv.terminate()
print('FAIL: '+', '.join(fails) if fails else 'PASS');sys.exit(1 if fails else 0)
