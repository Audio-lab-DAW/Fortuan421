# for: task WFX
# Freeze regression (Ilja 15 Dec 22:19): repeats of clips in a linked warp group must not ping-pong shifted markers; a song saved
# with shifted repeats loads back in line: python3 tools/ui-tests/taskWFZ.py index.html
# Warp on repeated clips (task WFX stage 7, audit docs/warp/warp-repeats-audit.md): python3 tools/ui-tests/taskWRA.py index.html
# 1 drag on 3 repeats: every visible repeat draws the live preview, nothing draws the raw source  2 identical markers + same render
# 3 click another repeat: no draft, no revert  4 leave, open on repeat 2: edit back  5 six quick edits on 4 repeats (long Complex file): at most 2 renders
# 6 chain picked then Warp: no linked warp group, bar says Apply  7 the warped track is taller in the view and goes back on close
#   python3 tools/edits/wra/wra_repro.py index.html <preview|picked|click|leave|second|long>     (needs: pip install playwright, /usr/bin/google-chrome)
#   preview: what the open repeat and the other repeats draw during and after a marker drag     click: a click on another repeat throws the edit away
#   leave: leave without Apply, re-enter on another repeat, Apply      second: drag on the second repeat      long: 3-minute source, 6 quick edits, 1 clip against 4 repeats
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/wfzt_site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read()
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8832'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8832','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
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
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8832/index.html');pg.wait_for_timeout(6000);ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET.replace('BEATS','16'));ev(REP.replace('NREP','2'))
  print(ev(r"""(()=>{const t1=__t,sr=44100,n=8*sr,ab=ctx.createBuffer(2,n,sr);for(let c=0;c<2;c++){const d=ab.getChannelData(c);for(let i=0;i<n;i++)d[i]=Math.sin(i*.05)*.3*((i%11025)<2000?1:.2)}
   const id=addBuf(ab),t2=mkTrack('audio',null,'Voc');S.tracks.push(t2);const c=mkClip({start:4,len:16,off:0,name:'Voc',buf:id,dur:ab.duration});t2.clips.push(c);window.__t2=t2;
   const C=crpStart(t2,c,'r');C.B=c.start+2*c.len;crpLay(C);
   for(const q of [...t1.clips,...t2.clips]){q.warp={on:true,mode:'beats',mp:1,pts:[{s:0,b:0},{s:2,b:4.3},{s:8,b:16}]};q.wg={g:'gX',o:0}}
   layoutRows();renderHeaders();changed(false);return JSON.stringify([t1.clips.length,t2.clips.length])})()"""))
  K="JSON.stringify([...__t.clips,...__t2.clips].map(c=>c.warp.pts.map(q=>q.b.toFixed(3)).join(',')))"
  for k in range(3):ev("changed(false)")
  a=json.loads(ev(K));ck('linked warp group with repeats: every clip keeps the same markers (%s)'%a,len(set(a))==1 and a[0]=='0.000,4.300,16.000')
  ev("(()=>{const c=__t.clips[0];c.warp.pts[1].b=4.6;c.warp.mode='cx';changed(false)})()");pg.wait_for_timeout(600)
  for k in range(4):ev("changed(false)");pg.wait_for_timeout(300)
  a=json.loads(ev(K));ck('an edit reaches every clip and stays (%s)'%a,len(set(a))==1 and a[0]=='0.000,4.600,16.000')
  ev("(()=>{for(const c of [__t.clips[1],__t2.clips[1]])for(const q of c.warp.pts)q.b+=16;WG.S=null;changed(false)})()")
  a=json.loads(ev(K));ck('a song saved with shifted repeats loads back in line (%s)'%a,len(set(a))==1 and a[0]=='0.000,4.600,16.000')
  t0=time.time();ev("1");ck('the page answers (%.2f s)'%(time.time()-t0),time.time()-t0<1)
  ck('no page errors',not errs)
  b.close()
srv.kill()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
