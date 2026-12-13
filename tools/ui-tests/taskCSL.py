# for: task CSL
# Slice & Rearrange clip device (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCSL.py index.html [shot.png]
# 1. a fresh audio clip shows the device switched off; "Slice it" switches it on
# 2. four equal slices of four tones played backwards render 550/440/330/220 Hz in order, same length; plain order = the plain buffer
# 3. Mute silences a pad, Pitch +12 doubles a pad's tone, x2 restarts a ramp halfway; 421Thalamus gets the rendered copy
# 4. "To drum pads / Sampler" fills the Slice window with these slices and the Sampler clip plays the pads' order
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/csl/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8801'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8801','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*2,q=n/4,ab=ctx.createBuffer(2,n,sr),F=[220,330,440,550];
 for(let ch=0;ch<2;ch++){const x=ab.getChannelData(ch);for(let i=0;i<n;i++){const k=Math.floor(i/q),u=(i%q)/q;x[i]=.5*Math.sin(2*Math.PI*F[k]*i/sr)*(k===0?u:1)}}
 const id=addBuf(ab);const A=mkTrack('audio',null,'Loop','#d0905a');S.tracks=[A];S.bpm=120;
 const c={id:'a1',start:0,len:4,off:0,buf:id,dur:2,name:'Tones'};A.clips=[c];selT=A.id;changed(false);const base=srcView(c).buf,R0={};
 selC='a1';cdvSelCheck();await sl(300);R0.offDev=!!fxin.querySelector('.csldev.off [data-csla="on"]');fxin.querySelector('[data-csla="on"]').click();await sl(100);
 R0.on=!!(c.cd&&c.cd.sl&&c.cd.sl.on)&&!!fxin.querySelector('.cslcv');R0.plainOn=srcView(c).buf===base;
 const zc=(b,k)=>{const x=b.getChannelData(0);let z=0;const a=Math.round(k*q+q*.2),e=Math.round(k*q+q*.8);for(let i=a+1;i<e;i++)if(x[i-1]<0&&x[i]>=0)z++;return Math.round(z/((e-a)/sr))};
 const rms=(b,a,e)=>{const x=b.getChannelData(0);let s=0;for(let i=a;i<e;i++)s+=x[i]*x[i];return Math.sqrt(s/(e-a))};
 const wait=async()=>{for(let k=0;k<100;k++){const v=srcView(c);if(!cdvBusy(c)&&v.buf!==base&&!CDV.pend.size)return v;await sl(100)}return srcView(c)};
 c.cd.sl.by='equal';c.cd.sl.n=4;c.cd.sl.p=[{i:3},{i:2},{i:1},{i:0}];changed(false);srcView(c);let v=await wait();R0.back={hz:[0,1,2,3].map(k=>zc(v.buf,k)),len:v.buf.length===n};
 c.cd.sl.p=[{i:0,x:2},{i:1,m:true},{i:2,st:12},{i:3}];changed(false);srcView(c);v=await wait();
 R0.fx={ramp:+(rms(v.buf,Math.round(q*.9),Math.round(q*.98))/rms(base,Math.round(q*.9),Math.round(q*.98))).toFixed(2),mute:+rms(v.buf,Math.round(q*1.05),Math.round(q*1.95)).toFixed(4),hz2:zc(v.buf,2),hz3:zc(v.buf,3)};
 const sc=nbScene();const node=sc.scene.nodes.find(z=>z.aclips&&z.aclips.length);R0.native=!!node&&node.aclips[0].key===nbKey(v.buf);
 c.cd.sl.p=[{i:0},{i:1},{i:2},{i:3}];changed(false);R0.ident=srcView(c).buf===base;
 c.cd.sl.p=[{i:2},{i:0},{i:3},{i:1}];changed(false);renderFx();await sl(200);cslToSlicer(A,c);R0.slicer=FTSL.pts.length;const r=ftSlMake('samp',{clip:true});
 R0.notes=r&&r.clip?r.clip.notes.map(z=>z.p-ftSlNote0):null;ftSlClose();
 c.cd.sl.seed=7;cslRand(c.cd.sl,'chaos');const a1=JSON.stringify(c.cd.sl.p);c.cd.sl.p=[{i:2},{i:0},{i:3},{i:1}];c.cd.sl.seed=7;cslRand(c.cd.sl,'chaos');R0.seeded=a1===JSON.stringify(c.cd.sl.p);
 S.tracks=[A];selC='a1';UI.cdvDock='clip';UI.cslTab='pad';renderFx();await sl(300);R0.padTab=!!fxin.querySelector('.csldev [data-cslx="2"]');
 return JSON.stringify(R0)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1600,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8801/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  if shot:
    el=pg.query_selector('#fxin .csldev')
    if el:
      pg.evaluate("()=>{const e=document.querySelector('#fxin .csldev');e.scrollIntoView({inline:'end'})}");pg.wait_for_timeout(200);bb=el.bounding_box();pg.screenshot(path=shot,clip={'x':max(0,bb['x']-10),'y':max(0,bb['y']-10),'width':min(1580,bb['width']+20),'height':bb['height']+20})
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
h=r['back']['hz'];ok=r['offDev'] and r['on'] and r['plainOn'] and all(abs(a-w)<12 for a,w in zip(h,[550,440,330,220])) and r['back']['len'] and r['fx']['ramp']<.75 and r['fx']['mute']<.002 and abs(r['fx']['hz2']-880)<20 and abs(r['fx']['hz3']-550)<12 and r['native'] and r['ident'] and r['slicer']==4 and r['notes']==[2,0,3,1] and r['seeded'] and r['padTab'] and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
