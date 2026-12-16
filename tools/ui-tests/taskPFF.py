# for: task PFF
# Fold fits every used row in view (PIC clip + window), refits on note change (Ilja 16 Dec 2026): python3 tools/ui-tests/taskPIC1.py index.html [shot.png]
# double-click a MIDI clip = piano roll on the clip's row (fills width + height), notes line up with the arrangement,
# zoom / scroll keep it open, click another MIDI clip switches, Shift-click = ghost, Window <-> Back to clip, X restores the view
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/pfft/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8858'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8858','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const A=mkTrack('inst','keys','Keys'),B=mkTrack('inst','keys','Lead'),C=mkTrack('inst','keys','Pad');S.tracks=[A,B,C];
 const ca=mkClip({start:8,len:8,name:'k',notes:[0,2,4,6].map(s=>({p:60+s,s,l:1,v:.8}))}),cb=mkClip({start:8,len:8,name:'l',notes:[1,3,5].map(s=>({p:72,s,l:1,v:.8}))}),cc=mkClip({start:24,len:4,name:'p',notes:[{p:48,s:0,l:2,v:.8}]});
 A.clips.push(ca);B.clips.push(cb);C.clips.push(cc);const sr=44100,n=sr*8,ab=ctx.createBuffer(2,n,sr);for(let k=0;k<16;k++){const L=ab.getChannelData(0);for(let i=0;i<2000;i++)L[k*sr/2+i]=Math.sin(i*.1)*Math.exp(-i/400)}const D=mkTrack('audio',null,'Drums');S.tracks.push(D);const cd=mkClip({start:8,len:16,off:0,name:'Drums',buf:addBuf(ab),dur:8});D.clips.push(cd);window.__d=cd;window.__a=ca;window.__b=cb;window.__cc=cc;UI.prHost='clip';V.x=0;V.ppb=20;V.th=90;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8858/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev("(()=>{try{document.querySelectorAll('#splash,.ws,#ws').forEach(e=>e.remove())}catch(e){}})()")
  ev(SET);pg.wait_for_timeout(600)
  def fits(tag):
    pg.wait_for_timeout(400)
    r=ev("(()=>{const o=prClip(),c=o.c,gh=prc.clientHeight-VELH-PRUL,n=PR.fd?PR.fd.p.length:0;return JSON.stringify({U:PRUL,n,rh:PR.rh,y:PR.y,gh,bot:PRUL+n*PR.rh-PR.y,top:PRUL-PR.y,used:new Set(c.notes.map(x=>x.p)).size})})()")
    r=json.loads(r);print(tag,r)
    ck(tag+': all rows in view',r['n']==r['used'] and r['top']>=r['U']-.5 and r['bot']<=r['U']+r['gh']+.5 and r['gh']-r['n']*r['rh']<r['rh']+.5)
  # window mode
  ev("UI.prFold=false;openPR(S.tracks[0],__a)");pg.wait_for_timeout(500)
  ev("picFoldSet(true)");fits('window')
  ev("pushUndo();__a.notes.push({p:40,s:1,l:1,v:.8},{p:90,s:2,l:1,v:.8});changed(false);dirty=true;prDirty=true");fits('window after adding notes')
  ev("closePR()")
  # clip mode
  ev("UI.prFold=false");pg.wait_for_timeout(200)
  q=json.loads(ev("(()=>{const c=__a,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM;return JSON.stringify({x:r.left+(G.x+G.w/2)*z,y:r.top+(G.y+G.h/2)*z})})()"))
  pg.mouse.dblclick(q['x'],q['y']);pg.wait_for_timeout(700)
  ck('clip mode open',ev("PIC.on"))
  ev("picFoldSet(true)");fits('clip')
  ev("pushUndo();__a.notes.push({p:20,s:3,l:1,v:.8});changed(false);dirty=true;prDirty=true");fits('clip after adding a note')
  ev("picFoldSet(false)");pg.wait_for_timeout(300)
  ck('unfold restores rows',ev("!PR.fd"))
  ck('no page errors',not errs)
  if errs:print(errs)
  b.close()
srv.terminate()
sys.exit(1 if fails else 0)
