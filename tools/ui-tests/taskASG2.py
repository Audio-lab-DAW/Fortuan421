"""Task ASG2: sidechain key for the Transient Shaper and the Resonance Suppressor.
python3 tools/ui-tests/taskASG2.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)
Proves: the keyed twins with the key = the sound itself give the old processors' output bit for bit (so a key only changes what the
detector hears); a kick key ducks a bass's attack (negative Attack) and carves a key tone out of noise (Resonance Suppressor);
both types are in lane K's keyed list, mxScSet sets and clears them, and the Sidechain row shows on the devices."""
# for: task ASG2
import sys,os
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
al.build({'bpm':120,'tracks':[{'name':'Kick','preset':'drums','clips':[{'start':0,'len':4,'notes':[{'p':36,'s':0,'l':.25,'v':.8}]}]},
 {'name':'Bass','preset':'keys','clips':[{'start':0,'len':4,'notes':[]}]}]})
R=al.run;W=al.page.wait_for_timeout;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)) if info else ''))
    if not cond:bad.append(name)
ok('hook and keyed list',R("typeof ASG2_HOOKS==='object'&&MXSCT.trans==='Transient Shaper'&&MXSCT.reson==='Resonance Suppressor'"))
JS=r"""(async()=>{const sr=48000,len=sr;
 const sig=(f)=>{const b=new Float32Array(len);let s=12345;const rnd=()=>{s=(s*1103515245+12345)>>>0;return s/4294967296*2-1};for(let i=0;i<len;i++)b[i]=f(i,rnd);return b};
 const kick=sig((i)=>{const t=(i%12000)/sr;return t<.12?Math.sin(2*Math.PI*(50+120*Math.exp(-t*40))*t)*Math.exp(-t*25)*.9:0});
 const bass=sig((i)=>{const t=i/sr;return Math.sign(Math.sin(2*Math.PI*55*t))*.3*(1-Math.exp(-t*800))});
 const noise=sig((i,r)=>r()*.25),tone=sig((i)=>Math.sin(2*Math.PI*1000*i/sr)*.5);
 async function run(proc,p,input,key){const oc=new OfflineAudioContext(2,len,sr);await wlLoad(oc);const mk=b=>{const B=oc.createBuffer(1,len,sr);B.copyToChannel(b,0);const s=oc.createBufferSource();s.buffer=B;s.start(0);return s};
  const n=new AudioWorkletNode(oc,proc,{numberOfInputs:key?2:1,numberOfOutputs:1,outputChannelCount:[2],channelCount:2,channelCountMode:'explicit',processorOptions:{p}});
  mk(input).connect(n,0,0);if(key)mk(key).connect(n,0,1);n.connect(oc.destination);const r=await oc.startRendering();return r.getChannelData(0).slice()}
 const diff=(a,b)=>{let m=0;for(let i=0;i<a.length;i++)m=Math.max(m,Math.abs(a[i]-b[i]));return m};
 const rms=(a,i0,i1)=>{let s=0;for(let i=i0;i<i1;i++)s+=a[i]*a[i];return Math.sqrt(s/(i1-i0))};
 const out={};
 for(const[nm,pp]of[['plain',{attack:-60,sustain:20}],['focus low + bands',{attack:-50,sustain:0,focus:'low',bands:true,bl:true,bm:false,bh:true}],['look 0',{attack:40,look:0}]]){const p=mdTrSp(Object.assign({speed:1,sens:50,atime:12,rtime:140,mix:100,out:0},pp));
  out['trans same '+nm]=diff(await run('al-trans',p,bass),await run('al-asgtrans',p,bass,bass))}
 const rp={depth:70,sel:1,sharp:8,lo:80,hi:12000,att:10,rel:120,max:18,mode:'hard'};
 out['reson same']=diff(await run('al-reson',rp,noise),await run('al-asgreson',rp,noise,noise));
 out['reson same soft']=diff(await run('al-reson',Object.assign({},rp,{mode:'soft',depth:40}),noise),await run('al-asgreson',Object.assign({},rp,{mode:'soft',depth:40}),noise,noise));
 // kick ducks the bass's attack: energy in the 30 ms after each kick, keyed vs not
 const tp=mdTrSp({attack:-80,sustain:0,speed:1,sens:50,atime:12,rtime:140,mix:100,out:0,look:2});
 const un=await run('al-trans',tp,bass),ky=await run('al-asgtrans',tp,bass,kick);let dmin=0;out.prof=[];for(let j=0;j<40;j++){let a=0,b=0;for(let k=1;k<4;k++){const i0=k*12000+j*96;a+=rms(un,i0,i0+192);b+=rms(ky,i0,i0+192)}const d=20*Math.log10(b/a);out.prof.push(+d.toFixed(1));if(d<dmin)dmin=d}out.duckDb=dmin;
 // the key tone carved out of noise: power at 1 kHz (Goertzel) keyed vs not, and a far band nearly untouched
 const gz=(x,f)=>{const w=2*Math.PI*f/sr,c=2*Math.cos(w);let s1=0,s2=0;for(let i=sr*.3|0;i<len;i++){const s0=x[i]+c*s1-s2;s2=s1;s1=s0}return Math.sqrt(s1*s1+s2*s2-c*s1*s2)};
 const ru=await run('al-asgreson',rp,noise,null),rk=await run('al-asgreson',rp,noise,tone),r0=await run('al-reson',rp,noise);
 let g1=0,g2=0,f1=0,f2=0;for(const f of[990,1000,1010]){g1+=gz(ru,f);g2+=gz(rk,f)}for(const f of[3000,3010,3020]){f1+=gz(ru,f);f2+=gz(rk,f)}out.carveDb=20*Math.log10(g2/g1);out.farDb=20*Math.log10(f2/f1);out.silentKey=rms(ru,sr*.3|0,len);
 return out})()"""
