# for: task WFX
# Warp on repeated clips (task WFX stage 7, audit docs/warp/warp-repeats-audit.md): python3 tools/ui-tests/taskWRA.py index.html
# 1 drag on 3 repeats: every visible repeat draws the live preview, nothing draws the raw source  2 identical markers + same render
# 3 click another repeat: no draft, no revert  4 leave, open on repeat 2: edit back  5 six quick edits on 4 repeats (long Complex file): at most 2 renders
# 6 chain picked then Warp: no linked warp group, bar says Apply  7 the warped track is taller in the view and goes back on close
#   python3 tools/edits/wra/wra_repro.py index.html <preview|picked|click|leave|second|long>     (needs: pip install playwright, /usr/bin/google-chrome)
#   preview: what the open repeat and the other repeats draw during and after a marker drag     click: a click on another repeat throws the edit away
#   leave: leave without Apply, re-enter on another repeat, Apply      second: drag on the second repeat      long: 3-minute source, 6 quick edits, 1 clip against 4 repeats
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/wrat_site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read()
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8828'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8828','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=BEATS,spb=.5,n=Math.round(beats*spb*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);
 let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
 for(let k=0;k<beats*2;k++){const jit=(k%2?1:-1)*(0.012+0.02*rnd()),t=k*spb/2+(k?jit:0),i0=Math.round(t*sr);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*e;L[i0+i]+=v;R[i0+i]+=v}}
 const id=addBuf(ab),t=mkTrack('audio',null,'Bass');S.tracks=[t];
 const c=mkClip({start:4,len:16,off:0,name:'Bass',buf:id,dur:ab.duration});t.clips.push(c);
 window.__c=c;window.__t=t;V.x=0;V.ppb=18;V.th=150;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
