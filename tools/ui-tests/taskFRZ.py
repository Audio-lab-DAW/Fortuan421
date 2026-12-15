# for: task FRZ
# Stall recorder (Ilja 15 Dec 2026: "the app shouldn't be freezing"): python3 tools/ui-tests/taskFRZ.py index.html
# 1 a 2.5 s stall inside a frame request is recorded with the function that ran it, and kept in localStorage
# 2 the record survives a reload; the performance report text carries a "Stalls" block naming it
# 4 (always on in performance runs) hitches of 250 ms+, uncaught errors, rejected promises and console.error land in the recording's
#   STALLS, HITCHES AND ERRORS section with a '!!!' line
# 3 a 5 s stall shows one note; short frames record nothing; UI.frzX=false records nothing
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/frzt_site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read()
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8834'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8834','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
STALL=r"""(ms=>{window.frzTestStall=function frzTestStall(){const t=performance.now();while(performance.now()-t<ms);};requestAnimationFrame(frzTestStall);return 1})(MS)"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n,flush=True)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  ctx=b.new_context(service_workers='block',viewport={'width':1500,'height':900});pg=ctx.new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8834/index.html');pg.wait_for_timeout(6000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("FRZ_HOOKS.clear()");pg.wait_for_timeout(300)
  ev(STALL.replace('MS','300'));pg.wait_for_timeout(1500)
  ck('short frames record nothing',ev("FRZ_HOOKS.list().length")==0)
  ev(STALL.replace('MS','2500'));pg.wait_for_timeout(4000)
  L=ev("FRZ_HOOKS.list()");print(json.dumps(L)[:400])
  ck('a 2.5 s stall is recorded',len(L)==1 and L[0]['ms']>=2400)
  ck('the record names the function that ran it',len(L)==1 and any('frzTestStall' in x['f'] for x in L[0]['sc']))
  pg.reload();pg.wait_for_timeout(6000)
  ck('the record survives a reload',ev("FRZ_HOOKS.list().length")==1)
  t=ev("ufpReportText()");ck('the performance report has a Stalls block naming it','Stalls (' in t and 'frzTestStall' in t)
  ev("document.querySelectorAll('.ntf,.toast').forEach(n=>n.remove())")
  ev(STALL.replace('MS','5000'));pg.wait_for_timeout(7000)
  ck('a 5 s stall shows a note',ev("[...document.querySelectorAll('body *')].some(n=>n.children.length===0&&/was stuck for/.test(n.textContent||''))"))
  ev("window.__t0=performance.now()");ev(STALL.replace('MS','400'));pg.wait_for_timeout(800)
  ev("setTimeout(()=>{throw new Error('frz test boom')},0);Promise.reject(new Error('frz test reject'));console.error('frz test console',new Error('x'))");pg.wait_for_timeout(500)
  ev(STALL.replace('MS','1800'));pg.wait_for_timeout(3000)
  R=ev("FRZ_HOOKS.rep({t0:__t0,t1:performance.now()}).join('\\n')");print(R[:1500])
  ck('the run section counts the hitch, the stall and names them','Hitches: ' in R and 'STALL at' in R and 'frzTestStall' in R)
  ck('the run section lists the three errors','frz test boom' in R and 'frz test reject' in R and 'frz test console' in R and '!!!' in R)
  P=ev("(()=>{try{return pr2Sections({t0:__t0,t1:performance.now()}).join('\\n')}catch(e){return 'ERR '+e}})()")
  ck('the section is part of every recording report (%s)'%P[:80],'STALLS, HITCHES AND ERRORS' in P)
  ev("FRZ_HOOKS.clear();UI.frzX=false");ev(STALL.replace('MS','2000'));pg.wait_for_timeout(3500)
  ck('UI.frzX=false records nothing',ev("FRZ_HOOKS.list().length")==0)
  t0=time.time();ev("1");ck('the page answers',time.time()-t0<1)
  errs=[e for e in errs if 'frz test' not in e];ck('no page errors',not errs)
  if errs:print(errs[:3])
  b.close()
srv.kill()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