r=al.page.evaluate(JS)
for k in ['trans same plain','trans same focus low + bands','trans same look 0','reson same','reson same soft']:
    ok('keyed twin with key = sound equals the old processor ('+k.replace('trans same ','trans ').replace('reson same','reson')+')',r[k]==0,r[k])
ok('kick key ducks the bass attack by 6 dB or more (deepest 4 ms)',r['duckDb']<=-6,round(r['duckDb'],2))
print('      duck profile (dB per 2 ms):',r['prof'])
ok('key tone carved out of noise by 6 dB or more',r['carveDb']<=-6,round(r['carveDb'],2))
ok('far from the key tone stays within 1.5 dB',abs(r['farDb'])<=1.5,round(r['farDb'],2))
ok('silent key leaves the sound playing',r['silentKey']>.05,round(r['silentKey'],4))
# lane K's machinery: set, show, clear
R("(()=>{const b=S.tracks.find(t=>t.name==='Bass');b.fx=b.fx||[];b.fx.push({id:'asgT',type:'trans',on:true,p:{attack:-50,sustain:0,speed:1,sens:50,atime:12,rtime:140,mix:100,out:0}},{id:'asgR',type:'reson',on:true,p:{depth:50,sel:1,sharp:8,lo:80,hi:12000,att:10,rel:120,max:18,mode:'hard'}});selT=b.id;changed(true);return 1})()")
kick=R("S.tracks.find(t=>t.name==='Kick').id")
r1=R("mxScSet(abxFind('asgT').f,'%s','fx')"%kick);r2=R("mxScSet(abxFind('asgR').f,'%s','pre')"%kick)
ok('mxScSet keys both devices',r1['ok'] and r2['ok'] and R("mxScOk(abxFind('asgT').f)&&abxFind('asgR').f.p.sc.tap==='pre'"),[r1,r2])
ok('key reaches delay compensation (pdc key entries)',R("abxKeys().has('%s')"%kick))
try:
    R("renderFx&&renderFx();1");W(400)
    ok('Sidechain row on both devices',R("['asgT','asgR'].every(id=>{const d=document.querySelector('#fxin [data-id=\"'+id+'\"]');return d&&d.querySelector('.mxscb.set')})"))
except Exception as e: ok('Sidechain row on both devices',False,str(e)[:120])
ok('mxScSet clears',R("mxScSet(abxFind('asgT').f,null).ok&&!abxFind('asgT').f.p.sc"))
print('taskASG2: %s'%('PASS' if not bad else 'FAIL '+', '.join(bad)))
al.stop();sys.exit(1 if bad else 0)
