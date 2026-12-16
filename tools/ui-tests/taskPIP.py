# for: task PIP
# In-clip piano roll: playhead in front, one outline round the whole clip: python3 tools/ui-tests/taskPIP.py index.html [shot-prefix]
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/pipt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8879'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8879','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const A=mkTrack('inst','keys','Keys');S.tracks=[A];
 const ns=[];for(let s=0;s<16;s+=.5)ns.push({p:60+((s*7)|0)%12,s,l:.4,v:.8});
 const ca=mkClip({start:4,len:16,name:'Saw lead',notes:ns});A.clips.push(ca);window.__a=ca;UI.prHost='clip';UI.prmTold=1;V.x=0;V.ppb=20;V.th=120;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8879/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(500)
  q=json.loads(ev("(()=>{const c=__a,G=clipGeom(0,c),r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+(G.x+G.w/2)*z,y:r.top+(G.by+4)*z})})()"))
  pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(900)
  ck('clip piano roll open',ev("PIC.on&&PR.open"))
  ev("(()=>{pos=9;dirty=true;return 1})()");pg.wait_for_timeout(500)
  print(ev("(()=>{const s=getComputedStyle($('#pr'),'::before');return [s.borderTopWidth,s.borderLeftWidth,s.borderRightWidth,s.borderBottomWidth,s.borderTopLeftRadius,$('#pr').className].join(' ')})()"))
  ck('outline is a ::before of #pr with a border on all four sides and round corners',ev("(()=>{const s=getComputedStyle($('#pr'),'::before');return [s.borderTopWidth,s.borderLeftWidth,s.borderRightWidth,s.borderBottomWidth].every(w=>parseFloat(w)>=1)&&parseFloat(s.borderTopLeftRadius)>3})()"))
  ck('outline top reaches up over the clip header',ev("(()=>{const s=getComputedStyle($('#pr'),'::before');return parseFloat(s.top)<-5})()"))
  ck('outline left starts at the clip start (keys outside)',ev("(()=>{const s=getComputedStyle($('#pr'),'::before');return Math.abs(parseFloat(s.left)-KEYW)<2})()"))
  ck('playhead line inside #pr, in front (own element, above the canvas)',ev("(()=>{const e=document.getElementById('picPh');return !!e&&e.parentElement.id==='pr'&&e.style.display==='block'&&getComputedStyle(e).zIndex==='2'})()"))
  ck('its place equals the arrangement playhead',ev("(()=>{const e=document.getElementById('picPh'),px=X0+(curDisp()-V.x)*V.ppb-PIC.xa,m=/translate3d\\(([-\\d.]+)px/.exec(e.style.transform);return !!m&&Math.abs(+m[1]-px)<.5})()"))
  r=json.loads(ev("(()=>{const e=document.getElementById('picPh').getBoundingClientRect(),el=document.elementFromPoint(e.left+1,e.top+e.height/2);return JSON.stringify({id:el&&el.id,top:e.top})})()"))
  print(r)
  if shot: pg.screenshot(path=shot+'-open.png')
  # clip start scrolled off to the left: no left edge
  ev("V.x=8;dirty=true");pg.wait_for_timeout(500)
  ck('clip start off screen: left edge dropped',ev("$('#pr').classList.contains('picNL')"))
  if shot: pg.screenshot(path=shot+'-scrolled.png')
  ev("V.x=0;dirty=true");pg.wait_for_timeout(300)
  ck('back: left edge shown',ev("!$('#pr').classList.contains('picNL')"))
  ev("closePR()");pg.wait_for_timeout(300)
  ck('closed: line hidden',ev("(()=>{const e=document.getElementById('picPh');return !e||e.style.display==='none'})()"))
  ck('no page errors %s'%errs[:2],not errs)
  b.close()
srv.terminate()
print('FAILS',fails);sys.exit(1 if fails else 0)
