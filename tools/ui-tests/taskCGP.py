# for: task CGP
# Touching clips (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCGP.py index.html
# clip edges sit on whole device pixels at DPR 1, 1.25, 1.5, 2 and any zoom: the next clip starts exactly where the last one ends
# (shared edge), and the pixel row across the seam looks the same at every zoom (one device-pixel gap, never overlapping)
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';site='/tmp/cgp/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8798'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8798','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
JS=r"""(async(ppb)=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));
 const A=mkTrack('inst','venom','A','#c66');S.tracks=[A];
 A.clips=[0,1,2,3].map(i=>({id:'c'+i,kind:'midi',start:i*8,len:8,off:0,notes:[{s:.5,l:1,p:60,v:100}],name:'Kick',env:{}}));
 changed(false);selC=null;SELCS.clear();hovC=null;V.x=-1;V.ppb=ppb;V.th=80;layoutRows();renderHeaders();dirty=true;await sl(500);dirty=true;await sl(500);
 const ctx=arr.getContext('2d'),d=arr.width/arr.clientWidth,R={d,shared:true,aligned:true};
 for(let i=0;i<3;i++){const a=clipGeom(0,A.clips[i]),b=clipGeom(0,A.clips[i+1]);if(Math.abs(a.x+a.w-b.x)>1e-6)R.shared=false;for(const v of[a.x,a.x+a.w])if(Math.abs(v*d-Math.round(v*d))>1e-6)R.aligned=false}
 const G=clipGeom(0,A.clips[1]),y=Math.round((G.y+G.top+G.bh/2)*d),x0=Math.round(G.x*d)-4,row=ctx.getImageData(x0,y,8,1).data;
 const v=[];for(let i=0;i<row.length;i+=4)v.push(row[i]+row[i+1]+row[i+2]);R.row=v.join(',');return JSON.stringify(R)})"""
ok=True;errs=[]
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'))
  for dpr in [1,1.25,1.5,2]:
    pg=b.new_context(service_workers='block',viewport={'width':1400,'height':700},device_scale_factor=dpr).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
    pg.goto('http://localhost:8798/index.html');pg.wait_for_timeout(5000);sig=set();rows=[]
    for ppb in [20,47.7,120]:
      r=json.loads(pg.evaluate("async c=>await __E(c)",f"({JS})({ppb})"));print(dpr,ppb,r)
      ok&=r['shared'] and r['aligned'];sig.add(r['row']);rows.append([int(v) for v in r['row'].split(',')])
    # task CGP2: outlines sit inside the clip, so the seam is the same at every zoom (grid lines underneath may differ by a few levels)
    if any(abs(a-b)>6 for r in rows[1:] for a,b in zip(rows[0],r)):print('seam differs between zooms at dpr',dpr);ok=False
  b.close()
srv.kill()
print(errs[:3]);ok&=not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
