# for: task WFX
# Warp fixes (Ilja 15 Dec 2026, audit docs/warp/warp-audit.md): python3 tools/ui-tests/taskWFX.py index.html
# 1. Quantize at 1/4, 1/8, 1/16: no two markers closer than the gap (no piles), one marker per grid line at most
# 2. Quantize uses the hits Find hits shows (20 % sensitivity = at most that many markers)
# 3. a marker dragged onto its neighbour stops at the gap; five short drags on the wave make no pile
# 4. one right-click on a line removes it
# 5. old piled markers are merged by the once-a-second warp check
# 6. (stage 2) a right-click that slips 6 px still removes the marker; Scissors do nothing in the warp view; closing an untouched view leaves no draft
# 8. (stage 3/10) one Find Hit Markers button: markers on the shown hits, then the Sensitivity slider under it moves them live
# 9. (stage 4) warp on with nothing moved: Smooth, Beats and Re-Pitch give the source back; Complex never goes over the source peak
# 10. (stage 5) Beats Preserve/Loop/Envelope, Texture and Smooth grain size render (right length, no NaN, not silent); Quantize 1/16 triplets at 50 %
# 11. (stage 6/7) the warped track grows taller once on opening, steady, back on close; moving one marker renders only around it, and the result matches a full render
# 12. (stage 8) Tones: a 55 Hz bass stretched 0.8x stays clean (off-harmonic energy under -30 dB, Smooth smears it), the menu offers Tones, the worker renders it
# 13. (stage 11) A | B button: A = warp off, a drag on A switches to B (lit); Reset goes back to the state on opening
# 14. (stage 12) Mode drop-down (Auto on top, modes, tip line) and a Quality drop-down only for Complex
# 15. (stage 13) Quantize is a setting: 1/4 snaps every marker to a beat, Amount moves them live, Off puts them back
# 7. (stage 2) five quick edits run at most two renders of the clip (newest wins)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/wfxt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8826'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8826','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=16,spb=.5,n=Math.round(beats*spb*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);
 let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
 for(let k=0;k<beats*2;k++){const jit=(k%2?1:-1)*(0.012+0.02*rnd()),t=k*spb/2+(k?jit:0),i0=Math.round(t*sr);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*e;L[i0+i]+=v;R[i0+i]+=v}
   const t2=t+spb/4+.01*rnd(),j0=Math.round(t2*sr);for(let i=0;i<sr*.05&&j0+i<n;i++){const v=(rnd()*2-1)*.16*Math.exp(-i/(sr*.01));L[j0+i]+=v;R[j0+i]+=v}}
 const id=addBuf(ab),t=mkTrack('audio',null,'Drums');S.tracks=[t];
 const c=mkClip({start:16,len:beats,off:0,name:'Drums',buf:id,dur:ab.duration});t.clips.push(c);
 window.__c=c;V.x=-2;V.ppb=18;V.th=150;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
