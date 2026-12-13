# for: task CDV
# Clip devices core + Audio Clip device (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCDV.py index.html [shot.png]
# 1. selecting an audio clip shows the Audio Clip device in the dock (Clip | Track switch); Track goes back
# 2. Transpose +7 st renders once: 440 Hz -> about 659 Hz, same length; untouched clip = the plain buffer (sample-identical)
# 3. Reverse / Polarity / Mono / Swap render correctly; 421Thalamus's scene gets the rendered copy (new buffer key)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cdv/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8796'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8796','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*2,ab=ctx.createBuffer(2,n,sr);
 const L=ab.getChannelData(0),R=ab.getChannelData(1);for(let i=0;i<n;i++){L[i]=.5*Math.sin(2*Math.PI*440*i/sr)*(i/n);R[i]=.25*Math.sin(2*Math.PI*330*i/sr)}
 const id=addBuf(ab);const A=mkTrack('audio',null,'Vox','#5a8ad0');S.tracks=[A];S.bpm=120;
 const c={id:'a1',start:0,len:4,off:0,buf:id,dur:2,name:'Tone'};A.clips=[c];selT=A.id;changed(false);
 const R0={};const base=srcView(c).buf;R0.plain=base===BUFS.get(id).buf;
 selC='a1';cdvSelCheck();await sl(300);R0.dock=!!fxin.querySelector('.cdvdev');R0.title=$('#fxTitle').textContent.slice(0,60);
 const zc=b=>{const x=b.getChannelData(0);let z=0;for(let i=sr/2;i<sr*1.5;i++)if(x[i-1]<0&&x[i]>=0)z++;return z};
 const wait=async()=>{for(let k=0;k<100;k++){const v=srcView(c);if(!cdvBusy(c)&&v.buf!==base&&!CDV.pend.size)return v;await sl(100)}return srcView(c)};
 c.cd={st:7};changed(false);srcView(c);let v=await wait();R0.st7={hz:zc(v.buf),want:659.3,len:v.buf.length===n,full:v.full,wse:cdvWse()};
 UI.cdvWse=false;CDV.buf.clear();CDV.last.clear();if(CDV.w){CDV.w.terminate();CDV.w=null}srcView(c);v=await wait();R0.st7wsola={hz:zc(v.buf)};UI.cdvWse=true;if(CDV.w){CDV.w.terminate();CDV.w=null}
 c.cd={rev:true};changed(false);srcView(c);v=await wait();const x=v.buf.getChannelData(0);R0.rev={endLoud:Math.abs(x[100])>Math.abs(x[n-100])||Math.abs(x[200])>.3, a:+x[100].toFixed(3),b:+x[n-100].toFixed(3)};
 c.cd={pol:true,swap:true};changed(false);srcView(c);v=await wait();R0.polswap={L:+v.buf.getChannelData(0)[1000].toFixed(4),want:+(-R[1000]).toFixed(4)};
 c.cd={mono:true};changed(false);srcView(c);v=await wait();R0.mono={eq:v.buf.getChannelData(0)[5000]===v.buf.getChannelData(1)[5000]};
 c.cd={st:12};changed(false);srcView(c);v=await wait();const sc=nbScene();const node=sc.scene.nodes.find(q=>q.aclips&&q.aclips.length);R0.native={key:node&&node.aclips[0].key,sameAsRender:node&&node.aclips[0].key===nbKey(v.buf),hasBuf:sc.bufs.some(b=>b.key===nbKey(v.buf))};
 c.cd={};changed(false);R0.cleared=srcView(c).buf===base;
 c.cd={st:3,rev:true};changed(false);srcView(c);await wait();cdvRender(A,c);await sl(200);
 UI.cdvDock='track';renderFx();R0.trackBack=!fxin.querySelector('.cdvdev')&&!!$('#fxTitle .cdvsw');UI.cdvDock='clip';renderFx();R0.clipAgain=!!fxin.querySelector('.cdvdev');
 return JSON.stringify(R0)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8796/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  if shot:
    el=pg.query_selector('#fxin .cdvdev')
    if el:
      bb=el.bounding_box();pg.screenshot(path=shot,clip={'x':max(0,bb['x']-10),'y':max(0,bb['y']-40),'width':min(1480,bb['width']+20),'height':bb['height']+50})
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
ok=r['plain'] and r['dock'] and abs(r['st7']['hz']-659)<12 and r['st7']['len'] and abs(r['st7wsola']['hz']-659)<15 and r['rev']['endLoud'] and abs(r['polswap']['L']-r['polswap']['want'])<2e-4 and r['mono']['eq'] and r['native']['sameAsRender'] and r['cleared'] and r['trackBack'] and r['clipAgain'] and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