REP=r"""(()=>{const C=crpStart(__t,__c,'r');C.B=__c.start+NREP*__c.len;crpLay(C);changed(false);dirty=true;return __t.clips.length})()"""
ST=r"""(()=>JSON.stringify({wzc:WZ.on?WZ.c.id.slice(0,3):null,dft:[...WZ.dft.keys()].map(k=>k.slice(0,3)),nbuf:WARPBUF.size,jobs:WARPQ.jobs.size,run:[...WFX.run.keys()].map(k=>k.slice(0,3)),wait:[...WFX.wait].map(k=>k.slice(0,3)),toast:(document.querySelector('.toast,.ntf,.ovn')||{}).textContent||'',clips:__t.clips.slice().sort((a,b)=>a.start-b.start).map(c=>({id:c.id.slice(0,3),wg:c.wg?c.wg.g.slice(0,3)+'@'+(+c.wg.o.toFixed(2)):null,warp:c.warp?(c.warp.on?'on ':'off ')+(c.warp.mode||'')+' '+c.warp.pts.map(q=>q.s.toFixed(2)+'>'+q.b.toFixed(2)).join(' '):null,R:c.warp&&c.warp.on?WARPBUF.has(warpKey(c)):null}))}))()"""
GEO="""(()=>{const c=WZ.c||__c,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect();return JSON.stringify({G:{x:G.x,y:G.y,w:G.w,h:G.h},rx:r.left,ry:r.top,z:ZOOM,ppb:V.ppb,vx:V.x,X0,og:c.start-c.off})})()"""
HOOK=r"""(()=>{window.__log=[];window.__t0=performance.now();const w=warpWorker(),_p=w.postMessage.bind(w);w.postMessage=function(m,tr){if(m&&m.key)__log.push([Math.round(performance.now()-__t0),'POST',m.cid.slice(0,3),m.pts.length,m.mode]);return _p(m,tr)};const _wd=w.onmessage;w.onmessage=function(e){if(e.data&&e.data.key)__log.push([Math.round(performance.now()-__t0),'DONE',e.data.cid.slice(0,3),Math.round(e.data.ms)]);return _wd.apply(this,arguments)};return 1})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n,flush=True)
  if not v: fails.append(n)
def pts(st):return [c['warp'] for c in st['clips']]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  def page(beats=16,nrep=3):
    pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();pg.errs=[];pg.on('pageerror',lambda e:pg.errs.append(str(e)[:200]))
    pg.goto('http://localhost:8828/index.html');pg.wait_for_timeout(6000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
    ev(SET.replace('BEATS',str(beats)));pg.wait_for_timeout(400)
    if nrep>1:ev(REP.replace('NREP',str(nrep)))
    pg.wait_for_timeout(500);return pg,ev
  def enter(pg,ev,which=0,wait=2500):
    ev("window.__c=__t.clips.slice().sort((a,b)=>a.start-b.start)[%d];WZ_HOOKS.enter(__c)"%which);pg.wait_for_timeout(wait)
    return json.loads(ev(GEO))
  def drag(pg,g,b0,px,hold=0):
    z=g['z'];x=g['X0']+(g['og']+b0-g['vx'])*g['ppb'];ym=g['ry']+(g['G']['y']+g['G']['h']*.5)*z
    pg.mouse.move(g['rx']+x*z,ym);pg.mouse.down();pg.mouse.move(g['rx']+(x+px)*z,ym,steps=6)
    if hold:pg.wait_for_timeout(hold)
    pg.mouse.up()
  # 1, 2, 7
  pg,ev=page();th0=ev("lgzTh(0)");g=enter(pg,ev);th1=ev("lgzTh(0)")
  ck('the warped track is taller in the warp view (%s -> %s px)'%(th0,th1),th1>th0)
  ev("(()=>{V.ppb=(arrW*.9)/(__t.clips.length*__c.len);V.x=__c.start-1;UVT.force=1;dirty=true})()");pg.wait_for_timeout(600);g=json.loads(ev(GEO))
  ev("(()=>{window.__log=[];const _o=dsWaveDraw;dsWaveDraw=function(g,c,G,w,col){const V0=srcView(c),B=BUFS.get(c.buf);const r=_o.apply(this,arguments);__log.push([(c._of||c).id,V0===WZ.pvV?'pv':V0&&V0.buf===B.buf?'raw':'r',ad?1:0]);return r}})()")
  drag(pg,g,6,15,hold=400);pg.wait_for_timeout(3000)
  L=json.loads(ev('JSON.stringify(__log)'));ids=ev("JSON.stringify(__t.clips.map(c=>c.id))");ids=json.loads(ids)
  pv={e[0] for e in L if e[1]=='pv'}
  ck('during the drag every repeat draws the live preview (%d of %d)'%(len(pv),len(ids)),len(pv)==len(ids))
  ck('no repeat ever draws the raw source',not any(e[1]=='raw' for e in L))
  st=json.loads(ev(ST));P=pts(st)
  ck('after release all repeats have the same markers',len(set(P))==1 and '>' in P[0] and P[0].count('>')==3)
  ck('after the render all repeats draw it',all(c['R'] for c in st['clips']) and ev("new Set(__t.clips.map(c=>srcView(c))).size")==1)
  ev("WZ_HOOKS.leave()");pg.wait_for_timeout(500);ck('closing puts the track height back (%s px)'%ev("lgzTh(0)"),ev("lgzTh(0)")==th0)
  ck('no page errors',not pg.errs);pg.close()
  # 3
  pg,ev=page();g=enter(pg,ev);drag(pg,g,6,40);pg.wait_for_timeout(2500);a=pts(json.loads(ev(ST)))
  z=g['z'];pg.mouse.click(g['rx']+(g['G']['x']+g['G']['w']+20)*z,g['ry']+(g['G']['y']+g['G']['h']*.5)*z);pg.wait_for_timeout(2500);st=json.loads(ev(ST))
  ck('a click on another repeat switches to it (%s)'%st['wzc'],st['wzc'] is not None and st['wzc']!=a and st['wzc']==st['clips'][1]['id'])
  ck('...and keeps the edit on every repeat, no draft',pts(st)==a and not st['dft'])
  # 4
  ev("WZ_HOOKS.leave()");pg.wait_for_timeout(2000);st=json.loads(ev(ST));ck('leave without Apply reverts every repeat',all(c['warp'] is None for c in st['clips']) and len(st['dft'])==1)
  enter(pg,ev,1);st=json.loads(ev(ST));ck('opening on repeat 2 brings the edit back on all',pts(st)==a and not st['dft'])
  pg.close()
  # 6
  pg,ev=page();ev("(()=>{SELCS.clear();for(const c of __t.clips)SELCS.add(c.id);selC=__c.id})()");g=enter(pg,ev);st=json.loads(ev(ST))
  bar=ev("[...document.querySelectorAll('[data-wz]')].map(b=>b.textContent).join(' | ')")
  ck('a picked chain is not made a linked warp group',all(c['wg'] is None for c in st['clips']) and 'Linked' not in bar and 'clips)' not in bar)
  pg.close()
  # 5
  pg,ev=page(beats=360,nrep=4);g=enter(pg,ev,0,wait=1500)
  ev("(()=>{for(const c of __t.clips){c.warp.mode='cx';c.warp.mp=1}changed(false)})()")
  for _ in range(160):
    st=json.loads(ev(ST))
    if all(c['R'] for c in st['clips']) and not st['run']:break
    pg.wait_for_timeout(500)
  ev(HOOK)
  for k in range(6):drag(pg,g,2+2*k,14);pg.wait_for_timeout(450)
  fin=None;t0=time.time()
  for _ in range(400):
    st=json.loads(ev(ST))
    if all(c['R'] for c in st['clips']) and not st['run'] and not st['wait']:fin=time.time()-t0;break
    pg.wait_for_timeout(250)
  L=json.loads(ev('JSON.stringify(__log)'));n=sum(1 for e in L if e[1]=='POST')
  ck('six quick edits on 4 repeats: at most 2 renders (%d), final after %s s'%(n,fin and round(fin,1)),fin is not None and n<=2)
  ck('no page errors',not pg.errs)
  b.close()
srv.kill()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
