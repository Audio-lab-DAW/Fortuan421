# Warp on repeated clips (15 Dec 2026): reproduces what docs/warp/warp-repeats-audit.md describes. Not a gate test: it PRINTS, it asserts nothing.
#   python3 tools/edits/wra/wra_repro.py index.html <preview|picked|click|leave|second|long>     (needs: pip install playwright, /usr/bin/google-chrome)
#   preview: what the open repeat and the other repeats draw during and after a marker drag     click: a click on another repeat throws the edit away
#   leave: leave without Apply, re-enter on another repeat, Apply      second: drag on the second repeat      long: 3-minute source, 6 quick edits, 1 clip against 4 repeats
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1];scen=sys.argv[2];site='/tmp/wra_site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read()
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8842'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8842','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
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
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  def page(beats=16,nrep=3):
    pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page()
    pg.goto('http://localhost:8842/index.html');pg.wait_for_timeout(6000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
    ev(SET.replace('BEATS',str(beats)));pg.wait_for_timeout(400)
    if nrep>1:ev(REP.replace('NREP',str(nrep)))
    pg.wait_for_timeout(500);return pg,ev
  def enter(pg,ev,which=0,wait=2500):
    ev("window.__c=__t.clips.slice().sort((a,b)=>a.start-b.start)[%d];WZ_HOOKS.enter(__c)"%which);pg.wait_for_timeout(wait)
    g=json.loads(ev(GEO));return g
  def drag(pg,g,b0,px,hold=0):
    z=g['z'];x=g['X0']+(g['og']+b0-g['vx'])*g['ppb'];ym=g['ry']+(g['G']['y']+g['G']['h']*.5)*z
    pg.mouse.move(g['rx']+x*z,ym);pg.mouse.down();pg.mouse.move(g['rx']+(x+px)*z,ym,steps=6)
    if hold:pg.wait_for_timeout(hold)
    pg.mouse.up()
  if scen=='preview':
    for nrep in (1,3):
      pg,ev=page(nrep=nrep);g=enter(pg,ev)
      ev("(()=>{window.__log=[];const _o=dsWaveDraw;dsWaveDraw=function(g,c,G,w,col){const V0=srcView(c),B=BUFS.get(c.buf);const r=_o.apply(this,arguments);__log.push([c.id.slice(0,3),V0===WZ.pvV?'live preview':V0&&V0.buf===B.buf?'RAW SOURCE':'render #'+[...WARPBUF.values()].indexOf(V0),ad?'dragging':WARPBUF.has(warpKey(c))?'rendered':'waiting']);return r}})()")
      drag(pg,g,6,40,hold=300);pg.wait_for_timeout(2500)
      L=json.loads(ev('JSON.stringify(__log)'));seen=[]
      for e in L:
        if e not in seen:seen.append(e)
      print('PREVIEW repeats',nrep,seen);pg.close()
  if scen=='picked':  # the usual way in: click the repeated clip (the whole chain is selected), then W / menu Warp
    pg,ev=page();ev("(()=>{SELCS.clear();for(const c of __t.clips)SELCS.add(c.id);selC=__c.id})()");g=enter(pg,ev);print('opened with the chain selected',ev(ST))
    print('bar',ev("[...document.querySelectorAll('[data-wz]')].map(b=>b.textContent).join(' | ')"))
    drag(pg,g,6,40,hold=300);pg.wait_for_timeout(3000);print('after drag',ev(ST));pg.screenshot(path='/tmp/wra_picked.png')
    drag(pg,g,11,-30,hold=300);pg.wait_for_timeout(3000);print('after 2nd drag',ev(ST));ev("WZ_HOOKS.apply()");ev("WZ_HOOKS.leave()");pg.wait_for_timeout(3000);print('after Apply + leave',ev(ST));pg.screenshot(path='/tmp/wra_picked2.png')
  if scen=='click':
    pg,ev=page();g=enter(pg,ev);drag(pg,g,6,40);pg.wait_for_timeout(2500);print('after drag',ev(ST))
    z=g['z'];pg.mouse.click(g['rx']+(g['G']['x']+g['G']['w']+100)*z,g['ry']+(g['G']['y']+g['G']['h']*.5)*z);pg.wait_for_timeout(2500);print('after click on repeat 2',ev(ST));pg.screenshot(path='/tmp/wra_click.png')
  if scen=='leave':
    pg,ev=page();g=enter(pg,ev);drag(pg,g,6,40);pg.wait_for_timeout(2500);ev("WZ_HOOKS.leave()");pg.wait_for_timeout(2500);print('after leave, no Apply',ev(ST))
    g=enter(pg,ev,1);print('re-enter on repeat 2',ev(ST));g=enter(pg,ev,0);print('re-enter on repeat 1',ev(ST))
    pg.close();pg,ev=page();g=enter(pg,ev);drag(pg,g,6,40);pg.wait_for_timeout(2500);ev("WZ_HOOKS.apply()");ev("WZ_HOOKS.leave()");pg.wait_for_timeout(2500);print('after Apply + leave',ev(ST))
  if scen=='second':
    pg,ev=page();g=enter(pg,ev,1);print(g);drag(pg,g,6,40,hold=300);pg.wait_for_timeout(2500);print('drag on repeat 2',ev(ST));pg.screenshot(path='/tmp/wra_second.png')
  if scen=='long':
    for nrep in (1,4):
      for mode in ('cx',):
        pg,ev=page(beats=360,nrep=nrep);g=enter(pg,ev,0,wait=1500)
        ev("(()=>{for(const c of __t.clips){c.warp.mode='%s';c.warp.mp=1}changed(false)})()"%mode)
        for _ in range(120):
          st=json.loads(ev(ST))
          if all(c['R'] for c in st['clips']) and not st['run']:break
          pg.wait_for_timeout(500)
        ev(HOOK)
        for k in range(6):drag(pg,g,2+2*k,14);pg.wait_for_timeout(450)
        t0=time.time();fin=None
        for _ in range(400):
          st=json.loads(ev(ST))
          if all(c['R'] for c in st['clips']) and not st['run'] and not st['wait']:fin=time.time()-t0;break
          pg.wait_for_timeout(250)
        print('LONG nrep',nrep,mode,'all repeats show the final warp after s:',fin and round(fin,1),'log',ev('JSON.stringify(__log)'));pg.close()
  b.close()
srv.kill()
