# for: task CDS
# S-shaped fades + warp markers in the Audio Clip device picture (15 Dec 2026): python3 tools/ui-tests/taskCDS.py index.html [shot.png]
# (levels include the track's centre pan law, so the test compares S against straight)
# 1. Fades tab has 4 shapes; S sets c.fis, Straight clears it; the web player's fade follows the S curve (OfflineAudioContext + clipChain)
# 2. 421Thalamus's scene gets "si"/"so"; the picture repaints for S
# 3. Warp tab: yellow markers + read-outs; drag moves a marker, right-click removes it, double-click adds one
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cds/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8812'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8812','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*4,ab=ctx.createBuffer(2,n,sr);
 const L=ab.getChannelData(0),R=ab.getChannelData(1);for(let i=0;i<n;i++){const v=(i%11025)<600?.8*Math.sin(i*.3):.05*Math.sin(2*Math.PI*220*i/sr);L[i]=v;R[i]=v}
 const id=addBuf(ab);const A=mkTrack('audio',null,'Drums','#d0a05a');S.tracks=[A];S.bpm=120;
 const c={id:'a1',start:0,len:8,off:0,buf:id,dur:4,name:'Loop',fi:2,fo:2};A.clips=[c];selT=A.id;changed(false);
 const R0={};selC='a1';cdvSelCheck();await sl(300);UI.cdvTab='fades';renderFx();await sl(100);
 R0.shapes=fxin.querySelectorAll('[data-cdvfi]').length;
 const px=()=>{const cv=fxin.querySelector('.cdvcv');return cv.toDataURL().length+':'+cv.getContext('2d').getImageData(0,0,cv.width,cv.height).data.reduce((a,v,i)=>(a+v*(i%97))%1e9,0)};
 const p0=px();fxin.querySelector('[data-cdvfi="s"]').click();await sl(100);R0.fis=c.fis;R0.sOn=fxin.querySelector('[data-cdvfi="s"]').classList.contains('on');R0.repaint=px()!==p0;
 const lvl=async()=>{const ox=new OfflineAudioContext(1,sr*4,sr),src=ox.createConstantSource();const ch=clipChain(ox,c,0,0,ox.destination,.5);src.connect(ch.in);src.start(0);const b=await ox.startRendering();const d=b.getChannelData(0);return [d[Math.round(sr*.1)],d[Math.round(sr*.5)],d[Math.round(sr*.9)]].map(v=>+v.toFixed(3))};
 R0.webS=await lvl();const sc=nbScene();const nd=sc.scene.nodes.find(q=>q.aclips&&q.aclips.length);R0.si=nd&&nd.aclips[0].si;R0.so=nd&&nd.aclips[0].so;
 fxin.querySelector('[data-cdvfo="s"]').click();await sl(50);R0.fos=c.fos;R0.so2=nbScene().scene.nodes.find(q=>q.aclips&&q.aclips.length).aclips[0].so;
 fxin.querySelector('[data-cdvfi="0"]').click();await sl(50);R0.cleared=c.fis===undefined&&c.fic===0;R0.webLin=await lvl();
 c.fi=0;c.fo=0;delete c.fos;c.warp={on:true,pts:[{s:0,b:0},{s:1,b:2},{s:4,b:8}]};changed(false);UI.cdvTab='warp';renderFx();await sl(300);
 for(let k=0;k<40&&!Array.isArray(WRPON.get(c.buf));k++)await sl(100);renderFx();await sl(100);
 R0.readout=[...fxin.querySelectorAll('.cdvro')].map(e=>e.textContent).join(' / ');R0.hits=Array.isArray(WRPON.get(c.buf))?WRPON.get(c.buf).length:-1;
 const cv=fxin.querySelector('.cdvcv'),ww=cv.clientWidth-CDVP.l-CDVP.r,mx=CDVP.l+2/8*ww;const g=cv.getContext('2d'),dpr=cv.width/cv.clientWidth;
 const pxl=g.getImageData(Math.round((mx+.5)*dpr),Math.round((CDVP.t+40)*dpr),1,1).data;R0.yellow=[pxl[0],pxl[1],pxl[2]];
 return JSON.stringify(R0)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8812/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  cvb=pg.query_selector('#fxin .cdvcv').bounding_box()
  geo=pg.evaluate("c=>__E(c)","(()=>{const cv=fxin.querySelector('.cdvcv');return {l:CDVP.l,ww:cv.clientWidth-CDVP.l-CDVP.r,t:CDVP.t}})()")
  X=lambda b:cvb['x']+geo['l']+b/8*geo['ww'];Y=cvb['y']+geo['t']+40
  if shot:
    el=pg.query_selector('#fxin .cdvdev');bb=el.bounding_box();pg.screenshot(path=shot,clip={'x':max(0,bb['x']-10),'y':max(0,bb['y']-40),'width':min(1480,bb['width']+20),'height':bb['height']+50})
  pg.mouse.move(X(2),Y);pg.mouse.down();pg.mouse.move(X(2.6),Y,steps=4);pg.mouse.move(X(3),Y,steps=4);pg.mouse.up();pg.wait_for_timeout(200)
  r['afterDrag']=pg.evaluate("c=>__E(c)","JSON.stringify(findClip('a1').c.warp.pts.map(q=>+q.b.toFixed(3)))")
  b3=json.loads(r['afterDrag'])[1]
  pg.mouse.click(X(b3),Y,button='right');pg.wait_for_timeout(200)
  r['afterRemove']=pg.evaluate("c=>__E(c)","findClip('a1').c.warp.pts.length")
  pg.mouse.dblclick(X(4.03),Y);pg.wait_for_timeout(200)
  r['afterAdd']=pg.evaluate("c=>__E(c)","JSON.stringify(findClip('a1').c.warp.pts.map(q=>[+q.s.toFixed(3),+q.b.toFixed(3),q.hit||0]))")
  r['undoOk']=pg.evaluate("c=>__E(c)","(()=>{undo();return findClip('a1').c.warp.pts.length})()")
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
ws,wl=r['webS'],r['webLin']
ok=(r['shapes']==4 and r['fis']==1 and r['sOn'] and r['repaint'] and r['si']==1 and r['fos']==1 and r['so2']==1 and r['cleared']
  and ws[0]<wl[0]*.5 and abs(ws[1]-wl[1])<.02 and ws[2]>wl[2] and abs(wl[0]/wl[1]-.2)<.03
  and '1 marker' in r['readout'] and r['hits']>0 and r['yellow'][0]>200 and r['yellow'][1]>170 and r['yellow'][2]<140
  and 2.8<json.loads(r['afterDrag'])[1]<=3.01 and r['afterRemove']==2 and len(json.loads(r['afterAdd']))==3 and r['undoOk']==2 and not errs)
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
