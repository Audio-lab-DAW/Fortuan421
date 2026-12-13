# for: task CPT
# Pitch tool on the clip in the arrangement (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCPT.py index.html [shot.png]
# 1. right-click item / tool opens it: the track grows, the clip body is the dark piano roll, the menu floats under the clip
# 2. dragging note 1 up three rows with the mouse retunes it by +3 st (renders ~261.6 Hz), Esc clears the pick, Done closes and the track shrinks back
# 3. Formant mode drag changes only the formant, double-click splits, Join joins, A/B switches the edits off and on
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cpt/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8803'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8803','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*3,ab=ctx.createBuffer(2,n,sr);
 const L=ab.getChannelData(0),R=ab.getChannelData(1);let ph=0;
 for(let i=0;i<n;i++){const t=i/sr;let f=0;if(t<.95)f=220*Math.pow(2,.3/12*Math.sin(2*Math.PI*5.5*t));else if(t>1.05&&t<1.95)f=246.94*Math.pow(2,-.3/12);else if(t>2.05&&t<2.95)f=261.63;
  let v=0;if(f){ph+=2*Math.PI*f/sr;for(let h=1;h<=8;h++)v+=Math.sin(h*ph)/h*(h===3?1.6:1);v*=.25}L[i]=v;R[i]=v*.9}
 const id=addBuf(ab);const A=mkTrack('audio',null,'Vox','#e8c25a'),B2=mkTrack('inst',null,'Lead','#5ac8e8');S.tracks=[A,B2];S.bpm=120;PR.root=9;PR.scale='minor';
 const c={id:'v1',start:0,len:6,off:0,buf:id,dur:3,name:'Vocal 1'};A.clips=[c];selT=A.id;V.x=-.5;V.ppb=Math.max(40,(arrW-40)/7);changed(true);await sl(300);
 const R0={};R0.h0=lgzTh(0);const items=cdmItems(A,c);R0.menuItem=items.some(q=>q.label==='Pitch on the clip');items.find(q=>q.label==='Pitch on the clip').act();
 for(let k=0;k<100&&!(c.cd&&c.cd.pe&&c.cd.pe.f&&cptA(c));k++)await sl(100);dirty=true;await sl(300);
 R0.on=CPT.on;R0.h1=lgzTh(0);R0.notes=c.cd.pe.n.length;R0.bar=!!document.querySelector('#cptBar:not([hidden]) [data-cpt=done]');R0.drawn=!!CPT.G;window.__c=c;return JSON.stringify(R0)})()"""
POS=r"""(()=>{const c=window.__c,G=cptGeo(),B=cdvBase(c),M=cptMap(c,G,B),pe=c.cd.pe,V2=cptView(c,pe),bot=G.y+G.h,rh=(bot-G.by)/(V2.p1-V2.p0),r=arr.getBoundingClientRect(),z=ZOOM,sh=cpeShift(c);
 return JSON.stringify({rh:rh*z,notes:pe.n.map(n=>({x:r.left+M.x((n.s+n.e)/2)*z,y:r.top+(bot-(n.p+(+n.d||0)+sh-V2.p0)*rh)*z,s:n.s,e:n.e,d:+n.d||0,fm:+n.fm||0}))})})()"""
WAIT=r"""(async()=>{const c=window.__c,sl=ms=>new Promise(r=>setTimeout(r,ms));await sl(60);for(let k=0;k<150;k++){if(!cdvBusy(c)&&!CDV.pend.size)break;await sl(100)}const b=srcView(c).buf,x=b.getChannelData(0),sr=b.sampleRate,a=Math.round(.3*sr),N=Math.round(.4*sr);
 let bv=-1,cr=[];for(let T=60;T<400;T++){let s=0,e=0;for(let i=0;i<N;i+=2){s+=x[a+i]*x[a+i+T];e+=x[a+i+T]*x[a+i+T]}const v=s/Math.sqrt(e+1e-9);cr[T]=v;if(v>bv)bv=v}let best=0;for(let T=61;T<399;T++)if(cr[T]>=.93*bv&&cr[T]>=cr[T-1]&&cr[T]>=cr[T+1]){best=T;break}return +(sr/best).toFixed(1)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8803/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  P=json.loads(pg.evaluate("c=>__E(c)",POS));n1=P['notes'][0]
  pg.mouse.move(n1['x'],n1['y']);pg.mouse.down();pg.mouse.move(n1['x'],n1['y']-P['rh']*1.5,steps=4);pg.mouse.move(n1['x'],n1['y']-P['rh']*3,steps=4);pg.mouse.up()
  P2=json.loads(pg.evaluate("c=>__E(c)",POS));r['d1']=P2['notes'][0]['d']
  r['hz']=pg.evaluate("c=>__E(c)",WAIT);pg.wait_for_timeout(300)
  if shot:
    pg.evaluate("c=>__E(c)","dirty=true");pg.wait_for_timeout(300)
    bb=pg.evaluate("c=>__E(c)","JSON.stringify((()=>{const r=arr.getBoundingClientRect();return{x:r.left,y:r.top,w:r.width}})())");bb=json.loads(bb)
    pg.screenshot(path=shot,clip={'x':0,'y':max(0,bb['y']-30),'width':1500,'height':520})
  # formant mode
  pg.evaluate("c=>__E(c)","cptAct('m:fm',{clientX:0,clientY:0})");n3=P2['notes'][2]
  pg.mouse.move(n3['x'],n3['y']);pg.mouse.down();pg.mouse.move(n3['x'],n3['y']-40,steps=5);pg.mouse.up()
  P3=json.loads(pg.evaluate("c=>__E(c)",POS));r['fm3']=P3['notes'][2]['fm'];r['d3']=P3['notes'][2]['d']
  pg.evaluate("c=>__E(c)","cptAct('m:p',{clientX:0,clientY:0})")
  cnt=len(P3['notes']);n2=P3['notes'][1];pg.mouse.dblclick(n2['x'],n2['y']);pg.wait_for_timeout(100)
  P4=json.loads(pg.evaluate("c=>__E(c)",POS));r['split']=len(P4['notes'])==cnt+1
  r['join']=pg.evaluate("c=>__E(c)","(()=>{const pe=__c.cd.pe;CPE.sel.clear();CPE.sel.add(pe.n[1]);CPE.sel.add(pe.n[2]);const k=pe.n.length;cptAct('join',{});return pe.n.length===k-1})()")
  r['ab']=pg.evaluate("c=>__E(c)","(()=>{cptAct('ab',{});const a=__c.cd.pe.on===false&&!cpeP(__c);cptAct('ab',{});return a&&!!cpeP(__c)})()")
  pg.keyboard.press('Escape');pg.keyboard.press('Escape');pg.wait_for_timeout(100)
  r['closed']=pg.evaluate("c=>__E(c)","!CPT.on&&lgzTh(0)<200&&document.querySelector('#cptBar').hidden")
  r['tool']=pg.evaluate("c=>__E(c)","LGT.tools.some(o=>o[0]==='pitch')")
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
ok=r['menuItem'] and r['on'] and r['h1']>=300 and r['h1']>r['h0'] and r['notes']==3 and r['bar'] and r['drawn'] and abs(r['d1']-3)<.1 and abs(r['hz']-261.6)<4 \
  and r['fm3']>1 and abs(r['d3'])<.01 and r['split'] and r['join'] and r['ab'] and r['closed'] and r['tool'] and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
