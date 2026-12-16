# for: task TFB
# Tall track = full-size header controls (Ilja 16 Dec 2026): python3 tools/ui-tests/taskTFB.py index.html [shot.png]
# tracks zoomed down small show the compact set; a track made tall (audio clip edit view, auto track zoom) shows the full-size set and
# a level meter as tall as its row; with a separate Compact layout the tall track uses the Normal layout; UI.tfb=false = as before
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/tfbt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8894'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8894','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let k=0;k<16;k++){const L=ab.getChannelData(0),R=ab.getChannelData(1);for(let i=0;i<2000;i++){L[k*sr/2+i]=.5*Math.sin(i*.1)*Math.exp(-i/400);R[k*sr/2+i]=L[k*sr/2+i]}}
 const K=mkTrack('inst','keys','Keys'),A=mkTrack('audio',null,'Drums'),B=mkTrack('audio',null,'Perc'),C=mkTrack('audio',null,'Bass');S.tracks=[K,A,B,C];
 const ca=mkClip({start:8,len:16,off:0,name:'Drums',buf:addBuf(ab),dur:8});A.clips.push(ca);window.__a=ca;S.loop=false;S.loopRange=null;
 V.x=0;V.ppb=20;V.th=50;V.y=0;UI.lgz=false;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
HD="""(()=>{const o={};for(const h of hdrin.querySelectorAll('.hdr')){const t=trkById(h.dataset.id),vm=h.querySelector('.vm'),vol=h.querySelector('[data-c^="hd:"]'),out=vol&&vol.querySelector('output'),
 r=h.getBoundingClientRect(),m=vm&&vm.getBoundingClientRect(),cs=vol&&getComputedStyle(vol);o[t.name]={h:r.height/ZOOM,vm:m?m.height/ZOOM:0,tfbo:h.classList.contains('tfbo'),
 volH:vol?vol.getBoundingClientRect().height/ZOOM:0,num:!!(out&&out.offsetWidth&&getComputedStyle(out).display!=='none'&&getComputedStyle(out).visibility!=='hidden'&&parseFloat(getComputedStyle(out).fontSize)>8),
 edit:!!h.querySelector('button[data-a="edit"]')}}return JSON.stringify({o,ufsm:hdrin.classList.contains('ufsm'),st:TFB_HOOKS.state()})})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8894/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(700)
  r=json.loads(ev(HD));o=r['o'];print(r)
  ck('small tracks: compact set (ufsm) and no tall header',r['ufsm'] and not any(x['tfbo'] for x in o.values()))
  sm=o['Drums']
  # 1 audio clip edit view: the Drums track grows, its header gets the full set
  ev("AED_HOOKS.enter(S.tracks[1],__a)");pg.wait_for_timeout(900)
  r=json.loads(ev(HD));o=r['o'];print(r)
  d=o['Drums'];ck('edit view: Drums row is tall (%d px)'%d['h'],d['h']>140)
  ck('edit view: Drums header has its own full size',d['tfbo'])
  ck('edit view: Drums volume shows its number (full set), small tracks do not',d['num'] and not o['Perc']['num'])
  ck('edit view: Drums volume taller than the compact one (%s vs %s)'%(d['volH'],o['Perc']['volH']),d['volH']>o['Perc']['volH']+2)
  ck('edit view: level meter grows with the row (%d of %d px, compact %d)'%(d['vm'],d['h'],o['Perc']['vm']),d['vm']>d['h']*.8 and d['vm']>o['Perc']['vm']*2)
  ck('edit view: other tracks keep the compact set',r['ufsm'] and not o['Perc']['tfbo'] and not o['Bass']['tfbo'])
  if shot: pg.screenshot(path=shot,clip={'x':0,'y':0,'width':420,'height':900})
  ev("AED_HOOKS.leave()");pg.wait_for_timeout(700)
  r=json.loads(ev(HD));o=r['o']
  ck('leave: Drums back to the compact set and short meter',not o['Drums']['tfbo'] and abs(o['Drums']['vm']-sm['vm'])<2 and not o['Drums']['num'])
  # 2 auto track zoom (selected track opens tall), the same rule
  ev("(()=>{UI.lgz=true;selectTrack(S.tracks[2].id);layoutRows();dirty=true})()");pg.wait_for_timeout(800)
  r=json.loads(ev(HD));o=r['o'];print(o['Perc'])
  ck('auto track zoom: the tall selected track gets the full set',o['Perc']['tfbo'] and o['Perc']['num'] and not o['Drums']['tfbo'])
  # 3 a separate Compact layout (no edit button): the tall track is built with the Normal layout
  ev("(()=>{UI.hczCmp={hcz:{order:['mute','solo','vol'],icon:'hidden',pan:'slider',ms:'normal',meter:1},hcz2:{gv:2}};renderHeaders();dirty=true})()");pg.wait_for_timeout(900)
  r=json.loads(ev(HD));o=r['o'];print({k:v['edit'] for k,v in o.items()},r['st'])
  ck('Compact layout: small tracks use it (no e button), the tall one the Normal layout (e button)',o['Perc']['edit'] and not o['Drums']['edit'] and not o['Bass']['edit'])
  ev("(()=>{UI.lgz=false;layoutRows();dirty=true})()");pg.wait_for_timeout(900)
  r=json.loads(ev(HD));o=r['o']
  ck('auto zoom off: back to the Compact layout everywhere',not o['Perc']['edit'] and not o['Perc']['tfbo'])
  ev("(()=>{delete UI.hczCmp;renderHeaders();dirty=true})()");pg.wait_for_timeout(500)
  # 4 off switch
  ev("(()=>{UI.tfb=false;AED_HOOKS.enter(S.tracks[1],__a)})()");pg.wait_for_timeout(900)
  r=json.loads(ev(HD));o=r['o']
  ck('UI.tfb=false: tall track keeps the compact set as before',not o['Drums']['tfbo'] and not o['Drums']['num'])
  ev("(()=>{AED_HOOKS.leave();delete UI.tfb})()");pg.wait_for_timeout(500)
  # 5 normal sized tracks are untouched
  ev("(()=>{V.th=97;layoutRows();renderHeaders();dirty=true})()");pg.wait_for_timeout(600)
  r=json.loads(ev(HD));o=r['o']
  ck('normal height: full set on every track, nothing marked',not r['ufsm'] and all(x['num'] and not x['tfbo'] for x in o.values()))
  ck('no page errors %s'%errs,not errs)
  b.close()
srv.terminate()
print('FAILS:',fails) if fails else print('all ok')
sys.exit(1 if fails else 0)
