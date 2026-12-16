# for: task WGM
# Warp 2-5 stacked audio clips together (Ilja 16 Dec 2026, 01:12): python3 tools/ui-tests/taskWGM.py index.html [shot-prefix]
# For 2, 3 and 5 clips on tracks right next to each other (picked with a right-drag box, then W):
#  one linked warp view; the whole stack fits the width; every track of the stack has the same height and the stack + bar fit the height;
#  the stack is scrolled to the top; the bar sits under the last clip; a marker on the open clip lands on all; Mode, A/B, Reset act on all;
#  Scissors does nothing on a linked clip; closing gives back the view and the heights; idle afterwards = no renders, no changed() loop.
# Also: 6 picked = 5 linked; a gap between picked tracks = no group; ⌘/Ctrl-click a 6th clip is refused; tooltips on the Linked controls.
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/wgmt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8851'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8851','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(N=>{ensureCtx();S.bpm=120;const sr=44100,mk=(beats,sd)=>{const n=Math.round(beats*.5*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);let seed=sd;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
  for(let k=0;k<beats*2;k++){const t=k*.25+(k?(k%2?1:-1)*(0.012+0.02*rnd()):0),i0=Math.round(t*sr);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=Math.sin(2*Math.PI*(180+sd*20)*i/sr)*.7*e;L[i0+i]+=v;R[i0+i]+=v}}return ab};
 S.tracks=[];window.__c=[];const t0=mkTrack('audio',null,'Above');S.tracks.push(t0);
 for(let k=0;k<N;k++){const A=mk(16,7+k*3),ia=addBuf(A),t=mkTrack('audio',null,'Vox '+(k+1));const c=mkClip({start:8+(k%2)*.5,len:16-(k%2),off:0,name:'Vox '+(k+1),buf:ia,dur:A.duration});t.clips.push(c);S.tracks.push(t);__c.push(c)}
 const tb=mkTrack('audio',null,'Below');S.tracks.push(tb);SELCS=new Set();selC=null;
 V.x=-2;V.ppb=14;V.th=90;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})"""
GEO=r"""(()=>{const r=arr.getBoundingClientRect();return JSON.stringify(__c.map(c=>{const i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c);return {i,x:G.x,y:G.y,w:G.w,h:G.h,rx:r.left,ry:r.top,z:ZOOM}}))})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':1000}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8851/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{window.__R=0;const w=warpDone;warpDone=function(e){if(e&&e.data&&e.data.t!=='ons')__R++;return w.apply(this,arguments)};window.__CH=0;const ch=changed;changed=function(){__CH++;return ch.apply(this,arguments)}})()")
  for N in (2,3,5):
    print('--- %d clips'%N)
    ev(SET+'(%d)'%N);pg.wait_for_timeout(500)
    v0=ev("JSON.stringify({x:V.x,ppb:V.ppb,y:V.y})");G=json.loads(ev(GEO));g0,gl=G[0],G[-1];z=g0['z']
    pg.mouse.move(g0['rx']+(g0['x']-30)*z,g0['ry']+(g0['y']+5)*z);pg.mouse.down(button='right');pg.mouse.move(gl['rx']+(gl['x']+60)*z,gl['ry']+(gl['y']+gl['h']-5)*z,steps=8);pg.mouse.up(button='right');pg.wait_for_timeout(300)
    ck('box picks the %d clips'%N,ev("__c.every(c=>SELCS.has(c.id)||selC===c.id)"))
    pg.keyboard.press('w');pg.wait_for_timeout(1200)
    st=json.loads(ev("JSON.stringify({on:WZ.on,g:__c.map(c=>c.wg&&c.wg.g),warp:__c.map(c=>!!(c.warp&&c.warp.on)),th:__c.map(c=>lgzTh(S.tracks.findIndex(t=>t.clips.includes(c)))),other:[lgzTh(0),lgzTh(S.tracks.length-1)],laneH,bar:WZBARH,vy:V.y,top:TRY[1],X0,arrW,ppb:V.ppb,vx:V.x,a:Math.min(...__c.map(c=>c.start)),z:Math.max(...__c.map(c=>c.start+c.len)),wgm:WGM_HOOKS.state()})"))
    ck('warp view open',st['on'])
    ck('all %d clips in one linked group'%N,st['g'][0] and all(x==st['g'][0] for x in st['g']))
    ck('all clips warp',all(st['warp']))
    hm,ho=st['th'][0],st['th'][1:];k=2/3 if N==2 else 1/3
    ck('open clip %d px, the others %s px (%s of it)'%(hm,ho[0],'2/3' if N==2 else '1/3'),hm>max(ho) and len(set(ho))==1 and abs(ho[0]-max(40,int(hm*k)))<=1)
    ck('the stack and the bar fit the height',sum(st['th'])+st['bar']<=st['laneH'])
    ck('the stack uses most of the height',sum(st['th'])>=.75*(st['laneH']-st['bar']) or hm>=240)
    ck('tracks outside the stack keep their height',st['other']==[90,90])
    ck('the stack is scrolled to the top',abs(st['vy']-st['top'])<1)
    xa=st['X0']+(st['a']-st['vx'])*st['ppb'];xb=st['X0']+(st['z']-st['vx'])*st['ppb']
    ck('the whole stack fits the width and fills it',xa>=st['X0']-1 and xb<=st['X0']+st['arrW']+1 and (xb-xa)>.85*st['arrW'])
    G=json.loads(ev(GEO));bt=ev("(()=>{const r=WZ.bar.getBoundingClientRect(),a=arr.getBoundingClientRect();return (r.top-a.top)/ZOOM})()")
    ck('the bar sits under the last clip',bt>=G[-1]['y']+G[-1]['h']-1)
    hd=ev("JSON.stringify(__c.map(c=>{const t=S.tracks.find(t=>t.clips.includes(c)),el=[...hdrin.children].find(e=>e.dataset&&e.dataset.id===String(t.id));return el?Math.round(el.getBoundingClientRect().height/ZOOM):0}))")
    ck('track headers follow their lanes',all(abs(h-t)<=2 for h,t in zip(json.loads(hd),st['th'])))
    if shot: pg.screenshot(path='%s-%d.png'%(shot,N))
    # a marker on the open clip lands on every clip
    ev("(()=>{const c=WZ.c,P=c.warp.pts;P.splice(1,0,{s:P[P.length-1].s*.5+.03,b:(P[P.length-1].b)*.5});changed(false)})()");pg.wait_for_timeout(300)
    # drag that marker with the mouse: the fast redraw covers the whole stack (no piled lines) and every clip shows the live drag look
    sv=json.loads(ev("JSON.stringify({X0,vx:V.x,ppb:V.ppb})"));G=json.loads(ev(GEO));g=G[0];B=ev("WZ.c.warp.pts[1].b+WZ.c.start-WZ.c.off");bx=sv['X0']+(B-sv['vx'])*sv['ppb'];yy=g['y']+g['h']*.55
    ev("window.__FB=null;(()=>{const f=wraFastG;wraFastG=function(){const r=f.apply(this,arguments);window.__FB=r;return r};window.__SV=[];const s=srcView;srcView=function(c){const r=s.apply(this,arguments);if(WZ.dr&&WZ.pvOn&&c!==WZ.c&&__c.includes(c))__SV.push(!!(r&&r.wzB!==undefined));return r}})()")
    pg.mouse.move(g['rx']+bx*z,g['ry']+yy*z);pg.mouse.down();pg.mouse.move(g['rx']+(bx+50)*z,g['ry']+yy*z,steps=8);pg.wait_for_timeout(250)
    fb=json.loads(ev("JSON.stringify(__FB)"));Gl=json.loads(ev(GEO))
    ck('drag: the fast redraw covers every clip of the stack',fb is not None and all(fb['y']<=q['y']+1 and fb['y']+fb['h']>=q['y']+q['h']-1 for q in Gl))
    ck('drag: every other clip shows the live drag look',ev("__SV.length>0&&__SV.every(x=>x)"))
    if shot: pg.screenshot(path='%s-drag-%d.png'%(shot,N))
    pg.mouse.up();pg.wait_for_timeout(400)
    ck('drag: the other clips follow the dragged marker on release',ev("(()=>{const c=WZ.c,B=c.warp.pts[1].b+c.start-c.off;return __c.every(m=>m.warp.pts.some(q=>Math.abs(q.b+m.start-m.off-B)<1e-6))})()"))
    ck('a marker on the open clip lands on all clips at the same song beat',ev("(()=>{const c=WZ.c,B=c.warp.pts[1].b+c.start-c.off;return __c.every(m=>m.warp.pts.some(q=>Math.abs(q.b+m.start-m.off-B)<1e-6))})()"))
    ev("wseSetMode(WZ.c,'cx','h')");pg.wait_for_timeout(200)
    ck('Mode set on the open clip is used by all',ev("__c.every(m=>m.warp.mode==='cx'&&m.warp.q==='h')"))
    ev("wzBarAct('ab:a')");ck('A: all clips as recorded',ev("__c.every(m=>!m.warp.on)"))
    ev("wzBarAct('ab:b')");ck('B: all clips warped',ev("__c.every(m=>m.warp.on)"))
    n0=ev("S.tracks.reduce((a,t)=>a+t.clips.length,0)")
    gm=json.loads(ev(GEO))[-1];ck('Scissors does nothing on a linked clip',ev("lgtAct('cut',null,%f,%f)===false"%(gm['x']+gm['w']*.5,gm['y']+gm['h']*.5)) and ev("S.tracks.reduce((a,t)=>a+t.clips.length,0)")==n0)
    ev("wzBarAct('rst')");pg.wait_for_timeout(200)
    ck('Reset puts every clip back',ev("__c.every(m=>m.warp.pts.length===2&&!m.warp.mode)"))
    ck('tooltips on the Linked controls',ev("(()=>{const b=WZ.bar,q=s=>(b.querySelector('[data-wz=\"'+s+'\"]')||{}).title||'';return q('wg').startsWith('Linked: these clips are warped together')&&/all \\d linked clips/.test(q('clr'))&&/reference/.test(q('hits'))})()"))
    ev("wzBarAct('wg')");pg.wait_for_timeout(200)
    ck('Linked menu explains reference and Unlink',ev("(()=>{const t=ctxm.innerHTML;return /Make this the reference/.test(t)&&/keeps the warp it has now/.test(t)&&/up to 5/.test(t)})()"));ev("closeMenu()")
    # idle: no renders, no changed() loop
    pg.wait_for_timeout(2500);r0,c0=ev("__R"),ev("__CH");pg.wait_for_timeout(3000);r1,c1=ev("__R"),ev("__CH")
    ck('idle: no renders and no changed() loop (no freeze)',r1==r0 and c1==c0)
    ft=ev("new Promise(res=>{let n=0,t0=performance.now(),mx=0,l=t0;const f=t=>{mx=Math.max(mx,t-l);l=t;if(++n<60)requestAnimationFrame(f);else res(mx)};requestAnimationFrame(f)})")
    print('   longest idle frame gap %.1f ms'%ft);ck('idle frames stay smooth',ft<120)
    print('   tips',ev("[...WZ.bar.querySelectorAll('[data-wz]')].map(e=>e.dataset.wz+'='+(e.title||'').slice(0,40)).join(' | ')"))
    ev("WZ_HOOKS.leave();lgtSet('l','pointer')");pg.wait_for_timeout(400)
    print('   after close',ev("JSON.stringify({on:WZ.on,x:V.x,ppb:V.ppb,y:V.y,th:__c.map(c=>lgzTh(S.tracks.findIndex(t=>t.clips.includes(c)))),st:WGM_HOOKS.state()})"),v0)
    ck('closing gives the view and the heights back',ev("JSON.stringify({x:V.x,ppb:V.ppb,y:V.y})")==v0 and ev("__c.every(c=>lgzTh(S.tracks.findIndex(t=>t.clips.includes(c)))===90)") and ev("WGM_HOOKS.state().tr===null"))
  # the clip menu's Warp row says how many clips it warps
  ev(SET+'(3)');pg.wait_for_timeout(300)
  ck('menu: one clip on its own says Warp',ev("smhWarpItem(__c[0]).label")=='Warp')
  ev("SELCS=new Set(__c.map(c=>c.id));selC=__c[1].id")
  ck('menu: 3 picked stacked clips say Warp 3 clips',ev("smhWarpItem(__c[1]).label")=='Warp 3 clips')
  ev("WZ_HOOKS.enter(__c[1])");pg.wait_for_timeout(700);ev("WZ_HOOKS.leave();lgtSet('l','pointer');SELCS=new Set();selC=null");pg.wait_for_timeout(300)
  ck('menu: a linked clip says Warp 3 linked clips',ev("smhWarpItem(__c[2]).label")=='Warp 3 linked clips' and 'share one set of warp markers' in ev("smhWarpItem(__c[2]).sub"))
  ck('menu: no pick note while the menu is built',ev("(()=>{const t=WGM.tt;smhWarpItem(__c[2]);return WGM.tt===t})()"))
  ev("WG_HOOKS.unlink&&(__c.forEach(c=>delete c.wg))")
  # 6 picked: 5 linked, around the clicked clip
  print('--- limits')
  ev(SET+'(6)');pg.wait_for_timeout(300)
  ev("SELCS=new Set(__c.map(c=>c.id));selC=__c[0].id;WZ_HOOKS.enter(__c[0])");pg.wait_for_timeout(900)
  ck('6 picked: 5 linked',ev("__c.filter(c=>c.wg).length===5&&!__c[5].wg"))
  ck('a 6th clip cannot join by Ctrl-click',ev("(wgToggle(__c[5]),!__c[5].wg)"))
  ev("WZ_HOOKS.leave()");ev(SET+'(3)');pg.wait_for_timeout(300)
  ev("SELCS=new Set([__c[0].id,__c[2].id]);selC=__c[0].id;WZ_HOOKS.enter(__c[0])");pg.wait_for_timeout(700)
  ck('clips with a track between them are not linked (single warp)',ev("WZ.on&&!__c[0].wg&&!__c[2].wg"))
  ev("WZ_HOOKS.leave()")
  b.close()
srv.kill()
ck('no page errors',not errs)
if errs:print(errs[:3])
print('PASS' if not fails else 'FAIL');sys.exit(0 if not fails else 1)
