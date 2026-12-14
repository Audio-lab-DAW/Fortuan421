# for: task CLG
# Where it clipped (Ilja, 14 Dec 2026): python3 tools/ui-tests/taskCLG.py index.html [shot.png]
# 1. a loud track played for a few seconds logs clip events (merged, with a hit count) and the master waveform bytes (clgRec)
# 2. right-click Mixer > Where it clipped (clfShow) opens #clgPop: red dots grouped per track and bar, one row each
# 3. clicking a row moves the playhead to that bar, selects the track and opens the Mixer with that strip flashing
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/clgt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8823'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8823','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();S.bpm=120;const sr=44100;
 const mk=(a,f)=>{const b=ctx.createBuffer(2,sr*8,sr);for(let ch=0;ch<2;ch++){const d=b.getChannelData(ch);for(let i=0;i<d.length;i++)d[i]=a*Math.sin(i*2*Math.PI*f/sr)}return b};
 const T=[];for(const[nm,a,f,c]of[['Loud bass',1.9,55,'#e8a33d'],['Pad',.2,330,'#5bc0eb'],['Hat',.1,2000,'#9b5de5']]){const t=mkTrack('audio',null,nm,c);t.clips=[mkClip({start:0,len:16,name:nm,buf:addBuf(mk(a,f)),dur:8,gain:0,fi:0,fo:0})];T.push(t)}
 S.tracks=T;changed(false);layoutRows();renderHeaders();dirty=true;await sl(1500);pos=0;start();await sl(4500);stop();await sl(300);
 const L=NI_clipLog();return JSON.stringify({n:L.length,hits:L.reduce((a,e)=>a+(e.n||0),0),srcs:[...new Set(L.map(e=>e.src==='master'?'master':trkById(e.src).name))],wv:CLG.wv?Array.from(CLG.wv.slice(0,40)).filter(v=>v>0).length:0})})()"""
INJ=r"""(()=>{const pj=PJ&&PJ.cur,id=S.tracks[0].id,id2=S.tracks[2].id;NI.clips.log=NI.clips.log.filter(e=>e.proj!==pj);
 const add=(src,t,db,n)=>NI.clips.log.push({id:++NI.clips.n,src,t,lb:t,db,lim:false,sat:false,w:0,at:Date.now(),proj:pj,n});
 add(id,1.5,2.1,3);add(id,2.5,1.2,2);add(id,9,0.4,1);add('master',9.2,0.8,4);add(id2,13,0.3,1);
 clfShow(document.getElementById('mBtn'));const W=document.getElementById('clgPop');return JSON.stringify({open:!!W&&!W.hidden,groups:CLG.G.length,rows:W.querySelectorAll('.clgr').length,sum:W.querySelector('.clgsum').textContent})})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':1000}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8823/index.html');pg.wait_for_timeout(9000)
  r1=json.loads(pg.evaluate("c=>__E(c)",SET))
  r2=json.loads(pg.evaluate("c=>__E(c)",INJ));pg.wait_for_timeout(600)
  if shot:
    bx=pg.locator('#clgPop').bounding_box();pg.mouse.move(bx['x']+bx['width']*.5,bx['y']+bx['height']*.5);pg.screenshot(path=shot,clip={'x':bx['x']-20,'y':bx['y']-20,'width':bx['width']+40,'height':bx['height']+40})
  pg.locator('#clgPop .clgr').nth(1).click();pg.wait_for_timeout(700)
  r3=json.loads(pg.evaluate("c=>__E(c)","""JSON.stringify({pos,sel:selT===S.tracks[0].id,mix:!document.getElementById('mixWin').hidden,hit:!!document.querySelector('#mixWin .mx.clgHit'),on:document.querySelectorAll('#clgPop .clgr.on').length,still:!document.getElementById('clgPop').hidden})"""))
  if shot:pg.screenshot(path=shot.replace('.png','-after.png'))
  pg.evaluate("c=>__E(c)","UI.clgX=false;CLG.close();clfShow(document.getElementById('mBtn'))");pg.wait_for_timeout(300)
  r4=pg.evaluate("c=>__E(c)","!!document.getElementById('niClip')&&!document.getElementById('niClip').hidden")
  b.close()
srv.kill()
print(json.dumps({'play':r1,'open':r2,'go':r3,'off':r4}),errs[:3])
ok=not errs and r2['open'] and r2['groups']==4 and r2['rows']==4 and r3['pos']==8 and r3['sel'] and r3['mix'] and r3['on']==1 and r3['still'] and r4
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
