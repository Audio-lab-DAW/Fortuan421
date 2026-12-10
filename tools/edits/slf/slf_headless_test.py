# for: task SLF
"""Headless check of task SLF's page side. Usage: python3 slf_headless_test.py <repo>  (playwright python, /usr/bin/google-chrome)"""
import subprocess,time,json,sys,os,shutil
repo=sys.argv[1] if len(sys.argv)>1 else '.'
site='/tmp/slft/site';os.makedirs(site,exist_ok=True)
for f in os.listdir(repo):
  if f.endswith(('.js','.png','.json','.webmanifest')) and os.path.isfile(os.path.join(repo,f)):shutil.copy(os.path.join(repo,f),site)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read().replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1)
open(os.path.join(site,'index.html'),'w',encoding='utf-8').write(s)
from playwright.sync_api import sync_playwright
srv=subprocess.Popen(['python3','-m','http.server','8797','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[];res=[]
def ev(pg,code):return pg.evaluate("c=>__E(c)",code)
def check(ok,what,x=None):res.append(bool(ok));print(('ok   ' if ok else 'FAIL ')+what+('' if x is None else '  '+str(x)[:300]),flush=True)
try:
 with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required'])
  c0=b.new_context(service_workers='block',viewport={'width':1600,'height':1000});pg=c0.new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]));pg.on('console',lambda m:m.type=='error' and 'Failed to load resource' not in m.text and errs.append(m.text[:300]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  ev(pg,"(()=>{if(!S.tracks.some(t=>t.kind==='inst')){const t=mkTrack('inst','venom','Lead','#7ad');S.tracks.push(t);layoutRows();renderHeaders()}const t=S.tracks.find(x=>x.kind==='inst');window.__t=t;selT&&(UI.sel=t.id);return 1})()")
  pg.wait_for_timeout(800)
  # an LFO on the volume
  r=ev(pg,"""(()=>{const t=window.__t,id='t:'+t.id+':vol';window.__id=id;t.mods=[];const m=modNew('lfo');m.p.sync=2;m.routes.push({pid:id,d:.3});t.mods.push(m);S.pauto={};
     const L=nbAutoList(),o=L.find(x=>x.n===String(t.id)&&x.k==='vol');return JSON.stringify({n:L.length,o:o&&{pts:o.pts,mods:o.mods,map:o.map.length},eng:[...SLF.eng.keys()]})})()""")
  j=json.loads(r);o=j['o']
  check(o and o['mods'] and o['mods'][0]['t']==0 and o['mods'][0]['per']==1 and abs(o['mods'][0]['d']-.3)<1e-9 and len(o['pts'])==3,'an LFO on the volume becomes an engine lane with its modulator',j)
  # with automation: the lane's points are the automation's
  r=ev(pg,"""(()=>{const id=window.__id;S.pauto[id]=[{b:0,v:.2},{b:8,v:.9}];const L=nbAutoList(),o=L.filter(x=>x.k==='vol'&&x.n===String(window.__t.id));delete S.pauto[id];return JSON.stringify({n:o.length,pts:o[0]&&o[0].pts,mods:o[0]&&!!o[0].mods})})()""")
  j=json.loads(r);check(j['n']==1 and j['mods'] and j['pts'][:2]==[0,0.2] and len(j['pts'])>=6,'with automation: one lane, its points, plus the modulator',j)
  # Steps, Random: types and fields
  r=ev(pg,"""(()=>{const t=window.__t,id=window.__id;const s=modNew('steps'),q=modNew('rnd');s.routes.push({pid:id,d:.2});q.routes.push({pid:id,d:-.1});t.mods.push(s,q);const o=nbAutoList().find(x=>x.k==='vol'&&x.n===String(t.id));return JSON.stringify(o.mods.map(m=>[m.t,m.per,m.n,m.st&&m.st.length,m.mode,m.sd]))})()""")
  j=json.loads(r);check(len(j)==3 and j[1][0]==2 and j[1][3]==16 and j[2][0]==1,'Steps and Random go too',j)
  # an Envelope on the same knob: the page keeps the knob (no engine lane)
  r=ev(pg,"""(()=>{const t=window.__t,id=window.__id;const e=modNew('env');e.routes.push({pid:id,d:.2});t.mods.push(e);const o=nbAutoList().find(x=>x.k==='vol'&&x.n===String(t.id));t.mods.pop();return JSON.stringify({lane:!!o,eng:SLF.eng.has(id)})})()""")
  j=json.loads(r);check(not j['lane'] and not j['eng'],'a knob with an Envelope modulator stays on the page',j)
  ev(pg,"(()=>{nbAutoList();return 1})()")
  # playing: the page runs its modulators (the knob moves on screen) but nbVals reports the knob's own value, unchanged
  r=ev(pg,"""(async()=>{const t=window.__t,id=window.__id;const sl=ms=>new Promise(r=>setTimeout(r,ms));nbAutoList();play.on=true;play.b0=0;play.t0=ctx?ctx.currentTime:0;
     const V=[],K=[];for(let i=0;i<12;i++){modTick(performance.now());V.push(t.vol);K.push(nbVals(nbScene(true).scene)[t.id+'|vol']);await sl(40)}play.on=false;modTick(performance.now());
     return JSON.stringify({moved:new Set(V.map(v=>v.toFixed(4))).size,sent:new Set(K).size,k:K[0]})})()""")
  j=json.loads(r);check(j['moved']>3 and j['sent']==1,'playing: the knob moves on screen, the engine is sent one steady value',j)
  r=ev(pg,"""(async()=>{const t=window.__t;const sl=ms=>new Promise(r=>setTimeout(r,ms));const K=[];for(let i=0;i<6;i++){modTick(performance.now());K.push(nbVals(nbScene(true).scene)[t.id+'|vol']);await sl(40)}return new Set(K).size})()""")
  check(r>1,'stopped: the page sends the modulated value as before',r)
  # the signature: steady while the wave runs, changes when the knob is turned
  r=ev(pg,"""(async()=>{const t=window.__t,id=window.__id;const sl=ms=>new Promise(r=>setTimeout(r,ms));play.on=true;const a=[];for(let i=0;i<5;i++){modTick(performance.now());a.push(slfSig(slfLanes()));await sl(30)}
     const r0=t.mods[0].routes[0];r0.b=.3;const b2=slfSig(slfLanes());play.on=false;return JSON.stringify({steady:new Set(a).size,changed:b2!==a[0]})})()""")
  j=json.loads(r);check(j['steady']==1 and j['changed'],'the engine is told again only when a modulator or the knob changes',j)
  # a pid in no-engine area (macro) is ignored safely; old project without mods: nbAutoList identical to before
  r=ev(pg,"""(()=>{const t=window.__t;t.mods=[];S.pauto={['t:'+t.id+':pan']:[{b:0,v:.1},{b:4,v:.9}]};const L=nbAutoList();return JSON.stringify({n:L.length,mods:L.some(x=>x.mods),eng:SLF.eng.size})})()""")
  j=json.loads(r);check(j['n']==1 and not j['mods'] and j['eng']==0,'no modulators: the lanes are exactly the old ones',j)
  b.close()
finally:srv.kill()
check(not errs,'no page errors',errs[:5])
print(json.dumps({'passed':sum(res),'of':len(res)}));sys.exit(0 if all(res) else 1)
