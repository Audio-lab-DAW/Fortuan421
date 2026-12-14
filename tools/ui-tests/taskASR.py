"""Task ASR: the review of the assistant's skills (docs/assistant/skills-review.md). Checks what the review fixed: questions never
edit or analyse, the analysis never starts by itself, tracks are heard before the master chain, tonal balance per Hz, the master
reaches its target with level-matched stages, gain staging keeps the whole song's balance, glue variants play at equal loudness,
key words and the drill groove.   python3 tools/ui-tests/taskASR.py [index.html]   (AL_CHROME=/usr/bin/google-chrome locally)"""
# for: task ASR
import sys,os,json
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','remake'))
if os.environ.get('AL_CHROME'):
    from playwright.sync_api._generated import BrowserType
    _l=BrowserType.launch
    BrowserType.launch=lambda self,**k:_l(self,executable_path=os.environ['AL_CHROME'],**k)
from alab import AudioLab
al=AudioLab(sys.argv[1] if len(sys.argv)>1 else 'index.html');al.start()
K=[{'p':36,'s':b,'l':.25,'v':.95} for b in range(32)]
C=[{'p':39,'s':b,'l':.2,'v':.9} for b in range(1,32,2)]
H=[{'p':42,'s':b*.25,'l':.1,'v':.6 if b%2 else .8} for b in range(128)]
B=[{'p':33+(b//4%2)*5,'s':b+.5,'l':.4,'v':.9} for b in range(32)]
P=[{'p':p,'s':s,'l':3.9,'v':.7} for s in range(0,32,4) for p in (57,60,64,69)]
L=[{'p':72+(i%5),'s':i*.5,'l':.45,'v':.85} for i in range(64)]
al.build({'bpm':124,'tracks':[{'name':'Kick','preset':'kick','clips':[{'start':0,'len':32,'notes':K}]},
 {'name':'Clap','preset':'drums','clips':[{'start':0,'len':32,'notes':C}]},
 {'name':'Hats','preset':'drums','clips':[{'start':0,'len':32,'notes':H}]},
 {'name':'Bass','preset':'sub','clips':[{'start':0,'len':32,'notes':B}]},
 {'name':'Pad','preset':'pad','clips':[{'start':0,'len':32,'notes':P}]},
 {'name':'Lead','preset':'saw','clips':[{'start':0,'len':32,'notes':L}]},
 {'name':'Outro bell','preset':'pluck','clips':[{'start':160,'len':8,'notes':[{'p':72,'s':0,'l':1,'v':.8}]}]}]})
R=al.run;bad=[]
def ok(name,cond,info=''):
    print(('ok    ' if cond else 'FAIL  ')+name+(('  '+str(info)[:300]) if info else ''))
    if not cond:bad.append(name)
sig="JSON.stringify([S.tracks.map(t=>[t.vol,t.trim||0,t.fx.length,t.clips.length]),(S.mfx||[]).length,S.tracks.length])"
# 1 the analysis never starts by itself: opening the chat, drawing it, selecting tracks, the Song card
R("aiOpen(true);aiRender();selectTrack(S.tracks[2].id);aiRender();1")
al.page.wait_for_timeout(600)
ok('opening the chat and selecting tracks starts no analysis',R("AMX_HOOKS.runs()")==0,R("AMX_HOOKS.runs()"))
# 2 questions never edit and never analyse
for q in ['what is mastering?','why is my mix muddy?','how do I make a trap beat?','what chords go with A minor?','is my master too loud?',
          'should I sidechain the bass to the kick?','what does glue the drums mean?','should I fix the gain staging?','select the master track']:
    s0=R(sig);r=R("Promise.resolve(aiLocal(%s))"%json.dumps(q))
    ok('question changes nothing: '+q,R(sig)==s0 and R("AMX_HOOKS.runs()")==0 and isinstance(r,str) and len(r)>20,r)
r=R("aiLocal('what chords go with A minor?')");ok('a key question lists the chords of the key','Am' in r and 'Dm' in r and 'VII' in r,r)
ok('"in a jazz style" is not the key of A',R("acmKeyIn('write chords in a jazz style')===null&&acmKeyIn('chords in a minor').root===9&&acmKeyIn('chords in a minor').minor===true&&acmKeyIn('chords in f# for 8 bars').root===6"))
ok('"can you …" is a request, not a question',R("AIS.ask('can you write trap drums')===false&&AIS.ask('how about a house beat')===false&&AIS.ask('should I master it')===true"))
# 3 tonal balance: a spectrum falling 4.5 dB per octave reads as balanced (was: always +2 dB lows, -2 dB highs)
t=R("""(()=>{const sr=48000,N=1<<19,re=new Float64Array(N),im=new Float64Array(N);let s=1234567;const rnd=()=>{s^=s<<13;s^=s>>>17;s^=s<<5;return((s>>>0)/4294967296)};
 for(let k=1;k<N/2;k++){const f=k*sr/N,a=f<20?0:Math.pow(f/1000,-4.5/6.0206),ph=2*Math.PI*rnd();re[k]=a*Math.cos(ph);im[k]=-a*Math.sin(ph);re[N-k]=re[k];im[N-k]=-im[k]}
 fftIP(re,im);let mx=0;for(let i=0;i<N;i++)mx=Math.max(mx,Math.abs(re[i]));const b=new AudioBuffer({numberOfChannels:2,length:N,sampleRate:sr});for(let c=0;c<2;c++){const x=b.getChannelData(c);for(let i=0;i<N;i++)x[i]=re[i]/mx*.5}
 const D=AMX_HOOKS.measure(b).den,FC=AMX_BANDS.map(b=>Math.sqrt(b[1]*b[2])),line=k=>D[5]-4.5*Math.log2(FC[k]/FC[5]);return[(D[0]+D[1])/2-(line(0)+line(1))/2,(D[7]+D[8])/2-(line(7)+line(8))/2]})()""")
ok('a -4.5 dB/octave spectrum reads flat (lows, highs within 1.5 dB)',abs(t[0])<1.5 and abs(t[1])<1.5,t)
# 4 mix check, then mastering: target reached, stages level-matched, tracks heard before the master chain
r=R("aiLocal('check my mix')");ok('mix check runs when asked',isinstance(r,str) and r.startswith('I listened') and R("AMX_HOOKS.runs()")==1,r)
pk0=R("AMX_HOOKS.last().tracks.map(t=>t.peak)");mix0=R("AMX_HOOKS.last().bus.lufs")
r=R("aiLocal('master it for house')");ok('master reply',isinstance(r,str) and r.startswith('Mastered for house'),r)
m=R("""(async()=>{const li=S.mfx.find(f=>f.apx&&f.type==='limit'),W=AMX_HOOKS.window(16),h=async()=>AMX_HOOKS.measure(await renderMix(48000,W.b0,W.b1,0,false,null,false));const full=await h();li.on=false;const pre=await h();li.on=true;return{full:full.lufs,peak:full.peak,pre:pre.lufs,ceil:li.p.ceil}})()""")
ok('master within 0.7 LU of the -8 LUFS target',abs(m['full']+8)<=.7,m)
ok('peak under the ceiling',m['peak']<=m['ceil']+.15,m)
ok('everything before the limiter is level-matched to the mix (within 1 LU)',abs(m['pre']-mix0)<=1,(m['pre'],mix0))
r=R("aiLocal('level match')");lm=R("(async()=>{const W=AMX_HOOKS.window(16);return AMX_HOOKS.measure(await renderMix(48000,W.b0,W.b1,0,false,null,false)).lufs})()")
ok('level match plays the master at the mix loudness (within 0.7 LU)',abs(lm-mix0)<=.7,(lm,mix0,r))
R("aiLocal('full loudness')");ok('full loudness restores the limiter output',R("S.mfx.find(f=>f.apx&&f.type==='limit').p.out")==0)
R("aiLocal('check my mix')");pk1=R("AMX_HOOKS.last().tracks.map(t=>t.peak)")
ok('track levels are measured before the master chain',all(abs(a-b)<.3 for a,b in zip(pk0,pk1)),(pk0,pk1))
ok('"master" in a sentence is not an order to master',R("(()=>{const n=S.mfx.length,id=S.mfx[0].id;const r=aiLocal('select the master track');return typeof r==='string'&&S.mfx.length===n&&S.mfx[0].id===id})()"))
# 5 gain staging moves every source track, also one that rests in the bars heard
R("S.mfx=[];S.tracks.forEach(t=>{t.vol=1;t.trim=0});1")
r=R("aiLocal('fix gain staging')");tr=R("S.tracks.map(t=>t.trim||0)")
ok('gain staging: one offset on every track, resting ones too',isinstance(r,str) and 'Gain staged' in r and len(set(tr))==1 and tr[0]!=0,(r,tr))
ok('faders untouched',R("S.tracks.every(t=>t.vol===1)"))
# 6 glue variants play at the loudness of the dry sound
r=R("Promise.resolve(aiLocal('glue the drums'))");ok('glue reply says level-matched',isinstance(r,str) and 'Level-matched' in r,r)
g=R("""(async()=>{const C=ASG_HOOKS.sets().slice(-1)[0],g=trkById(C.shared.grp),W=AMX_HOOKS.window(8),o=[];for(let i=-1;i<C.vars.length;i++){ASG_HOOKS.switch(C,i,false);const k=S.tracks.map(t=>t.solo);S.tracks.forEach(t=>t.solo=t.id===g.id);
 const m=AMX_HOOKS.measure(await renderMix(24000,W.b0,W.b1,0,false,null,false));S.tracks.forEach((t,j)=>t.solo=k[j]);o.push(+m.lufs.toFixed(2))}ASG_HOOKS.switch(C,0,false);return o})()""")
ok('Off, A, B, C within 0.4 LU of each other',max(g)-min(g)<=.4,g)
ok('thresholds were set from a measurement',R("(()=>{const C=ASG_HOOKS.sets().slice(-1)[0];return C.vars.every(v=>(v.cal||[]).every(c=>c.done))})()"))
r=R("aiLocal('remove the compare')");ok('removing the compare restores the group Gain',R("S.tracks.every(t=>t.kind!=='group'||(t.trim||0)===0)"),r)
# 7 drill: snare on beat 3, then on beat 4 of the second bar
R("aiLocal('write drill drums, 2 bars, no fills, straight')")
d=R("(()=>{const t=S.tracks.find(x=>x.clips.some(c=>c.name==='Drill')),c=t.clips.find(c=>c.name==='Drill'),sn=apxPad(t,'s');return{s:c.notes.filter(n=>n.p===sn).map(n=>n.s),tn:t.name}})()")
ok('drill snare on beat 3, then beat 4',[round(x*4)/4 for x in d['s']]==[2,7],d)
ok('drums never land on top of other clips',R("S.tracks.every(t=>{const c=t.clips.filter(c=>!c.mute).sort((a,b)=>a.start-b.start);return c.every((x,i)=>!i||x.start>=c[i-1].start+c[i-1].len-1e-6)})"),d['tn'])
ok('no page errors',not al.errors,al.errors[:2])
al.stop()
print('PASS' if not bad else 'FAILED: '+', '.join(bad));sys.exit(1 if bad else 0)
