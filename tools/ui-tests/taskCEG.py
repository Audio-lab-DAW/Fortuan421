# for: task CEG
# Clip envelope + repeat drawing (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCEG.py index.html
# 1. no dashed default line beside an envelope (setLineDash([3,3]) is not called with a stroke across a gap when the lane has an envelope)
# 2. the repeat seam is a solid hairline (no dashed seam)
# 3. one selected repeat draws the frame of the whole group: the top border pixel of the second repeat is the selection colour, like the first
import subprocess,time,sys,os
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/ceg/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8796'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8796','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
JS=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms)),R={};
 const A=mkTrack('inst','venom','A','#7ad');S.tracks=[A];A.lanes=['vol'];
 const clip=(id,start,len,env)=>({id,kind:'midi',start,len,off:0,notes:[{s:.5,l:1,p:60,v:100}],name:'Saw lead',env:env||{}});
 const c1=clip('c1',0,8,{vol:Array.from({length:6},(_,i)=>({b:8*i/5,v:.2+.12*i}))}),c2=clip('c2',10,8),c3=clip('c3',18,4);
 c2.rg=c3.rg='g1';c2.rgL=8;c2.rgO=c3.rgO=0;c3.rgL=8;A.clips=[c1,c2,c3];changed(false);selC=null;SELCS.clear();SELCS.add('c2');
 V.x=-1;V.ppb=30;V.th=80;layoutRows();renderHeaders();dirty=true;
 const dash=[],o=CanvasRenderingContext2D.prototype.setLineDash;CanvasRenderingContext2D.prototype.setLineDash=function(a){if(a&&a.length)dash.push(a.join());return o.apply(this,arguments)};
 await sl(600);dirty=true;await sl(600);CanvasRenderingContext2D.prototype.setLineDash=o;
 R.dash=[...new Set(dash)].join('|');
 /* pixel of the top border of the second repeat (c3) vs the first (c2) */
 const G2=clipGeom(0,c2),G3=clipGeom(0,c3),cv=arr,ctx=cv.getContext('2d'),d=cv.width/cv.clientWidth;
 const px=(x,y)=>Array.from(ctx.getImageData(Math.round(x*d),Math.round(y*d),1,1).data).slice(0,3);
 R.p2=px(G2.x+60,G2.y+.5);R.p3=px(G3.x+40,G3.y+.5);R.ok=JSON.stringify(R.p2)===JSON.stringify(R.p3);
 return JSON.stringify(R)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1400,'height':700}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8796/index.html');pg.wait_for_timeout(6000)
  import json;r=json.loads(pg.evaluate("c=>__E(c)",JS));b.close()
srv.kill()
print(r,errs[:3])
ok=not errs and '3,3' not in r['dash'].split('|') and '2,3' not in r['dash'].split('|') and r['ok']
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
