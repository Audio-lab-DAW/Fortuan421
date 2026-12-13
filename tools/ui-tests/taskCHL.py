# for: task CHL
# Clip corner handles + selection look (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCHL.py index.html [shot.png]
# 1. split edges: upper half of a side edge repeats (loopn/loopl), lower half resizes (res/resl); the fade dot is its own zone
# 2. dragging the fade dot 40 px makes a 40 px fade (no jump from the dot's inset)
# 3. selection like Logic: the selected clip's name strip is much lighter than an unselected one's, and nothing is drawn just outside its edge
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/chl/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8797'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8797','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));
 const A=mkTrack('inst','venom','A','#a85a5a');S.tracks=[A];
 const clip=(id,start,len)=>({id,kind:'midi',start,len,off:0,notes:[{s:.5,l:1,p:60,v:100},{s:2,l:2,p:64,v:100}],name:'Kick 169',env:{}});
 A.clips=[clip('c1',0,8),clip('c2',12,8)];changed(false);selC=null;SELCS.clear();SELCS.add('c1');
 V.x=-1;V.ppb=30;V.th=110;layoutRows();renderHeaders();dirty=true;await sl(800);
 const G=clipGeom(0,A.clips[0]),r=arr.getBoundingClientRect(),z=ZOOM,R={G:{x:G.x,y:G.y,w:G.w,h:G.h,by:G.by},rx:r.left,ry:r.top,z};
 const zn=(x,y)=>{const h=arrHit(x,y);return h&&h.c?h.zone:null};
 R.zones={rUp:zn(G.x+G.w-3,G.y+G.h*.3),rLo:zn(G.x+G.w-3,G.y+G.h*.8),lUp:zn(G.x+3,G.y+G.h*.3),lLo:zn(G.x+3,G.y+G.h*.8),corner:zn(G.x+G.w-4,G.y+4),
   fi:zn(G.x+20,G.by),fo:zn(G.x+G.w-20,G.by),mid:zn(G.x+G.w/2,G.y+G.h*.6),oldNotch:zn(G.x+G.w-17,G.y+4)};
 const cv=arr,ctx=cv.getContext('2d'),d=cv.width/cv.clientWidth,px=(x,y)=>Array.from(ctx.getImageData(Math.round(x*d),Math.round(y*d),1,1).data).slice(0,3);
 const G2=clipGeom(0,A.clips[1]);R.hs=px(G.x+G.w/2,G.y+3);R.hu=px(G2.x+G2.w/2,G2.y+3);R.out=px(G.x+G.w/2,G.y-2);R.bg=px(G2.x+G2.w/2,G2.y-2);
 return JSON.stringify(R)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  pg=b.new_context(service_workers='block',viewport={'width':1400,'height':700}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET));G=r['G'];z=r['z']
  sx=lambda x:r['rx']+x*z;sy=lambda y:r['ry']+y*z
  if shot:
    pg.mouse.move(sx(G['x']+G['w']*.6),sy(G['y']+G['h']*.6));pg.wait_for_timeout(400)
    pg.screenshot(path=shot,clip={'x':max(0,sx(G['x'])-40),'y':max(0,sy(G['y'])-40),'width':min(1300,G['w']*z*2.3+80),'height':G['h']*z+80})
  # fade drag from the dot
  pg.mouse.move(sx(G['x']+20),sy(G['by']));pg.mouse.down();pg.mouse.move(sx(G['x']+40),sy(G['by']),steps=4);pg.mouse.move(sx(G['x']+60),sy(G['by']),steps=4);pg.mouse.up();pg.wait_for_timeout(200)
  r['fiPx']=pg.evaluate("()=>__E('S.tracks[0].clips[0].fi*V.ppb')")
  b.close()
srv.kill()
print(json.dumps(r),errs[:3])
Z=r['zones'];bright=sum(r['hs'])>sum(r['hu'])+150 and sum(r['out'])<sum(r['bg'])+20
ok=not errs and Z['rUp']=='loopn' and Z['rLo']=='res' and Z['lUp']=='loopl' and Z['lLo']=='resl' and Z['fi']=='fi' and Z['fo']=='fo' and Z['mid']=='move' and Z['oldNotch']!='loopn' and abs(r['fiPx']-40)<3 and bright
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
