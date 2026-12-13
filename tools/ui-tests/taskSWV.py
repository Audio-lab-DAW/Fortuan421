# for: task SWV
# One simple wave (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskSWV.py index.html [shot.png]
# hovering ANY clip (tone, sparse clicks, quiet) makes the wave taller, and it shrinks back when the mouse leaves
# UI.swX=false brings back the layered look
# 3. UI.lqwX=false brings back the peaks-only look (the clicks then draw taller than the tone)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/swv/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8813'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8813','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();S.bpm=120;const sr=44100;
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
  pg.goto('http://localhost:8813/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET));z=r['z'];sx=lambda x:r['rx']+x*z;sy=lambda y:r['ry']+y*z
  pg.mouse.move(3,3);pg.wait_for_timeout(400)
  rest=json.loads(pg.evaluate("c=>__E(c)",MEAS))
  if shot:pg.screenshot(path=shot,clip={'x':sx(r['G'][0]['x'])-10,'y':sy(r['G'][0]['y'])-10,'width':r['G'][0]['w']*z*.6,'height':(r['G'][2]['y']+r['G'][2]['h']-r['G'][0]['y'])*z+20})
  grow={}
  for k,n in((0,'tone'),(1,'clicks'),(2,'quiet')):
    G=r['G'][k];pg.mouse.move(sx(G['x']+G['w']*.5),sy(G['y']+G['h']*.6));pg.wait_for_timeout(500)
    h=json.loads(pg.evaluate("c=>__E(c)",MEAS));grow[n]=h[n]
  G=r['G'][1];pg.mouse.move(sx(G['x']+G['w']*.5),sy(G['y']+G['h']*.6));pg.wait_for_timeout(400)
  pg.evaluate("c=>__E(c)","ad={k:'gain',id:1};dirty=true");pg.wait_for_timeout(400)
  gd=json.loads(pg.evaluate("c=>__E(c)",MEAS))['clicks']
  pg.evaluate("c=>__E(c)","ad=null;dirty=true");pg.wait_for_timeout(400)
  pg.evaluate("c=>__E(c)","UI.lgqz=false;dirty=true");pg.mouse.move(sx(G['x']+G['w']*.5)+3,sy(G['y']+G['h']*.6));pg.wait_for_timeout(500)
  off=json.loads(pg.evaluate("c=>__E(c)",MEAS))['clicks']
  ui=pg.evaluate("c=>__E(c)","(openSettings(),syncLook(),document.querySelector('#setWvHov')&&document.querySelector('#setWvHov').checked===false)")
  pg.evaluate("c=>__E(c)","UI.lgqz=true")
  pg.mouse.move(3,3);pg.wait_for_timeout(500)
  back=json.loads(pg.evaluate("c=>__E(c)",MEAS))
  hit=pg.evaluate("c=>__E(c)","(()=>{const c=S.tracks[0].clips[0];c.warp={on:true,pts:[{s:0,b:0},{s:8,b:16}]};dirty=true;const G=clipGeom(0,c),X=G.x+G.w,o={};const z=(dx,fy)=>arrHit(X-dx,G.y+G.h*fy).zone;o.top=z(3,.25);o.topWide=z(11,.25);o.bot=z(3,.8);o.botStrip=z(3,.97);o.botWide=z(11,.8);o.dot=z(20,.02);o.mid=z(40,.5);o.left=arrHit(G.x+11,G.y+G.h*.25).zone;return JSON.stringify(o)})()")
  hit=json.loads(hit)
  b.close()
srv.kill()
print(hit)
hok=hit['top']=='loopn' and hit['topWide']=='loopn' and hit['bot']=='res' and hit['botStrip']=='res' and hit['botWide']=='res' and hit['left']=='loopl' and hit['mid']!='res'
print(json.dumps({'gd':gd,'off':off,'ui':ui,'rest':rest,'grow':grow,'back':back}),errs[:3])
ok=not errs and all(grow[n]>rest[n]*1.5 for n in('tone','clicks','quiet')) and hok and gd==off and gd<grow['clicks']*.5 and ui and all(back[n]==rest[n] for n in('tone','clicks','quiet'))
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
