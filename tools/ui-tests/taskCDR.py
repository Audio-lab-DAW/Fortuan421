# for: task CDR
# Repair devices + spectral editor on audio clips (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCDR.py index.html [shot.png]
# 1. De-hum takes 50 Hz down >= 20 dB and keeps a 440 Hz tone; Before = the plain audio; De-click removes spikes; De-noise lowers noise
# 2. a spectral Erase box takes its band down >= 25 dB and leaves the audio away from it identical; 421Thalamus gets the rendered copy
# 3. the dock shows the repair devices (before Clip FX) with pictures drawn; Learn noise stores a print
# 4. the spectral view opens in the piano roll window (View Wave | Notes | Spectrum), draws the picture, a mouse box + the pill's Erase makes an edit card, Delete removes it
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cdr/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8807'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8807','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*3,R0={};let seed=7;const rnd=()=>{seed=(seed*16807)%2147483647;return seed/2147483647*2-1};
 const mk=f=>{const ab=ctx.createBuffer(2,n,sr);for(let c=0;c<2;c++){const x=ab.getChannelData(c);for(let i=0;i<n;i++)x[i]=f(i)}return addBuf(ab)};
 const goe=(x,f,a,z)=>{const s0=Math.round(a*sr),s1=Math.round(z*sr);let p=0,q=0;const c=2*Math.cos(2*Math.PI*f/sr);for(let i=s0;i<s1;i++){const s=x[i]+c*p-q;q=p;p=s}return +(10*Math.log10((p*p+q*q-c*p*q)/((s1-s0)**2)+1e-30)).toFixed(1)};
 const pw=(x,a,z)=>{let s=0;const s0=Math.round(a*sr),s1=Math.round(z*sr);for(let i=s0;i<s1;i++)s+=x[i]*x[i];return +(10*Math.log10(s/(s1-s0)+1e-30)).toFixed(1)};
 const wait=async(cc,old)=>{for(let k=0;k<200;k++){const v=srcView(cc);if(!cdvBusy(cc)&&v.buf!==old&&!CDV.pend.size)return v;await sl(100)}return srcView(cc)};
 const A=mkTrack('audio',null,'Vox','#e0a050');S.tracks=[A];S.bpm=120;selT=A.id;
 const id1=mk(i=>.3*Math.sin(2*Math.PI*440*i/sr)+.1*Math.sin(2*Math.PI*50*i/sr));const c={id:'r1',start:0,len:6,off:0,buf:id1,dur:3,name:'Hum'};A.clips=[c];changed(false);const base=BUFS.get(id1).buf;
 c.cd={sp:{rp:{hum:{on:true,p:{f:0,h:4,d:30,w:12}}}}};changed(false);srcView(c);let v=await wait(c,base);const x0=base.getChannelData(0),x1=v.buf.getChannelData(0);
 R0.hum={b50:goe(x0,50,1,2),a50:goe(x1,50,1,2),b440:goe(x0,440,1,2),a440:goe(x1,440,1,2),found:(CDR.info.get('r1')||{}).hum};
 c.cd.sp.rp.hum.ab=1;changed(false);R0.before=srcView(c).buf===base;delete c.cd.sp.rp.hum.ab;changed(false);
 const cl=i=>.3*Math.sin(2*Math.PI*330*i/sr);const id2=mk(i=>cl(i)+([30000,60000,90000].includes(i)?.6:0));const c2={id:'r2',start:8,len:6,off:0,buf:id2,dur:3,name:'Clicks'};A.clips.push(c2);
 c2.cd={sp:{rp:{click:{on:true,p:{s:55,ml:4}}}}};changed(false);srcView(c2);v=await wait(c2,BUFS.get(id2).buf);{const y=v.buf.getChannelData(0);let m=0;for(let i=0;i<n;i++)m=Math.max(m,Math.abs(y[i]-cl(i)));R0.click={dev:+m.toFixed(3),n:(CDR.info.get('r2')||{}).clicks}}
 const nz=new Float32Array(n).map(()=>.05*rnd());const id3=mk(i=>nz[i]*4+(i>sr?.2*Math.sin(2*Math.PI*1000*i/sr):0));const c3={id:'r3',start:16,len:6,off:0,buf:id3,dur:3,name:'Noise'};A.clips.push(c3);const b3=BUFS.get(id3).buf;
 c3.cd={sp:{rp:{noise:{on:true,p:{r:24,s:60,sm:30}}}}};changed(false);srcView(c3);v=await wait(c3,b3);R0.noise={b:pw(b3.getChannelData(0),.05,.95),a:pw(v.buf.getChannelData(0),.05,.95),tb:goe(b3.getChannelData(0),1000,1.5,2.5),ta:goe(v.buf.getChannelData(0),1000,1.5,2.5)};
 const id4=mk(i=>nz[i]*4);const c4={id:'r4',start:24,len:6,off:0,buf:id4,dur:3,name:'Spec'};A.clips.push(c4);const b4=BUFS.get(id4).buf;
 c4.cd={sp:{rp:{},edits:[{id:'e1',on:true,op:'erase',k:'box',t0:2,t1:4,f0:2000,f1:4000}]}};changed(false);srcView(c4);v=await wait(c4,b4);
 {const o=b4.getChannelData(0),y=v.buf.getChannelData(0);let s0=0,s1=0;for(let f=2200;f<=3800;f+=100){s0+=Math.pow(10,goe(o,f,1.2,1.8)/10);s1+=Math.pow(10,goe(y,f,1.2,1.8)/10)}let d=0;for(let i=0;i<sr*.8;i++)d=Math.max(d,Math.abs(o[i]-y[i]));R0.spec={drop:+(10*Math.log10(s0/s1)).toFixed(1),far:d,out:+(goe(o,7000,1.2,1.8)-goe(y,7000,1.2,1.8)).toFixed(1)}}
 const sc=nbScene(),node=sc.scene.nodes.find(q=>q.aclips&&q.aclips.length);R0.native=!!(node&&node.aclips.find(q=>q.key===nbKey(v.buf)));
 R0.order=CDV.stages.filter(s=>['repair','spectral'].includes(s.name)).map(s=>s.name+s.order).join(',');R0.devOrder=CDV.devs.map(d=>d.id).join(',');
 c.cd.sp.rp.click={on:true,p:{s:55,ml:4}};c.cd.sp.rp.noise={on:true,p:{r:12,s:60,sm:30}};c.cd.sp.rp.verb={on:true,p:{a:50,t:1.2,r:12}};c.cd.sp.rp.ess={on:true,p:{f:6000,th:-30,r:8}};changed(false);
 selC='r1';UI.cdvDock='clip';cdvSelCheck();renderFx();for(let k=0;k<60&&!cdrAn(c);k++)await sl(100);await sl(400);cdrPaintAll(true);await sl(300);
 const devs=[...fxin.querySelectorAll('.cdrdev')].map(d=>d.dataset.k),all=[...fxin.querySelectorAll('.dev')].map(d=>d.dataset.d);
 const drawn=[...fxin.querySelectorAll('.cdrcv')].map(cv=>{const g=cv.getContext('2d'),d=g.getImageData(0,0,cv.width,cv.height).data;let k=0;for(let i=3;i<d.length;i+=4)if(d[i])k++;return k>200});
 R0.dock={devs:devs.join(','),add:!!fxin.querySelector('.cdradd'),repBeforeFx:all.indexOf('cdr')>=0&&(all.indexOf('cdf')<0||all.indexOf('cdr')<all.indexOf('cdf')),drawn:drawn.every(Boolean),n:drawn.length};
 for(let k=0;k<60&&!cdrAn(c3);k++)await sl(100);await cdrLearn(c3,'noise');R0.learn={np:((c3.cd.sp.rp.noise.p||{}).np||[]).length,src:(c3.cd.sp.rp.noise.p||{}).nps};
 const b=fxin.querySelector('[data-cdr="add:click"]');R0.addGone=!b;
 c4.cd.sp.edits=[];changed(false);selC='r4';cdvSelCheck();renderFx();cdrOpen('r4');await sl(200);for(let k=0;k<80&&!CDR.spd;k++)await sl(100);R0.win={img:!!CDR.spd,open:!CDR.win.hidden,inPR:$('#pr').classList.contains('cdrsp')&&$('#pr').classList.contains('open')&&!PR.open};
 return JSON.stringify(R0)})()"""
BOX=r"""(()=>{const w=CDR.win,ov=w.querySelector('.cdrov'),r=ov.getBoundingClientRect(),c=findClip('r4').c,M=cdrMap(c),k=r.width/M.W;
 return JSON.stringify({x0:r.left+M.bx(2)*k,x1:r.left+M.bx(4)*k,y0:r.top+M.hy(4000)*k,y1:r.top+M.hy(2000)*k})})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':2400,'height':1100}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8807/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  q=json.loads(pg.evaluate("c=>__E(c)",BOX))
  pg.mouse.move(q['x0'],q['y0']);pg.mouse.down();pg.mouse.move((q['x0']+q['x1'])/2,(q['y0']+q['y1'])/2,steps=4);pg.mouse.move(q['x1'],q['y1'],steps=4);pg.mouse.up();pg.wait_for_timeout(200)
  r['sel']=pg.evaluate("c=>__E(c)","JSON.stringify(CDR.sel&&cdrBB(CDR.sel))")
  er=pg.query_selector('#pr .cdrpill button[data-cdrw="do:erase"]')
  if er: er.click()
  pg.wait_for_timeout(2500)
  r['edit']=json.loads(pg.evaluate("c=>__E(c)","JSON.stringify({n:findClip('r4').c.cd.sp.edits.length,cards:document.querySelectorAll('#pr .cdrcard').length,op:(findClip('r4').c.cd.sp.edits[0]||{}).op,busy:cdvBusy(findClip('r4').c)})"))
  if shot:
    pg.wait_for_timeout(2500);w=pg.query_selector('#pr')
    if w: w.screenshot(path=shot.replace('.png','-spectral.png'))
    pg.evaluate("c=>__E(c)","(()=>{selC='r1';UI.cdvDock='clip';renderFx()})()");pg.wait_for_timeout(1500)
    el=pg.query_selector('#fxin')
    if el:
      bb=el.bounding_box();pg.screenshot(path=shot,clip={'x':max(0,bb['x']),'y':max(0,bb['y']-40),'width':min(2400,bb['width']),'height':bb['height']+50})
  pg.evaluate("c=>__E(c)","(()=>{CDR.selE=0;CDR.win.focus()})()")
  pg.keyboard.press('Delete');pg.wait_for_timeout(200)
  r['del']=pg.evaluate("c=>__E(c)","findClip('r4').c.cd.sp.edits.length+':'+(findClip('r4')?1:0)")
  r['view']=pg.evaluate("c=>__E(c)","(()=>{document.querySelector('#pr [data-cdrw=\"v:wave\"]').click();const w=CDR.view;document.querySelector('#pr [data-cdrw=\"v:spec\"]').click();closePR();return w+':'+CDR.view+':'+$('#pr').classList.contains('cdrsp')+':'+CDR.win.hidden})()")
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
H=r['hum'];N=r['noise']
ok=H['b50']-H['a50']>=20 and abs(H['b440']-H['a440'])<1 and H['found']==50 and r['before'] and r['click']['dev']<.06 and r['click']['n']==3 \
  and N['b']-N['a']>=8 and abs(N['tb']-N['ta'])<1.5 and r['spec']['drop']>=25 and r['spec']['far']==0 and abs(r['spec']['out'])<1 and r['native'] \
  and r['order']=='repair50,spectral55' and r['dock']['devs']=='click,hum,noise,verb,ess' and r['dock']['add'] and r['dock']['repBeforeFx'] and r['dock']['drawn'] \
  and r['learn']['np']==64 and r['win']['img'] and r['win']['open'] and r['win']['inPR'] and r.get('view')=='wave:spec:false:true' and r['sel']!='null' and r['edit']['n']==1 and r['edit']['cards']==1 and r['edit']['op']=='erase' and r['del']=='0:1' and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
