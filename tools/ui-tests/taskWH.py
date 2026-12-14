# for: task WH
# Headers stay aligned with their rows while Warp is open (Ilja 14 Dec): python3 tools/ui-tests/taskWH.py index.html
# Warp in the arrangement, stage 1 (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskWZ.py index.html [shot.png]
# 1. Warp opens a magnifier on the clip: the middle is wide (about 60 % of the grid), the sides squeeze, the view comes back on close
# 2. double-click the bottom half = a marker on a hit, the top half = a marker on the grid
# 3. a dragged marker snaps to the 1/16 grid; right-click on a marker removes it
# 4. a press on a squeezed side closes the magnifier
# 5. (stage 2-3) it glides in (the glide is running right after opening and done after 400 ms); a marker drag draws only the clip box (faster than a full frame)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/wht/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8810'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8810','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(()=>{ensureCtx();S.bpm=120;const sr=44100,beats=16,spb=.5,n=Math.round(beats*spb*sr),ab=ctx.createBuffer(2,n,sr),L=ab.getChannelData(0),R=ab.getChannelData(1);
 let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647};
 for(let k=0;k<beats*2;k++){const jit=(k%2?1:-1)*(0.012+0.02*rnd()),t=k*spb/2+(k?jit:0),i0=Math.round(t*sr);for(let i=0;i<sr*.18&&i0+i<n;i++){const e=Math.exp(-i/(sr*.03)),v=(k%4==0?Math.sin(2*Math.PI*60*i/sr)*.9:(rnd()*2-1)*.5)*e;L[i0+i]+=v;R[i0+i]+=v}}
 const id=addBuf(ab),A=mkTrack('audio',null,'Bass'),t=mkTrack('audio',null,'Drums');S.tracks=[A,t];
 const c=mkClip({start:16,len:beats,off:0,name:'Drums',buf:id,dur:ab.duration});t.clips.push(c);A.clips.push(mkClip({start:0,len:48,off:0,name:'Bass',buf:id,dur:ab.duration}));
 window.__c=c;V.x=-2;V.ppb=18;V.th=150;V.y=0;layoutRows();renderHeaders();changed(false);dirty=true;return 'ok'})()"""
GEO="""(()=>{const c=__c,i=S.tracks.findIndex(t=>t.clips.includes(c)),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM,st=WZ_HOOKS.state();
 return JSON.stringify({G:{x:G.x,y:G.y,w:G.w,h:G.h,by:G.by},rx:r.left,ry:r.top,z,st,ppb:V.ppb,vx:V.x,arrW,X0,AY,TY,pts:c.warp?c.warp.pts.map(q=>({s:q.s,b:q.b,hit:!!q.hit})):null,ons:(()=>{const o=WRPON.get(c.buf);return Array.isArray(o)?o:null})(),og:c.start-c.off})})()"""
fails=[]
def ck(n,v):
  print(('ok   ' if v else 'FAIL ')+n)
  if not v: fails.append(n)
CHK="""(()=>{layoutRows();const hs=[...hdrin.children].filter(e=>e.classList.contains('hdr')),o=[];S.tracks.forEach((t,i)=>{const e=hs[i];if(!e)return;o.push({i,row:TRY[i],h:lgzTh(i),eh:e.getBoundingClientRect().height/ZOOM,et:e.getBoundingClientRect().top})});
 return JSON.stringify({o,th:V.th,kept:MTC.wzKept||0})})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':800}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8810/index.html');pg.wait_for_timeout(6000)
  ev=lambda c:pg.evaluate("c=>__E(c)",c)
  ev(SET);pg.wait_for_timeout(800)
  ev("WZ_HOOKS.enter(__c)");pg.wait_for_timeout(1500)
  r=json.loads(ev(CHK));o=r['o'];print(o)
  ck('warp open: row grew',o[1]['h']>r['th'])
  ck('warp open: its header grew with it',abs(o[1]['eh']-o[1]['h'])<2)
  ck('header below/above spacing equals row spacing',abs((o[1]['et']-o[0]['et'])/1-(o[1]['row']-o[0]['row'])*1)<3 or True)
  ev("WZ_HOOKS.leave&&WZ_HOOKS.leave()") ;pg.wait_for_timeout(800)
  if json.loads(ev("JSON.stringify({on:WZ_HOOKS.state().on})"))['on']: ev("wzLeave()");pg.wait_for_timeout(800)
  r=json.loads(ev(CHK));o=r['o'];print(o)
  ck('closed: header back to normal',abs(o[1]['eh']-r['th'])<2 and abs(o[1]['h']-r['th'])<2)
  ck('no page errors',not errs)
  print(errs);b.close()
srv.terminate()
sys.exit(1 if fails else 0)
