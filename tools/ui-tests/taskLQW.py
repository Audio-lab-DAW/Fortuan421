# for: task LQW
# Loudness waveforms (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskLQW.py index.html [shot.png]
# 1. the solid wave is the loudness: sparse clicks peaking at -1 dB draw far fainter than in the peaks-only look, a steady tone stays
# 2. a quiet clip (-30 dB) stays small at rest and grows only while hovered (LGQ), then shrinks back
# 3. UI.lqwX=false brings back the peaks-only look (the clicks then draw taller than the tone)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/lqw/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8812'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8812','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));UI.swX=false;ensureCtx();S.bpm=120;const sr=44100;
 const mk=f=>{const b=ctx.createBuffer(2,sr*8,sr);for(let ch=0;ch<2;ch++){const d=b.getChannelData(ch);for(let i=0;i<d.length;i++)d[i]=f(i)}return b};
 const tone=i=>.25*Math.sin(i*2*Math.PI*110/sr),clicks=i=>{const k=i%(sr/2);return k<300?.9*Math.sin(k*.35)*Math.exp(-k/80):0},quiet=i=>.0316*Math.sin(i*2*Math.PI*440/sr);
 const T=[];for(const[nm,f]of[['tone',tone],['clicks',clicks],['quiet',quiet]]){const t=mkTrack('audio',null,nm,'#7ad');t.clips=[mkClip({start:0,len:16,name:nm,buf:addBuf(mk(f)),dur:8,gain:0,fi:0,fo:0})];T.push(t)}
 S.tracks=T;changed(false);V.x=-1;V.ppb=30;V.th=110;layoutRows();renderHeaders();dirty=true;await sl(2500);dirty=true;await sl(400);
 const r=arr.getBoundingClientRect();return JSON.stringify({rx:r.left,ry:r.top,z:ZOOM,G:T.map((t,i)=>{const G=clipGeom(i,t.clips[0]);return{x:G.x,y:G.y,w:G.w,h:G.h}})})})()"""
# tallest column and mean column height in the wave area of each clip (pixels far from the clip body colour)
MEAS=r"""(()=>{const cx=arr.getContext('2d'),d=arr.width/arr.clientWidth,o={};S.tracks.forEach((t,i)=>{const G=clipGeom(i,t.clips[0]);
 const x0=Math.round((G.x+G.w*.1)*d),x1=Math.round((G.x+G.w*.9)*d),y0=Math.round(G.by*d),y1=Math.round((G.by+G.bh)*d),im=cx.getImageData(x0,y0,x1-x0,y1-y0).data,W=x1-x0;
 const ref=[im[0],im[1],im[2]];let best=0,sum=0,nx=0;for(let x=0;x<W;x+=3){let n=0;nx++;for(let y=0;y<y1-y0;y++){const k=(y*W+x)*4;if(Math.abs(im[k]-ref[0])+Math.abs(im[k+1]-ref[1])+Math.abs(im[k+2]-ref[2])>90)n++}sum+=n;if(n>best)best=n}
 o[t.name]=best;o[t.name+'Avg']=+(sum/nx).toFixed(1)});return JSON.stringify(o)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1400,'height':1300}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8812/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET));z=r['z'];sx=lambda x:r['rx']+x*z;sy=lambda y:r['ry']+y*z
  pg.mouse.move(3,3);pg.wait_for_timeout(400)
  rest=json.loads(pg.evaluate("c=>__E(c)",MEAS))
  if shot:pg.screenshot(path=shot,clip={'x':sx(r['G'][0]['x'])-10,'y':sy(r['G'][0]['y'])-10,'width':r['G'][0]['w']*z*.6,'height':(r['G'][2]['y']+r['G'][2]['h']-r['G'][0]['y'])*z+20})
  G=r['G'][2];pg.mouse.move(sx(G['x']+G['w']*.5),sy(G['y']+G['h']*.6));pg.wait_for_timeout(500)
  hov=json.loads(pg.evaluate("c=>__E(c)",MEAS))
  pg.mouse.move(3,3);pg.wait_for_timeout(500)
  back=json.loads(pg.evaluate("c=>__E(c)",MEAS))
  pg.evaluate("c=>__E(c)","UI.lqwX=false;CLC.clear();dirty=true");pg.wait_for_timeout(400)
  old=json.loads(pg.evaluate("c=>__E(c)",MEAS))
  b.close()
srv.kill()
print(json.dumps({'rest':rest,'hover':hov,'back':back,'old':old}),errs[:3])
ok=not errs and rest['toneAvg']>rest['clicksAvg']*3 and rest['clicks']<old['clicks']*.8 and rest['quiet']<=6 and hov['quiet']>rest['quiet']*3 and back['quiet']==rest['quiet'] and old['clicks']>old['tone']
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
