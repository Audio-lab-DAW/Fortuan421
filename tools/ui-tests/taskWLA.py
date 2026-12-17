# for: task WLA
# Warp label, lost renders, marker lines (Ilja 16 Dec 2026, 23:54): python3 tools/ui-tests/taskWLA.py index.html [shot-prefix]
#  2 stacked clips warped together in Complex, marker added, Apply, ✕: the warp stays, renders come back, no "warping…" at rest.
#  A worker that never answers: the job is dropped after the limit, the worker restarts, the clip renders. A reply with no audio and a
#  reply that makes warpDone throw are cleaned up (no open job); after two failures the clip renders with the plain renderer under its key.
#  While a render is missing, the clip is drawn from its markers (not the source wave). Warped clips get visible marker hairlines.
import subprocess,time,sys,os,json,re
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/wlat/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8873'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8873','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
w=open(os.path.join(os.path.dirname(__file__),'taskWGM.py'),encoding='utf-8').read()
SET=re.search(r'SET=r"""(.*?)"""',w,re.S).group(1);GEO=re.search(r'GEO=r"""(.*?)"""',w,re.S).group(1)
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':1000}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8873/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ST="JSON.stringify(__c.map(c=>({on:!!(c.warp&&c.warp.on),n:c.warp?c.warp.pts.length:0,m:c.warp&&c.warp.mode,has:!!(c.warp&&WARPBUF.has(warpKey(c))),busy:WLA_HOOKS.busy(c),show:WLA_HOOKS.show(c)})))"
  st=lambda: json.loads(ev(ST))
  ev(SET+'(2)');ev("S.bpm=100");pg.wait_for_timeout(500)
  G=json.loads(ev(GEO));g0,gl=G[0],G[-1];z=g0['z']
  pg.mouse.move(g0['rx']+(g0['x']-30)*z,g0['ry']+(g0['y']+5)*z);pg.mouse.down(button='right');pg.mouse.move(gl['rx']+(gl['x']+60)*z,gl['ry']+(gl['y']+gl['h']-5)*z,steps=8);pg.mouse.up(button='right');pg.wait_for_timeout(300)
  pg.keyboard.press('w');pg.wait_for_timeout(2500);ck('warp view open on 2 linked clips',ev("WZ.on&&__c.every(c=>c.wg&&c.wg.g===__c[0].wg.g)"))
  ev("wseSetMode(WZ.c,'cx','')");pg.wait_for_timeout(1500)
  ev("(()=>{const c=WZ.c,P=c.warp.pts;P.splice(1,0,{s:P[P.length-1].s*.3+.03,b:(P[P.length-1].b)*.3});changed(false)})()")
  a=st();ck('a render on its way shows warping…',any(x['busy'] and x['show'] for x in a))
  pg.wait_for_timeout(3000)
  pg.click('#wzBar [data-wz="apply"]');pg.wait_for_timeout(300);pg.click('#wzBar [data-wz="x"]');pg.wait_for_timeout(2500)
  a=st();ck('Apply + ✕: both clips keep the warp (Complex, marker)',ev("!WZ.on") and all(x['on'] and x['m']=='cx' and x['n']>=3 for x in a))
  ck('renders back, no warping… at rest',all(x['has'] and not x['show'] for x in a))
  ck('a missing render with nothing on its way shows no warping…',ev("(()=>{const c=__c[0],k=warpKey(c),W=WARPBUF.get(k);WARPBUF.delete(k);const r=WLA_HOOKS.show(c);WARPBUF.set(k,W);return r===false})()"))
  # hairlines
  ck('marker lines on warped clips are visible (stronger than .1)',ev("(()=>{let f=[];const g=arr.getContext('2d'),o=g.fillRect;const t=S.tracks.find(t=>t.clips.includes(__c[0])),i=S.tracks.indexOf(t),G=clipGeom(i,__c[0]);g.fillRect=function(){f.push(g.fillStyle);return o.apply(this,arguments)};try{g.save();drawClip(g,t,__c[0],G,{});g.restore()}finally{g.fillRect=o}return f.some(s=>/rgba\\(236, 240, 248, 0\\.3\\)/.test(s))})()"))
  # drawn from markers while a render is missing
  ck('while a render is missing the clip is drawn as before (no stand-in picture by default)',ev("(()=>{const c=__c[0],k=warpKey(c),W=WARPBUF.get(k);WARPBUF.delete(k);let v;WLA.draw++;try{v=srcView(c)}finally{WLA.draw--}WARPBUF.set(k,W);return !(v&&v.wzB!==undefined)})()"))
  # a long render queue (after a reload every warped clip renders): old jobs whose worker still answers are not dropped
  ck('a busy queue that still answers is not dropped',ev("(()=>{UI.wlaMs=1000;const c=__c[0],id=99999,k='qtest';WARPQ.jobs.set(k,id);WLA.t0.set(id,{t:performance.now()-5000,k,cid:c.id});WLA.rep=performance.now();const w=WARPQ.w,l=WLA.lost;WLA_HOOKS.watch();const ok=WARPQ.w===w&&WLA.lost===l&&WARPQ.jobs.has(k);WARPQ.jobs.delete(k);WLA.t0.delete(id);delete UI.wlaMs;return ok})()"))
  # a worker that never answers
  ev("UI.wlaMs=1500;window.__RW=WARPQ.w;WARPQ.w={postMessage(){},terminate(){window.__T=1}}")
  ev("(()=>{const c=__c[0];c.warp.pts[1].b+=.25;changed(false)})()");pg.wait_for_timeout(800)
  ck('job open while the worker is silent',ev("WARPQ.jobs.size>0&&WLA_HOOKS.show(__c[0])"))
  pg.wait_for_timeout(4500)
  ck('silent worker: job dropped, worker restarted, clip rendered',ev("window.__T===1&&WLA.lost>=1")and ev("WARPBUF.has(warpKey(__c[0]))&&!WLA_HOOKS.show(__c[0])"))
  ev("delete UI.wlaMs")
  # replies that fail
  ev("(()=>{const c=__c[0],k=warpKey(c);WARPQ.jobs.set(k,9999);WLA.t0.set(9999,{t:performance.now(),k,cid:c.id});warpDone({data:{id:9999,key:k,cid:c.id,out:[],sr:44100,beats:1}})})()")
  ck('a reply with no audio closes the job',ev("!WARPQ.jobs.has(warpKey(__c[0]))&&WLA.fail.get(warpKey(__c[0]))===1"))
  ev("(()=>{const c=__c[0],k=warpKey(c);WARPQ.jobs.set(k,9998);warpDone({data:{id:9998,key:k,cid:c.id,out:[new Float32Array(10)],sr:0,beats:1}})})()")
  ck('a reply that throws in warpDone closes the job',ev("!WARPQ.jobs.has(warpKey(__c[0]))&&WLA.fail.get(warpKey(__c[0]))===2"))
  ev("(()=>{const c=__c[0],k=warpKey(c);WARPBUF.delete(k)})()");pg.wait_for_timeout(2500)
  ck('after two failures: rendered with the plain renderer under the real key',ev("WARPBUF.has(warpKey(__c[0]))&&!WARPQ.jobs.size"))
  # a worker whose code cannot run (Ilja 17 Dec 01:55: no render ever came back): started again without the Complex core, the clip renders
  ev("(()=>{window.__src=WSE.src;try{WARPQ.w&&WARPQ.w.terminate()}catch(e){}WARPQ.w=null;WARPQ.jobs.clear();WLA.t0.clear();WSE.src='this is ( not javascript';const c=__c[1];c.warp.pts[1].b+=.25;changed(false)})()")
  pg.wait_for_timeout(4000)
  ck('broken worker code: restarted without the Complex core and the clip renders',ev("WLA.noCore===1&&WARPBUF.has(warpKey(__c[1]))&&!WLA_HOOKS.show(__c[1])"))
  errs[:]=[e for e in errs if 'not javascript' not in e and 'Unexpected' not in e]
  ck('no page errors',not errs)
  if errs: print(errs[:3])
  if shot: pg.screenshot(path=shot+'.png')
  b.close()
srv.kill()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
