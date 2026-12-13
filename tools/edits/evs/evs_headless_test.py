# for: task EVS
"""Select several clip envelopes (box from outside, Shift-click) and merge them (13 Dec 2026). Usage: python3 evs_headless_test.py <repo>  (needs playwright + /usr/bin/google-chrome)"""
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
repo=sys.argv[1] if len(sys.argv)>1 else '.';site='/tmp/evs/site';os.makedirs(site,exist_ok=True)
s=open(os.path.join(repo,'index.html'),encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8796'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8796','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
errs=[]
SETUP=r"""(()=>{window.__F=[];window.__R={};const ok=(c,m)=>{if(!c)__F.push(m)};window.__ok=ok;
 const t=mkTrack('inst','venom','A','#7ad');t.clips=[{id:'a',kind:'midi',start:0,len:8,notes:[],name:'a',env:{}},{id:'b',kind:'midi',start:8,len:8,notes:[],name:'b',env:{}}];S.tracks.push(t);t.lanes=['vol'];V.x=-2;V.ppb=40;V.th=60;layoutRows();renderHeaders();
 const[a,b]=t.clips;a.envL={vol:[{id:'L1',z:1,pts:[{b:0,v:.2},{b:1,v:.9},{b:2,v:.2},{b:3,v:.9,c:.6},{b:4,v:.3}],s:0,e:4},{id:'L2',z:2,pts:[{b:4.5,v:.1},{b:6,v:.8},{b:7.5,v:.4}],s:4.5,e:7.5}]};
 b.envL={vol:[{id:'L3',z:3,pts:[{b:1,v:.6},{b:3,v:.1}],s:1,e:3},{id:'L4',z:4,pts:[{b:4,v:.9},{b:5,v:.2},{b:6.5,v:.7}],s:4,e:7}]};
 tlDirty(a,'vol');tlDirty(b,'vol');tlNormAll();dirty=true;window.__t=t;
 window.__snd=()=>{const o=[];for(const c of __t.clips){const P=tlPlay(c,'vol');for(let x=.013;x<c.len;x+=.05)o.push(envAt(P,x,ENVDEF.vol??.5))}return o};
 const Rr=arr.getBoundingClientRect(),z=ZOOM,top=AY+TRY[0]+lgzTh(0)-V.y;window.__pt=(bb,yy)=>[Rr.left+(X0+(bb-V.x)*V.ppb)*z,Rr.top+(top+yy)*z];window.__LH=LH;return LH})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path='/usr/bin/google-chrome')
  pg=b.new_context(service_workers='block',viewport={'width':1800,'height':1100}).new_page();pg.on('pageerror',lambda e:errs.append(str(e)[:300]))
  pg.goto('http://localhost:8796/index.html');pg.wait_for_timeout(6000)
  E=lambda c:pg.evaluate("c=>__E(c)",c)
  LH=E(SETUP);pg.wait_for_timeout(300)
  pt=lambda bb,yy:E(f"__pt({bb},{yy})")
  def rdrag(b0,y0,b1,y1,shift=False):
    x,y=pt(b0,y0);pg.mouse.move(x,y)
    if shift: pg.keyboard.down('Shift')
    pg.mouse.down(button='right')
    for i in range(1,7):
      xx,yy=pt(b0+(b1-b0)*i/6,y0+(y1-y0)*i/6);pg.mouse.move(xx,yy);pg.wait_for_timeout(30)
    pg.mouse.up(button='right')
    if shift: pg.keyboard.up('Shift')
    pg.wait_for_timeout(500)
  def click(bb,yy,mod=None):
    x,y=pt(bb,yy)
    if mod: pg.keyboard.down(mod)
    pg.mouse.click(x,y)
    if mod: pg.keyboard.up(mod)
    pg.wait_for_timeout(450)
  snd0=E("__snd()")
  # 1. box from an empty part of the lane over everything: four whole envelopes, no dots
  rdrag(-1.5,LH*.4,16.8,LH*.8)
  r=E("JSON.stringify({n:evsN(),es:[...TL.es],dots:TL.sel.size,ep:[...TL.ep].map(([k,v])=>[k,v instanceof Set?[...v]:v])})");print('box outside:',r)
  E("__ok(evsN()===4&&TL.sel.size===0,'box outside should select 4 envelopes')")
  # 2. right-click on one of them: the menu for all, Merge
  x,y=pt(5.2,4);E(f"(closeMenu(),MENU=[],0)");pg.mouse.click(x,y,button='right');pg.wait_for_timeout(200)
  m=E("(MENU||[]).map(i=>i&&(i.head||i.label)||'-').join(' | ')");print('menu:',m)
  E("__ok(/4 envelopes · Volume/.test((MENU||[]).map(i=>i&&(i.head||i.label)).join('|'))&&MENU.some(i=>i&&i.label==='Merge into one envelope'&&!i.dis),'multi menu missing')")
  E("(MENU.find(i=>i&&i.label==='Merge into one envelope')||{act(){__ok(0,'no merge item')}}).act()");pg.wait_for_timeout(200)
  r=E("JSON.stringify({a:(__t.clips[0].envL.vol||[]).map(L=>[L.id,L.s,L.e,L.pts.length]),b:(__t.clips[1].envL&&__t.clips[1].envL.vol||[]).map(L=>[L.id,L.s,L.e])})");print('after merge:',r)
  snd1=E("__snd()");d=max(abs(x-y) for x,y in zip(snd0,snd1));print('max sound diff',round(d,6),len(snd0))
  E(f"__ok({d}<2e-3,'merge changed the sound by {d:.4f}')")
  E("__ok(__t.clips.reduce((n,c)=>n+(c.envL&&c.envL.vol?c.envL.vol.length:0),0)===1,'merge should leave one envelope')")
  # 3. one undo step
  E("undo()");pg.wait_for_timeout(200)
  E("window.__t=S.tracks[S.tracks.length-1];__ok(__t.clips.reduce((n,c)=>n+(c.envL&&c.envL.vol?c.envL.vol.length:0),0)===4,'undo should bring back the 4 envelopes')")
  snd2=E("__snd()");E(f"__ok({max(abs(x-y) for x,y in zip(snd0,snd2))}<1e-9,'undo sound differs')")
  # 4. a box that starts inside an envelope picks dots, not envelopes
  E("TL.es=new Set();TL.ep=new Map();TL.sel=new Set();dirty=true")
  rdrag(.5,2,3.5,LH-2)
  r=E("JSON.stringify({n:TL.es.size,dots:TL.sel.size})");print('box inside:',r)
  E("__ok(TL.sel.size>0&&evsN()<2,'box inside should pick dots')")
  # 5. Shift-click on name strips adds envelopes, also a second one of the same clip
  E("TL.es=new Set();TL.ep=new Map();TL.sel=new Set();dirty=true")
  click(0.5,4);click(5.2,4,'Shift');click(9.5,4,'Shift')
  r=E("JSON.stringify({n:evsN(),ep:[...TL.ep].map(([k,v])=>[k,v instanceof Set?[...v]:v])})");print('shift clicks:',r)
  E("__ok(evsN()===3,'shift-click should give 3 envelopes')")
  click(5.2,4,'Shift');E("__ok(evsN()===2,'shift-click on a selected one should remove it')")
  # 6. multi Delete and Bypass from the menu
  x,y=pt(0.5,4);E("(closeMenu(),MENU=[],0)");pg.mouse.click(x,y,button='right');pg.wait_for_timeout(200)
  E("(MENU.find(i=>i&&i.label==='Bypass')||{act(){__ok(0,'no bypass')}}).act();__ok(__t.clips.every(c=>c.envOff&&c.envOff.vol),'bypass all')")
  E("undo();window.__t=S.tracks[S.tracks.length-1]")
  # 7. looped knob envelope (e: key) merged with another: what 421Thalamus gets stays the same
  r=E(r"""(()=>{const t2=mkTrack('inst','venom','B','#da7');t2.clips=[{id:'c',kind:'midi',start:0,len:8,notes:[],name:'c',env:{}},{id:'d',kind:'midi',start:8,len:8,notes:[],name:'d',env:{}}];S.tracks.push(t2);
   const id=paEnum().find(x=>/:vol$/.test(x.id)&&x.owner&&(x.owner===t2||x.owner.id===t2.id)).id,k='e:'+id;t2.lanes=['p:'+id];layoutRows();renderHeaders();
   const[c,d]=t2.clips;c.envL={[k]:[{id:'K1',z:10,pts:[{b:0,v:.1},{b:1,v:.9},{b:2,v:.1}]}]};c.envLoop={[k]:2};d.envL={[k]:[{id:'K2',z:11,pts:[{b:0,v:.5},{b:4,v:1}],s:0,e:4}]};
   tlDirty(c,k);tlDirty(d,k);tlNormAll();MLF.ver=(MLF.ver||0)+1;const smp=()=>{const M=mlMerged(),P=M&&M[id]||[],o=[];for(let x=.013;x<12;x+=.05)o.push(envAt(P,x,.5));return o};const s0=smp();
   TL.es=new Set(['c|'+k,'d|'+k]);TL.ep=new Map([['c|'+k,'K1'],['d|'+k,'K2']]);const n=evsMerge();MLF.ver++;const s1=smp();let dm=0;s0.forEach((v,i)=>dm=Math.max(dm,Math.abs(v-s1[i])));
   __ok(n===2&&dm<2e-3,'looped merge diff '+dm+' n '+n);return JSON.stringify({n,dm,loop:c.envLoop,lays:(c.envL&&c.envL[k]||[]).length+(d.envL&&d.envL[k]||[]).length})})()""");print('loop merge:',r)
  pg.screenshot(path='/tmp/evs/shot.png')
  f=E("JSON.stringify(__F)");f=json.loads(f)
  print('FAIL' if f or errs else 'PASS',f,errs[:3])
  b.close()
srv.kill();sys.exit(1 if f or errs else 0)
