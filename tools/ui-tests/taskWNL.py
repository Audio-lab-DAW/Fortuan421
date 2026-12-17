# for: task WNL
# Warp never applied in Ilja's project (17 Dec 2026, 02:19): python3 tools/ui-tests/taskWNL.py index.html
#  An LFO on an instrument knob calls changed() every frame; each changed() restarted warpSync's 250 ms wait, so no render ever started.
#  Here: 2 linked warped clips (Complex, moved markers) + changed() every 16 ms: the renders must still arrive. No "warping…" text is drawn.
import subprocess,time,sys,os,json,re
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/wnlt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8874'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8874','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
w=open(os.path.join(os.path.dirname(__file__),'taskWGM.py'),encoding='utf-8').read()
SET=re.search(r'SET=r"""(.*?)"""',w,re.S).group(1)
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':1000}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8874/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET+'(2)');ev("S.bpm=100");pg.wait_for_timeout(1500)
  # warp both clips together, Complex, a moved marker (the state in Ilja's Project 3)
  ev("(()=>{const g='gwnl';for(const c of __c){c.wg={g,o:0};c.warp={on:true,mode:'cx',mp:1,pts:[{s:0,b:0},{s:c.dur*.37,b:c.len*.2,hit:1},{s:c.dur*.5,b:c.len*.7},{s:c.dur,b:c.len}]}}})()")
  # an LFO-like source: changed() every frame
  ev("window.__lfo=setInterval(()=>changed(false),16)");ev("changed(false)")
  ok=False
  for i in range(20):
    pg.wait_for_timeout(500)
    if ev("__c.every(c=>WARPBUF.has(warpKey(c)))"): ok=True;break
  ck('renders arrive while changed() runs every frame (%.1f s)'%((i+1)*.5),ok)
  ck('warped view used for drawing',ev("__c.every(c=>srcView(c).buf!==BUFS.get(c.buf).buf)"))
  # a marker edit while the LFO runs renders again
  ev("(()=>{const c=__c[0];c.warp.pts[1].b+=.5;changed(false)})()")
  ok=False
  for i in range(20):
    pg.wait_for_timeout(500)
    if ev("WARPBUF.has(warpKey(__c[0]))"): ok=True;break
  ck('an edit renders while changed() runs every frame',ok)
  ev("clearInterval(window.__lfo)")
  # no "warping…" text, even while a render is pending
  ck('no warping label drawn',ev("(()=>{const c=__c[1],k=warpKey(c),W=WARPBUF.get(k);WARPBUF.delete(k);WARPQ.jobs.set(k,-5);let seen=false;const t=S.tracks.find(t=>t.clips.includes(c)),G=clipGeom(S.tracks.indexOf(t),c),g=arr.getContext('2d'),o=g.fillText;g.fillText=function(x){if(/warping/.test(String(x)))seen=true;return o.apply(this,arguments)};try{g.save();drawClip(g,t,c,G,{});g.restore()}finally{g.fillText=o;WARPQ.jobs.delete(k);WARPBUF.set(k,W)}return !seen})()"))
  ck('no page errors',not errs)
  if errs: print(errs[:3])
  b.close()
srv.kill()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
