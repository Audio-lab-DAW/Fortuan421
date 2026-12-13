# for: task CPE
# Pitch Editor clip device (Ilja, 13 Dec 2026): python3 tools/ui-tests/taskCPE.py index.html [shot.png]
# 1. Find the notes on a sung-like line (A3 with vibrato, a flat B3, C4): three notes at the right pitches; nothing changed = the plain audio
# 2. Retune note 1 by +3 st renders once: about 261.6 Hz, the untouched third note stays sample-identical
# 3. Snap to scale, Vibrato 0 (less wobble), Formant (pitch kept), Gain -6 dB; the dock shows the device and the large window opens
import subprocess,time,sys,os,json
from playwright.sync_api import sync_playwright
src=sys.argv[1] if len(sys.argv)>1 else 'index.html';shot=sys.argv[2] if len(sys.argv)>2 else None;site='/tmp/cpe/site';os.makedirs(site,exist_ok=True)
s=open(src,encoding='utf-8').read();assert 'window.UPD_HOOKS={' in s
open(site+'/index.html','w',encoding='utf-8').write(s.replace('window.UPD_HOOKS={','window.__E=(c)=>eval(c);window.UPD_HOOKS={',1))
subprocess.run(['pkill','-f','http.server 8797'],stderr=subprocess.DEVNULL)
srv=subprocess.Popen(['python3','-m','http.server','8797','-d',site],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);time.sleep(1)
SET=r"""(async()=>{const sl=ms=>new Promise(r=>setTimeout(r,ms));ensureCtx();const sr=44100,n=sr*3,ab=ctx.createBuffer(2,n,sr);
 const L=ab.getChannelData(0),R=ab.getChannelData(1);let ph=0;
 for(let i=0;i<n;i++){const t=i/sr;let f=0;if(t<.95)f=220*Math.pow(2,.3/12*Math.sin(2*Math.PI*5.5*t));else if(t>1.05&&t<1.95)f=246.94*Math.pow(2,-.3/12);else if(t>2.05&&t<2.95)f=261.63;
  let v=0;if(f){ph+=2*Math.PI*f/sr;for(let h=1;h<=8;h++)v+=Math.sin(h*ph)/h*(h===3?1.6:1);v*=.25}L[i]=v;R[i]=v*.9}
 const id=addBuf(ab);const A=mkTrack('audio',null,'Vox','#5a8ad0');S.tracks=[A];S.bpm=120;PR.root=9;PR.scale='minor';
 const c={id:'v1',start:0,len:6,off:0,buf:id,dur:3,name:'Voice'};A.clips=[c];selT=A.id;changed(false);
 const base=srcView(c).buf,R0={};selC='v1';cdvSelCheck();await sl(300);R0.offCard=!!fxin.querySelector('.cpedev.cpeoff [data-cpea=find]');
 fxin.querySelector('[data-cpea=find]').click();for(let k=0;k<100&&!(c.cd.pe&&c.cd.pe.f);k++)await sl(100);
 const pe=c.cd.pe;R0.notes=pe.n.map(q=>[+q.s.toFixed(2),+q.e.toFixed(2),+q.p.toFixed(2)]);R0.plain=srcView(c).buf===base;
 const hz=(b,t0,t1)=>{const x=b.getChannelData(0),a=Math.round(t0*sr),N=Math.round((t1-t0)*sr);let best=0,bv=-1;const cr=[];for(let T=60;T<400;T++){let s=0,e=0;for(let i=0;i<N;i+=2){s+=x[a+i]*x[a+i+T];e+=x[a+i+T]*x[a+i+T]}const v=s/Math.sqrt(e+1e-9);cr[T]=v;if(v>bv)bv=v}for(let T=61;T<399;T++)if(cr[T]>=.93*bv&&cr[T]>=cr[T-1]&&cr[T]>=cr[T+1]){best=T;break}
   const c0=best;const f=T=>{let s=0;for(let i=0;i<N;i+=2)s+=x[a+i]*x[a+i+T];return s};const y0=f(c0-1),y1=f(c0),y2=f(c0+1),d=y0+y2-2*y1;return sr/(c0+(d?(y0-y2)/(2*d):0))};
 const wait=async()=>{await sl(50);for(let k=0;k<150;k++){const v=srcView(c);if(!cdvBusy(c)&&v.buf!==base&&!CDV.pend.size)return v;await sl(100)}return srcView(c)};
 const N1=pe.n.find(q=>q.s<.5&&q.e>.5),N2=pe.n.find(q=>q.s<1.5&&q.e>1.5),N3=pe.n.find(q=>q.s<2.5&&q.e>2.5);R0.three=!!(N1&&N2&&N3);
 R0.base={a:+hz(base,.3,.7).toFixed(1),b:+hz(base,1.3,1.7).toFixed(1)};
 N1.d=+(60-N1.p).toFixed(3);changed(false);let v=await wait();R0.up3={hz:+hz(v.buf,.3,.7).toFixed(1),want:261.6,len:v.buf.length===n};
 {const x=v.buf.getChannelData(0),y=base.getChannelData(0);let same=true;for(let i=Math.round(2.2*sr);i<Math.round(2.9*sr);i++)if(x[i]!==y[i]){same=false;break}R0.untouchedSame=same;
  let same2=true;for(let i=Math.round(1.3*sr);i<Math.round(1.8*sr);i++)if(x[i]!==y[i]){same2=false;break}R0.note2Same=same2}
 cpeApply(pe,{snap:1},[N2]);R0.snapD=+N2.d.toFixed(2);changed(false);v=await wait();R0.snapHz=+hz(v.buf,1.3,1.7).toFixed(1);
 const wob=b=>{const o=[];for(let t=.2;t<.8;t+=.03)o.push(hz(b,t,t+.04));const m=o.reduce((a,b)=>a+b)/o.length;return Math.sqrt(o.reduce((a,b)=>a+(b-m)**2,0)/o.length)};
 R0.wobBase=+wob(base).toFixed(2);N1.d=0;N1.vb=0;changed(false);v=await wait();R0.wobFlat=+wob(v.buf).toFixed(2);delete N1.vb;
 N3.fm=4;changed(false);v=await wait();R0.fmHz=+hz(v.buf,2.3,2.7).toFixed(1);delete N3.fm;
 N3.g=-6;changed(false);v=await wait();{const rm=(b,a,z)=>{const x=b.getChannelData(0);let s=0;for(let i=Math.round(a*sr);i<Math.round(z*sr);i++)s+=x[i]*x[i];return Math.sqrt(s)};R0.gain=+(rm(v.buf,2.3,2.7)/rm(base,2.3,2.7)).toFixed(3)}
 renderFx();await sl(400);R0.dock=!!fxin.querySelector('.cpedev .cpecv');fxin.querySelector('[data-cpetab=correct]').click();await sl(100);R0.correctTab=!!fxin.querySelector('[data-cpea=snap]');
 fxin.querySelector('[data-cpetab=note]').click();await sl(100);
 const cvv=fxin.querySelector('.cpecv');R0.drawn=!!cvv&&cvv.width>100;
 fxin.querySelector('[data-cpea=big]').click();await sl(300);R0.win=!!document.querySelector('.cpewin .cpecv');cpeWin(false);
 c.cd.pe.n.forEach(q=>{q.d=0;delete q.vb;q.g=0;q.fm=0});changed(false);R0.clearedPlain=srcView(c).buf===base;
 N1.d=2;changed(false);await wait();renderFx();await sl(400);
 return JSON.stringify(R0)})()"""
