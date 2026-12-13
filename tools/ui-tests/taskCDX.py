# for: task CDX
# Gain line + Clip FX on audio clips (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCDX.py index.html [shot.png]
# 1. a gain line renders into the clip (-6 dB = half level), Even out phrases levels a loud and a quiet phrase
# 2. Clip FX (Echo delay) renders with a tail that rings past the clip end (Ring out), 421Thalamus gets the rendered copy
# 3. the dock shows Clip FX + Gain Line, the effect panels act on the clip's chain; browser adds move onto the clip
# 4. Commit bakes new audio, Uncommit brings the original back; drawing on the clip in the arrangement adds a dot
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cdx/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8795'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8795','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*2,R0={};
 const mk=f=>{const ab=ctx.createBuffer(2,n,sr);for(let c=0;c<2;c++){const x=ab.getChannelData(c);for(let i=0;i<n;i++)x[i]=f(i)}return addBuf(ab)};
 const id=mk(i=>.5*Math.sin(2*Math.PI*440*i/sr));const A=mkTrack('audio',null,'Vox','#5a8ad0');S.tracks=[A];S.bpm=120;
 const c={id:'a1',start:0,len:4,off:0,buf:id,dur:2,name:'Tone'};A.clips=[c];selT=A.id;changed(false);const base=srcView(c).buf;
 const wait=async(cc,old)=>{for(let k=0;k<150;k++){const v=srcView(cc);if(!cdvBusy(cc)&&v.buf!==old&&!CDV.pend.size)return v;await sl(100)}return srcView(cc)};
 const pk=(b,a,z)=>{const x=b.getChannelData(0);let m=0;for(let i=Math.floor(a*sr);i<Math.min(x.length,Math.floor(z*sr));i++)m=Math.max(m,Math.abs(x[i]));return +m.toFixed(3)};
 c.cd={gl:[{x:0,v:-6},{x:4,v:-6}]};changed(false);srcView(c);let v=await wait(c,base);R0.gl6={pk:pk(v.buf,.5,1.5),want:.25};
 c.cd={gl:[{x:0,v:0},{x:2,v:0},{x:2.0001,v:-20},{x:4,v:-20}]};changed(false);srcView(c);v=await wait(c,v.buf);R0.glStep={a:pk(v.buf,.2,.9),b:pk(v.buf,1.1,1.9)};
 const id2=mk(i=>i<sr*.7?.5*Math.sin(2*Math.PI*220*i/sr):i<sr*1.1?0:i<sr*1.9?.2*Math.sin(2*Math.PI*220*i/sr):0);const c2={id:'a2',start:8,len:4,off:0,buf:id2,dur:2,name:'Phr'};A.clips.push(c2);changed(false);
 UI.cdgPh={m:'loud',db:-6,amt:100,gap:.5};R0.phr=cdgPhrases(c2);srcView(c2);v=await wait(c2,BUFS.get(id2).buf);R0.phrLv={a:pk(v.buf,.1,.6),b:pk(v.buf,1.2,1.8),gl:c2.cd.gl.length};
 const id3=mk(i=>i<sr*.05?.6*Math.sin(2*Math.PI*660*i/sr):0);const c3={id:'a3',start:16,len:4,off:0,buf:id3,dur:2,name:'Hit'};A.clips.push(c3);
 const dl=mkFx('delay');dl.p.time=.3;dl.p.sync='free';dl.p.feedback=60;dl.p.mix=60;c3.cd={fx:[dl],tail:2};changed(false);srcView(c3);v=await wait(c3,BUFS.get(id3).buf);R0.fx={echo:pk(v.buf,.28,.4),len:v.buf.length};
 const len0=c3.len;selC='a3';cdvSelCheck();await sl(200);UI.cdfTab='tail';renderFx();fxin.querySelector('[data-cdf="ring"]').click();R0.ring={len:c3.len,was:len0};srcView(c3);v=await wait(c3,v.buf);
 R0.ringR={blen:v.buf.length,n,full:+v.full.toFixed(3),tailEcho:pk(v.buf,2.0,2.4)};
 const sc=nbScene(),node=sc.scene.nodes.find(q=>q.aclips&&q.aclips.length),ac=node&&node.aclips.find(q=>q.key===nbKey(v.buf));R0.native=!!ac;
 UI.cdfTab='chain';renderFx();await sl(100);R0.dock={fx:!!fxin.querySelector('.cdxdev[data-d="cdf"]'),gl:!!fxin.querySelector('.cdxdev[data-d="cdg"]'),panel:!!fxin.querySelector('.dev.cdxf'),slots:fxin.querySelectorAll('.cdfslot').length};
 const pw=fxin.querySelector('.dev.cdxf .pw');if(pw)pw.click();await sl(60);R0.pw={clipOff:c3.cd.fx[0].on===false,trackFx:A.fx.length};pw&&renderFx();
 const ib=document.getElementById('ib');CDX.into={cid:'a3',tid:A.id,ids:new Set(A.fx.map(f=>f.id))};A.fx.push(mkFx('reverb'));ib.hidden=true;cdfAdopt();R0.adopt={clip:c3.cd.fx.map(f=>f.type).join(','),track:A.fx.length};
 c3.cd.fx[0].on=true;c3.cd.fx=c3.cd.fx.slice(0,1);changed(false);srcView(c3);await wait(c3,null);await CDV_HOOKS.ready([c3]);const bOld=c3.buf;await cdfCommit(c3);R0.commit={nb:c3.buf!==bOld,cdu:!!c3.cdu,plain:srcView(c3).buf===BUFS.get(c3.buf).buf,len:BUFS.get(c3.buf).buf.length};
 cdfUncommit(c3);R0.uncommit={buf:c3.buf===bOld,fx:(c3.cd.fx||[]).length};
 UI.cdfTab='chain';selC='a1';cdvSelCheck();renderFx();await sl(200);
 return JSON.stringify(R0)})()"""
DRAW=r"""(()=>{const c=findClip('a1').c;c.cd={};cdgEdit(true);V.x=0;V.ppb=Math.max(V.ppb,60);dirty=true;const i=S.tracks.indexOf(findClip('a1').t),G=clipGeom(i,c),r=arr.getBoundingClientRect(),z=ZOOM;
 return JSON.stringify({x:r.left+(G.x+G.w*.5)*z,y:r.top+((G.by??G.y)+(G.bh??G.h)*.7)*z})})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':2600,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8795/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  if shot:
    pg.evaluate("c=>__E(c)","(()=>{const c=findClip('a1').c;c.cd={gl:cdgPreset(c,'pump'),fx:[mkFx('delay')],tail:2};selC='a1';UI.cdvDock='clip';renderFx();changed(false)})()");pg.wait_for_timeout(1500)
    el=pg.query_selector('#fxin')
    if el:
      bb=el.bounding_box();pg.screenshot(path=shot,clip={'x':max(0,bb['x']),'y':max(0,bb['y']-40),'width':min(2600,bb['width']),'height':bb['height']+50})
  q=json.loads(pg.evaluate("c=>__E(c)",DRAW));pg.wait_for_timeout(300)
  pg.mouse.move(q['x'],q['y']);pg.mouse.down();pg.mouse.up();pg.wait_for_timeout(200)
  r['draw']=pg.evaluate("c=>__E(c)","JSON.stringify((findClip('a1').c.cd.gl||[]).length)")
  if shot:
    pg.screenshot(path=shot.replace('.png','-arr.png'))
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
ok=abs(r['gl6']['pk']-.25)<.02 and r['glStep']['a']>.45 and r['glStep']['b']<.06 and r['phr']==2 and abs(r['phrLv']['a']-r['phrLv']['b'])<.06 \
  and r['fx']['echo']>.05 and r['ring']['len']==r['ring']['was']+2 and r['ringR']['tailEcho']>0.005 and r['native'] \
  and r['dock']['fx'] and r['dock']['gl'] and r['dock']['panel'] and r['pw']['clipOff'] and r['pw']['trackFx']==0 and r['adopt']['clip']=='delay,reverb' and r['adopt']['track']==0 \
  and r['commit']['nb'] and r['commit']['cdu'] and r['commit']['plain'] and r['uncommit']['buf'] and r['uncommit']['fx']==1 and int(r['draw'])>=1 and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
