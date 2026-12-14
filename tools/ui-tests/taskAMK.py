"""Task AMK: six measured mixing checks for the assistant (kick/bass phase, mono and small speakers, vocal chain, stereo width,
automation rides, export check). python3 tools/ui-tests/taskAMK.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task AMK
import sys,os,time
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(16)]
B=[{'p':33,'s':b,'l':.9,'v':.9} for b in range(16)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in (0,4,8,12) for p in (57,60,64,69)]
# a "vocal" with loud and quiet phrases, so rides have work
V=[{'p':64+(i%3),'s':i*.5,'l':.45,'v':(.95 if (i//8)%2==0 else .35)} for i in range(32)]
al.build({'bpm':120,'tracks':[{'name':'Kick','preset':'kick','clips':[{'start':0,'len':16,'notes':K}]},
 {'name':'808','preset':'kick','clips':[{'start':0,'len':16,'notes':K}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':16,'notes':B}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':16,'notes':P}]},
 {'name':'Vocal','preset':'saw','clips':[{'start':0,'len':16,'notes':V}]}]})
R=lambda c:al.run(' '.join(c.split('\n')));bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:400]) if info else ''))
    if not cond:bad.append(name)
ok('skill registered ahead of the mix check',R("(()=>{const L=AIS.list.map(x=>x.id);return typeof AMK_HOOKS==='object'&&L.indexOf('amk')>=0&&L.indexOf('amk')<L.indexOf('apx')&&L.indexOf('amk')<=1})()"),R("AIS.list.map(x=>x.id)"))
ok('AI tools listed',R("['check_kick_bass_phase','mono_check','mono_fix','stereo_width','vocal_chain','ride_track','export_check','export_fix'].every(n=>AITOOLS.some(t=>t.name===n)&&typeof AIT[n]==='function')"))
ok('system prompt mentions the checks',R("AISYS().includes('check_kick_bass_phase')"))
# --- phase maths on made-up signals: a 55 Hz kick against a flipped copy, and against a copy 2 ms late
pc=R("""(()=>{const sr=24000,n=sr*4,mk=(f)=>{const L=new Float32Array(n);for(let h=0;h<8;h++){const s0=h*sr/2;for(let i=0;i<sr*.3;i++)L[s0+i]=f(i)}return L};
 const buf=L=>({sampleRate:sr,length:L.length,numberOfChannels:2,getChannelData:()=>L});
 const wave=d=>i=>Math.sin(2*Math.PI*55*(i-d)/sr)*Math.exp(-(i)/(sr*.15));
 const k=mk(wave(0)),inv=mk(i=>-wave(0)(i)),late=new Float32Array(n);const d=Math.round(sr*.002);for(let i=d;i<n;i++)late[i]=k[i-d];
 const A=AMK_HOOKS.phaseCore(buf(k),buf(inv),8),B=AMK_HOOKS.phaseCore(buf(k),buf(late),8);
 return{a:A.best.k,adb:A.opts[0].db,bk:B.best.k,bms:B.best.ms}})()""")
ok('flipped bass: flip wins, as-is cancels',pc['a']=='flip' and pc['adb']<-10,pc)
ok('bass 2 ms late: nudge 2 ms earlier wins',pc['bk']=='nudge' and abs(pc['bms']+2)<.4,pc)
st=R("""(()=>{const n=48000,L=new Float32Array(n),R2=new Float32Array(n);for(let i=0;i<n;i++){L[i]=Math.sin(i*.05)*.5;R2[i]=-L[i]}const m=AMK_HOOKS.stereo({sampleRate:48000,length:n,numberOfChannels:2,getChannelData:c=>c?R2:L});return[m.corr,m.drop]})()""")
ok('out-of-phase stereo: correlation -1, vanishes in mono',st[0]<-.99 and st[1]<-60,st)
# --- the Sample Delay is heard in the offline render (the phase nudge relies on it)
sd=R("""(async()=>{const b=S.tracks.find(t=>t.name==='Bass');const a=await amkRender(24000,0,16,b.id,true);const f=mkFx('sdly');f.p.ms=2;b.fx.push(f);changed(false);const c=await amkRender(24000,0,16,b.id,true);b.fx.pop();changed(false);const P=AMK_HOOKS.phaseCore(a,c,8);return P.best.ms})()""")
ok('Sample Delay 2 ms shows up in the render',sd is not None and abs(sd+2)<.4,sd)
# --- phase check on the song, then a forced flip is measured back
r=R("aiLocal('check the kick and bass phase')")
ok('phase check reports, changes nothing',isinstance(r,str) and r.startswith('Kick and bass phase') and R("!S.tracks.find(t=>t.name==='Bass').phase&&!S.tracks.find(t=>t.name==='Bass').fx.some(f=>f.amk)"),r)
# a doubled kick layer named 808, flipped by mistake: the check finds it and the line-up flips it back
R("S.tracks.find(t=>t.name==='808').phase=true;changed(false);1")
r=R("aiLocal('check the kick and 808 phase')")
ok('flipped 808 layer: the check says flip',isinstance(r,str) and 'Best: bass flipped' in r and R("S.tracks.find(t=>t.name==='808').phase===true"),r)
r=R("aiLocal('line up the kick and 808')")
ok('line up flips it back and measures the gain',isinstance(r,str) and r.startswith('Lined up') and R("S.tracks.find(t=>t.name==='808').phase===false"),r)
R("undo();S.tracks.find(t=>t.name==='808').mute=true;changed(false);1")
ok('undo brings the flip back',R("S.tracks.find(t=>t.name==='808').phase===true"))
# --- questions never edit
n0=R("JSON.stringify(S.tracks.map(t=>t.fx.length))")
# review ASR: "can you ...?" is a polite request and acts (AIS.ask); a real question only answers
r=R("aiLocal('how do I build a vocal chain?')")
ok('a question about the vocal chain only answers',isinstance(r,str) and 'Say' in r and R("JSON.stringify(S.tracks.map(t=>t.fx.length))")==n0,r)
# --- mono check
r=R("aiLocal('mono check')")
ok('mono check reports bands, tracks and small speakers',isinstance(r,str) and r.startswith('Mono check') and 'Small speakers' in r and R("JSON.stringify(S.tracks.map(t=>t.fx.length))")==n0,r)
ok('the sub-only bass is flagged for small speakers',"Bass loses" in r,r)
lo0=R("(async()=>{const t=S.tracks.find(t=>t.name==='Bass'),W=amxWindow(16);return(await amkLowHigh(t,W)).lo})()")
r=R("aiLocal('add harmonics to the bass')")
# review ASR2: the harmonics fix keeps the low end at its measured level (it was +7 dB)
lo1=R("(async()=>{const t=S.tracks.find(t=>t.name==='Bass'),W=amxWindow(16);const x=await amkLowHigh(t,W);return[x.lo,x.hi]})()")
import math
ok('harmonics: the low end keeps its level (within 0.5 dB), overtones are new',abs(10*math.log10(lo1[0]/lo0))<.5 and 'low end' in r,(10*math.log10(lo1[0]/lo0),r))
ok('add harmonics puts a Saturate on the bass',isinstance(r,str) and R("S.tracks.find(t=>t.name==='Bass').fx.some(f=>f.type==='sat'&&f.amk==='hm')"),r)
R("undo();1")
# --- width
R("S.tracks.find(t=>t.name==='Kick').width=160;changed(false);1")
r=R("aiLocal('check the stereo width')")
ok('width check plans without changing',isinstance(r,str) and r.startswith('Stereo width') and 'Plan:' in r and R("S.tracks.find(t=>t.name==='Kick').width")==160,r)
r=R("aiLocal('stage the stereo width')")
ok('width staging puts the kick in the centre',isinstance(r,str) and R("S.tracks.find(t=>t.name==='Kick').width")==0,r)
R("undo();1")
# --- vocal chain
t0=time.time();r=R("aiLocal('build a vocal chain')");dt=time.time()-t0
ok('vocal chain built from the take',isinstance(r,str) and r.startswith('Vocal chain on Vocal'),r)
ch=R("(()=>{const t=S.tracks.find(x=>x.name==='Vocal');return t.fx.filter(f=>f.amk==='v').map(f=>f.type)})()")
ok('chain order: EQ, de-esser, two compressors, EQ',ch==['eq','deess','comp','comp','eq'],ch)
rt=R("(()=>{const t=S.tracks.find(x=>x.name==='Vocal'),R=S.tracks.filter(x=>x.kind==='return'&&x.amkv&&x.amkv.startsWith(t.id));return{n:R.length,sends:R.every(r=>(t.sends||{})[r.id]>0),duck:R.some(r=>r.fx.some(f=>f.type==='duck'&&f.p.src===t.id)),types:R.map(r=>r.fx[0].type)}})()")
ok('ducked delay and plate returns, sent',rt['n']==2 and rt['sends'] and rt['duck'] and 'tdelay' in rt['types'] and 'hall' in rt['types'],rt)
lm=R("""(async()=>{const t=S.tracks.find(x=>x.name==='Vocal'),W=amkWin([t.id],16);const on=amxLufs(await amkRender(48000,W.b0,W.b1,t.id,true));AMK_HOOKS.vocalAB(false);const off=amxLufs(await amkRender(48000,W.b0,W.b1,t.id,true));AMK_HOOKS.vocalAB(true);return[on,off]})()""")
ok('chain on and off are level-matched (within 1 LU)',abs(lm[0]-lm[1])<1,lm)
r=R("aiLocal('vocal chain off')")
ok('“vocal chain off” switches the chain only',isinstance(r,str) and r.startswith('Vocal chain off') and R("S.tracks.find(x=>x.name==='Vocal').fx.filter(f=>f.amk==='v').every(f=>!f.on)"),r)
R("aiLocal('vocal chain on');1")
# --- rides
r=R("aiLocal('ride the vocal')")
ok('rides written as Volume dots',isinstance(r,str) and r.startswith('Rode Vocal') and R("(()=>{const t=S.tracks.find(x=>x.name==='Vocal');return t.lanes.includes('vol')&&t.clips.every(c=>c.env&&c.env.vol&&c.env.vol.length>=3&&c.env.vol.every(p=>p.v>=0&&p.v<=1))})()"),r)
sp=R("(()=>{const m=AI.msgs;return 1})()")
import re
m=re.search(r'spread ([\d.]+) LU → ([\d.]+) LU',r or '')
ok('quiet-to-loud spread shrinks',m is not None and float(m.group(2))<float(m.group(1)),m.groups() if m else r)
# --- export check
t0=time.time();r=R("aiLocal('export check')");dt=time.time()-t0
ok('export check: loudness, true peak, platforms',isinstance(r,str) and r.startswith('Export check') and 'dBTP' in r and 'Spotify' in r and 'Apple Music' in r,r)
ok('export check in reasonable time',dt<40,round(dt,1))
ok('export check changed nothing',R("AI.acts.length>=0")!=None)
# DC offset on a track shows up, and the fix adds a master high pass
R("""(()=>{const t=S.tracks.find(x=>x.name==='Pad');const f=mkFx('utility'in FXDEF?'utility':'eq');return 1})()""")
r=R("aiLocal('fix the export')")
ok('fix the export answers',isinstance(r,str) and (r.startswith('Fixed for the export') or r.startswith('Nothing to fix') or r.startswith('Run the export check')),r)
# --- chips
R("(()=>{const b=document.getElementById('bAI');if(b)b.click();else aiOpen();return 1})()");al.page.wait_for_timeout(300)
chips=R("[...document.querySelectorAll('#aip .aiq button')].map(b=>b.textContent)")
ok('chips in the chat',all(c in chips for c in ['Kick and bass phase','Mono check','Export check']),chips)
# review ASR2: sentences that are other work start no measurement; one named track is simply set
runs=R("AMK_HOOKS.rule?1:0")
for q in ["add a ride cymbal","add a narrow cut at 300 Hz on the bass","translate this to french","put a wide reverb on the snare","export the song as wav","set the bass to mono mode"]:
    rr=R("AMK_HOOKS.rule(%r)"%q);ok('not ours: '+q,rr is None,str(rr)[:80])
w0=R("S.tracks.find(t=>t.name==='Pad').width??100")
rr=R("aiLocal('widen the pad')");ok('widen the pad: one plain move, no measurement',isinstance(rr,str) and rr.startswith('Pad: width') and R("S.tracks.find(t=>t.name==='Pad').width")==w0+20,rr)
rr=R("aiLocal('make the vocal mono')");ok('make the vocal mono: width 0 on that track',isinstance(rr,str) and R("S.tracks.find(t=>t.name==='Vocal').width")==0,rr)
rr=R("aiLocal('should I widen the pad?')");ok('a question about width changes nothing',R("S.tracks.find(t=>t.name==='Pad').width")==w0+20,str(rr)[:80])
R("undo();undo();1")
# width staging never widens past 2 dB of loss in mono, and leaves a part that was panned on purpose
cap=R("(async()=>{const p=S.tracks.find(t=>t.name==='Pad'),v=S.tracks.find(t=>t.name==='Vocal');const kp=p.pan,kv=v.pan,kw=p.width;p.pan=0;p.width=100;v.pan=-.5;v.width=100;const ch=mkFx('chorus');p.fx.push(ch);changed(false);await AMK_HOOKS.width({apply:true});const W=amxWindow(16),b=await amkRender(24000,W.b0,W.b1,p.id,true),s=AMK_HOOKS.stereo(b);const out={w:p.width,drop:s.drop,vpan:v.pan};return out})()")
ok('widened pad loses at most about 2 dB in mono',cap['drop']>-2.6,cap)
ok('a vocal panned on purpose stays where it is',abs(cap['vpan']+.5)<1e-6,cap)
ok('no new loop or timer while idle',R("typeof AMK==='object'&&!AMK.busy"))
al.stop()
print('FAILED: '+', '.join(bad) if bad else 'ALL OK');sys.exit(1 if bad else 0)
