# for: task EVM
"""Right-click on a clip envelope opens the envelope's own menu (13 Dec 2026). Usage: python3 evm_headless_test.py <repo>  (needs playwright + /usr/bin/google-chrome)"""
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/evm/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8797'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8797','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
JS=r"""(async()=>{const R={},fail=[],sl=ms=>new Promise(r=>setTimeout(r,ms)),ok=(c,m)=>{if(!c)fail.push(m)};
 const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'a',kind:'midi',start:0,len:16,notes:[],name:'a',env:{}}];S.tracks.push(t);t.lanes=['vol'];V.x=-1;V.ppb=30;V.th=60;layoutRows();renderHeaders();dirty=true;
 const c=t.clips[0];c.envL={vol:[{id:'L1',z:1,pts:[{b:2,v:.2},{b:3,v:.8},{b:4,v:.5},{b:5,v:.5},{b:6,v:.9}],s:2,e:6}]};tlDirty(c,'vol');tlNormAll();dirty=true;await sl(300);
 const Rr=arr.getBoundingClientRect(),z=ZOOM,top=()=>AY+TRY[0]+lgzTh(0)-V.y,xx=b=>X0+(b-V.x)*V.ppb,vy=v=>top()+3+tlD('vol')+(1-v)*(LH-6-tlD('vol'));
 const rc=async(x,y)=>{closeMenu();MENU=[];arr.dispatchEvent(new MouseEvent('contextmenu',{bubbles:true,cancelable:true,button:2,clientX:Rr.left+x*z,clientY:Rr.top+y*z}));await sl(80);return MENU&&MENU.length?MENU.map(i=>i&&(i.head||i.label)||'-').join(' | '):''};
 const L=()=>c.envL.vol&&c.envL.vol[0],item=l=>MENU.find(i=>i&&i.label===l)||{act(){fail.push('no item '+l+' in '+JSON.stringify((MENU||[]).map(i=>i&&(i.label||i.head)||i)).slice(0,200))}};
 /* block (away from dots and the line) */
 let m=await rc(xx(2.5),top()+4);R.block=m.slice(0,80);ok(/Envelope · Volume/.test(m)&&/Duplicate/.test(m)&&/Open in Automation editor/.test(m)&&!/Rename|Change instrument|Segment shape/.test(m),'block menu: '+m);
 m=await rc(xx(8),top()+4);ok(!/Envelope · Volume Bypass/.test(m),'outside the envelope is not the envelope menu');
 /* the line between dots keeps the shape menu */
 m=await rc(xx(2.5),vy(.5));R.line=m.slice(0,40);ok(/Segment shape/.test(m),'line: '+m);
 /* a dot deletes, no menu */
 const sv=JSON.stringify(c.envL.vol[0].pts),n0=c.env.vol.length;m=await rc(xx(3),vy(.8));ok(m===''||!/Envelope|Segment/.test(m),'dot opens a menu: '+m);R.dots=[n0,c.env.vol.length];ok(c.env.vol.length<n0,'dot not deleted');
 c.envL.vol[0].pts=JSON.parse(sv);tlDirty(c,'vol');tlNormAll();await sl(100);
 /* actions */
 await rc(xx(2.5),top()+4);const b0=L().pts.map(q=>q.b+':'+q.v.toFixed(2)).join();
 item('Reverse').act();R.rev=L().pts.map(q=>q.b.toFixed(2)+':'+q.v.toFixed(2)).join();ok(L().pts[0].v===.9&&Math.abs(L().pts[0].b-2)<1e-6&&Math.abs(L().pts[4].b-6)<1e-6&&L().pts[4].v===.2,'reverse '+R.rev);
 item('Reverse').act();ok(L().pts.map(q=>q.b+':'+q.v.toFixed(2)).join()===b0,'reverse twice = same');
 await rc(xx(2.5),top()+4);item('Flip upside down').act();ok(Math.abs(L().pts[0].v-.8)<1e-9,'flip');
 await rc(xx(2.5),top()+4);item('Flip upside down').act();
 await rc(xx(2.5),top()+4);item('Simplify').act();R.simp=L().pts.length;ok(L().pts.length<=5,'simplify count');
 await rc(xx(2.5),top()+4);item('Duplicate').act();R.dup=c.envL.vol.length;ok(c.envL.vol.length===2&&c.envL.vol[1].s===6&&c.envL.vol[1].e===10,'duplicate '+JSON.stringify(c.envL.vol.map(q=>[q.s,q.e])));
 await rc(xx(2.5),top()+4);item('Bypass').act();ok(c.envOff&&c.envOff.vol===true,'bypass on');await rc(xx(2.5),top()+4);item('Bypass').act();ok(!(c.envOff&&c.envOff.vol),'bypass off');
 await rc(xx(2.5),top()+4);item('Reset to flat').act();ok(c.envL.vol.find(q=>q.id==='L1').pts.every(q=>q.v===.75),'flat');
 await rc(xx(2.5),top()+4);item('Open in Automation editor').act();await sl(200);ok(!!document.getElementById('asmWin'),'editor opened');
 await rc(xx(2.5),top()+4);item('Delete').act();ok(!(c.envL&&c.envL.vol&&c.envL.vol.some(q=>q.id==='L1')),'delete');
 
 /* parameter lane (p:) with an envelope on it */
 {const t2=mkTrack('inst','venom','B','#da7');t2.clips=[{id:'b',kind:'midi',start:0,len:16,notes:[],name:'b',env:{}}];S.tracks.push(t2);const id=paEnum().find(x=>/:vol$/.test(x.id)&&x.owner&&(x.owner===t2||x.owner.id===t2.id)).id;t2.lanes=['p:'+id];S.pauto=S.pauto||{};S.pauto[id]=[{b:1,v:.3},{b:9,v:.9}];layoutRows();renderHeaders();dirty=true;lfEnvItem(t2.clips[0],'e:'+id,2).act();await sl(300);
  const t0=AY+TRY[1]+lgzTh(1)-V.y;const mm=await rc(xx(3),t0+4);R.plane=mm.slice(0,50);ok(/^Envelope · /.test(mm)&&/Bypass/.test(mm)&&!/Rename|Add envelope/.test(mm),'p: lane envelope menu: '+mm);
  const away=await rc(xx(12),t0+4);ok(!/Bypass/.test(away),'p: lane away from the envelope keeps the old menu: '+away.slice(0,60))}
 return JSON.stringify({R,fail})})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",JS));print(r['R']);print('FAIL' if r['fail'] or errs else 'PASS',r['fail'],errs[:3])
  b.close()
srv.kill();sys.exit(1 if r['fail'] or errs else 0)
