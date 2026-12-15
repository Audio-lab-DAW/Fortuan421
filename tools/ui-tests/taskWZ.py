# for: task WZ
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
subprocess.run(['pkill','-f','http.server 8796'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8796','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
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
  pg.goto('http://localhost:8796/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET);ev('UI.wzZoom=true');pg.wait_for_timeout(800)
  r0=json.loads(ev(GEO))
  ev("WZ_HOOKS.enter(__c)");g0=ev("WZ_HOOKS.state().a");pg.wait_for_timeout(1500)
  ck('glides in, then stops',g0 and not json.loads(ev(GEO))['st']['a'])
  r=json.loads(ev(GEO));st=r['st']
  ck('opens',st['on'])
  ck('playhead jumps to the clip start',abs(ev('pos')-16)<1e-6)
  ck('middle is about 60 % of the grid',abs((st['xb']-st['xa'])-r['arrW']*.6)<3)
  ck('the clip span sits in the middle region',st['xa']>r['X0']+5 and r['G']['x']>=st['xa']-1 and r['G']['x']+r['G']['w']<=st['xb']+1)
  print('ppb',r0['ppb'],r['ppb']);ck('middle zoom wider than before',r['ppb']>r0['ppb']*2)
  for _ in range(20):
    if r['ons']:break
    pg.wait_for_timeout(500);r=json.loads(ev(GEO))
  ck('hits found',bool(r['ons']) and len(r['ons'])>10)
  G=r['G'];z=r['z'];sx=lambda x:r['rx']+x*z;sy=lambda y:r['ry']+y*z;xb=lambda b:r['X0']+(b-r['vx'])*r['ppb']
  ons=r['ons'];h3=ons[5];bx=xb(r['og']+h3*2)  # unwarped: 2 beats a second at 120 BPM
  pg.mouse.dblclick(sx(bx+5),sy(G['y']+G['h']-20));pg.wait_for_timeout(300)
  r=json.loads(ev(GEO));hp=[q for q in r['pts'] if q['hit']]
  ck('double-click bottom = marker on a hit',len(hp)==1 and min(abs(hp[0]['s']-o) for o in ons)<1e-6)
  n0=len(r['pts']);gx=xb(r['og']+9.27)
  pg.mouse.dblclick(sx(gx),sy(G['by']+14));pg.wait_for_timeout(300)
  r=json.loads(ev(GEO));new=[q for q in r['pts'] if not q['hit']][1:-1]
  ck('double-click top = marker on the grid',len(r['pts'])==n0+1 and len(new)==1 and abs(new[0]['b']*4-round(new[0]['b']*4))<1e-6)
  # drag the hit marker with snap 1/16
  ev("UI.wzSnap='0.25';UI.wzHits=false")
  q=[x for x in r['pts'] if x['hit']][0];mx=xb(r['og']+q['b'])
  pg.mouse.move(sx(mx),sy(G['y']+G['h']*.5));pg.mouse.down();pg.mouse.move(sx(mx+37),sy(G['y']+G['h']*.5),steps=6);pg.mouse.up();pg.wait_for_timeout(300)
  r=json.loads(ev(GEO));q2=[x for x in r['pts'] if x['hit']][0]
  ck('drag snaps to 1/16',abs(q2['b']*4-round(q2['b']*4))<1e-6 and abs(q2['b']-q['b'])>.1)
  M="(()=>{for(let i=0;i<5;i++)drawArr(false);const t0=performance.now();for(let i=0;i<30;i++)drawArr(false);return (performance.now()-t0)/30})()"
  full=ev(M);ev("ad={k:'wm',c:__c,pt:1,G:null,t:S.tracks[1],x0:0,y0:0,pushed:true}");fast=ev(M);ev("ad=null;dirty=true")
  print('full frame ms',round(full,2),'drag frame ms',round(fast,2));ck('drag frame cheaper than a full frame',fast<full*.85)
  if shot:
    pg.screenshot(path=shot)
  # right-click removes
  n1=len(r['pts']);mx=xb(r['og']+q2['b'])
  pg.mouse.click(sx(mx),sy(G['y']+G['h']*.5),button='right');pg.wait_for_timeout(400)
  r=json.loads(ev(GEO));ck('right-click removes a marker',len(r['pts'])==n1-1)
  ev("document.querySelectorAll('.ctxm').forEach(m=>m.remove())")
  # round 3: several markers, Shift slide, hit suggestions
  PT="(()=>{const P=__c.warp.pts,e=P[P.length-1];__c.warp.pts=[P[0],{s:2,b:4},{s:4,b:8},{s:6,b:12},e];changed(false);dirty=true;return 1})()"
  ev(PT);pg.wait_for_timeout(300);r=json.loads(ev(GEO));my=sy(G['y']+G['h']*.5)
  pg.keyboard.down('Control');pg.mouse.click(sx(xb(r['og']+4)),my);pg.mouse.click(sx(xb(r['og']+8)),my);pg.keyboard.up('Control')
  ck('Ctrl-click picks two markers',ev("WZ_HOOKS.sel().size")==2)
  pg.keyboard.press('Delete');pg.wait_for_timeout(200);r=json.loads(ev(GEO));ck('Delete removes the picked markers',len(r['pts'])==3)
  ev(PT);pg.wait_for_timeout(300);r=json.loads(ev(GEO))
  pg.keyboard.down('Shift');pg.mouse.move(sx(xb(r['og']+6)),my);pg.wait_for_timeout(100);ck('Shift hover lights the piece',ev("WZ_HOOKS.hv()")==1)
  pg.mouse.down();pg.mouse.move(sx(xb(r['og']+6.5)),my,steps=5);pg.mouse.up();pg.keyboard.up('Shift');pg.wait_for_timeout(200)
  r=json.loads(ev(GEO));bs=[round(q['b'],3) for q in r['pts']][1:-1];print('after slide',bs)
  ck('Shift-drag slides the piece (both markers)',bs==[4.5,8.5,12])
  lo=ev("(__c.warp.hs=.2,WZ_HOOKS.sug(__c).length)");hi=ev("(__c.warp.hs=.9,WZ_HOOKS.sug(__c).length)");print('suggestions',lo,hi)
  ck('sensitivity slider changes the suggestions',hi>lo>0)
  ev("__c.warp.hs=.5;dirty=true");ev(PT);pg.wait_for_timeout(300);r=json.loads(ev(GEO));n2=len(r['pts']);ry=sy(G['y']+G['h']-8)
  pg.mouse.move(sx(xb(r['og']+.3)),ry);pg.mouse.down();pg.mouse.move(sx(xb(r['og']+3.7)),ry,steps=5);pg.mouse.up();pg.wait_for_timeout(100)
  k=ev("WZ_HOOKS.hsel().size");ck('bottom-rail drag picks suggestions',k>1)
  s0=ev("[...WZ_HOOKS.hsel()][0]");pg.mouse.dblclick(sx(xb(r['og']+s0*2)),sy(G['y']+G['h']-20));pg.wait_for_timeout(300)
  r=json.loads(ev(GEO));ck('double-click adds all picked suggestions',len(r['pts'])==n2+k)
  # round 4: loop, taller track, Cmd-Z, draft per clip + Apply, menu switch
  ck('loop follows the clip',ev("S.loop&&S.loopRange&&S.loopRange.a===__c.start&&S.loopRange.b===__c.start+__c.len")==True)
  ck('the warped track keeps its height (task WFX 6, Ilja 15 Dec 20:53)',ev("lgzTh(1)<=Math.max(V.th,72)"))
  n3=len(json.loads(ev(GEO))['pts']);ev("undo()");pg.wait_for_timeout(200)
  ck('Cmd-Z keeps the warp view open on the clip',ev("WZ_HOOKS.state().on&&WZ_HOOKS.state().c")==ev("__c.id"))
  ev("__c=S.tracks[1].clips[0];window.__b=S.tracks[0].clips[0]");np=ev("__c.warp.pts.length")
  bg=json.loads(ev("(()=>{const G=clipGeom(0,__b),r=arr.getBoundingClientRect();return JSON.stringify({x:G.x,y:G.y,h:G.h,rx:r.left,ry:r.top})})()"))
  st=json.loads(ev(GEO))['st'];cx=(st['xa']+st['xb'])/2
  pg.mouse.click(bg['rx']+cx*z,bg['ry']+(bg['y']+bg['h']*.6)*z);pg.wait_for_timeout(500)
  ck('a click on another audio clip moves the warp there',ev("WZ_HOOKS.state().c")==ev("__b.id"))
  ck('the first clip is back as it was (draft kept aside)',ev("!(__c.warp&&__c.warp.on)"))
  ck('the loop moved to the new clip',ev("S.loopRange.a===__b.start"))
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(500)
  ck('going back brings the draft back',ev("__c.warp&&__c.warp.on&&__c.warp.pts.length")==np)
  ev("WZ_HOOKS.apply()");ev("WZ_HOOKS.leave()");pg.wait_for_timeout(600)
  ck('Apply keeps the warp after closing',ev("__c.warp&&__c.warp.on&&__c.warp.pts.length")==np)
  ck('the loop is back as before',ev("!S.loop"))
  it=ev("(()=>{const r=smhWarpItem(__c);return r.sw&&r.label==='Warp'&&r.check===true})()");ck('clip menu Warp row has an on/off switch',it)
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(600);r=json.loads(ev(GEO));G=r['G']
  # press in the left side closes
  pg.mouse.click(sx(r['X0']+20),sy(G['y']+G['h']*.5));pg.wait_for_timeout(500)
  r=json.loads(ev(GEO));ck('side press closes and the view comes back',not r['st']['on'] and abs(r['ppb']-r0['ppb'])<1e-6)
  # menu closes when the Warp label opens the warp view; the switch keeps it open
  ev("WZ_HOOKS.leave&&WZ_HOOKS.leave()");pg.wait_for_timeout(400)
  ev("openMenu(300,300,[smhWarpItem(__c)])");pg.wait_for_timeout(200)
  ck('menu open for Warp row',ev("!ctxm.hidden"))
  bb=json.loads(ev("(()=>{const b=ctxm.querySelector('button[data-i]'),s=b.querySelector('.swt'),r=b.getBoundingClientRect(),q=s.getBoundingClientRect();return JSON.stringify({lx:r.left+14,ly:r.top+r.height/2,sx:q.left+q.width/2,sy:q.top+q.height/2})})()"))
  w0=ev("!!(__c.warp&&__c.warp.on)")
  pg.mouse.click(bb['sx'],bb['sy']);pg.wait_for_timeout(300)
  ck('switch click keeps menu open and does not open the view',ev("!ctxm.hidden")and not ev("WZ.on")and ev("!!(__c.warp&&__c.warp.on)")!=w0)
  ev("closeMenu()");ev("openMenu(300,300,[smhWarpItem(__c)])");pg.wait_for_timeout(200)
  bb=json.loads(ev("(()=>{const b=ctxm.querySelector('button[data-i]'),r=b.getBoundingClientRect();return JSON.stringify({lx:r.left+14,ly:r.top+r.height/2})})()"))
  pg.mouse.click(bb['lx'],bb['ly']);pg.wait_for_timeout(500)
  ck('Warp label closes the menu and opens the warp view',ev("ctxm.hidden")and ev("WZ.on"))
  b.close()
srv.kill()
ck('no page errors',not errs)
if errs:print(errs[:3])
print('PASS' if not fails else 'FAIL');sys.exit(0 if not fails else 1)