GEO="""(()=>{const c=WZ.c||__c,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect();
 return JSON.stringify({G:{x:G.x,y:G.y,w:G.w,h:G.h},rx:r.left,ry:r.top,z:ZOOM,ppb:V.ppb,vx:V.x,X0,pts:c.warp?c.warp.pts.map(q=>({s:q.s,b:q.b})):null,og:c.start-c.off,gap:wfxGap(c),ons:Array.isArray(WRPON.get(c.buf))})})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n,flush=True)
  if not v: fails.append(n)
def mingap(r):
  P=r['pts'];return min(b['b']-a['b'] for a,b in zip(P,P[1:]))
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  def page():
    pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();pg.errs=[];pg.on('pageerror',lambda e:pg.errs.append(str(e)[:200]))
    pg.goto('http://localhost:8826/index.html');pg.wait_for_timeout(6000);ev=lambda c:pg.evaluate("c=>__E(c)",c);ev(SET);pg.wait_for_timeout(500)
    ev("WZ_HOOKS.enter(__c)")
    for _ in range(40):
      pg.wait_for_timeout(250)
      if json.loads(ev(GEO))['ons']:break
    return pg,ev
  pg,ev=page();geo=lambda:json.loads(ev(GEO))
  for g in ('1','0.5','0.25'):
    ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.hs=1;changed(false)})()");ev("warpQuantize(WZ.c,%s,1)"%g);r=geo()
    lines=[round((r['og']+q['b'])/float(g),3) for q in r['pts'][1:-1]]
    ck('quantize %s: no markers closer than the gap (min %.4f, gap %.4f)'%(g,mingap(r),r['gap']),mingap(r)>=r['gap']-1e-9)
    ck('quantize %s: at most one marker per grid line'%g,len(lines)==len(set(lines)))
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.hs=.2;WZ.sgK='';changed(false)})()");shown=ev("WZ_HOOKS.sug(WZ.c).length")
  ev("warpQuantize(WZ.c,.25,1)");r=geo();ck('quantize uses the shown hits (%d shown, %d markers)'%(shown,len(r['pts'])-2),0<len(r['pts'])-2<=shown)
  # drag a marker onto its neighbour
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.pts.splice(1,0,{s:1.5,b:3},{s:1.75,b:3.5});UI.wzSnap='1';UI.wzHits=false;changed(false);dirty=true})()");pg.wait_for_timeout(300);r=geo()
  sx=lambda x:r['rx']+x*r['z'];xb=lambda bt:r['X0']+(bt-r['vx'])*r['ppb'];G=r['G'];ym=r['ry']+(G['y']+G['h']*.5)*r['z']
  pg.mouse.move(sx(xb(r['og']+3)),ym);pg.mouse.down();pg.mouse.move(sx(xb(r['og']+4.2)),ym,steps=8);pg.mouse.up();pg.wait_for_timeout(200);r=geo()
  ck('drag onto a neighbour stops at the gap (%.3f px apart)'%(mingap(r)*r['ppb']),mingap(r)*r['ppb']>=3.9)
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);changed(false);dirty=true})()");pg.wait_for_timeout(200);r=geo();x=xb(r['og']+6.05)
  for k in range(5):
    pg.mouse.move(sx(x+k*14),ym);pg.mouse.down();pg.mouse.move(sx(x+k*14+5),ym,steps=3);pg.mouse.up();pg.wait_for_timeout(150)
  r=geo();ck('five short drags on the wave: no pile (min %.2f px)'%(mingap(r)*r['ppb']),mingap(r)*r['ppb']>=3.9)
  # one right-click clears a line (a near-pile made by hand, 2 px apart)
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.pts.splice(1,0,{s:2,b:4},{s:2.05,b:4+2/V.ppb});changed(false);dirty=true})()");pg.wait_for_timeout(300);r=geo()
  pg.mouse.click(sx(xb(r['og']+4)),ym,button='right');pg.wait_for_timeout(300);r=geo();ck('one right-click clears the line (%d markers left)'%(len(r['pts'])-2),len(r['pts'])==2)
  # old piles merge by themselves
  ev("(()=>{WZ_HOOKS.leave();const c=__c;c.warp={on:true,mode:'beats',mp:1,pts:[{s:0,b:0},{s:1,b:2},{s:1.0005,b:2.001},{s:1.001,b:2.002},{s:c.dur,b:16}]}})()");pg.wait_for_timeout(1500);r=geo()
  ck('old piles merged by the warp check (%d markers)'%(len(r['pts'])-2),len(r['pts'])==3)
  # stage 2
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(400);ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.pts.splice(1,0,{s:2,b:4});changed(false);dirty=true})()");pg.wait_for_timeout(300);r=geo()
  sx=lambda x:r['rx']+x*r['z'];xb=lambda bt:r['X0']+(bt-r['vx'])*r['ppb'];G=r['G'];ym=r['ry']+(G['y']+G['h']*.5)*r['z'];x=sx(xb(r['og']+4))
  pg.mouse.move(x,ym);pg.mouse.down(button='right');pg.mouse.move(x+6,ym+1);pg.mouse.up(button='right');pg.wait_for_timeout(300)
  ck('right-click with a 6 px slip removes the marker',len(geo()['pts'])==2)
  ck('no menu left open after it',not ev("!!document.querySelector('#ctxm button')&&getComputedStyle(document.querySelector('#ctxm')).display!=='none'"))
  n=ev("S.tracks[0].clips.length");ev("lgtSet('l','scissors')");pg.mouse.click(sx(xb(r['og']+6.3)),ym);pg.wait_for_timeout(300)
  ck('Scissors do not cut the clip in the warp view',ev("S.tracks[0].clips.length")==n);ev("lgtSet('l','pointer')")
  ev("WZ_HOOKS.leave();WZ.dft.clear();WZ.org.clear();delete __c.warp;changed(false)");pg.wait_for_timeout(200);ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(500);ev("WZ_HOOKS.leave()");pg.wait_for_timeout(200)
  ck('closing an untouched view: no draft, warp back off',ev("WZ.dft.size===0&&!(__c.warp&&__c.warp.on)"))
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(300)
  ev("(()=>{const c=WZ.c;c.warp.mode='cx';c.warp.mp=1;c.warp.pts=warpDefault(c);changed(false);warpSync(true)})()")
  for _ in range(200):
    pg.wait_for_timeout(100)
    if ev("WARPBUF.has(warpKey(WZ.c))&&!WFX.run.size"):break
  ev("window.__n=0;{const w=WARPQ.w,o=w.onmessage;w.onmessage=e=>{if(!e.data.t)__n++;return o(e)}}")
  for k in range(5):
    ev("(()=>{const c=WZ.c,P=c.warp.pts;if(P.length<3)P.splice(1,0,{s:2,b:4});P[1].b=4+%s*.05;changed(false);warpRun(c)})()"%(k+1));pg.wait_for_timeout(30)
  for _ in range(300):
    pg.wait_for_timeout(100)
    if ev("WARPBUF.has(warpKey(WZ.c))&&!WFX.run.size"):break
  nr=ev("__n");ck('five quick edits: fewer renders than edits (%d), the last edit rendered'%nr,nr<=3 and ev("WARPBUF.has(warpKey(WZ.c))"))
  # stage 3
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.hs=.2;WZ.sgK='';changed(false);WZ.bk='';wzBarPaint()})()");pg.wait_for_timeout(200)
  ev("wzHpClose();WZ.bk='';wzBarPaint()");lab=ev("(document.querySelector('#wzBar [data-wz=hits]')||{}).textContent||''");ck('one button: Find Hit Markers (%s), no second button'%lab,lab=='Find Hit Markers' and not ev("!!document.querySelector('#wzBar [data-wz=mk]')"))
  shown=ev("WZ_HOOKS.sug(WZ.c).length");pg.click('#wzBar [data-wz=hits]',force=True);pg.wait_for_timeout(200)
  ck('Find Hit Markers adds a marker on each shown hit (%d shown)'%shown,len(geo()['pts'])-2==shown)
  lab=ev("(document.querySelector('#wzBar [data-wz=hits]')||{}).textContent||''");ck('...then reads Hit markers with the sensitivity (%s) and the Sensitivity slider is open under it'%lab,lab.endswith('20%') and ev("!WZ.hp.hidden&&WZ.hp.innerText.startsWith('Sensitivity')"))
  n0=len(geo()['pts']);ev("(()=>{const I=WZ.hp.querySelector('input');I.value=60;I.dispatchEvent(new Event('input'))})()");pg.wait_for_timeout(200);n1=len(geo()['pts'])
  ck('the markers follow the slider (%d -> %d)'%(n0,n1),n1>n0 and n1-2==ev("WZ_HOOKS.sug(WZ.c).length"))
  ev("(()=>{const I=WZ.hp.querySelector('input');I.value=20;I.dispatchEvent(new Event('input'))})()");pg.wait_for_timeout(200);ck('...and back (%d)'%len(geo()['pts']),len(geo()['pts'])==n0)
  ev("wzHpClose()")
  # stage 4
  for m in ('','beats','pitch','cx'):
    ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);if('%s')c.warp.mode='%s';else delete c.warp.mode;c.warp.mp=1;changed(false);warpRun(c)})()"%(m,m))
    for _ in range(200):
      pg.wait_for_timeout(100)
      if ev("WARPBUF.has(warpKey(WZ.c))"):break
    q=json.loads(ev("""(()=>{const c=WZ.c,W=WARPBUF.get(warpKey(c)),y=BUFS.get(c.buf).buf;let d=0,e=0,pw=0,ps=0;for(let ch=0;ch<y.numberOfChannels;ch++){const a=W.buf.getChannelData(ch),b=y.getChannelData(ch),n=Math.min(a.length,b.length);for(let i=0;i<n;i++){d+=(a[i]-b[i])**2;e+=b[i]*b[i];pw=Math.max(pw,Math.abs(a[i]));ps=Math.max(ps,Math.abs(b[i]))}}return JSON.stringify({db:10*Math.log10(d/e+1e-12),pw,ps})})()"""))
    if m=='cx':ck('Complex not over the source peak (%.3f vs %.3f)'%(q['pw'],q['ps']),q['pw']<=q['ps']+1e-4)
    else:ck('%s with nothing moved gives the source back (%.1f dB)'%(m or 'smooth',q['db']),q['db']<-60)
  # stage 5
  for name,setup in (('beats 1/8 off env 50',"c.warp.mode='beats';c.warp.bp=.5;c.warp.bl='o';c.warp.be=50"),('beats back and forth',"c.warp.mode='beats';delete c.warp.bp;c.warp.bl='b';delete c.warp.be"),('texture',"c.warp.mode='tex';c.warp.tg=40;c.warp.tf=.5"),('smooth grain 46 ms',"delete c.warp.mode;c.warp.tg=46")):
    ev("(()=>{const c=WZ.c;c.warp.pts=[{s:0,b:0},{s:4,b:10},{s:c.dur,b:16}];c.warp.mp=1;%s;changed(false);warpRun(c)})()"%setup)
    for _ in range(200):
      pg.wait_for_timeout(100)
      if ev("WARPBUF.has(warpKey(WZ.c))"):break
    q=json.loads(ev("""(()=>{const c=WZ.c,W=WARPBUF.get(warpKey(c));if(!W)return JSON.stringify({len:0});const a=W.buf.getChannelData(0);let e=0,bad=0;for(let i=0;i<a.length;i++){if(!isFinite(a[i]))bad++;e+=a[i]*a[i]}return JSON.stringify({len:W.buf.duration,rms:Math.sqrt(e/a.length),bad})})()"""))
    ck('%s renders (%.2f s, rms %.3f)'%(name,q['len'],q.get('rms',0)),abs(q['len']-8)<.01 and q.get('bad',1)==0 and q.get('rms',0)>.01)
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);delete c.warp.bp;delete c.warp.bl;delete c.warp.tg;delete c.warp.tf;c.warp.hs=1;WZ.sgK='';changed(false)})()");ev("warpQuantize(WZ.c,1/6,.5)");r=geo()
  ck('quantize 1/16 triplets at 50 %%: no piles (%d markers)'%(len(r['pts'])-2),len(r['pts'])>2 and mingap(r)>=r['gap']-1e-9)
  ev("WZ.bk='';wzBarPaint();wzBarAct('wse',null)");pg.wait_for_timeout(200)
  ck('mode menu offers Texture',ev("[...document.querySelectorAll('#ctxm *')].some(e=>e.textContent.trim()==='Texture')"))
  # stage 6
  ev("WZ_HOOKS.leave();WZ.dft.clear();WZ.org.clear()");pg.wait_for_timeout(200);h0=ev("lgzTh(0)");ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(300);h1=ev("lgzTh(0)")
  ck('the warped track grows taller once on opening (%s -> %s, Ilja 15 Dec 21:11)'%(h0,h1),h1>h0)
  ev("(()=>{const c=WZ.c;c.warp.pts.splice(1,0,{s:1,b:2.3});changed(false);dirty=true})()");pg.wait_for_timeout(300);ck('...and keeps that height while working',ev("lgzTh(0)")==h1)
  ev("WZ_HOOKS.leave();WZ.dft.clear();WZ.org.clear()");ck('closing puts the height back',ev("lgzTh(0)")==h0);ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(300)
  fw=ev("(()=>{const c=WZ.c;return c.len*V.ppb/arrW})()");ck('the clip fills the width (%.2f of the arrangement)'%fw,.85<fw<.97)
  ev("window.__v=null");v0=ev("(()=>{WZ_HOOKS.leave();WZ.dft.clear();WZ.org.clear();return JSON.stringify([V.x,V.ppb])})()");ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(300)
  ck('closing goes back to the view from before',ev("(()=>{const a=[V.x,V.ppb];WZ_HOOKS.leave();WZ.dft.clear();WZ.org.clear();const r=JSON.stringify([V.x,V.ppb]);WZ_HOOKS.enter(__c);return r})()")==v0)
  ck('no taller wave on hover in the warp view',ev("(()=>{hovC=WZ.c.id;return lgqTarget(WZ.c)})()")==1)
  for m in ('','beats','pitch','cx'):
    ev("(()=>{const c=WZ.c;UI.wfxPart=undefined;WARPBUF.clear();WRPLAST.clear();c.warp.pts=[{s:0,b:0}];for(let k=1;k<16;k++)c.warp.pts.push({s:k*.5,b:k});c.warp.pts.push({s:c.dur,b:16});if('%s')c.warp.mode='%s';else delete c.warp.mode;delete c.warp.bp;delete c.warp.bl;delete c.warp.be;delete c.warp.tg;c.warp.mp=1;changed(false);warpRun(c)})()"%(m,m))
    for _ in range(200):
      pg.wait_for_timeout(100)
      if ev("WARPBUF.has(warpKey(WZ.c))&&!WFX.run.size"):break
    ev("window.__O=WARPBUF.get(warpKey(WZ.c)).buf.getChannelData(0).slice()")
    ev("window.__p0=WFX.parts||0;(()=>{const c=WZ.c;c.warp.pts[8].b=8.15;changed(false);warpRun(c)})()")
    for _ in range(200):
      pg.wait_for_timeout(50)
      if ev("WARPBUF.has(warpKey(WZ.c))&&!WFX.run.size"):break
    part=ev("(WFX.parts||0)>__p0");same=ev("(()=>{const A=WARPBUF.get(warpKey(WZ.c)).buf.getChannelData(0),sr=44100;let bad=0;for(let i=0;i<A.length;i++){const t=i/sr;if((t<2.2||t>6)&&A[i]!==__O[i])bad++}return bad})()");ev("window.__A=WARPBUF.get(warpKey(WZ.c)).buf.getChannelData(0).slice();WARPBUF.clear();WRPLAST.clear();UI.wfxPart=false;warpRun(WZ.c)")
    for _ in range(200):
      pg.wait_for_timeout(100)
      if ev("WARPBUF.has(warpKey(WZ.c))&&!WFX.run.size"):break
    db=json.loads(ev("(()=>{const B=WARPBUF.get(warpKey(WZ.c)).buf.getChannelData(0),sr=44100,N=Math.round(sr*.02);let d=0,e=0,w=0;for(let i=0;i<B.length;i++){d+=(B[i]-__A[i])**2;e+=B[i]*B[i]}let lag=0,bc=-1e9;for(let l=-2000;l<=2000;l+=2){let cc=0;for(let i=Math.round(3.2*sr);i<Math.round(4.8*sr);i+=4)cc+=B[i]*(__A[i+l]||0);if(cc>bc){bc=cc;lag=l}}for(let i=0;i+N<=B.length;i+=N){let a=0,b=0;for(let j=i;j<i+N;j++){a+=B[j]*B[j];b+=__A[j]*__A[j]}const x=10*Math.log10(a/N+1e-9),y=10*Math.log10(b/N+1e-9);if(x>-50||y>-50)w=Math.max(w,Math.abs(x-y))}return JSON.stringify({db:10*Math.log10(d/e+1e-12),lag,env:w})})()"))
    ck('%s: one moved marker renders only that part (%s), outside it the audio is untouched (%d samples differ)'%(m or 'smooth',part,same),part and same==0)
    if m in ('beats','pitch'):ck('%s: same loudness as a full render (within %.1f dB per 20 ms)'%(m,db['env']),db['env']<3)
  ev("UI.wfxPart=undefined")
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.pts.splice(1,0,{s:1.1234,b:2.2468},{s:3.3456,b:6.6912});c.warp.hs=.2;WZ.sgK='';changed(false);WZ.bk='';wzBarPaint()})()");shown=ev("WZ_HOOKS.sug(WZ.c).length")
  ev("wzHpClose()");pg.click('#wzBar [data-wz=hits]',force=True);pg.wait_for_timeout(200);r=geo();ev("wzHpClose()")
  ck('Markers on hits replaces every marker with the shown hits (%d markers, %d shown)'%(len(r['pts'])-2,shown),len(r['pts'])-2==shown and not any(abs(q["s"]-1.1234)<1e-6 for q in r['pts']))
  # stage 8: Tones
  r=json.loads(ev("""(()=>{const sr=44100,dur=6,n=dur*sr,x=new Float32Array(n);for(let i=0;i<n;i++){const t=i/sr;let v=0;for(let k=1;k<=10;k++)v+=Math.sin(2*Math.PI*55*k*t+k)/k;x[i]=v*.25}
   const noise=d=>{const a0=sr,N=sr;let tot=0;for(let i=0;i<N;i++)tot+=d[a0+i]*d[a0+i];let h=0;for(let k=1;k<=10;k++)for(const df of [-1,0,1]){const f=k*55+df;let re=0,im=0;for(let i=0;i<N;i++){const w=2*Math.PI*f*i/sr;re+=d[a0+i]*Math.cos(w);im+=d[a0+i]*Math.sin(w)}h+=2*(re*re+im*im)/N}return 10*Math.log10(Math.max(1e-9,1-h/tot))};
   const pts=[{s:0,t:0},{s:dur,t:dur/.8}];return JSON.stringify({sm:noise(warpRender([x],sr,pts,null)[0]),ton:noise(warpRender([x],sr,pts,{ton:1})[0])})})()"""))
  ck('Tones keeps a stretched bass clean (%.1f dB off the harmonics, Smooth %.1f dB)'%(r['ton'],r['sm']),r['ton']<-30 and r['ton']<r['sm']-10)
  ev("WZ.bk='';wzBarPaint();wzBarAct('wse',null)");pg.wait_for_timeout(200)
  ck('mode menu offers Tones',ev("[...document.querySelectorAll('#ctxm *')].some(e=>e.textContent.trim()==='Tones')"))
  ev("closeMenu()")
  r=ev("""(async()=>{const c=WZ.c;wseSetMode(c,'ton');for(let i=0;i<120;i++){await new Promise(r=>setTimeout(r,250));const W=WARPBUF.get(warpKey(c));if(W){const d=W.buf.getChannelData(0);let s=0,bad=0;for(const v of d){if(!isFinite(v))bad++;s+=v*v}return JSON.stringify({len:W.buf.duration,want:c.warp.pts[c.warp.pts.length-1].b*60/S.bpm,rms:Math.sqrt(s/d.length),bad})}}return 'null'})()""")
  r=json.loads(r);ck('the worker renders Tones (right length, no NaN, not silent)',r and abs(r['len']-r['want'])<.05 and r['bad']==0 and r['rms']>1e-3)
  # stage 11: A | B and Reset
  ev("(()=>{const c=WZ.c;c.warp.mode='';c.warp.pts=warpDefault(c);c.warp.pts.splice(1,0,{s:2,b:4});UI.wzSnap='';UI.wzHits=false;changed(false);WZ.org.set(c.id,wzSig(c.warp));WZ.bk='';wzBarPaint()})()");pg.wait_for_timeout(300)
  pg.click('#wzBar [data-wz="ab:a"]',force=True);pg.wait_for_timeout(200)
  ck('A | B: A lights up and warp is off',ev("!WZ.c.warp.on&&WZ.bar.querySelector('[data-wz=\"ab:a\"]').classList.contains('wfxOn')"))
  r=geo();sx=lambda x:r['rx']+x*r['z'];xb=lambda bt:r['X0']+(bt-r['vx'])*r['ppb'];G=r['G'];ym=r['ry']+(G['y']+G['h']*.5)*r['z']
  pg.mouse.move(sx(xb(r['og']+4)),ym);pg.mouse.down();pg.mouse.move(sx(xb(r['og']+5)),ym,steps=6);pg.mouse.up();pg.wait_for_timeout(300)
  ck('a drag on A switches to B, lit, and moves the marker',ev("WZ.c.warp.on&&WZ.bar.querySelector('[data-wz=\"ab:b\"]').classList.contains('wfxOn')&&Math.abs(WZ.c.warp.pts[1].b-5)<.05"))
  pg.click('#wzBar [data-wz="rst"]',force=True);pg.wait_for_timeout(200);ck('Reset puts the markers back to how they were on opening',ev("Math.abs(WZ.c.warp.pts[1].b-4)<1e-6"))
  ck('stage 16: A/B is the mixer block (A | B on top, A→B under)',ev("!!WZ.bar.querySelector('.abx2 .abt [data-wz=\"ab:a\"]')&&WZ.bar.querySelector('.abx2 .abc').textContent==='A→B'"))
  pg.click('#wzBar [data-wz="ab:copy"]',force=True);pg.wait_for_timeout(200);ck('stage 16: A→B gives B the unwarped clip, on B',ev("WZ.c.warp.on&&WZ.c.warp.pts.length===2"));ev("undo()");pg.wait_for_timeout(200)
  # stage 12: Mode and Quality drop-downs
  ev("WZ.bk='';wzBarPaint()");pg.click('#wzBar [data-wz=wfm]',force=True);pg.wait_for_timeout(300)
  t=ev("ctxm.innerText");ck('Mode drop-down: Auto on top, then the modes, a tip line at the bottom, no render times',t.split('\n')[0].startswith('Auto') and all(k in t for k in ('Beats','Complex','Re-Pitch','Tones','Texture','Smooth')) and ' s\n' not in t and ev("!!ctxm.querySelector('.wfxFoot')"))
  ev("closeMenu();wseSetMode(WZ.c,'cx');WZ.bk='';wzBarPaint()");pg.wait_for_timeout(200)
  ck('stage 15: Mode button names the Complex quality (%s), no separate Quality button'%ev("WZ.bar.querySelector('[data-wz=wfm]').textContent"),ev("WZ.bar.querySelector('[data-wz=wfm]').textContent").startswith('Complex · ') and ev("!WZ.bar.querySelector('[data-wz=wfq]')"))
  ev("wfxModeMenu(WZ.c,WZ.bar.querySelector('[data-wz=wfm]'))");ck('stage 20: the Mode menu holds the Fast | Normal | High selector under Complex, menu 250 px',ev("!!ctxm.querySelector('.wfxSeg button[data-i=\"2\"]')&&ctxm.offsetWidth===250"))
  ev("ctxm.querySelector('.wfxSeg button[data-i=\"0\"]').click()");ck('stage 20: a click on Fast sets Light quality, menu stays open',ev("WZ.c.warp.q==='l'&&!ctxm.hidden"));ev("closeMenu()")
  ev("wseSetMode(WZ.c,'beats');WZ.bk='';wzBarPaint()");ck('...and no Complex quality for Beats',ev("!WZ.bar.querySelector('[data-wz=wfm]').textContent.includes('·')"))
  # stage 19: a right-button drag over the clip picks the markers in the box; dragging one picked marker slides them all
  ev("(()=>{const c=WZ.c;c.warp.on=true;c.warp.pts=warpDefault(c);for(const b of [2,4,6,8,10])c.warp.pts.splice(c.warp.pts.length-1,0,{s:b/2,b});WZ.sel.clear();UI.wzSnap='free';changed(false);dirty=true})()");pg.wait_for_timeout(800)
  r=geo();sx=lambda x:r['rx']+x*r['z'];xb=lambda bt:r['X0']+(bt-r['vx'])*r['ppb'];G=r['G'];ym=r['ry']+(G['y']+G['h']*.6)*r['z']
  pg.mouse.move(sx(xb(r['og']+3)),ym);pg.mouse.down(button='right');pg.mouse.move(sx(xb(r['og']+9)),ym,steps=8);pg.mouse.up(button='right');pg.wait_for_timeout(300)
  ck('stage 19: right-drag box picks the 3 markers inside it, no menu',ev("WZ.sel.size===3&&ctxm.hidden"))
  pg.mouse.move(sx(xb(r['og']+6)),ym);pg.mouse.down();pg.mouse.move(sx(xb(r['og']+6.5)),ym,steps=6);pg.mouse.up();pg.wait_for_timeout(300)
  ck('stage 19: dragging one picked marker slides all three',ev("JSON.stringify(WZ.c.warp.pts.map(q=>+q.b.toFixed(2)))")=='[0,2,4.5,6.5,8.5,10,16]')
  ev("WZ.sel.clear();UI.wzSnap=''")
  # stage 23: grabbing the arrangement or clicking beside the clip keeps the warp view open; Escape leaves
  r=geo();sx=lambda x:r['rx']+x*r['z'];G=r['G'];y0=r['ry']+(G['y']+G['h']+30)*r['z'];v0=ev("V.x")
  pg.mouse.move(sx(G['x']+150),y0);pg.mouse.down();pg.mouse.move(sx(G['x']+300),y0,steps=8);pg.mouse.up();pg.wait_for_timeout(300)
  ck('stage 23: a grab below the clip moves the arrangement, warp stays open',ev("WZ.on")and abs(ev("V.x")-v0)>1)
  r=geo();G=r['G'];pg.mouse.click(sx(G['x']+G['w']+20),r['ry']+(G['y']+G['h']/2)*r['z']);pg.wait_for_timeout(300);ck('stage 23: a click beside the clip keeps warp open',ev("WZ.on"))
  # stage 22: with slider markers on and the slider closed the button keeps "Hit markers · NN%", unlit
  ev("(()=>{const c=WZ.c;c.warp.on=true;c.warp.pts=warpDefault(c);c.warp.hf=0;c.warp.hfb=[];changed(false)})()");pg.wait_for_timeout(400);ev("wzBarAct('hits')");pg.wait_for_timeout(500);ev("wzHpClose();WZ.bk='';wzBarPaint()")
  h=ev("(()=>{const h=WZ.bar.querySelector('[data-wz=hits]');return JSON.stringify([h.textContent,h.classList.contains('wfxGlow')])})()")
  ck('stage 22: closed slider, markers on: button keeps the %% and is not lit (%s)'%h,json.loads(h)[0].startswith('Hit markers') and not json.loads(h)[1])
  ev("wzBarAct('hits')");ev("wzBarAct('hits')");pg.wait_for_timeout(300);ck('stage 22: press to open, press again = off',ev("WZ.bar.querySelector('[data-wz=hits]').textContent==='Find Hit Markers'"))
  # stage 21: a grid snap lands only on its grid (never on another track's hit between the lines); one panel under the bar
  ck('stage 21: Snap 1/4 puts a marker dragged to 6.02 on 6, 1/16 triplets on 6',ev("(()=>{const c=WZ.c,og=c.start-c.off,o=UI.wzSnap;UI.wzSnap='1';const a=wzSnapB(c,og+6.02,{},og);UI.wzSnap='t16';const b=wzSnapB(c,og+6.04,{},og);UI.wzSnap=o;return Math.abs(a-6)<1e-9&&Math.abs(b-6)<1e-9})()"))
  ev("wfxQAOpen&&wfxQAOpen()");ev("wzHpOpen(WZ.c)");ck('stage 21: opening Sensitivity closes Amount',ev("!(WFX.qa&&!WFX.qa.hidden)&&wfxHpOn()"));ev("wzHpClose()")
  # stage 20: the markers on the clip are exactly the hits at the current sensitivity, both ways, also after the group rebuilt them
  ev("(()=>{const c=WZ.c;c.warp.on=true;c.warp.pts=warpDefault(c);c.warp.hf=0;c.warp.hfb=[];if(wfxHpOn())wzHpClose();changed(false)})()");pg.wait_for_timeout(600)
  ev("wzBarAct('hits')");pg.wait_for_timeout(600);ok20=True;seen=[]
  for v in [100,60,20,5,0,80,10]:
    ev("(()=>{const I=WZ.hp.querySelector('input');I.value=%d;I.dispatchEvent(new Event('input'))})()"%v);pg.wait_for_timeout(400)
    ev("(()=>{const c=WZ.c;c.warp.pts=c.warp.pts.map(q=>({s:q.s,b:q.b,hit:q.hit}))})()")
    n,L=ev("WZ.c.warp.pts.length-2"),ev("(wzSug(WZ.c)||[]).length");seen.append((v,n,L));ok20=ok20 and n==L
  ck('stage 20: markers = hits at each step, up and down, even when the points are rebuilt %s'%seen,ok20)
  ev("wzHpClose()")
  # stage 14: Find Hit Markers while the hits are still being found places them when they arrive; the slider then moves them; the grid follows Snap
  ev("(()=>{const c=WZ.c;c.warp.pts=warpDefault(c);c.warp.hf=0;for(const q of c.warp.pts)delete q.hf;if(wfxHpOn())wzHpClose();changed(false)})()");pg.wait_for_timeout(1200)
  n0=ev("(()=>{const c=WZ.c;window.__O=WRPON.get(c.buf);WRPON.set(c.buf,'p');wzBarAct('hits');return c.warp.pts.length})()")
  ev("warpDone({data:{t:'ons',buf:WZ.c.buf,ons:__O}})");pg.wait_for_timeout(600);n1=ev("WZ.c.warp.pts.length")
  ev("(()=>{const I=WZ.hp.querySelector('input');I.value=90;I.dispatchEvent(new Event('input'))})()");pg.wait_for_timeout(500);n2=ev("WZ.c.warp.pts.length")
  ck('stage 14: hits still being found, then placed on arrival and following the slider (%s, %s, %s)'%(n0,n1,n2),n0==2 and n1>2 and n2>n1)
  ck('stage 14: grid step follows Snap (1/16 = .25, Free = none)',ev("(()=>{const o=UI.wzSnap,c=WZ.c,q=c.warp.qg;c.warp.qg=0;UI.wzSnap='0.25';const a=wfxGridStep(c);UI.wzSnap='free';const b=wfxGridStep(c);UI.wzSnap=o;c.warp.qg=q;return a===.25&&b===0})()"))
  ev("wzHpClose()")
  # stage 13: Quantize setting with Amount
  ev("closeMenu();(()=>{const c=WZ.c;c.warp.mode='beats';c.warp.pts=warpDefault(c);c.warp.hs=.5;delete c.warp.qg;delete c.warp.qa;delete c.warp.qo;WZ.sgK='';changed(false);WZ.bk='';wzBarPaint()})()");pg.wait_for_timeout(200)
  ev("wzBarAct('hits')");pg.wait_for_timeout(200);ev("wzHpClose()");p0=geo()['pts']
  pg.click('#wzBar [data-wz=q]',force=True);pg.wait_for_timeout(200);pg.click('#ctxm button[data-i="1"]');pg.wait_for_timeout(300);r=geo()
  ck('Quantize 1/4 puts every marker on a beat (%d markers)'%(len(r['pts'])-2),len(r['pts'])>2 and all(abs((r['og']+q['b'])-round(r['og']+q['b']))<1e-6 for q in r['pts']))
  ev("(()=>{const I=WFX.qa.querySelector('input');I.value=50;I.dispatchEvent(new Event('input'))})()");pg.wait_for_timeout(200);r2=geo()
  ck('the Amount slider moves them live (50 %%: %s)'%ev("WZ.bar.querySelector('[data-wz=q]').textContent"),any(abs((r2['og']+q['b'])-round(r2['og']+q['b']))>1e-3 for q in r2['pts']))
  pg.click('#wzBar [data-wz=q]',force=True);pg.wait_for_timeout(200);pg.click('#ctxm button[data-i="0"]');pg.wait_for_timeout(200)
  ck('Quantize Off puts the markers back',geo()['pts']==p0 and ev("WFX.qa.hidden"))
  # stage 24: at the Lightest stop (Extra light, Live mode) the clip menu's Warp row still opens the warp view
  ev("WZ.on&&wzLeave();window.__pm=UI.pm;UI.pm={on:true,st:0};pmApply()");pg.wait_for_timeout(300)
  it=json.loads(ev("(()=>{const c=WZ_HOOKS&&S.tracks.flatMap(t=>t.clips).find(q=>q.buf&&!q.notes),r=smhWarpItem(c);return JSON.stringify({l:r.label,sw:!!r.wzSw,lite:document.body.classList.contains('fxmin')})})()"))
  ck('stage 24: Lightest still gives the Warp row with its switch (%s)'%it['l'],it['lite'] and it['sw'] and it['l'].startswith('Warp') and it['l']!='Warp off')
  ck('stage 24: and it opens the warp view',ev("(()=>{const c=S.tracks.flatMap(t=>t.clips).find(q=>q.buf&&!q.notes);smhWarpItem(c).act();return WZ.on&&WZ.c===c})()"))
  ev("wzLeave();UI.pm=__pm;pmApply()");pg.wait_for_timeout(300)
  # stage 25: zoom in the warp view is the picture zoom (time and track height together); the warped track keeps its proportion; leaving gives the height back
  ev("WZ.on&&wzLeave()");pg.wait_for_timeout(300);t0=ev("V.th")
  ev("(()=>{const c=S.tracks.flatMap(t=>t.clips).find(q=>q.buf&&!q.notes);wzEnter(c)})()");pg.wait_for_timeout(900)
  z0=json.loads(ev("JSON.stringify({th:V.th,w:lgzTh(WZ.t),p:V.ppb})"))
  ev("zoomAround(.8,.8,V.x+arrW*.5/V.ppb,(V.y+laneH/2)/V.th)");pg.wait_for_timeout(200)
  z1=json.loads(ev("JSON.stringify({th:V.th,w:lgzTh(WZ.t),p:V.ppb,on:WZ.on})"))
  ck('stage 25: zooming out in warp shrinks time and height together (%s -> %s)'%(z0,z1),z1['on'] and z1['p']<z0['p'] and z1['th']<z0['th'] and abs(z1['w']/z1['th']-z0['w']/z0['th'])<.1)
  ev("wzLeave()");pg.wait_for_timeout(300);ck('stage 25: leaving gives back the track height',abs(ev("V.th")-t0)<.5)
  ck('no page errors',not pg.errs)
  if pg.errs:print(pg.errs[:3])
  b.close()
srv.terminate()
print('FAILED: '+', '.join(fails) if fails else 'all passed');sys.exit(1 if fails else 0)
