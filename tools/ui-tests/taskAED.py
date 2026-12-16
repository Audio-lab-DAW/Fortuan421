# for: task AED
# Audio clip edit view (Ilja 16 Dec 2026): python3 tools/ui-tests/taskAED.py index.html [shot.png]
# double-click an audio clip = it zooms in (fills width + height), a bar floats under it with the existing commands; zoom keeps it open
# and never opens the Overview; click another audio clip switches; Warp opens the warp view (this closes); Escape / X restore the view
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/aedt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8871'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8871','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,mk=()=>{const n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let k=0;k<16;k++){const L=ab.getChannelData(0),R=ab.getChannelData(1);for(let i=0;i<2000;i++){L[k*sr/2+i]=.5*Math.sin(i*.1)*Math.exp(-i/400);R[k*sr/2+i]=L[k*sr/2+i]}}return addBuf(ab)};
 const K=mkTrack('inst','keys','Keys'),A=mkTrack('audio',null,'Drums'),B=mkTrack('audio',null,'Perc');S.tracks=[K,A,B];
 const ck=mkClip({start:8,len:8,name:'k',notes:[{p:60,s:0,l:1,v:.8}]}),ca=mkClip({start:8,len:16,off:0,name:'Drums',buf:mk(),dur:8}),cb=mkClip({start:28,len:8,off:0,name:'Perc',buf:mk(),dur:8});
 K.clips.push(ck);A.clips.push(ca);B.clips.push(cb);window.__k=ck;window.__a=ca;window.__b=cb;S.loop=false;S.loopRange=null;V.x=0;V.ppb=20;V.th=90;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8871/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(600)
  v0=ev("[V.x,V.ppb,V.y,V.th]")
  def clipxy(cn):
    return json.loads(ev("(()=>{const c=%s,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+(Math.max(G.x,X0)+Math.min(G.x+G.w,X0+arrW))/2*z,y:r.top+(G.y+G.h*.6)*z})})()"%cn))
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(700)
  st=ev("AED_HOOKS.state()");print(st)
  ck('double-click an audio clip opens the edit view',st['on'] and st['cid']==ev('__a.id'))
  ck('the clip fills most of the width',.65<ev('__a.len*V.ppb/arrW')<.9)
  ck('its track fills most of the height',ev('lgzTh(1)>=Math.max(140,(laneH-2*V.th-AEDBAR)*.8)-1'))
  ck('loop follows the clip',ev('S.loop&&S.loopRange.a===__a.start&&S.loopRange.b===__a.start+__a.len'))
  ck('warp and the clip piano roll are closed',ev("!WZ.on&&!PIC.on"))
  bar=json.loads(ev("(()=>{const b=document.getElementById('aedBar'),r=b.getBoundingClientRect(),G=clipGeom(1,__a),ar=arr.getBoundingClientRect();return JSON.stringify({hid:b.hidden,t:r.top,cb:ar.top+(G.y+G.h)*ZOOM,ct:ar.top+G.y*ZOOM,btn:[...b.querySelectorAll('button')].map(x=>x.textContent)})})()"))
  print(bar)
  ck('bar floats right under (or above) the clip',not bar['hid'] and (0<=bar['t']-bar['cb']<14 or bar['t']<bar['ct']))
  ck('bar has every button',bar['btn']==['Split into stems','Convert to MIDI','Slice','Find similar samples','Edit audio ▾','Bounce in place','Normalize','Reverse','Warp','✕'])
  if shot: pg.screenshot(path=shot)
  # Edit audio drop-down = the clip menu's Edit audio items
  pg.click('#aedBar [data-aed=edit]');pg.wait_for_timeout(300)
  m=ev("(()=>{const K=AED_HOOKS.editKids(S.tracks[1],__a).filter(o=>o.label).map(o=>o.label),shown=[...ctxm.querySelectorAll('*')].map(e=>e.textContent);return [!ctxm.hidden,K,K.every(l=>ctxm.textContent.includes(l))]})()")
  print(m);ck('Edit audio opens the same items as the clip menu',m[0] and len(m[1])>=4 and m[2] and 'Strip silence…' in m[1])
  pg.keyboard.press('Escape');pg.wait_for_timeout(200)
  ck('Escape with a menu open closes only the menu',ev("AED.on&&ctxm.hidden"))
  # Normalize / Reverse run the existing commands (one undo step each)
  g0=ev('__a.gain||0');pg.click('#aedBar [data-aed=norm]');pg.wait_for_timeout(200)
  ck('Normalize sets the clip gain (peak to -1 dBFS) %s -> %s'%(g0,ev('__a.gain')),3<ev('__a.gain')<7.5)
  b0=ev('__a.buf');pg.click('#aedBar [data-aed=rev]');pg.wait_for_timeout(300)
  ck('Reverse runs (clip still open)',ev('AED.on&&AED.c===__a'))
  # Bounce in place twice from the bar: the view follows the new clip and every bounce has sound (Ilja 16 Dec 04:07: the second one was silent)
  pk="(c=>{const B=BUFS.get(c.buf);if(!B)return 0;const d=B.buf.getChannelData(0);let m=0;for(let i=0;i<d.length;i++)m=Math.max(m,Math.abs(d[i]));return m})"
  n0=ev('S.tracks.length')
  for i in range(2):
    pg.click('#aedBar [data-aed=bounce]');pg.wait_for_timeout(5000)
  r=ev("[S.tracks.length,AED.on,AED.t&&AED.t.name,S.tracks.filter(t=>/bounced/.test(t.name)).map(t=>(%s)(t.clips[0]))]"%pk);print(r)
  ck('two bounces from the bar: two new tracks, both with sound, view on the newest',r[0]==n0+2 and r[1] and 'bounced' in r[2] and len(r[3])==2 and min(r[3])>.05)
  ev("(()=>{S.tracks=S.tracks.filter(t=>!/bounced/.test(t.name));for(const t of S.tracks)for(const c of t.clips)c.mute=false;aedEnter(S.tracks[1],__a);dirty=true})()");pg.wait_for_timeout(400)
  # AED 3: dragging the clip gain square shows the detailed wave (no loudness body), normal again after
  gw=ev("""(()=>{const seen=[],_b=dsBandCols;dsBandCols=function(g,c,f,A,x,y,w,h,ga,xm,R){seen.push(!!R);return _b.apply(this,arguments)};const cv=document.createElement('canvas'),g=cv.getContext('2d'),G=clipGeom(1,__a);
    try{dsWaveDraw(g,__a,G,2000,'#888');const n0=seen.splice(0);ad={k:'gain',c:__a,t:S.tracks[1]};dsWaveDraw(g,__a,G,2000,'#888');const n1=seen.splice(0);ad=null;dsWaveDraw(g,__a,G,2000,'#888');const n2=seen.splice(0);return [n0,n1,n2]}finally{dsBandCols=_b;ad=null}})()""")
  print(gw);ck('gain drag = detailed wave, release = loudness wave',all(gw[0]) and gw[1] and not any(gw[1]) and all(gw[2]))
  # zoom: ctrl+wheel keeps it open, keeps proportion, never the overview even far out
  r0=ev('lgzTh(1)/V.th');c=clipxy('__a');pg.mouse.move(c['x'],c['y'])
  for i in range(30):
    pg.keyboard.down('Control');pg.mouse.wheel(0,240);pg.keyboard.up('Control');pg.wait_for_timeout(40)
  pg.wait_for_timeout(500)
  ck('zooming far out keeps it open, no Overview',ev('AED.on&&!OVW.on'))
  ck('zoom out is held near the fit (%s px/beat)'%ev('V.ppb'),ev('V.ppb>=arrW*.92/__a.len*.2'))
  ck('the track keeps its proportion %s -> %s'%(r0,ev('lgzTh(1)/V.th')),abs(ev('lgzTh(1)/V.th')-r0)<.05)
  for i in range(6):
    pg.keyboard.down('Control');pg.mouse.wheel(0,-240);pg.keyboard.up('Control');pg.wait_for_timeout(40)
  pg.wait_for_timeout(300);ck('zoom in still open',ev('AED.on'))
  # empty-space click and a drag do not close it
  ev("(()=>{AED.c&&aedFit();dirty=true})()");pg.wait_for_timeout(300)
  e0=ev("(()=>{const r=arr.getBoundingClientRect();return [r.left+(X0+5)*ZOOM,r.top+(AY+laneH-6)*ZOOM]})()");pg.mouse.click(e0[0],e0[1]);pg.wait_for_timeout(200)
  ck('a click on empty space keeps it open',ev('AED.on'))
  # click another audio clip = switch
  ev("(()=>{V.x=__b.start-2;V.y=Math.max(0,TRY[2]-60);dirty=true})()");pg.wait_for_timeout(300)
  q=clipxy('__b');pg.mouse.click(q['x'],q['y']);pg.wait_for_timeout(500)
  ck('click another audio clip edits that one',ev('AED.on&&AED.c===__b&&S.loopRange.a===__b.start'))
  print(ev('[lgzTh(1),lgzTh(2),V.th,UI.lgz,selT,S.tracks[1].id]'));ck('the first track is back to normal height, the new one grown',ev('lgzTh(1)===V.th&&lgzTh(2)>V.th'))
  # Warp = the normal warp view on this clip
  pg.click('#aedBar [data-aed=warp]');pg.wait_for_timeout(700)
  ck('Warp opens the normal warp view, this closes',ev('WZ.on&&WZ.c===__b&&!AED.on&&document.getElementById("aedBar").hidden'))
  ev("WZ_HOOKS.leave()");pg.wait_for_timeout(500)
  ck('view after warp closes is the one from before the edit view %s'%ev('[V.x,V.ppb,V.y]'),abs(ev('V.ppb')-v0[1])<1e-6)
  # Escape leaves and restores
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(600);ck('opens again',ev('AED.on'))
  pg.keyboard.press('Escape');pg.wait_for_timeout(400)
  ck('Escape leaves, view + loop restored',ev('!AED.on&&Math.abs(V.ppb-%f)<1e-6&&V.th===%f&&!S.loop&&lgzTh(1)===V.th'%(v0[1],v0[3])))
  # MIDI clip double-click still opens the piano roll; while the audio view is open a MIDI double-click closes it
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(600)
  ev("openPR(S.tracks[0],__k)");pg.wait_for_timeout(500)
  ck('opening the clip piano roll closes the audio edit view',ev('!AED.on&&PR.open'))
  ev("closePR()");pg.wait_for_timeout(300)
  q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(600)
  pg.click('#aedBar [data-aed=x]');pg.wait_for_timeout(300);ck('✕ leaves',ev('!AED.on'))
  ev("UI.aedX=false");q=clipxy('__a');pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(400);ck('off switch UI.aedX=false',ev('!AED.on'));ev("delete UI.aedX")
  ck('no page errors %s'%errs,not errs)
  b.close()
srv.terminate()
print('FAILS:',fails) if fails else print('all ok')
sys.exit(1 if fails else 0)