with sync_playwright() as p:
  b=p.chromium.launch(executable_path=os.environ.get('AL_CHROME','/usr/bin/google-chrome'),args=['--autoplay-policy=no-user-gesture-required'])
  pg=b.new_context(service_workers='block',viewport={'width':1500,'height':900}).new_page();errs=[];pg.on('pageerror',lambda e:errs.append(str(e)[:200]))
  pg.goto('http://localhost:8797/index.html');pg.wait_for_timeout(6000)
  r=json.loads(pg.evaluate("c=>__E(c)",SET))
  if shot:
    el=pg.query_selector('#fxin .cpedev')
    if el:
      bb=el.bounding_box();pg.screenshot(path=shot,clip={'x':max(0,bb['x']-10),'y':max(0,bb['y']-40),'width':min(1480,bb['width']+20),'height':bb['height']+50})
  b.close()
srv.kill()
print(json.dumps(r,indent=1),errs[:3])
ok=r['offCard'] and r['three'] and r['plain'] and abs(r['up3']['hz']-261.6)<4 and r['up3']['len'] and r['untouchedSame'] and r['note2Same'] and abs(r['snapD']-.3)<.1 and abs(r['snapHz']-246.9)<4 \
  and r['wobFlat']<r['wobBase']*.5 and abs(r['fmHz']-261.6)<4 and abs(r['gain']-.501)<.06 and r['dock'] and r['correctTab'] and r['drawn'] and r['win'] and r['clearedPlain'] and not errs
print('PASS' if ok else 'FAIL');sys.exit(0 if ok else 1)
