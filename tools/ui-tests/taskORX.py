"""Task ORX (12 Dec 2026): Orbit with real orbit mechanics, dust hits and transits, the Grit wave, the orbit chart and the new presets.
python3 tools/ui-tests/taskORX.py [index.html] [out dir]"""
# for: task ORX
import sys,os,json
import numpy as np
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
N=[0];FAIL=[]
def ok(c,what,info=''):
    N[0]+=1;print(('ok    ' if c else 'FAIL  ')+what,info)
    if not c:FAIL.append(what)
al.build({'bpm':120,'tracks':[{'name':'O','preset':'orb','clips':[{'start':0,'len':16,'notes':[{'p':60,'s':0,'l':8,'v':.9}]}]}]})
al.run("selT=S.tracks[0].id;renderFx();1");al.page.wait_for_timeout(700)
R=lambda js:json.loads(al.run("JSON.stringify("+js+")"))
def preset(k,extra=None):al.run("(()=>{const I=S.tracks[0].inst;Object.assign(I,orbParams(%s),%s);delete I.balls;delete I.bm;orbPush(I);renderFx()})();1"%(json.dumps(k),json.dumps(extra or {})))
# 1. the physics: circles stay circles, Shape 0 goes down to the star and no further, Shape 100 stays inside 1.25, nothing is ever lost
ph=R("""(()=>{const C=orbPhys(),out={};const run=(o,secs)=>{const P=Object.assign(orbPar(orbParams('sun'),1),o),F=C.field(4242),dt=64/44100;let lo=9,hi=0,bad=0,hits=0;for(let i=0;i<secs/dt;i++){C.step(F,P,dt);for(let k=0;k<16;k++){if(!F.on[k])continue;const r=Math.hypot(F.x[k],F.y[k]);if(!(r>=0))bad++;if(r<lo)lo=r;if(r>hi)hi=r;if(F.imp[k]>0)hits++}}return{lo,hi,bad,hits,rs:C.rs(P)}};
 out.circle=run({kick:.5,n:1},20);out.dive=run({kick:0,n:6},20);out.wide=run({kick:1,n:6},20);out.pull=run({n:16,mag:1,rm:1,spd:4,kick:.3},60);out.dust=run({dust:.5},5);out.transit=run({trn:1},10);out.none=run({},5);return out})()""")
ok(ph['circle']['hi']-ph['circle']['lo']<.01,'Shape 50%: a circle stays a circle',ph['circle'])
ok(ph['dive']['lo']>ph['dive']['rs']*.9,'Shape 0%: the balls dive to the star and not into it',ph['dive'])
ok(ph['wide']['hi']<=1.26,'Shape 100%: the far point stays within 1.25',ph['wide'])
ok(ph['pull']['bad']==0 and ph['pull']['hi']<=1.31,'16 balls pulling each other at speed 400%: no ball is lost',ph['pull'])
ok(ph['dust']['hits']>100 and ph['transit']['hits']>5 and ph['none']['hits']==0,'Dust and Transit make hits, without them there are none',[ph['dust']['hits'],ph['transit']['hits'],ph['none']['hits']])
# 2. the sound: a plain preset has no clicks, Dust adds them, Steady 0 with no hits is silent, every new preset sounds
def render():
    x,sr=al.render(b0=0,b1=8);m=x.mean(0);return x,m
def hi(m):
    s=np.abs(np.fft.rfft(m[:88200]));f=np.fft.rfftfreq(88200,1/44100);return float((s[f>9000]**2).sum()/((s**2).sum()+1e-20))
preset('sun');x,m=render();h0=hi(m);ok(np.isfinite(x).all() and np.abs(x).max()>.05,'Solar system sounds',round(float(np.abs(x).max()),3))
preset('sun',{'dust':60,'dsz':10,'clk':100});x,m=render();h1=hi(m);ok(h1>h0*20+1e-6,'Dust adds clicks (energy above 9 kHz)',[h0,h1])
preset('sun',{'std':0});x,m=render();ok(np.abs(x).max()<1e-4,'Steady 0% without hits is silent',float(np.abs(x).max()))
preset('sun',{'cw':'4','mw':'4'});x,m=render();ok(np.isfinite(x).all() and np.abs(x).max()>.05,'the Grit wave sounds')
new=['geiger','campfire','embers','vinyl','sparks','hail','pulsar','static','rust','tape','shards','gravel','mercury','magneto','decay']
ok(all(R("!!ORBPRE[%s]"%json.dumps(k)) for k in new),'the 15 new presets are in the list')
bad=[]
for k in new:
    preset(k);x,m=render();pk=float(np.abs(x).max())
    if not np.isfinite(x).all() or pk<.02 or pk>1.2:bad.append((k,round(pk,3)))
ok(not bad,'every new preset sounds and stays below full scale',bad)
old=R("Object.keys(ORBPRE).filter(k=>!%s.includes(k)).length"%json.dumps(new));ok(old>=25,'the earlier presets are still there',old)
# 3. the device: five tabs, nothing outside the device, the chart draws, the old picture is one switch away
D='.dev.idev.pbx';preset('campfire')
for t in 'ovptf':
    al.run("S.tracks[0].inst.otab='%s';renderFx();1"%t);al.page.wait_for_timeout(250)
    out=R("(()=>{const d=document.querySelector('%s'),B=d.getBoundingClientRect(),bad=[];for(const el of d.querySelectorAll('[data-c],button,select')){const r=el.getBoundingClientRect();if(!r.width)continue;if(r.left<B.left-1||r.right>B.right+1||r.top<B.top-1||r.bottom>B.bottom+1)bad.push((el.textContent||el.dataset.c||'').trim().slice(0,14))}return bad})()"%D)
    ok(not out,'tab %s: every control is inside the device'%t,out)
al.page.wait_for_timeout(500)
px=R("(()=>{const cv=fxin.querySelector('canvas.ivz[data-k=orb_main]'),g=cv.getContext('2d'),d=g.getImageData(0,0,cv.width,cv.height).data;let lit=0;for(let i=0;i<d.length;i+=16)if(d[i]+d[i+1]+d[i+2]>90)lit++;return{lit,hits:(orbDraw.H.get(S.tracks[0].inst)||[]).length}})()")
ok(px['lit']>200 and px['hits']==8,'the chart is drawn with its eight balls',px)
al.run("UI.orxX=false;1");al.page.wait_for_timeout(400);ok(not al.errors,'UI.orxX=false: the old picture draws without errors',al.errors[:2]);al.run("UI.orxX=true;1")
al.run("S.tracks[0].inst.otab='p';renderFx();1");al.page.wait_for_timeout(250);al.page.select_option(D+' select[data-obs=seed]','7');al.page.wait_for_timeout(200)
ok(R("S.tracks[0].inst.seed")==7,'the Seed list sets a number',R("S.tracks[0].inst.seed"))
ok(not al.errors,'no page errors',al.errors[:3]);al.stop()
print('%d checks, %d failed'%(N[0],len(FAIL)));sys.exit(1 if FAIL else 0)
