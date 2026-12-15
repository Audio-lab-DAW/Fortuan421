# for: task CPT2
# Pitch tool round 2 (Ilja, 15 Dec 2026): python3 tools/ui-tests/taskCPT2.py index.html [shot.png]
# 1. Alt-drag note 2 sideways by 0.25 s: the render moves it (silence where it was, its pitch where it went)
# 2. drag note 3's right end: it plays longer at the same pitch; split of a moved note keeps both halves in place; Join refuses mixed timing
# 3. the Pen draws note 1 two semitones up (renders ~247 Hz); Alt + Pen rubs it out; only the clip's box is drawn while dragging
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cpt2/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8811'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8811','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*4,ab=ctx.createBuffer(2,n,sr);
 const L=ab.getChannelData(0),R=ab.getChannelData(1);let ph=0;
 for(let i=0;i<n;i++){const t=i/sr;let f=0;if(t>.2&&t<.8)f=220;else if(t>1.2&&t<1.8)f=246.94;else if(t>2.2&&t<2.8)f=261.63;
  let v=0;if(f){ph+=2*Math.PI*f/sr;for(let h=1;h<=8;h++)v+=Math.sin(h*ph)/h*(h===3?1.6:1);v*=.25}L[i]=v;R[i]=v*.9}
 const id=addBuf(ab);const A=mkTrack('audio',null,'Vox','#e8c25a'),B2=mkTrack('inst',null,'Lead','#5ac8e8');S.tracks=[A,B2];S.bpm=120;PR.root=9;PR.scale='minor';
 const c={id:'v1',start:0,len:8,off:0,buf:id,dur:4,name:'Vocal 1'};A.clips=[c];selT=A.id;V.x=-.5;V.ppb=Math.max(40,(arrW-40)/9);changed(true);await sl(300);
 cptEnter(c);for(let k=0;k<100&&!(c.cd&&c.cd.pe&&c.cd.pe.f&&cptA(c));k++)await sl(100);dirty=true;await sl(300);window.__c=c;
 return JSON.stringify({on:CPT.on,notes:c.cd.pe.n.map(q=>[q.s,q.e,q.p])})})()"""
POS=r"""(()=>{const c=window.__c,G=cptGeo(),B=cdvBase(c),M=cptMap(c,G,B),pe=c.cd.pe,V2=cptView(c,pe),bot=G.y+G.h,rh=(bot-G.by)/(V2.p1-V2.p0),r=arr.getBoundingClientRect(),z=ZOOM,sh=cpeShift(c);
 return JSON.stringify({rh:rh*z,pps:M.k*V.ppb*z,notes:pe.n.map(n=>({x:r.left+M.x((cpeTX(n,n.s)+cpeTX(n,n.e))/2)*z,xe:r.left+M.x(cpeTX(n,n.e))*z,xs:r.left+M.x(cpeTX(n,n.s))*z,y:r.top+(bot-(n.p+(+n.d||0)+sh-V2.p0)*rh)*z,s:n.s,e:n.e,t:+n.t||0,k:n.k||1,pl:n.pl?n.pl.filter(v=>v!=null).length:0}))})})()"""
MEAS=r"""(async(a)=>{const c=window.__c,sl=ms=>new Promise(r=>setTimeout(r,ms));await sl(60);for(let k=0;k<150;k++){if(!cdvBusy(c)&&!CDV.pend.size)break;await sl(100)}const b=srcView(c).buf,x=b.getChannelData(0),sr=b.sampleRate;
 const out={};for(const[nm,t0,len]of a){const s=Math.round(t0*sr),N=Math.round(len*sr);let e=0;for(let i=0;i<N;i++)e+=x[s+i]*x[s+i];const rms=Math.sqrt(e/N);let hz=0;
  if(rms>.02){let bv=-1,cr=[];for(let T=60;T<400;T++){let q=0,w=0;for(let i=0;i<N-400;i+=2){q+=x[s+i]*x[s+i+T];w+=x[s+i+T]*x[s+i+T]}const v=q/Math.sqrt(w+1e-9);cr[T]=v;if(v>bv)bv=v}
   for(let T=61;T<399;T++)if(cr[T]>=.93*bv&&cr[T]>=cr[T-1]&&cr[T]>=cr[T+1]){hz=+(sr/T).toFixed(1);break}}out[nm]={rms:+rms.toFixed(3),hz}}return JSON.stringify(out)})"""
def E(pg,c):return pg.evaluate("c=>__E(c)",c)
def J(pg,c):return json.loads(E(pg,c))
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8811/index.html');pg.wait_for_timeout(6000)
  r=J(pg,SET);r['nn']=len(r.pop('notes'))
  P=J(pg,POS);n2=P['notes'][1]
  # 1. Alt-drag note 2 right by 0.25 s
  pg.keyboard.down('Alt');pg.mouse.move(n2['x'],n2['y']);pg.mouse.down();pg.mouse.move(n2['x']+10,n2['y'],steps=2)
  r['fastDuring']=E(pg,"cptFastOn()");t0=time.time()
  pg.mouse.move(n2['x']+P['pps']*.25,n2['y'],steps=6);pg.mouse.up();pg.keyboard.up('Alt')
  P=J(pg,POS);r['t2']=P['notes'][1]['t'];r['fastAfter']=E(pg,"cptFastOn()")
  r['m1']=json.loads(pg.evaluate("a=>__E('('+"+json.dumps(MEAS)+"+')('+JSON.stringify(a)+')')",[['old',1.25,.15],['new',1.6,.15],['n1',.35,.3],['n3',2.35,.3]]))
  # 2. stretch note 3's right end by 0.4 s (Alt = free)
  n3=P['notes'][2];pg.keyboard.down('Alt');pg.mouse.move(n3['xe']-2,n3['y']);pg.mouse.down();pg.mouse.move(n3['xe']-2+P['pps']*.4,n3['y'],steps=6);pg.mouse.up();pg.keyboard.up('Alt')
  P=J(pg,POS);r['k3']=P['notes'][2]['k']
  r['m2']=json.loads(pg.evaluate("a=>__E('('+"+json.dumps(MEAS)+"+')('+JSON.stringify(a)+')')",[['tail',3.0,.12],['mid',2.4,.3]]))
  if shot:
    E(pg,"dirty=true");pg.wait_for_timeout(300);bb=J(pg,"JSON.stringify((()=>{const r=arr.getBoundingClientRect();return{x:r.left,y:r.top}})())");pg.screenshot(path=shot,clip={'x':0,'y':max(0,bb['y']-30),'width':1500,'height':520})
  # split a moved note in its middle: halves stay in place; Join refuses mixed timing
  r['split']=E(pg,"(()=>{const pe=__c.cd.pe,n=pe.n[1],a=cpeTX(n,n.s),z=cpeTX(n,n.e);const b=cpeSplitAt(cptA(__c),pe,n,(n.s+n.e)/2);return !!b&&Math.abs(cpeTX(n,n.e)-cpeTX(b,b.s))<1e-3&&Math.abs(cpeTX(n,n.s)-a)<1e-3&&Math.abs(cpeTX(b,b.e)-z)<1e-3})()")
  r['joinRefused']=E(pg,"(()=>{const pe=__c.cd.pe;CPE.sel.clear();CPE.sel.add(pe.n[0]);CPE.sel.add(pe.n[1]);const k=pe.n.length;cptAct('join',{});return pe.n.length===k})()")
  E(pg,"CPE.sel.clear();cptDirty()")
  # 3. Pen on note 1, two rows up
  E(pg,"cptAct('m:pen',{clientX:0,clientY:0})");P=J(pg,POS);n1=P['notes'][0];y=n1['y']-P['rh']*2
  pg.mouse.move(n1['xs']+3,y);pg.mouse.down();pg.mouse.move(n1['xe']-3,y,steps=12);pg.mouse.up()
  P=J(pg,POS);r['pl1']=P['notes'][0]['pl']
  r['m3']=json.loads(pg.evaluate("a=>__E('('+"+json.dumps(MEAS)+"+')('+JSON.stringify(a)+')')",[['pen',.4,.3]]))
  pg.keyboard.down('Alt');pg.mouse.move(n1['xs']+3,y);pg.mouse.down();pg.mouse.move(n1['xe']-3,y,steps=12);pg.mouse.up();pg.keyboard.up('Alt')
  P=J(pg,POS);r['pl1b']=P['notes'][0]['pl']
  # cost of one drag frame vs one full frame (ms, headless)
  r['ms']=J(pg,"(()=>{const t=k=>{const a=performance.now();for(let i=0;i<k;i++){dirty=true;UVT.force=1;drawArr()}return(performance.now()-a)/k};const full=t(10);CPT.dr={n:__c.cd.pe.n[0],mv:true};const fast=t(10);CPT.dr=null;return JSON.stringify({full:+full.toFixed(2),fast:+fast.toFixed(2)})})()")
  r['bar']=E(pg,"!!document.querySelector('#cptBar [data-cpt=\"m:pen\"]')")
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
m1,m2,m3=r['m1'],r['m2'],r['m3']
ok=r['on'] and r['nn']==3 and r['fastDuring'] and not r['fastAfter'] and abs(r['t2']-.25)<.03 and m1['old']['rms']<.02 and abs(m1['new']['hz']-246.9)<4 \
  and abs(m1['n1']['hz']-220)<3 and abs(m1['n3']['hz']-261.6)<4 and r['k3']>1.4 and m2['tail']['rms']>.05 and abs(m2['tail']['hz']-261.6)<5 \
  and r['split'] and r['joinRefused'] and r['pl1']>5 and abs(m3['pen']['hz']-246.9)<5 and r['pl1b']==0 and r['bar'] and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
